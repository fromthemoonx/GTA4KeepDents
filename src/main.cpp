// GTA4KeepDents - keeps the dents on cars when the game's graphics device is reset, as alt-tab does in fullscreen.
// Target: GTA IV 1.0.8.0 and The Complete Edition 1.2.0.x (32-bit .asi plugin).
// Versions 1.0.4.0 and 1.0.7.0 do not lose the dents: Windows restores that kind of texture by itself.
// SPDX-License-Identifier: GPL-3.0-only
//
// The game keeps dents in 16 textures, one per dented car. When the device is lost it takes them from their cars and
// deletes them, and after the reset it makes blank ones. This plugin copies each texture whenever the game has written
// to it. After the reset it gives the cars their textures back and fills them from the copies.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <share.h>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------- log

std::string g_basePath; // full path of this plugin, without the extension

void Log(const char* format, ...)
{
    static FILE* file = nullptr;
    if (!file && !(file = _fsopen((g_basePath + ".log").c_str(), "w", _SH_DENYWR))) // readable while the game runs
        return;
    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fflush(file);
}

// ---------------------------------------------------------------- code search and patching

// Finds every place in the executable's code that matches, "?" being any byte.
std::vector<uint8_t*> FindPattern(uint8_t* base, const char* pattern)
{
    std::vector<int> bytes;
    for (const char* p = pattern; *p;)
    {
        if (*p == ' ') { ++p; continue; }
        if (*p == '?') { bytes.push_back(-1); ++p; continue; }
        char* end;
        bytes.push_back(static_cast<int>(strtoul(p, &end, 16)));
        p = end;
    }

    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto text = IMAGE_FIRST_SECTION(nt);
    uint8_t* begin = base + text->VirtualAddress;
    uint8_t* last = begin + text->Misc.VirtualSize - bytes.size();

    std::vector<uint8_t*> found;
    for (uint8_t* at = begin; at <= last; ++at)
    {
        size_t i = 0;
        while (i < bytes.size() && (bytes[i] < 0 || at[i] == bytes[i]))
            ++i;
        if (i == bytes.size())
            found.push_back(at);
    }
    return found;
}

template <typename T>
T Read(const void* where)
{
    T value;
    memcpy(&value, where, sizeof(T));
    return value;
}

uint8_t* JumpTarget(uint8_t* jump) { return jump + 5 + Read<int32_t>(jump + 1); }

void Patch(uint8_t* where, const void* bytes, size_t size)
{
    DWORD old;
    VirtualProtect(where, size, PAGE_EXECUTE_READWRITE, &old);
    memcpy(where, bytes, size);
    VirtualProtect(where, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), where, size);
}

int32_t Distance(const uint8_t* call, const void* target)
{
    return static_cast<int32_t>(reinterpret_cast<uintptr_t>(target) - reinterpret_cast<uintptr_t>(call) - 5);
}

// ---------------------------------------------------------------- game structures

constexpr int kSlots = 16;
constexpr size_t kBytes = 128 * 128 * sizeof(float);

struct Texture
{
    void** functions;
};

struct TextureLock
{
    int level;
    void* bits;
    int more[6];
};

struct Deformation;

struct Slot
{
    Deformation* owner; // null: free
    int priority;       // -1: free
    Texture* texture;
    void* bits; // where the game last wrote
    TextureLock lock;
};
static_assert(sizeof(Slot) == 0x30);

// The part of a paint shader that shows the dents
struct Shader
{
    uint8_t other[0xCD];
    bool dented;
    uint8_t other2[6];
    Texture* dents;
};
static_assert(offsetof(Shader, dents) == 0xD4);

struct Drawable
{
    void* other;
    Shader* shader;
};

struct Vehicle
{
    uint8_t other[0x34];
    Drawable* drawable;
};

struct Deformation
{
    uint8_t impacts[0x80];
    Vehicle* vehicle;
    int slot; // -1: none
};
static_assert(offsetof(Deformation, slot) == 0x84);

using Callback = void(__cdecl*)();
using LockTexture = bool(__thiscall*)(Texture*, int layer, int level, TextureLock*, int flags);
using UnlockTexture = void(__thiscall*)(Texture*, TextureLock*);
using ReleaseSlot = void(__thiscall*)(Deformation*);

Slot* g_slots;
Callback g_onLost, g_onReset;
ReleaseSlot g_releaseSlot;

// ---------------------------------------------------------------- the copies

uint8_t g_copies[kSlots][kBytes];

struct Kept
{
    Deformation* owner; // null: nothing to give back
    int priority;
    bool dented;
} g_kept[kSlots];

Shader* ShaderOf(const Deformation* deformation)
{
    Vehicle* vehicle = deformation->vehicle;
    return vehicle && vehicle->drawable ? vehicle->drawable->shader : nullptr;
}

bool Lock(Slot& slot)
{
    auto lock = reinterpret_cast<LockTexture>(slot.texture->functions[0x4C / 4]);
    slot.lock.bits = nullptr;
    return lock(slot.texture, 0, 0, &slot.lock, 3) && slot.lock.bits;
}

void Unlock(Slot& slot)
{
    reinterpret_cast<UnlockTexture>(slot.texture->functions[0x50 / 4])(slot.texture, &slot.lock);
}

// Replaces the game's own unlock, which comes right after it has written to a slot.
void __stdcall OnUnlock(Slot* slot)
{
    // Another mod can move the slots and add more of them. It then keeps the dents itself, so those are not copied.
    auto offset = reinterpret_cast<uintptr_t>(slot) - reinterpret_cast<uintptr_t>(g_slots);
    if (slot->bits && offset < kSlots * sizeof(Slot))
        memcpy(g_copies[offset / sizeof(Slot)], slot->bits, kBytes);
    Unlock(*slot);
}

