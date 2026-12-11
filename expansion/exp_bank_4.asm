.base $8000

.enum $00
    PPU_POSITION   .dsb 2
    STATS_ADDR     .dsb 2
    TMP_ADDR       .dsb 2
    BCD_RESULT     .dsb 5
    BCD_INPUT      .dsb 2
    NEXT_TILE      .dsb 1
    FRAMECOUNT     .dsb 1
    VBLANK         .dsb 1
    NMI_FLAGS      .dsb 1
    RAW_CHAR_FLAG  .dsb 1
    PPUATTR_LEN    .dsb 1
    PAL_FADE       .dsb 1  ; subtracted from every palette color in init_ppu ($30 = darkest, 0 = normal)
    DIRECT_PPU     .dsb 1  ; nonzero: put_tile writes the PPU itself (screen off) and the NMI only runs the music
.ende
.enum $40
    PRODUCT
    REMAINDER      .dsb 3
    MULTIPLIER
    DIVISOR        .dsb 3
    MULTIPLICAND
    DIVIDEND       .dsb 3
    PZTEMP         .dsb 1
    FRAMES         .dsb 1
    SECONDS        .dsb 1
    MINUTES        .dsb 1
    HOURS          .dsb 1
.ende
.enum $60
    SORT_LIST      .dsb 11 ; item/spell discovery timestamps: sorted slot indices
    SORT_COUNT     .dsb 1
    SORT_ROW       .dsb 1
    NAME_PTR       .dsb 2
    CUR_SLOT       .dsb 1
    CMP_SLOT_A     .dsb 1
    CMP_SLOT_B     .dsb 1
    OFF_A          .dsb 1
    OFF_B          .dsb 1
    I_IDX          .dsb 1
    J_IDX          .dsb 1
    ROW_START      .dsb 2
    TOTAL_BATTLES  .dsb 2  ; sum of all 40 monster encounters ($6670-$66BF), capped at 9999
    TOTAL_WINS     .dsb 2  ; sum of all 40 monster defeats ($66C0-$670F), capped at 9999
    TOTAL_FLEES    .dsb 2  ; max(0, TOTAL_BATTLES - TOTAL_WINS - battle deaths)
    TOTAL_SPELLS   .dsb 2  ; sum of all 10 spell cast counters ($665C-$666F), capped at 9999
    TOTAL_HEALS    .dsb 2  ; HEAL ($665C) + HEALMORE ($666C), capped at 9999
    TOTAL_HURTS    .dsb 2  ; HURT ($665E) + HURTMORE ($666E), capped at 9999
    SUM_OAM_ON     .dsb 1  ; nonzero while Seed Summary gold border OAM sprites are active
.ende

NMI_INIT_PPU       EQU %00010000
NMI_INIT_SUM       EQU %00100000
NMI_SKIP_TILE      EQU $f7

INSTR_SEED_SUMMARY EQU $f0
INSTR_CLEAR_BODY   EQU $f1
INSTR_SPELL_TIMES  EQU $f2
INSTR_WIPE_TOP     EQU $f3
INSTR_TIME_PAGE    EQU $f4
INSTR_ITEM_TIMES   EQU $f5
INSTR_PLAY_TIME    EQU $f6
INSTR_MON_STAT     EQU $f7
INSTR_LOAD_CHR     EQU $f8
INSTR_WRITE_ZP     EQU $f9
INSTR_SET_PPUATTR  EQU $fa
INSTR_REPEAT_CHAR  EQU $fb
INSTR_SHOW_NUMBER  EQU $fc
INSTR_SET_PPU      EQU $fd
INSTR_WAIT         EQU $fe
INSTR_FINISH       EQU $ff

music_data:
; .include music.asm
IFNDEF DWR_BUILD
    .db 0 ; so famistudio won't choke if there's no music
ENDIF


.org $a000


; game_start:
credit_start:

    ; clear Zero page and RAM famistudio uses
    lda #0
    tax
-   sta FAMISTUDIO_ASM6_BSS_ENUM,x
    sta $00,x
    dex
    bne -

    ; set up the reset subroutine
    lda #%00011110
    sta $201
    lda #0
    sta $216
    lda #$df
    sta $218
    sta $21c
    sta $220
    sta $224
    sta $228
    lda #$4c
    sta $22c
    lda #$d8
    sta $22d
    lda #$ff
    sta $22e

    lda #0
    sta FRAMECOUNT
    lda #NMI_SKIP_TILE
    sta NEXT_TILE
    lda #$88        ; NMI back on now that everything is set up
    sta PPUCTRL
    ; wait for 30 frames
    ldx #30
-   jsr exp_wait_for_nmi
    dex
    bne -
    
IFDEF test_frames
    ldx #2
    lda test_frames,x
    sta $6f00,x
ENDIF

    lda #<$6f00
    sta TMP_ADDR
    lda #>$6f00
    sta TMP_ADDR+1
    jsr calculate_play_time

    ; Compute aggregate run/combat/magic totals into ZP (capped at 9999)
    lda #$70                ; $6670..$66BF: 40 monster encounters -> TOTAL_BATTLES
    ldy #$66
    ldx #78
    jsr sum_u16_capped
    lda BCD_INPUT
    sta TOTAL_BATTLES
    lda BCD_INPUT+1
    sta TOTAL_BATTLES+1

    lda #$c0                ; $66C0..$670F: 40 monster defeats -> TOTAL_WINS
    ldy #$66
    ldx #78
    jsr sum_u16_capped
    lda BCD_INPUT
    sta TOTAL_WINS
    lda BCD_INPUT+1
    sta TOTAL_WINS+1

    lda #$10                ; $6710..$675F: 40 monster battle deaths -> TOTAL_FLEES = max(0, Battles - Wins - BattleDeaths)
    ldy #$67
    ldx #78
    jsr sum_u16_capped
    sec
    lda TOTAL_BATTLES
    sbc TOTAL_WINS
    sta TOTAL_FLEES
    lda TOTAL_BATTLES+1
    sbc TOTAL_WINS+1
    sta TOTAL_FLEES+1
    bcc @zero_flees
    sec
    lda TOTAL_FLEES
    sbc BCD_INPUT
    sta TOTAL_FLEES
    lda TOTAL_FLEES+1
    sbc BCD_INPUT+1
    sta TOTAL_FLEES+1
    bcs @flees_done
@zero_flees:
    lda #0
    sta TOTAL_FLEES
    sta TOTAL_FLEES+1
@flees_done:

    lda #$5c                ; $665C..$666F: 10 spell counters -> TOTAL_SPELLS
    ldy #$66
    ldx #18
    jsr sum_u16_capped
    lda BCD_INPUT
    sta TOTAL_SPELLS
    lda BCD_INPUT+1
    sta TOTAL_SPELLS+1

    ldx #0                  ; HEAL ($665C) + HEALMORE ($666C) -> TOTAL_HEALS
    jsr sum_spell_pair
    lda BCD_INPUT
    sta TOTAL_HEALS
    lda BCD_INPUT+1
    sta TOTAL_HEALS+1

    ldx #2                  ; HURT ($665E) + HURTMORE ($666E) -> TOTAL_HURTS
    jsr sum_spell_pair
    lda BCD_INPUT
    sta TOTAL_HURTS
    lda BCD_INPUT+1
    sta TOTAL_HURTS+1
;     lda #1
;     ldx #<sounds
;     ldy #>sounds
;     jsr famistudio_sfx_init
start_music:
    lda #1
    ldx #<music_data
    ldy #>music_data
    jsr famistudio_init
    lda #0
    jsr famistudio_music_play

;     ; set up the PPU attributes
;     lda #NMI_INIT_PPU
;     sta NMI_FLAGS
;     jsr exp_wait_for_nmi

    lda #<credits_data
    sta STATS_ADDR
    lda #>credits_data
    sta STATS_ADDR+1

-   ldy #0                  ; every handler starts with Y=0: nothing below changes Y before it runs
    lda (STATS_ADDR),y
    pha
    jsr inc_stats_addr
    pla
    cmp #$f0
    bcc + 
    jsr handle_instruction
    jmp -
+   jsr convert_character
    jsr put_tile
    bpl -                   ; always: put_tile returns with N=0 (the PPU position is below $8000)

convert_character:
    pha
    lda RAW_CHAR_FLAG
    beq +
    pla
    rts
+   pla
    cmp #32
    bne +
    lda #$5f
    rts
+   cmp #39         ; apostrophe
    bne +
    lda #$40
    rts
+   cmp #97
    bcc +
    sec
    sbc #87
    rts
+   cmp #65
    bcc +
    sec
    sbc #29
    rts
+   sec
    sbc #48
    rts

handle_instruction:
    cmp #INSTR_REPEAT_CHAR      ; prints the character count+1 times, for counts up to $80 (the bpl loop stops early at $81 and up)
    bne +next_instr
    lda (STATS_ADDR),y
    tax
    iny
-   lda (STATS_ADDR),y
    jsr convert_character
    jsr put_tile
    dex
    bpl -
    iny
    tya
    jmp add_stats_addr

+next_instr:
    cmp #INSTR_LOAD_CHR
    bne +next_instr
    lda (STATS_ADDR),y
    jsr load_chr_bank_0
    jmp inc_stats_addr

