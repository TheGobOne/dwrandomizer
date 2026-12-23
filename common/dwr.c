
#include <setjmp.h>
#if defined(__MINGW64__)
/* mingw-w64 longjmp does an SEH unwind that crashes in -O2 builds; a NULL frame makes it a plain jump. */
#undef setjmp
#define setjmp(buf) _setjmp((buf), NULL)
#endif
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <assert.h>
#include <time.h>

#include "dwr.h"
#include "patch.h"
#include "chaos.h"
#include "map.h"
#include "dungeon_maps.h"
#include "stair_shuffle.h"
#include "chests.h"
#include "archipelago.h"
#include "challenge.h"
#include "crc64.h"
#include "custom_music.h"
#include "mt64.h"
#include "polyfit.h"
#include "base32.h"
#include "sprites.h"
#include "themes.h"
#include "expansion.h"
#include "credit_music.h"
#include "flute_music.h"
#include "spoiler.h"

#define LO(a) ((a) & 0xff)
#define HI(a) (((a) >> 8) & 0xff)

static int search_free_space(uint8_t *content, uint16_t start, uint16_t end, uint16_t n);

#ifdef DWR_LEDGER
/* Placement ledger (debug builds only: cmake -DDWR_LEDGER=ON). Every block search_free_space hands out is kept.
 * A new block over an old one that is still all $FF drops the old one (a probe, or a block given back); over one
 * with code in it, the old code ended in $FF and the new block takes that byte, so the build stops (#161, #172,
 * #178, #179). At the end, code that ends in $FF next to free $FF stops it too. */
static struct { uint16_t at, n; } ledger[1024];
static int ledger_count;

static BOOL ledger_blank(const uint8_t *content, int i)
{
    uint32_t a;

    for (a = ledger[i].at; a < (uint32_t)ledger[i].at + ledger[i].n; a++)
        if (content[a] != 0xff)
            return FALSE;
    return TRUE;
}

static void ledger_reset(void)
{
    ledger_count = 0;
}

static void ledger_take(const uint8_t *content, uint16_t at, uint16_t n)
{
    char why[112];
    int i;

    for (i = 0; i < ledger_count; i++) {
        if (at >= ledger[i].at + ledger[i].n || ledger[i].at >= at + n)
            continue;
        if (!ledger_blank(content, i)) {
            snprintf(why, sizeof(why), "Ledger: block $%04X+%u overlaps placed code at $%04X+%u.",
                    at, n, ledger[i].at, ledger[i].n);
            dwr_give_up(why);
        }
        ledger[i--] = ledger[--ledger_count];
    }
    if (ledger_count == (int)(sizeof(ledger) / sizeof(ledger[0])))
        dwr_give_up("Ledger: more than 1024 blocks.");
    ledger[ledger_count].at = at;
    ledger[ledger_count++].n = n;
}

static void ledger_check(const uint8_t *content)
{
    char why[112];
    int i;

    for (i = 0; i < ledger_count; i++) {
        uint32_t end = (uint32_t)ledger[i].at + ledger[i].n;

        if (!ledger_blank(content, i)) {
            if (end < 0x10000 && content[end - 1] == 0xff && content[end] == 0xff) {
                snprintf(why, sizeof(why), "Ledger: placed code at $%04X+%u ends in $FF next to free space.",
                        ledger[i].at, ledger[i].n);
                dwr_give_up(why);
            }
            if (ledger[i].at > 0 && content[ledger[i].at - 1] == 0xff && content[ledger[i].at] == 0xff) {
                snprintf(why, sizeof(why), "Ledger: placed code at $%04X+%u starts with $FF next to free space.",
                        ledger[i].at, ledger[i].n);
                dwr_give_up(why);
            }
        }
    }
}
#else
#define ledger_reset() ((void)0)
#define ledger_take(content, at, n) ((void)0)
#define ledger_check(content) ((void)0)
#endif
#ifdef DWR_LEDGER

/* The 1.8 release guardrail "a later pass re-checks what earlier passes built", as a debug build check: a layout
 * that breaks one of these stops the build, so a test over many seeds finds it. Players' builds skip it. */
static void layout_check(dw_rom *rom)
{
    char why[112];
    int i, k;

    for (i = 0; i < CHEST_COUNT; i++) {   /* DW1 tracks opened chests by (x, y) only, with (0, 0) as an empty slot */
        if (rom->chests[i].x == 0 && rom->chests[i].y == 0) {
            snprintf(why, sizeof(why), "Layout: chest %d is at (0, 0).", i);
            dwr_give_up(why);
        }
        for (k = i + 1; k < CHEST_COUNT; k++)
            if (rom->chests[i].x == rom->chests[k].x && rom->chests[i].y == rom->chests[k].y) {
                snprintf(why, sizeof(why), "Layout: chests %d and %d share (%d, %d).", i, k, rom->chests[i].x, rom->chests[i].y);
                dwr_give_up(why);
            }
    }
    for (i = SLIME; i <= RED_DRAGON; i++)   /* the Repel check reads this copy of the strengths */
        if (rom->repel_table[i] != rom->enemies[i].str) {
            snprintf(why, sizeof(why), "Layout: repel_table[%d] is %d, the enemy's strength is %d.", i, rom->repel_table[i], rom->enemies[i].str);
            dwr_give_up(why);
        }
    for (i = 0; i < 51; i++) {   /* a warp that lands in a cave floor or leaves one stands on a stairs tile */
        const dw_warp *ends[2] = { &rom->map.warps_from[i], &rom->map.warps_to[i] };

        for (k = 0; k < 2; k++) {
            dw_dungeon_tile t;

            if (ends[k]->map < CHARLOCK_CAVE_1 || ends[k]->map > ERDRICKS_CAVE_2)
                continue;
            t = get_dungeon_tile(rom, (dw_map_index)ends[k]->map, ends[k]->x, ends[k]->y);
            if (t != DUNGEON_TILE_STAIRS_UP && t != DUNGEON_TILE_STAIRS_DOWN) {
                snprintf(why, sizeof(why), "Layout: warp %d %s (map %d, %d, %d) is not on stairs.", i, k ? "to" : "from",
                        ends[k]->map, ends[k]->x, ends[k]->y);
                dwr_give_up(why);
            }
        }
    }
    if (RANDOM_ENEMY_STATS(rom) && NORMALIZED_XP_GOLD(rom))   /* the weak monster chaos_zones() leaves keeps its XP cap */
        for (i = SLIME; i <= RED_DRAGON; i++)
            if (rom->enemies[i].rank == 1.0f && rom->enemies[i].xp > (uint16_t)polyfit(25, &mon_xp_fac)) {
                snprintf(why, sizeof(why), "Layout: the weak enemy %d pays %d XP, above its cap.", i, rom->enemies[i].xp);
                dwr_give_up(why);
            }
    for (i = CHARLOCK; i <= ERDRICKS_CAVE_2; i++) {   /* a stairs tile some warp leaves from or lands on (the game also takes a warp backwards), or it shows "Thou hast found a bug" */
        const BOOL cave = i >= CHARLOCK_CAVE_1;
        int x, y;

        for (y = 0; y <= rom->map.meta[i].height; y++)
            for (x = 0; x <= rom->map.meta[i].width; x++) {
                const int t = get_dungeon_tile(rom, (dw_map_index)i, (uint8_t)x, (uint8_t)y);

                if (cave ? (t != DUNGEON_TILE_STAIRS_UP && t != DUNGEON_TILE_STAIRS_DOWN) :
                        (t != TOWN_TILE_STAIRS_UP && t != TOWN_TILE_STAIRS_DOWN))
                    continue;
                for (k = 0; k < 51; k++)
                    if ((rom->map.warps_from[k].map == i && rom->map.warps_from[k].x == x && rom->map.warps_from[k].y == y) ||
                            (rom->map.warps_to[k].map == i && rom->map.warps_to[k].x == x && rom->map.warps_to[k].y == y))
                        break;
                if (k == 51) {
                    snprintf(why, sizeof(why), "Layout: the stairs at map %d, %d, %d have no warp.", i, x, y);
                    dwr_give_up(why);
                }
            }
    }
}
#else
#define layout_check(rom) ((void)0)
#endif
static int search_free_space_raw(uint8_t *content, uint16_t start, uint16_t end, uint16_t n);

/* The [ and ] are actually opening/closing quotes. The / is .'. = is .. */
const char alphabet[] = "0123456789abcdefghijklmnopqrstuvwxyz"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ[]'*>_:=_.,-_?!;)(``/'___________ \n";

const char title_alphabet[] = "0123456789__________________________"
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ__________________________________!.c-     ";

/**
 * Returns the version number. Mosltly for use with emscripten.
 *
 * @return The version number
 */
const char *version()
{
    return VERSION;
}

/* Where the fixed-bank free space search starts, so the site's "ROM left" count matches the build. */
int free_start(void)
{
    return FIXED_FREE_START;
}

/**
 * A function to be passed to qsort for sorting uint8_t arrays
 *
 * @param a The first item to compare
 * @param b The second item to compare
 * @return An integer indicating the relationship between the 2 numbers. 0
 *      indicates equality, a negative number indicates b > a, and a positive
 *      number indicates b < a
 */
static int compare(const void *a, const void *b)
{
    return *(uint8_t*)a - *(uint8_t*)b;
}


/* Flag codes use A-Z and 2-7, and are 40, 42, 44 or 45 characters. Anything else would decode as zero
 * bits or part of a byte and silently change the flags, so refuse it with a message. */
BOOL dwr_flags_valid(const char *flags)
{
    const char *c;

    for (c = flags; *c; c++) {
        if (!((*c >= 'A' && *c <= 'Z') || (*c >= '2' && *c <= '7'))) {
            fprintf(stderr, "Flags may only use the letters A to Z and the digits 2 to 7; '%c' is not one.\n", *c);
            return FALSE;
        }
    }
    if (strlen(flags) != 40 && strlen(flags) != 42 && strlen(flags) != 44 && strlen(flags) != 45) {
        fprintf(stderr, "Flags must be 40, 42, 44 or 45 characters; '%s' is %d.\n", flags, (int)strlen(flags));
        return FALSE;
    }
    return TRUE;
}

void dwr_decode_flags(const char *code, uint8_t raw[28])
{
    unsigned char text[46] = {0};
    uint8_t out[32] = {0};

    strncpy((char *)text, code, 45);
    base32_decode(text, out);
    memcpy(raw, out, 28);
}

/**
 * Sets dropdown values no option uses to the option's normal setting, the same as the site does, so a
 * hand-made code builds the same ROM and shows the same code in both. Build Options 5 was a REMIX value
 * that is gone.
 *
 * @param raw The 27 decoded flag bytes (28 with the spare byte)
 * @return TRUE when an unknown value was changed. Free Charlock also forces No Armor and No Sword in Charlock on;
 *         that changes bytes without returning TRUE, so compare the bytes to see it.
 */
BOOL dwr_normalize_flags(uint8_t raw[28])
{
    BOOL odd = FALSE;
    const uint8_t biome = raw[2] & 0x33;

    if ((raw[27] & 0xc0) == 0xc0) {   /* No Sword in Charlock: both bits is no site value, so it is on */
        raw[27] = (uint8_t)((raw[27] & ~0xc0) | 0x40);
        odd = TRUE;
    }
    if (raw[11] & 0x02) {   /* Free Charlock turns No Armor and No Sword on and clears flags it cannot work with */
        raw[10] = (uint8_t)((raw[10] & ~0x30) | 0x10);   /* No Armor in Charlock */
        raw[27] = (uint8_t)((raw[27] & ~0xc0) | 0x40);   /* No Sword in Charlock */
        raw[7]  &= (uint8_t)~0x03;                        /* Short Charlock */
        raw[10] &= (uint8_t)~0xc0;                        /* Easy Charlock */
        raw[8]  &= (uint8_t)~0x0f;                        /* Cursed Princess, Three's Company */
        raw[16] &= (uint8_t)~0x0c;                        /* Disguised Dragonlord */
        raw[20] &= (uint8_t)~0xc0;                        /* Radish Finish */
    }
    if (raw[27] & ~FLAGS_27_USED) {   /* the 45th letter's spare bit: no option uses it */
        raw[27] &= FLAGS_27_USED;
        odd = TRUE;
    }
    if ((raw[13] & 0x0c) == 0x0c) {   /* Summer Sale: both bits is no site value; the game reads it as Random */
        raw[13] = (uint8_t)((raw[13] & ~0x0c) | 0x08);
        odd = TRUE;
    }
    if (((raw[24] & 0x1c) >> 2) >= 5) {   /* Build Options */
        raw[24] &= (uint8_t)~0x1c;
        odd = TRUE;
    }
    if (((raw[21] & 0xe0) >> 5) == 5 || ((raw[21] & 0xe0) >> 5) == 6) {   /* Run Mechanics */
        raw[21] &= (uint8_t)~0xe0;
        odd = TRUE;
    }
    if (raw[21] & 0xe0) {   /* Easy Charlock only works with Vanilla Run Mechanics */
        raw[10] &= (uint8_t)~0xc0;
    }
    if (((raw[21] & 0x1c) >> 2) >= 6) {   /* Gold Chest: 500-755 G */
        raw[21] &= (uint8_t)~0x1c;
        odd = TRUE;
    }
    if ((raw[13] & 0x30) == 0x30) {   /* Leveling Speed */
        raw[13] &= (uint8_t)~0x30;
        odd = TRUE;
    }
    if ((raw[17] & 0x70) == 0x70) {   /* Crit Chance: Vanilla (1/32) */
        raw[17] = (uint8_t)((raw[17] & ~0x70) | 0x10);
        odd = TRUE;
    }
    if (raw[25] >= BIOME_COUNT && raw[25] != 0xff) {
        raw[25] = 0;
        odd = TRUE;
    }
    if (raw[25] && (raw[2] & 0x33)) {   /* byte 25 names the biome, so byte 2's biome bits are left over (the site clears them) */
        raw[2] &= (uint8_t)~0x33;
        odd = TRUE;
    }
    if (!raw[25] && biome != 0x00 && biome != 0x01 && biome != 0x10 && biome != 0x11 && biome != 0x22) {
        raw[2] &= (uint8_t)~0x33;
        odd = TRUE;
    }
    if (!raw[25] && biome == 0x22 && (raw[0] & 0x03)) {
        /* The old 40-letter Random (first 4 biomes): read it as Random over every biome, as the site does. */
        raw[2] &= (uint8_t)~0x33;
        raw[25] = 0xff;
    }
    if ((raw[26] & 0x0c) == 0x0c) {   /* Z2 shuffle: no 4th mode */
        raw[26] &= (uint8_t)~0x0c;
        odd = TRUE;
    }
    if ((raw[0] & 0x03) && (raw[26] & 0x0e)) {   /* shuffle and Lock Tantegel need the Zelda II or vanilla map, not Random Map */
        raw[26] &= (uint8_t)~0x0e;
        odd = TRUE;
    }
    if ((raw[26] & 0x02) && !(raw[26] & 0x10) && (raw[26] & 0x0c) == 0x04) {   /* Lite keeps Tantegel on Vanilla */
        raw[26] &= (uint8_t)~0x02;
        odd = TRUE;
    }
    if ((raw[26] & 0x02) && !(raw[26] & 0x0c)) {   /* Lock Tantegel does nothing without a shuffle */
        raw[26] &= (uint8_t)~0x02;
        odd = TRUE;
    }
    if ((raw[26] & 0x10) && (raw[0] & 0x03)) {   /* the Z2 map cannot go with Random Map, on or Random */
        raw[26] &= (uint8_t)~0x1e;
        odd = TRUE;
    }
    if (raw[26] & 0x10) {   /* Big Swamp is off on the Zelda II map (matches the site) */
        raw[10] &= (uint8_t)~0x03;
    }
    if (!(raw[0] & 0x03)) {   /* Generated Size and Biome only apply with Generated Map on or Random */
        raw[13] &= (uint8_t)~0xc0;
        raw[2]  &= (uint8_t)~0x33;
        raw[25]  = 0;
    }
    return odd;
}

/**
 * Updates the "maybe" flags to be either on or off
 *
 */
static void update_flags(dw_rom *rom)
{
    size_t i;
    const uint8_t safe_start = rom->flags[8] & 0x20;

    if (dwr_normalize_flags(rom->flags))
        printf("Some flag values are not recognized, so those options use their normal setting.\n");
    {
        /* Snapshot post-normalization flags before tristates roll, (dwr_normalize_flags already cleared the ones Free Charlock and Run Mechanics force off). */
        uint8_t typed[28];
        memcpy(typed, rom->flags, 28);
        spoiler_set_typed_flags(typed);
    }
    const uint8_t free_charlock_flag = rom->flags[11] & 0x02;
    const uint8_t auto_return_flag = rom->flags[3] & 0x02;
    const uint8_t responsive_flag = rom->flags[6] & 0x02;

    /* As the high half of a pair this bit would read as "maybe" for Key & Herb. */
    rom->flags[8] &= ~0x20;
    /* The same goes for these: as the high half of a pair they would turn the low half into a maybe flag. */
    rom->flags[11] &= ~0x02;
    rom->flags[3] &= ~0x02;
    rom->flags[6] &= ~0x02;
    /* mcgrew's last 2 bytes do not contain maybe flags. */
    /* flags[12] holds the Run Bank cap, not maybe flags. */
    /* This also resolves Biome "Random" ($22 in byte 2 on the site) into one of the four biomes. */
    for (i=0; i < 12; i++) {
        rom->flags[i] |= (rom->flags[i] >> 1) & 0x55 & mt_rand(0, 0xff);
        rom->flags[i] &= 0x55;
    }
    /* No Sword in Charlock is a pair in byte 27 (0x40 on, 0x80 maybe; 0xc0 became 0x40 in dwr_normalize_flags),
     * outside the loop above. */
    if ((rom->flags[27] & 0xc0) == 0x80)
        rom->flags[27] = (uint8_t)((rom->flags[27] & ~0xc0) | (mt_rand(0, 1) << 6));
    rom->flags[8] |= safe_start;
    rom->flags[11] |= free_charlock_flag;
    rom->flags[3] |= auto_return_flag;
    rom->flags[6] |= responsive_flag;
    /* Free Charlock cannot go with these: Short Charlock, Easy Charlock (exclusive), and Three's Company, Cursed Princess,
     * Radish Finish and Disguised Dragonlord, which depend on the Dragonlord and the ending he gives.
     * Open Charlock is fine beside it. (No Armor and No Sword in Charlock are forced on in dwr_normalize_flags.) */
    if (RANDOM_MAP(rom) && RANDOM_MAP_SIZE(rom) == 0xc0) {
        rom->flags[13] &= 0x3f;
        rom->flags[13] |= mt_rand(0, 2) << 6;
    }

    // Tristates / "One of the above"s  group of 5's #         same       bitmask  nbOptions-1  back to bitmask   --   all but bitmask
    if(INN_IN_CHARLOCK(rom) == 2)       rom->flags[15] = (rom->flags[15] | 0xc0) & ((mt_rand(0, 1) << 6) | 0x3f);
    if(ONLY_HEALMORE(rom) == 2)         rom->flags[15] = (rom->flags[15] | 0x30) & ((mt_rand(0, 1) << 4) | 0xcf);
    if(SHUFFLE_INN_PRICES(rom) == 3)    rom->flags[15] = (rom->flags[15] | 0x0c) & ((mt_rand(0, 2) << 2) | 0xf3);
    if(SHUFFLE_KEY_PRICES(rom) == 3)    rom->flags[15] = (rom->flags[15] | 0x03) & ((mt_rand(0, 2)     ) | 0xfc);
    if(SHUFFLE_VENDORS(rom) == 2)       rom->flags[16] = (rom->flags[16] | 0xc0) & ((mt_rand(0, 1) << 6) | 0x3f);
    if(DISGUISED_DRAGONLORD(rom) == 2)  rom->flags[16] = (rom->flags[16] | 0x0c) & ((mt_rand(0, 1) << 2) | 0xf3);
    if(DISGUISED_DRAGONLORD(rom) == 3)  rom->flags[16] = (rom->flags[16] & 0xf3) | 0x04; /* only hand-made codes; same as on */
    if(MAGIC_HERBS(rom) == 2)           rom->flags[16] = (rom->flags[16] | 0x03) & ((mt_rand(0, 1)     ) | 0xfc);
    if(CRIT_DL1(rom) == 2)              rom->flags[17] = (rom->flags[17] | 0x0c) & ((mt_rand(0, 1) << 2) | 0xf3);
    if(CRIT_DL2(rom) == 2)              rom->flags[17] = (rom->flags[17] | 0x03) & ((mt_rand(0, 1)     ) | 0xfc);
    if(CRIT_CHANCE(rom) == 6)           rom->flags[17] = (rom->flags[17] | 0x70) & ((mt_rand(0, 5) << 4) | 0x8f);
    if(DAMAGE_BONKS(rom) == 7)          rom->flags[18] = (rom->flags[18] | 0xe0) & ((mt_rand(0, 6) << 5) | 0x1f);
    if(DISCARDABLE_FLUTE(rom) == 2)     rom->flags[18] = (rom->flags[18] | 0x18) & ((mt_rand(0, 1) << 3) | 0xe7);
    if(FORMIDABLE_FLUTE(rom) == 3)      rom->flags[18] = (rom->flags[18] | 0x06) & ((mt_rand(0, 2) << 1) | 0xf9);
    if(RETURN_ESCAPES(rom) == 2)        rom->flags[19] = (rom->flags[19] | 0xc0) & ((mt_rand(0, 1) << 6) | 0x3f);
    if(WARP_WHISTLE(rom) == 2)          rom->flags[19] = (rom->flags[19] | 0x30) & ((mt_rand(0, 1) << 4) | 0xcf);
    if(LEVELUP_REFILL(rom) == 2)        rom->flags[19] = (rom->flags[19] | 0x0c) & ((mt_rand(0, 1) << 2) | 0xf3);
    if(MAX_KEYS(rom) == 2)              rom->flags[19] = (rom->flags[19] | 0x03) & ((mt_rand(0, 1)     ) | 0xfc);
    if(RADISH_FINISH(rom) == 2)         rom->flags[20] = (rom->flags[20] | 0xc0) & ((mt_rand(0, 1) << 6) | 0x3f);
    if(UNBREAKABLE_KEYS(rom) == 2)      rom->flags[20] = (rom->flags[20] | 0x0c) & ((mt_rand(0, 1) << 2) | 0xf3);
    if(ASCETIC_KING(rom) == 2)          rom->flags[20] = (rom->flags[20] | 0x03) & ((mt_rand(0, 1)     ) | 0xfc);
    if(DWX_RUN_MECHANICS(rom) == 7)     rom->flags[21] = (rom->flags[21] | 0xe0) & ((mt_rand(0, 4) << 5) | 0x1f);
    if(CHEST_GOLD_AMOUNT(rom) == 5)     rom->flags[21] = (rom->flags[21] | 0x1c) & ((mt_rand(0, 4) << 2) | 0xe3);
    if(RANDOM_PRINCESS_LOC(rom) == 2)   rom->flags[21] = (rom->flags[21] | 0x03) & ((mt_rand(0, 1)     ) | 0xfc);
    if(NORMALIZED_XP_GOLD(rom) == 2)    rom->flags[22] = (rom->flags[22] | 0x06) & ((mt_rand(0, 1) << 1) | 0xf9);
    if(RETURN_TO_ZOOM(rom) == 2)        rom->flags[23] = (rom->flags[23] | 0xc0) & ((mt_rand(0, 1) << 6) | 0x3f);
    if(HURTMORE_DOORS(rom) == 2)        rom->flags[23] = (rom->flags[23] | 0x30) & ((mt_rand(0, 1) << 4) | 0xcf);
    if(MAX_HERBS(rom) == 2)             rom->flags[23] = (rom->flags[23] | 0x0c) & ((mt_rand(0, 1) << 2) | 0xf3);
    if(RANDOM_SPELL_COSTS(rom) == 2)    rom->flags[23] = (rom->flags[23] | 0x03) & ((mt_rand(0, 1)     ) | 0xfc);
    if(MASK_OW_LOCATIONS(rom) == 2)     rom->flags[24] = (rom->flags[24] | 0x60) & ((mt_rand(0, 1) << 5) | 0x9f);
    if(BUILD_OPTIONS(rom) == 4)         rom->flags[24] = (rom->flags[24] | 0x1c) & ((mt_rand(0, 3) << 2) | 0xe3);
    if(RANDOM_TOWN_ENTRANCES(rom) == 2) rom->flags[24] = (rom->flags[24] | 0x03) & ((mt_rand(0, 1)     ) | 0xfc);

    /* Byte 25 is the biome number for biomes past the first four. BIOME_RANDOM picks any biome. */
    rom->flags[26] &= FLAGS_26_USED;   /* the other bits of byte 26 are unused */
    rom->flags[27] &= FLAGS_27_USED;
    if (QUICK_SPELL_SWAP(rom) && !QUICK_SPELL(rom)) {
        rom->flags[26] &= 0x7f;
        printf("Swap Quick Spell needs Quick Spell, so it is ignored.\n");
    }
    if (rom->flags[25] == BIOME_RANDOM && !RANDOM_MAP(rom)) {
        /* No map is generated, so there is no biome to pick. Drawing a random number here would change the rest
         * of the seed, and the site drops the biome from such a code, so the same code built two ROMs. */
        rom->flags[25] = 0;
        rom->flags[2] &= (uint8_t)~0x33;
        printf("Biome needs Generated Map, so it is ignored.\n");
    } else if (rom->flags[25] == BIOME_RANDOM) {
        uint8_t b = (uint8_t)mt_rand(0, BIOME_COUNT - 1);
        rom->flags[25] = 0;
        rom->flags[2] &= (uint8_t)~0x33;
        if (b < 4)
            rom->flags[2] |= (uint8_t)(((b & 2) << 3) | (b & 1));
        else
            rom->flags[25] = b;
    } else if (rom->flags[25] >= BIOME_COUNT) {
        rom->flags[25] = 0;   /* a biome this version does not have */
    }
    if (!RANDOM_MAP(rom) && BIOME(rom))
        printf("Biome needs Generated Map, so it is ignored.\n");
}

/**
 * Initializes the dw_rom struct
 *
 * @param rom An uninitialized dw_rom
 * @param input_file The file to read the rom data from
 * @param flags The flags received from the user.
 * @return A boolean indicating whether initialization was sucessful
 */
static BOOL dwr_init(dw_rom *rom, const char *input_file, char *flags)
{
    FILE *input;
    int read;

    rom->header = malloc(ROM_SIZE);
    memset(rom->header, 0xff, ROM_SIZE);
    rom->expansion = (uint8_t*)malloc(EXPANSION_SIZE);
    memset(rom->expansion, 0xff, EXPANSION_SIZE);

    input = fopen(input_file, "rb");
    if (!input) {
        fprintf(stderr, "Unable to open ROM file '%s'\n", input_file);
        free(rom->header);
        free(rom->expansion);
        return FALSE;
    }
    read = fread(rom->header, 1, ROM_SIZE, input);
    if (read < ROM_SIZE) {
        fprintf(stderr, "File '%s' is too small and may be corrupt, aborting.\n",
                input_file);
        fclose(input);
        free(rom->header);
        free(rom->expansion);
        return FALSE;
    }
    fclose(input);
    /* The right kind of file: an iNES ROM with four program banks and the vanilla
     * warp table start ($F3C8, the same in PRG0 and PRG1). */
    if (memcmp(rom->header, "NES\x1a", 4) || rom->header[4] != 4 ||
            memcmp(&rom->header[0x10 + 0xf3c8], "\x01\x02\x02\x01\x51\x01", 6)) {
        fprintf(stderr, "File '%s' is not a Dragon Warrior ROM, aborting.\n", input_file);
        free(rom->header);
        free(rom->expansion);
        return FALSE;
    }

    if (!dwr_flags_valid(flags)) {
        free(rom->header);
        free(rom->expansion);
        return FALSE;
    }
    rom->content = &rom->header[0x10];
    strncpy((char *)rom->flags_encoded, flags, 45);
    rom->flags_encoded[45] = '\0'; /* Make sure it's null terminated */
    rom->map.flags = rom->flags;
    dwr_decode_flags((const char *)rom->flags_encoded, rom->flags);

    update_flags(rom);

    rom->map.chest_access = rom->chest_access;
    /* subtract 0x9d5d from these pointers */
    rom->map.pointers = (uint16_t*)&rom->content[0x2653];
    rom->map.encoded = &rom->content[0x1d5d];
    rom->map.meta = (dw_map_meta*)&rom->content[0x1a];
    rom->map.warps_from = (dw_warp*)&rom->content[0xf3c8];
    rom->map.warps_to   = (dw_warp*)&rom->content[0xf461];
    rom->map.warp_facing = &rom->content[0x1914];   /* $9914 in bank 0: the way the hero faces after each warp */
    rom->map.love_calc = (dw_love_calc*)&rom->content[0xdf3b];
    rom->map.return_point = (dw_return_point*)&rom->content[0xdb01];
    rom->map.rainbow_drop = (dw_rainbow_drop*)&rom->content[0xde8b];
    rom->map.rainbow_bridge = (dw_rainbow_drop*)&rom->content[0x2c3b];
    rom->stats = (dw_stats*)&rom->content[0x60cd];
    rom->mp_reqs = &rom->content[0x1d53];
    rom->xp_reqs = (uint16_t*)&rom->content[0xf35b];
    rom->enemies = (dw_enemy*)&rom->content[0x5e4b];
    rom->zones = &rom->content[0xf54f];
    rom->zone_layout = &rom->content[0xf522];
    rom->chests = (dw_chest*)&rom->content[0x5dcd];
    rom->spike_table = (dwr_spike_table*)&rom->content[0xcd7a];
    rom->search_table = (dwr_search_table*)&rom->content[0xe136];
    rom->repel_table = &rom->content[0xf4fa];
    rom->weapon_shops = &rom->content[0x1991];
    rom->weapon_prices = (uint16_t*)&rom->content[0x1947];
    rom->weapon_price_display = (uint16_t*)&rom->content[0x7e10];
    rom->music = &rom->content[0x31af];
    rom->title_text = &rom->content[0x3f26];
    rom->princess_map = SWAMP_CAVE;

    map_decode(&rom->map);
    return TRUE;
}

/**
 * Converts an ASCII string into one suitable for use in-game
 *
 * @param string The string to be converted.
 * @return The number of characters converted.
 */
size_t ascii2dw(uint8_t *string)
{
    size_t i, j, len, alphalen; /* size_t: a uint8_t index never ends on 256+ characters */

    len = strlen((char*)string);
    alphalen = strlen(alphabet);
    for (i=0; i < len; i++) {
        for (j=0; j < alphalen; j++) {
            if (string[i] == alphabet[j]) {
                string[i] = (uint8_t)j;
                break;
            }
        }
    }
    return i;
}

/**
 * Converts an ASCII string to uppercase
 *
 * @param string The string to convert
 */
void touppercase(uint8_t *string) {
    char *c = (char*)string;
    while (*c) {
        *c = toupper(*c);
        c++;
    }
}

/**
 * Converts an ASCII string into one suitable for use on the title screen or
 * ending screen
 *
 * @param string The string to be converted.
 * @return The number of characters converted.
 */
size_t ascii2dw_title(uint8_t *string)
{
    size_t i, j, len, alphalen; /* size_t: a uint8_t index never ends on 256+ characters */

    touppercase(string);

    len = strlen((char*)string);
    alphalen = strlen(title_alphabet);
    for (i=0; i < len; i++) {
        for (j=0; j < alphalen; j++) {
            if (string[i] == title_alphabet[j]) {
                string[i] = (uint8_t)j;
                break;
            } else if (j == alphalen-1) {
                string[i] = 0x5f;
            }
        }
    }
    return i;
}

/**
 * Converts an in-game string to ASCII
 *
 * @param string The string to convert
 * @param bufsize The size of the buffer to be converted
 * @return The number of characters converted (normally the same as bufsize)
 */
size_t dw2ascii(uint8_t *string, size_t bufsize)
{
    size_t i, alphalen;

    alphalen = strlen(alphabet);
    for (i=0; i < bufsize; i++) {
        if (string[i] < alphalen) {
            string[i] = alphabet[string[i]];
        } else {
            string[i] = ' ';
        }
    }
    return bufsize;
}

uint16_t set_text(dw_rom *rom, const size_t address, char *text)
{
    size_t size = strlen(text);
    uint8_t *translated = malloc(size+1);
    uint16_t patch_end;

    strcpy((char *)translated, text);
    ascii2dw(translated);
    patch_end = patch(rom, address, strlen(text), translated);
    free(translated);
    return patch_end;
}

/**
 * Patches the game to allow the use of torches and fairy water in battle
 *
 * @param rom The rom struct
 */
static void torch_in_battle(dw_rom *rom) {

    if (!TORCH_IN_BATTLE(rom))
        return;

    printf("Making torches and fairy water more deadly...\n");
    /* patch the jump address */
    add_hook(rom, JMP, 0xe87c, TORCH_IN_BATTLE);
    set_text(rom, 0xbc6c, "\xf8 hurled a torch at the \xf4!\xfc"
            "\xf8 sprinkled fairy water on the \xf4.\xfc"
            "\xff\xff\xff\xff\xff\xff\xff");
}

/**
 * Implements the Dragon Warrior II & IV running away mechanics and a safer version of DW1
 * For Safer DW1: same as original, but 4th attempt is always successful
 * For DW2: 2/3 success rate every time
 * For DW4:
 * 1st & 2nd attempts at running away: 50% success rate
 * 3rd attempt at running away: 75% success rate
 * 4th attempt at running away: 100% success rate
 *
 * @param rom The rom struct
 */
void dwx_run_mechanics(dw_rom *rom)
{
	const uint16_t ram_n = 0x6803; // Number of run attempts minus one. This just requires 2 bits so we could use a byte from the warp whistle if we really wanted to save a byte
    const uint16_t battle_start_hook = 0xe4f0;
    uint16_t battle_start_newcode;
    const uint16_t tryrun_newcode = 0xee94; // Overwrites original code post rng call
    const uint16_t tryrunsafer_hook_check_n = 0xe898; // Hook into original code (overwrites jsr to TryRun)
    uint16_t tryrunsafer_newcode_check_n;
    const uint16_t tryrunsafer_hook_inc_n = 0xe8a1; // Hook into original code (overwrites jmp to enemy turn)
    uint16_t tryrunsafer_newcode_inc_n;
    const uint8_t xp_player_lo = 0xba;
    const uint8_t xp_player_hi = 0xbb;
    const uint16_t xp_enemy_lo = 0x0106;
    const uint16_t xp_enemy_hi = 0x0107;

    if(DWX_RUN_MECHANICS(rom) == 1) // DW2
    {
        vpatch(rom, tryrun_newcode, 5,
            0xa5, 0x95,			// lda $95 (random)
            0xc9, 0x55,			// cmp #$55 (1/3 of 0xff)
            0x60	  			// rts
        );
        return;
    }
    else if(DWX_RUN_MECHANICS(rom) == 4) // Costs XP.
    {
        /* The run costs enemy XP / 8 (3 full 16-bit shifts, so XP of 1024 and up keeps its high byte), worked on a
         * copy in $3C-$3E so the enemy XP at $0106/$0107 is left alone (only the win code reads it). Hard limit:
         * this block must end by $EEBF, because $E5BF calls jsr $EEC0 (the ambush check), so it has 44 bytes; it
         * uses 38. $3C-$3F are scratch: $C55B (called at $EE91) and vanilla TryRun overwrite them. X ends at 0 and Y is
         * untouched; the code after the only JSR to TryRun ($E898) loads X or Y before it reads them. */
        vpatch(rom, tryrun_newcode, 38,
            0xad, xp_enemy_hi & 0xff, (xp_enemy_hi >> 8) & 0xff,  // LDA xp_enemy_hi
            0x85, 0x3d,         // STA $3D
            0xad, xp_enemy_lo & 0xff, (xp_enemy_lo >> 8) & 0xff,  // LDA xp_enemy_lo
            0xa2, 0x03,         // LDX #3
            0x46, 0x3d,         // loop: LSR $3D
            0x6a,               // ROR A
            0xca,               // DEX
            0xd0, 0xfa,         // BNE loop
            0x85, 0x3c,         // STA $3C: $3D:$3C is the cost

            // Check if player's XP is sufficient, and keep the low byte of the result
            0x38,               // SEC
            0xa5, xp_player_lo, // LDA xp_player_lo
            0xe5, 0x3c,         // SBC $3C
            0x85, 0x3e,         // STA $3E
            0xa5, xp_player_hi, // LDA xp_player_hi
            0xe5, 0x3d,         // SBC $3D
            0x90, 0x06,         // BCC done: C=0, not enough XP, so the run fails
            0x85, xp_player_hi, // STA xp_player_hi
            0xa5, 0x3e,         // LDA $3E
            0x85, xp_player_lo, // STA xp_player_lo: C is still 1, so the run succeeds
            0x60                // done: RTS
        );
        return;
    }

    // For everything that follows, we need a run attempt counter
    // Hook at battle start to set ram_n to 0
    battle_start_newcode = find_free_space(rom->content, FIXED_FREE_START, 8);
    vpatch(rom, battle_start_hook, 4, 0x20, battle_start_newcode & 0xff, (battle_start_newcode >> 8) & 0xff, 0xea); // JSR battle_start_newcode and NOP for operation alignment
    vpatch(rom, battle_start_newcode, 8,
        0xa9, 0x00, // LDA $00
        0x8d, ram_n & 0xff, (ram_n >> 8) & 0xff,    // STA ram_n
        0x85, 0x41, // STA 0x41 (original code)
        0x60        // RTS
    );

    if(DWX_RUN_MECHANICS(rom) == 2) // DW4
    {
        /*	Hook at run attempt:
            Check for success
                Yes:
                    Leave battle
                No:
                    Increment byte
                    Go back to battle

            Does the following depending on the value of ram_n
            For 0 or 1: set carry if zeropage $95 is >= 128 (otherwise clear the carry and increment ram_n) then RTS.
            For 2: set carry if zeropage $95 is >= 64 (otherwise clear the carry and increment ram_n) then RTS.
            For 3: set carry then RTS.

            This is surely inefficient but there's plenty of bytes to overwrite there anyway
        */

        vpatch(rom, tryrun_newcode, 35,
            0xad, ram_n & 0xff, (ram_n >> 8) & 0xff,   // lda ram_n
            0xc9, 0x03,			// cmp #$03 : if we were blocked 3 times before...
            0xf0, 0x1a,			// beq set_carry_rts : set carry to say we succeed in running away, and rts

            0xc9, 0x02,			// cmp #$02 : if we were blocked 2 times before...
            0xf0, 0x0b,			// beq check_64 : go and check for the 75% run chance

            0xa5, 0x95,			// lda $95 (random) : we're at 0 or 1 attempt
            0xc9, 0x80,			// cmp #$80 : so check for 50%
            0xb0, 0x10,			// bcs set_carry_rts : if success, set carry for success and rts

            0x18,	  			// clc : nope, we didn't run away. clear carry
            0xee, ram_n & 0xff, (ram_n >> 8) & 0xff,   // inc ram_n : increment run blocks
            0x60,	  			// rts

            // check_64
            0xa5, 0x95,			// lda $95
            0xc9, 0x40,			// cmp #$40
            0xb0, 0x05,			// bcs set_carry_rts

            0x18,	  			// clc
            0xee, ram_n & 0xff, (ram_n >> 8) & 0xff,   // inc ram_n
            0x60,	  			// rts

            //set_carry_rts
            0x38,	  			// sec
            0x60	  			// rts
        );
    }
    else if(DWX_RUN_MECHANICS(rom) == 3) // Safer DW1
    {
        // Hook at beginning of running: check if ram_n == 3. Yes: jmp/jsr to run success. No: go back to usual code
        tryrunsafer_newcode_check_n = find_free_space(rom->content, FIXED_FREE_START, 12);
        vpatch(rom, tryrunsafer_hook_check_n, 3, 0x20, tryrunsafer_newcode_check_n & 0xff, (tryrunsafer_newcode_check_n >> 8) & 0xff);
        vpatch(rom, tryrunsafer_newcode_check_n, 12,
            0xad, ram_n & 0xff, (ram_n >> 8) & 0xff,   // lda ram_n
            0xc9, 0x03,			// cmp #$03 : if we were blocked 3 times before...
            0xf0, 0x03,			// beq set_carry_rts : set carry to say we succeed in running away, and rts
            0x4c, 0x91, 0xee,   // no 3-time block so we do vanilla run algo. JMP ($EE91) (JSR overwritten by hook, tail call)
            0x38,	  			// set_carry_rts: sec
            0x60	  			// rts
        );

        // Hook at run fail: inc ram_n, continue to usual code
        tryrunsafer_newcode_inc_n = find_free_space(rom->content, FIXED_FREE_START, 6);
        vpatch(rom, tryrunsafer_hook_inc_n, 3, 0x4c, tryrunsafer_newcode_inc_n & 0xff, (tryrunsafer_newcode_inc_n >> 8) & 0xff);
        vpatch(rom, tryrunsafer_newcode_inc_n, 6,
            0xee, ram_n & 0xff, (ram_n >> 8) & 0xff,   // inc ram_n
            0x4c, 0x1b, 0xeb                           // JMP ($EB1B) that was overwritten by hook
        );
    }
}

static void modify_run_rate(dw_rom *rom) {
    if(DWX_RUN_MECHANICS(rom))
    {
        printf("Running away? More like, coin-flipping away...\n");
        dwx_run_mechanics(rom);
        return;
    }

    if (!EASY_CHARLOCK(rom))
        return;

    printf("Modifying run rate for high level monsters...\n");
    if (RANDOM_ENEMY_STATS(rom) || ALTERNATE_RUNNING(rom)) {
        add_hook(rom, JMP, 0xeea7, MODIFY_RUN_RATE);
    } else {
        add_hook(rom, JMP, 0xee9c, MODIFY_RUN_RATE);
    }
}

/**
 * Generates a new monster attack pattern with constraints:
 *
 * No 75% DL2 fire
 * No 75% Sleep
 */
static uint8_t attack_pattern() {
    uint8_t pattern;

    pattern = (uint8_t)mt_rand(0, 255); /* random pattern */
    if ((pattern & 0x0f) == (MOVE2_FIRE2 | MOVE2_75_PERCENT)) {
        /* 75% DL2 fire, try again... */
        pattern &= 0xfc; /* clear move 2 chance */
        pattern |= (uint8_t)mt_rand(0,2); /* new move 2 chance */
    }
    if ((pattern & 0xf0) == (MOVE1_SLEEP | MOVE1_75_PERCENT)) {
        /* 75% sleep, try again... */
        pattern &= 0xcf; /* clear move 1 chance */
        pattern |= (uint8_t)(mt_rand(0,2) << 4); /* new move 1 chance */
    }
    return pattern;
}

/**
 * Randomizes enemy attack patterns (spells)
 *
 * @param rom The rom struct
 */
static void randomize_attack_patterns(dw_rom *rom)
{
    int i;
    dw_enemy *enemy;

    if (!RANDOMIZE_PATTERNS(rom))
        return;

    printf("Randomizing enemy attack patterns...\n");

    for (i=SLIME; i <= RED_DRAGON; i++) {
        enemy = rom->enemies + i;
        enemy->pattern = 0;
        if (mt_rand_bool()) {
            enemy->pattern = attack_pattern();
        }
        if (enemy->pattern & 0x33) {
            /* base max resistance on enemy index */
            enemy->s_ss_resist &= 0xf0;
            enemy->s_ss_resist |= mt_rand(0, i/4);
        } else {
            /* no spells, max out resistance */
            enemy->s_ss_resist |= 0xf;
        }
    }
}

/**
 * Randomizes the music of the game
 *
 * @param rom The rom struct
 */
static void randomize_music(dw_rom *rom)
{
    int i;

    if (!RANDOMIZE_MUSIC(rom))
        return;

    printf("Randomizing game music...\n");

    uint8_t choices[] = {0x1, 0x1, 0x1, 0x2, 0x2, 0x2, 0x3, 0x3, 0x3, 0x4, 0x4,
                         0x4, 0x5, 0x5, 0x5, 0xf, 0xf, 0xf, 0x10, 0x10, 0x10,
                         0xe, 0xe, 0xe, 0x6, 0x7, 0x8, 0x9, 0xa, 0xb, 0xc, 0xd};


    for (i=0; i < 29; i++) {
        rom->music[i] = choices[mt_rand(0, sizeof(choices)-1)];
    }
    /* Randomize town music, Dragonlord battle music, normal battle music, and cave music */
    vpatch(rom, 0xd8f7, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xe4e8, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xe4ec, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xd0a0, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xd49d, 1, choices[mt_rand(0, sizeof(choices)-1)]);
    vpatch(rom, 0xdf01, 1, choices[mt_rand(0, sizeof(choices)-1)]);
}

/**
 * Disables most of the game music
 *
 * @param rom The rom struct
 */
static void disable_music(dw_rom *rom)
{
    uint16_t i, loc;
    uint8_t orig;

    if (!DISABLE_MUSIC(rom))
        return;

    printf("Disabling game music...\n");

    // Set channel volume to 0
    for(i = 0; 0x44d3 + i <= 0x5353; i++)
    {
        loc = 0x44d3 + i;
        orig = rom->content[loc];

        if(DONT_MUTE_JINGLES(rom) && (     (loc >= 0x4c3e && loc <= 0x4c99)
                                        || (loc >= 0x4c9a && loc <= 0x4ce0)
                                        || (loc >= 0x4653 && loc <= 0x46cb)
                                     )
        ) // Harp, Flute or Gwaelin jingles
            continue;

        if(orig == 0xfb) // Music control byte
        {
            if((loc >= 0x453e && loc <= 0x45a7)
            || (loc >= 0x45eb && loc <= 0x45ee)
            || (loc >= 0x46ac && loc <= 0x46cb)
            || (loc >= 0x47a2 && loc <= 0x481d)
            || (loc >= 0x4950 && loc <= 0x497e)
            || (loc >= 0x4acf && loc <= 0x4ae3)
            || (loc >= 0x4c1a && loc <= 0x4c1c)
            || (loc >= 0x4c9a && loc <= 0x4ce0)
            || (loc >= 0x4f06 && loc <= 0x4f5f)
            || (loc >= 0x522e && loc <= 0x5353)) // Triangle channel
                vpatch(rom, loc + 1, 1, 0x00);
            else // Square channels
                vpatch(rom, loc + 1, 1, rom->content[loc + 1] & 0xf0);
        }
    }
}

/**
 * Sets an overworld zone to the specified zone
 *
 * @param rom The rom struct
 * @param x The x index of the zone to set (max 7)
 * @param y The y index of the zones to set (max 7)
 * @param value The zone number to set the specified zone to
 */
static inline void set_ow_zone(dw_rom *rom, uint8_t x, uint8_t y, uint8_t value)
{
    int zone_index;

    if (x > 7 || y > 7)  /* ignore anything out of bounds. */
        return;

    zone_index = x + 8 * y;
    if (zone_index & 1) {
        rom->zone_layout[zone_index / 2] &= 0xf0;  /* second nybble */
        rom->zone_layout[zone_index / 2] |= (0xf & value);
    } else {
        rom->zone_layout[zone_index / 2] &= 0xf; /* first nybble */
        rom->zone_layout[zone_index / 2] |= (0xf0 & (value << 4));
    }
}

/**
 * Randomizes the zone layout of the overworld.
 *
 * @param rom The rom struct
 */
static void randomize_zone_layout(dw_rom *rom)
{
    int i;
    dw_warp *tantegel = &rom->map.warps_from[WARP_TANTEGEL];

    /* the unshuffled Zelda II and vanilla maps keep the vanilla zone layout */
    if ((Z2_MAP(rom) || !RANDOM_MAP(rom)) && !LITE_SHUFFLE(rom) && !DEEP_SHUFFLE(rom))
        return;

    printf("Randomizing enemy zone layout...\n");

    for (i=0; i < 32; i++) {
        rom->zone_layout[i] = 0;
        rom->zone_layout[i] |= mt_rand(3, 15) << 4;
        rom->zone_layout[i] |= mt_rand(3, 15);
    }

    /* set up zones around tantegel */
    set_ow_zone(rom, tantegel->x / 15, tantegel->y / 15, 0);
    set_ow_zone(rom, (tantegel->x) / 15 - 1, tantegel->y / 15, 1);
    set_ow_zone(rom, (tantegel->x) / 15 + 1, tantegel->y / 15, 1);
    set_ow_zone(rom, tantegel->x / 15, (tantegel->y) / 15 - 1, 2);
    set_ow_zone(rom, tantegel->x / 15, (tantegel->y) / 15 + 1, 2);
}

/**
 * Randomizes the enemies present in each zone.
 *
 * @param rom The rom struct
 */
static void randomize_zones(dw_rom *rom)
{
    int i, zone;
    const dw_enemies charlock_enemies[10] = { WEREWOLF, GREEN_DRAGON, STARWYVERN,
            WIZARD, AXE_KNIGHT, BLUE_DRAGON, STONEMAN, ARMORED_KNIGHT,
            RED_DRAGON, GOLEM };

    if (!RANDOMIZE_ZONES(rom))
        return;

    printf("Randomizing monsters in enemy zones...\n");

    zone = 0;  /* tantegel zone */
    for (i=0; i < 5; i++) {
        rom->zones[zone * 5 + i] = mt_rand(SLIME, SCORPION);
    }

    for (zone=1; zone <= 2; zone++) { /* tantegel adjacent zones */
        for (i=0; i < 5; i++) {
            rom->zones[zone * 5 + i] = mt_rand(SLIME, WOLF);
        }
    }

    for (zone=3; zone <= 15; zone++) { /* overworld/hybrid zones */
        for (i=0; i < 5; i++) {
            rom->zones[zone * 5 + i] = mt_rand(SLIME, RED_DRAGON);
        }
    }

    for (zone=16; zone <= 18; zone++) { /* charlock */
        for (i=0; i < 5; i++) {
            rom->zones[zone * 5 + i] = charlock_enemies[mt_rand(0, 9)];
        }
    }
    zone = 19;  /* swamp cave */
    for (i=0; i < 5; i++) {
        rom->zones[zone * 5 + i] = mt_rand(SLIME, RED_DRAGON);
    }
}

/**
 * Determines whether a shop contains a certain item.
 *
 * @param shop_start A pointer to the beginning of the shop items.
 * @param shop_end A pointer to the end of the shop items.
 * @param item The item to search for.
 * @return A boolean indicating whether the shop has the item or not.
 */
static BOOL shop_contains(uint8_t *shop_start, uint8_t *shop_end,
    dw_shop_item item)
{
    while (shop_start < shop_end) {
        if (*shop_start == item) {
            return TRUE;
        }
        shop_start++;
    }
    return FALSE;

}

/**
 * Randomizes the items in the weapon shops.
 *
 * @param rom The rom struct
 */
static void randomize_shops(dw_rom *rom)
{
    uint8_t *shop_start, *shop_item;
    int i, j;
    dw_shop_item items[] = {
            BAMBOO_POLE, CLUB, COPPER_SWORD, HAND_AXE, BROAD_SWORD, FLAME_SWORD,
            CLOTHES, LEATHER_ARMOR, CHAIN_MAIL, HALF_PLATE, FULL_PLATE,
            MAGIC_ARMOR, SMALL_SHIELD, LARGE_SHIELD, SILVER_SHIELD,
    };
    size_t item_counts[] = { 5, 5, 5, 5, 5, 5, 5 };

    if (!RANDOMIZE_SHOPS(rom))
        return;

    printf("Randomizing weapon shop inventory...\n");

    /* make one weapon shop have 6 items */
    item_counts[mt_rand(0, 6)] = 6;
    shop_item = rom->weapon_shops;

    for (i=0; i < 7; i++) {
        shop_start = shop_item;
        for (j=0; j < item_counts[i]; j++) {
            while(shop_contains(shop_start, shop_item,
                    *shop_item = items[mt_rand(0, 14)])) {}
            shop_item++;
        }
        qsort(shop_start, item_counts[i], sizeof(uint8_t), &compare);
        *(shop_item++) = SHOP_END;
    }
}

/**
 * Randomizes the player's stat growth
 *
 * @param rom The rom struct
 */
static void randomize_growth(dw_rom *rom)
{
    int i;
    dw_stats *stats;
    uint8_t str[30];
    uint8_t agi[30];
    uint8_t  mp[30];
    uint8_t  hp[30];

    if (RANDOMIZE_GROWTH(rom)) {

        printf("Randomizing stat growth...\n");

        for (i=0; i < 30; i++) {
            hp[i] =  (uint8_t)polyfit(mt_rand_double_ranged(1,30), &hero_hp_fac);
            mp[i] =  (uint8_t)polyfit(mt_rand_double_ranged(1,30), &hero_mp_fac);
            str[i] = (uint8_t)polyfit(mt_rand_double_ranged(1,30), &hero_str_fac);
            agi[i] = (uint8_t)polyfit(mt_rand_double_ranged(1,30), &hero_agi_fac);
        }

        qsort(hp,  30, sizeof(uint8_t), &compare);
        qsort(mp,  30, sizeof(uint8_t), &compare);
        qsort(str, 30, sizeof(uint8_t), &compare);
        qsort(agi, 30, sizeof(uint8_t), &compare);

        /* Give a little hp boost for swamp mode */
        for (i=0; i < 30; i++) {
            stats = &rom->stats[i];
            stats->str = str[i];
            stats->agi = agi[i];
            stats->hp =  hp[i];
            stats->mp =  mp[i];
        }
    }

    /* Big Swamp's HP goes with its swamp, which the Zelda II map does not draw. */
    if (BIG_SWAMP(rom) && !Z2_MAP(rom)) {
        printf("Boosting early HP...\n");
        rom->stats[0].hp += 10;
        for (i=1; i < 10; i++) {
            stats = &rom->stats[i];
            stats->hp = MAX(rom->stats[i-1].hp, stats->hp + 10 - i);
        }
        for (i=10; i < 30; i++) {
            stats = &rom->stats[i];
            stats->hp = MAX(rom->stats[i-1].hp, stats->hp);
        }
    }

    if (NO_BUILDS(rom)) {
        for (i=0; i < 30; i++) {
            stats = &rom->stats[i];
            stats->str = MAX(stats->str, 6);
        }
    }
}

/**
 * Randomizes the order in which spells are learned.
 *
 * @param rom The rom struct
 */
static void randomize_spells(dw_rom *rom)
{
    int i, j, tmp;
    dw_stats *stats;
    uint8_t spell_levels[HURTMORE+1];

    if (!RANDOMIZE_SPELLS(rom))
        return;

    printf("Randomizing spell learning...\n");

    /* choose levels for each spell */
    for (i=HEAL; i <= HURTMORE; i++) {
        spell_levels[i] = mt_rand(1, 16);
        if(ONLY_HEALMORE(rom) && i!=HEALMORE)
            spell_levels[i] = 255;
    }

    if (LEVEL_1_REPEL(rom))
        spell_levels[REPEL] = 1;
    if (PERMANENT_REPEL(rom))
        spell_levels[REPEL] = 255;
    if (NO_HURTMORE(rom))
        spell_levels[HURTMORE] = 255;
    if (LEVEL_1_RADIANT(rom))
        spell_levels[RADIANT] = 1;

    if (HEAL_HURT_B4_MORE(rom) && !ONLY_HEALMORE(rom)) {
        if (spell_levels[HEAL] > spell_levels[HEALMORE]) {
            tmp = spell_levels[HEAL];
            spell_levels[HEAL] = spell_levels[HEALMORE];
            spell_levels[HEALMORE] = tmp;
        }
        if (spell_levels[HURT] > spell_levels[HURTMORE]) {
            tmp = spell_levels[HURT];
            spell_levels[HURT] = spell_levels[HURTMORE];
            spell_levels[HURTMORE] = tmp;
        }
    }

    for (i=0; i < 30; i++) {
        stats = &rom->stats[i];
        stats->spells = 0;
        for (j=HEAL; j <= HURTMORE; j++) {
            /* spell masks are in big endian format */
            if (spell_levels[j] <= i+1) {
                stats->spells |= 1 << (j + 8) % 16;
            }
        }
        if (NO_BUILDS(rom)) {
            if (stats->spells) {
                stats->mp = MAX(stats->mp, 8);
            }
        } else {
            if (stats->spells) {
                stats->mp = MAX(stats->mp, 6);
            }
        }
    }
}

static void text_scroller_extras(dw_rom *rom)
{
    /* Hard code fast message speed for text scroller (build_faster_text replaces $BA31 when Instant Text is off). */
    vpatch(rom, 0x7a31, 2, 0xa2, 0x00);

    /* Defaults stat menu selection to the 0 option.*/
    vpatch(rom, 0xf8d5, 1, 0x00);
}

static void build_extras(dw_rom *rom, uint16_t new_window_data)
{
    uint16_t newcode_exp_check = find_free_space(rom->content, FIXED_FREE_START, 16);
    int stat_modifier = 3;

    /* Lock the stat build modifier at the selected value */
    /* This could be a user selectable and/or a random value and piped in during rando option selections */
    vpatch(rom, 0xf131, 2, 0x69, stat_modifier);

    //replaces the "msg speed window" window data address
    vpatch(rom, 0x6f84, 2, new_window_data & 0xff, (new_window_data >> 8) & 0xff);

    /* jmp to experience check for saved game stats change*/
    vpatch(rom, 0xf909, 3,
    0x4c, newcode_exp_check & 0xff, (newcode_exp_check >> 8) & 0xff);  // jmp

    /* Checks if the selected save slot exp is 0 and saves the new stat build if it is. A and the flags are dead
     * at $F96A (lda #$ff : brk, whose bank 0 routine stores A and does not read Y), so Y does the test. */
    vpatch(rom, newcode_exp_check, 16,
    0xa4, 0xba,            /*   ldy $ba      */
    0xd0, 0x09,            /*   bne skip     */
    0xa4, 0xbb,            /*   ldy $bb      */
    0xd0, 0x05,            /*   bne skip     */
    0x85, 0xe5,            /*   sta $e5      */
    0x20, 0xdf, 0xf9,      /*   jsr $f9df    */
    0x4c, 0x6a, 0xf9);     /*   skip: jmp $f96a */

    //Alters main menu
    set_text(rom, 0x7224, " CHANGE BUILD (EXP 0)");
    set_text(rom, 0x7262, " CHANGE BUILD (EXP 0)");

    /* In place over the dead vanilla stat penalty code $F09E-$F0CC (47 bytes), falls into $F0CD. */
    vpatch(rom, 0xf09e, 47,
        0xa4, 0xe5, 0xbe, 0xbb, 0xf0, 0x20, 0xad, 0xf0,   /* ldy $e5 : ldx tA,y : jsr red */
        0xa4, 0xe5, 0xbe, 0xc1, 0xf0, 0xd0, 0x1d,         /* ldy $e5 : ldx tB,y : bne last */
        0xb5, 0x00, 0xd0, 0x04, 0xe0, 0xcb, 0xf0, 0x05,   /* red: lda 0,x : bne go : cpx #$cb : beq skip */
        0x20, 0x0c, 0xf1, 0x95, 0x00, 0x60,               /* go: jsr $f10c : sta 0,x : skip: rts */
        0xc8, 0xc9, 0xc8, 0xca, 0xc9, 0xc8,               /* tA */
        0xc9, 0xcb, 0xca, 0xcb, 0xca, 0xcb,               /* tB */
        0xea, 0xea, 0xea,
        0x20, 0xad, 0xf0);                                /* last: jsr red, falls into $F0CD */

    text_scroller_extras(rom);
}


static void no_builds(dw_rom *rom)
{
    //Window Data for the no build options.
    vpatch(rom, 0x7194, 64,
    0xa1, //Window Options.  Selection window.
    0x05, //Window Height.   5 blocks.
    0x18, //Window Width.    24 tiles.
    0x73, //Window Position. Y = 7 blocks, X = 3 blocks.
    0x00, //Window columns.  1 column.
    0x66, //Cursor home.     Y = 6 tiles, X = 6 tiles.
    0x88, //Horizontal border, remainder of row.

    0x81, 0x3c, 0x18, 0x1e, 0x81, 0x11, 0x0a, 0x1f, 0x0e, 0x81, 0x1e, 0x17, 0x15, 0x18, 0x0c, 0x14, 0x0e, 0x0d, 0x80, 0x80,             /* You have unlocked    */ //20
    0x81, 0x22, 0x18, 0x1e, 0x1b, 0x81, 0x1d, 0x1b, 0x1e, 0x0e, 0x81, 0x19, 0x18, 0x1d, 0x0e, 0x17, 0x1d, 0x12, 0x0a, 0x15, 0x47, 0x80, /* your true potential. */ //22
    0x80, 0x80,                                                                                                                         /*                      */ //2
    0x86, 0x2f, 0x28, 0x37, 0x40, 0x36, 0x81, 0x2a, 0x32, 0x4c, 0x80,                                                                   /*      LET'S GO!       */ //11
    0x80, 0x80);                                                                                                                        /*                      */ //2

    /* Sets a new cursor bottom row. Lets the cursor cycle 0 positions instead of the original 3. */
    vpatch(rom, 0x6a19, 1, 0x00);

    //skips stat penalty checks
    vpatch(rom, 0xf09e, 3,
    0x4c, 0xcd, 0xf0);     // jmp $f0cd

    text_scroller_extras(rom);
}



static void vanilla_builds(dw_rom *rom)
{
    uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, 61);

    //Window Data for the new build options.
    vpatch(rom, newcode, 61,
    0xa1, //Window Options.  Selection window.
    0x07, //Window Height.   7 blocks.
    0x12, //Window Width.    18 tiles.
    0x74, //Window Position. Y = 7 blocks, X = 4 blocks.
    0x00, //Window columns.  1 column.
    0x46, //Cursor home.     Y = 4 tiles, X = 6 tiles.
    0x88, //Horizontal border, remainder of row.

    0x81, 0x33, 0x12, 0x0C, 0x14, 0x81, 0x24, 0x81, 0x25, 0x1E, 0x12, 0x15, 0x0D, 0x80, 0x80, 0x80,         /* Pick A Build   */ //16
    0x86, 0x2B, 0x33, 0x49, 0x30, 0x33, 0x80, 0x80,                                                         /*      HP-MP     */ //8
    0x86, 0x36, 0x1D, 0x1B, 0x49, 0x2B, 0x33, 0x80, 0x80,                                                   /*      Str-HP    */ //9
    0x86, 0x24, 0x10, 0x12, 0x49, 0x30, 0x33, 0x80, 0x80,                                                   /*      Agi-MP    */ //9
    0x86, 0x36, 0x1D, 0x1B, 0x49, 0x24, 0x10, 0x12, 0x80, 0x80,                                             /*      Str-Agi   */ //10
    0x80, 0x80);                                                                                            /*                */ //2

    /* Sets a new cursor bottom row. Lets the cursor cycle 4 positions instead of the original 3. */
    vpatch(rom, 0x6a19, 1, 0x03);

    build_extras(rom, newcode);
}


static void all_builds(dw_rom *rom)
{
    uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, 77);

    //Window Data for the new build options.
    vpatch(rom, newcode, 77,
    0xa1, //Window Options.  Selection window.
    0x08, //Window Height.   8 blocks.
    0x12, //Window Width.    18 tiles.
    0x54, //Window Position. Y = 5 blocks, X = 4 blocks.
    0x00, //Window columns.  1 column.
    0x46, //Cursor home.     Y = 4 tiles, X = 6 tiles.
    0x88, //Horizontal border, remainder of row.

    0x81, 0x33, 0x12, 0x0C, 0x14, 0x81, 0x24, 0x81, 0x25, 0x1E, 0x12, 0x15, 0x0D, 0x80, 0x80, 0x80,         /* Pick A Build   */ //16
    0x86, 0x2B, 0x33, 0x49, 0x30, 0x33, 0x80, 0x80,                                                         /*      HP-MP     */ //8
    0x86, 0x36, 0x1D, 0x1B, 0x49, 0x2B, 0x33, 0x80, 0x80,                                                   /*      Str-HP    */ //9
    0x86, 0x24, 0x10, 0x12, 0x49, 0x30, 0x33, 0x80, 0x80,                                                   /*      Agi-MP    */ //9
    0x86, 0x36, 0x1D, 0x1B, 0x49, 0x24, 0x10, 0x12, 0x80, 0x80,                                             /*      Str-Agi   */ //10
    0x86, 0x36, 0x1D, 0x1B, 0x49, 0x30, 0x33, 0x80, 0x80,                                                   /*      Str-MP    */ //9
    0x86, 0x24, 0x10, 0x12, 0x49, 0x2B, 0x33, 0x80, 0x80);                                                  /*      Agi-HP    */ //9

    /* Sets a new cursor bottom row. Lets the cursor cycle 6 positions instead of the original 3. */
    vpatch(rom, 0x6a19, 1, 0x05);

    build_extras(rom, newcode);
}

static void stat_build_choices(dw_rom *rom)
{
    if (NO_BUILDS(rom))
        no_builds(rom);
    else if (ALL_BUILDS(rom))
        all_builds(rom);
    else if (VANILLA_BUILDS(rom))
        vanilla_builds(rom);
}

/**
 * Go directly to the Dragonlord. Do not pass Go, do not collect 200 Gold.
 *
 * @param rom The rom struct.
 */
static void short_charlock(dw_rom *rom)
{
    dw_warp tmp;
    if (!SHORT_CHARLOCK(rom))
        return;

    printf("Shortening Charlock Castle...\n");

    /* remove stairs from the throne room */
    set_dungeon_tile(rom, CHARLOCK_THRONE_ROOM, 10, 29, TOWN_TILE_BRICK);
    /* save this in case we need it. */
    tmp = rom->map.warps_to[WARP_CHARLOCK];
    /* entering charlock leads to the bottom floor */
    rom->map.warps_to[WARP_CHARLOCK] =
            rom->map.warps_to[WARP_CHARLOCK_THRONE];
    /* last dungeon stairs will lead to the top floor. This makes a loop,
     * but it gets either shuffled or overwritten anyway. */
    rom->map.warps_to[WARP_CHARLOCK_THRONE] = tmp;
    /* swap the border tiles on top & bottom floor */
    rom->map.meta[CHARLOCK_THRONE_ROOM].border = BORDER_SWAMP;
    rom->map.meta[CHARLOCK].border = BORDER_WATER;

    if (STAIR_SHUFFLE(rom)) {
        /* add stairs to the top floor */
        set_dungeon_tile(rom, CHARLOCK, 10, 19, TOWN_TILE_STAIRS_DOWN);
    } else {
        /* add stairs to the bottom floor to access the rest of Charlock */
        rom->map.warps_to[WARP_CHARLOCK_THRONE] =
            (dw_warp){ CHARLOCK_THRONE_ROOM, 4, 24 };
        set_dungeon_tile(rom, CHARLOCK_THRONE_ROOM, 4, 24,
                TOWN_TILE_STAIRS_UP);

    }
}

/**
 * Implements changes needed for when Charlock doesn't require the Rainbow Drop
 * to enter.
 *
 * @param rom The rom struct.
 */
static void open_charlock(dw_rom *rom)
{
    int i;

    if (!OPEN_CHARLOCK(rom))
        return;

    printf("Opening Charlock and removing quest items...\n");
    /* remove the quest items since we won't need them */
    for (i=0; i < CHEST_COUNT; ++i) {
        if (is_quest_item(rom->chests[i].item)) {
            rom->chests[i].item = GOLD;
        }
    }
    for (i=0; i < 3; ++i) {
        if (is_quest_item(rom->search_table->item[i]))
                rom->search_table->item[i] = 0;
    }
}

/**
 * Changes the amount of experience and gold received from each enemy. Most
 * values are taken from the SFC & GBC remakes.
 *
 * @param rom The rom struct
 */
static void update_drops(dw_rom *rom)
{
    int i;

    printf("Modifying enemy drops...\n");
    const uint16_t remake_xp[] = {
              1,   2,   3,   4,   8,  12,  16,  14,  15,  18,  20,  25,  28,
             31,  40,  42, 255,  47,  52,  58,  58,  64,  70,  72, 350,   6,
             78,  83,  90,  95, 135, 105, 120, 130, 180, 155, 172, 350, 0, 0
    };
    const uint16_t remake_gold[] = {
              2,   4,   6,   8,  16,  20,  25,  21,  19,  30,  25,  42,  50,
             48,  60,  62,   6,  75,  80,  95, 110, 105, 110, 120,  10, 650,
            150, 135, 148, 155, 160, 169, 185, 165, 150, 148, 152, 143, 0, 0
    };

    for (i=SLIME; i <= DRAGONLORD_2; i++) {
        rom->enemies[i].xp =   remake_xp[i];
        rom->enemies[i].gold = remake_gold[i];
    }
}

/**
 * Changes the MP required for each spell to match the SFC & GBC remakes.
 *
 * @param rom The rom struct
 */
static void update_mp_reqs(dw_rom *rom)
{
    int i;
    const uint8_t mp_reqs[10] = {3, 2, 2, 2, 2, 6, 8, 2, 8, 5};

    printf("Changing MP requirements for spells...\n");
    for (i=0; i < 10; i++) {
        if(RANDOM_SPELL_COSTS(rom))
            rom->mp_reqs[i] = mt_rand(1, 8);
        else
            rom->mp_reqs[i] = mp_reqs[i];
    }
}

/**
 * Lowers the amount of XP required for each level, based on user specified
 * flags
 *
 * @param rom The rom struct
 */
static void lower_xp_reqs(dw_rom *rom)
{
    int i;

    if (FAST_XP(rom)) {
        printf("Changing required experience to 75%% of normal...\n");
        for (i=0; i < 30; i++) {
            rom->xp_reqs[i] = rom->xp_reqs[i] * 3 / 4;
        }
    } else if (VERY_FAST_XP(rom)) {
        printf("Changing required experience to 50%% of normal...\n");
        for (i=0; i < 30; i++) {
            rom->xp_reqs[i] = rom->xp_reqs[i] / 2;
        }
    }
}

/**
 * Changes the max hit points of each enemy. Most of these values are taken from
 * the SFC & GBC remakes.
 *
 * @param rom The rom struct
 */
static void update_enemy_hp(dw_rom *rom)
{
    int i;
    const uint8_t remake_hp[] = {
              2,   3,   5,   7,  12,  13,  13,  22,  23,  20,  16,  24,  28,
             18,  33,  39,   3,  33,  37,  35,  44,  37,  40,  40, 153,  50,
             47,  48,  38,  70,  72,  74,  65,  67,  98, 135,  99, 106, 100, 165
    };
    for (i=SLIME; i <= DRAGONLORD_2; i++) {
        rom->enemies[i].hp =   remake_hp[i];
    }
    rom->enemies[DRAGONLORD_2].hp -= mt_rand(0, 15);
}

/**
 * Centers new text on the title screen
 *
 * @param pos A pointer to the rom data where the patched in text should go.
 *      This should be the beginning of a line.
 * @param text The text to place on the screen. Keep in mind the title screen
 *      character set does not contain lower case characters.
 * @return A pointer to the end of the patch.
 */
static uint8_t *center_title_text(uint8_t *pos, const char *text)
{
    uint8_t len, space, dw_text[33];

    len = MIN(strlen(text), 32);
    memcpy(dw_text, text, len);
    dw_text[len] = '\0';

    ascii2dw_title(dw_text);
    space = 32 - len;
    if (space)
        pos = pvpatch(pos, 3, 0xf7, space/2, 0x5f);
    pos = ppatch(pos, len, dw_text);
    if (space)
        pos = pvpatch(pos, 4, 0xf7, (space+1)/2, 0x5f, 0xfc);

    return pos;
}

/**
 * Adds extra padding to the title screen if needed to make sure we fill the
 * space.
 *
 * @param pos The current position of the title screen pointer.
 * @param end The end of the title screen space.
 * @param reserved Space to reserve for other text.
 *
 * @return A pointer to the end of the new data
 */
static uint8_t *pad_title_screen(uint8_t *pos, uint8_t *end, int reserved)
{
    char text[32];
    int needed;

    needed = MIN(end - pos - reserved - 1, 32);
    if (needed < 3) { /* no room for the 3 byte repeat code below */
        printf("An unexpected error occurred while updating the title "
                       "screen!\n");
        return pos;
    }
    memset(text, 0x5f, 32);
    if (needed < 32) {
        needed -= 3;
        pos = pvpatch(pos, 3, 0xf7, 32 - needed, 0x5f);
    }
    pos = ppatch(pos, needed, (uint8_t*)text);
    pos = pvpatch(pos, 1, 0xfc);
    return pos;
}

/**
 * Updates the title screen with the randomizer version, flags, and seed number.
 *
 * @param rom The rom struct
 */
static void update_title_screen(dw_rom *rom)
{
    unsigned char text[33] = { 0 };
    uint8_t *pos, *end;

    pos = &rom->content[0x3f26];
    end = &rom->content[0x3fb5];
    text[32] = '\0';

    printf("Updating title screen...\n");
    pos = pvpatch(pos, 4, 0xf7, 32, 0x5f, 0xfc); /* blank line */
    pos = center_title_text(pos, "RANDOMIZER");  /* RANDOMIZER text */
    pos = pvpatch(pos, 4, 0xf7, 32, 0x5f, 0xfc); /* blank line */
    pos = center_title_text(pos, DWR_EDITION);
    pos = pvpatch(pos, 4, 0xf7, 32, 0x5f, 0xfc); /* blank line */
    /* A blank line spelled out: the screen data has to fill its space, or leftover bytes corrupt the colors. */
    pos = center_title_text(pos, "                    ");
    pos = pvpatch(pos, 4, 0xf7, 64, 0x5f, 0xfc); /* 2 blank lines */

    //pos = center_title_text(pos, (const char *)rom->flags_encoded); /* flags */
    pos = center_title_text(pos, "Seed number:");
    snprintf((char *)text, 33, "%"PRIu64, rom->seed);

     /* blank line */
    pos = pad_title_screen(pos, end, 11 + strlen((const char *)text));
    pos = center_title_text(pos, (const char*)text);  /* seed number */
    pos = pvpatch(pos, 4, 0xf7, 64, 0x5f, 0xfc); /* 2 blank lines */

    /* Colors: the edition line is green, the rest is white. Text needs a palette
     * with black as color 1, and the logo and border use the other two. */
    vpatch(rom, 0xbe06, 2, 0x2a, 0x2a);       /* palette 2: green */
    vpatch(rom, 0xbe09, 2, 0x30, 0x30);       /* palette 3: white */
    vpatch(rom, 0x3fc1, 1, 0xf5);             /* rows 16-17: palette 1, 18-19: palette 3 */
    vpatch(rom, 0x3fc4, 1, 0xfa);             /* rows 20-21: palette 2, 22-23: palette 3 */
    // 0x3fc5
}


/**
 * Patches in functionality for the fighter's ring (+2 ATK)
 *
 * @param rom The rom struct
 */
static void dwr_fighters_ring(dw_rom *rom)
{

    printf("Fixing the fighter's ring...\n");
    /* fighter's ring fix */
    vpatch(rom, 0xf0fc, 4, 0x20, 0x7d, 0xff, 0xea);
    /* Two INCs add exactly 2 whatever the carry is (ADC without CLC could add 3), in 2 fewer bytes.
       $FF8C-$FF8D stay free; vanilla code starts at $FF8E. */
    vpatch(rom, 0xff7d, 15,
        /* ff7d: */
        0x85, 0xcd,      /* STA $00CD  ; replaces code removed from $F00C    */
        0xa5, 0xcf,      /* LDA $00CF  ; load status bits                    */
        0x29, 0x20,      /* AND #$20   ; check bit 6 (fighter's ring)        */
        0xf0, 0x04,      /* BEQ $FF89                                        */
        0xe6, 0xcc,      /* INC $00CC  ; attack power +1                     */
        0xe6, 0xcc,      /* INC $00CC  ; attack power +1 (ring gives +2)     */
        /* ff89: */
        0x4c, 0x54, 0xff /* JMP $FF54  ; jump to next section                */
    );
    vpatch(rom, 0xff54, 3,
        /* ff54: */
        0xa5, 0xcf,      /* LDA $00CF   ; replaces code removed from $F00E   */
        0x60             /* RTS                                              */
    );
}

/**
 * Patches in functionality for the death necklace (+10ATK, -25%HP)
 *
 * @param rom The rom struct
 */
static void dwr_death_necklace(dw_rom *rom)
{


    if (!DEATH_NECKLACE(rom))
        return;

    printf("Adding functionality to the death necklace...\n");

    vpatch(rom, 0xe260, 1, 0);  /* set death necklace chance to 100% */

    vpatch(rom, 0xff54, 31,
            /* ff54: */
            0x24, 0xcf,  /* BIT $CF   ; check bit 8 (death necklace)       */
            0x10, 0x18,  /* BPL $FF70                                      */
            0xa5, 0xca,  /* LDA $00CA ; load max HP                        */
            0x46, 0xca,  /* LSR $00CA ; divide max HP by 4                 */
            0x46, 0xca,  /* LSR $00CA                                      */
            0x38,        /* SEC       ; Set the carry bit (no borrow)      */
            0xe5, 0xca,  /* SBC $00CA ; subtract the result                */
            0x85, 0xca,  /* STA $00CA ; rewrite max HP                     */
            0xc5, 0xc5,  /* CMP $00C5 ; compare to current HP              */
            0xb0, 0x02,  /* BCS $FF69                                      */
            0x85, 0xc5,  /* STA $00C5 ; set current HP to max HP           */
            /* ff69: */
            0x18,        /* CLC       ; Clear the carry bit                */
            0xa5, 0xcc,  /* LDA $00CC ; load attack power                  */
            0x69, 0x0a,  /* ADD #$0A  ; add 10                             */
            0x85, 0xcc,  /* STA $00CC ; rewrite attack power               */
            /* ff70: */
            0xa5, 0xcf,  /* LDA $00CF ; replaces code removed from $F00E   */
            0x60         /* RTS                                            */
        );
}

/**
 * Inserts code to handle 2 byte xp and gold values
 *
 * @param rom The rom struct
 */
static void support_2_byte_xp_gold(dw_rom *rom)
{
    int ss_lvl = 1; /* level to not scale metal slime xp */

    if (SCALED_SLIMES(rom)) {
        printf("Reducing early metal rewards...\n");
        if (rom->enemies[METAL_SLIME].xp > 255)
            rom->enemies[METAL_SLIME].xp = 255; /* make sure xp <= 255 */
        ss_lvl = 8;
    }

    /* Note that this code won't work properly if scaled slimes is on and
     * metal slimes are set to give more than 255XP. If that is changed then
     * this code will need to be reworked.
     */
    vpatch(rom, 0x0ea0f,   77,
        0xad,  0x07,  0x01,  /*     lda $0107                                */
        0x85,  0x01,         /*     sta $01                                  */
        0xa5,  0xe0,         /*     lda $e0  ;                               */
        0xc9,  0x10,         /*     cmp #16  ;                               */
        0xd0,  0x0d,         /*     bne +                                    */
        0xa5,  0xc7,         /*     lda $c7                                  */
        0xc9,  ss_lvl,       /*     cmp ss_lvl                               */
        0xb0,  0x07,         /*     bcs +                                    */
        0x0a,                /*     asl                                      */
        0x0a,                /*     asl                                      */
        0x0a,                /*     asl                                      */
        0x0a,                /*     asl                                      */
        0x0a,                /*     asl                                      */
        0x85,  0x00,         /*     sta $00                                  */
        0x20,  0xcb,  0xc7,  /* +   jsr b3_c7cb                              */
        0xef,                /*     hex ef                                   */
        0xa5,  0x00,         /*     lda $00                                  */
        0x18,                /*     clc                                      */
        0x65,  0xba,         /*     adc $ba                                  */
        0x85,  0xba,         /*     sta $ba                                  */
        0xa5,  0x01,         /*     lda $01                                  */
        0x65,  0xbb,         /*     adc $bb                                  */
        0x85,  0xbb,         /*     sta $bb                                  */
        0x90,  0x06,         /*     bcc +                                    */
        0xa9,  0xff,         /*     lda #$ff                                 */
        0x85,  0xba,         /*     sta $ba                                  */
        0x85,  0xbb,         /*     sta $bb                                  */
        0xad,  0x08,  0x01,  /* +   lda $0108                                */
        0x85,  0x00,         /*     sta $00                                  */
        0xad,  0x09,  0x01,  /*     lda $0109                                */
        0x85,  0x01,         /*     sta $01                                  */
        0x20,  0xcb,  0xc7,  /*     jsr b3_c7cb                              */
        0xf0,                /*     hex f0                                   */
        0xa5,  0x00,         /*     lda $00                                  */
        0x18,                /*     clc                                      */
        0x65,  0xbc,         /*     adc $bc                                  */
        0x85,  0xbc,         /*     sta $bc                                  */
        0xa5,  0x01,         /*     lda $01                                  */
        0x65,  0xbd,         /*     adc $bd                                  */
        0x85,  0xbd,         /*     sta $bd                                  */
        0x90                 /*     bcc b3_ea63                              */
    );
}

/**
 * Makes metal slimes always have a chance to run from the hero
 *
 * @param rom The rom struct
 */
static void scared_metal_slimes(dw_rom *rom)
{

    if (!SCARED_SLIMES(rom)) {
        return;
    }

    printf("Terrorizing the Metal Slimes...\n");
    /* having the carry set upon returning gives the enemy a chance to run */
    add_hook(rom, JSR, 0xefba, SCARED_SLIMES);
}

/**
 * With Princess Coordinates or X Search Spot on, Gwaelin no longer gives Gwaelin's Love (it took a bag slot). Skips
 * the add and the "bag is full, she takes an item" step, then goes on to the farewell text. Cursed Princess needs
 * that full-bag step, so it keeps Love.
 *
 * @param rom The rom struct
 */
static void remove_gwaelins_love(dw_rom *rom)
{
    if (!LOVE_REMOVED(rom))
        return;

    /* lda #8 : jsr $e01b : cpx #4 : bne $d3ef  ->  jmp $d3ef. Nothing else jumps into $D3BF-$D3EE (the Love add
     * and the full-bag step), so it is free space; sorted_inventory() skips its $D3E8 hook. */
    vpatch(rom, 0xd3bc, 3, 0x4c, 0xef, 0xd3);
    memset(&rom->content[0xd3bf], 0xff, 0xd3ef - 0xd3bf);
}

/**
 * Adds a new goal to give the princess a cursed belt to finish the game
 *
 * @param rom The rom struct
 */
static void cursed_princess(dw_rom *rom)
{

    if (!CURSED_PRINCESS(rom))
        return;

    printf("The princess shall be cursed...\n");

    /* new dialogue */
    set_text(rom, 0x9f40, "Oh my, what a lovely corset.           ");
    /* Change a few jump addresses */
    add_hook(rom, JSR, 0xd3dc, STORE_PRINCESS_ITEM);
    add_hook(rom, JMP, 0xd40d, CURSED_PRINCESS_CHECK);
}

/**
 * Adds a new goal: bring the princess to the Dragonlord and join him to win
 *
 * @param rom The rom struct
 */
static void threes_company(dw_rom *rom)
{
    if (!THREES_COMPANY(rom))
        return;

    printf("Shall we join the Dragonlord?\n");

    set_text(rom, 0x9f69, "`I have some great ideas to spruce up this place."
            "\xfd\xfbI was thinking of putting in some new curtains, maybe a "
            "hot tub, a disco ball over here=/ ");
    vpatch(rom, 0x0d509,    4,
            0xea,               /* NOP       ; Don't reset the quest byte    */
            0xea,               /* NOP       ; So we know if Gwaelin is here */
            0x85,  0xe4         /* STA $E4   ; Original Code                 */
    );
    add_hook(rom, JSR, 0xd50d, THREES_COMPANY_CHECK);
    vpatch(rom, 0x0d510, 1, 0xea);
}

/**
 * Dragonlord learned from the best and will But Thou Must you
 *
 * @param rom The rom struct
 */
static void not_sharing_the_world(dw_rom *rom)
{
    if (THREES_COMPANY(rom))
    {
        /* Lives in free space because the stat reset starts right after the dialogs. */
        const uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, 19);
        vpatch(rom, newcode, 19,
            0xa5, 0xdf, // LDA PlayerFlags
            0x4a,       // LSR
            0xb0, 0x03, // BCS: → carry was set, so rightmost bit was set, so we're carrying Gwaelin, skip the following JMP
            0x4c, 0xbd, 0xd4, // JMP Really? Not carrying the princess so we're looping
            0x20, 0xcb, 0xc7, 0xca, 0x20, 0xcb, 0xc7, 0xc2, // Two original dialogs
            0x4c, 0xef, 0xd4 // JMP to the original stat reset
        );
        vpatch(rom, 0xd4e7, 3, 0x4c, newcode & 0xff, newcode >> 8);
    }
    else
        vpatch(rom, 0xd4e7, 3, 0x4c, 0xbd, 0xd4); // JMP Really?
}

/**
 * Adds a new goal to bring the princess the radish vendor to finish the game
 *
 * @param rom The rom struct
 */
static void radish_finish(dw_rom *rom)
{
    if (!RADISH_FINISH(rom))
        return;

    uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, 33);

    printf("The princess is craving radishes...\n");

    // Hook into original dialogue processing code:
    vpatch(rom, 0xd193, 3, 0x4c, newcode & 0xff, (newcode >> 8) & 0xff); // JMP newcode

    vpatch(rom, newcode, 33,
        0x48,       // pha (original code overwritten by hook, part 1/2)
        0xc9, 0x45, // CMP 0x45 is radish dialog control byte
        0xd0, 0x17, // BNE NEXT
        0xa5, 0xdf, // It is radish dialogue! Check if we rescued Gwaelin. lda zeropage status bits
        0x4a,       // lsr: the Gwaelin bit goes to carry (NEXT reloads A)
        0x90, 0x12, // bcc NEXT, Player is not carrying Gwaelin, move ahead

        0x20, 0xcb, 0xc7, 0x74, // Display radish
        0xa9, 0x03,             // lda window type (command)
        0x20, 0xa2, 0xa7,       // jsr that removes it from screen
        0xa9, 0x00,             // lda window type (popup)
        0x20, 0xa2, 0xa7,       // jsr that removes it from screen
        0x68,                   // pla: the pha above is never balanced on this path (the original code pulls it later)
        0x4c, 0xb8, 0xcc,       // jmp to ending

        // NEXT
        0xa5, 0xdf,     // LDA PlayerFlags (original code overwritten by hook, part 2/2)
        0x4c, 0x96, 0xd1// JMP back to original code
    );
}

/**
 * Makes all caves visible without using radiant or a torch.
 *
 * @param rom The rom struct
 */
static void permanent_torch(dw_rom *rom)
{
    if (!PERMANENT_TORCH(rom))
        return;

    printf("Illuminating all the caves...\n");

    vpatch(rom, 0x2f18,    2,
            0xa9,  0x03         /* LDA #$03  ; Set light radius to 3 instead */
                                /*           ; of 1 when loading map         */
    );
    vpatch(rom, 0xca60,    2,
            0xc9, 0x03          /* CMP #$03  ; Don't decrease the light */
                                /*           ; radius if it's 3. */
    );
}

/**
 * Bigger Radiant: the full radius 7 lasts twice as long (160 steps, vanilla 80), and the spell starts growing
 * from radius 5 instead of 3 in a cave (vanilla adds 2 to the current radius).
 * The vanilla grow loop adds 2 each pass until the radius is 7, so 5 is set once, before the loop, by a stub
 * that takes the place of the JSR $A7A2 just before it. Setting it inside the loop kept it at 5 forever.
 *
 * @param rom The rom struct
 */
static void bigger_radiant(dw_rom *rom)
{
    const uint8_t stub[9] = {
        0xa9, 0x05,         /* LDA #$05  ; radius 5                       */
        0x85, 0xd0,         /* STA $D0   ; the radius                     */
        0xa9, 0x00,         /* LDA #$00  ; A as the LDA #$00 at $DA78 left it */
        0x4c, 0xa2, 0xa7    /* JMP $A7A2 ; the call it replaces, as a tail call */
    };
    uint16_t at;

    if (!BIGGER_RADIANT(rom))
        return;

    printf("Making radiant bigger...\n");

    at = find_free_space(rom->content, FIXED_FREE_START, sizeof stub);
    patch(rom, at, sizeof stub, stub);
    vpatch(rom, 0xda7a, 3, 0x20, at & 0xff, (at >> 8) & 0xff); /* JSR stub, in place of JSR $A7A2 */
    vpatch(rom, 0xda6b, 1, 0xa0); /* LDA #$A0: radius 7 lasts 160 steps before it shrinks, vanilla $50 (80) */
}

/**
 * Discounts all weapon and armor prices..
 *
 * @param rom The rom struct
 */
static void summer_sale(dw_rom *rom)
{
    size_t i;
    double discount;

    if (!SUMMER_SALE(rom))
        return;

    for (i=0; i < 17; i++) {
        /* if it's a maybe flag, only apply 50% of the time... or something else */
        if (SUMMER_SALE(rom) & 0xAA)
        {
             if(    (SUMMER_SALE_CHANCE(rom) == 0 && mt_rand_double_ranged(0.0, 1.0) > 0.5)
                 || (SUMMER_SALE_CHANCE(rom) == 1 && mt_rand_double_ranged(0.0, 1.0) > 0.125)
                 || (SUMMER_SALE_CHANCE(rom) == 2 && mt_rand_double_ranged(0.0, 1.0) > 0.25)
                 || (SUMMER_SALE_CHANCE(rom) == 3 && mt_rand_double_ranged(0.0, 1.0) > 0.75)
             ) continue;
        }
        discount = mt_rand_double_ranged(0.35, 0.65);
        {
            uint16_t orig = rom->weapon_prices[i];
            uint16_t sale = (uint16_t)(orig * discount);
            rom->weapon_price_display[i] = rom->weapon_prices[i] = sale;
            spoiler_record_sale((uint8_t)i, orig, sale);
        }
    }
}

/**
 * Modifies the status window to show a death counter
 *
 * @param rom The rom struct
 */
static void death_counter(dw_rom *rom)
{

    if (!DEATH_COUNTER(rom))
        return;

    /* hook the stats display code */
    add_hook(rom, JSR, 0x6378, DISPLAY_DEATHS);

    /* patch the status window pointer */
    vpatch(rom, 0x06f6e,    1,  0xcb);

    /* patch the pop-up stats window and status window */
    vpatch(rom, 0x06fb1,    1,  0x07);
    vpatch(rom, 0x06fc7,   12,
            0x27,  0x99,  0xff,  0xff,  0x21,  0x0b,  0x14,  0x35,  0x88,
            0x85,  0xb1,  0x85);
}

/**
 * Adds a row under the deaths in the pop-up stats window: herbs, then keys, the same order as the item menu.
 * Runs after death_counter. The window moves to the fixed bank, where there is room.
 *
 * @param rom The rom struct
 */
static int pc_win;
static uint16_t pc_cpu(int at);

static void key_herb_counter(dw_rom *rom)
{
    /* LV to E rows of the original window, which stay where they are. */
    const size_t rows = 0x6fc7 - 0x6fb4;
    uint16_t window;
    const uint16_t chain = rom->content[0x6379] | (rom->content[0x637a] << 8);
    const uint16_t size = (uint16_t)(4 + rows + (DEATH_COUNTER(rom) ? 2 : 0) + 5);
    uint16_t c, e, w;
    int in_bank1;

    if (!KEY_HERB_COUNTER(rom))
        return;
    /* Window data is read with bank 1 mapped, as the vanilla windows at $AFB4 are, so bank 1's spare room comes
     * first and keeps the fixed bank for Theme Music's hooks. */
    if (pc_win >= 0) {   /* Princess Coordinates holds room for this window (princess_coordinates_room) */
        w = (uint16_t)pc_win;
        window = pc_cpu(pc_win);
    } else {
        in_bank1 = search_free_space(rom->content, 0x7f0a, BANK_1_FREE_END, size);
        w = in_bank1 >= 0 ? (uint16_t)in_bank1 : find_free_space(rom->content, FIXED_FREE_START, size);
        window = in_bank1 >= 0 ? (uint16_t)(w + 0x4000) : w;
    }

    /* The window starts one block higher, so its bottom stays clear of the battle text. */
    vpatch(rom, w, 4, 0x01, DEATH_COUNTER(rom) ? 0x08 : 0x07, 0x08, 0x11);
    w += 4;
    patch(rom, w, rows, &rom->content[0x6fb4]);
    w += rows;
    if (DEATH_COUNTER(rom)) {
        vpatch(rom, w, 2, 0x27, 0x99);            /* D nnnnn */
        w += 2;
    }
    vpatch(rom, w, 5, 0x2b, 0x9b, 0x82, 0x2e, 0x9a); /* H n  K n (herbs first, as in the item menu), with n under the other numbers */
    vpatch(rom, 0x6f6c, 2, LO(window), HI(window));

    /* The cleanup after a fight only clears the area under the original window.
     * Have it also close this window, or its raised top row stays on the map. */
    /* $EE7A already calls close_window at $A7A2, which is bank 0 code (it far-calls bank 1), so bank 0 is mapped
     * here and the code can sit in the spare end of the map ($9D5D-$A652), keeping the fixed bank for Theme
     * Music's hooks (Archipelago builds are short there). */
    {
        const int in_map = search_free_space(rom->content, 0x1d5d, 0x2653, 10);

        e = in_map >= 0 ? (uint16_t)in_map : find_free_space(rom->content, FIXED_FREE_START, 10);
        vpatch(rom, e, 10,
            0xa9, 0x0b, 0x20, 0xa2, 0xa7,         /* lda #$0b : jsr close_window */
            0xa9, 0x00, 0x4c, 0xa2, 0xa7);        /* lda #$00 : jmp close_window (pop-up) */
        if (in_map >= 0)
            e = (uint16_t)(e + 0x8000);
    }
    vpatch(rom, 0xee7d, 5, 0x20, LO(e), HI(e), 0xea, 0xea);

    /* Codes $9A and $9B share the gold code's slot, so they arrive at its hook. */
    c = find_free_space(rom->content, FIXED_FREE_START, 22);
    vpatch(rom, c, 22,
        0xad, 0xdf, 0x64, 0xc9, 0x02, 0xb0, 0x03, /* gold or deaths: the old code */
        0x4c, LO(chain), HI(chain),
        0xaa, 0xa9, 0x01, 0x8d, 0xe2, 0x64,       /* one digit */
        0xb5, 0xbd, 0x8d, 0xca, 0x64,             /* code $9A prints $BF (keys), $9B prints $C0 (herbs) */
        0x60);
    vpatch(rom, 0x6378, 3, 0x20, LO(c), HI(c));
}

/**
 * Modifies the level up routine to display the spells learned rather than
 * just indicating that you have learned a spell
 *
 * @param rom The rom struct
 */
static void show_spells_learned(dw_rom *rom)
{
    /* patch the level up text */
    vpatch(rom, 0x0ae97,    1,  0xfb); /* replace CR with wait arrow */
    set_text(rom, 0xaeab, "the spell \xf6"); /* F6 = spell name */

    vpatch(rom, 0x03fe0,   14,
                                /* save_spells:                              */
            0xa5,  0xce,        /*   lda $ce     ; load current spells (lo)  */
            0x85,  0xdc,        /*   sta $dc     ; store at $dc              */
            0xa5,  0xcf,        /*   lda $cf     ; load current spells (hi)  */
            0x85,  0xdd,        /*   sta $dd     ; store at $dd              */
            0x4c,  0x50,  0xf0, /*   jmp b3_f050 ; update to new level stats */
            0xff,  0xff,  0xff);
    vpatch(rom, 0x0ea76,    3,
            0x20, 0xe0,  0xbf   /*   jsr save_spells                         */
            );
    vpatch(rom, 0x0eae6,   46,
            0xa0,  0x10,        /*   ldy #$10    ; Start at 16               */
            0xa5,  0xdc,        /*   lda $dc     ; load old spells known     */
            0x45,  0xce,        /*   eor $ce     ; xor with new spells known */
            0x48,               /* - pha         ; push on the stack         */
            0x29,  0x01,        /*   and #1      ; is the current spell new? */
            0xf0, 0x0b,         /*   beq +       ; no, go to next spell      */
            0x98,               /*   tya         ; transfer the index to A   */
            0x48,               /*   pha         ; push to the stack         */
            0x20,  0xf0,  0xdb, /*   jsr b3_dbf0 ; prepare spell name        */
            0x20,  0xcb,  0xc7, /*   jsr b3_c7cb ; print new spell text      */
            0xf2,               /*   hex f2                                  */
            0x68,               /*   pla         ; pull the Y value          */
            0xa8,               /*   tay         ; transfer to Y             */
            0x68,               /* + pla         ; pull stored new spells    */
            0x4a,               /*   lsr         ; shift right               */
            0xc8,               /*   iny         ; increment spell index     */
            0xc0,  0x1a,        /*   cpy #$1a    ; if Y is 26, we're done    */
            0xf0,  0x0c,        /*   beq +                                   */
            0xc0,  0x18,        /*   cpy #$18    ; if Y is 18,               */
            0xd0,  0xe5,        /*   bne -       ;                           */
            0xa5,  0xdd,        /*   lda $dd     ; load second spell byte    */
            0x45,  0xcf,        /*   eor $cf     ; xor with new spells       */
            0x29,  0x03,        /*   and #$3     ; we only need 2 bits here  */
            0xd0,  0xdd,        /*   bne -       ; if it's not empty,        */
            0xea,               /*   +           ;    continue               */
            0xea,               /*   nop                                     */
            0xea,               /*   nop                                     */
            0xea,               /*   nop                                     */
            0xea                /*   nop                                     */
                                /*   +                                       */
        );
}

/**
 * Other various patches for gameplay, such as silver harp enemies, town and
 * dungeon map changes and moving some NPCs.
 *
 * @param rom The rom struct
 */
/* The name entry loop ($AE08..$AE16) ends when the name is full, which END also sets ($6504 = 8). A name of only
 * blanks ($60 or $5F, what FindNameEnd trims) has 0 letters, so start the entry over instead. Replaces the
 * JSR $AEB2 (is the name full) at $AE0E. In the fixed bank because bank 1 has no room left. It only runs while
 * bank 1 is mapped, so it may call $AEB8 (draw the cursor). */
static void no_blank_name(dw_rom *rom)
{
    static const uint8_t code[35] = {
        0xad, 0x04, 0x65, 0xc9, 0x08, 0x90, 0x19,   /* lda $6504 : cmp #8 : bcc done (carry clear) */
        0xa2, 0x07,                                 /* ldx #7 */
        0xbd, 0xca, 0x64, 0xc9, 0x60, 0xf0, 0x04,   /* loop: lda $64ca,x : cmp #$60 : beq next */
        0xc9, 0x5f, 0xd0, 0x0d,                     /* cmp #$5f : bne found */
        0xca, 0x10, 0xf2,                           /* next: dex : bpl loop */
        0xa9, 0x00, 0x8d, 0x04, 0x65,               /* all blank: lda #0 : sta $6504 */
        0x20, 0xb8, 0xae, 0x18, 0x60,               /* jsr $aeb8 (cursor) : clc : rts (not full, so asks again) */
        0x38, 0x60                                  /* found: sec : rts (full) */
    };
    int at;

    static const uint8_t vanilla_jsr[3] = {0x20, 0xb2, 0xae};

    if (memcmp(&rom->content[0x6e0e], vanilla_jsr, 3) || rom->content[0x6eb2] != 0xad) {
        printf("Blank names not stopped: the name entry code is not vanilla.\n");
        return;
    }
    at = dwr_try_free_space(rom->content, FIXED_FREE_START, sizeof(code));
    if (at < 0) {
        printf("No room in the fixed bank to stop blank names.\n");
        return;
    }
    memcpy(&rom->content[at], code, sizeof(code));
    vpatch(rom, 0x6e0e, 3, 0x20, LO(at), HI(at));
}

static void other_patches(dw_rom *rom)
{
    printf("Applying various patches...\n");

    /* Replace "Thou cannot enter here.". If a player finds this, it's a bug */
    set_text(rom, 0x8256, "Thou hast found a bug/ ");

    /* Faster town sprite drawing, same results. The NPC sprite builder runs every frame and was the
     * game's biggest cost while walking in towns, which left little time for the music.
     * 1. $B6CE: the sprite pointer's high byte was raised by counting $24 down to 0 one step at a time;
     *    add it in one go instead. A, Z and N end the same; none of its callers ($B724, $B998, $C0D4)
     *    reads the carry or overflow before setting it.
     * 2. $B9ED: the loop that hides unused sprite slots tested Y at the top of every pass; test it once,
     *    then loop on the increment. The sec keeps the carry set as the old cpy #0 left it. */
    {
        static const uint8_t ptr_in[12] = {0xa5, 0x24, 0xf0, 0x07, 0xe6, 0x23, 0xc6, 0x24, 0x4c, 0xce, 0xb6, 0x60};
        static const uint8_t hide_in[14] = {0xc0, 0x00, 0xf0, 0x0a, 0x99, 0x00, 0x02, 0xc8, 0xc8, 0xc8, 0xc8,
                                            0x4c, 0xed, 0xb9};
        if (!memcmp(&rom->content[0x36ce], ptr_in, sizeof(ptr_in)))
            vpatch(rom, 0x036ce, 12, 0xa5, 0x23, 0x18, 0x65, 0x24, 0x85, 0x23, 0xa9, 0x00, 0x85, 0x24, 0x60);
        if (!memcmp(&rom->content[0x39ed], hide_in, sizeof(hide_in)))
            vpatch(rom, 0x039ed, 14, 0xc0, 0x00, 0xf0, 0x0a, 0x99, 0x00, 0x02, 0xc8, 0xc8, 0xc8, 0xc8,
                   0xd0, 0xf7, 0x38);
    }

    /* convert PRG1 to PRG0 */
    vpatch(rom, 0x03f9e, 2,  0x37,  0x32);
    vpatch(rom, 0x0af6c, 1,  0xef);

    /* open the fairy water shop in breconnary */
    vpatch(rom, 0x0074e, 1,  0x6f);
    vpatch(rom, 0x0076c, 1,  0x6f);
    vpatch(rom, 0x0077a, 1,  0x46);

    /* make search actually open a chest */
    vpatch(rom, 0xe1dc, 2, 0xfd, 0xe1);

    /* The game remembers the chests opened since the last overworld visit in 8 slots ($601C-$602B, (x, y) each) and
     * $E39A looks for an empty one from slot 0. When all 8 are used it returns without storing, the chest never
     * closes and TAKE pays out again. A trip can hold more than 8 chests with Stair Shuffle or Random Chest
     * Locations. The new loop looks from slot 7 down and, when none is empty, falls out with X at 0 to store over
     * slot 0. The new chest always closes. The chest it replaces is the one opened just before, which shows again
     * when its map reloads. $AD2B reads all 8 slots, so their order does not matter. */
    {
        static const uint8_t slot_in[17] = {0xa2, 0x00, 0xbd, 0x1c, 0x60, 0x1d, 0x1d, 0x60, 0xf0,
                                            0x07, 0xe8, 0xe8, 0xe0, 0x10, 0xd0, 0xf2, 0x60};
        if (!memcmp(&rom->content[0xe39a], slot_in, sizeof(slot_in)))
            vpatch(rom, 0xe39a, 17, 0xa2, 0x0e, 0xbd, 0x1c, 0x60, 0x1d, 0x1d, 0x60, 0xf0,
                   0x07, 0xca, 0xca, 0xd0, 0xf4, 0xea, 0xea, 0xea);
    }

    /* Have the jerk take the token along with staff & stones */
    vpatch(rom, 0x0d383,    2,  0xd5,  0xbf); /* jump to new code below */
    vpatch(rom, 0x03fd5,    8,
            0x20,  0x4b,  0xe0, /* JSR $E04B ; replace the rewritten code    */
            0xa9,  0x07,        /* LDA #$07  ; remove token from inventory   */
            0x4c,  0x4b,  0xe0  /* JMP $E04B ; jump to remove code           */
    );

    vpatch(rom, 0xde23, 10, /* Changes the enemies summoned by the harp.     */
        0x29, 0x7,          /* AND #$07    ; limit the random number to 0-7  */
        0xaa,               /* TAX         ; move value to the X register    */
        0xbd, 0x54, 0xf5,   /* LDA #F554,X ; load a monster from zone 1-2    */
        0xea,               /* NOP         ; fill in the rest with NOP       */
        0xea,               /* NOP                                           */
        0xea,               /* NOP                                           */
        0xea                /* NOP                                           */
    );
    vpatch(rom, 0x42a, 1, 0x47);  /* add new stairs to the throne room */
    vpatch(rom, 0x2a9, 1, 0x45);  /* add new stairs to the 1st floor */
    vpatch(rom, 0x2c7, 1, 0x66);  /* add a new exit to the first floor */
    /* replace the charlock loop stairs with some for tantegel */
    vpatch(rom, 0xf437, 3, 5, 1, 8);
    vpatch(rom, 0xf4d0, 3, 4, 1, 7);
    set_dungeon_tile(rom, CHARLOCK_CAVE_6, 9, 0, DUNGEON_TILE_BRICK);
    /* Sets the encounter rate of Zone 0 to be the same as other zones. */
    vpatch(rom, 0xcebf, 3, 0x4c, 0x04, 0xcf);  /* skip over the zone 0 code */
    /* $CEC2-$CED7, the rest of the zone 0 code, is now never reached ($CED8 has its own entry
     * from $CE80), so it is free space. */
    memset(&rom->content[0xcec2], 0xff, 0xced8 - 0xcec2);
    vpatch(rom, 0xe74d, 1, 9);  /* buff the hurt spell */
    vpatch(rom, 0xdbc1, 1, 18);  /* buff the heal spell */

    /* fixing some annoying roaming npcs */
    // This will be handled by npc_shenanigans
    //vpatch(rom, 0x18ee, 1, 0xa7); /* move the stupid old man from the item shop */
    vpatch(rom, 0x90f,  1, 0x6f); /* quit ignoring the customers */
    vpatch(rom, 0x93c,  1, 0x6f); /* quit ignoring the customers */
    //vpatch(rom, 0x17a2, 3, 0, 0, 0); /* delete roaming throne room guard */

    if (!BUILD_OPTIONS(rom))
        vpatch(rom, 0xf131, 2, 0x69, 0x03); /* Lock the stat build modifier at 3 */

    /* I always hated this wording */
    set_text(rom, 0xad85,  "The spell had no effect");

    /* Disable the continue thy quest? dialogue */
    /* Jump over it instead of filling it with NOPs, and free the rest. $D446 must stay an
     * instruction start: the bne at $D43D and the return from jsr $C7C5 land there. */
    vpatch(rom, 0xd446, 3, 0x4c, 0x5f, 0xd4);  /* jmp $d45f */
    memset(&rom->content[0xd449], 0xff, 0xd45f - 0xd449);
}

/* The run bank's window 4 Up routine (a content index), or 0 when this ROM has none. It owns the hook at $69E0. */
static uint16_t run_bank_up_code = 0;

static int search_free_space(uint8_t *content, uint16_t start, uint16_t end, uint16_t n);

/* Copies code into bank 1 free space. Returns its CPU address, or 0 when it does not fit. */
static uint16_t place_bank1(dw_rom *rom, const uint8_t *code, uint16_t n)
{
    int at = search_free_space(rom->content, 0x7f0a, BANK_1_FREE_END, n);

    if (at < 0)
        return 0;
    memcpy(&rom->content[at], code, n);
    return (uint16_t)(at + 0x4000);
}

/**
 * Wraps the cursor of the name entry letters (window $0B: 11 columns, rows 0-5, the last row holds columns
 * 0-6 and 9) on all 4 edges. Part of Menu Wrapping, so it runs after the checksum. Its 42 new bytes go in bank 1,
 * or the fixed bank when bank 1 is full; with neither it is left out. The rest reuses vanilla bytes in place.
 * $D8/$D9 = cursor column/row, $64F2/$64F3 = its tile offset (1 + 2 * column, 2 + 2 * row for the letters).
 * Call only after the menu wrap code is written: Up and Down come in through its map 0 paths.
 */
static void name_entry_wrap(dw_rom *rom)
{
    static const uint8_t down_in[13] = {0x20, 0x30, 0xab, 0xad, 0xdc, 0x64, 0xc9, 0x0b, 0xd0, 0x03, 0x20, 0x3f, 0xab};
    static const uint8_t snap_in[4] = {0xa5, 0xd9, 0xc9, 0x04}, left_in[4] = {0xa5, 0xd8, 0xf0, 0x36};
    uint8_t code[42] = {
        /* 00 check: return to the caller of the cursor routine unless this is the letter window (vanilla
         *           pla pla lda $d7 rts at $A9C7), else erase the cursor ($AB30) */
        0xad, 0xdc, 0x64, 0xc9, 0x0b, 0xf0, 0x03, 0x4c, 0xc7, 0xa9, 0x4c, 0x30, 0xab,
        /* 0d left/right: column 0 goes to 10, any other column (the last one) to 0 */
        0x20, 0, 0, 0xa5, 0xd8, 0xf0, 0x02, 0xa9, 0x0a, 0x49, 0x0a, 0x4c, 0x2a, 0xaa,
        /* 1b up/down: row 0 goes to 5 and row 5 to 0. The end of the vanilla move down ($AA41) adds 1 row,
         *             so hand it the row before (X) and that row's offset less 2 (A = 2 * the new row). */
        0x20, 0, 0, 0xa5, 0xd9, 0x49, 0x05, 0xaa, 0xca, 0x86, 0xd9, 0x0a, 0x4c, 0x41, 0xaa
    };
    uint8_t *k = rom->content;
    uint16_t at, ix, lr, ud;

    if (memcmp(&k[0x6a27], down_in, 13) || memcmp(&k[0x6b3f], snap_in, 4) || memcmp(&k[0x6a73], left_in, 4)
            || k[0x6a49] != 0x20 || k[0x6aec] != 0xd0 || k[0x6aff] != 0xf0)
        return;
    /* Bank 1 first; the fixed bank also works, since bank 1 is mapped whenever this code runs. */
    at = place_bank1(rom, code, sizeof(code));
    if (at) {
        ix = at - 0x4000;
    } else {
        const int f = dwr_try_free_space(k, FIXED_FREE_START, sizeof(code));
        if (f < 0) {
            printf("No room in bank 1 or the fixed bank to wrap the name entry cursor.\n");
            return;
        }
        ix = at = (uint16_t)f;
        memcpy(&k[ix], code, sizeof(code));
    }
    lr = at + 0x0d; ud = at + 0x1b;
    k[ix + 0x0e] = k[ix + 0x1c] = at & 0xff;
    k[ix + 0x0f] = k[ix + 0x1d] = at >> 8;

    /* The snap to the last row's columns ($AB3F) now runs after a move instead of before a move down, so the
     * wraps can use it: on row 5, column 7 becomes 6 and columns 8-10 become 9. No other window has a column
     * past 1, so it no longer checks the window type. Then $AB52 sets a column, $AB5B snaps and draws, and
     * $AB61 is the jump the 2 "cannot move right" branches now take. */
    vpatch(rom, 0x6b3f, 37,
        0xa5, 0xd9, 0xc9, 0x05, 0xd0, 0x15, 0xa5, 0xd8, 0xc9, 0x07, 0x90, 0x0f, 0xf0, 0x03,
        0xa9, 0x09, 0x2c, 0xa9, 0x06,                               /* lda #9, or lda #6 through the bit skip */
        /* ab52 */ 0x85, 0xd8, 0x0a, 0x09, 0x01, 0x8d, 0xf2, 0x64, 0x60,
        /* ab5b */ 0x20, 0x3f, 0xab, 0x4c, 0x35, 0xab,
        /* ab61 */ 0x4c, lr & 0xff, lr >> 8);
    k[0x6aed] = 0x73;                                               /* $AAEC: last row, column 9 */
    k[0x6b00] = 0x60;                                               /* $AAFF: the last column */
    /* The move down: its type check and early snap ($AA2A-$AA33) are gone, it erases at $AA31 and ends in the
     * snap and draw. $AA27 is now the jump "cannot move left" takes, and $AA2A sets the wrapped column. */
    vpatch(rom, 0x6a27, 13, 0x4c, lr & 0xff, lr >> 8, 0x20, 0x52, 0xab, 0x4c, 0x5b, 0xab, 0xea, 0x20, 0x30, 0xab);
    vpatch(rom, 0x6a49, 3, 0x4c, 0x5b, 0xab);
    k[0x6a76] = 0xb0;                                               /* $AA75: beq $AA27 */
    k[0x7ec4] = k[0x7ef7] = 0x31;                                   /* the menu wrap's jmp $AA27 -> $AA31 */
    /* Map 0 paths of the menu wrap. Up: row > 0 moves up ($7EC6), row 0 wraps. Down: wraps on the last row. */
    vpatch(rom, 0x7efb, 7, 0xa5, 0xd9, 0xd0, 0xc7, 0x4c, ud & 0xff, ud >> 8);
    vpatch(rom, 0x7f02, 8, 0x68, 0xc5, 0xd9, 0xd0, 0xef, 0x4c, ud & 0xff, ud >> 8);
}

/**
 * Enables top to bottom wrapping of the menu cursor. It changes no gameplay, so it runs after the checksum.
 * It writes fixed addresses ($69E0, $6A23 and $7EA0-$7F09, which no other code uses); only name_entry_wrap()
 * takes free space (42 bytes of bank 1 or the fixed bank).
 *
 * @param rom The rom struct.
 */
static void dwr_menu_wrap(dw_rom *rom)
{
    if (!MENU_WRAP(rom))
        return;

    printf("Enabling menu cursor wrap-around...\n");

    /* implement up/down wraparound for most menus (from @gameboy9) */
    if (run_bank_up_code)
        /* The run bank's Up routine replaced the hook at $69E0 and runs the old code for other windows. */
        vpatch(rom, run_bank_up_code + 7, 5, 0x4c, 0xa0, 0xbe, 0xea, 0xea);
    else
        vpatch(rom, 0x69e0, 4,
            /* 69e0 */
            0x4c, 0xa0, 0xbe,  /* JMP $BEA0 */
            0xea               /* NOP */
        );
    vpatch(rom, 0x6a23, 4,
        /* 6a23: */
        0x4c, 0xcd, 0xbe,  /* JMP $BECD */
        0xea               /* NOP */
    );
    /* Content addresses: $7EA0 is CPU $BEA0 in bank 1. */
    vpatch(rom, 0x7ea0, 42,
        /* 7ea0: */
        0xa5, 0x45,        /* LDA $0045 ; Load the map number */
        0xf0, 0x57,        /* BEQ $7EFB ; if it's 0 (the title screen), jump to $7EFB */
        0xad, 0xe5, 0x64,  /* LDA $64E5 ; load ??? */
        0xc9, 0x04,        /* CMP #$04  ; compare to ??? */
        0xf0, 0x1e,        /* BEQ $7EC9 ; if equal branch to $7EC9 (return) */
        0x20, 0x30, 0xab,  /* JSR $AB30 ; call $AB30 */
        0xa5, 0xd9,        /* LDA $00D9 ; load cursor y position */
        0xd0, 0x14,        /* BNE $7EC6 ; if it's not 0, jump to $7EC6 */
        /* 7eb2: */
        0xad, 0xe5, 0x64,  /* LDA $64E5 ; load ? */
        0xe9, 0x03,        /* SBC #$03  ; subtract 3 */
        0x4a,              /* LSR       ; divide by 2 */
        0xe9, 0x00,        /* SBC #$00  ; subtract 0 (?) */
        0x85, 0xd9,        /* STA $00D9 ; set the cursor y position */
        0x0a,              /* ASL       ; multiply by 2 (?) */
        0x6d, 0xf3, 0x64,  /* ADC $64F3 ; add ??? */
        0x8d, 0xf3, 0x64,  /* STA $64F3 ; write to ??? */
        /* 7ec3: */
        0x4c, 0x27, 0xaa,  /* JMP $AA27 ; jump to $AA27 */
        /* 7ec6: */
        0x4c, 0xe4, 0xa9,  /* JMP $A9E4 ; jump to $A9E4 */
        /* 7ec9: */
        0x60               /* RTS       ; return ($7ECA-$7ECC are not reached) */
    );
    vpatch(rom, 0x7ecd, 46,
        /* 7ecd: */
        0x48,              /* PHA       ; push A to stack */
        0xa5, 0x45,        /* LDA $0045 ; Load map number */
        0xf0, 0x30,        /* BEQ $7F02 ; if it's 0, branch to $7F02 */
        /* 7ed2: */
        0xad, 0xe5, 0x64,  /* LDA $64E5 ; load ??? */
        0xc9, 0x04,        /* CMP #$04  ; compare to 4 */
        0xf0, 0x20,        /* BEQ $7EF9 ; if it's 4, branch to $7EF9 */
        0x20, 0x30, 0xab,  /* JSR $AB30 ; jump to $AB30 */
        0x68,              /* PLA       ; pull A from stack */
        0xc5, 0xd9,        /* CMP $00D9 ; compare to the cursor y position */
        0xd0, 0x15,        /* BNE $7EF6 ; if they differ, branch to $7EF6 */
        0xa9, 0x01,        /* LDA #$01  ; set A to 1 */
        /* 7ee3: */
        0x85, 0xd9,        /* STA $00D9 ; set the cursor y position to 1 */
        0xad, 0xf3, 0x64,  /* LDA $64F3 ; load ??? */
        0x29, 0x01,        /* AND #$01  ; limit to only the lowest bit */
        0xd0, 0x02,        /* BNE $7EEE ; if it's odd, branch to $7EEE */
        0x69, 0x02,        /* ADC #$02  ; add 2 */
        /* 7eee: */
        0x69, 0x01,        /* ADC #$01  ; add 1 */
        /* 7ef0: */
        0x8d, 0xf3, 0x64,  /* STA $64F3 ; store at $64F3 */
        0x4c, 0xe4, 0xa9,  /* JMP $A9E4 ; jump to $A9E4 */
        /* 7ef6: */
        0x4c, 0x27, 0xaa,  /* JMP $AA27 ; jump to $AA27 */
        /* 7ef9: */
        0x68,              /* PLA       ; pull A from stack */
        /* 7efa: */
        0x60               /* RTS       ; return */
    );
    vpatch(rom, 0x7efb, 7,
        /* 7efb: */
        0xa5, 0xd9,        /* LDA $00D9 ; load the cursor y position */
        0xf0, 0xfb,        /* BEQ $7EFA ; if it's 0, branch to $7EFA (return) */
        0x4c, 0xe4, 0xa9   /* JMP $A9E4 ; jump to $A9E4 */
    );
    vpatch(rom, 0x7f02, 8,
        /* 7f02: */
        0x68,              /* PLA       ; pull A from stack */
        0xc5, 0xd9,        /* CMP $00D9 ; compare to the cursor y position */
        0xf0, 0xf3,        /* BEQ $7EFA ; if equal, jump to $7EFA (return) */
        0x4c, 0x27, 0xaa   /* JMP $AA27 ; jump to $AA27 */
    );
    name_entry_wrap(rom);
}

/**
 * Rewrites the forced encounter routines to read from a table rather than
 * being hard-coded. This clears enough space to allow for 8 "spikes" rather
 * than the normal 3.
 *
 * @param rom The rom struct.
 */
static void spike_rewrite(dw_rom *rom)
{
    size_t i=0;
    const dw_enemies spike_enemies[] = {
        GREEN_DRAGON, AXE_KNIGHT, BLUE_DRAGON, STONEMAN, ARMORED_KNIGHT,
        RED_DRAGON, GOLEM };
    const size_t spike_enemy_count = sizeof(spike_enemies)/sizeof(dw_enemies);
    uint8_t spikes[] = {
        AXE_KNIGHT, GREEN_DRAGON, GOLEM, SLIME, SLIME, SLIME, SLIME, SLIME };
    /* the unshuffled vanilla map puts the Golem on the road to Cantlin, in spike entry 3 */
    BOOL vanilla = !RANDOM_MAP(rom) && !Z2_MAP(rom) && !LITE_SHUFFLE(rom) && !DEEP_SHUFFLE(rom);
    uint8_t golem_map = vanilla ? OVERWORLD : NO_MAP, golem_x = vanilla ? 73 : 0, golem_y = vanilla ? 100 : 0;

    if (vanilla)
        spikes[3] = GOLEM;
    if (RANDOMIZE_ZONES(rom)) {
        for (i=0; i < 3; i++) {
            spikes[i] = spike_enemies[mt_rand(0, spike_enemy_count-1)];
        }
    }

    /* patch some jump addresses */
    vpatch(rom, 0x03263,    2,  0xca,  0xbf);
    vpatch(rom, 0x0335d,    2,  0xca,  0xbf);
    vpatch(rom, 0x033e9,    2,  0xca,  0xbf);
    vpatch(rom, 0x03515,    2,  0xca,  0xbf);

    /* save the previous tile you were on */
    vpatch(rom, 0x03fca,   11,
            0xa5,  0x3a,       /*   lda X_POS                                */
            0x85,  0xdc,       /*   sta _UNUSED_DC                           */
            0xa5,  0x3b,       /*   lda Y_POS                                */
            0x85,  0xdd,       /*   sta _UNUSED_DD                           */
            0x4c,  0xcc,  0xb1 /*   jmp $b1cc                                */
    );

    /* spike encounter table */
    vpatch(rom, 0x0cd7a, 40,
        /* MAP */
        HAUKSNESS, SWAMP_CAVE, CHARLOCK_THRONE_ROOM, golem_map, NO_MAP, NO_MAP, NO_MAP, NO_MAP,
        /* X */
               18,          4,                   25,   golem_x,      0,      0,      0,      0,
        /* Y */
               12,         14,                   22,   golem_y,      0,      0,      0,      0,
        /* FLAGS */
             0x00,       0x00,                 0x00,   0x80,   0x40,   0x20,   0x10,   0x08,
        /* MONSTER */
        spikes[0], spikes[1], spikes[2], spikes[3], spikes[4], spikes[5], spikes[6], spikes[7]
    );

    /* All three checks below share one search, at $e907. When a spike is at this spot it returns
     * its index in X and A = its flag AND QUEST_PROGRESS, so Z set means the spike is still live.
     * Otherwise it returns X = $ff with N set and Z clear. */

    /* start of a spike encounter. $CD5C-$CD79 is left free; Auto Stairs uses it. */
    vpatch(rom, 0x0cd51, 41,
            0x20, 0x07, 0xe9, /*   jsr find_spike                          */
            0xd0, 0x4c,       /*   bne +done : none here, or already beaten */
            0xbd, 0x9a, 0xcd, /*   lda spike_monster,x                     */
            0x4c, 0xdf, 0xe4, /*   jmp start_combat                        */
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
      );

    /* ran away from a spike encounter */
    vpatch(rom, 0x0e8d4, 108,
            0x20, 0x07, 0xe9, /*    jsr find_spike                           */
            0xd0, 0x67,       /*    bne +done                                */
            0x20, 0xbb, 0xc6, /*    jsr b3_c6bb                              */
            0xa5, 0xdc,       /*    lda _UNUSED_DC                           */
            0x85, 0x3a,       /*    sta X_POS                                */
            0x85, 0x8e,       /*    sta X_POS_2                              */
            0x85, 0x90,       /*    sta $90                                  */
            0xa5, 0xdd,       /*    lda _UNUSED_DD                           */
            0x85, 0x3b,       /*    sta Y_POS                                */
            0x85, 0x8f,       /*    sta Y_POS_2                              */
            0x85, 0x92,       /*    sta $92                                  */
            0xa9, 0x00,       /*    lda #$00      ; No idea what this does   */
            0x85, 0x91,       /*    sta $91       ; but things can break     */
            0x85, 0x93,       /*    sta $93       ; without it. I got it     */
            0xa2, 0x04,       /*    ldx #$04      ; from the return spell    */
            0x06, 0x90,       /* -  asl $90       ; routine.                 */
            0x26, 0x91,       /*    rol $91       ;                          */
            0x06, 0x92,       /*    asl $92       ;                          */
            0x26, 0x93,       /*    rol $93       ;                          */
            0xca,             /*    dex           ;                          */
            0xd0, 0xf5,       /*    bne -         ;                          */
            0xa9, 0x02,       /*    lda #$02      ;                          */
            0x8d, 0x2f, 0x60, /*    sta $602f     ;                          */
            0x4c, 0x97, 0xb0, /*    jmp $b097                                */

            /* e907: find_spike */
            0xa2, 0x07,       /*    ldx #7                                   */
            0xa5, 0x45,       /* -- lda MAP_INDEX                            */
            0xdd, 0x7a, 0xcd, /*    cmp spike_map,x                          */
            0xd0, 0x0e,       /*    bne +                                    */
            0xa5, 0x3a,       /*    lda X_POS                                */
            0xdd, 0x82, 0xcd, /*    cmp spike_x,x                            */
            0xd0, 0x07,       /*    bne +                                    */
            0xa5, 0x3b,       /*    lda Y_POS                                */
            0xdd, 0x8a, 0xcd, /*    cmp spike_y,x                            */
            0xf0, 0x04,       /*    beq found                                */
            0xca,             /* +  dex                                      */
            0x10, 0xe8,       /*    bpl --                                   */
            0x60,             /*    rts : none here, N set, Z clear          */
            0xbd, 0x92, 0xcd, /* found: lda spike_flags,x                    */
            0x25, 0xe4,       /*    and QUEST_PROGRESS                       */
            0x60,             /*    rts                                      */

            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff);

    /* defeated a spike encounter. A found spike whose flag is already set can return N set
     * (flag $80); the bmi then skips setting a flag that is already set. */
    vpatch(rom, 0x0e96b, 36,
            0x20, 0x07, 0xe9, /*   jsr find_spike                            */
            0x30, 0x07,       /*   bmi +                                     */
            0xbd, 0x92, 0xcd, /*   lda spike_flags,x                         */
            0x05, 0xe4,       /*   ora QUEST_PROGRESS                        */
            0x85, 0xe4,       /*   sta QUEST_PROGRESS                        */
            0xa2, 0xff,       /* + ldx #$ff                                  */
            0x4c, 0x8c, 0xe9, /*   jmp past the free bytes                   */
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            0xea,             /*   nop (room for the win hooks at $e98c)     */
            0xea,             /*   nop                                       */
            0xea              /*   nop                                       */
        );
}

/**
 * Determines if an item should be guarded when "treasure guards" is on
 *
 * @param item The item in question
 */
static BOOL should_be_guarded(dw_chest_content item)
{
    switch(item)
    {
        case STONES:
        case HARP:
        case TOKEN:
        case SWORD:
        case ARMOR:
            return TRUE;
        default:
            return FALSE;
    }
}

/**
 * Finishes any in-progress NPC steps before start_combat freezes NPCs at $e576.
 * Battle end clears bit 7 of $8d without completing a step, so a Treasure Guards
 * fight in a town leaves mid-step NPCs out of step until the map reloads.
 *
 * The map redraw at the end of a battle ($ee8d) also moves NPCs, and a pair starts
 * a step when $4f & 15 is 1. The main loop then sets $4f to 0 and cuts that step
 * off, so the redraw runs with $4f at 2, where no step starts.
 *
 * Based on sillydabbit's fix in the dabbit edition (6e310e2), which has the first part.
 */
static void settle_npcs_for_battle(dw_rom *rom)
{
    static const uint8_t settle[78] = {
        0xa5, 0x8d,        /*      lda $8d                                   */
        0xc9, 0xff,        /*      cmp #$ff        ; no NPCs on this map     */
        0xf0, 0x41,        /*      beq @freeze                               */
        0x8a,              /*      txa             ; keep X for the caller   */
        0x48,              /*      pha                                       */
        0xa2, 0x00,        /*      ldx #$00                                  */
        0xb5, 0x52,        /* @npc: lda $52,x      ; moving/direction/y      */
        0x10, 0x30,        /*      bpl @next       ; not moving              */
        0x29, 0x60,        /*      and #$60                                  */
        0xf0, 0x20,        /*      beq @y_off      ; up: y already changed   */
        0xc9, 0x40,        /*      cmp #$40                                  */
        0xf0, 0x14,        /*      beq @down                                 */
        0xc9, 0x60,        /*      cmp #$60                                  */
        0xf0, 0x08,        /*      beq @x_off      ; left: x already changed */
        0xb5, 0x53,        /*      lda $53,x       ; right: x changes when   */
        0x29, 0xf0,        /*      and #$f0        ; the offset wraps to 0   */
        0xf0, 0x02,        /*      beq @x_off                                */
        0xf6, 0x51,        /*      inc $51,x                                 */
        0xb5, 0x53,        /* @x_off: lda $53,x                              */
        0x29, 0x0f,        /*      and #$0f                                  */
        0x95, 0x53,        /*      sta $53,x                                 */
        0x10, 0x0e,        /*      bpl @stop       ; always                  */
        0xb5, 0x53,        /* @down: lda $53,x     ; down: y changes when    */
        0x29, 0x0f,        /*      and #$0f        ; the offset wraps to 0   */
        0xf0, 0x02,        /*      beq @y_off                                */
        0xf6, 0x52,        /*      inc $52,x                                 */
        0xb5, 0x53,        /* @y_off: lda $53,x                              */
        0x29, 0xf0,        /*      and #$f0                                  */
        0x95, 0x53,        /*      sta $53,x                                 */
        0xb5, 0x52,        /* @stop: lda $52,x                               */
        0x29, 0x7f,        /*      and #$7f        ; clear "moving"          */
        0x95, 0x52,        /*      sta $52,x                                 */
        0xe8,              /* @next: inx           ; 3 bytes per NPC         */
        0xe8,              /*      inx                                       */
        0xe8,              /*      inx                                       */
        0xe0, 0x3c,        /*      cpx #$3c        ; 20 NPCs                 */
        0xd0, 0xc5,        /*      bne @npc                                  */
        0x68,              /*      pla                                       */
        0xaa,              /*      tax                                       */
        0xa5, 0x8d,        /* @freeze: lda $8d     ; replaced code at $e576  */
        0x09, 0x80,        /*      ora #$80                                  */
        0x85, 0x8d,        /*      sta $8d                                   */
        0x60               /*      rts                                       */
    };
    uint8_t hook[6] = { 0x20, 0x00, 0x00, 0xea, 0xea, 0xea };
    int redraw = search_free_space(rom->content, 0x1d5d, 0x2653, 7);   /* bank 0, which holds $b6da */

    /* Both keep out of the fixed bank when they can: Theme Music's hooks need that room in Archipelago builds. */
    if (!dwr_far_place(rom, settle, sizeof(settle), hook)) {
        const uint16_t at = find_free_space(rom->content, FIXED_FREE_START, sizeof(settle));
        patch(rom, at, sizeof(settle), settle);
        hook[1] = LO(at);
        hook[2] = HI(at);
    }
    patch(rom, 0xe576, sizeof(hook), hook);

    if (redraw < 0)
        redraw = find_free_space(rom->content, FIXED_FREE_START, 7);
    vpatch(rom, (uint16_t)redraw, 7,
        0xa9, 0x02,        /*      lda #$02                                  */
        0x85, 0x4f,        /*      sta $4f                                   */
        0x4c, 0xda, 0xb6   /*      jmp $b6da       ; replaced jsr at $ee8d   */
    );
    if (redraw < 0x4000)
        redraw += 0x8000;
    vpatch(rom, 0xee8d, 3, 0x20, LO(redraw), HI(redraw));
}

/**
 * Adds "spike" tiles to chests and search locations that should be guarded
 *
 * @param rom The rom struct
 */
static void treasure_guards(dw_rom *rom)
{
    size_t i, spike_entry = (Z2_MAP(rom) || !RANDOM_MAP(rom)) && !LITE_SHUFFLE(rom) && !DEEP_SHUFFLE(rom) ? 4 : 3;   /* the unshuffled Zelda II and vanilla maps keep entry 3 for the Golem */
    dwr_spike_table *spike = rom->spike_table;
    dw_chest *chest = rom->chests;
    dwr_search_table *search = rom->search_table;

    if (!TREASURE_GUARDS(rom))
        return;

    printf("Adding important treasure guards...\n");
    settle_npcs_for_battle(rom);

    for (i=0; i < 2; i++){
        if(i == 0 && UNGUARDED_OW_SEARCHSPOT(rom)) continue;
        if (should_be_guarded(search->item[i])) {
            /* if it's a maybe flag, only apply about half the time */
            if (TREASURE_GUARDS(rom) == 2 && mt_rand_bool())
                continue;
            spike->map[spike_entry] = search->map[i];
            spike->x[spike_entry] = search->x[i];
            spike->y[spike_entry] = search->y[i];
            do {
                spike->monster[spike_entry] = mt_rand(WYVERN, WIZARD);
            } while(spike->monster[spike_entry] == GOLEM);
            spike_entry++;
        }
    }
    for (i=0; i < CHEST_COUNT; i++){
        if (spike_entry >= 8)
            break;
        if (should_be_guarded(chest[i].item)) {
            /* if it's a maybe flag, only apply about half the time */
            if (chest[i].map == TANTEGEL_THRONE_ROOM
                || (TREASURE_GUARDS(rom) == 2 && mt_rand_bool()))
                continue;
            spike->map[spike_entry] = chest[i].map;
            spike->x[spike_entry] = chest[i].x;
            spike->y[spike_entry] = chest[i].y;
            do {
                spike->monster[spike_entry] = mt_rand(WYVERN, WIZARD);
            } while(spike->monster[spike_entry] == GOLEM);
            spike_entry++;
        }
    }
}

/**
 * Adds hooks for sorting the player inventory when a new item is added.
 *
 * @param rom The rom struct.
 */
static void sorted_inventory(dw_rom *rom)
{
    /* patch some jump addresses */
    add_hook(rom, JSR, 0xd387, SORT_INVENTORY);
    if (!LOVE_REMOVED(rom))     /* with Love removed, $d3bc holds the jmp that skips this call */
        add_hook(rom, JSR, 0xd3be, SORT_INVENTORY);
    if (!LOVE_REMOVED(rom))     /* with Love removed, $d3bf-$d3ee is free space */
        add_hook(rom, JSR, 0xd3e8, SORT_INVENTORY);
    add_hook(rom, JSR, 0xd72b, SORT_INVENTORY);
    add_hook(rom, JSR, 0xd874, SORT_INVENTORY);
    add_hook(rom, JSR, 0xe0f4, SORT_INVENTORY);
//     add_hook(rom, JSR, 0xe13b, SORT_INVENTORY);
    add_hook(rom, JSR, 0xe279, SORT_INVENTORY);

}

/**
 * Enables various hacks to speed up gameplay, such as text and music changes.
 *
 * @param rom The rom struct.
 */
static void dwr_speed_hacks(dw_rom *rom)
{
    if (FAST_TEXT(rom)) {
        printf("Enabling instant text...\n");

        /* speed up the text */
        vpatch(rom, 0x7a33, 3, 0xea, 0xea, 0xea);

        /*
         * Searching on a chest prints "... searched the ground all about." and
         * then loads the chest table into $0320-$039b. Without the per-letter
         * frame wait, that text is still in the PPU buffer at $0300, so the
         * table overwrites it: the line stops after the 10th letter and the 11th
         * becomes the first chest's map number. Wait one frame so the buffer is
         * flushed first. The code goes in the last 6 bytes of the space freed at
         * $e142 (chests.c clears 72 bytes from there).
         */
        vpatch(rom, 0xe1dc, 2, 0x84, 0xe1);  /* JMP $e184 instead of $e1fd */
        vpatch(rom, 0xe184, 6,
            0x20, 0x74, 0xff,  /* JSR $ff74   ; wait for NMI, flushes text */
            0x4c, 0xfd, 0xe1   /* JMP $e1fd   ; continue opening the chest */
        );
    }

    /* Randomize Flute Music is gameplay: the songs differ in length, so the flute takes a different time to play.
     * Its draw has its own stream, so the flag does not change the rest of the seed. */
    mt_push(rom->seed ^ UINT64_C(0x6d757369630001));
    randomize_flute_song(rom);
    mt_pop();
    /* The faster Fairy Flute song, on its own flag: with or without Speed Hacks. */
    if (FAST_FLUTE(rom))
        speed_up_flute_song(rom, RANDOMIZE_FLUTE_MUSIC(rom));

    if (!SPEED_HACKS(rom))
        return;

    printf("Enabling speed hacks...\n");

    /* Following are some speed hacks from @gameboy9 */
    /* speed up encounter intros */
    vpatch(rom, 0xe40a, 3, 0xea, 0xea, 0xea);
    vpatch(rom, 0xe43d, 3, 0xea, 0xea, 0xea);
    vpatch(rom, 0xc52f, 3, 0xea, 0xea, 0xea);
    vpatch(rom, 0xef39, 1, 2);  /* speed up the player attack animation */
    vpatch(rom, 0xed35, 1, 3);  /* speed up the enemy attack animation */
    /* speed up the death music */
    vpatch(rom, 0x4d28, 1, 0x1);
    vpatch(rom, 0x4d2c, 1, 0x6);
    vpatch(rom, 0x4d3b, 1, 0x7);
    vpatch(rom, 0x4d3d, 1, 0x8);
    vpatch(rom, 0x4d3f, 1, 0x8);
    vpatch(rom, 0x4d41, 1, 0x8);
    vpatch(rom, 0x4d43, 1, 0x2);
    vpatch(rom, 0x4d45, 1, 0x2);
    vpatch(rom, 0x4d47, 1, 0x10);
    /* speed up the level up music */
    vpatch(rom, 0x462b, 1, 0xff);
    /* speed up the battle win music */
    vpatch(rom, 0x4714, 1, 1);
    vpatch(rom, 0x471a, 1, 1);
    vpatch(rom, 0x471c, 1, 1);
    vpatch(rom, 0x471e, 1, 1);
    /* speed up the inn music */
    vpatch(rom, 0x46d4, 1, 1);
    vpatch(rom, 0x46d6, 1, 1);
    vpatch(rom, 0x46d8, 1, 1);
    vpatch(rom, 0x46da, 1, 1);
    vpatch(rom, 0x46dc, 1, 1);
    vpatch(rom, 0x46de, 1, 1);
    vpatch(rom, 0x46e0, 1, 1);
    vpatch(rom, 0x46e2, 1, 1);
    vpatch(rom, 0x46e4, 1, 1);
    vpatch(rom, 0x46e8, 1, 1);
    vpatch(rom, 0x46f1, 1, 1);
    vpatch(rom, 0x46f3, 1, 1);
    vpatch(rom, 0x46f5, 1, 1);
    vpatch(rom, 0x46f7, 1, 1);
    vpatch(rom, 0x46f9, 1, 1);
    vpatch(rom, 0x46fb, 1, 1);
    vpatch(rom, 0x46fd, 1, 1);
    vpatch(rom, 0x46ff, 1, 1);
    vpatch(rom, 0x4701, 1, 1);
    vpatch(rom, 0x4705, 1, 1);
    /* speed up spell casting */
    vpatch(rom, 0x435b, 1, 0x9e);
    vpatch(rom, 0xdb37, 1, 0x60);
//     vpatch(rom, 0xdb39, 6, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea);
//     vpatch(rom, 0xdb44, 9, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea);
}

/**
 * Removes the need for keys to open doors
 *
 * @param rom The rom struct
 */
static void no_keys(dw_rom *rom)
{
    int i;
    dw_chest *chest;

    if (!NO_KEYS(rom))
        return;

    printf("Removing the need for keys...\n");
    /* Don't require keys to open the door */
    vpatch(rom, 0xdc99, 2, 0xa9, 0x01);
    vpatch(rom, 0xdca8, 2, 0xea, 0xea);

    chest = rom->chests;
    for (i=0; i < CHEST_COUNT; i++) {
        if (chest->item == KEY)
            chest->item = GOLD;
        chest++;
    }

    /* remove the key shopkeepers */
    // This will be handled by npc_shenanigans

    /*vpatch(rom, 0x1783, 3, 0, 0, 0);
    vpatch(rom, 0x185c, 3, 0, 0, 0);
    vpatch(rom, 0x181b, 3, 0, 0, 0);*/
}

/**
 * Modifications to repel:
 *   Allow repel to work in dungeons
 *   Allow permanent repel
 *
 * @param rom The rom struct
 */
static void repel_mods(dw_rom *rom)
{
    if (REPEL_IN_DUNGEONS(rom)) {
        printf("Making repel work in dungeons...\n");
        vpatch(rom, 0xcf20, 2, 0xa9, 0x01);
    }

    if (PERMANENT_REPEL(rom)) {
        printf("Making repel permanent...\n");
        vpatch(rom, 0xcf26, 2, 0xa9, 0xff);
    }
}

/**
 * Updates spell names to names used in the later games and ports.
 *
 * @param rom The rom struct
 */
static void modern_spell_names(dw_rom *rom)
{
    if (!MODERN_SPELLS(rom))
        return;

    printf("Updating to modern spell names...\n");

    set_text(rom, 0x7e56, "HEAL\xff"
                          "SIZZ\xff"
                          "SNOOZE\xff"
                          "GLOW\xff"
                          "FIZZLE\xff"
                          "EVAC\xff"
                          "ZOOM\xff"
                          "PROTECT\xff"
                          "MIDHEAL\xff"
                          "KASIZZLE\xff"
                          "\xff\xff\xff\xff\xff\xff\xff\xff");
    /* fix the repel end text */
    set_text(rom, 0x8774,  "PROTECT lost its effect.  ");
}

/**
 * Updates the Cantlin NPC dialogue to reveal the new overworld item location.
 * If there is no overworld item to search for, the NPC will just give you
 * encouragement.
 *
 * @param rom The rom struct.
 */
static void dwr_token_dialogue(dw_rom *rom)
{
    char text[73] = { 0 };
    int dx, dy;

    /* In Archipelago every search spot is a check (ap_changes sets it later), so it always gets directions. */
    if (!rom->search_table->item[0] && !dwr_ap_enabled()) {
        set_text(rom, 0xa228, "Thou must go fight!'   ");
        set_text(rom, 0xa242, "Go forth, descendant of Erdrick, "
                "I have complete faith in thy victory!'");
    } else {
        dx = rom->search_table->x[0] - rom->map.warps_from[WARP_TANTEGEL].x;
        dy = rom->search_table->y[0] - rom->map.warps_from[WARP_TANTEGEL].y;
        /* The 72 is right, keep it: the vanilla slot at $A242 holds 71 bytes before its $FC. gcc warns of
         * truncation, but the worst cases (two 3-digit distances in the first form, 75 characters, or two
         * 2-digit ones in the second, 73) only cut trailing spaces. */
        if (!dx || !dy) {   /* in line with Tantegel: name only the direction that has a distance */
            int d = dx ? ABS(dx) : ABS(dy);
            snprintf((char*)text, 72, "From Tantegel Castle travel %d league%s to the %s/", d, d == 1 ? "" : "s",
                    dx ? (dx < 0 ? "west" : "east") : (dy < 0 ? "north" : "south"));
        } else if (ABS(dx) >= 100 || ABS(dy) >= 100) {
            snprintf((char*)text, 72, "From Tantegel Castle travel %d league%s "
                    "to the %s and %d %s/         ",
                    ABS(dy), ABS(dy) == 1 ? "" : "s", (dy < 0) ? "north" : "south",
                    ABS(dx), (dx < 0) ? "west" : "east");
        } else {
            snprintf((char*)text, 72, "From Tantegel Castle travel %d "
                    "league%s to the %s and %d to the %s/  ",
                    ABS(dy), ABS(dy) == 1 ? "" : "s", (dy < 0) ? "north" : "south",
                    ABS(dx), (dx < 0) ? "west" : "east");
        }
        if (strlen(text) < 71)
            memset(text + strlen(text), ' ', 71 - strlen(text));   /* the slot is 71 bytes */
        set_text(rom, 0xa242, text);
    }
}

static inline void noir_replace(uint8_t *pal_start, uint8_t *pal_end) {
    static const uint8_t noir_lookup[] = {
        0x00, 0x2d, 0x2d, 0x2d, 0x2d, 0x2d, 0x2d, 0x2d,
        0x2d, 0x2d, 0x2d, 0x2d, 0x2d, 0x0f, 0x0f, 0x0f,
        0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x1d, 0x0f, 0x0f,
        0x20, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x3d,
        0x3d, 0x3d, 0x3d, 0x3d, 0x3d, 0x2d, 0x0f, 0x0f,
        0x30, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
        0x10, 0x10, 0x10, 0x10, 0x10, 0x3d, 0x0f, 0x0f,
    };
    for(; pal_start < pal_end; pal_start++) {
        if ((*pal_start <= 0x3f)) {
            *pal_start = noir_lookup[*pal_start];
        }
    }
}

/**
 * What? No color? This causes the PPU to stay in black and white mode.
 *
 * @param rom The rom struct.
 */
static void noir_mode(dw_rom *rom)
{
    if (!NOIR_MODE(rom))
        return;



//     noir_replace(&rom->content[0x1a2e], &rom->content[0x1c8e]);
    noir_replace(&rom->content[0x1a2e], &rom->content[0x1c83]); // omit DL
    noir_replace(&rom->content[0xbdf4], &rom->content[0xbdf7]);
    noir_replace(&rom->content[0xbe02], &rom->content[0xbe0b]);
    /* Prevent themed subpalettes (e.g. Zelda II Sub 3) from collapsing to 3 identical greys in Noir Mode. */
    {
        static const uint16_t bases[3] = { 0x1a46, 0x1a56, 0x1a66 };
        int b, s;
        for (b = 0; b < 3; b++) {
            for (s = 0; s < 4; s++) {
                uint8_t *p = &rom->content[bases[b] + s * 3];
                if (p[0] == p[1] && p[1] == p[2] && p[0] != 0x0f) {
                    p[0] = 0x00; p[1] = 0x10; p[2] = 0x3d;
                }
            }
        }
    }
//     noir_replace(&rom->content[0xefab], &rom->content[0xefb6]); // DL
//     noir_replace(&rom->content[0x3d41], &rom->content[0x3d4c]); // DL
}

/* TRUE when the last build had no room for the checksum on the title menu. */
static BOOL title_checksum_left_out = FALSE;

BOOL dwr_title_checksum_left_out(void)
{
    return title_checksum_left_out;
}

/**
 * Creates a new "BEGIN A NEW QUEST" window which will contain the ROM
 * checksum
 *
 * @param rom The rom struct
 * @param crc The rom checksum
 */
static void begin_quest_checksum(dw_rom *rom, uint64_t crc)
{
    title_checksum_left_out = FALSE;
    char crc_text[] = " CRC: XXXXXX";
    uint16_t newcode, cpu;
    int at = dwr_try_free_space(rom->content, FIXED_FREE_START, 39);

    /* The window is one 39-byte block of window data. The window code and its pointer table ($AF8E) are in bank 1,
     * which is mapped whenever a window is drawn (the game's own data for this window is at $B2A8), so when the
     * fixed bank has no gap that long, the block goes in bank 1's spare room instead. */
    if (at < 0)
        at = search_free_space(rom->content, 0x7f0a, BANK_1_FREE_END, 39);
    /* An Archipelago build's seed is checked by the AP client, so it goes without the checksum instead of
     * stopping the build. */
    if (at < 0 && dwr_ap_enabled()) {
        printf("No room for the checksum on the title menu, leaving it out.\n");
        title_checksum_left_out = TRUE;
        return;
    }
    newcode = at >= 0 ? (uint16_t)at : find_free_space(rom->content, FIXED_FREE_START, 39);
    cpu = newcode < 0x8000 ? (uint16_t)(newcode + 0x4000) : newcode;

    // This grabs the checksum
    snprintf(crc_text+6, 7, "%016"PRIX64, crc);

    //replaces the "begin new quest" window data address
    vpatch(rom, 0x6f8e, 2, cpu & 0xff, (cpu >> 8) & 0xff);

    //our brand new "begin new quest" window
    vpatch(rom, newcode, 7,
        0x81, //Window Options.  Selection window.
        0x02, //Window Height.   2 blocks.
        0x18, //Window Width.    24 tiles.
        0x12, //Window Position. Y = 1 blocks, X = 2 blocks.
        0x00, //Window columns.  1 column.
        0x21, //Cursor home.     Y = 2 tiles, X = 1 tiles.
        0x8d  //Horizontal border, 5 spaces.
    );

    //Continues from above and fills out the checksum in the window
    set_text(rom, newcode+7, crc_text);

    //Continues after the checksum and fills in the remainder of window data.
    vpatch(rom, newcode+19, 20,
        0x88, //Horizontal border, remainder of row. (still checksum row)
        // " BEGIN A NEW QUEST"
        0x81, 0x25, 0x28, 0x2A, 0x2C, 0x31, 0x81, 0x24,
        0x81, 0x31, 0x28, 0x3a, 0x81, 0x34, 0x38, 0x28,
        0x36, 0x37,
        0x80 //Blank Space, remainder of row.
    );
}

/**
 * Disables the screen flash when spells are cast by modifying ppu calls such
 * that it is never set to black & white. The menu cursor also stops blinking.
 *
 * @param rom The rom struct.
 */
/**
 * Gives north-south bridges their own look. The map stores them as tile $D, which the overworld never used.
 * The game finds a tile's block in bank 0 at $AC17 (lda $99E3,y at $AC90). A hook there turns tile $D into
 * the normal bridge block ($0A), so walking, encounters and every other check see a bridge, and sets a flag.
 * The two places that look up a block's four tiles ($A9E6 and $AE2B) use the vertical bridge's tiles when the
 * flag is set, the block is a bridge and the map is the overworld. The flag is cleared at the start of $AC17,
 * so the Rainbow Bridge (set without the lookup) is never drawn as a vertical one. The shore check at $ABE8
 * counts water and bridge tiles as water (no foam beside them); it now counts tile $D too. The tiles are spare slots
 * of the background pattern table: blank $55 and $56, $51 (an unused copy of the opening quote $50) and $E3
 * (a battle backdrop copy of solid $B2), which leaves $78/$79 for 4-tile forests. They hold the vanilla east-west bridge
 * turned 90 degrees, so the north-south bridge is the same art as the across bridge.
 */
/* The spare end of the overworld map in bank 0 ($9D5D-$A652), for code that only bank 0 code calls.
 * Returns a content index, or -1 when it is full. Its CPU address is the index plus $8000. */
static int map_tail_space(dw_rom *rom, uint16_t n)
{
    return search_free_space(rom->content, 0x1d5d, 0x2653, n);
}

static void vertical_bridges(dw_rom *rom)
{
    const uint16_t flag = 0x6816;
    /* Top left, top right, bottom left, bottom right: the vanilla bridge turned 90 degrees. */
    const uint8_t tiles[4] = {0x55, 0x56, 0xe3, 0x51};   /* not $57: text uses it */
    /* 4 tiles of 16 bytes: the vanilla bridge's pixels turned 90 degrees clockwise. */
    static const uint8_t art[64] = {
        0xf0, 0x78, 0xa4, 0xbc, 0xd2, 0xde, 0xd2, 0xde, 0x07, 0x03, 0x81, 0x81, 0xc0, 0xc0, 0xc0, 0xc0,
        0x07, 0x1b, 0x01, 0x0d, 0x00, 0x06, 0x00, 0x06, 0x87, 0xdb, 0xe1, 0xed, 0xf0, 0xf6, 0xf0, 0xf6,
        0xd2, 0xde, 0xd2, 0xde, 0xa4, 0xbc, 0x48, 0xf0, 0xc0, 0xc0, 0xc0, 0xc0, 0x81, 0x81, 0x03, 0x07,
        0x00, 0x06, 0x00, 0x06, 0x01, 0x0d, 0x03, 0x07, 0xf0, 0xf6, 0xf0, 0xf6, 0xe1, 0xed, 0xc3, 0x87,
    };
    /* Default Safe Road CHR tile ($7A, color 2 on Sub 0 with subtle cobble specks; Zelda II theme replaces
     * $7A with pure solid gold $28). */
    static const uint8_t road_art[16] = {
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xff, 0xdf, 0xff, 0xfb, 0xff, 0x7f, 0xff, 0xf7,
    };
    int t;
    uint16_t clear, lookup, draw, entry, shore;
    uint16_t cpu = 0;   /* added to a content index for its CPU address: $8000 in bank 0, 0 in the fixed bank */

    rom->map.town_bg_enable_addr = 0;
    rom->map.vbridge_entry_addr = 0;
    if (!rom->map.vertical_bridges && !rom->map.has_roads)
        return;
    /* The battle backdrop's 3 uses of $E3 become $B2 (same solid tile, no theme redraws either), so $E3 is free. */
    if (rom->map.vertical_bridges)
        memset(&rom->content[0x1ccc], 0xb2, 3);

    if (rom->map.has_roads) {
        int whole = map_tail_space(rom, 407);
        uint16_t probe_bg, map_attr, vb_entry, rd_entry, bg_entries, cast_entries, enable;

        if (whole >= 0)
            cpu = 0x8000;
        else
            whole = find_free_space(rom->content, FIXED_FREE_START, 407);
        clear = (uint16_t)whole;
        lookup = clear + 10;
        draw = clear + 70;
        probe_bg = (uint16_t)(clear + 198 + cpu);
        map_attr = (uint16_t)(clear + 307 + cpu);
        vb_entry = (uint16_t)(clear + 349 + cpu);
        rd_entry = (uint16_t)(clear + 354 + cpu);
        bg_entries = (uint16_t)(clear + 359 + cpu);
        cast_entries = (uint16_t)(clear + 379 + cpu);
        shore = clear + 399;
        enable = (uint16_t)(clear + 406 + cpu);
        rom->map.town_bg_enable_addr = (uint16_t)(clear + 406);
        rom->map.vbridge_entry_addr = (uint16_t)(clear + 349);

        {
            const uint8_t block[407] = {
                0xa9, 0x00, 0x8d, 0x16, 0x68, 0xa5, 0x3c, 0x85, 0x42, 0x60, 0xc0, 0x0d,
                0xd0, 0x08, 0xa9, 0x01, 0x8d, 0x16, 0x68, 0xa9, 0x0a, 0x60, 0xc0, 0x0e,
                0xd0, 0x08, 0xa9, 0x02, 0x8d, 0x16, 0x68, 0xa9, 0x00, 0x60, 0xc0, 0x08,
                0xd0, 0x0c, 0xad, LO(enable), HI(enable), 0x29, 0x01, 0xf0, 0x15, 0xa9, 0x80, 0x4c,
                LO(probe_bg), HI(probe_bg), 0xc0, 0x0a, 0xd0, 0x0c, 0xad, LO(enable), HI(enable), 0x29, 0x02, 0xf0,
                0x05, 0xa9, 0xc0, 0x4c, LO(probe_bg), HI(probe_bg), 0xb9, 0xe3, 0x99, 0x60, 0xa5, 0x45,
                0xc9, 0x01, 0xd0, 0x67, 0xad, 0x16, 0x68, 0xf0, 0x62, 0x30, 0x20, 0xc9,
                0x02, 0xf0, 0x0f, 0xa5, 0x3c, 0xc9, 0x0a, 0xd0, 0x56, 0xa9, LO(vb_entry), 0x85,
                0x40, 0xa9, HI(vb_entry), 0x85, 0x41, 0x60, 0xa5, 0x3c, 0xd0, 0x49, 0xa9, LO(rd_entry),
                0x85, 0x40, 0xa9, HI(rd_entry), 0x85, 0x41, 0x60, 0x29, 0x40, 0xd0, 0x1e, 0xa5,
                0x3c, 0xc9, 0x07, 0xd0, 0x36, 0xad, 0x16, 0x68, 0x29, 0x03, 0x85, 0x40,
                0x0a, 0x0a, 0x18, 0x65, 0x40, 0x18, 0x69, LO(bg_entries), 0x85, 0x40, 0xa9, HI(bg_entries),
                0x69, 0x00, 0x85, 0x41, 0x60, 0xa5, 0x3c, 0xc9, 0x09, 0xd0, 0x18, 0xad,
                0x16, 0x68, 0x29, 0x03, 0x85, 0x40, 0x0a, 0x0a, 0x18, 0x65, 0x40, 0x18,
                0x69, LO(cast_entries), 0x85, 0x40, 0xa9, HI(cast_entries), 0x69, 0x00, 0x85, 0x41, 0x60, 0xa5,
                0x3c, 0x0a, 0x0a, 0x65, 0x3c, 0x6d, 0xb3, 0xf5, 0x85, 0x40, 0xad, 0xb4,
                0xf5, 0x69, 0x00, 0x85, 0x41, 0x60, 0x48, 0x8a, 0x48, 0xa6, 0x3c, 0xe0,
                0x00, 0xf0, 0x10, 0x8a, 0x38, 0xe9, 0x01, 0x85, 0x3c, 0xa5, 0x3e, 0x20,
                0xe8, 0xab, 0x20, LO(map_attr), HI(map_attr), 0xb0, 0x3a, 0xa5, 0x3e, 0xf0, 0x0d, 0x86,
                0x3c, 0x38, 0xe9, 0x01, 0x20, 0xe8, 0xab, 0x20, LO(map_attr), HI(map_attr), 0xb0, 0x29,
                0xe0, 0x77, 0xf0, 0x10, 0x8a, 0x18, 0x69, 0x01, 0x85, 0x3c, 0xa5, 0x3e,
                0x20, 0xe8, 0xab, 0x20, LO(map_attr), HI(map_attr), 0xb0, 0x15, 0xa5, 0x3e, 0xc9, 0x77,
                0xf0, 0x0d, 0x86, 0x3c, 0x18, 0x69, 0x01, 0x20, 0xe8, 0xab, 0x20, LO(map_attr),
                HI(map_attr), 0xb0, 0x02, 0xa9, 0x01, 0x86, 0x3c, 0x8d, 0x16, 0x68, 0x68, 0xaa,
                0x68, 0x48, 0x0d, 0x16, 0x68, 0x8d, 0x16, 0x68, 0x68, 0x29, 0x40, 0xd0,
                0x03, 0xa9, 0x07, 0x60, 0xa9, 0x09, 0x60, 0xc9, 0xe0, 0xd0, 0x04, 0xa9,
                0x00, 0x38, 0x60, 0xc9, 0x00, 0xd0, 0x04, 0xa9, 0x01, 0x38, 0x60, 0xc9,
                0x10, 0xd0, 0x04, 0xa9, 0x03, 0x38, 0x60, 0xc9, 0x60, 0xf0, 0x08, 0xc9,
                0x70, 0xf0, 0x04, 0xc9, 0x20, 0xd0, 0x04, 0xa9, 0x02, 0x38, 0x60, 0x18,
                0x60, tiles[0], tiles[1], tiles[2], tiles[3], 0x00, 0x7a, 0x7a, 0x7a, 0x7a, 0x00, 0xfc,
                0xfd, 0xfe, 0xff, 0x00, 0x82, 0x83, 0x84, 0x85, 0x01, 0xfc, 0xfd, 0xfe,
                0xff, 0x02, 0xfc, 0xfd, 0xfe, 0xff, 0x03, 0x8a, 0x8b, 0x8c, 0x8d, 0x00,
                0x8a, 0x8b, 0x8c, 0x8d, 0x01, 0x8a, 0x8b, 0x8c, 0x8d, 0x02, 0x8a, 0x8b,
                0x8c, 0x8d, 0x03, 0xc9, 0xb0, 0xf0, 0x02, 0xc9, 0xd0, 0x60, 0x00
            };
            patch(rom, clear, sizeof(block), block);
        }

        vpatch(rom, 0x2c17, 4, 0x20, LO(clear + cpu), HI(clear + cpu), 0xea);
        vpatch(rom, 0x2c90, 3, 0x20, LO(lookup + cpu), HI(lookup + cpu));
        vpatch(rom, 0x29e6, 6, 0x20, LO(draw + cpu), HI(draw + cpu), 0x4c, 0xf8, 0xa9);
        vpatch(rom, 0x2e2b, 6, 0x20, LO(draw + cpu), HI(draw + cpu), 0x4c, 0x3d, 0xae);
        vpatch(rom, 0x2c14, 3, 0x4c, LO(shore + cpu), HI(shore + cpu));

        memcpy(&rom->content[0x11000 + 0x7a * 16], road_art, 16);
        if (rom->map.vertical_bridges) {
            for (t = 0; t < 4; t++)
                memcpy(&rom->content[0x11000 + tiles[t] * 16], &art[t * 16], 16);
        }
        return;
    }
    {
        /* One 80-byte block when there is one, as every earlier build did: first in the spare end of the map
         * (every hook is in bank 0 code, so bank 0 is mapped), then in the fixed bank. A full fixed bank
         * (Archipelago builds) may only have small gaps left: the 5 pieces are reached by jsr, jmp or address,
         * never by falling through, so each can go in a gap of its own. Largest first, each held while the
         * next is looked up. */
        static const uint8_t sizes[5] = {45, 13, 10, 7, 5};
        int whole = map_tail_space(rom, 80);
        int at[5], k;

        if (whole >= 0)
            cpu = 0x8000;
        else
            whole = dwr_try_free_space(rom->content, FIXED_FREE_START, 80);
        if (whole >= 0) {
            clear = (uint16_t)whole;
            lookup = clear + 10;
            draw = clear + 23;
            entry = clear + 68;
            shore = clear + 73;
        } else {
            for (k = 0; k < 5; k++) {
                at[k] = dwr_try_free_space(rom->content, FIXED_FREE_START, sizes[k]);
                if (at[k] < 0)
                    break;
                memset(&rom->content[at[k]], 0x00, sizes[k]);
            }
            if (k < 5) {
                while (--k >= 0)
                    memset(&rom->content[at[k]], 0xff, sizes[k]);
                find_free_space(rom->content, FIXED_FREE_START, 80); /* no room: stops this try of the build */
                return;
            }
            draw = (uint16_t)at[0];
            lookup = (uint16_t)at[1];
            clear = (uint16_t)at[2];
            shore = (uint16_t)at[3];
            entry = (uint16_t)at[4];
        }
    }

    vpatch(rom, clear, 10,
        0xa9, 0x00, 0x8d, LO(flag), HI(flag),     /* lda #0 : sta flag */
        0xa5, 0x3c, 0x85, 0x42,                   /* lda $3c : sta $42 (the 2 instructions replaced) */
        0x60);
    vpatch(rom, lookup, 13,
        0xb9, 0xe3, 0x99,                         /* lda $99e3,y */
        0xc0, 0x0d, 0xd0, 0x05,                   /* cpy #$0d : bne done */
        0xee, LO(flag), HI(flag),                 /* inc flag */
        0xa9, 0x0a,                               /* lda #$0a: a bridge */
        0x60);                                    /* done: rts */
    vpatch(rom, draw, 45,
        0xa5, 0x3c, 0xc9, 0x0a, 0xd0, 0x14,       /* lda $3c : cmp #$0a : bne normal */
        0xad, LO(flag), HI(flag), 0xf0, 0x0f,     /* lda flag : beq normal */
        0xa5, 0x45, 0xc9, 0x01, 0xd0, 0x09,       /* lda $45 : cmp #1 : bne normal */
        0xa9, LO(entry + cpu), 0x85, 0x40,        /* the vertical bridge's tiles */
        0xa9, HI(entry + cpu), 0x85, 0x41, 0x60,
        0xa5, 0x3c, 0x0a, 0x0a, 0x65, 0x3c,       /* normal: the original lookup */
        0x6d, 0xb3, 0xf5, 0x85, 0x40,
        0xad, 0xb4, 0xf5, 0x69, 0x00, 0x85, 0x41,
        0x60);
    vpatch(rom, entry, 5, tiles[0], tiles[1], tiles[2], tiles[3], 0x00);
    rom->map.vbridge_entry_addr = entry;
    vpatch(rom, shore, 7,
        0xc9, 0xb0, 0xf0, 0x02,                   /* cmp #$b0 : beq done */
        0xc9, 0xd0,                               /* cmp #$d0 */
        0x60);                                    /* done: rts */

    vpatch(rom, 0x2c17, 4, 0x20, LO(clear + cpu), HI(clear + cpu), 0xea);
    vpatch(rom, 0x2c90, 3, 0x20, LO(lookup + cpu), HI(lookup + cpu));
    vpatch(rom, 0x29e6, 6, 0x20, LO(draw + cpu), HI(draw + cpu), 0x4c, 0xf8, 0xa9);
    vpatch(rom, 0x2e2b, 6, 0x20, LO(draw + cpu), HI(draw + cpu), 0x4c, 0x3d, 0xae);
    vpatch(rom, 0x2c14, 3, 0x4c, LO(shore + cpu), HI(shore + cpu));

    for (t = 0; t < 4; t++)
        memcpy(&rom->content[0x11000 + tiles[t] * 16], &art[t * 16], 16);
}


static void no_screen_flash(dw_rom *rom)
{
    if (!NO_SCREEN_FLASH(rom))
        return;

    printf("Disabling screen flash for spells...\n");
    /* Change the PPUMASK writes to disable flashing during spells */
    vpatch(rom, 0x0d38e,    1,  0x18);
    vpatch(rom, 0x0db40,    1,  0x18);
}

/**
 * Adds a hook so that the original credits are skipped and you go directly to
 * the end game stat scroll.
 *
 * @param rom The rom struct
 */
static void skip_vanilla_credits(dw_rom *rom)
{
    if (SKIP_VANILLA_CREDITS(rom)) {
        printf("Skipping original credits...\n");
        add_hook(rom, JMP, 0x542b, START_DWR_CREDITS);
    }
}

static void dl2_damage_box(dw_rom *rom);
static void torch_crits(dw_rom *rom);

/* New fixed-bank code may go from the first flag-only routine of the bank 3 patch up (dwr.h). */
_Static_assert(FIXED_FREE_START == TORCH_IN_BATTLE, "FIXED_FREE_START must be the first flag-only routine");

/* The bank 3 patch holds a few routines that only one flag calls (expansion.h has their addresses).
 * With the flag off nothing calls them, so they are cleared to $FF and their room is reused. The tests
 * match the ones that add the hooks (torch_in_battle, threes_company, and so on), which run later in the
 * same build with the same flags. None of these routines is reached by falling through from the code
 * before it. The patch is written before any new code is placed, so all of it can use the room. */
static void free_unused_patch_routines(dw_rom *rom)
{
    const uint16_t patch_end = BANK_3_PATCH_END;
    const struct { BOOL unused; uint16_t from, to; } r[] = {
        {!TORCH_IN_BATTLE(rom), TORCH_IN_BATTLE, THREES_COMPANY_CHECK},
        {!DL2_DAMAGE_BOX(rom), DL2_HIT, MODIFY_RUN_RATE},   /* setup_expansion() then adds no $E95D hook */
        {!THREES_COMPANY(rom), THREES_COMPANY_CHECK, STORE_PRINCESS_ITEM},
        {!CURSED_PRINCESS(rom), STORE_PRINCESS_ITEM, SCARED_SLIMES},
        {!SCARED_SLIMES(rom), SCARED_SLIMES, INIT_SAVE_RAM},
        /* DISPLAY_DEATHS stays: Show Death Counter is personal and hooks it after the checksum. */
        {DWX_RUN_MECHANICS(rom) || !EASY_CHARLOCK(rom), MODIFY_RUN_RATE, patch_end},
    };
    size_t i;

    for (i = 0; i < sizeof(r) / sizeof(r[0]); i++)
        if (r[i].unused)
            memset(&rom->content[r[i].from], 0xff, r[i].to - r[i].from);
    /* Torches without Torch Crits: torch_hit becomes jmp $E694 (A, the damage, unchanged) and its far call and
     * crit branch after it are free. torch_crits() then leaves it alone. */
    if (TORCH_IN_BATTLE(rom) && !TORCH_CRITS(rom)) {
        vpatch(rom, TORCH_HIT, 3, 0x4c, 0x94, 0xe6);
        memset(&rom->content[TORCH_HIT + 3], 0xff, THREES_COMPANY_CHECK - TORCH_HIT - 3);
    }
}

static void stats_screen_hooks(dw_rom *rom);

/**
 * Publishes each spell's learn level to Bank 4's spell_level_table for the ending stats screen.
 */
static void write_spell_levels(dw_rom *rom)
{
    uint8_t levels[HURTMORE + 1];
    int i, j;

    for (j = HEAL; j <= HURTMORE; j++) {
        levels[j] = 0;
        for (i = 0; i < 30; i++) {
            if (rom->stats[i].spells & (1 << ((j + 8) % 16))) {
                levels[j] = (uint8_t)(i + 1);
                break;
            }
        }
    }
    ppatch(&rom->expansion[0x4000 + (SPELL_LEVEL_TABLE - 0x8000)], sizeof(levels), levels);
}

/**
 * Writes the spaced 6-char hex checksum ("X X X X X X") into Bank 4's Seed Summary top bar.
 * Runs after rom_checksum() and setup_expansion(), so it does not affect the checksum.
 */
static void write_seed_summary(dw_rom *rom, uint64_t crc)
{
    char hex[17], spaced[12];
    int i;
    snprintf(hex, sizeof(hex), "%016" PRIX64, crc);
    for (i = 0; i < 6; i++) {
        spaced[i * 2] = hex[i];
        if (i < 5)
            spaced[i * 2 + 1] = ' ';
    }
    ppatch(&rom->expansion[0x4000 + (SUMMARY_CHECK6_TEXT - 0x8000)], 11, (const uint8_t *)spaced);
}

/**
 * Sets up the extra expansion banks
 *
 * @param rom The rom struct
 */
void setup_expansion(dw_rom *rom)
{
    rom->header[4] = PRG_BANKS; /* the fixed bank is the last one, so MMC1 maps it at $C000 */

    /* patching various routines to keep track of statistics */
    if(!DAMAGE_BONKS(rom))
        add_hook(rom, JSR, 0x31eb, INC_BONK_CTR);
    add_hook(rom, JMP, 0xccf0, START_DWR_CREDITS);
    add_hook(rom, JSR, 0xdbb2, COUNT_SPELL_USE);
    add_hook(rom, JSR, 0xccb8, SNAPSHOT_TIMER);
    add_hook(rom, JSR, 0xe4ed, COUNT_ENCOUNTER);
    if (DL2_DAMAGE_BOX(rom))   /* off: dl2_hit was freed (free_unused_patch_routines) and $E95D stays vanilla */
        add_hook(rom, JSR, 0xe95d, DL2_HIT);    /* lda $e2 : sec -> DL2 damage total */
    add_hook(rom, DIALOGUE, 0xe5c7, PLAYER_AMBUSHED);
    add_hook(rom, JSR, 0xe605, INC_ATTACK_CTR);
    add_hook(rom, JSR, 0xe62a, INC_CRIT_CTR);
    add_hook(rom, JSR, 0xe65a, INC_MISS_CTR);
    add_hook(rom, JSR, 0xe68a, INC_DODGE_CTR);
    add_hook(rom, DIALOGUE, 0xe89d, BLOCKED_IN_FRONT);
    add_hook(rom, JSR, 0xe98c, COUNT_WIN);
    add_hook(rom, JSR, 0xed9e, INC_ENEMY_DEATH_CTR);
    add_hook(rom, JSR, 0xeda9, INC_DEATH_CTR);
    add_hook(rom, JSR, 0xf720, INIT_SAVE_RAM);
    add_hook(rom, JSR, 0xfee0, COUNT_FRAME);
    add_hook(rom, JSR, 0xee54, EXIT_BATTLE);
    /* Running away leaves battle through $E940's jsr $C6BB and skips $EE54, so IN_BATTLE stayed 1 and every
     * later field frame counted as Battles (Charlock read 24 seconds for a whole run). The enemy fleeing and a
     * spike run-away already clear it ($EE54 and bank code, checked in Mesen). $C6BB reads no register. */
    add_hook(rom, JSR, 0xe940, EXIT_BATTLE);

    fill_expansion(rom);
    /* The frame timers the NMI runs from bank 7 (count_frame in bank_3_patch.asm). */
    memcpy(&rom->expansion[(7 - 3) * 0x4000 + (TIMERS_BANK7 - 0x8000)], timers_bank7, TIMERS_BANK7_SIZE);

    /* Must follow fill_expansion(), which writes zeroed placeholders in bank 4. */
    write_spell_levels(rom);
    rom->expansion[0x4000 + (MAGIC_KEY_ROW - 0x8000)] = NO_KEYS(rom) ? 0 : 1;
    stats_screen_hooks(rom);
    dl2_damage_box(rom);
    torch_crits(rom);
}

/* The built-in credits song. With a music pack, bank 5 holds pack songs, so it is only added if the pack's
 * music does not go in (custom_music_apply). It is drawn either way, so seeds keep their other results.
 * Runs after the checksum and the time reseed: the pack is a personal option, and the song differs per build. */
static void credits_song(dw_rom *rom)
{
    int track = mt_rand(0, track_count - 1);
    if (!custom_music_has_pack())
        add_music(rom, track);
    else
        custom_music_set_credits_fallback(track);
}



/**
 * Gives every expansion bank the reset stub and vectors that banks 0-2 have in the original game, where the
 * bank still has room for them. A cart can power on with MMC1 in 32 KB mode, where $C000 shows the odd bank of
 * a pair: its vectors point to the stub at $BFD8 of the even bank, which resets the mapper and jumps to the
 * game's reset code in the fixed bank. Called after everything else is placed, so nothing has to leave room
 * for it, and it never writes over a byte that is in use (bank 5's vectors are the credits' own).
 *
 * @param rom The rom struct
 */
static void add_reset_stubs(dw_rom *rom)
{
    /* sei; inc $BFDF; jmp $FF8E, then the $80 that the inc writes back to reset the mapper. */
    static const uint8_t stub[8] = { 0x78, 0xee, 0xdf, 0xbf, 0x4c, 0x8e, 0xff, 0x80 };
    /* NMI, RESET and IRQ all point to the stub. */
    static const uint8_t vectors[6] = { 0xd8, 0xbf, 0xd8, 0xbf, 0xd8, 0xbf };
    int bank, i;

    /* Bank 0: the token code (other_patches) sits at $BFD5 and covers the first 5 stub bytes. Move it into the
     * spare end of the map, which is in bank 0 too, or else into the fixed bank, where the hook at $D383 is.
     * Done last so it never takes room that other code needs; with no room left the code stays where it is. */
    if (rom->content[0xd383] == 0xd5 && rom->content[0xd384] == 0xbf && rom->content[0x3fd5] == 0x20) {
        int at = map_tail_space(rom, 8);
        uint16_t cpu = (uint16_t)(at + 0x8000);

        if (at < 0) {
            at = dwr_try_free_space(rom->content, FIXED_FREE_START, 8);
            cpu = (uint16_t)at;
        }
        if (at >= 0) {
            memcpy(&rom->content[at], &rom->content[0x3fd5], 8);
            rom->content[0xd383] = (uint8_t)(cpu & 0xff);
            rom->content[0xd384] = (uint8_t)(cpu >> 8);
            memset(&rom->content[0x3fd5], 0xff, 3);
            memcpy(&rom->content[0x3fd8], stub, sizeof(stub));
        }
    }

    for (bank = 3; bank < PRG_BANKS - 1; bank++) {
        uint8_t *top = &rom->expansion[(bank - 3) * 0x4000];
        BOOL free_room = TRUE;

        /* Giant 32 KB credits owns Banks 8+9 and installs its own $80F0 reset stub + Bank 9 vectors. */
        if (custom_music_has_giant_credits() && (bank == 8 || bank == 9))
            continue;

        /* The stub and the vectors go in separately: bank 3's songs may reach $BFD8 but stop below the vectors,
         * and bank 6's songs stop below the stub, which bank 7's vectors need in 32 KB mode. */
        for (i = 0; i < 8; i++)
            if (top[0x3fd8 + i] != 0xff)
                free_room = FALSE;
        if (free_room)
            memcpy(&top[0x3fd8], stub, sizeof(stub));
        free_room = TRUE;
        for (i = 0; i < 6; i++)
            if (top[0x3ffa + i] != 0xff)
                free_room = FALSE;
        if (free_room)
            memcpy(&top[0x3ffa], vectors, sizeof(vectors));
    }
    /* Bank 5 keeps the credits' NMI and IRQ, but its RESET pointed at the bank switch the credits copy to
     * $0200, which ends in an rts with nothing to return to. Point it at bank 4's stub instead, which the
     * credits run beside in 32 KB mode. */
    if (!memcmp(&rom->expansion[(4 - 3) * 0x4000 + 0x3fd8], stub, sizeof(stub))) {
        rom->expansion[(5 - 3) * 0x4000 + 0x3ffc] = 0xd8;
        rom->expansion[(5 - 3) * 0x4000 + 0x3ffd] = 0xbf;
    }
}

/**
 * Writes the new rom out to disk.
 *
 * @param rom The rom struct
 * @param output_file The name of the file to write to.
 * @return A boolean indicating success or failure of rom creation.
 */
static BOOL dwr_write(dw_rom *rom, const char *output_file)
{
    FILE *output;
    BOOL ok;

    output = fopen(output_file, "wb");
    if (!output) {
        fprintf(stderr, "Unable to open file '%s' for writing\n", output_file);
        return FALSE;
    }

    ok = fwrite(rom->header, 1, 0x10, output) == 0x10 &&
         fwrite(rom->content, 1, 0xc000, output) == 0xc000 &&
         fwrite(rom->expansion, 1, EXPANSION_SIZE, output) == EXPANSION_SIZE &&
         fwrite(&rom->content[0xc000], 1, 0x8000, output) == 0x8000;
    if (fclose(output) != 0)
        ok = FALSE;
    if (!ok)
        fprintf(stderr, "Unable to write all of '%s' (disk full?)\n", output_file);
    return ok;
}

/**
 * Checks any structs to ensure they are being compiled to the correct size.
 * This causes the program to error if the compiler has tried to optimize them
 * for byte-alignment. Otherwise this can cause strange errors that are hard to
 * debug.
 */
_Static_assert(sizeof(dw_enemy) == 16, "dw_enemy must be 16 bytes");

static void magic_herbs(dw_rom *rom)
{
    if(!MAGIC_HERBS(rom))
        return;

    vpatch(rom, 0xdd09, 1, 0xc6);
    vpatch(rom, 0xdd0b, 1, 0xcb);
    vpatch(rom, 0xdd0f, 1, 0xcb);
    vpatch(rom, 0xdd11, 1, 0xc6);
}

static void no_red_flash(dw_rom *rom)
{
    if(!NO_RED_FLASH(rom))
        return;

    // RTS after the wait for nmi
    vpatch(rom, 0xee17, 1, 0x60);
    // Use the swamp damage sound on wall bonks so damage is still audible
    damage_bonks_no_red_flash(rom);
}

/**
 * Keeps the screen still when the player is hit, without changing the timing.
 *
 * @param rom The rom struct
 */
static void no_screen_shake(dw_rom *rom)
{
    if(!NO_SCREEN_SHAKE(rom))
        return;

    vpatch(rom, 0xed60, 1, 0x00); /* adc #$02 on the X scroll */
    vpatch(rom, 0xed6a, 1, 0x00); /* adc #$02 on the Y scroll */
}

static void crit_changes(dw_rom *rom)
{
    if(CRIT_DL1(rom))
        vpatch(rom, 0xe61a, 1, 0x00);
    if(CRIT_DL2(rom))
        vpatch(rom, 0xe61e, 1, 0x00);

    if(CRIT_CHANCE(rom) == 0)
        vpatch(rom, 0xe624, 1, 0x09);
    // CRIT_CHANCE == 1 is vanilla so we don't do anything
    if(CRIT_CHANCE(rom) == 2)
        vpatch(rom, 0xe625, 1, 0x0f);
    if(CRIT_CHANCE(rom) == 3)
        vpatch(rom, 0xe625, 1, 0x00);
    if(CRIT_CHANCE(rom) == 4)
        vpatch(rom, 0xe625, 1, mt_rand(0, 0x1f));
    if(CRIT_CHANCE(rom) == 5) // AG/256
        vpatch(rom, 0xe624, 3, 0xc5, 0xc9, 0xb0); // CMP 0xC9, BCE __ (if value at 0x95 (RNG) >= value at 0xC9 (AG), we don't crit: change original BNE to a BCS, but go to the same location)
}

/**
 * Shuffles prices from all inns
 *
 * @param rom The rom struct
 */
static void shuffle_inn_prices(dw_rom *rom)
{
    uint8_t prices[5] = {6, 20, 25, 100, 55};
    int i;

    if (!SHUFFLE_INN_PRICES(rom))
        return;

    mt_shuffle(prices, sizeof(prices), sizeof(uint8_t));
    for(i = 0; i < sizeof(prices) / sizeof(uint8_t); i++)
    {
        if(SHUFFLE_INN_PRICES(rom) == 2)
            prices[i] = mt_rand(1, 0xff);
        vpatch(rom, 0x198c + i, 1, prices[i]);
    }
}

/**
 * Shuffles prices from all key vendors (affects key resale value as well)
 *
 * @param rom The rom struct
 */
static void shuffle_key_prices(dw_rom *rom)
{
    uint8_t prices[3] = {53, 85, 98};
    int i;

    if (!SHUFFLE_KEY_PRICES(rom))
        return;

    mt_shuffle(prices, sizeof(prices), sizeof(uint8_t));
    for(i = 0; i < sizeof(prices) / sizeof(uint8_t); i++)
    {
        if(SHUFFLE_KEY_PRICES(rom) == 2)
            prices[i] = mt_rand(1, 0xff);
        vpatch(rom, 0x1989 + i, 1, prices[i]);
    }
    vpatch(rom, 0x196b, 1, prices[1]);
}

static int compareLocation(const void *a, const void *b)
{
    /* Break ties on the original index: qsort's order for ties differs between platforms. */
    const uint8_t *x = a, *y = b;
    return (x[4] != y[4]) ? x[4] - y[4] : x[5] - y[5];
}

static void discardable_flute(dw_rom *rom)
{
    if (!DISCARDABLE_FLUTE(rom))
        return;

    printf("Making dk9146 happy...\n");

    vpatch(rom, 0xe0fc, 1, 0x01);
}

/**
 * Gives the Fairy Flute a price of 2 gold in the shop price table (index 23, after the 17 weapons and
 * armor and the other items), so a shop will buy it. The game's own price is 0.
 *
 * @param rom The rom struct
 */
static void sellable_flute(dw_rom *rom)
{
    if (!DISCARDABLE_FLUTE(rom))
        return;
    vpatch(rom, 0x1947 + 23 * 2, 2, 0x02, 0x00);
}

static void formidable_flute(dw_rom *rom)
{
    if (!FORMIDABLE_FLUTE(rom))
        return;

    printf("Making dk9146 sad...\n");

    // Flute everything but DL2
    if(FORMIDABLE_FLUTE(rom) == 1)
        vpatch(rom, 0xe809, 2, 0x27, 0xf0);

    // Flute everything
    if(FORMIDABLE_FLUTE(rom) == 2)
        vpatch(rom, 0xe80b, 1, 0x00);

    // Display the enemy's name when it gets put to sleep
    vpatch(rom, 0xaec0, 5, 0x1d, 0x11, 0x0e, 0x5f, 0xf4);
}

/**
 * Sets where the hero goes after the Dragonlord's second form dies: $EA04 is the warp index * 3
 * in the vanilla code (ldx #$12 : lda #$02 : jmp $d9e2 at $EA03). With Auto Return on, auto_return
 * replaces $EA03-$EA09 with a JMP, so $EA04 is the JMP's low byte and must not be written here.
 *
 * @param rom The rom struct
 * @param warp The warp index * 3
 */
static void set_dl_warp(dw_rom *rom, uint8_t warp)
{
    if (!AUTO_RETURN(rom))
        vpatch(rom, 0xea04, 1, warp);
}

void dwr_spoiler_note(const char *fmt, ...)
{
    va_list args;
    char tmp[512];
    va_start(args, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, args);
    va_end(args);
    spoiler_add_note("%s", tmp);
}

/**
 * Makes a random NPC the Dragonlord, inn in Charlock, vendor shuffle
 *
 * @param rom The rom struct
 */
static void npc_shenanigans(dw_rom *rom)
{
    const uint16_t NPCPointerTableStart = 0x1734;
    uint8_t chosen_NPC = 25, u = 0;
    int hint_merchant = -1;   /* the Tantegel merchant whose dialogue ($20) the hint takes */
    uint8_t swappable_check;
    int i = 0, j = 0, k = 0;

    uint8_t *original_NPC_data;
    uint8_t *original_NPC_pointer_table = &rom->content[NPCPointerTableStart];
    uint16_t NPCsPointerTables[12][2]; // Mobile NPC pointer table, then static NPC pointer table
    uint8_t NPCsCountTables[12][2] = {0}; // Number of NPCs of each type in each area

    /*
    The 3 bytes of original data + 1 byte (abcdefgh) for randomization possibilities + 1 byte for original location & mobile/static + index so we can refer to specific NPCs after sorting
    a: Swappable with dragonlord
    b: Swappable with dragonlord if open charlock
    c: Weapon shop vendor
    d: Item & radish shop vendor
    e: Fairy water vendor
    f: Key vendor
    g: Non-Rimuldar key vendor
    h: Innkeeper
    */
    uint8_t NPCData[136][6];

    char disguise[24], location[32] = "this ROM", hint[128];
    uint8_t vendorID[18], vendorBytes[18][2]; // id from above list. Up to 18 vendors (17 vanilla + Rimuldar key vendor with No Keys). 2 bytes are control byte and swap info
    uint8_t vendor_from[18]; // for the spoiler log: whose wares each vendor in vendorID gets
    int vendor_count = 0;
    uint8_t dl_x = 0, dl_y = 0, dl_map = CHARLOCK_THRONE_ROOM;

    // i is the "area" (doubles, as there is one for static, one for mobile NPCs)
    // j is the pointer to the current NPC data
    // k is the NPC counter
    // NOTE: In the vanilla ROM, the pointer table areas are not in the same order as in the ROM. We're gonna reorder them according to the pointer table order of areas
    for(i=0; i<24; i++)
    {
        NPCsPointerTables[i/2][i%2] = (uint16_t)(original_NPC_pointer_table[2*(12*(i%2) + i/2)]) + (uint16_t)((original_NPC_pointer_table[2*(12*(i%2) + i/2)+1]) << 8);
        original_NPC_data = &rom->content[NPCsPointerTables[i/2][i%2] - 0x8000];
        j = 0;
        while(original_NPC_data[j] < 0xff && k < 136)
        {
            NPCData[k][0] = original_NPC_data[j];
            NPCData[k][1] = original_NPC_data[j + 1];
            NPCData[k][2] = original_NPC_data[j + 2];
            NPCData[k][3] = 0xc0; // Most common occurence. Will be adjusted manually below
            NPCData[k][4] = i;
            NPCData[k][5] = k;

            if(i >= 0x16)
                NPCData[k][3] = 0x00; // Post-win NPCs
            else if(NPCData[k][2] < 0x07)
                NPCData[k][3] = 0xe0; // Weapon vendors
            else if((NPCData[k][2] >= 0x07 && NPCData[k][2] < 0x0c))
                NPCData[k][3] = 0xd0; // Item vendors
            else if(NPCData[k][2] == 0x45) // Radish vendor
            {
                if(RADISH_FINISH(rom)) // Don't overwrite him with the Dragonlord if we want a possible radish finish
                    NPCData[k][3] = 0x10;
                else
                    NPCData[k][3] = 0xd0;
            }
            else if(NPCData[k][2] == 0x0f || NPCData[k][2] == 0x10)
                NPCData[k][3] = 0xc8; // Fairy Water vendors
            else if(NPCData[k][2] == 0x0c || NPCData[k][2] == 0x0e)
            {
                NPCData[k][3] = 0xc6; // Non-Rimuldar Key vendors
                if(NO_KEYS(rom))      // Let's not make the key vendors cannot be the Dragonlord if there's no key vendor, shall we?
                    NPCData[k][3] &= 0x3f;
            }
            else if((NPCData[k][2] >= 0x10 && NPCData[k][2] < 0x16))
                NPCData[k][3] = 0xc1; // Innkeepers
            else if(NPCData[k][2] == 0x6c || NPCData[k][2] == 0x6d)
                NPCData[k][3] = 0x40; // Staff of Rain & Rainbow Drop guys
            else if(NPCData[k][2] == 0x0d)
            {
                NPCData[k][3] = 0x04; // Rimuldar key vendor
                if(NO_KEYS(rom))
                    NPCData[k][3] = 0xc6 & 0x3f;  // Keys don't matter in logic now so let's treat this guy as a non-Rimuldar Key vendor for vendor shuffle purposes. Also, can't be the Dragonlord.
            }
            else if(NPCData[k][2] == 0x67 || NPCData[k][2] == 0x6b || NPCData[k][2] == 0x6e)
                NPCData[k][3] = 0x00; // King, coords guy, uncurse guy
            else if(NPCData[k][2] == 0x20 && DISGUISED_DRAGONLORD(rom) && hint_merchant < 0) {
                hint_merchant = k;
                NPCData[k][2] = 0x1f;
            } // Hijacked his dialogue for hint, control byte used to be 0x20 but is now 0x1f like the other nearby shopkeeper
            else if(NPCData[k][2] == 0x65) {
                NPCData[k][2] = 0x24; // Control byte is usually 0x65 but that is now used for cursed princess.
                NPCData[k][3] = 0xc1; // May eventually become Charlock innkeeper
                NPCData[k][4] = 0xff; // That guard is removed (0xff never gets put anywhere)
            }
            else if(NPCData[k][2] == 0x42)
                NPCData[k][0] = 0xa7; // (a7 was a2, mcgrew moved him)·

            k++;
            j += 3;
        }
    }

    if(INN_IN_CHARLOCK(rom))
    {
        printf("Making Charlock comfier...\n");
        NPCData[20][0] = 0x75;
        NPCData[20][1] = 0x68;
        NPCData[20][2] = 0x14; // Cantlin Innkeeper dialogue
		// Not changing Disguised DL availability
        NPCData[20][4] = 0x05;
    }

    j = 0;
    if(SHUFFLE_VENDORS(rom))
    {
        printf("Shuffling vendors...\n");
        for(i=0; i<sizeof(NPCData)/(6*sizeof(uint8_t)); i++)
        {
            if((NPCData[i][3] & 0x3a) && j < sizeof(vendorID)/sizeof(uint8_t)) // Weapon, item, fairy water or non-Rim key vendor
            {
                vendorID[j] = i;
                vendorBytes[j][0] = NPCData[i][2];
                vendorBytes[j++][1] = NPCData[i][3];
            }
        }

        vendor_count = j;
        memcpy(vendor_from, vendorID, vendor_count);
        mt_shuffle(vendorID, vendor_count, sizeof(uint8_t));

        for(i=0; i<vendor_count; i++)
        {
            NPCData[vendorID[i]][2] = vendorBytes[i][0];
            NPCData[vendorID[i]][3] = vendorBytes[i][1];
        }
    }

    if(DISGUISED_DRAGONLORD(rom))
    {
        printf("Setting up a game of 'Guess Who'...\n");
		// If Open Charlock, Staff of Rain guy and Jerk can be DL
        if(OPEN_CHARLOCK(rom))
            swappable_check = 0x40;
        else
            swappable_check = 0x80;

        /* Gwaelin (index 24) only stands in the throne room after her rescue. The rescue is always possible:
           places_reachable needs every cave entrance, random_princess_location checks stair shuffle, and keys
           come from the Rimuldar vendor (never the Dragonlord) or No Keys opens the doors. Three's Company needs
           her carried to the Dragonlord, which cannot happen if she is the Dragonlord, so she stays out of the
           pool with that goal. Cursed Princess wins when she is returned, so it is fine. */
        do
        {
            chosen_NPC = mt_rand(0, sizeof(NPCData) / (6*sizeof(uint8_t)) - 1);
        } while(!(NPCData[chosen_NPC][3] & swappable_check) || NPCData[chosen_NPC][4] == 0xff
                || (chosen_NPC == 24 && THREES_COMPANY(rom)));

        switch((0xe0 & NPCData[chosen_NPC][0]) >> 5)
        {
            case 0:
                strcpy(disguise, "a male villager");
                break;
            case 1:
                // I know the diassembly says 'fighter' but it shouldn't be confused with the fists guys from DW3
                strcpy(disguise, "a soldier");
                break;
            case 2:
            case 7: // stationnary/trumpet guard, whatever
                strcpy(disguise, "a guard");
                break;
            case 3:
                strcpy(disguise, "a shopkeeper");
                break;
            case 4:
                strcpy(disguise, "King Lorik"); // Shouldn't happen
                break;
            case 5:
                strcpy(disguise, "an old man"); // Could include DL but then there's no hint anyway
                break;
            case 6:
                if(chosen_NPC == 24)
                    strcpy(disguise, "Princess Gwaelin");
                else
                    strcpy(disguise, "a female villager");
                break;
            default:
                strcpy(disguise, "a bug");
        }

        // Vanilla Dragonlord, no need for hint shenanigans
        if(chosen_NPC != 25)
        {
            // Make the NPC have the Dragonlord dialogue
            NPCData[chosen_NPC][2] = 0x70;

            // Have the vanilla dragonlord give an hint to the location of the actual dragonlord
            // Hint is constructed below, after rebuilding the pointer tables
            NPCData[25][2] = 0x20;
        }
        else if(hint_merchant >= 0)
            NPCData[hint_merchant][2] = 0x20; // No hint, so the merchant keeps his own line

        // TODO: update Dragonlord dialog with Mand and Archfield's
        // #include "DL_text.h"
        // change_dragonlord_text(chosen_NPC);
    }

    /* Record shuffled vendors BEFORE NO_KEYS sets NPCData[i][4] = 0xff, so from_map stays accurate. */
    if(vendor_count) {
        static const char *const kinds[] = {"weapons", "items", "fairy water", "keys"};
        for(i = 0; i < vendor_count; i++) {
            const uint8_t *to = NPCData[vendorID[i]], *from = NPCData[vendor_from[i]];
            const char *kind = vendorBytes[i][0] == 0x45 ? "radishes" : vendorBytes[i][1] & 0x20 ? kinds[0]
                    : vendorBytes[i][1] & 0x10 ? kinds[1] : vendorBytes[i][1] & 0x08 ? kinds[2] : kinds[3];
            uint8_t to_map, from_map;
            if(to[4] == 0xff || (NO_KEYS(rom) && (to[3] & 0x04)))
                continue; /* removed by No Keys */
            to_map = (to[4] / 2 < 11) ? (uint8_t)(TANTEGEL + to[4] / 2) : TANTEGEL;
            from_map = (from[4] / 2 < 11) ? (uint8_t)(TANTEGEL + from[4] / 2) : TANTEGEL;
            spoiler_record_vendor(to_map, to[0] & 0x1f, to[1] & 0x1f,
                                  from_map, from[0] & 0x1f, from[1] & 0x1f,
                                  vendorBytes[i][0], kind,
                                  (BOOL)(DISGUISED_DRAGONLORD(rom) && vendorID[i] == chosen_NPC && chosen_NPC != 25));
        }
    }

    for(i = 0; i<sizeof(NPCData)/(6*sizeof(uint8_t)); i++)
    {
        // Remove key vendors if NO_KEYS is on
        if(NO_KEYS(rom) && (NPCData[i][3] & 0x04))
        {
            /* Upstream moved the "hide Gwaelin" and "return Gwaelin" RAM slots here ($78 to $6f).
               That matched its unsorted NPC order. compareLocation keeps the original order,
               so Gwaelin stays in her vanilla slot and the move would hide the king instead. */
            NPCData[i][4] = 0xff;
        }

        // Update number of NPCs of each type for each area
        if(NPCData[i][4] < 0xff)
            NPCsCountTables[NPCData[i][4]/2][NPCData[i][4]%2]++;
    }

    // The top-left (0,0) tile in Rimuldar and Cantlin becomes an invisible block (NPC bytes 0,0,0) when there's fewer than 20 NPCs in
    // the town. So let's at least make it a visible block (of water). Another viable solution would be to add a hook when we're in this
    // situation to loop through fewer NPCs when in Rim and checking for NPC collisions, but I don't think it's worth it at the moment.
    if(NPCsCountTables[7][0] + NPCsCountTables[7][1] < 20) // Rimuldar
        vpatch(rom, 0x0b62, 1, 0x20);
    if(NPCsCountTables[6][0] + NPCsCountTables[6][1] < 20) // Cantlin
        vpatch(rom, 0x08d8, 1, 0x46);

	// After this sort, NPCData indexes are worthless references, so we use the last element of each row, which stores the original id
    qsort(NPCData, sizeof(NPCData)/(6*sizeof(uint8_t)), 6*sizeof(uint8_t), &compareLocation);

    // For every area
    for(i = 0; i<12; i++) {
        // For every type of NPC
        for(j = 0; j<2; j++) {
            // For every NPC in that area
            for(k = 0; k < NPCsCountTables[i][j]; k++) {
                vpatch(rom, NPCsPointerTables[i][j] - 0x8000 + 3*k, 3, NPCData[u][0], NPCData[u][1], NPCData[u][2]);

				// Add location to hint, as well as change the warp after the final battle, for consistency and softlock avoidance
                if(DISGUISED_DRAGONLORD(rom) && NPCData[u][5] == chosen_NPC && chosen_NPC != 25)
                {
                    dl_x = NPCData[u][0] & 0x1f;
                    dl_y = NPCData[u][1] & 0x1f;
                    dl_map = (i < 11) ? (uint8_t)(TANTEGEL + i) : TANTEGEL;
                    if(i < 2 || i == 11) {
                        // 0 is main floor, 1 is throne room, 11 is post-win tantegel (which shouldn't happen)
                        strcpy(location, i == 1 ? "the Tantegel throne room" : "Tantegel");
                        set_dl_warp(rom, 0x0c);
                    }
                    else if(i == 2)
                        strcpy(location, "Charlock"); // leave the warp alone then
                    else if(i == 3) {
                        strcpy(location, "Kol");
                        set_dl_warp(rom, 0x06);
                    }
                    else if(i == 4) {
                        strcpy(location, "Brecconary");
                        set_dl_warp(rom, 0x09);
                    }
                    else if(i == 5) {
                        strcpy(location, "Garinham");
                        set_dl_warp(rom, 0x00);
                    }
                    else if(i == 6) {
                        strcpy(location, "Cantlin");
                        set_dl_warp(rom, 0x21);
                    }
                    else if(i == 7) {
                        strcpy(location, "Rimuldar");
                        set_dl_warp(rom, 0x1b);
                    }
                    /* The warp bytes are 3 * the warp index: 17 is WARP_TANTEGEL_BASEMENT,
                       1 is WARP_STAFF_SHRINE and 12 is WARP_JERK_CAVE (the Rainbow Drop shrine). */
                    else if(i == 8) {
                        strcpy(location, "the Tantegel basement");
                        set_dl_warp(rom, 0x33);
                    }
                    else if(i == 9) {
                        strcpy(location, "the Staff of Rain shrine");
                        set_dl_warp(rom, 0x03);
                    }
                    else if(i == 10) {
                        strcpy(location, "the Rainbow Drop shrine");
                        set_dl_warp(rom, 0x24);
                    }
                    /* Other places:
                        0f = Swamp cave north
                        15 = Swamp cave south
                        18 = Mountain cave
                        1e = Hauksness
                        27 = Tablet cave
                        39 = Grave
                    */
                }
                u++;
            }
            vpatch(rom, NPCsPointerTables[i][j] - 0x8000 + 3*k, 1, 0xff);

            // Update the NPC pointer tables. NPCsPointerTables[0][0] always stays the same (0x9764)
            if(!j) // mobile
                NPCsPointerTables[i][1] = NPCsPointerTables[i][0] + (uint16_t)(3*NPCsCountTables[i][0] + 1);
            else if(i+1 < 12) // static
                NPCsPointerTables[i+1][0] = NPCsPointerTables[i][1] + (uint16_t)(3*NPCsCountTables[i][1] + 1);
        }
    }

    // In the pointer table, all mobile tables come first; then, static
    for(j = 0; j<2; j++) {
        for(i = 0; i<12; i++) {
            vpatch(rom, NPCPointerTableStart + 2*(12*j + i), 2, (uint8_t)(NPCsPointerTables[i][j] & 0x00ff), (uint8_t)((NPCsPointerTables[i][j] & 0xff00) >> 8));
        }
    }

    if(DISGUISED_DRAGONLORD(rom) && chosen_NPC != 25)
    {
        /* The game finds a message by counting $FC ends from the start of its block of 16.
           $8CC0 is the last message of its block, and the next block starts at $8D12,
           so the hint (with its $FC) can use up to 82 bytes. The longest hint is 81. */
        snprintf(hint, sizeof(hint), "`The Dragonlord is in %s, disguised as %s.'\xfc", location, disguise);
        if(strlen(hint) > 0x8d12 - 0x8cc0)
            dwr_give_up("The Disguised Dragonlord hint is too long.");
        set_text(rom, 0x8cc0, hint);
        spoiler_record_dragonlord(TRUE, disguise, location, dl_map, dl_x, dl_y, (BOOL)(chosen_NPC == 24));
        dwr_spoiler_note("Dragonlord: disguised as %s in %s, starting at %d, %d\n", disguise, location, dl_x, dl_y);

        // If Gwaelin was the Dragonlord...
        if(chosen_NPC == 24)
        {
            // Let's not have her come down the stairs at the end
            nop(rom, 0xcc2a, 142);

            // Make the king react a bit differently. The vanilla line is 30 bytes, then a button wait ($FB) at $B8E6.
            set_text(rom, 0xb8c8, "`Hmm, that was unfortunate...'");
        }
    }
    else if(DISGUISED_DRAGONLORD(rom)) {
        spoiler_record_dragonlord(FALSE, "", "Charlock", CHARLOCK_THRONE_ROOM, 16, 24, FALSE);
        dwr_spoiler_note("Dragonlord: not disguised, on his throne in Charlock\n");
    }
}

/**
 * Makes return escape from battle
 *
 * @param rom The rom struct
 */
void return_escapes(dw_rom *rom)
{
    if (!RETURN_ESCAPES(rom))
        return;

    const uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, 22);
    printf("Allowing Zooming out of battle...\n");

    // Skip checking for return as a spell that can't be used in battle
    vpatch(rom, 0xe6fa, 1, 0x07);

    // Hook into original Heal code
    vpatch(rom, 0xe722, 3, 0x4c, newcode & 0xff, (newcode >> 8) & 0xff); //  JMP new code

    // New code
    vpatch(rom, newcode, 22,
        0xc9, 0x00,         // CMP #SPL_HEAL
        0xd0, 0x03,         // BNE 3 (jumping to Return)
        0x4c, 0x26, 0xe7,   // JMP e726 (go to heal - the actual code for the spell is still in its original location)
        0xc9, 0x06,         // CMP #SPL_RETURN
        0xd0, 0x08,         // BNE 8 (skip over the new code, there's a jmp waiting for us there to lead us to the rest of the original code)
        0xa9, 0x83,         // LDA #SFX_RUN
        0x00,               // BRK
        0x04, 0x17,         // InitMusicSFX, bank 1
        0x4c, 0xa4, 0xe8,   // JMP e8a4 (there's the actual escaping part)
        0x4c, 0x2c, 0xe7    // JMP e72c (go back to the rest of the original code)
    );
}

/* Second choice when a place has no plain land beside it: standing on swamp or a bridge beats standing on the entrance. */
static BOOL tile_is_walkable_edge(dw_tile tile)
{
    return tile == TILE_SWAMP || tile == TILE_BRIDGE;
}

void find_zoom_tile(dw_rom *rom, uint8_t town, uint8_t zoom_data[][3], uint8_t i)
{
    // town is warp index in map.h
    uint8_t x, y;

    x = rom->map.warps_from[town].x;
    y = rom->map.warps_from[town].y;
    zoom_data[i][1] = x;
    zoom_data[i][2] = y;

    /* Land next to the entrance, never on another town, cave or castle tile. Plain land first, then
     * swamp or a bridge, then the entrance itself. */
    BOOL (*ok[2])(dw_tile) = { map_is_plain_land, tile_is_walkable_edge };
    int pass;
    for(pass = 0; pass < 2; pass++) {
        if(y < 119 && ok[pass](rom->map.tiles[x][y+1])) {
            zoom_data[i][2] = y+1;
            return;
        }
        if(y > 0 && ok[pass](rom->map.tiles[x][y-1])) {
            zoom_data[i][2] = y-1;
            return;
        }
        if(x > 0 && ok[pass](rom->map.tiles[x-1][y])) {
            zoom_data[i][1] = x-1;
            return;
        }
        if(x < 119 && ok[pass](rom->map.tiles[x+1][y])) {
            zoom_data[i][1] = x+1;
            return;
        }
    }
}

/* The menu's current save slot, and three bytes each for what is kept per slot. */
#define SAVE_SLOT 0x6039
#define SLOT_VISITED 0x6810
#define SLOT_RETURN 0x6813

static BOOL far_place(dw_rom *rom, const uint8_t *code, int n, uint8_t call[3]);
static uint16_t far_space_for(dw_rom *rom, int n, int entries);

/**
 * Makes Return send you to the last place you saved or used an inn at
 * and/or
 * Makes the Fairy Flute work as a warp whistle outside of battle. It will cycle between visited towns and Tantegel.
 *
 *
 * @param rom The rom struct
 */

void zoom_and_whistle(dw_rom *rom)
{
    uint8_t zoom_data[7][3]; // i is town in the below order, j is map, zoom_x, zoom_y

	// Just random RAM addresses I thought might be unused
    const uint16_t ram_i = 0x6800; // Index of town to warp to with Return
    const uint16_t ram_j = 0x6801; // Index of town to warp-whistle to
	const uint16_t ram_v = 0x6802; // List of visited towns (0HRC GKBT, H = Hauksness, bit $40)

	/* Copies the visited towns and Return town into this save slot's own bytes. */
	uint16_t persist, address, maps, bits;

	uint8_t i;


    if (!RETURN_TO_ZOOM(rom) && !WARP_WHISTLE(rom))
        return;

    persist = find_free_space(rom->content, FIXED_FREE_START, 16);
	vpatch(rom, persist, 16,
        0xae, LO(SAVE_SLOT), HI(SAVE_SLOT),
        0xad, ram_v & 0xff, (ram_v >> 8) & 0xff, 0x9d, LO(SLOT_VISITED), HI(SLOT_VISITED),
        0xad, ram_i & 0xff, (ram_i >> 8) & 0xff, 0x9d, LO(SLOT_RETURN), HI(SLOT_RETURN),
        0x60);

    zoom_data[0][0] = 0x05; // Tantegel throne room
    find_zoom_tile(rom, 4, zoom_data, 0);
    spoiler_set_return_point(OVERWORLD, zoom_data[0][1], zoom_data[0][2]);

    zoom_data[1][0] = 0x08; // Brecconary
    find_zoom_tile(rom, 3, zoom_data, 1);

    zoom_data[2][0] = 0x07; // Kol
    find_zoom_tile(rom, 2, zoom_data, 2);

    zoom_data[3][0] = 0x09; // Garinham
    find_zoom_tile(rom, 0, zoom_data, 3);

    zoom_data[4][0] = 0x0a; // Cantlin
    find_zoom_tile(rom, 11, zoom_data, 4);

    zoom_data[5][0] = 0x0b; // Rimuldar
    find_zoom_tile(rom, 9, zoom_data, 5);

    /* Hauksness has no inn, so it is "visited" when the hero walks in (see the hook on the map change below). */
    zoom_data[6][0] = 0x03; // Hauksness
    find_zoom_tile(rom, 10, zoom_data, 6);

    /* The coordinate loader with its tables, the inn code and the flute code (81 bytes, 125 with the flute) go in
     * bank 7 behind far calls, which leaves the fixed bank its room for the music wait loop. Only when bank 7 is
     * full do they go in the fixed bank, called with jsr. Each far call runs right before a brk 04 17
     * ($DB29, and the inn stub's own copy of the one at $D8E1) or right after one ($DDBC), so the zero page the far
     * call uses holds nothing there.
     * Layout: loader (25), x and y tables (14), inn maps (5), visited bits (7), inn (30), flute (44). */
    {
        const int n_load = 51, n_inn = 30, n_flute = WARP_WHISTLE(rom) ? 44 : 0;
        const int size = n_load + n_inn + n_flute;
        const uint16_t far_at = far_space_for(rom, size, WARP_WHISTLE(rom) ? 3 : 2);
        const uint16_t base = far_at ? far_at : find_free_space(rom->content, FIXED_FREE_START, (uint16_t)size);
        const uint16_t load = base, tab = base + 25, inn = base + n_load, flute = inn + n_inn;
        uint8_t code[125], call_load[3], call_inn[3], call_flute[3];
        uint16_t stub;

        maps = tab + 14;
        bits = maps + 5;
        {
            const uint8_t c[] = {
                /* loader: A = index; sets the coords, keeps A */
                0x48, 0xaa, 0xa8,                   /* pha, tax, tay */
                0xbd, LO(tab), HI(tab), 0xaa,       /* lda xs,x : tax */
                0xb9, LO(tab + 7), HI(tab + 7), 0xa8, /* lda ys,y : tay */
                0x86, 0x3a, 0x86, 0x8e, 0x86, 0x90, /* stx CharXPos, _CharXPos, CharXPixelsLB */
                0x84, 0x3b, 0x84, 0x8f, 0x84, 0x92, /* sty CharYPos, _CharYPos, CharYPixelsLB */
                0x68, 0x60,                         /* pla, rts */
            };
            memcpy(code, c, sizeof c);
        }
        for (i = 0; i < 7; i++) {
            code[25 + i] = zoom_data[i][1];
            code[32 + i] = zoom_data[i][2];
            code[44 + i] = (uint8_t)(1 << i);     /* visited bit of each zoom_data index (0HRC GKBT) */
        }
        for (i = 1; i <= 5; i++)
            code[38 + i] = zoom_data[i][0];       /* map number of each town with an inn (indexes 1 to 5) */
        {
            /* inn: X runs 5 to 1 over the inn towns; no match (an inn outside the five towns) only saves */
            const uint8_t c[] = {
                0xa2, 0x05,                         /* ldx #5 */
                0xa5, 0x45,                         /* lda MapNumber */
                0xdd, LO(maps - 1), HI(maps - 1),   /* loop: cmp maps-1,x */
                0xf0, 0x05,                         /* beq found */
                0xca,                               /* dex */
                0xd0, 0xf8,                         /* bne loop */
                0xf0, 0x0c,                         /* beq save (always: X is 0) */
                0x8e, LO(ram_i), HI(ram_i),         /* found: stx ram_i */
                0xbd, LO(bits), HI(bits),           /* lda bits,x */
                0x0d, LO(ram_v), HI(ram_v),         /* ora ram_v */
                0x8d, LO(ram_v), HI(ram_v),         /* sta ram_v */
                0x20, LO(persist), HI(persist),     /* save: jsr persist (keep it in this save slot) */
                0x60,                               /* rts */
            };
            _Static_assert(sizeof c == 30, "inn code");
            memcpy(code + n_load, c, sizeof c);
        }
        {
            /* flute: carry set means the spell fails here (A as the vanilla check left it) */
            const uint8_t c[] = {
                0xa5, 0x16, 0xc9, 0x20, 0xf0, 0x06, /* lda MapType : cmp #MAP_DUNGEON : beq fail */
                0xa5, 0x45, 0xc9, 0x06, 0xd0, 0x01, /* lda MapNumber : cmp #MAP_DLCSTL_BF : bne go */
                0x60,                               /* fail: rts (carry set by the equal cmp) */
                0xad, LO(ram_j), HI(ram_j),         /* go: lda ram_j */
                0x20, LO(load), HI(load),           /* jsr loader (same bank) */
                0xa8,                               /* tay */
                /* Step to the next visited town, wrapping 6 to 0. Bit 0 (Tantegel) is always set, so this ends. */
                0xc8, 0xc0, 0x07, 0x90, 0x02,       /* next: iny : cpy #7 : bcc + */
                0xa0, 0x00,                         /* ldy #0 */
                0xb9, LO(bits), HI(bits),           /* +: lda bits,y */
                0x2d, LO(ram_v), HI(ram_v),         /* and ram_v (did we visit the town?) */
                0xf0, 0xf1,                         /* beq next */
                0x8c, LO(ram_j), HI(ram_j),         /* sty ram_j */
                0xa9, 0x01, 0x85, 0x45,             /* lda #MAP_OVERWORLD : sta MapNumber */
                0x18, 0x60,                         /* clc, rts */
            };
            _Static_assert(sizeof c == 44, "flute code");
            memcpy(code + n_load + n_inn, c, sizeof c);
        }

        if (far_at) {
            /* far_space_for checked the room and slots: these land at load, inn and flute in turn */
            if (!far_place(rom, code, n_load, call_load) || !far_place(rom, code + n_load, n_inn, call_inn) ||
                    (n_flute && !far_place(rom, code + n_load + n_inn, n_flute, call_flute)))
                dwr_no_room();
        } else {
            patch(rom, base, (uint16_t)size, code);
            call_load[0] = call_inn[0] = call_flute[0] = 0x20;
            call_load[1] = LO(load); call_load[2] = HI(load);
            call_inn[1] = LO(inn); call_inn[2] = HI(inn);
            call_flute[1] = LO(flute); call_flute[2] = HI(flute);
        }

        // Hooking into return casting code: lda zoom_i, then call the loader
        vpatch(rom, 0xdb04, 6, 0xad, LO(ram_i), HI(ram_i), call_load[0], call_load[1], call_load[2]);
        nop(rom, 0xdb0a, 10); // the loader did these stores
        // But wait, if we just want the warp whistle, let the Zoom index always be Tantegel's
        if (!RETURN_TO_ZOOM(rom))
            vpatch(rom, 0xdb04, 3, 0xea, 0xa9, 0x00); // NOP, LDA 0 (Tantegel's index)
        else
            printf("Sprinkling some DW2 Return action into the seed...\n");

        // Staying at an inn: the inn code, then the vanilla inn music
        stub = find_free_space(rom->content, FIXED_FREE_START, 9);
        vpatch(rom, stub, 9, call_inn[0], call_inn[1], call_inn[2],
            0xa9, 0x15, 0x00, 0x04, 0x17,   /* lda #MSC_INN : brk 04 17 */
            0x60);
        vpatch(rom, 0xd8df, 5, 0x20, LO(stub), HI(stub), 0xea, 0xea);

        // Hook at saving to set zoom index to Tantegel
        address = find_free_space(rom->content, FIXED_FREE_START, 11);
        vpatch(rom, 0xd43f, 3, 0x20, LO(address), HI(address));
        vpatch(rom, address, 11,
            0xa9, 0,                                 // LDA Tantegel index
            0x8d, LO(ram_i), HI(ram_i),              // STA ram_i
            0x20, LO(persist), HI(persist),          // keep it in this save slot
            0x4c, 0x48, 0xf1);                       // Go to vanilla subroutine (tail call)

        if (!WARP_WHISTLE(rom))
            return;
        printf("I can't believe it's not a recorder...\n");

        // Replace the flute's "doesn't work" text: fail like the Return spell does, else warp
        stub = find_free_space(rom->content, FIXED_FREE_START, 11);
        vpatch(rom, stub, 11, call_flute[0], call_flute[1], call_flute[2],
            0xb0, 0x03,         /* bcs fizzle */
            0x4c, 0x14, 0xdb,   /* jmp rest of original return code */
            0x4c, 0x55, 0xda);  /* fizzle: jmp SpellFizzle */
        vpatch(rom, 0xddbf, 3, 0x4c, LO(stub), HI(stub));
    }

    /* Hauksness counts as visited once the hero walks in. The game's map change copies the new map number
     * from the warp table at $D961 (STA $45, LDA $F462,X); that becomes a far call to a routine that sets
     * Hauksness' bit (map 3) and then does the LDA. A, X and Y pass through a far call. */
    {
        uint8_t hook[3];
        const uint8_t visit[23] = {
            0xc9, 0x03,                                     /* cmp #3: Hauksness            */
            0xd0, 0x0f,                                     /* bne skip                     */
            0x8a, 0x48,                                     /* txa, pha                     */
            0xad, LO(ram_v), HI(ram_v),                     /* lda visited                  */
            0x09, 0x40,                                     /* ora #$40: Hauksness' bit     */
            0x8d, LO(ram_v), HI(ram_v),                     /* sta visited                  */
            0x20, LO(persist), HI(persist),                 /* keep it in this save slot    */
            0x68, 0xaa,                                     /* pla, tax                     */
            0xbd, 0x62, 0xf4,                               /* skip: lda $f462,x            */
            0x60                                            /* rts                          */
        };

        if (far_place(rom, visit, sizeof visit, hook)) {
            vpatch(rom, 0xd961, 5, 0x85, 0x45, hook[0], hook[1], hook[2]);
            printf("Hauksness is a stop on the Warp Whistle once visited.\n");
        } else {
            /* No room behind a far call: the vanilla map change stays, and Hauksness is never visited. */
            printf("No room for the Hauksness whistle stop.\n");
        }
    }
}

/**
 * Makes Hurtmore open doors
 *
 * @param rom The rom struct
 */
void hurtmore_doors(dw_rom *rom)
{
    if (!HURTMORE_DOORS(rom))
        return;

    /* The spare end of the bank 0 map first: the routine already calls bank 0 code ($A7A2, $AC17), so bank 0 is
     * mapped whenever it runs, and the fixed bank keeps its room for the music wait loop. */
    const int in_map = map_tail_space(rom, 132);
    const uint16_t at = in_map >= 0 ? (uint16_t)in_map : find_free_space(rom->content, FIXED_FREE_START, 132);
    const uint16_t newcode = in_map >= 0 ? (uint16_t)(at + 0x8000) : at;   /* its CPU address */
    printf("Allowing destruction of doors with Hurtmore...\n");

    // Hook into original UnknownSpell code:
    vpatch(rom, 0xdb34, 3, 0x4c, newcode & 0xff, (newcode >> 8) & 0xff); //

    // New code
    vpatch(rom, at, 132,
        0xc9, 0x09,         // CMP #SPL_HURTMORE
        0xf0, 0x03,         // BEQ to the new code
        0x4c, 0x55, 0xda,   // JMP SpellFizzle

        // clear windows
        0xA9, 0x02, 0x20, 0xA2, 0xA7, 0xA9, 0x03, 0x20, 0xA2, 0xA7, 0xA9, 0x00, 0x20, 0xA2, 0xA7,

        // Look for a door on each side: up, down, left, right. The game's key routine does this too.
        0xa9, 0x03,             // LDA #3
        0x48, 0xaa,             // loop: PHA, TAX
        0xa5, 0x3a, 0x18,       // LDA CharXPos, CLC
        0x7d, (newcode + 60) & 0xff, (newcode + 60) >> 8, // ADC x offsets,X
        0x85, 0x3c,             // STA
        0xa5, 0x3b, 0x18,       // LDA CharYPos, CLC
        0x7d, (newcode + 64) & 0xff, (newcode + 64) >> 8, // ADC y offsets,X
        0x85, 0x3e,             // STA
        0x20, 0x17, 0xac,       // JSR GetBlockID
        0x68, 0xaa,             // PLA, TAX
        0xa5, 0x3c, 0xc9, 0x11, // LDA tile, CMP #door
        0xf0, 0x0f,             // BEQ found
        0xca, 0x8a,             // DEX, TXA
        0x10, 0xdf,             // BPL loop
        0x4c, 0x8e, 0xdc,       // JMP "there is no door here" in the key routine
        0x01, 0xff, 0x00, 0x00, // x offsets: right, left, down, up
        0x00, 0x00, 0x01, 0xff, // y offsets

        // found: the rest of the key routine, with the Hurtmore sound
        0xA2, 0x00, 0xBD, 0x0C, 0x60, 0xF0, 0x09, 0xE8, 0xE8, 0xE0, 0x10, 0xD0, 0xF5, 0x4C, 0xD9, 0xCF, 0xA5, 0x42, 0x9D, 0x0C, 0x60, 0xA5, 0x43, 0x9D, 0x0D, 0x60, 0xA5, 0x42, 0x38, 0xE5, 0x3A, 0x0A, 0x85, 0x0F, 0xA5, 0x43, 0x38, 0xE5, 0x3B, 0x0A, 0x85, 0x10, 0xA9, 0x00, 0x85, 0x4C, 0xA9, 0x8A, 0x00, 0x04, 0x17, 0x20, 0x66, 0xAD, 0x20, 0x08, 0xC6, 0xA5, 0x47, 0xD0, 0xF9, 0x4C, 0x6A, 0xCF
    );
}

/**
 * Refills HP and MP upon leveling up
 *
 * @param rom The rom struct
 */
void levelup_refill(dw_rom *rom)
{
    if (!LEVELUP_REFILL(rom))
        return;

    const uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, 23);
    printf("Making levelups refreshing...\n");

    // Hook into first 3 of 5 free bytes in mcgrew's ChkNewSpell
    vpatch(rom, 0xeb0f, 3, 0x20, newcode & 0xff, (newcode >> 8) & 0xff); // JSR newcode

    // New code
    vpatch(rom, newcode, 23,
        0xa5, 0xca,         // LDA Max HP
        0x85, 0xc5,         // STA HP
        0xa5, 0xcb,         // LDA Max MP
        0x85, 0xc6,         // STA MP

        // Original "we're not low HP anymore" code, ending in a tail call (JMP $C690)
        0xA9, 0x01, 0x85, 0x0A, 0xA9, 0x3F, 0x85, 0x0B, 0xA9, 0x30, 0x85, 0x08, 0x4C, 0x90, 0xC6
    );
}

/**
 * Changes the maximum amount of herbs you can carry
 *
 * @param rom The rom struct
 */
void max_herbs(dw_rom *rom)
{
    int n;

    if (!MAX_HERBS(rom))
        return;
    printf("6 herbs? How about something else...\n");

    n = mt_rand(0, 9);

    vpatch(rom, 0xd6fa, 1, n);
    vpatch(rom, 0xe249, 1, n);
}

/**
 * Changes the maximum amount of keys you can carry
 *
 * @param rom The rom struct
 */
void max_keys(dw_rom *rom)
{
    int n;

    if (!MAX_KEYS(rom))
        return;
    printf("6 keys? How about something else...\n");

    /* A swamp cave end inside Tantegel or Garinham is behind a locked door, and when Garinham is on the far side
     * the crossing, the town door and Garin's Grave door are 3 keys on 1 trip with no key shop beyond. Each such door
     * raises the lowest limit by 1. Unbreakable Keys are never used up, so 1 is enough there. The map is made. */
    if(STAIR_SHUFFLE(rom) && SHORT_CHARLOCK(rom) && RANDOM_PRINCESS_LOC(rom))
        n = mt_rand(5 + swamp_doors(&rom->map), 9);
    else if(STAIR_SHUFFLE(rom) && SHORT_CHARLOCK(rom))
        n = mt_rand(4 + swamp_doors(&rom->map), 9);
    else if(RANDOM_PRINCESS_LOC(rom))
        n = mt_rand(3 + swamp_doors(&rom->map), 9);
    else if(UNBREAKABLE_KEYS(rom))
        n = mt_rand(1, 9);
    else
        n = mt_rand(2 + swamp_doors(&rom->map), 9);

    vpatch(rom, 0xd80e, 1, n);
    vpatch(rom, 0xe22d, 1, n);
}

/**
 * Makes you keep keys upon using them
 *
 * @param rom The rom struct
 */
void unbreakable_keys(dw_rom *rom)
{
    if (!UNBREAKABLE_KEYS(rom) || NO_KEYS(rom))
        return;

    const uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, 11);
    printf("Keys are made of titanium in Alefgard...\n");

    // Hook into first 4 bytes of UseKey
    vpatch(rom, 0xdca8, 4, 0x20, newcode & 0xff, (newcode >> 8) & 0xff, 0xea); // JSR newcode

    // New code
    vpatch(rom, newcode, 11,
        0xa2, 0x00, // LDX $00 (original overwritten code)
        0xa5, 0x45, // LDA (zeropage) map
        0xc9, 0x05, // CMP (immediate) throne room
        0xd0, 0x02, // BNE to RTS (not in throne room, no need to decrement key count)
        0xc6, 0xbf, // DEC (zeropage) key count
        0x60        // RTS
    );
}

/**
 * Adds Crump's Brother forfeit trigger
 *
 * @param rom The rom struct
 */
static void forfeit_trigger(dw_rom *rom)
{
    const uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, 34);

/* After the status screen is opened it waits for any input at all before closing. */
/* We're jumping off at that point to do almost the same thing, but with a twist.  */
    vpatch(rom, 0xcfa4, 3, 0x20, newcode & 0xff, (newcode >> 8) & 0xff); // JSR newcode

/* After you open the status screen before anything else can happen you have to    */
/* let go of every button on the controller. This is vanilla behavior. Used to be  */
/* that pressing any button would then close the window. Now, any button that      */
/* isn't select or start will close the window. If you push select and start       */
/* together at the same time it takes you straight to the credits.                 */
    vpatch(rom, newcode, 34,
           0x20, 0x74, 0xff,  // These first two sections
           0x20, 0x08, 0xc6,  // are just rehashing the
           0xa5, 0x47,        // "let go of all buttons...
           0xd0, 0xf6,

           0x20, 0x74, 0xff,  // ...then "press any button"
           0x20, 0x08, 0xc6,  // code that's used in the
           0xa5, 0x47,        // status screen as well as
           0xf0, 0xf6,        // a couple other places.

           0x29, 0xf3,        // AND 11110011 (bitwise code for every button that isn't start or select)
           0xf0, 0x01,        // BEQ 1
           0x60,              // RTS (close the window)

           0xa5, 0x47,        // LDA $47 (only start and select can be set here, and not neither)
           0xc9, 0x0c,        // CMP #$0C (start and select both pressed)
           0xd0, 0xeb,        // BNE -21 (start the loop over if only one is pressed)

           0x4c, 0xed, 0xcc   // JMP 0xCCED (start credits)
    );
}

/**
 * King is feeling fair and lets you keep your gold when you die
 *
 * @param rom The rom struct
 */
void ascetic_king(dw_rom *rom)
{
    if (!ASCETIC_KING(rom))
        return;
    printf("Ah, Lorik is such a fair king...\n");

    vpatch(rom, 0xedcb, 4, 0xea, 0xea, 0xea, 0xea);
}

/**
 * Implements a step counter. The four hooks are in the bank 0 step routines, so the code goes in the spare end
 * of the map in bank 0 when there is room, and in the fixed bank when not. It runs after Responsive Controls,
 * which needs more of that room.
 *
 * @param rom The rom struct
 */
void step_counter(dw_rom *rom)
{
	const uint16_t ram_s = 0x6804; // and 0x6805! Just random RAM addresses I thought might be unused
	const int in_map = map_tail_space(rom, 21);
	/* Not behind a far call: a test walk in FCEUX with this routine in bank 6 gave 26 steps where the fixed bank
	 * gave 44, so it stays in bank 0's map tail or the fixed bank. */
	const int at = in_map >= 0 ? in_map : (int)find_free_space(rom->content, FIXED_FREE_START, 21); // Starting address for new code
	const uint16_t cpu = in_map >= 0 ? (uint16_t)(at + 0x8000) : (uint16_t)at;
	/* Branch offsets: Done (the 0xa5 byte) is at offset 16. The 1st BNE ends at offset 5, so 16 - 5 = 11; the 2nd ends
	 * at offset 10, so 16 - 10 = 6. Change both if a byte is added before Done. */
	const uint8_t code[21] = {
        0xee, ram_s & 0xff, (ram_s >> 8) & 0xff,        // inc ram_s
        0xd0, 11,                                       // BNE to Done, no overflow on first byte
        0xee, (ram_s+1) & 0xff, ((ram_s+1) >> 8) & 0xff, // inc ram_s+1
        0xd0, 6,                                        // BNE to Done, no overflow past 65535
        0xce, ram_s & 0xff, (ram_s >> 8) & 0xff,        // dec ram_s   ; stay at 65535 ($FFFF)
        0xce, (ram_s+1) & 0xff, ((ram_s+1) >> 8) & 0xff, // dec ram_s+1
        0xa5, 0x16, 0xc9, 0x20,                         // Done! Original code we overwrote
        0x60                                            // RTS
    };
	uint8_t hook[3] = {0x20, cpu & 0xff, (cpu >> 8) & 0xff}; // JSR newcode
	int hooks;

	patch(rom, (uint16_t)at, sizeof code, code);
	for (hooks = 0; hooks < 4; hooks++) {
		/* Hooks into RightSynced, LeftSynced, UpSynced, DownSynced; each is the call, then a NOP for opcode alignment. */
		static const uint16_t sites[4] = {0x3265, 0x335f, 0x3517, 0x33eb};
		vpatch(rom, sites[hooks], 4, hook[0], hook[1], hook[2], 0xea);
	}
}

/**
 * Talk to a mobile NPC to make them disappear
 *
 * @param rom The rom struct
 */
void npc_guillotine(dw_rom *rom)
{
    if (!NPC_GUILLOTINE(rom))
        return;

    /* The routine has 35 bytes and stays in the fixed bank. It cannot go behind a far call: $C04A goes on to
     * bank 0 code ($C0D4: JSR $B6C2) and bank 0 tables, which need bank 0 mapped.
     * The NPCs whose dialogue byte (read from the ROM's NPC table, not RAM) is one of these are never removed:
     * vendors and innkeepers ($00 to $15: weapons, items, keys, fairy water, inns), the radish vendor ($45),
     * the one who gives the Erdrick's Token coordinates ($6B), the Staff of Rain and Rainbow Drop guys ($6C, $6D)
     * and the one who lifts the curse ($6E). Vendor shuffling moves wares, not dialogue bytes, so shops stay.
     * LDA ($3C),Y only works because this routine replaces the one JSR at $D11F: there the talk code has $3C/$3D
     * pointing at the map's NPC table and Y at the NPC's dialogue byte (its offset plus 2). */
    const uint16_t at = find_free_space(rom->content, FIXED_FREE_START, 35);
    const uint8_t body[35] = {
        0xc9, 30,               // CMP 30: A is the NPC's offset in the NPC table. Is the NPC mobile?
        0xb0, 0x1c,             // BCS to the original call if not
        0xaa,                   // TAX
        0xb1, 0x3c,             // LDA ($3C),Y: the NPC's dialogue byte in the map's NPC table
        0xc9, 0x45,             // CMP #$45: the radish vendor?
        0xf0, 0x14,             // BEQ to the TXA before the original call, so he stays
        0xc9, 0x16,             // CMP #$16: a vendor or innkeeper ($00 to $15)?
        0x90, 0x10,             // BCC to the TXA before the original call, so they stay
        0xe9, 0x6b,             // SBC #$6B: carry is set (BCC not taken), so this is A - $6B
        0xc9, 0x04,             // CMP #4: is it one of the four NPCs the quest needs?
        0x90, 0x0a,             // BCC to the TXA before the original call, so he stays
        0xa9, 0x00,             // LDA 0
        0x95, 0x51,             // STA,X 1st NPC byte to set it to zero
        0x95, 0x52,             // STA,X 2nd NPC byte to set it to zero
        0x95, 0x53,             // STA,X 3rd NPC byte to set it to zero
        0x8a,                   // TXA: A is the offset again, since STA,X leaves X alone
        0x60,                   // RTS
        0x8a,                   // TXA: the offset again (the NPC stays)
        0x4c, 0x4a, 0xc0        // JMP $C04A: the original call; its RTS returns to the talk code
    };

    vpatch(rom, 0xd11f, 2, at & 0xff, (at >> 8) & 0xff); // Save original JSR to set NPC direction but point to newcode
    patch(rom, at, sizeof body, body);
}

/**
 * Make towns and caves share the same overworld graphic
 *
 * @param rom The rom struct
 */
void mask_ow_locations(dw_rom *rom)
{
    if (!MASK_OW_LOCATIONS(rom))
        return;

    vpatch(rom, 0xf5d8, 10,
        0x86, 0x83, 0x88, 0x85, 0x00, // Towns tiles & palette
        0x86, 0x83, 0x88, 0x85, 0x00  // Caves tiles & palette
    );
    vpatch(rom, 0x11860, 14, 0x00, 0x00, 0x07, 0x18, 0x20, 0x20, 0x40, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00); // Make the cave background black instead of blue (using the town palette)
}

/**
 * Changes the amount of gold in chests
 *
 * @param rom The rom struct
 */
void chest_gold_amount(dw_rom *rom)
{
	const uint16_t random_address = 0xe338;
    const uint16_t branch_address = 0xe343;
    const uint16_t base_lb_address = 0xe33c;
	const uint16_t base_ub_address = 0xe340;
    uint8_t random = 0;
    uint16_t base = 0;

    if(!CHEST_GOLD_AMOUNT(rom))
        return;
    else if(CHEST_GOLD_AMOUNT(rom) == 1)
    {
        base = 5;
        random = 15;
    }
    else if(CHEST_GOLD_AMOUNT(rom) == 2)
    {
        base = 120;
        random = 0;
    }
    else if(CHEST_GOLD_AMOUNT(rom) == 3)
    {
        random = (1 << mt_rand(0, 8)) - 1; // 0, 1, 3, 7, 15, 31, 63, 127, 255
        base = mt_rand(1, 2000 - random);
    }
    else if(CHEST_GOLD_AMOUNT(rom) == 4)
    {
        base = 560;
        random = 255;
    }
    vpatch(rom, random_address, 1, random);
    vpatch(rom, base_ub_address, 1, (base >> 8) & 0xff);
    vpatch(rom, base_lb_address, 1, base & 0xff);

    if(((base >> 8) & 0xff) == 0)
        vpatch(rom, branch_address, 1, 0xf0); // Change the BNE to BEQ
}

/**
 * Move (possibly) the princess to another dungeon
 *
 * @param rom The rom struct
 */
void random_princess_location(dw_rom *rom)
{
    if (!RANDOM_PRINCESS_LOC(rom))
        return;
    printf("Princess is playing 'hide and seek'...\n");

    // Map, (x,y) of Gwaelin, (x,y) of Door, (x,y) of spike tile, (x,y) coords of a brick wall to add (only if ≠ (99,99))
    uint8_t locations[][9] = {
        SWAMP_CAVE,      5,  18, 5,  20, 4,  14, 99, 99,
        ERDRICKS_CAVE,   1,  9,  1,  8,  2,  8,  99, 99,
        ERDRICKS_CAVE_2, 5,  4,  5,  5,  5,  6,  99, 99,
        MOUNTAIN_CAVE,   8,  3,  7,  3,  5,  3,  99, 99,
        MOUNTAIN_CAVE_2, 11, 10, 11, 11, 12, 11, 10, 11,
        GARINS_GRAVE_1,  11, 12, 12, 11, 14, 12, 99, 99,
        GARINS_GRAVE_1,  5,  17, 7,  16, 10, 16, 99, 99,
        GARINS_GRAVE_2,  11, 6,  11, 5,  10, 4,  99, 99,
        GARINS_GRAVE_3,  6,  15, 8,  13, 9,  16, 99, 99,
        GARINS_GRAVE_3,  11, 17, 12, 17, 14, 17, 99, 99,
        GARINS_GRAVE_3,  8,  7,  8,  8,  8,  10, 99, 99,
        GARINS_GRAVE_3,  17, 4,  19, 5,  19, 7,  99, 99,
        GARINS_GRAVE_4,  3,  3,  3,  2,  5,  1,  2,  3
    };
    int i;

    /* Shuffled stairs can cut a spot off. The Swamp Cave is not shuffled, so this always ends. */
    do {
        i = mt_rand(0, sizeof(locations)/(9*sizeof(uint8_t))-1);
    } while (!stair_tile_reachable(locations[i][0], locations[i][5], locations[i][6]));

    set_dungeon_tile(rom, locations[0][0], locations[0][1], locations[0][2], 2); // Remove original Gwaelin
    set_dungeon_tile(rom, locations[i][0], locations[i][1], locations[i][2], 6); // Create brand new Gwaelin

    set_dungeon_tile(rom, locations[0][0], locations[0][3], locations[0][4], 2); // Remove original door
    set_dungeon_tile(rom, locations[i][0], locations[i][3], locations[i][4], 5); // Create brand new door

    if(locations[i][7] < 99 && locations[i][8] < 99)
        set_dungeon_tile(rom, locations[i][0], locations[i][7], locations[i][8], 0); // Add optional brick wall

    rom->spike_table->map[1] = locations[i][0];
    rom->spike_table->x[1] = locations[i][5];
    rom->spike_table->y[1] = locations[i][6];
    rom->princess_map = locations[i][0];
    spoiler_record_princess(locations[i][0], locations[i][1], locations[i][2],
                            locations[i][3], locations[i][4], locations[i][5], locations[i][6]);
}

static uint16_t run_bank_win_code = 0;

/* Which of Free Charlock (1), Auto Return (2), Responsive Controls (4), Auto Stairs (8) and Auto Doors (32) went into
 * this ROM. They are mixed into the checksum by hand, so two racers match only if both have the same ones. */
static uint8_t gameplay_patches = 0;

/* A spoiler log was asked for. It changes the checksum (16), so a racer with one never matches a racer without. */
static BOOL write_spoiler = FALSE;

void dwr_set_spoiler(BOOL enabled)
{
    write_spoiler = enabled;
}

static uint64_t rom_checksum(dw_rom *rom)
{
    /* Expansion banks hold code and music that change the game, so they count too. */
    uint64_t crc = crc64(0, rom->content, 0x10000);
    crc = crc64(crc, rom->expansion, EXPANSION_SIZE);
    uint8_t mixed = gameplay_patches | (write_spoiler ? 0x10 : 0);

    if (mixed)
        crc = crc64(crc, &mixed, 1);
    return crc;
}

/**
 * After the Dragonlord's second form dies, the game would put the hero back on the overworld at Charlock.
 * With Auto Return on it takes the tail of the Return spell instead, which puts the hero in front of Tantegel.
 *
 * @param rom The rom struct
 */
static void auto_return(dw_rom *rom)
{
    if (!AUTO_RETURN(rom))
        return;
    printf("Returning automatically after the Dragonlord...\n");
    /* Was: ldx #$12 : lda #$02 : jmp $d9e2 (leave by the Charlock warp). */
    vpatch(rom, 0xea03, 7, 0x4c, 0x00, 0xdb, 0xea, 0xea, 0xea, 0xea);
    gameplay_patches |= 2;
}

/**
 * Stepping onto stairs takes them, the way stepping onto a town or cave enters it.
 *
 * After each step the game reads the tile under the hero ($CDAD), and at $CDB4 does
 * cmp #$07 : bcc $cdbf, so tiles 7 to 9 (town, cave, castle) go on to $D941. This points that
 * bcc at a block in the spike hole at $CD5C instead, which takes stairs (3 up, 5 down) through
 * $D9BA, inside the STAIRS command, so stair shuffle and the other stair patches still apply.
 * $D9BA skips the command's own tile read ($D9AF-$D9B9), the same read $CDAD just did; X, Y and
 * $3C are unchanged since then. Arriving on stairs is not a step, so taking stairs never loops.
 * The hidden Charlock stairs read as floor until they are found, so they work once found and the
 * hero steps onto them again. The stair at Mountain Cave (map 22) x 0, y 0 is skipped.
 *
 * This must run right after spike_rewrite, which frees $CD5C-$CD79, before any free space search.
 *
 * @param rom The rom struct
 */
static uint8_t auto_stairs_write(dw_rom *rom, uint8_t mx, uint8_t my)
{
    const uint16_t c = 0xcd5c;
    uint8_t take_off;

    vpatch(rom, c, 5,
        0x4a,             /*   lsr a : of tiles 0-6, only 3 and 5 leave    */
        0x90, 0x60,       /*   bcc $cdbf : carry set and A not 0           */
        0xf0, 0x5e        /*   beq $cdbf                                   */
    );
    if (mx == 0 && my == 0) {
        vpatch(rom, c + 5, 10,
            0xa5, 0x45,   /*   lda $45 : map number                        */
            0x49, 0x16,   /*   eor #22 : Mountain Cave                     */
            0x05, 0x3a,   /*   ora $3a : hero X                            */
            0x05, 0x3b,   /*   ora $3b : hero Y; 0 only at map 22 (0,0)    */
            0xf0, 0x54    /*   beq $cdbf : that stair stays a normal tile  */
        );
        take_off = 15;
    } else if (my == 0) {
        vpatch(rom, c + 5, 14,
            0xa5, 0x45,   /*   lda $45 : map number                        */
            0x49, 0x16,   /*   eor #22 : Mountain Cave                     */
            0x05, 0x3b,   /*   ora $3b : hero Y (0)                        */
            0xd0, 0x06,   /*   bne take                                    */
            0xa5, 0x3a,   /*   lda $3a : hero X                            */
            0xc9, mx,     /*   cmp #mx                                     */
            0xf0, 0x50    /*   beq $cdbf : that stair stays a normal tile  */
        );
        take_off = 19;
    } else if (mx == 0) {
        vpatch(rom, c + 5, 14,
            0xa5, 0x45,   /*   lda $45 : map number                        */
            0x49, 0x16,   /*   eor #22 : Mountain Cave                     */
            0x05, 0x3a,   /*   ora $3a : hero X (0)                        */
            0xd0, 0x06,   /*   bne take                                    */
            0xa5, 0x3b,   /*   lda $3b : hero Y                            */
            0xc9, my,     /*   cmp #my                                     */
            0xf0, 0x50    /*   beq $cdbf : that stair stays a normal tile  */
        );
        take_off = 19;
    } else {
        /* Mountain Cave is square (14x14), so the far corner always has mx == my (13). */
        vpatch(rom, c + 5, 16,
            0xa5, 0x3a,   /*   lda $3a : hero X                            */
            0xc5, 0x3b,   /*   cmp $3b : hero Y (leaves A = X)             */
            0xd0, 0x0a,   /*   bne take                                    */
            0x49, mx,     /*   eor #mx : 0 only when X == Y == mx          */
            0xd0, 0x06,   /*   bne take                                    */
            0xa5, 0x45,   /*   lda $45 : map number                        */
            0xc9, 0x16,   /*   cmp #22 : Mountain Cave                     */
            0xf0, 0x4e    /*   beq $cdbf : that stair stays a normal tile  */
        );
        take_off = 21;
    }
    if (RESPONSIVE_CONTROLS(rom)) {
        vpatch(rom, c + take_off, 9,
            0x4e, 0x0d, 0x68, /* lsr $680d : Responsive Controls keeps the    */
            0x0e, 0x0d, 0x68, /* asl $680d : presses made during the step and */
                              /* adds them to the pad after it. Drop only A,  */
                              /* which would open the menu after the stairs.  */
            0x4c, 0xba, 0xd9  /* jmp $d9ba : the STAIRS command               */
        );
        return (uint8_t)(take_off + 9);
    }
    vpatch(rom, c + take_off, 3, 0x4c, 0xba, 0xd9); /* jmp $d9ba : the STAIRS command */
    return (uint8_t)(take_off + 3);
}

static void auto_stairs(dw_rom *rom)
{
    const uint16_t c = 0xcd5c;
    const uint8_t n = ROTATE_DUNGEONS(rom)
        ? (RESPONSIVE_CONTROLS(rom) ? 30 : 24)
        : (RESPONSIVE_CONTROLS(rom) ? 24 : 18);
    uint8_t i;

    if (!AUTO_STAIRS(rom))
        return;
    for (i = 0; i < n; i++) {
        if (rom->content[c + i] != 0xff) {
            printf("No room for Auto Stairs.\n");
            dwr_no_room();
        }
    }
    printf("Taking stairs automatically...\n");
    if (ROTATE_DUNGEONS(rom)) {
        /* Reserve the spike hole until rotate_dungeons decides the Mountain Cave corner. */
        memset(&rom->content[c], 0xea, n);
    } else {
        auto_stairs_write(rom, 0, 0);
    }
    /* Was: bcc $cdbf (offset 7). Now bcc $cd5c; $CDB8 on (the town check) is unchanged. */
    vpatch(rom, 0xcdb7, 1, 0xa4);
    gameplay_patches |= 8;
}

static void auto_stairs_finish(dw_rom *rom)
{
    const uint16_t c = 0xcd5c;
    const uint8_t reserved = RESPONSIVE_CONTROLS(rom) ? 30 : 24;
    uint8_t mx = 0, my = 0, used;

    if (!AUTO_STAIRS(rom) || !ROTATE_DUNGEONS(rom))
        return;
    dungeon_mountain_corner(&mx, &my);
    used = auto_stairs_write(rom, mx, my);
    if (used < reserved)
        memset(&rom->content[c + used], 0xff, reserved - used);
}

/**
 * Walking into a locked door opens it when the hero has a key, as the DOOR command would.
 *
 * A step checks its target at $B1CC in bank 0: GetBlockID ($AC17) leaves the tile in $3C and the tile's x, y in
 * $42, $43. A tile from $0E up (doors are $11), or an NPC in the way, goes to $B1DD, which puts the target
 * ($8E, $8F) back, drops 2 return addresses at $B1E5 (4 pla), plays the bump at $B1E9 (where the bonk counter and
 * Damage Bonks hook), clears $4F and goes back to the main loop at $CB30. An NPC leaves a floor tile in $3C.
 *
 * This replaces the 4 pla at $B1E5 with jmp hook : nop. The hook does the 4 pla, then a door ($11), a key and a
 * free slot in the open door table ($600C, 8 doors) open the door: the key is used, then a copy of what $DCBA-$DCDF
 * of the DOOR command does (store the door, open sound $94, redraw at $AD66) runs, and it leaves at $B1EE, past the bump,
 * so no bonk is counted or hurts. Anything else goes on to $B1E9 as before. The command's tail is not used: it
 * waits for every button to be let go ($DCE0), which would stop a held walk, and it closes the command window
 * ($CF6A), which is not open. Unlike the command, a full table keeps the key. The key use copies no_keys (no key
 * needed or used) and unbreakable_keys (used only in the throne room, map 5) by flag, so call order does not matter.
 *
 * None of the hooks of Responsive Controls ($CAA2, the frame waits, the jsr $b219 sites) or Auto Stairs ($CDB7)
 * is on the blocked path $B1CC-$B1F4, and an open door leaves it the same way a bump does.
 *
 * The code goes in the spare end of the map in bank 0 (bank 0 is mapped, as the hook is in bank 0 code), so this
 * must run after the map is written; when that is full, in the fixed bank.
 *
 * @param rom The rom struct
 */
static void auto_doors(dw_rom *rom)
{
    static const uint8_t head[10] = {
        0x68, 0x68, 0x68, 0x68,   /*   pla x4 : the code this replaced           */
        0xa5, 0x3c,               /*   lda $3c : the tile that stopped the step  */
        0xc9, 0x11,               /*   cmp #$11 : a locked door?                 */
        0xd0, 0x00                /*   bne bonk (offset set below)               */
    };
    static const uint8_t have_key[4] = {
        0xa5, 0xbf,               /*   lda $bf : keys                            */
        0xf0, 0x0d                /*   beq bonk                                  */
    };
    static const uint8_t slot[16] = {
        0xa2, 0x00,               /*   ldx #0 : find a free slot, as $DCAA does  */
        0xbd, 0x0c, 0x60,         /* loop: lda $600c,x                           */
        0xf0, 0x09,               /*   beq open                                  */
        0xe8, 0xe8,               /*   inx : inx                                 */
        0xe0, 0x10,               /*   cpx #$10                                  */
        0xd0, 0xf5,               /*   bne loop                                  */
        0x4c, 0xe9, 0xb1          /* bonk: jmp $b1e9 : the bump, as before       */
    };
    static const uint8_t use_key[2] = {
        0xc6, 0xbf                /* open: dec $bf                               */
    };
    static const uint8_t use_key_unbreakable[8] = {
        0xa5, 0x45,               /* open: lda $45 : map                         */
        0xc9, 0x05,               /*   cmp #5 : the throne room                  */
        0xd0, 0x02,               /*   bne +2                                    */
        0xc6, 0xbf                /*   dec $bf                                   */
    };
    static const uint8_t open[37] = {
        0xa5, 0x42, 0x9d, 0x0c, 0x60, /* lda $42 : sta $600c,x : the door's x    */
        0x38, 0xe5, 0x3a,             /* sec : sbc $3a                           */
        0x0a, 0x85, 0x0f,             /* asl a : sta $0f : x offset of the block */
        0xa5, 0x43, 0x9d, 0x0d, 0x60, /* lda $43 : sta $600d,x : the door's y    */
        0x38, 0xe5, 0x3b,             /* sec : sbc $3b                           */
        0x0a, 0x85, 0x10,             /* asl a : sta $10 : y offset of the block */
        0xa9, 0x00, 0x85, 0x4c,       /* lda #0 : sta $4c                        */
        0xa9, 0x94, 0x00, 0x04, 0x17, /* lda #$94 : brk $04 $17 : the door sound */
        0x20, 0x66, 0xad,             /* jsr $ad66 : draw the open door          */
        0x4c, 0xee, 0xb1              /* jmp $b1ee : the end of the bump, no sound */
    };
    uint8_t code[sizeof head + sizeof have_key + sizeof slot + sizeof use_key_unbreakable + sizeof open];
    uint8_t n = 0, key = 0;
    int at;
    uint16_t cpu;

    if (!AUTO_DOORS(rom))
        return;
    printf("Opening doors automatically...\n");
    memcpy(code, head, sizeof head);
    n = sizeof head;
    if (!NO_KEYS(rom)) {
        memcpy(code + n, have_key, sizeof have_key);
        n += sizeof have_key;
        key = sizeof have_key;
    }
    code[9] = (uint8_t)(key + 13); /* bne bonk: over the key check and to the end of the slot search */
    memcpy(code + n, slot, sizeof slot);
    n += sizeof slot;
    if (UNBREAKABLE_KEYS(rom) && !NO_KEYS(rom)) {
        memcpy(code + n, use_key_unbreakable, sizeof use_key_unbreakable);
        n += sizeof use_key_unbreakable;
    } else if (!NO_KEYS(rom)) {
        memcpy(code + n, use_key, sizeof use_key);
        n += sizeof use_key;
    }
    memcpy(code + n, open, sizeof open);
    n += sizeof open;

    at = map_tail_space(rom, n);
    cpu = (uint16_t)(at + 0x8000);
    if (at < 0) {
        at = dwr_try_free_space(rom->content, FIXED_FREE_START, n);
        cpu = (uint16_t)at;
    }
    if (at < 0) {
        if (dwr_packing()) /* the first pass runs out often; the tight-packing retry usually fits */
            printf("No room for Auto Doors.\n");
        dwr_no_room();
    }
    patch(rom, (uint32_t)at, n, code);
    /* Was: pla x4 at $B1E5. */
    vpatch(rom, 0x31e5, 4, 0x4c, LO(cpu), HI(cpu), 0xea);
    gameplay_patches |= 32;
}

#define RC_CPU(x) ((uint16_t)((x) < 0x4000 ? (x) + 0x8000 : (x)))

/* Far calls into bank 7, through the game's own BRK handler at $FD3A. The 3 bytes `brk, index, bank` map the bank,
 * call the routine whose address is at $8000 + 2 * index, and map the old bank back when it ends with rts.
 * The bank byte is FAR_BANK << 4 | 7. The handler takes the bank from the high nibble (plus 16 when bit 3 is set,
 * which a far call never uses), so any bank up to 15 works. The NMI ($FF15-$FF2A) looks
 * for a low nibble of 7 in the byte at the PC it interrupted: that is how it restarts a BRK it took over. With any
 * other low nibble that byte runs as an opcode, and $60 would be rts.
 * A, X and Y pass both ways. Only C, V and D pass in: the handler sets N and Z from the bank number before the
 * callee runs. All flags pass out. A call costs about 334 cycles more than a jsr and at its peak 6 more stack bytes
 * (3 while the callee runs). It uses zero page $30-$34 and $37-$39, so only code that runs in the main loop, never
 * in the NMI, may be called this way, and the call site must not keep anything in those bytes.
 * The call table is the first FAR_SLOTS words from $8000, then the frame timers (TIMERS_BANK7, which the NMI
 * maps and jumps to directly), and the routines follow them, growing up to the reset stub
 * at $BFD8 (add_reset_stubs), or up to the Zelda II map at $A000 when that map is on. */
#define FAR_BANK 7
#define FAR_TABLE 0x8000
#define FAR_INDEX 0 /* (FAR_TABLE - $8000) / 2 */
#define FAR_SLOTS 32
#define FAR_END 0xbfd8 /* the reset stub and vectors are above this */
static int far_used;
static uint16_t far_next; /* the next free byte below FAR_END */

_Static_assert(TIMERS_BANK7 == FAR_TABLE + 2 * FAR_SLOTS, "the timers sit right after the far-call table");

static void far_reset(void)
{
    far_used = 0;
    far_next = TIMERS_BANK7 + TIMERS_BANK7_SIZE; /* the routines go after the frame timers (setup_expansion) */
}

static BOOL far_free(const uint8_t *b6, uint16_t at, int n)
{
    int i;

    for (i = at - 0x8000; i < at - 0x8000 + n; i++)
        if (b6[i] != 0xff)
            return FALSE;
    return TRUE;
}

/* The CPU address where a routine of n bytes would go in bank 7 next, or 0 when it does not fit. Routines go
 * one after another from the end of the call table up to FAR_END. */
static uint16_t far_space(dw_rom *rom, int n)
{
    const uint8_t *b6 = &rom->expansion[(FAR_BANK - 3) * 0x4000];
    uint16_t entry = (uint16_t)(FAR_TABLE + 2 * far_used);
    const uint16_t end = rom->map.z2_bank7 ? Z2_BANK7_PTRS : FAR_END;

    if (far_used >= FAR_SLOTS || !far_free(b6, entry, 2))
        return 0;
    if (far_next + n <= end && far_free(b6, far_next, n))
        return far_next;
    return 0;
}

/* far_space for n bytes that far_place will split into `entries` routines, each taking a call table slot. */
static uint16_t far_space_for(dw_rom *rom, int n, int entries)
{
    return far_used + entries <= FAR_SLOTS ? far_space(rom, n) : 0;
}

/* Installs Bank 7 RLE reader shims for the Zelda II overworld ($A000-$BFD7 in Bank 7), and hooks $CDC6
 * so stepping onto a Safe Road tile (tile $E, $6816 == 2) skips both vanilla encounters and the danger meter. */
static void z2_bank7_and_roads(dw_rom *rom)
{
    if (rom->map.z2_bank7) {
        static const uint8_t rle_row[37] = {
            0x0a,                                               /* asl a */
            0xa8,                                               /* tay */
            0xb9, LO(Z2_BANK7_PTRS), HI(Z2_BANK7_PTRS),         /* lda $a000,y */
            0x85, 0x40,                                         /* sta $40 */
            0xb9, LO(Z2_BANK7_PTRS + 1), HI(Z2_BANK7_PTRS + 1), /* lda $a001,y */
            0x85, 0x41,                                         /* sta $41 */
            0xa0, 0x00,                                         /* ldy #$00 */
            0x84, 0x3d,                                         /* sty $3d */
            /* loop (+16): */
            0xb1, 0x40,                                         /* lda ($40),y */
            0x29, 0x0f,                                         /* and #$0f */
            0x38,                                               /* sec */
            0x65, 0x3d,                                         /* adc $3d */
            0x85, 0x3d,                                         /* sta $3d */
            0xa5, 0x3c,                                         /* lda $3c */
            0xc5, 0x3d,                                         /* cmp $3d */
            0x90, 0x03,                                         /* bcc +3 (done) */
            0xc8,                                               /* iny */
            0xd0, 0xee,                                         /* bne -18 (loop) */
            /* done (+34): */
            0xb1, 0x40,                                         /* lda ($40),y */
            0x60                                                /* rts */
        };
        uint8_t call_row[3], call_same[3];

        if (!far_place(rom, rle_row, (int)sizeof(rle_row), call_row) ||
                !far_place(rom, &rle_row[12], (int)(sizeof(rle_row) - 12), call_same)) {
            printf("Not enough space in bank 7 for Zelda II map shims!\n");
            dwr_no_room();
        }
        /* Bank 0 $ABE8 (water shore row lookup), $ABF4 (same-row shore lookup), $AC5A (main tile lookup). */
        vpatch(rom, 0x2be8, 6, call_row[0], call_row[1], call_row[2], 0x4c, 0x0d, 0xac);
        vpatch(rom, 0x2bf4, 6, call_same[0], call_same[1], call_same[2], 0x4c, 0x0d, 0xac);
        vpatch(rom, 0x2c5a, 8, 0xa5, 0x3e, call_row[0], call_row[1], call_row[2], 0x4c, 0x81, 0xac);
    }

    if (rom->map.has_roads && memcmp(&rom->content[0xcdc6], "\xa5\xe0\xc9\x06", 4)) {
        printf("Safe Road left out: the encounter check at $CDC6 is not the vanilla code.\n");
    } else if (rom->map.has_roads) {
        /* Hook $CDC6 (after Archipelago's $CDBF mailbox hook) to return early on Safe Road ($6816 == 2,
         * overworld $45 == 1, grass metatile $E0 == 0). Skips both vanilla rolls and danger_meter. */
        uint16_t at = find_free_space(rom->content, FIXED_FREE_START, 25);
        vpatch(rom, at, 25,
            0xa5, 0xe0,                               /* lda $e0 */
            0xd0, 0x0d,                               /* bne normal */
            0xa5, 0x45,                               /* lda $45 */
            0xc9, 0x01,                               /* cmp #$01 (overworld) */
            0xd0, 0x07,                               /* bne normal */
            0xad, 0x16, 0x68,                         /* lda $6816 */
            0xc9, 0x02,                               /* cmp #$02 (TILE_ROAD) */
            0xf0, 0x07,                               /* beq done */
            0xa5, 0xe0,                               /* normal: lda $e0 */
            0xc9, 0x06,                               /* cmp #$06 */
            0x4c, 0xca, 0xcd,                         /* jmp $cdca */
            0x60);                                    /* done: rts */
        vpatch(rom, 0xcdc6, 4, 0x4c, LO(at), HI(at), 0xea);
    }
}

/* Puts a routine in bank 7 and gives the 3 bytes that call it. FALSE when there is no room. */
static BOOL far_place(dw_rom *rom, const uint8_t *code, int n, uint8_t call[3])
{
    uint8_t *b6 = &rom->expansion[(FAR_BANK - 3) * 0x4000];
    uint16_t entry = (uint16_t)(FAR_TABLE + 2 * far_used);
    const uint16_t at = far_space(rom, n);

    if (!at)
        return FALSE;
    b6[entry - 0x8000] = LO(at);
    b6[entry - 0x8000 + 1] = HI(at);
    memcpy(&b6[at - 0x8000], code, (size_t)n);
    call[0] = 0x00;
    call[1] = (uint8_t)(FAR_INDEX + far_used);
    call[2] = (uint8_t)((FAR_BANK << 4) | 0x07);
    far_next = (uint16_t)(at + n);
    far_used++;
    return TRUE;
}

/* The DL2 damage box: dl2_count and dl2_draw sit with the frame timers in bank 7 (timers_bank7.asm), so it takes a call
 * table slot pointing there and dl2_hit's far call ($E95D hook) gets that slot's index. With no slot left,
 * the DL2 damage box is left out. */
static void dl2_damage_box(dw_rom *rom)
{
    uint8_t *b7 = &rom->expansion[(FAR_BANK - 3) * 0x4000];
    const uint16_t entry = (uint16_t)(FAR_TABLE + 2 * far_used);

    rom->dl2_box_placed = 0;
    if (!DL2_DAMAGE_BOX(rom))   /* dl2_hit is free space now (free_unused_patch_routines): write nothing there */
        return;
    if (far_used >= FAR_SLOTS || !far_free(b7, entry, 2)) {
        printf("No far call slot left for the DL2 damage box; it is left out.\n");
        vpatch(rom, DL2_FAR, 3, 0xea, 0xea, 0xea);
        return;
    }
    b7[entry - 0x8000] = LO(DL2_COUNT_B7);
    b7[entry - 0x8000 + 1] = HI(DL2_COUNT_B7);
    vpatch(rom, DL2_FAR + 1, 1, (uint8_t)(FAR_INDEX + far_used));
    far_used++;
    rom->dl2_box_placed = 1;
}

/* Points the next far call table slot at a bank 7 address. Returns the slot's index byte for "brk : index : $77",
 * or -1 with no slot left. */
static int far_claim(dw_rom *rom, uint16_t b7_addr)
{
    uint8_t *b7 = &rom->expansion[(FAR_BANK - 3) * 0x4000];
    const uint16_t entry = (uint16_t)(FAR_TABLE + 2 * far_used);

    if (far_used >= FAR_SLOTS || !far_free(b7, entry, 2))
        return -1;
    b7[entry - 0x8000] = LO(b7_addr);
    b7[entry - 0x8000 + 1] = HI(b7_addr);
    return FAR_INDEX + far_used++;
}

/**
 * Princess Coordinates: once Gwaelin is returned, standing still on the overworld opens a small box with how far
 * the hero is from Tantegel ("N  12", "E   7"), right under the pop-up stats window. Stands in for Gwaelin's Love,
 * so Cursed Princess, which keeps Love, has none. Runs after death_counter and key_herb_counter, which set where
 * the stats window is.
 * The box is window 34, a new entry at the end of the window table ($AFB0, bank 1), which is where the stats
 * window's data was before it moved. The idle code at $CB39 far-calls pc_open in timers_bank7.asm, which opens
 * the stats window and then the box (pc_show says when), and closing the stats window clears the box too (pc_close).
 *
 * @param rom The rom struct
 */
/* Princess Coordinates' room, claimed before the checksum (princess_coordinates_room) so whether the box ships
 * depends only on gameplay flags; the window layout, which the personal counters change, is written after it. */
#define PC_WIN_MAX (4 + 0x13 + 2 + 5)   /* the stats window with the death and herb/key rows */
static int pc_win = -1, pc_box = -1, pc_slot[3];

static int pc_room(dw_rom *rom, uint16_t n)
{
    int at = search_free_space(rom->content, 0x7f0a, BANK_1_FREE_END, n);

    return at >= 0 ? at : dwr_try_free_space(rom->content, FIXED_FREE_START, n);
}

static void princess_coordinates_room(dw_rom *rom)
{
    int used;

    pc_win = pc_box = -1;
    rom->pc_placed = 0;
    if (!PRINCESS_COORDS(rom) || !LOVE_REMOVED(rom))
        return;
    if (memcmp(&rom->content[0x6f48], "\x8d\x09\x60", 3) || memcmp(&rom->content[0xcb39], "\x20\xf0\xc6\x00", 4)
            || rom->content[0x6f6c] != 0xb0 || rom->content[0x6f6d] != 0xaf) {
        printf("The window code is not as expected, so Princess Coordinates are left out.\n");
        return;
    }
    if (far_used + 3 > FAR_SLOTS) {
        printf("No far call slots left for Princess Coordinates; they are left out.\n");
        return;
    }
    /* Held as 0 bytes until princess_coordinates() fills them. */
    pc_box = pc_room(rom, 7);
    if (pc_box >= 0)
        memset(&rom->content[pc_box], 0x00, 7);
    pc_win = pc_box < 0 ? -1 : pc_room(rom, PC_WIN_MAX);
    if (pc_win < 0) {
        if (pc_box >= 0)
            memset(&rom->content[pc_box], 0xff, 7);
        pc_box = -1;
        printf("No room for Princess Coordinates; they are left out.\n");
        return;
    }
    memset(&rom->content[pc_win], 0x00, PC_WIN_MAX);
    used = far_used;
    pc_slot[0] = far_claim(rom, PC_CLOSE_B7);   /* 3 slots were checked above */
    pc_slot[1] = far_claim(rom, PC_OPEN_B7);
    pc_slot[2] = far_claim(rom, PC_VALUE_B7);
    if (pc_slot[0] < 0 || pc_slot[1] < 0 || pc_slot[2] < 0) {   /* give the held room back */
        memset(&rom->content[pc_box], 0xff, 7);
        memset(&rom->content[pc_win], 0xff, PC_WIN_MAX);
        if (far_used > used)
            memset(&rom->expansion[(FAR_BANK - 3) * 0x4000 + (FAR_TABLE - 0x8000) + 2 * used], 0xff,
                   (size_t)(2 * (far_used - used)));
        pc_box = pc_win = -1;
        far_used = used;
        printf("No far call slot left for Princess Coordinates; they are left out.\n");
    }
}

static uint16_t pc_cpu(int at)
{
    return at >= 0xc000 ? (uint16_t)at : (uint16_t)(at + 0x4000);
}

static void princess_coordinates(dw_rom *rom)
{
    uint8_t box[7] = { 0x01, 0x03, 0x08, 0x00,         /* 3 rows high, 8 wide; placed under the stats window below */
                       0x88,                           /* top border */
                       0x9c,                           /* code $9C: N or S, and how far */
                       0x9d };                         /* code $9D: E or W, and how far */
    const uint16_t chain = rom->content[0x6379] | (rom->content[0x637a] << 8);
    uint8_t *b7 = &rom->expansion[(FAR_BANK - 3) * 0x4000];
    uint16_t ptr = rom->content[0x6f6c] | (rom->content[0x6f6d] << 8);
    uint16_t at = ptr >= 0xc000 ? ptr : (uint16_t)(ptr - 0x4000);
    const uint16_t bp = pc_cpu(pc_box);

    if (pc_win < 0)
        return;
    /* The stats window leaves $AFB0 for the new table entry and the value code stub (16 bytes there).
     * key_herb_counter() already put it in pc_win; otherwise it moves there now. */
    if (ptr == 0xafb0) {
        patch(rom, (uint16_t)pc_win, (uint16_t)(4 + 0x13 + (DEATH_COUNTER(rom) ? 2 : 0)), &rom->content[at]);
        ptr = pc_cpu(pc_win);
        at = (uint16_t)pc_win;
        vpatch(rom, 0x6f6c, 2, LO(ptr), HI(ptr));
    }
    /* Right under the stats window, as wide, so clearing the window and 3 more rows clears both (pc_close).
     * Position: high nibble row, low nibble column, in 2-tile blocks; byte 1 is the height in blocks. */
    box[2] = rom->content[at + 2];
    box[3] = (uint8_t)((((rom->content[at + 3] >> 4) + rom->content[at + 1]) << 4) | (rom->content[at + 3] & 0x0f));
    patch(rom, (uint16_t)pc_box, sizeof(box), box);

    b7[PC_PTR_B7 - 0x8000] = LO(ptr);
    b7[PC_PTR_B7 - 0x8000 + 1] = HI(ptr);
    b7[PC_TX_B7 - 0x8000] = rom->map.warps_from[WARP_TANTEGEL].x;
    b7[PC_TY_B7 - 0x8000] = rom->map.warps_from[WARP_TANTEGEL].y;
    vpatch(rom, 0x6fb0, 16,
        LO(bp), HI(bp),                           /* window 34: the box */
        0xad, 0xdf, 0x64, 0xc9, 0x04, 0xb0, 0x03, /* codes $9C, $9D; the others go on down the chain */
        0x4c, LO(chain), HI(chain),
        0x00, (uint8_t)pc_slot[2], 0x77,          /* pc_value fills the print buffer */
        0x60);
    vpatch(rom, 0x6378, 3, 0x20, 0xb2, 0xaf);
    vpatch(rom, 0xcb39, 4, 0x00, (uint8_t)pc_slot[1], 0x77, 0xea); /* pc_open: the stats window, then the box */
    vpatch(rom, 0x6f48, 3, 0x00, (uint8_t)pc_slot[0], 0x77);       /* pc_close, then rts as before */
    rom->pc_placed = 1;
    printf("Gwaelin will show your coordinates once she is home...\n");
}

/**
 * X Search Spot: once Gwaelin is home, the overworld search spot is drawn as a marked block (4 font "?"
 * tiles), so it stands out. Drawing only: the map byte is not changed, so walking, fights and SEARCH see the
 * real terrain. The 2 block draw routines in bank 0 read the block's 4 tiles through $40/$41 at $A9F8 and
 * $AE3D, with the block's map X/Y in $42/$43 (set by the lookup at $AC17). A hook at each checks X, and for the
 * spot's column far-calls xs_far (timers_bank7.asm), which points $40/$41 at the marked block when the map is the
 * overworld, Gwaelin is home ($DF bit 1) and Y is the spot.
 *
 * @param rom The rom struct.
 */
static void x_search_spot(dw_rom *rom)
{
    uint8_t *b7 = &rom->expansion[(FAR_BANK - 3) * 0x4000];
    int at, slot;
    uint16_t cpu = 0x8000, check, a, b, entry;

    rom->x_spot_placed = 0;
    if (!X_SEARCH_SPOT(rom) || rom->search_table->map[0] != 1 || !rom->search_table->item[0])
        return;
    if (memcmp(&rom->content[0x29f8], "\xa6\x22\xa0\x00", 4)
            || memcmp(&rom->content[0x2e3d], "\xa0\x00\xb1\x40", 4)) {
        printf("The block draw code is not as expected, so the X Search Spot is left out.\n");
        return;
    }
    if (far_used >= FAR_SLOTS) {
        printf("No far call slot left for the X Search Spot; it is left out.\n");
        return;
    }
    at = map_tail_space(rom, 31);
    if (at < 0) {
        at = dwr_try_free_space(rom->content, FIXED_FREE_START, 31);
        cpu = 0;
    }
    if (at < 0) {
        printf("No room for the X Search Spot, left out\n");
        return;
    }
    slot = far_claim(rom, XS_FAR_B7);
    if (slot < 0) {   /* nothing is written yet, so the room found above stays free */
        printf("No far call slot left for the X Search Spot; it is left out.\n");
        return;
    }
    check = (uint16_t)(at + cpu);
    a = check + 10;
    b = a + 8;
    entry = b + 8;
    b7[XS_Y_B7 - 0x8000] = rom->search_table->y[0];
    b7[XS_ENT_B7 - 0x8000] = LO(entry);
    b7[XS_ENT_B7 - 0x8000 + 1] = HI(entry);
    vpatch(rom, (uint16_t)at, 31,
        0xa5, 0x42, 0xc9, rom->search_table->x[0], 0xd0, 0x03, /* only the spot's column goes on to bank 7 */
        0x00, (uint8_t)slot, 0x77,                      /* xs_far: Y, map and Gwaelin, then $40/$41 */
        0x60,
        0x20, LO(check), HI(check), 0xa6, 0x22, 0xa0, 0x00, 0x60,             /* $A9F8 */
        0x20, LO(check), HI(check), 0xa0, 0x00, 0xb1, 0x40, 0x60,             /* $AE3D */
        0x4b, 0x4b, 0x4b, 0x4b, 0x00);                  /* 4 "?" tiles, palette 0 */
    vpatch(rom, 0x29f8, 4, 0x20, LO(a), HI(a), 0xea);
    vpatch(rom, 0x2e3d, 4, 0x20, LO(b), HI(b), 0xea);
    rom->x_spot_placed = 1;
}

/* Torch and Fairy Water crits: torch_roll is in bank 7, so it takes a call table slot. With none left, the far
 * call becomes clc : nop : nop and they never crit. */
static void torch_crits(dw_rom *rom)
{
    int slot;

    rom->torch_crits = 0;
    if (!TORCH_IN_BATTLE(rom))
        return;   /* torch_in_battle() did not install torch_hit: TORCH_FAR is free space other code may use */
    if (!TORCH_CRITS(rom))
        return;   /* free_unused_patch_routines() made torch_hit a jmp $E694 and freed the rest: write nothing there */
    slot = far_claim(rom, TORCH_ROLL_B7);

    if (slot < 0) {
        printf("No far call slot left for torch crits; they are left out.\n");
        vpatch(rom, TORCH_FAR, 3, 0x18, 0xea, 0xea);
        return;
    }
    vpatch(rom, TORCH_FAR + 1, 1, (uint8_t)slot);
    rom->torch_crits = 1;
}

BOOL dwr_far_room(dw_rom *rom, int n)
{
    return far_space(rom, n) != 0;
}

BOOL dwr_far_place(dw_rom *rom, const uint8_t *code, int n, uint8_t call[3])
{
    return far_place(rom, code, n, call);
}

/* Puts a routine that ends with rts in bank 7, and a 6 byte stub in the fixed bank that makes the far call and
 * then jumps to jmp_to. Returns the stub's address. Stops the build when either bank has no room. */
static uint16_t far_stub(dw_rom *rom, const uint8_t *body, int n, uint16_t jmp_to)
{
    uint8_t call[3];
    uint16_t at;

    if (!far_place(rom, body, n, call)) {
        printf("Not enough space left for these %d bytes!\n", n);
        dwr_no_room();
    }
    if (HI(jmp_to) == 0xff) {   /* the block would end in $FF, which find_free_space reads as free: add a nop */
        at = find_free_space(rom->content, FIXED_FREE_START, 7);
        vpatch(rom, at, 7, call[0], call[1], call[2], 0x4c, LO(jmp_to), HI(jmp_to), 0xea);
        return at;
    }
    at = find_free_space(rom->content, FIXED_FREE_START, 6);
    vpatch(rom, at, 6, call[0], call[1], call[2], 0x4c, LO(jmp_to), HI(jmp_to));
    return at;
}

/**
 * Installs Bank 7 timestamp recorders for sillydabbit's KEY ITEMS and SPELL ending screens.
 * Runs inside setup_expansion() after do_chest_flags(), show_spells_learned(), and max_keys().
 */
static void stats_screen_hooks(dw_rom *rom)
{
    uint8_t call[3];
    uint8_t max_k;
    uint16_t item_base, item_tab, rec_at_x, spell_stub;

    /* 1. Inventory item discovery recorder (hooked into SORT_INV_RECORD_HOOK).
     *    Also hosts rec_at_x (offset +0x14) shared by sword, armor, and key hooks. */
    item_base = far_space(rom, 74);
    if (!item_base) {
        printf("Not enough space in bank 7 for stats screen hooks!\n");
        dwr_no_room();
    }
    rec_at_x = (uint16_t)(item_base + 0x14);
    item_tab = (uint16_t)(item_base + 0x3a);
    {
        const uint8_t rec_item[74] = {
            0xad, 0xc0, 0x67,                       /* lda $67c0 (ITEM_ADD_ID) */
            0x29, 0x0f,                             /* and #$0f */
            0xaa,                                   /* tax */
            0xbd, LO(item_tab), HI(item_tab),       /* lda item_slot_table,x */
            0xc9, 0xff,                             /* cmp #$ff */
            0xf0, 0x2c,                             /* beq @rts (+0x39) */
            0x85, 0x3c,                             /* sta $3c */
            0x0a,                                   /* asl a */
            0x18,                                   /* clc */
            0x65, 0x3c,                             /* adc $3c */
            0xaa,                                   /* tax (slot * 3) */
            /* rec_at_x (+0x14): X = offset from ITEM_TIMES ($6760), write-once */
            0xbd, 0x60, 0x67,                       /* lda $6760,x */
            0x1d, 0x61, 0x67,                       /* ora $6761,x */
            0x1d, 0x62, 0x67,                       /* ora $6762,x */
            0xd0, 0x1a,                             /* bne @rts (+0x39) */
            /* @retry (+0x1f): re-read if NMI incremented $662c mid-copy */
            0xad, 0x2c, 0x66,                       /* lda $662c */
            0x9d, 0x60, 0x67,                       /* sta $6760,x */
            0xad, 0x2d, 0x66,                       /* lda $662d */
            0x9d, 0x61, 0x67,                       /* sta $6761,x */
            0xad, 0x2e, 0x66,                       /* lda $662e */
            0x9d, 0x62, 0x67,                       /* sta $6762,x */
            0xad, 0x2c, 0x66,                       /* lda $662c */
            0xdd, 0x60, 0x67,                       /* cmp $6760,x */
            0xd0, 0xe6,                             /* bne @retry (+0x1f) */
            0x60,                                   /* @rts (+0x39) */
            /* item_slot_table (+0x3a): item id $0..$f -> ITEM_TIMES slot */
            0xff, 0xff, 0xff, 0xff, 0xff, 0x06, 0x09, 0x04,
            0xff, 0xff, 0x02, 0x05, 0x03, 0x07, 0x08, 0xff
        };
        if (!far_place(rom, rec_item, (int)sizeof(rec_item), call))
            dwr_no_room();
        ppatch(&rom->content[SORT_INV_RECORD_HOOK], 3, call);
    }

    /* 2. Erdrick's Sword ($e2a6: lda $be / ora #$e0 / sta $be) -> slot 0 */
    {
        const uint8_t grant_sword[] = {
            0xa5, 0xbe, 0x09, 0xe0, 0x85, 0xbe,     /* lda $be / ora #$e0 / sta $be */
            0x8a, 0x48,                             /* txa / pha */
            0xa2, 0x00,                             /* ldx #$00 (slot 0) */
            0x20, LO(rec_at_x), HI(rec_at_x),       /* jsr rec_at_x */
            0x68, 0xaa, 0x60                        /* pla / tax / rts */
        };
        if (!far_place(rom, grant_sword, (int)sizeof(grant_sword), call))
            dwr_no_room();
        vpatch(rom, 0xe2a6, 6, call[0], call[1], call[2], 0xea, 0xea, 0xea);
    }

    /* 3. Erdrick's Armor ($e2f6: lda $be / ora #$1c / sta $be) -> slot 1 */
    {
        const uint8_t grant_armor[] = {
            0xa5, 0xbe, 0x09, 0x1c, 0x85, 0xbe,     /* lda $be / ora #$1c / sta $be */
            0x8a, 0x48,                             /* txa / pha */
            0xa2, 0x03,                             /* ldx #$03 (slot 1 * 3) */
            0x20, LO(rec_at_x), HI(rec_at_x),       /* jsr rec_at_x */
            0x68, 0xaa, 0x60                        /* pla / tax / rts */
        };
        if (!far_place(rom, grant_armor, (int)sizeof(grant_armor), call))
            dwr_no_room();
        vpatch(rom, 0xe2f6, 6, call[0], call[1], call[2], 0xea, 0xea, 0xea);
    }

    /* 4. Throne room exit ($2f1f in bank 0, 12 bytes): clear IN_BATTLE on map load, set $df bit 3, stamp KEY_TIME */
    {
        const uint8_t throne_exit[] = {
            0xa9, 0x00, 0x8d, 0x4e, 0x6c,           /* lda #$00 / sta $6c4e (clear IN_BATTLE) */
            0x8a, 0x48,                             /* txa / pha */
            0xa5, 0x45, 0xc9, 0x05, 0xf0, 0x15,     /* lda $45 / cmp #$05 / beq @done */
            0xa5, 0xdf, 0x29, 0x08, 0xd0, 0x0f,     /* lda $df / and #$08 / bne @done */
            0xa5, 0xdf, 0x09, 0x08, 0x85, 0xdf,     /* lda $df / ora #$08 / sta $df */
            0xa5, 0xbf, 0xf0, 0x05,                 /* lda $bf / beq @done */
            0xa2, 0x5d,                             /* ldx #KEY_TIME - ITEM_TIMES ($5d) */
            0x20, LO(rec_at_x), HI(rec_at_x),       /* jsr rec_at_x */
            0x68, 0xaa, 0x60                        /* @done: pla / tax / rts */
        };
        if (!far_place(rom, throne_exit, (int)sizeof(throne_exit), call))
            dwr_no_room();
        vpatch(rom, 0x2f1f, 12,
            call[0], call[1], call[2],
            0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea, 0xea);
    }

    /* 5. Key from chest/search ($e22a, 6 bytes): preserve dynamic max_keys cap at $e22d */
    max_k = rom->content[0xe22d];
    {
        const uint8_t key_chest[] = {
            0xa5, 0xbf, 0xc9, max_k, 0xf0, 0x13,    /* lda $bf / cmp #max_k / beq @full (Z=1) */
            0xe6, 0xbf,                             /* inc $bf */
            0x8a, 0x48,                             /* txa / pha */
            0xa5, 0xdf, 0x29, 0x08, 0xf0, 0x05,     /* lda $df / and #$08 / beq @done */
            0xa2, 0x5d,                             /* ldx #$5d (KEY_TIME) */
            0x20, LO(rec_at_x), HI(rec_at_x),       /* jsr rec_at_x */
            0x68, 0xaa,                             /* @done: pla / tax */
            0xa9, 0x01,                             /* lda #$01 (Z=0 -> bne $e23a) */
            0x60                                    /* @full: rts */
        };
        if (!far_place(rom, key_chest, (int)sizeof(key_chest), call))
            dwr_no_room();
        /* On Z=0 (key added), branch to $e23a (past inc $bf at $e238); on Z=1, fall into $e230. */
        vpatch(rom, 0xe22a, 6, call[0], call[1], call[2], 0xd0, 0x0b, 0xea);
    }

    /* 6. Key from shop ($d834: sta $bd / inc $bf) */
    {
        const uint8_t key_shop[] = {
            0x85, 0xbd, 0xe6, 0xbf,                 /* sta $bd / inc $bf */
            0x8a, 0x48,                             /* txa / pha */
            0xa5, 0xdf, 0x29, 0x08, 0xf0, 0x05,     /* lda $df / and #$08 / beq @done */
            0xa2, 0x5d,                             /* ldx #$5d (KEY_TIME) */
            0x20, LO(rec_at_x), HI(rec_at_x),       /* jsr rec_at_x */
            0x68, 0xaa, 0x60                        /* @done: pla / tax / rts */
        };
        if (!far_place(rom, key_shop, (int)sizeof(key_shop), call))
            dwr_no_room();
        vpatch(rom, 0xd834, 4, call[0], call[1], call[2], 0xea);
    }

    /* 7. Snapshot frame counter once per level-up ($3fe8 in bank 0 save_spells, before jmp $f050) */
    {
        const uint8_t snap_spell[] = {
            0xad, 0x2c, 0x66, 0x8d, 0xb8, 0x67,     /* @retry: lda $662c / sta $67b8 */
            0xad, 0x2d, 0x66, 0x8d, 0xb9, 0x67,     /* lda $662d / sta $67b9 */
            0xad, 0x2e, 0x66, 0x8d, 0xba, 0x67,     /* lda $662e / sta $67ba */
            0xad, 0x2c, 0x66, 0xcd, 0xb8, 0x67,     /* lda $662c / cmp $67b8 */
            0xd0, 0xe6,                             /* bne @retry (NMI rolled $662c mid-copy) */
            0x60                                    /* rts */
        };
        if (!far_place(rom, snap_spell, (int)sizeof(snap_spell), call))
            dwr_no_room();
        vpatch(rom, 0x3fe8, 6, call[0], call[1], call[2], 0x4c, 0x50, 0xf0);
    }

    /* 8. Record spell timestamp on each new spell ($eaf3: jsr $dbf0 -> jsr stub -> far call + jmp $dbf0) */
    {
        const uint8_t rec_spell[] = {
            0x48,                                   /* pha (preserve A = spell + 16) */
            0x38, 0xe9, 0x10,                       /* sec / sbc #$10 */
            0x85, 0x3c, 0x0a, 0x18, 0x65, 0x3c, 0xaa, /* X = spell * 3 */
            0xbd, 0x90, 0x67,                       /* lda $6790,x (SPELL_TIMES) */
            0x1d, 0x91, 0x67,                       /* ora $6791,x */
            0x1d, 0x92, 0x67,                       /* ora $6792,x */
            0xd0, 0x12,                             /* bne @done */
            0xad, 0xb8, 0x67, 0x9d, 0x90, 0x67,     /* copy SPELL_STAMP -> SPELL_TIMES,x */
            0xad, 0xb9, 0x67, 0x9d, 0x91, 0x67,
            0xad, 0xba, 0x67, 0x9d, 0x92, 0x67,
            0x68, 0x60                              /* @done: pla / rts */
        };
        spell_stub = far_stub(rom, rec_spell, (int)sizeof(rec_spell), 0xdbf0);
        vpatch(rom, 0xeaf3, 3, 0x20, LO(spell_stub), HI(spell_stub));
    }

    /* 9. Clear per-quest stat scroll timers ($6C00-$6C53) and write-once timestamps ($6760-$67C0)
     *    on "Begin a New Quest" ($F8E5: JSR $F68F) so a second quest in the same save does not
     *    inherit frozen area times or timestamps from an earlier ending. */
    {
        const uint8_t reset_stats[] = {
            0x20, 0x8f, 0xf6,           /* jsr $f68f (vanilla new-quest init) */
            0xa9, 0x00,                 /* lda #$00 */
            0xa2, 0x53,                 /* ldx #$53 ($6C00..$6C53: 84 bytes) */
            0x9d, 0x00, 0x6c,           /* sta $6c00,x */
            0xca,                       /* dex */
            0x10, 0xfa,                 /* bpl -6 */
            0xa2, 0x60,                 /* ldx #$60 ($6760..$67C0: 97 bytes) */
            0x9d, 0x60, 0x67,           /* sta $6760,x */
            0xca,                       /* dex */
            0x10, 0xfa,                 /* bpl -6 */
            0xa2, 0x9a,                 /* ldx #$9a: the play timer and stat counters ($662C-$675F, 308 bytes) */
            0x9d, 0x2b, 0x66,           /* sta $662b,x */
            0x9d, 0xc5, 0x66,           /* sta $66c5,x */
            0xca,                       /* dex */
            0xd0, 0xf7,                 /* bne -9 */
            0xae, 0x39, 0x60,           /* ldx $6039: give back $F68F's A=$78, X=slot (far calls pass A and X out) */
            0xa9, 0x78,                 /* lda #$78 */
            0x60                        /* rts */
        };
        if (!far_place(rom, reset_stats, (int)sizeof(reset_stats), call))
            dwr_no_room();
        vpatch(rom, 0xf8e5, 3, call[0], call[1], call[2]);
    }
}

/**
 * Makes the field controls answer at once.
 *
 * The game only starts a step when its 16-frame counter $4F is 0, and opens the command window or pauses when
 * it is 1, so a press while standing waits up to 15 frames and a short tap can be missed. NPCs move on that
 * counter too, so a step started out of time lets the hero walk through one.
 *
 * On the overworld, which has no NPCs, a new press clears the counter, so it answers at once. Anywhere else
 * a new press is kept until the counter comes round. Clearing only on a new press keeps held buttons in the
 * game's own rhythm, such as walking into a wall. The buttons are also not read during a step, so a press
 * made while walking is lost. Here the frame waits in a step read them, and the next read adds new presses.
 *
 * @param rom The rom struct
 */
static void responsive_controls(dw_rom *rom)
{
    const uint16_t stamp = 0x680b, state = 0x680c, buf = 0x680d, prev = 0x680e, pend = 0x680f;
    const uint16_t stamp_x = 0x6817, stamp_y = 0x6818;
    const uint8_t READING = 0xa5, DONE = 0x5a, PENDING = 0x3c; /* other values, as in fresh RAM, mean nothing is saved */
    uint16_t read_hook, frame_hook, step_end, battle_start;
    BOOL read_far = FALSE, frame_far = FALSE;
    uint8_t read_call[3] = {0, 0, 0}, frame_call[3] = {0, 0, 0};
    size_t i;

    if (!RESPONSIVE_CONTROLS(rom))
        return;
    printf("Making the controls responsive...\n");
    const uint8_t read_code[] = {
        0xad, LO(prev), HI(prev), 0x49, 0xff, 0x25, 0x47, 0x29, 0xf9, 0x85, 0x46, /* new presses, not B or Select */
        0xa5, 0x47, 0x8d, LO(prev), HI(prev),
        0xad, LO(state), HI(state), 0xc9, DONE, 0xd0, 0x09,   /* a finished step: add what it saved */
        0xad, LO(buf), HI(buf), 0x29, 0xf9, 0x05, 0x47, 0x85, 0x47,
        0xa9, 0x00, 0x8d, LO(state), HI(state),
        0xa5, 0x45, 0xc9, 0x01, 0xd0, 0x0a,                   /* the overworld? */
        0xa5, 0x46, 0xf0, 0x06, 0xa9, 0x00, 0x85, 0x4f, 0xf0, 0x1d,
        0xa5, 0x46, 0x0d, LO(pend), HI(pend), 0x8d, LO(pend), HI(pend), /* elsewhere keep it until its time */
        0x05, 0x47, 0x85, 0x47,
        0xa5, 0x4f, 0x29, 0x0f, 0xf0, 0x06,
        0xa5, 0x47, 0x29, 0x09, 0xf0, 0x05,                   /* A and Start wait in their own loops */
        0xa9, 0x00, 0x8d, LO(pend), HI(pend),
        0xa5, 0x47, 0x29, 0x09, 0xd0, 0x10,
        0xa5, 0x47, 0x29, 0xf0, 0xf0, 0x0a,                   /* only a direction starts a step */
        0xa9, 0x00, 0x8d, LO(buf), HI(buf),
        0xa9, READING, 0x8d, LO(state), HI(state),
        0xa5, 0x47, 0x29, 0x08, 0x60};
    int read_in_map;
    _Static_assert(sizeof read_code == 109, "read hook size");
    /* The spare end of the map in bank 0 first. When it is too small, an Archipelago build puts the read hook
     * in bank 7 behind a far call and keeps the fixed bank's room. Other builds use the fixed bank when it has
     * room, and bank 7 when it does not. */
    read_in_map = search_free_space(rom->content, 0x1d5d, 0x2653, sizeof read_code);
    if (read_in_map < 0
            && (dwr_ap_enabled() || dwr_try_free_space(rom->content, FIXED_FREE_START, sizeof read_code) < 0)
            && far_place(rom, read_code, sizeof read_code, read_call)) {
        printf("The read hook runs from bank 7.\n");
        read_far = TRUE;
        read_hook = 0;
    } else {
        read_hook = read_in_map >= 0 ? (uint16_t)read_in_map : find_free_space(rom->content, FIXED_FREE_START, sizeof read_code);
        patch(rom, read_hook, sizeof read_code, read_code);
    }
    /* The frame hook. When the fixed bank is full it goes in bank 7 behind a far call at each wait. It ends with
     * a jump to the real frame wait either way: in bank 7 the rts at the end of $FF74 returns through the far
     * call's handler, which maps the old bank again. */
    {
        int at = search_free_space(rom->content, 0x1d5d, 0x2653, 59);
        uint8_t frame_code[59];
        const uint8_t frame_head[55] = {
            0x08, /* callers count on the carry surviving a frame wait */
            0xad, LO(state), HI(state), 0xc9, READING, 0xd0, 0x2e,
            0x98, 0x48,
            0xa9, 0x01, 0x8d, 0x16, 0x40, 0xa9, 0x00, 0x8d, 0x16, 0x40,
            0xa0, 0x08,
            0xad, 0x16, 0x40, 0x29, 0x03, 0xc9, 0x01, 0x66, 0x46, 0x88, 0xd0, 0xf4,
            0xad, LO(prev), HI(prev), 0x49, 0xff, 0x25, 0x46,     /* newly pressed */
            0x0d, LO(buf), HI(buf), 0x8d, LO(buf), HI(buf),
            0xa5, 0x46, 0x8d, LO(prev), HI(prev),
            0x68, 0xa8,
            0x28};
        /* The real frame wait: NMI only runs its work from there. In the fixed bank or bank 0 the nop keeps $FF
         * from looking free; bank 7 is filled through far_next, so it does not need one. */
        const uint8_t frame_tail[4] = {0x4c, 0x74, 0xff, 0xea};

        if (at < 0)
            at = dwr_try_free_space(rom->content, FIXED_FREE_START, 59);
        frame_far = at < 0;
        memcpy(frame_code, frame_head, sizeof frame_head);
        memcpy(frame_code + sizeof frame_head, frame_tail, sizeof frame_tail);
        if (frame_far) {
            if (!far_place(rom, frame_code, sizeof frame_code - 1, frame_call))
                find_free_space(rom->content, FIXED_FREE_START, 59); /* no room anywhere: stops this build */
            frame_hook = 0;
        } else {
            frame_hook = (uint16_t)at;
            patch(rom, frame_hook, sizeof frame_code, frame_code);
        }
    }
    /* After a step, $B219 runs the tile's effects: a battle, a warp, stairs, damage. The presses saved during the step
     * are kept for the next step unless that step started a battle or moved the hero (a warp or stairs changes the
     * map or the position). A step on a damage tile such as swamp keeps them, even though it waits a few frames.
     * While $B219 runs the state is PENDING, which the read hook ignores, so a death on a swamp or barrier tile
     * (which never returns here) leaves nothing to replay after the King revives the hero. Only a step that
     * returns, did not move the hero and did not start a battle (which writes 0) turns it into DONE.
     * This one returns from $B219, and a battle may leave another bank at $8000, so it lives in the fixed bank. */
    step_end = find_free_space(rom->content, FIXED_FREE_START, 63);
    vpatch(rom, step_end, 63,
        0xa9, PENDING, 0x8d, LO(state), HI(state), /* lda #PENDING : sta state    */
        0xa5, 0x45, 0x8d, LO(stamp), HI(stamp),   /* where the step ended         */
        0xa5, 0x3a, 0x8d, LO(stamp_x), HI(stamp_x),
        0xa5, 0x3b, 0x8d, LO(stamp_y), HI(stamp_y),
        0x20, 0x19, 0xb2,                         /* jsr $b219 : the tile effects */
        0xa5, 0x45, 0xcd, LO(stamp), HI(stamp), 0xd0, 0x1b,       /* moved: drop them */
        0xa5, 0x3a, 0xcd, LO(stamp_x), HI(stamp_x), 0xd0, 0x14,
        0xa5, 0x3b, 0xcd, LO(stamp_y), HI(stamp_y), 0xd0, 0x0d,
        0xad, LO(state), HI(state), 0xc9, PENDING, 0xd0, 0x06,  /* a battle wrote 0: drop */
        0xa9, DONE, 0x8d, LO(state), HI(state), 0x60,           /* keep: lda #DONE : sta state */
        0xa9, 0x00, 0x8d, LO(state), HI(state),   /* drop: lda #0 : sta state     */
        0x60);
    /* A battle starting drops them too: $E4DF stores the enemy number when every fight begins. */
    battle_start = find_free_space(rom->content, FIXED_FREE_START, 12);
    vpatch(rom, battle_start, 12,
        0x85, 0xe0, 0x85, 0x40,                   /* sta $e0 : sta $40 (the code this replaced) */
        0x48, 0xa9, 0x00, 0x8d, LO(state), HI(state), 0x68,  /* pha : lda #0 : sta state : pla */
        0x60);
    vpatch(rom, 0xe4df, 4, 0x20, LO(battle_start), HI(battle_start), 0xea);
    if (read_far)
        vpatch(rom, 0xcaa2, 4, read_call[0], read_call[1], read_call[2], 0xea);
    else
        vpatch(rom, 0xcaa2, 4, 0x20, LO(RC_CPU(read_hook)), HI(RC_CPU(read_hook)), 0xea);
    /* The frame waits in the four step routines, so nothing else pays for reading the buttons, as it would
     * while booting and in menus if $FF74 itself were hooked. */
    for (i = 0x3252; i < 0x36da; i++) {
        if (rom->content[i] == 0x20 && rom->content[i + 1] == 0x74 && rom->content[i + 2] == 0xff) {
            if (frame_far)
                vpatch(rom, i, 3, frame_call[0], frame_call[1], frame_call[2]);
            else
                vpatch(rom, i + 1, 2, LO(RC_CPU(frame_hook)), HI(RC_CPU(frame_hook)));
        }
    }
    vpatch(rom, 0xcaf0 + 1, 2, LO(RC_CPU(step_end)), HI(RC_CPU(step_end)));
    vpatch(rom, 0xcb04 + 1, 2, LO(RC_CPU(step_end)), HI(RC_CPU(step_end)));
    vpatch(rom, 0xcb18 + 1, 2, LO(RC_CPU(step_end)), HI(RC_CPU(step_end)));
    vpatch(rom, 0xcb2a + 1, 2, LO(RC_CPU(step_end)), HI(RC_CPU(step_end)));
    gameplay_patches |= 4;
}

/**
 * Fast Hills: the step code waits 3 extra frames on a hill (3 x JSR WaitForNMI at $CE0A). Branch over them to
 * $CE13 so a hill step costs the same as grass. Z is set here: the CMP #$02 above just matched.
 */
static void fast_hills(dw_rom *rom)
{
    if (!FAST_HILLS(rom))
        return;
    printf("Hills no longer slow you down...\n");
    vpatch(rom, 0xce0a, 2, 0xf0, 0x07);   /* BEQ $CE13 */
}

/**
 * Disable Cursor Blink. The menu cursor is the arrow ($42) for half of every 32 frames and a blank ($5f) for
 * the other half: ldx #$5f : lda $4f : and #$1f : cmp #$10 : bcs +2 : ldx #$42. Making the first load the arrow
 * means both paths give the arrow. That ldx is in bank 1 at $A96C.
 */
static void disable_cursor_blink(dw_rom *rom)
{
    if (!DISABLE_CURSOR_BLINK(rom))
        return;
    printf("Keeping the menu cursor from blinking...\n");
    vpatch(rom, 0x696d, 1, 0x42);
}

/**
 * Earth's rafts: a dock is a bridge tile out on the water. The step code at $CDB4 only looks for a warp on
 * blocks 7 to 9 (town, cave, castle), so a bridge (block $0A) would do nothing. Blocks up to $0A now go to a
 * small routine that, for a bridge, runs the warp only when the warp table has an overworld entry at the hero's
 * spot, and otherwise carries on as before, so ordinary bridges stay silent.
 *
 * @param rom The rom struct
 */
static void raft_piers(dw_rom *rom)
{
    uint16_t c;

    if (!RAFT_BIOME(rom))
        return;
    printf("Installing the raft piers...\n");
    c = find_free_space(rom->content, FIXED_FREE_START, 40);
    vpatch(rom, c, 40,
                                      /* A already holds $e0, the block under the hero ($cdb0: lda $3c : sta $e0) */
        0xc9, 0x0a,                   /* cmp #$0a                                          */
        0xd0, 0x21,                   /* bne go        ; town, cave or castle: warp        */
        0xa2, 0x00,                   /* ldx #0                                            */
        0xbd, 0xc9, 0xf3,             /* loop: lda $f3c9,x  ; warp from: x (rejects most)  */
        0xc5, 0x3a,                   /* cmp $3a                                           */
        0xd0, 0x0e,                   /* bne next                                          */
        0xbd, 0xc8, 0xf3,             /* lda $f3c8,x   ; map                               */
        0xc5, 0x45,                   /* cmp $45                                           */
        0xd0, 0x07,                   /* bne next                                          */
        0xbd, 0xca, 0xf3,             /* lda $f3ca,x   ; y                                 */
        0xc5, 0x3b,                   /* cmp $3b                                           */
        0xf0, 0x0a,                   /* beq go                                            */
        0xe8, 0xe8, 0xe8,             /* next: inx x3                                      */
        0xe0, 0x99,                   /* cpx #153      ; 51 warps                          */
        0xd0, 0xe4,                   /* bne loop                                          */
        0x4c, 0xbf, 0xcd,             /* jmp $cdbf     ; a plain bridge: carry on          */
        0x4c, 0x41, 0xd9              /* go: jmp $d941 ; the warp, as for a town or cave   */
    );
    vpatch(rom, 0xcdb9, 1, 0x0b);                  /* cmp #$0b: blocks up to $0A take the jump below */
    vpatch(rom, 0xcdbc, 3, 0x4c, LO(c), HI(c));    /* jmp to the routine instead of $d941 */
}

/**
 * Entering Charlock from the overworld puts the hero beside the Dragonlord, facing him.
 * The entrance warp now leads to the throne room. The fight does not start by itself: the hero
 * talks to the Dragonlord when ready. Runs late, and is left out if there is no room.
 *
 * @param rom The rom struct
 */
static void free_charlock(dw_rom *rom)
{
    const uint8_t x = 17, y = 24; /* just right of the Dragonlord at 16,24, where the walk in ends */
    /* Short Charlock is never on here: Free Charlock turns it off when the flags are read. */
    size_t i;
    int found = -1, w;

    if (!FREE_CHARLOCK(rom))
        return;
    for (i = 0; i < 51; i++) {
        if (rom->map.warps_from[i].map == OVERWORLD && rom->map.warps_to[i].map == CHARLOCK)
            found = (int)i;
    }
    if (found < 0) {
        printf("Charlock's entrance was not found, leaving Free Charlock out.\n");
        return;
    }
    w = dwr_try_free_space(rom->content, FIXED_FREE_START, 18);
    if (w < 0) {
        printf("No room for Free Charlock.\n");
        dwr_no_room();
    }
    gameplay_patches |= 1;
    printf("Freeing Charlock...\n");
    /* Walking off a map looks for the warp leading to it, and the entrance no longer leads here.
     * Replaces ldx #0 : lda $45 at the start of that search. */
    vpatch(rom, (uint16_t)w, 18,
        0xa2, 0x00, 0xa5, 0x45,                       /* the code this replaced */
        0xc9, CHARLOCK, 0xd0, 0x07,                   /* not Charlock: the normal search */
        0xa2, (uint8_t)(found * 3), 0xa9, 0x02,       /* leave by the entrance's warp */
        0x4c, 0xe2, 0xd9,
        0x4c, 0x2c, 0xb2);
    vpatch(rom, 0x3228, 4, 0x4c, LO(w), HI(w), 0xea);
    /* Arrive facing him. The game looks up the facing for each entrance by its warp number. */
    vpatch(rom, 0x9914 - 0x8000 + (uint16_t)found, 1, DIR_LEFT);
    rom->map.warps_to[found].map = CHARLOCK_THRONE_ROOM;
    rom->map.warps_to[found].x = x;
    rom->map.warps_to[found].y = y;
}


/**
 * Run Bank: each win banks one guaranteed escape (max 99), shown and spent
 * through a BANK row in the battle command window. Bank 1 addresses are
 * offset by 0x4000 from their CPU address ($8000 window).
 *
 * @param rom The rom struct
 */
/* Quick spell names, 5 letters each, for the window code $F8 table. */
static const char quick_vanilla_names[] = "HEAL HURT SLEEPRADNTSTOP OUTSDRETRNREPELHEALMHURTM";
static const char quick_modern_names[]  = "HEAL SIZZ SNOOZGLOW FIZZLEVAC ZOOM PROTEMIDHLKASIZ";
/* Swap Quick Spell layouts of window 4: SPELL is the top right slot and the quick spell is under it. */
static const uint8_t quick_swap[] = {0x21, 0x88,
    0x81, 0x29, 0x2c, 0x2a, 0x2b, 0x37, 0x83, 0x36, 0x33, 0x28, 0x2f, 0x2f, /* FIGHT SPELL */
    0x81, 0x35, 0x38, 0x31, 0x85, 0xf8,                                     /* RUN last */
    0x81, 0x2c, 0x37, 0x28, 0x30, 0x80};                                    /* ITEM */
static const uint8_t both_swap[] = {0x21, 0x88,
    0x81, 0x29, 0x2c, 0x2a, 0x2b, 0x37, 0x83, 0x36, 0x33, 0x28, 0x2f, 0x2f, /* FIGHT SPELL */
    0x81, 0x35, 0x38, 0x31, 0x85, 0xf8,                                     /* RUN last */
    0x81, 0x25, 0x24, 0x31, 0x2e, 0xf0, 0x81, 0x2c, 0x37, 0x28, 0x30, 0x80}; /* BANK nnn ITEM */
/* Content offset of the 2 quick spell slots in the selection table, or 0. Swap Quick Spell flips them after the checksum. */
static size_t quick_slots_at = 0;

/* The 55 byte $F8 table: "-----" then the 10 spell names, in window tiles. */
static void quick_names_table(const char *names, uint8_t out[55])
{
    int i;
    for (i = 0; i < 55; i++) {
        char ch = i < 5 ? "-----"[i] : names[i - 5];
        out[i] = (ch == ' ') ? 0x5f : (ch == '-') ? 0x49 : (uint8_t)(0x24 + ch - 'A');
    }
}

static void run_bank(dw_rom *rom)
{
    const uint16_t ram = 0x6806;
    const uint16_t last = 0x6807;
    const uint16_t points = 0x6808;
    /* Tier of each enemy by id, based on default XP. 0 earns nothing. */
    static const uint8_t enemy_tier[40] = {
        1, 1, 1, 1, 1, 1, 2, 2, 2, 2,   /* Slime to Droll */
        3, 3, 3, 3, 3, 3, 5, 3, 3, 3,   /* Drakeema to Druinlord, Metal Slime is 5 */
        4, 4, 4, 4, 7, 3, 5, 5, 5, 5,   /* Drollmagi to Werewolf, Golem 7, Goldman 3 */
        6, 6, 6, 6, 6, 7, 7, 7, 0, 0    /* Green Dragon to Dragonlord */
    };
    /* Points per kill for tiers 1-7, 96 / kills per run */
    static const uint8_t tier_points[4][8] = {
        {0,  6,  8, 12, 16, 24, 32, 48},  /* normal: 16 12 8 6 4 3 2 */
        {0,  8, 12, 16, 24, 32, 48, 96},  /* easy: 12 8 6 4 3 2 1 */
        {0,  4,  6,  8, 12, 16, 24, 32},  /* strict: 24 16 12 8 6 4 3 */
        {0,  3,  4,  6,  8, 12, 16, 24},  /* very strict: 32 24 16 12 8 6 4 */
    };
    const int level = RUN_BANK_LEVEL(rom);
    const uint8_t cap = RUN_BANK_CAP(rom) ? MIN(RUN_BANK_CAP(rom), 99) : 9;
    uint16_t t;
    size_t i;
    uint16_t c;

    run_bank_up_code = 0;
    quick_slots_at = 0;
    if (!RUN_BANK(rom) && !QUICK_SPELL(rom))
        return;
    printf("Opening the run bank...\n");

    /* Window 4: one block taller than vanilla and starting one block higher, rows on lines 2, 4 and 6. */
    vpatch(rom, 0x7096, 1, 0x04);                 /* height in blocks */
    vpatch(rom, 0x7098, 1, 0x06);                 /* one block higher: closing a window restores map tiles, so it must not cover the battle scene */
    {
        /* cursor home Y=2, X=1, then the rows */
        static const uint8_t bank_only[] = {0x21, 0x88,
            0x81, 0x29, 0x2c, 0x2a, 0x2b, 0x37, 0x83, 0x36, 0x33, 0x28, 0x2f, 0x2f, /* FIGHT SPELL */
            0x81, 0x35, 0x38, 0x31, 0x85, 0x2c, 0x37, 0x28, 0x30, 0x80,             /* RUN ITEM */
            0x81, 0x25, 0x24, 0x31, 0x2e, 0xf0, 0x80};                              /* BANK nnn */
        static const uint8_t quick_only[] = {0x21, 0x88,
            0x81, 0x29, 0x2c, 0x2a, 0x2b, 0x37, 0x83, 0xf8,                         /* FIGHT last */
            0x81, 0x35, 0x38, 0x31, 0x85, 0x36, 0x33, 0x28, 0x2f, 0x2f,             /* RUN SPELL */
            0x81, 0x2c, 0x37, 0x28, 0x30, 0x80};                                    /* ITEM */
        static const uint8_t both[] = {0x21, 0x88,
            0x81, 0x29, 0x2c, 0x2a, 0x2b, 0x37, 0x83, 0xf8,                         /* FIGHT last */
            0x81, 0x35, 0x38, 0x31, 0x85, 0x36, 0x33, 0x28, 0x2f, 0x2f,             /* RUN SPELL */
            0x81, 0x25, 0x24, 0x31, 0x2e, 0xf0, 0x81, 0x2c, 0x37, 0x28, 0x30, 0x80}; /* BANK nnn ITEM */
        /* Swap Quick Spell is personal: quick_spell_personal writes its layout after the checksum. */
        _Static_assert(sizeof quick_swap == sizeof quick_only && sizeof both_swap == sizeof both, "same size layouts");
        if (!QUICK_SPELL(rom))
            patch(rom, 0x709a, sizeof(bank_only), bank_only);
        else if (!RUN_BANK(rom))
            patch(rom, 0x709a, sizeof(quick_only), quick_only);
        else
            patch(rom, 0x709a, sizeof(both), both);
    }

    /* Window code $F0 is only in the window when Run Bank is on. */
    if (RUN_BANK(rom)) {
        /* Window code $F0: print the bank left aligned in a 3 tile field. */
        c = find_free_space_in(rom->content, 0x7f0a, BANK_1_FREE_END, 43);
        vpatch(rom, c, 43,
            0xa9, 0x03, 0x8d, 0xe2, 0x64, 0xad, LO(ram), HI(ram), 0x85, 0x1a,
            0xa9, 0x00, 0x85, 0x1b, 0x85, 0x1c,
            0x20, 0x53, 0xa7, 0x20, 0x64, 0xa7,
            0xad, 0xcb, 0x64, 0xc9, 0x5f, 0xd0, 0x0b,
            0xad, 0xca, 0x64, 0x8d, 0xcb, 0x64, 0xa9, 0x5f, 0x8d, 0xca, 0x64,
            0x4c, 0x2b, 0xa6);
        vpatch(rom, 0x66df, 2, LO(c + 0x4000), HI(c + 0x4000));
        /* After a one digit bank, one dot at 32 points and two at 64: progress to the next run. */
        {
            const uint16_t dots = find_free_space(rom->content, FIXED_FREE_START, 30);
            vpatch(rom, dots, 30,
                0x48,
                0xad, 0xca, 0x64, 0xc9, 0x5f, 0xd0, 0x12,
                0xad, LO(points), HI(points), 0xc9, 0x20, 0x90, 0x0b,
                0xc9, 0x40, 0xa9, 0x47, 0x90, 0x02, 0xa9, 0x45,
                0x8d, 0xca, 0x64,
                0x68, 0x4c, 0x2b, 0xa6);
            vpatch(rom, c + 40, 3, 0x4c, LO(dots), HI(dots));
        }
    }

    /* Window code $F8 is only in the window when Quick Spell is on. */
    if (QUICK_SPELL(rom)) {
        /* Window code $F8: print the last spell's short name, 5 letters from entry `last` of a table whose entry 0
         * is "-----", so the slot reads as a command before the first cast. The code and the 55 byte table go in bank 7
         * behind a far call, where the code ends with rts (28 bytes), and a 6 byte stub in the fixed bank makes that
         * call and then jumps to the window's exit at $A62B. This leaves 79 fixed bank bytes for the music wait loop.
         * Only when bank 7 is full do they go in the fixed bank (30 bytes of code, ending with jmp $A62B).
         * `last` is 0-10, so both asl leave the carry clear for the adc. */
        uint8_t body[85];
        const uint16_t far_at = far_space(rom, 83);
        const int at = far_at ? -1 : dwr_try_free_space(rom->content, FIXED_FREE_START, 85);
        const BOOL in_far = at < 0;
        const int code_len = in_far ? 28 : 30, len = code_len + 55;
        const uint16_t base = in_far ? far_at : (uint16_t)at;
        const uint8_t spell[30] = {
            0xa9, 0x05, 0x8d, 0xe2, 0x64,             /* lda #5 : sta $64e2 */
            0xad, LO(last), HI(last), 0x85, 0x1a,     /* lda last : sta $1a */
            0x0a, 0x0a, 0x65, 0x1a, 0xaa,             /* x = last * 5 */
            0xa0, 0x05,                               /* ldy #5 */
            0xbd, LO(base + code_len), HI(base + code_len), /* loop: lda table,x */
            0x99, 0xc9, 0x64, 0xe8, 0x88, 0xd0, 0xf6, /* sta $64c9,y : inx : dey : bne loop */
            in_far ? 0x60 : 0x4c, 0x2b, 0xa6};       /* rts, or jmp $a62b */

        _Static_assert(sizeof quick_modern_names == 51 && sizeof quick_vanilla_names == 51, "10 spell names of 5 letters");
        memcpy(body, spell, (size_t)code_len);
        /* Modern Spell Names is personal: quick_spell_personal swaps in its names after the checksum. */
        quick_names_table(quick_vanilla_names, &body[code_len]);
        if (in_far) {
            if (!far_at) {
                printf("Not enough space left for these %d bytes!\n", len);
                dwr_no_room();
            }
            c = far_stub(rom, body, len, 0xa62b); /* at far_at: far_space already gave it */
        } else {
            c = base;
            patch(rom, c, (uint16_t)len, body);
        }
        vpatch(rom, 0x66e1, 2, LO(c), HI(c));
    }

    /* Up in window 4 moves one row and wraps; other windows run the old code. Menu Wrapping comes after the
     * checksum and puts its jump at offset 7 (run_bank_up_code). */
    c = find_free_space_in(rom->content, 0x7f0a, BANK_1_FREE_END, 45);
    run_bank_up_code = c;
    vpatch(rom, c, 45,
        0xad, 0xdc, 0x64, 0xc9, 0x04, 0xf0, 0x08,
        0xa5, 0xd9, 0xd0, 0x01, 0x60, 0x4c, 0xe4, 0xa9,
        0x20, 0x30, 0xab, 0xa5, 0xd9, 0xf0, 0x0b,
        0xc6, 0xd9, 0xad, 0xf3, 0x64, 0x38, 0xe9, 0x02,
        0x4c, LO(c + 0x4000 + 39), HI(c + 0x4000 + 39),
        0xa9, 0x02, 0x85, 0xd9, 0xa9, 0x06,
        0x8d, 0xf3, 0x64, 0x4c, 0x35, 0xab);
    vpatch(rom, 0x69e0, 4, 0x4c, LO(c + 0x4000), HI(c + 0x4000), 0xea);

    /* Down */
    c = find_free_space_in(rom->content, 0x7f0a, BANK_1_FREE_END, 41);
    vpatch(rom, c, 41,
        0xad, 0xdc, 0x64, 0xc9, 0x04, 0xf0, 0x03, 0x4c, 0x0e, 0xaa,
        0x20, 0x30, 0xab, 0xa5, 0xd9, 0xc9, 0x02, 0xf0, 0x0a,
        0xe6, 0xd9, 0xad, 0xf3, 0x64, 0x18, 0x69, 0x02, 0xd0, 0x06,
        0xa9, 0x00, 0x85, 0xd9, 0xa9, 0x02,
        0x8d, 0xf3, 0x64, 0x4c, 0x35, 0xab);
    vpatch(rom, 0x6a0b, 3, 0x4c, LO(c + 0x4000), HI(c + 0x4000));

    /* Selection: map column * 3 + row to a command number.
     * FIGHT 0, RUN 1, BANK 4, last spell 5, SPELL 2, ITEM 3 */
    c = find_free_space_in(rom->content, 0x7f0a, BANK_1_FREE_END, 31);
    vpatch(rom, c, 31,
        0xad, 0xdc, 0x64, 0xc9, 0x04, 0xd0, 0x11,
        0xa5, 0x20, 0x0a, 0x65, 0x20, 0x18, 0x65, 0x21, 0xaa,
        0xbd, LO(c + 0x4000 + 25), HI(c + 0x4000 + 25),
        0x85, 0xd7, 0x68, 0x68, 0x60, 0x60,
        /* Slots: left column top to bottom, then right. Empty slots use a command that goes back to the prompt. */
        0x00, 0x01, RUN_BANK(rom) ? 0x04 : 0x03,
        QUICK_SPELL(rom) ? 0x05 : 0x02,
        QUICK_SPELL(rom) ? 0x02 : 0x03,
        QUICK_SPELL(rom) ? (RUN_BANK(rom) ? 0x03 : 0x04) : 0x05);
    if (QUICK_SPELL(rom))
        quick_slots_at = (size_t)c + 25 + 3;
    vpatch(rom, 0x6b64, 3, 0x20, LO(c + 0x4000), HI(c + 0x4000));

    /* Battle: 4 spends a run, 5 recasts. An empty bank, a Dragonlord or no
     * last spell goes back to the prompt with no turn lost. */
    c = find_free_space(rom->content, FIXED_FREE_START, 63);
    vpatch(rom, c, 63,
        0xc9, 0x04, 0xf0, RUN_BANK(rom) ? 0x19 : 0x38, /*  0 bank -> 29, or retry */
        0xc9, 0x05, 0xf0, QUICK_SPELL(rom) ? 0x03 : 0x34, /*  4 last -> 11, or retry */
        0x4c, 0xb6, 0xe6,                /*  8 old dispatch */
        0xad, LO(last), HI(last), 0xf0, 0x2c, /* 11 empty -> 60 */
        0x38, 0xe9, 0x01, 0x48,          /* 16 id = last - 1, keep it */
        0xa9, 0x04, 0x20, 0xa2, 0xa7,    /* 20 close the window */
        0x68, 0x4c, 0x04, 0xe7,          /* 25 pull id, MP check and cast */
        0xad, LO(ram), HI(ram), 0xf0, 0x1a, /* 29 empty -> 60 */
        0xa5, 0xe0, 0xc9, 0x26, 0xb0, 0x14,
        0xce, LO(ram), HI(ram),
        0xa9, 0x04, 0x20, 0xa2, 0xa7,
        0xa9, 0x83, 0x00, 0x04, 0x17,
        0x20, 0xcb, 0xc7, 0xf5,
        0x4c, 0xa4, 0xe8,
        0x4c, 0xef, 0xe5);               /* 60 retry */
    vpatch(rom, 0xe5fb, 3, 0x4c, LO(c), HI(c));

    /* Remember the spell cast, for the last-spell command (replaces STA $D7 / LDA $DF). */
    if (QUICK_SPELL(rom)) {
        c = find_free_space(rom->content, FIXED_FREE_START, 11);
        vpatch(rom, c, 11,
            0x85, 0xd7, 0x18, 0x69, 0x01, 0x8d, LO(last), HI(last),
            0xa5, 0xdf, 0x60);
        vpatch(rom, 0xe711, 4, 0x20, LO(c), HI(c), 0xea);
    }

    if (!RUN_BANK(rom))
        return;

    /* Each kill adds points by enemy tier: 96 points make one run. Points stop at the cap. */
    t = find_free_space(rom->content, FIXED_FREE_START, 40);
    for (i = 0; i < 40; i++)
        rom->content[t + i] = tier_points[level][enemy_tier[i]];
    c = find_free_space(rom->content, FIXED_FREE_START, 32);
    vpatch(rom, c, 32, 0x20, LO(COUNT_WIN), HI(COUNT_WIN),
        0xa6, 0xe0,                               /* ldx enemy id */
        0xad, LO(ram), HI(ram), 0xc9, cap, 0xb0, 0x13,
        0xbd, LO(t), HI(t), 0x18, 0x6d, LO(points), HI(points),
        0xc9, 0x60, 0x90, 0x05, 0xe9, 0x60,
        0xee, LO(ram), HI(ram),
        0x8d, LO(points), HI(points),
        0x60);
    run_bank_win_code = c;
}

/**
 * Brings back this save slot's warp list on a continue, so a reset no longer loses it.
 * Runs after new_flags_ram_init, because both hook $CA1A.
 */
static void warp_list_load(dw_rom *rom)
{
    const uint16_t ram_i = 0x6800;
    const uint16_t ram_v = 0x6802;
    uint16_t chain, c;

    if (!RETURN_TO_ZOOM(rom) && !WARP_WHISTLE(rom))
        return;
    chain = rom->content[0xca1b] | (rom->content[0xca1c] << 8);
    c = find_free_space(rom->content, FIXED_FREE_START, 38);
    vpatch(rom, c, 38,
        0x20, LO(chain), HI(chain),
        0xae, LO(SAVE_SLOT), HI(SAVE_SLOT),
        0xa5, 0xba, 0x05, 0xbb, 0xf0, 0x0f,       /* 0 XP: a new game */
        0xbd, LO(SLOT_VISITED), HI(SLOT_VISITED), 0xf0, 0x09, /* never stored: keep Tantegel */
        0x8d, LO(ram_v), HI(ram_v),
        0xbd, LO(SLOT_RETURN), HI(SLOT_RETURN),
        0x8d, LO(ram_i), HI(ram_i),
        0x60,
        0xa9, 0x01, 0x9d, LO(SLOT_VISITED), HI(SLOT_VISITED),
        0xa9, 0x00, 0x9d, LO(SLOT_RETURN), HI(SLOT_RETURN),
        0x60);
    vpatch(rom, 0xca1a, 3, 0x20, LO(c), HI(c));
}

/**
 * Danger meter: instead of a fresh roll each step, every step adds points by
 * terrain, and a fight check happens when the meter reaches a hidden random target.
 * Runs after new_flags_ram_init, because both hook $CA1A. It changes gameplay, so it runs before the checksum.
 */
static void danger_meter(dw_rom *rom)
{
    static const uint8_t low[4] = {0, 48, 32, 16};
    static const uint8_t high[4] = {0, 128, 96, 64};
    const uint16_t meter = 0x6809;
    const uint16_t target = 0x680a;
    const int rate = ENCOUNTER_RATE(rom);
    uint16_t c, init, start_target;
    uint8_t span;

    if (!rate)
        return;
    printf("Installing the danger meter...\n");
    span = high[rate] - low[rate] + 1;

    /* All tiles reach $CDFD with a mask in A: $07 hills and desert, $0F most tiles, $1F grass. */
    c = find_free_space(rom->content, FIXED_FREE_START, 67);
    vpatch(rom, c, 67,
        /* Towns, castles and shrines never have fights, so their steps don't count. */
        0xa6, 0x45, 0xe0, 0x0f, 0xb0, 0x09,       /* map 15 and up: dungeons */
        0xe0, 0x04, 0x90, 0x05,                   /* maps 1-3: overworld, Charlock, Hauksness */
        0xe0, 0x06, 0xf0, 0x01,                   /* map 6: Charlock throne room */
        0x60,
        0xa2, 0x04, 0xc9, 0x1f, 0xf0, 0x08,       /* ldx #4, grass */
        0xa2, 0x05, 0xc9, 0x0f, 0xf0, 0x02,       /* ldx #5, most tiles */
        0xa2, 0x08,                               /* ldx #8, hills and desert */
        0x8a, 0x18, 0x6d, LO(meter), HI(meter), 0x8d, LO(meter), HI(meter),
        0xcd, LO(target), HI(target), 0x90, 0x18, /* below target: done */
        /* Reached: empty the meter and pick the next target. Repel can still
         * stop the fight in the code at $CE7C, and the meter still starts over. */
        0xa9, 0x00, 0x8d, LO(meter), HI(meter),
        0xa5, 0x95,
        0xc9, span, 0x90, 0x04, 0xe9, span, 0xb0, 0xf8,
        0x18, 0x69, low[rate], 0x8d, LO(target), HI(target),
        0x4c, 0x7c, 0xce,
        0x60);
    vpatch(rom, 0xcdfd, 3, 0x4c, LO(c), HI(c));

    /* Grass no longer alternates, and zone 0 no longer cancels half its fights. */
    vpatch(rom, 0xce63, 4, 0xa9, 0x1f, 0xd0, 0x96);

    /* New and continued games start halfway to a fight. */
    start_target = (low[rate] + high[rate]) / 2;
    {
        const uint8_t init_code[10] = {
            0xa9, 0x00, 0x8d, LO(meter), HI(meter),
            0xa9, (uint8_t)start_target, 0x8d, LO(target), HI(target)};

        /* An Archipelago build runs this from bank 3, to keep the fixed bank's room. */
        if (!dwr_ap_start_init(init_code, sizeof(init_code))) {
            uint16_t chain = rom->content[0xca1b] | (rom->content[0xca1c] << 8);
            const uint16_t pad = HI(chain) == 0xff ? 1 : 0; /* avoid ending in $FF next to free space */
            const int at = dwr_try_free_space(rom->content, FIXED_FREE_START, (uint16_t)(13 + pad));

            if (at >= 0) {
                init = (uint16_t)at;
                patch(rom, init, 10, init_code);
                if (pad)
                    vpatch(rom, init + 10, 4, 0x4c, LO(chain), HI(chain), 0xea);
                else
                    vpatch(rom, init + 10, 3, 0x4c, LO(chain), HI(chain));
                vpatch(rom, 0xca1a, 3, 0x20, LO(init), HI(init));
            } else {
                /* The fixed bank is full: the 10 bytes and an rts go in bank 7 behind a far call, and a 6 byte stub
                 * in the fixed bank makes the call and then jumps to the old chain. */
                uint8_t body[11];

                memcpy(body, init_code, 10);
                body[10] = 0x60; /* rts, back through the far call's handler */
                init = far_stub(rom, body, sizeof body, chain);
                vpatch(rom, 0xca1a, 3, 0x20, LO(init), HI(init));
            }
        }
    }
}

/* The run bank's game-start code: $CA1A runs for new and continued games, so only clear on 0 XP,
 * a new game. It falls through at its end. */
#define RUN_BANK_INIT_SIZE 17
static void run_bank_init_code(uint8_t *code)
{
    const uint16_t ram = 0x6806;
    const uint16_t last = 0x6807;
    const uint16_t points = 0x6808;
    const uint8_t c[RUN_BANK_INIT_SIZE] = {0xa5, 0xba, 0x05, 0xbb, 0xd0, 0x0b,
        0xa9, 0x00, 0x8d, LO(ram), HI(ram), 0x8d, LO(last), HI(last),
        0x8d, LO(points), HI(points)};

    memcpy(code, c, sizeof(c));
}

/* Whether this build's Archipelago game-start routine runs the run bank's game-start code. */
static BOOL run_bank_init_in_ap = FALSE;

/* run_bank_win_hook runs after the Archipelago code is placed, so an Archipelago build hands its
 * game-start code over here, before that. */
static void run_bank_start_init(dw_rom *rom)
{
    uint8_t code[RUN_BANK_INIT_SIZE];

    run_bank_init_in_ap = FALSE;
    if (!RUN_BANK(rom) && !QUICK_SPELL(rom))
        return;
    run_bank_init_code(code);
    run_bank_init_in_ap = dwr_ap_start_init(code, sizeof(code));
}

/* Runs after new_flags_ram_init, which also hooks $CA1A, so this chains to its code. */
static void run_bank_win_hook(dw_rom *rom)
{
    uint16_t c = run_bank_win_code;
    uint16_t init_target, init;
    if (!RUN_BANK(rom) && !QUICK_SPELL(rom))
        return;

    if (!run_bank_init_in_ap) {
        uint8_t code[RUN_BANK_INIT_SIZE];

        run_bank_init_code(code);
        init_target = rom->content[0xca1b] | (rom->content[0xca1c] << 8);
        const uint16_t pad = HI(init_target) == 0xff ? 1 : 0; /* avoid ending in $FF next to free space */
        const int at = dwr_try_free_space(rom->content, FIXED_FREE_START, (uint16_t)(RUN_BANK_INIT_SIZE + 3 + pad));

        if (at >= 0) {
            init = (uint16_t)at;
            patch(rom, init, RUN_BANK_INIT_SIZE, code);
            if (pad)
                vpatch(rom, init + RUN_BANK_INIT_SIZE, 4, 0x4c, LO(init_target), HI(init_target), 0xea);
            else
                vpatch(rom, init + RUN_BANK_INIT_SIZE, 3, 0x4c, LO(init_target), HI(init_target));
        } else {
            /* The fixed bank is full: the code and an rts go in bank 7 behind a far call, and a 6 byte stub in the
             * fixed bank makes the call and then jumps to the old chain. */
            uint8_t body[RUN_BANK_INIT_SIZE + 1];

            memcpy(body, code, RUN_BANK_INIT_SIZE);
            body[RUN_BANK_INIT_SIZE] = 0x60;
            init = far_stub(rom, body, sizeof body, init_target);
        }
        vpatch(rom, 0xca1a, 3, 0x20, LO(init), HI(init));
    }

    if (RUN_BANK(rom))
        vpatch(rom, 0xe98c, 3, 0x20, LO(c), HI(c));
}

/**
 * Hooks to set initial RAM values for new flags
 *
 * @param rom The rom struct
 */
void new_flags_ram_init(dw_rom *rom)
{
    const uint16_t address = 0x6800; // First RAM byte used by new flags
    const uint16_t ram_i = address; // Return index
    const uint16_t ram_j = address + 1; // Whistle index
    const uint16_t ram_v = address + 2; // List of visited towns
    const uint16_t ram_s = address + 4; // Number of steps
    //             ram_s = address + 5; // Number of steps (2nd byte)
    /* The town indexes and visited list are only used by Return to Town and the Warp Whistle. */
    const uint8_t towns[13] = {
        0xa9, 0,	// LDA 0
        0x8d, ram_i & 0xff, (ram_i >> 8) & 0xff, // STA (set Return index to Tantegel)
        0x8d, ram_j & 0xff, (ram_j >> 8) & 0xff, // STA (set Whistle index to Tantegel)
        0xa9, 1,	// LDA 1
        0x8d, ram_v & 0xff, (ram_v >> 8) & 0xff, // STA (only Tantegel has been visited)
    };
    const uint8_t steps[15] = {
        0xa5, 0xba, 0x05, 0xbb, 0xd0, 0x06,      // This runs on a continue too: keep the steps unless XP is 0
        0x8d, ram_s & 0xff, (ram_s >> 8) & 0xff, // STA (set byte 1 of step counter to 0)
        0x8d, (ram_s+1) & 0xff, ((ram_s+1) >> 8) & 0xff, // STA (set byte 2 of step counter to 0)
        0x4c, 0x47, 0xcb    // JMP to the vanilla subroutine, which returns for us
    };
    const size_t n = (RETURN_TO_ZOOM(rom) || WARP_WHISTLE(rom)) ? sizeof(towns) : 0;
    const uint16_t newcode = find_free_space(rom->content, FIXED_FREE_START, n + sizeof(steps)); // Starting address for new code

    // Hook start of the game
    vpatch(rom, 0xca1a, 3, 0x20, newcode & 0xff, (newcode >> 8) & 0xff); // JSR new code
    if (n)
        patch(rom, newcode, n, towns);
    patch(rom, newcode + n, sizeof(steps), steps);
}

/**
 * Randomizes enemy Gold & XP drops in a "normalized" way, as per aaron2u2's preferences
 *
 * @param rom The rom struct
 */
static void normalized_enemy_drops(dw_rom *rom)
{
    int i;
    dw_enemy *enemies;
    int vals[RED_DRAGON+1][4] = { // min XP, max XP, min Gold, max Gold
        1,2,2,4,
        1,4,2,8,
        2,5,4,10,
        3,6,6,12,
        6,11,12,22,
        9,15,15,25,
        11,18,17,28,
        12,21,18,32,
        14,24,18,30,
        13,23,22,38,
        15,26,19,33,
        20,34,34,57,
        20,34,36,61,
        23,39,36,60,
        30,48,45,72,
        36,56,53,83,
        200,300,5,7,
        35,55,56,88,
        40,64,62,98,
        43,69,70,113,
        47,75,89,142,
        47,75,77,123,
        56,88,88,138,
        54,84,90,140,
        250,380,7,11,
        1,69,600,700,
        65,101,125,194,
        64,98,104,159,
        70,110,115,181,
        75,119,122,194,
        97,163,115,193,
        100,170,161,274,
        90,140,139,216,
        95,155,121,197,
        140,240,117,200,
        120,205,115,196,
        135,230,119,203,
        260,400,106,163
    };

    if (!NORMALIZED_XP_GOLD(rom)) {
        return;
    }

    enemies = rom->enemies;
    for (i=SLIME; i <= RED_DRAGON; i++) {
        const uint16_t xp = (uint16_t)mt_rand(vals[i][0], vals[i][1]);

        /* chaos_zones() leaves 1 weak enemy in each of the early zones and caps its XP so it can't be abused (rank
         * 1.0, the same mark chaos_enemy_drops() reads). The cap stays: this enemy gets the lower of the 2 values, so
         * a weak enemy in a late slot no longer pays that slot's 100 or more XP. */
        if (RANDOM_ENEMY_STATS(rom) && enemies[i].rank == 1.0f)
            enemies[i].xp = enemies[i].xp < xp ? enemies[i].xp : xp;
        else
            enemies[i].xp = xp;
        enemies[i].gold = mt_rand(vals[i][2], vals[i][3]);
    }
}


/**
 * Applies speedup to the Silver Harp and "I'm so happy!" music.
 *
 * @param rom The rom struct
 */
void speed_up_harp_and_princess(dw_rom *rom)
{
    uint32_t address = 0x4c3e;
    uint8_t tempo = 0xee;
    uint8_t space = 0x01;
    uint8_t length = 0x01;

    if(!SPEED_HACKS(rom))
        return;

    printf("Happiness is short-lived\n");

    // Silver Harp
    vpatch(rom, address +  0, 1, length);
    vpatch(rom, address +  3, 1, length);
    vpatch(rom, address +  7, 1, tempo);
    vpatch(rom, address +  9, 1, length);
    vpatch(rom, address + 11, 1, length);
    vpatch(rom, address + 13, 1, length);
    vpatch(rom, address + 15, 1, space);
    vpatch(rom, address + 18, 1, tempo);
    vpatch(rom, address + 24, 1, tempo);
    vpatch(rom, address + 30, 1, tempo);
    vpatch(rom, address + 36, 1, tempo);
    vpatch(rom, address + 42, 1, tempo);
    vpatch(rom, address + 48, 1, tempo);
    vpatch(rom, address + 54, 1, tempo);
    vpatch(rom, address + 60, 1, tempo);
    vpatch(rom, address + 66, 1, tempo);
    vpatch(rom, address + 89, 1, length);

    // I'm so happy!
    address = 0x4653; // Square 1
    tempo /= 4;
    vpatch(rom, address +  1, 1, tempo);
    vpatch(rom, address +  4, 1, length);
    vpatch(rom, address +  8, 1, length);
    vpatch(rom, address + 10, 1, length);
    vpatch(rom, address + 12, 1, length);
    vpatch(rom, address + 14, 1, length);
    vpatch(rom, address + 16, 1, length);
    vpatch(rom, address + 18, 1, length);
    vpatch(rom, address + 20, 1, length);
    vpatch(rom, address + 22, 1, length);
    vpatch(rom, address + 24, 1, length);
    vpatch(rom, address + 26, 1, length);
    vpatch(rom, address + 28, 1, length);
    vpatch(rom, address + 30, 1, length);
    vpatch(rom, address + 34, 1, length);
    vpatch(rom, address + 37, 1, length);
    address = 0x467b; // Square 2
    vpatch(rom, address +  2, 1, length);
    vpatch(rom, address +  6, 1, length);
    vpatch(rom, address +  8, 1, length);
    vpatch(rom, address + 11, 1, length);
    vpatch(rom, address + 15, 1, length);
    vpatch(rom, address + 17, 1, length);
    vpatch(rom, address + 20, 1, length);
    vpatch(rom, address + 24, 1, length);
    vpatch(rom, address + 26, 1, length);
    vpatch(rom, address + 29, 1, length);
    vpatch(rom, address + 33, 1, space);
    vpatch(rom, address + 45, 1, length);
    address = 0x46ac; // Triangle
    vpatch(rom, address +  2, 1, length);
    vpatch(rom, address +  6, 1, space);
    vpatch(rom, address + 20, 1, space);
    vpatch(rom, address + 28, 1, length);
    return;
}

/**
 * Changes the player's starting location and the direction they're facing when entering a town.
 */
static void random_town_entrances(dw_rom *rom)
{
    uint16_t direction = 0x9914 - 0x8000; // Bank 0
    uint16_t position = 0xf461; // Bank 3
    uint8_t i;

    uint8_t new_data[][4] = { // Town (using index above), direction, entrance x, entrance y
        0,  DIR_RIGHT,  0, 14, // Garinham vanilla
        0,  DIR_UP,    13, 19, // Garinham between weapons & inn
        0,  DIR_LEFT,  19, 12, // Garinham right
        2,  DIR_UP,    19, 23, // Kol vanilla
        2,  DIR_DOWN,   3,  0, // Kol left of bath
        2,  DIR_DOWN,  13,  0, // Kol right of bath
        2,  DIR_LEFT,  23,  8, // Kol between weapons & inn
        2,  DIR_LEFT,  23, 16, // Kol below weapons
        2,  DIR_UP,     2, 23, // Kol bottom left
        2,  DIR_RIGHT,  0,  9, // Kol below swamp
        3,  DIR_RIGHT,  0, 15, // Brecconary vanilla
        3,  DIR_DOWN,  14,  0, // Brecconary top
        3,  DIR_LEFT,  29, 14, // Brecconary right
        9,  DIR_LEFT,  29, 14, // Rimuldar vanilla
        9,  DIR_RIGHT,  0,  3, // Rimuldar top left
        9,  DIR_LEFT,  29,  0, // Rimuldar top right
        9,  DIR_UP,    29, 29, // Rimuldar bottom right
        9,  DIR_RIGHT,  0, 29, // Rimuldar bottom left
        10, DIR_RIGHT,  0, 10, // Hauksness vanilla
        10, DIR_RIGHT,  0,  7, // Hauksness, going clockwise
        10, DIR_RIGHT,  0,  3,
        10, DIR_DOWN,   3,  0,
        10, DIR_DOWN,   7,  0,
        10, DIR_DOWN,  15,  0,
        10, DIR_DOWN,  18,  0,
        10, DIR_LEFT,  19,  3,
        10, DIR_LEFT,  19,  6,
        10, DIR_LEFT,  19,  9,
        10, DIR_LEFT,  19, 11,
        10, DIR_LEFT,  19, 16,
        10, DIR_LEFT,  19, 18,
        10, DIR_UP,    16, 19,
        10, DIR_UP,    12, 19,
        10, DIR_UP,     9, 19,
        10, DIR_UP,     7, 19,
        10, DIR_UP,     2, 19,
        10, DIR_UP,     1, 19,
        10, DIR_RIGHT,  0, 19,
        10, DIR_RIGHT,  0, 17,
        11, DIR_DOWN,  15,  0, // Cantlin vanilla
        11, DIR_DOWN,  25,  0, // Cantlin, going clockwise
        11, DIR_LEFT,  29,  4,
        11, DIR_LEFT,  29, 15,
        11, DIR_LEFT,  29, 21,
        11, DIR_UP,    20, 29,
        11, DIR_UP,     9, 29,
        11, DIR_RIGHT,  0, 19,
        11, DIR_RIGHT,  0,  9,
        11, DIR_RIGHT,  0,  4
    };

    if(!RANDOM_TOWN_ENTRANCES(rom))
        return;

    mt_shuffle(new_data, sizeof(new_data) / sizeof(new_data[0]), sizeof(new_data[0]));

    // Yes, this does more writes than necessary. But I'm lazy
    for(i=0; i<sizeof(new_data)/sizeof(new_data[0]); i++)
    {
        vpatch(rom, direction + new_data[i][0], 1, new_data[i][1]);
        vpatch(rom, position  + 3*new_data[i][0] + 1, 2, new_data[i][2], new_data[i][3]);
    }
}

/* Installs the 2 one-frame hero-name hooks in $BA3C-$BA53 of bank 1 (cleared by apply_stuff_to_rom),
 * using $6819 for the remaining letter count so $E5 stays free for message speed or Build Options.
 * Both hooks are reached from bank 1 code, so bank 1 is mapped. */
static void install_one_frame_name_hooks(dw_rom *rom)
{
    // When finding name length, $6819 is $ff if the buffer holds the player name: replace it with the name length.
    // The caller loads A next ($B89A: lda #$fa), so A is not kept; C is the cmp result, as before.
    vpatch(rom, 0x7897, 2, 0x3c, 0xba); // Hook in NameToNameBuf at JSR FindNameEnd
    vpatch(rom, 0x7a3c, 14,
        0x20, 0xd9, 0xb8,   // JSR FindNameEnd (original code)
        0xad, 0x19, 0x68,   // LDA $6819
        0xc9, 0xff,         // CMP #FF — Are we printing the name?
        0xd0, 0x03,         // BNE: no, done
        0x8c, 0x19, 0x68,   // STY $6819: the name length
        0x60                // RTS
    );

    // Set $6819 = ff when we know we're about to print the name.
    vpatch(rom, 0x76b6, 2, 0x4a, 0xba); // Hook over JMP DoNAME
    vpatch(rom, 0x7a4a, 10,
        0x48,               // PHA
        0xa9, 0xff,         // LDA #FF
        0x8d, 0x19, 0x68,   // STA $6819
        0x68,               // PLA
        0x4c, 0xf9, 0xb7    // Original JMP
    );
}

/**
 * The message speed menu reads Normal, Fast, Faster (Slow is gone), and the hero name prints instantly.
 * MessageSpeed ($E5) is the menu row: 0 Normal (2 frames a letter), 1 Fast (1 frame), 2 Faster (1 frame
 * every 2 letters). A new quest starts on 1, Fast (the game's own default, $BD2F and $F8DC, was Normal).
 * A save from an older build keeps its number: Fast (0) loads as Normal, Normal (1) as Fast, Slow (2) as Faster.
 * The name letters left to print are counted in $6819, so the chosen speed is kept (older builds counted
 * them in $E5 and every speed became Fast after the name). $681A toggles each letter for Faster.
 * Build options use $E5 for the build and run build_faster_text (with the same $6819 one-frame name);
 * Instant Text skips the wait.
 *
 * @param rom The rom struct
 */
static void text_speeds(dw_rom *rom)
{
    uint16_t wait, blip;

    if (BUILD_OPTIONS(rom))
        return;

    /* " Which Text Speed Do You Want To Use?" ("Message" became "Text" to make room), then the 3 rows.
     * 75 bytes, 1 fewer than vanilla; the window ends at its last row, so the spare byte is unread. */
    vpatch(rom, 0x7194, 75,
        0xa1, 0x07, 0x12, 0x74, 0x00, 0x86, 0x88,
        0x81, 0x3a, 0x11, 0x12, 0x0c, 0x11, 0x81, 0x37, 0x0e, 0x21, 0x1d, 0x80,   /* Which Text */
        0x80, 0x81, 0x36, 0x19, 0x0e, 0x0e, 0x0d, 0x81, 0x27, 0x18, 0x81, 0x3c, 0x18, 0x1e, 0x80, /* Speed Do You */
        0x80, 0x81, 0x3a, 0x0a, 0x17, 0x1d, 0x81, 0x37, 0x18, 0x81, 0x38, 0x1c, 0x0e, 0x4b, 0x80, /* Want To Use? */
        0x80, 0x80,
        0x86, 0x31, 0x32, 0x35, 0x30, 0x24, 0x2f, 0x80,                     /* NORMAL */
        0x80, 0x86, 0x29, 0x24, 0x36, 0x37, 0x80,                           /* FAST */
        0x80, 0x86, 0x29, 0x24, 0x36, 0x37, 0x28, 0x35, 0x80);              /* FASTER */

    if (FAST_TEXT(rom))
        return;

    wait = find_free_space(rom->content, FIXED_FREE_START, 35);
    vpatch(rom, wait, 35,
        0xae, 0x19, 0x68,   /*   ldx $6819 : dex : cpx #8 */
        0xca, 0xe0, 0x08,
        0xb0, 0x04,         /*   bcs speed   ; no name letters left */
        0x8e, 0x19, 0x68,   /*   stx $6819   ; a name letter: no wait */
        0x60,               /*   rts */
        0xa5, 0xe5, 0x4a,   /* speed: lda $e5 : lsr */
        0xb0, 0x05,         /*   bcs one     ; 1 Fast */
        0xd0, 0x06,         /*   bne faster  ; 2 Faster */
        0x20, 0x74, 0xff,   /*   jsr $ff74   ; 0 Normal: 2 frames */
        0x4c, 0x74, 0xff,   /* one: jmp $ff74 */
        0xee, 0x1a, 0x68,   /* faster: inc $681a : lda $681a : lsr */
        0xad, 0x1a, 0x68,
        0x4a,
        0xb0, 0xf4,         /*   bcs one     ; every 2nd letter */
        0x60);              /*   rts */
    /* The letter blip ($BA11: lda $d2 : lsr : bcc) plays on odd columns. At Faster that is every frame, which
     * buzzes, so Faster plays it on every 4th column (every 2 frames, as at Fast). */
    blip = find_free_space(rom->content, FIXED_FREE_START, 15);
    vpatch(rom, blip, 15,
        0xa5, 0xe5,         /*   lda $e5 : cmp #2 : C set at Faster */
        0xc9, 0x02,
        0xa5, 0xd2,         /*   lda $d2 : the column               */
        0x90, 0x05,         /*   bcc odd                            */
        0x29, 0x03,         /*   and #3 : cmp #3 : C set on 3       */
        0xc9, 0x03,
        0x60,               /*   rts                                */
        0x4a,               /* odd: lsr : C set on odd, as vanilla  */
        0x60);              /*   rts                                */
    vpatch(rom, 0x7a11, 3, 0x20, blip & 0xff, blip >> 8);   /* jsr blip, in place of lda $d2 : lsr */

    /* In place of the vanilla wait loop: X ends at $FF as it did. */
    vpatch(rom, 0x7a31, 8,
        0x20, wait & 0xff, wait >> 8,   /* jsr wait */
        0xa2, 0xff,                     /* ldx #$ff */
        0xe6, 0xd2,                     /* inc $d2 */
        0x60);                          /* rts */

    install_one_frame_name_hooks(rom);
}

/* Build options: text runs Faster from its own wait with one-frame hero names via $6819. The vanilla wait
 * reads $E5, which holds the stat build here, so the wait is replaced at $BA31 after text_scroller_extras,
 * which writes the Fast fallback there. */
static void build_faster_text(dw_rom *rom)
{
    uint16_t wait, blip;

    /* Instant Text patches the frame wait itself, so it is skipped here. */
    if (FAST_TEXT(rom))
        return;

    /* Ends with RTS ($60), never $FF, so the next find_free_space cannot treat its last byte as free. */
    wait = find_free_space(rom->content, FIXED_FREE_START, 25);
    vpatch(rom, wait, 25,
        0xae, 0x19, 0x68,   /*   ldx $6819 : dex : cpx #8       */
        0xca, 0xe0, 0x08,
        0xb0, 0x04,         /*   bcs faster  ; no name letters  */
        0x8e, 0x19, 0x68,   /*   stx $6819   ; name: no wait    */
        0x60,               /*   rts                            */
        0xee, 0x1a, 0x68,   /* faster: inc $681a : lda $681a    */
        0xad, 0x1a, 0x68,
        0x4a,               /*   lsr                            */
        0x90, 0x03,         /*   bcc skip    ; every 2nd letter */
        0x20, 0x74, 0xff,   /*   jsr $ff74   ; 1 frame          */
        0x60);              /* skip: rts                        */

    /* The letter blip ($BA11: lda $d2 : lsr : bcc) plays on odd columns, so at 2 letters a frame it would restart
     * every frame and buzz. It plays on every 4th column instead, once every 2 frames as at Fast. */
    blip = find_free_space(rom->content, FIXED_FREE_START, 7);
    vpatch(rom, blip, 7,
        0xa5, 0xd2,         /* lda $d2 : the column */
        0x29, 0x03,         /* and #3               */
        0xc9, 0x03,         /* cmp #3 : C set on 3  */
        0x60);              /* rts                  */

    vpatch(rom, 0x7a11, 3, 0x20, blip & 0xff, blip >> 8);   /* jsr blip, in place of lda $d2 : lsr */

    /* In place of the vanilla wait loop: X ends at $FF as it did. */
    vpatch(rom, 0x7a31, 8,
        0x20, wait & 0xff, wait >> 8,   /* jsr wait */
        0xa2, 0xff,                     /* ldx #$ff */
        0xe6, 0xd2,                     /* inc $d2 */
        0x60);                          /* rts */

    install_one_frame_name_hooks(rom);
}

/**
 * Does most of the randomization. Put in a new function since it's now reused
 *
 * @param rom The rom struct
 */
void apply_stuff_to_rom(dw_rom *rom)
{
    gameplay_patches = 0;
    spoiler_reset();

    /* Clear the unused code so we can make sure it's unused */
#ifdef CLEAR_ALL_UNUSED_DATA
    memset(&rom->content[0x1314], 0xff, 0x1332 - 0x1314);
    memset(&rom->content[0x3bbe], 0xff, 0x3bdf - 0x3bbe);
    memset(&rom->content[0x6181], 0xff, 0x6194 - 0x6181);
    memset(&rom->content[0x6bc0], 0xff, 0x6bc4 - 0x6bc0);
#endif
    memset(&rom->content[0x7a3c], 0xff, 0x7a59 - 0x7a3c); // $BA3C-$BA58: a vanilla routine no build calls; one-frame name hooks go there. $BA3B, the RTS the branch at $B9F3 lands on, stays.
    memset(&rom->content[0xc288], 0xff, 0xc529 - 0xc288);
    memset(&rom->content[0xc6c9], 0xff, 0xc6f0 - 0xc6c9);
    memset(&rom->content[0xc7ec], 0xff, 0xc9b5 - 0xc7ec);
    memset(&rom->content[0xf232], 0xff, 0xf35b - 0xf232);
    memset(&rom->content[0xffe0], 0xff, 0xfffa - 0xffe0);
    dwr_ap_start_init_reset();
    far_reset();
    /* The expansion's fixed-bank routines go in first, so new code is placed around them. */
    bank_3_patch(rom);
    free_unused_patch_routines(rom);
    /* Fixed-address writes into $FF54-$FF8D, the free-space runs search_free_space scans, so they go before any placement. */
    dwr_fighters_ring(rom);
    dwr_death_necklace(rom);

    show_spells_learned(rom);
    other_patches(rom);
    no_blank_name(rom);
    short_charlock(rom);
    do_chest_flags(rom);
    stair_shuffle(rom);
    check_quest_items(rom);
    /* The Z2 map takes the place of the generated map. It must come before the spike table (the Golem guard) and
     * before the code that goes in the map's spare end. */
    if (Z2_MAP(rom)) {
        map_z2(rom);
        z2_bank7_and_roads(rom);
    } else {
        map_generate_terrain(rom);
    }

    spike_rewrite(rom);
    if (Z2_MAP(rom))
        map_z2_guard(rom);
    auto_stairs(rom);  /* must follow spike_rewrite: it uses the spike hole at $CD5C */
    raft_piers(rom);
    randomize_attack_patterns(rom);
    randomize_zone_layout(rom);
    randomize_zones(rom);
    randomize_shops(rom);
    randomize_growth(rom);
    randomize_spells(rom);
    update_drops(rom);
    update_mp_reqs(rom);
    update_enemy_hp(rom);
    lower_xp_reqs(rom);
    text_speeds(rom);
    npc_guillotine(rom);
    dwr_speed_hacks(rom);
    open_charlock(rom);
    chaos_mode(rom);
    run_bank(rom);
    no_keys(rom);
    cursed_princess(rom);
    remove_gwaelins_love(rom);
    radish_finish(rom);
    npc_shenanigans(rom);
    threes_company(rom);
    scared_metal_slimes(rom);
    normalized_enemy_drops(rom);
    support_2_byte_xp_gold(rom);
    torch_in_battle(rom);
    repel_mods(rom);
    permanent_torch(rom);
    bigger_radiant(rom);
    random_princess_location(rom);
    hints(rom);
    rotate_dungeons(rom);
    auto_stairs_finish(rom);
    treasure_guards(rom);
    sorted_inventory(rom);
    summer_sale(rom);
    modify_run_rate(rom);
    dwr_token_dialogue(rom);
    discardable_flute(rom);
    sellable_flute(rom);
    formidable_flute(rom);
    magic_herbs(rom);
    shuffle_inn_prices(rom);
    shuffle_key_prices(rom);
    mask_ow_locations(rom);
    random_town_entrances(rom);


    no_numbers(rom);
    invisible_hero(rom);
    invisible_npcs(rom);
    damage_bonks(rom);
    return_escapes(rom);
    zoom_and_whistle(rom);
    new_flags_ram_init(rom);
    warp_list_load(rom);
    danger_meter(rom);
    levelup_refill(rom);
    max_herbs(rom);
    max_keys(rom);
    crit_changes(rom);
    unbreakable_keys(rom);
    ascetic_king(rom);
    chest_gold_amount(rom);
    speed_up_harp_and_princess(rom);
    forfeit_trigger(rom);
    stat_build_choices(rom);
    if (BUILD_OPTIONS(rom))
        build_faster_text(rom); /* last: stat_build_choices writes the Fast wait at $BA31 */
    not_sharing_the_world(rom);
    /* Gameplay, so it gets its room before the music does. Then the same flags always give the same game. */
    free_charlock(rom);
    auto_return(rom);
    responsive_controls(rom);
    step_counter(rom);   /* after Responsive Controls: both use the spare end of the map */
    auto_doors(rom);     /* after the per-frame hooks: it runs once per bump, so it takes the map's spare end last */
    hurtmore_doors(rom);   /* last: takes what the map tail has left, else the fixed bank */
    fast_hills(rom);
    run_bank_start_init(rom);
    /* Last, so its hooks chain onto everything above. */
    ap_changes(rom);
}


/* Swap Quick Spell, and the quick spell names under Modern Spell Names. Personal, so after the checksum. */
static void quick_spell_personal(dw_rom *rom)
{
    uint8_t old[55], now[55];
    size_t i;

    if (!QUICK_SPELL(rom))
        return;
    if (QUICK_SPELL_SWAP(rom)) {
        if (RUN_BANK(rom))
            patch(rom, 0x709a, sizeof(both_swap), both_swap);
        else
            patch(rom, 0x709a, sizeof(quick_swap), quick_swap);
        if (quick_slots_at) {
            rom->content[quick_slots_at] = 0x02;     /* top right: SPELL */
            rom->content[quick_slots_at + 1] = 0x05; /* under it: the quick spell */
        }
    }
    if (!MODERN_SPELLS(rom))
        return;
    /* The table is in the fixed bank, or in bank 7 when the fixed bank was full. */
    quick_names_table(quick_vanilla_names, old);
    quick_names_table(quick_modern_names, now);
    for (i = 0; i + 55 <= 0x10000; i++)
        if (!memcmp(&rom->content[i], old, 55)) {
            memcpy(&rom->content[i], now, 55);
            return;
        }
    for (i = 0; i + 55 <= EXPANSION_SIZE; i++)
        if (!memcmp(&rom->expansion[i], old, 55)) {
            memcpy(&rom->expansion[i], now, 55);
            return;
        }
    printf("Could not find the quick spell names, so they stay the original ones.\n");
}

/* Personal options that change only what the player sees or hears. They come after the checksum, so they do not
 * change it, and the music draws use their own stream, so they do not change the rest of the seed either. */
static void personal_after_checksum(dw_rom *rom)
{
    modern_spell_names(rom);
    quick_spell_personal(rom);
    death_counter(rom);
    key_herb_counter(rom);
    princess_coordinates(rom);
    mt_push(rom->seed ^ UINT64_C(0x6d757369630002));
    randomize_music(rom);
    mt_pop();
}

/**
 * Writes where everything is, for players who ask for it.
 *
 * @param rom The rom struct
 * @param path The name of the ROM file, which the spoiler file is named after
 */
static BOOL spoiler_log(dw_rom *rom, const char *path, uint64_t crc)
{
    if (!write_spoiler)
        return TRUE;
    return dwr_write_spoiler_html(rom, path, crc);
}

/* In BIOME_* order. The initializer must have BIOME_COUNT names. */
const char *const dwr_biome_names[BIOME_COUNT] = {"Continents (Remix)", "Caldera", "Wasteland", "Riverlands", "Lake",
        "Earth", "Westeros", "Highlands", "Provinces", "Isles", "Serpent", "Labyrinth", "Fjords"};
_Static_assert(BIOME_FJORDS == BIOME_COUNT - 1, "a new biome needs a name in dwr_biome_names");
/* 28 flag bytes; 45 characters and the end. */
_Static_assert(sizeof(((dw_rom *)0)->flags) == 28, "flag byte count");
_Static_assert(sizeof(((dw_rom *)0)->flags_encoded) == 46, "flag code size");

/* Where find_free_space goes when the ROM is full. */
static jmp_buf *no_space_handler = NULL;

/* Free space search mode: first fit is what every earlier build used, so it stays the default.
 * Best fit is only tried after a build ran out of room. */
static BOOL fit_best = FALSE;
static BOOL ran_out_of_room = FALSE;
static int fail_stage = 0; /* 1 before the checksum, 2 after it */
/* The flags the output file is named from: the ones dwr_randomize was given. */
static char out_flags[64];

/**
 * Randomizes a Dragon Warrior rom file
 *
 * @param input_file The name of the input file
 * @param seed The seed number to use for the random number generator
 * @param flags The flags to use for randomization options
 * @param output_dir The directory to write the new file to
 * @return A checksum for the new rom. This checksum is taken before certain
 *      options which don't affect gameplay.
 */
static uint64_t dwr_randomize_once(const char* input_file, uint64_t seed, char *flags,
        const char *sprite_name, const char* output_dir, BOOL fit_game, BOOL fit_extras)
{
    uint64_t crc = 0;
    char output_file[1025] = { 0 };
    dw_rom *rom = malloc(sizeof(dw_rom));
    jmp_buf on_no_space;

    if (!rom)
        return 0;

    title_checksum_left_out = FALSE;

    /* Named from the flags as given (out_flags), so a build that left out personal options keeps the name
     * the site and the CLI expect. */
    {
        int out_len = snprintf(output_file, sizeof(output_file), "%s/DWR.%"PRIu64".%s.nes", output_dir,
                seed, out_flags[0] ? out_flags : flags);
        if (out_len < 0 || (size_t)out_len >= sizeof(output_file)) {
            fprintf(stderr, "Output path is too long.\n");
            free(rom);
            return 0;
        }
    }
    printf("Using seed# %"PRIu64"\n", seed);
    printf("Using flags %s\n", flags);

    /* A spoiler log gets its own world, so a racer on the same flags and seed without one never has it.
     * rom->seed keeps the seed the player typed: it is shown in the ROM and the spoiler. */
    mt_init(write_spoiler ? seed ^ UINT64_C(0x5b6f1e0d9a2c4783) : seed);
    if (!dwr_init(rom, input_file, flags)) {
        free(rom);
        return 0;
    }
    rom->seed = seed;

    if (setjmp(on_no_space)) {
        no_space_handler = NULL;
        free(rom->header);
        free(rom->expansion);
        free(rom);
        return 0;
    }
    no_space_handler = &on_no_space;

    fit_best = fit_game;
    fail_stage = 1;

    apply_stuff_to_rom(rom);
    /* Only when the map has a north-south bridge (tile $D) or roads (tile $E). */
    vertical_bridges(rom);
    princess_coordinates_room(rom);
    /* Gameplay hooks (stats recorders, key shop and cap, new quest, Run Bank), so the checksum covers them. */
    setup_expansion(rom);
    x_search_spot(rom);   /* after setup_expansion, which copies the bank 7 code it writes into */
    run_bank_win_hook(rom);

    crc = rom_checksum(rom);
    /* Music and the look of the game come after the checksum and can be packed on their own. */
    fit_best = fit_extras;
    fail_stage = 2;
    printf("Checksum: %016"PRIX64"\n", crc);

    begin_quest_checksum(rom, crc);

    update_title_screen(rom);
    personal_after_checksum(rom);
    no_screen_flash(rom);
    disable_cursor_blink(rom);
    dwr_menu_wrap(rom);
    no_red_flash(rom);
    no_screen_shake(rom);
    disable_music(rom);

    /* reseed the RNG so the rest isn't deterministic */
    mt_init(time(NULL));

    skip_vanilla_credits(rom);
    dwr_resolve_theme(rom);
    if (dwr_get_theme_music() == 2 && !DISABLE_MUSIC(rom)) {
        /* Random: a set picked by the seed, whatever the theme. Chosen on purpose, so it overrides a loaded pack.
         * Classic is one of the picks: no theme music, so the game's own music (or a loaded pack) stays. */
        const char *set = custom_music_random_theme(rom->seed);
        printf("Theme Music: Random picked %s.\n", set);
        if (strcmp(set, "Classic") && !custom_music_load_theme(set))
            printf("Theme Music: Random's %s was left out (no room), keeping the original music.\n", set);
    } else if (dwr_get_theme_music() && !DISABLE_MUSIC(rom)) {
        /* When Theme is Random, load the rolled theme's music if it has any; Classic and Winter have none, so a
         * loaded custom music pack stays active for those rolls. */
        if (!custom_music_load_theme(dwr_get_theme()) &&
                strcmp(dwr_get_theme(), "Classic") && strcmp(dwr_get_theme(), "Winter"))
            printf("Warning: no Theme Music loaded for %s, keeping the original music.\n", dwr_get_theme());
    }
    credits_song(rom);
    write_seed_summary(rom, crc);
    {
        /* An Archipelago ROM has little room left in the fixed bank: best fit keeps
         * the large gap for the music wait loop, the last and largest piece. */
        BOOL old = dwr_set_packing(dwr_ap_enabled() || dwr_packing());
        custom_music_apply(rom);
        dwr_set_packing(old);
    }

    dwr_apply_theme(rom);
    {
        uint8_t chr1_before[0x1000];
        memcpy(chr1_before, &rom->content[0x12000], sizeof(chr1_before));
        sprite(rom, sprite_name);
        dwr_apply_theme_npcs(rom, chr1_before);
    }
    invisible_npcs(rom); // in case the custom sprite also changed NPCS.
    dwr_ap_found_frame(rom); /* after the sprite, which writes names into the messages this moves */
    noir_mode(rom);
    add_reset_stubs(rom);
    ledger_check(rom->content);
    layout_check(rom);

    no_space_handler = NULL;

    if (!dwr_write(rom, output_file)) {
        free(rom->header);
        free(rom->expansion);
        free(rom);
        return 0;
    }
    if (!spoiler_log(rom, output_file, crc)) {
        fprintf(stderr, "Warning: could not write spoiler log (ROM was saved).\n");
    }
    free(rom->header);
    free(rom->expansion);
    free(rom);
    return crc;
}

/* Set when the game code was repacked to make room (the last resort), so the checksum can differ from the same
 * flags built with other options. The race card warns from it. Cleared only at the start of dwr_randomize_tries. */
static BOOL last_repacked = FALSE;

BOOL dwr_last_repacked(void)
{
    return last_repacked;
}

/* Turns off the personal options in decoded flag bytes. print_race_card in cli/main.c and drop_personal below
 * use it, so the bits are written once. */
void dwr_clear_personal(uint8_t raw[28], BOOL flashing)
{
    raw[3] &= 0x3f;     /* Menu Wrapping */
    raw[14] &= 0xb3;    /* Disable Music, Custom Spell Names, Skip Credits; keeps 0x20 and 0x02 unless flashing */
    raw[16] &= 0xef;    /* Don't Mute Jingles */
    raw[22] &= 0xfe;    /* Winter Theme */
    raw[26] &= 0x3f;    /* Disable Cursor Blink, Swap Quick Spell */
    raw[8] &= 0xef;     /* Show Key & Herb Counter */
    raw[11] &= 0x0f;    /* Modern Spell Names, Noir Mode */
    raw[14] &= 0x6f;    /* Randomize Music, Show Death Counter */
    if (flashing) {
        raw[14] &= 0xd1;    /* Spell Flashing (0x20), Screen Shake (0x02) */
        raw[17] &= 0x7f;    /* Red Flashes */
    }
    raw[27] &= FLAGS_27_USED;   /* keep No Sword in Charlock, Bigger Radiant and the REMIX info and crit flags */
}

/* Turns off personal options in a flag string (the ones the race card leaves out), so a build that is out
 * of room can go without them. The harmless ones go first. With flashing TRUE, Spell Flashing, Red Flashes and
 * Screen Shake are turned off too, and only once the harmless ones are gone. Returns FALSE when none was on.
 * The bits are in dwr_clear_personal. */
static BOOL drop_personal(char *flags, BOOL flashing)
{
    uint8_t raw[28] = {0};
    char code[64] = {0};
    char names[400] = "";
    int length;

    strncpy(code, flags, 45);
    dwr_decode_flags(code, raw);
    if (raw[14] & 0x40) strcat(names, ", Disable Music");
    if (raw[14] & 0x08) strcat(names, ", Custom Spell Names");
    if (raw[14] & 0x04) strcat(names, ", Skip Original Credits");
    if (raw[16] & 0x10) strcat(names, ", Don't Mute Jingles");
    if (raw[26] & 0x40) strcat(names, ", Disable Cursor Blink");
    if (raw[26] & 0x80) strcat(names, ", Swap Quick Spell");
    if (raw[8] & 0x10) strcat(names, ", Show Key & Herb Counter");
    if (raw[11] & 0xc0) strcat(names, ", Modern Spell Names");
    if (raw[11] & 0x30) strcat(names, ", Noir Mode");
    if (raw[14] & 0x80) strcat(names, ", Randomize Music");
    if (raw[14] & 0x10) strcat(names, ", Show Death Counter");
    if (raw[3] & 0xc0) strcat(names, ", Menu Wrapping");
    if (flashing) {
        if (raw[14] & 0x20) strcat(names, ", Disable Spell Flashing");
        if (raw[17] & 0x80) strcat(names, ", Disable Red Flashes");
        if (raw[14] & 0x02) strcat(names, ", Disable Screen Shake");
    }
    if (!names[0])
        return FALSE;
    {
        uint8_t winter = raw[22] & 0x01;
        dwr_clear_personal(raw, flashing);
        raw[22] |= winter;
    }
    length = FLAG_CODE_LENGTH(raw);
    base32_encode(raw, 28, (unsigned char *)code);
    code[length] = '\0';
    strcpy(flags, code);
    printf("Out of room, so these personal options are left out of this build: %s.\n", names + 2);
    return TRUE;
}

/* One build attempt. A pointer only so tests/c/fallback_order_check.c can stand in for it and force each way of
 * running out of room. */
static uint64_t (*build_once)(const char *, uint64_t, char *, const char *, const char *, BOOL, BOOL) =
        dwr_randomize_once;

/**
 * Randomizes a Dragon Warrior rom file. If the code does not fit, the build is tried again with
 * the code packed more tightly, first for what comes after the checksum, then for everything.
 * With no room even then, the personal options are left out (they are not in the checksum), and only
 * after that is the game code repacked.
 *
 * @return A checksum for the new rom, or 0 if it could not be made.
 */
static uint64_t dwr_randomize_tries(const char* input_file, uint64_t seed, char *flags,
        const char *sprite_name, const char* output_dir)
{
    BOOL fit_game = FALSE, fit_extras = FALSE;
    uint64_t crc;

    last_repacked = FALSE;
    strncpy(out_flags, flags, sizeof(out_flags) - 1);
    out_flags[sizeof(out_flags) - 1] = '\0';
    for (;;) {
        ran_out_of_room = FALSE;
        ledger_reset();
        custom_music_clear_theme();
        dwr_reset_resolved_theme();
        crc = build_once(input_file, seed, flags, sprite_name, output_dir, fit_game, fit_extras);
        fit_best = FALSE;
        if (crc || !ran_out_of_room)
            return crc;
        if (fail_stage == 1) {
            /* Best fit comes before dropping personal options here. Themes run after the checksum and
             * take no PRG free space, so this order cannot change a checksum. */
            if (fit_game) {
                /* Out of room before the checksum even with best fit: personal options can still go. */
                if (!drop_personal(flags, FALSE) && !drop_personal(flags, TRUE))
                    return 0;
                continue;
            }
            fit_game = TRUE;
            fit_extras = FALSE;
        } else if (!fit_extras) {
            fit_extras = TRUE;
        } else if (custom_music_has_pack()) {
            /* No room after the checksum with a music pack: drop the pack before repacking the game
             * code, so the checksum stays the same as a build without the pack. fit_game stays as it is:
             * nothing before the checksum reads the pack, so a game that needed best fit still needs it. */
            const BOOL was_theme = custom_music_is_theme();
            custom_music_disable(TRUE);
            fit_extras = FALSE;
            printf("Out of room with the %s, keeping the original music.\n", was_theme ? "theme music" : "music pack");
            continue;
        } else if (drop_personal(flags, FALSE) || drop_personal(flags, TRUE)) {
            /* Personal options are not in the checksum, so leaving them out keeps the checksum of a build
             * without them. The flags string is shortened to match, so the file name and race card follow it. */
            fit_extras = FALSE;
            continue;
        } else if (!fit_game) {
            /* Last resort: repacking the game code changes the checksum. */
            fit_game = TRUE;
            fit_extras = FALSE;
            last_repacked = TRUE;
            printf("Repacked the game code to make room, so this checksum can differ from "
                    "the same flags and seed built with other personal options.\n");
        } else {
            return 0;
        }
        printf("Out of room, packing the code more tightly...\n");
    }
}

uint64_t dwr_randomize(const char* input_file, uint64_t seed, char *flags,
        const char *sprite_name, const char* output_dir)
{
    char work_flags[64] = {0};
    uint64_t crc;

    strncpy(work_flags, flags, sizeof(work_flags) - 1);
    crc = dwr_randomize_tries(input_file, seed, work_flags, sprite_name, output_dir);

    /* A pack left out for lack of room is only left out of this ROM: the next build tries it again. */
    custom_music_clear_theme();
    custom_music_disable(FALSE);
    return crc;
}

// Looks through the ROM for at least n bytes of free space
uint16_t find_free_space(uint8_t *content, uint16_t start, uint16_t n)
{
    return find_free_space_in(content, start, 0xfffe, n);
}

/* First fit is what every earlier build used, so it stays the default. Best fit takes the smallest
 * gap that is big enough and leaves the large gaps for large pieces of code. It is only tried after
 * a build ran out of room, so builds that already worked keep exactly the same bytes. */


/* The search itself. Returns the address, or -1 when nothing fits. */
static int search_free_space(uint8_t *content, uint16_t start, uint16_t end, uint16_t n)
{
    int at = search_free_space_raw(content, start, end, n);

    if (at >= 0)
        ledger_take(content, (uint16_t)at, n < 4 ? 4 : n);
    return at;
}

static int search_free_space_raw(uint8_t *content, uint16_t start, uint16_t end, uint16_t n)
{
    BOOL found;
    uint32_t i, j;

    /* Runs of 3 or fewer $FF bytes can be operands ($FF8B-$FF8D ends the fighter's ring JMP $FF54, and the
     * STA $FFFF writes at $FF97-$FFA8), so never hand one out. No request is this small today. */
    if (n < 4)
        n = 4;
    if (fit_best) {
        uint32_t at, run, best_at = 0, best_len = 0x10000;

        for (at = start; at < end; ) {
            if (content[at] != 0xff) {
                at++;
                continue;
            }
            run = 0;
            while (at + run < end && content[at + run] == 0xff)
                run++;
            if (run >= n && run < best_len) {
                best_len = run;
                best_at = at;
            }
            at += run;
        }
        if (best_len != 0x10000) {
            return (int)best_at;
        }
    }

    for(i = start; i + n <= end; i++)
    {
        found = TRUE;
        for(j = 0; j < n; j++)
        {
            // printf("%04x" PRIx16 ": %02x" PRIx8 "\n", i+j, content[i + j]);
            if (content[i + j] != 0xff)
            {
                found = FALSE;
                break;
            }
        }
        if(found)
            return i;
    }
    return -1;
}

// Like find_free_space, for code that has to stay below end (not inclusive), such as within one bank.
// If there is no room, randomizing stops and returns an error.
uint16_t find_free_space_in(uint8_t *content, uint16_t start, uint16_t end, uint16_t n)
{
    int at = search_free_space(content, start, end, n);

    if (at < 0) {
        printf("Not enough space left for these %d bytes!\n", n);
        dwr_no_room();
    }
    return (uint16_t)at;
}

/* Like find_free_space, but returns -1 instead of stopping the build when nothing fits. */
int dwr_try_free_space(uint8_t *content, uint16_t start, uint16_t n)
{
    return search_free_space(content, start, 0xfffe, n);
}

/* Stops the build as if the ROM were full, so it can be tried again with tighter packing. */
void dwr_no_room(void)
{
    ran_out_of_room = TRUE;
    if (no_space_handler)
        longjmp(*no_space_handler, 1);
    abort();
}

/* Stops the build for good, with no second try. */
void dwr_give_up(const char *why)
{
    printf("%s\n", why);
    fflush(stdout); /* abort() below skips the flush at exit */
    ran_out_of_room = FALSE;
    if (no_space_handler)
        longjmp(*no_space_handler, 1);
    abort();
}

/* True while the second try with tighter packing is running. */
BOOL dwr_packing(void)
{
    return fit_best;
}

/* Sets best fit packing and returns the old setting, for code that places its pieces
 * best fit on its own (Archipelago mode, which has no older builds to keep the same). */
BOOL dwr_set_packing(BOOL best)
{
    BOOL old = fit_best;

    fit_best = best;
    return old;
}

