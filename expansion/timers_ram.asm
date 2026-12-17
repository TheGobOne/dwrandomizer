; RAM the frame timers use. Shared by bank_0.asm and timers_bank7.asm.
TIME_BASE     EQU $6C00 ; 26 time-in counters, 3 bytes LE each ($6C00-$6C4D)
IN_BATTLE     EQU $6C4E ; 0=field, 1=normal battle, 2=Dragonlord
TIMERS_FROZEN EQU $6C4F ; nonzero once snapshot_timer freezes the run
IDLE_X        EQU $6C50 ; last hero X_POS seen by count_frame
IDLE_Y        EQU $6C51 ; last hero Y_POS seen by count_frame
IDLE_MAP      EQU $6C52 ; last MAP_INDEX seen by count_frame
IDLE_CNT      EQU $6C53 ; consecutive field frames stationary with no input (0..60)
DL2_DMG       EQU $6C54 ; damage dealt to the Dragonlord's 2nd form this fight, 2 bytes LE (reset at each fight start)
X_POS EQU $3A
Y_POS EQU $3B
MAP_INDEX EQU $45
TIMERS_BANK7  EQU $8040 ; the timers in bank 7 (timers_bank7.asm), right after the 32-slot far-call table
