
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "archipelago.h"
#include "base32.h"
#include "custom_music.h"
#include "dwr.h"
#include "dwr_types.h"
#include "map.h"
#include "sprites.h"
#include "themes.h"

#ifdef _WIN32
/* Declared here: windows.h has its own BOOL, which clashes with dwr_types.h. */
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *module, char *name, unsigned long size);
#else
#include <unistd.h>
#endif


/* Whether two words match, ignoring case. */
static int same_word(const char *a, const char *b)
{
    while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
        a++;
        b++;
    }
    return !*a && !*b;
}

/* Reads off, on or random (0, 1, 2), and stops on anything else. */
static int off_on_random(const char *option, const char *value)
{
    if (!strcmp(value, "random"))
        return 2;
    if (strcmp(value, "on") && strcmp(value, "off")) {
        fprintf(stderr, "%s must be off, on or random\n", option);
        exit(1);
    }
    return !strcmp(value, "on");
}

/* Reads on or off, and stops on anything else. */
static int on_off(const char *option, const char *value)
{
    if (strcmp(value, "on") && strcmp(value, "off")) {
        fprintf(stderr, "%s must be on or off\n", option);
        exit(1);
    }
    return !strcmp(value, "on");
}

/* Personal options only (dwr_clear_personal, plus music and theme), so dwr.ini cannot change a race seed's gameplay. */
static const char *const ini_options[] = {
    "--music", "--theme", "--theme-music", "--menu-wrap", "--disable-music", "--jingles", "--mute-jingles", "--original-credits",
    "--cursor-blink", "--quick-spell-swap", "--key-herb", "--screen-shake", "--spell-flashing", "--red-flashes",
};

/* Set when dwr.ini gives --theme or --theme-music and the command line does not, so an AP patch can still win. */
static int ini_theme, ini_theme_music;

/* Puts the options from dwr.ini (next to the program, lines like "menu-wrap on", # for comments) in front of the
 * command line ones, so a command line option still wins. Returns the new argc; *argv_io points to the new list. */
static int read_ini(int argc, char ***argv_io)
{
    static char words[64][256];
    char path[1024], exe[1024], line[512], name[256], value[256];
    char **argv = *argv_io, **out;
    const char *slash = NULL;
    int n = 0;
    long len;
    FILE *f;

    /* The program's own path: argv[0] has no folder when the program is run from PATH. */
#ifdef _WIN32
    len = (long)GetModuleFileNameA(NULL, exe, sizeof(exe));
#else
    len = (long)readlink("/proc/self/exe", exe, sizeof(exe) - 1);
#endif
    if (len <= 0 || len >= (long)sizeof(exe))
        snprintf(exe, sizeof(exe), "%s", argv[0]);
    else
        exe[len] = '\0';
    for (const char *p = exe; *p; p++)
        if (*p == '/' || *p == '\\')
            slash = p;
    snprintf(path, sizeof(path), "%.*sdwr.ini", slash ? (int)(slash - exe + 1) : 0, exe);
    if (!(f = fopen(path, "rb")))
        return argc;
    while (fgets(line, sizeof(line), f) && n < 62) {
        char *v;
        size_t k;

        if (sscanf(line, " %255s", name) != 1 || name[0] == '#')
            continue;
        v = strstr(line, name) + strlen(name);
        if (sscanf(v, " %255[^\r\n]", value) != 1) {
            fprintf(stderr, "dwr.ini: %s has no value, skipped\n", name);
            continue;
        }
        for (k = strlen(value); k && value[k - 1] == ' '; k--)
            value[k - 1] = '\0';
        snprintf(words[n], sizeof(words[n]), "%s%s", strncmp(name, "--", 2) ? "--" : "", name);
        for (k = 0; k < sizeof(ini_options) / sizeof(ini_options[0]); k++)
            if (!strcmp(words[n], ini_options[k]))
                break;
        if (k == sizeof(ini_options) / sizeof(ini_options[0])) {
            fprintf(stderr, "dwr.ini: %s is not a personal option, skipped\n", words[n]);
            continue;
        }
        snprintf(words[n + 1], sizeof(words[n + 1]), "%s", value);
        if (!strcmp(words[n], "--theme"))
            ini_theme = 1;
        if (!strcmp(words[n], "--theme-music"))
            ini_theme_music = 1;
        n += 2;
    }
    fclose(f);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--theme"))
            ini_theme = 0;
        if (!strcmp(argv[i], "--theme-music"))
            ini_theme_music = 0;
    }
    if (!n)
        return argc;
    out = malloc(sizeof(char *) * (size_t)(argc + n + 1));
    if (!out)
        return argc;
    out[0] = argv[0];
    for (int i = 0; i < n; i++)
        out[1 + i] = words[i];
    for (int i = 1; i <= argc; i++)   /* argv[argc] is NULL */
        out[n + i] = argv[i];
    printf("Read %d option%s from %s\n", n / 2, n == 2 ? "" : "s", path);
    *argv_io = out;
    return argc + n;
}

