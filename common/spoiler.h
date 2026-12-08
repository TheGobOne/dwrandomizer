#ifndef _SPOILER_H_
#define _SPOILER_H_

#include <stdint.h>
#include "dwr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Resets all per-build captured spoiler metadata (except typed flags). */
void spoiler_reset(void);

/* Saves the raw typed flags before update_flags() rolls maybe/random flags. */
void spoiler_set_typed_flags(const uint8_t typed[28]);

/* Records Summer Sale original price before discount for item index 0..16. */
void spoiler_record_sale(uint8_t item_idx, uint16_t orig_price, uint16_t sale_price);

/* Records Dungeon rotation/mirror mask (0..15) for a dungeon map. */
void spoiler_record_rotation(dw_map_index map, uint8_t rot_mask);

/* Records a shuffled vendor entry. */
void spoiler_record_vendor(uint8_t to_map, uint8_t to_x, uint8_t to_y,
                           uint8_t from_map, uint8_t from_x, uint8_t from_y,
                           uint8_t dialog, const char *kind, BOOL is_dl);

/* Records Disguised Dragonlord outcome. */
void spoiler_record_dragonlord(BOOL disguised, const char *disguise,
                               const char *location, uint8_t map,
                               uint8_t x, uint8_t y, BOOL is_gwaelin);

/* Records Random Princess Gwaelin outcome. */
void spoiler_record_princess(uint8_t map, uint8_t x, uint8_t y,
                             uint8_t door_x, uint8_t door_y,
                             uint8_t guard_x, uint8_t guard_y);

/* Records Flute song name. */
void spoiler_record_flute_song(const char *name);

/* Records a placed custom music pack track for a slot (Title, Overworld, etc.). */
void spoiler_record_custom_music(const char *slot, const char *title, uint32_t size, int bank);

/* Records rolled Random (0-80) bonk damage value. */
void spoiler_record_bonk_damage(uint8_t dmg);

/* Records actual Return landing coordinates when Return to Town / Warp Whistle hooks $DB04..$DB13. */
void spoiler_set_return_point(uint8_t map, uint8_t x, uint8_t y);

/* Records extra freeform note line. */
void spoiler_add_note(const char *fmt, ...);

/* Builds the complete spoiler JSON payload (caller must free()). */
char *dwr_spoiler_json(dw_rom *rom, uint64_t crc);

/* Writes the self-contained interactive .spoiler.html next to the ROM. */
BOOL dwr_write_spoiler_html(dw_rom *rom, const char *rom_path, uint64_t crc);

#ifdef __cplusplus
}
#endif

#endif
