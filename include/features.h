// language: C++, file: features.h, target: PS4, game: Fortnite 43.10
// Feature modules — all game modification logic
#pragma once

#include "types.h"

// ---- game state cache (refreshed each tick) ----
namespace game {

struct PlayerData {
    void*    pawn;              // FortPlayerPawnAthena*
    void*    controller;       // FortPlayerControllerAthena*
    void*    player_state;
    FVector  location;
    FRotator rotation;
    float    health;
    float    shield;
    bool     alive;
    bool     in_vehicle;
    void*    vehicle;
    int      team_id;
};

extern PlayerData  g_local;
extern PlayerData  g_players[100];
extern int         g_player_count;
extern void*       g_world;
extern void*       g_game_instance;
extern void*       g_game_state;

bool refresh_cache();

// ---- resolved offsets (found via reflection, cached) ----
struct ResolvedOffsets {
    // FortPlayerPawnAthena
    uint32_t pawn_health;
    uint32_t pawn_shield;
    uint32_t pawn_team_index;
    uint32_t pawn_root_component;
    uint32_t pawn_mesh;
    uint32_t pawn_is_dbno;

    // SceneComponent
    uint32_t comp_relative_location;   // = 0x200 from binary (RelativeLocation + 0x200)
    uint32_t comp_relative_rotation;
    uint32_t comp_attach_parent;

    // Controller
    uint32_t ctrl_control_rotation;
    uint32_t ctrl_viewed_pawn;

    // Vehicle
    uint32_t veh_driver;
    uint32_t veh_seat_index;

    // BuildingContainer
    uint32_t container_already_searched;
    uint32_t container_search_mask;

    // BodyInstance (for upright lock)
    uint32_t body_instance;            // = 0x380 from binary
    uint32_t body_lock_x_rot;
    uint32_t body_lock_x_mask;
    uint32_t body_lock_y_rot;
    uint32_t body_lock_y_mask;

    // SafeZoneIndicator
    uint32_t storm_center;
    uint32_t storm_radius;
    uint32_t storm_next_center;
    uint32_t storm_next_radius;

    // UE4 functions (resolved once)
    void* fn_set_actor_location;
    void* fn_set_world_location;
    void* fn_set_actor_transform;
    void* fn_add_actor_world_offset;
    void* fn_set_actor_loc_and_rot;
    void* fn_set_world_loc_and_rot;
    void* fn_set_control_rotation;
    void* fn_server_update_physics;
    void* fn_set_physics_linear_vel;
    void* fn_set_physics_angular_vel;
    void* fn_set_center_of_mass;
    void* fn_set_enable_gravity;
    void* fn_set_constraint_mode;
    void* fn_server_aircraft_jump;
    void* fn_server_request_seat;
    void* fn_server_exit_vehicle;
    void* fn_server_vehicle_input;
    void* fn_server_ignore_fall_dmg;
    void* fn_set_actor_collision;
    void* fn_force_kill;
    void* fn_server_suicide;
    void* fn_get_health;
    void* fn_apply_cosmetic_loadout;
    void* fn_on_rep_cosmetic_loadout;
    void* fn_load_asset_blocking;
    void* fn_return_to_main_menu;
    void* fn_matchmaking_ready;
    void* fn_is_matchmaking;
    void* fn_line_trace_single;
    void* fn_find_path_to_location;
    void* fn_execute_console_cmd;
    void* fn_get_actor_bounds;
    void* fn_is_already_searched;
    void* fn_get_ocean_height;
    void* fn_get_water_surface;
    void* fn_is_parachute_open;
    void* fn_get_driver;
    void* fn_find_seat_index;
    void* fn_get_vehicle_seat_index;
    void* fn_set_view_dist_quality;
    void* fn_set_shadow_quality;
    void* fn_set_texture_quality;
    void* fn_set_effect_quality;
    void* fn_set_res_scale;
    void* fn_set_frame_rate_limit;
    void* fn_apply_settings;
    void* fn_get_spread_degrees;

    // new from RMiHARG
    void* fn_get_camera_location;
    void* fn_get_camera_rotation;
    void* fn_server_attempt_interact;
    void* fn_server_veh_eject_zipline;
    void* fn_on_pawn_exit_vehicle;
    void* fn_get_pawn;
    void* fn_is_a_bot;
    void* fn_get_bone_location_by_name;
    void* fn_set_timer_by_event;

    // character movement offsets
    uint32_t char_move_component;
    uint32_t cmc_max_walk_speed;
    uint32_t cmc_jump_z_velocity;
    uint32_t cmc_gravity_scale;
    uint32_t cmc_max_falling_speed;

    // weapon offsets
    uint32_t weapon_fire_delay;
    uint32_t weapon_recoil_vert;
    uint32_t weapon_recoil_horiz;

    // pawn extended
    uint32_t pawn_max_health;
    uint32_t pawn_max_shield;

    // camera manager
    uint32_t pcm_default_fov;

    bool resolved;
};

extern ResolvedOffsets g_off;

bool resolve_offsets();

} // namespace game

// ---- feature modules ----
namespace features {

// movement
void tick_fly();
void tick_teleport();
void tick_hop();
void set_location(const FVector& loc);
void set_location_and_rotation(const FVector& loc, const FRotator& rot);

// aimbot
void tick_aim();
void* find_best_target(float& out_dist);
FVector get_bone_location(void* pawn, int bone_id);
bool is_visible(const FVector& from, const FVector& to);

// ESP
void draw_esp(void* canvas);
void draw_player_esp(void* canvas);
void draw_chest_esp(void* canvas);
void draw_vehicle_esp(void* canvas);

// tour (auto-loot)
void tick_tour();
void tour_find_next_target();

// vehicle
void tick_vehicle();
void tick_upright_lock();

// auto (queue, drop, leave)
void tick_auto();

// cosmetics
void tick_cosmetics();
void apply_loadout();

// graphics
void apply_graphics_settings();

// misc
void tick_misc();
void tick_storm_avoid();
void tick_water_guard();
void tick_heal();
void snap_to_ground();

// combat (new from RMiHARG)
void tick_combat();
void tick_silent_aim();
void tick_no_recoil();
void tick_rapid_fire();
void tick_triggerbot();

// exploits (new from RMiHARG)
void tick_exploits();
void tick_infinite_jump();
void tick_moon_jump();
void tick_pogo_stick();
void tick_speed_hack();
void tick_ghost_mode();
void tick_health_lock();
void tick_shield_lock();
void tick_gravity_mods();
void tick_no_fall_damage();
void tick_loot_goblin();
void tick_kick_guard();
void tick_fov_override();
void tick_boneless();
void tick_fun_mods();     // moonwalk, hover feet, slide, spin2win, flip gravity
void goto_cannon();

// wraps / skins (new from RMiHARG)
void apply_skin_preset();
void apply_wrap_preset();
void apply_vwrap_preset();
void apply_chrome_preset();

// ESP extended (new from RMiHARG)
void draw_skeleton_esp(void* canvas);
void draw_snaplines(void* canvas);
void draw_health_bars(void* canvas);
void draw_fov_circle(void* canvas);

// camera helpers (new from RMiHARG)
FVector  get_camera_location();
FRotator get_camera_rotation();
FVector  get_bone_location_by_name(void* mesh, const char* bone_name);
bool     world_to_screen(const FVector& world, float& sx, float& sy);

// SDK dump
void dump_sdk();

} // namespace features
