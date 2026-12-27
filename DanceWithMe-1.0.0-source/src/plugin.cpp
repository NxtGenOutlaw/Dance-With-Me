// Dance With Me: ask people in a club to dance (story mode, GTA VI 1.0.2.1), by nxtgenoutlaw.
//
// Hold LT on someone in a club and press Y: they say yes or no. After a yes they follow you, do their own dance in front of you while
// you hold RT, and dance close with you when you push the left stick too: the scene the game keeps for Jason and Lucia at Jack of
// Hearts. X there is a special move, A a greeting or a kind word, and LT with B ends it. Notes go to the log as [DanceWithMe].
#include <windows.h>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "natives.h"
#include "kerosene_addon.h"
#include "clubs.h"
#include "scene.h"
#include "look.h"
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

#define MOD_ID "nxtgenoutlaw.dancewithme"
#define MOD_NAME "Dance With Me"
#define MOD_VERSION "1.0.0"

namespace {
constexpr uint32_t DANCES[] = {0x24B4D1A8, 0x2D4B22B4, 0x77B9DB1C, 0x562CB17D, 0x34958448, 0x6BDDE801, 0x431C74E2, 0x7785B0CE, 0xBC467459, 0xB99AA242};
constexpr uint32_t USUAL = 0x7785B0CE;  // techno groove, for who wasn't dancing
constexpr float LOST = 15;

HMODULE g_module;
const KeroseneApiV1* g_kerosene;
std::atomic<bool> g_stop;    // Kerosene wants everything off
bool g_me_dancing, g_joined;
enum Doing { COMING, WALKING, READY, FRONT, DANCING, CLOSE_UP } g_doing;  // what the partner is at
ULONGLONG g_doingSince;
bool g_holdB;                // LT is held on the partner: B is for us, not for the game
bool g_pressedA, g_pressedB, g_pressedX, g_pressedY;
enum { HIDDEN, READY_, BUSY }; std::atomic<int> g_talk;  // our own GREET (A) in the close dance, where the game has none
Ped g_target;                // who LT is held on, and may be asked
std::atomic<bool> g_offer, g_end;   // the line DANCE (Y) shows; END DANCE (B), while LT is on your partner
// Someone in your group can't be greeted, so they are out of it while you hold LT on them (and just after, for the talk)
bool g_out, g_noTalk; ULONGLONG g_outAt, g_ltLast;
Ped g_partner;
uint32_t g_dance;          // what they danced when asked
// As Lucia and Jason dance at Jack of Hearts, recorded 27 December 2026. The game has one for each player: 836DA57A when you are Lucia
// (your partner is the taller one and ends up behind you), 9F4302D4 when you are Jason (you are, and end up behind them). You always
// have the lead and the role "player".
constexpr uint32_t THEY_TALLER = 0x836DA57A, YOU_TALLER = 0x9F4302D4;
constexpr float MIDDLE = 0.942f;  // from the floor to Lucia's middle, when it can't be measured
constexpr int HEAD = 0x5226;  // SKEL_HEAD
bool g_noTall, g_tall; Ped g_lead;  // the taller version didn't work: not again with this partner; it is the one now; who has the leading task: you
uint32_t g_which;  // the dance that is running
float g_midMe, g_midThem;        // how high their middle is above the floor: 0.94 Lucia, 1.03 Jason; 0 not known
float g_topMe, g_topThem;        // the highest their heads were while standing, heels and all
scene::Id g_scene; ULONGLONG g_sceneAt; bool g_started, g_in, g_failed; ULONGLONG g_leaving, g_inLast, g_firm, g_rtSince, g_flourish, g_facing, g_offSince; bool g_flourishing;
bool g_canRead;
ULONGLONG g_since;
KeroPadStateV1 g_pad;
// Keyboard and mouse: right button LT, left button RT, WASD the stick, and three keys the player can change
enum { K_ASK, K_END, K_FLOURISH, KEYS };
KeroHotkey g_hot[KEYS]; uint32_t g_hotKey[KEYS]; char g_keyName[KEYS][32];
std::atomic<bool> g_keys;    // they were used last, not the pad
char g_notice[160];

void logf(const char* format, ...) {
    char t[600] = "[DanceWithMe] ";
    va_list a; va_start(a, format); vsnprintf(t + 14, sizeof t - 14, format, a); va_end(a);
    logLine(t);
}
void say(const char* t) { snprintf(g_notice, sizeof g_notice, "%s", t); logf("%s", t); }
float apart(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
Vector3 at(const Ped& p) { return ENTITY::GET_ENTITY_COORDS(p, FALSE); }
bool here(const Ped& p) { return p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && !PED::IS_PED_DEAD_OR_DYING(p, TRUE); }
int club(const Ped& me) { const Vector3 v = at(me); return clubAt(INTERIOR::GET_INTERIOR_FROM_ENTITY(me), v.x, v.y, v.z); }
uint32_t danceOf(const Ped& p) { for (const uint32_t d : DANCES) if (PED::IS_PED_USING_SCENARIO_HASH(p, d)) return d; return 0; }
bool lookingAt(const Ped& p) {  // near the middle of the picture
    const Vector3 c = CAM::GET_GAMEPLAY_CAM_COORD(), v = at(p);
    const float turn = CAM::GET_GAMEPLAY_CAM_ROT(2).z, dx = v.x - c.x, dy = v.y - c.y, far_ = std::hypot(dx, dy);
    return far_ > 0.1f && (-std::sin(turn) * dx + std::cos(turn) * dy) / far_ > 0.88f;
}
bool mission() { VhFlow f{}; return getFlowState(&f) && f.running && !f.ticking && !f.busy; }

// The street's own people only: a story character or a scene's cast is never touched
bool stranger(const Ped& p, const Ped& me, const Entity& group) {
    if (p == me || !here(p) || !PED::IS_PED_HUMAN(p) || PED::IS_PED_A_PLAYER(p)) return false;
    const uint32_t kind = ENTITY::GET_ENTITY_POPULATION_TYPE(p);
    return kind >= 1 && kind <= 5 && !(group.valid() && PED::IS_PED_GROUP_MEMBER(p, group, FALSE));
}

// Kept from the game while they are ours. Never A (greeting), and never anything on RT
void keep(std::initializer_list<uint32_t> actions) { for (const uint32_t a : actions) PAD::DISABLE_CONTROL_ACTION(0, a, TRUE); }
constexpr uint32_t ENTER = 0xCEFD9220, LOCKON_Y = 0x09A92B8B, CONTEXT_Y = 0xD51B784F, LOCKON_NEG = 0x26A18F47, CONTEXT_B = 0x3B24C470, RELOAD = 0xE30CD707;

float around(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
void clearMe(const Ped& me) { if (g_flourishing && me.valid()) { scene::g.flourish(me, false); if (g_lead.valid() && ENTITY::DOES_ENTITY_EXIST(g_lead)) scene::g.flourish(g_lead, false); } g_flourishing = false; g_flourish = 0; if (g_started && g_lead.valid() && ENTITY::DOES_ENTITY_EXIST(g_lead)) scene::g.want(g_lead, false); if (g_me_dancing && me.valid()) TASK::CLEAR_PED_TASKS(me, TRUE, FALSE); g_me_dancing = false; scene::g.drop(g_scene); g_scene = 0; g_started = g_in = false; g_leaving = 0; }
// The dance stands where your partner stands, on the floor, turned to you: so did both recordings
void place(const Ped& me, const Ped& p) {
    const Vector3 a = at(me), b = at(p);
    scene::g.place(g_scene, {b.x, b.y, a.z - (g_midMe > 0 ? g_midMe : MIDDLE), std::atan2(b.x - a.x, a.y - b.y)});
}
// Heads are compared where they are in the world, so heels count. Someone bent over in a dance is taller a moment later
void measure(const Ped& me, const Ped& p) {
    const auto top = [](const Ped& who, float& best) {
        const float up = PED::GET_PED_BONE_COORDS(who, HEAD, Vector3{0, 0, 0}).z - at(who).z;
        if (up > 0.3f && up < 1.3f && up > best) best = up;
    };
    top(me, g_topMe); top(p, g_topThem);
    const auto middle = [](const Ped& who, float& mid) { const float h = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(who, FALSE); if (h > 0.88f && h < 1.10f) mid = h; };  // anything else is not standing on the floor
    middle(me, g_midMe); middle(p, g_midThem);
}
bool prepare(const Ped& me, const Ped& p) {
    const bool known = g_topMe > 0 && g_topThem > 0;
    const bool floor = g_midMe > 0 && g_midThem > 0;  // then it is their height from the floor
    g_tall = !g_noTall && known && g_topThem + (floor ? g_midThem : 0) < g_topMe + (floor ? g_midMe : 0);
    g_lead = me;
    g_which = g_tall ? YOU_TALLER : THEY_TALLER;
    logf("middles %.3f (you) and %.3f (they) above the floor", g_midMe, g_midThem);
    logf("heads %.2f (you) and %.2f (they) above the middle: you are the %s one", g_topMe, g_topThem, g_tall ? "tall" : "small");
    g_scene = scene::g.make(g_which, me, p); g_sceneAt = GetTickCount64(); g_started = false;
    if (!g_scene) { logf("the scene could not be made"); return false; }
    place(me, p);
    scene::g.asTheGameDoes(g_scene);
    logf("scene %08X made: number %llX, loaded %d, %.2f m apart", g_which, g_scene, scene::g.loaded(g_scene), apart(at(me), at(p)));
    return true;
}
bool begin_(const Ped& me, const Ped& p) {
    place(me, p);
    const bool sent = scene::g.lead(g_scene, g_which, me, p);
    g_started = g_me_dancing = true; g_sceneAt = GetTickCount64();
    logf("lead task given: %d, %.2f m apart, found %d times", sent, apart(at(me), at(p)), scene::g_found.matches);
    return sent;
}

// ---------- Greeting in the close dance ----------
// The game takes GREET away there, so the row and the talk are ours: you say something, they answer.
// What PLAY_PED_AMBIENT_SPEECH_NATIVE reads
struct alignas(16) Say {
    uint64_t unread = 0, text = 0;
    uint32_t line = 0, voice = 0;
    int variation = 0;
    uint32_t how = 0xF85DD899u;
    int a = 0, b = 4, c = 0;
    uint32_t listener[4] = {};
    uint8_t d = 2, pad1[3] = {}, e = 2, pad2[3] = {};
    uint8_t f = 2, g = 1, h = 1, i = 0;
    uint32_t j = 0, k = 0;
    uint8_t spare[48] = {};
};
static_assert(offsetof(Say, line) == 0x10 && offsetof(Say, how) == 0x1C && offsetof(Say, listener) == 0x2C && offsetof(Say, d) == 0x3C && offsetof(Say, f) == 0x44 && offsetof(Say, j) == 0x48, "as the game reads it");
// The game asks for a line by a joaat without its last three steps, and tells it back with them. This takes them off again
uint32_t unfinished(uint32_t h) {
    uint32_t inverse = 32769; for (int i = 0; i < 5; i++) inverse *= 2 - 32769 * inverse;
    h *= inverse;
    h ^= h >> 11 ^ h >> 22;
    uint32_t ninth = 9; for (int i = 0; i < 5; i++) ninth *= 2 - 9 * ninth;
    return h * ninth;
}
// First a hello, then something friendly each time, as when you greet people the game's way: written down while greeting
// people as Lucia in a club (27 December 2026). A line is a kind of thing to say: the voice has several ways to say most. Which kinds a voice has,
// it shows itself. Names found by trying words: 2D3D6519 GREET_GENERAL_FOLLOWUP, 9123729A GREET_FRIENDLY, 9C023ECA GENERIC_GREET, 697B520F THANKS_FRIENDLY
enum Kind { YOUR_HELLO, YOUR_MORE, THEIR_HELLO, THEIR_MORE, KINDS };
struct Line { uint32_t name; ULONGLONG used; bool silent; };
struct Lines { Line v[16]; int n; } g_lines[KINDS] = {
    {{{0x83B05CF7}, {0x3E989D58}, {0xE3F16587}, {0xA116AED4}, {0x9123729A}, {0x9C023ECA}}, 6},
    {{{0x2D3D6519}, {0xDC174C83}}, 2},
    {{{0x7AF48EE6}, {0x9123729A}, {0x9C023ECA}}, 3},
    {{{0x697B520F}, {0x970E4E47}}, 2}};
void remember(Kind k, uint32_t finished) {
    Lines& l = g_lines[k];
    const uint32_t line = unfinished(finished);
    for (int i = 0; i < l.n; i++) if (l.v[i].name == line) return;
    if (l.n < 16) l.v[l.n++] = {line, 0, false};
    static const char* const WHAT[] = {"your hello", "yours after that", "their hello", "theirs after that"};
    logf("heard, %s: %08X (%08X)", WHAT[k], line, finished);
}
// The one not said for longest, so nothing comes back while there is another; those never said yet in any order
Line* pick(Kind k) {
    Lines& l = g_lines[k];
    Line* best = nullptr; int same = 0;
    for (int i = 0; i < l.n; i++) {
        Line& x = l.v[i];
        if (x.silent) continue;
        if (!best || x.used < best->used) { best = &x; same = 1; }
        else if (x.used == best->used) { LARGE_INTEGER t; QueryPerformanceCounter(&t); if ((t.QuadPart / 7 + i) % ++same == 0) best = &x; }
    }
    return best;
}
// Someone's turn to speak. A voice may take a line and stay silent: then another is tried
struct Turn { Ped who; Kind kind; Line* line; ULONGLONG at; bool heard; int tries; } g_turn;
bool next(ULONGLONG now) {
    while (g_turn.tries++ < 5) {
        Line* const l = pick(g_turn.kind);
        if (!l) break;
        l->used = now;
        Say s; s.line = l->name;
        if (AUDIO::PLAY_PED_AMBIENT_SPEECH_NATIVE(g_turn.who, reinterpret_cast<Any>(&s))) { g_turn.line = l; g_turn.at = now; logf("%s: line %08X", g_turn.kind < THEIR_HELLO ? "you" : "they", s.line); return true; }
        if (g_turn.kind < THEIR_HELLO) l->silent = true;  // your voice stays the same, theirs doesn't
    }
    logf("%s: no line this voice has", g_turn.kind < THEIR_HELLO ? "you" : "they");
    g_turn = {};
    return false;
}
bool speak(const Ped& p, Kind k, ULONGLONG now) { g_turn = {}; g_turn.who = p; g_turn.kind = k; return next(now); }
void hush() { g_turn = {}; }
// True once they have finished, or have nothing to say
bool finished(ULONGLONG now) {
    if (!g_turn.line) return true;
    const bool on = AUDIO::IS_ANY_SPEECH_PLAYING(g_turn.who);
    if (on) g_turn.heard = true;
    if (g_turn.heard) return !on || now - g_turn.at > 7000;
    if (now - g_turn.at < 900) return false;
    logf("line %08X stays silent", g_turn.line->name);
    if (g_turn.kind < THEIR_HELLO) g_turn.line->silent = true;
    return !next(now);
}
Ped g_met; int g_times;      // whom you greeted last, and how many times
void greeted(const Ped& p) { if (!(p == g_met)) { g_met = p; g_times = 0; } g_times++; }
int g_who; ULONGLONG g_quiet; Ped g_lucia;  // 0 nobody talks, 1 you, 2 they; since when it is quiet
void talk(const Ped& me, bool may, ULONGLONG now) {
    const Ped p = g_partner;
    if (!(me == g_lucia)) { g_lucia = me; for (int k = YOUR_HELLO; k <= YOUR_MORE; k++) for (int i = 0; i < g_lines[k].n; i++) g_lines[k].v[i].silent = false; }  // another voice
    if (g_who && finished(now)) {
        if (!g_quiet) g_quiet = now;
        else if (now - g_quiet > (g_who == 1 ? 250u : 900u)) {
            g_quiet = 0; hush();
            g_who = g_who == 1 && speak(p, g_times > 1 ? THEIR_MORE : THEIR_HELLO, now) ? 2 : 0;
        }
    } else g_quiet = 0;
    g_talk = !may ? HIDDEN : g_who ? BUSY : READY_;
    if (may) keep({0xD9D0E1C0});  // jump
    if (!may || !g_pressedA || g_who) return;
    greeted(p);
    g_talk = BUSY; g_who = 1; g_quiet = 0;
    logf("A in the close dance: time %d", g_times);
    if (!speak(me, g_times > 1 ? YOUR_MORE : YOUR_HELLO, now) && g_times > 1) speak(me, YOUR_HELLO, now);
}
// A while LT is on someone, with the game's own GREET: what is said then
void listen(const Ped& other, ULONGLONG now) {
    static ULONGLONG until, looked, pressed;
    if (g_pressedA && other.valid() && now > pressed + 1000) { greeted(other); until = now + 9000; pressed = looked = now; return; }
    if (now > until || now - looked < 200) return;
    looked = now;
    const Ped me = PLAYER::PLAYER_PED_ID(), who = g_met;
    if (!here(me) || !here(who)) { until = 0; return; }
    for (int i = 0; i < 2; i++) if (const Ped& p = i ? who : me; AUDIO::IS_ANY_SPEECH_PLAYING(p)) if (const uint32_t line = static_cast<uint32_t>(AUDIO::_GET_LAST_PLAYED_SPEECH_FOR_PED(p))) {
        const uint32_t name = unfinished(line);
        bool known = false;  // a hello still being said when A is pressed again is no follow-up
        for (const Lines& l : g_lines) for (int n = 0; n < l.n; n++) known |= l.v[n].name == name;
        if (!known) remember(static_cast<Kind>((i ? THEIR_HELLO : YOUR_HELLO) + (g_times > 1)), line);
    }
}

void letGo(const char* why) {
    const Ped p = g_partner, me = PLAYER::PLAYER_PED_ID();
    g_partner = Ped{};
    clearMe(me);
    if (p.valid() && ENTITY::DOES_ENTITY_EXIST(p)) {
        if (g_joined && !g_out) PED::REMOVE_PED_FROM_GROUP(p);
        if (here(p)) {
            TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
            TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, g_dance, -1, FALSE, 0, ENTITY::GET_ENTITY_HEADING(p), FALSE);
        }
        logf("let go: %s", why);
    }
    g_joined = g_holdB = g_failed = g_out = false; g_end = false; g_talk = HIDDEN; g_who = 0; hush();
}

const char* const DOING[] = {"coming to you", "following you", "waiting beside you", "getting in front of you", "dancing beside you", "dancing close with you"};
void now_(Doing d) {
    if (d == g_doing) return;
    logf("they are now %s (were %s)", DOING[d], DOING[g_doing]);
    g_doing = d; g_doingSince = GetTickCount64();
}
// They walk with you, dance when you dance, and dance close when you push the stick while dancing
void accompany(const Ped& me, float d, ULONGLONG now) {
    const Ped p = g_partner;
    const ULONGLONG time = now - g_doingSince;
    const bool rt = g_pad.right_trigger > 0.4f, stick = std::hypot(g_pad.left_x, g_pad.left_y) > 0.4f;
    const auto free_ = [&] { TASK::CLEAR_PED_TASKS(p, TRUE, FALSE); };
    const auto follow = [&] {
        free_();
        TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p, me, Vector3{0.6f, -1.0f, 0}, 1.5f, -1, 1.2f, TRUE, FALSE, FALSE, FALSE, FALSE);
        now_(WALKING);
    };
    // Their own dance has a way out that may never come, for one when you stand in it: then it is cut off
    const auto stop = [&](ULONGLONG since) {
        if (!TASK::PED_HAS_USE_SCENARIO_TASK(p)) return true;
        if (now - since > 700 && now - g_firm > 700) { g_firm = now; logf("their own dance is cut off"); TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, TRUE, TRUE); TASK::TASK_TURN_PED_TO_FACE_ENTITY(p, me, -1, 0, 0, 0); }
        return false;
    };
    const auto wait = [&] { free_(); TASK::TASK_TURN_PED_TO_FACE_ENTITY(p, me, -1, 0, 0, 0); now_(READY); };
    const auto close = [&] { if (prepare(me, p)) { free_(); TASK::TASK_TURN_PED_TO_FACE_ENTITY(p, me, -1, 0, 0, 0); now_(CLOSE_UP); } else { g_failed = true; g_scene = 0; } };
    const auto giveUp = [&](const char* why) { logf("close dance given up: %s", why); if (g_in && g_out && now - g_outAt < 4000) { g_noTalk = true; logf("leaving the group ended it: not again in a close dance"); } else if (g_tall && (!g_in || now - g_sceneAt < 6000)) { g_noTall = true; logf("the version for the taller one is not tried again"); } say(g_in ? "It stopped by itself. Let go and try once more" : "It didn't start. Let go and try once more"); clearMe(me); g_failed = true; wait(); };
    if (!rt) { g_failed = false; g_rtSince = now; }
    const bool closer = rt && stick && d < 2.2f && g_canRead && !g_failed;
    // RT alone: their own dance, but in front of you and facing you
    constexpr float AHEAD = 0.95f;
    const Vector3 mine = at(me), theirs = at(p), spot = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me, Vector3{0, AHEAD, 0});
    const float off = apart(theirs, spot), facing = std::atan2(theirs.x - mine.x, mine.y - theirs.y);
    if (g_doing != CLOSE_UP) measure(me, p);
    switch (g_doing) {
    case COMING:
        if (d < 1.8f) wait(); else if (time > 6000) follow();
        break;
    case WALKING:
        if (d < 1.9f && ENTITY::GET_ENTITY_SPEED(me) < 0.3f && time > 700) wait();
        else if (time > 8000 && d > 3.5f) { g_doingSince = now; follow(); }  // stuck, or the game gave them something else to do
        break;
    case READY:
        if (d > 2.6f) follow();
        else if (closer) close();
        else if (!stop(g_doingSince)) break;
        else if (rt && time > 800 && now - g_rtSince > 600) {  // time to push the stick first
            free_();
            TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p, me, Vector3{0, AHEAD, 0}, 1.0f, -1, 0.25f, TRUE, FALSE, FALSE, FALSE, FALSE);
            g_facing = 0;
            now_(FRONT);
        }
        break;
    case FRONT:
        if (closer) close();
        else if (!rt) wait();
        else if (!g_facing) {
            if (off < 0.45f || time > 4000) { logf("%.2f m from the spot in front of you", off); g_facing = now; free_(); TASK::TASK_TURN_PED_TO_FACE_ENTITY(p, me, -1, 0, 0, 0); }
        } else if (now - g_facing > 1500 || (now - g_facing > 200 && std::fabs(around(ENTITY::GET_ENTITY_HEADING(p) - facing)) < 0.3f)) {
            free_();
            TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, g_dance, -1, FALSE, 0, facing, FALSE);
            g_offSince = now;
            now_(DANCING);
        }
        break;
    case DANCING:
        if (closer) close();
        else if (!rt && time > 1500) wait();
        else if (rt && time > 3000 && !TASK::PED_HAS_USE_SCENARIO_TASK(p)) wait();  // a greeting ended their dance: once more
        else if (off < 1.4f) g_offSince = now;
        else if (rt && time > 4000 && now - g_offSince > 2500) wait();  // you turned or walked away for good: in front of you again
        break;
    case CLOSE_UP:
        ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(p, me, TRUE);
        if (!g_started) {
            if (!rt) { clearMe(me); wait(); }
            else if (now - g_sceneAt > 4000) giveUp("not ready in time");
            else if (stop(g_sceneAt) && scene::g.loaded(g_scene) && !begin_(me, p)) giveUp("not sent in");  // first they finish their own dance
            if (!g_started) break;
        }
        if (!rt && !g_leaving) { g_leaving = now; logf("RT let go: the way out"); }
        scene::g.want(g_lead, !g_leaving);
        if (const bool on = !g_leaving && g_flourish && now - g_flourish < 1000; on || g_flourishing) { scene::g.flourish(me, on); g_flourishing = on; }
        {
            const bool now_in = scene::g.leading(g_lead);
            if (now_in) { g_in = true; g_inLast = now; }
            const bool in = now_in || (g_in && now - g_inLast < 300);  // between two steps
            if (g_leaving) { if (!in || now - g_leaving > 6000) { clearMe(me); wait(); } }  // the dance has its own way out, about three seconds
            else if (g_in && !in) giveUp("you are out of it");
            else if (!g_in && now - g_sceneAt > 4000) giveUp("you never got in");
        }
        break;
    }
}

