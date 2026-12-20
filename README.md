# Leonida Field Guide

Leonida Field Guide is a Linux PengVIn mod for GTA VI that adds native map
markers and legend entries to the **Exploration** tab. It uses in-game data
and works offline.

- Find stunt jumps, knife flights, base jumps and WAiNK locations. Incomplete
  entries appear first in purple, followed by completed entries in white.
- Browse uncollected cards by set. Gold pins disappear when you pick up a card.
  The startup scan locates 342 of 480 cards across all 18 sets. Additional
  cards can appear as you explore.

**Compatibility** — Linux x86-64, PengVIn, game build `game_scarlett_master 1.0.2.1`.

## Build and test

Use CMake 3.30 or later and Clang with C++26 support. The default SDK path
assumes a sibling PengVIn checkout. Override it at configure time with
`-DSDK=/path/to/PengVIn/crates/pengvin-mod/include`.

```sh
cmake -S . -B build -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Installation

1. Close the game.
2. Create `~/.local/share/PengVIn/mods/leonida-field-guide/` if it doesn't exist.
3. Copy `libleonida_field_guide.so` and `mod.toml` from `dist/` into that folder.
4. Enable **Leonida Field Guide** in the PengVIn launcher and start the game.