+next_instr:
    cmp #INSTR_WRITE_ZP
    bne +next_instr
    lda (STATS_ADDR),y
    tax
    iny
    lda (STATS_ADDR),y
    sta $00,x
    iny
    tya
    jmp add_stats_addr

+next_instr:
    cmp #INSTR_SET_PPUATTR
    bne +next_instr
    lda (STATS_ADDR),y
    sta PPUATTR_LEN
    pha
    iny
    lda (STATS_ADDR),y
    sta NEXT_TILE
    iny
    tya
    jsr add_stats_addr
    jsr exp_wait_for_nmi
    pla
    jmp add_ppu_position

+next_instr:
    cmp #INSTR_WAIT
    bne +next_instr
    lda (STATS_ADDR),y      ; load the number of frames to wait into X
    tax
    jsr inc_stats_addr      ; increment the stats script pointer
-   jsr exp_wait_for_nmi    ; wait one frame
    dex                     ; decrement X
    bne -                   ; If X is not zero, wait longer
handler_rts:
    rts

+next_instr:
    cmp #INSTR_MON_STAT
    bne +next_instr
    jmp render_mon_page

+next_instr:
    cmp #INSTR_PLAY_TIME
    bne +next_instr
print_play_time:
    lda #0
    sta BCD_INPUT+1         ; bin_to_bcd leaves BCD_INPUT at 0, so this holds for all 4 values
    ldx #3                  ; HOURS, MINUTES, SECONDS, FRAMES are FRAMES+3 down to FRAMES
-   txa
    pha                     ; keep the index: bin_to_bcd and print_bcd_x use X and Y
    lda FRAMES,x
    sta BCD_INPUT
    jsr bin_to_bcd
    pla
    pha
    cmp #3
    bne +
    jsr clear_bcd_zeros     ; only the hours lose their leading zero
+   ldx #2
    jsr print_bcd_x
    pla
    tax
    dex
    bmi handler_rts         ; no separator after the frames
    lda time_separators,x
    jsr put_tile            ; keeps X
    bpl -                   ; always: put_tile returns with N=0

time_separators:            ; after SECONDS, MINUTES, HOURS
    .db $47, $44, $44

+next_instr:
    cmp #INSTR_SHOW_NUMBER
    bne +next_instr
    lda (STATS_ADDR),y      ; copy the data at the stats pointer into TMP_ADDR
    sta TMP_ADDR
    iny
    lda (STATS_ADDR),y
    sta TMP_ADDR + 1
    jsr addr_to_bcd         ; convert the value at the address to BCD
    ldx #4                  ; print 4 digits ...
    lda TMP_ADDR            ; ... or 5 for the steps ($6804), the only stat that passes 9999
    cmp #<$6804             ; (no other SHOW_NUMBER address ends in $04)
    bne +
    inx
+   jsr print_bcd_x
    lda #2
    jmp add_stats_addr      ; Add 2 to the script pointer

+next_instr:
    cmp #INSTR_SET_PPU
    bne +next_instr
    lda (STATS_ADDR),y      ; move the cursor to the indicated position
    sta PPU_POSITION
    iny
    lda (STATS_ADDR),y
    sta PPU_POSITION+1
    iny
    tya
    jmp add_stats_addr

+next_instr:
    cmp #INSTR_ITEM_TIMES
    bne +next_instr
    jmp render_item_times

+next_instr:
    cmp #INSTR_SPELL_TIMES
    bne +next_instr
    lda (STATS_ADDR),y      ; 0 = SPELL TIMES page, 1 = SPELL USAGE column
    pha
    jsr inc_stats_addr
    pla
    beq @do_spell_times
    jmp render_spell_usage
@do_spell_times:
    jmp render_spell_times

+next_instr:
    cmp #INSTR_TIME_PAGE
    bne +next_instr
    lda (STATS_ADDR),y
    pha
    jsr inc_stats_addr
    pla
    jmp render_time_page

+next_instr:
    cmp #INSTR_SEED_SUMMARY
    bne +next_instr
    jmp render_summary_screen

+next_instr:
    cmp #INSTR_CLEAR_BODY
    bne +next_instr
    jmp clear_body

+next_instr:
    cmp #INSTR_WIPE_TOP
    bne +next_instr
    jmp wipe_mon_top

+next_instr:
    cmp #INSTR_FINISH 
    bne +
    lda #<credits_data      ; we've reached the end of the script, so go back to the Seed Summary,
    sta STATS_ADDR          ; which holds until A and then runs the credits and stats again
    lda #>credits_data
    sta STATS_ADDR+1
+   rts

addr_to_bcd:                ; converts a 2 byte value at TMP_ADDR to a BCD
    ldy #0
    lda (TMP_ADDR),y
    sta BCD_INPUT
    iny
    lda (TMP_ADDR),y
    sta BCD_INPUT+1
    jsr bin_to_bcd
    jmp clear_bcd_zeros

print_bcd:                  ; prints 4 characters of the BCD to the screen
    ldx #4
print_bcd_x:                ; prints X characters of the BCD to the screen
    dex
-   lda BCD_RESULT,x
    jsr put_tile
    dex
    bpl -
    rts

put_blank:                  ; prints a blank space, then moves the cursor
    lda #$5f
put_tile:                   ; prints the tile in A, then moves the cursor (keeps X and Y). Returns with N=0, since
                            ; the cursor's high byte is a PPU address below $8000: callers use bpl as an always-branch
    sta NEXT_TILE
    lda DIRECT_PPU
    beq +
    lda PPU_POSITION+1      ; direct mode: rendering is off and the NMI leaves the PPU alone, so write now
    sta PPUADDR
    lda PPU_POSITION
    sta PPUADDR
    lda NEXT_TILE
    sta PPUDATA
    lda #NMI_SKIP_TILE
    sta NEXT_TILE
    bne inc_ppu_position    ; always
+   jsr exp_wait_for_nmi
inc_ppu_position:           ; increments the position of the cursor
    lda #1
add_ppu_position:           ; adds A to the position of the cursor
    clc
    adc PPU_POSITION
    sta PPU_POSITION
    lda PPU_POSITION+1
    adc #0
    sta PPU_POSITION+1
    rts

inc_stats_addr:             ; increments the script pointer
    lda #1
add_stats_addr:             ; adds A to the script pointer
    clc
    adc STATS_ADDR
    sta STATS_ADDR
    lda STATS_ADDR+1
    adc #0
    sta STATS_ADDR+1
    rts

clear_full_screen:          ; wipes rows 0..29 ($2000..$23bf) and resets all attrs ($23c0..$23ff)
    lda #$00
    ldx #15
    ldy #$c0
    bne clear_ppu_common
clear_body:                 ; wipes rows 6..27 ($20c0..$237f) and resets body attrs ($23d0..$23ff)
    lda #$c0
    ldx #11
    ldy #$d0
clear_ppu_common:
    sta PPU_POSITION
    lda #$20
    sta PPU_POSITION+1
    tya
    pha
@loop:
    lda #$5f
    sta NEXT_TILE
    lda #64
    sta PPUATTR_LEN
    jsr exp_wait_for_nmi
    lda #64
    jsr add_ppu_position
    dex
    bne @loop
    pla                     ; attr start low byte ($c0 or $d0)
    sta PPU_POSITION
    eor #$ff                ; length = $100 - start = ($ff ^ start) + 1 (64 for $c0, 48 for $d0)
    clc
    adc #1
    sta PPUATTR_LEN
    lda #$23
    sta PPU_POSITION+1
    lda #$00
    sta NEXT_TILE
    jmp exp_wait_for_nmi

wipe_mon_top:               ; clears monster rows 0 ($2100) and 1 ($2140)
    lda #$00
    sta PPU_POSITION
    lda #$21
    sta PPU_POSITION+1
    jsr clear_row_32
    lda #$40
    sta PPU_POSITION
    bne clear_row_32

wipe_mon_ahead:             ; clears monster row r+2 (1 blank line ahead of next row r+1)
    lda PPU_POSITION
    and #$e0
    clc
    adc #$80
    sta PPU_POSITION
    lda PPU_POSITION+1
    adc #0
    sta PPU_POSITION+1
    cmp #$23
    bcc clear_row_32
    lda PPU_POSITION
    cmp #$80
    bcs +
clear_row_32:               ; blanks 32 tiles at PPU_POSITION in 1 VBlank frame
    lda #$5f
    sta NEXT_TILE
    lda #32
    sta PPUATTR_LEN
    jmp exp_wait_for_nmi
+   rts

; *** Item and spell discovery timestamps (by sillydabbit) ***
ITEM_ROW_ADDR    EQU $2102  ; first row, name column (row 8, col 2)
ITEM_ROW_COUNT   EQU 10     ; rows 8,10..26
ITEM_ROW_WIDTH   EQU 30     ; cols 2-31
ITEM_NAME_WIDTH  EQU 18
ITEM_TIME_GAP    EQU 2
ROW_TAIL_WIDTH   EQU 2
RING_SLOT        EQU 9
KEY_SLOT         EQU 10

SLOT_OFFSET:
    .db 0, 3, 6, 9, 12, 15, 18, 21, 24, 27, KEY_TIME - ITEM_TIMES

name_offset:
    .db 0, 18, 36, 54, 72, 90, 108, 126, 144, 162, 180

