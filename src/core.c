#include "game.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int clampInt(int value, int min_val, int max_val) {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

static float clampFloat(float value, float min_val, float max_val) {
    if (value < min_val) return min_val;
    if (value > max_val) return max_val;
    return value;
}

static bool boxesOverlap(Rect2D a, Rect2D b) {
    bool overlap_x = (a.x < b.x + b.w) && (a.x + a.w > b.x);
    bool overlap_y = (a.y < b.y + b.h) && (a.y + a.h > b.y);
    return overlap_x && overlap_y;
}

static void showBanner(Stage *stage, const char *message) {
    snprintf(stage->banner, sizeof(stage->banner), "%s", message);
    stage->banner_timer = 2.4f;
}

/* save / load and gwa computaion */

bool loadProfile(GameState *game, const char *path) {
    game->best_score = 0;
    game->best_gwa = 5.00f;
    game->current_stage = 1;
    game->master_volume = 100;
    game->sfx_volume = 100;
    game->saved_gwa = 1.00f;
    game->saved_score = 0;
    memset(game->saved_paper_flags, 0, sizeof(game->saved_paper_flags));

    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return false;
    }

    int score = 0;
    int stage = 1;
    int master = 100;
    int sfx = 100;
    float gwa = 5.00f;
    float saved_gw = 1.00f;
    int saved_sc = 0;
    int saved_mask = 0;

    int read_count = fscanf(
        file,
        "best_score=%d\nbest_gwa=%f\ncurrent_stage=%d\nmaster_volume=%d\nsfx_volume=%d\n"
        "saved_gwa=%f\nsaved_score=%d\nsaved_papers=%d",
        &score, &gwa, &stage, &master, &sfx,
        &saved_gw, &saved_sc, &saved_mask
    );
    if (read_count < 5) {
        rewind(file);
        read_count = fscanf(
            file,
            "best_score=%d\nbest_gwa=%f\nunlocked_stage=%d\nmaster_volume=%d\nsfx_volume=%d",
            &score, &gwa, &stage, &master, &sfx
        );
    }
    fclose(file);

    if (read_count < 5) {
        return false;
    }

    if (score < 0) score = 0;
    game->best_score = score;
    game->best_gwa = clampFloat(gwa, 1.00f, 5.00f);
    game->current_stage = clampInt(stage, 1, TOTAL_STAGES);
    game->master_volume = clampInt(master, 0, 100);
    game->sfx_volume = clampInt(sfx, 0, 100);

    if (read_count >= 8) {
        game->saved_gwa = clampFloat(saved_gw, 1.00f, 4.95f);
        game->saved_score = (saved_sc < 0) ? 0 : saved_sc;
        for (int i = 0; i < TOTAL_PAPERS; i++) {
            game->saved_paper_flags[i] = ((saved_mask & (1 << i)) != 0);
        }
    } else {
        game->saved_gwa = 1.00f;
        game->saved_score = 0;
    }
    return true;
}

bool saveProfile(const GameState *game, const char *path) {
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        return false;
    }

    int score = (game->best_score < 0) ? 0 : game->best_score;
    int cur_st = clampInt(game->current_stage, 1, TOTAL_STAGES);
    float saved_gw = (game->saved_gwa >= 1.00f && game->saved_gwa <= 4.95f) ? game->saved_gwa : 1.00f;
    int saved_sc = (game->saved_score < 0) ? 0 : game->saved_score;
    int saved_mask = 0;
    for (int i = 0; i < TOTAL_PAPERS; i++) {
        if (game->saved_paper_flags[i]) {
            saved_mask |= (1 << i);
        }
    }

    fprintf(
        file,
        "best_score=%d\nbest_gwa=%.2f\ncurrent_stage=%d\nmaster_volume=%d\nsfx_volume=%d\n"
        "saved_gwa=%.2f\nsaved_score=%d\nsaved_papers=%d\n",
        score,
        (double)clampFloat(game->best_gwa, 1.00f, 5.00f),
        cur_st,
        clampInt(game->master_volume, 0, 100),
        clampInt(game->sfx_volume, 0, 100),
        (double)saved_gw,
        saved_sc,
        saved_mask
    );
    return fclose(file) == 0;
}

void startNewRun(GameState *game, int start_stage) {
    int stage_id = clampInt(start_stage, 1, TOTAL_STAGES);
    memset(&game->isko, 0, sizeof(game->isko));
    game->isko.w = 24.0f;
    game->isko.h = 30.0f;
    game->isko.gwa = 1.00f;
    game->isko.facing_right = true;
    game->total_score = 0;
    memset(game->paper_flags, 0, sizeof(game->paper_flags));

    game->current_stage = stage_id;
    game->saved_gwa = 1.00f;
    game->saved_score = 0;
    memset(game->saved_paper_flags, 0, sizeof(game->saved_paper_flags));

    loadStageRoom(game, stage_id);
    saveProfile(game, SAVE_PATH);
}

void continueSavedRun(GameState *game) {
    memset(&game->isko, 0, sizeof(game->isko));
    game->isko.w = 24.0f;
    game->isko.h = 30.0f;
    game->isko.gwa = (game->saved_gwa >= 1.00f && game->saved_gwa <= 4.95f) ? game->saved_gwa : 1.00f;
    game->isko.facing_right = true;
    game->total_score = (game->saved_score < 0) ? 0 : game->saved_score;
    memcpy(game->paper_flags, game->saved_paper_flags, sizeof(game->paper_flags));

    int count = 0;
    for (int i = 0; i < TOTAL_PAPERS; i++) {
        if (game->paper_flags[i]) count++;
    }
    game->isko.papers = count;

    loadStageRoom(game, clampInt(game->current_stage, 1, TOTAL_STAGES));
}

