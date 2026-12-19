# Repository Guidelines

## Project Description

Leonida Field Guide is a PengVIn mod for GTA VI that enables/creates map markers for all collectibles/discoverables in the game.

## Implementation Preferences

- Be idiomatic and concise.
- Use modern C++26 features supported by the project toolchain.
- Prefer standard library facilities over custom helpers where practical.

## Build System

- Use CMake and Clang.
- Target C++26.
- Keep build configuration simple and reproducible.
- Prefer target-scoped compile options, definitions, and include paths.
- Avoid global compiler flags where target-specific configuration is sufficient.

## Scope Discipline

- Make focused changes that solve the requested problem.
- Do not add unrelated features or large refactors unless they materially simplify the requested work.
- Preserve existing working behavior while extending the project.

## Formatting

- After editing a source file format it with `clang-format`
- Always use conventional commits in lowercase

## Layout and verification

- Keep implementation in `src/` and tests in `tests/`.
- Follow the CMake and CTest commands in `README.md`. Keep generated files in `build/` and package only the shared library and manifest in `dist/`.
- Update `CATEGORIES.md` when native or custom marker coverage changes.

## Marker lifecycle

- For pickups that leave their spot, show only uncollected items. Remove the pin and legend row when collected. This includes unique weapons, standout vehicles, collectible cards and meteorites.
- For persistent scan targets and challenges, keep completed locations visible. Show incomplete entries first in purple and completed entries below them in white. Preserve distance order within each group.
