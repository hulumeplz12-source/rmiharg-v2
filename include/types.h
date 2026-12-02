// language: C++, file: types.h, target: PS4 (Orbis) x86-64, FreeBSD
// PS4 / UE4 base types for Fortnite SPRX mod menu
#pragma once

#include <stdint.h>
#include <stddef.h>

// ---- PS4 kernel types ----
typedef unsigned int SceKernelModule;
typedef uint64_t SceKernelEqueue;
typedef int ScePadHandle;

// ---- UE4 core types ----
struct FVector2D {
    float X, Y;
    FVector2D() : X(0), Y(0) {}
    FVector2D(float x, float y) : X(x), Y(y) {}
};

struct FVector {
    float X, Y, Z;
    FVector() : X(0), Y(0), Z(0) {}
    FVector(float x, float y, float z) : X(x), Y(y), Z(z) {}
    FVector operator+(const FVector& o) const { return {X+o.X, Y+o.Y, Z+o.Z}; }
    FVector operator-(const FVector& o) const { return {X-o.X, Y-o.Y, Z-o.Z}; }
    FVector operator*(float s) const { return {X*s, Y*s, Z*s}; }
    float Length() const;
    float DistTo(const FVector& o) const;
};

struct FRotator {
    float Pitch, Yaw, Roll;
    FRotator() : Pitch(0), Yaw(0), Roll(0) {}
    FRotator(float p, float y, float r) : Pitch(p), Yaw(y), Roll(r) {}
};

struct FQuat {
    float X, Y, Z, W;
};

struct FTransform {
    FQuat  Rotation;
    FVector Translation;
    float  pad0;
    FVector Scale3D;
    float  pad1;
};

struct FLinearColor {
    float R, G, B, A;
    FLinearColor() : R(0), G(0), B(0), A(1) {}
    FLinearColor(float r, float g, float b, float a=1.f) : R(r), G(g), B(b), A(a) {}
};

struct FHitResult {
    uint8_t data[0x100];

    FVector& impact_point() { return *(FVector*)(data + 0x5C); }
};

// ---- UE4 name ----
struct FName {
    int32_t ComparisonIndex;
    int32_t Number;
};

// ---- UE4 string ----
struct FString {
    wchar_t* Data;
    int32_t  Count;
    int32_t  Max;
};

// ---- UE4 array ----
template<typename T>
struct TArray {
    T*      Data;
    int32_t Count;
    int32_t Max;

    T& operator[](int i) { return Data[i]; }
    const T& operator[](int i) const { return Data[i]; }
};

// ---- Pad state (SCE) ----
struct ScePadData {
    uint32_t buttons;
    uint8_t  lx, ly, rx, ry;
    uint8_t  l2, r2;
    uint8_t  pad[2];
    float    accelX, accelY, accelZ;
    float    gyroX, gyroY, gyroZ;
    // touchpad etc omitted for brevity
    uint8_t  reserved[32];
};

// PS4 controller buttons
enum PadButtons : uint32_t {
    PAD_L3        = 0x0002,
    PAD_R3        = 0x0004,
    PAD_OPTIONS   = 0x0008,
    PAD_UP        = 0x0010,
    PAD_RIGHT     = 0x0020,
    PAD_DOWN      = 0x0040,
    PAD_LEFT      = 0x0080,
    PAD_L2        = 0x0100,
    PAD_R2        = 0x0200,
    PAD_L1        = 0x0400,
    PAD_R1        = 0x0800,
    PAD_TRIANGLE  = 0x1000,
    PAD_CIRCLE    = 0x2000,
    PAD_CROSS     = 0x4000,
    PAD_SQUARE    = 0x8000,
    PAD_TOUCHPAD  = 0x100000,
};