void saveCheckpoint(GameState *game) {
    bool in_run = (game->scene == SCENE_GAME) ||
                  (game->scene == SCENE_BRIEFING) ||
                  (game->scene == SCENE_GAMEOVER) ||
                  (game->scene == SCENE_SETTINGS && game->settings_back == SCENE_GAME);
    if (!in_run || game->stage.course_id < 1 || game->stage.course_id > TOTAL_STAGES) {
        return;
    }

    game->current_stage = game->stage.course_id;
    if (game->scene == SCENE_GAMEOVER) {
        game->saved_gwa = clampFloat(game->entry_gwa, 1.00f, 4.95f);
        game->saved_score = (game->entry_score < 0) ? 0 : game->entry_score;
        memcpy(game->saved_paper_flags, game->entry_paper_flags, sizeof(game->paper_flags));
    } else {
        game->saved_gwa = clampFloat(game->isko.gwa, 1.00f, 4.95f);
        game->saved_score = (game->total_score < 0) ? 0 : game->total_score;
        memcpy(game->saved_paper_flags, game->paper_flags, sizeof(game->paper_flags));
    }
    saveProfile(game, SAVE_PATH);
}

void retakeCurrentStage(GameState *game) {
    game->isko.gwa = game->entry_gwa;
    game->isko.slips = 0;
    game->isko.stomp_streak = 0;
    game->isko.papers = game->entry_papers;
    game->total_score = game->entry_score;
    memcpy(game->paper_flags, game->entry_paper_flags, sizeof(game->paper_flags));

    loadStageRoom(game, game->stage.course_id);
}

void applyPenalty(GameState *game, float gwa_delta, int slip_delta) {
    if (game->isko.invuln_timer > 0.0f) {
        return;
    }

    game->isko.slips += slip_delta;
    game->isko.gwa = clampFloat(game->isko.gwa + gwa_delta, 1.00f, 5.00f);
    game->isko.stomp_streak = 0;
    game->isko.invuln_timer = 1.25f;

    if (game->isko.slips >= 3) {
        game->isko.gwa = 5.00f;
    }
    game->play_sfx[SFX_HURT] = true;
}

void applyRecovery(GameState *game, float gwa_delta, int points) {
    game->isko.gwa = clampFloat(game->isko.gwa - gwa_delta, 1.00f, 5.00f);
    game->total_score += points;
}

const char *laudeTag(float gwa, bool short_tag) {
    if (short_tag && gwa >= 4.999f) return "(NONE)";
    if (gwa <= 1.205f) return short_tag ? "(SUMMA)" : "[SUMMA CUM LAUDE]";
    if (gwa <= 1.455f) return short_tag ? "(MAGNA)" : "[MAGNA CUM LAUDE]";
    if (gwa <= 1.755f) return short_tag ? "(CUM LAUDE)" : "[CUM LAUDE]";
    return short_tag ? "(PASSING)" : "[PASSING]";
}

const char *laudeQuote(float gwa) {
    if (gwa <= 1.205f) return "Sablay secured with highest honors! Padayon, Iskolar!";
    if (gwa <= 1.455f) return "Magna Cum Laude standing! Sleep is temporary, honor is forever.";
    if (gwa <= 1.755f) return "Cum Laude! Survived every LE and lab exercise.";
    return "A pass is a pass.";
}

/* stage 1 to 6 setups and helpers */

bool evaluateLogicCircuit(const Stage *stage) {
    bool a = stage->logic_inputs[0];
    bool b = stage->logic_inputs[1];
    bool c = stage->logic_inputs[2];
    return (a && b) || (!c);
}

static void addPlatform(Stage *stage, float x, float y, float w, float h) {
    if (stage->platform_count >= 20) return;
    Platform *plat = &stage->platforms[stage->platform_count++];
    memset(plat, 0, sizeof(*plat));
    plat->rect = (Rect2D){x, y, w, h};
}

static void addMovingPlatform(Stage *stage, float x, float y, float w, float h,
                              float min_x, float max_x, float speed, float dir) {
    if (stage->platform_count >= 20) return;
    Platform *plat = &stage->platforms[stage->platform_count++];
    memset(plat, 0, sizeof(*plat));
    plat->rect = (Rect2D){x, y, w, h};
    plat->is_moving = true;
    plat->min_x = min_x;
    plat->max_x = max_x;
    plat->move_speed = speed;
    plat->move_dir = dir;
}

static void addHurdle(Stage *stage, float x, float y, float w, float h) {
    if (stage->platform_count >= 20) return;
    Platform *plat = &stage->platforms[stage->platform_count++];
    memset(plat, 0, sizeof(*plat));
    plat->rect = (Rect2D){x, y, w, h};
    plat->is_hurdle = true;
}

static void addCollectible(GameState *game, int kind, float x, float y, int paper_id) {
    if (kind == 0 && game->paper_flags[paper_id]) {
        return;
    }

    Stage *stage = &game->stage;
    float height = (kind == 0) ? 26.0f : 22.0f;
    stage->items[stage->item_count] = (Collectible){
        .rect = {x, y, 22.0f, height},
        .kind = kind,
        .collected = false,
        .phase = 0.0f,
        .paper_id = paper_id
    };
    stage->item_count++;
}