item_names:
    .db "Erdrick's Sword   "
    .db "Erdrick's Armor   "
    .db "Silver Harp       "
    .db "Stones of Sunlight"
    .db "Erdrick's Token   "
    .db "Death Necklace    "
    .db "Fairy Flute       "
    .db "Staff of Rain     "
    .db "Rainbow Drop      "
    .db "Fighter's Ring    "
    .db "Magic Key         "

SPELL_NAME_WIDTH  EQU 9
SPELL_LEVEL_GAP   EQU 4
SPELL_LEVEL_WIDTH EQU 4
SPELL_TIME_GAP    EQU 3

spell_name_offset:
    .db 0, 9, 18, 27, 36, 45, 54, 63, 72, 81

spell_alpha:
    .db 0, 2, 8, 5, 9, 4, 7, 6, 1, 3

spell_names:
    .db "HEAL     "
    .db "HURT     "
    .db "SLEEP    "
    .db "RADIANT  "
    .db "STOPSPELL"
    .db "OUTSIDE  "
    .db "RETURN   "
    .db "REPEL    "
    .db "HEALMORE "
    .db "HURTMORE "

spell_order_lt:
    ldx CMP_SLOT_A
    ldy CMP_SLOT_B
    lda spell_level_table,x
    cmp spell_level_table,y
    bcc @lt
    bne @ge
    lda spell_alpha,x
    cmp spell_alpha,y
    bcc @lt
@ge:
    lda #0
    rts
@lt:
    lda #1
    rts

render_spell_row:
    sta CUR_SLOT
    tax
    lda spell_name_offset,x
    clc
    adc #<spell_names
    sta NAME_PTR
    lda #0
    adc #>spell_names
    sta NAME_PTR+1
    ldx #SPELL_NAME_WIDTH
    jsr print_name_x

    ldx #SPELL_LEVEL_GAP
    jsr print_spaces_x

    ldx CUR_SLOT
    lda spell_level_table,x
    sta BCD_INPUT
    lda #0
    sta BCD_INPUT+1
    jsr bin_to_bcd
    jsr clear_bcd_zeros
    ldx #SPELL_LEVEL_WIDTH
    jsr print_bcd_x

    ldx #SPELL_TIME_GAP
    jsr print_spaces_x

    ldx CUR_SLOT
    lda SLOT_OFFSET,x
    clc
    adc #<SPELL_TIMES
    sta TMP_ADDR
    lda #0
    adc #>SPELL_TIMES
    sta TMP_ADDR+1
    jsr render_hms
    ldx #ROW_TAIL_WIDTH
    jmp print_spaces_x

render_spell_times:
    lda #0
    sta CUR_SLOT
    sta SORT_COUNT
@build_loop:
    ldx CUR_SLOT
    lda spell_level_table,x
    beq @build_skip
    cmp #1
    beq @build_add
    lda SLOT_OFFSET,x
    tax
    lda SPELL_TIMES,x
    ora SPELL_TIMES+1,x
    ora SPELL_TIMES+2,x
    beq @build_skip
@build_add:
    ldy SORT_COUNT
    lda CUR_SLOT
    sta SORT_LIST,y
    inc SORT_COUNT
@build_skip:
    inc CUR_SLOT
    lda CUR_SLOT
    cmp #ITEM_ROW_COUNT
    bne @build_loop

    lda #0                  ; 0 = spell_order_lt
    jsr sort_slots

    ; --- draw the rows: learned spells vertically centered, rest blank ---
    lda #0
    jmp draw_centered_rows

; Shared insertion sort on SORT_LIST[0..SORT_COUNT-1]. Input: A = 0 (spell_order_lt) or 1 (slot_time_lt).
sort_slots:
    sta CUR_SLOT
    lda SORT_COUNT
    cmp #2
    bcc @sort_done
    lda #1
    sta I_IDX
@sort_outer:
    lda I_IDX
    cmp SORT_COUNT
    bcs @sort_done
    lda I_IDX
    sta J_IDX
@sort_inner:
    lda J_IDX
    beq @sort_inner_done
    ldx J_IDX
    lda SORT_LIST,x
    sta CMP_SLOT_A
    dex
    lda SORT_LIST,x
    sta CMP_SLOT_B
    lda CUR_SLOT
    beq @cmp_spell
    jsr slot_time_lt
    jmp @cmp_chk
@cmp_spell:
    jsr spell_order_lt
@cmp_chk:
    cmp #0
    beq @sort_inner_done
    ldx J_IDX
    lda SORT_LIST,x
    pha
    dex
    lda SORT_LIST,x
    ldy J_IDX
    sta SORT_LIST,y
    pla
    sta SORT_LIST,x
    dec J_IDX
    jmp @sort_inner
@sort_inner_done:
    inc I_IDX
    jmp @sort_outer
@sort_done:
    rts

render_mon_page:            ; reads starting monster index (0, 10, 20, 30) then 10 x 14-char inline names
    lda (STATS_ADDR),y
    sta CUR_SLOT
    jsr inc_stats_addr
    lda #<ITEM_ROW_ADDR     ; $2102
    sta ROW_START
    lda #>ITEM_ROW_ADDR
    sta ROW_START+1
    lda #10
    sta SORT_ROW
@mon_loop:
    lda ROW_START
    sta PPU_POSITION
    lda ROW_START+1
    sta PPU_POSITION+1
    lda STATS_ADDR
    sta NAME_PTR
    lda STATS_ADDR+1
    sta NAME_PTR+1
    ldx #14
    jsr print_name_x
    lda #14
    jsr add_stats_addr
    lda CUR_SLOT
    asl                     ; *2 (index < 40, carry stays clear)
    adc #$70
    sta TMP_ADDR
    lda #$66
    adc #0
    sta TMP_ADDR+1
    ldx #2                  ; 3 columns, 80 bytes apart
@col_loop:
    txa
    pha
    jsr addr_to_bcd
    jsr print_bcd
    pla
    tax
    dex
    bpl @col_next
    jsr wipe_mon_ahead
    jmp @row_next
@col_next:
    jsr put_blank
    lda TMP_ADDR
    clc
    adc #80
    sta TMP_ADDR
    bcc @col_loop
    inc TMP_ADDR+1
    bcs @col_loop
@row_next:
    inc CUR_SLOT
    lda ROW_START
    clc
    adc #$40
    sta ROW_START
    bcc +
    inc ROW_START+1
+   dec SORT_ROW
    bne @mon_loop
    rts

render_spell_usage:         ; prints 10 SPELL USAGE rows at $2102..$2342 from spell_names + $665c
    lda #<ITEM_ROW_ADDR
    sta ROW_START
    lda #>ITEM_ROW_ADDR
    sta ROW_START+1
    lda #<spell_names
    sta NAME_PTR
    lda #>spell_names
    sta NAME_PTR+1
    lda #$5c
    sta TMP_ADDR
    lda #$66
    sta TMP_ADDR+1
    lda #10
    sta SORT_ROW
@u_loop:
    lda ROW_START
    sta PPU_POSITION
    lda ROW_START+1
    sta PPU_POSITION+1
    ldx #9
    jsr print_name_x
    jsr addr_to_bcd
    jsr print_bcd
    lda NAME_PTR
    clc
    adc #9
    sta NAME_PTR
    bcc +
    inc NAME_PTR+1
+   lda TMP_ADDR
    clc
    adc #2
    sta TMP_ADDR
    lda ROW_START
    clc
    adc #$40
    sta ROW_START
    bcc +
    inc ROW_START+1
+   dec SORT_ROW
    bne @u_loop
    rts

render_hms:
    jsr calculate_play_time
render_hms_ready:
    lda #0
    sta BCD_INPUT+1
    lda HOURS
    sta BCD_INPUT
    jsr bin_to_bcd
    jsr clear_bcd_zeros
    ldx #2
    jsr print_bcd_x

    lda #$44
    jsr put_tile

    lda MINUTES
    sta BCD_INPUT
    jsr bin_to_bcd
    ldx #2
    jsr print_bcd_x

    lda #$44
    jsr put_tile

    lda SECONDS
    sta BCD_INPUT
    jsr bin_to_bcd
    ldx #2
    jmp print_bcd_x

print_name_x:
    ldy #0
@loop:
    lda (NAME_PTR),y
    jsr convert_character
    jsr put_tile
    iny
    dex
    bne @loop
    rts

blank_row:
    ldx #ITEM_ROW_WIDTH
print_spaces_x:
@loop:
    jsr put_blank
    dex
    bne @loop
    rts

slot_time_lt:
    ldx CMP_SLOT_A
    lda SLOT_OFFSET,x
    sta OFF_A
    ldx CMP_SLOT_B
    lda SLOT_OFFSET,x
    sta OFF_B
    ldx OFF_A
    ldy OFF_B
    lda ITEM_TIMES+2,x
    cmp ITEM_TIMES+2,y
    bcc @lt
    bne @ge
    lda ITEM_TIMES+1,x
    cmp ITEM_TIMES+1,y
    bcc @lt
    bne @ge
    lda ITEM_TIMES+0,x
    cmp ITEM_TIMES+0,y
    bcc @lt
@ge:
    lda #0
    rts
@lt:
    lda #1
    rts

