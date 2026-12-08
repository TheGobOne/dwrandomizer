#!/usr/bin/env python3
"""Assembles the Bank 1 theme jingle-wait + APU frame-stream SFX engine into common/bank1_sfx_code.h.
Usage: gen_bank1_sfx.py ASM6F_EXE

Placed at $8D6D in Bank 1 (over vanilla Title/Ending music data, which is unused when Theme Music is on,
leaving $8D6D..$9353 = 1,510 bytes completely free and avoiding Bank 1's AP area at $BF0A..$BFEF).

Hooks in Bank 1:
  $8031 (4 bytes: a5 fa f0 2a) -> jmp sfx_tick ; nop
  $815E (3 bytes: 20 74 ff)    -> jmp wait_hook
  $81E2 (4 bytes: 0a aa a9 01) -> jmp sfx_req  ; nop
"""
import os, re, subprocess, sys, tempfile

if len(sys.argv) != 2:
    print("Usage: gen_bank1_sfx.py ASM6F_EXE", file=sys.stderr)
    sys.exit(1)
ASM = sys.argv[1]
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))

BASE = 0x8D6D
END_LIMIT = 0x922E  # stops before vanilla Ending tri ($922E..$9353, 25 $FC Original Credits sync markers)

ASM_SRC = f'''
CSFX_LO   = $6be8
CSFX_HI   = $6be9
CSFX_WAIT = $6bea
CSFX_ON   = $6beb
CSFX_P2HI = $6bec
JDONE     = $6bed

RAM_RAW   = $6bf5
RAM_SFX   = $6bf6
RAM_SONG  = $6bfb
RAM_WANT  = $6bfc
RAM_CUR   = $6bfd

.base ${BASE:04x}

; ------------------------------------------------------------------
; wait_hook: replaces $815E (JSR $FF74) in Bank 1's wait-for-sound loop.
; Waits for custom SFX (CSFX_ON) or custom FT jingles ($11..$1A != $18),
; then falls back to $8161 (vanilla $FC check).
; ------------------------------------------------------------------
wait_hook:
 jsr $ff74
 lda $fa
 beq chk_jingle
 lda CSFX_ON
 bne wait_hook
chk_jingle:
 lda RAM_WANT
 cmp #$11
 bcc vanilla_wait
 cmp #$1b
 bcs vanilla_wait
 cmp #$18
 beq vanilla_wait
 lda RAM_RAW
 bne wait_hook
 lda RAM_WANT
 cmp RAM_CUR
 bne wait_hook
 lda RAM_SONG
 bpl wait_hook
 lda JDONE
 beq vanilla_wait
 lda #0
 sta JDONE
 rts
vanilla_wait:
 jmp $8161

; ------------------------------------------------------------------
; sfx_req: replaces $81E2 (ASL A; TAX; LDA #1) for SFX requests ($80..$95).
; Maps Spell Cast ($91 + $D7 spell ID), Return/Wings ($81), and Crit ($88)
; to slots 0..5. Falls back to vanilla Bank 1 SFX when slot pointer is 0.
; ------------------------------------------------------------------
sfx_req:
 pha
 lda #0
 sta CSFX_ON
 pla
 cmp #$91
 beq req_spell
 cmp #$81
 beq req_ret
 cmp #$88
 beq req_crit
vanilla_sfx:
 asl a
 tax
 lda #1
 jmp $81e6

req_ret:
 ldy #4
 bne req_try
req_crit:
 ldy #5
 bne req_try
req_spell:
 pha
 lda $d7
 and #$0f
 ldy #1          ; Heal ($00) / Healmore ($08)
 cmp #0
 beq req_sp_ok
 cmp #8
 beq req_sp_ok
 ldy #2          ; Hurt ($01) / Hurtmore ($09)
 cmp #1
 beq req_sp_ok
 cmp #9
 beq req_sp_ok
 ldy #3          ; Outside ($05)
 cmp #5
 beq req_sp_ok
 ; Return ($06) uses Generic Spell Cast on $91; $81 plays the Return warp SFX once on actual warp.
 ldy #0          ; Generic Spell Cast
req_sp_ok:
 pla
req_try:
 ldx sfx_hi,y
 beq vanilla_sfx
 stx CSFX_HI
 ldx sfx_lo,y
 stx CSFX_LO
 ldx sfx_mask,y
 stx RAM_SFX
 ldx #0
 stx CSFX_WAIT
 ldx #$ff
 stx CSFX_P2HI
 ; Only $91 (Spell Cast) calls $815E after playing; park $EC/$ED on fc_byte ONLY for $91 so
 ; $81 (Return/Wings) and $88 (Crit) never prematurely abort the next vanilla $815E jingle wait.
 cmp #$91
 bne req_not_91
 lda #<fc_byte
 sta $ec
 lda #>fc_byte
 sta $ed
 jmp req_go
req_not_91:
 lda #<silent_jingle
 sta $ec
 lda #>silent_jingle
 sta $ed
req_go:
 lda #1
 sta CSFX_ON
 sta $fa
 ; Noise-only SFX ($80) leave Square 2 BGM running cleanly; Pulse 2 SFX ($91) reset $4004/$4005.
 lda RAM_SFX
 cmp #$80
 beq req_noise_exit
 jmp $81f2
req_noise_exit:
 lda #$30
 sta $400c
 jmp $81ff

; ------------------------------------------------------------------
; sfx_tick: replaces $8031 (LDA $FA; BEQ $805F) in Bank 1's 60 Hz NMI tick.
; Plays 1 frame of our compact Pulse 2 / Noise APU frame-stream.
; ------------------------------------------------------------------
sfx_tick:
 lda $fa
 bne tick_active
 jmp $805f
tick_active:
 lda CSFX_ON
 bne tick_custom
 jmp $8035

tick_custom:
 lda CSFX_WAIT
 beq tick_read
 dec CSFX_WAIT
 jmp $805f

tick_read:
 ; Borrow ZP $ec/$ed atomically inside NMI (A/X/Y already saved at $8028).
 lda $ec
 pha
 lda $ed
 pha
 lda CSFX_LO
 sta $ec
 lda CSFX_HI
 sta $ed
 ldy #0
 lda ($ec),y
 beq tick_end
 cmp #$40
 bcc tick_wait
 cmp #$80
 bcc tick_noise
 cmp #$c0
 bcc tick_p2_full

 ; $C0..$FF: Pulse 2 vol/duty only (1 byte)
 jsr write_p2_ctrl
 ldy #1
 jmp tick_adv

tick_wait:
 ; $01..$3F: hold current sound for N frames (this frame + N-1 more)
 sec
 sbc #1
 sta CSFX_WAIT
 ldy #1
 jmp tick_adv

tick_noise:
 ; $40..$4F: Noise vol = A & $0F (0 = silence, 1 byte; >0 = +1 byte rate/mode)
 and #$0f
 beq tick_noise_off
 ora #$30
 sta $400c
 iny
 lda ($ec),y
 sta $400e
 lda #$08
 sta $400f
 ldy #2
 jmp tick_adv
tick_noise_off:
 lda #$30
 sta $400c
 ldy #1
 jmp tick_adv

tick_p2_full:
 ; $80..$BF: Pulse 2 full (ctrl, timerLo, timerHi)
 jsr write_p2_ctrl
 lda #$08
 sta $4005
 iny
 lda ($ec),y
 sta $4006
 iny
 lda ($ec),y
 cmp CSFX_P2HI
 beq tick_p2_samehi
 sta CSFX_P2HI
 ora #$08
 sta $4007
tick_p2_samehi:
 ldy #3
 jmp tick_adv

tick_end:
 lda #0
 sta CSFX_ON
 sta $fa
 lda RAM_SFX
 cmp #$80
 beq tick_end_no
 lda #$30
 sta $4004
 lda #$08
 sta $4005
 jmp tick_done
tick_end_no:
 lda #$30
 sta $400c
 jmp tick_done

tick_adv:
 tya
 clc
 adc CSFX_LO
 sta CSFX_LO
 bcc tick_done
 inc CSFX_HI
tick_done:
 pla
 sta $ed
 pla
 sta $ec
 jmp $805f

; Writes Pulse 2 $4004 from opcode A ($80..$FF): duty=(A>>4)&3, vol=A&$0F.
write_p2_ctrl:
 pha
 and #$0f
 ora #$30
 sta $fe
 pla
 asl a
 asl a
 and #$c0
 ora $fe
 sta $4004
 rts

; Silent Bank 1 jingle ($00 parks channel pointer on $FC halt byte immediately).
silent_jingle:
 .db $00
fc_byte:
 .db $fc
; Tempo stub for Bank 1 Song $10 (Ending) sq1: keeps vanilla $FF $82 tempo for Original Credits tri ($922E).
ending_tempo:
 .db $ff, $82, $00

; 6 SFX slot tables (patched by custom_music.c per theme; hi==0 falls back to vanilla).
sfx_lo:
 .dsb 6,0
sfx_hi:
 .dsb 6,0
sfx_mask:
 .dsb 6,$91
sfx_data:
'''

