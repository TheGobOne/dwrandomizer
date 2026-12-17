; The frame timers, run from the NMI in bank 7 at a fixed address (count_frame in bank_3_patch.asm maps the
; bank and jumps here). Assembled on its own by tools/build_expansion.py into timers_bank7[] in expansion.c;
; dwr.c keeps the far-call routines clear of it. Ends with rts back to the NMI at $FEE3.
.include timers_ram.asm
.base TIMERS_BANK7
count_frame_b7:
    ldx MAP_INDEX  ; Start the timer once the map is no longer zero
    bne +
    lda $662c      ; continue counting if the timer is greater than zero.
    ora $662d
    ora $662e
    beq @done
+   inc $662c      ; increment the timer
    bne +
    inc $662d
    bne +
    inc $662e
+   lda TIMERS_FROZEN
    bne @done
    lda IN_BATTLE
    beq @field
    ldx #15        ; TIME_BATTLES
    cmp #2
    bne +
    ldx #18        ; TIME_DRAGONLORD
+   jsr inc_time_x
    lda $df        ; bit 7 = Hero asleep in battle
    bpl @idle_rst
    ldx #75        ; slot 25: Asleep in Battle
    jsr inc_time_x
    jmp @idle_rst
@field:
    ldx MAP_INDEX
    beq @idle_rst  ; title/continue screen: reset idle
    cpx #30
    bcs @chk_menu
    lda map_time_table,x
    bmi @chk_menu
    tax
    jsr inc_time_x
    cpx #21        ; < 21: Overworld(0), Towns(3), Hauksness(12)
    bcc @chk_menu
    ldx #6         ; 21..42: also increment Caves total
    cmp #45
    bcc +
    ldx #9         ; 45..66: also increment Charlock total
+   jsr inc_time_x
@chk_menu:
    lda $96        ; nonzero while field command/dialog/shop/inn menu is open
    beq @chk_idle
    ldx #69        ; slot 23: Menus
    jsr inc_time_x
    jmp @idle_rst
@chk_idle:
    lda $47        ; any controller button pressed?
    bne @idle_upd
    lda MAP_INDEX
    cmp IDLE_MAP
    bne @idle_upd
    lda X_POS
    cmp IDLE_X
    bne @idle_upd
    lda Y_POS
    cmp IDLE_Y
    bne @idle_upd
    lda IDLE_CNT
    cmp #60        ; 1-second grace period before counting as idling
    bcc @idle_inc
    ldx #72        ; slot 24: Idling
    jsr inc_time_x
@done:
    rts
@idle_inc:
    inc IDLE_CNT
    rts
@idle_upd:
    lda MAP_INDEX
    sta IDLE_MAP
    lda X_POS
    sta IDLE_X
    lda Y_POS
    sta IDLE_Y
@idle_rst:
    lda #0
    sta IDLE_CNT
    rts

inc_time_x:
    inc TIME_BASE,x
    bne +
    inc TIME_BASE+1,x
    bne +
    inc TIME_BASE+2,x
+   rts

; MAP_INDEX (0..29) -> byte offset from TIME_BASE, or $ff if excluded.
map_time_table:
    .db $ff,   0,  45,  12, $ff, $ff,  66,   3,   3,   3 ; 0..9  (OW, Charlock 1F, Hauksness, Throne, Towns)
    .db   3,   3, $ff, $ff, $ff,  48,  51,  54,  57,  60 ; 10..19 (Towns, Shrines, Charlock B1-B5)
    .db  63,  21,  24,  27,  30,  33,  36,  39,  42,  42 ; 20..29 (Charlock B6, Swamp, Mtn B1-B2, Garin's B1-B4, Erdrick's)

DL2_ROW EQU 12          ; screen tile row of "DMG", right of DL2; the total is on the row under it
DL2_COL EQU 23          ; screen tile column: the open space right of DL2 (columns 22-27)

; Far call from dl2_hit (bank_3_patch.asm): the slot is claimed in dwr.c (dl2_damage_box).
; Writes "DMG" and the total (4 digits) straight to the name table (no window), one tile per PPU buffer entry,
; so a column that crosses into the other name table still lands right. Each tile's attribute byte is set to
; palette 0 (the window colors), or the text can be the same color as the ground under it. $3C-$40 are scratch
; here: the enemy's turn that follows ($EB1B) runs the RNG, which overwrites them.
dl2_draw:
    lda DL2_DMG
    sta $3c
    lda DL2_DMG+1
    sta $3d
    jsr dl2_digits      ; 5 digit tiles at $AF-$B3, leading blanks
    lda $05             ; scroll X in tiles, plus 32 on the 2nd name table
    lsr
    lsr
    lsr
    ldx $06
    beq +
    ora #$20
+   sta $40
    lda #DL2_ROW
    jsr dl2_row
    ldy #0
-   lda dl2_label,y
    jsr dl2_put
    iny
    cpy #3
    bne -
    lda #DL2_ROW+1
    jsr dl2_row
    ldy #0
-   lda $b0,y           ; the last 4 digits
    jsr dl2_put
    iny
    cpy #4
    bne -
    rts

; A = screen row. Sets $3F:$3E = name table row * 32 and $3C = its attribute row ($C0 + (row / 4) * 8).
dl2_row:
    sta $3e
    lda $07             ; scroll Y
    lsr
    lsr
    lsr
    clc
    adc $3e
    cmp #30
    bcc +
    sbc #30
+   sta $3f
    and #$1c
    asl
    ora #$c0
    sta $3c
    lda #0
    sta $3e
    ldx #3
-   lsr $3f
    ror $3e
    dex
    bne -
    rts

; A = tile, Y = column from DL2_COL. Queues the tile and palette 0 for its attribute area. Keeps Y.
dl2_put:
    sta $08
    tya
    clc
    adc #DL2_COL
    adc $40
    and #$3f
    pha                 ; name table column, 0-63
    and #$1f
    ora $3e
    sta $0a
    pla
    pha
    jsr dl2_nt          ; $20 or $24
    ora $3f
    sta $0b
    jsr $c690           ; queue the tile; keeps Y
    pla
    pha
    and #$1f
    lsr
    lsr
    ora $3c
    sta $0a
    pla
    jsr dl2_nt
    ora #$03            ; $23C0 or $27C0
    sta $0b
    lda #0
    sta $08
    jmp $c690

dl2_nt:
    and #$20            ; 2nd name table: +$400
    lsr
    lsr
    lsr
    ora #$20
    rts

dl2_label:
    hex 27 30 2a        ; D M G

; The vanilla number-to-tiles routine at $C6C9 (cleared in DWR builds): $3C:$3D to 5 tiles at $AF-$B3.
dl2_digits:
    ldx #0
    lda #$5f
-   sta $af,x
    inx
    cpx #5
    bne -
    dex
-   lda #10
    sta $3e
    lda #0
    sta $3f
    jsr $c1f4           ; $3C:$3D / 10, remainder in $40
    lda $40
    sta $af,x
    dex
    lda $3c
    ora $3d
    bne -
    rts
