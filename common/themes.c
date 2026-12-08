#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "dwr.h"
#include "mt64.h"
#include "patch.h"
#include "themes.h"
#include "themes_data.h"

const char *const dwr_theme_names[] = {
    "Classic",
    "Winter",
    "Dragon Warrior II",
    "Dragon Warrior III",
    "Dragon Warrior IV",
    "Final Fantasy I",
    "Final Fantasy II",
    "The Legend of Zelda",
    "Zelda II",
    "Crystalis",
    "Castlevania",
    "Random",
};

#define THEME_CLASSIC 0
#define THEME_WINTER  1
#define THEME_FIRST_CUSTOM 2
#define THEME_ZELDA2  (THEME_FIRST_CUSTOM + 6)
#define THEME_RANDOM  (THEME_FIRST_CUSTOM + DWR_CUSTOM_THEME_COUNT)

/* -1 = unset (defer to the Winter Theme flag bit for legacy flag codes). */
static int selected_theme = -1;
static int resolved_theme_idx = -1;
static BOOL theme_music_enabled = TRUE;
static const char *applied_theme = "Classic";

size_t dwr_theme_count(void)
{
    return sizeof(dwr_theme_names) / sizeof(dwr_theme_names[0]);
}

static BOOL same_ci(const char *a, const char *b)
{
    while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
        a++;
        b++;
    }
    return !*a && !*b;
}

static int find_theme(const char *name)
{
    size_t i;
    if (!name || !name[0])
        return -1;
    for (i = 0; i < dwr_theme_count(); i++) {
        if (same_ci(name, dwr_theme_names[i]))
            return (int)i;
    }
    /* Convenient CLI aliases */
    if (same_ci(name, "default") || same_ci(name, "vanilla") || same_ci(name, "none"))
        return THEME_CLASSIC;
    if (same_ci(name, "dw2") || same_ci(name, "dq2"))
        return THEME_FIRST_CUSTOM + 0;
    if (same_ci(name, "dw3") || same_ci(name, "dq3"))
        return THEME_FIRST_CUSTOM + 1;
    if (same_ci(name, "dw4") || same_ci(name, "dq4"))
        return THEME_FIRST_CUSTOM + 2;
    if (same_ci(name, "ff1") || same_ci(name, "ff"))
        return THEME_FIRST_CUSTOM + 3;
    if (same_ci(name, "ff2"))
        return THEME_FIRST_CUSTOM + 4;
    if (same_ci(name, "zelda") || same_ci(name, "zelda1") || same_ci(name, "loz"))
        return THEME_FIRST_CUSTOM + 5;
    if (same_ci(name, "zelda2") || same_ci(name, "z2"))
        return THEME_FIRST_CUSTOM + 6;
    return -2;
}

BOOL dwr_set_theme(const char *name)
{
    int idx = find_theme(name);
    if (idx == -2)
        return FALSE;
    selected_theme = idx;
    return TRUE;
}

const char *dwr_get_theme(void)
{
    return applied_theme;
}

void dwr_set_theme_music(BOOL enabled)
{
    theme_music_enabled = enabled ? TRUE : FALSE;
}

BOOL dwr_get_theme_music(void)
{
    return theme_music_enabled;
}

void dwr_resolve_theme(dw_rom *rom)
{
    int idx = selected_theme;

    if (idx < 0)
        idx = WINTER_THEME(rom) ? THEME_WINTER : THEME_CLASSIC;
    if (idx <= THEME_CLASSIC && Z2_MAP(rom))
        idx = THEME_ZELDA2;
    if (idx == THEME_RANDOM)
        idx = THEME_WINTER + (int)mt_rand(0, DWR_CUSTOM_THEME_COUNT);

    if (idx <= THEME_CLASSIC || idx >= THEME_RANDOM) {
        resolved_theme_idx = THEME_CLASSIC;
        applied_theme = dwr_theme_names[THEME_CLASSIC];
        return;
    }

    resolved_theme_idx = idx;
    applied_theme = dwr_theme_names[idx];
}

