
#ifndef _DWR_H_
#define _DWR_H_

#include <stdint.h>
#include <stdarg.h>
#include <stddef.h>

#include "build.h"
#include "dwr_types.h"

#define DWR_VERSION "TheGobOne Remix v1.7.4"
#define VERSION DWR_VERSION
/* The title screen font has no lower case. */
#define DWR_EDITION "THEGOBONE REMIX V1.7.4"

#define DEFAULT_FLAGS "IVIAAVCEKACAAAAAAAAAAEAUAAQBAAAAABYCAAAA"
#define CHEST_COUNT 31

#define SHUFFLE_CHESTS(x)         (x->flags[ 0] & 0xc0)
#define RANDOM_CHEST_LOCATIONS(x) (x->flags[ 0] & 0x30)
#define RANDOMIZE_GROWTH(x)       (x->flags[ 0] & 0x0c)
#define RANDOM_MAP(x)             (x->flags[ 0] & 0x03)
#define RANDOMIZE_SPELLS(x)       (x->flags[ 1] & 0xc0)
#define RANDOMIZE_SHOPS(x)        (x->flags[ 1] & 0x30)
#define RANDOM_PRICES(x)          (x->flags[ 1] & 0x0c)
#define RANDOM_XP_REQS(x)         (x->flags[ 1] & 0x03)
#define HEAL_HURT_B4_MORE(x)      (x->flags[ 2] & 0xc0)
#define STAIR_SHUFFLE(x)          (x->flags[ 2] & 0x0c)
/* 0 Continents (Remix), 1 caldera, 2 wasteland, 3 riverlands. Two maybe pairs, so "random" is both set to maybe. */
/* Biomes 4 and up are a number in byte 25, which is 0 for the first four. */
#define BIOME(x)                  (x->flags[25] ? x->flags[25] : (((x->flags[2] & 0x10) >> 3) | (x->flags[2] & 0x01)))
#define BIOME_CONTINENT 0
#define BIOME_CALDERA 1
#define BIOME_WASTELAND 2
#define BIOME_RIVERLANDS 3
#define BIOME_LAKE 4
#define BIOME_EARTH 5
#define BIOME_WESTEROS 6
#define BIOME_HIGHLANDS 7
#define BIOME_PROVINCES 8
#define BIOME_ISLES 9
#define BIOME_SERPENT 10
#define BIOME_LABYRINTH 11
#define BIOME_FJORDS 12
#define BIOME_COUNT 13
/* The biome names, in BIOME_* order. The one list for the spoiler log and the command line: a new biome
 * goes here, in BIOME_COUNT and in the site's Biome list. */
extern const char *const dwr_biome_names[BIOME_COUNT];
/* Earth links the Americas to the rest of the world with rafts, which use 4 spare stair warps. */
#define RAFT_BIOME(x)             (RANDOM_MAP(x) && BIOME(x) == BIOME_EARTH)
/* Byte 25 value for "any biome". update_flags turns it into one of them. */
#define BIOME_RANDOM 0xff

#define RUN_BANK(x)               (x->flags[11] & 0x0c)
#define KEY_HERB_COUNTER(x)       (x->flags[ 8] & 0x10)
/* The other half of the Key & Herb pair. update_flags keeps it out of the maybe step. */
#define SAFE_START(x)             (x->flags[ 8] & 0x20)
#define QUICK_SPELL(x)            (x->flags[11] & 0x01)
/* Byte 26. Its top 2 bits fit in a 42 character code; the rest need 44 characters.
 * With Quick Spell on, SPELL takes the top right slot and the quick spell goes under it. */
#define QUICK_SPELL_SWAP(x)       (x->flags[26] & 0x80)
#define DISABLE_CURSOR_BLINK(x)   (x->flags[26] & 0x40)
#define FAST_HILLS(x)             (x->flags[26] & 0x20)
/* The bits of byte 26 that hold a flag. A new flag there goes in this mask, and in the site's check for
 * unused bits (site/index.html, oddBits). Byte 27: 44 characters reach only its top 4 bits (0xf0); its
 * next 3 bits need a 45th character. */