render_item_row:
    sta CUR_SLOT
    tax
    lda name_offset,x
    clc
    adc #<item_names
    sta NAME_PTR
    lda #0
    adc #>item_names
    sta NAME_PTR+1
    ldx #ITEM_NAME_WIDTH
    jsr print_name_x
    ldx #ITEM_TIME_GAP
    jsr print_spaces_x
    ldx CUR_SLOT
    lda SLOT_OFFSET,x
    clc
    adc #<ITEM_TIMES
    sta TMP_ADDR
    lda #0
    adc #>ITEM_TIMES
    sta TMP_ADDR+1
    jsr render_hms
    ldx #ROW_TAIL_WIDTH
    jmp print_spaces_x

render_item_times:
    jsr build_item_sort
    lda #1
    jmp draw_centered_rows

; Builds chronologically sorted acquired key-item list (max 10; includes Rainbow Drop)
build_item_sort:
    lda #0
    sta CUR_SLOT
    sta SORT_COUNT
@build_loop:
    ldx CUR_SLOT
    lda SLOT_OFFSET,x
    tax
    lda ITEM_TIMES,x
    ora ITEM_TIMES+1,x
    ora ITEM_TIMES+2,x
    beq @build_skip
    ldy SORT_COUNT
    lda CUR_SLOT
    sta SORT_LIST,y
    inc SORT_COUNT
@build_skip:
    inc CUR_SLOT
    lda CUR_SLOT
    cmp #KEY_SLOT
    bcc @build_loop
    bne @build_done
    lda magic_key_row
    bne @build_loop
@build_done:
    lda SORT_COUNT
    cmp #ITEM_ROW_COUNT+1
    bne @fits
    lda #KEY_SLOT
    sta SORT_LIST+RING_SLOT
    dec SORT_COUNT
@fits:
    lda #1                  ; 1 = slot_time_lt
    jmp sort_slots

draw_centered_rows:         ; input: A = 0 (spell), 1 (item), 2 (time)
    sta CMP_SLOT_A
    lda #ITEM_ROW_COUNT
    sec
    sbc SORT_COUNT
    lsr a
    sta OFF_A
    clc
    adc SORT_COUNT
    sta OFF_B
    lda #<ITEM_ROW_ADDR
    sta ROW_START
    lda #>ITEM_ROW_ADDR
    sta ROW_START+1
    lda #0
    sta SORT_ROW
    sta I_IDX
@row_loop:
    lda ROW_START
    sta PPU_POSITION
    lda ROW_START+1
    sta PPU_POSITION+1
    lda SORT_ROW
    cmp OFF_A
    bcc @row_blank
    cmp OFF_B
    bcs @row_blank
    ldx I_IDX
    lda SORT_LIST,x
    jsr @dispatch_row
    inc I_IDX
    jmp @row_next
@row_blank:
    jsr blank_row
@row_next:
    lda ROW_START
    clc
    adc #$40
    sta ROW_START
    lda ROW_START+1
    adc #0
    sta ROW_START+1
    inc SORT_ROW
    lda SORT_ROW
    cmp #ITEM_ROW_COUNT
    bne @row_loop
    jmp restore_play_time

@dispatch_row:
    ldx CMP_SLOT_A
    beq @go_spell
    dex
    beq @go_item
    jmp render_time_row
@go_spell:
    jmp render_spell_row
@go_item:
    jmp render_item_row

restore_play_time:
    lda #<$6f00
    sta TMP_ADDR
    lda #>$6f00
    sta TMP_ADDR+1
    jmp calculate_play_time

; *** Time-in stats pages (by TheGobOne) ***
time_page_start:
    .db 0, 10
time_page_count:
    .db 10, 9
time_page_rows:
    ; Page 0: TIME SPENT (10 rows)
    .db 0, 1, 2, 3, 4, 5, 6, 23, 24, 25
    ; Page 1: TIME IN DUNGEONS (9 rows; unwalked floors show 0:00:00)
    .db 7, 8, 9, 10, 11, 12, 13, 14, 4

time_names:
    .db "Overworld", 0        ; 0
    .db "Towns", 0            ; 1
    .db "Caves", 0            ; 2
    .db "Charlock", 0         ; 3
    .db "Hauksness", 0        ; 4
    .db "Battles", 0          ; 5
    .db "D Lord", 0           ; 6
    .db "Swamp Cave", 0       ; 7
    .db "Mountain Cave B1", 0 ; 8
    .db "Mountain Cave B2", 0 ; 9
    .db "Garin's Grave B1", 0 ; 10
    .db "Garin's Grave B2", 0 ; 11
    .db "Garin's Grave B3", 0 ; 12
    .db "Garin's Grave B4", 0 ; 13
    .db "Erdrick's Cave", 0   ; 14
    .db "Charlock 1F", 0      ; 15
    .db "Charlock B1", 0      ; 16
    .db "Charlock B2", 0      ; 17
    .db "Charlock B3", 0      ; 18
    .db "Charlock B4", 0      ; 19
    .db "Charlock B5", 0      ; 20
    .db "Charlock B6", 0      ; 21
    .db "Charlock Throne", 0  ; 22
    .db "Menus", 0            ; 23
    .db "Idling", 0           ; 24
    .db "Asleep", 0           ; 25

set_time_name_ptr:          ; input: A = slot (0..25); sets NAME_PTR -> null-terminated string in time_names
    tax
    lda #<time_names
    sta NAME_PTR
    lda #>time_names
    sta NAME_PTR+1
    txa
    beq @done
    ldy #0
@scan:
    lda (NAME_PTR),y
    inc NAME_PTR
    bne +
    inc NAME_PTR+1
+   cmp #0
    bne @scan
    dex
    bne @scan
@done:
    rts

print_zstr_padded:          ; prints null-terminated (NAME_PTR), padded with spaces to X tiles total
    ldy #0
@chr:
    lda (NAME_PTR),y
    beq @pad
    jsr convert_character
    jsr put_tile
    iny
    dex
    bne @chr
    rts
@pad:
    jmp print_spaces_x

render_time_row:
    sta CUR_SLOT
    jsr set_time_name_ptr
    ldx #ITEM_NAME_WIDTH
    jsr print_zstr_padded
    ldx #ITEM_TIME_GAP
    jsr print_spaces_x
    lda CUR_SLOT
    asl a
    clc
    adc CUR_SLOT
    sta TMP_ADDR            ; TIME_BASE is page-aligned ($6C00)
    lda #>TIME_BASE
    sta TMP_ADDR+1
    jsr render_hms
    ldx #ROW_TAIL_WIDTH
    jmp print_spaces_x

render_time_page:
    cmp #2
    beq @charlock_page
    tax
    lda time_page_start,x
    sta I_IDX
    lda time_page_count,x
    sta SORT_COUNT
    ldy #0
@copy_loop:
    ldx I_IDX
    lda time_page_rows,x
    sta SORT_LIST,y
    inc I_IDX
    iny
    cpy SORT_COUNT
    bne @copy_loop
    beq @draw_rows
@charlock_page:
    ; Only include Charlock floors (15..22) whose timer is nonzero
    lda #0
    sta SORT_COUNT
    lda #15
    sta CUR_SLOT
@cl_loop:
    lda CUR_SLOT
    asl a
    clc
    adc CUR_SLOT
    tax
    lda TIME_BASE,x
    ora TIME_BASE+1,x
    ora TIME_BASE+2,x
    beq @cl_skip
    ldy SORT_COUNT
    lda CUR_SLOT
    sta SORT_LIST,y
    inc SORT_COUNT
@cl_skip:
    inc CUR_SLOT
    lda CUR_SLOT
    cmp #23
    bne @cl_loop
@draw_rows:
    lda #2
    jmp draw_centered_rows

; *** 1-screen Z2R-style Seed Summary (shown first before logo/credits; press A to continue) ***
; Sum 16-bit LE counters at (Y:A), X = 2*(N-1), capped at 9999 in BCD_INPUT..BCD_INPUT+1
sum_u16_capped:
    sta TMP_ADDR
    sty TMP_ADDR+1
    lda #0
    sta BCD_INPUT
    sta BCD_INPUT+1
    txa
    tay
@loop:
    clc
    lda BCD_INPUT
    adc (TMP_ADDR),y
    sta BCD_INPUT
    iny
    lda BCD_INPUT+1
    adc (TMP_ADDR),y
    sta BCD_INPUT+1
    bcs set_bcd_9999
    dey
    dey
    dey
    bpl @loop
cap_bcd_9999:
    lda BCD_INPUT+1
    cmp #$27
    bcc cap_bcd_ok
    bne set_bcd_9999
    lda BCD_INPUT
    cmp #$10
    bcc cap_bcd_ok
set_bcd_9999:
    lda #$0f
    sta BCD_INPUT
    lda #$27
    sta BCD_INPUT+1
cap_bcd_ok:
    rts

; Sum base spell ($665C+X) + upgrade spell ($666C+X), capped at 9999 in BCD_INPUT
sum_spell_pair:
    clc
    lda $665c,x
    adc $666c,x
    sta BCD_INPUT
    lda $665d,x
    adc $666d,x
    sta BCD_INPUT+1
    bcs set_bcd_9999
    bcc cap_bcd_9999

summary_check6_text:
    .db "0 0 0 0 0 0"       ; 11 ASCII chars, filled by write_seed_summary()
summary_hdr_strs:
    .db " RUN "             ; off 0, len 5
    .db " TIME SPENT "      ; off 5, len 12
    .db " COMBAT "          ; off 17, len 8
    .db " JOURNEY "         ; off 25, len 9
    .db " MAGIC "           ; off 34, len 7
    .db "PRESS A FOR EXPANDED STATS" ; off 41, len 26
    .db "Time"              ; off 67, len 4