void loadStageRoom(GameState *game, int course_id) {
    course_id = clampInt(course_id, 1, TOTAL_STAGES);
    Stage *stage = &game->stage;
    memset(stage, 0, sizeof(*stage));

    stage->course_id = course_id;
    stage->gravity_scale = (course_id == 2) ? 0.55f : 1.0f;

    /* save current stats before stage start's so retake works */
    game->entry_gwa = (game->isko.gwa >= 4.999f) ? 1.00f : game->isko.gwa;
    game->entry_score = game->total_score;
    game->entry_papers = game->isko.papers;
    memcpy(game->entry_paper_flags, game->paper_flags, sizeof(game->paper_flags));

    game->isko.vx = 0.0f;
    game->isko.vy = 0.0f;
    game->isko.w = 24.0f;
    game->isko.h = 30.0f;
    game->isko.spawn_x = 48.0f;
    game->isko.spawn_y = 480.0f;
    game->isko.slips = 0;
    game->isko.invuln_timer = 0.0f;
    game->isko.is_grounded = false;
    game->isko.on_ladder = false;

    if (course_id == 1) {
        snprintf(stage->code, sizeof(stage->code), "NSTP 1");
        snprintf(stage->subtitle, sizeof(stage->subtitle), "CWTS");
        snprintf(stage->title, sizeof(stage->title), "NSTP 1: CWTS - Campus Orientation");
        snprintf(stage->hint, sizeof(stage->hint), "Push Crate on plate, stomp Goomba, climb & ride Moving Platform to Exit!");
        stage->time_limit = 90.0f;
        stage->time_remaining = 90.0f;

        addPlatform(stage, 0, 512, 500, 64);
        addPlatform(stage, 410, 376, 120, 20);
        addMovingPlatform(stage, 580, 366, 110, 18, 560.0f, 715.0f, 75.0f, 1.0f);
        addPlatform(stage, 855, 366, 85, 20);

        stage->ladders[0] = (Rect2D){420, 376, 28, 136};
        stage->ladder_count = 1;

        stage->has_crate = true;
        stage->crate = (Rect2D){110, 482, 30, 30};

        stage->plates[0] = (Plate){.rect = {190, 502, 46, 10}, .type = 0, .label = "CRATE"};
        stage->plate_count = 1;

        stage->exit_terminal = (Rect2D){880, 318, 36, 48};
        stage->hazards[0] = (Hazard){{320, 486, 26, 26}, 0, 65.0f, 250.0f, 410.0f, 486.0f, 0.0f, true, 0.0f};
        stage->hazard_count = 1;

        addCollectible(game, 0, 675, 324, 0);
        addCollectible(game, 1, 480, 344, -1);
    } else if (course_id == 2) {
        snprintf(stage->code, sizeof(stage->code), "SCI 10");
        snprintf(stage->subtitle, sizeof(stage->subtitle), "LOW-GRAV");
        snprintf(stage->title, sizeof(stage->title), "Science 10: Low-Gravity Physics Lab");
        snprintf(stage->hint, sizeof(stage->hint), "0.55x Gravity! Trigger Plate [1] then Plate [2] for Exit!");
        stage->time_limit = 95.0f;
        stage->time_remaining = 95.0f;

        addMovingPlatform(stage, 30, 492, 170, 18, 24.0f, 220.0f, 75.0f, 1.0f);
        addPlatform(stage, 415, 450, 120, 18);
        addPlatform(stage, 600, 396, 130, 18);
        addPlatform(stage, 390, 326, 160, 20);
        addPlatform(stage, 215, 262, 120, 18);
        addPlatform(stage, 40, 204, 130, 20);
        addPlatform(stage, 235, 152, 175, 18);
        addMovingPlatform(stage, 470, 146, 130, 18, 455.0f, 645.0f, 80.0f, 1.0f);
        addPlatform(stage, 815, 152, 120, 20);

        game->isko.spawn_x = 100.0f;
        game->isko.spawn_y = 462.0f;

        stage->plates[0] = (Plate){.rect = {448, 316, 42, 10}, .type = 1, .label = "STEP 1"};
        stage->plates[1] = (Plate){.rect = {822, 142, 42, 10}, .type = 2, .label = "STEP 2"};
        stage->plate_count = 2;

        stage->exit_terminal = (Rect2D){882, 104, 36, 48};
        stage->hazards[0] = (Hazard){{350, 260, 26, 26}, 1, 65.0f, 325.0f, 405.0f, 260.0f, 0.0f, true, 0.0f};
        stage->hazards[1] = (Hazard){{760, 140, 26, 26}, 1, 65.0f, 735.0f, 810.0f, 140.0f, 0.0f, true, 0.0f};
        stage->hazard_count = 2;

        addCollectible(game, 0, 94, 166, 1);
        addCollectible(game, 0, 654, 358, 2);
        addCollectible(game, 1, 464, 418, -1);
    } else if (course_id == 3) {
        snprintf(stage->code, sizeof(stage->code), "MATH 18");
        snprintf(stage->subtitle, sizeof(stage->subtitle), "CALCULUS");
        snprintf(stage->title, sizeof(stage->title), "Math 18: Solve x^2 - 5x + 6 = 0");
        snprintf(stage->hint, sizeof(stage->hint), "Solve x^2 - 5x + 6 = 0! Climb to the 2 true roots (skip x=1)!");
        stage->time_limit = 100.0f;
        stage->time_remaining = 100.0f;

        addPlatform(stage, 0, 512, 960, 64);
        addPlatform(stage, 40, 216, 100, 20);
        addPlatform(stage, 398, 216, 104, 20);
        addPlatform(stage, 762, 216, 104, 20);

        stage->ladders[0] = (Rect2D){108, 216, 28, 296};
        stage->ladders[1] = (Rect2D){468, 216, 28, 296};
        stage->ladders[2] = (Rect2D){834, 216, 28, 296};
        stage->ladder_count = 3;

        stage->plates[0] = (Plate){.rect = {52, 206, 42, 10},  .type = 3, .is_correct = false, .value = 1, .label = "x = 1"};
        stage->plates[1] = (Plate){.rect = {424, 206, 42, 10}, .type = 3, .is_correct = true,  .value = 2, .label = "x = 2"};
        stage->plates[2] = (Plate){.rect = {790, 206, 42, 10}, .type = 3, .is_correct = true,  .value = 3, .label = "x = 3"};
        stage->plate_count = 3;

        stage->exit_terminal = (Rect2D){896, 464, 36, 48};
        stage->hazards[0] = (Hazard){{250, 486, 26, 26}, 0, 85.0f, 155.0f, 450.0f, 486.0f, 0.0f, true, 0.0f};
        stage->hazards[1] = (Hazard){{560, 486, 26, 26}, 0, -85.0f, 515.0f, 815.0f, 486.0f, 0.0f, true, 0.0f};
        stage->hazard_count = 2;

        addCollectible(game, 1, 400, 184, -1);
        addCollectible(game, 0, 765, 178, 3);
    } else if (course_id == 4) {
        snprintf(stage->code, sizeof(stage->code), "CMSC 56");
        snprintf(stage->subtitle, sizeof(stage->subtitle), "DISCRETE");
        snprintf(stage->title, sizeof(stage->title), "CMSC 56: Discrete Logic Circuits");
        snprintf(stage->hint, sizeof(stage->hint), "Make OUT = (A AND B) OR (NOT C) = 1! Step or press E.");
        stage->time_limit = 110.0f;
        stage->time_remaining = 110.0f;

        stage->logic_inputs[0] = false;
        stage->logic_inputs[1] = false;
        stage->logic_inputs[2] = true;

        addPlatform(stage, 0, 512, 960, 64);
        addPlatform(stage, 40, 420, 120, 20);
        addMovingPlatform(stage, 185, 382, 130, 18, 185.0f, 315.0f, 75.0f, 1.0f);
        addPlatform(stage, 460, 344, 240, 20);
        addPlatform(stage, 645, 224, 285, 20);
        addMovingPlatform(stage, 455, 186, 130, 18, 180.0f, 465.0f, 85.0f, -1.0f);
        addPlatform(stage, 24, 152, 120, 20);

        stage->ladders[0] = (Rect2D){52, 420, 28, 92};
        stage->ladders[1] = (Rect2D){656, 224, 28, 120};
        stage->ladder_count = 2;

        stage->plates[0] = (Plate){.rect = {696, 214, 54, 10}, .type = 4, .active = false, .value = 0, .label = "IN A=0"};
        stage->plates[1] = (Plate){.rect = {774, 214, 54, 10}, .type = 4, .active = false, .value = 1, .label = "IN B=0"};
        stage->plates[2] = (Plate){.rect = {852, 214, 54, 10}, .type = 4, .active = true,  .value = 2, .label = "IN C=1"};
        stage->plate_count = 3;

        stage->exit_terminal = (Rect2D){42, 104, 36, 48};
        stage->hazards[0] = (Hazard){{220, 486, 26, 26}, 0,  80.0f, 180.0f, 440.0f, 486.0f, 0.0f, true, 0.0f};
        stage->hazards[1] = (Hazard){{560, 486, 26, 26}, 0, -80.0f, 470.0f, 780.0f, 486.0f, 0.0f, true, 0.0f};
        stage->hazards[2] = (Hazard){{540, 318, 26, 26}, 0,  65.0f, 470.0f, 640.0f, 318.0f, 0.0f, true, 0.0f};
        stage->hazard_count = 3;

        addCollectible(game, 0, 340, 474, 4);
        addCollectible(game, 0, 340, 146, 5);
        addCollectible(game, 1, 560, 312, -1);
    } else if (course_id == 5) {
        snprintf(stage->code, sizeof(stage->code), "P.E. 1");
        snprintf(stage->subtitle, sizeof(stage->subtitle), "AGILITY");
        snprintf(stage->title, sizeof(stage->title), "P.E. 1: Hurdles & Agility Course");
        snprintf(stage->hint, sizeof(stage->hint), "Clear 5 hurdles, ring all 3 BELLs, and reach the Exit!");
        stage->time_limit = 90.0f;
        stage->time_remaining = 90.0f;

        addPlatform(stage, 0, 512, 960, 64);
        addHurdle(stage, 285, 488, 14, 24);
        addHurdle(stage, 385, 478, 14, 34);
        addHurdle(stage, 485, 464, 14, 48);
        addHurdle(stage, 585, 482, 14, 30);
        addHurdle(stage, 685, 488, 14, 24);

        addPlatform(stage, 16, 404, 260, 20);
        addPlatform(stage, 465, 340, 350, 20);
        addPlatform(stage, 265, 260, 240, 20);
        addMovingPlatform(stage, 145, 256, 75, 18, 125.0f, 180.0f, 70.0f, 1.0f);
        addPlatform(stage, 20, 260, 90, 20);

        addPlatform(stage, 850, 150, 90, 20);
        addMovingPlatform(stage, 660, 150, 110, 18, 640.0f, 715.0f, 75.0f, 1.0f);
        addMovingPlatform(stage, 430, 150, 110, 18, 405.0f, 500.0f, 80.0f, -1.0f);
        addMovingPlatform(stage, 195, 150, 110, 18, 145.0f, 265.0f, 75.0f, 1.0f);
        addPlatform(stage, 20, 150, 90, 20);

        stage->ladders[0] = (Rect2D){760, 340, 28, 172};
        stage->ladders[1] = (Rect2D){892, 150, 28, 362};
        stage->ladders[2] = (Rect2D){472, 260, 28, 80};
        stage->ladder_count = 3;

        stage->plates[0] = (Plate){.rect = {42, 140, 46, 10},  .type = 5, .label = "BELL 1"};
        stage->plates[1] = (Plate){.rect = {42, 250, 46, 10},  .type = 5, .label = "BELL 2"};
        stage->plates[2] = (Plate){.rect = {210, 394, 46, 10}, .type = 5, .label = "BELL 3"};
        stage->plate_count = 3;

        stage->exit_terminal = (Rect2D){28, 356, 36, 48};
        stage->hazards[0] = (Hazard){{540, 314, 26, 26}, 0,  75.0f, 505.0f, 625.0f, 314.0f, 0.0f, true, 0.0f};
        stage->hazards[1] = (Hazard){{350, 234, 26, 26}, 0, -75.0f, 275.0f, 460.0f, 234.0f, 0.0f, true, 0.0f};
        stage->hazards[2] = (Hazard){{685, 314, 26, 26}, 0, -80.0f, 630.0f, 745.0f, 314.0f, 0.0f, true, 0.0f};
        stage->hazard_count = 3;

        addCollectible(game, 0, 615, 302, 6);
        addCollectible(game, 1, 350, 228, -1);
    } else {
        /* Stage 6: Final Boss */
        snprintf(stage->code, sizeof(stage->code), "CMSC 11");
        snprintf(stage->subtitle, sizeof(stage->subtitle), "FINAL");
        snprintf(stage->title, sizeof(stage->title), "CMSC 11: Final Examination");
        snprintf(stage->hint, sizeof(stage->hint), "Reach the top tier to defeat the Prof, then touch him to pass!");
        stage->time_limit = 120.0f;
        stage->time_remaining = 120.0f;

        addPlatform(stage, 0, 552, 960, 24);
        addPlatform(stage, 40, 448, 880, 12);
        addPlatform(stage, 40, 344, 880, 12);
        addPlatform(stage, 40, 240, 880, 12);
        addPlatform(stage, 40, 136, 880, 12);

        stage->ladders[0] = (Rect2D){90,  448, 28, 104};
        stage->ladders[1] = (Rect2D){830, 344, 28, 104};
        stage->ladders[2] = (Rect2D){120, 240, 28, 104};
        stage->ladders[3] = (Rect2D){860, 136, 28, 104};
        stage->ladder_count = 4;

        stage->exit_terminal = (Rect2D){-1000.0f, -1000.0f, 0.0f, 0.0f};
        stage->terminal_online = false;

        stage->hazards[0] = (Hazard){{220, 428, 20, 20}, 0,  115.0f, 50.0f, 900.0f, 428.0f, 0.0f, true, 0.0f};
        stage->hazards[1] = (Hazard){{600, 324, 20, 20}, 0, -105.0f, 50.0f, 900.0f, 324.0f, 0.0f, true, 0.0f};
        stage->hazards[2] = (Hazard){{300, 220, 20, 20}, 0,  120.0f, 50.0f, 900.0f, 220.0f, 0.0f, true, 0.0f};
        stage->hazard_count = 3;

        stage->boss_x = 76.0f;
        stage->boss_y = 72.0f;
        stage->boss_attack_timer = 3.2f;
        stage->boss_spawn_tier = 2;

        game->isko.spawn_y = 522.0f;

        addCollectible(game, 1, 470, 312, -1);
    }

    game->isko.x = game->isko.spawn_x;
    game->isko.y = game->isko.spawn_y;
}