#define FLAGS_26_USED 0xff
#define FLAGS_27_USED 0xfe
/* How long a flag code is for these 27 flag bytes: 40, or 42 when byte 25 or the top 2 bits of byte 26 are
 * set, or 44 when any other bit of byte 26 is. The site has the same rule (flags() in site/index.html). */
/* Byte 27's top 4 bits fall in the 44th letter and its next 3 in the 45th, the same rule as the site. */
#define FLAG_CODE_LENGTH(raw)     (((raw)[27] & 0x0e) ? 45 : (((raw)[26] & 0x3f) || ((raw)[27] & 0xf0)) ? 44 : ((raw)[25] || (raw)[26]) ? 42 : 40)
/* The other half of the Quick Spell pair. update_flags keeps it out of the maybe step. */
#define FREE_CHARLOCK(x)          (x->flags[11] & 0x02)
/* 0 default, 1 low, 2 medium, 3 high. These bits sit alone in their pairs, so they are never maybe flags. */
#define ENCOUNTER_RATE(x)         (((x->flags[3] & 0x01) << 1) | (x->flags[6] & 0x01))
/* 0 means the default cap of 9 */
#define RUN_BANK_CAP(x)           (x->flags[12] & 0x7f)
/* 0 normal, 1 easy, 2 strict, 3 very strict */
#define RUN_BANK_LEVEL(x)         (((x->flags[12] & 0x80) >> 6) | (x->flags[14] & 0x01))

#define MENU_WRAP(x)              (x->flags[ 3] & 0xc0)
/* The other half of the Encounter Rate pair. update_flags keeps it out of the maybe step. */
#define AUTO_RETURN(x)            (x->flags[ 3] & 0x02)
/* Alone in its pair too: update_flags keeps it out of the maybe handling. */
#define RESPONSIVE_CONTROLS(x)    (x->flags[ 6] & 0x02)
#define DEATH_NECKLACE(x)         (x->flags[ 3] & 0x30)
#define TORCH_IN_BATTLE(x)        (x->flags[ 3] & 0x0c)
#define REPEL_IN_DUNGEONS(x)      (x->flags[ 4] & 0xc0)
#define PERMANENT_REPEL(x)        (x->flags[ 4] & 0x30)
#define PERMANENT_TORCH(x)        (x->flags[ 4] & 0x0c)
#define ALTERNATE_RUNNING(x)      (x->flags[ 4] & 0x03)

#define RANDOMIZE_PATTERNS(x)     (x->flags[ 5] & 0xc0)
#define RANDOMIZE_ZONES(x)        (x->flags[ 5] & 0x30)
#define RANDOM_ENEMY_STATS(x)     (x->flags[ 5] & 0x0c)
#define RANDOM_ENEMY_DROPS(x)     (x->flags[ 5] & 0x03)
#define CONSISTENT_STATS(x)       (x->flags[ 6] & 0xc0)
#define SCARED_SLIMES(x)          (x->flags[ 6] & 0x30)
#define SCALED_SLIMES(x)          (x->flags[ 6] & 0x0c)

#define FAST_TEXT(x)              (x->flags[ 7] & 0xc0)
#define SPEED_HACKS(x)            (x->flags[ 7] & 0x30)
#define OPEN_CHARLOCK(x)          (x->flags[ 7] & 0x0c)
#define SHORT_CHARLOCK(x)         (x->flags[ 7] & 0x03)
#define NO_KEYS(x)                (x->flags[ 8] & 0xc0)
#define SUMMER_SALE(x)            (x->flags[13] & 0x0c)
#define FAST_XP(x)                (x->flags[13] & 0x10)
#define VERY_FAST_XP(x)           (x->flags[13] & 0x20)
#define SMALL_MAP(x)              (x->flags[13] & 0x40)
#define VERY_SMALL_MAP(x)         (x->flags[13] & 0x80)
#define RANDOM_MAP_SIZE(x)        (x->flags[13] & 0xc0)