static void apply_winter(dw_rom *rom)
{
    /* Cyberdark86's Winter Theme patch: map palettes in bank 0 and snow/ice tiles in CHR. */
    vpatch(rom, 0x01a48, 10, 0x21, 0x10, 0x00, 0x30, 0x30, 0x10, 0x27, 0x30, 0x37, 0x21);
    vpatch(rom, 0x01a58, 8, 0x21, 0x10, 0x00, 0x16, 0x30, 0x10, 0x27, 0x30);
    vpatch(rom, 0x01a68, 1, 0x11);
    vpatch(rom, 0x01a75, 1, 0x21);
    vpatch(rom, 0x01a8d, 1, 0x11);
    vpatch(rom, 0x11618, 8, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60);
    vpatch(rom, 0x11629, 2, 0xff, 0xff);
    vpatch(rom, 0x11639, 2, 0xfe, 0xfe);
    vpatch(rom, 0x11649, 7, 0x3f, 0x7f, 0x70, 0x60, 0x60, 0x60, 0x60);
    vpatch(rom, 0x11658, 7, 0x60, 0x60, 0x60, 0x60, 0x70, 0x7f, 0x3f);
    vpatch(rom, 0x11668, 8, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06);
    vpatch(rom, 0x11679, 7, 0xfc, 0xfe, 0x0e, 0x06, 0x06, 0x06, 0x06);
    vpatch(rom, 0x1168d, 2, 0xff, 0xff);
    vpatch(rom, 0x11698, 7, 0x06, 0x06, 0x06, 0x06, 0x0e, 0xfe, 0xfc);
    vpatch(rom, 0x11a88, 8, 0xef, 0xdf, 0xbf, 0x7f, 0xfe, 0xfd, 0xfb, 0xf7);
    vpatch(rom, 0x11f68, 8, 0xee, 0xdd, 0xbb, 0x77, 0xee, 0xdd, 0xbb, 0x77);
}

static int last_applied_theme_idx = THEME_CLASSIC;

void dwr_reset_resolved_theme(void)
{
    resolved_theme_idx = -1;
    last_applied_theme_idx = THEME_CLASSIC;
    applied_theme = dwr_theme_names[THEME_CLASSIC];
}

static void rotate_tile_cw(const uint8_t src[16], uint8_t dst[16])
{
    int r, c;
    memset(dst, 0, 16);
    for (r = 0; r < 8; r++) {
        uint8_t src_mask = (uint8_t)(1u << (7 - r));
        for (c = 0; c < 8; c++) {
            uint8_t dst_mask = (uint8_t)(1u << (7 - c));
            if (src[7 - c] & src_mask)
                dst[r] |= dst_mask;
            if (src[8 + 7 - c] & src_mask)
                dst[8 + r] |= dst_mask;
        }
    }
}