/* player movment, colisions and puzzle checks */

static void handleLadderAndJump(GameState *game, const InputState *input, float gravity, float dt) {
    Stage *stage = &game->stage;
    Player *player = &game->isko;
    Rect2D player_box = {player->x, player->y, player->w, player->h};

    bool touching_ladder = false;
    for (int i = 0; i < stage->ladder_count; i++) {
        Rect2D grab = stage->ladders[i];
        if (input->down && !player->on_ladder) {
            grab.y -= 2.0f;
            grab.h += 2.0f;
        }
        if (boxesOverlap(player_box, grab)) {
            touching_ladder = true;
        }
    }

    if (touching_ladder && (input->up || input->down)) {
        player->on_ladder = true;
        player->vy = 0.0f;
    } else if (!touching_ladder) {
        player->on_ladder = false;
    }

    if (input->left) {
        player->vx = -215.0f;
        player->facing_right = false;
    } else if (input->right) {
        player->vx = 215.0f;
        player->facing_right = true;
    } else {
        player->vx = 0.0f;
    }

    float jump_speed = (stage->gravity_scale < 0.8f) ? -375.0f : -435.0f;

    if (player->on_ladder) {
        if (input->up) player->vy = -165.0f;
        else if (input->down) player->vy = 165.0f;
        else player->vy = 0.0f;

        if (input->jump && !input->up) {
            bool inside_platform = false;
            for (int i = 0; i < stage->platform_count; i++) {
                if (stage->course_id == 6 && boxesOverlap(player_box, stage->platforms[i].rect)) {
                    inside_platform = true;
                }
            }
            if (!inside_platform) {
                player->on_ladder = false;
                player->vy = jump_speed;
                game->play_sfx[SFX_JUMP] = true;
            }
        }
    } else {
        if (input->jump && player->is_grounded) {
            player->vy = jump_speed;
            player->is_grounded = false;
            game->play_sfx[SFX_JUMP] = true;
        }
        player->vy = clampFloat(player->vy + gravity * dt, -800.0f, 680.0f);
    }
}

