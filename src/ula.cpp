// UnifiedLimitAdjuster.asi for GTA V Legacy, Steam build 3889.
// Raises the vehicle bone limit from 128 to 255 and the physics child limit
// from 64 to 128, and registers the bone names extra_13 to extra_16.
//
// Our own code. Each site was checked against our runtime dump of the game.
// Byte patches change code in place. Hooks are 5-byte E9 jumps into a
// trampoline page allocated within rel32 reach of the game image. Each
// trampoline slot is a 14-byte FF 25 absolute jump to a MASM detour that runs
// in the game's register context.
//
// The sites are grouped into features. UnifiedLimitAdjuster.ini beside the
// ASI switches each feature on or off. A feature is applied whole or not at
// all: the installer compares each of its sites with the expected bytes and
// unlocks every page before the first write. A mismatch from another mod's
// hook skips that feature only and leaves its bytes unchanged.
//
// Build: build.bat, which runs ml64, cl and link from VS BuildTools.
// Install: copy UnifiedLimitAdjuster.asi beside GTA5.exe.
// Log: ula.log beside the ASI. Settings: UnifiedLimitAdjuster.ini beside the ASI.

#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdarg>

static char g_logpath[MAX_PATH] = {0};
static void Log(const char* fmt, ...) {
    if (!g_logpath[0]) return;
    FILE* f = fopen(g_logpath, "a");
    if (!f) return;
    va_list ap; va_start(ap, fmt);
    vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}

// ------------------------------------------------------------- game globals
extern "C" uintptr_t g_base   = 0;
extern "C" uintptr_t g_fill   = 0;   // game fill routine: rcx = destination, edx = value, r8d = count
extern "C" uintptr_t g_resumeA = 0;  // 0x1709ad1
extern "C" uintptr_t g_resumeB = 0;  // 0x1707c30
extern "C" uintptr_t g_resumeD0 = 0; // 0x1702287
extern "C" uintptr_t g_resumeD1 = 0; // 0x1702493
extern "C" uintptr_t g_resumeD2 = 0; // 0x17026f3
extern "C" uintptr_t g_resumeT2 = 0; // 0x170985d
extern "C" uintptr_t g_resumeBvh = 0; // 0x154600c
extern "C" void BvhCloneCap(void);
extern "C" uintptr_t g_resumeG0 = 0; // 0xe24b22
extern "C" uintptr_t g_resumeG1 = 0; // 0xf5410b
extern "C" uintptr_t g_resumeG2 = 0; // 0xf559c2
extern "C" void GlassClearRcx(void);
extern "C" void GlassClearR12(void);
extern "C" void GlassClearR15(void);

extern "C" void BoneRemapInit(void);
extern "C" void EntryInitExt(void);
extern "C" void DecalGuard0(void);
extern "C" void DecalGuard1(void);
extern "C" void DecalGuard2(void);
extern "C" void Table2WriteGuard(void);

// --------------------------------------------------------------- patch data
// Features that patch code. Extras 13 to 16 are data only and are handled apart.
enum { G_BONES, G_PARTS, G_COUNT };
static const char* const kGroupKey[G_COUNT] = { "Bones255", "Parts128" };
static bool g_on[G_COUNT] = { true, true };   // from the ini
static bool g_extrasOn = true;                // from the ini
static bool g_apply[G_COUNT] = { false, false };

struct BytePatch { uint32_t rva; const unsigned char* expect; const unsigned char* patch; uint32_t len; const char* what; int group; };

