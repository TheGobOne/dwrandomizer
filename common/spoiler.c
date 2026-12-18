#include <ctype.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dwr.h"
#include "archipelago.h"
#include "base32.h"
#include "chests.h"
#include "custom_music.h"
#include "dungeon_maps.h"
#include "map.h"
#include "themes.h"
#include "spoiler.h"
#include "spoiler_template.h"

#define SEARCH_COUNT 3
#define SPIKE_COUNT  8
#define SPELL_COUNT  10
#define ENEMY_COUNT  40
#define WARP_COUNT   51

#define NPC_MOBILE_PTRS 0x1734
#define NPC_STATIC_PTRS 0x174c
#define KEY_PRICES      0x1989
#define INN_PRICES      0x198c
#define KEY_RESALE_ADDR 0x196b
#define SHOP_KEYS       0x0c
#define SHOP_INN        0x11
#define PRICE_FAIRY     0x14
#define SHOP_MAGIC_KEY  0x12
#define GOLD_CODE       0xe337
#define DUNGEON_ZONES   0xf542
#define ZONE_CHARLOCK   0xcedd
#define ZONE_HAUKSNESS  0xcee5
#define ZONE_THRONE     0xceed
#define BUILD_BONUS     0xf131
#define SPELL_NAMES     0x7e56

/* -------------------------------------------------------------------------
 * Captured per-build state (things rolled during randomization that aren't
 * directly recoverable from ROM bytes alone).
 * ------------------------------------------------------------------------- */
typedef struct {
    BOOL present;
    uint16_t orig;
    uint16_t sale;
} sale_rec;

typedef struct {
    uint8_t to_map, to_x, to_y;
    uint8_t from_map, from_x, from_y;
    uint8_t dialog;
    char kind[20];
    BOOL is_dl;
} vendor_rec;

static uint8_t cap_typed_flags[28];
static sale_rec cap_sales[17];
static uint8_t cap_rotations[30];
static vendor_rec cap_vendors[24];
static int cap_vendor_count = 0;

static BOOL cap_dl_set = FALSE;
static BOOL cap_dl_disguised = FALSE;
static char cap_dl_disguise[32];
static char cap_dl_location[48];
static uint8_t cap_dl_map = CHARLOCK_THRONE_ROOM;
static uint8_t cap_dl_x = 16, cap_dl_y = 24;
static BOOL cap_dl_is_gwaelin = FALSE;

static BOOL cap_princess_set = FALSE;
static uint8_t cap_princess_map = SWAMP_CAVE;
static uint8_t cap_princess_x = 5, cap_princess_y = 18;
static uint8_t cap_princess_dx = 5, cap_princess_dy = 20;
static uint8_t cap_princess_gx = 4, cap_princess_gy = 14;

static char cap_flute_song[64];
static int cap_bonk_damage = -1;
static BOOL cap_ret_set = FALSE;
static uint8_t cap_ret_map = OVERWORLD, cap_ret_x = 0, cap_ret_y = 0;
static struct {
    char slot[32];
    char title[80];
    uint32_t size;
    int bank;
} cap_custom_music[24];
static int cap_custom_music_count = 0;
static char cap_notes[4096];
static size_t cap_notes_len = 0;

void spoiler_set_typed_flags(const uint8_t typed[28])
{
    memcpy(cap_typed_flags, typed, 28);
}

void spoiler_reset(void)
{
    memset(cap_sales, 0, sizeof(cap_sales));
    memset(cap_rotations, 0, sizeof(cap_rotations));
    cap_vendor_count = 0;
    cap_dl_set = FALSE;
    cap_dl_disguised = FALSE;
    cap_dl_disguise[0] = '\0';
    cap_dl_location[0] = '\0';
    cap_dl_map = CHARLOCK_THRONE_ROOM;
    cap_dl_x = 16;
    cap_dl_y = 24;
    cap_dl_is_gwaelin = FALSE;
    cap_princess_set = FALSE;
    cap_princess_map = SWAMP_CAVE;
    cap_princess_x = 5;  cap_princess_y = 18;
    cap_princess_dx = 5; cap_princess_dy = 20;
    cap_princess_gx = 4; cap_princess_gy = 14;
    cap_flute_song[0] = '\0';
    cap_bonk_damage = -1;
    cap_ret_set = FALSE;
    cap_ret_map = OVERWORLD; cap_ret_x = 0; cap_ret_y = 0;
    cap_custom_music_count = 0;
    cap_notes[0] = '\0';
    cap_notes_len = 0;
}

void spoiler_record_sale(uint8_t item_idx, uint16_t orig_price, uint16_t sale_price)
{
    if (item_idx < 17) {
        cap_sales[item_idx].present = TRUE;
        cap_sales[item_idx].orig = orig_price;
        cap_sales[item_idx].sale = sale_price;
    }
}

void spoiler_record_rotation(dw_map_index map, uint8_t rot_mask)
{
    if ((int)map >= 0 && (int)map < 30)
        cap_rotations[map] = rot_mask;
}

void spoiler_record_vendor(uint8_t to_map, uint8_t to_x, uint8_t to_y,
                           uint8_t from_map, uint8_t from_x, uint8_t from_y,
                           uint8_t dialog, const char *kind, BOOL is_dl)
{
    if (cap_vendor_count >= (int)(sizeof(cap_vendors) / sizeof(cap_vendors[0])))
        return;
    vendor_rec *v = &cap_vendors[cap_vendor_count++];
    v->to_map = to_map;     v->to_x = to_x;     v->to_y = to_y;
    v->from_map = from_map; v->from_x = from_x; v->from_y = from_y;
    v->dialog = dialog;
    snprintf(v->kind, sizeof(v->kind), "%s", kind ? kind : "");
    v->is_dl = is_dl;
}

void spoiler_record_dragonlord(BOOL disguised, const char *disguise,
                               const char *location, uint8_t map,
                               uint8_t x, uint8_t y, BOOL is_gwaelin)
{
    cap_dl_set = TRUE;
    cap_dl_disguised = disguised;
    snprintf(cap_dl_disguise, sizeof(cap_dl_disguise), "%s", disguise ? disguise : "");
    snprintf(cap_dl_location, sizeof(cap_dl_location), "%s", location ? location : "");
    cap_dl_map = map;
    cap_dl_x = x;
    cap_dl_y = y;
    cap_dl_is_gwaelin = is_gwaelin;
}

void spoiler_record_princess(uint8_t map, uint8_t x, uint8_t y,
                             uint8_t door_x, uint8_t door_y,
                             uint8_t guard_x, uint8_t guard_y)
{
    cap_princess_set = TRUE;
    cap_princess_map = map;
    cap_princess_x = x;       cap_princess_y = y;
    cap_princess_dx = door_x; cap_princess_dy = door_y;
    cap_princess_gx = guard_x; cap_princess_gy = guard_y;
}

void spoiler_record_flute_song(const char *name)
{
    snprintf(cap_flute_song, sizeof(cap_flute_song), "%s", name ? name : "");
}

static void copy_utf8_trunc(char *dst, size_t dst_sz, const char *src)
{
    size_t len;
    if (!dst_sz) return;
    snprintf(dst, dst_sz, "%s", src ? src : "");
    len = strlen(dst);
    /* If snprintf cut inside a multi-byte UTF-8 sequence, strip trailing incomplete bytes. */
    if (len == dst_sz - 1 && len > 0) {
        size_t i = len;
        while (i > 0 && ((unsigned char)dst[i - 1] & 0xC0) == 0x80)
            i--;
        if (i > 0) {
            unsigned char lead = (unsigned char)dst[i - 1];
            size_t need = (lead < 0x80) ? 1 : (lead < 0xE0) ? 2 : (lead < 0xF0) ? 3 : 4;
            if (len - (i - 1) < need)
                dst[i - 1] = '\0';
        }
    }
}

void spoiler_record_custom_music(const char *slot, const char *title, uint32_t size, int bank)
{
    if (cap_custom_music_count < 24) {
        copy_utf8_trunc(cap_custom_music[cap_custom_music_count].slot,
                        sizeof(cap_custom_music[cap_custom_music_count].slot), slot);
        copy_utf8_trunc(cap_custom_music[cap_custom_music_count].title,
                        sizeof(cap_custom_music[cap_custom_music_count].title), title);
        cap_custom_music[cap_custom_music_count].size = size;
        cap_custom_music[cap_custom_music_count].bank = bank;
        cap_custom_music_count++;
    }
}

void spoiler_record_bonk_damage(uint8_t dmg)
{
    cap_bonk_damage = (int)dmg;
}

void spoiler_set_return_point(uint8_t map, uint8_t x, uint8_t y)
{
    cap_ret_set = TRUE;
    cap_ret_map = map;
    cap_ret_x = x;
    cap_ret_y = y;
}

void spoiler_add_note(const char *fmt, ...)
{
    va_list args;
    int n;
    if (cap_notes_len >= sizeof(cap_notes) - 1)
        return;
    va_start(args, fmt);
    n = vsnprintf(cap_notes + cap_notes_len, sizeof(cap_notes) - cap_notes_len, fmt, args);
    va_end(args);
    if (n > 0)
        cap_notes_len += (size_t)n;
    if (cap_notes_len > sizeof(cap_notes) - 1)
        cap_notes_len = sizeof(cap_notes) - 1;
}

/* -------------------------------------------------------------------------
 * Dynamic string buffer & JSON helpers
 * ------------------------------------------------------------------------- */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
    BOOL oom;
} sbuf;

static void sb_init(sbuf *sb)
{
    sb->cap = 65536;
    sb->data = malloc(sb->cap);
    sb->len = 0;
    sb->oom = sb->data == NULL;
    if (sb->data)
        sb->data[0] = '\0';
}

static BOOL sb_reserve(sbuf *sb, size_t extra)
{
    if (sb->oom)
        return FALSE;
    if (sb->len + extra + 1 <= sb->cap)
        return TRUE;
    size_t ncap = sb->cap;
    while (ncap < sb->len + extra + 1)
        ncap *= 2;
    char *nd = realloc(sb->data, ncap);
    if (!nd) {
        sb->oom = TRUE;
        return FALSE;
    }
    sb->data = nd;
    sb->cap = ncap;
    return TRUE;
}

static void sb_putc(sbuf *sb, char c)
{
    if (!sb_reserve(sb, 1))
        return;
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
}

static void sb_puts(sbuf *sb, const char *s)
{
    size_t n = strlen(s);
    if (!sb_reserve(sb, n))
        return;
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
}

static void sb_printf(sbuf *sb, const char *fmt, ...)
{
    va_list args, copy;
    int need;
    if (sb->oom)
        return;
    va_start(args, fmt);
    va_copy(copy, args);
    need = vsnprintf(NULL, 0, fmt, copy);
    va_end(copy);
    if (need < 0) {
        va_end(args);
        return;
    }
    if (!sb_reserve(sb, (size_t)need)) {
        va_end(args);
        return;
    }
    vsnprintf(sb->data + sb->len, (size_t)need + 1, fmt, args);
    va_end(args);
    sb->len += (size_t)need;
}

/* JSON string with safe escaping of < and > so inline <script> never breaks */
static void sb_jstr(sbuf *sb, const char *s)
{
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    sb_putc(sb, '"');
    for (; *p; p++) {
        switch (*p) {
            case '"':  sb_puts(sb, "\\\""); break;
            case '\\': sb_puts(sb, "\\\\"); break;
            case '\b': sb_puts(sb, "\\b"); break;
            case '\f': sb_puts(sb, "\\f"); break;
            case '\n': sb_puts(sb, "\\n"); break;
            case '\r': sb_puts(sb, "\\r"); break;
            case '\t': sb_puts(sb, "\\t"); break;
            case '<':  sb_puts(sb, "\\u003c"); break;
            case '>':  sb_puts(sb, "\\u003e"); break;
            default:
                if (*p < 0x20)
                    sb_printf(sb, "\\u%04x", *p);
                else
                    sb_putc(sb, (char)*p);
                break;
        }
    }
    sb_putc(sb, '"');
}

static void sb_b64(sbuf *sb, const uint8_t *buf, size_t len)
{
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t i;
    sb_putc(sb, '"');
    sb_reserve(sb, ((len + 2) / 3) * 4 + 2);
    for (i = 0; i < len; i += 3) {
        uint32_t v = ((uint32_t)buf[i]) << 16;
        if (i + 1 < len) v |= ((uint32_t)buf[i + 1]) << 8;
        if (i + 2 < len) v |= (uint32_t)buf[i + 2];
        sb_putc(sb, b64[(v >> 18) & 63]);
        sb_putc(sb, b64[(v >> 12) & 63]);
        sb_putc(sb, (i + 1 < len) ? b64[(v >> 6) & 63] : '=');
        sb_putc(sb, (i + 2 < len) ? b64[v & 63] : '=');
    }
    sb_putc(sb, '"');
}

/* -------------------------------------------------------------------------
 * Game static lookup tables
 * ------------------------------------------------------------------------- */
static const struct {
    const char *name;
    const char *dungeon;
    const char *floor;
    BOOL is_dungeon;
} map_info[30] = {
    { "(none)",               NULL,            NULL,     FALSE },
    { "Overworld",            NULL,            NULL,     FALSE },
    { "Charlock Top",         "Charlock",      "Top",    TRUE  },
    { "Hauksness",            "Hauksness",     NULL,     FALSE },
    { "Tantegel Castle",      NULL,            NULL,     FALSE },
    { "Tantegel Throne Room", NULL,            NULL,     FALSE },
    { "Charlock Bottom",      "Charlock",      "Bottom", TRUE  },
    { "Kol",                  NULL,            NULL,     FALSE },
    { "Brecconary",           NULL,            NULL,     FALSE },
    { "Garinham",             NULL,            NULL,     FALSE },
    { "Cantlin",              NULL,            NULL,     FALSE },
    { "Rimuldar",             NULL,            NULL,     FALSE },
    { "Tantegel Basement",    NULL,            NULL,     FALSE },
    { "Staff Shrine",         NULL,            NULL,     FALSE },
    { "Rainbow Drop Shrine",  NULL,            NULL,     FALSE },
    { "Charlock B1",          "Charlock",      "B1",     TRUE  },
    { "Charlock B2",          "Charlock",      "B2",     TRUE  },
    { "Charlock B3",          "Charlock",      "B3",     TRUE  },
    { "Charlock B4",          "Charlock",      "B4",     TRUE  },
    { "Charlock B5",          "Charlock",      "B5",     TRUE  },
    { "Charlock B6",          "Charlock",      "B6",     TRUE  },
    { "Swamp Cave",           "Swamp Cave",    NULL,     TRUE  },
    { "Mountain Cave B1",     "Mountain Cave", "B1",     TRUE  },
    { "Mountain Cave B2",     "Mountain Cave", "B2",     TRUE  },
    { "Garin's Grave B1",     "Garin's Grave", "B1",     TRUE  },
    { "Garin's Grave B2",     "Garin's Grave", "B2",     TRUE  },
    { "Garin's Grave B3",     "Garin's Grave", "B3",     TRUE  },
    { "Garin's Grave B4",     "Garin's Grave", "B4",     TRUE  },
    { "Erdrick's Cave B1",    "Erdrick's Cave","B1",     TRUE  },
    { "Erdrick's Cave B2",    "Erdrick's Cave","B2",     TRUE  },
};

static const uint8_t map_order[] = {
    OVERWORLD, TANTEGEL_THRONE_ROOM, TANTEGEL, TANTEGEL_BASEMENT, BRECCONARY,
    GARINHAM, KOL, RIMULDAR, CANTLIN, HAUKSNESS, NORTHERN_SHRINE,
    SOUTHERN_SHRINE, SWAMP_CAVE, MOUNTAIN_CAVE, MOUNTAIN_CAVE_2,
    GARINS_GRAVE_1, GARINS_GRAVE_2, GARINS_GRAVE_3, GARINS_GRAVE_4,
    ERDRICKS_CAVE, ERDRICKS_CAVE_2, CHARLOCK, CHARLOCK_CAVE_1,
    CHARLOCK_CAVE_2, CHARLOCK_CAVE_3, CHARLOCK_CAVE_4, CHARLOCK_CAVE_5,
    CHARLOCK_CAVE_6, CHARLOCK_THRONE_ROOM
};

static const char *const item_names[] = {
    "(nothing)", "Erdrick's Armor", "Herb", "Magic Key", "Torch",
    "Fairy Water", "Wings", "Dragon's Scale", "Fairy Flute", "Fighter's Ring",
    "Erdrick's Token", "Gwaelin's Love", "Cursed Belt", "Silver Harp",
    "Death Necklace", "Stones of Sunlight", "Staff of Rain", "Erdrick's Sword",
    "Gold"
};