static void updateMovingPlatforms(Stage *stage, Player *player, float dt) {
    for (int i = 0; i < stage->platform_count; i++) {
        Platform *plat = &stage->platforms[i];
        if (!plat->is_moving) {
            continue;
        }

        float old_x = plat->rect.x;
        plat->rect.x += plat->move_dir * plat->move_speed * dt;
        if (plat->rect.x <= plat->min_x) {
            plat->rect.x = plat->min_x;
            plat->move_dir = 1.0f;
        } else if (plat->rect.x >= plat->max_x) {
            plat->rect.x = plat->max_x;
            plat->move_dir = -1.0f;
        }

        float delta_x = plat->rect.x - old_x;
        bool on_top = player->is_grounded &&
                      (player->x + player->w > old_x) &&
                      (player->x < old_x + plat->rect.w) &&
                      (fabsf((player->y + player->h) - plat->rect.y) <= 4.0f);
        if (on_top) {
            player->x = clampFloat(player->x + delta_x, 4.0f, (float)SCREEN_W - 4.0f - player->w);
        }
    }
}

static void movePlayerAndCrateX(Stage *stage, Player *player, float gravity, float dt) {
    float prev_x = player->x;
    player->x = clampFloat(player->x + player->vx * dt, 4.0f, (float)SCREEN_W - 4.0f - player->w);
    Rect2D player_box = {player->x, player->y, player->w, player->h};

    for (int i = 0; i < stage->platform_count; i++) {
        Rect2D plat = stage->platforms[i].rect;
        if (boxesOverlap(player_box, plat) && plat.h >= 24.0f) {
            if (prev_x + player->w <= plat.x + 2.0f) {
                player->x = plat.x - player->w;
            } else {
                player->x = plat.x + plat.w;
            }
            player_box.x = player->x;
        }
    }

    if (!stage->has_crate) {
        return;
    }

    bool side_push = (player->y + player->h > stage->crate.y + 8.0f) &&
                     (player->y < stage->crate.y + stage->crate.h - 4.0f);
    if (side_push && boxesOverlap(player_box, stage->crate)) {
        if (prev_x + player->w <= stage->crate.x + 6.0f) {
            stage->crate.x = player->x + player->w;
        } else if (prev_x >= stage->crate.x + stage->crate.w - 6.0f) {
            stage->crate.x = player->x - stage->crate.w;
        }
        stage->crate.x = clampFloat(stage->crate.x, 8.0f, (float)SCREEN_W - 8.0f - stage->crate.w);
        if (boxesOverlap(player_box, stage->crate)) {
            if (prev_x + player->w <= stage->crate.x + 6.0f) {
                player->x = stage->crate.x - player->w;
            } else if (prev_x >= stage->crate.x + stage->crate.w - 6.0f) {
                player->x = stage->crate.x + stage->crate.w;
            }
        }
    }

    stage->crate_vy += gravity * dt;
    stage->crate.y += stage->crate_vy * dt;
    for (int i = 0; i < stage->platform_count; i++) {
        Rect2D plat = stage->platforms[i].rect;
        if (boxesOverlap(stage->crate, plat) && stage->crate_vy >= 0.0f) {
            stage->crate.y = plat.y - stage->crate.h;
            stage->crate_vy = 0.0f;
        }
    }
}