; Left RUN (5) + COMBAT (8) + MAGIC (4) rows (12 cols: 8-char label + 4-digit BCD, or 7-char + 5-digit for STEP_COUNT)
summary_run_rows:
    .db "Level   "
    .word WIN_LEVEL
    .db "Steps   "
    .word STEP_COUNT
    .db "Deaths  "
    .word $6630
    .db "Bonks   "
    .word $663a
    .db "Spells  "
    .word TOTAL_SPELLS
summary_combat_rows:
    .db "Battles "
    .word TOTAL_BATTLES
    .db "Wins    "
    .word TOTAL_WINS
    .db "Flees   "
    .word TOTAL_FLEES
    .db "Attacks "
    .word $6632
    .db "Crits   "
    .word $6634
    .db "Misses  "
    .word $6636
    .db "Dodges  "
    .word $6638
    .db "Runblock"              ; the "s" is printed by sum_print_stat_entry
    .word $663c
summary_magic_rows:
    .db "Heals   "
    .word TOTAL_HEALS
    .db "Hurts   "
    .word TOTAL_HURTS
    .db "Sleep   "
    .word $6660
    .db "Repels  "
    .word $666a

; Substring offsets + lengths inside item_names[] for each of the 11 ITEM_TIMES slots (padded to 9 chars)
summary_item_sub:
    .db 10, 10,  7,  0, 10,  6,  6,  0,  8, 10,  0
summary_item_len:
    .db  5,  5,  4,  6,  5,  8,  5,  5,  4,  4,  9

; Compact box-header descriptors: PPU lo, PPU hi, left_bar, str_off, str_len, right_bar, end_tile
summary_hdr_table:
    .db $60, $20, 3,  0,  5, 3, $62 ; 0: RUN (row 3, cols 0..12)
    .db $6d, $20, 2,  5, 12, 3, $67 ; 1: TIME SPENT (row 3, cols 13..31)
    .db $60, $21, 1, 17,  8, 2, $62 ; 2: COMBAT (row 11, cols 0..12)
    .db $ed, $21, 4, 25,  9, 4, $67 ; 3: JOURNEY (row 15, cols 13..31; col 13 corner via OAM)
    .db $a0, $22, 2, 34,  7, 2, $62 ; 4: MAGIC (row 21, cols 0..12)

; 60 OAM sprites drawing all vertical walls & col-13 mid corners in uniform warm gold ($27):
; (start_row, count, X_px, tile)
sum_oam_runs:
    .db  4,  6,   0, $61    ; col 0: RUN rows 4..9
    .db 12,  8,   0, $61    ; col 0: COMBAT rows 12..19
    .db 22,  4,   0, $61    ; col 0: MAGIC rows 22..25
    .db  4, 10, 104, $61    ; col 13: TIME SPENT rows 4..13
    .db 14,  1, 104, $65    ; col 13: TIME SPENT bottom-left corner row 14
    .db 15,  1, 104, $64    ; col 13: JOURNEY top-left corner row 15
    .db 16, 10, 104, $61    ; col 13: JOURNEY rows 16..25
    .db  4, 10, 248, $66    ; col 31: TIME SPENT rows 4..13
    .db 16, 10, 248, $66    ; col 31: JOURNEY rows 16..25

init_summary_oam:
    ldx #0
    lda #$ff
-   sta $0700,x             ; hide all 64 sprites offscreen (page $0700 is unused by music/credits)
    inx
    bne -
    stx OFF_A               ; OAM cursor
    stx I_IDX               ; descriptor cursor
@desc_loop:
    ldx I_IDX
    lda sum_oam_runs,x
    asl a
    asl a
    asl a
    sec
    sbc #1                  ; NES OAM Y = row*8 - 1
    sta OFF_B
    lda sum_oam_runs+1,x
    sta J_IDX
    lda sum_oam_runs+2,x
    sta CMP_SLOT_A
    lda sum_oam_runs+3,x
    sta CMP_SLOT_B
    ldy OFF_A
@spr_loop:
    lda OFF_B
    sta $0700,y
    iny
    lda CMP_SLOT_B
    sta $0700,y
    iny
    lda #0
    sta $0700,y
    iny
    lda CMP_SLOT_A
    sta $0700,y
    iny
    lda OFF_B
    clc
    adc #8
    sta OFF_B
    dec J_IDX
    bne @spr_loop
    sty OFF_A
    lda I_IDX
    clc
    adc #4
    sta I_IDX
    cmp #36
    bne @desc_loop
    rts

sum_put_repeat:             ; prints tile A, X times
    pha
-   pla
    pha
    jsr put_tile
    dex
    bne -
    pla
    rts

sum_set_ppu:                ; sets PPU_POSITION = (Y=hi, A=lo)
    sta PPU_POSITION
    sty PPU_POSITION+1
    rts

sum_put_hdr_str:            ; prints X ASCII chars from summary_hdr_strs + A
    clc
    adc #<summary_hdr_strs
    sta NAME_PTR
    lda #0
    adc #>summary_hdr_strs
    sta NAME_PTR+1
    jmp print_name_x

sum_draw_hdr_idx:           ; draws box header index A (0..4) from summary_hdr_table (7 bytes/entry)
    sta OFF_A               ; *7 = *8 - *1
    asl a
    asl a
    asl a
    sec
    sbc OFF_A
    tax
    lda summary_hdr_table,x
    ldy summary_hdr_table+1,x
    jsr sum_set_ppu
    stx OFF_A
    lda #$64
    cpx #21                 ; entry 3 (JOURNEY) col-13 corner is drawn by OAM sprite
    bne +
    lda #$5f
+   jsr put_tile
    ldx OFF_A
    lda summary_hdr_table+2,x
    tax
    lda #$62
    jsr sum_put_repeat
    ldx OFF_A
    lda summary_hdr_table+3,x
    pha
    lda summary_hdr_table+4,x
    tax
    pla
    jsr sum_put_hdr_str
    ldx OFF_A
    lda summary_hdr_table+5,x
    tax
    lda #$62
    jsr sum_put_repeat
    ldx OFF_A
    lda summary_hdr_table+6,x
    jmp put_tile

sum_draw_bottom:            ; draws $65, X * $68, end tile Y ($68=joined left, $69=right corner)
    tya
    pha
    lda #$65
    jsr put_tile
    jmp sum_draw_bottom_tail
sum_draw_bottom_mid:        ; draws X * $68, end tile Y (left corner drawn by OAM sprite)
    tya
    pha
sum_draw_bottom_tail:
    lda #$68
    jsr sum_put_repeat
    pla
    jmp put_tile

sum_init_loop:              ; ROW_START = (Y=hi, A=lo), SORT_ROW = 0
    sta ROW_START
    sty ROW_START+1
    lda #0
    sta SORT_ROW
    rts

sum_row_pos:                ; sets PPU_POSITION = ROW_START (vertical wall drawn by OAM sprite)
    lda ROW_START
    ldy ROW_START+1
    jmp sum_set_ppu

sum_row_adv:                ; advances ROW_START += $20 and inc SORT_ROW
    lda ROW_START
    clc
    adc #$20
    sta ROW_START
    bcc +
    inc ROW_START+1
+   inc SORT_ROW
    rts

sum_draw_stat_rows:         ; draws X consecutive stat rows starting at ROW_START=(Y:A) from NAME_PTR
    stx OFF_A
    jsr sum_init_loop
@loop:
    jsr sum_row_pos
    jsr sum_print_stat_entry
    jsr sum_row_adv
    lda SORT_ROW
    cmp OFF_A
    bne @loop
    rts

sum_print_stat_entry:       ; NAME_PTR -> 10-byte entry (8-char label + 2-byte addr); advances NAME_PTR by 10
    ldy #8
    lda (NAME_PTR),y
    sta TMP_ADDR
    iny
    lda (NAME_PTR),y
    sta TMP_ADDR+1
    ldx #8
    lda TMP_ADDR
    ; Low byte only (no room for the high byte): no other stats row may sit at $xx04.
    cmp #<$6804             ; STEP_COUNT needs 5 digits -> 7-char label ("Steps  ")
    bne +
    dex
+   jsr print_name_x
    jsr addr_to_bcd
    ldx #4
    lda TMP_ADDR
    cmp #<$6804
    bne +
    inx
+   lda TMP_ADDR            ; Runblocks ($663c): 9-char label, 3 digits (it never passes 99)
    cmp #<$663c
    bne +
    lda TMP_ADDR+1
    cmp #>$663c
    bne +
    lda #'s'
    jsr convert_character
    jsr put_tile            ; keeps X
    dex
+   jsr print_bcd_x
    lda NAME_PTR
    clc
    adc #10
    sta NAME_PTR
    bcc +
    inc NAME_PTR+1
+   rts

render_summary_screen:
    ; Load dedicated 4-color Seed Summary palette + attribute map, then enable gold OAM vertical walls
    jsr init_summary_oam
    lda #$30                ; start black so a screen already showing (the loop back) does not flash in this palette
    sta PAL_FADE
    lda #NMI_INIT_SUM
    sta NMI_FLAGS
    jsr exp_wait_for_nmi
    lda #$80                ; sprites use Pattern Table 0 ($0000) for window border tiles
    sta PPUCTRL
    lda #1
    sta SUM_OAM_ON
    sta DIRECT_PPU          ; draw the whole screen in 1 go with rendering off (1 tile per frame looked broken)
    jsr exp_wait_for_nmi    ; this NMI turns rendering off
    lda #$20                ; blank the 960 tiles (not the attributes) so nothing of the last screen is left
    sta PPUADDR
    lda #0
    sta PPUADDR
    lda #$5f
    ldy #3