#define NO_HURTMORE(x)            (x->flags[ 9] & 0xc0)
#define NO_NUMBERS(x)             (x->flags[ 9] & 0x30)
#define INVISIBLE_HERO(x)         (x->flags[ 9] & 0x0c)
#define INVISIBLE_NPCS(x)         (x->flags[ 9] & 0x03)
#define TREASURE_GUARDS(x)        (x->flags[13] & 0x03)
#define BIG_SWAMP(x)              (x->flags[10] & 0x03)
#define ROTATE_DUNGEONS(x)        (x->flags[10] & 0x0c)
#define NO_ARMOR_IN_CHARLOCK(x)   (x->flags[10] & 0x30)
#define NO_SWORD_IN_CHARLOCK(x)   (x->flags[27] & 0x40)
#define BIGGER_RADIANT(x)         (x->flags[27] & 0x20)
/* The 4 REMIX info and crit flags, all off by default. Torch Crits only work with Torches in Battle. */
#define TORCH_CRITS(x)            (x->flags[27] & 0x10)
#define DL2_DAMAGE_BOX(x)         (x->flags[27] & 0x08)
#define PRINCESS_COORDS(x)        (x->flags[27] & 0x04)
#define X_SEARCH_SPOT(x)          (x->flags[27] & 0x02)
#define EASY_CHARLOCK(x)          (x->flags[10] & 0xc0)

#define CURSED_PRINCESS(x)        (x->flags[ 8] & 0x0c)
#define THREES_COMPANY(x)         (x->flags[ 8] & 0x03)
#define LOVE_REMOVED(x)           ((PRINCESS_COORDS(x) || X_SEARCH_SPOT(x)) && !CURSED_PRINCESS(x))   /* not a flag: either replacement removes Gwaelin's Love; Cursed Princess keeps it */

#define MODERN_SPELLS(x)          (x->flags[11] & 0xc0)
#define NOIR_MODE(x)              (x->flags[11] & 0x30)
#define RANDOMIZE_MUSIC(x)        (x->flags[14] & 0x80)
#define DISABLE_MUSIC(x)          (x->flags[14] & 0x40)
#define NO_SCREEN_FLASH(x)        (x->flags[14] & 0x20)
#define DEATH_COUNTER(x)          (x->flags[14] & 0x10)
#define CUSTOM_SPELLS(x)          (x->flags[14] & 0x08)
#define SKIP_VANILLA_CREDITS(x)   (x->flags[14] & 0x04)
#define NO_SCREEN_SHAKE(x)        (x->flags[14] & 0x02)

#define INN_IN_CHARLOCK(x)        ((x->flags[15] & 0xc0) >> 6) // 2
#define ONLY_HEALMORE(x)          ((x->flags[15] & 0x30) >> 4) // 2
#define SHUFFLE_INN_PRICES(x)     ((x->flags[15] & 0x0c) >> 2) // 2
#define SHUFFLE_KEY_PRICES(x)     ((x->flags[15] & 0x03)     ) // 2
#define SHUFFLE_VENDORS(x)        ((x->flags[16] & 0xc0) >> 6) // 2
#define RANDOMIZE_FLUTE_MUSIC(x)  ((x->flags[16] & 0x20) >> 5) // 1
#define DONT_MUTE_JINGLES(x)      ((x->flags[16] & 0x10) >> 4) // 1
#define DISGUISED_DRAGONLORD(x)   ((x->flags[16] & 0x0c) >> 2) // 2
#define MAGIC_HERBS(x)            ((x->flags[16] & 0x03)     ) // 2
#define NO_RED_FLASH(x)           ((x->flags[17] & 0x80) >> 7) // 1
#define CRIT_DL1(x)               ((x->flags[17] & 0x0c) >> 2) // 2
#define CRIT_DL2(x)               ((x->flags[17] & 0x03)     ) // 2
#define CRIT_CHANCE(x)            ((x->flags[17] & 0x70) >> 4) // 3
#define DAMAGE_BONKS(x)           ((x->flags[18] & 0xe0) >> 5) // 3
#define DISCARDABLE_FLUTE(x)      ((x->flags[18] & 0x18) >> 3) // 2
#define FORMIDABLE_FLUTE(x)       ((x->flags[18] & 0x06) >> 1) // 2
#define LEVEL_1_RADIANT(x)        ((x->flags[18] & 0x01)     ) // 1

