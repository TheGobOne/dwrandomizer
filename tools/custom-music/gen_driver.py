#!/usr/bin/env python3
"""Assembles the Dn-FamiTracker driver and wrapper into common/ft_driver.h.
Usage: gen_driver.py CC65_BIN_DIR ASM6F_EXE (run from a scratch directory)

Layout of a music bank (each 16 KB music bank holds an identical copy of the driver; bank 4 also holds
  the credits code at $A000, so its songs go below and above that):
  $8000-$80ff  left free (bank 3 uses it; banks 4, 6 and 8 hold the credits hook at $8000-$8033)
  $8100-       driver, wrapper and tables
  FT_SONGS-    song data, different per bank

Each song's bnk entry holds a 4-bit bank_map index (0-14 for 16 KB music banks, 15 for a 32 KB
  credits song spanning banks 8+9). The wrapper stores that index in BANKSEL; custom_music.c looks up
  the PRG bank through a 16-byte bank_map table (mapping any power-on value 0-15 to a valid driver bank).
  hi holds the full high address byte ($80-$FF, so 32 KB credits songs can cross $C000 into bank 9).
"""
import os, re, subprocess, sys, tempfile

if len(sys.argv) != 3:
    print("Usage: gen_driver.py CC65_BIN_DIR ASM6F_EXE", file=sys.stderr)
    sys.exit(1)
CC65, ASM = sys.argv[1:3]
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))

with open(os.path.join(HERE, 'driver', 'driver.s'), encoding='utf8') as f:
    src = f.read()
line = [l for l in src.splitlines() if l.startswith('\t.addr * + 2')][0]
patched = src.replace('ft_music_addr:\n' + line, 'ft_music_addr = $6bf0')
assert patched != src
# The wrapper always selects NTSC, so the PAL table would only take room from the songs.
no_pal = patched.replace('\tPAL_PERIOD_TABLE = 1', '\t;PAL_PERIOD_TABLE = 1')
assert no_pal != patched
# Only the pointers and the busiest work bytes need zero page. The rest live in WRAM, so they cost
# 1 more cycle per use instead of 14 to 28 per frame in the swap below.
ZP_END = '\nvar_currentChannel:'
assert no_pal.count(ZP_END) == 1
no_pal = no_pal.replace(ZP_END, '\n.segment "BSS"' + ZP_END)

_tmp = tempfile.TemporaryDirectory()
TMP = _tmp.name
with open(os.path.join(TMP, 'driver2.s'), 'w', encoding='utf8') as f:
    f.write(no_pal)

with open(os.path.join(TMP, 'drv.cfg'), 'w', encoding='utf8') as f:
    f.write('''MEMORY {
 ZP: start=$D0,size=$0E,type=rw,file="";
 RAM: start=$6900,size=$200,type=rw,file="";
 PRG: start=$8100,size=$3F00,type=ro,file=%O;
}
SEGMENTS {
 ZEROPAGE: load=ZP,type=zp;
 BSS: load=RAM,type=bss,define=yes;
 CODE: load=PRG,type=ro;
 DPCM: load=PRG,type=ro,optional=yes;
}
''')
CA65_DEFINES = ['RELOCATE_MUSIC', 'USE_OLDVIBRATO', 'NAMCO_CHANNELS=8', 'CHANNEL_CONTROL']
subprocess.check_call([os.path.join(CC65, 'ca65'), '-g', 'driver2.s', '-I', os.path.join(HERE, 'driver'),
                       '--bin-include-dir', os.path.join(HERE, 'driver')]
                      + [a for d in CA65_DEFINES for a in ('-D', d)] + ['-o', 'drv.o'], cwd=TMP)
subprocess.check_call([os.path.join(CC65, 'ld65'), '-o', 'drv.bin', '-C', 'drv.cfg', '-Ln', 'drv.lbl', 'drv.o'], cwd=TMP)
with open(os.path.join(TMP, 'drv.lbl'), encoding='utf8') as f:
    L = {m[2]: int(m[1], 16) for m in re.finditer(r'al (\w+) \.(\w+)', f.read())}