static void print_usage(const char *command, char *default_flags)
{
    size_t i;

    printf("Usage %s [options] <rom_file> [flags [seed [sprite]]] <output_dir>\n", command);
    printf("\n");
    printf("A randomizer for Dragon Warrior for NES\n");
    printf("\n");
    printf("\n");
    printf("If flags are not specified, the flags \"%s\" will be used\n",
            default_flags);
    printf("If the seed is not specified, a random seed will be chosen\n");
    printf("\n");
    printf("Options, before the rom file:\n");
    printf("  --music <pack.json5>\n");
    printf("  --music-exact <pack.json5>   (testing: songs go in as tagged, no site picks)\n");
    printf("  --encounters default|low|medium|high\n");
    printf("  --generated-map off|on|random   (off: use Vanilla or Zelda II map)\n");
    printf("  --biome continent|caldera|wasteland|riverlands|lake|earth|westeros|highlands|provinces|isles|serpent|labyrinth|fjords|\"continents (remix)\"|random\n");
    printf("  --free-charlock on|off\n");
    printf("  --no-sword off|on|random   (No Sword in Charlock)\n");
    printf("  --big-radiant on|off   (Bigger Radiant)\n");
    printf("  --torch-crits on|off   (Torch and Fairy Water Crits; needs Torches in Battle)\n");
    printf("  --dl2-box on|off   (DL2 Damage Box)\n");
    printf("  --princess-coords on|off   (Princess Coordinates)\n");
    printf("  --x-spot on|off   (X Search Spot)\n");
    printf("  --z2-map off|on|lite|deep   (Zelda 2 map; blocked with Generated Map)\n");
    printf("  --shuffle off|lite|deep   (shuffle the places on the vanilla map or the Zelda 2 map; blocked with Generated Map)\n");
    printf("  --lock-tantegel on|off   (needs --shuffle deep, or Lite on the Zelda 2 map)\n");
    printf("  --auto-return on|off\n");
    printf("  --responsive-controls on|off\n");
    printf("  --auto-stairs on|off\n");
    printf("  --auto-doors on|off\n");
    printf("  --spoiler on|off\n");
    printf("  --ap-slot <name>   (Archipelago mode, for this slot name)\n");
    printf("  --ap-patch <file>  (Archipelago mode from the dwr.txt inside an .apdwr zip, which also sets the flags and seed if they are left out)\n");
    printf("  --key-herb on|off\n");
    printf("  --quick-spell on|off\n");
    printf("  --quick-spell-swap on|off   (SPELL top right, quick spell under it)\n");
    printf("  --cursor-blink on|off   (off: Disable Cursor Blink)\n");
    printf("  --fast-hills on|off\n");
    printf("  --bank-cap 1-99\n");
    printf("  --bank-level normal|easy|strict|verystrict\n");
    printf("  --run-bank off|on|random\n");
    printf("  --safe-start on|off\n");
    printf("  --fast-flute on|off\n");
    printf("  --discard-flute off|on|random\n");
    printf("  --screen-shake on|off   (off: Disable Screen Shake)\n");
    printf("  --spell-flashing on|off   (off: Disable Spell Flashing)\n");
    printf("  --red-flashes on|off   (off: Disable Red Flashes)\n");
    printf("  --disable-music on|off   (on: Disable Music; a music pack is left out too)\n");
    printf("  --jingles on|off   (on: Don't Mute Jingles, jingles still play with Disable Music)\n");
    printf("  --original-credits on|off   (off: Skip Original Credits)\n");
    printf("  --menu-wrap on|off\n");
    printf("  --theme <name>   (Classic, Winter, DW2, DW3, DW4, Zelda2, FF1, FF2, Random)\n");
    printf("  --theme-music off|on|random   (on: play matching music for explicit DW2/DW3/DW4/Zelda2/FF1/FF2 themes, overriding --music; random: the seed picks the DW2, DW3, DW4, Zelda2, FF1 or FF2 music, or none (Classic); a pick overrides --music; default on)\n");
    printf("  --race-card on|off   (on: print version, flags without your personal options, seed and checksum to share)\n");
    printf("\n");
    printf("A dwr.ini next to the program can hold personal options, 1 per line (menu-wrap on); the command line wins.\n");
    printf("\n");
    printf("Sprite should be one of: ");
    for(i=0; i < sprite_count(); i++) {
        if (i) {
            printf(", %s", dwr_sprite_names[i]);
        } else {
            printf("%s", dwr_sprite_names[i]);
        }
    }
    printf("\n");
}