static void movePlayerY(GameState *game, Stage *stage, Player *player, float prev_y, float dt) {
    player->y = fmaxf(player->y + player->vy * dt, (float)HUD_H);
    player->is_grounded = false;
    Rect2D player_box = {player->x, player->y, player->w, player->h};

    bool ladder_pass_down = false;
    if (player->on_ladder && player->vy > 0.0f) {
        for (int i = 0; i < stage->ladder_count; i++) {
            Rect2D lad = stage->ladders[i];
            if (boxesOverlap(player_box, lad) && (player->y + player->h < lad.y + lad.h - 4.0f)) {
                ladder_pass_down = true;
            }
        }
    }

    if ((!player->on_ladder || player->vy >= 0.0f) && !ladder_pass_down) {
        for (int i = 0; i < stage->platform_count; i++) {
            Rect2D plat = stage->platforms[i].rect;
            if (!boxesOverlap(player_box, plat)) {
                continue;
            }
            bool solid_ceiling = (plat.h >= 24.0f) || (stage->course_id == 6);
            if (player->vy >= 0.0f && prev_y + player->h <= plat.y + 8.0f) {
                player->y = plat.y - player->h;
                player->vy = 0.0f;
                player->is_grounded = true;
                player_box.y = player->y;
            } else if (solid_ceiling && player->vy < 0.0f && prev_y >= plat.y + plat.h - 6.0f) {
                player->y = plat.y + plat.h;
                player->vy = 0.0f;
                player_box.y = player->y;
            } else if (stage->course_id == 6 && player->vy < 0.0f && prev_y + player->h > plat.y + 10.0f) {
                player->y = plat.y + plat.h;
                player->vy = 0.0f;
                player_box.y = player->y;
            }
        }

        if (stage->has_crate && boxesOverlap(player_box, stage->crate)) {
            if (player->vy >= 0.0f && prev_y + player->h <= stage->crate.y + 8.0f) {
                player->y = stage->crate.y - player->h;
                player->vy = 0.0f;
                player->is_grounded = true;
                player_box.y = player->y;
            } else if (player->vy < 0.0f && prev_y >= stage->crate.y + stage->crate.h - 6.0f) {
                player->y = stage->crate.y + stage->crate.h;
                player->vy = 0.0f;
                player_box.y = player->y;
            }
        }
    }

    if (player->y > (float)SCREEN_H + 12.0f) {
        applyPenalty(game, 0.75f, 1);
        if (stage->platform_count > 0 && stage->platforms[0].is_moving) {
            player->x = stage->platforms[0].rect.x + (stage->platforms[0].rect.w - player->w) * 0.5f;
            player->y = stage->platforms[0].rect.y - player->h;
        } else {
            player->x = player->spawn_x;
            player->y = player->spawn_y;
        }
        player->vx = 0.0f;
        player->vy = 0.0f;
        showBanner(stage, "FELL INTO PIT! +0.75 GWA & 1 Slip!");
    }

    player->anim_timer += dt;
    if (player->anim_timer >= 0.10f) {
        player->anim_frame = (player->anim_frame + 1) % 12;
        player->anim_timer = 0.0f;
    }
}

static void updateCollectibles(GameState *game, Stage *stage, Player *player, float dt) {
    Rect2D player_box = {player->x, player->y, player->w, player->h};

    for (int i = 0; i < stage->item_count; i++) {
        Collectible *item = &stage->items[i];
        item->phase += dt * 4.0f;

        if (item->collected || !boxesOverlap(player_box, item->rect)) {
            continue;
        }

        item->collected = true;
        if (item->kind == 0) {
            if (!game->paper_flags[item->paper_id]) {
                game->paper_flags[item->paper_id] = true;
                player->papers++;
            }
            applyRecovery(game, 0.05f, 500);
            game->play_sfx[SFX_PAPER] = true;
            showBanner(stage, "PAPER COLLECTED! +500 PTS & -0.05 GWA!");
        } else {
            applyRecovery(game, 0.25f, 150);
            game->play_sfx[SFX_COFFEE] = true;
            showBanner(stage, "UP COFFEE! -0.25 GWA Recovery!");
        }
    }
}

static void updateHazards(GameState *game, Stage *stage, Player *player, float prev_y, float dt) {
    Rect2D player_box = {player->x, player->y, player->w, player->h};

    for (int i = 0; i < stage->hazard_count; i++) {
        Hazard *haz = &stage->hazards[i];
        if (!haz->alive) {
            if (haz->stomp_timer > 0.0f) {
                haz->stomp_timer -= dt;
                if (haz->stomp_timer < 0.0f) haz->stomp_timer = 0.0f;
            }
            continue;
        }

        haz->phase += dt * 3.0f;
        haz->rect.x += haz->vx * dt;

        if (haz->rect.x <= haz->min_x) {
            if (stage->course_id == 6 && i >= 3) {
                haz->alive = false;
                continue;
            }
            haz->rect.x = haz->min_x;
            haz->vx = fabsf(haz->vx);
        }
        if (haz->rect.x + haz->rect.w >= haz->max_x) {
            if (stage->course_id == 6 && i >= 3) {
                haz->alive = false;
                continue;
            }
            haz->rect.x = haz->max_x - haz->rect.w;
            haz->vx = -fabsf(haz->vx);
        }
        if (haz->kind == 1) {
            haz->rect.y = haz->base_y + sinf(haz->phase) * 28.0f;
        }

        if (!boxesOverlap(player_box, haz->rect)) {
            continue;
        }

        bool can_stomp = (haz->kind == 0) && (stage->course_id != 6);
        bool stomped_from_above = can_stomp && (player->vy > 0.0f) && (prev_y + player->h <= haz->rect.y + 14.0f);
        if (stomped_from_above) {
            haz->alive = false;
            haz->stomp_timer = 0.45f;
            player->vy = -310.0f;
            player->stomp_streak++;
            float heal = (player->stomp_streak >= 2) ? 0.25f : 0.10f;
            applyRecovery(game, heal, 100 * player->stomp_streak);
            game->play_sfx[SFX_STOMP] = true;
            showBanner(stage, "STRESS CLEARED! GWA Improved!");
        } else if (player->invuln_timer <= 0.0f) {
            applyPenalty(game, 0.50f, 1);
            player->vy = -220.0f;
        }
    }
}