with open(os.path.join(TMP, 'drv.bin'), 'rb') as f:
    D = f.read()
W = 0x8100 + len(D)

# ZP-SWAP-BEGIN
# The driver shares $D0-$DD with the game, and this swap runs every frame, so it is written out
# without loops.
# Scratch bytes are rebuilt by the driver each frame, so only the game's values are kept for them.
assert L['var_Note_Table'] == 0xdc
# $D3 (var_Temp4) and $D8-$D9 (var_Temp_Pointer2) are used only by n163.s and vrc6.s, which driver.s includes
# only under USE_N163 and USE_VRC6. Neither is defined here, so the driver never touches them and the swap
# leaves them out. Building with an expansion chip would need them back in the list.
assert L['var_Temp4'] == 0xd3 and L['var_Temp_Pointer2'] == 0xd8
assert not re.search(r'^USE_(N163|VRC6|ALL)\b', no_pal, re.M)
assert not any(re.match(r'USE_(N163|VRC6|ALL)\b', d) for d in CA65_DEFINES)
ZP_SCRATCH = [a for a in range(0xd0, 0xdc) if a not in (0xd3, 0xd8, 0xd9)]
ZP_KEPT = [0xdc, 0xdd]
# Nothing to do while the game's own music plays and no new song is wanted, so skip the swap too. A pending
# request (RAW) still goes through the remap below, which turns a cave floor into the Cave song.
swap_in = ' lda SONG\n bpl full\n lda RAW\n bne full\n lda WANT\n cmp CUR\n bne full\n lda DMC_CUR\n cmp DMC_TGT\n bne full\n lda $03bf\n cmp #$5a\n bne full\n rts\nfull:\n'
swap_in +=''.join(f' lda ${a:02x}\n sta ${0x6b00 + a - 0xd0:04x}\n' for a in ZP_SCRATCH)
swap_in += ''.join(f' lda ${a:02x}\n sta ${0x6b00 + a - 0xd0:04x}\n lda ${0x6b40 + a - 0xd0:04x}\n sta ${a:02x}\n' for a in ZP_KEPT)
swap_out = ''.join(f' lda ${a:02x}\n sta ${0x6b40 + a - 0xd0:04x}\n lda ${0x6b00 + a - 0xd0:04x}\n sta ${a:02x}\n' for a in ZP_KEPT)
swap_out += ''.join(f' lda ${0x6b00 + a - 0xd0:04x}\n sta ${a:02x}\n' for a in ZP_SCRATCH)
# ZP-SWAP-END

