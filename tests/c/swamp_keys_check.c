/* Swamp crossing key check (#163, #167): each swamp cave end inside Tantegel or Garinham is a locked door, so the
 * hero needs 1 key per door from chests on Tantegel's land mass, or Rimuldar's shop. Runs need_rimuldar and
 * z2_key_reachable (common/map.c) on hand-made maps. Needs no ROM. Prints "ok" or the failed cases, exits 1 on any.
 * Built and run by tests/archipelago/test_swamp_keys.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "map.c"

enum { HOME = 1, AWAY = 2 };   /* land mass numbers in walkable */
static dw_warp sk_warps[64], sk_warps_to[64];
static dw_map *sk_m;
static int sk_failed;

static void sk_place(dw_warp_index w, uint8_t map, uint8_t x, uint8_t lm)
{
    sk_warps[w].map = map; sk_warps[w].x = x; sk_warps[w].y = 1;
    sk_m->walkable[x][1] = lm;
}

/* north and south: the map each swamp end sits in. sources: key chests (tablet, mountain) on Tantegel's mass. */
static void sk_setup(uint8_t north, uint8_t south, uint8_t garinham_lm, int sources, BOOL rimuldar_home)
{
    memset(sk_warps, 0, sizeof(sk_warps));
    memset(sk_m->walkable, 0, sizeof(sk_m->walkable));
    memset(sk_warps_to, 0, sizeof(sk_warps_to));
    sk_m->warps_from = sk_warps;
    sk_m->warps_to = sk_warps_to;   /* the town each overworld warp leads into */
    sk_warps_to[WARP_TANTEGEL].map = TANTEGEL;
    sk_warps_to[WARP_GARINHAM].map = GARINHAM;
    sk_m->key_access = 0;
    sk_m->key_chest_count = 0;
    sk_place(WARP_TANTEGEL, OVERWORLD, 10, HOME);
    sk_place(WARP_GARINHAM, OVERWORLD, 11, garinham_lm);
    sk_place(WARP_RIMULDAR, OVERWORLD, 12, rimuldar_home ? HOME : AWAY);
    sk_warps[WARP_SWAMP_NORTH].map = north;
    sk_warps[WARP_SWAMP_SOUTH].map = south;
    sk_place(WARP_ERDRICKS_CAVE, OVERWORLD, 13, sources >= 1 ? HOME : AWAY);
    sk_place(WARP_MOUNTAIN_CAVE, OVERWORLD, 14, sources >= 2 ? HOME : AWAY);
    sk_m->key_access = KEY_IN_TABLET | KEY_IN_MOUNTAIN;
}

static void sk_expect(const char *what, BOOL got, BOOL want)
{
    if (!got != !want) {
        printf("FAIL %s: got %d, want %d\n", what, got ? 1 : 0, want ? 1 : 0);
        sk_failed++;
    }
}

int main(void)
{
    sk_m = calloc(1, sizeof(dw_map));
    if (!sk_m)
        return 2;

    sk_setup(OVERWORLD, OVERWORLD, HOME, 0, FALSE);
    sk_expect("no swamp end in a town: Rimuldar not needed", need_rimuldar(sk_m), FALSE);

    sk_setup(TANTEGEL, GARINHAM, HOME, 1, FALSE);
    sk_expect("both ends in towns, 1 key chest: Rimuldar needed (#163)", need_rimuldar(sk_m), TRUE);
    sk_expect("both ends in towns, 1 key chest: Z2 keys not reachable", z2_key_reachable(sk_m, HOME), FALSE);

    sk_setup(TANTEGEL, GARINHAM, HOME, 2, FALSE);
    sk_expect("both ends in towns, 2 key chests: Rimuldar not needed", need_rimuldar(sk_m), FALSE);
    sk_expect("both ends in towns, 2 key chests: Z2 keys reachable", z2_key_reachable(sk_m, HOME), TRUE);

    /* One shared chest reachable from 2 shuffled entrances counts as 1 key, not 2. */
    sk_setup(TANTEGEL, GARINHAM, HOME, 2, FALSE);
    sk_m->key_chest_count = 1;
    sk_m->key_chest_access[0] = KEY_IN_TABLET | KEY_IN_MOUNTAIN;
    sk_expect("both ends in towns, 1 shared key chest across 2 caves: Rimuldar needed", need_rimuldar(sk_m), TRUE);
    sk_expect("both ends in towns, 1 shared key chest across 2 caves: Z2 keys not reachable", z2_key_reachable(sk_m, HOME), FALSE);

    sk_setup(GARINHAM, OVERWORLD, AWAY, 0, FALSE);
    sk_expect("end in Garinham on another mass, no key chest: Rimuldar needed (#167)", need_rimuldar(sk_m), TRUE);

    sk_setup(TANTEGEL, GARINHAM, AWAY, 0, TRUE);
    sk_expect("Rimuldar on Tantegel's mass: Z2 keys reachable", z2_key_reachable(sk_m, HOME), TRUE);

    free(sk_m);
    if (!sk_failed)
        printf("ok\n");
    return sk_failed ? 1 : 0;
}