#define B(s) ((const unsigned char*)(s))
static const BytePatch g_patches[] = {
    { 0x17094b6, (const unsigned char*)"\xb8\x48\x36\x00\x00", (const unsigned char*)"\xb8\x48\x37\x00\x00", 5, "fn1 frame 0x3648 to 0x3748", G_BONES },
    { 0x1709d3a, (const unsigned char*)"\x48\x81\xc4\x48\x36\x00\x00", (const unsigned char*)"\x48\x81\xc4\x48\x37\x00\x00", 7, "fn1 epilogue add rsp", G_BONES },
    { 0x1709af9, (const unsigned char*)"\x48\x8d\x85\x40\x01\x00\x00", (const unsigned char*)"\x48\x8d\x85\x80\xfe\xff\xff", 7, "fn1 remap table moved to [rbp-0x180]", G_BONES },
    { 0x1707ce2, (const unsigned char*)"\x44\x8a\x84\x05\x20\x01\x00\x00", (const unsigned char*)"\x44\x8a\x84\x05\x80\xfe\xff\xff", 8, "fn2 tableB read moved to [rbp-0x180]", G_BONES },
    { 0x1707a29, (const unsigned char*)"\x48\x81\xec\xc0\x02\x00\x00", (const unsigned char*)"\x48\x81\xec\xc0\x03\x00\x00", 7, "fn2 frame 0x2c0 to 0x3c0", G_BONES },
    { 0x1708120, (const unsigned char*)"\x48\x81\xc4\xc0\x02\x00\x00", (const unsigned char*)"\x48\x81\xc4\xc0\x03\x00\x00", 7, "fn2 epilogue add rsp", G_BONES },
    { 0x1708118, (const unsigned char*)"\x48\x8b\x9c\x24\x08\x03\x00\x00", (const unsigned char*)"\x48\x8b\x9c\x24\x08\x04\x00\x00", 8, "fn2 stack-arg shift", G_BONES },
    // These two entries are the UNWIND_INFO records of the two functions.
    // They hold the stack allocation size and the rbx save offset, which grow
    // by 0x100 with the frame.
    { 0x1d0c7e0, (const unsigned char*)"\x33\x01\xc9\x06", (const unsigned char*)"\x33\x01\xe9\x06", 4, "fn1 UNWIND_INFO alloc 0x3648 to 0x3748", G_BONES },
    { 0x1d0c7c4, (const unsigned char*)"\x2c\x34\x61\x00\x2c\x01\x58\x00", (const unsigned char*)"\x2c\x34\x81\x00\x2c\x01\x78\x00", 8, "fn2 UNWIND_INFO rbx save + alloc 0x2c0 to 0x3c0", G_BONES },
    // Vehicle glass state. This is a physics child limit and not a bone
    // limit. The game keeps two 64-bit bitsets indexed by physics child in a
    // 0x18-byte entity extension, A at +8 and B at +0x10. These patches make
    // both 128 bits in a 0x28-byte extension, A at +8 and B at +0x18. They
    // must be applied before any vehicle exists.
    { 0x4e4df2, B("\xb9\x18\x00\x00\x00"), B("\xb9\x28\x00\x00\x00"), 5, "glass: alloc 0x18 to 0x28", G_PARTS },
    { 0x4e4e57, B("\x83\x63\x08\x00\x83\x63\x0c\x00\x83\x63\x10\x00\x83\x63\x14\x00"), B("\x0f\x57\xc0\x0f\x11\x43\x08\x0f\x11\x43\x18\x0f\x1f\x44\x00\x00"), 16, "glass: ctor zero 32 bytes", G_PARTS },
    { 0x4eac31, B("\x44\x21\x74\x90\x10"), B("\x44\x21\x74\x90\x18"), 5, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0x77ad67, B("\x48\x83\xc0\x10"), B("\x48\x83\xc0\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0x77ad77, B("\x48\x83\xf9\x02"), B("\x48\x83\xf9\x04"), 4, "glass: any-bit loop 2 to 4 dwords", G_PARTS },
    { 0x77b8db, B("\x48\x83\xc0\x10"), B("\x48\x83\xc0\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0x77b8eb, B("\x48\x83\xf9\x02"), B("\x48\x83\xf9\x04"), 4, "glass: any-bit loop 2 to 4 dwords", G_PARTS },
    { 0xdff363, B("\x48\x83\xc0\x10"), B("\x48\x83\xc0\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xdff373, B("\x49\x83\xf8\x02"), B("\x49\x83\xf8\x04"), 4, "glass: any-bit loop 2 to 4 dwords", G_PARTS },
    { 0xe21083, B("\x8b\x44\x88\x10"), B("\x8b\x44\x88\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe23523, B("\x42\x09\x54\x80\x10"), B("\x42\x09\x54\x80\x18"), 5, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe23630, B("\x83\x60\x08\x00\x83\x60\x0c\x00\x83\x60\x10\x00\x83\x60\x14\x00"), B("\x0f\x57\xc0\x0f\x11\x40\x08\x0f\x11\x40\x18\x0f\x1f\x44\x00\x00"), 16, "glass: clear 32 bytes", G_PARTS },
    { 0xe23b09, B("\x42\x09\x54\x80\x10"), B("\x42\x09\x54\x80\x18"), 5, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe23c0a, B("\x42\x09\x54\x80\x10"), B("\x42\x09\x54\x80\x18"), 5, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe24934, B("\x42\x09\x54\x80\x10"), B("\x42\x09\x54\x80\x18"), 5, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe350a9, B("\x09\x5c\xb0\x10"), B("\x09\x5c\xb0\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe35304, B("\x42\x09\x54\x80\x10"), B("\x42\x09\x54\x80\x18"), 5, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe3f639, B("\x83\x60\x08\x00\x83\x60\x0c\x00\x83\x60\x10\x00\x83\x60\x14\x00"), B("\x0f\x57\xc0\x0f\x11\x40\x08\x0f\x11\x40\x18\x0f\x1f\x44\x00\x00"), 16, "glass: clear 32 bytes", G_PARTS },
    { 0xe41a8a, B("\x42\x09\x54\x80\x10"), B("\x42\x09\x54\x80\x18"), 5, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe53194, B("\x8b\x44\x88\x10"), B("\x8b\x44\x88\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe5bfcb, B("\x8b\x44\x88\x10"), B("\x8b\x44\x88\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xe5c002, B("\x09\x6c\x90\x10"), B("\x09\x6c\x90\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xf55b1c, B("\x21\x5c\xb0\x10"), B("\x21\x5c\xb0\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xf6d70a, B("\x48\x83\xf9\x02"), B("\x48\x83\xf9\x04"), 4, "glass: any-bit loop 2 to 4 dwords", G_PARTS },
    { 0xf94663, B("\x48\x83\xc0\x10"), B("\x48\x83\xc0\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0xf94672, B("\x48\x83\xf9\x02"), B("\x48\x83\xf9\x04"), 4, "glass: any-bit loop 2 to 4 dwords", G_PARTS },
    { 0xf97a0b, B("\x48\x83\xf9\x02"), B("\x48\x83\xf9\x04"), 4, "glass: any-bit loop 2 to 4 dwords", G_PARTS },
    { 0x1046b2b, B("\x8b\x44\x88\x10"), B("\x8b\x44\x88\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0x1070060, B("\x8b\x44\x88\x10"), B("\x8b\x44\x88\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0x107d1b8, B("\x8b\x44\x88\x10"), B("\x8b\x44\x88\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
    { 0x107ec5c, B("\x8b\x44\x88\x10"), B("\x8b\x44\x88\x18"), 4, "glass: B base +0x10 to +0x18", G_PARTS },
};

struct Hook { uint32_t rva; const unsigned char* expect; uint32_t len; void* detour; uintptr_t* resumeSlot; uint32_t resumeRva; const char* what; int group; };
static const Hook g_hooks[] = {
    { 0x1709a6b, B("\xba\xff\x00\x00\x00"),                     5, (void*)BoneRemapInit,    &g_resumeA,  0x1709ad1, "remap-init loop", G_BONES },
    { 0x1707aa2, B("\x41\xbc\x80\x00\x00\x00"),                 6, (void*)EntryInitExt,     &g_resumeB,  0x1707c30, "entry-init chunk", G_BONES },
    { 0x1709856, B("\x88\x84\x1d\xc0\x02\x00\x00"),             7, (void*)Table2WriteGuard, &g_resumeT2, 0x170985d, "table2 write guard", G_BONES },
    { 0x170227f, B("\x0f\xb7\x40\x5e\x49\x83\xc7\x0f"),         8, (void*)DecalGuard0,      &g_resumeD0, 0x1702287, "decal guard 0", G_BONES },
    { 0x170248a, B("\x44\x0f\xb7\x68\x5e\x49\x83\xc6\x0f"),     9, (void*)DecalGuard1,      &g_resumeD1, 0x1702493, "decal guard 1", G_BONES },
    { 0x17026ec, B("\x44\x8b\x70\x20\x48\x8b\x07"),             7, (void*)DecalGuard2,      &g_resumeD2, 0x17026f3, "decal guard 2", G_BONES },
    // Collision tree header capacity for vehicles with more than 64 physics
    // children. This is a physics child limit and not a bone limit.
    { 0x1546007, B("\x44\x0f\xb7\x62\x78"),                     5, (void*)BvhCloneCap,      &g_resumeBvh, 0x154600c, "bvh clone header capacity", G_PARTS },
    // Glass state. These three sites clear both bitsets. Two qword stores
    // leave no room for four, so each site is a hook.
    { 0xe24b1a, B("\x48\x89\x48\x08\x48\x89\x48\x10"),         8, (void*)GlassClearRcx,    &g_resumeG0, 0xe24b22, "glass: clear 32 bytes, zero in rcx", G_PARTS },
    { 0xf54103, B("\x4c\x89\x60\x08\x4c\x89\x60\x10"),         8, (void*)GlassClearR12,    &g_resumeG1, 0xf5410b, "glass: clear 32 bytes, zero in r12", G_PARTS },
    { 0xf559ba, B("\x4c\x89\x78\x08\x4c\x89\x78\x10"),         8, (void*)GlassClearR15,    &g_resumeG2, 0xf559c2, "glass: clear 32 bytes, zero in r15", G_PARTS },
};
#undef B

// ------------------------------------------------------------------ helpers
// One flat list, so the installer checks, unlocks and writes every chosen site together.
struct Site { unsigned char* at; const unsigned char* expect; unsigned char bytes[16]; uint32_t len; const char* what; DWORD old; int group; };
static const int kPatches = sizeof(g_patches) / sizeof(g_patches[0]);
static const int kHooks   = sizeof(g_hooks) / sizeof(g_hooks[0]);
static const int kSites   = kPatches + kHooks;
static Site g_sites[kSites];

static void BuildSites() {
    int n = 0;
    for (const BytePatch& p : g_patches) {
        Site& s = g_sites[n++];
        s.at = (unsigned char*)(g_base + p.rva); s.expect = p.expect;
        s.len = p.len; s.what = p.what; s.group = p.group;
        memcpy(s.bytes, p.patch, p.len);
    }
    for (const Hook& h : g_hooks) {
        Site& s = g_sites[n++];
        s.at = (unsigned char*)(g_base + h.rva); s.expect = h.expect;
        s.len = h.len; s.what = h.what; s.group = h.group;
        memset(s.bytes, 0x90, sizeof(s.bytes));   // PrepareHooks writes the E9 jump here
    }
}

static int CountMismatches(int group, bool log) {
    int bad = 0;
    for (const Site& s : g_sites)
        if (s.group == group && memcmp(s.at, s.expect, s.len) != 0) {
            ++bad;
            if (log) Log("MISMATCH %s @%p%s", s.what, s.at,
                         s.at[0] == 0xE9 ? ", already hooked by another mod?" : "");
        }
    return bad;
}

static unsigned char* AllocNearGame(uintptr_t base, size_t imageSize) {
    // rel32 reaches 0x7fffffff bytes either way. Stay within 0x6ffe0000 of
    // either end of the image.
    const uintptr_t kStep = 0x10000, kReach = 0x6ffe0000;
    const uintptr_t lo = base > kReach ? base - kReach : kStep;
    const uintptr_t hi = base + kReach;
    uintptr_t down = (base - kStep) & ~(kStep - 1);
    uintptr_t up   = (base + imageSize + kStep - 1) & ~(kStep - 1);
    while (down >= lo || up <= hi) {
        if (down >= lo) {
            void* p = VirtualAlloc((void*)down, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (p) return (unsigned char*)p;
            down -= kStep;
        }
        if (up <= hi) {
            void* p = VirtualAlloc((void*)up, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
            if (p) return (unsigned char*)p;
            up += kStep;
        }
    }
    return nullptr;
}

// Builds the trampoline slots and the E9 bytes. Does not touch game memory.
static bool PrepareHooks(size_t imageSize) {
    unsigned char* page = AllocNearGame(g_base, imageSize);
    if (!page) { Log("FAIL: no trampoline memory near game"); return false; }
    Log("trampoline page at %p", page);
    for (int i = 0; i < kHooks; ++i) {
        const Hook& h = g_hooks[i];
        Site& s = g_sites[kPatches + i];
        unsigned char* slot = page + i * 16;
        slot[0] = 0xFF; slot[1] = 0x25;
        *(uint32_t*)(slot + 2) = 0;
        *(void**)(slot + 6) = h.detour;
        *h.resumeSlot = g_base + h.resumeRva;
        const int64_t rel = (int64_t)(slot - (s.at + 5));
        if (rel != (int32_t)rel) { Log("FAIL: %s out of rel32 reach", h.what); return false; }
        const int32_t rel32 = (int32_t)rel;
        s.bytes[0] = 0xE9;
        memcpy(s.bytes + 1, &rel32, 4);
    }
    DWORD old;
    VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old);
    return true;
}

static void Relock(int n) {     // reverse order, because sites can share a page
    for (int i = n - 1; i >= 0; --i) {
        if (!g_apply[g_sites[i].group]) continue;
        DWORD tmp;
        if (!VirtualProtect(g_sites[i].at, g_sites[i].len, g_sites[i].old, &tmp))
            Log("WARN: protection not restored at %s: %lu", g_sites[i].what, GetLastError());
    }
}

// Every call that can fail happens before the first write.
// Only the sites of features marked in g_apply are touched.
static bool Commit() {
    for (int i = 0; i < kSites; ++i) {
        if (!g_apply[g_sites[i].group]) continue;
        if (!VirtualProtect(g_sites[i].at, g_sites[i].len, PAGE_EXECUTE_READWRITE, &g_sites[i].old)) {
            Log("FAIL: VirtualProtect %s: %lu", g_sites[i].what, GetLastError());
            Relock(i);
            return false;
        }
    }
    for (int g = 0; g < G_COUNT; ++g)
        if (g_apply[g] && CountMismatches(g, true)) { Relock(kSites); return false; }
    for (const Site& s : g_sites) if (g_apply[s.group]) memcpy(s.at, s.bytes, s.len);
    Relock(kSites);
    for (const Site& s : g_sites) {
        if (!g_apply[s.group]) continue;
        FlushInstructionCache(GetCurrentProcess(), s.at, s.len);
        Log("applied %s", s.what);
    }
    return true;
}

// ----------------------------------------------------------------- settings
// Reads UnifiedLimitAdjuster.ini beside the ASI and writes a default one when
// it is missing. A missing key counts as on.
static void LoadSettings() {
    char ini[MAX_PATH];
    strcpy(ini, g_logpath);
    char* s = strrchr(ini, '\\');
    if (!s || (s - ini) + 32 >= MAX_PATH) return;
    strcpy(s + 1, "UnifiedLimitAdjuster.ini");
    if (GetFileAttributesA(ini) == INVALID_FILE_ATTRIBUTES) {
        FILE* f = fopen(ini, "w");
        if (f) {
            fputs("; Unified Limit Adjuster settings. 1 = on, 0 = off.\n"
                  "; Switch a feature off when another mod already does the same job.\n"
                  "; Restart the game after a change. ula.log shows what was applied.\n"
                  "[Features]\n"
                  "; Vehicle bones 128 to 255\n"
                  "Bones255 = 1\n"
                  "; Vehicle physics parts 64 to 128\n"
                  "Parts128 = 1\n"
                  "; Vehicle extras 13 to 16\n"
                  "Extras16 = 1\n", f);
            fclose(f);
            Log("settings: wrote default UnifiedLimitAdjuster.ini");
        }
    }
    for (int g = 0; g < G_COUNT; ++g)
        g_on[g] = GetPrivateProfileIntA("Features", kGroupKey[g], 1, ini) != 0;
    g_extrasOn = GetPrivateProfileIntA("Features", "Extras16", 1, ini) != 0;
    Log("settings: Bones255=%d Parts128=%d Extras16=%d", g_on[G_BONES], g_on[G_PARTS], g_extrasOn);
}

// ------------------------------------------------------------------- extras
// Registers the bone names extra_13 to extra_16. The engine already handles
// ids 0x1b0 to 0x1b3. Only the four names are missing from the shared table
// that maps bone names to ids. No code is patched.
struct NameId { const char* name; uint64_t id; };
static const struct { const char* name; uint64_t id; uint16_t tag; } g_extras[] = {
    { "extra_13", 0x1b0, 0x2a5d },
    { "extra_14", 0x1b1, 0x2a5e },
    { "extra_15", 0x1b2, 0x2a5f },
    { "extra_16", 0x1b3, 0x2a60 },
};
static const uint32_t kNameTable = 0x1e08550, kNameTablePtr = 0x1e10820;
static const uint32_t kTagArray = 0x28543c0, kStructSingleton = 0x2854a50;
static const int kSlots = 0x284;
static int g_extrasState = 0;   // 0 = not attempted, 1 = done, 2 = refused

static bool InImage(const void* p, size_t imageSize) {
    return (uintptr_t)p >= g_base && (uintptr_t)p < g_base + imageSize - 16;
}
static bool SlotIs(const NameId* t, int slot, const char* name, uint64_t id, size_t imageSize) {
    return InImage(t[slot].name, imageSize) && strcmp(t[slot].name, name) == 0 && t[slot].id == id;
}

// Returns false only when the table is not readable yet. The caller retries later.
static bool RegisterExtras(size_t imageSize, const char* when) {
    if (g_extrasState) return true;
    NameId* t = (NameId*)(g_base + kNameTable);
    uint16_t* tags = (uint16_t*)(g_base + kTagArray);
    if (*(uintptr_t*)(g_base + kNameTablePtr) != (uintptr_t)t) return false;
    if (!SlotIs(t, 404, "extra_1", 0x1a4, imageSize) ||
        !SlotIs(t, 415, "extra_12", 0x1af, imageSize) ||
        !SlotIs(t, 608, "ram_4mod", 0x26d, imageSize)) {
        g_extrasState = 2;
        Log("extras: name table does not match build 3889. Not registered.");
        return true;
    }
    int first = 0;
    bool have[4] = { false, false, false, false };
    for (; first < kSlots && t[first].name; ++first)
        for (int i = 0; i < 4; ++i)
            if (t[first].id == g_extras[i].id ||
                (InImage(t[first].name, imageSize) && strcmp(t[first].name, g_extras[i].name) == 0))
                have[i] = true;
    int need = 0;
    for (bool h : have) if (!h) ++need;
    if (!need) { g_extrasState = 1; Log("extras: 13 to 16 already registered by another mod"); return true; }
    if (first + need > kSlots - 1) {           // last slot must stay a null terminator
        g_extrasState = 2;
        Log("extras: no room in name table, first free slot %d. Not registered.", first);
        return true;
    }
    DWORD oldT, oldG, tmp;
    if (!VirtualProtect(&t[first], need * sizeof(NameId), PAGE_READWRITE, &oldT) ||
        !VirtualProtect(&tags[first], need * sizeof(uint16_t), PAGE_READWRITE, &oldG)) {
        g_extrasState = 2;
        Log("extras: VirtualProtect failed with %lu. Not registered.", GetLastError());
        return true;
    }
    const bool ctorRan = *(uintptr_t*)(g_base + kStructSingleton) != 0;
    int slotOf[4], n = 0;
    for (int i = 0; i < 4; ++i) slotOf[i] = have[i] ? -1 : first + n++;
    for (int i = 0; i < 4; ++i) if (slotOf[i] >= 0) tags[slotOf[i]] = g_extras[i].tag;
    for (int i = 0; i < 4; ++i) if (slotOf[i] >= 0) t[slotOf[i]].id = g_extras[i].id;
    // Write the names last, highest slot first. The loader stops at the first
    // null name, so the name in the first free slot makes all four visible.
    for (int i = 3; i >= 0; --i) if (slotOf[i] >= 0) t[slotOf[i]].name = g_extras[i].name;
    VirtualProtect(&t[first], need * sizeof(NameId), oldT, &tmp);
    VirtualProtect(&tags[first], need * sizeof(uint16_t), oldG, &tmp);
    g_extrasState = 1;
    for (int i = 0; i < 4; ++i)
        if (slotOf[i] >= 0)
            Log("extras: %s in slot %d, id 0x%llx, tag 0x%04x", g_extras[i].name, slotOf[i],
                (unsigned long long)g_extras[i].id, g_extras[i].tag);
    Log("extras: registered %d, %s, table already hashed: %s", need, when, ctorRan ? "yes" : "no");
    if (ctorRan) Log("extras: WARN vehicle models loaded before this point will not see extras 13 to 16");
    return true;
}

static size_t ImageSize() {
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)g_base;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(g_base + dos->e_lfanew);
    return nt->OptionalHeader.SizeOfImage;
}

// ------------------------------------------------------------------- worker
static DWORD WINAPI Worker(LPVOID) {
    if (!g_base) return 1;
    const size_t len = ImageSize();
    if (len < 0x2854a58) { Log("image too small, not build 3889, nothing changed"); return 2; }
    if (g_extrasOn && !g_extrasState && !RegisterExtras(len, "late"))
        Log("extras: name table not readable. Not registered.");
    g_fill = g_base + 0x1881a50;
    BuildSites();

    // Wait until the sites of every enabled feature are decrypted. Once at
    // least half of all sites match, the code is decrypted, so a site that
    // still differs after a short grace period was changed by another mod.
    int matched = 0;
    for (int tries = 0, grace = 0; ; ++tries) {
        matched = 0;
        for (const Site& s : g_sites) if (memcmp(s.at, s.expect, s.len) == 0) ++matched;
        bool pending = false;
        for (int g = 0; g < G_COUNT; ++g) if (g_on[g] && CountMismatches(g, false)) pending = true;
        if (!pending || tries >= 240) break;
        if (matched * 2 >= kSites && ++grace > 4) break;
        Sleep(500);
    }
    if (matched * 2 < kSites) {
        for (int g = 0; g < G_COUNT; ++g) CountMismatches(g, true);
        Log("sites do not match build 3889, nothing changed");
        return 2;
    }

    int applied = 0, refused = 0;
    for (int g = 0; g < G_COUNT; ++g) {
        int count = 0;
        for (const Site& s : g_sites) if (s.group == g) ++count;
        if (!g_on[g]) { Log("%s: off in UnifiedLimitAdjuster.ini", kGroupKey[g]); continue; }
        if (CountMismatches(g, true)) {
            Log("%s: skipped, another mod has changed this code. Nothing in this feature was changed.", kGroupKey[g]);
            refused += count;
            continue;
        }
        g_apply[g] = true;
        applied += count;
    }
    Log("base=%p, %d of %d sites match", (void*)g_base, matched, kSites);

    if (applied && (!PrepareHooks(len) || !Commit())) {
        Log("=== ULA aborted: no code sites changed ===");
        return 3;
    }
    for (int g = 0; g < G_COUNT; ++g) if (g_apply[g]) Log("%s: applied", kGroupKey[g]);
    Log("=== ULA done: %d applied, %d refused ===", applied, refused);
    return refused ? 4 : 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, g_logpath, MAX_PATH);
        char* s = strrchr(g_logpath, '\\');
        if (s) strcpy(s + 1, "ula.log"); else g_logpath[0] = 0;
        Log("=== ULA 0.1.0 starting ===");
        LoadSettings();
        g_base = (uintptr_t)GetModuleHandleW(nullptr);
        // The name table is plain data, so register extras here, before the
        // game hashes the table. If it is not readable yet the worker retries.
        if (!g_extrasOn) Log("Extras16: off in UnifiedLimitAdjuster.ini");
        else if (g_base && ImageSize() >= 0x2854a58) RegisterExtras(ImageSize(), "early");
        HANDLE t = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