static const char *const shop_item_names[] = {
    "Bamboo Pole", "Club", "Copper Sword", "Hand Axe", "Broad Sword",
    "Flame Sword", "Erdrick's Sword", "Clothes", "Leather Armor", "Chain Mail",
    "Half Plate", "Full Plate", "Magic Armor", "Erdrick's Armor",
    "Small Shield", "Large Shield", "Silver Shield", "Herb", "Magic Key",
    "Torch", "Fairy Water", "Wings", "Dragon's Scale"
};

static const char *const enemy_names[ENEMY_COUNT] = {
    "Slime", "Red Slime", "Drakee", "Ghost", "Magician", "Magidrakee",
    "Scorpion", "Druin", "Poltergeist", "Droll", "Drakeema", "Skeleton",
    "Warlock", "Metal Scorpion", "Wolf", "Wraith", "Metal Slime", "Specter",
    "Wolflord", "Druinlord", "Drollmagi", "Wyvern", "Rogue Scorpion",
    "Wraith Knight", "Golem", "Goldman", "Knight", "Magiwyvern",
    "Demon Knight", "Werewolf", "Green Dragon", "Starwyvern", "Wizard",
    "Axe Knight", "Blue Dragon", "Stoneman", "Armored Knight", "Red Dragon",
    "Dragonlord 1", "Dragonlord 2"
};

static const char *const vanilla_spell_names[SPELL_COUNT] = {
    "HEAL", "HURT", "SLEEP", "RADIANT", "STOPSPELL",
    "OUTSIDE", "RETURN", "REPEL", "HEALMORE", "HURTMORE"
};
static const uint8_t vanilla_spell_mp[SPELL_COUNT] = {
    3, 2, 2, 2, 2, 6, 8, 2, 8, 5
};

static const uint8_t key_items[] = {
    SWORD, ARMOR, HARP, STONES, STAFF, TOKEN, GWAELINS_LOVE, FLUTE, RING, NECKLACE, CURSED_BELT
};

static const struct { uint8_t warp; const char *name; } locations[] = {
    { WARP_TANTEGEL,          "Tantegel Castle" },
    { WARP_TANTEGEL_BASEMENT, "Tantegel Basement" },
    { WARP_BRECCONARY,        "Brecconary" },
    { WARP_GARINHAM,          "Garinham" },
    { WARP_KOL,               "Kol" },
    { WARP_RIMULDAR,          "Rimuldar" },
    { WARP_CANTLIN,           "Cantlin" },
    { WARP_HAUKSNESS,         "Hauksness" },
    { WARP_CHARLOCK,          "Charlock Castle" },
    { WARP_SWAMP_NORTH,       "Swamp Cave North" },
    { WARP_SWAMP_SOUTH,       "Swamp Cave South" },
    { WARP_MOUNTAIN_CAVE,     "Mountain Cave" },
    { WARP_GARINS_GRAVE,      "Garin's Grave" },
    { WARP_ERDRICKS_CAVE,     "Erdrick's Cave" },
    { WARP_STAFF_SHRINE,      "Staff Shrine" },
    { WARP_JERK_CAVE,         "Rainbow Drop Shrine" },
};
#define LOCATION_COUNT (sizeof(locations) / sizeof(locations[0]))

typedef enum { SELLS_WEAPONS, SELLS_ITEMS, SELLS_KEYS, SELLS_FAIRY } shop_kind;
static const char *const shop_kind_names[] = { "Equipment", "Items", "Keys", "Fairy Water" };

static const struct {
    uint8_t map;
    uint8_t dialog;
    shop_kind kind;
    const char *label;
} shops[] = {
    { TANTEGEL,   0x0e, SELLS_KEYS,    "" },
    { BRECCONARY, 0x01, SELLS_WEAPONS, "" },
    { BRECCONARY, 0x08, SELLS_ITEMS,   "" },
    { BRECCONARY, 0x0f, SELLS_FAIRY,   "" },
    { GARINHAM,   0x02, SELLS_WEAPONS, "" },
    { GARINHAM,   0x09, SELLS_ITEMS,   "" },
    { KOL,        0x00, SELLS_WEAPONS, "" },
    { KOL,        0x07, SELLS_ITEMS,   "" },
    { RIMULDAR,   0x06, SELLS_WEAPONS, "" },
    { RIMULDAR,   0x0d, SELLS_KEYS,    "" },
    { CANTLIN,    0x03, SELLS_WEAPONS, "North" },
    { CANTLIN,    0x05, SELLS_WEAPONS, "Locked" },
    { CANTLIN,    0x04, SELLS_WEAPONS, "South" },
    { CANTLIN,    0x0a, SELLS_ITEMS,   "North" },
    { CANTLIN,    0x0b, SELLS_ITEMS,   "South" },
    { CANTLIN,    0x0c, SELLS_KEYS,    "Locked" },
    { CANTLIN,    0x10, SELLS_FAIRY,   "" },
};

static const char *const music_track_names[17] = {
    "None", "Intro", "Throne Room", "Castle", "Town", "Overworld",
    "Cave 1", "Cave 2", "Cave 3", "Cave 4", "Cave 5", "Cave 6",
    "Cave 7", "Cave 8", "Battle", "Dragonlord", "Ending"
};

static const char *map_name(uint8_t map)
{
    return map < 30 ? map_info[map].name : "(unknown)";
}

static const char *chest_place(uint8_t map, uint8_t x, uint8_t y)
{
    if (map == TANTEGEL && x >= 1 && x <= 3 && y >= 13 && y <= 15)
        return "Tantegel Treasury";
    if (map == CHARLOCK_THRONE_ROOM && x >= 11 && x <= 13 && y >= 11 && y <= 13)
        return "Charlock Treasury";
    return map_name(map);
}

static const char *item_name(uint8_t item)
{
    if (item >= sizeof(item_names) / sizeof(item_names[0]))
        return "Gold";
    return item_names[item];
}

static const char *shop_item_name(uint8_t item)
{
    if (item >= sizeof(shop_item_names) / sizeof(shop_item_names[0]))
        return "(unknown)";
    return shop_item_names[item];
}

static const char *enemy_name(uint8_t e)
{
    return e < ENEMY_COUNT ? enemy_names[e] : "(unknown)";
}

static BOOL is_key_item(uint8_t item)
{
    size_t i;
    for (i = 0; i < sizeof(key_items); i++) {
        if (key_items[i] == item)
            return TRUE;
    }
    return FALSE;
}

static inline uint16_t read16(dw_rom *rom, size_t addr)
{
    return (uint16_t)(rom->content[addr] | ((uint16_t)rom->content[addr + 1] << 8));
}

static int guard_at(dw_rom *rom, uint8_t map, uint8_t x, uint8_t y)
{
    int i;
    dwr_spike_table *spike = rom->spike_table;
    for (i = 0; i < SPIKE_COUNT; i++) {
        if (spike->map[i] && spike->map[i] == map && spike->x[i] == x && spike->y[i] == y)
            return i;
    }
    return -1;
}

static BOOL is_cantlin_golem_spike(dw_rom *rom, int idx)
{
    return idx == 3 && rom->spike_table->map[3] == OVERWORLD &&
           !RANDOM_MAP(rom) && !LITE_SHUFFLE(rom) && !DEEP_SHUFFLE(rom);
}

static BOOL has_treasure_guards(dw_rom *rom)
{
    int i;
    for (i = 3; i < SPIKE_COUNT; i++) {
        if (is_cantlin_golem_spike(rom, i))
            continue;
        if (rom->spike_table->map[i] != NO_MAP)
            return TRUE;
    }
    return FALSE;
}

