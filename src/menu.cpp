// language: C++, file: menu.cpp, target: PS4
// Sub-page menu — RMiHARG theme, section list → item pages, UE4 canvas
#include "../include/menu.h"
#include "../include/ue4.h"
#include "../include/features.h"
#include "../include/config.h"
#include <string.h>
#include <stdio.h>

extern uint64_t get_time_us();  // defined in main.cpp

namespace menu {

// ---- wrappers for bool-returning functions used as void actions ----
static void action_save() { config::save(); }
static void action_load() { config::load(); }

// ---- state ----
bool g_visible = false;
Page g_page    = Page::MAIN;
int  g_cursor  = 0;

static uint32_t s_prev_buttons = 0;
static uint32_t s_curr_buttons = 0;
static uint64_t s_hold_time[32] = {};
static uint64_t s_last_repeat[32] = {};

// ---- sub-page state ----
static int s_main_cursor = 0;   // remembered cursor on main list
static int s_scroll      = 0;   // scroll offset in rows

// ---- page data ----
static constexpr int MAX_ITEMS = 40;
struct PageData {
    MenuItem items[MAX_ITEMS];
    int      count;
    const char* title;
};
static PageData s_pages[(int)Page::COUNT];

// ---- section map (main list → page index) ----
struct SectionLink {
    const char* label;
    Page        target;
};

static SectionLink s_sections[] = {
    { "MOVEMENT",      Page::MOVEMENT  },
    { "AIMBOT",        Page::AIM       },
    { "COMBAT",        Page::COMBAT    },
    { "ESP",           Page::ESP       },
    { "ESP+",          Page::ESP_EXT   },
    { "AUTO TOUR",     Page::TOUR      },
    { "VEHICLE",       Page::VEHICLE   },
    { "AUTO",          Page::AUTO      },
    { "EXPLOITS",      Page::EXPLOITS  },
    { "CHAOS",         Page::CHAOS     },
    { "COSMETICS",     Page::COSMETICS },
    { "WRAPS / SKINS", Page::WRAPS     },
    { "GRAPHICS",      Page::GRAPHICS  },
    { "HUD",           Page::HUD       },
    { "MISC",          Page::MISC      },
    { "STATS / DEV",   Page::LOCATIONS },
};
static constexpr int NUM_SECTIONS = 16;

// ---- colors — deep purple RMiHARG theme ----
static FLinearColor col_bg        = { 0.04f, 0.01f, 0.10f, 0.92f };
static FLinearColor col_border    = { 0.45f, 0.08f, 0.70f, 0.80f };
static FLinearColor col_title     = { 0.85f, 0.65f, 0.15f, 1.0f  };
static FLinearColor col_subtitle  = { 0.65f, 0.60f, 0.55f, 0.80f };
static FLinearColor col_sec_text  = { 0.60f, 0.18f, 0.85f, 1.0f  };
static FLinearColor col_sel       = { 0.35f, 0.08f, 0.55f, 0.70f };
static FLinearColor col_text      = { 1.0f,  1.0f,  1.0f,  1.0f  };
static FLinearColor col_dim       = { 0.55f, 0.50f, 0.60f, 0.80f };
static FLinearColor col_on        = { 0.15f, 0.80f, 0.30f, 1.0f  };
static FLinearColor col_on_bg     = { 0.08f, 0.35f, 0.12f, 0.80f };
static FLinearColor col_off       = { 0.50f, 0.50f, 0.50f, 1.0f  };
static FLinearColor col_off_bg    = { 0.20f, 0.20f, 0.22f, 0.60f };
static FLinearColor col_val       = { 0.55f, 0.45f, 1.0f,  1.0f  };
static FLinearColor col_val_bg    = { 0.20f, 0.10f, 0.40f, 0.60f };
static FLinearColor col_badge     = { 0.50f, 0.15f, 0.75f, 0.70f };
static FLinearColor col_sep       = { 0.40f, 0.10f, 0.60f, 0.40f };
static FLinearColor col_arrow     = { 0.70f, 0.50f, 0.90f, 0.90f };
static FLinearColor col_run       = { 0.85f, 0.85f, 0.85f, 1.0f  };
static FLinearColor col_run_bg    = { 0.25f, 0.12f, 0.45f, 0.70f };
static FLinearColor col_back_text = { 0.75f, 0.55f, 0.95f, 0.90f };

// ---- layout ----
static constexpr float MENU_X      = 50.0f;
static constexpr float MENU_Y      = 40.0f;
static constexpr float MENU_W      = 440.0f;
static constexpr float TITLE_H     = 40.0f;
static constexpr float ROW_H       = 30.0f;
static constexpr float PAD_X       = 14.0f;
static constexpr float BORDER_W    = 2.0f;
static constexpr int   MAX_VIS     = 14;
static constexpr float TEXT_S      = 0.75f;
static constexpr float SEC_TEXT_S  = 0.80f;
static constexpr float TITLE_S     = 1.05f;
static constexpr float BADGE_H    = 18.0f;
static constexpr float FOOTER_H   = 22.0f;

// ---- input helpers ----
static inline int bit_index(uint32_t btn) {
    int i = 0;
    while (btn > 1) { btn >>= 1; i++; }
    return i;
}

bool just_pressed(uint32_t btn) {
    return (s_curr_buttons & btn) && !(s_prev_buttons & btn);
}

bool is_held(uint32_t btn) {
    return (s_curr_buttons & btn) != 0;
}

static bool repeat_check(uint32_t btn, uint64_t now_us, uint64_t initial_ms, uint64_t repeat_ms) {
    int idx = bit_index(btn);
    if (just_pressed(btn)) {
        s_hold_time[idx] = now_us;
        s_last_repeat[idx] = now_us;
        return true;
    }
    if (!is_held(btn)) {
        s_hold_time[idx] = 0;
        return false;
    }
    uint64_t held = (now_us - s_hold_time[idx]) / 1000;
    if (held < initial_ms) return false;
    uint64_t since = (now_us - s_last_repeat[idx]) / 1000;
    if (since >= repeat_ms) {
        s_last_repeat[idx] = now_us;
        return true;
    }
    return false;
}

// ---- select type options ----
static const char* s_tp_modes[]       = { "Instant", "Smooth", "Phase" };
static const char* s_circle_modes[]   = { "Off", "Inner", "Outer", "Both" };
static const char* s_hide_who[]       = { "All", "Streamer", "Team" };
static const char* s_quality_opts[]   = { "Low", "Medium", "High", "Epic" };
static const char* s_cos_methods[]    = { "Local", "Server", "Hybrid" };
static const char* s_veh_types[]      = { "Car", "Boat", "Heli", "Any" };
static const char* s_auto_types[]     = { "Solo", "Duo", "Squad", "Any" };

static const char* s_skin_presets[] = {
    "Shadow Black", "Shadow Purple", "Ghost White", "Ocean Teal",
    "Lava Red", "Primal Green", "Gold Dazzle", "Arctic Ops",
    "Urban Camo", "Jungle Camo", "Circuit Breaker", "Grid Iron",
    "Matte Black"
};
static const char* s_wrap_presets[] = {
    "Neon Glow", "Holo Foil", "Neural Net", "Rose Gold",
    "Molten Battle", "Cobalt Chrome", "Arctic Ops", "Viper Strike",
    "Ocean Drive", "Frozen Solid", "Storm Surge", "Primal Hunter",
    "Lava", "Matte Black", "Fracture"
};
static const char* s_vwrap_presets[] = {
    "Neon Glow", "Holo Foil", "Rose Gold", "Cobalt Chrome",
    "Ocean Drive", "Matte Black"
};
static const char* s_chrome_presets[] = {
    "Ghost", "Ocean", "Ice", "Gold", "Molten"
};

// ---- page builders ----
void build_pages() {
    // MOVEMENT
    {
        auto& p = s_pages[(int)Page::MOVEMENT];
        p.title = "Movement";
        p.count = 0;
        p.items[p.count++] = MENU_SLIDER_F("Fly Speed",     move.fly_speed,    0.5f, 20.0f, 0.5f);
        p.items[p.count++] = MENU_SLIDER_F("TP Speed",      move.tp_speed,     0.5f, 50.0f, 0.5f);
        p.items[p.count++] = { "TP Mode", ItemType::SELECT, &config::g_cfg.move.tp_mode, 0,2,1, s_tp_modes, 3, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_SLIDER_F("Hop Size",      move.hop_size,     100.0f, 5000.0f, 100.0f);
        p.items[p.count++] = MENU_SLIDER_I("Hop MS",        move.hop_ms,       50, 2000, 50);
        p.items[p.count++] = MENU_TOGGLE("No Underground",  move.no_underground);
    }

    // AIM
    {
        auto& p = s_pages[(int)Page::AIM];
        p.title = "Aimbot";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Enable",          aim.on);
        p.items[p.count++] = MENU_SLIDER_F("FOV",           aim.fov,          1.0f, 180.0f, 1.0f);
        p.items[p.count++] = MENU_SLIDER_F("Smooth",        aim.smooth,       1.0f, 20.0f,  0.5f);
        p.items[p.count++] = MENU_TOGGLE("Head Only",       aim.head);
        p.items[p.count++] = MENU_TOGGLE("Visible Only",    aim.visible);
        p.items[p.count++] = { "Circle", ItemType::SELECT, &config::g_cfg.aim.circle_mode, 0,3,1, s_circle_modes, 4, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_SLIDER_F("Range (m)",     aim.range,        10.0f, 500.0f, 10.0f);
    }

    // COMBAT
    {
        auto& p = s_pages[(int)Page::COMBAT];
        p.title = "Combat";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Silent Aim",      combat.silent_aim);
        p.items[p.count++] = MENU_TOGGLE("No Recoil",       combat.no_recoil);
        p.items[p.count++] = MENU_TOGGLE("Rapid Fire",      combat.rapid_fire);
        p.items[p.count++] = MENU_TOGGLE("Triggerbot",       combat.triggerbot);
        p.items[p.count++] = MENU_TOGGLE("Aim Predict",     combat.aim_predict);
        p.items[p.count++] = MENU_SLIDER_I("Predict MS",    combat.predict_ms,  50, 500, 10);
        p.items[p.count++] = MENU_TOGGLE("Humanize",        combat.humanize);
    }

    // ESP
    {
        auto& p = s_pages[(int)Page::ESP];
        p.title = "ESP";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Item ESP",        esp.on);
        p.items[p.count++] = MENU_TOGGLE("Labels",          esp.labels);
        p.items[p.count++] = MENU_TOGGLE("Cars",            esp.cars);
        p.items[p.count++] = MENU_TOGGLE("Cannons",         esp.cannons);
        p.items[p.count++] = MENU_SLIDER_F("Thickness",     esp.thick,        0.5f, 5.0f, 0.5f);
        p.items[p.count++] = MENU_SLIDER_F("Max Dist",      esp.maxdist,      50.0f, 500.0f, 10.0f);
        p.items[p.count++] = MENU_TOGGLE("Player ESP",      esp.pesp_on);
        p.items[p.count++] = MENU_TOGGLE("Player Labels",   esp.pesp_labels);
        p.items[p.count++] = MENU_SLIDER_F("P Max Dist",    esp.pesp_maxdist, 50.0f, 500.0f, 10.0f);
        p.items[p.count++] = MENU_TOGGLE("Chest ESP",       esp.chest_esp);
        p.items[p.count++] = MENU_SLIDER_F("Chest Range",   esp.chest_esp_range, 10.0f, 200.0f, 5.0f);
        p.items[p.count++] = MENU_TOGGLE("Chest Labels",    esp.chest_esp_labels);
        p.items[p.count++] = MENU_TOGGLE("Hide Opened",     esp.chest_esp_hide_opened);
    }

    // ESP_EXT
    {
        auto& p = s_pages[(int)Page::ESP_EXT];
        p.title = "ESP+";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Skeleton ESP",    espx.skeleton_esp);
        p.items[p.count++] = MENU_TOGGLE("Snaplines",       espx.snaplines);
        p.items[p.count++] = MENU_TOGGLE("Health Bars",     espx.health_bars);
        p.items[p.count++] = MENU_TOGGLE("FOV Circle",      espx.fov_circle);
        p.items[p.count++] = MENU_SLIDER_I("FOV Deg",       espx.fov_circle_deg, 5, 90, 1);
    }

    // TOUR
    {
        auto& p = s_pages[(int)Page::TOUR];
        p.title = "Auto Tour";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Enable",          tour.au_tour);
        p.items[p.count++] = MENU_SLIDER_F("Reach (m)",     tour.reach,       1.0f, 50.0f, 1.0f);
        p.items[p.count++] = MENU_SLIDER_F("Avoid (m)",     tour.avoid_m,     0.0f, 100.0f, 5.0f);
        p.items[p.count++] = MENU_SLIDER_F("Hover (m)",     tour.hover_m,     1.0f, 20.0f, 0.5f);
        p.items[p.count++] = MENU_TOGGLE("Ring Priority",   tour.ring);
        p.items[p.count++] = MENU_TOGGLE("Low GFX",         tour.lowgfx);
        p.items[p.count++] = MENU_TOGGLE("No Water",        tour.nowater);
        p.items[p.count++] = MENU_TOGGLE("Sweep",           tour.sweep);
        p.items[p.count++] = MENU_SLIDER_I("Look MS",       tour.look_ms,     100, 5000, 100);
        p.items[p.count++] = MENU_TOGGLE("Continue Search", tour.cont_search);
        p.items[p.count++] = MENU_TOGGLE("Skip Stacked",    tour.skip_stacked);
        p.items[p.count++] = MENU_TOGGLE("Skip Opened",     tour.skip_opened);
        p.items[p.count++] = MENU_SLIDER_I("Chest Counter", tour.chest_counter, 0, 999, 1);
        p.items[p.count++] = MENU_SLIDER_I("RAM Wait MS",   tour.ram_wait_ms, 0, 5000, 100);
        p.items[p.count++] = MENU_SLIDER_I("RAM Chests",    tour.ram_chests,  0, 100, 1);
    }

    // VEHICLE
    {
        auto& p = s_pages[(int)Page::VEHICLE];
        p.title = "Vehicle";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Hold Seat",       veh.hold_seat);
        p.items[p.count++] = MENU_SLIDER_I("Seat Index",    veh.hold_seat_idx, 0, 5, 1);
        p.items[p.count++] = MENU_TOGGLE("Cannon Push",     veh.cannon_push);
        p.items[p.count++] = MENU_TOGGLE("Cannon Ghost",    veh.cannon_ghost);
        p.items[p.count++] = MENU_TOGGLE("Cannon Smart",    veh.cannon_smart);
        p.items[p.count++] = MENU_TOGGLE("Auto Swap",       veh.swap_on);
        p.items[p.count++] = MENU_SLIDER_F("Swap HP",       veh.swap_hp,      0.0f, 100.0f, 5.0f);
        p.items[p.count++] = MENU_TOGGLE("Swap Free",       veh.swap_free);
        p.items[p.count++] = MENU_SLIDER_F("Swap Avoid",    veh.swap_avoid_m, 0.0f, 200.0f, 5.0f);
        p.items[p.count++] = { "Swap Types", ItemType::SELECT, &config::g_cfg.veh.swap_types, 0,3,1, s_veh_types, 4, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_TOGGLE("Upright Lock",    veh.upright_lock);
        p.items[p.count++] = MENU_TOGGLE("No Fall Dmg",     veh.veh_nofall);
    }

    // AUTO
    {
        auto& p = s_pages[(int)Page::AUTO];
        p.title = "Auto";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Auto Open",       aut.auto_open);
        p.items[p.count++] = MENU_TOGGLE("Auto Queue",      aut.au_queue);
        p.items[p.count++] = MENU_SLIDER_I("Q Every (s)",   aut.au_q_every,   10, 300, 5);
        p.items[p.count++] = MENU_TOGGLE("Auto Drop",       aut.au_drop);
        p.items[p.count++] = MENU_TOGGLE("Auto Leave",      aut.au_leave);
        p.items[p.count++] = MENU_SLIDER_I("Max Min",       aut.au_max_min,   1, 60, 1);
        p.items[p.count++] = MENU_TOGGLE("Enabled",         aut.au_enabled);
        p.items[p.count++] = { "Mode", ItemType::SELECT, &config::g_cfg.aut.au_types, 0,3,1, s_auto_types, 4, Page::MAIN, nullptr };
    }

    // EXPLOITS
    {
        auto& p = s_pages[(int)Page::EXPLOITS];
        p.title = "Exploits";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Infinite Jump",   expl.infinite_jump);
        p.items[p.count++] = MENU_TOGGLE("Speed Hack",      expl.speed_hack);
        p.items[p.count++] = MENU_SLIDER_F("Speed (uu)",    expl.speed_level,   600.0f, 5000.0f, 100.0f);
        p.items[p.count++] = MENU_TOGGLE("Ghost Mode",      expl.ghost_mode);
        p.items[p.count++] = MENU_TOGGLE("Health Lock",     expl.health_lock);
        p.items[p.count++] = MENU_TOGGLE("Shield Lock",     expl.shield_lock);
        p.items[p.count++] = MENU_TOGGLE("No Fall Dmg",     expl.no_fall_damage);
        p.items[p.count++] = MENU_TOGGLE("Loot Goblin",     expl.loot_goblin);
        p.items[p.count++] = MENU_SLIDER_F("Loot Radius",   expl.loot_radius,   100.0f, 2000.0f, 50.0f);
        p.items[p.count++] = MENU_TOGGLE("Kick Guard",      expl.kick_guard);
        p.items[p.count++] = MENU_SLIDER_I("FOV Override",  expl.fov_override,  0, 160, 5);
        p.items[p.count++] = MENU_TOGGLE("No Grass",        expl.no_grass);
        p.items[p.count++] = MENU_TOGGLE("Storm Surge",     expl.storm_surge);
        p.items[p.count++] = MENU_ACTION("Goto Cannon",     features::goto_cannon);
    }

    // CHAOS — client-side chaos mods
    {
        auto& p = s_pages[(int)Page::CHAOS];
        p.title = "Chaos";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Moon Jump",       expl.moon_jump);
        p.items[p.count++] = MENU_TOGGLE("Pogo Stick",      expl.pogo_stick);
        p.items[p.count++] = MENU_TOGGLE("Low Gravity",     expl.low_gravity);
        p.items[p.count++] = MENU_SLIDER_F("Grav Scale",    expl.gravity_scale, 0.05f, 1.0f, 0.05f);
        p.items[p.count++] = MENU_TOGGLE("Drunk Gravity",   expl.drunk_gravity);
        p.items[p.count++] = MENU_TOGGLE("Flip Gravity",    expl.flip_gravity);
        p.items[p.count++] = MENU_TOGGLE("Boneless",        expl.boneless);
        p.items[p.count++] = MENU_TOGGLE("Moonwalk",        expl.moonwalk);
        p.items[p.count++] = MENU_TOGGLE("Hover Feet",      expl.hover_feet);
        p.items[p.count++] = MENU_TOGGLE("Slide Mode",      expl.slide_mode);
        p.items[p.count++] = MENU_TOGGLE("Spin2Win",        expl.spin2win);
        p.items[p.count++] = MENU_TOGGLE("Rotation Hold",   expl.rotation_hold);
    }

    // COSMETICS
    {
        auto& p = s_pages[(int)Page::COSMETICS];
        p.title = "Cosmetics";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Enable",          cos.on);
        p.items[p.count++] = { "Method", ItemType::SELECT, &config::g_cfg.cos.method, 0,2,1, s_cos_methods, 3, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_SLIDER_I("Server",        cos.server,       0, 10, 1);
        p.items[p.count++] = MENU_ACTION("Apply Now",       features::apply_loadout);
    }

    // WRAPS
    {
        auto& p = s_pages[(int)Page::WRAPS];
        p.title = "Wraps & Skins";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Skin Changer",    wraps.skin_changer);
        p.items[p.count++] = { "Skin Preset", ItemType::SELECT, &config::g_cfg.wraps.skin_preset, 0,12,1, s_skin_presets, 13, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_ACTION("Apply Skin",      features::apply_skin_preset);
        p.items[p.count++] = MENU_TOGGLE("Wrap Changer",    wraps.wrap_changer);
        p.items[p.count++] = { "Wrap Preset", ItemType::SELECT, &config::g_cfg.wraps.wrap_preset, 0,14,1, s_wrap_presets, 15, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_ACTION("Apply Wrap",      features::apply_wrap_preset);
        p.items[p.count++] = MENU_TOGGLE("Veh Wrap",        wraps.vwrap_changer);
        p.items[p.count++] = { "Veh Preset", ItemType::SELECT, &config::g_cfg.wraps.vwrap_preset, 0,5,1, s_vwrap_presets, 6, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_ACTION("Apply Veh Wrap",  features::apply_vwrap_preset);
        p.items[p.count++] = MENU_TOGGLE("Chrome Skin",     wraps.chrome_skin);
        p.items[p.count++] = { "Chrome Preset", ItemType::SELECT, &config::g_cfg.wraps.chrome_preset, 0,4,1, s_chrome_presets, 5, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_ACTION("Apply Chrome",    features::apply_chrome_preset);
    }

    // GRAPHICS
    {
        auto& p = s_pages[(int)Page::GRAPHICS];
        p.title = "Graphics";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Enable",          gfx.on);
        p.items[p.count++] = { "AA", ItemType::SELECT, &config::g_cfg.gfx.aa, 0,3,1, s_quality_opts, 4, Page::MAIN, nullptr };
        p.items[p.count++] = { "Shadow", ItemType::SELECT, &config::g_cfg.gfx.shadow, 0,3,1, s_quality_opts, 4, Page::MAIN, nullptr };
        p.items[p.count++] = { "Texture", ItemType::SELECT, &config::g_cfg.gfx.tex, 0,3,1, s_quality_opts, 4, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_SLIDER_I("Res Scale",     gfx.res,          50, 100, 5);
        p.items[p.count++] = MENU_SLIDER_I("FPS Limit",     gfx.fps,          30, 120, 10);
        p.items[p.count++] = { "Post", ItemType::SELECT, &config::g_cfg.gfx.post, 0,3,1, s_quality_opts, 4, Page::MAIN, nullptr };
        p.items[p.count++] = { "Effects", ItemType::SELECT, &config::g_cfg.gfx.effects, 0,3,1, s_quality_opts, 4, Page::MAIN, nullptr };
        p.items[p.count++] = { "View Dist", ItemType::SELECT, &config::g_cfg.gfx.view, 0,3,1, s_quality_opts, 4, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_ACTION("Apply",           features::apply_graphics_settings);
    }

    // HUD
    {
        auto& p = s_pages[(int)Page::HUD];
        p.title = "HUD";
        p.count = 0;
        p.items[p.count++] = MENU_TOGGLE("Draw On Top",     hud.draw_on_top);
        p.items[p.count++] = MENU_SLIDER_F("BG Alpha",      hud.bg_alpha,     0.0f, 1.0f, 0.05f);
        p.items[p.count++] = MENU_TOGGLE("Status Bar",      hud.hud_status);
        p.items[p.count++] = MENU_TOGGLE("Block Input",     hud.block_input);
        p.items[p.count++] = MENU_TOGGLE("Hide Names",      hud.hide_names);
        p.items[p.count++] = { "Hide Who", ItemType::SELECT, &config::g_cfg.hud.hide_who, 0,2,1, s_hide_who, 3, Page::MAIN, nullptr };
        p.items[p.count++] = MENU_TOGGLE("Hide Everywhere", hud.hide_everywhere);
    }

    // MISC
    {
        auto& p = s_pages[(int)Page::MISC];
        p.title = "Misc";
        p.count = 0;
        p.items[p.count++] = MENU_SLIDER_F("Heal HP",       misc.heal_hp,     0.0f, 100.0f, 5.0f);
        p.items[p.count++] = MENU_SLIDER_F("Heal Slurp",    misc.heal_slurp,  0.0f, 100.0f, 5.0f);
        p.items[p.count++] = MENU_TOGGLE("Avoid Storm",     misc.avoid_storm);
        p.items[p.count++] = MENU_SLIDER_F("Storm HP",      misc.storm_hp,    0.0f, 100.0f, 5.0f);
        p.items[p.count++] = MENU_TOGGLE("Water Guard",     misc.water_guard);
        p.items[p.count++] = MENU_TOGGLE("No Vibe",         misc.no_vibe);
        p.items[p.count++] = MENU_TOGGLE("Stay Logged",     misc.stay_logged);
        p.items[p.count++] = MENU_TOGGLE("Autosave",        misc.autosave);
        p.items[p.count++] = MENU_TOGGLE("Ground Snap",     misc.ground_snap);
        p.items[p.count++] = MENU_SLIDER_F("Loc Radius",    misc.loc_radius,  10.0f, 500.0f, 10.0f);
        p.items[p.count++] = MENU_TOGGLE("Loc Loop",        misc.loc_loop);
        p.items[p.count++] = MENU_TOGGLE("Fast Scan",       misc.fast_scan);
    }

    // LOCATIONS / Stats
    {
        auto& p = s_pages[(int)Page::LOCATIONS];
        p.title = "Stats / Dev";
        p.count = 0;
        p.items[p.count++] = MENU_ACTION("Dump SDK",        features::dump_sdk);
        p.items[p.count++] = MENU_ACTION("Save Config",     action_save);
        p.items[p.count++] = MENU_ACTION("Load Config",     action_load);
    }
}

// ---- initialization ----
void init() {
    build_pages();
    g_visible = false;
    g_page = Page::MAIN;
    g_cursor = 0;
    s_main_cursor = 0;
    s_scroll = 0;
}

// ---- input handling ----
void handle_input(const ScePadData& pad) {
    s_prev_buttons = s_curr_buttons;
    s_curr_buttons = pad.buttons;

    uint64_t now = ::get_time_us();

    // L1+R1+D-pad Up = toggle menu
    if (is_held((uint32_t)PAD_L1) &&
        is_held((uint32_t)PAD_R1) &&
        just_pressed((uint32_t)PAD_UP)) {
        g_visible = !g_visible;
        if (g_visible) {
            g_page = Page::MAIN;
            g_cursor = s_main_cursor;
            s_scroll = 0;
        }
        return;
    }

    if (!g_visible) return;

    bool on_main = (g_page == Page::MAIN);
    int total = on_main ? NUM_SECTIONS : s_pages[(int)g_page].count;

    // navigation
    if (repeat_check((uint32_t)PAD_UP, now, 300, 100)) {
        g_cursor--;
        if (g_cursor < 0) g_cursor = total - 1;
    }
    if (repeat_check((uint32_t)PAD_DOWN, now, 300, 100)) {
        g_cursor++;
        if (g_cursor >= total) g_cursor = 0;
    }

    // clamp
    if (g_cursor < 0) g_cursor = 0;
    if (g_cursor >= total) g_cursor = total - 1;

    // circle = back / close
    if (just_pressed((uint32_t)PAD_CIRCLE)) {
        if (!on_main) {
            g_page = Page::MAIN;
            g_cursor = s_main_cursor;
            s_scroll = 0;
        } else {
            g_visible = false;
        }
        return;
    }

    // cross
    if (just_pressed((uint32_t)PAD_CROSS)) {
        if (on_main) {
            s_main_cursor = g_cursor;
            g_page = s_sections[g_cursor].target;
            g_cursor = 0;
            s_scroll = 0;
        } else {
            auto& item = s_pages[(int)g_page].items[g_cursor];
            switch (item.type) {
            case ItemType::TOGGLE:
                if (item.value) *(bool*)item.value = !*(bool*)item.value;
                break;
            case ItemType::ACTION:
                if (item.action) item.action();
                break;
            default:
                break;
            }
        }
        return;
    }

    // left/right for sliders/selects (sub-pages only)
    if (!on_main) {
        bool left  = repeat_check((uint32_t)PAD_LEFT, now, 400, 80);
        bool right = repeat_check((uint32_t)PAD_RIGHT, now, 400, 80);

        if (left || right) {
            float dir = right ? 1.0f : -1.0f;
            auto& item = s_pages[(int)g_page].items[g_cursor];

            switch (item.type) {
            case ItemType::SLIDER_F:
                if (item.value) {
                    float& fv = *(float*)item.value;
                    fv += item.step * dir;
                    if (fv < item.min_val) fv = item.min_val;
                    if (fv > item.max_val) fv = item.max_val;
                }
                break;

            case ItemType::SLIDER_I:
                if (item.value) {
                    int& iv = *(int*)item.value;
                    iv += (int)(item.step * dir);
                    if (iv < (int)item.min_val) iv = (int)item.min_val;
                    if (iv > (int)item.max_val) iv = (int)item.max_val;
                }
                break;

            case ItemType::SELECT:
                if (item.value) {
                    int& sv = *(int*)item.value;
                    sv += (int)dir;
                    if (sv < 0) sv = item.option_count - 1;
                    if (sv >= item.option_count) sv = 0;
                }
                break;

            case ItemType::TOGGLE:
                if (item.value) *(bool*)item.value = !*(bool*)item.value;
                break;

            default:
                break;
            }
        }
    }
}

// ---- rendering ----

void draw_text(void* canvas, float x, float y, const char* text,
               FLinearColor color, float scale) {
    if (!canvas || !text) return;

    struct {
        void*        render_font;
        FString      text;
        FVector2D    pos;
        FVector2D    scale_v;
        FLinearColor color;
        float        kerning;
        FLinearColor shadow_color;
        FVector2D    shadow_offset;
        bool         center_x;
        bool         center_y;
        bool         outlined;
        FLinearColor outline_color;
    } params;

    memset(&params, 0, sizeof(params));
    int len = strlen(text);
    static wchar_t wbuf[256];
    for (int i = 0; i < len && i < 255; i++) wbuf[i] = (wchar_t)text[i];
    wbuf[len < 255 ? len : 255] = 0;

    params.text.Data = wbuf;
    params.text.Count = len + 1;
    params.text.Max = 256;
    params.pos = { x, y };
    params.scale_v = { scale, scale };
    params.color = color;
    params.shadow_color = { 0, 0, 0, 0.6f };
    params.shadow_offset = { 1.0f, 1.0f };
    params.render_font = nullptr;

    static void* fn = nullptr;
    if (!fn) fn = ue4::find_function(ue4::find_class("Canvas"), "K2_DrawText");
    if (fn) ue4::process_event(canvas, fn, &params);
}

void draw_rect(void* canvas, float x, float y, float w, float h,
               FLinearColor color) {
    if (!canvas) return;

    struct {
        FVector2D    pos;
        FVector2D    size;
        FLinearColor color;
    } params;

    params.pos = { x, y };
    params.size = { w, h };
    params.color = color;

    static void* fn = nullptr;
    if (!fn) fn = ue4::find_function(ue4::find_class("Canvas"), "K2_DrawBox");
    if (fn) ue4::process_event(canvas, fn, &params);
}

void draw_line(void* canvas, float x1, float y1, float x2, float y2,
               FLinearColor color, float thickness) {
    if (!canvas) return;

    struct {
        FVector2D    a;
        FVector2D    b;
        float        thickness;
        FLinearColor color;
    } params;

    params.a = { x1, y1 };
    params.b = { x2, y2 };
    params.thickness = thickness;
    params.color = color;

    static void* fn = nullptr;
    if (!fn) fn = ue4::find_function(ue4::find_class("Canvas"), "K2_DrawLine");
    if (fn) ue4::process_event(canvas, fn, &params);
}

static void draw_badge(void* canvas, float x, float y, float w, float h,
                       FLinearColor bg, const char* text, FLinearColor text_col, float scale) {
    draw_rect(canvas, x, y, w, h, bg);
    FLinearColor brd = { bg.R * 1.4f, bg.G * 1.4f, bg.B * 1.4f, 0.5f };
    if (brd.R > 1.0f) brd.R = 1.0f;
    if (brd.G > 1.0f) brd.G = 1.0f;
    if (brd.B > 1.0f) brd.B = 1.0f;
    draw_line(canvas, x, y, x + w, y, brd, 1.0f);
    draw_line(canvas, x, y + h, x + w, y + h, brd, 1.0f);
    draw_line(canvas, x, y, x, y + h, brd, 1.0f);
    draw_line(canvas, x + w, y, x + w, y + h, brd, 1.0f);
    float tx = x + 4.0f;
    float ty = y + (h - 12.0f * scale) * 0.5f;
    draw_text(canvas, tx, ty, text, text_col, scale);
}

// ---- scroll helper ----
static void update_scroll(int cursor, int total, int max_vis) {
    if (cursor < s_scroll) s_scroll = cursor;
    if (cursor >= s_scroll + max_vis) s_scroll = cursor - max_vis + 1;
    if (s_scroll < 0) s_scroll = 0;
    int max_scroll = total - max_vis;
    if (max_scroll < 0) max_scroll = 0;
    if (s_scroll > max_scroll) s_scroll = max_scroll;
}

void draw(void* canvas) {
    if (!g_visible || !canvas) return;

    col_bg.A = config::g_cfg.hud.bg_alpha > 0.01f ? config::g_cfg.hud.bg_alpha : 0.92f;

    bool on_main = (g_page == Page::MAIN);
    int total = on_main ? NUM_SECTIONS : s_pages[(int)g_page].count;

    update_scroll(g_cursor, total, MAX_VIS);

    int visible = total < MAX_VIS ? total : MAX_VIS;
    float menu_h = TITLE_H + visible * ROW_H + FOOTER_H;

    // ---- background ----
    draw_rect(canvas, MENU_X, MENU_Y, MENU_W, menu_h, col_bg);

    // ---- border ----
    draw_line(canvas, MENU_X, MENU_Y, MENU_X + MENU_W, MENU_Y, col_border, BORDER_W);
    draw_line(canvas, MENU_X, MENU_Y + menu_h, MENU_X + MENU_W, MENU_Y + menu_h, col_border, BORDER_W);
    draw_line(canvas, MENU_X, MENU_Y, MENU_X, MENU_Y + menu_h, col_border, BORDER_W);
    draw_line(canvas, MENU_X + MENU_W, MENU_Y, MENU_X + MENU_W, MENU_Y + menu_h, col_border, BORDER_W);

    // ---- title bar ----
    if (on_main) {
        draw_text(canvas, MENU_X + PAD_X, MENU_Y + 10.0f, "RMiHARG", col_title, TITLE_S);
        char cnt[32];
        snprintf(cnt, sizeof(cnt), "%d sections", NUM_SECTIONS);
        draw_text(canvas, MENU_X + MENU_W - 120.0f, MENU_Y + 14.0f, cnt, col_subtitle, 0.55f);
    } else {
        draw_text(canvas, MENU_X + PAD_X, MENU_Y + 10.0f,
                  s_pages[(int)g_page].title, col_title, TITLE_S);
        draw_text(canvas, MENU_X + MENU_W - 90.0f, MENU_Y + 14.0f,
                  "O back", col_back_text, 0.60f);
    }

    // ---- separator under title ----
    draw_line(canvas, MENU_X + PAD_X, MENU_Y + TITLE_H - 2,
              MENU_X + MENU_W - PAD_X, MENU_Y + TITLE_H - 2, col_sep, 1.0f);

    // ---- rows ----
    for (int vi = 0; vi < visible; vi++) {
        int idx = s_scroll + vi;
        if (idx >= total) break;

        float ry = MENU_Y + TITLE_H + vi * ROW_H;
        bool selected = (idx == g_cursor);

        if (selected) {
            draw_rect(canvas, MENU_X + 2, ry + 1, MENU_W - 4, ROW_H - 2, col_sel);
        }

        if (on_main) {
            // ---- main list: section folders ----
            draw_text(canvas, MENU_X + PAD_X, ry + 7.0f, ">", col_arrow, 0.70f);
            draw_text(canvas, MENU_X + PAD_X + 18.0f, ry + 7.0f,
                      s_sections[idx].label, col_sec_text, SEC_TEXT_S);

            int ic = s_pages[(int)s_sections[idx].target].count;
            char badge[16];
            snprintf(badge, sizeof(badge), "%d", ic);
            draw_badge(canvas, MENU_X + MENU_W - 60.0f, ry + 6.0f,
                       36.0f, BADGE_H, col_badge, badge, col_text, 0.55f);

        } else {
            // ---- sub-page: item rows ----
            auto& item = s_pages[(int)g_page].items[idx];

            draw_text(canvas, MENU_X + PAD_X + 6.0f, ry + 7.0f,
                      item.label, col_text, TEXT_S);

            float val_x = MENU_X + MENU_W - 90.0f;
            char vbuf[64];

            switch (item.type) {
            case ItemType::TOGGLE:
                if (item.value) {
                    bool on = *(bool*)item.value;
                    draw_badge(canvas, val_x, ry + 5.0f, 50.0f, BADGE_H,
                               on ? col_on_bg : col_off_bg,
                               on ? "ON" : "OFF",
                               on ? col_on : col_off, 0.65f);
                }
                break;

            case ItemType::SLIDER_F:
                if (item.value) {
                    snprintf(vbuf, sizeof(vbuf), "%.1f", *(float*)item.value);
                    draw_badge(canvas, val_x - 10.0f, ry + 5.0f, 70.0f, BADGE_H,
                               col_val_bg, vbuf, col_val, 0.60f);
                }
                break;

            case ItemType::SLIDER_I:
                if (item.value) {
                    snprintf(vbuf, sizeof(vbuf), "%d", *(int*)item.value);
                    draw_badge(canvas, val_x, ry + 5.0f, 50.0f, BADGE_H,
                               col_val_bg, vbuf, col_val, 0.60f);
                }
                break;

            case ItemType::SELECT:
                if (item.value && item.options) {
                    int si = *(int*)item.value;
                    if (si >= 0 && si < item.option_count) {
                        draw_badge(canvas, val_x - 20.0f, ry + 5.0f, 80.0f, BADGE_H,
                                   col_val_bg, item.options[si], col_val, 0.55f);
                    }
                }
                break;

            case ItemType::ACTION:
                draw_badge(canvas, val_x, ry + 5.0f, 55.0f, BADGE_H,
                           col_run_bg, "> RUN", col_run, 0.60f);
                break;

            case ItemType::COLOR:
                if (item.value) {
                    uint8_t* rgb = (uint8_t*)item.value;
                    FLinearColor c = { rgb[0]/255.0f, rgb[1]/255.0f, rgb[2]/255.0f, 1.0f };
                    draw_rect(canvas, val_x + 5.0f, ry + 7.0f, 40.0f, 14.0f, c);
                }
                break;

            default:
                break;
            }
        }
    }

    // ---- scroll indicators ----
    if (s_scroll > 0) {
        draw_text(canvas, MENU_X + MENU_W - 30.0f, MENU_Y + TITLE_H + 2.0f,
                  "^", col_arrow, 0.60f);
    }
    if (s_scroll + MAX_VIS < total) {
        draw_text(canvas, MENU_X + MENU_W - 30.0f,
                  MENU_Y + TITLE_H + visible * ROW_H - 14.0f,
                  "v", col_arrow, 0.60f);
    }

    // ---- footer ----
    float footer_y = MENU_Y + menu_h - FOOTER_H + 2.0f;
    draw_line(canvas, MENU_X + PAD_X, footer_y - 2,
              MENU_X + MENU_W - PAD_X, footer_y - 2, col_sep, 1.0f);

    if (on_main) {
        draw_text(canvas, MENU_X + PAD_X + 10.0f, footer_y,
                  "U/D navigate  X open  O close", col_dim, 0.52f);
    } else {
        draw_text(canvas, MENU_X + PAD_X + 10.0f, footer_y,
                  "U/D navigate  L/R adjust  X toggle  O back", col_dim, 0.48f);
    }

    // ---- status bar ----
    if (config::g_cfg.hud.hud_status) {
        float status_y = MENU_Y + menu_h + 6.0f;
        char status[128];
        snprintf(status, sizeof(status), "HP: %.0f | %.0f, %.0f, %.0f",
                 game::g_local.health,
                 game::g_local.location.X,
                 game::g_local.location.Y,
                 game::g_local.location.Z);
        draw_text(canvas, MENU_X + PAD_X, status_y, status, col_dim, 0.60f);
    }
}

// ---- tick ----
void tick(const ScePadData& pad) {
    handle_input(pad);
}

} // namespace menu
