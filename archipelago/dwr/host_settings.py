"""host.yaml settings for DWR: where the vanilla ROM and the DWR CLI are."""
import sys

import settings

# Windows builds end in .exe; a cmake build on Linux or macOS makes plain "dwrandomizer".
CLI = "dwrandomizer.exe" if sys.platform == "win32" else "dwrandomizer"


class DWRSettings(settings.Group):
    class RomFile(settings.UserFilePath):
        """File name of the Dragon Warrior (USA) ROM. DWR builds the randomized ROM from it."""
        description = "Dragon Warrior (USA) ROM File"

    class Randomizer(settings.UserFilePath):
        """Path to the DWR command line randomizer (dwrandomizer.exe on Windows, dwrandomizer elsewhere)."""
        description = "DWR randomizer"

    class MusicPack(str):
        """Optional: path to a DWR custom music pack (.json5). Empty keeps the game's own music."""

    rom_file: RomFile = RomFile("Dragon_warrior.nes")
    randomizer: Randomizer = Randomizer(CLI)
    music_pack: MusicPack = MusicPack("")