void join(const Ped& p) {
    const Entity group = PED::GET_PED_GROUP_INDEX(PLAYER::PLAYER_PED_ID());
    if (!group.valid()) return;
    PED::SET_PED_AS_GROUP_MEMBER(p, group);
    PED::SET_PED_CAN_TELEPORT_TO_GROUP_LEADER(p, group, FALSE);
    g_joined = true; g_out = false;
}
void begin(const Ped& best) {
    letGo("another try");
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Entity group = PED::GET_PED_GROUP_INDEX(me);
    g_partner = best; g_since = GetTickCount64(); g_topThem = g_topMe = g_midMe = g_midThem = 0; g_noTall = false;
    g_dance = danceOf(best);
    logf("asked: model %08X, kind %u, %.1f m, dancing %08X", ENTITY::GET_ENTITY_MODEL(best), ENTITY::GET_ENTITY_POPULATION_TYPE(best), apart(at(best), at(me)), g_dance);
    if (!g_dance) g_dance = USUAL;
    TASK::CLEAR_PED_TASKS(best, TRUE, FALSE);
    if (group.valid()) {
        join(best);
        logf("in your group: %d", PED::IS_PED_GROUP_MEMBER(best, group, FALSE));
    }
    TASK::TASK_GO_TO_ENTITY(best, me, -1, 1.2f, 1.0f);
    g_doing = COMING; g_doingSince = g_since;
    say(g_keys ? "They said yes. Hold the left mouse button to dance, and walk towards them to dance close" : "They said yes. Hold RT to dance, and push the left stick to dance close");
}

