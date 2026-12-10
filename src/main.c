#include "game.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* loading textures and 8bit sound's */

static Texture2D loadFilteredTex(const char *path, int filter) {
    if (!FileExists(path)) {
        return (Texture2D){0};
    }
    Texture2D tex = LoadTexture(path);
    SetTextureFilter(tex, filter);
    return tex;
}

static Sound makeTone(float start_freq, float end_freq, float duration, int wave_type) {
    const unsigned int sample_rate = 22050;
    const unsigned int sample_count = (unsigned int)(duration * 22050.0f);
    short *samples = (short *)MemAlloc(sample_count * sizeof(short));
    float phase = 0.0f;

    for (unsigned int i = 0; i < sample_count && samples != NULL; i++) {
        float progress = (float)i / (float)sample_count;
        float freq = start_freq + (end_freq - start_freq) * progress;
        phase += freq / (float)sample_rate;
        if (phase >= 1.0f) {
            phase -= floorf(phase);
        }

        float value = 0.0f;
        if (wave_type == 0) {
            value = (phase < 0.5f) ? 1.0f : -1.0f;
        } else if (wave_type == 1) {
            value = 1.0f - 4.0f * fabsf(phase - 0.5f);
        } else {
            value = ((i * 1103515245u) & 0x4000u) ? 0.8f : -0.8f;
        }

        samples[i] = (short)(value * (1.0f - progress) * 8500.0f);
    }

    Wave wave = {sample_count, sample_rate, 16, 1, samples};
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

/* text outlnes and menu boxs */

static void drawOutlinedText(const char *text, int x, int y, int size, Color fg, Color outline) {
    for (int dy = -2; dy <= 2; dy += 2) {
        for (int dx = -2; dx <= 2; dx += 2) {
            if (dx != 0 || dy != 0) {
                DrawText(text, x + dx, y + dy, size, outline);
            }
        }
    }
    DrawText(text, x + 3, y + 3, size, outline);
    DrawText(text, x, y, size, fg);
}

static void drawCenteredText(const char *text, int y, int size, Color fg, Color outline) {
    int x = (SCREEN_W - MeasureText(text, size)) / 2;
    drawOutlinedText(text, x, y, size, fg, outline);
}

static void drawMenuOptions(const char **items, int count, int cursor, int y_start, int gap, Color highlight) {
    for (int i = 0; i < count; i++) {
        const char *prefix = (cursor == i) ? ">" : " ";
        const char *line = TextFormat("%s %s", prefix, items[i]);
        int x = (SCREEN_W - MeasureText(line, 26)) / 2;
        int y = y_start + i * gap;
        Color color = (cursor == i) ? highlight : WHITE;

        drawOutlinedText(line, x, y, 26, color, BLACK);
    }
}

static void drawSablayBox(Rectangle box) {
    DrawRectangleRec(box, (Color){20, 22, 34, 242});
    DrawRectangleLinesEx(box, 2, (Color){212, 172, 56, 255});
}

/* input handler's for menu and screens */

static void updateMenuInput(GameState *game, bool up, bool down, bool confirm) {
    if (up) {
        game->menu_cursor = (game->menu_cursor + 4) % 5;
        game->play_sfx[SFX_MOVE] = true;
    }
    if (down) {
        game->menu_cursor = (game->menu_cursor + 1) % 5;
        game->play_sfx[SFX_MOVE] = true;
    }
    if (!confirm) {
        return;
    }

    game->play_sfx[SFX_SELECT] = true;
    if (game->menu_cursor == 0) {
        startNewRun(game, 1);
        game->scene = SCENE_BRIEFING;
    } else if (game->menu_cursor == 1) {
        continueSavedRun(game);
        game->scene = SCENE_BRIEFING;
    } else if (game->menu_cursor == 2) {
        game->settings_cursor = 0;
        game->settings_back = SCENE_MENU;
        game->scene = SCENE_SETTINGS;
    } else if (game->menu_cursor == 3) {
        game->scene = SCENE_REFERENCES;
    } else {
        game->should_exit = true;
    }
}

static void updateSettingsInput(GameState *game, bool audio_ok, bool up, bool down) {
    if (up) {
        game->settings_cursor = (game->settings_cursor + 2) % 3;
        game->play_sfx[SFX_MOVE] = true;
    }
    if (down) {
        game->settings_cursor = (game->settings_cursor + 1) % 3;
        game->play_sfx[SFX_MOVE] = true;
    }

    int delta = 0;
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) delta = 10;
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) delta = -10;

    if (delta != 0 && game->settings_cursor == 0) {
        game->master_volume += delta;
        if (game->master_volume < 0) game->master_volume = 0;
        if (game->master_volume > 100) game->master_volume = 100;
        if (audio_ok) SetMasterVolume((float)game->master_volume / 100.0f);
        game->play_sfx[SFX_MOVE] = true;
    } else if (delta != 0 && game->settings_cursor == 1) {
        game->sfx_volume += delta;
        if (game->sfx_volume < 0) game->sfx_volume = 0;
        if (game->sfx_volume > 100) game->sfx_volume = 100;
        game->play_sfx[SFX_MOVE] = true;
    }

    bool exit_settings = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) ||
                         (IsKeyPressed(KEY_SPACE) && game->settings_cursor == 2);
    if (exit_settings) {
        saveProfile(game, SAVE_PATH);
        game->play_sfx[SFX_SELECT] = true;
        game->scene = game->settings_back;
    }
}