with tempfile.TemporaryDirectory() as tmp:
    asm_path = os.path.join(tmp, 'b1sfx.asm')
    bin_path = os.path.join(tmp, 'b1sfx.bin')
    lst_path = os.path.join(tmp, 'b1sfx.lst')
    with open(asm_path, 'w', encoding='utf8') as f:
        f.write(ASM_SRC)
    subprocess.check_call([ASM, '-q', '-l', asm_path, bin_path], cwd=tmp)
    with open(bin_path, 'rb') as f:
        img = f.read()
    with open(lst_path, 'r', encoding='utf8') as f:
        lst = f.read()

syms = {}
for m in re.finditer(r'^([0-9a-fA-F]{4,})\s+([a-zA-Z_][a-zA-Z0-9_]*):', lst, re.M):
    syms[m.group(2)] = int(m.group(1), 16)

for need in ['wait_hook', 'sfx_req', 'sfx_tick', 'silent_jingle', 'fc_byte', 'ending_tempo', 'sfx_lo', 'sfx_hi', 'sfx_mask', 'sfx_data']:
    assert need in syms, f"Missing symbol {need} in listing! Found: {syms}"

assert syms['sfx_data'] == BASE + len(img)
room = END_LIMIT - syms['sfx_data']
assert room >= 700, f"Bank 1 SFX room too small: {room} B"

