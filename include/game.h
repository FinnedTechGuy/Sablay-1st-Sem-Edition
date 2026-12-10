#ifndef GAME_H
#define GAME_H

#include <stdbool.h>

#define SCREEN_W     960
#define SCREEN_H     576
#define HUD_H        64
#define TOTAL_STAGES 6
#define TOTAL_PAPERS 7
#define SAVE_PATH    "save_profile.txt"

typedef struct {
    float x;
    float y;
    float w;
    float h;
} Rect2D;

typedef enum {
    SCENE_MENU = 0,
    SCENE_SETTINGS,
    SCENE_REFERENCES,
    SCENE_BRIEFING,
    SCENE_GAME,
    SCENE_GAMEOVER,
    SCENE_VICTORY
} SceneState;

typedef enum {
    SFX_MOVE = 0,
    SFX_SELECT,
    SFX_JUMP,
    SFX_PAPER,
    SFX_COFFEE,
    SFX_SWITCH,
    SFX_STOMP,
    SFX_HURT,
    SFX_CLEAR,
    SFX_GAMEOVER,
    SFX_COUNT
} SfxId;

typedef struct {
    float x;
    float y;
    float vx;
    float vy;
    float w;
    float h;
    float spawn_x;
    float spawn_y;
    bool is_grounded;
    bool on_ladder;
    bool facing_right;
    float gwa;
    float invuln_timer;
    float anim_timer;
    int anim_frame;
    int slips;
    int papers;
    int stomp_streak;
} Player;

typedef struct {
    Rect2D rect;
    bool is_moving;
    float min_x;
    float max_x;
    float move_speed;
    float move_dir;
    bool is_hurdle;
} Platform;

typedef struct {
    Rect2D rect;
    int type;       /* 0 = crate, 1 = seq1, 2 = seq2, 3 = math root, 4 = logic input, 5 = bell */
    bool active;
    bool is_correct;
    bool player_was_on;
    int value;
    float cooldown;
    char label[12];
} Plate;

typedef struct {
    Rect2D rect;
    int kind;       /* 0 = ground stress, 1 = floating orb */
    float vx;
    float min_x;
    float max_x;
    float base_y;
    float phase;
    bool alive;
    float stomp_timer;
} Hazard;

typedef struct {
    Rect2D rect;
    int kind;       /* 0 = paper, 1 = coffee */
    bool collected;
    float phase;
    int paper_id;
} Collectible;

typedef struct {
    int course_id;
    int seq_step;
    char code[12];
    char subtitle[12];
    char title[48];
    char hint[88];
    char banner[64];
    float gravity_scale;
    float time_limit;
    float time_remaining;
    float banner_timer;
    bool terminal_online;
    bool logic_inputs[3];
    Rect2D exit_terminal;

    Platform platforms[20];
    int platform_count;
    Rect2D ladders[6];
    int ladder_count;
    Rect2D crate;
    float crate_vy;
    bool has_crate;
    Plate plates[4];
    int plate_count;
    Hazard hazards[6];
    int hazard_count;
    Collectible items[4];
    int item_count;

    float boss_x;
    float boss_y;
    float boss_attack_timer;
    int boss_spawn_tier;
    int boss_state;        /* 0 = active/throwing, 1 = admitting defeat, 2 = broken down */
    float boss_anim_timer;
    int boss_row;          /* 0 = idle, 1 = throw, 2 = defeat */
    int boss_frame;
} Stage;

typedef struct {
    bool left;
    bool right;
    bool up;
    bool down;
    bool jump;
    bool interact;
} InputState;

typedef struct {
    SceneState scene;
    SceneState settings_back;
    bool should_exit;
    bool paused;

    int best_score;
    int current_stage;
    int master_volume;
    int sfx_volume;
    float best_gwa;

    float saved_gwa;
    int saved_score;
    bool saved_paper_flags[TOTAL_PAPERS];

    float entry_gwa;
    int entry_score;
    int entry_papers;
    bool entry_paper_flags[TOTAL_PAPERS];

    int total_score;
    bool paper_flags[TOTAL_PAPERS];

    int menu_cursor;
    int settings_cursor;
    int gameover_cursor;
    int pause_cursor;

    bool play_sfx[SFX_COUNT];
    Player isko;
    Stage stage;
} GameState;

bool loadProfile(GameState *game, const char *path);
bool saveProfile(const GameState *game, const char *path);
void startNewRun(GameState *game, int start_stage);
void continueSavedRun(GameState *game);
void saveCheckpoint(GameState *game);
void retakeCurrentStage(GameState *game);
void applyPenalty(GameState *game, float gwa_delta, int slip_delta);
void applyRecovery(GameState *game, float gwa_delta, int points);
const char *laudeTag(float gwa, bool short_tag);
const char *laudeQuote(float gwa);
bool evaluateLogicCircuit(const Stage *stage);
void loadStageRoom(GameState *game, int course_id);
void updateStageGameplay(GameState *game, const InputState *input, float dt);

#endif