static void completeCurrentStage(GameState *game) {
    Stage *stage = &game->stage;
    Player *player = &game->isko;
    int time_bonus = (int)floorf(stage->time_remaining) * 10;
    int gwa_bonus = (int)roundf((5.00f - player->gwa) * 150.0f);
    game->total_score += time_bonus + gwa_bonus;
    game->play_sfx[SFX_CLEAR] = true;

    if (stage->course_id >= TOTAL_STAGES) {
        if (game->total_score > game->best_score) game->best_score = game->total_score;
        if (player->gwa < game->best_gwa) game->best_gwa = player->gwa;
        game->current_stage = 1;
        game->saved_gwa = 1.00f;
        game->saved_score = 0;
        memset(game->saved_paper_flags, 0, sizeof(game->saved_paper_flags));
        saveProfile(game, SAVE_PATH);
        game->scene = SCENE_VICTORY;
    } else {
        int next_stage = stage->course_id + 1;
        game->current_stage = next_stage;
        game->saved_gwa = clampFloat(player->gwa, 1.00f, 4.95f);
        game->saved_score = game->total_score;
        memcpy(game->saved_paper_flags, game->paper_flags, sizeof(game->paper_flags));
        saveProfile(game, SAVE_PATH);

        loadStageRoom(game, next_stage);
        game->scene = SCENE_BRIEFING;
    }
}

static void checkPlatesAndExit(GameState *game, Stage *stage, Player *player, const InputState *input, float dt) {
    Rect2D player_box = {player->x, player->y, player->w, player->h};

    for (int i = 0; i < stage->plate_count; i++) {
        Plate *plate = &stage->plates[i];
        if (plate->cooldown > 0.0f) {
            plate->cooldown -= dt;
        }

        Rect2D trigger_zone = {plate->rect.x, plate->rect.y - 6.0f, plate->rect.w, plate->rect.h + 8.0f};
        bool player_on = boxesOverlap(player_box, trigger_zone);

        if (plate->type == 0 && !plate->active && stage->has_crate && boxesOverlap(stage->crate, trigger_zone)) {
            plate->active = true;
            stage->terminal_online = true;
            game->play_sfx[SFX_SWITCH] = true;
            showBanner(stage, "TERMINAL ONLINE! Head to the Exit!");
        } else if (plate->type == 1 && !plate->active && player_on) {
            plate->active = true;
            stage->seq_step = 1;
            game->play_sfx[SFX_SWITCH] = true;
            showBanner(stage, "Plate [1] Online! Activate Plate [2]!");
        } else if (plate->type == 2 && !plate->active && player_on) {
            if (stage->seq_step >= 1) {
                plate->active = true;
                stage->terminal_online = true;
                stage->seq_step = 2;
                game->play_sfx[SFX_SWITCH] = true;
                showBanner(stage, "SEQUENCE COMPLETE! Lab Exit ONLINE!");
            } else if (plate->cooldown <= 0.0f) {
                plate->cooldown = 1.5f;
                showBanner(stage, "Activate Plate [1] first!");
            }
        } else if (plate->type == 3 && player_on) {
            if (!plate->is_correct) {
                if (plate->cooldown <= 0.0f) {
                    applyPenalty(game, 0.50f, 1);
                    plate->cooldown = 1.5f;
                    showBanner(stage, "FALSE ROOT! x=1 fails! +0.50 GWA & 1 Slip!");
                }
            } else if (!plate->active) {
                plate->active = true;
                game->total_score += 200;
                game->play_sfx[SFX_SWITCH] = true;

                bool all_roots_found = true;
                for (int j = 0; j < stage->plate_count; j++) {
                    if (stage->plates[j].type == 3 && stage->plates[j].is_correct && !stage->plates[j].active) {
                        all_roots_found = false;
                    }
                }
                if (all_roots_found) {
                    stage->terminal_online = true;
                    showBanner(stage, "ROOTS x=2, x=3 SOLVED! Exit ONLINE!");
                } else {
                    showBanner(stage, "ROOT FOUND (+200 PTS)! Find the other root!");
                }
            }
        } else if (plate->type == 4 && player_on) {
            bool fresh_step = !plate->player_was_on && (plate->cooldown <= 0.0f);
            if (input->interact || fresh_step) {
                int idx = plate->value;
                stage->logic_inputs[idx] = !stage->logic_inputs[idx];
                plate->active = stage->logic_inputs[idx];
                plate->cooldown = 0.25f;
                snprintf(plate->label, sizeof(plate->label), "IN %c=%d", 'A' + idx, plate->active ? 1 : 0);
                game->play_sfx[SFX_SWITCH] = true;

                stage->terminal_online = evaluateLogicCircuit(stage);
                if (stage->terminal_online) {
                    showBanner(stage, "OUT = 1 (TRUE)! Exit Terminal ONLINE!");
                } else {
                    showBanner(stage, "OUT = 0 (FALSE). Adjust A, B, or C!");
                }
            }
        } else if (plate->type == 5 && !plate->active && player_on) {
            plate->active = true;
            game->play_sfx[SFX_SWITCH] = true;

            bool all_bells = true;
            for (int j = 0; j < stage->plate_count; j++) {
                if (stage->plates[j].type == 5 && !stage->plates[j].active) {
                    all_bells = false;
                }
            }
            if (all_bells) {
                stage->terminal_online = true;
                showBanner(stage, "ALL BELLS RUNG! Head to the Exit!");
            } else {
                showBanner(stage, "BELL RUNG! Ring the remaining bells!");
            }
        }

        plate->player_was_on = player_on;
    }

    if (player->gwa >= 4.999f || player->slips >= 3) {
        player->gwa = 5.00f;
        game->play_sfx[SFX_GAMEOVER] = true;
        game->gameover_cursor = 0;
        game->scene = SCENE_GAMEOVER;
        return;
    }

    if (stage->course_id != 6 && stage->terminal_online && boxesOverlap(player_box, stage->exit_terminal)) {
        completeCurrentStage(game);
    }
}