// ---------- Asking: LT on someone in a club, then Y ----------
constexpr ULONGLONG SULK = 180000;  // who said no isn't asked again for three minutes
struct No { Ped who; ULONGLONG until; } g_no[16]; int g_nos;
int g_say = -1;  // tests: 0 no, 1 yes
bool saidNo(const Ped& p, ULONGLONG now) { for (const No& n : g_no) if (n.until > now && n.who == p) return true; return false; }
bool heads() {
    if (g_say >= 0) return g_say != 0;
    static uint64_t x;
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    x += static_cast<uint64_t>(t.QuadPart) + 0x9E3779B97F4A7C15ull;
    uint64_t z = x; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return (z >> 63) != 0;
}
bool mayAsk(const Ped& p, const Ped& me, const Entity& group, const Vector3& mine) {
    const Vector3 v = at(p);
    return apart(v, mine) < 4.5f && std::fabs(v.z - mine.z) < 1.2f && stranger(p, me, group) && PLAYER::IS_PLAYER_TARGETTING_ENTITY(0, p, FALSE) && !PED::IS_PED_IN_COMBAT(p, me) && !PED::IS_PED_FLEEING(p) && !PED::IS_PED_RAGDOLL(p);
}
void offer(ULONGLONG now) {
    static ULONGLONG looked; static Ped told;
    const KeroseneApiV1* const k = g_kerosene;
    const auto none = [] { g_target = Ped{}; g_offer = g_pressedY = false; };
    if (g_pad.left_trigger < 0.4f || !k || (KEROSENE_API_HAS(k, get_state) && (k->get_state(k->context) & KEROSENE_STATE_MENU_OPEN))) { told = Ped{}; return none(); }
    const Ped me = PLAYER::PLAYER_PED_ID();
    if (!here(me) || club(me) < 0 || mission()) return none();
    const Entity group = PED::GET_PED_GROUP_INDEX(me);
    const Vector3 mine = at(me);
    if (g_target.valid() && !mayAsk(g_target, me, group, mine)) none();
    if (!g_target.valid() && now - looked > 100) {
        looked = now;
        static Ped all[600];
        const int n = std::clamp(worldGetAll(VH_WORLD_PEDS, all, 600), 0, 600);
        for (int i = 0; i < n && !g_target.valid(); i++) if (all[i] != me && ENTITY::DOES_ENTITY_EXIST(all[i]) && apart(at(all[i]), mine) < 4.5f && mayAsk(all[i], me, group, mine)) g_target = all[i];
        if (g_target.valid() && !(g_target == told)) { told = g_target; logf("LT on model %08X, %.1f m, kind %u, scenario %d%s", ENTITY::GET_ENTITY_MODEL(told), apart(at(told), mine), ENTITY::GET_ENTITY_POPULATION_TYPE(told), TASK::PED_HAS_USE_SCENARIO_TASK(told), saidNo(told, now) ? ", said no before" : ""); }
    }
    if (!g_target.valid() || saidNo(g_target, now)) { g_offer = g_pressedY = false; return; }
    g_offer = true;
    keep({ENTER, LOCKON_Y, CONTEXT_Y});
    if (!g_pressedY) return;
    const Ped who = g_target;
    none();
    if (heads()) return begin(who);
    g_no[g_nos++ % 16] = {who, now + SULK};
    say("They said no. Try someone else, or ask again in a few minutes");
}

