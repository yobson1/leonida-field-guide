# Leonida Field Guide

Leonida Field Guide is a Linux PengVIn mod for GTA VI that adds native map
markers and legend entries to the **Exploration** tab. It uses in-game data
and works offline.

- Find stunt jumps, knife flights, base jumps and WAiNK locations. Incomplete
  entries appear first in purple, followed by completed entries in white.
- Browse uncollected cards by set. Gold pins disappear when you pick up a card.
  Includes all 480 card locations across all 18 sets.
- Find 296 meteorites and 125 cocaine flamingos.
  Each has a numbered entry under Exploration → Collectors.

**Compatibility** — Linux x86-64, PengVIn, game build `game_scarlett_master 1.0.2.1`.

## Build and test

Use CMake 3.30 or later and Clang with C++26 support. The default SDK path
assumes a sibling PengVIn checkout. Override it at configure time with
`-DSDK=/path/to/PengVIn/crates/pengvin-mod/include`.

```sh
cmake -S . -B build -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release -DGUIDE_SCAN_CARDS=OFF -DGUIDE_CARD_TOUR=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Installation

1. Close the game.
2. Create `~/.local/share/PengVIn/mods/leonida-field-guide/` if it doesn't exist.
3. Copy `libleonida_field_guide.so` and `mod.toml` from `dist/` into that folder.
4. Enable **Leonida Field Guide** in the PengVIn launcher and start the game.

## Visibility settings

PengVIn’s mod settings let you toggle cards, meteorites, flamingos and individual Exploration
categories. Collected pickups always disappear. Completed stunts and scanned
locations stay visible. Reopen the map to refresh cached legend rows after
changing categories.

Each pickup category defaults to 100 m on the minimap and 50 m in Quick Navigation
(Z or D-pad down). Set a range to zero to hide its pins on that display.
The minimap still shows the selected destination. The game controls compass
visibility. Distance limits leave the pause map unrestricted.

## Card scan mode

For diagnostics, build with the optional scanner enabled.

```sh
cmake -S . -B build -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release -DGUIDE_SCAN_CARDS=ON -DGUIDE_CARD_TOUR=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Install the files from `dist/` as above, load a save and stay in gameplay
until the log shows `interior complete`. Scanning can take several minutes
and cause stuttering. Follow the scan on Linux with

```sh
tail -f ~/.local/share/PengVIn/mods/.pengvin/logs/leonida-field-guide.log
```

If the log says `restart to resume`, restart the game and load a save.
The scanner skips the regional pass when it can resume the map pass from
`card-scan.resume` in the mod data directory. Keep all scan logs for the
coordinates. The checkpoint stores IDs and progress and clears on completion.

The final `metadata complete` line reports unique card IDs found across
all passes, including collected cards. The scanner reports other collectibles separately under
`attachment`, with counts for the current session. For individual names,
optionally place `scan-names.tsv` in the mod data directory. Each line
contains a hexadecimal collectible ID, a tab and a display name. Names
are only used for logging. Map pins use the positions compiled into the mod and your save’s
collection status.

CMake remembers this option. To return to normal play, run the **Build and
test** commands with `-DGUIDE_SCAN_CARDS=OFF` and reinstall the files from
`dist/`.