/* The same lines as the site's Copy button, without the link: the flags without the personal options
 * (the site's PERSONAL list), so every racer on the same flags and seed gets the same line. */
static void print_race_card(const char *flags, uint64_t seed, uint64_t crc, int spoiler_on)
{
    uint8_t raw[28] = {0};
    char code[64] = {0};
    int length;

    dwr_decode_flags(flags, raw);
    dwr_clear_personal(raw, TRUE);
    length = FLAG_CODE_LENGTH(raw);
    base32_encode(raw, 28, (uint8_t *)code);
    code[length] = '\0';
    printf("\nDWR - %s\n", VERSION);
    printf("Flags: %s\n", code);
    printf("Seed: %"PRIu64"\n", seed);
    if (dwr_title_checksum_left_out())
        printf("Checksum: %016"PRIX64" (this ROM had no room to show it on the title screen)\n", crc);
    else
        printf("Checksum: %016"PRIX64" (the title screen shows %06"PRIX64")\n", crc, crc >> 40);
    if (spoiler_on)
        printf("Spoiler Log: On (changes the checksum)\n");
    if (dwr_last_repacked())
        printf("This build repacked the game code to make room, so its checksum can differ from racers with "
                "other personal options.\n");
    printf("Your personal options are not in these flags.\n");
}

/* After a failed build with Random Map on: the same advice as the site's map message, with the Biome and Map Size
 * the flags ask for. The build prints "Could not draw a map ..." itself, but a random biome or size is picked
 * inside it, so this names the setting as given. */
static void print_map_failure_help(const char *flags)
{
    static const char *const sizes[4] = {"Normal", "Small", "Very Small", "Random"};
    uint8_t raw[28] = {0};
    const char *biome;

    dwr_decode_flags(flags, raw);
    if (!(raw[0] & 0x03))
        return;
    if (raw[25] == BIOME_RANDOM)
        biome = "Random";
    else {
        const int b = raw[25] ? raw[25] : (((raw[2] & 0x10) >> 3) | (raw[2] & 0x01));
        biome = b < BIOME_COUNT ? dwr_biome_names[b] : "Continent";
    }
    {
        const int size = (raw[13] >> 6) & 3;
        /* Riverlands at Normal size is the case that fails most, and Small fixes it. */
        fprintf(stderr, "If the build said it could not draw a map: it could not draw one for this seed with Biome %s and "
                "Map Size %s. This is rare. Try another seed first, then Map Size %s or Biome Continents (Remix).\n",
                biome, sizes[size], size == 1 || size == 2 ? "Normal" : "Small");
    }
    fprintf(stderr, "If it said \"Not enough space\", the map is fine but the ROM ran out of room: turn off 1 of Run Bank, "
            "Hurtmore Doors, Warp Whistle or Auto Doors.\n");
}

