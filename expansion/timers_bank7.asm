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
DL2_COL EQU 24          ; screen tile column: open space right of DL2 (columns 24-27; keeps DL2's 20-23 attr cell untouched)

; Far call from dl2_hit (bank_3_patch.asm) on the Dragonlord's 2nd form: the slot is claimed in dwr.c
; (dl2_damage_box). Adds the HP he actually lost to DL2_DMG, then draws the total.
dl2_count:
    lda $00
    cmp $e2
    bcc +
    lda $e2             ; overkill: count only the HP he had
+   clc
    adc DL2_DMG
    sta DL2_DMG
    bcc dl2_draw
    inc DL2_DMG+1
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

; Princess Coordinates (dwr.c princess_coordinates): once Gwaelin is home, standing still on the overworld opens
; a small box with the distance from Tantegel (N/S, E/W) (window 34) under the pop-up stats window. Far-called from
; the idle code at $CB39 (pc_open), bank 1's window size read for close (pc_close) and the value code stub (pc_value).
pc_ptr:
    hex 00 00           ; the pop-up stats window's data address; dwr.c writes it

; $AF48 (window size for close): A = position byte. Was sta $6009 : rts. Closing the pop-up stats window while the
; box shows also clears the box: its 3 rows sit right under the window, so the cleared area grows 3 rows.
pc_close:
    sta $6009
    lda $3e
    cmp pc_ptr
    bne +
    lda $3f
    cmp pc_ptr+1
    bne +
    jsr pc_show
    bcc +
    inc $6007
    inc $6007
    inc $6007
+   clc                 ; as the vanilla path left it (asl of the window id)
    lda $6009
    rts

; Far call from torch_hit (bank_3_patch.asm), A = torch or Fairy Water damage. Carry set on a crit, A kept.
; Same chance as the sword ($E624: and #mask, ora #$xx for Never, or cmp $c9 for AG/256), and on the Dragonlord only
; when the DL1 Crits or DL2 Crits flag lets the sword crit him.
torch_roll:
    pha
    lda $e0
    cmp #$26            ; Dragonlord, form 1: only when DL1 Crits cleared the sword's branch ($E61A = 0)
    bne +
    lda $e61a
    bne @no
+   lda $e0
    cmp #$27            ; Dragonlord, form 2: only when DL2 Crits cleared it ($E61E = 0)
    bne +
    lda $e61e
    bne @no
+   jsr $c55b           ; run the rng cycle routine
    lda $e624
    cmp #$29
    bne @ag
    lda $95
    and $e625           ; the sword's mask
    bne @no
    beq @yes
@ag:
    cmp #$c5            ; cmp $c9 ?
    bne @no             ; no: Crit Chance is Never
    lda $95
    cmp $c9
    bcs @no
@yes:
    pla
    sec
    rts
@no:
    pla
    clc
    rts

; X Search Spot (dwr.c x_search_spot): far-called from the bank 0 block draw hooks once the block's X ($42) is
; the spot's. Points $40/$41 at the marked block when Y, the map and Gwaelin match. dwr.c writes xs_y and xs_ent.
xs_far:
    lda $43
    cmp xs_y
    bne +
    lda MAP_INDEX
    cmp #1
    bne +
    lda $df
    and #$02
    beq +
    lda xs_ent
    sta $40
    lda xs_ent+1
    sta $41
+   rts
xs_y:
    hex 00
xs_ent:
    hex 00 00

; $CB39 (idle on the map, far call): opens the stats window as before, then the box when pc_show says so.
; $C6F0 reads its window number before it changes banks, so it can be called from here.
pc_open:
    jsr $c6f0
    hex 00              ; the pop-up stats window
    jsr pc_show
    bcc +
    jsr $c6f0
    hex 22              ; window 34, the box
+   rts

; Carry set when the box shows: on the overworld, not in a fight, Gwaelin returned.
pc_show:
    lda MAP_INDEX
    cmp #1
    bne +
    lda IN_BATTLE
    bne +
    lda $df
    and #$02
    beq +
    sec
    rts
+   clc
    rts

; Codes $9C (N/S row) and $9D (E/W row), changes X: fills the 6-tile print buffer ($64CA ones .. $64CF left) with the
; letter, then the distance from Tantegel, "N   12". At 0 the letter is blank. The bank 1 stub returns to the
; caller at $A37B, which prints the buffer.
pc_value:
    lda $64df
    and #1
    bne @x
    lda $3b
    sec
    sbc pc_ty
    ldx #$36            ; S
    bcs @abs
    eor #$ff
    adc #1              ; carry is clear: 0 - A
    ldx #$31            ; N
    bne @abs
@x: lda $3a
    sec
    sbc pc_tx
    ldx #$28            ; E
    bcs @abs
    eor #$ff
    adc #1
    ldx #$3a            ; W
@abs:
    cmp #0
    bne +
    ldx #$5f            ; at 0 no letter
+   stx $64cf
    ldx #$5f
    stx $64ce
    stx $64cd
    stx $64cc
    stx $64cb
    cmp #100
    bcc +
    sbc #100
    ldx #1
    stx $64cc
+   ldx #0
-   cmp #10
    bcc +
    sbc #10
    inx
    bne -
+   sta $64ca
    txa
    bne @t
    lda $64cc
    cmp #$5f
    beq @done           ; under 10: no tens digit
    lda #0
@t: sta $64cb
@done:
    lda #6
    sta $64e2
    rts

pc_tx:
    hex 00              ; Tantegel's overworld X and Y; dwr.c writes them
pc_ty:
    hex 00