@clr_outer:
    ldx #0
@clr_inner:
    sta PPUDATA
    dex
    bne @clr_inner
    dey
    bne @clr_outer
    ldx #192
@clr_tail:
    sta PPUDATA
    dex
    bne @clr_tail

    ; Row 1 ($2021): 8*$49 + " " + 11-char check6 + " " + 8*$49
    lda #$21
    ldy #$20
    jsr sum_set_ppu
    lda #$49
    ldx #8
    jsr sum_put_repeat
    jsr put_blank
    lda #<summary_check6_text
    sta NAME_PTR
    lda #>summary_check6_text
    sta NAME_PTR+1
    ldx #11
    jsr print_name_x
    jsr put_blank
    lda #$49
    ldx #8
    jsr sum_put_repeat

    ; Draw all 5 box headers (0=RUN, 1=TIME SPENT, 2=COMBAT, 3=JOURNEY, 4=MAGIC)
    lda #0
    sta SORT_ROW
@hdr_loop:
    lda SORT_ROW
    jsr sum_draw_hdr_idx
    inc SORT_ROW
    lda SORT_ROW
    cmp #5
    bne @hdr_loop

    ; --- LEFT-TOP RUN BOX (rows 4..10, cols 1..12; col 0 wall drawn by OAM) ---
    ; Row 4 ($2081): "Time" + total play time rounded UP to nearest second (" 0:47:19")
    lda #$81
    ldy #$20
    jsr sum_set_ppu
    lda #67
    ldx #4
    jsr sum_put_hdr_str
    lda FRAMES              ; round UP if centiseconds > 0
    beq @no_round
    inc SECONDS
    lda SECONDS
    cmp #60
    bcc @no_round
    lda #0
    sta SECONDS
    inc MINUTES
    lda MINUTES
    cmp #60
    bcc @no_round
    lda #0
    sta MINUTES
    inc HOURS
@no_round:
    jsr render_hms_ready

    ; Rows 5..9 ($20a1): Level, Steps, Deaths, Bonks, Spells
    lda #<summary_run_rows
    sta NAME_PTR
    lda #>summary_run_rows
    sta NAME_PTR+1
    lda #$a1
    ldy #$20
    ldx #5
    jsr sum_draw_stat_rows

    ; Row 10 ($2140): RUN box bottom border (cols 0..12, joins col 13 wall)
    lda #$40
    ldy #$21
    jsr sum_set_ppu
    ldx #11
    ldy #$68
    jsr sum_draw_bottom

    ; --- LEFT-MID COMBAT BOX (rows 12..20, cols 1..12) ---
    ; NAME_PTR already points to summary_combat_rows!
    lda #$81
    ldy #$21
    ldx #8
    jsr sum_draw_stat_rows

    ; Row 20 ($2280): COMBAT box bottom border
    lda #$80
    ldy #$22
    jsr sum_set_ppu
    ldx #11
    ldy #$68
    jsr sum_draw_bottom

    ; --- LEFT-BOTTOM MAGIC BOX (rows 22..26, cols 1..12) ---
    ; NAME_PTR already points to summary_magic_rows!
    lda #$c1
    ldy #$22
    ldx #4
    jsr sum_draw_stat_rows

    ; Row 26 ($2340): MAGIC box bottom border
    lda #$40
    ldy #$23
    jsr sum_set_ppu
    ldx #11
    ldy #$68
    jsr sum_draw_bottom

    ; --- RIGHT-TOP TIME SPENT BOX (rows 4..14, cols 14..30; col 13 & 31 walls drawn by OAM) ---
    lda #$8e
    ldy #$20
    jsr sum_init_loop
@ts_loop:
    jsr sum_row_pos
    ldx SORT_ROW
    lda time_page_rows,x
    sta CUR_SLOT
    jsr set_time_name_ptr
    ldx #9
    jsr print_zstr_padded
    lda CUR_SLOT
    asl a
    clc
    adc CUR_SLOT
    sta TMP_ADDR
    lda #>TIME_BASE
    sta TMP_ADDR+1
    jsr render_hms
    jsr sum_row_adv
    lda SORT_ROW
    cmp #10
    bne @ts_loop

    ; Row 14 ($21ce): TIME SPENT bottom border (col 13 corner drawn by OAM sprite, cols 14..31 on BG)
    lda #$ce
    ldy #$21
    jsr sum_set_ppu
    ldx #17
    ldy #$69
    jsr sum_draw_bottom_mid

    ; --- RIGHT-BOTTOM JOURNEY BOX (rows 16..26, all 10 key items including Rainbow Drop) ---
    jsr build_item_sort
    lda #$0e
    ldy #$22
    jsr sum_init_loop
@jrn_loop:
    jsr sum_row_pos
    lda SORT_ROW
    cmp SORT_COUNT
    bcs @jrn_next
    tax
    lda SORT_LIST,x
    sta CUR_SLOT
    tax
    lda name_offset,x
    clc
    adc summary_item_sub,x
    clc
    adc #<item_names
    sta NAME_PTR
    lda #0
    adc #>item_names
    sta NAME_PTR+1
    ldx CUR_SLOT
    lda summary_item_len,x
    tax
    jsr print_name_x
    ldx CUR_SLOT
    lda #9
    sec
    sbc summary_item_len,x
    beq @jrn_time
    tax
    jsr print_spaces_x
@jrn_time:
    ldx CUR_SLOT
    lda SLOT_OFFSET,x
    clc
    adc #<ITEM_TIMES
    sta TMP_ADDR
    lda #0
    adc #>ITEM_TIMES
    sta TMP_ADDR+1
    jsr render_hms
@jrn_next:
    jsr sum_row_adv
    lda SORT_ROW
    cmp #10
    bne @jrn_loop

    ; Row 26 ($234d): JOURNEY box bottom border (cols 13..31, full gold attr row 13)
    lda #$4d
    ldy #$23
    jsr sum_set_ppu
    ldx #17
    ldy #$69
    jsr sum_draw_bottom

    ; Row 28 ($2383): PRESS A FOR EXPANDED STATS (warm gold, attr row 7 is $0f)
    lda #$83
    ldy #$23
    jsr sum_set_ppu
    lda #41
    ldx #26
    jsr sum_put_hdr_str

    lda #0
    sta DIRECT_PPU          ; back to NMI drawing: the next NMI turns the screen and the wall sprites on
    lda #$30                ; fade in: reload the palette 4 times, 1 step brighter every 4 frames
@fade:
    sta PAL_FADE
    lda #NMI_INIT_SUM
    sta NMI_FLAGS
    ldx #4
-   jsr exp_wait_for_nmi
    dex
    bne -
    lda PAL_FADE
    sec
    sbc #$10
    bcs @fade

    jsr wait_for_a
    lda #0
    sta SUM_OAM_ON          ; disable Seed Summary border sprites
    lda #$88                ; restore default PPUCTRL
    sta PPUCTRL
    jsr clear_full_screen
    lda #NMI_INIT_PPU       ; restore expanded stats palette (green logo + serif orange headers)
    sta NMI_FLAGS
    jsr exp_wait_for_nmi
    jmp restore_play_time

wait_for_a:
@rel_loop:
    jsr exp_wait_for_nmi
    jsr poll_a_btn
    bne @rel_loop
@press_loop:
    jsr exp_wait_for_nmi
    jsr poll_a_btn
    beq @press_loop
    rts

poll_a_btn:
    lda #1
    sta $4016
    lda #0
    sta $4016
    lda $4016
    and #1
    rts

credits_data:

    .db INSTR_SET_PPU
    .word $21aa ; PPU address
    .db INSTR_REPEAT_CHAR, 12, " "
    .db INSTR_SET_PPU
    .word $21ca ; PPU address
    .db INSTR_REPEAT_CHAR, 12, " "

    .db INSTR_WRITE_ZP, NMI_FLAGS, NMI_INIT_PPU
