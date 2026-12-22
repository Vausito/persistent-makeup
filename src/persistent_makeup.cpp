// Persistent Makeup: Lucia's makeup no longer wears off, and no longer comes off when she washes or sleeps.
// GTA VI v1.0.2.1, VISE plugin. MIT license, (c) 2026 Vausito.
//
// Four calls inside the engine go through this plugin (in memory only, nothing is written to disk):
//  - "wear the makeup down to level N" (swimming, water, sweat, hits, a day passing): refused for Lucia. If her makeup is
//    already worn, it is set back to clean, with the same steps as the game's own wear function;
//  - "is she wearing makeup?" (asked by the sink, the shower and sleeping before they take it off): answered no;
//  - the two "take it off" functions: only written to the log, never blocked.
// Missions are left alone: when a mission's own script makes the call, the game does what it wants.
// The mirror and the salon change makeup in another way, which is not touched.
// Log: persistent_makeup.log.
#define NOMINMAX
#include <windows.h>
#include <intrin.h>
#include <cstdio>
#include <cstring>
#include <cstdarg>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef unsigned long long u64;

static char g_log[MAX_PATH]; static SRWLOCK g_lk = SRWLOCK_INIT; static u8* g_game = 0;
static void say(const char* f, ...) {
    char b[1200]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
    SYSTEMTIME t; GetLocalTime(&t);
    AcquireSRWLockExclusive(&g_lk);
    if (FILE* o = fopen(g_log, "a")) { fprintf(o, "%02d:%02d:%02d.%03d %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, b); fclose(o); }
    ReleaseSRWLockExclusive(&g_lk);
}
// Copies memory without ever raising an exception: false if any byte is not readable. (LMB and VODKA write every access
// violation to their log, even the ones a plugin handles.)
static bool peek(const void* s, void* d, size_t n) { SIZE_T g = 0; return ReadProcessMemory(GetCurrentProcess(), s, d, n, &g) && g == n; }
template <class T> static bool get(u64 a, T& v) { return peek((void*)a, &v, sizeof v); }
static u64 fnv(const u8* p, unsigned n) { u64 x = 0xcbf29ce484222325ULL; for (unsigned i = 0; i < n; i++) x = (x ^ p[i]) * 0x100000001b3ULL; return x; }

// ---- the game ----
static const u32 LUCIA = 0xD058819F, MAKEUP = 0x636E10, WORN = 0x3DB5F65A, CLEAN = 0x44E21C90;  // character, item category, "worn outfit" slot, state "not worn"
static const u64 R_STORE = 0x78ABA10;  // the characters' records
// Game functions, called on the game's own thread: outfit from its number; worn makeup piece {id, state}; wear level of a state;
// set the state of a piece; game time; refresh the character.
static const u64 R_OUTFIT = 0x1143140, R_PIECE = 0x27C8A90, R_LEVEL_OF = 0x27C8BA0, R_SET = 0x2777970, R_TIME = 0x27C2F60, R_REFRESH = 0x27C6390;
struct Sig { u64 at, hash; };  // hash of the first 16 bytes, to recognise the game version
static const Sig SIGS[6] = {
    {R_OUTFIT, 0x077223AD2B886419ULL}, {R_PIECE, 0xBACD33F17FF062C0ULL},
    {R_LEVEL_OF, 0xD4F29CD95EFB17DEULL}, {R_SET, 0x0581822394150EF5ULL},
    {R_TIME, 0xF4F9B23C0C1A4976ULL}, {R_REFRESH, 0x1127449930D6EF45ULL}};
struct Call { u64 at, to; };
static const Call CALLS[4] = {
    {0x3E92996, 0x3E94D50},  // wear down (character, level)
    {0x3E8C191, 0x3EA02F0},  // is this category worn? (ped, category)
    {0x3E8F2AE, 0x3E99DA0},  // take off, on a ped
    {0x3E8F25A, 0x3E99E10},  // take off, in an outfit (outfit, put the base pieces back)
};

// ---- which script is calling? ----
// Just before each native, the script interpreter stores where it is in the top frame: [thread+0x48] -> {u64 code address,
// u64 program}, one frame every 0x38 bytes. The running thread is in the game's TLS block. Program: name hash +0x10, code +0xE8, size +0xF8.
struct Frame { u32 prog, at; };
static bool frame(u64 f, Frame& r) {
    u64 q[2], code; u32 size;
    if (!peek((void*)f, q, 16) || !q[0] || !q[1] || !get(q[1] + 0x10, r.prog) || !get(q[1] + 0xE8, code) || !get(q[1] + 0xF8, size)) return false;
    if (!r.prog || q[0] < code || q[0] >= code + size) return false;
    r.at = (u32)(q[0] - code); return true;
}
static int chain(Frame* r, int max) {  // nearest first; 0 = could not be read
    static int slot = -1;
    u64* tls = (u64*)__readgsqword(0x58); if (!tls) return 0;
    for (int i = slot < 0 ? 0 : slot; i < (slot < 0 ? 128 : slot + 1); i++) {
        u64 block, th, top; if (!get((u64)(tls + i), block)) break;
        if (!block || !get(block + 0x1478, th) || !th || !get(th + 0x48, top) || !top) continue;
        int n = 0; while (n < max && frame(top - 0x38ull * n, r[n])) n++;
        if (n) { slot = i; return n; }
    }
    return 0;
}
static const u32 SHARED = 0x08D17348, GAMEMODES = 0x17CA1D94;  // the two scripts behind everyday wear and washing
struct Place { u32 prog, at; const char* name; };
static const Place PLACES[] = {
    {GAMEMODES,0x027819,"hit to the head"},{GAMEMODES,0x027833,"hit to the head"},{GAMEMODES,0x027869,"hit"},{GAMEMODES,0x027883,"hit"},
    {GAMEMODES,0x027C4B,"swimming, 180 s"},{GAMEMODES,0x027C71,"very wet"},{GAMEMODES,0x027CBC,"a day passed"},{GAMEMODES,0x027CFC,"swimming, 90 s"},
    {GAMEMODES,0x027D22,"wet"},{GAMEMODES,0x027D48,"sweat"},{GAMEMODES,0x1C41D6,"special outfit"},{GAMEMODES,0x1C41E5,"special outfit"},
    {GAMEMODES,0x1C42DF,"going to bed"},{GAMEMODES,0x1C42FC,"going to bed"},{GAMEMODES,0x2D2755,"item removed"},
    {SHARED,0x2EB396,"shower"},{SHARED,0x2EB3A5,"shower"},{SHARED,0x6D6470,"shower"},{SHARED,0x6D649E,"shower"},{SHARED,0x731CB7,"sink"},{SHARED,0x731CE5,"sink"},
    {SHARED,0x72D36E,"sleep"},{SHARED,0x72D39C,"sleep"},{SHARED,0x72D4F6,"sleep"},{SHARED,0x7397A3,"sleep"},{SHARED,0x7397D0,"sleep"},{SHARED,0x75FF21,"changed on purpose"},
};
static const int MAXF = 12;
struct Who { Frame f[MAXF]; int n; bool everyday, mission; u64 key; };
static void who_calls(Who& w) {  // only the script that makes the call counts, not the ones that started it
    w.n = chain(w.f, MAXF); w.everyday = w.n && (w.f[0].prog == SHARED || w.f[0].prog == GAMEMODES); w.mission = w.n && !w.everyday;
    w.key = w.n ? ((u64)w.f[0].prog << 32) | w.f[0].at : 0;
}

// ---- log: the same line at most once a minute, with a count ----
static bool event(u64 key, u32& more) {
    struct E { u64 k; DWORD t; u32 n; }; static E e[64]; static SRWLOCK lk = SRWLOCK_INIT; more = 0; bool show = true;
    DWORD now = GetTickCount(); AcquireSRWLockExclusive(&lk);
    int f = -1, old = 0; for (int i = 0; i < 64; i++) { if (e[i].k == key) { f = i; break; } if ((int)(e[i].t - e[old].t) < 0) old = i; }
    if (f < 0) e[old] = {key, now, 0}; else if (now - e[f].t < 60000) { e[f].n++; show = false; } else { more = e[f].n; e[f].t = now; e[f].n = 0; }
    ReleaseSRWLockExclusive(&lk);
    return show;
}
static void note(u64 key, const Who& w, const char* f, ...) {
    u32 more; if (!event(w.key * 131 + key + 1, more)) return;
    char a[200], p[500], m[40] = ""; va_list v; va_start(v, f); vsnprintf(a, sizeof a, f, v); va_end(v);
    const char* name = w.n ? "?" : "unknown script";
    for (const Place& q : PLACES) if (w.n && q.prog == w.f[0].prog && q.at == w.f[0].at) name = q.name;
    int k = snprintf(p, sizeof p, "[%s]", name);
    for (int i = 0; i < w.n && k < (int)sizeof p - 40; i++) {
        const u32 g = w.f[i].prog; const char* s = g == SHARED ? "shared" : g == GAMEMODES ? "gamemodes" : 0;
        k += s ? snprintf(p + k, sizeof p - k, "%s%s+%06X", i ? " < " : " ", s, w.f[i].at) : snprintf(p + k, sizeof p - k, "%s%08X+%06X", i ? " < " : " ", g, w.f[i].at);
    }
    if (more) snprintf(m, sizeof m, "  (+%u times)", more);
    say("%s  %s%s", a, p, m);
}

// ---- Lucia's record ----
struct Rec { u32 has, item, state, outfit; u64 at; };
static Rec record() {
    Rec r = {}; u64 p; u16 n; if (!get((u64)g_game + R_STORE, p) || !get((u64)g_game + R_STORE + 8, n) || !p || n > 64) return r;
    for (int i = 0; i < n; i++, p += 0x948) {
        u8 e[0x40]; if (!peek((void*)p, e, sizeof e)) return r; if (*(u32*)e != LUCIA) continue;
        r.has = 1; r.at = p; r.item = *(u32*)(e + 0x30); r.state = *(u32*)(e + 0x34);
        u16 c = *(u16*)(e + 0x18); u32 s[256][4];
        if (c && c <= 256 && peek(*(void**)(e + 0x10), s, 16ull * c)) for (int k = 0; k < c; k++) if (s[k][0] == WORN) { r.outfit = s[k][1]; break; }
        return r;
    }
    return r;
}
static int level(const Rec& r, u32* q) {  // wear level on her face, q = {piece, state}; -1: no makeup piece. Game thread only.
    u32 n; if (!r.outfit || (r.outfit & 0xFFFF) == 0xFFFF) return -1;
    u8* o = ((u8* (*)(u32))(g_game + R_OUTFIT))(r.outfit);  // checked first, like the game does: the next function needs an outfit
    if (!o || !get((u64)o + 4, n) || !n) return -1;
    if (!((u8 (*)(u32, u32*))(g_game + R_PIECE))(LUCIA, q)) return -1;
    return (int)((u32 (*)(u32))(g_game + R_LEVEL_OF))(q[1]);
}
static u32 g_keep = 0;  // makeup a mission wore down on purpose: not cleaned as long as it is worn (until the next start of the game)
static void clean() {  // the same steps as the game's wear function, with the state "not worn"
    Rec r = record(); u32 q[2] = {0, 0}; int l = r.item ? level(r, q) : -1;
    if (g_keep && (r.item != g_keep || l == 0)) g_keep = 0;
    if (l < 0 || g_keep || (l == 0 && r.state == CLEAN)) return;
    // After loading a save, the piece on her face is clean while the record still holds the old wear: only the record is set then,
    // once a minute at most.
    static DWORD last = 0; DWORD now = GetTickCount(); if (l == 0) { if (last && now - last < 60000) return; last = now ? now : 1; }
    u32 pair[2] = {q[0], CLEAN};
    if (l > 0 && !((u8 (*)(u32*, u32))(g_game + R_SET))(pair, r.outfit)) return;
    *(u32*)(r.at + 0x34) = CLEAN; *(u64*)(r.at + 0x38) = ((u32 (*)(u32))(g_game + R_TIME))(LUCIA);
    ((void (*)(u32))(g_game + R_REFRESH))(LUCIA);
    say("cleaned: wear level %d, record %08X -> clean (makeup %08X)", l, r.state, r.item);
}

// ---- the four calls ----
static void my_wear(u32 who, u32 want) {
    auto f = (void (*)(u32, u32))(g_game + CALLS[0].to);
    if (who != LUCIA || !want) { f(who, want); return; }
    Who w; who_calls(w);
    if (w.everyday) { clean(); note(want, w, "wear %u blocked", want); return; }
    f(who, want);
    if (w.mission) { Rec r = record(); u32 q[2]; if (r.item && level(r, q) > 0) g_keep = r.item; }
    note(100 + want, w, "wear %u let through%s", want, w.mission ? " (mission)" : "");
}
static u8 my_worn(void* ped, u32 cat) {
    u8 r = ((u8 (*)(void*, u32))(g_game + CALLS[1].to))(ped, cat);
    if (cat != MAKEUP || !r) return r;
    Who w; who_calls(w);
    if (w.everyday) { clean(); note(200, w, "removal blocked"); return 0; }
    note(201, w, "removal let through%s", w.mission ? " (mission)" : ""); return r;
}
static u8 my_strip_ped(void* ped) {
    u8 r = ((u8 (*)(void*))(g_game + CALLS[2].to))(ped); Who w; who_calls(w); note(300, w, "taken off by the game, on a ped"); return r;
}
static void my_strip_outfit(u32 outfit, u8 base) {
    ((void (*)(u32, u8))(g_game + CALLS[3].to))(outfit, base); Who w; who_calls(w); note(400, w, "taken off by the game, in an outfit");
}
static bool hook() {
    for (const Sig& s : SIGS) { u8 q[16]; if (!peek(g_game + s.at, q, 16) || fnv(q, 16) != s.hash) { say("game code not as expected at %llX (other game version, or another mod): nothing will be changed", s.at); return false; } }
    for (const Call& c : CALLS) {
        u8 q[5]; int d; if (!peek(g_game + c.at, q, 5)) q[0] = 0; memcpy(&d, q + 1, 4);
        if (q[0] != 0xE8 || c.at + 5 + (long long)d != c.to) { say("call %llX not as expected (other game version, or another mod): nothing will be changed", c.at); return false; }
    }
    u8* t = 0;  // small jumps, close enough to the game for its 32-bit calls
    for (u64 d = 0x10000; d < 0x70000000 && !t; d += 0x10000)
        for (int s = 0; s < 2 && !t; s++) t = (u8*)VirtualAlloc((void*)(((u64)g_game + CALLS[0].at + (s ? d : 0 - d)) & ~0xFFFFull), 256, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    if (!t) { say("no memory near the game: nothing will be changed"); return false; }
    void* mine[4] = {(void*)my_wear, (void*)my_worn, (void*)my_strip_ped, (void*)my_strip_outfit};
    const u8 j[6] = {0xFF, 0x25, 0, 0, 0, 0};
    for (int i = 0; i < 4; i++) {
        memcpy(t + 16 * i, j, 6); memcpy(t + 16 * i + 6, &mine[i], 8);
        long long d = (t + 16 * i) - (g_game + CALLS[i].at + 5); if (d > 0x7FFFFFFFLL || d < -0x7FFFFFFFLL) { say("jump too far: nothing will be changed"); return false; }
    }
    FlushInstructionCache(GetCurrentProcess(), t, 256);
    for (int i = 0; i < 4; i++) {
        u8* c = g_game + CALLS[i].at; int d = (int)((t + 16 * i) - (c + 5)); DWORD old;
        if (!VirtualProtect(c, 8, PAGE_EXECUTE_READWRITE, &old)) { say("code is write protected (error %lu)", GetLastError()); return false; }
        u8 w[8]; memcpy(w, c, 8); memcpy(w + 1, &d, 4); LONG64 v; memcpy(&v, w, 8); InterlockedExchange64((LONG64*)c, v);  // in one go (one cache line)
        VirtualProtect(c, 8, old, &old); FlushInstructionCache(GetCurrentProcess(), c, 8);
    }
    say("ready: Lucia's makeup no longer wears off or washes off"); return true;
}

// ---- for the log: any change of her makeup, whatever made it ----
static void tick() {
    static Rec shown = {}, prev = {}; Rec r = record();
    bool twice = r.has == prev.has && r.item == prev.item && r.state == prev.state; prev = r;
    if (!twice || !r.has || (shown.has && r.item == shown.item && r.state == shown.state)) return;  // read twice the same: not caught halfway
    if (!r.item) say("Lucia: no makeup"); else say("Lucia: makeup %08X, %s", r.item, r.state == CLEAN ? "clean" : "worn (in her record)");
    shown = r;
}

#ifndef BENCH
static DWORD WINAPI worker(LPVOID) {
    for (int t = 0; t < 6000 && !g_game; t++) {
        if (HMODULE v = GetModuleHandleW(L"ViceHook.dll")) if (void* (*g)() = (void* (*)())GetProcAddress(v, "getGameBase")) g_game = (u8*)g();
        if (!g_game) Sleep(50);
    }
    if (!g_game) { say("ViceHook.dll (getGameBase) not found: nothing will be changed"); return 0; }
    if (hook()) for (;; Sleep(1000)) tick();
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        char m[64]; snprintf(m, sizeof m, "Local\\persistent-makeup-%lu", GetCurrentProcessId());
        if (!CreateMutexA(0, TRUE, m) || GetLastError() == ERROR_ALREADY_EXISTS) return TRUE;  // already loaded
        GetModuleFileNameA(h, g_log, MAX_PATH - 24); char* s = strrchr(g_log, '\\'); strcpy(s ? s + 1 : g_log, "persistent_makeup.log");
        WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExA(g_log, GetFileExInfoStandard, &a) && a.nFileSizeLow > 500000) DeleteFileA(g_log);  // keeps the log small
        SYSTEMTIME t; GetLocalTime(&t); say("==== Persistent Makeup 1.0.0 loaded, %04d-%02d-%02d ====", t.wYear, t.wMonth, t.wDay);
        CloseHandle(CreateThread(0, 0, worker, 0, 0, 0));
    }
    return TRUE;
}
#endif
