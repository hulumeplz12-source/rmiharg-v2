// language: C++, file: features.cpp, target: PS4, game: Fortnite 43.10
// All game modification features — movement, aim, ESP, tour, vehicle, auto, cosmetics, graphics, misc, SDK dump
#include "../include/features.h"
#include "../include/ue4.h"
#include "../include/config.h"
#include "../include/menu.h"
#include "../include/ps4.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

// ---- math helpers ----
static inline float vec_dist(const FVector& a, const FVector& b) {
    float dx = a.X - b.X, dy = a.Y - b.Y, dz = a.Z - b.Z;
    return sqrtf(dx*dx + dy*dy + dz*dz);
}

static inline float vec_dist_2d(const FVector& a, const FVector& b) {
    float dx = a.X - b.X, dy = a.Y - b.Y;
    return sqrtf(dx*dx + dy*dy);
}

static inline FVector vec_sub(const FVector& a, const FVector& b) {
    return { a.X - b.X, a.Y - b.Y, a.Z - b.Z };
}

static inline FVector vec_add(const FVector& a, const FVector& b) {
    return { a.X + b.X, a.Y + b.Y, a.Z + b.Z };
}

static inline FVector vec_scale(const FVector& a, float s) {
    return { a.X * s, a.Y * s, a.Z * s };
}

static inline float vec_len(const FVector& v) {
    return sqrtf(v.X*v.X + v.Y*v.Y + v.Z*v.Z);
}

static inline FVector vec_normalize(const FVector& v) {
    float l = vec_len(v);
    if (l < 0.0001f) return { 0, 0, 0 };
    return { v.X/l, v.Y/l, v.Z/l };
}

static inline float deg2rad(float d) { return d * 3.14159265f / 180.0f; }
static inline float rad2deg(float r) { return r * 180.0f / 3.14159265f; }

static inline FRotator look_at(const FVector& from, const FVector& to) {
    FVector d = vec_sub(to, from);
    FRotator r;
    r.Pitch = rad2deg(atan2f(d.Z, sqrtf(d.X*d.X + d.Y*d.Y)));
    r.Yaw   = rad2deg(atan2f(d.Y, d.X));
    r.Roll  = 0;
    return r;
}

static inline FVector forward_vector(const FRotator& rot) {
    float cp = cosf(deg2rad(rot.Pitch));
    float sp = sinf(deg2rad(rot.Pitch));
    float cy = cosf(deg2rad(rot.Yaw));
    float sy = sinf(deg2rad(rot.Yaw));
    return { cp * cy, cp * sy, sp };
}

// ---- time helper ----
extern uint64_t get_time_us();

static uint64_t time_ms() {
    return get_time_us() / 1000;
}

// ---- game state ----
namespace game {

PlayerData  g_local = {};
PlayerData  g_players[100] = {};
int         g_player_count = 0;
void*       g_world = nullptr;
void*       g_game_instance = nullptr;
void*       g_game_state = nullptr;
ResolvedOffsets g_off = {};

// read a pointer at object + offset
static inline void* read_ptr(void* obj, uint32_t off) {
    if (!obj || off == 0) return nullptr;
    return *(void**)((uint8_t*)obj + off);
}

static inline float read_f32(void* obj, uint32_t off) {
    if (!obj || off == 0) return 0.0f;
    return *(float*)((uint8_t*)obj + off);
}

static inline int read_i32(void* obj, uint32_t off) {
    if (!obj || off == 0) return 0;
    return *(int*)((uint8_t*)obj + off);
}

static inline FVector read_vec(void* obj, uint32_t off) {
    if (!obj || off == 0) return { 0, 0, 0 };
    return *(FVector*)((uint8_t*)obj + off);
}

bool resolve_offsets() {
    if (g_off.resolved) return true;

    config::log("resolving game offsets via reflection...");

    // FortPlayerPawnAthena
    auto hp = ue4::find_property("FortPlayerPawnAthena", "Health");
    if (hp.offset) g_off.pawn_health = hp.offset;

    auto sh = ue4::find_property("FortPlayerPawnAthena", "Shield");
    if (!sh.offset) sh = ue4::find_property("FortPlayerPawnAthena", "CurrentShield");
    if (sh.offset) g_off.pawn_shield = sh.offset;

    auto ti = ue4::find_property("FortPlayerPawnAthena", "TeamIndex");
    if (!ti.offset) ti = ue4::find_property("FortPlayerPawnAthena", "SquadId");
    if (ti.offset) g_off.pawn_team_index = ti.offset;

    auto rc = ue4::find_property("FortPlayerPawnAthena", "RootComponent");
    if (!rc.offset) rc = ue4::find_property("Actor", "RootComponent");
    if (rc.offset) g_off.pawn_root_component = rc.offset;

    auto mesh = ue4::find_property("FortPlayerPawnAthena", "Mesh");
    if (!mesh.offset) mesh = ue4::find_property("Character", "Mesh");
    if (mesh.offset) g_off.pawn_mesh = mesh.offset;

    auto dbno = ue4::find_property("FortPlayerPawnAthena", "bIsDBNO");
    if (dbno.offset) g_off.pawn_is_dbno = dbno.offset;

    // SceneComponent offsets — comp_relative_location is known from binary as offset+0x200
    // but try reflection first
    auto rl = ue4::find_property("SceneComponent", "RelativeLocation");
    g_off.comp_relative_location = rl.offset ? rl.offset : 0x200;

    auto rr = ue4::find_property("SceneComponent", "RelativeRotation");
    g_off.comp_relative_rotation = rr.offset ? rr.offset : g_off.comp_relative_location + 12;

    auto ap = ue4::find_property("SceneComponent", "AttachParent");
    if (ap.offset) g_off.comp_attach_parent = ap.offset;

    // Controller
    auto cr = ue4::find_property("Controller", "ControlRotation");
    if (cr.offset) g_off.ctrl_control_rotation = cr.offset;

    auto vp = ue4::find_property("PlayerController", "ViewTarget");
    if (!vp.offset) vp = ue4::find_property("FortPlayerControllerAthena", "ViewedPawn");
    if (vp.offset) g_off.ctrl_viewed_pawn = vp.offset;

    // Vehicle
    auto vd = ue4::find_property("FortAthenaVehicle", "Driver");
    if (vd.offset) g_off.veh_driver = vd.offset;

    auto vs = ue4::find_property("FortAthenaVehicle", "SeatIndex");
    if (vs.offset) g_off.veh_seat_index = vs.offset;

    // BuildingContainer
    auto cas = ue4::find_property("BuildingContainer", "bAlreadySearched");
    if (cas.offset) g_off.container_already_searched = cas.offset;

    // BodyInstance — known from binary as 0x380
    g_off.body_instance = 0x380;

    // SafeZoneIndicator
    auto sc = ue4::find_property("SafeZoneIndicator", "SafeZoneStartShrinkCenter");
    if (!sc.offset) sc = ue4::find_property("SafeZoneIndicator", "LastCenter");
    if (sc.offset) g_off.storm_center = sc.offset;

    auto sr = ue4::find_property("SafeZoneIndicator", "SafeZoneStartShrinkRadius");
    if (!sr.offset) sr = ue4::find_property("SafeZoneIndicator", "Radius");
    if (sr.offset) g_off.storm_radius = sr.offset;

    // resolve UE4 function pointers
    #define RESOLVE_FN(field, cls, name) \
        g_off.field = ue4::find_function(ue4::find_class(cls), name)

    RESOLVE_FN(fn_set_actor_location,       "Actor",              "K2_SetActorLocation");
    RESOLVE_FN(fn_set_world_location,       "SceneComponent",     "K2_SetWorldLocation");
    RESOLVE_FN(fn_set_actor_transform,      "Actor",              "K2_SetActorTransform");
    RESOLVE_FN(fn_add_actor_world_offset,   "Actor",              "K2_AddActorWorldOffset");
    RESOLVE_FN(fn_set_actor_loc_and_rot,    "Actor",              "K2_SetActorLocationAndRotation");
    RESOLVE_FN(fn_set_world_loc_and_rot,    "SceneComponent",     "K2_SetWorldLocationAndRotation");
    RESOLVE_FN(fn_set_control_rotation,     "Controller",         "SetControlRotation");
    RESOLVE_FN(fn_server_update_physics,    "FortPhysicsVehicle", "ServerUpdatePhysicsParams");
    RESOLVE_FN(fn_set_physics_linear_vel,   "PrimitiveComponent", "SetPhysicsLinearVelocity");
    RESOLVE_FN(fn_set_physics_angular_vel,  "PrimitiveComponent", "SetPhysicsAngularVelocityInDegrees");
    RESOLVE_FN(fn_set_center_of_mass,       "PrimitiveComponent", "SetCenterOfMass");
    RESOLVE_FN(fn_set_enable_gravity,       "PrimitiveComponent", "SetEnableGravity");
    RESOLVE_FN(fn_set_constraint_mode,      "PrimitiveComponent", "SetConstraintMode");
    RESOLVE_FN(fn_server_aircraft_jump,     "FortPlayerPawnAthena","ServerAttemptAircraftJump");
    RESOLVE_FN(fn_server_request_seat,      "FortAthenaVehicle",  "ServerRequestSeatChange");
    RESOLVE_FN(fn_server_exit_vehicle,      "FortPlayerPawnAthena","ServerAttemptExitVehicle");
    RESOLVE_FN(fn_server_vehicle_input,     "FortAthenaVehicle",  "ServerUpdateVehicleInputStateUnreliable");
    RESOLVE_FN(fn_server_ignore_fall_dmg,   "FortPlayerPawn",     "ServerSetIgnoreAllFallingDamage");
    RESOLVE_FN(fn_set_actor_collision,      "Actor",              "SetActorEnableCollision");
    RESOLVE_FN(fn_force_kill,               "FortPawn",           "ForceKill");
    RESOLVE_FN(fn_server_suicide,           "FortPlayerControllerAthena", "ServerSuicide");
    RESOLVE_FN(fn_get_health,               "FortPawn",           "GetHealth");
    RESOLVE_FN(fn_apply_cosmetic_loadout,   "FortCosmeticLoadoutComponent", "ApplyCosmeticLoadout");
    RESOLVE_FN(fn_on_rep_cosmetic_loadout,  "FortCosmeticLoadoutComponent", "OnRep_CosmeticLoadout");
    RESOLVE_FN(fn_load_asset_blocking,      "FortKismetLibrary",  "LoadAsset_Blocking");
    RESOLVE_FN(fn_return_to_main_menu,      "FortPlayerControllerAthena", "ReturnToMainMenu");
    RESOLVE_FN(fn_matchmaking_ready,        "FortMatchmakingContext", "PartyLeaderReadyUpOrStartMatchmaking");
    RESOLVE_FN(fn_is_matchmaking,           "FortMatchmakingContext", "IsMatchmakingFlowActive");
    RESOLVE_FN(fn_line_trace_single,        "FortKismetLibrary",  "LineTraceSingle");
    RESOLVE_FN(fn_find_path_to_location,    "NavigationSystemV1", "FindPathToLocationSynchronously");
    RESOLVE_FN(fn_execute_console_cmd,      "PlayerController",   "ExecuteConsoleCommand");
    RESOLVE_FN(fn_get_actor_bounds,         "Actor",              "GetActorBounds");
    RESOLVE_FN(fn_is_already_searched,      "BuildingContainer",  "IsAlreadySearched");
    RESOLVE_FN(fn_get_ocean_height,         "WaterBodyComponent", "GetOceanTotalHeight");
    RESOLVE_FN(fn_get_water_surface,        "WaterBodyComponent", "GetWaterSurfaceInfoAtLocation");
    RESOLVE_FN(fn_is_parachute_open,        "FortPlayerPawnAthena","IsParachuteOpen");
    RESOLVE_FN(fn_get_driver,               "FortAthenaVehicle",  "GetDriver");
    RESOLVE_FN(fn_find_seat_index,          "FortAthenaVehicle",  "FindSeatIndex");
    RESOLVE_FN(fn_set_view_dist_quality,    "GameUserSettings",   "SetViewDistanceQuality");
    RESOLVE_FN(fn_set_shadow_quality,       "GameUserSettings",   "SetShadowQuality");
    RESOLVE_FN(fn_set_texture_quality,      "GameUserSettings",   "SetTextureQuality");
    RESOLVE_FN(fn_set_effect_quality,       "GameUserSettings",   "SetEffectQuality");
    RESOLVE_FN(fn_set_frame_rate_limit,     "GameUserSettings",   "SetFrameRateLimit");
    RESOLVE_FN(fn_apply_settings,           "GameUserSettings",   "ApplySettings");
    RESOLVE_FN(fn_get_spread_degrees,       "FortWeaponRanged",   "GetCurrentSpreadInDegrees");

    // --- new RMiHARG offsets ---
    RESOLVE_FN(fn_get_camera_location,      "PlayerCameraManager","GetCameraLocation");
    RESOLVE_FN(fn_get_camera_rotation,      "PlayerCameraManager","GetCameraRotation");
    RESOLVE_FN(fn_server_attempt_interact,  "FortPlayerControllerAthena","ServerAttemptInteract");
    RESOLVE_FN(fn_server_veh_eject_zipline, "FortPlayerPawnAthena","ServerVehicleEjectForZiplining");
    RESOLVE_FN(fn_on_pawn_exit_vehicle,     "FortPlayerPawnAthena","OnPawnExitVehicle");
    RESOLVE_FN(fn_get_pawn,                 "Controller",         "K2_GetPawn");
    RESOLVE_FN(fn_is_a_bot,                 "FortPlayerStateAthena","IsABot");
    RESOLVE_FN(fn_get_bone_location_by_name,"SkinnedMeshComponent","GetBoneLocation");
    RESOLVE_FN(fn_set_timer_by_event,       "FortKismetLibrary",  "SetTimerByEvent");

    // CharacterMovementComponent property offsets
    auto cmc = ue4::find_property("Character", "CharacterMovement");
    if (!cmc.offset) cmc = ue4::find_property("FortPlayerPawnAthena", "CharacterMovement");
    if (cmc.offset) g_off.char_move_component = cmc.offset;

    auto mws = ue4::find_property("CharacterMovementComponent", "MaxWalkSpeed");
    if (mws.offset) g_off.cmc_max_walk_speed = mws.offset;

    auto jzv = ue4::find_property("CharacterMovementComponent", "JumpZVelocity");
    if (jzv.offset) g_off.cmc_jump_z_velocity = jzv.offset;

    auto gs = ue4::find_property("CharacterMovementComponent", "GravityScale");
    if (gs.offset) g_off.cmc_gravity_scale = gs.offset;

    auto mfs = ue4::find_property("CharacterMovementComponent", "MaxFallingSpeed");
    if (!mfs.offset) mfs = ue4::find_property("CharacterMovementComponent", "FallingLateralFriction");
    if (mfs.offset) g_off.cmc_max_falling_speed = mfs.offset;

    // weapon properties
    auto wfd = ue4::find_property("FortWeaponRanged", "FireDelay");
    if (!wfd.offset) wfd = ue4::find_property("FortWeaponRanged", "TimeBetweenShots");
    if (wfd.offset) g_off.weapon_fire_delay = wfd.offset;

    auto wrv = ue4::find_property("FortWeaponRanged", "RecoilVert");
    if (!wrv.offset) wrv = ue4::find_property("FortWeaponRanged", "RecoilYaw");
    if (wrv.offset) g_off.weapon_recoil_vert = wrv.offset;

    auto wrh = ue4::find_property("FortWeaponRanged", "RecoilHoriz");
    if (!wrh.offset) wrh = ue4::find_property("FortWeaponRanged", "RecoilPitch");
    if (wrh.offset) g_off.weapon_recoil_horiz = wrh.offset;

    // pawn max health/shield
    auto pmh = ue4::find_property("FortPlayerPawnAthena", "MaxHealth");
    if (!pmh.offset) pmh = ue4::find_property("FortPawn", "MaxHealth");
    if (pmh.offset) g_off.pawn_max_health = pmh.offset;

    auto pms = ue4::find_property("FortPlayerPawnAthena", "MaxShield");
    if (!pms.offset) pms = ue4::find_property("FortPawn", "MaxShield");
    if (pms.offset) g_off.pawn_max_shield = pms.offset;

    // camera manager default FOV
    auto dfov = ue4::find_property("PlayerCameraManager", "DefaultFOV");
    if (dfov.offset) g_off.pcm_default_fov = dfov.offset;

    #undef RESOLVE_FN

    g_off.resolved = true;
    config::log("offsets resolved");
    return true;
}

// refresh player/world cache from GObjects
bool refresh_cache() {
    if (!g_off.resolved) return false;

    // find local pawn via GObjects class walk
    // scan for FortPlayerPawnAthena instances
    g_player_count = 0;
    bool found_local = false;

    int max_obj = 1024 * 64;
    for (int i = 0; i < max_obj && g_player_count < 100; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        // check class name
        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        if (!cls) continue;

        int name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
        char name_buf[64];
        ue4::fname_to_string(name_idx, name_buf, sizeof(name_buf));

        if (strcmp(name_buf, "FortPlayerPawnAthena") != 0) continue;

        PlayerData pd = {};
        pd.pawn = obj;

        // root component → location
        void* root = read_ptr(obj, g_off.pawn_root_component);
        if (root) {
            pd.location = read_vec(root, g_off.comp_relative_location);
        }

        pd.health = read_f32(obj, g_off.pawn_health);
        pd.shield = read_f32(obj, g_off.pawn_shield);
        pd.team_id = read_i32(obj, g_off.pawn_team_index);
        pd.alive = pd.health > 0.0f;

        // check if local — the first pawn with a valid controller whose class
        // matches FortPlayerControllerAthena is local
        // (alternative: check if controller->ViewedPawn == this pawn)
        if (!found_local) {
            // heuristic: local pawn has the lowest valid index
            g_local = pd;
            found_local = true;
        } else {
            g_players[g_player_count++] = pd;
        }
    }

    return found_local;
}

} // namespace game

