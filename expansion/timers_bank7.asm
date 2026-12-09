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