#define RETURN_ESCAPES(x)         ((x->flags[19] & 0xc0) >> 6) // 2
#define WARP_WHISTLE(x)           ((x->flags[19] & 0x30) >> 4) // 2
#define LEVELUP_REFILL(x)         ((x->flags[19] & 0x0c) >> 2) // 2
#define MAX_KEYS(x)               ((x->flags[19] & 0x03)     ) // 2

#define RADISH_FINISH(x)          ((x->flags[20] & 0xc0) >> 6) // 2
#define SUMMER_SALE_CHANCE(x)     ((x->flags[20] & 0x30) >> 4) // 2
#define UNBREAKABLE_KEYS(x)       ((x->flags[20] & 0x0c) >> 2) // 2
#define ASCETIC_KING(x)           ((x->flags[20] & 0x03)     ) // 2

#define DWX_RUN_MECHANICS(x)      ((x->flags[21] & 0xe0) >> 5) // 3
#define CHEST_GOLD_AMOUNT(x)      ((x->flags[21] & 0x1c) >> 2) // 3
#define RANDOM_PRINCESS_LOC(x)    ((x->flags[21] & 0x03)     ) // 2

#define UNGUARDED_OW_SEARCHSPOT(x)((x->flags[22] & 0x80) >> 7) // 1
#define LEVEL_1_REPEL(x)          ((x->flags[22] & 0x40) >> 6) // 1
#define FAST_FLUTE(x)             (!((x->flags[22] & 0x20) >> 5)) // 1, stored inverted so every older code keeps its flute
#define HINTS(x)                  ((x->flags[22] & 0x08) >> 3) // 1: vanilla, corrected
/* Hints once kept 0x10 for a third choice that was never made. No site ever set it, so old codes read the same. */
#define AUTO_STAIRS(x)            ((x->flags[22] & 0x10) >> 4) // 1
#define NORMALIZED_XP_GOLD(x)     ((x->flags[22] & 0x06) >> 1) // 2
#define WINTER_THEME(x)           ((x->flags[22] & 0x01)     ) // 1

#define RETURN_TO_ZOOM(x)         ((x->flags[23] & 0xc0) >> 6) // 2
#define HURTMORE_DOORS(x)         ((x->flags[23] & 0x30) >> 4) // 2
#define MAX_HERBS(x)              ((x->flags[23] & 0x0c) >> 2) // 2
#define RANDOM_SPELL_COSTS(x)     ((x->flags[23] & 0x03)     ) // 2

#define NPC_GUILLOTINE(x)         ((x->flags[24] & 0x80) >> 7) // 1
#define MASK_OW_LOCATIONS(x)      ((x->flags[24] & 0x60) >> 5) // 2
#define BUILD_OPTIONS(x)          ((x->flags[24] & 0x1c) >> 2) // 3
#define VANILLA_BUILDS(x)         (BUILD_OPTIONS(x) == 1) // 0 is "Unchanged"
#define NO_BUILDS(x)              (BUILD_OPTIONS(x) == 2) // 4 is "One of the above"
#define ALL_BUILDS(x)             (BUILD_OPTIONS(x) == 3)
#define RANDOM_TOWN_ENTRANCES(x)  ((x->flags[24] & 0x03)     ) // 2

/* Zelda II map, byte 26: 0x10 map on, 0x0c shuffle (0 off, 1 Lite, 2 Deep), 0x02 Lock Tantegel.
 * Lite moves towns among town slots, caves among cave slots and palaces among palace slots; Deep mixes all
 * of them. The shuffle and lock also work on the vanilla map. dwr_normalize_flags clears them with Random Map, and
 * the lock without Deep or Lite on the Zelda II map. */
#define Z2_MAP(x)                 ((x->flags[26] & 0x10) >> 4) // 1
#define MAP_SHUFFLE(x)             ((x->flags[26] & 0x0c) >> 2) // 2
#define LITE_SHUFFLE(x)           (MAP_SHUFFLE(x) == 1)   // on the Zelda II map or the vanilla map
#define DEEP_SHUFFLE(x)           (MAP_SHUFFLE(x) == 2)
#define LOCK_TANTEGEL(x)          ((x->flags[26] & 0x02) >> 1)
#define AUTO_DOORS(x)             (x->flags[26] & 0x01)


