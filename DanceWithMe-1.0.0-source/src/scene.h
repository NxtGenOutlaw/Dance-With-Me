#pragma once
// The game's own two-person scenes. When Jason and Lucia dance close, the game runs one with the roles "player" and
// "buddy"; its number stands in the dance task. This finds out which scene that is, and starts the same one with others.
// The scripts' own calls do the work, reached by address, so build 1.0.2.1 only: every address is compared first.
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include "main.h"
#include "natives.h"
namespace scene {
using Id = uint64_t;
constexpr uint32_t PLAYER_ROLE = 0x6F0783F5, BUDDY_ROLE = 0x2C9C4E99;  // joaat "player", "buddy"
struct Code { uint32_t at; uint8_t bytes[16]; };
enum Fn { RECORD, HOLD, VALID, FLAG, LOADED, PLACE, MAKE, DROP, MIND, MARKS, SET, LEAD, GIVE, LOCK, UNLOCK, FNS };
constexpr Code CODE[FNS] = {
    {0x526E340, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x86, 0x8F, 0x1C, 0xFB, 0x48, 0x85, 0xC0, 0x74, 0x1E, 0x48}},  // RECORD: person -> their record
    {0x11E2F10, {0x56, 0x48, 0x83, 0xEC, 0x20, 0x49, 0x89, 0xD0, 0x48, 0x89, 0xCE, 0x49, 0xC1, 0xE8, 0x20, 0xE8}},  // HOLD: scene number -> what the calls below take
    {0x4DA3550, {0xE9, 0x0B, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},  // VALID: is there such a scene
    {0x522670, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x08, 0x00, 0x0F, 0x84, 0xB2}},  // FLAG: one of its settings
    {0x4BFD8A0, {0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8D, 0x74, 0x24, 0x28, 0x48, 0x89, 0xCA, 0x48, 0x89, 0xF1}},  // LOADED
    {0x4BFF300, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x68, 0x4C, 0x8D, 0x74, 0x24, 0x28, 0x48, 0x89}},  // PLACE: put it somewhere
    {0x2843500, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0x49, 0x89}},  // MAKE: as the dance itself does it: create, give the roles, start, and keep
    {0x28426C0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x8B, 0x11, 0x44, 0x8B, 0x41, 0x04, 0x48, 0x8D, 0x7C, 0x24}},  // DROP: stop keeping it
    {0x4E6EA40, {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00, 0x75, 0x3A, 0x81, 0xE1}},  // MIND: number -> what they have in mind
    {0x4E6E9F0, {0x48, 0x8D, 0x41, 0x40, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},  // MARKS: the list of marks in it
    {0x264AC0, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x68}},  // SET: write a yes/no mark, kept for so many turns
    {0x4AC2DA0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0x48, 0x8B, 0x0D, 0xB8, 0x38, 0x09, 0x06}},  // LEAD: a new task "lead this pair dance" after the example of another one
    {0x1A5F680, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x78}},  // GIVE: give a task to someone
    {0x4B40, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x69, 0x1C, 0x48}},  // LOCK: one at a time, as every script call does
    {0x4D9DAB0, {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF}},  // UNLOCK: and done
};
inline uint8_t* g_game;
template <class F> F* call(Fn f) { return reinterpret_cast<F*>(g_game + CODE[f].at); }
inline bool copyFrom(const void* from, void* to, size_t n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), from, to, n, &got) && got == n; }
inline int fits(void* image, size_t size) {  // -1: all right; else the first one that differs
    if (!image || size < 0xB000000) return FNS;
    for (int i = 0; i < FNS; i++) if (memcmp(static_cast<uint8_t*>(image) + CODE[i].at, CODE[i].bytes, sizeof CODE[i].bytes)) return i;
    g_game = static_cast<uint8_t*>(image);
    return -1;
}
struct alignas(16) Hold { uint64_t v[4]{}; explicit Hold(Id id) { call<void*(void*, Id)>(HOLD)(v, id); } };
inline bool valid(Id id) { return static_cast<uint32_t>(id) && call<bool(uint32_t)>(VALID)(static_cast<uint32_t>(id)); }

