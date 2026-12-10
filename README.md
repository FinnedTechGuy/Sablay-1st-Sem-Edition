# SABLAY - 1st Sem Edition (`sablay_FINALE`)

Final machine problem project for CMSC 11 and Math 153. A 2D retro platformer written in C99 using raylib 5.5 about surviving 1st semester at UP Tacloban. You play as Isko and try to clear all 6 courses without reaching 5.00 GWA, 3 slips, or running out of time.

## Stages in the game
1. **NSTP 1** - Push the crate onto the plate, stomp the Goomba, and ride the blue platform to the exit.
2. **SCI 10** - Low-gravity stage (`0.55x`), dodge purple energy orbs and activate Step 1 then Step 2.
3. **MATH 18** - Solve `x^2 - 5x + 6 = 0`; avoid the fake root `x = 1` and step on the real roots `2` and `3`.
4. **CMSC 56** - Toggle switches `A`, `B`, and `C` (step on them or press `E`) until `(A AND B) OR (NOT C)` evaluates to TRUE.
5. **P.E. 1** - Vault 5 hurdles, dodge enemies, cross moving bridges, and ring all 3 bells to unlock the door.
6. **CMSC 11 (Final Stage)** - Climb 5 red girder tiers while jumping over rolling barrels thrown by the professor. Reach the top girder to make him admit defeat, then touch his sprite to graduate.

## Controls
- `A` / `D` or `Left` / `Right` - Move left / right (and push crate in Stage 1)
- `W` / `Space` / `Up` - Jump or climb up ladders
- `S` / `Down` - Climb down ladders
- `E` / `Enter` / `Space` - Interact with switches and menu options
- `Esc` / `P` (or click `||` at the top right) - Pause game

## How to build and run
Make sure you have MSYS2 UCRT64 with `gcc`, `raylib`, and `make` installed, then run inside the project folder:

```bash
make clean
make
./sablay_week3.exe
```

Or on Windows, double-click `sablay_week3.exe` next to `assets/` (or install via `SABLAY_Setup.exe` if using the packaged Windows installer).

To run the automated hidden-window asset and audio check:
```bash
make test
```

## Devlog
- **Replaced hardcoded campus drawing with image assets**: Moved from manual pixel drawing (`buildCampusBg()`) to `loadFilteredTex()` loading `assets/campus_bg.jpg` and stage backdrops `stage1_bg.jpg` to `stage5_bg.jpg`.
- **Crisp text without dark overlays**: Added an 8-direction outline + drop shadow in `drawOutlinedText()` and double-halo `drawMenuOptions()` so menus read cleanly over bright campus art.
- **Separated X/Y physics & crate pushing**: Fixed corner snags and unwanted crate dragging by resolving X-axis movement + `side_push` checks before Y-axis gravity, and letting thin ledges act as one-way drop-through platforms.
- **Pause handling & damage invulnerability**: Disabled raylib's default `ESC` quit with `SetExitKey(KEY_NULL)` so `ESC` opens Pause, and added a `1.25s` `invuln_timer` so a single hit does not drain all 3 slips at once.
- **Stages 3–6 & Boss Finale**: Built in-level Math 18, CMSC 56, and P.E. 1 puzzles, then added Stage 6's 5-tier tower (`104px` spacing), `boss_state` (throwing -> defeat -> broken down), and gated barrel throws via `findFreeStage6Slot()` so no empty throw animation plays.
- **Sprite sheet pipeline & checkerboard cleanup**: Switched from static test sprites to animated `RGBA` PNG sheets (`isko_sheet.png`, `goomba_sheet.png`, `orb_sheet.png`, `barrel_sheet.png`, `boss_sheet.png`) sliced via `drawSheetCell()`, cleaned with edge-only flood-fill so tiny details like eyes and the professor's diploma stayed intact.
- **Checkpoint Continue fix & HUD polish**: Upgraded `save_profile.txt` to 8 keys (`current_stage`, `saved_gwa`, `saved_score`, `saved_papers` bitmask) with legacy 5-key fallback (`rewind(file)`), and aligned the single-row `64px` top HUD with white/yellow styling.

## References
- **raylib 5.5 (`rcore`, `rtextures`, `rshapes`, `rtext`, `raudio`)**: [raylib Cheatsheet](https://www.raylib.com/cheatsheet/cheatsheet.html) and [raylib Examples](https://www.raylib.com/examples.html) (`InitWindow`, `SetWindowIcon`, `SetExitKey`, `LoadTexture`, `DrawTexturePro`, `Wave`, `LoadSoundFromWave`, `DrawText`).
- **2D Platformer Architecture**: [raylib `core_2d_camera_platformer.c`](https://github.com/raysan5/raylib/blob/master/examples/core/core_2d_camera_platformer.c) and [raysan5/raylib-games (`platformer.c`)](https://github.com/raysan5/raylib-games) for AABB gravity/platformer loop structure.
- **Early Character Sprite Reference**: [Ozzbit Games — Action Platformer Character Template](https://ozzbit-games.itch.io/action-platformer-character-template) (used during initial prototype before final custom PNG sprite sheets).
- **C99 & Build Toolchain**: [MSYS2 UCRT64](https://www.msys2.org/) (`gcc -std=c99 -Wall -Wextra -Werror -g`, GNU `make`, `windres`), `<stdio.h>`, `<string.h>`, `<math.h>`, and `<stdbool.h>`.
- **Project Source Files**: `include/game.h` (structs & APIs), `src/core.c` (pure-C game logic & save I/O), `src/main.c` (raylib loop, `drawSheetCell()`, and `makeTone()` 8-bit synth).
