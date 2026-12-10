#ifndef DWRANDOMIZER_CUSTOM_MUSIC_H
#define DWRANDOMIZER_CUSTOM_MUSIC_H

#include "dwr_types.h"

/**
 * Loads a JSON5 music pack (the format used by ZORA and Z2R).
 *
 * @param path The pack file
 * @return TRUE if the pack has at least one usable song
 */
BOOL custom_music_load(const char *path);

/** Forget any loaded packs. */
void custom_music_clear(void);

/**
 * Picks songs from the loaded pack and installs the driver. Does nothing if
 * no pack is loaded. Call after setup_expansion().
 *
 * @param rom The rom struct
 */
void custom_music_apply(dw_rom *rom);
/* True when a music pack is loaded. */
BOOL custom_music_has_pack(void);
/* TRUE leaves the pack out of the rest of this build (no room for it); FALSE takes it back for the next build. */
void custom_music_disable(BOOL off);
/* The built-in credits song to add if the pack's music does not go in. */
void custom_music_set_credits_fallback(int track);

/** Pick songs the way the site does with every slot on Random, for the command line. */
void custom_music_choose_like_site(void);

/** Load built-in theme music for a theme, replacing any loaded custom pack for this build. */
BOOL custom_music_load_theme(const char *theme_name);

/** Clear built-in theme music while keeping any user-loaded custom pack intact. */
void custom_music_clear_theme(void);

/** TRUE when built-in theme music is currently loaded (rather than a user pack). */
BOOL custom_music_is_theme(void);
const char *custom_music_theme_name(void);
const char *custom_music_random_theme(uint64_t seed);

/** TRUE when a user custom music pack is loaded (even if shadowed by theme music). */
BOOL custom_music_has_user_pack(void);

/** TRUE when the last applied music used 32 KB giant credits across Banks 8+9. */
BOOL custom_music_has_giant_credits(void);

#endif