bool g_lost;

void __cdecl OnDeviceLost()
{
    g_lost = true;
    // The cars are remembered until they get their dents back, even if the device is lost again before that.
    for (int i = 0; i < kSlots; ++i)
        if (Deformation* owner = g_slots[i].owner)
        {
            Shader* shader = ShaderOf(owner);
            g_kept[i] = { owner, g_slots[i].priority, shader && shader->dented };
        }
    g_onLost();
}

void __cdecl OnDeviceReset()
{
    // The game registers this again on every reset, which moves it to the end of the list being run. The first time, that
    // makes it run twice, and the second run would replace the restored textures with blank ones.
    if (!g_lost)
        return;
    g_lost = false;
    g_onReset();

    int kept = 0, restored = 0;
    for (int i = 0; i < kSlots; ++i)
    {
        Deformation* owner = g_kept[i].owner;
        Slot& slot = g_slots[i];
        if (!owner || slot.owner == owner) // nothing to give back, or the car never lost its slot
            continue;
        ++kept;
        Shader* shader = ShaderOf(owner);
        if (!shader || owner->slot != -1 || slot.owner || !slot.texture)
            continue;
        if (!Lock(slot))
            continue;
        slot.bits = slot.lock.bits;
        memcpy(slot.bits, g_copies[i], kBytes);
        Unlock(slot);

        slot.owner = owner;
        slot.priority = g_kept[i].priority;
        owner->slot = i;
        shader->dents = slot.texture;
        shader->dented = g_kept[i].dented;
        ++restored;
    }
    memset(g_kept, 0, sizeof(g_kept));
    if (kept)
        Log("Device reset: dents kept on %d of %d cars", restored, kept);
}

// Runs when a car is deleted.
void __fastcall OnReleaseSlot(Deformation* deformation)
{
    for (Kept& kept : g_kept)
        if (kept.owner == deformation)
            kept.owner = nullptr;
    g_releaseSlot(deformation);
}

// ---------------------------------------------------------------- install

bool Install(uint8_t* game)
{
    // Everything is found before anything is changed, so an unknown game version is left as it is.
    auto unlocks = FindPattern(game, "05 ? ? ? ? 83 C0 10 8B 48 F8 50 8B 11 FF 52 50");
    auto callbacks = FindPattern(game, "6A 00 6A 00 68 ? ? ? ? 6A 00 8D 4C 24 2C E8 ? ? ? ? 6A 00 6A 00 68 ? ? ? ? 6A 00");
    size_t unlockSize = 12, lostAt = 5, resetAt = 25;
    if (unlocks.empty()) // 1.0.8.0
    {
        unlocks = FindPattern(game, "05 ? ? ? ? 8B 48 08 8B 11 83 C0 10 50 8B 42 50 FF D0");
        callbacks = FindPattern(game, "53 53 68 ? ? ? ? 53 8D 4C 24 30 E8 ? ? ? ? 53 53 68 ? ? ? ? BE ? ? ? ? 53");
        unlockSize = 14, lostAt = 3, resetAt = 20;
    }
    auto release = FindPattern(game, "83 B9 80 00 00 00 00 74 ? 8B 81 84 00 00 00 83 F8 FF 74 ? 8D 04 40 C1 E0 04 05");

    std::vector<uint8_t*> releaseCalls;
    if (release.size() == 1)
        for (uint8_t* at : FindPattern(game, "E8 ? ? ? ?"))
            if (JumpTarget(at) == release[0])
                releaseCalls.push_back(at);

    Log("Found: unlocks %zu, callbacks %zu, release %zu/%zu", unlocks.size(), callbacks.size(), release.size(), releaseCalls.size());
    if (unlocks.size() != 4 || callbacks.size() != 1 || releaseCalls.size() != 1)
        return false;

    g_slots = Read<Slot*>(release[0] + 27);
    for (uint8_t* at : unlocks)
        if (Read<Slot*>(at + 1) != g_slots)
            return false;

    uint8_t* lost = callbacks[0] + lostAt;
    uint8_t* reset = callbacks[0] + resetAt;
    g_onLost = Read<Callback>(lost);
    g_onReset = Read<Callback>(reset);
    g_releaseSlot = reinterpret_cast<ReleaseSlot>(release[0]);

    for (uint8_t* at : unlocks)
    {
        // eax holds the slot here: push eax, call OnUnlock, nop
        uint8_t code[14] = { 0x50, 0xE8, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
        int32_t distance = Distance(at + 6, &OnUnlock);
        memcpy(code + 2, &distance, 4);
        Patch(at + 5, code, unlockSize);
    }
    int32_t distance = Distance(releaseCalls[0], &OnReleaseSlot);
    Patch(releaseCalls[0] + 1, &distance, 4);
    Callback newLost = &OnDeviceLost, newReset = &OnDeviceReset;
    Patch(lost, &newLost, 4);
    Patch(reset, &newReset, 4);
    return true;
}

} // namespace

#ifndef TEST
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, void*)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(module);
        char path[MAX_PATH] = {};
        GetModuleFileNameA(module, path, MAX_PATH);
        g_basePath = path;
        g_basePath.resize(g_basePath.find_last_of('.'));

        Log(Install(reinterpret_cast<uint8_t*>(GetModuleHandleA(nullptr))) ? "Ready"
                                                                           : "This game version is not supported: the plugin stays off");
    }
    return TRUE;
}
#endif