void tick() {
    const ULONGLONG now = GetTickCount64();
    if (g_stop.exchange(false) && g_partner.valid()) letGo("everything off");
    if (!g_partner.valid()) { listen(g_target, now); g_pressedA = g_pressedX = false; return offer(now); }
    g_target = Ped{}; g_offer = g_pressedY = false;

    const Ped me = PLAYER::PLAYER_PED_ID();
    if (!here(me)) return letGo("you are gone");
    if (!here(g_partner)) return letGo("they are gone");
    const float d = apart(at(me), at(g_partner));
    if (club(me) < 0) return letGo("out of the club");
    if (d > LOST) return letGo("too far apart");
    if (g_pressedX) { g_pressedX = false; if (g_doing == CLOSE_UP && g_in && !g_leaving) g_flourish = now; }  // the special move
    accompany(me, d, now);
    // LT held while looking at them, then B (Circle): the end
    const bool lt = g_pad.left_trigger > 0.4f && d < 5 && now - g_since > 1000;
    const bool looking = lt && (PLAYER::IS_PLAYER_TARGETTING_ENTITY(0, g_partner, FALSE) || (g_doing == CLOSE_UP && lookingAt(g_partner)));  // not whoever stands behind them
    if (looking && !g_holdB) g_pressedB = false;
    g_holdB = looking; g_end = looking;
    if (looking) {
        keep({LOCKON_NEG, CONTEXT_B, RELOAD});
        g_ltLast = now;
        if (g_joined && !g_out && !(g_noTalk && g_doing == CLOSE_UP)) { PED::REMOVE_PED_FROM_GROUP(g_partner); g_out = true; g_outAt = now; }  // so you can greet them
    } else if (g_out && now - g_ltLast > 3000) join(g_partner);
    const bool close = g_doing == CLOSE_UP && g_in && !g_leaving;
    talk(me, close && looking, now);
    if (!close) listen(looking ? g_partner : Ped{}, now);
    g_pressedA = false;
    if (looking && g_pressedB) { say("You stopped dancing together"); letGo("LT and B"); }
}