static void updateGameInput(GameState *game, bool up, bool down, bool confirm, float dt) {
    Rectangle gear_btn = {SCREEN_W - 50, 12, 38, 40};
    bool clicked_gear = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                        CheckCollisionPointRec(GetMousePosition(), gear_btn);

    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || clicked_gear) {
        game->paused = !game->paused;
        game->pause_cursor = 0;
        game->play_sfx[SFX_MOVE] = true;
        return;
    }

    if (game->paused) {
        if (up) {
            game->pause_cursor = (game->pause_cursor + 3) % 4;
            game->play_sfx[SFX_MOVE] = true;
        }
        if (down) {
            game->pause_cursor = (game->pause_cursor + 1) % 4;
            game->play_sfx[SFX_MOVE] = true;
        }
        if (!confirm) {
            return;
        }

        game->play_sfx[SFX_SELECT] = true;
        if (game->pause_cursor == 0) {
            game->paused = false;
        } else if (game->pause_cursor == 1) {
            game->settings_cursor = 0;
            game->settings_back = SCENE_GAME;
            game->scene = SCENE_SETTINGS;
        } else if (game->pause_cursor == 2) {
            game->paused = false;
            retakeCurrentStage(game);
        } else {
            saveCheckpoint(game);
            game->paused = false;
            game->scene = SCENE_MENU;
        }
        return;
    }

    InputState input = {
        .left     = IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT),
        .right    = IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT),
        .up       = IsKeyDown(KEY_W) || IsKeyDown(KEY_UP),
        .down     = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN),
        .jump     = IsKeyPressed(KEY_W) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_UP),
        .interact = IsKeyPressed(KEY_E)
    };
    updateStageGameplay(game, &input, dt);
}

/* drawing screens, sprites and hud */

static void drawFullBg(Texture2D bg, Color tint) {
    if (bg.id == 0) {
        ClearBackground((Color){20, 22, 34, 255});
        return;
    }
    Rectangle src = {0, 0, (float)bg.width, (float)bg.height};
    Rectangle dst = {0, 0, SCREEN_W, SCREEN_H};
    DrawTexturePro(bg, src, dst, (Vector2){0, 0}, 0.0f, tint);
}

static void drawMenuScreen(const GameState *game, Texture2D bg) {
    drawFullBg(bg, WHITE);
    const char *options[5] = {"NEW GAME", "CONTINUE", "SETTINGS", "REFERENCES", "EXIT"};
    drawMenuOptions(options, 5, game->menu_cursor, 342, 36, YELLOW);

    DrawRectangle(0, SCREEN_H - 44, SCREEN_W, 44, (Color){16, 16, 22, 220});
    drawOutlinedText(TextFormat("BEST SCORE: %04d", game->best_score), 22, SCREEN_H - 32, 22, WHITE, BLACK);
    const char *gwa_text = TextFormat("GWA: %.2f %s", (double)game->best_gwa, laudeTag(game->best_gwa, true));
    drawOutlinedText(gwa_text, SCREEN_W - MeasureText(gwa_text, 22) - 22, SCREEN_H - 32, 22, WHITE, BLACK);
}

static void drawReferencesScreen(Texture2D bg) {
    drawFullBg(bg, (Color){185, 185, 195, 255});
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){12, 14, 22, 165});
    drawCenteredText("REFERENCES & CREDITS", 22, 36, YELLOW, BLACK);

    drawSablayBox((Rectangle){48, 70, 864, 424});
    drawOutlinedText("CREATORS", 84, 92, 20, YELLOW, BLACK);
    drawOutlinedText("- Rhain Winfred B. Cuaton | Lead Backend & Design", 84, 122, 17, WHITE, BLACK);
    drawOutlinedText("- Jacob Russel L. Carreon | Frontend & UI Programmer", 84, 148, 17, WHITE, BLACK);
    drawOutlinedText("- Wayne Miguel O. Maceda  | Level & Asset Designer", 84, 174, 17, WHITE, BLACK);

    drawOutlinedText("REFERENCES", 84, 220, 20, YELLOW, BLACK);
    drawOutlinedText("- Ramon Santamaria (raysan5) - raylib 5.5 & C99 examples", 84, 250, 17, WHITE, BLACK);
    drawOutlinedText("- Ozzbit Games - Platformer Template (early sprite ref)", 84, 276, 17, WHITE, BLACK);
    drawOutlinedText("- MSYS2 & GNU Project - UCRT64 GCC, Make & windres", 84, 302, 17, WHITE, BLACK);
    /* Add extra references below if needed (fits down to y=468) */

    drawCenteredText("Big thanks to Sir Ultra and Sir Ramirez!", 506, 19, YELLOW, BLACK);
    drawCenteredText("[ENTER / E / ESC]: RETURN TO MENU", SCREEN_H - 32, 16, WHITE, BLACK);
}