#ifdef __cplusplus
extern "C" {
#endif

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
uint64_t dwr_randomize(const char* input_file, uint64_t seed, char *flags,
        const char *sprite_name, const char* output_dir);
uint16_t set_text(dw_rom *rom, const size_t address, char *text);
size_t dw2ascii(uint8_t *string, size_t bufsize);
/* Bank 1's free space ends here (not inclusive): see notes/free_space.txt. */
#define BANK_1_FREE_END 0x7fd8
/* Ask dwr_randomize to write a .spoiler.html next to the ROM. */
void dwr_set_spoiler(BOOL enabled);
uint16_t find_free_space(uint8_t *content, uint16_t start, uint16_t n);
uint16_t find_free_space_in(uint8_t *content, uint16_t start, uint16_t end, uint16_t n);
void dwr_no_room(void);
/* The output ROM has 16 PRG banks of 16 KB (256 KB): banks 0-2 and the fixed bank (15, last) from the original
 * game, and 12 expansion banks (3-14) in rom->expansion.
 *   3: a credits routine at $8000, the Archipelago code at the top, pack songs between
 *   4: the credits code at $A000, and the built-in credits song or pack songs
 *   5: the credits' vectors, and pack songs
 *   6: the music driver and songs with a music pack, empty without one
 *   7: the far-call routines, stats screen recorders and the music request hook, and with the Zelda II map on, that map at $A000-$BFD7
 *   8-14: empty
 * Every bank with room at the top gets the original reset stub at $BFD8 and vectors at $BFFA (add_reset_stubs). */
#define PRG_BANKS 16
#define EXPANSION_SIZE ((PRG_BANKS - 4) * 0x4000)
int dwr_try_free_space(uint8_t *content, uint16_t start, uint16_t n);
/* Far calls into bank 7 (dwr.c far_place): TRUE when a routine of n bytes still fits, and placing one, which
 * gives the 3 bytes that call it. Main-loop code only, never the NMI. */
BOOL dwr_far_room(dw_rom *rom, int n);
BOOL dwr_far_place(dw_rom *rom, const uint8_t *code, int n, uint8_t call[3]);
/* TRUE when the flag code uses only A-Z and 2-7 and is 40, 42, 44 or 45 characters; prints why when not. */
BOOL dwr_flags_valid(const char *flags);
/* Decodes a flag code (up to 45 characters) into 28 bytes. A 45 character code decodes 1 bit past byte 27,
 * so this goes through a larger buffer instead of writing past raw. */
void dwr_decode_flags(const char *code, uint8_t raw[28]);
/* Sets dropdown values no option uses to the option's normal setting, as the site does. TRUE when it
 * changed a byte. */
BOOL dwr_normalize_flags(uint8_t raw[28]);
/* TRUE when the last build repacked the game code to make room, so its checksum can differ from the same
 * flags and seed built with other personal options. */
BOOL dwr_last_repacked(void);
/* TRUE when the last build had no room for the checksum on the title menu (Archipelago builds only). */
BOOL dwr_title_checksum_left_out(void);
/* Turns off the personal options (the ones the race card leaves out) in the 28 decoded flag bytes. With flashing
 * FALSE, Spell Flashing, Red Flashes and Screen Shake stay as they are. */
void dwr_clear_personal(uint8_t raw[28], BOOL flashing);
void dwr_give_up(const char *why);
/* Adds text to the spoiler log. Each build starts with none, so a retried build does not repeat lines. */
void dwr_spoiler_note(const char *fmt, ...);
/* The Zelda II name of an overworld spot, or NULL for a cave or a spot Zelda II does not name. */
const char *map_z2_place_name(uint8_t x, uint8_t y);
const char *map_vanilla_place_name(uint8_t x, uint8_t y);
BOOL dwr_packing(void);
BOOL dwr_set_packing(BOOL best);

#ifdef __cplusplus
}
#endif
#endif

