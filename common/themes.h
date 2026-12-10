#ifndef DWRANDOMIZER_THEMES_H
#define DWRANDOMIZER_THEMES_H

#include <stddef.h>
#include "dwr_types.h"

extern const char *const dwr_theme_names[];

size_t dwr_theme_count(void);
BOOL dwr_set_theme(const char *name);
const char *dwr_get_theme(void);
void dwr_set_theme_music(int mode);
int dwr_get_theme_music(void);
void dwr_resolve_theme(dw_rom *rom);
BOOL dwr_theme_is_explicit(void);
BOOL dwr_theme_is_random(void);
void dwr_reset_resolved_theme(void);
void dwr_apply_theme(dw_rom *rom);
void dwr_apply_theme_npcs(dw_rom *rom, const uint8_t chr1_before[0x1000]);

#endif