void cleanUp() { letGo("the mod is going"); }
bool knownBuild() {
    size_t size = 0;
    const uint8_t* const image = static_cast<const uint8_t*>(getGameImage(&size));
    if (!image || size < 0x100) return false;
    const uint32_t header = *reinterpret_cast<const uint32_t*>(image + 0x3C);
    return header < 0x1000 && header + 12 <= size && *reinterpret_cast<const uint32_t*>(image + header + 8) == 1794606036;
}
void scriptMain() {
    unloadHandlerRegister(g_module, cleanUp);
    logf("loaded, version " MOD_VERSION);
    if (!knownBuild()) { logf("this version of the game isn't 1.0.2.1: switched off"); for (;;) WAIT(1000); }
    size_t size = 0;
    void* const image = getGameImage(&size);
    if (!g_canRead) {  // the tests have already put their own scenes in
        const int wrong = scene::fits(image, size);
        g_canRead = wrong < 0;
        if (g_canRead) logf("the game's scenes: ready"); else logf("the game's scenes: address %d is not as expected, so no close dance", wrong);
    }
    for (;;) { tick(); WAIT(0); }
}

// ---------- The page in Kerosene ----------
void KEROSENE_CALL onEffectsOff(void*, const KeroEventV1*) { g_stop = true; }
// Puts the mouse and the keys where the pad's buttons are, so everything else needs to know only one kind
void addKeys(const KeroseneApiV1* k) {
    if (!KEROSENE_API_HAS(k, block_key)) return;
    void* const c = k->context;
    if (g_pad.buttons || g_pad.pressed || g_pad.left_trigger > 0.2f || g_pad.right_trigger > 0.2f || std::hypot(g_pad.left_x, g_pad.left_y) > 0.3f || std::hypot(g_pad.right_x, g_pad.right_y) > 0.3f) g_keys = false;
    if (k->get_state(c) & KEROSENE_STATE_MENU_OPEN) return;
    const auto down = [&](uint32_t vk) { return (k->key_state(c, vk) & KEROSENE_INPUT_DOWN) != 0; };
    const bool left = down(VK_LBUTTON), right = down(VK_RBUTTON);
    const float x = static_cast<float>(down('D') - down('A')), y = static_cast<float>(down('W') - down('S'));
    if (left) g_pad.right_trigger = 1;
    if (right) g_pad.left_trigger = 1;
    if (x || y) { g_pad.left_x = x; g_pad.left_y = y; }
    if (left || right || x || y) g_keys = true;
    static const uint32_t AS[KEYS] = {KEROSENE_PAD_Y, KEROSENE_PAD_B, KEROSENE_PAD_X};
    for (int i = 0; i < KEYS; i++) if (g_hot[i] && (k->hotkey_state(c, g_hot[i]) & KEROSENE_INPUT_PRESSED)) { g_pad.pressed |= AS[i]; g_keys = true; }
    static bool space;
    const bool spaceNow = down(VK_SPACE);
    if (spaceNow && !space && right) { g_pad.pressed |= KEROSENE_PAD_A; g_keys = true; }  // the game's own key for GREET
    space = spaceNow;
    static int turn;
    if (turn++ % 30 == 0) for (int i = 0; i < KEYS; i++) {  // the player may have picked another
        KeroHotkeyInfoV1 info = {}; info.size = sizeof info;
        const bool ok = g_hot[i] && k->hotkey_get_info(c, g_hot[i], &info) == KEROSENE_OK && info.key;
        g_hotKey[i] = ok ? info.key : 0;
        snprintf(g_keyName[i], sizeof g_keyName[i], "%s", ok ? info.key_text : "");
    }
    if (g_talk != HIDDEN && g_keys) k->block_key(c, VK_SPACE);
    if (!g_keys) return;  // the key is ours only while it does something here
    const bool ours[KEYS] = {g_offer, g_holdB, g_partner.valid() && g_doing == CLOSE_UP};
    for (int i = 0; i < KEYS; i++) if (ours[i] && g_hotKey[i]) k->block_key(c, g_hotKey[i]);
}
void KEROSENE_CALL onTick(void*, double) {
    const KeroseneApiV1* k = g_kerosene;
    if (!k) return;
    if (KEROSENE_API_HAS(k, pad_state)) {
        KeroPadStateV1 p{}; p.size = sizeof p;
        g_pad = k->pad_state(k->context, &p) == KEROSENE_OK && p.connected ? p : KeroPadStateV1{};
    }
    addKeys(k);
    if ((g_pad.pressed & KEROSENE_PAD_A) && g_pad.left_trigger > 0.4f) g_pressedA = true;
    if (g_pad.pressed & KEROSENE_PAD_B) g_pressedB = true;
    if (g_pad.pressed & KEROSENE_PAD_X) g_pressedX = true;
    if (g_offer && (g_pad.pressed & KEROSENE_PAD_Y)) g_pressedY = true;
    if (g_notice[0]) { k->notify(k->context, g_notice); g_notice[0] = 0; }
}
// DANCE (Y), right above the game's GREET (A), and our own GREET (A) in the close dance, in the game's look. A widget, so the
// player can move it
constexpr float DANCE_Y = 22, GREET_Y = 66, LINE_Y = 99.6f, ROWS = 104;
enum Row { DANCE, GREET, END, ROW_KINDS };
void row(const KeroseneApiV1* k, const KeroHudFrameV1* f, Row what, float y, float strength) {
    void* const c = k->context;
    const bool keys = g_keys, ps = !keys && g_pad.kind == KEROSENE_PAD_KIND_PLAYSTATION;
    static const struct { const char *word, *pad; look::Button ps; int key; } ROWS_[ROW_KINDS] = {{"DANCE", "Y", look::TRIANGLE, K_ASK}, {"GREET", "A", look::CROSS, -1}, {"END DANCE", "B", look::RING, K_END}};
    const auto& is = ROWS_[what];
    if (is.key >= 0 && keys && !g_keyName[is.key][0]) return;  // the player gave it no key
    const look::Button b = keys ? is.key < 0 ? look::SPACE : look::KEY : ps ? is.ps : look::ROUND;
    const char* const word = is.word, *const letter = keys && is.key >= 0 ? g_keyName[is.key] : is.pad;
    if (KEROSENE_API_HAS(k, texture_update)) {
        static struct { KeroTexture picture; char painted[64]; bool failed; } of[ROW_KINDS];
        auto& me = of[what];
        char want[64]; snprintf(want, sizeof want, "%s %s %s %.3f", word, b == look::KEY ? "key" : b == look::SPACE ? "space" : b == look::TRIANGLE ? "triangle" : b == look::CROSS ? "cross" : b == look::RING ? "ring" : "round", letter, f->scale);
        if (!me.failed && strcmp(want, me.painted)) {
            wchar_t name[32] = L"", title[16] = L"";
            MultiByteToWideChar(CP_UTF8, 0, word, -1, title, 16);
            MultiByteToWideChar(CP_UTF8, 0, letter, -1, name, 32); name[31] = 0; CharUpperW(name);
            const look::Picture p = look::row(title, b, name, std::clamp(f->scale, 0.4f, 5.f));
            const uint32_t w = static_cast<uint32_t>(p.w), h = static_cast<uint32_t>(p.h);
            if (!me.picture) { me.picture = k->texture_create(c, w, h, p.rgba.data()); me.failed = !me.picture; }
            else me.failed = k->texture_update(c, me.picture, w, h, p.rgba.data()) != KEROSENE_OK;
            snprintf(me.painted, sizeof me.painted, "%s", want);
            logf(me.failed ? "the picture %s can't be made: plain letters" : "painted: %s", want);
        }
        if (!me.failed) return k->draw_image(c, me.picture, 0, y - look::HEIGHT / 2, look::WIDTH, look::HEIGHT, strength);
    }
    const uint32_t alpha = static_cast<uint32_t>(255 * strength);
    const float size = 28, x = look::BUTTON_X;
    KeroTextStyleV1 text = KEROSENE_TEXT_STYLE(27, 0xFFFFFF00 | alpha);
    text.font = KEROSENE_FONT_CONDENSED;
    text.flags = KEROSENE_TEXT_RIGHT | KEROSENE_TEXT_MIDDLE | KEROSENE_TEXT_SHADOW;
    k->draw_text_ex(c, x - 26, y + 3, word, &text);
    KeroBoxStyleV1 chip = {};
    chip.size = sizeof chip; chip.fill = 0xFFFFFF00 | alpha; chip.radius = size / 2;
    k->draw_box(c, x - size / 2, y - size / 2, size, size, &chip);
    KeroTextStyleV1 in = text;
    in.font_size = b == look::SPACE ? 9.f : 20.f; in.color = 0x10101000 | alpha; in.flags = KEROSENE_TEXT_CENTER | KEROSENE_TEXT_MIDDLE;
    k->draw_text_ex(c, x, y + 2, b == look::TRIANGLE ? "\xE2\x96\xB3" : b == look::CROSS ? "X" : b == look::RING ? "O" : b == look::SPACE ? "SPACE" : letter, &in);
}
void KEROSENE_CALL drawOffer(void*, const KeroHudFrameV1* f) {
    const KeroseneApiV1* k = g_kerosene;
    if (!k) return;
    const bool editing = (f->flags & KEROSENE_FRAME_EDITING) != 0;
    const int talking = g_talk;
    if (g_offer || editing) row(k, f, DANCE, DANCE_Y, 1);
    else if (g_end) row(k, f, END, DANCE_Y, 1);  // never both: one is for strangers, the other for your partner
    if (talking == HIDDEN) return;
    row(k, f, GREET, GREET_Y, talking == BUSY ? 0.4f : 1.f);  // grey while they talk, as the game's
    for (int i = 0; i < 12; i++) k->draw_rect(k->context, 71 + i * 181 / 12.f, LINE_Y, 181 / 12.f, 1.5f, 0xFFFFFF00u | static_cast<uint32_t>((i + 1) * 17));
}
}  // namespace
#ifdef DWM_TEST
extern "C" __declspec(dllexport) void testScenes(const scene::Calls* c) { scene::g = *c; g_canRead = true; }
extern "C" __declspec(dllexport) void testAnswer(int yes) { g_say = yes; }
extern "C" __declspec(dllexport) uint32_t testUnfinished(uint32_t h) { return unfinished(h); }
extern "C" __declspec(dllexport) int testYes(int n) { g_say = -1; int y = 0; for (int i = 0; i < n; i++) y += heads(); return y; }
#endif

