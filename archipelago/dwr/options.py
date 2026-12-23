import random
from dataclasses import dataclass

from Options import Choice, FreeText, PerGameCommonOptions, Toggle


class DWRFlags(FreeText):
    """The DWR flag string the ROM is built with (copy it from the DWR site).
    Not supported: Zelda II Map, Random Chest Locations, Stair Shuffle, No Numbers, Cursed Princess, Three's Company, Radish Finish
    and Disguised Dragonlord. Generation stops with an error if any of them is on; one set to Random is turned off,
    with a warning in the log. With Free Charlock on, the last 4 are cleared instead, as DWR does.
    Free Charlock is read from this string: with it on, Erdrick's Sword, Erdrick's Armor and the
    quest items are kept out of the Charlock chests. No Armor in Charlock and No Sword in Charlock
    (on in Gob Standard) keep Erdrick's Armor and Erdrick's Sword out of them too."""
    display_name = "DWR Flags"
    default = "IVIAAFSEKADQCIAACACYKYAAAAABKCAEAAIBQAEM74QX4"  # Gob Standard


class ProgressionMark(Toggle):
    """Ends the sentence about a progression item with "!" instead of ".", so the player can tell
    it from filler in the game text (the found message and the mailbox). Off by default."""
    display_name = "Progression Mark"
    default = 0


class Theme(Choice):
    """Visual theme for the ROM (palettes, 8x8 map tiles, and DW2/DW3/DW4 NPC sprites).
    "random" picks 1 of these (Archipelago does that itself; a Choice may not define it)."""
    display_name = "Theme"
    option_classic = 0
    option_winter = 1
    option_dw2 = 2
    option_dw3 = 3
    option_dw4 = 4
    option_zelda2 = 5
    option_ff1 = 6
    option_ff2 = 7
    alias_dragon_warrior_ii = 2
    alias_dragon_warrior_iii = 3
    alias_dragon_warrior_iv = 4
    alias_zelda_ii = 5
    alias_final_fantasy_i = 6
    alias_final_fantasy_ii = 7
    default = 0


class ThemeMusic(Choice):
    """off, on (music that matches the theme: DW2, DW3, DW4, Zelda II, FF1 or FF2), or random_set (the seed picks
    the DW2, DW3, DW4, Zelda II, FF1 or FF2 music, or none (Classic), whatever the theme). On by default. true and false still work, as when this was on or off."""
    display_name = "Theme Music"
    option_off = 0
    option_on = 1
    option_random_set = 2
    alias_false = 0
    alias_true = 1
    default = 1

    @classmethod
    def from_text(cls, text: str) -> "ThemeMusic":
        text = text.lower()
        if text == "random":   # as the old on/off toggle rolled it, so old YAMLs roll the same
            return cls(random.choice([cls.option_off, cls.option_on]))
        return super().from_text({"yes": "on", "enabled": "on", "1": "on",
                                  "no": "off", "disabled": "off", "0": "off", "none": "off", "null": "off"}.get(text, text))


@dataclass
class DWROptions(PerGameCommonOptions):
    dwr_flags: DWRFlags
    progression_mark: ProgressionMark
    theme: Theme
    theme_music: ThemeMusic
