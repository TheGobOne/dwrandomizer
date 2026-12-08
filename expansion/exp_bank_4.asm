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
.ende

NMI_INIT_PPU       EQU %00010000
NMI_SKIP_TILE      EQU $f7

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
    lda (STATS_ADDR),y      ; load the monster index
    asl                     ; double it (2 bytes per monster; the index is below 40, so C stays clear)
    adc #$70                ; Add @$6670 to this number and store in the
    sta TMP_ADDR            ; temporary address variable
    lda #$66
    adc #00
    sta TMP_ADDR+1
    jsr inc_stats_addr      ; increment the stats script pointer

    ldx #2                  ; 3 columns, 80 bytes apart
-   txa
    pha                     ; keep the count: the BCD code uses X and Y
    jsr addr_to_bcd         ; convert the value at TMP_ADDR to a BCD
    jsr print_bcd           ; print the result to the screen
    pla
    tax
    dex
    bpl +
    jmp wipe_mon_ahead      ; no blank after the last column; clear 1 line ahead
+   jsr put_blank           ; print a blank space and move the cursor (keeps X)
    lda TMP_ADDR
    clc
    adc #80                 ; add 80 to the temporary address
    sta TMP_ADDR
    bcc -
    inc TMP_ADDR+1
    bcs -                   ; always: C is still 1

+next_instr:
    cmp #INSTR_PLAY_TIME
    bne +next_instr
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
    lda #<stats_data        ; we've reached the end of the script, so return
    sta STATS_ADDR          ; to the beginning
    lda #>stats_data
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
    jsr exp_wait_for_nmi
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

clear_body:                 ; wipes rows 6..27 ($20c0..$237f) to $5f and resets body attrs ($23d0..$23ff) to $00
    lda #$c0
    sta PPU_POSITION
    lda #$20
    sta PPU_POSITION+1
    ldx #11                 ; 11 chunks of 64 bytes = 704 bytes ($20c0..$237f)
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
    lda #$d0                ; reset attributes for rows 8..29 ($23d0..$23ff) to white ($00)
    sta PPU_POSITION
    lda #$23
    sta PPU_POSITION+1
    lda #$00
    sta NEXT_TILE
    lda #48
    sta PPUATTR_LEN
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
    jsr spell_order_lt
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

    ; --- draw the rows: learned spells vertically centered, rest blank ---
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
    jsr render_spell_row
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

render_hms:
    jsr calculate_play_time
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
    jsr slot_time_lt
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

    ; --- draw acquired items vertically centered, rest blank ---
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
    jsr render_item_row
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

restore_play_time:
    lda #<$6f00
    sta TMP_ADDR
    lda #>$6f00
    sta TMP_ADDR+1
    jmp calculate_play_time

; *** Time-in stats pages (by TheGobOne) ***
time_page_start:
    .db 0, 7
time_page_count:
    .db 7, 9
time_page_rows:
    ; Page 0: TIME SPENT (7 rows)
    .db 0, 1, 2, 3, 4, 5, 6
    ; Page 1: TIME IN DUNGEONS (9 rows; unwalked floors show 0:00:00)
    .db 7, 8, 9, 10, 11, 12, 13, 14, 4

time_names:
    .db "Overworld         " ; 0
    .db "Towns             " ; 1
    .db "Caves             " ; 2
    .db "Charlock          " ; 3
    .db "Hauksness         " ; 4
    .db "Battles           " ; 5
    .db "Dragonlord        " ; 6
    .db "Swamp Cave        " ; 7
    .db "Mountain Cave B1  " ; 8
    .db "Mountain Cave B2  " ; 9
    .db "Garin's Grave B1  " ; 10
    .db "Garin's Grave B2  " ; 11
    .db "Garin's Grave B3  " ; 12
    .db "Garin's Grave B4  " ; 13
    .db "Erdrick's Cave    " ; 14
    .db "Charlock 1F       " ; 15
    .db "Charlock B1       " ; 16
    .db "Charlock B2       " ; 17
    .db "Charlock B3       " ; 18
    .db "Charlock B4       " ; 19
    .db "Charlock B5       " ; 20
    .db "Charlock B6       " ; 21
    .db "Charlock Throne   " ; 22