// Made as the dance itself makes it, without a script's object that the game may clean up at any moment.
// Stays until drop().
inline Id make(uint32_t name, const Ped& player, const Ped& buddy) {
    alignas(16) Ped a = player, b = buddy;
    uint8_t* const one = call<uint8_t*(Ped*)>(RECORD)(&a); uint8_t* const two = call<uint8_t*(Ped*)>(RECORD)(&b);
    if (!one || !two) return 0;
    Id id = 0;
    call<bool(Id*, const void*, const uint32_t*, uint8_t*, uint8_t*)>(MAKE)(&id, &name, &name, one, two);  // the second one only has to be there
    return id;
}
inline void drop(Id id) { if (id) call<void(Id*)>(DROP)(&id); }
inline bool loaded(Id id) { return valid(id) && call<bool(Id)>(LOADED)(id); }
struct Place { float x, y, z, heading; };
inline void place(Id id, const Place& p) {
    alignas(16) float pos[4]{p.x, p.y, p.z, 0}, rot[4]{0, 0, p.heading, 0};
    if (valid(id)) call<void(Id, const float*, const float*, int)>(PLACE)(id, pos, rot, 2);
}
inline void asTheGameDoes(Id id) { if (valid(id)) { Hold h(id); call<void(void*, uint32_t, uint8_t)>(FLAG)(h.v, 0x29, 1); } }
// The game's own list of pair dances: groups > dances (0x38 bytes) > scenes (0x2C bytes, the scene's name first)
struct Found { const uint8_t* dance; const uint8_t* row; uint8_t variant; int slot, matches, rows; uint32_t name[100]; uint8_t kind[100]; } g_found;  // kind: slot * 10 + variant
inline bool find(uint32_t name) {
    g_found = {};
    uint32_t groups = 0; const uint8_t* list = nullptr;
    if (!copyFrom(g_game + 0x78B064C, &groups, 4) || !copyFrom(g_game + 0x78B0650, &list, 8) || !list || groups > 500) return false;
    for (uint32_t i = 0; i < groups; i++) {
        const uint8_t* slots[4];
        if (!copyFrom(list + i * 0x20, slots, sizeof slots)) return false;
        for (int slot = 1; slot < 4; slot++) {
            struct { uint32_t x, count; const uint8_t* first; } dances;
            if (!slots[slot] || !copyFrom(slots[slot], &dances, sizeof dances) || dances.count > 500) continue;
            for (uint32_t k = 0; k < dances.count; k++) {
                const uint8_t* const dance = dances.first + k * 0x38;
                for (uint8_t variant = 0; variant < 2; variant++) {
                    uint32_t count = 0; const uint8_t* rows = nullptr;
                    if (!copyFrom(dance + (variant ? 0x24 : 0x14), &count, 4) || !copyFrom(dance + (variant ? 0x28 : 0x18), &rows, 8) || count > 500) continue;
                    for (uint32_t n = 0; n < count; n++) {
                        uint32_t scene = 0;
                        if (!copyFrom(rows + n * 0x2C, &scene, 4)) break;
                        if (g_found.rows < 100) g_found.name[g_found.rows] = scene, g_found.kind[g_found.rows] = static_cast<uint8_t>(slot * 10 + variant);
                        g_found.rows++;
                        if (scene != name) continue;
                        if (!g_found.matches++ || (slot == 3 && g_found.slot != 3)) g_found.dance = dance, g_found.row = rows + n * 0x2C, g_found.variant = variant, g_found.slot = slot;
                    }
                }
            }
        }
    }
    return g_found.matches > 0;
}
// You get the task the game gives you with Jason or Lucia (459). It brings the partner in (460), waits for both to be in
// place, keeps the dance going and cleans up. Without it the scene ends by itself soon after both are in it.
// Its button is left out, so whether you still want to dance is only what mark() says.
inline bool lead(Id id, uint32_t name, const Ped& me, const Ped& partner) {
    alignas(16) Ped who = me, other = partner;
    uint8_t* const one = call<uint8_t*(Ped*)>(RECORD)(&who); uint8_t* const two = call<uint8_t*(Ped*)>(RECORD)(&other);
    if (!one || !two || !loaded(id) || !find(name)) return false;
    struct Example { uint8_t task[0x100]; const uint8_t *dance, *row; uint8_t *player, *buddy; Id scene; uint16_t button; uint8_t kind, x, variant; };
    static_assert(offsetof(Example, scene) == 0x120 && offsetof(Example, button) == 0x128 && offsetof(Example, variant) == 0x12C);
    alignas(16) Example like{};
    like.dance = g_found.dance; like.row = g_found.row; like.player = one; like.buddy = two; like.scene = id; like.variant = g_found.variant;
    void* const lock = g_game + 0xAAD44E0;
    call<void(void*)>(LOCK)(lock);
    void* const task = call<void*(void*)>(LEAD)(&like);
    if (task) call<void*(Ped*, void*, uint32_t, float, uint32_t, bool, bool, bool, bool)>(GIVE)(&who, task, 0x2E, 0.f, 0, false, false, false, false);
    call<void(void*)>(UNLOCK)(lock);
    return task != nullptr;
}
inline void* marks(const Ped& p) {
    alignas(16) Ped who = p;
    uint8_t* const record = call<uint8_t*(Ped*)>(RECORD)(&who);
    void* const mind = record ? call<void*(uint32_t)>(MIND)(*reinterpret_cast<uint32_t*>(record + 0x9C)) : nullptr;
    return mind ? call<void*(void*)>(MARKS)(mind) : nullptr;
}
// "I still want to dance", on the list the dance itself reads. The scripts' own function writes to another list.
// A yes stays until the no: when it lasted two turns only, one late turn of ours ended the dance.
inline void want(const Ped& p, bool yes) {
    const uint8_t value = yes;
    if (void* const m = marks(p)) call<void(void*, uint64_t, const uint8_t*, uint16_t)>(SET)(m, 0x1318B545, &value, yes ? 0x8000 : 2);
}
inline bool leading(const Ped& p) { return TASK::GET_IS_TASK_ACTIVE(p, 459); }
// X while close: with Jason the game puts this on you for one second, and the scene goes to one of its flourishes
inline void flourish(const Ped& p, bool on) {
    const uint8_t value = on;
    if (void* const m = marks(p)) call<void(void*, uint64_t, const uint8_t*, uint16_t)>(SET)(m, 0xF81DE2F0, &value, on ? 0x8000 : 2);
}
struct Calls {
    decltype(&make) make; decltype(&drop) drop; decltype(&loaded) loaded; decltype(&place) place; decltype(&asTheGameDoes) asTheGameDoes;
    decltype(&lead) lead; decltype(&want) want; decltype(&leading) leading; decltype(&flourish) flourish;
};
inline Calls g{&make, &drop, &loaded, &place, &asTheGameDoes, &lead, &want, &leading, &flourish};
}  // namespace scene