void dwr_apply_theme(dw_rom *rom)
{
    int idx = resolved_theme_idx;

    if (idx < 0) {
        dwr_resolve_theme(rom);
        idx = resolved_theme_idx;
    }
    resolved_theme_idx = -1;
    last_applied_theme_idx = idx;

    if (idx <= THEME_CLASSIC || idx >= THEME_RANDOM)
        return;

    printf("Applying %s theme...\n", applied_theme);

    if (idx == THEME_WINTER) {
        apply_winter(rom);
        return;
    }

    {
        const dwr_theme_def *th = &dwr_custom_themes[idx - THEME_FIRST_CUSTOM];
        unsigned int i;
        BOOL masked = MASK_OW_LOCATIONS(rom) != 0;
        BOOL use_4tile_forest = th->forest_4tile && !rom->map.vertical_bridges;

        memcpy(&rom->content[0x01a46], th->ow_pal, 12);
        memcpy(&rom->content[0x01a56], th->tn_pal, 12);
        memcpy(&rom->content[0x01a66], th->dn_pal, 12);
        /* Put Overworld Town (meta 7) and Castle (meta 9) on Subpalette 1 so they sit on grass
         * with a 1px black outline instead of a black box. Keep masked towns untouched. */
        if (!masked)
            rom->content[0x0f5dc] = 1;
        rom->content[0x0f5e6] = 1;
        if (th->hill_sub2)
            rom->content[0x0f5c3] = 2;
        if (use_4tile_forest) {
            rom->content[0x0f5ed] = 0x78; /* Forest TR */
            rom->content[0x0f5ef] = 0x79; /* Forest BR */
        }
        for (i = 0; i < th->tile_count; i++) {
            uint8_t tid = th->tiles[i].tile_id;
            /* Masked Overworld Locations combines cave ($86,$88) + town ($83,$85) halves; leave $82-$89 intact. */
            if (masked && tid >= 0x82 && tid <= 0x89)
                continue;
            /* Preserve vertical bridge bottom tiles ($78/$79) when north-south bridges exist; $7F/$80 stays
             * active so Zelda II still draws its seamless 2-tile forest on maps with vertical bridges. */
            if (rom->map.vertical_bridges && (tid == 0x78 || tid == 0x79))
                continue;
            memcpy(&rom->content[0x11000 + (size_t)tid * 16], th->tiles[i].bytes, 16);
        }
        /* Rotate the theme's 16x16 horizontal bridge ($9B..$9E) 90 degrees clockwise into the
         * vertical bridge tiles ($55 TL, $56 TR, $79 BL, $78 BR) when north-south bridges exist. */
        if (rom->map.vertical_bridges) {
            static const uint8_t vbridge_src[4] = {0x9d, 0x9b, 0x9e, 0x9c};
            static const uint8_t vbridge_dst[4] = {0x55, 0x56, 0x79, 0x78};
            int b;
            for (b = 0; b < 4; b++) {
                rotate_tile_cw(&rom->content[0x11000 + (size_t)vbridge_src[b] * 16],
                               &rom->content[0x11000 + (size_t)vbridge_dst[b] * 16]);
            }
        }
        /* Write Dragonlord North ($C4-$C7) before sprite() so newer player sprites that repurpose $C4-$C7
         * for Hero+Gwaelin still override those 4 tiles cleanly; all other NPC tiles apply in dwr_apply_theme_npcs(). */
        if (!INVISIBLE_NPCS(rom) && th->npc_tiles && th->npc_tile_count) {
            for (i = 0; i < th->npc_tile_count; i++) {
                uint8_t tid = th->npc_tiles[i].tile_id;
                if (tid >= 0xc4 && tid <= 0xc7)
                    memcpy(&rom->content[0x12000 + (size_t)tid * 16], th->npc_tiles[i].bytes, 16);
            }
        }
    }
}

void dwr_apply_theme_npcs(dw_rom *rom, const char *sprite_name)
{
    int idx = last_applied_theme_idx;
    const dwr_theme_def *th;
    unsigned int i;
    BOOL skip_gwaelin;
    static const uint8_t gw_w[16] = {
        0x19, 0x03, 0x38, 0x43, 0x3d, 0x43, 0x3c, 0x43,
        0x19, 0x03, 0x38, 0x43, 0x3b, 0x43, 0x3a, 0x43
    };

    if (idx < THEME_FIRST_CUSTOM || idx >= THEME_RANDOM)
        return;
    if (INVISIBLE_NPCS(rom))
        return;
    /* Goomba intentionally replaces town NPCs. */
    if (sprite_name && same_ci(sprite_name, "Goomba"))
        return;

    th = &dwr_custom_themes[idx - THEME_FIRST_CUSTOM];
    if (!th->npc_tiles || !th->npc_tile_count)
        return;

    /* Gwaelin player sprite replaces Gwaelin NPC with Prince Guimond ($18-$1B, $38-$3F, $C0-$C1). */
    skip_gwaelin = (sprite_name && same_ci(sprite_name, "Gwaelin"));
    for (i = 0; i < th->npc_tile_count; i++) {
        uint8_t tid = th->npc_tiles[i].tile_id;
        if (tid >= 0xc4 && tid <= 0xc7)
            continue;
        if (skip_gwaelin && ((tid >= 0x18 && tid <= 0x1b) || (tid >= 0x38 && tid <= 0x3f) || tid == 0xc0 || tid == 0xc1))
            continue;
        memcpy(&rom->content[0x12000 + (size_t)tid * 16], th->npc_tiles[i].bytes, 16);
    }
    if (!skip_gwaelin) {
        /* Clean West-facing mirror for Gwaelin (NPC 13, dir 3), after sprite() so legacy sprites'
         * stray 0x01705 patches do not corrupt Gwaelin's head. */
        memcpy(&rom->content[0x1704], gw_w, sizeof(gw_w));
    }
}