render_time_row:
    sta CUR_SLOT
    ; NAME_PTR = time_names + CUR_SLOT * 18 (16-bit: idx*16 + idx*2)
    asl a
    sta NAME_PTR
    lda #0
    sta NAME_PTR+1
    lda NAME_PTR
    asl a
    asl a
    asl a
    rol NAME_PTR+1
    clc
    adc NAME_PTR
    sta NAME_PTR
    lda NAME_PTR+1
    adc #0
    sta NAME_PTR+1
    lda NAME_PTR
    clc
    adc #<time_names
    sta NAME_PTR
    lda NAME_PTR+1
    adc #>time_names
    sta NAME_PTR+1
    ldx #ITEM_NAME_WIDTH
    jsr print_name_x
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
    jsr render_time_row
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

credits_data:

    .db INSTR_SET_PPU
    .word $21aa ; PPU address
    .db INSTR_REPEAT_CHAR, 12, " "
    .db INSTR_SET_PPU
    .word $21ca ; PPU address
    .db INSTR_REPEAT_CHAR, 12, " "

    .db INSTR_WRITE_ZP, NMI_FLAGS, NMI_INIT_PPU
;     .db INSTR_LOAD_CHR, 1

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
    .word $21c9
    .db " DEVELOPED BY "
    .db INSTR_SET_PPU
    .word $2209
    .db "    MCGREW    "

    .db INSTR_WAIT, 240
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20e8
    .db "  CONTRIBUTORS  "

    .db INSTR_SET_PPU
    .word $2149
    .db "  gameboyf9   "
    .db INSTR_SET_PPU
    .word $2189
    .db "  CaitSith2   "
    .db INSTR_SET_PPU
    .word $21c9
    .db "     dvj      "
    .db INSTR_SET_PPU
    .word $2209
    .db "  bunder2015  "
    .db INSTR_SET_PPU
    .word $2249
    .db "    Dwedit    "
    .db INSTR_SET_PPU
    .word $2289
    .db "ArchfieldMonk "
    .db INSTR_SET_PPU
    .word $22c9
    .db "Crumps Brother"

    .db INSTR_WAIT, 240
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20e8
    .db "  SPRITE WORK   "
    .db INSTR_SET_PPU
    .word $2149
    .db "   Xarnax42   "
    .db INSTR_SET_PPU
    .word $2189
    .db "  Ryuseishin  "
    .db INSTR_SET_PPU
    .word $21c9
    .db "    mcgrew    "
    .db INSTR_SET_PPU
    .word $2209
    .db " MisterHomes  "
    .db INSTR_SET_PPU
    .word $2249
    .db " Invenerable  "
    .db INSTR_SET_PPU
    .word $2289
    .db " EdgeTalvaron "
    .db INSTR_SET_PPU
    .word $22c9
    .db "    shMike    "
    .db INSTR_SET_PPU
    .word $2309
    .db "  bunder2015  "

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
    .word $21c9
    .db " sillydabbit  "
    .db INSTR_SET_PPU
    .word $2249
    .db "  TIME SPENT  "
    .db INSTR_SET_PPU
    .word $2289
    .db "  TheGobOne   "

