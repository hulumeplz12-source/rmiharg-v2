// language: C++, file: ue4.h, target: PS4, game: Fortnite 43.10 (CUSA07669)
// UE4 engine interface — runtime-resolved reflection system
#pragma once

#include "types.h"
#include <string.h>
#include <stddef.h>

namespace ue4 {

// ---- engine globals (resolved via pattern scan at startup) ----
extern uintptr_t g_process_event;   // ProcessEvent function address (eboot base + offset)
extern uintptr_t g_fname_pool;      // FNamePool base address
extern uintptr_t g_objects;         // GObjects (TUObjectArray) base address
extern uintptr_t g_eboot_base;      // eboot.bin base address

// ---- UObject field offsets (runtime-resolved via reflection scan) ----
// Known constants from binary analysis:
//   UStruct::SuperStruct always at 0x40
//   FField::Class always at 0x8
// Everything else discovered at runtime
struct UObjectLayout {
    uint32_t ClassPrivate;      // UObject -> UClass*
    uint32_t NamePrivate;       // UObject -> FName
    uint32_t OuterPrivate;      // UObject -> UObject*
    uint32_t FlagsPrivate;      // UObject -> EObjectFlags
    uint32_t InternalIndex;     // UObject -> int32
};

struct UStructLayout {
    uint32_t SuperStruct;       // = 0x40 (hardcoded)
    uint32_t ChildProperties;   // UStruct -> FField* (runtime)
    uint32_t PropertiesSize;    // UStruct -> int32 (runtime)
};

struct FFieldLayout {
    uint32_t FieldClass;        // = 0x8 (hardcoded)
    uint32_t Next;              // FField -> FField* (runtime)
    uint32_t Name;              // FField -> FName (runtime)
};

struct FPropertyLayout {
    uint32_t ElementSize;       // FProperty -> int32 (runtime)
    uint32_t Offset;            // FProperty -> int32 (Offset_Internal, runtime)
    uint32_t BoolBitOffset;     // BoolProperty -> bit mask info (runtime)
};

extern UObjectLayout   g_uobj;
extern UStructLayout   g_ustruct;
extern FFieldLayout    g_ffield;
extern FPropertyLayout g_fprop;

// ---- compatibility layout (maps old field names to the layout structs above) ----
struct LayoutCompat {
    uint32_t class_offset;              // UObject -> UClass*
    uint32_t name_offset;               // UObject -> FName (int index)
    uint32_t outer_offset;              // UObject -> UObject*
    uint32_t child_properties_offset;   // UStruct -> FField* chain
    uint32_t field_name_offset;         // FField -> FName
    uint32_t field_next_offset;         // FField -> FField*
    uint32_t prop_offset_offset;        // FProperty -> Offset_Internal
    uint32_t elem_size_offset;          // FProperty -> ElementSize
};
extern LayoutCompat g_layout;

// ---- init ----
bool init_engine();             // pattern scan + reflection resolve
bool verify_game_build();       // check CUSA07669 43.10

// ---- FName ----
const char* fname_to_string(FName name);
FName       string_to_fname(const char* str);

// convenience: fname_to_string into a buffer (old-style 3-arg call)
inline void fname_to_string(int name_index, char* buf, size_t buf_size) {
    FName fn;
    fn.ComparisonIndex = name_index;
    fn.Number = 0;
    const char* s = fname_to_string(fn);
    if (s && buf_size > 0) {
        size_t len = strlen(s);
        if (len >= buf_size) len = buf_size - 1;
        memcpy(buf, s, len);
        buf[len] = '\0';
    } else if (buf_size > 0) {
        buf[0] = '\0';
    }
}

// ---- GObjects ----
void*  get_object_by_index(int32_t index);
int32_t get_object_count();

// ---- object helpers ----
void*       get_class(void* obj);
FName       get_name(void* obj);
const char* get_name_str(void* obj);
void*       get_outer(void* obj);
void*       get_super_struct(void* ustruct);

// ---- class finder ----
void* find_class(const char* class_name);
void* find_object(const char* class_name, const char* obj_name);

// ---- property walking ----
struct PropertyInfo {
    const char* name;
    uint32_t    offset;
    uint32_t    size;
    uint32_t    bool_mask;      // nonzero for BoolProperty
    void*       field_ptr;      // raw FField*
};

bool find_property(void* uclass, const char* prop_name, PropertyInfo& out);
uint32_t get_property_offset(void* uclass, const char* prop_name);

// convenience: find_property by class name string — returns PropertyInfo (offset=0 on failure)
inline PropertyInfo find_property(const char* class_name, const char* prop_name) {
    PropertyInfo info = {};
    void* cls = find_class(class_name);
    if (cls) find_property(cls, prop_name, info);
    return info;
}

// ---- ProcessEvent ----
typedef void (*ProcessEventFn)(void* obj, void* func, void* params);
void process_event(void* obj, void* func, void* params);
void* find_function(void* uclass, const char* func_name);

// convenience: find_function by class name string
inline void* find_function(const char* class_name, const char* func_name) {
    void* cls = find_class(class_name);
    if (!cls) return nullptr;
    return find_function(cls, func_name);
}

// ---- UE4 function call helpers ----
void call_function(void* obj, const char* func_name, void* params = nullptr);
void call_function_on_class(void* obj, const char* class_name,
                            const char* func_name, void* params = nullptr);

// ---- read/write property ----
template<typename T>
T read_prop(void* obj, uint32_t offset) {
    return *reinterpret_cast<T*>((uintptr_t)obj + offset);
}

template<typename T>
void write_prop(void* obj, uint32_t offset, const T& val) {
    *reinterpret_cast<T*>((uintptr_t)obj + offset) = val;
}

bool read_bool_prop(void* obj, uint32_t offset, uint32_t mask);
void write_bool_prop(void* obj, uint32_t offset, uint32_t mask, bool val);

} // namespace ue4
