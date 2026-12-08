from dataclasses import dataclass

from Options import Choice, DefaultOnToggle, FreeText, PerGameCommonOptions, Toggle


class DWRFlags(FreeText):
    """The DWR flag string the ROM is built with (copy it from the DWR site).
    Not supported: Zelda II Map, Random Chest Locations, Stair Shuffle, Cursed Princess, Three's Company, Radish Finish
    and Disguised Dragonlord. Generation stops with an error if any of them is on; one set to Random is turned off,
    with a warning in the log.
    Free Charlock is read from this string: with it on, Erdrick's Sword, Erdrick's Armor and the
    quest items are kept out of the Charlock chests."""
    display_name = "DWR Flags"
    default = "IVIAAV2EKADEAMAAAADYKEBWAAAJACAAAAIBQAAM75QA"  # Gob Standard


class ProgressionMark(Toggle):
    """Ends the sentence about a progression item with "!" instead of ".", so the player can tell
    it from filler in the game text (the found message and the mailbox). Off by default."""
    display_name = "Progression Mark"
    default = 0


class Theme(Choice):
    """Visual theme for the ROM (palettes, 8x8 map tiles, and DW2/DW3/DW4 NPC sprites)."""
    display_name = "Theme"
    option_classic = 0
    option_winter = 1
    option_dw2 = 2
    option_dw3 = 3
    option_dw4 = 4
    option_ff1 = 5
    option_ff2 = 6
    option_zelda1 = 7
    option_zelda2 = 8
    option_crystalis = 9
    option_castlevania = 10
    option_random = 11
    alias_dragon_warrior_ii = 2
    alias_dragon_warrior_iii = 3
    alias_dragon_warrior_iv = 4
    alias_zelda_ii = 8
    default = 0


class ThemeMusic(DefaultOnToggle):
    """Plays matching built-in game music for themes that include it (DW2, DW3, DW4, Zelda II). On by default."""
    display_name = "Theme Music"


@dataclass
class DWROptions(PerGameCommonOptions):
    dwr_flags: DWRFlags
    progression_mark: ProgressionMark
    theme: Theme
    theme_music: ThemeMusic
