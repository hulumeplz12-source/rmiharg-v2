// language: C++, file: menu.h, target: PS4
// RMiHARG sub-page menu — section folders → item pages, UE4 canvas
#pragma once

#include "types.h"
#include "config.h"

namespace menu {

enum class Page : int {
    MAIN = 0,
    MOVEMENT,
    AIM,
    COMBAT,       // new
    ESP,
    ESP_EXT,      // new
    TOUR,
    VEHICLE,
    AUTO,
    EXPLOITS,     // new
    CHAOS,        // client-side chaos mods
    COSMETICS,
    WRAPS,        // new
    GRAPHICS,
    HUD,
    MISC,
    LOCATIONS,
    COUNT
};

enum class ItemType {
    TOGGLE,     // bool on/off
    SLIDER_F,   // float value
    SLIDER_I,   // int value
    SELECT,     // enum / list select
    ACTION,     // button press
    SUBMENU,    // navigate to page
    COLOR,      // RGB color picker
    LABEL,      // read-only text
};

struct MenuItem {
    const char* label;
    ItemType    type;
    void*       value;          // pointer to config field
    float       min_val, max_val, step;
    const char** options;       // for SELECT type
    int         option_count;
    Page        submenu;        // for SUBMENU type
    void        (*action)();    // for ACTION type
};

// ---- state ----
extern bool g_visible;
extern Page g_page;
extern int  g_cursor;

// ---- init / tick ----
void init();
void tick(const ScePadData& pad);

// ---- input ----
void handle_input(const ScePadData& pad);
bool just_pressed(uint32_t btn);
bool is_held(uint32_t btn);

// ---- rendering (via UE4 canvas) ----
void draw(void* canvas);
void draw_text(void* canvas, float x, float y, const char* text,
               FLinearColor color, float scale = 1.0f);
void draw_rect(void* canvas, float x, float y, float w, float h,
               FLinearColor color);
void draw_line(void* canvas, float x1, float y1, float x2, float y2,
               FLinearColor color, float thickness = 1.0f);

// ---- page builders ----
void build_pages();

// ---- toggle helpers ----
#define MENU_TOGGLE(label, field) \
    { label, ItemType::TOGGLE, &config::g_cfg.field, 0,0,0, nullptr,0, Page::MAIN, nullptr }
#define MENU_SLIDER_F(label, field, lo, hi, s) \
    { label, ItemType::SLIDER_F, &config::g_cfg.field, lo, hi, s, nullptr,0, Page::MAIN, nullptr }
#define MENU_SLIDER_I(label, field, lo, hi, s) \
    { label, ItemType::SLIDER_I, &config::g_cfg.field, (float)lo, (float)hi, (float)s, nullptr,0, Page::MAIN, nullptr }
#define MENU_SUBMENU(label, page) \
    { label, ItemType::SUBMENU, nullptr, 0,0,0, nullptr,0, page, nullptr }
#define MENU_ACTION(label, fn) \
    { label, ItemType::ACTION, nullptr, 0,0,0, nullptr,0, Page::MAIN, fn }

} // namespace menu
