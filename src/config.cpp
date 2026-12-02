// language: C++, file: config.cpp, target: PS4
// Config save/load — INI-style key=value to /data/GoldHEN/rmiharg/
#include "../include/config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>

namespace config {

Config g_cfg;

static void ensure_dir() {
    mkdir("/data/GoldHEN", 0777);
    mkdir(CONFIG_DIR, 0777);
    mkdir(SDK_DIR, 0777);
}

void log(const char* fmt, ...) {
    ensure_dir();
    FILE* f = fopen(LOG_FILE, "a");
    if (!f) return;

    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fprintf(f, "\n");
    fclose(f);
}

// ---- save/load helpers ----
static void write_int(FILE* f, const char* key, int val) {
    fprintf(f, "%s=%d\n", key, val);
}

static void write_float(FILE* f, const char* key, float val) {
    fprintf(f, "%s=%d\n", key, (int)(val * 100));
}

static void write_bool(FILE* f, const char* key, bool val) {
    fprintf(f, "%s=%d\n", key, val ? 1 : 0);
}

static bool parse_line(const char* line, char* key, int* val) {
    const char* eq = strchr(line, '=');
    if (!eq) return false;

    int klen = (int)(eq - line);
    if (klen <= 0 || klen > 63) return false;

    memcpy(key, line, klen);
    key[klen] = 0;

    *val = atoi(eq + 1);
    return true;
}

#define SAVE_BOOL(f, name, field)   write_bool(f, name, g_cfg.field)
#define SAVE_INT(f, name, field)    write_int(f, name, g_cfg.field)
#define SAVE_FLOAT(f, name, field)  write_float(f, name, g_cfg.field)

#define LOAD_BOOL(key, name, field)  if(strcmp(k,name)==0) g_cfg.field = (v!=0)
#define LOAD_INT(key, name, field)   if(strcmp(k,name)==0) g_cfg.field = v
#define LOAD_FLOAT(key, name, field) if(strcmp(k,name)==0) g_cfg.field = v/100.0f

bool save() {
    ensure_dir();
    FILE* f = fopen(CONFIG_FILE, "w");
    if (!f) return false;

    // movement
    SAVE_FLOAT(f, "fly_speed", move.fly_speed);
    SAVE_FLOAT(f, "tp_speed", move.tp_speed);
    SAVE_INT(f, "tp_mode", move.tp_mode);
    SAVE_FLOAT(f, "hop_size", move.hop_size);
    SAVE_INT(f, "hop_ms", move.hop_ms);
    SAVE_BOOL(f, "no_underground", move.no_underground);

    // aim
    SAVE_BOOL(f, "aim_on", aim.on);
    SAVE_FLOAT(f, "aim_fov", aim.fov);
    SAVE_FLOAT(f, "aim_smooth", aim.smooth);
    SAVE_BOOL(f, "aim_head", aim.head);
    SAVE_BOOL(f, "aim_visible", aim.visible);
    SAVE_INT(f, "aim_circle_mode", aim.circle_mode);
    SAVE_FLOAT(f, "aim_range", aim.range);

    // ESP
    SAVE_BOOL(f, "esp_on", esp.on);
    SAVE_BOOL(f, "esp_labels", esp.labels);
    SAVE_BOOL(f, "esp_cars", esp.cars);
    SAVE_BOOL(f, "esp_cannons", esp.cannons);
    SAVE_FLOAT(f, "esp_thick", esp.thick);
    SAVE_FLOAT(f, "esp_maxdist", esp.maxdist);
    SAVE_BOOL(f, "pesp_on", esp.pesp_on);
    SAVE_BOOL(f, "pesp_labels", esp.pesp_labels);
    SAVE_FLOAT(f, "pesp_maxdist", esp.pesp_maxdist);
    SAVE_INT(f, "pesp_bot_r", esp.bot_r);
    SAVE_INT(f, "pesp_bot_g", esp.bot_g);
    SAVE_INT(f, "pesp_bot_b", esp.bot_b);
    SAVE_INT(f, "pesp_tm_r", esp.tm_r);
    SAVE_INT(f, "pesp_tm_g", esp.tm_g);
    SAVE_INT(f, "pesp_tm_b", esp.tm_b);
    SAVE_INT(f, "pesp_ply_r", esp.ply_r);
    SAVE_INT(f, "pesp_ply_g", esp.ply_g);
    SAVE_INT(f, "pesp_ply_b", esp.ply_b);
    SAVE_BOOL(f, "chest_esp", esp.chest_esp);
    SAVE_FLOAT(f, "chest_esp_range", esp.chest_esp_range);
    SAVE_BOOL(f, "chest_esp_labels", esp.chest_esp_labels);
    SAVE_BOOL(f, "chest_esp_hide_opened", esp.chest_esp_hide_opened);

    // tour
    SAVE_BOOL(f, "au_tour", tour.au_tour);
    SAVE_FLOAT(f, "tour_reach", tour.reach);
    SAVE_FLOAT(f, "tour_avoid_m", tour.avoid_m);
    SAVE_FLOAT(f, "tour_hover_m", tour.hover_m);
    SAVE_BOOL(f, "tour_ring", tour.ring);
    SAVE_BOOL(f, "tour_lowgfx", tour.lowgfx);
    SAVE_BOOL(f, "tour_nowater", tour.nowater);
    SAVE_BOOL(f, "tour_sweep", tour.sweep);
    SAVE_INT(f, "tour_look_ms", tour.look_ms);
    SAVE_BOOL(f, "cont_search", tour.cont_search);
    SAVE_BOOL(f, "skip_stacked", tour.skip_stacked);
    SAVE_BOOL(f, "skip_opened", tour.skip_opened);
    SAVE_INT(f, "chest_counter", tour.chest_counter);
    SAVE_INT(f, "ram_wait_ms", tour.ram_wait_ms);
    SAVE_INT(f, "ram_chests", tour.ram_chests);

    // vehicle
    SAVE_BOOL(f, "hold_seat", veh.hold_seat);
    SAVE_INT(f, "hold_seat_idx", veh.hold_seat_idx);
    SAVE_BOOL(f, "cannon_push", veh.cannon_push);
    SAVE_BOOL(f, "cannon_ghost", veh.cannon_ghost);
    SAVE_BOOL(f, "cannon_smart", veh.cannon_smart);
    SAVE_BOOL(f, "swap_on", veh.swap_on);
    SAVE_FLOAT(f, "swap_hp", veh.swap_hp);
    SAVE_BOOL(f, "swap_free", veh.swap_free);
    SAVE_FLOAT(f, "swap_avoid_m", veh.swap_avoid_m);
    SAVE_INT(f, "swap_types", veh.swap_types);
    SAVE_BOOL(f, "upright_lock", veh.upright_lock);
    SAVE_BOOL(f, "veh_nofall", veh.veh_nofall);

    // auto
    SAVE_BOOL(f, "auto_open", aut.auto_open);
    SAVE_BOOL(f, "au_queue", aut.au_queue);
    SAVE_INT(f, "au_q_every", aut.au_q_every);
    SAVE_BOOL(f, "au_drop", aut.au_drop);
    SAVE_BOOL(f, "au_leave", aut.au_leave);
    SAVE_INT(f, "au_max_min", aut.au_max_min);
    SAVE_BOOL(f, "au_enabled", aut.au_enabled);
    SAVE_INT(f, "au_types", aut.au_types);

    // cosmetics
    SAVE_BOOL(f, "cos_on", cos.on);
    SAVE_INT(f, "cos_method", cos.method);
    SAVE_INT(f, "cos_server", cos.server);

    // graphics
    SAVE_BOOL(f, "gfx_on", gfx.on);
    SAVE_INT(f, "gfx_aa", gfx.aa);
    SAVE_INT(f, "gfx_shadow", gfx.shadow);
    SAVE_INT(f, "gfx_tex", gfx.tex);
    SAVE_INT(f, "gfx_res", gfx.res);
    SAVE_INT(f, "gfx_fps", gfx.fps);
    SAVE_INT(f, "gfx_post", gfx.post);
    SAVE_INT(f, "gfx_blur", gfx.blur);
    SAVE_INT(f, "gfx_grass", gfx.grass);
    SAVE_INT(f, "gfx_foliage", gfx.foliage);
    SAVE_INT(f, "gfx_effects", gfx.effects);
    SAVE_INT(f, "gfx_view", gfx.view);

    // HUD
    SAVE_BOOL(f, "draw_on_top", hud.draw_on_top);
    SAVE_FLOAT(f, "bg_alpha", hud.bg_alpha);
    SAVE_INT(f, "theme", hud.theme);
    SAVE_BOOL(f, "hud_status", hud.hud_status);
    SAVE_BOOL(f, "block_input", hud.block_input);
    SAVE_BOOL(f, "hide_names", hud.hide_names);
    SAVE_INT(f, "hide_who", hud.hide_who);
    SAVE_BOOL(f, "hide_everywhere", hud.hide_everywhere);

    // misc
    SAVE_FLOAT(f, "heal_hp", misc.heal_hp);
    SAVE_FLOAT(f, "heal_slurp", misc.heal_slurp);
    SAVE_BOOL(f, "avoid_storm", misc.avoid_storm);
    SAVE_FLOAT(f, "storm_hp", misc.storm_hp);
    SAVE_BOOL(f, "water_guard", misc.water_guard);
    SAVE_BOOL(f, "no_vibe", misc.no_vibe);
    SAVE_BOOL(f, "stay_logged", misc.stay_logged);
    SAVE_BOOL(f, "autosave", misc.autosave);
    SAVE_BOOL(f, "ground_snap", misc.ground_snap);
    SAVE_FLOAT(f, "loc_radius", misc.loc_radius);
    SAVE_BOOL(f, "loc_loop", misc.loc_loop);
    SAVE_BOOL(f, "fast_scan", misc.fast_scan);

    // combat
    SAVE_BOOL(f, "silent_aim", combat.silent_aim);
    SAVE_BOOL(f, "no_recoil", combat.no_recoil);
    SAVE_BOOL(f, "rapid_fire", combat.rapid_fire);
    SAVE_BOOL(f, "triggerbot", combat.triggerbot);
    SAVE_BOOL(f, "aim_predict", combat.aim_predict);
    SAVE_INT(f, "predict_ms", combat.predict_ms);
    SAVE_BOOL(f, "humanize", combat.humanize);

    // exploits
    SAVE_BOOL(f, "infinite_jump", expl.infinite_jump);
    SAVE_BOOL(f, "moon_jump", expl.moon_jump);
    SAVE_BOOL(f, "pogo_stick", expl.pogo_stick);
    SAVE_BOOL(f, "speed_hack", expl.speed_hack);
    SAVE_FLOAT(f, "speed_level", expl.speed_level);
    SAVE_BOOL(f, "ghost_mode", expl.ghost_mode);
    SAVE_BOOL(f, "health_lock", expl.health_lock);
    SAVE_BOOL(f, "shield_lock", expl.shield_lock);
    SAVE_BOOL(f, "low_gravity", expl.low_gravity);
    SAVE_FLOAT(f, "gravity_scale", expl.gravity_scale);
    SAVE_BOOL(f, "drunk_gravity", expl.drunk_gravity);
    SAVE_BOOL(f, "no_fall_damage", expl.no_fall_damage);
    SAVE_BOOL(f, "loot_goblin", expl.loot_goblin);
    SAVE_FLOAT(f, "loot_radius", expl.loot_radius);
    SAVE_BOOL(f, "kick_guard", expl.kick_guard);
    SAVE_INT(f, "fov_override", expl.fov_override);
    SAVE_BOOL(f, "boneless", expl.boneless);
    SAVE_BOOL(f, "moonwalk", expl.moonwalk);
    SAVE_BOOL(f, "hover_feet", expl.hover_feet);
    SAVE_BOOL(f, "slide_mode", expl.slide_mode);
    SAVE_BOOL(f, "spin2win", expl.spin2win);
    SAVE_BOOL(f, "flip_gravity", expl.flip_gravity);
    SAVE_BOOL(f, "rotation_hold", expl.rotation_hold);
    SAVE_BOOL(f, "goto_cannon", expl.goto_cannon);
    SAVE_BOOL(f, "no_grass", expl.no_grass);
    SAVE_BOOL(f, "storm_surge", expl.storm_surge);

    // wraps
    SAVE_BOOL(f, "skin_changer", wraps.skin_changer);
    SAVE_INT(f, "skin_preset", wraps.skin_preset);
    SAVE_BOOL(f, "wrap_changer", wraps.wrap_changer);
    SAVE_INT(f, "wrap_preset", wraps.wrap_preset);
    SAVE_BOOL(f, "vwrap_changer", wraps.vwrap_changer);
    SAVE_INT(f, "vwrap_preset", wraps.vwrap_preset);
    SAVE_BOOL(f, "chrome_skin", wraps.chrome_skin);
    SAVE_INT(f, "chrome_preset", wraps.chrome_preset);

    // ESP extended
    SAVE_BOOL(f, "skeleton_esp", espx.skeleton_esp);
    SAVE_BOOL(f, "snaplines", espx.snaplines);
    SAVE_BOOL(f, "health_bars", espx.health_bars);
    SAVE_BOOL(f, "fov_circle", espx.fov_circle);
    SAVE_INT(f, "fov_circle_deg", espx.fov_circle_deg);

    fclose(f);
    log("config: saved");
    return true;
}

bool load() {
    set_defaults();

    FILE* f = fopen(CONFIG_FILE, "r");
    if (!f) {
        log("config: no config file, using defaults");
        return false;
    }

    char line[128];
    while (fgets(line, sizeof(line), f)) {
        // strip newline
        char* nl = strchr(line, '\n');
        if (nl) *nl = 0;

        char k[64];
        int v;
        if (!parse_line(line, k, &v)) continue;

        // movement
        LOAD_FLOAT(k, "fly_speed", move.fly_speed);
        LOAD_FLOAT(k, "tp_speed", move.tp_speed);
        LOAD_INT(k, "tp_mode", move.tp_mode);
        LOAD_FLOAT(k, "hop_size", move.hop_size);
        LOAD_INT(k, "hop_ms", move.hop_ms);
        LOAD_BOOL(k, "no_underground", move.no_underground);

        // aim
        LOAD_BOOL(k, "aim_on", aim.on);
        LOAD_FLOAT(k, "aim_fov", aim.fov);
        LOAD_FLOAT(k, "aim_smooth", aim.smooth);
        LOAD_BOOL(k, "aim_head", aim.head);
        LOAD_BOOL(k, "aim_visible", aim.visible);
        LOAD_INT(k, "aim_circle_mode", aim.circle_mode);
        LOAD_FLOAT(k, "aim_range", aim.range);

        // ESP
        LOAD_BOOL(k, "esp_on", esp.on);
        LOAD_BOOL(k, "esp_labels", esp.labels);
        LOAD_BOOL(k, "esp_cars", esp.cars);
        LOAD_BOOL(k, "esp_cannons", esp.cannons);
        LOAD_FLOAT(k, "esp_thick", esp.thick);
        LOAD_FLOAT(k, "esp_maxdist", esp.maxdist);
        LOAD_BOOL(k, "pesp_on", esp.pesp_on);
        LOAD_BOOL(k, "pesp_labels", esp.pesp_labels);
        LOAD_FLOAT(k, "pesp_maxdist", esp.pesp_maxdist);
        LOAD_INT(k, "pesp_bot_r", esp.bot_r);
        LOAD_INT(k, "pesp_bot_g", esp.bot_g);
        LOAD_INT(k, "pesp_bot_b", esp.bot_b);
        LOAD_INT(k, "pesp_tm_r", esp.tm_r);
        LOAD_INT(k, "pesp_tm_g", esp.tm_g);
        LOAD_INT(k, "pesp_tm_b", esp.tm_b);
        LOAD_INT(k, "pesp_ply_r", esp.ply_r);
        LOAD_INT(k, "pesp_ply_g", esp.ply_g);
        LOAD_INT(k, "pesp_ply_b", esp.ply_b);
        LOAD_BOOL(k, "chest_esp", esp.chest_esp);
        LOAD_FLOAT(k, "chest_esp_range", esp.chest_esp_range);
        LOAD_BOOL(k, "chest_esp_labels", esp.chest_esp_labels);
        LOAD_BOOL(k, "chest_esp_hide_opened", esp.chest_esp_hide_opened);

        // tour
        LOAD_BOOL(k, "au_tour", tour.au_tour);
        LOAD_FLOAT(k, "tour_reach", tour.reach);
        LOAD_FLOAT(k, "tour_avoid_m", tour.avoid_m);
        LOAD_FLOAT(k, "tour_hover_m", tour.hover_m);
        LOAD_BOOL(k, "tour_ring", tour.ring);
        LOAD_BOOL(k, "tour_lowgfx", tour.lowgfx);
        LOAD_BOOL(k, "tour_nowater", tour.nowater);
        LOAD_BOOL(k, "tour_sweep", tour.sweep);
        LOAD_INT(k, "tour_look_ms", tour.look_ms);
        LOAD_BOOL(k, "cont_search", tour.cont_search);
        LOAD_BOOL(k, "skip_stacked", tour.skip_stacked);
        LOAD_BOOL(k, "skip_opened", tour.skip_opened);
        LOAD_INT(k, "chest_counter", tour.chest_counter);
        LOAD_INT(k, "ram_wait_ms", tour.ram_wait_ms);
        LOAD_INT(k, "ram_chests", tour.ram_chests);

        // vehicle
        LOAD_BOOL(k, "hold_seat", veh.hold_seat);
        LOAD_INT(k, "hold_seat_idx", veh.hold_seat_idx);
        LOAD_BOOL(k, "cannon_push", veh.cannon_push);
        LOAD_BOOL(k, "cannon_ghost", veh.cannon_ghost);
        LOAD_BOOL(k, "cannon_smart", veh.cannon_smart);
        LOAD_BOOL(k, "swap_on", veh.swap_on);
        LOAD_FLOAT(k, "swap_hp", veh.swap_hp);
        LOAD_BOOL(k, "swap_free", veh.swap_free);
        LOAD_FLOAT(k, "swap_avoid_m", veh.swap_avoid_m);
        LOAD_INT(k, "swap_types", veh.swap_types);
        LOAD_BOOL(k, "upright_lock", veh.upright_lock);
        LOAD_BOOL(k, "veh_nofall", veh.veh_nofall);

        // auto
        LOAD_BOOL(k, "auto_open", aut.auto_open);
        LOAD_BOOL(k, "au_queue", aut.au_queue);
        LOAD_INT(k, "au_q_every", aut.au_q_every);
        LOAD_BOOL(k, "au_drop", aut.au_drop);
        LOAD_BOOL(k, "au_leave", aut.au_leave);
        LOAD_INT(k, "au_max_min", aut.au_max_min);
        LOAD_BOOL(k, "au_enabled", aut.au_enabled);
        LOAD_INT(k, "au_types", aut.au_types);

        // cosmetics
        LOAD_BOOL(k, "cos_on", cos.on);
        LOAD_INT(k, "cos_method", cos.method);
        LOAD_INT(k, "cos_server", cos.server);

        // graphics
        LOAD_BOOL(k, "gfx_on", gfx.on);
        LOAD_INT(k, "gfx_aa", gfx.aa);
        LOAD_INT(k, "gfx_shadow", gfx.shadow);
        LOAD_INT(k, "gfx_tex", gfx.tex);
        LOAD_INT(k, "gfx_res", gfx.res);
        LOAD_INT(k, "gfx_fps", gfx.fps);
        LOAD_INT(k, "gfx_post", gfx.post);
        LOAD_INT(k, "gfx_blur", gfx.blur);
        LOAD_INT(k, "gfx_grass", gfx.grass);
        LOAD_INT(k, "gfx_foliage", gfx.foliage);
        LOAD_INT(k, "gfx_effects", gfx.effects);
        LOAD_INT(k, "gfx_view", gfx.view);

        // HUD
        LOAD_BOOL(k, "draw_on_top", hud.draw_on_top);
        LOAD_FLOAT(k, "bg_alpha", hud.bg_alpha);
        LOAD_INT(k, "theme", hud.theme);
        LOAD_BOOL(k, "hud_status", hud.hud_status);
        LOAD_BOOL(k, "block_input", hud.block_input);
        LOAD_BOOL(k, "hide_names", hud.hide_names);
        LOAD_INT(k, "hide_who", hud.hide_who);
        LOAD_BOOL(k, "hide_everywhere", hud.hide_everywhere);

        // misc
        LOAD_FLOAT(k, "heal_hp", misc.heal_hp);
        LOAD_FLOAT(k, "heal_slurp", misc.heal_slurp);
        LOAD_BOOL(k, "avoid_storm", misc.avoid_storm);
        LOAD_FLOAT(k, "storm_hp", misc.storm_hp);
        LOAD_BOOL(k, "water_guard", misc.water_guard);
        LOAD_BOOL(k, "no_vibe", misc.no_vibe);
        LOAD_BOOL(k, "stay_logged", misc.stay_logged);
        LOAD_BOOL(k, "autosave", misc.autosave);
        LOAD_BOOL(k, "ground_snap", misc.ground_snap);
        LOAD_FLOAT(k, "loc_radius", misc.loc_radius);
        LOAD_BOOL(k, "loc_loop", misc.loc_loop);
        LOAD_BOOL(k, "fast_scan", misc.fast_scan);

        // combat
        LOAD_BOOL(k, "silent_aim", combat.silent_aim);
        LOAD_BOOL(k, "no_recoil", combat.no_recoil);
        LOAD_BOOL(k, "rapid_fire", combat.rapid_fire);
        LOAD_BOOL(k, "triggerbot", combat.triggerbot);
        LOAD_BOOL(k, "aim_predict", combat.aim_predict);
        LOAD_INT(k, "predict_ms", combat.predict_ms);
        LOAD_BOOL(k, "humanize", combat.humanize);

        // exploits
        LOAD_BOOL(k, "infinite_jump", expl.infinite_jump);
        LOAD_BOOL(k, "moon_jump", expl.moon_jump);
        LOAD_BOOL(k, "pogo_stick", expl.pogo_stick);
        LOAD_BOOL(k, "speed_hack", expl.speed_hack);
        LOAD_FLOAT(k, "speed_level", expl.speed_level);
        LOAD_BOOL(k, "ghost_mode", expl.ghost_mode);
        LOAD_BOOL(k, "health_lock", expl.health_lock);
        LOAD_BOOL(k, "shield_lock", expl.shield_lock);
        LOAD_BOOL(k, "low_gravity", expl.low_gravity);
        LOAD_FLOAT(k, "gravity_scale", expl.gravity_scale);
        LOAD_BOOL(k, "drunk_gravity", expl.drunk_gravity);
        LOAD_BOOL(k, "no_fall_damage", expl.no_fall_damage);
        LOAD_BOOL(k, "loot_goblin", expl.loot_goblin);
        LOAD_FLOAT(k, "loot_radius", expl.loot_radius);
        LOAD_BOOL(k, "kick_guard", expl.kick_guard);
        LOAD_INT(k, "fov_override", expl.fov_override);
        LOAD_BOOL(k, "boneless", expl.boneless);
        LOAD_BOOL(k, "moonwalk", expl.moonwalk);
        LOAD_BOOL(k, "hover_feet", expl.hover_feet);
        LOAD_BOOL(k, "slide_mode", expl.slide_mode);
        LOAD_BOOL(k, "spin2win", expl.spin2win);
        LOAD_BOOL(k, "flip_gravity", expl.flip_gravity);
        LOAD_BOOL(k, "rotation_hold", expl.rotation_hold);
        LOAD_BOOL(k, "goto_cannon", expl.goto_cannon);
        LOAD_BOOL(k, "no_grass", expl.no_grass);
        LOAD_BOOL(k, "storm_surge", expl.storm_surge);

        // wraps
        LOAD_BOOL(k, "skin_changer", wraps.skin_changer);
        LOAD_INT(k, "skin_preset", wraps.skin_preset);
        LOAD_BOOL(k, "wrap_changer", wraps.wrap_changer);
        LOAD_INT(k, "wrap_preset", wraps.wrap_preset);
        LOAD_BOOL(k, "vwrap_changer", wraps.vwrap_changer);
        LOAD_INT(k, "vwrap_preset", wraps.vwrap_preset);
        LOAD_BOOL(k, "chrome_skin", wraps.chrome_skin);
        LOAD_INT(k, "chrome_preset", wraps.chrome_preset);

        // ESP extended
        LOAD_BOOL(k, "skeleton_esp", espx.skeleton_esp);
        LOAD_BOOL(k, "snaplines", espx.snaplines);
        LOAD_BOOL(k, "health_bars", espx.health_bars);
        LOAD_BOOL(k, "fov_circle", espx.fov_circle);
        LOAD_INT(k, "fov_circle_deg", espx.fov_circle_deg);
    }

    fclose(f);
    log("config: loaded");
    return true;
}

void set_defaults() {
    g_cfg = Config();
}

} // namespace config
