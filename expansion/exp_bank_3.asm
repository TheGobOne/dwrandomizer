
.base $8000

exp_start_dwr_credits:
    lda #0          ; the NMI also writes the mapper, so keep it out of the switch
    sta PPUCTRL
    lda #$a9        ; lda
    sta $200
    lda #%00000010  ; Change banking mode
    sta $201
    ldx #$12
-   lda b3_fe09+3, x
    sta $202,x
    dex
    bpl -

    lda #$a9
    sta $215
    lda #5         ; load bank 5
    sta $216
    ldx #$15
-   lda b3_ff96, x
    sta $217,x
    dex
    bpl -
    lda #>(credit_start-1)
    pha
    lda #<(credit_start-1)
    pha
    jmp $200

exp_inc_enemy_death_ctr:
    lda CURRENT_TILE
    asl
    clc
    adc #160
    jsr exp_inc_mon_counter
    lda #0
    beq exp_inc_counter

exp_count_win:
    lda CURRENT_TILE
    asl
    clc
    adc #80
    bne exp_inc_mon_counter
exp_count_encounter:
    lda CURRENT_TILE
    asl
exp_inc_mon_counter:
    tax
    lda $6671,x
    ldy $6670,x
    jsr exp_at_cap
    bcs +
    inc $6670,x
    bne +
    inc $6671,x
+   rts

exp_at_cap:                ; A = high byte, Y = low byte; carry set if the counter is 9999 ($270F) or more
    cmp #$27
    bne +                  ; the carry from cmp already says higher or lower
    cpy #$0f
+   rts

exp_count_spell_use:
    lda SELECTED_ITEM
    asl
    clc
    adc #$2c
exp_inc_counter:           ; the end stats print 4 digits, so these stop at 9999 ($270F)
    tax
    lda $6631,x
    ldy $6630,x
    jsr exp_at_cap
    bcs ++
    inc $6630,x
    bne +
    inc $6631,x
+
++
exp_load_last_bank:
    lda $7004
    jmp store_and_load_prg_bank

exp_sort_inventory:
    ldx #$03
-   lda ITEMS,x
    and #$0f
    sta $a8,x
    lda ITEMS,x
    lsr a
    lsr a
    lsr a
    lsr a
    sta $ac,x
    lda #$00
    sta ITEMS,x
    dex
    bpl -
    lda #$00
--  ldx #$07
-   cmp $a8,x
    bcs +
    lda $a8,x
    stx $a7
+   dex
    bpl -
    cmp #$00
    beq +
    jsr b3_e01b ; add the next item
    ldx $a7
    lda #$00
    sta $a8,x
    beq --
+   jmp exp_load_last_bank
exp_bank_3_end:

.org $c000