static int findFreeStage6Slot(const Stage *stage) {
    for (int i = 0; i < 6; i++) {
        if (i >= stage->hazard_count || !stage->hazards[i].alive) {
            return i;
        }
    }
    return -1;
}

static void updateStage6Boss(GameState *game, Player *player, float dt) {
    Stage *stage = &game->stage;
    if (stage->course_id != 6) {
        return;
    }

    if (stage->boss_state == 0 && player->is_grounded && (player->y + player->h) <= 138.0f) {
        stage->boss_state = 1;
        stage->boss_anim_timer = 0.0f;
        stage->boss_row = 2;
        stage->boss_frame = 0;
        for (int i = 0; i < stage->hazard_count; i++) {
            stage->hazards[i].alive = false;
        }
        game->play_sfx[SFX_SWITCH] = true;
        showBanner(stage, "Prof: I admit defeat! Take your grade!");
        return;
    }

    if (stage->boss_state == 1) {
        stage->boss_anim_timer += dt;
        int f = (int)(stage->boss_anim_timer / 0.25f);
        stage->boss_row = 2;
        if (f >= 5) {
            stage->boss_state = 2;
            stage->boss_frame = 5;
            showBanner(stage, "Touch the defeated Prof to finish CMSC 11!");
        } else {
            stage->boss_frame = f;
        }
        return;
    }

    if (stage->boss_state == 2) {
        stage->boss_row = 2;
        stage->boss_frame = 5;
        Rect2D player_box = {player->x, player->y, player->w, player->h};
        Rect2D boss_touch = {stage->boss_x + 4.0f, 94.0f, 56.0f, 42.0f};
        if (boxesOverlap(player_box, boss_touch)) {
            completeCurrentStage(game);
        }
        return;
    }

    stage->boss_anim_timer += dt;
    if (stage->boss_attack_timer > 3.22f) {
        stage->boss_attack_timer -= dt;
        stage->boss_row = 1;
        stage->boss_frame = 4; /* after throw anim */
        return;
    }

    int slot = findFreeStage6Slot(stage);
    if (slot < 0) {
        /* Timing foR barrel throws*/
        stage->boss_attack_timer = 0.90f;
        stage->boss_row = 0;
        stage->boss_frame = 2 + (((int)(stage->boss_anim_timer * 2.0f)) % 2);
        return;
    }

    stage->boss_attack_timer -= dt;
    if (stage->boss_attack_timer > 0.75f) {
        stage->boss_row = 0;
        stage->boss_frame = ((int)(stage->boss_anim_timer * 3.0f)) % 4;
    } else if (stage->boss_attack_timer > 0.0f) {
        stage->boss_row = 1;
        int windup = (int)(((0.75f - stage->boss_attack_timer) / 0.75f) * 4.0f);
        stage->boss_frame = (windup > 3) ? 3 : windup;
    }

    if (stage->boss_attack_timer > 0.0f) {
        return;
    }
    stage->boss_attack_timer = 3.5f;
    stage->boss_row = 1;
    stage->boss_frame = 4;

    static const float y_levels[3] = {428.0f, 324.0f, 220.0f};
    int tier = stage->boss_spawn_tier % 3;
    stage->boss_spawn_tier = (tier + 2) % 3;
    float dir = (tier % 2 == 0) ? 130.0f : -130.0f;
    float hx = (dir > 0.0f) ? 60.0f : 860.0f;

    stage->hazards[slot] = (Hazard){
        {hx, y_levels[tier], 20.0f, 20.0f}, 0, dir, 50.0f, 900.0f, y_levels[tier], 0.0f, true, 0.0f
    };
    if (slot >= stage->hazard_count) {
        stage->hazard_count = slot + 1;
    }
    showBanner(stage, "Barrel thrown! Watch the tiers!");
}

void updateStageGameplay(GameState *game, const InputState *input, float dt) {
    Stage *stage = &game->stage;
    Player *player = &game->isko;

    if (dt > 0.05f) dt = 0.05f;
    if (stage->banner_timer > 0.0f) stage->banner_timer -= dt;
    if (player->invuln_timer > 0.0f) player->invuln_timer -= dt;

    stage->time_remaining -= dt;
    if (stage->time_remaining <= 0.0f) {
        stage->time_remaining = 0.0f;
        player->gwa = 5.00f;
        player->slips = 3;
        game->play_sfx[SFX_GAMEOVER] = true;
        game->gameover_cursor = 0;
        game->scene = SCENE_GAMEOVER;
        return;
    }

    float gravity = 980.0f * stage->gravity_scale;
    float prev_y = player->y;

    updateMovingPlatforms(stage, player, dt);
    handleLadderAndJump(game, input, gravity, dt);
    movePlayerAndCrateX(stage, player, gravity, dt);
    movePlayerY(game, stage, player, prev_y, dt);
    updateCollectibles(game, stage, player, dt);

    if (stage->course_id == 6 && player->y > 140.0f) {
        bool off_left = (player->x < 32.0f);
        bool off_right = (player->x + player->w > (float)SCREEN_W - 32.0f);
        if (off_left || off_right) {
            applyPenalty(game, 0.75f, 1);
            player->x = player->spawn_x;
            player->y = player->spawn_y;
            player->vx = 0.0f;
            player->vy = 0.0f;
            showBanner(stage, "FELL OFF TOWER! +0.75 GWA & 1 Slip!");
        }
    }

    updateStage6Boss(game, player, dt);
    if (game->scene != SCENE_GAME) {
        return;
    }
    updateHazards(game, stage, player, prev_y, dt);
    checkPlatesAndExit(game, stage, player, input, dt);
}