static void drawSettingsScreen(const GameState *game, Texture2D bg) {
    drawFullBg(bg, (Color){185, 185, 195, 255});
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){12, 14, 22, 145});
    drawCenteredText("AUDIO SETTINGS", 78, 44, YELLOW, BLACK);

    DrawRectangle((SCREEN_W - 560) / 2, 164, 560, 240, (Color){20, 22, 34, 225});
    const char *rows[3] = {
        TextFormat("MASTER VOLUME: [ < %3d%% > ]", game->master_volume),
        TextFormat("SFX VOLUME:    [ < %3d%% > ]", game->sfx_volume),
        "BACK"
    };
    drawMenuOptions(rows, 3, game->settings_cursor, 204, 64, YELLOW);
    drawCenteredText("[LEFT / RIGHT]: ADJUST | [ENTER / ESC]: SAVE & EXIT", SCREEN_H - 34, 18, WHITE, BLACK);
}

static void drawBriefingScreen(const GameState *game, Texture2D bg) {
    drawFullBg(bg, (Color){130, 130, 145, 255});
    drawSablayBox((Rectangle){(SCREEN_W - 680) / 2.0f, 120, 680, 320});

    drawCenteredText(TextFormat("COURSE %d OF %d - %s (%s)", game->stage.course_id, TOTAL_STAGES, game->stage.code, game->stage.subtitle), 156, 20, WHITE, BLACK);
    drawCenteredText(game->stage.title, 196, 26, YELLOW, BLACK);
    drawCenteredText(game->stage.hint, 254, 17, WHITE, BLACK);
    drawCenteredText(TextFormat("TIME: %.0fs | GRAVITY: %.2fx | GWA: %.2f", (double)game->stage.time_limit, (double)game->stage.gravity_scale, (double)game->isko.gwa), 312, 18, WHITE, BLACK);
    drawCenteredText("PRESS [ENTER] OR [E] TO BEGIN COURSE", 376, 22, YELLOW, BLACK);
}

static void drawSheetCell(Texture2D tex, int cols, int rows, int col, int row, Rectangle dst, bool flip_x) {
    float cw = (float)tex.width / (float)cols;
    float ch = (float)tex.height / (float)rows;
    DrawTexturePro(tex,
                   (Rectangle){(float)col * cw, (float)row * ch, flip_x ? -cw : cw, ch},
                   dst, (Vector2){0, 0}, 0.0f, WHITE);
}