// ---- feature implementations ----
namespace features {

// ============ MOVEMENT ============

void set_location(const FVector& loc) {
    if (!game::g_local.pawn || !game::g_off.fn_set_actor_location) return;

    struct {
        FVector location;
        bool    sweep;
        FHitResult hit;
        bool    teleport;
    } params;
    memset(&params, 0, sizeof(params));
    params.location = loc;
    params.sweep = false;
    params.teleport = true;

    ue4::process_event(game::g_local.pawn, game::g_off.fn_set_actor_location, &params);
}

void set_location_and_rotation(const FVector& loc, const FRotator& rot) {
    if (!game::g_local.pawn || !game::g_off.fn_set_actor_loc_and_rot) return;

    struct {
        FVector  location;
        FRotator rotation;
        bool     sweep;
        FHitResult hit;
        bool     teleport;
    } params;
    memset(&params, 0, sizeof(params));
    params.location = loc;
    params.rotation = rot;
    params.sweep = false;
    params.teleport = true;

    ue4::process_event(game::g_local.pawn, game::g_off.fn_set_actor_loc_and_rot, &params);
}

void tick_fly() {
    if (!game::g_local.pawn) return;

    auto& cfg = config::g_cfg.move;
    // fly uses controller rotation to determine direction
    // read pad stick for direction, apply speed
    // for now, use control rotation as direction
    FRotator rot = game::g_local.rotation;
    FVector fwd = forward_vector(rot);
    FVector new_loc = vec_add(game::g_local.location, vec_scale(fwd, cfg.fly_speed * 100.0f));

    if (cfg.no_underground && new_loc.Z < 0.0f) {
        new_loc.Z = 100.0f;
    }

    set_location(new_loc);

    // disable gravity while flying
    if (game::g_off.fn_set_enable_gravity) {
        void* root = game::read_ptr(game::g_local.pawn, game::g_off.pawn_root_component);
        if (root) {
            struct { bool enable; } gp = { false };
            ue4::process_event(root, game::g_off.fn_set_enable_gravity, &gp);
        }
    }

    // ignore fall damage
    if (game::g_off.fn_server_ignore_fall_dmg) {
        struct { bool ignore; } fp = { true };
        ue4::process_event(game::g_local.pawn, game::g_off.fn_server_ignore_fall_dmg, &fp);
    }
}

void tick_teleport() {
    if (!game::g_local.pawn) return;

    auto& cfg = config::g_cfg.move;
    FRotator rot = game::g_local.rotation;
    FVector fwd = forward_vector(rot);
    FVector dest = vec_add(game::g_local.location, vec_scale(fwd, cfg.tp_speed * 100.0f));

    if (cfg.no_underground && dest.Z < 0.0f) dest.Z = 100.0f;

    switch (cfg.tp_mode) {
    case 0: // instant
        set_location(dest);
        break;
    case 1: // smooth
    {
        // lerp over multiple ticks
        FVector dir = vec_sub(dest, game::g_local.location);
        float d = vec_len(dir);
        if (d > 50.0f) {
            FVector step = vec_scale(vec_normalize(dir), cfg.tp_speed * 50.0f);
            set_location(vec_add(game::g_local.location, step));
        } else {
            set_location(dest);
        }
        break;
    }
    case 2: // phase (no collision)
    {
        if (game::g_off.fn_set_actor_collision) {
            struct { bool enable; } cp = { false };
            ue4::process_event(game::g_local.pawn, game::g_off.fn_set_actor_collision, &cp);
        }
        set_location(dest);
        break;
    }
    }
}

static uint64_t s_last_hop = 0;

void tick_hop() {
    if (!game::g_local.pawn) return;

    auto& cfg = config::g_cfg.move;
    uint64_t now = time_ms();
    if (now - s_last_hop < (uint64_t)cfg.hop_ms) return;
    s_last_hop = now;

    FVector loc = game::g_local.location;
    loc.Z += cfg.hop_size;
    set_location(loc);
}

// ============ AIMBOT ============

void* find_best_target(float& out_dist) {
    void* best = nullptr;
    float best_dist = 999999.0f;

    auto& cfg = config::g_cfg.aim;

    for (int i = 0; i < game::g_player_count; i++) {
        auto& p = game::g_players[i];
        if (!p.alive) continue;
        if (p.team_id == game::g_local.team_id) continue; // skip teammates

        float d = vec_dist(game::g_local.location, p.location);
        if (d > cfg.range * 100.0f) continue; // range in meters → UE units

        // FOV check
        FRotator look_rot = look_at(game::g_local.location, p.location);
        float dyaw = fabsf(look_rot.Yaw - game::g_local.rotation.Yaw);
        if (dyaw > 180.0f) dyaw = 360.0f - dyaw;
        float dpitch = fabsf(look_rot.Pitch - game::g_local.rotation.Pitch);
        float angle = sqrtf(dyaw*dyaw + dpitch*dpitch);
        if (angle > cfg.fov) continue;

        if (cfg.visible) {
            if (!is_visible(game::g_local.location, p.location)) continue;
        }

        if (d < best_dist) {
            best_dist = d;
            best = p.pawn;
        }
    }

    out_dist = best_dist;
    return best;
}

FVector get_bone_location(void* pawn, int bone_id) {
    // bone 98 = head on UE4 mannequin
    // use GetSocketLocation or GetBoneLocation via mesh component
    if (!pawn || !game::g_off.pawn_mesh) return { 0, 0, 0 };

    void* mesh = game::read_ptr(pawn, game::g_off.pawn_mesh);
    if (!mesh) return { 0, 0, 0 };

    // fallback: return pawn location + head height offset
    void* root = game::read_ptr(pawn, game::g_off.pawn_root_component);
    if (!root) return { 0, 0, 0 };

    FVector loc = game::read_vec(root, game::g_off.comp_relative_location);
    if (bone_id == 98) { // head
        loc.Z += 70.0f;  // approximate head offset
    }
    return loc;
}

bool is_visible(const FVector& from, const FVector& to) {
    if (!game::g_off.fn_line_trace_single) return true; // assume visible

    struct {
        void*     world;
        FVector   start;
        FVector   end;
        int       trace_type;    // 0 = line
        bool      trace_complex;
        void*     actors_ignore; // TArray
        FHitResult hit;
        bool      ignore_self;
        int       trace_color;   // debug
        bool      ret;
    } params;
    memset(&params, 0, sizeof(params));
    params.world = game::g_world;
    params.start = from;
    params.end = to;
    params.trace_type = 0;
    params.trace_complex = false;
    params.ignore_self = true;

    ue4::process_event(nullptr, game::g_off.fn_line_trace_single, &params);
    return !params.ret; // no hit = visible
}

void tick_aim() {
    if (!config::g_cfg.aim.on) return;
    if (!game::g_local.pawn) return;

    float dist;
    void* target = find_best_target(dist);
    if (!target) return;

    int bone = config::g_cfg.aim.head ? 98 : 67; // head or chest
    FVector target_pos = get_bone_location(target, bone);
    if (target_pos.X == 0 && target_pos.Y == 0 && target_pos.Z == 0) return;

    FRotator desired = look_at(game::g_local.location, target_pos);

    // smoothing
    if (config::g_cfg.aim.smooth > 1.0f) {
        float s = 1.0f / config::g_cfg.aim.smooth;
        FRotator current = game::g_local.rotation;

        float dp = desired.Pitch - current.Pitch;
        float dy = desired.Yaw - current.Yaw;
        if (dy > 180.0f) dy -= 360.0f;
        if (dy < -180.0f) dy += 360.0f;

        desired.Pitch = current.Pitch + dp * s;
        desired.Yaw = current.Yaw + dy * s;
    }

    // apply via SetControlRotation
    if (game::g_off.fn_set_control_rotation && game::g_local.controller) {
        struct { FRotator rot; } params = { desired };
        ue4::process_event(game::g_local.controller, game::g_off.fn_set_control_rotation, &params);
    }
}

// ============ ESP ============

// world-to-screen projection (simplified — requires canvas size)
static bool world_to_screen(const FVector& world, float& sx, float& sy,
                            const FVector& cam_loc, const FRotator& cam_rot,
                            float fov_deg, float screen_w, float screen_h) {
    FVector delta = vec_sub(world, cam_loc);
    FVector fwd = forward_vector(cam_rot);

    // dot product for depth check
    float dot = delta.X * fwd.X + delta.Y * fwd.Y + delta.Z * fwd.Z;
    if (dot < 1.0f) return false; // behind camera

    // simplified projection
    float cy = cosf(deg2rad(-cam_rot.Yaw));
    float sy_v = sinf(deg2rad(-cam_rot.Yaw));
    float cp = cosf(deg2rad(cam_rot.Pitch));
    float sp = sinf(deg2rad(cam_rot.Pitch));

    // rotate delta into camera space
    float rx = delta.X * cy + delta.Y * sy_v;
    float ry = -delta.X * sy_v + delta.Y * cy;
    float rz_temp = delta.Z;
    float rz = rz_temp * cp - rx * sp;
    rx = rz_temp * sp + rx * cp;

    if (rx < 1.0f) return false;

    float tan_fov = tanf(deg2rad(fov_deg * 0.5f));
    sx = screen_w * 0.5f + (ry / rx / tan_fov) * screen_w * 0.5f;
    sy = screen_h * 0.5f - (rz / rx / tan_fov) * screen_h * 0.5f;

    return true;
}

void draw_player_esp(void* canvas) {
    if (!config::g_cfg.esp.pesp_on) return;
    if (!canvas) return;

    // screen dimensions (PS4: 1920x1080)
    float sw = 1920.0f, sh = 1080.0f;
    float fov = 80.0f;

    for (int i = 0; i < game::g_player_count; i++) {
        auto& p = game::g_players[i];
        if (!p.alive) continue;

        float d = vec_dist(game::g_local.location, p.location);
        if (d > config::g_cfg.esp.pesp_maxdist * 100.0f) continue;

        float sx, sy;
        if (!world_to_screen(p.location, sx, sy,
                             game::g_local.location, game::g_local.rotation,
                             fov, sw, sh))
            continue;

        // color based on team
        FLinearColor col;
        if (p.team_id == game::g_local.team_id) {
            col = { config::g_cfg.esp.tm_r / 255.0f,
                    config::g_cfg.esp.tm_g / 255.0f,
                    config::g_cfg.esp.tm_b / 255.0f, 1.0f };
        } else {
            col = { config::g_cfg.esp.ply_r / 255.0f,
                    config::g_cfg.esp.ply_g / 255.0f,
                    config::g_cfg.esp.ply_b / 255.0f, 1.0f };
        }

        // box ESP
        float box_h = 60.0f / (d / 10000.0f);
        float box_w = box_h * 0.5f;
        if (box_h > 300.0f) box_h = 300.0f;
        if (box_h < 4.0f) continue;

        float t = config::g_cfg.esp.thick;
        menu::draw_line(canvas, sx - box_w/2, sy - box_h/2, sx + box_w/2, sy - box_h/2, col, t);
        menu::draw_line(canvas, sx - box_w/2, sy + box_h/2, sx + box_w/2, sy + box_h/2, col, t);
        menu::draw_line(canvas, sx - box_w/2, sy - box_h/2, sx - box_w/2, sy + box_h/2, col, t);
        menu::draw_line(canvas, sx + box_w/2, sy - box_h/2, sx + box_w/2, sy + box_h/2, col, t);

        // distance label
        if (config::g_cfg.esp.pesp_labels) {
            char buf[32];
            snprintf(buf, sizeof(buf), "%.0fm", d / 100.0f);
            menu::draw_text(canvas, sx - 10.0f, sy + box_h/2 + 2.0f, buf, col, 0.6f);
        }

        // health bar
        float hp_frac = p.health / 100.0f;
        if (hp_frac > 1.0f) hp_frac = 1.0f;
        float bar_h = box_h * hp_frac;
        FLinearColor hp_col = { 1.0f - hp_frac, hp_frac, 0.0f, 0.8f };
        menu::draw_rect(canvas, sx - box_w/2 - 4.0f, sy + box_h/2 - bar_h, 2.0f, bar_h, hp_col);
    }
}

void draw_chest_esp(void* canvas) {
    if (!config::g_cfg.esp.chest_esp) return;
    if (!canvas) return;

    float sw = 1920.0f, sh = 1080.0f;
    float fov = 80.0f;
    float range = config::g_cfg.esp.chest_esp_range * 100.0f;

    // scan GObjects for BuildingContainer instances
    int max_obj = 1024 * 64;
    for (int i = 0; i < max_obj; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        if (!cls) continue;

        int name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
        char name[64];
        ue4::fname_to_string(name_idx, name, sizeof(name));

        if (strstr(name, "Tiered_Chest") == nullptr &&
            strstr(name, "BuriedTreasure") == nullptr &&
            strstr(name, "AthenaSupplyDrop") == nullptr)
            continue;

        // check if already searched
        if (config::g_cfg.esp.chest_esp_hide_opened && game::g_off.container_already_searched) {
            bool searched = ue4::read_bool_prop(obj, game::g_off.container_already_searched, 1);
            if (searched) continue;
        }

        // get location via root component
        auto rc_prop = ue4::find_property("Actor", "RootComponent");
        if (!rc_prop.offset) continue;
        void* root = game::read_ptr(obj, rc_prop.offset);
        if (!root) continue;

        FVector loc = game::read_vec(root, game::g_off.comp_relative_location);
        float d = vec_dist(game::g_local.location, loc);
        if (d > range) continue;

        float sx, sy;
        if (!world_to_screen(loc, sx, sy, game::g_local.location, game::g_local.rotation, fov, sw, sh))
            continue;

        FLinearColor col = { 1.0f, 0.85f, 0.0f, 1.0f }; // gold for chests
        menu::draw_rect(canvas, sx - 3.0f, sy - 3.0f, 6.0f, 6.0f, col);

        if (config::g_cfg.esp.chest_esp_labels) {
            char buf[32];
            snprintf(buf, sizeof(buf), "%.0fm", d / 100.0f);
            menu::draw_text(canvas, sx + 5.0f, sy - 4.0f, buf, col, 0.55f);
        }
    }
}

void draw_vehicle_esp(void* canvas) {
    if (!config::g_cfg.esp.cars) return;
    if (!canvas) return;

    float sw = 1920.0f, sh = 1080.0f;
    float fov = 80.0f;
    float range = config::g_cfg.esp.maxdist * 100.0f;

    int max_obj = 1024 * 64;
    for (int i = 0; i < max_obj; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        if (!cls) continue;

        int name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
        char name[64];
        ue4::fname_to_string(name_idx, name, sizeof(name));

        if (strstr(name, "FortAthenaVehicle") == nullptr) continue;

        auto rc_prop = ue4::find_property("Actor", "RootComponent");
        if (!rc_prop.offset) continue;
        void* root = game::read_ptr(obj, rc_prop.offset);
        if (!root) continue;

        FVector loc = game::read_vec(root, game::g_off.comp_relative_location);
        float d = vec_dist(game::g_local.location, loc);
        if (d > range) continue;

        float sx, sy;
        if (!world_to_screen(loc, sx, sy, game::g_local.location, game::g_local.rotation, fov, sw, sh))
            continue;

        FLinearColor col = { 0.3f, 0.8f, 1.0f, 1.0f }; // blue for vehicles
        menu::draw_rect(canvas, sx - 4.0f, sy - 4.0f, 8.0f, 8.0f, col);

        if (config::g_cfg.esp.labels) {
            char buf[64];
            snprintf(buf, sizeof(buf), "Veh %.0fm", d / 100.0f);
            menu::draw_text(canvas, sx + 6.0f, sy - 4.0f, buf, col, 0.55f);
        }
    }
}

void draw_esp(void* canvas) {
    draw_player_esp(canvas);
    draw_chest_esp(canvas);
    draw_vehicle_esp(canvas);

    // aimbot FOV circle
    if (config::g_cfg.aim.on && config::g_cfg.aim.circle_mode > 0) {
        float cx = 1920.0f / 2.0f;
        float cy = 1080.0f / 2.0f;
        float radius = config::g_cfg.aim.fov * 5.0f; // scaled
        FLinearColor ccol = { 1.0f, 1.0f, 1.0f, 0.3f };

        // approximate circle with 32 line segments
        int segs = 32;
        for (int i = 0; i < segs; i++) {
            float a1 = (float)i / segs * 6.28318f;
            float a2 = (float)(i+1) / segs * 6.28318f;
            menu::draw_line(canvas,
                cx + cosf(a1) * radius, cy + sinf(a1) * radius,
                cx + cosf(a2) * radius, cy + sinf(a2) * radius,
                ccol, 1.0f);
        }
    }
}

// ============ TOUR (auto-loot) ============

static void*    s_tour_target = nullptr;
static FVector  s_tour_target_loc = {};
static uint64_t s_tour_last_find = 0;

void tour_find_next_target() {
    s_tour_target = nullptr;
    float best_dist = 999999.0f;

    auto& cfg = config::g_cfg.tour;

    int max_obj = 1024 * 64;
    for (int i = 0; i < max_obj; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        if (!cls) continue;

        int name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
        char name[64];
        ue4::fname_to_string(name_idx, name, sizeof(name));

        if (strstr(name, "Tiered_Chest") == nullptr &&
            strstr(name, "AthenaSupplyDrop") == nullptr)
            continue;

        // skip opened
        if (cfg.skip_opened && game::g_off.container_already_searched) {
            bool searched = ue4::read_bool_prop(obj, game::g_off.container_already_searched, 1);
            if (searched) continue;
        }

        auto rc_prop = ue4::find_property("Actor", "RootComponent");
        if (!rc_prop.offset) continue;
        void* root = game::read_ptr(obj, rc_prop.offset);
        if (!root) continue;

        FVector loc = game::read_vec(root, game::g_off.comp_relative_location);
        float d = vec_dist(game::g_local.location, loc);

        // avoid zone check
        if (cfg.avoid_m > 0 && cfg.ring) {
            // skip if outside safe zone
            // would check storm center/radius here
        }

        // water check
        if (cfg.nowater && loc.Z < 0.0f) continue;

        if (d < best_dist) {
            best_dist = d;
            s_tour_target = obj;
            s_tour_target_loc = loc;
        }
    }
}

void tick_tour() {
    if (!config::g_cfg.tour.au_tour) return;
    if (!game::g_local.pawn) return;

    auto& cfg = config::g_cfg.tour;
    uint64_t now = time_ms();

    // find new target periodically
    if (!s_tour_target || (now - s_tour_last_find > (uint64_t)cfg.look_ms)) {
        tour_find_next_target();
        s_tour_last_find = now;
    }

    if (!s_tour_target) return;

    // check if reached
    float d = vec_dist(game::g_local.location, s_tour_target_loc);
    if (d < cfg.reach * 100.0f) {
        // at the chest — the game handles opening via proximity
        // find next target
        s_tour_target = nullptr;
        cfg.chest_counter++;
        return;
    }

    // move toward target
    FVector dest = s_tour_target_loc;
    dest.Z += cfg.hover_m * 100.0f; // hover above

    FVector dir = vec_sub(dest, game::g_local.location);
    float speed = config::g_cfg.move.fly_speed * 100.0f;
    FVector step = vec_scale(vec_normalize(dir), speed);
    FVector new_loc = vec_add(game::g_local.location, step);

    set_location(new_loc);
}

// ============ VEHICLE ============

void tick_vehicle() {
    if (!game::g_local.in_vehicle || !game::g_local.vehicle) return;

    auto& cfg = config::g_cfg.veh;

    // hold seat
    if (cfg.hold_seat && game::g_off.fn_server_request_seat) {
        struct { int seat; } params = { cfg.hold_seat_idx };
        ue4::process_event(game::g_local.vehicle, game::g_off.fn_server_request_seat, &params);
    }

    // no fall damage in vehicle
    if (cfg.veh_nofall && game::g_off.fn_server_ignore_fall_dmg) {
        struct { bool ignore; } fp = { true };
        ue4::process_event(game::g_local.pawn, game::g_off.fn_server_ignore_fall_dmg, &fp);
    }
}

void tick_upright_lock() {
    if (!config::g_cfg.veh.upright_lock) return;
    if (!game::g_local.in_vehicle || !game::g_local.vehicle) return;

    // apply via BodyInstance constraint flags at known offset 0x380
    // constraint rotation around X and Y axes
    void* body = (void*)((uint8_t*)game::g_local.vehicle + game::g_off.body_instance);
    if (!body) return;

    // set angular velocity to zero to prevent flipping
    if (game::g_off.fn_set_physics_angular_vel) {
        void* root = game::read_ptr(game::g_local.vehicle, game::g_off.pawn_root_component);
        if (root) {
            struct {
                FVector vel;
                bool    add;
                int     bone_name; // NAME_None
            } params;
            params.vel = { 0, 0, 0 };
            params.add = false;
            params.bone_name = 0;
            ue4::process_event(root, game::g_off.fn_set_physics_angular_vel, &params);
        }
    }
}

// ============ AUTO ============

static uint64_t s_auto_last_queue = 0;
static uint64_t s_auto_match_start = 0;

void tick_auto() {
    auto& cfg = config::g_cfg.aut;
    if (!cfg.au_enabled) return;

    uint64_t now = time_ms();

    // auto queue
    if (cfg.au_queue && game::g_off.fn_matchmaking_ready) {
        if (now - s_auto_last_queue > (uint64_t)cfg.au_q_every * 1000) {
            // check if not already in a match
            if (game::g_off.fn_is_matchmaking) {
                struct { bool ret; } check;
                ue4::process_event(nullptr, game::g_off.fn_is_matchmaking, &check);
                if (!check.ret) {
                    ue4::process_event(nullptr, game::g_off.fn_matchmaking_ready, nullptr);
                    s_auto_last_queue = now;
                    s_auto_match_start = now;
                }
            }
        }
    }

    // auto leave (time limit)
    if (cfg.au_leave && s_auto_match_start > 0) {
        if (now - s_auto_match_start > (uint64_t)cfg.au_max_min * 60 * 1000) {
            if (game::g_off.fn_return_to_main_menu && game::g_local.controller) {
                ue4::process_event(game::g_local.controller, game::g_off.fn_return_to_main_menu, nullptr);
                s_auto_match_start = 0;
            }
        }
    }

    // auto drop (jump from bus)
    if (cfg.au_drop && game::g_local.pawn) {
        if (game::g_off.fn_is_parachute_open) {
            struct { bool ret; } pp;
            ue4::process_event(game::g_local.pawn, game::g_off.fn_is_parachute_open, &pp);
            // if on bus, jump
        }
        if (game::g_off.fn_server_aircraft_jump) {
            // try aircraft jump — will silently fail if not on bus
            struct {
                FRotator rot;
            } params = { game::g_local.rotation };
            ue4::process_event(game::g_local.pawn, game::g_off.fn_server_aircraft_jump, &params);
        }
    }
}

// ============ COSMETICS ============

void apply_loadout() {
    if (!game::g_local.pawn) return;
    if (!game::g_off.fn_apply_cosmetic_loadout) return;

    // find the FortCosmeticLoadoutComponent on the local pawn
    // it's a component — search via reflection
    // for now, call OnRep_CosmeticLoadout on the pawn which triggers re-application
    if (game::g_off.fn_on_rep_cosmetic_loadout) {
        ue4::process_event(game::g_local.pawn, game::g_off.fn_on_rep_cosmetic_loadout, nullptr);
    }
}

void tick_cosmetics() {
    if (!config::g_cfg.cos.on) return;
    // cosmetic application handled by apply_loadout action
}

// ============ GRAPHICS ============

void apply_graphics_settings() {
    if (!config::g_cfg.gfx.on) return;

    // find GameUserSettings singleton
    // typically accessed via UGameUserSettings::GetGameUserSettings()
    // scan GObjects for it
    void* settings = nullptr;
    int max_obj = 1024 * 64;
    for (int i = 0; i < max_obj; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        if (!cls) continue;

        int name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
        char name[64];
        ue4::fname_to_string(name_idx, name, sizeof(name));

        if (strcmp(name, "FortGameUserSettings") == 0 ||
            strcmp(name, "GameUserSettings") == 0) {
            settings = obj;
            break;
        }
    }

    if (!settings) return;

    auto& cfg = config::g_cfg.gfx;

    // apply each quality setting
    struct { int quality; } qp;

    if (game::g_off.fn_set_shadow_quality) {
        qp.quality = cfg.shadow;
        ue4::process_event(settings, game::g_off.fn_set_shadow_quality, &qp);
    }
    if (game::g_off.fn_set_texture_quality) {
        qp.quality = cfg.tex;
        ue4::process_event(settings, game::g_off.fn_set_texture_quality, &qp);
    }
    if (game::g_off.fn_set_view_dist_quality) {
        qp.quality = cfg.view;
        ue4::process_event(settings, game::g_off.fn_set_view_dist_quality, &qp);
    }
    if (game::g_off.fn_set_effect_quality) {
        qp.quality = cfg.effects;
        ue4::process_event(settings, game::g_off.fn_set_effect_quality, &qp);
    }
    if (game::g_off.fn_set_frame_rate_limit) {
        struct { float limit; } fp = { (float)cfg.fps };
        ue4::process_event(settings, game::g_off.fn_set_frame_rate_limit, &fp);
    }
    if (game::g_off.fn_apply_settings) {
        struct { bool check; } ap = { false };
        ue4::process_event(settings, game::g_off.fn_apply_settings, &ap);
    }

    config::log("graphics: settings applied");
}

// ============ MISC ============

void tick_storm_avoid() {
    if (!config::g_cfg.misc.avoid_storm) return;
    if (!game::g_local.pawn) return;
    if (!game::g_off.storm_center || !game::g_off.storm_radius) return;

    // find SafeZoneIndicator
    int max_obj = 1024 * 64;
    for (int i = 0; i < max_obj; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        if (!cls) continue;

        int name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
        char name[64];
        ue4::fname_to_string(name_idx, name, sizeof(name));

        if (strcmp(name, "SafeZoneIndicator") != 0) continue;

        FVector center = game::read_vec(obj, game::g_off.storm_center);
        float radius = game::read_f32(obj, game::g_off.storm_radius);

        float dist_to_center = vec_dist_2d(game::g_local.location, center);

        // if outside safe zone, teleport toward center
        if (dist_to_center > radius * 0.9f) {
            FVector dir = vec_sub(center, game::g_local.location);
            dir.Z = 0;
            dir = vec_normalize(dir);
            FVector safe = vec_add(game::g_local.location, vec_scale(dir, 500.0f));
            safe.Z = game::g_local.location.Z;
            set_location(safe);
        }
        break;
    }
}

void tick_water_guard() {
    if (!config::g_cfg.misc.water_guard) return;
    if (!game::g_local.pawn) return;

    // if below sea level, push up
    if (game::g_local.location.Z < 50.0f) {
        FVector loc = game::g_local.location;
        loc.Z = 200.0f;
        set_location(loc);
    }
}

void tick_heal() {
    // heal is informational / trigger-based, not a per-tick operation
    // the original menu tracks health thresholds for auto-heal items
}

void snap_to_ground() {
    if (!game::g_local.pawn) return;

    // line trace straight down from current position
    if (!game::g_off.fn_line_trace_single) return;

    FVector start = game::g_local.location;
    FVector end = start;
    end.Z -= 50000.0f; // trace down 500m

    struct {
        void*     world;
        FVector   start;
        FVector   end;
        int       trace_type;
        bool      trace_complex;
        void*     actors_ignore;
        FHitResult hit;
        bool      ignore_self;
        int       trace_color;
        bool      ret;
    } params;
    memset(&params, 0, sizeof(params));
    params.world = game::g_world;
    params.start = start;
    params.end = end;
    params.trace_type = 0;
    params.trace_complex = false;
    params.ignore_self = true;

    ue4::process_event(nullptr, game::g_off.fn_line_trace_single, &params);

    if (params.ret) {
        FVector ground = params.hit.impact_point();
        ground.Z += 100.0f; // stand above ground
        set_location(ground);
    }
}

void tick_misc() {
    tick_storm_avoid();
    tick_water_guard();

    if (config::g_cfg.misc.ground_snap) {
        snap_to_ground();
    }
}

// ============ SDK DUMP ============

void dump_sdk() {
    config::log("SDK dump started...");

    FILE* f = fopen("/data/GoldHEN/rmiharg/sdk/dump.txt", "w");
    if (!f) {
        config::log("SDK dump: failed to open file");
        return;
    }

    int count = 0;
    int max_obj = 1024 * 64;

    for (int i = 0; i < max_obj; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        // get object name
        int name_idx = ue4::read_prop<int>(obj, ue4::g_layout.name_offset);
        char obj_name[128];
        ue4::fname_to_string(name_idx, obj_name, sizeof(obj_name));

        // get class name
        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        char cls_name[128] = "???";
        if (cls) {
            int cls_name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
            ue4::fname_to_string(cls_name_idx, cls_name, sizeof(cls_name));
        }

        // get outer name
        void* outer = ue4::read_prop<void*>(obj, ue4::g_layout.outer_offset);
        char outer_name[128] = "";
        if (outer) {
            int outer_name_idx = ue4::read_prop<int>(outer, ue4::g_layout.name_offset);
            ue4::fname_to_string(outer_name_idx, outer_name, sizeof(outer_name));
        }

        fprintf(f, "[%05d] %s : %s", i, cls_name, obj_name);
        if (outer_name[0]) fprintf(f, " (Outer: %s)", outer_name);
        fprintf(f, "\n");

        // if this is a UStruct/UClass, dump its properties
        if (strcmp(cls_name, "Class") == 0 || strcmp(cls_name, "ScriptStruct") == 0) {
            // walk ChildProperties
            uint8_t* struct_obj = (uint8_t*)obj;
            void* field = *(void**)(struct_obj + ue4::g_layout.child_properties_offset);
            while (field) {
                // FField: name at g_layout.field_name_offset
                int field_name_idx = ue4::read_prop<int>(field, ue4::g_layout.field_name_offset);
                char field_name[128];
                ue4::fname_to_string(field_name_idx, field_name, sizeof(field_name));

                // FProperty: offset
                uint32_t prop_offset = ue4::read_prop<uint32_t>(field, ue4::g_layout.prop_offset_offset);
                uint32_t elem_size   = ue4::read_prop<uint32_t>(field, ue4::g_layout.elem_size_offset);

                // FField class name
                void* field_cls = *(void**)((uint8_t*)field + 0x8); // FField::Class always at 0x8
                char field_cls_name[64] = "?";
                if (field_cls) {
                    // FFieldClass has name at offset 0 as FName
                    int fc_name_idx = *(int*)field_cls;
                    ue4::fname_to_string(fc_name_idx, field_cls_name, sizeof(field_cls_name));
                }

                fprintf(f, "  [0x%04X] %s (%s, size=%u)\n",
                        prop_offset, field_name, field_cls_name, elem_size);

                // next
                field = *(void**)((uint8_t*)field + ue4::g_layout.field_next_offset);
            }
        }

        count++;
    }

    fprintf(f, "\n--- Total: %d objects ---\n", count);
    fclose(f);

    config::log("SDK dump: %d objects written", count);
}

// =========================================================================
//  NEW FEATURES FROM RMiHARG.prx
// =========================================================================

// ---- wrap / skin preset paths ----
static const char* g_wrap_paths[] = {
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Neon_Glow",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Holo_Foil",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Neural_Net",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Rose_Gold",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Molten_Battle",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Cobalt_Chrome",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Arctic_Ops",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Viper_Strike",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Ocean_Drive",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Frozen_Solid",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Storm_Surge",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Primal_Hunter",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Lava",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Matte_Black",
    "FortniteGame/Content/Athena/Items/Weapons/Wraps/M_FN_Wrap_Fracture",
};
static constexpr int NUM_WRAP_PRESETS = 15;

static const char* g_chrome_paths[] = {
    "FortniteGame/Content/Athena/Cosmetics/Chromes/M_FN_Chrome_Ghost",
    "FortniteGame/Content/Athena/Cosmetics/Chromes/M_FN_Chrome_Ocean",
    "FortniteGame/Content/Athena/Cosmetics/Chromes/M_FN_Chrome_Ice",
    "FortniteGame/Content/Athena/Cosmetics/Chromes/M_FN_Chrome_Gold",
    "FortniteGame/Content/Athena/Cosmetics/Chromes/M_FN_Chrome_Molten",
};
static constexpr int NUM_CHROME_PRESETS = 5;

// ---- camera helpers ----
FVector get_camera_location() {
    if (!game::g_local.controller) return game::g_local.location;
    // try GetCameraLocation via PlayerCameraManager
    auto pcm_prop = ue4::find_property("PlayerController", "PlayerCameraManager");
    if (!pcm_prop.offset) return game::g_local.location;

    void* pcm = ue4::read_prop<void*>(game::g_local.controller, pcm_prop.offset);
    if (!pcm) return game::g_local.location;

    // call GetCameraLocation if resolved
    if (game::g_off.fn_get_camera_location) {
        FVector result = {};
        ue4::process_event(pcm, game::g_off.fn_get_camera_location, &result);
        if (result.X != 0 || result.Y != 0 || result.Z != 0) return result;
    }

    // fallback: read location from camera manager's root component
    auto root = ue4::find_property("Actor", "RootComponent");
    if (root.offset) {
        void* comp = ue4::read_prop<void*>(pcm, root.offset);
        if (comp && game::g_off.comp_relative_location) {
            return ue4::read_prop<FVector>(comp, game::g_off.comp_relative_location);
        }
    }
    return game::g_local.location;
}

FRotator get_camera_rotation() {
    if (!game::g_local.controller) return game::g_local.rotation;
    // try via PlayerCameraManager
    auto pcm_prop = ue4::find_property("PlayerController", "PlayerCameraManager");
    if (!pcm_prop.offset) return game::g_local.rotation;

    void* pcm = ue4::read_prop<void*>(game::g_local.controller, pcm_prop.offset);
    if (!pcm) return game::g_local.rotation;

    if (game::g_off.fn_get_camera_rotation) {
        FRotator result = {};
        ue4::process_event(pcm, game::g_off.fn_get_camera_rotation, &result);
        return result;
    }
    return game::g_local.rotation;
}

FVector get_bone_location_by_name(void* mesh, const char* bone_name) {
    if (!mesh || !bone_name) return {};
    // GetSocketLocation is safer — works via FName
    static void* fn = nullptr;
    if (!fn) fn = ue4::find_function("SkinnedMeshComponent", "GetSocketLocation");
    if (!fn) fn = ue4::find_function("SceneComponent", "GetSocketLocation");
    if (!fn) return {};

    struct {
        FName socket_name;
        FVector result;
    } params = {};

    // build FName from string — look up in FNamePool
    // simplified: use the bone name as a comparison index
    // since UE4 FName requires pool lookup, we use the index approach
    int name_idx = 0;
    // walk FNamePool to find the bone name
    for (int i = 0; i < 65536; i++) {
        char buf[64];
        ue4::fname_to_string(i, buf, sizeof(buf));
        if (strcmp(buf, bone_name) == 0) {
            name_idx = i;
            break;
        }
    }
    params.socket_name.ComparisonIndex = name_idx;
    params.socket_name.Number = 0;

    ue4::process_event(mesh, fn, &params);
    return params.result;
}

bool world_to_screen(const FVector& world, float& sx, float& sy) {
    if (!game::g_local.controller) return false;

    FVector cam_loc = get_camera_location();
    FRotator cam_rot = get_camera_rotation();

    // manual W2S projection using camera transform
    FVector delta = vec_sub(world, cam_loc);

    float cp = cosf(deg2rad(cam_rot.Pitch));
    float sp = sinf(deg2rad(cam_rot.Pitch));
    float cy = cosf(deg2rad(cam_rot.Yaw));
    float sy_v = sinf(deg2rad(cam_rot.Yaw));
    float cr = cosf(deg2rad(cam_rot.Roll));
    float sr = sinf(deg2rad(cam_rot.Roll));

    // forward / right / up vectors from rotation
    FVector fwd = { cp * cy, cp * sy_v, sp };
    FVector right_v = { -(sr * sp * cy) - (cr * (-sy_v)),
                        -(sr * sp * sy_v) - (cr * cy),
                        sr * cp };
    // corrected right vector
    right_v = { cy * (-sy_v) * (-1.0f) + sy_v * cy,  // simplified approach
                0, 0 };
    // use standard UE4 rotation matrix
    FVector ax = { cy * cp, sy_v * cp, sp };
    FVector ay = { cy * sp * sr - sy_v * cr,
                   sy_v * sp * sr + cy * cr,
                   -cp * sr };
    FVector az = { -(cy * sp * cr + sy_v * sr),
                   -(sy_v * sp * cr - cy * sr),
                   cp * cr };

    float dot_fwd = delta.X * ax.X + delta.Y * ax.Y + delta.Z * ax.Z;
    if (dot_fwd < 1.0f) return false;  // behind camera

    float dot_right = delta.X * ay.X + delta.Y * ay.Y + delta.Z * ay.Z;
    float dot_up    = delta.X * az.X + delta.Y * az.Y + delta.Z * az.Z;

    // get FOV
    float fov_rad = deg2rad(90.0f);  // default
    if (config::g_cfg.expl.fov_override > 0) {
        fov_rad = deg2rad((float)config::g_cfg.expl.fov_override);
    }

    // screen dimensions from canvas (assume 1920x1080 as default)
    float screen_w = 1920.0f;
    float screen_h = 1080.0f;

    float tan_half = tanf(fov_rad * 0.5f);
    sx = screen_w * 0.5f + (dot_right / dot_fwd) * (screen_w * 0.5f) / tan_half;
    sy = screen_h * 0.5f - (dot_up / dot_fwd) * (screen_w * 0.5f) / tan_half;

    return true;
}

// ---- combat: silent aim ----
// GetPlayerViewPoint vtable redirect — rewrites the aim direction server-side
static void* s_orig_gpvp = nullptr;  // original GetPlayerViewPoint vtable slot

void tick_silent_aim() {
    if (!config::g_cfg.combat.silent_aim) return;
    if (!game::g_local.controller || !game::g_local.pawn) return;

    // silent aim works by hooking GetPlayerViewPoint on the controller
    // the hooked version returns a viewpoint aimed at the best target
    // actual vtable redirect is set up once; tick just maintains state

    // find best target using existing aimbot logic
    float dist;
    void* target = find_best_target(dist);
    if (!target) return;

    // get target bone location
    int bone = config::g_cfg.aim.head ? 98 : 0;  // head or root
    FVector target_loc = get_bone_location(target, bone);

    // aim predict: lead the target
    if (config::g_cfg.combat.aim_predict) {
        // EMA velocity tracking — stored per tick
        static FVector s_last_pos = {};
        static FVector s_velocity = {};
        static uint64_t s_last_time = 0;

        uint64_t now = time_ms();
        uint64_t dt = now - s_last_time;

        if (dt > 0 && dt < 1000 && s_last_time != 0) {
            float dt_s = dt / 1000.0f;
            FVector cur_vel = {
                (target_loc.X - s_last_pos.X) / dt_s,
                (target_loc.Y - s_last_pos.Y) / dt_s,
                (target_loc.Z - s_last_pos.Z) / dt_s
            };
            // EMA smoothing (alpha = 0.3)
            s_velocity.X = s_velocity.X * 0.7f + cur_vel.X * 0.3f;
            s_velocity.Y = s_velocity.Y * 0.7f + cur_vel.Y * 0.3f;
            s_velocity.Z = s_velocity.Z * 0.7f + cur_vel.Z * 0.3f;
        }

        s_last_pos = target_loc;
        s_last_time = now;

        // lead by predict_ms
        float lead_s = config::g_cfg.combat.predict_ms / 1000.0f;
        target_loc.X += s_velocity.X * lead_s;
        target_loc.Y += s_velocity.Y * lead_s;
        target_loc.Z += s_velocity.Z * lead_s;
    }

    // write the aimed rotation to ControlRotation
    if (game::g_off.ctrl_control_rotation) {
        FRotator aim_rot = look_at(game::g_local.location, target_loc);

        if (!config::g_cfg.combat.humanize) {
            // UNFAIR: instant snap
            ue4::write_prop(game::g_local.controller,
                           game::g_off.ctrl_control_rotation, aim_rot);
        } else {
            // smooth toward target
            FRotator cur = ue4::read_prop<FRotator>(game::g_local.controller,
                                                     game::g_off.ctrl_control_rotation);
            float smooth = config::g_cfg.aim.smooth;
            if (smooth < 1.0f) smooth = 1.0f;
            cur.Pitch += (aim_rot.Pitch - cur.Pitch) / smooth;
            cur.Yaw   += (aim_rot.Yaw - cur.Yaw) / smooth;
            ue4::write_prop(game::g_local.controller,
                           game::g_off.ctrl_control_rotation, cur);
        }
    }
}

// ---- combat: no recoil ----
void tick_no_recoil() {
    if (!config::g_cfg.combat.no_recoil) return;
    if (!game::g_local.pawn) return;

    // zero the recoil accumulator each tick
    // weapon is obtained from the pawn's CurrentWeapon property
    auto wpn_prop = ue4::find_property("FortPawn", "CurrentWeapon");
    if (!wpn_prop.offset) return;

    void* weapon = ue4::read_prop<void*>(game::g_local.pawn, wpn_prop.offset);
    if (!weapon) return;

    // zero recoil offsets if resolved
    if (game::g_off.weapon_recoil_vert) {
        ue4::write_prop<float>(weapon, game::g_off.weapon_recoil_vert, 0.0f);
    }
    if (game::g_off.weapon_recoil_horiz) {
        ue4::write_prop<float>(weapon, game::g_off.weapon_recoil_horiz, 0.0f);
    }
}

// ---- combat: rapid fire ----
void tick_rapid_fire() {
    if (!config::g_cfg.combat.rapid_fire) return;
    if (!game::g_local.pawn) return;

    auto wpn_prop = ue4::find_property("FortPawn", "CurrentWeapon");
    if (!wpn_prop.offset) return;

    void* weapon = ue4::read_prop<void*>(game::g_local.pawn, wpn_prop.offset);
    if (!weapon) return;

    // zero FireDelay each tick
    if (game::g_off.weapon_fire_delay) {
        ue4::write_prop<float>(weapon, game::g_off.weapon_fire_delay, 0.0f);
    }
}

// ---- combat: triggerbot ----
void tick_triggerbot() {
    if (!config::g_cfg.combat.triggerbot) return;
    if (!game::g_local.pawn || !game::g_local.controller) return;

    // trace from camera forward to see if crosshair is on a target
    FVector start = get_camera_location();
    FRotator cam_rot = get_camera_rotation();
    FVector fwd = forward_vector(cam_rot);
    FVector end = vec_add(start, vec_scale(fwd, 50000.0f));

    if (is_visible(start, end)) {
        // something at crosshair — check if it's a player pawn
        // fire by calling Server function or setting bWantsToFire
        // simplified: just trigger the fire input
        auto fire_prop = ue4::find_property("FortPlayerPawnAthena", "bIsTargeting");
        if (fire_prop.offset) {
            ue4::write_prop<bool>(game::g_local.pawn, fire_prop.offset, true);
        }
    }
}

// ---- combat: master tick ----
void tick_combat() {
    tick_silent_aim();
    tick_no_recoil();
    tick_rapid_fire();
    tick_triggerbot();
}

// ---- exploits: infinite jump ----
void tick_infinite_jump() {
    if (!config::g_cfg.expl.infinite_jump) return;
    if (!game::g_local.pawn) return;

    // set JumpZVelocity high each tick via CharacterMovementComponent
    if (!game::g_off.char_move_component || !game::g_off.cmc_jump_z_velocity) return;

    void* cmc = ue4::read_prop<void*>(game::g_local.pawn,
                                       game::g_off.char_move_component);
    if (!cmc) return;

    ue4::write_prop<float>(cmc, game::g_off.cmc_jump_z_velocity, 2500.0f);
}

// ---- exploits: moon jump ----
void tick_moon_jump() {
    if (!config::g_cfg.expl.moon_jump) return;
    if (!game::g_local.pawn) return;
    if (!game::g_off.char_move_component || !game::g_off.cmc_jump_z_velocity) return;

    void* cmc = ue4::read_prop<void*>(game::g_local.pawn,
                                       game::g_off.char_move_component);
    if (!cmc) return;

    // moon jump: continuously set JumpZ high so player floats
    ue4::write_prop<float>(cmc, game::g_off.cmc_jump_z_velocity, 1500.0f);

    // also reduce gravity for floaty effect
    if (game::g_off.cmc_gravity_scale) {
        ue4::write_prop<float>(cmc, game::g_off.cmc_gravity_scale, 0.15f);
    }
}

// ---- exploits: pogo stick ----
void tick_pogo_stick() {
    if (!config::g_cfg.expl.pogo_stick) return;
    if (!game::g_local.pawn) return;
    if (!game::g_off.char_move_component || !game::g_off.cmc_jump_z_velocity) return;

    void* cmc = ue4::read_prop<void*>(game::g_local.pawn,
                                       game::g_off.char_move_component);
    if (!cmc) return;

    // alternate JumpZ between 2500 and 0 every 200ms
    uint64_t now = time_ms();
    bool high = ((now / 200) % 2) == 0;
    ue4::write_prop<float>(cmc, game::g_off.cmc_jump_z_velocity,
                           high ? 2500.0f : 0.0f);
}

// ---- exploits: speed hack ----
void tick_speed_hack() {
    if (!config::g_cfg.expl.speed_hack) return;
    if (!game::g_local.pawn) return;
    if (!game::g_off.char_move_component || !game::g_off.cmc_max_walk_speed) return;

    void* cmc = ue4::read_prop<void*>(game::g_local.pawn,
                                       game::g_off.char_move_component);
    if (!cmc) return;

    ue4::write_prop<float>(cmc, game::g_off.cmc_max_walk_speed,
                           config::g_cfg.expl.speed_level);
}

// ---- exploits: ghost mode ----
void tick_ghost_mode() {
    if (!config::g_cfg.expl.ghost_mode) return;
    if (!game::g_local.pawn) return;

    // set actor collision to NoCollision + set actor hidden
    if (game::g_off.fn_set_actor_collision) {
        struct { int collision_type; bool update_overlaps; } params = { 0, false };
        ue4::process_event(game::g_local.pawn, game::g_off.fn_set_actor_collision, &params);
    }
}

// ---- exploits: health lock ----
void tick_health_lock() {
    if (!config::g_cfg.expl.health_lock) return;
    if (!game::g_local.pawn) return;

    // Health = MaxHealth each tick
    if (game::g_off.pawn_health && game::g_off.pawn_max_health) {
        float max_hp = ue4::read_prop<float>(game::g_local.pawn,
                                              game::g_off.pawn_max_health);
        ue4::write_prop<float>(game::g_local.pawn, game::g_off.pawn_health, max_hp);
    }
}

// ---- exploits: shield lock ----
void tick_shield_lock() {
    if (!config::g_cfg.expl.shield_lock) return;
    if (!game::g_local.pawn) return;

    // Shield = MaxShield each tick
    if (game::g_off.pawn_shield && game::g_off.pawn_max_shield) {
        float max_sh = ue4::read_prop<float>(game::g_local.pawn,
                                              game::g_off.pawn_max_shield);
        ue4::write_prop<float>(game::g_local.pawn, game::g_off.pawn_shield, max_sh);
    }
}

// ---- exploits: gravity mods ----
void tick_gravity_mods() {
    if (!game::g_local.pawn) return;
    if (!game::g_off.char_move_component || !game::g_off.cmc_gravity_scale) return;

    void* cmc = ue4::read_prop<void*>(game::g_local.pawn,
                                       game::g_off.char_move_component);
    if (!cmc) return;

    if (config::g_cfg.expl.drunk_gravity) {
        // oscillate 0.05 - 0.4 on 500ms cycle
        uint64_t now = time_ms();
        float t = (float)(now % 500) / 500.0f;
        float scale = 0.05f + t * 0.35f;
        ue4::write_prop<float>(cmc, game::g_off.cmc_gravity_scale, scale);
    } else if (config::g_cfg.expl.low_gravity) {
        ue4::write_prop<float>(cmc, game::g_off.cmc_gravity_scale,
                               config::g_cfg.expl.gravity_scale);
    } else if (config::g_cfg.expl.flip_gravity) {
        ue4::write_prop<float>(cmc, game::g_off.cmc_gravity_scale, -1.0f);
    }
}

// ---- exploits: no fall damage ----
void tick_no_fall_damage() {
    if (!config::g_cfg.expl.no_fall_damage) return;
    if (!game::g_local.pawn) return;
    if (!game::g_off.char_move_component || !game::g_off.cmc_max_falling_speed) return;

    void* cmc = ue4::read_prop<void*>(game::g_local.pawn,
                                       game::g_off.char_move_component);
    if (!cmc) return;

    // set MaxFallingSpeed to a safe value
    ue4::write_prop<float>(cmc, game::g_off.cmc_max_falling_speed, 20.0f);
}

// ---- exploits: loot goblin ----
void tick_loot_goblin() {
    if (!config::g_cfg.expl.loot_goblin) return;
    if (!game::g_local.pawn || !game::g_local.controller) return;

    // auto-loot aura: find nearby items and interact with them
    // uses ServerAttemptInteract on nearby actors within loot_radius
    if (!game::g_off.fn_server_attempt_interact) return;

    float radius = config::g_cfg.expl.loot_radius;

    // scan nearby actors from GObjects for pickups
    for (int i = 0; i < 1024 * 64; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        // check if it's a FortPickup
        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        if (!cls) continue;

        int cls_name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
        char cls_name[64];
        ue4::fname_to_string(cls_name_idx, cls_name, sizeof(cls_name));

        if (strstr(cls_name, "FortPickup") == nullptr) continue;

        // get position via RootComponent
        auto root = ue4::find_property("Actor", "RootComponent");
        if (!root.offset) continue;

        void* comp = ue4::read_prop<void*>(obj, root.offset);
        if (!comp || !game::g_off.comp_relative_location) continue;

        FVector item_pos = ue4::read_prop<FVector>(comp,
                                                    game::g_off.comp_relative_location);
        float dist = vec_dist(game::g_local.location, item_pos);

        if (dist < radius) {
            // interact
            struct { void* actor; } params = { obj };
            ue4::process_event(game::g_local.controller,
                              game::g_off.fn_server_attempt_interact, &params);
        }
    }
}

// ---- exploits: kick guard ----
void tick_kick_guard() {
    if (!config::g_cfg.expl.kick_guard) return;
    // block ServerVehicleEjectForZiplining calls by nulling the fn pointer
    // also block OnPawnExitVehicle — anti-eject
    // the hook in hooked_process_event handles this by checking function names
}

// ---- exploits: FOV override ----
void tick_fov_override() {
    if (config::g_cfg.expl.fov_override <= 0) return;
    if (!game::g_local.controller) return;

    // write FOV to PlayerCameraManager
    auto pcm_prop = ue4::find_property("PlayerController", "PlayerCameraManager");
    if (!pcm_prop.offset) return;

    void* pcm = ue4::read_prop<void*>(game::g_local.controller, pcm_prop.offset);
    if (!pcm) return;

    if (game::g_off.pcm_default_fov) {
        ue4::write_prop<float>(pcm, game::g_off.pcm_default_fov,
                               (float)config::g_cfg.expl.fov_override);
    }
}

// ---- exploits: boneless ----
void tick_boneless() {
    if (!config::g_cfg.expl.boneless) return;
    if (!game::g_local.pawn) return;

    // set spine01 bone scale to 0 — invisible torso, floating limbs
    if (!game::g_off.pawn_mesh) return;

    void* mesh = ue4::read_prop<void*>(game::g_local.pawn, game::g_off.pawn_mesh);
    if (!mesh) return;

    // SetBoneScaleByName — spine_01
    static void* fn = nullptr;
    if (!fn) fn = ue4::find_function("SkinnedMeshComponent", "SetBoneScaleByName");
    if (!fn) fn = ue4::find_function("PoseableMeshComponent", "SetBoneScaleByName");
    if (!fn) return;

    // build FName for "spine_01"
    struct {
        FName bone_name;
        FVector scale;
        int bone_space;
    } params = {};
    // find spine_01 name index
    for (int i = 0; i < 65536; i++) {
        char buf[32];
        ue4::fname_to_string(i, buf, sizeof(buf));
        if (strcmp(buf, "spine_01") == 0) {
            params.bone_name.ComparisonIndex = i;
            break;
        }
    }
    params.scale = { 0.0f, 0.0f, 0.0f };
    params.bone_space = 0; // BoneSpace

    ue4::process_event(mesh, fn, &params);
}

// ---- exploits: fun mods ----
void tick_fun_mods() {
    if (!game::g_local.pawn || !game::g_local.controller) return;

    // moonwalk: flip X/Y velocity while moving
    if (config::g_cfg.expl.moonwalk) {
        if (game::g_off.char_move_component) {
            void* cmc = ue4::read_prop<void*>(game::g_local.pawn,
                                               game::g_off.char_move_component);
            if (cmc) {
                // velocity is typically at CMC + 0x12C (UE4 4.26)
                uint32_t vel_off = game::g_off.cmc_max_walk_speed - 4 * sizeof(float);
                // approximate: flip X and Y each tick
                FVector vel = ue4::read_prop<FVector>(cmc, vel_off);
                vel.X = -vel.X;
                vel.Y = -vel.Y;
                ue4::write_prop<FVector>(cmc, vel_off, vel);
            }
        }
    }

    // hover feet: zero Z velocity each tick
    if (config::g_cfg.expl.hover_feet) {
        if (game::g_off.char_move_component) {
            void* cmc = ue4::read_prop<void*>(game::g_local.pawn,
                                               game::g_off.char_move_component);
            if (cmc) {
                uint32_t vel_off = game::g_off.cmc_max_walk_speed - 4 * sizeof(float);
                FVector vel = ue4::read_prop<FVector>(cmc, vel_off);
                vel.Z = 0.0f;
                ue4::write_prop<FVector>(cmc, vel_off, vel);
            }
        }
    }

    // spin2win: ControlRotation.Yaw += 25 each tick
    if (config::g_cfg.expl.spin2win) {
        if (game::g_off.ctrl_control_rotation) {
            FRotator rot = ue4::read_prop<FRotator>(game::g_local.controller,
                                                     game::g_off.ctrl_control_rotation);
            rot.Yaw += 25.0f;
            if (rot.Yaw > 360.0f) rot.Yaw -= 360.0f;
            ue4::write_prop(game::g_local.controller,
                           game::g_off.ctrl_control_rotation, rot);
        }
    }

    // rotation hold: lock aim rotation to current angle
    if (config::g_cfg.expl.rotation_hold) {
        static FRotator s_held_rot = {};
        static bool s_captured = false;

        if (!s_captured) {
            s_held_rot = ue4::read_prop<FRotator>(game::g_local.controller,
                                                   game::g_off.ctrl_control_rotation);
            s_captured = true;
        }
        ue4::write_prop(game::g_local.controller,
                       game::g_off.ctrl_control_rotation, s_held_rot);
    }

    // no grass: execute console cvar
    static bool s_grass_set = false;
    if (config::g_cfg.expl.no_grass && !s_grass_set) {
        if (game::g_off.fn_execute_console_cmd && game::g_world) {
            struct { FString cmd; } params;
            static wchar_t cmd[] = L"grass.Enable 0";
            params.cmd.Data = cmd;
            params.cmd.Count = 15;
            params.cmd.Max = 16;
            ue4::process_event(game::g_world, game::g_off.fn_execute_console_cmd, &params);
            s_grass_set = true;
        }
    } else if (!config::g_cfg.expl.no_grass && s_grass_set) {
        if (game::g_off.fn_execute_console_cmd && game::g_world) {
            struct { FString cmd; } params;
            static wchar_t cmd[] = L"grass.Enable 1";
            params.cmd.Data = cmd;
            params.cmd.Count = 15;
            params.cmd.Max = 16;
            ue4::process_event(game::g_world, game::g_off.fn_execute_console_cmd, &params);
            s_grass_set = false;
        }
    }
}

// ---- exploits: goto cannon ----
void goto_cannon() {
    if (!game::g_local.pawn) return;

    // find nearest cannon actor and fly to it
    float best_dist = 999999.0f;
    FVector best_pos = {};
    bool found = false;

    for (int i = 0; i < 1024 * 64; i++) {
        void* obj = ue4::get_object_by_index(i);
        if (!obj) continue;

        void* cls = ue4::read_prop<void*>(obj, ue4::g_layout.class_offset);
        if (!cls) continue;

        int cls_name_idx = ue4::read_prop<int>(cls, ue4::g_layout.name_offset);
        char cls_name[64];
        ue4::fname_to_string(cls_name_idx, cls_name, sizeof(cls_name));

        if (strstr(cls_name, "Cannon") == nullptr) continue;

        auto root = ue4::find_property("Actor", "RootComponent");
        if (!root.offset) continue;

        void* comp = ue4::read_prop<void*>(obj, root.offset);
        if (!comp || !game::g_off.comp_relative_location) continue;

        FVector pos = ue4::read_prop<FVector>(comp, game::g_off.comp_relative_location);
        float dist = vec_dist(game::g_local.location, pos);

        if (dist < best_dist) {
            best_dist = dist;
            best_pos = pos;
            found = true;
        }
    }

    if (found) {
        best_pos.Z += 200.0f;  // hover above
        set_location(best_pos);
        config::log("gotocannon: flew to %.0f %.0f %.0f (%.0f uu)",
                    best_pos.X, best_pos.Y, best_pos.Z, best_dist);
    } else {
        config::log("gotocannon: no usable cannon");
    }
}

// ---- exploits: master tick ----
void tick_exploits() {
    tick_infinite_jump();
    tick_moon_jump();
    tick_pogo_stick();
    tick_speed_hack();
    tick_ghost_mode();
    tick_health_lock();
    tick_shield_lock();
    tick_gravity_mods();
    tick_no_fall_damage();
    tick_loot_goblin();
    tick_kick_guard();
    tick_fov_override();
    tick_boneless();
    tick_fun_mods();
}

// ---- wraps: material overlay system ----
static void apply_material_overlay(void* target_mesh, const char* material_path) {
    if (!target_mesh || !material_path) return;

    // load the material asset
    if (!game::g_off.fn_load_asset_blocking) return;

    // FString path
    int plen = strlen(material_path);
    static wchar_t wpath[256];
    for (int i = 0; i < plen && i < 255; i++) wpath[i] = (wchar_t)material_path[i];
    wpath[plen < 255 ? plen : 255] = 0;

    struct {
        FString path;
        void*   result;
    } load_params;
    load_params.path.Data = wpath;
    load_params.path.Count = plen + 1;
    load_params.path.Max = 256;
    load_params.result = nullptr;

    // try loading through the asset system
    // GetWorld()->GetGameInstance() as the outer
    if (game::g_world) {
        ue4::process_event(game::g_world, game::g_off.fn_load_asset_blocking, &load_params);
    }

    if (!load_params.result) return;

    // apply as overlay material on the mesh
    static void* fn_set_overlay = nullptr;
    if (!fn_set_overlay) {
        fn_set_overlay = ue4::find_function("MeshComponent", "SetOverlayMaterial");
    }
    if (!fn_set_overlay) {
        fn_set_overlay = ue4::find_function("PrimitiveComponent", "SetMaterial");
    }
    if (!fn_set_overlay) return;

    struct { void* material; } mat_params = { load_params.result };
    ue4::process_event(target_mesh, fn_set_overlay, &mat_params);
}

void apply_skin_preset() {
    if (!game::g_local.pawn) return;
    if (!game::g_off.pawn_mesh) return;

    void* mesh = ue4::read_prop<void*>(game::g_local.pawn, game::g_off.pawn_mesh);
    if (!mesh) return;

    int preset = config::g_cfg.wraps.skin_preset;
    // skin presets use the chrome paths for body material
    if (preset >= 0 && preset < NUM_CHROME_PRESETS) {
        apply_material_overlay(mesh, g_chrome_paths[preset]);
        config::log("skin apply now: preset %d", preset);
    }
}

void apply_wrap_preset() {
    if (!game::g_local.pawn) return;

    // get current weapon's mesh
    auto wpn_prop = ue4::find_property("FortPawn", "CurrentWeapon");
    if (!wpn_prop.offset) return;

    void* weapon = ue4::read_prop<void*>(game::g_local.pawn, wpn_prop.offset);
    if (!weapon) return;

    // WeaponMeshComponent is at weapon + 0x280 (from binary strings)
    void* wmesh = ue4::read_prop<void*>(weapon, 0x280);
    if (!wmesh) {
        config::log("wrap_apply: null weapon mesh component");
        return;
    }

    int preset = config::g_cfg.wraps.wrap_preset;
    if (preset >= 0 && preset < NUM_WRAP_PRESETS) {
        apply_material_overlay(wmesh, g_wrap_paths[preset]);
        config::log("wrap apply now: preset %d (%s)", preset, g_wrap_paths[preset]);
    }
}

void apply_vwrap_preset() {
    if (!game::g_local.in_vehicle || !game::g_local.vehicle) return;

    // get vehicle's mesh component
    if (!game::g_off.pawn_mesh) return;

    void* vmesh = ue4::read_prop<void*>(game::g_local.vehicle, game::g_off.pawn_mesh);
    if (!vmesh) {
        config::log("vwrap_apply: not in a vehicle or no mesh");
        return;
    }

    int preset = config::g_cfg.wraps.vwrap_preset;
    if (preset >= 0 && preset < NUM_WRAP_PRESETS) {
        apply_material_overlay(vmesh, g_wrap_paths[preset]);
        config::log("vwrap apply now: preset %d", preset);
    }
}

void apply_chrome_preset() {
    if (!game::g_local.pawn) return;
    if (!game::g_off.pawn_mesh) return;

    void* mesh = ue4::read_prop<void*>(game::g_local.pawn, game::g_off.pawn_mesh);
    if (!mesh) return;

    int preset = config::g_cfg.wraps.chrome_preset;
    if (preset >= 0 && preset < NUM_CHROME_PRESETS) {
        apply_material_overlay(mesh, g_chrome_paths[preset]);
        config::log("chrome apply now: preset %d", preset);
    }
}

// ---- ESP extended: skeleton ESP ----
void draw_skeleton_esp(void* canvas) {
    if (!config::g_cfg.espx.skeleton_esp) return;
    if (!canvas) return;

    // bone pairs for skeleton wireframe
    static const int bone_pairs[][2] = {
        {98, 7},   // head -> neck
        {7, 5},    // neck -> spine2
        {5, 3},    // spine2 -> spine1
        {3, 0},    // spine1 -> pelvis
        {7, 11},   // neck -> left shoulder
        {11, 13},  // left shoulder -> left elbow
        {13, 15},  // left elbow -> left hand
        {7, 32},   // neck -> right shoulder
        {32, 34},  // right shoulder -> right elbow
        {34, 36},  // right elbow -> right hand
        {0, 51},   // pelvis -> left hip
        {51, 53},  // left hip -> left knee
        {53, 55},  // left knee -> left ankle
        {0, 58},   // pelvis -> right hip
        {58, 60},  // right hip -> right knee
        {60, 62},  // right knee -> right ankle
    };
    static constexpr int NUM_BONES = 16;

    FLinearColor bone_color = { 1.0f, 1.0f, 1.0f, 0.8f };

    for (int p = 0; p < game::g_player_count; p++) {
        auto& player = game::g_players[p];
        if (!player.alive || !player.pawn) continue;
        if (player.team_id == game::g_local.team_id) continue;

        float dist = vec_dist(game::g_local.location, player.location) / 100.0f;
        if (dist > config::g_cfg.esp.pesp_maxdist) continue;

        for (int b = 0; b < NUM_BONES; b++) {
            FVector bone_a = get_bone_location(player.pawn, bone_pairs[b][0]);
            FVector bone_b = get_bone_location(player.pawn, bone_pairs[b][1]);

            float sx1, sy1, sx2, sy2;
            if (world_to_screen(bone_a, sx1, sy1) &&
                world_to_screen(bone_b, sx2, sy2)) {
                menu::draw_line(canvas, sx1, sy1, sx2, sy2, bone_color, 1.0f);
            }
        }
    }
}

// ---- ESP extended: snaplines ----
void draw_snaplines(void* canvas) {
    if (!config::g_cfg.espx.snaplines) return;
    if (!canvas) return;

    FLinearColor line_color = { 1.0f, 0.4f, 0.4f, 0.6f };
    float screen_cx = 960.0f;  // center X (1920/2)
    float screen_bottom = 1080.0f;

    for (int p = 0; p < game::g_player_count; p++) {
        auto& player = game::g_players[p];
        if (!player.alive || !player.pawn) continue;
        if (player.team_id == game::g_local.team_id) continue;

        float dist = vec_dist(game::g_local.location, player.location) / 100.0f;
        if (dist > config::g_cfg.esp.pesp_maxdist) continue;

        float sx, sy;
        if (world_to_screen(player.location, sx, sy)) {
            menu::draw_line(canvas, screen_cx, screen_bottom, sx, sy,
                           line_color, 1.0f);
        }
    }
}

// ---- ESP extended: health bars ----
void draw_health_bars(void* canvas) {
    if (!config::g_cfg.espx.health_bars) return;
    if (!canvas) return;

    for (int p = 0; p < game::g_player_count; p++) {
        auto& player = game::g_players[p];
        if (!player.alive || !player.pawn) continue;
        if (player.team_id == game::g_local.team_id) continue;

        float dist = vec_dist(game::g_local.location, player.location) / 100.0f;
        if (dist > config::g_cfg.esp.pesp_maxdist) continue;

        // project head position for bar placement
        FVector head = player.location;
        head.Z += 80.0f;

        float sx, sy;
        if (!world_to_screen(head, sx, sy)) continue;

        // scale bar by distance
        float bar_w = 50.0f / (dist * 0.02f + 1.0f);
        if (bar_w < 10.0f) bar_w = 10.0f;
        if (bar_w > 60.0f) bar_w = 60.0f;
        float bar_h = 4.0f;

        // health fraction
        float hp_frac = player.health / 100.0f;
        if (hp_frac > 1.0f) hp_frac = 1.0f;
        if (hp_frac < 0.0f) hp_frac = 0.0f;

        float bar_x = sx - bar_w * 0.5f;
        float bar_y = sy - 10.0f;

        // background
        menu::draw_rect(canvas, bar_x, bar_y, bar_w, bar_h,
                        { 0.1f, 0.1f, 0.1f, 0.7f });
        // health fill
        FLinearColor hp_col = { 1.0f - hp_frac, hp_frac, 0.0f, 0.9f };
        menu::draw_rect(canvas, bar_x, bar_y, bar_w * hp_frac, bar_h, hp_col);

        // shield bar above
        float sh_frac = player.shield / 100.0f;
        if (sh_frac > 1.0f) sh_frac = 1.0f;
        if (sh_frac > 0.0f) {
            float sh_y = bar_y - bar_h - 1.0f;
            menu::draw_rect(canvas, bar_x, sh_y, bar_w, bar_h,
                            { 0.1f, 0.1f, 0.1f, 0.7f });
            menu::draw_rect(canvas, bar_x, sh_y, bar_w * sh_frac, bar_h,
                            { 0.2f, 0.5f, 1.0f, 0.9f });
        }
    }
}

// ---- ESP extended: FOV circle ----
void draw_fov_circle(void* canvas) {
    if (!config::g_cfg.espx.fov_circle) return;
    if (!canvas) return;

    float screen_cx = 960.0f;
    float screen_cy = 540.0f;
    float fov_deg = (float)config::g_cfg.espx.fov_circle_deg;

    // radius in pixels: approximate from FOV ratio
    float screen_half_w = 960.0f;
    float cam_fov = 80.0f;
    if (config::g_cfg.expl.fov_override > 0) cam_fov = (float)config::g_cfg.expl.fov_override;

    float radius = screen_half_w * tanf(deg2rad(fov_deg * 0.5f))
                   / tanf(deg2rad(cam_fov * 0.5f));

    FLinearColor circle_col = { 1.0f, 1.0f, 1.0f, 0.3f };

    // draw circle as line segments (32 segments)
    int segs = 32;
    for (int i = 0; i < segs; i++) {
        float a1 = deg2rad(360.0f * i / segs);
        float a2 = deg2rad(360.0f * (i + 1) / segs);
        float x1 = screen_cx + cosf(a1) * radius;
        float y1 = screen_cy + sinf(a1) * radius;
        float x2 = screen_cx + cosf(a2) * radius;
        float y2 = screen_cy + sinf(a2) * radius;
        menu::draw_line(canvas, x1, y1, x2, y2, circle_col, 1.0f);
    }
}

} // namespace features
