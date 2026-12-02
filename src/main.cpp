// language: C++, file: main.cpp, target: PS4
// RMiHARG entry point — ProcessEvent hook, main tick loop, _init/_fini
#include "../include/types.h"
#include "../include/ps4.h"
#include "../include/ue4.h"
#include "../include/config.h"
#include "../include/menu.h"
#include "../include/features.h"
#include <string.h>
#include <stdio.h>

// ---- globals ----
static bool   g_running   = false;
static void*  g_hook_orig = nullptr;   // original ProcessEvent pointer
static int    g_pad_handle = -1;

// ---- time helper (exposed for other modules) ----
uint64_t get_time_us() {
    if (ps4::sceKernelGetProcessTime)
        return ps4::sceKernelGetProcessTime();
    return 0;
}

// ---- game title check ----
static bool check_game_title() {
    // read the param.sfo or check running title ID
    // CUSA07669 (US) or CUSA07022 (EU) = Fortnite
    // GoldHEN provides the title ID via sceKernelGetMainSdkVersion or file check

    FILE* f = fopen("/mnt/sandbox/pfsmnt/CUSA07669-app0/sce_sys/param.sfo", "r");
    if (f) { fclose(f); return true; }

    f = fopen("/mnt/sandbox/pfsmnt/CUSA07022-app0/sce_sys/param.sfo", "r");
    if (f) { fclose(f); return true; }

    return false;
}

// ---- ProcessEvent hook ----
// original signature: void UObject::ProcessEvent(UFunction* Function, void* Parms)
typedef void (*ProcessEventFn)(void* obj, void* func, void* params);

static void hooked_process_event(void* obj, void* func, void* params) {
    // call original first
    if (g_hook_orig) {
        ((ProcessEventFn)g_hook_orig)(obj, func, params);
    }

    if (!g_running) return;

    // identify the function being called
    // we hook into PostRender to get the Canvas for drawing
    // PostRender's UFunction name: "ReceiveDrawHUD" or "PostRender"

    FName fn = ue4::get_name(func);
    const char* fname = ue4::fname_to_string(fn);

    // PostRender / ReceiveDrawHUD — the canvas is the first parameter
    if (fname && (strcmp(fname, "PostRender") == 0 || strcmp(fname, "ReceiveDrawHUD") == 0)) {
        void* canvas = nullptr;

        // for AHUD::ReceiveDrawHUD, params = { int32 SizeX, int32 SizeY }
        // canvas is on the HUD object itself
        // for PostRender, the canvas is passed or is a member
        // try reading Canvas member from the HUD object
        void* hud_class = ue4::get_class(obj);
        ue4::PropertyInfo canvas_prop = {};
        if (hud_class && ue4::find_property(hud_class, "Canvas", canvas_prop) && canvas_prop.offset && obj) {
            canvas = *(void**)((uint8_t*)obj + canvas_prop.offset);
        }

        if (canvas) {
            // read pad input
            ScePadData pad_data = {};
            if (g_pad_handle >= 0 && ps4::scePadReadState) {
                ps4::scePadReadState(g_pad_handle, &pad_data);
            }

            // refresh game cache
            game::refresh_cache();

            // menu input + render
            menu::tick(pad_data);
            menu::draw(canvas);

            // feature ticks
            features::tick_aim();
            features::tick_combat();
            features::tick_tour();
            features::tick_vehicle();
            features::tick_upright_lock();
            features::tick_auto();
            features::tick_cosmetics();
            features::tick_exploits();
            features::tick_fun_mods();
            features::tick_misc();

            // ESP always draws (even with menu closed)
            features::draw_esp(canvas);
            features::draw_skeleton_esp(canvas);
            features::draw_snaplines(canvas);
            features::draw_health_bars(canvas);
            features::draw_fov_circle(canvas);
        }
    }
}

