// language: C++, file: config.h, target: PS4
// Menu configuration — save/load settings to /data/GoldHEN/rmiharg/
#pragma once

#include "types.h"

#define CONFIG_DIR  "/data/GoldHEN/rmiharg/"
#define CONFIG_FILE CONFIG_DIR "config.ini"
#define LOG_FILE    CONFIG_DIR "log.txt"
#define LOC_FILE    CONFIG_DIR "locations.txt"
#define SDK_DIR     CONFIG_DIR "sdk/"

namespace config {

// ---- movement ----
struct Movement {
    float fly_speed       = 5.0f;
    float tp_speed        = 10.0f;
    int   tp_mode         = 0;         // 0=instant, 1=smooth
    float hop_size        = 300.0f;
    int   hop_ms          = 100;
    bool  no_underground  = true;
};

// ---- aimbot ----
struct Aim {
    bool  on              = false;
    float fov             = 15.0f;
    float smooth          = 5.0f;
    bool  head            = true;
    bool  visible         = true;
    int   circle_mode     = 0;
    float range           = 200.0f;
};

// ---- ESP ----
struct ESP {
    bool  on              = false;
    bool  labels          = true;
    bool  cars            = false;
    bool  cannons         = false;
    float thick           = 1.0f;
    float maxdist         = 300.0f;
    bool  show            = true;
    bool  tour_off        = false;

    // player ESP
    bool  pesp_on         = false;
    bool  pesp_labels     = true;
    float pesp_maxdist    = 250.0f;
    bool  pesp_show       = true;

    // color: bot
    int   bot_r=255, bot_g=0, bot_b=0, bot_col=0;
    // color: teammate
    int   tm_r=0, tm_g=255, tm_b=0, tm_col=0;
    // color: player
    int   ply_r=255, ply_g=255, ply_b=0, ply_col=0;
    // color: car
    int   car_r=0, car_g=128, car_b=255, car_col=0;
    // color: cannon
    int   can_r=255, can_g=128, can_b=0, can_col=0;

