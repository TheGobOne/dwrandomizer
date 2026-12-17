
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
    lda #0
    sta DL2_DMG
    sta DL2_DMG+1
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
+   jmp torch_hit       ; yes, go to damage routine (with the crit roll)
++  jsr $c55b           ; run the rng cycle routine
    lda $95             ; load a random number
    and #$03            ; limit to 0-3
    clc
    adc #$06            ; add 6
    jmp torch_hit       ; jump to damage routine (with the crit roll)
+++ cmp #$05            ; Fairy Water
    bne +
    lda #$02
    jsr $e04b           ; remove the item from inventory
    jsr $c7c5           ; show the "sprinked fairy water" message
    hex 2a
    lda $e0
    cmp #$10            ; metal slime
    beq -
    jsr $c55b           ; vanilla fairy water damage ($e744): random 5-12
    lda $95
    and #$07
    clc
    adc #$05
    jmp torch_hit
+   jmp $e6fd           ; 4c fd e6

; A = damage. Rolls the hero's crit (same chance as the sword) and doubles the damage on a crit.
; Never on the Dragonlord, never when Crit Chance is Never.
torch_hit:
    pha
    lda $e0
    cmp #$26            ; Dragonlord, form 1
    beq torch_no_crit
    cmp #$27            ; Dragonlord, form 2
    beq torch_no_crit
    jsr $c55b           ; run the rng cycle routine
    lda $e624           ; the sword's crit check: and #mask, ora #$xx (never) or cmp $c9 (AG/256)
    cmp #$29
    bne torch_ag
    lda $95
    and $e625           ; the sword's mask
    bne torch_no_crit
    beq torch_crit
torch_ag:
    cmp #$c5            ; cmp $c9 ?
    bne torch_no_crit   ; no: Crit Chance is Never
    lda $95
    cmp $c9
    bcs torch_no_crit
torch_crit:
    lda #$88            ; same sound, counter and text as the sword's crit
    jsr inc_crit_ctr
    jsr $dbe4
    jsr $c7c5
    hex 04
    pla
    asl                 ; double damage
    jmp $e694
torch_no_crit:
    pla
    jmp $e694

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
    ; Called from the NMI at $FEE0 (was jsr $FDF4). The timers run from bank 7 (timers_bank7.asm): the NMI
    ; cannot use a BRK far call, so it maps the bank itself after $FDF4 resets MMC1, and never writes $6004.
    ; The NMI maps the main code's bank back from $6004 at $FEF0.
    jsr $fdf4
    lda #7
    jsr $ff96
    jmp TIMERS_BANK7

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

; Replaces lda $e2 : sec at $E95D, where the enemy's HP drops by $00. On the Dragonlord's 2nd form,
; adds the HP actually lost to DL2_DMG and shows the total at the top right of the screen.
; Returns A = enemy HP and carry set, as the replaced code did.
dl2_hit:
    lda $e0
    cmp #$27
    bne dl2_done
    lda $00
    cmp $e2
    bcc +
    lda $e2             ; overkill: count only the HP he had
+   clc
    adc DL2_DMG
    sta DL2_DMG
    bcc +
    inc DL2_DMG+1
+
dl2_far:
    brk                 ; far call to dl2_draw in bank 7; dwr.c writes the slot index (no slot: 3 nops)
    hex 00 77
dl2_done:
    lda $e2
    sec
    rts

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