out = [
    '/** Generated by tools/custom-music/gen_bank1_sfx.py. */',
    '#ifndef DWRANDOMIZER_BANK1_SFX_CODE_H',
    '#define DWRANDOMIZER_BANK1_SFX_CODE_H',
    '#include <stdint.h>',
    f'#define B1_SFX_BASE 0x{BASE:04x}',
    f'#define B1_SFX_END 0x{END_LIMIT:04x}',
    f'#define B1_SFX_WAIT 0x{syms["wait_hook"]:04x}',
    f'#define B1_SFX_REQ 0x{syms["sfx_req"]:04x}',
    f'#define B1_SFX_TICK 0x{syms["sfx_tick"]:04x}',
    f'#define B1_SFX_SILENT 0x{syms["silent_jingle"]:04x}',
    f'#define B1_SFX_FC 0x{syms["fc_byte"]:04x}',
    f'#define B1_SFX_END_TEMPO 0x{syms["ending_tempo"]:04x}',
    f'#define B1_SFX_TBL_LO 0x{syms["sfx_lo"]:04x}',
    f'#define B1_SFX_TBL_HI 0x{syms["sfx_hi"]:04x}',
    f'#define B1_SFX_TBL_MASK 0x{syms["sfx_mask"]:04x}',
    f'#define B1_SFX_DATA 0x{syms["sfx_data"]:04x}',
    f'#define B1_SFX_ROOM {room}',
    f'static const uint8_t b1_sfx_image[{len(img)}] = {{',
]
for i in range(0, len(img), 16):
    out.append(' ' + ','.join(f'0x{b:02x}' for b in img[i:i + 16]) + ',')
out += ['};', '#endif', '']

out_path = os.path.join(REPO, 'common', 'bank1_sfx_code.h')
with open(out_path, 'w', encoding='utf8', newline='\n') as f:
    f.write('\n'.join(out))

print(f'Assembled Bank 1 SFX engine: {len(img)} B at ${BASE:04X}, SFX data starts at ${syms["sfx_data"]:04X} ({room} B free)')