static void drawGameScreen(const GameState *game, Texture2D stage_bg[TOTAL_STAGES],
                           Texture2D isko_sheet, Texture2D boss_tex, Texture2D barrel_tex,
                           Texture2D orb_tex, Texture2D goomba_tex) {
    const Stage *stage = &game->stage;
    const Player *player = &game->isko;

    Texture2D sbg = stage_bg[stage->course_id - 1];
    if (sbg.id != 0) {
        DrawTexturePro(sbg, (Rectangle){0, 0, (float)sbg.width, (float)sbg.height},
                       (Rectangle){0, HUD_H, SCREEN_W, SCREEN_H - HUD_H}, (Vector2){0, 0}, 0.0f, WHITE);
    } else {
        DrawRectangleGradientV(0, HUD_H, SCREEN_W, SCREEN_H - HUD_H, (Color){18, 12, 26, 255}, (Color){36, 16, 28, 255});
    }

    if (stage->course_id == 3) {
        DrawRectangle(286, 80, 388, 68, (Color){26, 78, 48, 255});
        DrawRectangleLinesEx((Rectangle){286, 80, 388, 68}, 4, (Color){126, 82, 42, 255});
        drawCenteredText("x^2 - 5x + 6 = 0", 90, 22, WHITE, BLACK);
        drawCenteredText("Factor & step on the 2 true roots!", 118, 15, YELLOW, BLACK);
    } else if (stage->course_id == 4) {
        bool out_ok = evaluateLogicCircuit(stage);
        Color trace = out_ok ? GREEN : RED;
        DrawRectangle(240, 76, 520, 64, (Color){14, 18, 32, 225});
        DrawRectangleLinesEx((Rectangle){240, 76, 520, 64}, 3, trace);
        DrawLineEx((Vector2){240, 108}, (Vector2){78, 108}, 4, trace);
        drawOutlinedText("OUT = (A AND B) OR (NOT C)", 335, 84, 20, WHITE, BLACK);
        drawOutlinedText(TextFormat("A=%d   B=%d   C=%d   ->   OUT = %d (%s)",
                                    stage->logic_inputs[0] ? 1 : 0,
                                    stage->logic_inputs[1] ? 1 : 0,
                                    stage->logic_inputs[2] ? 1 : 0,
                                    out_ok ? 1 : 0, out_ok ? "TRUE" : "FALSE"),
                         335, 112, 17, out_ok ? YELLOW : WHITE, BLACK);
    }

    for (int i = 0; i < stage->platform_count; i++) {
        Platform p = stage->platforms[i];
        Rect2D plat = p.rect;
        if (stage->course_id == 6 && !p.is_hurdle) {
            DrawRectangle((int)plat.x, (int)plat.y, (int)plat.w, (int)plat.h, (Color){196, 32, 32, 255});
            DrawRectangleLinesEx((Rectangle){plat.x, plat.y, plat.w, plat.h}, 2, (Color){110, 12, 12, 255});
            continue;
        }
        if (p.is_hurdle) {
            DrawRectangle((int)plat.x, (int)plat.y, (int)plat.w, (int)plat.h, WHITE);
            DrawRectangle((int)plat.x, (int)plat.y, (int)plat.w, 8, RED);
            DrawRectangle((int)plat.x, (int)plat.y + 16, (int)plat.w, 6, RED);
            DrawRectangleLinesEx((Rectangle){plat.x, plat.y, plat.w, plat.h}, 2, BLACK);
        } else if (p.is_moving) {
            DrawRectangleRec((Rectangle){plat.x, plat.y, plat.w, plat.h}, (Color){36, 108, 204, 255});
            DrawRectangle((int)plat.x, (int)plat.y, (int)plat.w, 5, SKYBLUE);
            DrawRectangleLinesEx((Rectangle){plat.x, plat.y, plat.w, plat.h}, 2, BLACK);
        } else if (plat.y >= 510.0f) {
            DrawRectangleRec((Rectangle){plat.x, plat.y, plat.w, plat.h}, (Color){126, 78, 44, 255});
            DrawRectangle((int)plat.x, (int)plat.y, (int)plat.w, 8, (Color){62, 164, 58, 255});
            DrawRectangle((int)plat.x, (int)plat.y, (int)plat.w, 3, (Color){106, 206, 82, 255});
            DrawRectangle((int)plat.x, (int)plat.y, (int)plat.w, 2, BLACK);
        } else {
            DrawRectangleRec((Rectangle){plat.x, plat.y, plat.w, plat.h}, (Color){138, 92, 54, 255});
            DrawRectangle((int)plat.x, (int)plat.y, (int)plat.w, 5, (Color){68, 174, 72, 255});
            DrawRectangleLinesEx((Rectangle){plat.x, plat.y, plat.w, plat.h}, 2, BLACK);
        }
    }

    for (int i = 0; i < stage->ladder_count; i++) {
        Rect2D lad = stage->ladders[i];
        DrawRectangle((int)lad.x, (int)lad.y, 4, (int)lad.h, GOLD);
        DrawRectangle((int)(lad.x + lad.w - 4), (int)lad.y, 4, (int)lad.h, GOLD);
        for (int y = (int)lad.y + 8; y < (int)(lad.y + lad.h); y += 14) {
            DrawRectangle((int)lad.x + 4, y, (int)lad.w - 8, 4, GOLD);
        }
    }

    for (int i = 0; i < stage->plate_count; i++) {
        const Plate *plate = &stage->plates[i];
        int press_offset = plate->active ? 3 : 0;
        Color c = plate->active ? GREEN : RED;
        DrawRectangle((int)plate->rect.x, (int)plate->rect.y + press_offset, (int)plate->rect.w, (int)plate->rect.h - press_offset, c);
        drawOutlinedText(plate->label, (int)plate->rect.x, (int)plate->rect.y - 18, 13, WHITE, BLACK);
    }

    if (stage->course_id != 6) {
        Color exit_color = stage->terminal_online ? GREEN : RED;
        DrawRectangle((int)stage->exit_terminal.x, (int)stage->exit_terminal.y, 36, 48, (Color){34, 40, 52, 255});
        DrawRectangleLines((int)stage->exit_terminal.x, (int)stage->exit_terminal.y, 36, 48, exit_color);
        DrawRectangle((int)stage->exit_terminal.x + 6, (int)stage->exit_terminal.y + 8, 24, 18, exit_color);
        drawOutlinedText(stage->terminal_online ? "EXIT ON" : "LOCKED", (int)stage->exit_terminal.x - 6, (int)stage->exit_terminal.y - 18, 13, stage->terminal_online ? YELLOW : WHITE, BLACK);
    }

    if (stage->has_crate) {
        DrawRectangle((int)stage->crate.x, (int)stage->crate.y, (int)stage->crate.w, (int)stage->crate.h, (Color){178, 116, 54, 255});
        DrawRectangleLines((int)stage->crate.x, (int)stage->crate.y, (int)stage->crate.w, (int)stage->crate.h, (Color){92, 52, 18, 255});
        DrawLine((int)stage->crate.x, (int)stage->crate.y, (int)(stage->crate.x + stage->crate.w), (int)(stage->crate.y + stage->crate.h), (Color){92, 52, 18, 255});
    }

    for (int i = 0; i < stage->item_count; i++) {
        if (stage->items[i].collected) continue;
        int x = (int)stage->items[i].rect.x;
        int y = (int)(stage->items[i].rect.y + sinf(stage->items[i].phase) * 4.0f);
        if (stage->items[i].kind == 0) {
            DrawRectangle(x, y, 20, 24, RAYWHITE);
            DrawRectangleLines(x, y, 20, 24, BLACK);
            DrawRectangle(x + 4, y + 5, 10, 3, MAROON);
        } else {
            DrawRectangle(x, y + 4, 18, 16, WHITE);
            DrawRectangle(x + 2, y + 6, 14, 4, BROWN);
        }
    }

    for (int i = 0; i < stage->hazard_count; i++) {
        const Hazard *hz = &stage->hazards[i];
        if (!hz->alive && hz->stomp_timer <= 0.0f) continue;
        Rect2D h = hz->rect;
        if (hz->kind == 1) {
            if (orb_tex.id != 0) {
                int frame = ((int)floorf(hz->phase * 5.0f)) % 18;
                if (frame < 0) frame += 18;
                drawSheetCell(orb_tex, 6, 3, frame % 6, frame / 6,
                              (Rectangle){h.x - 3.0f, h.y - 3.0f, h.w + 6.0f, h.h + 6.0f}, false);
            } else {
                DrawCircle((int)(h.x + 13), (int)(h.y + 13), 12, PURPLE);
            }
        } else if (stage->course_id == 6) {
            if (barrel_tex.id != 0) {
                int frame = ((int)floorf(hz->phase * 4.0f)) & 15;
                if (hz->vx < 0.0f) {
                    frame = 15 - frame;
                }
                drawSheetCell(barrel_tex, 8, 2, frame % 8, frame / 8,
                              (Rectangle){h.x, h.y, h.w, h.h}, false);
            } else {
                float cx = h.x + 10.0f;
                float cy = h.y + 10.0f;
                float angle = hz->phase * ((hz->vx >= 0.0f) ? 1.0f : -1.0f);
                float dx = cosf(angle) * 6.0f;
                float dy = sinf(angle) * 6.0f;
                DrawCircle((int)cx, (int)cy, 10, (Color){160, 82, 32, 255});
                DrawCircleLines((int)cx, (int)cy, 10, (Color){82, 36, 10, 255});
                DrawLineEx((Vector2){cx - dx, cy - dy}, (Vector2){cx + dx, cy + dy}, 3.0f, GOLD);
            }
        } else {
            if (goomba_tex.id != 0) {
                int row = 1;
                int col = 0;
                bool flip_x = (hz->vx < 0.0f);
                if (hz->stomp_timer > 0.0f) {
                    row = 2;
                    flip_x = false;
                    if (hz->stomp_timer > 0.35f) col = 0;
                    else if (hz->stomp_timer > 0.20f) col = 1;
                    else col = 2;
                } else {
                    static const int walk_cols[4] = {0, 1, 5, 1};
                    int step = ((int)floorf(hz->phase * 2.5f)) & 3;
                    col = walk_cols[step];
                }
                drawSheetCell(goomba_tex, 6, 3, col, row,
                              (Rectangle){h.x - 7.0f, h.y + h.h - 40.0f, 40.0f, 40.0f}, flip_x);
            } else {
                DrawRectangle((int)h.x + 2, (int)h.y + 2, 22, 14, (Color){148, 56, 36, 255});
                DrawRectangle((int)h.x + 6, (int)h.y + 16, 14, 10, (Color){224, 188, 142, 255});
            }
        }
    }

    bool blink_visible = (player->invuln_timer <= 0.0f) || (((int)(player->invuln_timer * 14.0f) % 2) == 0);
    if (blink_visible) {
        if (isko_sheet.id != 0) {
            int row = 0;
            int col = (player->anim_frame / 2) % 4;
            if (player->invuln_timer > 0.90f) {
                row = 2;
                col = 5; /* hurt frame */
            } else if (!player->is_grounded && !player->on_ladder) {
                row = 2;
                if (player->vy < -80.0f) col = 1;
                else if (player->vy <= 80.0f) col = 2;
                else col = 3;
            } else if (player->on_ladder) {
                if (fabsf(player->vy) > 10.0f) {
                    row = 1;
                    col = player->anim_frame % 6;
                } else {
                    row = 2;
                    col = 1;
                }
            } else if (fabsf(player->vx) > 10.0f) {
                row = 1;
                col = player->anim_frame % 6;
            }
            float draw_w = 42.0f;
            float draw_h = 42.0f;
            float draw_x = player->x - (draw_w - player->w) * 0.5f;
            float draw_y = player->y + player->h - draw_h;
            drawSheetCell(isko_sheet, 6, 3, col, row,
                          (Rectangle){draw_x, draw_y, draw_w, draw_h}, !player->facing_right);
        } else {
            DrawRectangle((int)player->x, (int)player->y, (int)player->w, (int)player->h, SKYBLUE);
            DrawRectangleLines((int)player->x, (int)player->y, (int)player->w, (int)player->h, BLACK);
        }
    }

    if (stage->course_id == 6) {
        if (boss_tex.id != 0) {
            int row = (stage->boss_row < 0) ? 0 : ((stage->boss_row > 2) ? 2 : stage->boss_row);
            int col = (stage->boss_frame < 0) ? 0 : ((stage->boss_frame > 5) ? 5 : stage->boss_frame);
            drawSheetCell(boss_tex, 6, 3, col, row,
                          (Rectangle){stage->boss_x, stage->boss_y, 64.0f, 64.0f}, false);
        } else {
            int bx = (int)stage->boss_x;
            int by = (int)stage->boss_y;
            DrawRectangle(bx, by + 26, 28, 38, (Color){123, 17, 19, 255});
            DrawCircle(bx + 14, by + 18, 12, (Color){224, 184, 142, 255});
            DrawRectangle(bx + 20, by + 32, 20, 16, (Color){148, 76, 30, 255});
            DrawCircle(bx + 30, by + 40, 8, (Color){180, 96, 38, 255});
        }
        if (stage->boss_state == 1) {
            drawOutlinedText("I ADMIT DEFEAT!", (int)stage->boss_x + 62, (int)stage->boss_y + 12, 14, YELLOW, BLACK);
        } else if (stage->boss_state == 2) {
            drawOutlinedText("TOUCH TO PASS!", (int)stage->boss_x - 2, (int)stage->boss_y + 6, 13, YELLOW, BLACK);
        }
    }

    if (stage->banner_timer > 0.0f) {
        DrawRectangle((SCREEN_W - 560) / 2, HUD_H + 8, 560, 28, (Color){12, 14, 22, 200});
        drawCenteredText(stage->banner, HUD_H + 13, 17, YELLOW, BLACK);
    }
    drawOutlinedText("WASD/ARROWS: Move | SPACE: Jump | ESC/P: Pause", 20, SCREEN_H - 20, 12, WHITE, BLACK);

    /* top 64px hud bar */
    DrawRectangle(0, 0, SCREEN_W, HUD_H, (Color){24, 26, 36, 255});

    Color gwa_color = (player->gwa > 1.75f) ? YELLOW : WHITE;
    Color time_color = (stage->time_remaining <= 15.0f) ? YELLOW : WHITE;
    Color slips_color = (player->slips >= 2) ? YELLOW : WHITE;

    drawOutlinedText(stage->code, 20, 21, 22, YELLOW, BLACK);
    DrawRectangle(130, 16, 2, 32, (Color){50, 54, 72, 255});
    drawOutlinedText(TextFormat("GWA: %.2f", (double)player->gwa), 152, 22, 20, gwa_color, BLACK);
    drawOutlinedText(TextFormat("SLIPS: %d/3", player->slips), 274, 22, 20, slips_color, BLACK);
    drawCenteredText(TextFormat("TIME: %02ds", (int)ceilf(stage->time_remaining)), 20, 24, time_color, BLACK);
    drawOutlinedText(TextFormat("SCORE: %05d", game->total_score), 576, 22, 20, WHITE, BLACK);
    drawOutlinedText(TextFormat("PAPERS: %d/%d", player->papers, TOTAL_PAPERS), 750, 22, 20, WHITE, BLACK);
    DrawRectangle(SCREEN_W - 38, 23, 6, 18, WHITE);
    DrawRectangle(SCREEN_W - 28, 23, 6, 18, WHITE);

    if (game->paused) {
        DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){10, 10, 16, 175});
        drawSablayBox((Rectangle){(SCREEN_W - 340) / 2.0f, 160, 340, 240});
        drawCenteredText("PAUSED", 184, 30, YELLOW, BLACK);
        const char *pause_opts[4] = {"RESUME", "SETTINGS", "RETRY STAGE", "MAIN MENU"};
        drawMenuOptions(pause_opts, 4, game->pause_cursor, 236, 36, YELLOW);
    }
}