// ---- hook installation ----
static bool install_hook() {
    if (!ue4::g_process_event) {
        config::log("hook: ProcessEvent not resolved");
        return false;
    }

    // vtable hook method:
    // find a UObject instance, read its vtable, replace ProcessEvent slot
    // ProcessEvent is typically vtable index 76 on UE4 4.26 PS4
    // but can vary — the pattern scanner found the function address,
    // so we patch the vtable of the main GameInstance or World

    // alternative: inline hook (patch first bytes of ProcessEvent)
    // using inline hook for reliability across vtable variations

    uint8_t* target = (uint8_t*)ue4::g_process_event;

    // save original bytes and install a jump
    // PS4 uses x86_64, so we write a 14-byte absolute jump:
    // FF 25 00 00 00 00 [8-byte address]

    // make the page writable
    uint64_t page = (uint64_t)target & ~0xFFFull;
    if (ps4::sceKernelMprotect) {
        ps4::sceKernelMprotect((void*)page, 0x1000, 7); // RWX
    }

    // allocate a trampoline
    void* trampoline = nullptr;
    if (ps4::sceKernelMmap) {
        trampoline = ps4::sceKernelMmap(nullptr, 0x1000,
            7, // PROT_READ|WRITE|EXEC
            0x1002, // MAP_PRIVATE|MAP_ANON
            -1, 0);
    }

    if (!trampoline) {
        config::log("hook: failed to allocate trampoline");
        return false;
    }

    // copy original prologue to trampoline (enough bytes for the jump patch)
    // we need at least 14 bytes for the absolute jump
    // copy 16 bytes to be safe, then add a jump back to original+16
    uint8_t* tram = (uint8_t*)trampoline;
    memcpy(tram, target, 16);

    // jump back to original + 16
    tram[16] = 0xFF;
    tram[17] = 0x25;
    tram[18] = 0x00;
    tram[19] = 0x00;
    tram[20] = 0x00;
    tram[21] = 0x00;
    uint64_t ret_addr = (uint64_t)target + 16;
    memcpy(&tram[22], &ret_addr, 8);

    g_hook_orig = trampoline;

    // patch original ProcessEvent with jump to our hook
    target[0] = 0xFF;
    target[1] = 0x25;
    target[2] = 0x00;
    target[3] = 0x00;
    target[4] = 0x00;
    target[5] = 0x00;
    uint64_t hook_addr = (uint64_t)hooked_process_event;
    memcpy(&target[6], &hook_addr, 8);

    // NOP remaining bytes
    for (int i = 14; i < 16; i++) target[i] = 0x90;

    config::log("hook: ProcessEvent hooked at %p → %p (trampoline %p)",
                target, (void*)hook_addr, trampoline);

    return true;
}

// ---- initialization thread ----
static void* init_thread(void* arg) {
    (void)arg;

    config::log("===========================");
    config::log("RMiHARG v1.0 starting...");
    config::log("===========================");

    // check game
    if (!check_game_title()) {
        config::log("init: not Fortnite — aborting");
        return nullptr;
    }
    config::log("init: game verified (Fortnite)");

    // resolve PS4 imports
    ps4::resolve_imports();
    config::log("init: PS4 imports resolved");

    // get pad handle
    if (ps4::scePadGetHandle) {
        g_pad_handle = ps4::scePadGetHandle(0, 0, 0);
        config::log("init: pad handle = %d", g_pad_handle);
    }

    // find eboot base
    uint64_t eboot_base = 0;
    uint64_t eboot_size = 0;
    size_t text_size = 0;
    void* text_ptr = ps4::get_module_text("eboot.bin", &text_size);
    eboot_base = (uint64_t)text_ptr;
    eboot_size = (uint64_t)text_size;
    if (eboot_base) {
        ue4::g_eboot_base = eboot_base;
        config::log("init: eboot base = 0x%lX size = 0x%lX", eboot_base, eboot_size);
    } else {
        config::log("init: FAILED to find eboot base");
        return nullptr;
    }

    // init UE4 engine globals
    if (!ue4::init_engine()) {
        config::log("init: FAILED to init engine globals");
        return nullptr;
    }
    config::log("init: engine globals resolved");
    config::log("  ProcessEvent  base+0x%lX", (uint64_t)ue4::g_process_event - eboot_base);
    config::log("  FNamePool     base+0x%lX", (uint64_t)ue4::g_fname_pool - eboot_base);
    config::log("  GObjects      base+0x%lX", (uint64_t)ue4::g_objects - eboot_base);

    // resolve game-specific offsets via reflection
    if (!game::resolve_offsets()) {
        config::log("init: WARNING — some offsets may not have resolved");
    }

    // load config
    config::load();

    // init menu
    menu::init();

    // install hook
    if (!install_hook()) {
        config::log("init: FAILED to install hook");
        return nullptr;
    }

    g_running = true;
    config::log("init: fully operational");
    config::log("  L1+R1+D-Up to toggle menu");

    return nullptr;
}

// ---- SPRX entry / exit ----
extern "C" {

int module_start(int64_t argc, const void* argv) {
    (void)argc;
    (void)argv;

    // GoldHEN provides sceKernelDlsym at load time
    // bootstrap: resolve sceKernelDlsym first, then everything else
    // the linker resolves it for us since we link against libkernel

    // launch init on a separate thread to avoid blocking module load
    if (ps4::scePthreadCreate) {
        void* thread = nullptr;
        ps4::scePthreadCreate(&thread, nullptr, init_thread, nullptr, "sprx_init");
    } else {
        // fallback: init inline (may cause load timeout)
        init_thread(nullptr);
    }

    return 0;
}

int module_stop(int64_t argc, const void* argv) {
    (void)argc;
    (void)argv;

    g_running = false;

    // autosave on unload
    if (config::g_cfg.misc.autosave) {
        config::save();
    }

    // restore ProcessEvent hook — write trampoline's saved bytes back
    if (g_hook_orig && ue4::g_process_event) {
        uint8_t* target = (uint8_t*)ue4::g_process_event;
        uint64_t page = (uint64_t)target & ~0xFFFull;
        if (ps4::sceKernelMprotect) {
            ps4::sceKernelMprotect((void*)page, 0x1000, 7);
        }
        memcpy(target, g_hook_orig, 16);
    }

    config::log("RMiHARG unloaded");
    return 0;
}

} // extern "C"