    // chest ESP
    bool  chest_esp       = false;
    float chest_esp_range = 100.0f;
    bool  chest_esp_labels = true;
    bool  chest_esp_hide_opened = true;
};

// ---- tour ----
struct Tour {
    bool  au_tour         = false;
    float reach           = 3.0f;
    float avoid_m         = 5.0f;
    float hover_m         = 2.0f;
    bool  ring            = false;
    bool  lowgfx          = false;
    bool  nowater         = false;
    bool  sweep           = false;
    int   look_ms         = 500;
    bool  cont_search     = false;
    bool  skip_stacked    = false;
    bool  skip_opened     = false;
    int   chest_counter   = 0;
    int   ram_wait_ms     = 100;
    int   ram_chests      = 0;
    int   revisit_s       = 0;
    bool  hazards         = true;
    bool  log             = false;
};

// ---- vehicle ----
struct Vehicle {
    bool  hold_seat       = false;
    int   hold_seat_idx   = 0;
    bool  cannon_push     = false;
    bool  cannon_ghost    = false;
    bool  cannon_smart    = false;
    bool  cannon_place    = false;
    bool  swap_on         = false;
    float swap_hp         = 50.0f;
    bool  swap_free       = false;
    float swap_avoid_m    = 5.0f;
    int   swap_types      = 0;
    bool  upright_lock    = false;
    bool  veh_nofall      = false;
};

// ---- auto ----
struct Auto {
    bool  auto_open       = false;
    bool  auto_reenter    = false;
    bool  au_queue        = false;
    int   au_q_every      = 60;
    bool  au_q_first      = false;
    int   au_qbtn         = 0;
    bool  au_drop         = false;
    bool  au_leave        = false;
    int   au_max_min      = 0;
    bool  au_enabled      = false;
    int   au_types        = 0;
};

// ---- cosmetics ----
struct Cosmetics {
    bool  on              = false;
    int   method          = 0;
    int   server          = 0;
    // cos0..cosN and cosl0..coslN stored in dynamic arrays
};

// ---- graphics ----
struct Graphics {
    bool  on              = false;
    int   aa              = -1;
    int   shadow          = -1;
    int   tex             = -1;
    int   res             = -1;
    int   fps             = -1;
    int   post            = -1;
    int   blur            = -1;
    int   grass           = -1;
    int   foliage         = -1;
    int   effects         = -1;
    int   view            = -1;
};

// ---- HUD / overlay ----
struct HUD {
    bool  draw_on_top     = true;
    float bg_alpha        = 0.6f;
    int   theme           = 0;
    bool  hud_status      = true;
    bool  block_input     = false;
    bool  hide_names      = false;
    int   hide_who        = 0;
    bool  hide_everywhere = false;
};

// ---- combat (new from RMiHARG) ----
struct Combat {
    bool  silent_aim       = false;
    bool  no_recoil        = false;
    bool  rapid_fire       = false;
    bool  triggerbot        = false;
    bool  aim_predict       = false;
    int   predict_ms        = 150;
    bool  humanize          = true;
};

// ---- exploits (new from RMiHARG) ----
struct Exploits {
    bool  infinite_jump     = false;
    bool  moon_jump         = false;
    bool  pogo_stick        = false;
    bool  speed_hack        = false;
    float speed_level       = 1200.0f;
    bool  ghost_mode        = false;
    bool  health_lock       = false;
    bool  shield_lock       = false;
    bool  low_gravity       = false;
    float gravity_scale     = 0.3f;
    bool  drunk_gravity     = false;
    bool  no_fall_damage    = false;
    bool  loot_goblin       = false;
    float loot_radius       = 500.0f;
    bool  kick_guard        = false;
    int   fov_override      = 0;         // 0 = off, else FOV degrees
    bool  boneless          = false;
    bool  moonwalk          = false;
    bool  hover_feet        = false;
    bool  slide_mode        = false;
    bool  spin2win          = false;
    bool  flip_gravity      = false;
    bool  rotation_hold     = false;
    bool  goto_cannon       = false;
    bool  no_grass          = false;
    bool  storm_surge       = false;
};

// ---- wraps / skins (new from RMiHARG) ----
struct Wraps {
    bool  skin_changer      = false;
    int   skin_preset       = 0;
    bool  wrap_changer      = false;
    int   wrap_preset       = 0;
    bool  vwrap_changer     = false;
    int   vwrap_preset      = 0;
    bool  chrome_skin       = false;
    int   chrome_preset     = 0;
};

// ---- ESP extended (new from RMiHARG) ----
struct ESPExt {
    bool  skeleton_esp      = false;
    bool  snaplines         = false;
    bool  health_bars       = false;
    bool  fov_circle        = false;
    int   fov_circle_deg    = 15;
};

// ---- misc ----
struct Misc {
    float heal_hp         = 100.0f;
    float heal_slurp      = 0.0f;
    float heal_reach      = 5.0f;
    bool  avoid_storm     = false;
    float storm_hp        = 50.0f;
    bool  water_guard     = false;
    bool  no_vibe         = false;
    bool  stay_logged     = false;
    bool  autosave        = true;
    bool  ground_snap     = false;
    float loc_radius      = 100.0f;
    bool  loc_loop        = false;
    int   loc_wait_ms     = 0;
    bool  anchor          = false;
    bool  lift            = false;
    bool  fast_scan       = false;
    bool  freeze          = false;
    int   delay_ms        = 0;
    bool  noclip_tour     = false;
    bool  lock_heading    = false;
    bool  lock_input      = false;
    int   push_ms         = 0;
    bool  eh_nofall       = false;
    float aura_radius     = 0.0f;
    bool  ammo_boxes      = false;
    bool  other_containers = false;
    int   hold_ms         = 0;
};

// ---- master config ----
struct Config {
    Movement  move;
    Aim       aim;
    ESP       esp;
    Tour      tour;
    Vehicle   veh;
    Auto      aut;
    Cosmetics cos;
    Graphics  gfx;
    HUD       hud;
    Misc      misc;
    Combat    combat;
    Exploits  expl;
    Wraps     wraps;
    ESPExt    espx;
};

extern Config g_cfg;

bool load();
bool save();
void set_defaults();
void log(const char* fmt, ...);

} // namespace config