static void drawGameOverScreen(const GameState *game, Texture2D bg) {
    drawFullBg(bg, (Color){110, 100, 108, 255});
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){14, 8, 10, 150});

    Rectangle modal = {(SCREEN_W - 560) / 2.0f, 76, 560, 310};
    DrawRectangleRec(modal, (Color){248, 242, 226, 255});
    DrawRectangleLinesEx(modal, 6, (Color){118, 16, 22, 255});

    int cx = SCREEN_W / 2;
    DrawText("UNIVERSITY OF THE PHILIPPINES", cx - MeasureText("UNIVERSITY OF THE PHILIPPINES", 20) / 2, 102, 20, BLACK);
    DrawText("OFFICE OF THE UNIVERSITY REGISTRAR", cx - MeasureText("OFFICE OF THE UNIVERSITY REGISTRAR", 15) / 2, 128, 15, DARKGRAY);
    DrawText("NOTICE OF ACADEMIC DISMISSAL", cx - MeasureText("NOTICE OF ACADEMIC DISMISSAL", 24) / 2, 172, 24, MAROON);
    DrawText("Scholastic Deficiency: GWA 5.00", cx - MeasureText("Scholastic Deficiency: GWA 5.00", 20) / 2, 218, 20, BLACK);
    DrawText("Your GWA has left the chat.", cx - MeasureText("Your GWA has left the chat.", 16) / 2, 248, 16, DARKGRAY);
    DrawRectangleLinesEx((Rectangle){(float)cx - 92, 292, 184, 52}, 5, RED);
    DrawText("DROPPED", cx - MeasureText("DROPPED", 30) / 2, 304, 30, RED);

    DrawRectangle((SCREEN_W - 320) / 2, 412, 320, 106, BLACK);
    const char *options[2] = {"RETAKE COURSE", "MAIN MENU"};
    drawMenuOptions(options, 2, game->gameover_cursor, 430, 42, YELLOW);
}

