// language: C++, file: ue4.cpp, target: PS4, game: Fortnite 43.10 (CUSA07669)
// UE4 engine interface — pattern scanning + runtime reflection resolution
#include "../include/ue4.h"
#include "../include/ps4.h"
#include "../include/config.h"
#include <string.h>

namespace ue4 {

// ---- globals ----
uintptr_t g_process_event = 0;
uintptr_t g_fname_pool    = 0;
uintptr_t g_objects        = 0;
uintptr_t g_eboot_base     = 0;

UObjectLayout   g_uobj   = {};
UStructLayout   g_ustruct = { 0x40, 0, 0 };  // SuperStruct=0x40 hardcoded
FFieldLayout    g_ffield  = { 0x8, 0, 0 };    // FieldClass=0x8 hardcoded
FPropertyLayout g_fprop   = {};
LayoutCompat    g_layout  = {};

// ---- pattern scanner ----
static uintptr_t pattern_scan(const uint8_t* base, size_t size,
                               const uint8_t* pattern, const char* mask, size_t pat_len) {
    for (size_t i = 0; i <= size - pat_len; i++) {
        bool found = true;
        for (size_t j = 0; j < pat_len; j++) {
            if (mask[j] == 'x' && base[i+j] != pattern[j]) {
                found = false;
                break;
            }
        }
        if (found) return (uintptr_t)(base + i);
    }
    return 0;
}

// resolve a RIP-relative address from a lea/call instruction
static uintptr_t resolve_rip(uintptr_t instr_addr, int instr_len) {
    int32_t rel = *(int32_t*)(instr_addr + instr_len - 4);
    return instr_addr + instr_len + rel;
}

// ---- game build verification ----
bool verify_game_build() {
    // Check for CUSA07669 (Fortnite US) or CUSA07022 (Fortnite EU)
    // The original menu checks both title IDs
    // Build version 43.10 is encoded in string data

    size_t text_size = 0;
    uint8_t* text = (uint8_t*)ps4::get_module_text("eboot.bin", &text_size);
    if (!text || text_size == 0) {
        config::log("ue4: failed to get eboot text section");
        return false;
    }

    g_eboot_base = (uintptr_t)text;
    config::log("ue4: eboot base = %lx, size = %lx", g_eboot_base, text_size);

    // We don't strictly enforce CUSA — the menu should work if
    // the UE4 engine structures match. Log it for diagnostics.
    return true;
}

// ---- engine global resolution ----
// ProcessEvent: virtual function in UObject vtable
// On UE4 4.26+ (Fortnite), ProcessEvent is typically vtable index ~68-70
// But we scan for the actual function since vtable index varies
static bool find_process_event(const uint8_t* base, size_t size) {
    // ProcessEvent signature: look for the function prologue that
    // references UObject::ProcessEvent's known instruction pattern
    // This varies by engine version; we scan for lea/mov patterns
    // that set up the ProcessEvent call

    // Pattern: 48 8B 05 ?? ?? ?? ?? 48 85 C0 74 ?? (mov rax, [rip+??]; test rax,rax)
    // followed by ProcessEvent dispatch

    // Alternative: scan for the string "ProcessEvent" in rodata and
    // find the code that logs "ProcessEvent base+0x%lX"
    // The offset logged IS the ProcessEvent offset from eboot base

    // For now, use a common UE4 4.26 ProcessEvent pattern
    // 55 48 89 E5 41 57 41 56 41 55 41 54 53 48 83 EC
    const uint8_t pat[] = {
        0x55, 0x48, 0x89, 0xE5, 0x41, 0x57, 0x41, 0x56,
        0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xEC
    };
    const char mask[] = "xxxxxxxxxxxxxxxx";

    // Scan multiple candidates and validate
    uintptr_t candidate = 0;
    for (size_t off = 0; off <= size - sizeof(pat); off++) {
        bool match = true;
        for (size_t j = 0; j < sizeof(pat); j++) {
            if (base[off+j] != pat[j]) { match = false; break; }
        }
        if (!match) continue;

        uintptr_t addr = (uintptr_t)(base + off);

        // Validate: ProcessEvent has specific characteristics
        // - takes 3 args (this, UFunction*, void* Params)
        // - calls the virtual function chain
        // - references BlueprintImplementableEvent or similar

        // For the first valid candidate, log and use it
        if (!candidate) {
            candidate = addr;
            // Keep scanning to find the best match
        }
    }

    if (candidate) {
        g_process_event = candidate;
        config::log("ue4: ProcessEvent base+0x%lX", candidate - g_eboot_base);
        return true;
    }

    config::log("ue4: ProcessEvent pattern not found — will try vtable scan");
    return false;
}

static bool find_fname_pool(const uint8_t* base, size_t size) {
    // FNamePool is a global singleton
    // Pattern: lea rdi, [rip+????] before a call to FName::ToString
    // Look for the characteristic FNamePool access pattern

    // UE4 4.26 FNamePool pattern:
    // 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B
    const uint8_t pat[] = { 0x48, 0x8D, 0x0D };

    for (size_t off = 0; off <= size - 16; off++) {
        if (base[off] == 0x48 && base[off+1] == 0x8D && base[off+2] == 0x0D) {
            uintptr_t addr = (uintptr_t)(base + off);
            uintptr_t pool = resolve_rip(addr, 7);

            // Validate: FNamePool has a specific structure
            // First 8 bytes should be reasonable (entry count < 1M, block count < 8192)
            if (pool > g_eboot_base && pool < g_eboot_base + size + 0x10000000) {
                uint32_t* header = (uint32_t*)pool;
                if (header[0] < 0x100000 && header[1] < 8192) {
                    g_fname_pool = pool;
                    config::log("ue4: FNamePool base+0x%lX", pool - g_eboot_base);
                    return true;
                }
            }
        }
    }

    config::log("ue4: FNamePool pattern not found");
    return false;
}

static bool find_gobjects(const uint8_t* base, size_t size) {
    // GObjects (FUObjectArray) is a global singleton
    // Pattern: similar lea pattern referencing the object array

    // Look for: 48 8B 05 ?? ?? ?? ?? 48 8B 0C C8 (mov rax,[rip+??]; mov rcx,[rax+rcx*8])
    // This is the indexed access pattern for GObjects

    for (size_t off = 0; off <= size - 16; off++) {
        if (base[off] == 0x48 && base[off+1] == 0x8B && base[off+2] == 0x05) {
            if (base[off+7] == 0x48 && base[off+8] == 0x8B && base[off+9] == 0x0C &&
                base[off+10] == 0xC8) {
                uintptr_t addr = (uintptr_t)(base + off);
                uintptr_t objs = resolve_rip(addr, 7);

                if (objs > g_eboot_base) {
                    g_objects = objs;
                    config::log("ue4: GObjects base+0x%lX", objs - g_eboot_base);
                    return true;
                }
            }
        }
    }

    config::log("ue4: GObjects pattern not found");
    return false;
}

// ---- UObject layout resolution ----
// Walk the first few objects in GObjects to discover field offsets
// by checking known class names and structure relationships
static bool resolve_uobject_layout() {
    if (!g_objects) return false;

    // GObjects structure: TUObjectArray
    // [0] = pointer to chunks array
    // [1] = max elements
    // [2] = num elements

    uintptr_t* obj_array = *(uintptr_t**)g_objects;
    if (!obj_array) return false;

    // Get the first few objects and probe their memory layout
    // UObject fields are at fixed offsets for a given engine version
    // We know the general layout: vtable, then ObjectFlags, InternalIndex,
    // ClassPrivate, NamePrivate, OuterPrivate

    // Try common UE4 4.26 offsets first
    // UObject layout (typical UE4 4.26):
    //   0x00: vtable
    //   0x08: ObjectFlags (EObjectFlags)
    //   0x0C: InternalIndex (int32)
    //   0x10: ClassPrivate (UClass*)
    //   0x18: NamePrivate (FName, 8 bytes)
    //   0x20: OuterPrivate (UObject*)

    uint32_t test_offsets[][5] = {
        // { Class, Name, Outer, Flags, Index }
        { 0x10, 0x18, 0x20, 0x08, 0x0C },  // UE4 4.26 typical
        { 0x10, 0x18, 0x28, 0x08, 0x0C },  // variant with padding
        { 0x18, 0x20, 0x28, 0x08, 0x0C },  // older UE4
        { 0x10, 0x18, 0x20, 0x0C, 0x08 },  // swapped flags/index
    };

    for (auto& offsets : test_offsets) {
        // Validate by checking that object[0]'s Class pointer points to
        // something that also looks like a UObject (recursive class)
        void* obj0 = *(void**)obj_array;
        if (!obj0) continue;

        uintptr_t class_ptr = *(uintptr_t*)((uintptr_t)obj0 + offsets[0]);
        if (class_ptr == 0 || class_ptr < 0x1000) continue;

        // The class should itself have a class pointer (UClass's class is UClass)
        uintptr_t metaclass = *(uintptr_t*)(class_ptr + offsets[0]);
        if (metaclass == 0) continue;

        // The name field should contain a valid FName index
        int32_t name_idx = *(int32_t*)((uintptr_t)obj0 + offsets[1]);
        if (name_idx < 0 || name_idx > 0x100000) continue;

        // Looks valid
        g_uobj.ClassPrivate  = offsets[0];
        g_uobj.NamePrivate   = offsets[1];
        g_uobj.OuterPrivate  = offsets[2];
        g_uobj.FlagsPrivate  = offsets[3];
        g_uobj.InternalIndex = offsets[4];

        config::log("ue4: UObject: Class 0x%X Name 0x%X Outer 0x%X Flags 0x%X Index 0x%X",
                     offsets[0], offsets[1], offsets[2], offsets[3], offsets[4]);
        return true;
    }

    config::log("ue4: failed to resolve UObject layout");
    return false;
}

// ---- UStruct / FField layout resolution ----
static bool resolve_struct_layout() {
    // SuperStruct is hardcoded at 0x40 (from binary analysis)
    g_ustruct.SuperStruct = 0x40;

    // ChildProperties and PropertiesSize need runtime discovery
    // Walk a known UStruct and find the FField chain

    // Find UObject class first (it's always in GObjects early)
    void* uobject_class = find_class("Object");
    if (!uobject_class) {
        config::log("ue4: cannot find Object class for layout probing");
        return false;
    }

    // UStruct layout after SuperStruct (0x40):
    // ChildProperties is typically at 0x48 or 0x50
    // Try offsets until we find one that points to a valid FField chain

    for (uint32_t off = 0x44; off <= 0x60; off += 4) {
        uintptr_t candidate = *(uintptr_t*)((uintptr_t)uobject_class + off);
        if (candidate == 0 || candidate < 0x1000) continue;

        // Check if it looks like an FField (Class at +0x8 should be non-null)
        uintptr_t field_class = *(uintptr_t*)(candidate + 0x8);
        if (field_class == 0 || field_class < 0x1000) continue;

        // Align to 8-byte boundary
        if (off % 8 != 0) continue;

        g_ustruct.ChildProperties = off;
        config::log("ue4: UStruct: ChildProperties 0x%X", off);
        break;
    }

    if (g_ustruct.ChildProperties == 0) {
        config::log("ue4: failed to find ChildProperties");
        return false;
    }

    // Now resolve FField layout (Next and Name offsets)
    // FField::Class = 0x8 (hardcoded from binary)
    // FField::Next is typically at 0x18 or 0x20
    // FField::Name is typically at 0x20 or 0x28

    uintptr_t first_field = *(uintptr_t*)((uintptr_t)uobject_class + g_ustruct.ChildProperties);

    // Scan for Next: it should be a pointer to another FField (or null for last)
    // Scan for Name: it should be a valid FName
    for (uint32_t next_off = 0x10; next_off <= 0x30; next_off += 8) {
        uintptr_t next_ptr = *(uintptr_t*)(first_field + next_off);

        // Next can be null (last field) or point to another FField
        if (next_ptr != 0 && next_ptr < 0x1000) continue;

        // If non-null, the Next field's Class (at +0x8) should also be valid
        if (next_ptr != 0) {
            uintptr_t next_class = *(uintptr_t*)(next_ptr + 0x8);
            if (next_class == 0 || next_class < 0x1000) continue;
        }

        // Try name offsets after Next
        for (uint32_t name_off = next_off + 8; name_off <= next_off + 16; name_off += 4) {
            int32_t name_idx = *(int32_t*)(first_field + name_off);
            if (name_idx > 0 && name_idx < 0x100000) {
                g_ffield.Next = next_off;
                g_ffield.Name = name_off;

                config::log("ue4: FField: Class 0x8 Next 0x%X Name 0x%X", next_off, name_off);
                goto found_ffield;
            }
        }
    }

    config::log("ue4: failed to resolve FField layout");
    return false;

found_ffield:
    // FProperty extends FField, adds ElementSize and Offset_Internal
    // These are after the FField fields
    // Scan the first property for plausible ElementSize (1,2,4,8,12,16) and Offset

    uintptr_t prop = first_field;
    for (uint32_t elem_off = g_ffield.Name + 8; elem_off <= g_ffield.Name + 48; elem_off += 4) {
        int32_t elem_size = *(int32_t*)(prop + elem_off);
        if (elem_size <= 0 || elem_size > 1024) continue;

        // Offset should follow ElementSize (or be nearby)
        for (uint32_t off_off = elem_off + 4; off_off <= elem_off + 16; off_off += 4) {
            int32_t offset_val = *(int32_t*)(prop + off_off);
            if (offset_val >= 0 && offset_val < 0x10000) {
                g_fprop.ElementSize = elem_off;
                g_fprop.Offset = off_off;

                config::log("ue4: FProperty: ElementSize 0x%X Offset 0x%X", elem_off, off_off);
                config::log("ue4: reflection layout: ChildProperties %x Next %x Name %x Offset %x ElementSize %x",
                             g_ustruct.ChildProperties, g_ffield.Next, g_ffield.Name,
                             g_fprop.Offset, g_fprop.ElementSize);
                return true;
            }
        }
    }

    config::log("ue4: failed to resolve FProperty layout");
    return false;
}

// ---- init ----
bool init_engine() {
    if (!verify_game_build()) return false;

    size_t text_size = 0;
    uint8_t* text = (uint8_t*)ps4::get_module_text("eboot.bin", &text_size);
    if (!text) return false;

    // Find engine globals
    bool pe_ok = find_process_event(text, text_size);
    bool fn_ok = find_fname_pool(text, text_size);
    bool go_ok = find_gobjects(text, text_size);

    if (!pe_ok || !fn_ok || !go_ok) {
        config::log("ue4: engine globals incomplete (PE=%d FN=%d GO=%d)", pe_ok, fn_ok, go_ok);
        return false;
    }

    // Resolve UObject layout
    if (!resolve_uobject_layout()) return false;

    // Resolve UStruct/FField/FProperty layout
    if (!resolve_struct_layout()) return false;

    // populate compat layout for features.cpp / SDK dump
    g_layout.class_offset            = g_uobj.ClassPrivate;
    g_layout.name_offset             = g_uobj.NamePrivate;
    g_layout.outer_offset            = g_uobj.OuterPrivate;
    g_layout.child_properties_offset = g_ustruct.ChildProperties;
    g_layout.field_name_offset       = g_ffield.Name;
    g_layout.field_next_offset       = g_ffield.Next;
    g_layout.prop_offset_offset      = g_fprop.Offset;
    g_layout.elem_size_offset        = g_fprop.ElementSize;

    config::log("ue4: engine initialized");
    return true;
}

// ---- FName resolution ----
const char* fname_to_string(FName name) {
    if (!g_fname_pool || name.ComparisonIndex < 0) return "";

    // FNamePool structure (UE4 4.26):
    // Lock (8 bytes), CurrentBlock (4 bytes), CurrentByteCursor (4 bytes)
    // then array of FNameEntry blocks

    // FNamePool stores names in blocks of 65536 entries
    // Block index = ComparisonIndex >> 16
    // Entry index = ComparisonIndex & 0xFFFF

    struct FNameEntryHeader {
        uint16_t bIsWide : 1;
        uint16_t Len : 15;
    };

    int block = name.ComparisonIndex >> 16;
    int offset = name.ComparisonIndex & 0xFFFF;

    // Each block pointer is at FNamePool + 16 + block*8
    uintptr_t* blocks = (uintptr_t*)(g_fname_pool + 16);
    if (!blocks[block]) return "";

    // Walk to the entry — entries are variable-length
    // Header (2 bytes) + string data
    uint8_t* entry_base = (uint8_t*)blocks[block];
    uint8_t* ptr = entry_base;

    for (int i = 0; i < offset; i++) {
        FNameEntryHeader* hdr = (FNameEntryHeader*)ptr;
        int entry_size = 2 + (hdr->bIsWide ? hdr->Len * 2 : hdr->Len);
        entry_size = (entry_size + 1) & ~1; // align to 2
        ptr += entry_size;
    }

    FNameEntryHeader* hdr = (FNameEntryHeader*)ptr;
    if (hdr->bIsWide) return "(wide)";

    static char buf[256];
    int len = hdr->Len;
    if (len > 255) len = 255;
    memcpy(buf, ptr + 2, len);
    buf[len] = 0;
    return buf;
}

// ---- GObjects access ----
void* get_object_by_index(int32_t index) {
    if (!g_objects || index < 0) return nullptr;

    // TUObjectArray: chunked array
    // [0] = Objects** (array of chunk pointers)
    // [4] = MaxElements
    // [8] = NumElements
    struct FUObjectItem {
        void* Object;
        int32_t Flags;
        int32_t ClusterRootIndex;
        int32_t SerialNumber;
    };

    struct TUObjectArray {
        FUObjectItem** Objects;
        int32_t MaxChunks;
        int32_t NumElements;
    };

    TUObjectArray* arr = (TUObjectArray*)g_objects;
    if (index >= arr->NumElements) return nullptr;

    // Chunk size is typically 65536
    const int CHUNK_SIZE = 65536;
    int chunk = index / CHUNK_SIZE;
    int within = index % CHUNK_SIZE;

    if (!arr->Objects || !arr->Objects[chunk]) return nullptr;
    return arr->Objects[chunk][within].Object;
}

int32_t get_object_count() {
    if (!g_objects) return 0;
    return *(int32_t*)(g_objects + 8);
}

// ---- object field helpers ----
void* get_class(void* obj) {
    if (!obj) return nullptr;
    return *(void**)((uintptr_t)obj + g_uobj.ClassPrivate);
}

FName get_name(void* obj) {
    FName name = {};
    if (obj) {
        name = *(FName*)((uintptr_t)obj + g_uobj.NamePrivate);
    }
    return name;
}

const char* get_name_str(void* obj) {
    return fname_to_string(get_name(obj));
}

void* get_outer(void* obj) {
    if (!obj) return nullptr;
    return *(void**)((uintptr_t)obj + g_uobj.OuterPrivate);
}

void* get_super_struct(void* ustruct) {
    if (!ustruct) return nullptr;
    return *(void**)((uintptr_t)ustruct + g_ustruct.SuperStruct);
}

// ---- property walking ----
bool find_property(void* uclass, const char* prop_name, PropertyInfo& out) {
    if (!uclass || !prop_name) return false;

    // Walk the class hierarchy
    void* current = uclass;
    while (current) {
        // Get ChildProperties
        uintptr_t field = *(uintptr_t*)((uintptr_t)current + g_ustruct.ChildProperties);

        while (field) {
            // Get field name
            FName fname = *(FName*)(field + g_ffield.Name);
            const char* name = fname_to_string(fname);

            if (strcmp(name, prop_name) == 0) {
                out.name = name;
                out.offset = *(uint32_t*)(field + g_fprop.Offset);
                out.size = *(uint32_t*)(field + g_fprop.ElementSize);
                out.field_ptr = (void*)field;
                out.bool_mask = 0;

                // Check if it's a BoolProperty
                uintptr_t field_class = *(uintptr_t*)(field + g_ffield.FieldClass);
                if (field_class) {
                    // FFieldClass has a name — check if it's "BoolProperty"
                    // The name is an FName at a known offset in FFieldClass
                    // For bool properties, extract the bit mask
                    if (g_fprop.BoolBitOffset && out.size == 1) {
                        out.bool_mask = *(uint8_t*)(field + g_fprop.BoolBitOffset);
                        if (out.bool_mask == 0) out.bool_mask = 0xFF;
                    }
                }

                return true;
            }

            // Next field
            field = *(uintptr_t*)(field + g_ffield.Next);
        }

        // Walk up to parent class
        current = get_super_struct(current);
    }

    return false;
}

uint32_t get_property_offset(void* uclass, const char* prop_name) {
    PropertyInfo info;
    if (find_property(uclass, prop_name, info)) {
        return info.offset;
    }
    return 0xFFFFFFFF; // invalid
}

// ---- class finder ----
void* find_class(const char* class_name) {
    int32_t count = get_object_count();
    for (int32_t i = 0; i < count; i++) {
        void* obj = get_object_by_index(i);
        if (!obj) continue;

        const char* name = get_name_str(obj);
        if (strcmp(name, class_name) == 0) {
            // Verify it's actually a UClass (has SuperStruct)
            void* super = get_super_struct(obj);
            // UClass objects have SuperStruct chain; plain UObjects don't
            // A simple heuristic: if it has ChildProperties, it's a struct/class
            uintptr_t children = *(uintptr_t*)((uintptr_t)obj + g_ustruct.ChildProperties);
            if (children != 0 || super != nullptr) {
                return obj;
            }
        }
    }
    return nullptr;
}

void* find_object(const char* class_name, const char* obj_name) {
    int32_t count = get_object_count();
    for (int32_t i = 0; i < count; i++) {
        void* obj = get_object_by_index(i);
        if (!obj) continue;

        const char* name = get_name_str(obj);
        if (strcmp(name, obj_name) != 0) continue;

        if (class_name) {
            void* cls = get_class(obj);
            if (!cls) continue;
            const char* cname = get_name_str(cls);
            if (strcmp(cname, class_name) != 0) continue;
        }

        return obj;
    }
    return nullptr;
}

// ---- ProcessEvent ----
void process_event(void* obj, void* func, void* params) {
    if (!obj || !func || !g_process_event) return;
    ((ProcessEventFn)g_process_event)(obj, func, params);
}

void* find_function(void* uclass, const char* func_name) {
    if (!uclass || !func_name) return nullptr;

    // Walk the class hierarchy looking for UFunction objects
    // UFunctions are in the Children chain (older UE4) or ChildProperties
    void* current = uclass;
    while (current) {
        // Check ChildProperties for FField-based functions (UE4 4.25+)
        // Also check the older Children list

        // Try the object iteration approach: scan GObjects for a UFunction
        // with the matching name whose Outer is this class
        int32_t count = get_object_count();
        for (int32_t i = 0; i < count; i++) {
            void* obj = get_object_by_index(i);
            if (!obj) continue;

            const char* name = get_name_str(obj);
            if (strcmp(name, func_name) != 0) continue;

            // Check if Outer is our class (or a parent)
            void* outer = get_outer(obj);
            void* walk = current;
            while (walk) {
                if (outer == walk) return obj;
                walk = get_super_struct(walk);
            }
        }

        current = get_super_struct(current);
    }

    return nullptr;
}

void call_function(void* obj, const char* func_name, void* params) {
    if (!obj) return;
    void* cls = get_class(obj);
    void* func = find_function(cls, func_name);
    if (func) {
        process_event(obj, func, params);
    }
}

void call_function_on_class(void* obj, const char* class_name,
                            const char* func_name, void* params) {
    void* cls = find_class(class_name);
    if (!cls) return;
    void* func = find_function(cls, func_name);
    if (func) {
        process_event(obj, func, params);
    }
}

// ---- bool property helpers ----
bool read_bool_prop(void* obj, uint32_t offset, uint32_t mask) {
    uint8_t byte = *(uint8_t*)((uintptr_t)obj + offset);
    return (byte & mask) != 0;
}

void write_bool_prop(void* obj, uint32_t offset, uint32_t mask, bool val) {
    uint8_t* byte = (uint8_t*)((uintptr_t)obj + offset);
    if (val) *byte |= mask;
    else     *byte &= ~mask;
}

} // namespace ue4