stats_data:
    .db INSTR_WAIT, 240
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20c2
    .db "MONSTER     FOUGHT  WON DIED"

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "Slime         "      ; /* 0 */
    .db INSTR_MON_STAT, 0

    .db INSTR_SET_PPU
    .word $2142 ; PPU address
    .db "Red Slime     "
    .db INSTR_MON_STAT, 1

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "Drakee        "
    .db INSTR_MON_STAT, 2

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "Ghost         "
    .db INSTR_MON_STAT, 3

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "Magician      "
    .db INSTR_MON_STAT, 4

    .db INSTR_SET_PPU
    .word $2242 ; PPU address
    .db "Magidrakee    "
    .db INSTR_MON_STAT, 5

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "Scorpion      "
    .db INSTR_MON_STAT, 6

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "Druin         "
    .db INSTR_MON_STAT, 7

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "Poltergeist   "
    .db INSTR_MON_STAT, 8

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "Droll         "
    .db INSTR_MON_STAT, 9

    .db INSTR_WAIT, 240
    .db INSTR_WIPE_TOP

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "Drakeema      "  ;  /* 10 */
    .db INSTR_MON_STAT, 10

    .db INSTR_SET_PPU
    .word $2142 ; PPU address
    .db "Skeleton      "
    .db INSTR_MON_STAT, 11

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "Warlock       "
    .db INSTR_MON_STAT, 12

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "Metal Scorpion"
    .db INSTR_MON_STAT, 13

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "Wolf          "
    .db INSTR_MON_STAT, 14

    .db INSTR_SET_PPU
    .word $2242 ; PPU address
    .db "Wraith        "
    .db INSTR_MON_STAT, 15

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "Metal Slime   "
    .db INSTR_MON_STAT, 16

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "Specter       "
    .db INSTR_MON_STAT, 17

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "Wolflord      "
    .db INSTR_MON_STAT, 18

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "Druinlord     "
    .db INSTR_MON_STAT, 19

    .db INSTR_WAIT, 240
    .db INSTR_WIPE_TOP

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "Drollmagi     "  ; /* 20 */
    .db INSTR_MON_STAT, 20

    .db INSTR_SET_PPU
    .word $2142 ; PPU address
    .db "Wyvern        "
    .db INSTR_MON_STAT, 21

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "Rogue Scorpion"
    .db INSTR_MON_STAT, 22

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "Wraith Knight "
    .db INSTR_MON_STAT, 23

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "Golem         "
    .db INSTR_MON_STAT, 24

    .db INSTR_SET_PPU
    .word $2242 ; PPU address
    .db "Goldman       "
    .db INSTR_MON_STAT, 25

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "Knight        "
    .db INSTR_MON_STAT, 26

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "Magiwyvern    "
    .db INSTR_MON_STAT, 27

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "Demon Knight  "
    .db INSTR_MON_STAT, 28

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "Werewolf      "
    .db INSTR_MON_STAT, 29

    .db INSTR_WAIT, 240
    .db INSTR_WIPE_TOP

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "Green Dragon  " ; /* 30 */
    .db INSTR_MON_STAT, 30

    .db INSTR_SET_PPU
    .word $2142 ; PPU address
    .db "Starwyvern    "
    .db INSTR_MON_STAT, 31

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "Wizard        "
    .db INSTR_MON_STAT, 32

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "Axe Knight    "
    .db INSTR_MON_STAT, 33

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "Blue Dragon   "
    .db INSTR_MON_STAT, 34

    .db INSTR_SET_PPU
    .word $2242 ; PPU address
    .db "Stoneman      "
    .db INSTR_MON_STAT, 35

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "Armored Knight"
    .db INSTR_MON_STAT, 36

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "Red Dragon    "
    .db INSTR_MON_STAT, 37

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "Dragonlord 1  "
    .db INSTR_MON_STAT, 38

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "Dragonlord 2  "
    .db INSTR_MON_STAT, 39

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
    .db INSTR_SPELL_TIMES
    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 120
    .db INSTR_CLEAR_BODY

    .db INSTR_SET_PPU
    .word $20c2 ; PPU address
    .db "TIME SPENT            TIME    "
    .db INSTR_TIME_PAGE, 0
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

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "HEAL     "
    .db INSTR_SHOW_NUMBER
    .word $665c ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2142
    .db "HURT     "
    .db INSTR_SHOW_NUMBER
    .word $665e ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "SLEEP    "
    .db INSTR_SHOW_NUMBER
    .word $6660 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "RADIANT  "
    .db INSTR_SHOW_NUMBER
    .word $6662 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "STOPSPELL"
    .db INSTR_SHOW_NUMBER
    .word $6664 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2242
    .db "OUTSIDE  "
    .db INSTR_SHOW_NUMBER
    .word $6666 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "RETURN   "
    .db INSTR_SHOW_NUMBER
    .word $6668 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "REPEL    "
    .db INSTR_SHOW_NUMBER
    .word $666a ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "HEALMORE "
    .db INSTR_SHOW_NUMBER
    .word $666c ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "HURTMORE "
    .db INSTR_SHOW_NUMBER
    .word $666e ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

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
    .db "Ambushes "
    .db INSTR_SHOW_NUMBER
    .word $663e ; Data address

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
    .hex 0f 31 0f 31
    .hex 0f 2a 0f 0f
    .hex 0f 10 0f 10
    .hex 0f 0f 27 27

; clear_screen:
;     lda #$00
;     sta PPUMASK     ; disable rendering
;     lda #$20
;     sta PPUADDR
;     lda #$00
;     sta PPUADDR
;     ldx #$c0
;     ldy #3
;     lda #$5f
; -   sta PPUDATA
;     dex
;     bpl -
;     dey
;     bpl -
;     lda #%00011010
;     rts

init_ppu:
    ; load the palette
    lda #$3f
    sta PPUADDR
    lda #$00
    sta PPUADDR
    ldx #$00
-   lda stats_palette, x
    sta PPUDATA
    inx
    cpx #$10
    bne -
    lda #$23
    sta PPUADDR
    ldx #$c0
    stx PPUADDR
    lda #0
-   sta PPUDATA
    inx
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

    lda NMI_FLAGS
    and #NMI_INIT_PPU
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
    lda #$20
    sta PPUADDR
    lda #$00
    sta PPUADDR
    lda #%00011010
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