static void drawVictoryScreen(const GameState *game, Texture2D bg) {
    drawFullBg(bg, WHITE);

    DrawRectangle(90, 96, SCREEN_W - 180, 356, (Color){16, 18, 28, 200});
    drawCenteredText("STAGES 1-6 CLEARED!", 126, 44, YELLOW, BLACK);
    drawCenteredText(TextFormat("FINAL GWA: %.2f %s", (double)game->isko.gwa, laudeTag(game->isko.gwa, false)), 196, 28, WHITE, BLACK);
    drawCenteredText(laudeQuote(game->isko.gwa), 258, 20, WHITE, BLACK);
    drawCenteredText(TextFormat("Final Score: %06d", game->total_score), 324, 30, YELLOW, BLACK);
    drawCenteredText("PRESS [ENTER] TO RETURN TO MAIN MENU", SCREEN_H - 36, 22, WHITE, BLACK);
}

/* main loop */

int main(int argc, char **argv) {
    bool smoke = (argc > 1 && strcmp(argv[1], "--smoke-test") == 0);
    GameState game = {0};
    loadProfile(&game, SAVE_PATH);
    game.settings_back = SCENE_MENU;

    if (smoke) SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(SCREEN_W, SCREEN_H, "SABLAY - 1st Semester Edition");
    if (FileExists("assets/icon.png")) {
        Image icon = LoadImage("assets/icon.png");
        ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        SetWindowIcon(icon);
        UnloadImage(icon);
    }
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    InitAudioDevice();
    bool audio_ok = IsAudioDeviceReady();
    if (audio_ok) SetMasterVolume((float)game.master_volume / 100.0f);

    Texture2D bg = loadFilteredTex("assets/campus_bg.jpg", TEXTURE_FILTER_BILINEAR);
    Texture2D stage_bg[TOTAL_STAGES] = {
        loadFilteredTex("assets/stage1_bg.jpg", TEXTURE_FILTER_BILINEAR),
        loadFilteredTex("assets/stage2_bg.jpg", TEXTURE_FILTER_BILINEAR),
        loadFilteredTex("assets/stage3_bg.jpg", TEXTURE_FILTER_BILINEAR),
        loadFilteredTex("assets/stage4_bg.jpg", TEXTURE_FILTER_BILINEAR),
        loadFilteredTex("assets/stage5_bg.jpg", TEXTURE_FILTER_BILINEAR),
        loadFilteredTex("assets/stage6_bg.jpg", TEXTURE_FILTER_BILINEAR)
    };
    Texture2D isko_sheet = loadFilteredTex("assets/isko_sheet.png", TEXTURE_FILTER_POINT);
    Texture2D boss_tex = loadFilteredTex("assets/boss_sheet.png", TEXTURE_FILTER_POINT);
    Texture2D barrel_tex = loadFilteredTex("assets/barrel_sheet.png", TEXTURE_FILTER_POINT);
    Texture2D orb_tex = loadFilteredTex("assets/orb_sheet.png", TEXTURE_FILTER_POINT);
    Texture2D goomba_tex = loadFilteredTex("assets/goomba_sheet.png", TEXTURE_FILTER_POINT);

    Sound sfx[SFX_COUNT] = {0};
    if (audio_ok) {
        static const float f0[SFX_COUNT]  = {440, 520, 260, 660, 480, 360, 340, 220, 523, 300};
        static const float f1[SFX_COUNT]  = {520, 780, 620, 1180, 960, 720, 140, 80, 1046, 95};
        static const float dur[SFX_COUNT] = {0.06f, 0.12f, 0.14f, 0.18f, 0.22f, 0.15f, 0.12f, 0.24f, 0.36f, 0.42f};
        static const int wave[SFX_COUNT]  = {0, 0, 0, 1, 1, 0, 2, 2, 1, 0};
        for (int i = 0; i < SFX_COUNT; i++) {
            sfx[i] = makeTone(f0[i], f1[i], dur[i], wave[i]);
        }
    }

    int frames = 0;
    while (!WindowShouldClose() && !game.should_exit) {
        float dt = GetFrameTime();
        if (dt <= 0.0f) dt = 1.0f / 60.0f;

        bool up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
        bool down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
        bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_E);

        if (game.scene == SCENE_MENU) {
            updateMenuInput(&game, up, down, confirm);
        } else if (game.scene == SCENE_SETTINGS) {
            updateSettingsInput(&game, audio_ok, up, down);
        } else if (game.scene == SCENE_REFERENCES) {
            if (confirm || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE)) {
                game.play_sfx[SFX_SELECT] = true;
                game.scene = SCENE_MENU;
            }
        } else if (game.scene == SCENE_BRIEFING) {
            if (confirm) {
                game.play_sfx[SFX_SELECT] = true;
                game.scene = SCENE_GAME;
            } else if (IsKeyPressed(KEY_ESCAPE)) {
                saveCheckpoint(&game);
                game.scene = SCENE_MENU;
            }
        } else if (game.scene == SCENE_GAME) {
            updateGameInput(&game, up, down, confirm, dt);
        } else if (game.scene == SCENE_GAMEOVER) {
            if (up || down) {
                game.gameover_cursor = 1 - game.gameover_cursor;
                game.play_sfx[SFX_MOVE] = true;
            }
            if (confirm) {
                game.play_sfx[SFX_SELECT] = true;
                if (game.gameover_cursor == 0) {
                    retakeCurrentStage(&game);
                    game.scene = SCENE_GAME;
                } else {
                    saveCheckpoint(&game);
                    game.scene = SCENE_MENU;
                }
            }
        } else if (confirm) {
            game.play_sfx[SFX_SELECT] = true;
            game.scene = SCENE_MENU;
        }

        for (int i = 0; i < SFX_COUNT; i++) {
            if (audio_ok && game.play_sfx[i] && IsSoundValid(sfx[i])) {
                SetSoundVolume(sfx[i], (float)game.sfx_volume / 100.0f);
                PlaySound(sfx[i]);
            }
            game.play_sfx[i] = false;
        }

        BeginDrawing();
        ClearBackground(BLACK);
        if (game.scene == SCENE_MENU) drawMenuScreen(&game, bg);
        else if (game.scene == SCENE_SETTINGS) drawSettingsScreen(&game, bg);
        else if (game.scene == SCENE_REFERENCES) drawReferencesScreen(bg);
        else if (game.scene == SCENE_BRIEFING) drawBriefingScreen(&game, bg);
        else if (game.scene == SCENE_GAME) drawGameScreen(&game, stage_bg, isko_sheet, boss_tex, barrel_tex, orb_tex, goomba_tex);
        else if (game.scene == SCENE_GAMEOVER) drawGameOverScreen(&game, bg);
        else drawVictoryScreen(&game, bg);
        EndDrawing();

        if (smoke && ++frames >= 5) {
            game.should_exit = true;
        }
    }

    if (!smoke) {
        saveCheckpoint(&game);
    }

    UnloadTexture(bg);
    for (int i = 0; i < TOTAL_STAGES; i++) {
        if (stage_bg[i].id != 0) UnloadTexture(stage_bg[i]);
    }
    if (isko_sheet.id != 0) UnloadTexture(isko_sheet);
    if (boss_tex.id != 0) UnloadTexture(boss_tex);
    if (barrel_tex.id != 0) UnloadTexture(barrel_tex);
    if (orb_tex.id != 0) UnloadTexture(orb_tex);
    if (goomba_tex.id != 0) UnloadTexture(goomba_tex);
    if (audio_ok) {
        for (int i = 0; i < SFX_COUNT; i++) {
            UnloadSound(sfx[i]);
        }
        CloseAudioDevice();
    }
    CloseWindow();
    return 0;
}
