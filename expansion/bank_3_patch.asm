
.org $c288

; Each entry is the routine's address minus 1: exec_expansion_sub pushes it and RTS adds the 1 back.

.word exp_start_dwr_credits-1  ;  0
.word exp_inc_counter-1        ;  2
.word exp_inc_enemy_death_ctr-1 ;  4
.word exp_count_win-1          ;  6
.word exp_count_encounter-1    ;  8
.word exp_inc_mon_counter-1    ; 10
.word exp_count_spell_use-1    ; 12
.word exp_load_last_bank-1     ; 14
.word exp_sort_inventory-1     ; 16
; .word exp_torch_in_battle      ; 18

start_dwr_credits:
    ldy #0
    beq exec_expansion_sub

inc_attack_ctr:
    brk
    hex 04 17
    lda #2
    bne exec_counter_sub    ; tail call, 2 bytes and 12 cycles less than jsr + rts

inc_crit_ctr:
    brk
    hex 04 17
    lda #4
    bne exec_counter_sub

inc_miss_ctr:
    brk
    hex 04 17
    lda #6
    bne exec_counter_sub

inc_dodge_ctr:
    brk
    hex 04 17
    lda #8
    bne exec_counter_sub

inc_bonk_ctr:
    brk
    hex 04 17
    lda #10
    bne exec_counter_sub

inc_death_ctr:
    brk
    hex 04 17
    lda #0
    beq exec_counter_sub    ; A is 0, so beq here

blocked_in_front:
    jsr do_dialog_lo  ; but was blocked in front
    hex f6
    lda #12
    bne exec_counter_sub

player_ambushed:
    jsr do_dialog_lo  ; attacked before ready
    hex e4
    lda #14

; The counter entries above set A to the counter and land here: Y = 2 picks exp_inc_counter.
exec_counter_sub:
    ldy #2
exec_expansion_sub:
    tax                 ; keep A in X: the bank switch keeps X, and no routine reads X on entry
    lda $c289,y         ; push the routine's address - 1, so the rts below goes there
    pha
    lda $c288,y
    pha
    lda $6004
    sta $7004
    lda #3
    jsr store_and_load_prg_bank
    txa
    rts

inc_enemy_death_ctr:
    brk
    hex 04 17
    lda #0
    sta IN_BATTLE
    ldy #4
    bne exec_expansion_sub

count_encounter:
    brk
    hex 04 17
    ldx #1
    lda CURRENT_TILE
    cmp #38
    bcc +
    inx
+   stx IN_BATTLE
    ldy #8
    jsr exec_expansion_sub
    jmp exp_load_last_bank

count_win:
    ldy #6
    jsr exec_expansion_sub
    jmp exp_load_last_bank

count_spell_use:
    ldy #12
    jsr exec_expansion_sub
    jmp $c6f0   ; show window

sort_inventory:
    sta ITEM_ADD_ID ; capture item id before b3_e01b shifts $3e
    jsr b3_e01b ; add the new item
    cpx #$04
    bne + 
    rts
+
sort_inv_record_hook:
    nop         ; patched by setup_expansion to 3-byte BRK far call
    nop
    nop
    ldy #16
    bne exec_expansion_sub

torch_in_battle:
;     ldy #18
;     bne exec_expansion_sub
    cmp #$04            ; is this a torch?
    bne +++             ; no, go to next check
    lda #$01
    jsr $e04b           ; remove the item from inventory
    jsr $c7c5           ; show the "hurled a torch" message
    hex 29
    lda $e0
    cmp #$10            ; are we fighting a metal slime?
    bne ++              ; no, go to higher damage
-   jsr $c55b           ; run the rng cycle routine
    lda $95             ; load a random number
    and #$01            ; limit to 0-1
    bne +               ; did we hit it?
    jmp $e658           ; A miss!
+   jmp $e694           ; yes, go to damage routine
++  jsr $c55b           ; run the rng cycle routine
    lda $95             ; load a random number
    and #$03            ; limit to 0-3
    clc
    adc #$06            ; add 6
    jmp $e694           ; jump to damage routine
+++ cmp #$05            ; Fairy Water
    bne +
    lda #$02
    jsr $e04b           ; remove the item from inventory
    jsr $c7c5           ; show the "sprinked fairy water" message
    hex 2a
    lda $e0
    cmp #$10            ; metal slime
    beq - 
    jmp $e744
+   jmp $e6fd           ; 4c fd e6

threes_company_check:
    jsr $c7cb ; Show dialogue (both paths print $A1, and $c7cb leaves $df alone)
    .db $a1   ; "I have some great ideas" or "Now take a long rest"
    lda $df   ; Load the status bits
    lsr       ; Are we carrying Gwaelin? (bit 0 to carry)
    bcc +     ; No, back to original code
    jmp $ccb8 ; Jump to the ending credits
+   rts

store_princess_item:
    sta $0e    ; Store the item Gwaelin took
    jmp $e04b  ; Continue on
cursed_princess_check:
    pha        ; Store register
    lda $0e    ; Load the item Gwaelin took
    cmp #$09   ; It is a cursed belt?
    bne +      ; No, keep playing
    jsr $c7cb  ; Yes, Display dialogue
    .db $a0    ; What a lovely corset
    jsr $dffa  ; Play the curse music
    jmp $ccb8  ; Jump to the ending
+   pla        ; Restore register and continue
    jmp $d433

scared_slimes:
    cmp $0100 ; Replace the code from $efba
    bcs +     ; Return, everything is fine
    lda $e0   ; Load the enemy type
    cmp #$10  ; Is it a metal slime?
    beq +
    clc       ; It's not, enemy doesn't run
+   rts

init_save_ram:
    sta $62e8,x
    sta $662c,x
    sta $672c,x
    sta $6c00,x
    rts

display_deaths:
    lda $64df
    bne +
    jmp $a8ba
+   lda #05
    sta $64e2
    lda $6630
    sta $1a
    lda $6631
    sta $1b
    lda #00
    sta $1c
    jsr $a753
    jmp $a764

count_frame:
    ldx MAP_INDEX  ; Start the timer once the map is no longer zero
    bne +
    lda $662c      ; continue counting if the timer is greater than zero.
    ora $662d
    ora $662e
    bne +
@done_top:
    jmp $fdf4
+   inc $662c      ; increment the timer
    bne +
    inc $662d
    bne +
    inc $662e
+   lda TIMERS_FROZEN
    bne @done_top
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
    jmp @done
@idle_inc:
    inc IDLE_CNT
    bne @done      ; always taken (1..60)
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
@done:
    jmp $fdf4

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

exit_battle:
    lda #0
    sta IN_BATTLE
    jmp $c6bb

snapshot_timer:
    ldx #2
-   lda $662c,x
    sta $6f00,x
    dex
    bpl -
    lda #1
    sta TIMERS_FROZEN
    lda $c7
    sta WIN_LEVEL
    lda #0
    sta WIN_LEVEL+1
    jmp do_dialog_hi

modify_run_rate:
    and #$7f       ; limit the value in reg A to 0-127
    sta $3e        ; save to $3E
    jsr $c55b      ; run the rng cycle routine
    lda RANDOM_H   ; load the random number
    and #$3f       ; limit to 0-63
    clc
    adc $3e        ; add to the previous number
    jmp $eec7

bank_3_patch_end:

.org $c4f5

.org $c4f5
    ; potentially unused data
.org $c529

.org $c6c9
    ; potentially unused data
.org $c6f0

.org $c7ec
    ; potentially unused data
.org $c9b5

.org $f232
    ; potentially unused data
.org $f35b