KEROSENE_ADDON_MANIFEST(MOD_ID, MOD_NAME, MOD_VERSION, 3);
extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 3;
    snprintf(out->id, sizeof out->id, "%s", MOD_ID);
    snprintf(out->name, sizeof out->name, "%s", MOD_NAME);
    snprintf(out->version, sizeof out->version, "%s", MOD_VERSION);
    return KEROSENE_OK;
}
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR) return KEROSENE_UNSUPPORTED_ABI;
    void* c = api->context;
    const KeroMenu page = api->menu_create(c, MOD_NAME);
    if (KEROSENE_API_HAS(api, draw_text_ex)) {
        KeroHudDescV1 d = {};
        d.size = sizeof d; d.id = "rows"; d.name = "Dance and greet buttons"; d.description = "Shown above Greet when you hold LT on someone in a club.";
        d.width = look::WIDTH; d.height = ROWS; d.anchor = KEROSENE_ANCHOR_BOTTOM_RIGHT; d.x = -24.7f; d.y = -73.4f;  // the button 55 from the right, GREET (A) 111 from the bottom
        d.flags = KEROSENE_HUD_HIDE_IN_MENU; d.draw = drawOffer;
        if (!api->hud_create(c, &d)) logf("the dance button can't be drawn");
    }
    if (KEROSENE_API_HAS(api, block_key)) {
        static const struct { const char *id, *name, *help; uint32_t key; } H[KEYS] = {
            {"ask", "Ask to dance (keyboard)", "Hold the right mouse button on someone in a club, then press this. On a controller it is always Y or Triangle.", 'Y'},
            {"end", "Stop dancing together (keyboard)", "Hold the right mouse button on your partner, then press this. On a controller: LT and B, or L2 and Circle.", 'B'},
            {"flourish", "Special move (keyboard)", "Press this while you dance close. On a controller: X or Square.", 'X'}};
        for (int i = 0; i < KEYS; i++) {
            KeroHotkeyDescV1 h = {}; h.size = sizeof h; h.id = H[i].id; h.name = H[i].name; h.description = H[i].help; h.key = H[i].key;
            g_hot[i] = api->register_hotkey(c, &h);
            if (g_hot[i]) api->add_hotkey_row(c, page, g_hot[i]); else logf("no key for: %s", H[i].name);
        }
    }
    if (KEROSENE_API_HAS(api, subscribe)) api->subscribe(c, KEROSENE_EVENT_EFFECTS_OFF, onEffectsOff, nullptr);
    if (KEROSENE_API_HAS(api, register_tick)) api->register_tick(c, onTick, nullptr);
    g_kerosene = api;
    return KEROSENE_OK;
}
KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) { g_kerosene = nullptr; g_stop = true; }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_module = module; scriptRegister(module, scriptMain); }
    else if (reason == DLL_PROCESS_DETACH) scriptUnregister(module);
    return TRUE;
}