int main(int argc, char **argv)
{
    uint64_t seed;
    const char *sprite;
    char *flags;
    char default_flags[] = DEFAULT_FLAGS;
    char *input_file, *output_dir;
    static const char *const bank_levels[4] = {"normal", "easy", "strict", "verystrict"};
    /* -1 and 0 for the cap: not given, so the flags decide. */
    int responsive = -1, bank_cap = 0, bank_level = -1, encounters = -1, quick_spell = -1, quick_swap = -1, no_blink = -1, fast_hills = -1, key_herb = -1, free_charlock = -1, auto_return = -1, auto_stairs = -1, auto_doors = -1, biome = -1, z2_map = -1, lock_tantegel = -1, shuffle = -1;
    int gen_map = -1, no_sword = -1, big_radiant = -1, torch_crits = -1, dl2_box = -1, princess_coords = -1, x_spot = -1;
    int run_bank = -1, safe_start = -1, fast_flute = -1, discard_flute = -1, no_shake = -1;
    int no_spell_flash = -1, no_red_flash = -1, no_music = -1, dont_mute_jingles = -1, skip_credits = -1, menu_wrap = -1, race_card = 0, spoiler_on = 0, theme_cli = 0, theme_music_cli = 0;
    static const char *const encounter_rates[4] = {"default", "low", "medium", "high"};
    char encoded[64] = {0};

    printf("DWR version %s\n", VERSION);
    argc = read_ini(argc, &argv);
    while (argc >= 3 && !strncmp(argv[1], "--", 2)) {
        if (!strcmp(argv[1], "--music")) {
            if (!custom_music_load(argv[2]))
                exit(1);
            custom_music_choose_like_site();
        } else if (!strcmp(argv[1], "--music-exact")) {
            /* Testing: every song goes in as tagged, without the site's picks. */
            if (!custom_music_load(argv[2]))
                exit(1);
        } else if (!strcmp(argv[1], "--encounters")) {
            for (encounters = 0; encounters < 4; encounters++)
                if (!strcmp(argv[2], encounter_rates[encounters]))
                    break;
            if (encounters == 4) {
                fprintf(stderr, "--encounters must be default, low, medium or high\n");
                exit(1);
            }
        } else if (!strcmp(argv[1], "--biome")) {
            /* The names are dwr_biome_names in lower case, then "random" (BIOME_COUNT). */
            for (biome = 0; biome < BIOME_COUNT; biome++)
                if (same_word(argv[2], dwr_biome_names[biome]))
                    break;
            /* Old and short names for Continents (Remix), so scripts that used --biome continent keep working. */
            if (biome == BIOME_COUNT && (same_word(argv[2], "continent") || same_word(argv[2], "continents")
                    || same_word(argv[2], "remix")))
                biome = BIOME_CONTINENT;
            if (biome == BIOME_COUNT && !same_word(argv[2], "random")) {
                fprintf(stderr, "--biome must be");
                for (biome = 0; biome < BIOME_COUNT; biome++) {
                    fputc(' ', stderr);
                    for (const char *p = dwr_biome_names[biome]; *p; p++)
                        fputc(tolower((unsigned char)*p), stderr);
                    fputc(',', stderr);
                }
                fprintf(stderr, " or random\n");
                exit(1);
            }
        } else if (!strcmp(argv[1], "--ap-slot")) {
            dwr_set_ap(TRUE, argv[2]);
        } else if (!strcmp(argv[1], "--ap-patch")) {
            if (!dwr_load_ap_patch(argv[2])) {
                printf("Could not read the AP patch file %s\n", argv[2]);
                return 1;
            }
        } else if (!strcmp(argv[1], "--spoiler")) {
            spoiler_on = on_off(argv[1], argv[2]);
            dwr_set_spoiler(spoiler_on);
        } else if (!strcmp(argv[1], "--key-herb")) {
            key_herb = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--auto-return")) {
            auto_return = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--auto-stairs")) {
            auto_stairs = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--auto-doors")) {
            auto_doors = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--responsive-controls")) {
            responsive = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--z2-map")) {
            if (!strcmp(argv[2], "off"))
                z2_map = 0;
            else if (!strcmp(argv[2], "on"))
                z2_map = 1;
            else if (!strcmp(argv[2], "lite"))
                z2_map = 2;
            else if (!strcmp(argv[2], "deep"))
                z2_map = 3;
            else {
                fprintf(stderr, "--z2-map must be off, on, lite or deep\n");
                return 1;
            }
        } else if (!strcmp(argv[1], "--shuffle")) {
            if (!strcmp(argv[2], "off"))
                shuffle = 0;
            else if (!strcmp(argv[2], "lite"))
                shuffle = 1;
            else if (!strcmp(argv[2], "deep"))
                shuffle = 2;
            else {
                fprintf(stderr, "--shuffle must be off, lite or deep\n");
                return 1;
            }
        } else if (!strcmp(argv[1], "--lock-tantegel")) {
            lock_tantegel = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--free-charlock")) {
            free_charlock = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--generated-map")) {
            gen_map = off_on_random(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--no-sword")) {
            no_sword = off_on_random(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--big-radiant")) {
            big_radiant = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--torch-crits")) {
            torch_crits = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--dl2-box")) {
            dl2_box = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--princess-coords")) {
            princess_coords = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--x-spot")) {
            x_spot = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--quick-spell")) {
            quick_spell = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--quick-spell-swap")) {
            quick_swap = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--cursor-blink")) {
            no_blink = !on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--fast-hills")) {
            fast_hills = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--bank-cap")) {
            bank_cap = atoi(argv[2]);
            if (bank_cap < 1 || bank_cap > 99) {
                fprintf(stderr, "--bank-cap must be from 1 to 99\n");
                exit(1);
            }
        } else if (!strcmp(argv[1], "--run-bank")) {
            run_bank = off_on_random(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--safe-start")) {
            safe_start = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--fast-flute")) {
            fast_flute = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--discard-flute")) {
            discard_flute = off_on_random(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--screen-shake")) {
            no_shake = !on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--spell-flashing")) {
            no_spell_flash = !on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--red-flashes")) {
            no_red_flash = !on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--disable-music")) {
            no_music = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--jingles") || !strcmp(argv[1], "--mute-jingles")) {
            /* --mute-jingles is the old name, kept for scripts: on also means Don't Mute Jingles. */
            dont_mute_jingles = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--original-credits")) {
            skip_credits = !on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--menu-wrap")) {
            menu_wrap = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--theme")) {
            theme_cli = 1;
            if (!dwr_set_theme(argv[2])) {
                fprintf(stderr, "--theme must be one of:");
                for (size_t ti = 0; ti < dwr_theme_count(); ti++)
                    fprintf(stderr, "%s %s", ti ? "," : "", dwr_theme_names[ti]);
                fprintf(stderr, " (or dw2, dw3, dw4, zelda2, ff1, ff2)\n");
                exit(1);
            }
        } else if (!strcmp(argv[1], "--theme-music")) {
            theme_music_cli = 1;
            dwr_set_theme_music(off_on_random(argv[1], argv[2]));
        } else if (!strcmp(argv[1], "--race-card")) {
            race_card = on_off(argv[1], argv[2]);
        } else if (!strcmp(argv[1], "--bank-level")) {
            for (bank_level = 0; bank_level < 4; bank_level++)
                if (!strcmp(argv[2], bank_levels[bank_level]))
                    break;
            if (bank_level == 4) {
                fprintf(stderr, "--bank-level must be normal, easy, strict or verystrict\n");
                exit(1);
            }
        } else {
            fprintf(stderr, "Unknown option %s\n", argv[1]);
            exit(1);
        }
        argv[2] = argv[0];
        argv += 2;
        argc -= 2;
    }
    if (argc < 3) {
        print_usage(argv[0], default_flags);
        exit(0);
    }

    input_file = argv[1];
    output_dir = argv[argc-1];
    if (argc >= 4) {
        flags = argv[2];
    } else {
        flags = default_flags;
    }
    if (argc >= 5) {
        /* Only digits: sscanf would read "12a" as 12 and treat "abc" as no seed. */
        char *end = NULL;
        unsigned long long n;

        errno = 0;
        n = isdigit((unsigned char)argv[3][0]) ? strtoull(argv[3], &end, 10) : 0;
        if (!end || *end || errno == ERANGE) {
            fprintf(stderr, "The seed must be a whole number from 0 to 18446744073709551615, not '%s'\n", argv[3]);
            exit(1);
        }
        seed = (uint64_t)n;
    } else {
        srand((unsigned)time(NULL) ^ (unsigned)clock());
        /* RAND_MAX is 32767 (15 bits) on Windows, so assemble 64 bits from 15-bit chunks. */
        seed = ((uint64_t)(rand() & 0x7fff) << 49) | ((uint64_t)(rand() & 0x7fff) << 34) |
                ((uint64_t)(rand() & 0x7fff) << 19) | ((uint64_t)(rand() & 0x7fff) << 4) |
                ((uint64_t)(rand() & 0xf));
    }
    /* An AP patch file brings its own flags, seed and Free Charlock setting,
     * unless the command line gives them. */
    if (argc < 4 && dwr_ap_patch_flags())
        flags = (char *)dwr_ap_patch_flags();
    if (argc < 5)
        dwr_ap_patch_seed(&seed);
    if (free_charlock < 0)
        free_charlock = dwr_ap_patch_free_charlock();
    /* The player's AP options beat dwr.ini; only the command line beats the patch. */
    if ((!theme_cli || ini_theme) && dwr_ap_patch_theme()) {
        if (ini_theme)
            printf("dwr.ini: theme skipped, the AP patch sets it\n");
        if (!dwr_set_theme(dwr_ap_patch_theme())) {
            fprintf(stderr, "Warning: unknown theme \"%s\" in the AP patch; using Classic.\n", dwr_ap_patch_theme());
            dwr_set_theme("Classic");
        }
    }
    if ((!theme_music_cli || ini_theme_music) && dwr_ap_patch_theme_music() >= 0) {
        if (ini_theme_music)
            printf("dwr.ini: theme-music skipped, the AP patch sets it\n");
        dwr_set_theme_music(dwr_ap_patch_theme_music());
    }
    if (argc > 5) {
        sprite = argv[4];
    } else {
        sprite = "Random";
    }

    /* The site and Archipelago upper-case a code, so lower case is accepted here too. */
    {
        static char upper[64];
        size_t k;

        for (k = 0; flags[k] && k < sizeof(upper) - 1; k++)
            upper[k] = (char)toupper((unsigned char)flags[k]);
        upper[k] = '\0';
        if (flags[k] == '\0')   /* a longer code stays as typed, so the length check refuses it */
            flags = upper;
    }
    /* Check the code before the options below decode and re-encode it into a valid one. */
    if (!dwr_flags_valid(flags))
        return 1;

    uint8_t raw[28] = {0};
    dwr_decode_flags(flags, raw);
    /* Free Charlock from the command line (or an AP patch) goes in before the 1st normalize, which forces No Armor
     * and No Sword on from that bit. */
    if (free_charlock >= 0)
        raw[11] = (uint8_t)((raw[11] & 0xfd) | (free_charlock ? 0x02 : 0));
    uint8_t raw_before[28];
    memcpy(raw_before, raw, sizeof(raw));
    /* Dropdown values no option uses get their normal setting here, as on the site, so the file name and the
     * race card show the code the ROM is built from. dwr_randomize then finds nothing left to change. */
    /* The last letter of a 45 letter code holds 1 bit past byte 27; if it is set the code is not one the site makes. */
    const char last = flags[44];
    const int last_index = last >= 'A' && last <= 'Z' ? last - 'A' : last - '2' + 26;
    BOOL odd_flags = dwr_normalize_flags(raw);
    if (strlen(flags) == 45 && (last_index & 1))
        odd_flags = TRUE;
    if (odd_flags)
        printf("Some flag values are not recognized or break a rule (for example a shuffle with Generated Map), so those options use their normal setting.\n");
    /* Forced bits (Free Charlock turns No Armor and No Sword on) are not a repair, but the code must show them. */
    const BOOL forced = memcmp(raw_before, raw, sizeof(raw)) != 0;
    /* A cap or level with Run Bank off is cleared below even when no option is given, so a code gives the
     * same flags and file name with or without other options. */
    if (odd_flags || forced || bank_cap || bank_level >= 0 || encounters >= 0 || quick_spell >= 0 || quick_swap >= 0 || no_blink >= 0 || fast_hills >= 0 || key_herb >= 0 || free_charlock >= 0 || auto_return >= 0 || responsive >= 0 || auto_stairs >= 0 || auto_doors >= 0 || biome >= 0 || z2_map >= 0 || lock_tantegel >= 0 || shuffle >= 0 ||
            gen_map >= 0 || no_sword >= 0 || big_radiant >= 0 || torch_crits >= 0 || dl2_box >= 0 || princess_coords >= 0 || x_spot >= 0 ||
            run_bank >= 0 || safe_start >= 0 || fast_flute >= 0 || discard_flute >= 0 || no_shake >= 0 ||
            no_spell_flash >= 0 || no_red_flash >= 0 || no_music >= 0 || dont_mute_jingles >= 0 || skip_credits >= 0 || menu_wrap >= 0 ||
            (!(raw[11] & 0x0c) && (raw[12] || (raw[14] & 0x01))) ||
            (!(raw[11] & 0x01) && (raw[26] & 0x80)) ||
            (raw[27] & ~FLAGS_27_USED)) {
        int length;
        if (gen_map >= 0)
            raw[0] = (uint8_t)((raw[0] & 0xfc) | gen_map);
        if (no_sword >= 0)
            raw[27] = (uint8_t)((raw[27] & 0x3f) | (no_sword << 6));
        if (big_radiant >= 0)
            raw[27] = (uint8_t)((raw[27] & 0xdf) | (big_radiant ? 0x20 : 0));
        if (torch_crits >= 0)
            raw[27] = (uint8_t)((raw[27] & 0xef) | (torch_crits ? 0x10 : 0));
        if (dl2_box >= 0)
            raw[27] = (uint8_t)((raw[27] & 0xf7) | (dl2_box ? 0x08 : 0));
        if (princess_coords >= 0)
            raw[27] = (uint8_t)((raw[27] & 0xfb) | (princess_coords ? 0x04 : 0));
        if (x_spot >= 0)
            raw[27] = (uint8_t)((raw[27] & 0xfd) | (x_spot ? 0x02 : 0));
        if (bank_cap)
            raw[12] = (uint8_t)((raw[12] & 0x80) | (bank_cap == 9 ? 0 : bank_cap));   /* 9 is the default, written as 0 like the site */
        if (bank_level >= 0) {
            raw[12] = (uint8_t)((raw[12] & 0x7f) | ((bank_level & 2) << 6));
            raw[14] = (uint8_t)((raw[14] & 0xfe) | (bank_level & 1));
        }
        if (encounters >= 0) {
            raw[3] = (uint8_t)((raw[3] & 0xfe) | ((encounters >> 1) & 1));
            raw[6] = (uint8_t)((raw[6] & 0xfe) | (encounters & 1));
        }
        if (key_herb >= 0)
            raw[8] = (uint8_t)((raw[8] & 0xef) | (key_herb ? 0x10 : 0));
        if (responsive >= 0)
            raw[6] = (uint8_t)((raw[6] & 0xfd) | (responsive ? 0x02 : 0));
        if (auto_return >= 0)
            raw[3] = (uint8_t)((raw[3] & 0xfd) | (auto_return ? 0x02 : 0));
        if (auto_stairs >= 0)
            raw[22] = (uint8_t)((raw[22] & 0xef) | (auto_stairs ? 0x10 : 0));
        if (auto_doors >= 0)
            raw[26] = (uint8_t)((raw[26] & 0xfe) | (auto_doors ? 0x01 : 0));
        /* The bits are those in common/dwr.h. For pairs, the low bit is on and the high bit is random. */
        if (run_bank >= 0)
            raw[11] = (uint8_t)((raw[11] & 0xf3) | (run_bank << 2));
        if (!(raw[11] & 0x0c)) {   /* no cap or level without Run Bank, as on the site */
            if (bank_cap || bank_level >= 0)
                fprintf(stderr, "Run Bank is off, so --bank-cap and --bank-level are ignored.\n");
            raw[12] = 0;
            raw[14] &= 0xfe;
        }
        if (safe_start >= 0)
            raw[8] = (uint8_t)((raw[8] & 0xdf) | (safe_start ? 0x20 : 0));
        if (fast_flute >= 0)   /* stored inverted: 0 is on */
            raw[22] = (uint8_t)((raw[22] & 0xdf) | (fast_flute ? 0 : 0x20));
        if (discard_flute >= 0)
            raw[18] = (uint8_t)((raw[18] & 0xe7) | (discard_flute << 3));
        if (no_shake >= 0)
            raw[14] = (uint8_t)((raw[14] & 0xfd) | (no_shake ? 0x02 : 0));
        if (no_spell_flash >= 0)
            raw[14] = (uint8_t)((raw[14] & 0xdf) | (no_spell_flash ? 0x20 : 0));
        if (no_music >= 0)
            raw[14] = (uint8_t)((raw[14] & 0xbf) | (no_music ? 0x40 : 0));
        if (skip_credits >= 0)
            raw[14] = (uint8_t)((raw[14] & 0xfb) | (skip_credits ? 0x04 : 0));
        if (dont_mute_jingles >= 0)
            raw[16] = (uint8_t)((raw[16] & 0xef) | (dont_mute_jingles ? 0x10 : 0));
        if (no_red_flash >= 0)
            raw[17] = (uint8_t)((raw[17] & 0x7f) | (no_red_flash ? 0x80 : 0));
        if (menu_wrap >= 0)
            raw[3] = (uint8_t)((raw[3] & 0x3f) | (menu_wrap ? 0x40 : 0));
        if (quick_spell >= 0)
            raw[11] = (uint8_t)((raw[11] & 0xfe) | (quick_spell ? 0x01 : 0));
        if (quick_swap >= 0)
            raw[26] = (uint8_t)((raw[26] & 0x7f) | (quick_swap ? 0x80 : 0));
        /* Swap Quick Spell needs Quick Spell, as on the site, so the code and file name match it. */
        if (!(raw[11] & 0x01))
            raw[26] &= 0x7f;
        if (no_blink >= 0)
            raw[26] = (uint8_t)((raw[26] & 0xbf) | (no_blink ? 0x40 : 0));
        if (fast_hills >= 0)
            raw[26] = (uint8_t)((raw[26] & 0xdf) | (fast_hills ? 0x20 : 0));
        /* Z2 Map: 0x10 on, 0x0c shuffle (1 Lite, 2 Deep), 0x02 Lock Tantegel. The rules between them (no shuffle or lock
         * with Random Map, the lock needs Deep or Lite on the Zelda II map) are in dwr_normalize_flags. */
        if (z2_map >= 0) {
            /* off clears only the map bit, so a Vanilla shuffle and lock survive */
            raw[26] &= (uint8_t)(z2_map ? ~0x1c : ~0x10);
            if (z2_map)
                raw[26] |= (uint8_t)(0x10 | ((z2_map - 1) << 2));
        }
        if (shuffle >= 0)
            raw[26] = (uint8_t)((raw[26] & 0xf3) | (shuffle << 2));
        if (lock_tantegel >= 0)
            raw[26] = (uint8_t)((raw[26] & 0xfd) | (lock_tantegel ? 0x02 : 0));
        {
            const uint8_t z2_before = raw[26];
            BOOL odd_z2 = dwr_normalize_flags(raw);
            if (odd_z2 && raw[26] == z2_before)
                fprintf(stderr, "Some flag values are not recognized or break a rule, so those options use their normal setting.\n");
            if (raw[26] != z2_before) {
                if (gen_map > 0)
                    fprintf(stderr, "Note: --generated-map on cleared conflicting map options (--z2-map, --shuffle, --lock-tantegel).\n");
                else
                    fprintf(stderr, "Some map options conflict and are ignored: --z2-map, --shuffle and --lock-tantegel cannot go with Generated Map, and --lock-tantegel needs Deep, or Lite on the Zelda II map.\n");
            }
        }
        if (biome >= 0) {
            if (!(raw[0] & 0x03)) {
                fprintf(stderr, "--biome needs Generated Map on in the flags; without it the map is the original one.\n");
            } else {
                raw[2] &= (uint8_t)~0x33;
                raw[25] = 0;
                if (biome == BIOME_COUNT)
                    raw[25] = BIOME_RANDOM;
                else if (biome >= 4)
                    raw[25] = (uint8_t)biome;
                else
                    raw[2] |= (uint8_t)(((biome & 2) << 3) | (biome & 1));
            }
        }
        /* Byte 25 (the biome number) and byte 26 only go in the code when set, so old codes stay 40
         * characters. The top 2 bits of byte 26 fit in the 42nd character; the others need 44, and the low bits of byte 27 need 45. */
        raw[27] &= FLAGS_27_USED;
        length = FLAG_CODE_LENGTH(raw);
        base32_encode(raw, 28, (uint8_t *)encoded);   /* then cut to the length */
        encoded[length] = '\0';
        flags = encoded;
        if (odd_flags)
            printf("Fixed flag code (the code you gave was repaired): %s\n", flags);
    }

    printf("Randomizing using seed: %"PRIu64" with flags %s\n", seed, flags);

    const uint64_t crc = dwr_randomize(input_file, seed, flags, sprite, output_dir);
    if (!crc) {
        print_map_failure_help(flags);
        return 1;
    }
    if (race_card)
        print_race_card(flags, seed, crc, spoiler_on);

    return 0;
}