;     .db INSTR_LOAD_CHR, 1

    .db INSTR_SEED_SUMMARY

    .db INSTR_SET_PPU
    .word $23c0
    .db INSTR_SET_PPUATTR, 8, $55
    .db INSTR_SET_PPUATTR, 4, $f5
    .db INSTR_SET_PPUATTR, 1, $f9
    .db INSTR_SET_PPUATTR, 3, $fa

    .db INSTR_WRITE_ZP, RAW_CHAR_FLAG, 1
    .db INSTR_SET_PPU
    .word $2043
    .db $74, $75, $76, $77, $78, $79, $7a, $7b, $7c, $7d, $7e, $7f, $80
    .db $81, $82, $83, $84, $85, $86, $85, $86, $87, $88, $89, $8a
    .db INSTR_SET_PPU
    .word $2063
    .db $8d, $8e, $8f, $90, $91, $92, $93, $94, $95, $96, $97, $98
    .db $99, $9a, $9b, $9c, $9d, $9e, $9f, $9e, $9f, $a0, $a1, $a2, $a3
    .db INSTR_SET_PPU
    .word $2087
    .db $a5, $5f, $a6, $a7
    .db INSTR_SET_PPU
    .word $2091
    .db $a8
    .db INSTR_WRITE_ZP, RAW_CHAR_FLAG, 0

    .db "RANDOMIZER"

    .db INSTR_SET_PPU
    .word $23da
    .db INSTR_SET_PPUATTR, 4, $f0

    .db INSTR_SET_PPU
    .word $21ca
    .db "DEVELOPED BY"
    .db INSTR_SET_PPU
    .word $220d
    .db "MCGREW"

    .db INSTR_WAIT, 240
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20ea
    .db "CONTRIBUTORS"

    .db INSTR_SET_PPU
    .word $214b
    .db "gameboyf9"
    .db INSTR_SET_PPU
    .word $218b
    .db "CaitSith2"
    .db INSTR_SET_PPU
    .word $21ce
    .db "dvj"
    .db INSTR_SET_PPU
    .word $220b
    .db "bunder2015"
    .db INSTR_SET_PPU
    .word $224d
    .db "Dwedit"
    .db INSTR_SET_PPU
    .word $2289
    .db "ArchfieldMonk"
    .db INSTR_SET_PPU
    .word $22c9
    .db "Crumps Brother"

    .db INSTR_WAIT, 240
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20ea
    .db "SPRITE WORK"
    .db INSTR_SET_PPU
    .word $214c
    .db "Xarnax42"
    .db INSTR_SET_PPU
    .word $218b
    .db "Ryuseishin"
    .db INSTR_SET_PPU
    .word $21cd
    .db "mcgrew"
    .db INSTR_SET_PPU
    .word $220a
    .db "MisterHomes"
    .db INSTR_SET_PPU
    .word $224a
    .db "Invenerable"
    .db INSTR_SET_PPU
    .word $228a
    .db "EdgeTalvaron"
    .db INSTR_SET_PPU
    .word $22cd
    .db "shMike"
    .db INSTR_SET_PPU
    .word $230b
    .db "bunder2015"

    .db INSTR_WAIT, 240
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $23d8
    .db INSTR_SET_PPUATTR, 8, $0f
    .db INSTR_SET_PPU
    .word $23e0
    .db INSTR_SET_PPUATTR, 8, $f0
    .db INSTR_SET_PPU
    .word $2183
    .db "KEY ITEMS AND SPELL TIMES"
    .db INSTR_SET_PPU
    .word $21ca
    .db "sillydabbit"
    .db INSTR_SET_PPU
    .word $224b
    .db "TIME SPENT"
    .db INSTR_SET_PPU
    .word $228b
    .db "TheGobOne"

stats_data:
    .db INSTR_WAIT, 240
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20c2
    .db "MONSTER     FOUGHT  WON DIED"

    .db INSTR_MON_STAT, 0
    .db "Slime         "
    .db "Red Slime     "
    .db "Drakee        "
    .db "Ghost         "
    .db "Magician      "
    .db "Magidrakee    "
    .db "Scorpion      "
    .db "Druin         "
    .db "Poltergeist   "
    .db "Droll         "

    .db INSTR_WAIT, 240
    .db INSTR_WIPE_TOP

    .db INSTR_MON_STAT, 10
    .db "Drakeema      "
    .db "Skeleton      "
    .db "Warlock       "
    .db "Metal Scorpion"
    .db "Wolf          "
    .db "Wraith        "
    .db "Metal Slime   "
    .db "Specter       "
    .db "Wolflord      "
    .db "Druinlord     "

    .db INSTR_WAIT, 240
    .db INSTR_WIPE_TOP

    .db INSTR_MON_STAT, 20
    .db "Drollmagi     "
    .db "Wyvern        "
    .db "Rogue Scorpion"
    .db "Wraith Knight "
    .db "Golem         "
    .db "Goldman       "
    .db "Knight        "
    .db "Magiwyvern    "
    .db "Demon Knight  "
    .db "Werewolf      "

    .db INSTR_WAIT, 240
    .db INSTR_WIPE_TOP

    .db INSTR_MON_STAT, 30
    .db "Green Dragon  "
    .db "Starwyvern    "
    .db "Wizard        "
    .db "Axe Knight    "
    .db "Blue Dragon   "
    .db "Stoneman      "
    .db "Armored Knight"
    .db "Red Dragon    "
    .db "Dragonlord 1  "
    .db "Dragonlord 2  "

    .db INSTR_WAIT, 240
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20c2 ; PPU address
    .db "KEY ITEMS             TIME    "
    .db INSTR_ITEM_TIMES
    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 120
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20c2 ; PPU address
    .db "SPELL       LEVEL     TIME    "
    .db INSTR_SPELL_TIMES, 0
    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 120
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20c2 ; PPU address
    .db "TIME IN DUNGEONS      TIME    "
    .db INSTR_TIME_PAGE, 1
    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 120
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20c2 ; PPU address
    .db "TIME IN CHARLOCK      TIME    "
    .db INSTR_TIME_PAGE, 2
    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 120
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20c2
    .db " SPELL USAGE"
    .db INSTR_REPEAT_CHAR, 19, " "
    .db INSTR_SPELL_TIMES, 1

    .db INSTR_SET_PPU
    .word $20d2
    .db "OTHER STATS"

    .db INSTR_SET_PPU
    .word $2111 ; PPU address
    .db "Deaths   "
    .db INSTR_SHOW_NUMBER
    .word $6630 ; Data address

    .db INSTR_SET_PPU
    .word $2151
    .db "Attacks  "
    .db INSTR_SHOW_NUMBER
    .word $6632 ; Data address

    .db INSTR_SET_PPU
    .word $2191 ; PPU address
    .db "Crits    "
    .db INSTR_SHOW_NUMBER
    .word $6634 ; Data address

;     .db INSTR_SET_PPU
;     .word $21d0 ; PPU address
;     .db "Misses   "
;     .db INSTR_SHOW_NUMBER
;     .word $6636 ; Data address

    .db INSTR_SET_PPU
    .word $21d1 ; PPU address
    .db "Dodges   "
    .db INSTR_SHOW_NUMBER
    .word $6638 ; Data address

    .db INSTR_SET_PPU
    .word $2211 ; PPU address
    .db "Blocks   "
    .db INSTR_SHOW_NUMBER
    .word $663c ; Data address

    .db INSTR_SET_PPU
    .word $2251 ; PPU address
    .db "Battles  "
    .db INSTR_SHOW_NUMBER
    .word TOTAL_BATTLES ; Data address

    .db INSTR_SET_PPU
    .word $2291 ; PPU address
    .db "Bonks    "
    .db INSTR_SHOW_NUMBER
    .word $663a ; Data address

    .db INSTR_SET_PPU
    .word $22D1 ; PPU address
    .db "Steps   "              ; 1 space shorter: its 5 digits end in the same column as the 4 above
    .db INSTR_SHOW_NUMBER
    .word STEP_COUNT ; Data address (the 5-digit test in the number routine compares its low byte, $04)

    .db INSTR_SET_PPU
    .word $2311 ; PPU address
    .db "Level    "
    .db INSTR_SHOW_NUMBER
    .word WIN_LEVEL ; Data address

    .db INSTR_SET_PPU
    .word $2352 ; PPU address
    .db INSTR_PLAY_TIME

    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 240     ; 10 more seconds (600 frames) on the last screen before the summary
    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 120
    .db INSTR_FINISH

stats_done:
        jmp stats_done

calculate_play_time:
    ; divide frames at (TMP_ADDR) into hours
    ldx #2
-   txa
    tay
    lda (TMP_ADDR),y
    sta DIVIDEND,x
    lda hours_divisor,x
    sta DIVISOR,x
    dex
    bpl -
    jsr divide_24_bit
    lda DIVIDEND
    sta HOURS

    ; divide the remainder into minutes
    ldx #2
-   lda REMAINDER,x
    sta DIVIDEND,x
    lda minutes_divisor,x
    sta DIVISOR,x
    dex
    bpl -
    jsr divide_24_bit
    lda DIVIDEND
    sta MINUTES

    ; divide the remainder into seconds
    ; multiply seconds by 10 and divide by 601 for more accuracy
    ldx #2
-   lda REMAINDER,x
    sta MULTIPLICAND,x
    lda seconds_multiplier,x
    sta MULTIPLIER,x
    dex
    bpl -
    jsr multiply_16_bit
    ldx #2
-   lda PRODUCT,x
    sta DIVIDEND,x
    lda seconds_divisor,x
    sta DIVISOR,x
    dex
    bpl -
    jsr divide_24_bit
    lda DIVIDEND
    sta SECONDS

    ; the remainder is frames x 10 (range 0-600).
    ; if it's 256 or more, subtract 1, so 600 becomes 599 and the centiseconds stay under 100.
    ; values from 256 to 599 also drop by 1, which can show 1 centisecond less.
    lda REMAINDER+1
    beq +
    lda REMAINDER
    sec
    sbc #1
    sta REMAINDER
    lda REMAINDER+1
    sbc #0
    sta REMAINDER+1
    +
    ; divide by 6 to get centiseconds
    ldx #2
-   lda REMAINDER,x
    sta DIVIDEND,x
    lda frames_divisor,x
    sta DIVISOR,x
    dex
    bpl -
    jsr divide_24_bit
    lda DIVIDEND
    sta FRAMES
