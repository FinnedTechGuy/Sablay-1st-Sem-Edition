# SABLAY - 1st Sem Edition (sablay_FINALE)

Final machine problem project for CMSC 11. Its a 2D platformer written in C using raylib 5.5 about surviving 1st semester in UP Tacloban. You play as Isko and try to finish all 6 courses without getting a 5.00 GWA or 3 slips, or running out of time.

## Stages in the game
1. NSTP 1 - push the crate onto the plate, stomp the goomba, and ride the blue platform to the exit
2. SCI 10 - lower gravity stage, dodge the purple energy balls and step on plate 1 then plate 2
3. MATH 18 - solve x^2 - 5x + 6 = 0, dont step on x=1 or you get penalized, step on the 2 real roots (2 and 3)
4. CMSC 56 - flip the A B C switches (step on them or press E) until the logic equation becomes TRUE
5. P.E. 1 - jump over the hurdles, dodge enemies and ring all 3 bells to open the door
6. CMSC 11 (Final Stage) - climb the 5 levels while jumping over barrels thrown by the prof. Once you reach the very top platform the prof admit's defeat and you just touch him to finish the game

## Controls
- A / D or Arrow Keys - move left / right (and push crate in stage 1)
- W / Space / Up - jump or climb up ladders
- S / Down - climb down ladders
- E / Enter / Space - interact with switches and menu options
- Esc / P (or click || at the top right) - pause game

## How to build and run
Make sure you have MSYS2 UCRT64 with gcc and raylib installed, and run inside the `sablay_FINALE` folder:

```bash
make clean
make
./sablay_week3.exe
```

Or if you just want to play directly on Windows, double click `sablay_week3.exe` (just keep it next to the assets folder so the images load's properly).

To run the quick window/asset check:
```bash
make test
```

## Notes / Credits
- Built with C99 and raylib 5.5 (used the raylib cheatsheet for window, textures, shapes, text, and audio)
- Main files is `include/game.h`, `src/core.c`, and `src/main.c`
- Progress, GWA, score and audio volume saves automatically to save_profile.txt when you quit or finish a stage