NOISE_ONLY = {0, 3, 4, 7, 8, 10, 11, 18}  # 2 (the town footstep) mutes square 2 as the original game does
SFXMASK = ','.join('$e7' if i in NOISE_ONLY else '$e5' for i in range(32))
with open(os.path.join(TMP, 'wrap.asm'), 'w', encoding='utf8') as f:
    f.write(f'''
INIT={L['ft_music_init']}
PLAY={L['ft_music_play']}
PFLAGS={L['var_PlayerFlags']}
CH={L['var_Channels']}
PF={L['var_ch_PrevFreqHigh']}
TRIG={L['var_ch_Trigger']}
CSFX_ON=$6beb
JDONE=$6bed
MA=$6bf0
DMC_CUR=$6bee
DMC_TGT=$6bef
DELAY=$6bf8
JG=$6bfa
BANKSEL=$6bf9
SFX=$6bf6
RAW=$6bf5
SONG=$6bfb
WANT=$6bfc
CUR=$6bfd
G=$6bfe
PEND=$6bf2
SKIP=$6bf7
DROPPED=$6bff
.base {W}
wrap:
{swap_in} lda $03bf
 cmp #$5a
 beq ok
 lda #$5a
 sta $03bf
 lda #$ff
 sta CUR
 sta SONG
 sta WANT
 lda #1
 sta JG
 ; The wait loop's counters sit in battery RAM, so they hold anything at power-on.
 lda #0
 sta PEND
 sta SKIP
 sta DROPPED
 sta BANKSEL
 sta CSFX_ON
 sta JDONE
 sta DMC_CUR
 sta DMC_TGT
 sta $4011
ok:
 ; A new request is told apart by map once (the request hook used to do this in the fixed bank):
 ; Hauksness has its own song, the old man caves keep what was playing, and floors in a cave
 ; (not Charlock) are the Cave song.
 lda RAW
 beq noremap
 lda #0
 sta RAW
 lda WANT
 cmp #$11
 bcc remap_bgm
 cmp #$1b
 bcs noremap
 cmp #$18
 beq noremap
 ; Fresh jingle request ($11..$1A except $18): rq_code already silenced the old FT song before Bank 1
 ; initialized the jingle, so only clear DMC_TGT here (do not zero $4015 after Bank 1 ticked note 1).
 jsr quiet_dmc
 lda #$ff
 sta CUR
 sta SONG
 jmp noremap
remap_bgm:
 cmp #$0e
 bcs noremap
 cmp #$01
 bcc noremap
 ldx $45
 cpx #3
 bne nh
 lda #$1c
 sta WANT
nh:
 cpx #12
 bcc nb
 cpx #15
 bcs nb
 lda SONG
 bmi nb
 lda CUR
 cmp #$10
 bcs nb
 sta WANT
 jmp noremap
nb:
 cmp #$06
 bcc noremap
 cpx #21
 bcc noremap
 cpx #30
 bcs noremap
 lda #$1d
 sta WANT
noremap:
 lda WANT
 cmp CUR
 bne newreq
 jmp same
newreq:
 cmp #$0e
 bne go
 jsr quiet_dmc
 inc DELAY
 lda DELAY
 cmp #60
 bcs sting
 lda #$ff
 sta SONG
 sta CUR
 jmp same
sting:
 lda WANT
go:
 and #$1f
 tax
 lda map,x
 bpl start
 ldy #0
 sty JDONE
 jsr quiet_dmc
 sta SONG
 lda WANT
 sta CUR
 jmp same
start:
 tay
 cpy SONG
 bne new
 lda WANT
 sta CUR
 jmp same
new:
 lda bnk,y
 cmp BANKSEL
 beq here
 sta BANKSEL
 lda #$ff
 sta SONG
 jmp same
here:
 lda WANT
 sta CUR
 sty SONG
 lda dmc,y
 sta DMC_TGT
 lda lo,y
 sta MA
 lda hi,y
 sta MA+1
 lda #0
 tax
 jsr INIT
 ; Restore $4011 immediately after INIT (which clears $4011 to 0) so same-dmc transitions keep bass bias with no pop.
 lda DMC_CUR
 sta $4011
 lda #0
 sta JDONE
 sta G
same:
 lda SONG
 bpl play_song
 jmp out
play_song:
 lda JG
 beq nj
 lda #$ff
 sta PF
 sta PF+1
 lda #0
 sta JG
nj:
 lda #$0f
 sta $4015
 lda $fa
 beq idle
 lda SFX
 and #$1f
 tax
 ; G: the channels an effect took ($02 square 2, $08 noise). They stay off after it, also through a
 ; following effect that leaves them free.
 lda sfxmask,x
 eor #$ef
 ora G
 sta G
idle:
 lda G
 eor #$ef
 sta CH
 jsr PLAY
 ; If a non-looping track/jingle halted (C00 cleared var_PlayerFlags bit 0), silence APU and mark SONG idle
 ; so Bank 1's $815E jingle-wait loop exits immediately without leaving a hanging note.
 lda PFLAGS
 and #$01
 bne playing
 lda #1
 sta JDONE
 jsr quiet
 lda #$ff
 sta SONG
 jmp out
playing:
 ; A channel an effect took comes back with the song's next note on it, a frame late. Restarting the held
 ; note when the effect ended was a stray sound after every battle action.
 ; shortcut: a song note that uses the length counter is not restarted then, so it stays silent.
 lda $fa
 bne out
 lda G
 beq out
 and #$02
 beq noi
 lda TRIG+1
 beq noi
 lda #$ff
 sta PF+1
 lda G
 and #$fd
 sta G
noi:
 lda G
 and #$08
 beq out
 lda TRIG+3
 beq out
 lda #8
 sta $400f
 lda G
 and #$f7
 sta G
out:
 ; Smoothly glide $4011 (DMC direct load) toward DMC_TGT (+/-2 per frame) to attenuate triangle bass
 ; via the NES non-linear tnd mixer with zero DC pop on song changes.
 lda DMC_CUR
 cmp DMC_TGT
 beq dmc_done
 bcc dmc_up
 sbc #2
 bcs dmc_chklo
 lda #0
dmc_chklo:
 cmp DMC_TGT
 bcs dmc_set
 lda DMC_TGT
 jmp dmc_set
dmc_up:
 adc #2
 cmp DMC_TGT
 bcc dmc_set
 lda DMC_TGT
dmc_set:
 sta DMC_CUR
 sta $4011
dmc_done:
{swap_out} rts
; Back to the game's own music (or the battle sting's wait): if a custom song was playing, silence it, or
; its last notes hang on (the game's songs never touch noise or DPCM). $0F turns the four tone channels back
; on. Keeps A.
quiet:
 ldy #0
 sty DMC_TGT
 ldy SONG
 bmi quiet_out
 ldy #0
 sty $4015
 ldy #$0f
 sty $4015
quiet_out:
 rts
; Clear DMC target without zeroing $4015 (used when rq_code already silenced the old custom song before
; Bank 1 initialized a vanilla jingle, battle sting, or unmapped BGM track). Keeps A.
quiet_dmc:
 ldy #0
 sty DMC_TGT
 rts
; Channels left on while a game sound effect plays, by effect number (SFX holds the request, $80 + n).
; $E7 for the effects that only use noise (bank 1's table at $8339: 0, 3, 4, 7, 8, 10, 11, 18), so the
; song keeps square 2. $E5 (square 2 and noise off) for the rest, as the original game does for all.
sfxmask: .db {SFXMASK}
map: .dsb 32,$ff
lo: .dsb 24,0
hi: .dsb 24,0
bnk: .dsb 24,0
dmc: .dsb 24,0
songs:
''')
subprocess.check_call([ASM, '-q', '-l', 'wrap.asm', 'wrap.bin'], cwd=TMP)
with open(os.path.join(TMP, 'wrap.bin'), 'rb') as f:
    w = f.read()