+   rts


multiply_16_bit:
    ; multiplicand is 16 bits, multiplier is 8 bits.
    ; this function will not work properly if the result is > 16 bits
    lda #0
    sta PRODUCT
    sta PRODUCT+1
    sta PRODUCT+2
    ldx MULTIPLIER
    beq +
    lda MULTIPLICAND
    sta PRODUCT
    lda MULTIPLICAND+1
    sta PRODUCT+1
    dex
    beq +
-   lda PRODUCT
    clc
    adc MULTIPLICAND
    sta PRODUCT
    lda PRODUCT+1
    adc MULTIPLICAND+1
    sta PRODUCT+1
    dex
    bne -
+   rts

divide_24_bit:
    ldx #24           ;repeat for each bit
    lda #0            ;preset remainder to 0
    sta REMAINDER
    sta REMAINDER+1
    sta REMAINDER+2

-divloop:
    asl DIVIDEND    ;dividend lb & hb*2, msb -> Carry
    rol DIVIDEND+1
    rol DIVIDEND+2
    rol REMAINDER    ;remainder lb & hb * 2 + msb from carry
    rol REMAINDER+1
    rol REMAINDER+2
    lda REMAINDER
    sec
    sbc DIVISOR    ;substract divisor to see if it fits in
    tay            ;lb result -> Y, for we may need it later
    lda REMAINDER+1
    sbc DIVISOR+1
    sta PZTEMP
    lda REMAINDER+2
    sbc DIVISOR+2
    bcc +skip   ;if carry=0 then divisor didn't fit in yet

    sta REMAINDER+2    ;else save substraction result as new remainder,
    lda PZTEMP
    sta REMAINDER+1
    sty REMAINDER
    inc DIVIDEND     ;and INCrement result cause divisor fit in 1 times

+skip:
    dex
    bne -divloop
    rts

hours_divisor:
    hex 28 4d 03 ; 216,360 - frames per hour
minutes_divisor:
    hex 16 0e 00 ;   3,606 - frames per minute
seconds_multiplier:
    hex 0a 00 00 ;      10
seconds_divisor:
    hex 59 02 00 ;     601 - 60.1 frames per second
frames_divisor:
    hex 06 00 00 ;       6

bin_to_bcd:
    lda #$00
    sta BCD_RESULT+0
    sta BCD_RESULT+1
    sta BCD_RESULT+2
    sta BCD_RESULT+3
    sta BCD_RESULT+4
    ldx #$10

-   asl BCD_INPUT+0
    rol BCD_INPUT+1
    ldy BCD_RESULT+0
    lda bin_table, y
    rol a
    sta BCD_RESULT+0
    ldy BCD_RESULT+1
    lda bin_table, y
    rol a
    sta BCD_RESULT+1
    ldy BCD_RESULT+2
    lda bin_table, y
    rol a
    sta BCD_RESULT+2
    ldy BCD_RESULT+3
    lda bin_table, y
    rol a
    sta BCD_RESULT+3
    rol BCD_RESULT+4
    dex
    bne -
    rts

clear_bcd_zeros:
    ldx #$05
    dex
-   lda BCD_RESULT,x
    bne +
    lda #$5f
    sta BCD_RESULT,x
    dex
    bne -
+   rts

bin_table:
   .db $00, $01, $02, $03, $04, $80, $81, $82, $83, $84

load_chr_bank_0:
    ; The credits NMI writes to the mapper too (the music hook), so keep it off while these five
    ; serial writes are in flight, or it would finish this write with its own bits.
    pha
    lda #$08        ; NMI off, same pattern tables as the credits ($88 with NMI on)
    sta PPUCTRL
    pla
    jsr +
    lda #$88        ; NMI back on
    sta PPUCTRL
    rts
+   sta $bfff
    lsr
    sta $bfff
    lsr
    sta $bfff
    lsr
    sta $bfff
    lsr
    sta $bfff
    rts

stats_palette:
    .hex 0f 30 0f 30
    .hex 0f 2a 0f 0f
    .hex 0f 10 0f 10
    .hex 0f 0f 27 27
summary_palette:
    .hex 0f 30 0f 30        ; BG pal 0: pure white (values)
    .hex 0f 21 0f 21        ; BG pal 1: sky blue (RUN/COMBAT/MAGIC/TIME SPENT labels & top dashes)
    .hex 0f 2a 0f 2a        ; BG pal 2: emerald green (JOURNEY item labels)
    .hex 0f 27 0f 27        ; BG pal 3: warm gold (headers, horizontal borders, checksum, PRESS A)
    .hex 0f 27 0f 27        ; Sprite pal 0: warm gold (vertical walls & col-13 corners -> 100% uniform gold!)

summary_attrs:
    .hex f5 f5 fd ff ff f7 f5 f5 ; rows  0- 3: sky dashes, gold checksum, gold RUN & TIME SPENT headers
    .hex 55 51 00 44 55 55 00 00 ; rows  4- 7: sky labels, white values
    .hex f5 f5 f0 74 55 55 00 00 ; rows  8-11: Bonks/Spells, gold RUN bot & COMBAT hdr
    .hex 55 55 00 c4 f5 f5 f0 f0 ; rows 12-15: sky/white COMBAT, gold TIME SPENT bot & JOURNEY hdr
    .hex 55 55 00 88 aa aa 00 00 ; rows 16-19: sky/white COMBAT, emerald JOURNEY labels + white times
    .hex 5f 5f 0f 8b aa aa 00 00 ; rows 20-23: gold COMBAT bot & MAGIC hdr, sky/white MAGIC, emerald JOURNEY
    .hex f5 f5 f0 f8 fa fa f0 f0 ; rows 24-27: Sleep/Return, Sword/Drop, gold bottom borders & PRESS A

init_ppu:
    ; A holds NMI_FLAGS & (NMI_INIT_PPU | NMI_INIT_SUM)
    and #NMI_INIT_SUM
    pha
    beq @pal_stats
    ldx #$10
    ldy #$14                ; 16 BG + 4 Sprite pal 0 bytes
    bne @pal_load
@pal_stats:
    ldx #$00
    ldy #$10
@pal_load:
    lda #$3f
    sta PPUADDR
    lda #$00
    sta PPUADDR
-   lda stats_palette, x
    sec
    sbc PAL_FADE
    bcs +
    lda #$0f                ; faded below black
+   sta PPUDATA
    inx
    dey
    bne -
    lda #$23
    sta PPUADDR
    lda #$c0
    sta PPUADDR
    pla
    bne @attr_sum
    ldx #$40
    lda #0
-   sta PPUDATA
    dex
    bne -
    rts
@attr_sum:
    ldx #0
-   lda summary_attrs, x
    sta PPUDATA
    inx
    cpx #56
    bne -
    lda #$0f                ; attr row 7 (tile rows 28-29): gold for PRESS A
    ldx #8
-   sta PPUDATA
    dex
    bne -
    rts
    

exp_reset: 

irq:
nmi:
    pha
    txa
    pha
    tya
    pha
    inc VBLANK

;     lda #$00
;     sta PPUSCROLL
;     sta PPUSCROLL
    inc FRAMECOUNT

    lda #$00
    sta PPUMASK     ; disable rendering

    lda DIRECT_PPU
    beq +
    jmp credits_music_update ; direct mode: the main thread owns the PPU, only the music runs
+
    lda NMI_FLAGS
    and #(NMI_INIT_PPU | NMI_INIT_SUM)
    beq +
    jsr init_ppu
+   lda #0
    sta NMI_FLAGS

    lda NEXT_TILE      ; load the next tile
    ldx PPUATTR_LEN    ; if this is non-zero, we're doing PPU Attributes
    bne +
    cmp #NMI_SKIP_TILE ; otherwise see if a tile is set
    beq ++
    ldx #1
+   lda PPU_POSITION+1
    sta PPUADDR
    lda PPU_POSITION
    sta PPUADDR
    lda NEXT_TILE
-   sta PPUDATA        ; write it to the PPU
    dex
    bne -
    stx PPUATTR_LEN
    lda #NMI_SKIP_TILE
    sta NEXT_TILE
++
    lda SUM_OAM_ON
    beq @no_oam
    lda #$00
    sta $2003
    lda #$07
    sta OAMDMA
@no_oam:
    lda #$20
    sta PPUADDR
    lda #$00
    sta PPUADDR
    lda SUM_OAM_ON
    beq @mask_bg
    lda #0          ; PPUADDR $20xx leaves fine-Y scroll at 2: zero it so the BG lines up with the wall sprites
    sta PPUSCROLL
    sta PPUSCROLL
    lda #%00011110  ; BG + Sprites (including leftmost 8px for col-0 gold border)
    bne @set_mask
@mask_bg:
    lda #%00001010  ; BG only (sprites off for expanded stats)
@set_mask:
    sta PPUMASK     ; enable rendering
credits_music_update:
    jsr famistudio_update
    pla
    tay
    pla
    tax
    pla
    rti

exp_wait_for_nmi:
    lda #$00
    sta VBLANK
-   lda VBLANK
    beq -
    rts

.include famistudio_conf.asm
.include famistudio_asm6.asm

spell_level_table:
    .db 0, 0, 0, 0, 0, 0, 0, 0, 0, 0

magic_key_row:
    .db 0

credits_code_end:

.org $c000