/* Finds an NPC with this dialog on the map; x and y (may be NULL) get its tile (low 5 bits of its 2 first bytes). */
static BOOL find_dialog_npc(dw_rom *rom, uint8_t map, uint8_t dialog, int *x, int *y)
{
    size_t tbl, p;
    const size_t bases[] = { NPC_STATIC_PTRS, NPC_MOBILE_PTRS };
    if (map < TANTEGEL || map > RIMULDAR)
        return FALSE;
    for (tbl = 0; tbl < 2; tbl++) {
        p = read16(rom, bases[tbl] + (map - TANTEGEL) * 2) - 0x8000;
        for (; p + 2 < 0x10000 && rom->content[p] != 0xff; p += 3) {
            if (rom->content[p + 2] != dialog)
                continue;
            if (!rom->content[p] && !rom->content[p + 1] && !dialog)
                continue;
            if (x) *x = rom->content[p] & 0x1f;
            if (y) *y = rom->content[p + 1] & 0x1f;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL map_has_dialog(dw_rom *rom, uint8_t map, uint8_t dialog)
{
    return find_dialog_npc(rom, map, dialog, NULL, NULL);
}

/* Finds which town currently hosts a shop dialog (handles Vendor Shuffle). */
static uint8_t find_shopkeeper_map(dw_rom *rom, uint8_t vanilla_map, uint8_t dialog)
{
    uint8_t m;
    if (map_has_dialog(rom, vanilla_map, dialog))
        return vanilla_map;
    for (m = TANTEGEL; m <= RIMULDAR; m++) {
        /* The Charlock Inn's innkeeper shares Cantlin's dialog ($14): never report a town shop there. */
        if (m == vanilla_map || m == CHARLOCK_THRONE_ROOM)
            continue;
        if (map_has_dialog(rom, m, dialog))
            return m;
    }
    return NO_MAP;
}

static int zone_at(dw_rom *rom, int cell)
{
    if (cell & 1)
        return rom->zone_layout[cell / 2] & 0x0f;
    return rom->zone_layout[cell / 2] >> 4;
}

static int map_zone(dw_rom *rom, uint8_t map)
{
    switch (map) {
        case CHARLOCK:             return rom->content[ZONE_CHARLOCK];
        case HAUKSNESS:            return rom->content[ZONE_HAUKSNESS];
        case CHARLOCK_THRONE_ROOM: return rom->content[ZONE_THRONE];
        default:
            if (map >= CHARLOCK_CAVE_1 && map < ERDRICKS_CAVE)
                return rom->content[DUNGEON_ZONES + map - CHARLOCK_CAVE_1];
            return -1;
    }
}

static void read_spell_names(dw_rom *rom, char names[SPELL_COUNT][16])
{
    size_t i, len;
    uint8_t *p = &rom->content[SPELL_NAMES];
    uint8_t *end = &rom->content[0x8000];
    for (i = 0; i < SPELL_COUNT; i++) {
        for (len = 0; p + len < end && p[len] != 0xff && len < 15; len++)
            names[i][len] = (char)p[len];
        dw2ascii((uint8_t *)names[i], len);
        names[i][len] = '\0';
        while (p < end && *p != 0xff)
            p++;
        if (p < end)
            p++;
    }
}

static void read_gold_bounds(dw_rom *rom, int *out_min, int *out_max)
{
    const uint8_t *c = &rom->content[GOLD_CODE];
    if (c[0] == 0xa9 && c[2] == 0x85 && c[3] == 0x3e && c[4] == 0xa9
            && c[6] == 0x85 && c[7] == 0x00 && c[8] == 0xa9 && c[10] == 0x85
            && c[11] == 0x01) {
        int base = c[5] | (c[9] << 8);
        *out_min = base;
        *out_max = base + c[1];
    } else {
        *out_min = 500;
        *out_max = 755;
    }
}

static void format_rotation(uint8_t mask, char *buf, size_t sz)
{
    const char *rot = (mask & 3) == 1 ? "Rot 90" : (mask & 3) == 2 ? "Rot 180" : (mask & 3) == 3 ? "Rot 270" : "";
    BOOL mv = (mask & 4) != 0;
    BOOL mh = (mask & 8) != 0;
    buf[0] = '\0';
    if (!mask) {
        snprintf(buf, sz, "Original");
        return;
    }
    if (rot[0]) snprintf(buf + strlen(buf), sz - strlen(buf), "%s", rot);
    if (mv) snprintf(buf + strlen(buf), sz - strlen(buf), "%sMirror V", buf[0] ? " + " : "");
    if (mh) snprintf(buf + strlen(buf), sz - strlen(buf), "%sMirror H", buf[0] ? " + " : "");
}

/* -------------------------------------------------------------------------
 * Dungeon Stair Pathfinder (BFS across all 16 dungeon floors)
 * ------------------------------------------------------------------------- */
#define FLOOR_COUNT    16
#define FLOOR_SIZE     32
#define FLOOR_TILES    (FLOOR_SIZE * FLOOR_SIZE)
#define TILE_COUNT     (FLOOR_COUNT * FLOOR_TILES)
#define NO_TILE        (-1)
#define ENTRANCE_COUNT 4
#define NAME_SIZE      48
#define MAX_HOPS       128
#define MAX_PATHS      512
#define MAX_NODES      4096

static const uint8_t shuf_floors[FLOOR_COUNT] = {
    CHARLOCK, CHARLOCK_THRONE_ROOM, CHARLOCK_CAVE_1, CHARLOCK_CAVE_2,
    CHARLOCK_CAVE_3, CHARLOCK_CAVE_4, CHARLOCK_CAVE_5, CHARLOCK_CAVE_6,
    MOUNTAIN_CAVE, MOUNTAIN_CAVE_2, GARINS_GRAVE_1, GARINS_GRAVE_2,
    GARINS_GRAVE_3, GARINS_GRAVE_4, ERDRICKS_CAVE, ERDRICKS_CAVE_2
};

static const struct { uint8_t warp; const char *name; } shuf_entrances[ENTRANCE_COUNT] = {
    { WARP_ERDRICKS_CAVE, "Erdrick's Cave" },
    { WARP_MOUNTAIN_CAVE, "Mountain Cave" },
    { WARP_GARINS_GRAVE,  "Garin's Grave" },
    { WARP_CHARLOCK,      "Charlock" },
};
#define CHARLOCK_ENTRANCE (ENTRANCE_COUNT - 1)

enum {
    SD_CENTER, SD_WEST, SD_EAST, SD_NORTH, SD_SOUTH,
    SD_NW, SD_NE, SD_SW, SD_SE, SD_NONE
};
static const char *const sd_names[] = {
    "Center", "West", "East", "North", "South",
    "North-West", "North-East", "South-West", "South-East"
};

typedef struct {
    int16_t cost;
    int16_t order;
    int16_t prev;
    uint8_t stair;
} walk_step;

typedef struct {
    int key;
    int16_t first, last, next;
} path_node;

typedef struct {
    uint8_t width[FLOOR_COUNT], height[FLOOR_COUNT];
    uint8_t tile[TILE_COUNT];
    int16_t area[TILE_COUNT];
    uint8_t linked[TILE_COUNT];
    dw_warp link[TILE_COUNT];
    uint8_t dir[TILE_COUNT];
    uint8_t num[TILE_COUNT];
    int start[ENTRANCE_COUNT];
    walk_step walks[ENTRANCE_COUNT][TILE_COUNT];
    int16_t list[2][TILE_COUNT];
    int16_t area_best[TILE_COUNT];
    int16_t path[MAX_PATHS][MAX_HOPS];
    int16_t path_len[MAX_PATHS];
    uint8_t path_end[MAX_PATHS];
    path_node node[MAX_NODES];
    int node_count;
} stair_model;

static int floor_of(uint8_t map)
{
    int f;
    for (f = 0; f < FLOOR_COUNT; f++) {
        if (shuf_floors[f] == map)
            return f;
    }
    return -1;
}

static int tile_index(uint8_t map, int x, int y)
{
    int f = floor_of(map);
    if (f < 0 || x < 0 || y < 0 || x >= FLOOR_SIZE || y >= FLOOR_SIZE)
        return NO_TILE;
    return f * FLOOR_TILES + x * FLOOR_SIZE + y;
}

#define TILE_FLOOR(t) ((t) / FLOOR_TILES)
#define TILE_X(t)     (((t) % FLOOR_TILES) / FLOOR_SIZE)
#define TILE_Y(t)     ((t) % FLOOR_SIZE)

static BOOL walkable_tile(uint8_t tile)
{
    return tile != DUNGEON_TILE_BLOCK && tile != DUNGEON_TILE_GWAELIN;
}

static uint8_t from_town_tile(uint8_t tile)
{
    switch (tile) {
        case TOWN_TILE_STAIRS_UP:   return DUNGEON_TILE_STAIRS_UP;
        case TOWN_TILE_STAIRS_DOWN: return DUNGEON_TILE_STAIRS_DOWN;
        case TOWN_TILE_CHEST:       return DUNGEON_TILE_CHEST;
        case TOWN_TILE_DOOR:        return DUNGEON_TILE_DOOR;
        case TOWN_TILE_GRASS:
        case TOWN_TILE_DESERT:
        case TOWN_TILE_BRICK:
        case TOWN_TILE_TREES:
        case TOWN_TILE_SWAMP:
        case TOWN_TILE_BARRIER:
        case TOWN_TILE_BRIDGE:      return DUNGEON_TILE_BRICK;
        default:                    return DUNGEON_TILE_BLOCK;
    }
}

static void load_floors(dw_rom *rom, stair_model *md)
{
    int f, x, y, k;
    for (f = 0; f < FLOOR_COUNT; f++) {
        uint8_t map = shuf_floors[f];
        dw_map_meta *meta = &rom->map.meta[map];
        BOOL town = (map == CHARLOCK || map == CHARLOCK_THRONE_ROOM);
        const uint8_t *p = &rom->content[(meta->pointer[0] | (meta->pointer[1] << 8)) & 0x7fff];
        md->width[f] = (uint8_t)MIN(meta->width + 1, FLOOR_SIZE);
        md->height[f] = (uint8_t)MIN(meta->height + 1, FLOOR_SIZE);
        for (y = 0; y < meta->height + 1; y++) {
            for (x = 0; x < meta->width + 1; x += 2, p++) {
                for (k = 0; k < 2; k++) {
                    uint8_t nibble = k ? (*p & 0x0f) : (*p >> 4);
                    if (x + k < FLOOR_SIZE && y < FLOOR_SIZE)
                        md->tile[f * FLOOR_TILES + (x + k) * FLOOR_SIZE + y] =
                            town ? from_town_tile(nibble) : (nibble & 7);
                }
            }
        }
    }
}

static void find_areas(stair_model *md)
{
    int f, x, y, t, n, nx, ny, nt, d, head, tail, areas = 0;
    const int dx[] = { 1, -1, 0, 0 }, dy[] = { 0, 0, 1, -1 };
    int16_t *q = md->list[0];
    for (t = 0; t < TILE_COUNT; t++)
        md->area[t] = -1;
    for (f = 0; f < FLOOR_COUNT; f++) {
        for (y = 0; y < md->height[f]; y++) {
            for (x = 0; x < md->width[f]; x++) {
                t = f * FLOOR_TILES + x * FLOOR_SIZE + y;
                if (md->area[t] >= 0 || !walkable_tile(md->tile[t]))
                    continue;
                n = areas++;
                md->area[t] = (int16_t)n;
                head = tail = 0;
                q[tail++] = (int16_t)t;
                while (head < tail) {
                    t = q[head++];
                    for (d = 0; d < 4; d++) {
                        nx = TILE_X(t) + dx[d];
                        ny = TILE_Y(t) + dy[d];
                        if (nx < 0 || ny < 0 || nx >= md->width[f] || ny >= md->height[f])
                            continue;
                        nt = f * FLOOR_TILES + nx * FLOOR_SIZE + ny;
                        if (md->area[nt] < 0 && walkable_tile(md->tile[nt])) {
                            md->area[nt] = (int16_t)n;
                            q[tail++] = (int16_t)nt;
                        }
                    }
                }
            }
        }
    }
}

static void link_stairs(dw_rom *rom, stair_model *md)
{
    int i, a, b;
    for (i = 0; i < WARP_COUNT; i++) {
        dw_warp *from = &rom->map.warps_from[i];
        dw_warp *to = &rom->map.warps_to[i];
        a = tile_index(from->map, from->x, from->y);
        b = tile_index(to->map, to->x, to->y);
        if (a != NO_TILE) { md->link[a] = *to; md->linked[a] = TRUE; }
        if (b != NO_TILE) { md->link[b] = *from; md->linked[b] = TRUE; }
    }
}

static void name_stairs(stair_model *md)
{
    int f, i, j, n, t, u, same, rank, sx, sy;
    double cx, cy, dx, dy, ax, ay;
    int16_t *pts = md->list[0];
    for (f = 0; f < FLOOR_COUNT; f++) {
        n = sx = sy = 0;
        for (t = f * FLOOR_TILES; t < (f + 1) * FLOOR_TILES; t++) {
            if (!md->linked[t]) continue;
            pts[n++] = (int16_t)t;
            sx += TILE_X(t);
            sy += TILE_Y(t);
        }
        for (i = same = 0; i < n; i++)
            same += floor_of(md->link[pts[i]].map) >= 0;
        if (same <= 1) {
            for (i = 0; i < n; i++)
                md->dir[pts[i]] = SD_NONE;
            continue;
        }
        cx = (double)sx / n;
        cy = (double)sy / n;
        for (i = 0; i < n; i++) {
            t = pts[i];
            dx = TILE_X(t) - cx;
            dy = TILE_Y(t) - cy;
            ax = dx < 0 ? -dx : dx;
            ay = dy < 0 ? -dy : dy;
            if (ax < 1.5 && ay < 1.5) md->dir[t] = SD_CENTER;
            else if (ax >= 2 * ay)    md->dir[t] = dx < 0 ? SD_WEST : SD_EAST;
            else if (ay >= 2 * ax)    md->dir[t] = dy < 0 ? SD_NORTH : SD_SOUTH;
            else if (dy < 0)          md->dir[t] = dx < 0 ? SD_NW : SD_NE;
            else                      md->dir[t] = dx < 0 ? SD_SW : SD_SE;
        }
        for (i = 0; i < n; i++) {
            t = pts[i];
            same = 0;
            rank = 1;
            for (j = 0; j < n; j++) {
                u = pts[j];
                if (md->dir[u] != md->dir[t]) continue;
                same++;
                if (TILE_Y(u) < TILE_Y(t) || (TILE_Y(u) == TILE_Y(t) && TILE_X(u) < TILE_X(t)))
                    rank++;
            }
            md->num[t] = (uint8_t)(same > 1 ? rank : 0);
        }
    }
}

static BOOL hidden_stair(stair_model *md, int t)
{
    return shuf_floors[TILE_FLOOR(t)] == CHARLOCK && md->linked[t]
        && floor_of(md->link[t].map) < 0;
}

static const char *stair_label(stair_model *md, int t, char *buf)
{
    const char *fl = map_name(shuf_floors[TILE_FLOOR(t)]);
    if (hidden_stair(md, t) || md->dir[t] == SD_NONE)
        snprintf(buf, NAME_SIZE, "%s", fl);
    else if (md->num[t])
        snprintf(buf, NAME_SIZE, "%s %s %d", fl, sd_names[md->dir[t]], md->num[t]);
    else
        snprintf(buf, NAME_SIZE, "%s %s", fl, sd_names[md->dir[t]]);
    return buf;
}

static int compare_tiles(const void *a, const void *b)
{
    return *(const int16_t *)a - *(const int16_t *)b;
}

static void reach(walk_step *w, int from, int to, BOOL stair, int *order,
                  int16_t *next, int *count)
{
    if (w[to].cost >= 0) return;
    w[to].cost = (int16_t)(w[from].cost + 1);
    w[to].order = (int16_t)((*order)++);
    w[to].prev = (int16_t)from;
    w[to].stair = (uint8_t)stair;
    next[(*count)++] = (int16_t)to;
}

static void walk_bfs(stair_model *md, int start, walk_step *w)
{
    int t, i, d, f, nx, ny, order = 0, count, next_count, link;
    const int dx[] = { 1, -1, 0, 0 }, dy[] = { 0, 0, 1, -1 };
    int16_t *now = md->list[0], *next = md->list[1], *swap;
    for (t = 0; t < TILE_COUNT; t++) w[t].cost = -1;
    w[start].cost = 0;
    w[start].order = (int16_t)(order++);
    w[start].prev = NO_TILE;
    w[start].stair = FALSE;
    now[0] = (int16_t)start;
    count = 1;
    while (count) {
        qsort(now, (size_t)count, sizeof(int16_t), compare_tiles);
        next_count = 0;
        for (i = 0; i < count; i++) {
            t = now[i];
            f = TILE_FLOOR(t);
            for (d = 0; d < 4; d++) {
                nx = TILE_X(t) + dx[d];
                ny = TILE_Y(t) + dy[d];
                if (nx < 0 || ny < 0 || nx >= md->width[f] || ny >= md->height[f])
                    continue;
                if (walkable_tile(md->tile[f * FLOOR_TILES + nx * FLOOR_SIZE + ny]))
                    reach(w, t, f * FLOOR_TILES + nx * FLOOR_SIZE + ny, FALSE, &order, next, &next_count);
            }
            if (md->linked[t]) {
                link = tile_index(md->link[t].map, md->link[t].x, md->link[t].y);
                if (link != NO_TILE)
                    reach(w, t, link, TRUE, &order, next, &next_count);
            }
        }
        swap = now; now = next; next = swap;
        count = next_count;
    }
}

static int stairs_to(walk_step *w, int t, int16_t *hops)
{
    int n = 0, i;
    int16_t tmp;
    for (; w[t].prev != NO_TILE; t = w[t].prev) {
        if (w[t].stair && n < MAX_HOPS)
            hops[n++] = w[t].prev;
    }
    for (i = 0; i < n / 2; i++) {
        tmp = hops[i]; hops[i] = hops[n - 1 - i]; hops[n - 1 - i] = tmp;
    }
    return n;
}

static int path_child(stair_model *md, int parent, int key)
{
    int c;
    for (c = md->node[parent].first; c >= 0; c = md->node[c].next) {
        if (md->node[c].key == key)
            return c;
    }
    if (md->node_count >= MAX_NODES)
        return parent;
    c = md->node_count++;
    md->node[c].key = key;
    md->node[c].first = md->node[c].last = md->node[c].next = -1;
    if (md->node[parent].last >= 0)
        md->node[md->node[parent].last].next = (int16_t)c;
    else
        md->node[parent].first = (int16_t)c;
    md->node[parent].last = (int16_t)c;
    return c;
}

static void emit_tree_node_json(sbuf *sb, stair_model *md, int c)
{
    char buf[NAME_SIZE];
    int child;
    BOOL first = TRUE;
    sb_puts(sb, "{");
    if (md->node[c].key >= 0) {
        int t = md->node[c].key;
        stair_label(md, t, buf);
        sb_puts(sb, "\"kind\":\"stair\",\"label\":");
        sb_jstr(sb, buf);
        sb_printf(sb, ",\"map\":%d,\"x\":%d,\"y\":%d,\"toMap\":%d,\"toX\":%d,\"toY\":%d",
                  shuf_floors[TILE_FLOOR(t)], TILE_X(t), TILE_Y(t),
                  md->link[t].map, md->link[t].x, md->link[t].y);
    } else {
        int m = -1 - md->node[c].key;
        sb_puts(sb, "\"kind\":\"floor\",\"label\":");
        sb_jstr(sb, map_name((uint8_t)m));
        sb_printf(sb, ",\"map\":%d", m);
    }
    if (md->node[c].first >= 0) {
        sb_puts(sb, ",\"children\":[");
        for (child = md->node[c].first; child >= 0; child = md->node[child].next) {
            if (!first) sb_putc(sb, ',');
            first = FALSE;
            emit_tree_node_json(sb, md, child);
        }
        sb_putc(sb, ']');
    }
    sb_putc(sb, '}');
}

static void find_princess_tile(dw_rom *rom, uint8_t *out_map, uint8_t *out_x, uint8_t *out_y)
{
    uint8_t m = (uint8_t)rom->princess_map;
    dw_map_meta *meta;
    int x, y;
    *out_map = m;
    *out_x = cap_princess_x;
    *out_y = cap_princess_y;
    if (m < 2 || m >= 30)
        return;
    meta = &rom->map.meta[m];
    for (y = 0; y <= meta->height; y++) {
        for (x = 0; x <= meta->width; x++) {
            if (get_dungeon_tile(rom, (dw_map_index)m, (uint8_t)x, (uint8_t)y) == DUNGEON_TILE_GWAELIN) {
                *out_x = (uint8_t)x;
                *out_y = (uint8_t)y;
                return;
            }
        }
    }
}

static void emit_stairs_json(sbuf *sb, dw_rom *rom)
{
    stair_model *md = calloc(1, sizeof(stair_model));
    int e, i, j, k, t, best, n, h;
    int16_t hops[MAX_HOPS];
    char lbl[NAME_SIZE];

    sb_printf(sb, "\"stairs\":{\"shuffled\":%s", STAIR_SHUFFLE(rom) ? "true" : "false");
    if (!md) {
        sb_puts(sb, ",\"keyPaths\":[],\"trees\":[]}");
        return;
    }

    load_floors(rom, md);
    find_areas(md);
    link_stairs(rom, md);
    name_stairs(md);

    for (e = 0; e < ENTRANCE_COUNT; e++) {
        dw_warp *to = &rom->map.warps_to[shuf_entrances[e].warp];
        md->start[e] = tile_index(to->map, to->x, to->y);
        if (md->start[e] != NO_TILE)
            walk_bfs(md, md->start[e], md->walks[e]);
        else {
            for (t = 0; t < TILE_COUNT; t++) md->walks[e][t].cost = -1;
        }
    }

    /* Key item + Princess (if in shuffled dungeons) + Dragonlord paths */
    sb_puts(sb, ",\"keyPaths\":[");
    {
        struct { const char *label; int item_id; int tile; } targets[CHEST_COUNT + 2];
        int tcount = 0;
        BOOL first_kp = TRUE;

        for (k = 0; k < (int)sizeof(key_items); k++) {
            for (i = 0; i < CHEST_COUNT; i++) {
                t = tile_index(rom->chests[i].map, rom->chests[i].x, rom->chests[i].y);
                if (rom->chests[i].item == key_items[k] && t != NO_TILE) {
                    targets[tcount].label = item_name(key_items[k]);
                    targets[tcount].item_id = key_items[k];
                    targets[tcount].tile = t;
                    tcount++;
                }
            }
        }
        /* Princess Gwaelin if in one of the shuffled dungeons */
        if (floor_of((uint8_t)rom->princess_map) >= 0) {
            uint8_t pm, px, py;
            int pt = NO_TILE, d;
            const int dx[4] = {0, 1, 0, -1}, dy[4] = {1, 0, -1, 0};
            find_princess_tile(rom, &pm, &px, &py);
            for (d = 0; d < 4; d++) {
                int cand = tile_index(pm, (int)px + dx[d], (int)py + dy[d]);
                if (cand != NO_TILE && walkable_tile(md->tile[cand])) {
                    pt = cand;
                    break;
                }
            }
            if (pt == NO_TILE)
                pt = tile_index(rom->spike_table->map[1], rom->spike_table->x[1], rom->spike_table->y[1]);
            if (pt != NO_TILE) {
                targets[tcount].label = "Princess Gwaelin";
                targets[tcount].item_id = -2;
                targets[tcount].tile = pt;
                tcount++;
            }
        }
        /* Dragonlord (throne room) */
        if (!FREE_CHARLOCK(rom)) {
            int dlt = tile_index(CHARLOCK_THRONE_ROOM, 10, 29);
            if (dlt != NO_TILE) {
                targets[tcount].label = cap_dl_disguised ? "Charlock Throne (DL Hint)" : "Dragonlord";
                targets[tcount].item_id = -1;
                targets[tcount].tile = dlt;
                tcount++;
            }
        }

        for (i = 0; i < tcount; i++) {
            int cand[2], nc = 0, c;
            t = targets[i].tile;
            best = -1;
            for (e = 0; e < CHARLOCK_ENTRANCE; e++) {
                if (md->walks[e][t].cost >= 0 && (best < 0 || md->walks[e][t].cost < md->walks[best][t].cost))
                    best = e;
            }
            if (best >= 0) cand[nc++] = best;
            if (md->walks[CHARLOCK_ENTRANCE][t].cost >= 0 &&
                (best < 0 || md->walks[CHARLOCK_ENTRANCE][t].cost < md->walks[best][t].cost))
                cand[nc++] = CHARLOCK_ENTRANCE;

            for (c = 0; c < nc; c++) {
                e = cand[c];
                n = stairs_to(md->walks[e], t, hops);
                if (!first_kp) sb_putc(sb, ',');
                first_kp = FALSE;
                sb_puts(sb, "{\"label\":");
                sb_jstr(sb, targets[i].label);
                sb_printf(sb, ",\"itemId\":%d,\"entrance\":", targets[i].item_id);
                sb_jstr(sb, shuf_entrances[e].name);
                sb_printf(sb, ",\"entranceWarp\":%d,\"steps\":%d,\"targetMap\":%d,\"targetMapName\":",
                          shuf_entrances[e].warp, md->walks[e][t].cost, shuf_floors[TILE_FLOOR(t)]);
                sb_jstr(sb, map_name(shuf_floors[TILE_FLOOR(t)]));
                sb_printf(sb, ",\"targetX\":%d,\"targetY\":%d,\"hops\":[", TILE_X(t), TILE_Y(t));
                for (h = 0; h < n; h++) {
                    int ht = hops[h];
                    stair_label(md, ht, lbl);
                    if (h) sb_putc(sb, ',');
                    sb_puts(sb, "{\"label\":");
                    sb_jstr(sb, lbl);
                    sb_printf(sb, ",\"map\":%d,\"x\":%d,\"y\":%d,\"toMap\":%d,\"toX\":%d,\"toY\":%d}",
                              shuf_floors[TILE_FLOOR(ht)], TILE_X(ht), TILE_Y(ht),
                              md->link[ht].map, md->link[ht].x, md->link[ht].y);
                }
                sb_puts(sb, "]}");
            }
        }
    }
    sb_puts(sb, "],\"trees\":[");

    /* Route trees from each of the 4 entrances */
    for (e = 0; e < ENTRANCE_COUNT; e++) {
        walk_step *w = md->walks[e];
        int16_t *by_order = md->list[0], *areas = md->list[1];
        int cnt = 0, area_count = 0, paths = 0, node, child;
        BOOL first_child = TRUE;

        if (e) sb_putc(sb, ',');
        sb_puts(sb, "{\"entrance\":");
        sb_jstr(sb, shuf_entrances[e].name);
        sb_printf(sb, ",\"warp\":%d,\"startMap\":%d,\"startMapName\":",
                  shuf_entrances[e].warp,
                  md->start[e] != NO_TILE ? shuf_floors[TILE_FLOOR(md->start[e])] : 0);
        sb_jstr(sb, md->start[e] != NO_TILE ? map_name(shuf_floors[TILE_FLOOR(md->start[e])]) : "?");
        sb_puts(sb, ",\"children\":[");

        if (md->start[e] != NO_TILE) {
            for (t = 0; t < TILE_COUNT; t++) {
                md->area_best[t] = NO_TILE;
                if (w[t].cost >= 0) {
                    by_order[w[t].order] = (int16_t)t;
                    cnt++;
                }
            }
            for (i = 0; i < cnt; i++) {
                int a;
                t = by_order[i];
                if (!w[t].stair) continue;
                a = md->area[t];
                if (a < 0) continue;
                if (md->area_best[a] == NO_TILE)
                    areas[area_count++] = (int16_t)a;
                else if (w[t].cost >= w[md->area_best[a]].cost)
                    continue;
                md->area_best[a] = (int16_t)t;
            }
            for (i = 0; i < area_count && paths < MAX_PATHS; i++) {
                if (areas[i] == md->area[md->start[e]]) continue;
                t = md->area_best[areas[i]];
                md->path_len[paths] = (int16_t)stairs_to(w, t, md->path[paths]);
                md->path_end[paths++] = shuf_floors[TILE_FLOOR(t)];
            }
            if (!paths) {
                md->path_len[paths] = 0;
                md->path_end[paths++] = shuf_floors[TILE_FLOOR(md->start[e])];
            }
            md->node_count = 1;
            md->node[0].first = md->node[0].last = md->node[0].next = -1;
            for (i = 0; i < paths; i++) {
                BOOL longer = FALSE;
                for (j = 0; j < paths && !longer; j++) {
                    if (md->path_len[j] <= md->path_len[i]) continue;
                    for (k = 0; k < md->path_len[i]; k++) {
                        if (md->path[j][k] != md->path[i][k]) break;
                    }
                    longer = (k == md->path_len[i] && k > 0);
                }
                if (longer) continue;
                node = 0;
                for (k = 0; k < md->path_len[i]; k++)
                    node = path_child(md, node, md->path[i][k]);
                path_child(md, node, -1 - md->path_end[i]);
            }
            for (child = md->node[0].first; child >= 0; child = md->node[child].next) {
                if (!first_child) sb_putc(sb, ',');
                first_child = FALSE;
                emit_tree_node_json(sb, md, child);
            }
        }
        sb_puts(sb, "]}");
    }
    sb_puts(sb, "]}");
    free(md);
}

/* -------------------------------------------------------------------------
 * Flags serialization (every flag with typed vs rolled detection)
 * ------------------------------------------------------------------------- */
/* The music set that was loaded, with "Random: " when Theme Music Random picked it. */
static void theme_music_label(char *out, size_t size)
{
    snprintf(out, size, "%s%s", dwr_get_theme_music() == 2 ? "Random: " : "", custom_music_theme_name());
}

static void emit_flag(sbuf *sb, BOOL *first, const char *tab, const char *name,
                      const char *value, BOOL on, BOOL rolled)
{
    if (!*first) sb_putc(sb, ',');
    *first = FALSE;
    sb_puts(sb, "{\"tab\":");
    sb_jstr(sb, tab);
    sb_puts(sb, ",\"name\":");
    sb_jstr(sb, name);
    sb_puts(sb, ",\"value\":");
    sb_jstr(sb, value);
    sb_printf(sb, ",\"on\":%s,\"rolled\":%s}", on ? "true" : "false", rolled ? "true" : "false");
}

static void emit_tri(sbuf *sb, BOOL *first, dw_rom *rom, const char *tab,
                     const char *name, uint8_t byte, uint8_t bit, BOOL is_tri)
{
    BOOL maybe = is_tri && ((cap_typed_flags[byte] & (2u << bit)) != 0);
    BOOL on = (rom->flags[byte] & (1u << bit)) != 0;
    if (maybe && byte == 13) {
        if (bit == 0) on = has_treasure_guards(rom);
        else {
            int i;
            on = FALSE;
            for (i = 0; i < 17; i++) if (cap_sales[i].present) { on = TRUE; break; }
        }
    }
    emit_flag(sb, first, tab, name, on ? "On" : "Off", on, maybe);
}

static void emit_juef_tri(sbuf *sb, BOOL *first, const char *tab, const char *name,
                          uint8_t typed_val, uint8_t rolled_val)
{
    BOOL on = rolled_val != 0;
    BOOL rolled = (typed_val == 2);
    emit_flag(sb, first, tab, name, on ? "On" : "Off", on, rolled);
}

static void emit_flags_json(sbuf *sb, dw_rom *rom)
{
    BOOL first = TRUE;
    const uint8_t *t = cap_typed_flags;
    static const char *const runmech_names[] = {"Vanilla", "DW2 (2/3)", "DW4 (50/50/75/100%)", "Safer Vanilla (4th=100%)", "Costs XP"};
    static const char *const crit_names[] = {"Never (0%)", "Vanilla (1/32)", "Double (1/16)", "Always (100%)", "Random", "AG/256"};
    static const char *const enc_names[] = {"Default", "Low", "Medium", "High"};
    static const char *const flute_names[] = {"Golem", "All but DL2", "All"};
    static const char *const build_names[] = {"Original", "Free Selection", "Free Selection Unified", "Free Selection Plus"};
    static const char *const gold_names[] = {"500-755 G", "5-20 G", "120 G", "Random (1-2000 G)", "560-815 G"};
    static const char *const shuf_price_names[] = {"Off", "Shuffled", "Random (1-255 G)"};
    static const char *const bonk_names[] = {"Off", "1 HP", "2 HP", "20 HP", "Instakill", "Random (0-80 HP)", "Current HP / 2"};
    static const char *const sale_chance_names[] = {"50%", "12.5%", "25%", "75%"};
    static const char *const size_names[] = {"Normal", "Small", "Very Small"};
    static const char *const rbl_names[] = {"Normal", "Easy", "Strict", "Very Strict"};
    static const char *const map_shuf_names[] = {"Off", "Lite", "Deep"};

    sb_puts(sb, "\"flags\":[");

    /* Gameplay */
    emit_tri(sb, &first, rom, "Gameplay", "Shuffle Chests & Searches", 0, 6, TRUE);
    emit_tri(sb, &first, rom, "Gameplay", "Random Chest Locations", 0, 4, TRUE);
    emit_tri(sb, &first, rom, "Gameplay", "Random Growth", 0, 2, TRUE);
    emit_tri(sb, &first, rom, "Gameplay", "Random Spell Learning", 1, 6, TRUE);
    emit_tri(sb, &first, rom, "Gameplay", "Random Weapon Shops", 1, 4, TRUE);
    emit_tri(sb, &first, rom, "Gameplay", "Random Weapon Prices", 1, 2, TRUE);
    emit_tri(sb, &first, rom, "Gameplay", "Random XP Requirements", 1, 0, TRUE);
    emit_tri(sb, &first, rom, "Gameplay", "Heal/Hurt Before \"More\"", 2, 6, TRUE);
    emit_tri(sb, &first, rom, "Gameplay", "Stair Shuffle", 2, 2, TRUE);
    emit_juef_tri(sb, &first, "Gameplay", "Random Spell Costs", t[23] & 3, RANDOM_SPELL_COSTS(rom));
    emit_flag(sb, &first, "Gameplay", "Randomize Flute Music", RANDOMIZE_FLUTE_MUSIC(rom) ? "On" : "Off", RANDOMIZE_FLUTE_MUSIC(rom) != 0, FALSE);
    {
        uint8_t tv = (t[24] & 0x1c) >> 2, rv = BUILD_OPTIONS(rom);
        emit_flag(sb, &first, "Gameplay", "Build Options", rv < 4 ? build_names[rv] : "?", rv != 0, tv == 4);
    }

    /* Map */
    emit_tri(sb, &first, rom, "Map", "Generated Map", 0, 0, TRUE);
    if (RANDOM_MAP(rom)) {
        uint8_t b = BIOME(rom);
        BOOL b_rolled = (t[25] == BIOME_RANDOM) || ((t[2] & 0x22) == 0x22 && !t[25]);
        emit_flag(sb, &first, "Map", "Biome", b < BIOME_COUNT ? dwr_biome_names[b] : "?", TRUE, b_rolled);
        {
            uint8_t tv = (t[13] & 0xc0) >> 6, rv = (rom->flags[13] & 0xc0) >> 6;
            emit_flag(sb, &first, "Map", "Generated Size", rv < 3 ? size_names[rv] : "?", rv != 0, tv == 3);
        }
    } else {
        emit_flag(sb, &first, "Map", "Zelda II Map", Z2_MAP(rom) ? "On" : "Off", Z2_MAP(rom) != 0, FALSE);
        {
            uint8_t ms = MAP_SHUFFLE(rom);
            emit_flag(sb, &first, "Map", "Map Shuffle", ms < 3 ? map_shuf_names[ms] : "?", ms != 0, FALSE);
        }
        emit_flag(sb, &first, "Map", "Lock Tantegel", LOCK_TANTEGEL(rom) ? "On" : "Off", LOCK_TANTEGEL(rom) != 0, FALSE);
    }
    emit_juef_tri(sb, &first, "Map", "Masked Overworld Locations", (t[24] & 0x60) >> 5, MASK_OW_LOCATIONS(rom));
    emit_juef_tri(sb, &first, "Map", "Random Town Entrances", t[24] & 3, RANDOM_TOWN_ENTRANCES(rom));
    emit_flag(sb, &first, "Map", "Hints", HINTS(rom) ? "Corrected" : "Vanilla", HINTS(rom) != 0, FALSE);

    /* Features & QoL */
    emit_tri(sb, &first, rom, "Features", "Menu Wrap", 3, 6, TRUE);
    emit_tri(sb, &first, rom, "Features", "Death Necklace", 3, 4, TRUE);
    emit_tri(sb, &first, rom, "Features", "Torches in Battle", 3, 2, TRUE);
    emit_tri(sb, &first, rom, "Features", "Repel in Dungeons", 4, 6, TRUE);
    emit_tri(sb, &first, rom, "Features", "Permanent Repel", 4, 4, TRUE);
    emit_tri(sb, &first, rom, "Features", "Permanent Torch", 4, 2, TRUE);
    emit_tri(sb, &first, rom, "Features", "Alternate Running Algorithm", 4, 0, TRUE);
    {
        uint8_t tv = (t[21] & 0xe0) >> 5, rv = DWX_RUN_MECHANICS(rom);
        emit_flag(sb, &first, "Features", "Run Mechanics", rv < 5 ? runmech_names[rv] : "?", rv != 0, tv == 7);
    }
    emit_tri(sb, &first, rom, "Features", "Run Bank", 11, 2, TRUE);
    if (RUN_BANK(rom)) {
        char rb[48];
        int cap = RUN_BANK_CAP(rom) ? MIN(RUN_BANK_CAP(rom), 99) : 9;
        int lv = RUN_BANK_LEVEL(rom);
        snprintf(rb, sizeof(rb), "Cap %d, %s", cap, lv < 4 ? rbl_names[lv] : "?");
        emit_flag(sb, &first, "Features", "Run Bank Config", rb, TRUE, FALSE);
    }
    emit_flag(sb, &first, "Features", "Safe Start", SAFE_START(rom) ? "On" : "Off", SAFE_START(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Key & Herb Counter", KEY_HERB_COUNTER(rom) ? "On" : "Off", KEY_HERB_COUNTER(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Quick Spell", QUICK_SPELL(rom) ? (QUICK_SPELL_SWAP(rom) ? "On (Swapped)" : "On") : "Off", QUICK_SPELL(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Fast Hills", FAST_HILLS(rom) ? "On" : "Off", FAST_HILLS(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Encounter Rate", enc_names[ENCOUNTER_RATE(rom) & 3], ENCOUNTER_RATE(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Auto Return", AUTO_RETURN(rom) ? "On" : "Off", AUTO_RETURN(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Responsive Controls", RESPONSIVE_CONTROLS(rom) ? "On" : "Off", RESPONSIVE_CONTROLS(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Auto Stairs", AUTO_STAIRS(rom) ? "On" : "Off", AUTO_STAIRS(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Auto Doors", AUTO_DOORS(rom) ? "On" : "Off", AUTO_DOORS(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Bigger Radiant", BIGGER_RADIANT(rom) ? "On" : "Off", BIGGER_RADIANT(rom) != 0, FALSE);
    emit_flag(sb, &first, "Features", "Torch and Fairy Water Crits", rom->torch_crits ? "On" : "Off", rom->torch_crits != 0, FALSE);
    emit_flag(sb, &first, "Features", "DL2 Damage Box", rom->dl2_box_placed ? "On" : "Off", rom->dl2_box_placed != 0, FALSE);
    emit_flag(sb, &first, "Features", "Princess Coordinates", rom->pc_placed ? "On" : "Off", rom->pc_placed != 0, FALSE);
    emit_flag(sb, &first, "Features", "X Search Spot", rom->x_spot_placed ? "On" : "Off", rom->x_spot_placed != 0, FALSE);
    emit_flag(sb, &first, "Features", "NPC Guillotine", NPC_GUILLOTINE(rom) ? "On" : "Off", NPC_GUILLOTINE(rom) != 0, FALSE);

    /* Monsters */
    emit_tri(sb, &first, rom, "Monsters", "Random Monster Abilities", 5, 6, TRUE);
    emit_tri(sb, &first, rom, "Monsters", "Random Monster Zones", 5, 4, TRUE);
    emit_tri(sb, &first, rom, "Monsters", "Random Monster Stats", 5, 2, TRUE);
    emit_tri(sb, &first, rom, "Monsters", "Random Monster XP & Gold", 5, 0, TRUE);
    emit_tri(sb, &first, rom, "Monsters", "Make Random Stats Consistent", 6, 6, TRUE);
    emit_tri(sb, &first, rom, "Monsters", "Scared Metal Slimes", 6, 4, TRUE);
    emit_tri(sb, &first, rom, "Monsters", "Scaled Metal Slime XP", 6, 2, TRUE);
    emit_juef_tri(sb, &first, "Monsters", "Normalized Monster XP/Gold", (t[22] & 6) >> 1, NORMALIZED_XP_GOLD(rom));

    /* Shortcuts & Speed */
    emit_tri(sb, &first, rom, "Shortcuts", "Instant Text", 7, 6, TRUE);
    emit_tri(sb, &first, rom, "Shortcuts", "Speed Hacks", 7, 4, TRUE);
    {
        const char *lv = VERY_FAST_XP(rom) ? "Very Fast (50%)" : FAST_XP(rom) ? "Fast (75%)" : "Normal";
        emit_flag(sb, &first, "Shortcuts", "Leveling Speed", lv, (FAST_XP(rom) | VERY_FAST_XP(rom)) != 0, FALSE);
    }
    emit_tri(sb, &first, rom, "Shortcuts", "Open Charlock", 7, 2, TRUE);
    emit_tri(sb, &first, rom, "Shortcuts", "Short Charlock", 7, 0, TRUE);
    emit_tri(sb, &first, rom, "Shortcuts", "Easy Charlock", 10, 6, TRUE);
    emit_flag(sb, &first, "Shortcuts", "Free Charlock", FREE_CHARLOCK(rom) ? "On" : "Off", FREE_CHARLOCK(rom) != 0, FALSE);
    emit_tri(sb, &first, rom, "Shortcuts", "Don't Require Magic Keys", 8, 6, TRUE);
    emit_tri(sb, &first, rom, "Shortcuts", "Summer Sale", 13, 2, TRUE);
    {
        uint8_t sc = SUMMER_SALE_CHANCE(rom) & 3;
        emit_flag(sb, &first, "Shortcuts", "Summer Sale Chance", sale_chance_names[sc], sc != 0, FALSE);
    }
    emit_tri(sb, &first, rom, "Shortcuts", "Cursed Princess", 8, 2, TRUE);
    emit_tri(sb, &first, rom, "Shortcuts", "Three's Company", 8, 0, TRUE);
    emit_juef_tri(sb, &first, "Shortcuts", "Charlock Inn", (t[15] & 0xc0) >> 6, INN_IN_CHARLOCK(rom));
    emit_juef_tri(sb, &first, "Shortcuts", "Return Escapes", (t[19] & 0xc0) >> 6, RETURN_ESCAPES(rom));
    emit_juef_tri(sb, &first, "Shortcuts", "Return to Town", (t[23] & 0xc0) >> 6, RETURN_TO_ZOOM(rom));
    emit_juef_tri(sb, &first, "Shortcuts", "Warp Whistle", (t[19] & 0x30) >> 4, WARP_WHISTLE(rom));
    emit_juef_tri(sb, &first, "Shortcuts", "Level-Up Refill", (t[19] & 0x0c) >> 2, LEVELUP_REFILL(rom));
    emit_juef_tri(sb, &first, "Shortcuts", "Unbreakable Keys", (t[20] & 0x0c) >> 2, UNBREAKABLE_KEYS(rom));
    emit_juef_tri(sb, &first, "Shortcuts", "Ascetic King", t[20] & 3, ASCETIC_KING(rom));
    emit_flag(sb, &first, "Shortcuts", "Level 1 Radiant", LEVEL_1_RADIANT(rom) ? "On" : "Off", LEVEL_1_RADIANT(rom) != 0, FALSE);
    emit_flag(sb, &first, "Shortcuts", "Level 1 Repel", LEVEL_1_REPEL(rom) ? "On" : "Off", LEVEL_1_REPEL(rom) != 0, FALSE);
    emit_flag(sb, &first, "Shortcuts", "Fast Flute", FAST_FLUTE(rom) ? "On" : "Off", FAST_FLUTE(rom) != 0, FALSE);
    emit_flag(sb, &first, "Shortcuts", "Unguarded Overworld Search Spot", UNGUARDED_OW_SEARCHSPOT(rom) ? "On" : "Off", UNGUARDED_OW_SEARCHSPOT(rom) != 0, FALSE);

    /* Challenge & Remix */
    emit_tri(sb, &first, rom, "Challenge", "No Hurtmore", 9, 6, TRUE);
    emit_tri(sb, &first, rom, "Challenge", "No Numbers", 9, 4, TRUE);
    emit_tri(sb, &first, rom, "Challenge", "Invisible Hero", 9, 2, TRUE);
    emit_tri(sb, &first, rom, "Challenge", "Invisible NPCs", 9, 0, TRUE);
    emit_tri(sb, &first, rom, "Challenge", "Treasure Guards", 13, 0, TRUE);
    emit_tri(sb, &first, rom, "Challenge", "Big Swamp", 10, 0, TRUE);
    emit_tri(sb, &first, rom, "Challenge", "Randomly Rotate/Mirror Dungeons", 10, 2, TRUE);
    emit_tri(sb, &first, rom, "Challenge", "No Armor in Charlock", 10, 4, TRUE);
    emit_tri(sb, &first, rom, "Challenge", "No Sword in Charlock", 27, 6, TRUE);
    emit_juef_tri(sb, &first, "Challenge", "Only Healmore", (t[15] & 0x30) >> 4, ONLY_HEALMORE(rom));
    emit_juef_tri(sb, &first, "Challenge", "Hurtmore Doors", (t[23] & 0x30) >> 4, HURTMORE_DOORS(rom));
    emit_juef_tri(sb, &first, "Challenge", "Disguised Dragonlord", (t[16] & 0x0c) >> 2, DISGUISED_DRAGONLORD(rom));
    emit_juef_tri(sb, &first, "Challenge", "Radish Finish", (t[20] & 0xc0) >> 6, RADISH_FINISH(rom));
    emit_juef_tri(sb, &first, "Challenge", "Random Princess Location", t[21] & 3, RANDOM_PRINCESS_LOC(rom));
    emit_juef_tri(sb, &first, "Challenge", "Vendor Shuffle", (t[16] & 0xc0) >> 6, SHUFFLE_VENDORS(rom));
    emit_juef_tri(sb, &first, "Challenge", "Magic Herbs", t[16] & 3, MAGIC_HERBS(rom));
    emit_juef_tri(sb, &first, "Challenge", "Discard Flute", (t[18] & 0x18) >> 3, DISCARDABLE_FLUTE(rom));
    emit_juef_tri(sb, &first, "Challenge", "Random Key Carry", t[19] & 3, MAX_KEYS(rom));
    emit_juef_tri(sb, &first, "Challenge", "Random Herb Carry", (t[23] & 0x0c) >> 2, MAX_HERBS(rom));
    {
        uint8_t tv = (t[15] & 0x0c) >> 2, rv = SHUFFLE_INN_PRICES(rom);
        emit_flag(sb, &first, "Challenge", "Inn Prices", rv < 3 ? shuf_price_names[rv] : "?", rv != 0, tv == 3);
    }
    {
        uint8_t tv = t[15] & 3, rv = SHUFFLE_KEY_PRICES(rom);
        emit_flag(sb, &first, "Challenge", "Key Prices", rv < 3 ? shuf_price_names[rv] : "?", rv != 0, tv == 3);
    }
    {
        uint8_t tv = (t[17] & 0x70) >> 4, rv = CRIT_CHANCE(rom);
        emit_flag(sb, &first, "Challenge", "Crit Chance", rv < 6 ? crit_names[rv] : "?", rv != 1, tv == 6);
    }
    emit_juef_tri(sb, &first, "Challenge", "DL1 Crits", (t[17] & 0x0c) >> 2, CRIT_DL1(rom));
    emit_juef_tri(sb, &first, "Challenge", "DL2 Crits", t[17] & 3, CRIT_DL2(rom));
    {
        uint8_t tv = (t[18] & 0xe0) >> 5, rv = DAMAGE_BONKS(rom);
        char bbuf[40];
        const char *bval = rv < 7 ? bonk_names[rv] : "?";
        if (rv == 5 && cap_bonk_damage >= 0) {
            snprintf(bbuf, sizeof(bbuf), "Random (%d HP)", cap_bonk_damage);
            bval = bbuf;
        }
        emit_flag(sb, &first, "Challenge", "Bonk Damage", bval, rv != 0, tv == 7);
    }
    {
        uint8_t tv = (t[18] & 0x06) >> 1, rv = FORMIDABLE_FLUTE(rom);
        emit_flag(sb, &first, "Challenge", "Flute Is For", rv < 3 ? flute_names[rv] : "?", rv != 0, tv == 3);
    }
    {
        uint8_t tv = (t[21] & 0x1c) >> 2, rv = CHEST_GOLD_AMOUNT(rom);
        emit_flag(sb, &first, "Challenge", "Gold Chest Contents", rv < 5 ? gold_names[rv] : "?", rv != 0, tv == 5);
    }

    /* Cosmetic & Audio */
    emit_tri(sb, &first, rom, "Cosmetic", "Modern Spell Names", 11, 6, TRUE);
    emit_flag(sb, &first, "Cosmetic", "Custom Spell Names", CUSTOM_SPELLS(rom) ? "On" : "Off", CUSTOM_SPELLS(rom) != 0, FALSE);
    emit_tri(sb, &first, rom, "Cosmetic", "Noir Mode", 11, 4, TRUE);
    {
        const char *th = dwr_get_theme();
        emit_flag(sb, &first, "Cosmetic", "Theme", th, strcmp(th, "Classic") != 0, dwr_theme_is_random());
    }
    {
        BOOL theme_mus = !DISABLE_MUSIC(rom) && custom_music_is_theme() && cap_custom_music_count > 0;
        char label[48];
        theme_music_label(label, sizeof label);
        BOOL rolled = dwr_get_theme_music() == 2 && !DISABLE_MUSIC(rom);
        if (rolled && !theme_mus) {   /* Random picked Classic, or its set was left out for lack of room */
            const char *pick = custom_music_random_theme(rom->seed);
            snprintf(label, sizeof label, strcmp(pick, "Classic") ? "Random: %s (left out, no room)" : "Random: %s", pick);
        }
        emit_flag(sb, &first, "Cosmetic", "Theme Music", theme_mus || rolled ? label : "Off",
                  theme_mus || (rolled && !strstr(label, "left out")),
                  rolled || (dwr_get_theme_music() == 1 && theme_mus && dwr_theme_is_random()));   /* On follows a rolled theme */
    }
    emit_flag(sb, &first, "Cosmetic", "Show Death Counter", DEATH_COUNTER(rom) ? "On" : "Off", DEATH_COUNTER(rom) != 0, FALSE);
    emit_flag(sb, &first, "Cosmetic", "Randomize Music", RANDOMIZE_MUSIC(rom) ? "On" : "Off", RANDOMIZE_MUSIC(rom) != 0, FALSE);
    emit_flag(sb, &first, "Cosmetic", "Disable Music", DISABLE_MUSIC(rom) ? "On" : "Off", DISABLE_MUSIC(rom) != 0, FALSE);
    emit_flag(sb, &first, "Cosmetic", "Don't Mute Jingles", DONT_MUTE_JINGLES(rom) ? "On" : "Off", DONT_MUTE_JINGLES(rom) != 0, FALSE);
    {
        BOOL user_pack = !DISABLE_MUSIC(rom) && !custom_music_is_theme() && cap_custom_music_count > 0;
        emit_flag(sb, &first, "Cosmetic", "Custom Music Pack", user_pack ? "On" : "Off", user_pack, FALSE);
    }
    emit_flag(sb, &first, "Cosmetic", "Disable Spell Flashing", NO_SCREEN_FLASH(rom) ? "On" : "Off", NO_SCREEN_FLASH(rom) != 0, FALSE);
    emit_flag(sb, &first, "Cosmetic", "Disable Red Flashes", NO_RED_FLASH(rom) ? "On" : "Off", NO_RED_FLASH(rom) != 0, FALSE);
    emit_flag(sb, &first, "Cosmetic", "Disable Screen Shake", NO_SCREEN_SHAKE(rom) ? "On" : "Off", NO_SCREEN_SHAKE(rom) != 0, FALSE);
    emit_flag(sb, &first, "Cosmetic", "Disable Cursor Blink", DISABLE_CURSOR_BLINK(rom) ? "On" : "Off", DISABLE_CURSOR_BLINK(rom) != 0, FALSE);
    emit_flag(sb, &first, "Cosmetic", "Skip Original Credits", SKIP_VANILLA_CREDITS(rom) ? "On" : "Off", SKIP_VANILLA_CREDITS(rom) != 0, FALSE);

    sb_putc(sb, ']');
}

/* -------------------------------------------------------------------------
 * Dungeon & town floor map export (maps 2..29) + pixel graphics slices
 * ------------------------------------------------------------------------- */
static void emit_floors_json(sbuf *sb, dw_rom *rom)
{
    int m, x, y, w;
    BOOL first_m = TRUE;
    uint8_t tiles[32 * 32];
    char rotbuf[32];

    sb_puts(sb, "\"floors\":[");
    for (m = 2; m < 30; m++) {
        dw_map_meta *meta = &rom->map.meta[m];
        int mw = meta->width + 1;
        int mh = meta->height + 1;
        BOOL is_town = (m <= SOUTHERN_SHRINE);
        BOOL has_roof = (m >= TANTEGEL_BASEMENT);
        const uint8_t *p = &rom->content[(meta->pointer[0] | (meta->pointer[1] << 8)) & 0x7fff];
        BOOL first_w = TRUE;

        if (mw > 32) mw = 32;
        if (mh > 32) mh = 32;
        for (y = 0; y < mh; y++) {
            for (x = 0; x < mw; x++) {
                size_t off = (size_t)y * (size_t)(meta->width + 1) + (size_t)x;
                uint8_t byte = p[off / 2];
                uint8_t nib = (off & 1) ? (byte & 0x0f) : (byte >> 4);
                tiles[y * mw + x] = has_roof ? (nib & 7) : nib;
            }
        }
        format_rotation(cap_rotations[m], rotbuf, sizeof(rotbuf));

        if (!first_m) sb_putc(sb, ',');
        first_m = FALSE;
        sb_printf(sb, "{\"map\":%d,\"name\":", m);
        sb_jstr(sb, map_info[m].name);
        sb_printf(sb, ",\"isDungeon\":%s,\"isTownTiles\":%s,\"width\":%d,\"height\":%d,\"zone\":%d,\"rotMask\":%d,\"rotLabel\":",
                  map_info[m].is_dungeon ? "true" : "false",
                  is_town ? "true" : "false",
                  mw, mh, map_zone(rom, (uint8_t)m), cap_rotations[m]);
        sb_jstr(sb, rotbuf);
        sb_puts(sb, ",\"tiles\":");
        sb_b64(sb, tiles, (size_t)(mw * mh));
        sb_puts(sb, ",\"warps\":[");
        for (w = 0; w < WARP_COUNT; w++) {
            dw_warp *wf = &rom->map.warps_from[w];
            dw_warp *wt = &rom->map.warps_to[w];
            if (wf->map == m && wt->map != NO_MAP) {
                if (!first_w) sb_putc(sb, ',');
                first_w = FALSE;
                sb_printf(sb, "{\"id\":%d,\"x\":%d,\"y\":%d,\"toMap\":%d,\"toX\":%d,\"toY\":%d,\"toName\":",
                          w, wf->x, wf->y, wt->map, wt->x, wt->y);
                sb_jstr(sb, map_name(wt->map));
                sb_putc(sb, '}');
            }
            if (wt->map == m && wf->map != NO_MAP && !(wf->map == m && wf->x == wt->x && wf->y == wt->y)) {
                if (!first_w) sb_putc(sb, ',');
                first_w = FALSE;
                sb_printf(sb, "{\"id\":%d,\"x\":%d,\"y\":%d,\"toMap\":%d,\"toX\":%d,\"toY\":%d,\"toName\":",
                          w, wt->x, wt->y, wf->map, wf->x, wf->y);
                sb_jstr(sb, map_name(wf->map));
                sb_putc(sb, '}');
            }
        }
        sb_puts(sb, "]}");
    }
    sb_putc(sb, ']');
}

static void emit_gfx_json(sbuf *sb, dw_rom *rom)
{
    uint8_t nib_packed[120 * 60];
    int x, y, e;
    uint16_t meta_addr = read16(rom, 0xf5b3);
    size_t meta_off = (meta_addr >= 0xc000 && meta_addr <= 0x10000 - 40 * 5) ? (size_t)meta_addr : 0xf5b5;
    uint16_t raw_spr = read16(rom, 0x4016);
    size_t spr_tbl = (raw_spr >= 0x8000 && (size_t)(raw_spr - 0x8000) + 39 * 2 <= 0x4000)
        ? (size_t)(0x4000 + raw_spr - 0x8000) : 0x4000;
    uint16_t raw_pal = read16(rom, 0x1a2a);
    size_t pal_tbl = (raw_pal >= 0x8000 && (size_t)(raw_pal - 0x8000) + 39 * 12 <= 0x10000)
        ? (size_t)(raw_pal - 0x8000) : 0;

    /* Decode directly from the ROM's RLE-encoded map so vertical bridges (0x0d) and Z2 maps match the NES. */
    {
        const uint8_t *rle_bank = rom->map.z2_bank7 ? &rom->expansion[(7 - 3) * 0x4000] : rom->content;
        const size_t ptr_off = rom->map.z2_bank7 ? (Z2_BANK7_PTRS - 0x8000) : 0x2653;

        for (y = 0; y < 120; y++) {
            uint16_t row_ptr = (uint16_t)(rle_bank[ptr_off + (size_t)(2 * y)] |
                                          ((uint16_t)rle_bank[ptr_off + (size_t)(2 * y) + 1] << 8));
            size_t a = row_ptr >= 0x8000 ? (size_t)(row_ptr - 0x8000) : 0x4000;
            uint8_t row[120];
            x = 0;
            while (x < 120 && a < 0x4000) {
                uint8_t b = rle_bank[a++];
                int n = (b & 15) + 1;
                uint8_t t = b >> 4;
                while (n-- > 0 && x < 120)
                    row[x++] = t;
            }
            while (x < 120) row[x++] = 0;
            for (x = 0; x < 120; x += 2) {
                nib_packed[y * 60 + x / 2] = (uint8_t)((row[x] << 4) | (row[x + 1] & 0x0f));
            }
        }
    }

    sb_puts(sb, "\"gfx\":{\"owNibbles\":");
    sb_b64(sb, nib_packed, sizeof(nib_packed));

    sb_puts(sb, ",\"owPal\":[");
    for (x = 0; x < 12; x++) {
        if (x) sb_putc(sb, ',');
        sb_printf(sb, "%d", rom->content[0x1a46 + x]);
    }
    sb_puts(sb, "],\"owLook\":[");
    for (x = 0; x < 16; x++) {
        if (x) sb_putc(sb, ',');
        sb_printf(sb, "%d", rom->content[0x19e3 + x]);
    }
    /* Floor art: town/dungeon nibble -> metatile lookups ($9A00, $9A10) and background palettes. */
    sb_puts(sb, "],\"tnLook\":[");
    for (x = 0; x < 16; x++) sb_printf(sb, x ? ",%d" : "%d", rom->content[0x1a00 + x]);
    sb_puts(sb, "],\"dnLook\":[");
    for (x = 0; x < 8; x++) sb_printf(sb, x ? ",%d" : "%d", rom->content[0x1a10 + x]);
    sb_puts(sb, "],\"tnPal\":[");
    for (x = 0; x < 12; x++) sb_printf(sb, x ? ",%d" : "%d", rom->content[0x1a56 + x]);
    sb_puts(sb, "],\"dnPal\":[");
    for (x = 0; x < 12; x++) sb_printf(sb, x ? ",%d" : "%d", rom->content[0x1a66 + x]);
    sb_puts(sb, "],\"owMeta\":");
    sb_b64(sb, &rom->content[meta_off], 40 * 5);

    sb_puts(sb, ",\"owChr\":");
    sb_b64(sb, &rom->content[0x11000], 0x1000);

    sb_puts(sb, ",\"monPal\":");
    sb_b64(sb, &rom->content[pal_tbl], 39 * 12);

    sb_puts(sb, ",\"monChr\":");
    sb_b64(sb, &rom->content[0x13000], 0x1000);

    /* Decoded OAM sprite lists for enemies 0..38 (including Dragonlord 1) */
    sb_puts(sb, ",\"monSprites\":[");
    for (e = 0; e < 39; e++) {
        uint16_t p = read16(rom, (size_t)spr_tbl + (size_t)(2 * e));
        int mirror = (p & 0x8000) ? 1 : 0;
        size_t off = (size_t)(0x4000 + (p & 0x7fff));
        int cnt = 0;
        if (e) sb_putc(sb, ',');
        sb_printf(sb, "{\"m\":%d,\"s\":[", mirror);
        while (off + 2 < 0x8000 && rom->content[off] != 0 && cnt < 64) {
            if (cnt) sb_putc(sb, ',');
            sb_printf(sb, "%d,%d,%d", rom->content[off], rom->content[off + 1], rom->content[off + 2]);
            off += 3;
            cnt++;
        }
        sb_puts(sb, "]}");
    }
    sb_puts(sb, "]}");
}

/* -------------------------------------------------------------------------
 * Main JSON generator
 * ------------------------------------------------------------------------- */
char *dwr_spoiler_json(dw_rom *rom, uint64_t crc)
{
    sbuf sb;
    char spells[SPELL_COUNT][16];
    int gold_min = 500, gold_max = 755;
    int bonus, max_keys_v, max_herbs_v;
    uint8_t crit_mask;
    int i, j, k;
    size_t m;

    sb_init(&sb);
    if (sb.oom)
        return NULL;

    read_spell_names(rom, spells);
    read_gold_bounds(rom, &gold_min, &gold_max);
    bonus = (rom->content[BUILD_BONUS] == 0x69) ? rom->content[BUILD_BONUS + 1] : 3;
    max_keys_v = MAX_KEYS(rom) ? rom->content[0xd80e] : 6;
    max_herbs_v = MAX_HERBS(rom) ? rom->content[0xd6fa] : 6;
    crit_mask = rom->content[0xe625];

    sb_putc(&sb, '{');

    /* 1. Meta */
    {
        const char *map_mode = RANDOM_MAP(rom) ? "Generated"
            : Z2_MAP(rom) ? "Zelda II"
            : MAP_SHUFFLE(rom) ? "Vanilla (shuffle)" : "Vanilla";
        const char *map_size = !RANDOM_MAP(rom) ? "Normal"
            : VERY_SMALL_MAP(rom) ? "Very Small" : SMALL_MAP(rom) ? "Small" : "Normal";
        const char *map_shuf = LITE_SHUFFLE(rom) ? "Lite" : DEEP_SHUFFLE(rom) ? "Deep" : "Off";
        const char *biome_name = (RANDOM_MAP(rom) && BIOME(rom) < BIOME_COUNT) ? dwr_biome_names[BIOME(rom)] : "";
        char seed_str[32], crc_str[24];
        snprintf(seed_str, sizeof(seed_str), "%"PRIu64, rom->seed);
        snprintf(crc_str, sizeof(crc_str), "%016"PRIX64, crc);

        sb_puts(&sb, "\"meta\":{");
        sb_puts(&sb, "\"version\":"); sb_jstr(&sb, VERSION);
        sb_puts(&sb, ",\"seed\":"); sb_jstr(&sb, seed_str);
        sb_puts(&sb, ",\"flags\":"); sb_jstr(&sb, (const char *)rom->flags_encoded);
        sb_puts(&sb, ",\"checksum\":"); sb_jstr(&sb, crc_str);
        sb_printf(&sb, ",\"titleChecksumShown\":%s,\"apMode\":%s,\"apSlot\":",
                  dwr_title_checksum_left_out() ? "false" : "true",
                  dwr_ap_enabled() ? "true" : "false");
        sb_jstr(&sb, dwr_ap_slot_name());
        sb_puts(&sb, ",\"mapMode\":"); sb_jstr(&sb, map_mode);
        sb_puts(&sb, ",\"biome\":"); sb_jstr(&sb, biome_name);
        sb_puts(&sb, ",\"mapSize\":"); sb_jstr(&sb, map_size);
        sb_puts(&sb, ",\"mapShuffle\":"); sb_jstr(&sb, map_shuf);
        sb_printf(&sb, ",\"lockTantegel\":%s,\"maskedOW\":%s,\"winterTheme\":%s,\"noirMode\":%s,\"verticalBridges\":%s,\"scaledSlimes\":%s",
                  LOCK_TANTEGEL(rom) ? "true" : "false",
                  MASK_OW_LOCATIONS(rom) ? "true" : "false",
                  strcmp(dwr_get_theme(), "Winter") == 0 ? "true" : "false",
                  NOIR_MODE(rom) ? "true" : "false",
                  rom->map.vertical_bridges ? "true" : "false",
                  SCALED_SLIMES(rom) ? "true" : "false");
        /* The byte the ROM's town/palace background probe tests: bit 0 towns, bit 1 palaces. */
        sb_printf(&sb, ",\"townBg\":%d", rom->map.town_bg_enable_addr ? rom->content[rom->map.town_bg_enable_addr] : 0);
        /* Road metatile subpalette: the byte after the 4 $7A tiles (DW3 and DW4 move it to 3, themes.c). */
        sb_printf(&sb, ",\"roadPal\":%d", rom->map.has_roads && rom->map.vbridge_entry_addr ? rom->content[rom->map.vbridge_entry_addr + 9] : 0);
        if (rom->map.vbridge_entry_addr) {
            const uint8_t *vb = &rom->content[rom->map.vbridge_entry_addr];
            sb_printf(&sb, ",\"vbridgeTiles\":[%d,%d,%d,%d]", vb[0], vb[1], vb[2], vb[3]);
            /* Subpalettes of the 4 town background entries (road, grass, forest, desert) the ROM draws from. */
            if (rom->map.has_roads)
                sb_printf(&sb, ",\"townBgPal\":[%d,%d,%d,%d]", vb[14], vb[19], vb[24], vb[29]);
        }
        sb_printf(&sb, ",\"goldMin\":%d,\"goldMax\":%d", gold_min, gold_max);
        sb_printf(&sb, ",\"buildMode\":%d,\"buildBonus\":%d", BUILD_OPTIONS(rom), bonus);
        sb_printf(&sb, ",\"maxKeys\":%d,\"maxHerbs\":%d", max_keys_v, max_herbs_v);
        sb_printf(&sb, ",\"critMode\":%d,\"critMask\":%d,\"critDl1\":%s,\"critDl2\":%s",
                  CRIT_CHANCE(rom), crit_mask,
                  CRIT_DL1(rom) ? "true" : "false", CRIT_DL2(rom) ? "true" : "false");
        /* the byte the ROM runs: torch_crits() writes clc there when no far slot was left */
        sb_printf(&sb, ",\"torchCrits\":%s",
                  rom->torch_crits ? "true" : "false");
        sb_printf(&sb, ",\"fluteScope\":%d,\"runMechanics\":%d,\"altRunning\":%s",
                  FORMIDABLE_FLUTE(rom), DWX_RUN_MECHANICS(rom),
                  /* chaos_running only installs when Run Mechanics is Vanilla (0) */
                  !DWX_RUN_MECHANICS(rom) && (ALTERNATE_RUNNING(rom) || RANDOM_ENEMY_STATS(rom)) ? "true" : "false");
        sb_printf(&sb, ",\"runBank\":%s,\"runBankCap\":%d,\"runBankLevel\":%d",
                  RUN_BANK(rom) ? "true" : "false",
                  RUN_BANK_CAP(rom) ? MIN(RUN_BANK_CAP(rom), 99) : 9, RUN_BANK_LEVEL(rom));
        sb_printf(&sb, ",\"encounterRate\":%d,\"levelingSpeed\":%d,\"damageBonks\":%d,\"bonkDamage\":%d",
                  ENCOUNTER_RATE(rom), VERY_FAST_XP(rom) ? 2 : FAST_XP(rom) ? 1 : 0, DAMAGE_BONKS(rom), cap_bonk_damage);
        sb_printf(&sb, ",\"deathNecklace\":%s,\"repelInDungeons\":%s,\"permanentRepel\":%s",
                  DEATH_NECKLACE(rom) ? "true" : "false",
                  REPEL_IN_DUNGEONS(rom) ? "true" : "false",
                  PERMANENT_REPEL(rom) ? "true" : "false");
        sb_printf(&sb, ",\"noKeys\":%s,\"unbreakableKeys\":%s,\"hurtmoreDoors\":%s",
                  NO_KEYS(rom) ? "true" : "false",
                  UNBREAKABLE_KEYS(rom) ? "true" : "false",
                  HURTMORE_DOORS(rom) ? "true" : "false");
        sb_printf(&sb, ",\"freeCharlock\":%s,\"easyCharlock\":%s,\"shortCharlock\":%s,\"openCharlock\":%s",
                  FREE_CHARLOCK(rom) ? "true" : "false",
                  EASY_CHARLOCK(rom) ? "true" : "false",
                  SHORT_CHARLOCK(rom) ? "true" : "false",
                  OPEN_CHARLOCK(rom) ? "true" : "false");
        sb_printf(&sb, ",\"stairShuffle\":%s,\"rotateDungeons\":%s",
                  STAIR_SHUFFLE(rom) ? "true" : "false",
                  ROTATE_DUNGEONS(rom) ? "true" : "false");
        sb_printf(&sb, ",\"returnPoint\":{\"map\":%d,\"x\":%d,\"y\":%d}",
                  cap_ret_set ? cap_ret_map : rom->map.return_point->map,
                  cap_ret_set ? cap_ret_x : rom->map.return_point->x,
                  cap_ret_set ? cap_ret_y : rom->map.return_point->y);
        sb_printf(&sb, ",\"rainbowDrop\":{\"map\":%d,\"x\":%d,\"y\":%d}",
                  rom->map.rainbow_drop->map, rom->map.rainbow_drop->x, rom->map.rainbow_drop->y);
        sb_printf(&sb, ",\"rainbowBridge\":{\"map\":%d,\"x\":%d,\"y\":%d}",
                  rom->map.rainbow_bridge->map, rom->map.rainbow_bridge->x, rom->map.rainbow_bridge->y);
        sb_puts(&sb, "},");
    }

    /* 2. Flags */
    emit_flags_json(&sb, rom);
    sb_putc(&sb, ',');

    /* 3. Key Items Summary (omitted in Archipelago mode, where items come from the multiworld) */
    sb_puts(&sb, "\"keyItems\":[");
    if (!dwr_ap_enabled()) {
        BOOL first_k = TRUE;
        for (k = 0; k < (int)sizeof(key_items); k++) {
            uint8_t ki = key_items[k];
            BOOL found = FALSE;
            if (ki == GWAELINS_LOVE)
                continue;   /* never in a chest or search spot: Gwaelin gives it (Cursed Princess) or nobody does */
            for (i = 0; i < CHEST_COUNT; i++) {
                if (rom->chests[i].item != ki) continue;
                int g = guard_at(rom, rom->chests[i].map, rom->chests[i].x, rom->chests[i].y);
                int ge = g >= 0 ? rom->spike_table->monster[g] : -1;
                if (!first_k) sb_putc(&sb, ',');
                first_k = FALSE;
                sb_printf(&sb, "{\"itemId\":%d,\"item\":", ki);
                sb_jstr(&sb, item_name(ki));
                sb_printf(&sb, ",\"found\":true,\"kind\":\"chest\",\"map\":%d,\"mapName\":", rom->chests[i].map);
                sb_jstr(&sb, map_name(rom->chests[i].map));
                sb_puts(&sb, ",\"place\":");
                sb_jstr(&sb, chest_place(rom->chests[i].map, rom->chests[i].x, rom->chests[i].y));
                sb_printf(&sb, ",\"x\":%d,\"y\":%d,\"guardId\":%d,\"guard\":",
                          rom->chests[i].x, rom->chests[i].y, ge);
                sb_jstr(&sb, ge >= 0 ? enemy_name((uint8_t)ge) : "");
                sb_putc(&sb, '}');
                found = TRUE;
            }
            for (i = 0; i < SEARCH_COUNT; i++) {
                if (rom->search_table->item[i] != ki) continue;
                uint8_t sm = rom->search_table->map[i];
                uint8_t sx = rom->search_table->x[i], sy = rom->search_table->y[i];
                int g = guard_at(rom, sm, sx, sy);
                int ge = g >= 0 ? rom->spike_table->monster[g] : -1;
                if (!first_k) sb_putc(&sb, ',');
                first_k = FALSE;
                sb_printf(&sb, "{\"itemId\":%d,\"item\":", ki);
                sb_jstr(&sb, item_name(ki));
                sb_printf(&sb, ",\"found\":true,\"kind\":\"search\",\"map\":%d,\"mapName\":", sm);
                sb_jstr(&sb, map_name(sm));
                sb_puts(&sb, ",\"place\":");
                sb_jstr(&sb, map_name(sm));
                sb_printf(&sb, ",\"x\":%d,\"y\":%d,\"guardId\":%d,\"guard\":", sx, sy, ge);
                sb_jstr(&sb, ge >= 0 ? enemy_name((uint8_t)ge) : "");
                sb_putc(&sb, '}');
                found = TRUE;
            }
            if (!found) {
                if (!first_k) sb_putc(&sb, ',');
                first_k = FALSE;
                sb_printf(&sb, "{\"itemId\":%d,\"item\":", ki);
                sb_jstr(&sb, item_name(ki));
                sb_puts(&sb, ",\"found\":false,\"kind\":\"\",\"map\":0,\"mapName\":\"\",\"place\":\"\",\"x\":0,\"y\":0,\"guardId\":-1,\"guard\":\"\"}");
            }
        }
    }
    sb_puts(&sb, "],");

    /* 4. All 31 Chests (sorted by map_order, then y, then x) */
    sb_puts(&sb, "\"chests\":[");
    {
        BOOL first_c = TRUE;
        for (m = 0; m < sizeof(map_order); m++) {
            uint8_t map = map_order[m];
            int order[CHEST_COUNT], cnt = 0;
            for (i = 0; i < CHEST_COUNT; i++) {
                if (rom->chests[i].map == map)
                    order[cnt++] = i;
            }
            for (i = 1; i < cnt; i++) {
                for (j = i; j > 0; j--) {
                    dw_chest *a = &rom->chests[order[j - 1]];
                    dw_chest *b = &rom->chests[order[j]];
                    if (a->y < b->y || (a->y == b->y && a->x <= b->x)) break;
                    int tmp = order[j]; order[j] = order[j - 1]; order[j - 1] = tmp;
                }
            }
            for (i = 0; i < cnt; i++) {
                dw_chest *c = &rom->chests[order[i]];
                int g = guard_at(rom, c->map, c->x, c->y);
                int ge = g >= 0 ? rom->spike_table->monster[g] : -1;
                const char *ap_txt = dwr_ap_loc_text(order[i]);
                const char *cname = dwr_ap_enabled() ? (ap_txt[0] ? ap_txt : "Archipelago Check") : item_name(c->item);
                BOOL ckey = dwr_ap_enabled() ? FALSE : is_key_item(c->item);
                if (!first_c) sb_putc(&sb, ',');
                first_c = FALSE;
                sb_printf(&sb, "{\"idx\":%d,\"map\":%d,\"mapName\":", order[i], c->map);
                sb_jstr(&sb, map_name(c->map));
                sb_puts(&sb, ",\"place\":");
                sb_jstr(&sb, chest_place(c->map, c->x, c->y));
                sb_printf(&sb, ",\"x\":%d,\"y\":%d,\"itemId\":%d,\"item\":",
                          c->x, c->y, dwr_ap_enabled() ? 0 : c->item);
                sb_jstr(&sb, cname);
                sb_printf(&sb, ",\"isKey\":%s,\"guardId\":%d,\"guard\":",
                          ckey ? "true" : "false", ge);
                sb_jstr(&sb, ge >= 0 ? enemy_name((uint8_t)ge) : "");
                sb_putc(&sb, '}');
            }
        }
    }
    sb_puts(&sb, "],");

    /* 5. Search Spots */
    sb_puts(&sb, "\"searches\":[");
    for (i = 0; i < SEARCH_COUNT; i++) {
        uint8_t sm = rom->search_table->map[i];
        uint8_t sx = rom->search_table->x[i], sy = rom->search_table->y[i];
        uint8_t it = rom->search_table->item[i];
        const char *ap_txt = dwr_ap_loc_text(CHEST_COUNT + i);
        const char *sname = dwr_ap_enabled() ? (ap_txt[0] ? ap_txt : "Archipelago Check") : (it ? item_name(it) : "Nothing");
        BOOL skey = dwr_ap_enabled() ? FALSE : is_key_item(it);
        int g = guard_at(rom, sm, sx, sy);
        int ge = g >= 0 ? rom->spike_table->monster[g] : -1;
        char thint[96] = "";
        if (sm == OVERWORLD) {
            if (!dwr_ap_enabled() && !it) {
                snprintf(thint, sizeof(thint), "Empty (Cantlin hint says \"Thou must go fight!\")");
            } else {
                int dx = (int)sx - (int)rom->map.warps_from[WARP_TANTEGEL].x;
                int dy = (int)sy - (int)rom->map.warps_from[WARP_TANTEGEL].y;
                if (!dx || !dy)   /* as the Cantlin text: only the direction that has a distance */
                    snprintf(thint, sizeof(thint), "%d %s of Tantegel", dx ? ABS(dx) : ABS(dy),
                             dx ? (dx < 0 ? "west" : "east") : (dy < 0 ? "north" : "south"));
                else
                    snprintf(thint, sizeof(thint), "%d %s, %d %s of Tantegel",
                             ABS(dy), dy < 0 ? "north" : "south",
                             ABS(dx), dx < 0 ? "west" : "east");
            }
        }
        if (i) sb_putc(&sb, ',');
        sb_printf(&sb, "{\"idx\":%d,\"map\":%d,\"mapName\":", i, sm);
        sb_jstr(&sb, map_name(sm));
        sb_printf(&sb, ",\"x\":%d,\"y\":%d,\"itemId\":%d,\"item\":", sx, sy, dwr_ap_enabled() ? 1 : it);
        sb_jstr(&sb, sname);
        sb_printf(&sb, ",\"isKey\":%s,\"guardId\":%d,\"guard\":",
                  skey ? "true" : "false", ge);
        sb_jstr(&sb, ge >= 0 ? enemy_name((uint8_t)ge) : "");
        sb_puts(&sb, ",\"tokenHint\":");
        sb_jstr(&sb, thint);
        sb_putc(&sb, '}');
    }
    sb_puts(&sb, "],");

    /* 6. Places & Rafts */
    sb_puts(&sb, "\"places\":[");
    for (i = 0; i < (int)LOCATION_COUNT; i++) {
        dw_warp *wf = &rom->map.warps_from[locations[i].warp];
        dw_warp *wt = &rom->map.warps_to[locations[i].warp];
        int parent = -1;
        const char *orig_name = NULL;
        for (j = 0; j < (int)LOCATION_COUNT; j++) {
            if (rom->map.warps_to[locations[j].warp].map == wf->map) {
                parent = locations[j].warp;
                break;
            }
        }
        if (wf->map == OVERWORLD) {
            if (Z2_MAP(rom)) orig_name = map_z2_place_name(wf->x, wf->y);
            else if (!RANDOM_MAP(rom)) orig_name = map_vanilla_place_name(wf->x, wf->y);
        }
        if (i) sb_putc(&sb, ',');
        sb_printf(&sb, "{\"warp\":%d,\"name\":", locations[i].warp);
        sb_jstr(&sb, locations[i].name);
        sb_printf(&sb, ",\"fromMap\":%d,\"fromMapName\":", wf->map);
        sb_jstr(&sb, map_name(wf->map));
        sb_printf(&sb, ",\"x\":%d,\"y\":%d,\"toMap\":%d,\"toMapName\":", wf->x, wf->y, wt->map);
        sb_jstr(&sb, map_name(wt->map));
        sb_printf(&sb, ",\"toX\":%d,\"toY\":%d,\"facing\":%d,\"parentWarp\":%d,\"origName\":",
                  wt->x, wt->y, rom->map.warp_facing[locations[i].warp], parent);
        sb_jstr(&sb, orig_name ? orig_name : "");
        sb_putc(&sb, '}');
    }
    sb_puts(&sb, "],\"rafts\":[");
    if (RAFT_BIOME(rom)) {
        static const dw_warp_index docks[4] = {WARP_RAFT_1_OUT, WARP_RAFT_1_BACK, WARP_RAFT_2_OUT, WARP_RAFT_2_BACK};
        static const char *const dnames[4] = {"Raft 1 Dock A", "Raft 1 Dock B", "Raft 2 Dock A", "Raft 2 Dock B"};
        for (i = 0; i < 4; i++) {
            dw_warp *wf = &rom->map.warps_from[docks[i]];
            dw_warp *wt = &rom->map.warps_to[docks[i]];
            if (i) sb_putc(&sb, ',');
            sb_puts(&sb, "{\"name\":");
            sb_jstr(&sb, dnames[i]);
            sb_printf(&sb, ",\"pair\":%d,\"x\":%d,\"y\":%d,\"toX\":%d,\"toY\":%d}",
                      (i / 2) + 1, wf->x, wf->y, wt->x, wt->y);
        }
    }
    sb_puts(&sb, "],");

    /* 7. Town Entrances */
    sb_puts(&sb, "\"townEntrances\":[");
    {
        static const struct { uint8_t warp; uint8_t map; uint8_t vx; uint8_t vy; uint8_t vdir; } towns[6] = {
            { WARP_GARINHAM,   GARINHAM,    0, 14, DIR_RIGHT },
            { WARP_KOL,        KOL,        19, 23, DIR_UP },
            { WARP_BRECCONARY, BRECCONARY,  0, 15, DIR_RIGHT },
            { WARP_RIMULDAR,   RIMULDAR,   29, 14, DIR_LEFT },
            { WARP_HAUKSNESS,  HAUKSNESS,   0, 10, DIR_RIGHT },
            { WARP_CANTLIN,    CANTLIN,    15,  0, DIR_DOWN },
        };
        static const char *const dir_names[4] = {"Up", "Right", "Down", "Left"};
        for (i = 0; i < 6; i++) {
            dw_warp *wt = &rom->map.warps_to[towns[i].warp];
            uint8_t fd = rom->map.warp_facing[towns[i].warp] & 3;
            BOOL van = (wt->x == towns[i].vx && wt->y == towns[i].vy && fd == towns[i].vdir);
            if (i) sb_putc(&sb, ',');
            sb_printf(&sb, "{\"map\":%d,\"name\":", towns[i].map);
            sb_jstr(&sb, map_name(towns[i].map));
            sb_printf(&sb, ",\"x\":%d,\"y\":%d,\"facing\":", wt->x, wt->y);
            sb_jstr(&sb, dir_names[fd]);
            sb_printf(&sb, ",\"isVanilla\":%s}", van ? "true" : "false");
        }
    }
    sb_puts(&sb, "],");

    /* 8. Shops */
    sb_puts(&sb, "\"shops\":[");
    for (i = 0; i < (int)(sizeof(shops) / sizeof(shops[0])); i++) {
        uint8_t cur_map = find_shopkeeper_map(rom, shops[i].map, shops[i].dialog);
        BOOL present = (cur_map != NO_MAP);
        uint8_t report_map = present ? cur_map : shops[i].map;
        if (i) sb_putc(&sb, ',');
        sb_printf(&sb, "{\"map\":%d,\"mapName\":", report_map);
        sb_jstr(&sb, map_name(report_map));
        sb_printf(&sb, ",\"origMap\":%d,\"origMapName\":", shops[i].map);
        sb_jstr(&sb, map_name(shops[i].map));
        sb_printf(&sb, ",\"dialog\":%d,\"kind\":", shops[i].dialog);
        sb_jstr(&sb, shop_kind_names[shops[i].kind]);
        sb_puts(&sb, ",\"label\":");
        sb_jstr(&sb, (cap_vendor_count > 0 || report_map != shops[i].map) ? "" : shops[i].label);
        sb_printf(&sb, ",\"present\":%s,\"items\":[", present ? "true" : "false");
        if (present) {
            if (shops[i].kind == SELLS_KEYS) {
                int pr = rom->content[KEY_PRICES + shops[i].dialog - SHOP_KEYS];
                sb_printf(&sb, "{\"id\":%d,\"name\":\"Magic Key\",\"price\":%d,\"origPrice\":%d,\"salePct\":0}",
                          SHOP_MAGIC_KEY, pr, pr);
            } else if (shops[i].kind == SELLS_FAIRY) {
                int pr = rom->weapon_prices[PRICE_FAIRY];
                sb_printf(&sb, "{\"id\":%d,\"name\":\"Fairy Water\",\"price\":%d,\"origPrice\":%d,\"salePct\":0}",
                          PRICE_FAIRY, pr, pr);
            } else {
                uint8_t *it = rom->weapon_shops;
                uint8_t *shop_end = &rom->content[0x4000];
                int idx = 0;
                BOOL first_it = TRUE;
                while (idx < shops[i].dialog && it < shop_end) {
                    if (*it == SHOP_END) idx++;
                    it++;
                }
                for (; it < shop_end && *it != SHOP_END; it++) {
                    uint8_t id = *it;
                    int pr = id < 24 ? rom->weapon_prices[id] : 0;
                    int orig = pr;
                    int pct = 0;
                    if (id < 17 && cap_sales[id].present && cap_sales[id].orig > 0) {
                        orig = cap_sales[id].orig;
                        pct = (int)(((orig - pr) * 100 + orig / 2) / orig);
                    }
                    if (!first_it) sb_putc(&sb, ',');
                    first_it = FALSE;
                    sb_printf(&sb, "{\"id\":%d,\"name\":", id);
                    sb_jstr(&sb, shop_item_name(id));
                    sb_printf(&sb, ",\"price\":%d,\"origPrice\":%d,\"salePct\":%d}", pr, orig, pct);
                }
            }
        }
        sb_puts(&sb, "]}");
    }
    sb_puts(&sb, "],");

    /* 9. Inns */
    sb_puts(&sb, "\"inns\":[");
    {
        int ix = 0, iy = 0;
        static const struct { uint8_t map; uint8_t van; } inn_list[5] = {
            { KOL, 20 }, { BRECCONARY, 6 }, { GARINHAM, 25 }, { CANTLIN, 100 }, { RIMULDAR, 55 }
        };
        for (i = 0; i < 5; i++) {
            /* Innkeeper dialogs are $11-$15 in INN_PRICES order. The Disguised Dragonlord can take one's place. */
            uint8_t cur_map = find_shopkeeper_map(rom, inn_list[i].map, (uint8_t)(SHOP_INN + i));
            uint8_t report_map = cur_map != NO_MAP ? cur_map : inn_list[i].map;
            if (i) sb_putc(&sb, ',');
            sb_printf(&sb, "{\"map\":%d,\"name\":", report_map);
            sb_jstr(&sb, map_name(report_map));
            sb_printf(&sb, ",\"price\":%d,\"vanilla\":%d,\"present\":%s}", rom->content[INN_PRICES + i],
                      inn_list[i].van, cur_map != NO_MAP ? "true" : "false");
        }
        /* Only when the innkeeper is still there: the Disguised Dragonlord can take its place (dialog $70). */
        if (INN_IN_CHARLOCK(rom) && find_dialog_npc(rom, CHARLOCK_THRONE_ROOM, (uint8_t)(SHOP_INN + 3), &ix, &iy)) {
            sb_printf(&sb, ",{\"map\":%d,\"name\":\"Charlock (%d, %d)\",\"price\":%d,\"vanilla\":100,\"inCharlock\":true}",
                      CHARLOCK_THRONE_ROOM, ix, iy, rom->content[INN_PRICES + 3]);
        }
    }
    sb_puts(&sb, "],");

    /* 10. Key Prices & Resale */
    sb_puts(&sb, "\"keys\":{\"prices\":[");
    {
        static const struct { uint8_t map; uint8_t van; } key_list[3] = {
            { CANTLIN, 98 }, { RIMULDAR, 53 }, { TANTEGEL, 85 }
        };
        for (i = 0; i < 3; i++) {
            uint8_t cur_map = find_shopkeeper_map(rom, key_list[i].map, (uint8_t)(SHOP_KEYS + i));
            uint8_t report_map = cur_map != NO_MAP ? cur_map : key_list[i].map;
            if (i) sb_putc(&sb, ',');
            sb_printf(&sb, "{\"map\":%d,\"name\":", report_map);
            sb_jstr(&sb, map_name(report_map));
            sb_printf(&sb, ",\"price\":%d,\"vanilla\":%d,\"present\":%s}", rom->content[KEY_PRICES + i],
                      key_list[i].van, cur_map != NO_MAP ? "true" : "false");
        }
    }
    sb_printf(&sb, "],\"resale\":%d},", rom->content[KEY_RESALE_ADDR] / 2);

    /* 11. Shuffled Vendors */
    sb_puts(&sb, "\"vendors\":[");
    for (i = 0; i < cap_vendor_count; i++) {
        vendor_rec *v = &cap_vendors[i];
        if (i) sb_putc(&sb, ',');
        sb_printf(&sb, "{\"toMap\":%d,\"toMapName\":", v->to_map);
        sb_jstr(&sb, map_name(v->to_map));
        sb_printf(&sb, ",\"toX\":%d,\"toY\":%d,\"fromMap\":%d,\"fromMapName\":",
                  v->to_x, v->to_y, v->from_map);
        sb_jstr(&sb, map_name(v->from_map));
        sb_printf(&sb, ",\"fromX\":%d,\"fromY\":%d,\"dialog\":%d,\"kind\":",
                  v->from_x, v->from_y, v->dialog);
        sb_jstr(&sb, v->kind);
        sb_printf(&sb, ",\"isDragonlord\":%s}", v->is_dl ? "true" : "false");
    }
    sb_puts(&sb, "],");

    /* 12. Summer Sale */
    sb_puts(&sb, "\"sales\":[");
    {
        BOOL first_s = TRUE;
        for (i = 0; i < 17; i++) {
            if (!cap_sales[i].present) continue;
            int pct = cap_sales[i].orig > 0
                ? (int)(((cap_sales[i].orig - cap_sales[i].sale) * 100 + cap_sales[i].orig / 2) / cap_sales[i].orig)
                : 0;
            if (!first_s) sb_putc(&sb, ',');
            first_s = FALSE;
            sb_printf(&sb, "{\"id\":%d,\"name\":", i);
            sb_jstr(&sb, shop_item_name((uint8_t)i));
            sb_printf(&sb, ",\"origPrice\":%d,\"salePrice\":%d,\"pctOff\":%d}",
                      cap_sales[i].orig, cap_sales[i].sale, pct);
        }
    }
    sb_puts(&sb, "],");

    /* 13. Spells */
    sb_puts(&sb, "\"spells\":[");
    {
        int learn_lvl[SPELL_COUNT];
        uint16_t before = 0;
        for (j = 0; j < SPELL_COUNT; j++) learn_lvl[j] = 0;
        for (i = 0; i < 30; i++) {
            uint16_t learned = rom->stats[i].spells & ~before;
            before = rom->stats[i].spells;
            for (j = 0; j < SPELL_COUNT; j++) {
                if (learned & (1u << ((j + 8) % 16)))
                    learn_lvl[j] = i + 1;
            }
        }
        for (j = 0; j < SPELL_COUNT; j++) {
            if (j) sb_putc(&sb, ',');
            sb_printf(&sb, "{\"id\":%d,\"name\":", j);
            sb_jstr(&sb, spells[j]);
            sb_puts(&sb, ",\"vanillaName\":");
            sb_jstr(&sb, vanilla_spell_names[j]);
            sb_printf(&sb, ",\"level\":%d,\"mp\":%d,\"vanillaMp\":%d}",
                      learn_lvl[j], rom->mp_reqs[j], vanilla_spell_mp[j]);
        }
    }
    sb_puts(&sb, "],");

    /* 14. Hero Levels 1..30 */
    sb_puts(&sb, "\"levels\":[");
    {
        uint16_t before = 0;
        for (i = 0; i < 30; i++) {
            dw_stats *st = &rom->stats[i];
            uint16_t learned = st->spells & ~before;
            BOOL first_sp = TRUE;
            before = st->spells;
            if (i) sb_putc(&sb, ',');
            sb_printf(&sb, "{\"lvl\":%d,\"xp\":%d,\"str\":%d,\"agi\":%d,\"hp\":%d,\"mp\":%d,\"spells\":[",
                      i + 1, (int)rom->xp_reqs[i], st->str, st->agi, st->hp, st->mp);
            for (j = 0; j < SPELL_COUNT; j++) {
                if (learned & (1u << ((j + 8) % 16))) {
                    if (!first_sp) sb_putc(&sb, ',');
                    first_sp = FALSE;
                    sb_printf(&sb, "%d", j);
                }
            }
            sb_puts(&sb, "]}");
        }
    }
    sb_puts(&sb, "],");

    /* 15. Enemies (all 40) */
    sb_puts(&sb, "\"enemies\":[");
    {
        const char *support[4] = { spells[SLEEP], spells[STOPSPELL], spells[HEAL], spells[HEALMORE] };
        const char *combat[4]  = { spells[HURT], spells[HURTMORE], "Fire Breath", "DL2 Breath" };
        for (i = 0; i < ENEMY_COUNT; i++) {
            dw_enemy *e = &rom->enemies[i];
            int mv = e->pattern;
            int p1 = ((mv >> 4) & 3) * 25;
            int p2 = (mv & 3) * 25;
            if (i) sb_putc(&sb, ',');
            sb_printf(&sb, "{\"id\":%d,\"name\":", i);
            sb_jstr(&sb, enemy_name((uint8_t)i));
            sb_printf(&sb, ",\"str\":%d,\"agi\":%d,\"hp\":%d,\"xp\":%d,\"gold\":%d,"
                           "\"dodge\":%d,\"sleepRes\":%d,\"stopRes\":%d,\"hurtRes\":%d,"
                           "\"ab1Name\":",
                      e->str, e->agi, e->hp, (int)e->xp, (int)e->gold,
                      e->hr_dodge & 0x0f, e->s_ss_resist >> 4, e->s_ss_resist & 0x0f,
                      e->hr_dodge >> 4);
            sb_jstr(&sb, p1 ? support[mv >> 6] : "");
            sb_printf(&sb, ",\"ab1Pct\":%d,\"ab2Name\":", p1);
            sb_jstr(&sb, p2 ? combat[(mv >> 2) & 3] : "");
            sb_printf(&sb, ",\"ab2Pct\":%d,\"repelStr\":%d}", p2, rom->repel_table[i]);
        }
    }
    sb_puts(&sb, "],");

    /* 16. Zones */
    sb_puts(&sb, "\"zones\":{\"grid\":[");
    for (i = 0; i < 64; i++) {
        if (i) sb_putc(&sb, ',');
        sb_printf(&sb, "%d", zone_at(rom, i));
    }
    sb_puts(&sb, "],\"groups\":[");
    for (i = 0; i < 20; i++) {
        BOOL first_dm = TRUE;
        if (i) sb_putc(&sb, ',');
        sb_printf(&sb, "{\"zone\":%d,\"enemies\":[", i);
        for (j = 0; j < 5; j++) {
            if (j) sb_putc(&sb, ',');
            sb_printf(&sb, "%d", rom->zones[i * 5 + j]);
        }
        sb_puts(&sb, "],\"dungeonMaps\":[");
        for (m = 0; m < sizeof(map_order); m++) {
            uint8_t mp = map_order[m];
            if (mp == OVERWORLD || map_zone(rom, mp) != i) continue;
            if (!first_dm) sb_putc(&sb, ',');
            first_dm = FALSE;
            sb_printf(&sb, "%d", mp);
        }
        sb_puts(&sb, "]}");
    }
    sb_puts(&sb, "]},");

    /* 17. Encounters (Fixed Spikes 0..2 + Treasure Guards 3..7) */
    sb_puts(&sb, "\"encounters\":[");
    {
        BOOL first_e = TRUE;
        dwr_spike_table *sp = rom->spike_table;
        for (i = 0; i < SPIKE_COUNT; i++) {
            const char *guards_item = "";
            BOOL is_fixed = (i < 3) || is_cantlin_golem_spike(rom, i);
            if (sp->map[i] == NO_MAP) continue;
            if (i == 0) guards_item = "Hauksness Search Spot";
            else if (i == 1) guards_item = "Princess Gwaelin";
            else if (i == 2) guards_item = "Charlock Throne Path";
            else if (is_cantlin_golem_spike(rom, i)) guards_item = "Cantlin Road";
            else {
                for (j = 0; j < CHEST_COUNT; j++) {
                    if (rom->chests[j].map == sp->map[i] && rom->chests[j].x == sp->x[i] && rom->chests[j].y == sp->y[i]) {
                        const char *ap_txt = dwr_ap_loc_text(j);
                        guards_item = dwr_ap_enabled() ? (ap_txt[0] ? ap_txt : "Archipelago Check") : item_name(rom->chests[j].item);
                        break;
                    }
                }
                if (!guards_item[0]) {
                    for (j = 0; j < SEARCH_COUNT; j++) {
                        if (rom->search_table->map[j] == sp->map[i] && rom->search_table->x[j] == sp->x[i] && rom->search_table->y[j] == sp->y[i]) {
                            const char *ap_txt = dwr_ap_loc_text(CHEST_COUNT + j);
                            guards_item = dwr_ap_enabled() ? (ap_txt[0] ? ap_txt : "Archipelago Check")
                                        : (rom->search_table->item[j] ? item_name(rom->search_table->item[j]) : "Search Spot");
                            break;
                        }
                    }
                }
            }
            if (!first_e) sb_putc(&sb, ',');
            first_e = FALSE;
            sb_printf(&sb, "{\"idx\":%d,\"fixed\":%s,\"map\":%d,\"mapName\":",
                      i, is_fixed ? "true" : "false", sp->map[i]);
            sb_jstr(&sb, map_name(sp->map[i]));
            sb_puts(&sb, ",\"place\":");
            sb_jstr(&sb, (i == 2 && sp->map[i] == CHARLOCK_THRONE_ROOM)
                         ? "Charlock Bottom" : chest_place(sp->map[i], sp->x[i], sp->y[i]));
            sb_printf(&sb, ",\"x\":%d,\"y\":%d,\"enemyId\":%d,\"enemy\":",
                      sp->x[i], sp->y[i], sp->monster[i]);
            sb_jstr(&sb, enemy_name(sp->monster[i]));
            sb_puts(&sb, ",\"guardsItem\":");
            sb_jstr(&sb, guards_item);
            sb_putc(&sb, '}');
        }
    }
    sb_puts(&sb, "],");

    /* 18. Special (Dragonlord, Princess, Flute, Rotations, Music, Hints, Notes) */
    sb_puts(&sb, "\"special\":{");
    sb_printf(&sb, "\"dragonlord\":{\"enabled\":%s,\"disguised\":%s,\"disguise\":",
              DISGUISED_DRAGONLORD(rom) ? "true" : "false",
              cap_dl_disguised ? "true" : "false");
    sb_jstr(&sb, cap_dl_disguise);
    sb_puts(&sb, ",\"location\":");
    sb_jstr(&sb, cap_dl_set ? cap_dl_location : "Charlock");
    sb_printf(&sb, ",\"map\":%d,\"x\":%d,\"y\":%d,\"isGwaelin\":%s},",
              cap_dl_map, cap_dl_x, cap_dl_y, cap_dl_is_gwaelin ? "true" : "false");

    {
        uint8_t pm, px, py;
        uint8_t ge = rom->spike_table->monster[1];
        find_princess_tile(rom, &pm, &px, &py);
        sb_printf(&sb, "\"princess\":{\"randomized\":%s,\"map\":%d,\"mapName\":",
                  RANDOM_PRINCESS_LOC(rom) ? "true" : "false", pm);
        sb_jstr(&sb, map_name(pm));
        sb_printf(&sb, ",\"x\":%d,\"y\":%d,\"guardX\":%d,\"guardY\":%d,\"guardEnemyId\":%d,\"guardEnemy\":",
                  px, py, rom->spike_table->x[1], rom->spike_table->y[1], ge);
        sb_jstr(&sb, enemy_name(ge));
        sb_puts(&sb, "},");
    }

    sb_puts(&sb, "\"fluteSong\":");
    sb_jstr(&sb, cap_flute_song[0] ? cap_flute_song : "Vanilla");

    sb_puts(&sb, ",\"rotations\":[");
    {
        BOOL first_r = TRUE;
        char rbuf[32];
        for (i = 2; i < 30; i++) {
            if (!map_info[i].is_dungeon && !cap_rotations[i]) continue;
            if (!ROTATE_DUNGEONS(rom)) break;
            format_rotation(cap_rotations[i], rbuf, sizeof(rbuf));
            if (!first_r) sb_putc(&sb, ',');
            first_r = FALSE;
            sb_printf(&sb, "{\"map\":%d,\"mapName\":", i);
            sb_jstr(&sb, map_name((uint8_t)i));
            sb_printf(&sb, ",\"mask\":%d,\"label\":", cap_rotations[i]);
            sb_jstr(&sb, rbuf);
            sb_putc(&sb, '}');
        }
    }
    sb_puts(&sb, "],");

    /* Music */
    {
        BOOL is_theme_mus = !DISABLE_MUSIC(rom) && custom_music_is_theme() && cap_custom_music_count > 0;
        BOOL is_user_pack = !DISABLE_MUSIC(rom) && !custom_music_is_theme() && cap_custom_music_count > 0;
        sb_printf(&sb, "\"music\":{\"randomized\":%s,\"disabled\":%s,\"customPack\":%s,\"themeMusic\":%s,\"themeName\":",
                  RANDOMIZE_MUSIC(rom) ? "true" : "false",
                  DISABLE_MUSIC(rom) ? "true" : "false",
                  is_user_pack ? "true" : "false",
                  is_theme_mus ? "true" : "false");
        char label[48];
        theme_music_label(label, sizeof label);
        sb_jstr(&sb, is_theme_mus ? label : "");
        sb_puts(&sb, ",\"customTracks\":[");
    }
    for (i = 0; i < cap_custom_music_count; i++) {
        if (i) sb_putc(&sb, ',');
        sb_puts(&sb, "{\"slot\":");
        sb_jstr(&sb, cap_custom_music[i].slot);
        sb_puts(&sb, ",\"title\":");
        sb_jstr(&sb, cap_custom_music[i].title);
        sb_printf(&sb, ",\"size\":%u,\"bank\":%d}", cap_custom_music[i].size, cap_custom_music[i].bank);
    }
    sb_puts(&sb, "],\"tracks\":[");
    for (i = 0; i < 29; i++) {
        uint8_t tid = rom->music[i];
        if (i) sb_putc(&sb, ',');
        sb_printf(&sb, "{\"map\":%d,\"name\":", i + 1);
        sb_jstr(&sb, map_name((uint8_t)(i + 1)));
        sb_printf(&sb, ",\"songId\":%d,\"songName\":", tid);
        sb_jstr(&sb, tid < 17 ? music_track_names[tid] : "?");
        sb_putc(&sb, '}');
    }
    sb_printf(&sb, "],\"battleSong\":");
    sb_jstr(&sb, rom->content[0xe4ec] < 17 ? music_track_names[rom->content[0xe4ec]] : "?");
    sb_puts(&sb, ",\"dlBattleSong\":");
    sb_jstr(&sb, rom->content[0xe4e8] < 17 ? music_track_names[rom->content[0xe4e8]] : "?");
    sb_puts(&sb, "},");

    /* Hints */
    sb_puts(&sb, "\"hints\":[");
    {
        static const char *const dirs[4] = {"east", "west", "south", "north"};
        static const struct { dw_warp_index from, to; const char *line; } said[7] = {
            {WARP_TANTEGEL, WARP_BRECCONARY, "Brecconary is %s of Tantegel"},
            {WARP_TANTEGEL, WARP_CHARLOCK, "Charlock is %s of Tantegel"},
            {WARP_BRECCONARY, WARP_GARINHAM, "Garinham is %s of Brecconary"},
            {WARP_KOL, WARP_RIMULDAR, "Rimuldar is %s of Kol"},
            {WARP_HAUKSNESS, WARP_CANTLIN, "Cantlin is %s of Hauksness"},
            {WARP_GARINHAM, WARP_HAUKSNESS, "Hauksness is %s of Garinham"},
            {WARP_RIMULDAR, WARP_JERK_CAVE, "The Rainbow Drop shrine is %s of Rimuldar"}
        };
        char linebuf[128];
        for (i = 0; i < 7; i++) {
            enum Direction d = find_direction(rom, said[i].from, said[i].to);
            snprintf(linebuf, sizeof(linebuf), said[i].line, (unsigned)d < 4 ? dirs[d] : "?");
            if (i) sb_putc(&sb, ',');
            sb_puts(&sb, "{\"text\":");
            sb_jstr(&sb, linebuf);
            sb_printf(&sb, ",\"corrected\":%s}", HINTS(rom) == 1 ? "true" : "false");
        }
    }
    sb_puts(&sb, "],\"notes\":");
    if (RANDOM_PRINCESS_LOC(rom)) {
        uint8_t pm, px, py;
        char nbuf[sizeof(cap_notes) + 128];
        find_princess_tile(rom, &pm, &px, &py);
        snprintf(nbuf, sizeof(nbuf), "%s%sPrincess Gwaelin: %s (%d, %d)\n",
                 cap_notes,
                 (cap_notes[0] && cap_notes[strlen(cap_notes) - 1] != '\n') ? "\n" : "",
                 map_name(pm), px, py);
        sb_jstr(&sb, nbuf);
    } else {
        sb_jstr(&sb, cap_notes);
    }
    sb_puts(&sb, "},");

    /* 19. All indoor/dungeon floors */
    emit_floors_json(&sb, rom);
    sb_putc(&sb, ',');

    /* 20. Stair Shuffle / Dungeon BFS paths & route trees */
    emit_stairs_json(&sb, rom);
    sb_putc(&sb, ',');

    /* 21. Compact NES pixel graphics payload */
    emit_gfx_json(&sb, rom);

    sb_putc(&sb, '}');

    if (sb.oom) {
        free(sb.data);
        return NULL;
    }
    return sb.data;
}

BOOL dwr_write_spoiler_html(dw_rom *rom, const char *rom_path, uint64_t crc)
{
    char out_name[1100];
    FILE *out;
    char *json;

    json = dwr_spoiler_json(rom, crc);
    if (!json) {
        fprintf(stderr, "Unable to build spoiler log data\n");
        return FALSE;
    }
    {
        int n = snprintf(out_name, sizeof(out_name), "%s.spoiler.html", rom_path);
        if (n < 0 || (size_t)n >= sizeof(out_name)) {
            fprintf(stderr, "Spoiler output path is too long\n");
            free(json);
            return FALSE;
        }
    }
    out = fopen(out_name, "wb");
    if (!out) {
        fprintf(stderr, "Unable to open file '%s' for writing\n", out_name);
        free(json);
        return FALSE;
    }
    BOOL ok = TRUE;
    if (fwrite(SPOILER_HTML_PREFIX, 1, SPOILER_HTML_PREFIX_LEN, out) != SPOILER_HTML_PREFIX_LEN) ok = FALSE;
    if (ok && fputs("window.DWR_SPOILER = ", out) == EOF) ok = FALSE;
    if (ok && fputs(json, out) == EOF) ok = FALSE;
    if (ok && fputs(";", out) == EOF) ok = FALSE;
    if (ok && fwrite(SPOILER_HTML_SUFFIX, 1, SPOILER_HTML_SUFFIX_LEN, out) != SPOILER_HTML_SUFFIX_LEN) ok = FALSE;
    if (fclose(out) != 0) ok = FALSE;
    free(json);
    if (!ok) {
        fprintf(stderr, "Error writing spoiler file '%s'\n", out_name);
        return FALSE;
    }
    return TRUE;
}