_tmp.cleanup()
image = D + w
# tables are the last 128 bytes of the wrapper
songs = W + len(w)
assert songs < 0xa000, f"FT_SONGS ({hex(songs)}) reaches bank 4 credits code at $A000"
Map = songs - 128
out = ['/** Generated by tools/custom-music/gen_driver.py. Driver source: tools/custom-music/driver */',
       '#ifndef FT_DRIVER_H', '#define FT_DRIVER_H', '#include <stdint.h>',
       '#define FT_BASE 0x%04x' % 0x8100,
       '#define FT_WRAP 0x%04x' % W,
       '#define FT_PFLAGS 0x%04x' % L['var_PlayerFlags'],
       '#define FT_MAP 0x%04x' % Map,
       '#define FT_LO 0x%04x' % (Map + 32),
       '#define FT_HI 0x%04x' % (Map + 56),
       '#define FT_BNK 0x%04x' % (Map + 80),
       '#define FT_DMC 0x%04x' % (Map + 104),
       '#define FT_SONGS 0x%04x' % songs,
       'static const uint8_t ft_image[%d] = {' % len(image)]
for i in range(0, len(image), 16):
    out.append(' ' + ','.join('0x%02x' % b for b in image[i:i + 16]) + ',')
out += ['};', '#endif', '']
with open(os.path.join(REPO, 'common', 'ft_driver.h'), 'w', encoding='utf8', newline='\n') as f:
    f.write('\n'.join(out))
print('driver', len(D), 'wrapper', len(w), 'songs at', hex(songs), 'room per bank', 0xc000 - songs)
