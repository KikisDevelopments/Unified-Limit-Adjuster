// UnifiedLimitAdjuster.asi for GTA V Legacy, Steam build 3889.
// Raises the vehicle bone limit from 128 to 255 and the physics child limit
// from 64 to 128, registers the bone names extra_13 to extra_16, and makes
// room for more add-on vehicle models.
// Extras26 adds extra_17 to extra_26.
// DecalsHighBones puts vehicle decals on bones 128 to 254.
// NamedBoneGuard keeps a car with a named bone above 127 from hanging the game.
// AutoBoneFix, off by default, repairs such cars while they load.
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
#include <intrin.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdarg>

static char g_logpath[MAX_PATH] = {0};
static SRWLOCK g_logLock = SRWLOCK_INIT;      // several ULA threads log, game threads never do
static void Log(const char* fmt, ...) {
    if (!g_logpath[0]) return;
    AcquireSRWLockExclusive(&g_logLock);
    FILE* f = fopen(g_logpath, "a");
    if (f) {
        va_list ap; va_start(ap, fmt);
        vfprintf(f, fmt, ap); va_end(ap);
        fputc('\n', f); fclose(f);
    }
    ReleaseSRWLockExclusive(&g_logLock);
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
// Wheel draw mask.
extern "C" uintptr_t g_buildMask = 0; // 0x574f40, game routine that builds the two child masks
extern "C" uintptr_t g_resumeW0 = 0; // 0x55bfc9
extern "C" uintptr_t g_resumeW1 = 0; // 0x55d71a
extern "C" void MaskSiteGeneric(void);
extern "C" void MaskSiteModded(void);
// Vehicle model pool.
extern "C" uintptr_t g_resumePool = 0; // 0x632648
extern "C" int32_t g_poolFloor = 768;  // smallest pool size the detour lets through
extern "C" volatile int32_t g_poolFound = INT32_MIN;  // size the game asked for, set by the detour
extern "C" void ModelPoolFloor(void);

extern "C" void BoneRemapInit(void);
extern "C" void EntryInitExt(void);
extern "C" void DecalGuard0(void);
extern "C" void DecalGuard1(void);
extern "C" void DecalGuard2(void);
extern "C" void Table2WriteGuard(void);

// Extras 17 to 26
extern "C" uintptr_t g_rand = 0;         // 0x18808b0, the game's random number routine
extern "C" uintptr_t g_resumeReq = 0;    // 0xf75e00
extern "C" uintptr_t g_boneNext = 0;     // 0x652883
extern "C" uintptr_t g_boneClear = 0;    // 0x65289a
extern "C" uintptr_t g_boneKeep = 0;     // 0x6528ad
extern "C" void RequiredPick(void);
extern "C" void BoneMaskSplit(void);

// Decals on bones 128 to 254
extern "C" uintptr_t g_resumeWord = 0;   // 0x170806e
extern "C" uintptr_t g_resumeReset = 0;  // 0x171043a
extern "C" uint32_t g_decalUsed = 0;     // bytes used in g_decalMats, set to 0 by the reset detour
extern "C" void BoneRemapHigh(void);
extern "C" void EntryInitHigh(void);
extern "C" void DecalBoneWord(void);
extern "C" void DecalArenaReset(void);

// Named bones at index 128 and up
extern "C" uintptr_t g_resumeNamed = 0;  // 0x652267
extern "C" void NamedBoneStore(void);

// --------------------------------------------------------------- patch data
// Features that patch code. Extras 13 to 16 are data only and are handled apart.
enum { G_BONES, G_PARTS, G_POOL, G_COUNT };
static const char* const kGroupKey[G_COUNT] = { "Bones255", "Parts128", "AddonCapacity" };
static bool g_on[G_COUNT] = { true, true, true };   // from the ini
static bool g_extrasOn = true;                // from the ini
static bool g_x26On = false;                  // from the ini, extras 17 to 26
static bool g_decalsOn = false;               // from the ini, decals on bones 128 to 254
static bool g_namedOn = true;                 // from the ini, named bones above 127 count as missing
static bool g_fixOn = false;                  // from the ini, repairs cars with more than 128 bones at load
static bool g_apply[G_COUNT] = { false, false, false };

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
    // Break record. The break test clears a 0x400-byte record: 0x24 bytes,
    // then one 4-byte value per physics group. The game clears 8 bytes per
    // group, so 124 or more groups run past the end and destroy saved
    // registers of the caller. Clear 4 bytes per group. Only the byte at
    // 0x1224f21 changes.
    { 0x1224f1e, B("\x49\xc1\xe0\x03"), B("\x49\xc1\xe0\x02"), 4, "break record: clear 4 bytes per group", G_PARTS },
};

struct Hook { uint32_t rva; const unsigned char* expect; uint32_t len; void* detour; uintptr_t* resumeSlot; uint32_t resumeRva; const char* what; int group; };
static const Hook g_hooks[] = {
    { 0x1709a6b, B("\xba\xff\x00\x00\x00"),                     5, (void*)BoneRemapInit,    &g_resumeA,  0x1709ad1, "remap-init loop", G_BONES },
    { 0x1707aa2, B("\x41\xbc\x80\x00\x00\x00"),                 6, (void*)EntryInitExt,     &g_resumeB,  0x1707c30, "entry-init chunk", G_BONES },
    { 0x1709856, B("\x88\x84\x1d\xc0\x02\x00\x00"),             7, (void*)Table2WriteGuard, &g_resumeT2, 0x170985d, "table2 write guard", G_BONES },
    // The decal guards skip decals on bones 128 and up. DecalsHighBones replaces
    // the three functions they sit in, so with that feature on they never run.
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
    // Wheel draw mask. The game marks broken physics children in a 64-bit
    // mask, so child w+64 breaking off also hides the wheel at child w. Both
    // calls of the mask builder go through a detour that repairs the mask on
    // vehicles with more than 64 children.
    { 0x55bfc4, B("\xe8\x77\x8f\x01\x00"),                     5, (void*)MaskSiteGeneric,  &g_resumeW0, 0x55bfc9, "wheel draw mask", G_PARTS },
    { 0x55d715, B("\xe8\x26\x78\x01\x00"),                     5, (void*)MaskSiteModded,   &g_resumeW1, 0x55d71a, "wheel draw mask, tuned vehicle", G_PARTS },
    // Vehicle model pool. Stock has 640 places for add-on and DLC vehicle
    // models and nearly all are used. This must be in place before the game
    // creates the pool. See the vehicle model pool section below.
    { 0x632641, B("\x44\x8b\x83\x24\x03\x00\x00"),             7, (void*)ModelPoolFloor,   &g_resumePool, 0x632648, "vehicle model pool, at least 768", G_POOL },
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
// Runs once. AddonCapacity can need it before the other features do.
static bool PrepareHooks(size_t imageSize) {
    static bool ready = false;
    if (ready) return true;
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
    ready = true;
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
// it is missing. A missing key counts as on, except AutoBoneFix, which counts
// as off.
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
                  "; Bullet holes and scrapes on bones 128 to 254. Needs Bones255\n"
                  "DecalsHighBones = 1\n"
                  "; Vehicle physics parts 64 to 128\n"
                  "Parts128 = 1\n"
                  "; Vehicle extras 13 to 16\n"
                  "Extras16 = 1\n"
                  "; Vehicle extras 17 to 26. Needs Extras16\n"
                  "Extras26 = 1\n"
                  "; Room for add-on vehicle models, 640 to at least 768.\n"
                  "; A larger value in your gameconfig is kept.\n"
                  "AddonCapacity = 1\n"
                  "; A bone the game knows by name (wheel, chassis, exhaust ...) above 127 counts as missing\n"
                  "; and is listed in ula.log. Without this such a car can freeze the game\n"
                  "NamedBoneGuard = 1\n"
                  "; Repairs cars with more than 128 bones while they load: bone order and mesh bone lists.\n"
                  "; The files are not changed. Needs Bones255. New, so it is off by default\n"
                  "AutoBoneFix = 0\n", f);
            fclose(f);
            Log("settings: wrote default UnifiedLimitAdjuster.ini");
        }
    }
    for (int g = 0; g < G_COUNT; ++g)
        g_on[g] = GetPrivateProfileIntA("Features", kGroupKey[g], 1, ini) != 0;
    g_extrasOn = GetPrivateProfileIntA("Features", "Extras16", 1, ini) != 0;
    Log("settings: Bones255=%d Parts128=%d Extras16=%d", g_on[G_BONES], g_on[G_PARTS], g_extrasOn);
    g_x26On = GetPrivateProfileIntA("Features", "Extras26", 1, ini) != 0;
    Log("settings: Extras26=%d", g_x26On);
    Log("settings: AddonCapacity=%d", g_on[G_POOL]);
    g_decalsOn = GetPrivateProfileIntA("Features", "DecalsHighBones", 1, ini) != 0;
    Log("settings: DecalsHighBones=%d", g_decalsOn);
    g_namedOn = GetPrivateProfileIntA("Features", "NamedBoneGuard", 1, ini) != 0;
    Log("settings: NamedBoneGuard=%d", g_namedOn);
    g_fixOn = GetPrivateProfileIntA("Features", "AutoBoneFix", 0, ini) != 0;
    Log("settings: AutoBoneFix=%d", g_fixOn);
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
// Measurement for extras 17 to 26: that patch must be in place before the game
// loads its vehicle colour data. This pointer is null until then.
static const uint32_t kCarcolsKits = 0x24e4460;
static DWORD g_t0 = 0;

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

// --------------------------------------------------------- extras 17 to 26
// The game finds extra N at bone id 0x1a3 + N, so the ten new extras need ids
// 0x1b4 to 0x1bd. Those ids belong to break_extra_1 to 10, and to six
// helicopter parts. They move to the free ids 0x48 to 0x51. Code, id lists
// and names must change together, so all of it is one transaction.
#define B(s) ((const unsigned char*)(s))
struct X26Patch { uint32_t rva; const unsigned char* expect; const unsigned char* patch; uint32_t len; const char* what; };
static const X26Patch g_x26Patches[] = {
    // Loops over the extras end at id 0x1bd instead of 0x1b3.
    { 0x636dfc, B("\xb8\xb3\x01\x00\x00"), B("\xb8\xbd\x01\x00\x00"), 5, "bone setup" },
    { 0x63a4cc, B("\x48\x81\xfb\xb3\x01\x00\x00"), B("\x48\x81\xfb\xbd\x01\x00\x00"), 7, "fragment group setup" },
    { 0x77b879, B("\x49\x81\xfc\xb3\x01\x00\x00"), B("\x49\x81\xfc\xbd\x01\x00\x00"), 7, "hide matrices" },
    { 0xf23619, B("\x48\x81\xfa\xb3\x01\x00\x00"), B("\x48\x81\xfa\xbd\x01\x00\x00"), 7, "part break" },
    { 0xf348eb, B("\x49\x81\xf8\xb3\x01\x00\x00"), B("\x49\x81\xf8\xbd\x01\x00\x00"), 7, "bone to extra" },
    { 0xf734a8, B("\x81\xff\xb3\x01\x00\x00"), B("\x81\xff\xbd\x01\x00\x00"), 6, "collision (one model)" },
    { 0xf743ac, B("\x81\xfe\xb3\x01\x00\x00"), B("\x81\xfe\xbd\x01\x00\x00"), 6, "collision" },
    { 0xf75863, B("\x41\x81\xf8\xb3\x01\x00\x00"), B("\x41\x81\xf8\xbd\x01\x00\x00"), 7, "spawn selection" },
    { 0xf75bbe, B("\x48\x81\xfa\xb3\x01\x00\x00"), B("\x48\x81\xfa\xbd\x01\x00\x00"), 7, "spawn selection" },
    { 0xf75d89, B("\x48\x81\xfa\xb3\x01\x00\x00"), B("\x48\x81\xfa\xbd\x01\x00\x00"), 7, "spawn selection" },
    { 0xf75f13, B("\x49\x81\xf8\xb3\x01\x00\x00"), B("\x49\x81\xf8\xbd\x01\x00\x00"), 7, "spawn: parent extra" },
    { 0xf75f3b, B("\x48\x81\xfa\xb3\x01\x00\x00"), B("\x48\x81\xfa\xbd\x01\x00\x00"), 7, "spawn: parent extra" },
    { 0xf760d6, B("\x48\x81\xfe\xb3\x01\x00\x00"), B("\x48\x81\xfe\xbd\x01\x00\x00"), 7, "remove parts of off extras" },
    { 0xf76f04, B("\x48\x81\xff\xb3\x01\x00\x00"), B("\x48\x81\xff\xbd\x01\x00\x00"), 7, "lights on off extras" },
    { 0xf93ce1, B("\x49\x81\xfc\xb3\x01\x00\x00"), B("\x49\x81\xfc\xbd\x01\x00\x00"), 7, "hide matrices" },
    { 0xf93dd2, B("\x49\x81\xfc\xb3\x01\x00\x00"), B("\x49\x81\xfc\xbd\x01\x00\x00"), 7, "hide matrices" },
    { 0xf94601, B("\x49\x81\xfe\xb3\x01\x00\x00"), B("\x49\x81\xfe\xbd\x01\x00\x00"), 7, "per-extra effects" },
    { 0x101be09, B("\x81\xfa\xb3\x01\x00\x00"), B("\x81\xfa\xbd\x01\x00\x00"), 6, "include groups" },
    { 0x101bef7, B("\x81\xfb\xb3\x01\x00\x00"), B("\x81\xfb\xbd\x01\x00\x00"), 6, "collision on" },
    { 0x112737, B("\x81\xfb\xb3\x01\x00\x00"), B("\x81\xfb\xbd\x01\x00\x00"), 6, "replay apply" },
    { 0x149902, B("\x81\xfb\xb3\x01\x00\x00"), B("\x81\xfb\xbd\x01\x00\x00"), 6, "replay record" },
    // Range checks on the extra number, 16 to 26.
    { 0x1014cce, B("\x83\xff\x0f"), B("\x83\xff\x19"), 3, "TurnOffExtra" },
    { 0xd84bc6, B("\x83\xf9\x0f"), B("\x83\xf9\x19"), 3, "DOES_EXTRA_EXIST" },
    { 0xd8d4b0, B("\x83\xf9\x0f"), B("\x83\xf9\x19"), 3, "extra broken off native" },
    { 0xd8ec49, B("\x83\xf9\x0f"), B("\x83\xf9\x19"), 3, "IS_VEHICLE_EXTRA_TURNED_ON" },
    { 0xdb0fbc, B("\x83\xf9\x0f"), B("\x83\xf9\x19"), 3, "SET_VEHICLE_EXTRA" },
    { 0x653b8b, B("\x83\xf9\x0f"), B("\x83\xf9\x19"), 3, "mod kit" },
    { 0x653bc3, B("\x83\xf8\x0f"), B("\x83\xf8\x19"), 3, "mod kit" },
    { 0x653c38, B("\x83\xf8\x0f"), B("\x83\xf8\x19"), 3, "mod kit" },
    { 0x653c9c, B("\x83\xf8\x0f"), B("\x83\xf8\x19"), 3, "mod kit" },
    { 0x654a15, B("\x83\xf9\x0f"), B("\x83\xf9\x19"), 3, "mod kit" },
    { 0x654b8b, B("\x83\xf9\x0f"), B("\x83\xf9\x19"), 3, "mod kit" },
    // break_extra_1 to 10 move from ids 0x1b4..0x1bd to 0x48..0x51. The first
    // patch also starts the mod_col loop, which took its start from the old end.
    { 0x636e5b, B("\xb8\xbd\x01\x00\x00\x66\x3b\xd8\x7e\xc3\x8d\x58\x01"), B("\x80\xfb\x51\x7e\xc8\xbb\xbe\x01\x00\x00\x0f\x1f\x00"), 13, "break_extra setup end, mod_col setup start" },
    { 0x636e23, B("\xbb\xb4\x01\x00\x00"), B("\xbb\x48\x00\x00\x00"), 5, "break_extra setup start" },
    { 0xf777d7, B("\xba\xb4\x01\x00\x00"), B("\xba\x48\x00\x00\x00"), 5, "break_extra presence start" },
    { 0xf77805, B("\x48\x81\xfa\xbd\x01\x00\x00"), B("\x48\x81\xfa\x51\x00\x00\x00"), 7, "break_extra presence end" },
    // Helicopter parts that share the break_extra ids.
    { 0x3e096e, B("\x44\x0f\xbe\xb8\xc5\x01\x00\x00"), B("\x44\x0f\xbe\xb8\x59\x00\x00\x00"), 8, "heli bone 1b5" },
    { 0x3e0a1c, B("\x44\x0f\xbe\xb8\xc4\x01\x00\x00"), B("\x44\x0f\xbe\xb8\x58\x00\x00\x00"), 8, "heli bone 1b4" },
    { 0xf92606, B("\x44\x0f\xbe\x81\xc4\x01\x00\x00"), B("\x44\x0f\xbe\x81\x58\x00\x00\x00"), 8, "heli bone 1b4" },
    { 0xf92654, B("\x44\x0f\xbe\x80\xc5\x01\x00\x00"), B("\x44\x0f\xbe\x80\x59\x00\x00\x00"), 8, "heli bone 1b5" },
    { 0xf96ac6, B("\x0f\xbe\xb8\xc9\x01\x00\x00"), B("\x0f\xbe\xb8\x5d\x00\x00\x00"), 7, "heli bone 1b9" },
    { 0xf96b1d, B("\x0f\xbe\xb8\xc8\x01\x00\x00"), B("\x0f\xbe\xb8\x5c\x00\x00\x00"), 7, "heli bone 1b8" },
    { 0xf96a21, B("\xbf\xb9\x01\x00\x00"), B("\xbf\x4d\x00\x00\x00"), 5, "heli bone 1b9" },
    { 0xf96a6e, B("\xbf\xb8\x01\x00\x00"), B("\xbf\x4c\x00\x00\x00"), 5, "heli bone 1b8" },
    { 0xf96c57, B("\x41\xb8\xb6\x01\x00\x00"), B("\x41\xb8\x4a\x00\x00\x00"), 6, "heli bone 1b6" },
    { 0xf96c6e, B("\x41\xb8\xb7\x01\x00\x00"), B("\x41\xb8\x4b\x00\x00\x00"), 6, "heli bone 1b7" },
    // Exhaust loops ran to id 0x57. No exhaust_17 to 32 exists, so end at 0x47.
    { 0x344a7d, B("\x83\xfe\x57"), B("\x83\xfe\x47"), 3, "exhaust loop" },
    { 0xe4b43f, B("\x83\xfe\x57"), B("\x83\xfe\x47"), 3, "exhaust loop" },
    { 0xe6045f, B("\x83\xff\x57"), B("\x83\xff\x47"), 3, "exhaust loop" },
    { 0xe613a6, B("\x41\x83\xfe\x57"), B("\x41\x83\xfe\x47"), 4, "exhaust loop" },
    { 0xe63aaa, B("\x83\xff\x57"), B("\x83\xff\x47"), 3, "exhaust loop" },
    { 0xe64250, B("\x83\xfe\x57"), B("\x83\xfe\x47"), 3, "exhaust loop" },
    { 0xd8691b, B("\x83\xfa\x57"), B("\x83\xfa\x47"), 3, "exhaust native" },
};
static const struct { uint32_t rva; const unsigned char* expect; uint32_t len; void* detour; const char* what; } g_x26Hooks[] = {
    { 0xf75daf, B("\x41\x8b\xde\x41\x8b\xce"), 6, (void*)RequiredPick,  "required extras pick" },
    { 0x65287d, B("\x49\x83\xfa\x47\x76\x17"), 6, (void*)BoneMaskSplit, "bone mask split" },
};
#undef B

// Runs of bone ids in game data. Each run holds 0x1b4, 0x1b5 and so on.
static const uint32_t kOldBreakId = 0x1b4, kNewBreakId = 0x48;
static const struct { uint32_t rva, stride, size, count; const char* what; } g_x26Ids[] = {
    { 0x1e09f58, 16, 8, 10, "bone table break_extra id" },
    { 0x1e0fb48, 16, 8,  6, "helicopter bone table id" },
    { 0x1e0d7d0,  4, 4, 10, "id list 1" },
    { 0x1e12774,  4, 4, 10, "id list 2" },
    { 0x1e1288c,  4, 4, 10, "id list 3" },
    { 0x1d6a01c,  8, 4, 10, "carcols break_extra id" },
};
// carcols.meta names. The entries of exhaust_17 to 28, which no bone uses, are
// renamed. Each entry is a name hash and a bone id.
static const struct { uint32_t rva; uint32_t expect[2]; uint32_t patch[2]; } g_x26Names[] = {
    { 0x1d69f28, { 0xfcc1d99c, 0x48 }, { 0x59655ac7, 0x1b2 } },  // extra_15
    { 0x1d69f30, { 0x17330e86, 0x49 }, { 0x6b36fe6a, 0x1b3 } },  // extra_16
    { 0x1d69f38, { 0x5191833e, 0x4a }, { 0x59105a11, 0x1b4 } },  // extra_17
    { 0x1d69f40, { 0xa810a853, 0x4b }, { 0x6b65febc, 0x1b5 } },  // extra_18
    { 0x1d69f48, { 0x628b9d4e, 0x4c }, { 0xfea5253c, 0x1b6 } },  // extra_19
    { 0x1d69f50, { 0x7562c2fc, 0x4d }, { 0x288e79fe, 0x1b7 } },  // extra_20
    { 0x1d69f58, { 0xbef5d621, 0x4e }, { 0xf5de14aa, 0x1b8 } },  // extra_21
    { 0x1d69f60, { 0xd1c3fbbd, 0x4f }, { 0x678677f9, 0x1b9 } },  // extra_22
    { 0x1d69f68, { 0x2b822f3c, 0x50 }, { 0x58ac5a45, 0x1ba } },  // extra_23
    { 0x1d69f70, { 0x3a08cc49, 0x51 }, { 0x4aeabec2, 0x1bb } },  // extra_24
    { 0x1d69f78, { 0x849a616b, 0x52 }, { 0x2c37815c, 0x1bc } },  // extra_25
    { 0x1d69f80, { 0x16e305fe, 0x53 }, { 0x9e23e537, 0x1bd } },  // extra_26
};
static const struct { const char* name; uint64_t id; uint16_t tag; } g_x26Extras[] = {
    { "extra_17", 0x1b4, 0x2a61 },
    { "extra_18", 0x1b5, 0x2a62 },
    { "extra_19", 0x1b6, 0x2a63 },
    { "extra_20", 0x1b7, 0x2a6a },
    { "extra_21", 0x1b8, 0x2a6b },
    { "extra_22", 0x1b9, 0x2a6c },
    { "extra_23", 0x1ba, 0x2a6d },
    { "extra_24", 0x1bb, 0x2a6e },
    { "extra_25", 0x1bc, 0x2a6f },
    { "extra_26", 0x1bd, 0x2a70 },
};
static const int kX26FirstSlot = 613;   // right after extra_16

template <typename T, int N> constexpr int CountOf(const T (&)[N]) { return N; }
static const int kX26Patches = CountOf(g_x26Patches), kX26Hooks = CountOf(g_x26Hooks);
static const int kX26Code    = kX26Patches + kX26Hooks;
static const int kX26IdWords = 56, kX26Names = CountOf(g_x26Names), kX26Extras = CountOf(g_x26Extras);
static const int kX26Total   = kX26Code + kX26IdWords + kX26Names + 2 * kX26Extras;

// Code sites come first. The table slots come last, highest slot first, so the
// name in the first free slot is the final write and makes all ten visible.
struct X26Site { unsigned char* at; unsigned char expect[16]; unsigned char bytes[16]; uint32_t len; const char* what; DWORD old; };
static X26Site g_x26Sites[kX26Total];
static int g_x26Built = 0;
enum { X26_WAIT, X26_DONE, X26_REFUSED, X26_SKIPPED };
static int g_x26State = X26_WAIT;

static void X26Add(uint32_t rva, const void* expect, const void* bytes, uint32_t len, const char* what) {
    if (g_x26Built >= kX26Total) { ++g_x26Built; return; }   // caught by the count check
    X26Site& s = g_x26Sites[g_x26Built++];
    s.at = (unsigned char*)(g_base + rva); s.len = len; s.what = what;
    memcpy(s.expect, expect, len);
    memcpy(s.bytes, bytes, len);
}

static void X26Build() {
    unsigned char nops[16], zero[16] = { 0 };
    memset(nops, 0x90, sizeof(nops));          // X26PrepareHooks writes the E9 jump here
    for (const auto& p : g_x26Patches) X26Add(p.rva, p.expect, p.patch, p.len, p.what);
    for (const auto& h : g_x26Hooks)   X26Add(h.rva, h.expect, nops, h.len, h.what);
    for (const auto& r : g_x26Ids)
        for (uint32_t i = 0; i < r.count; ++i) {
            const uint64_t from = kOldBreakId + i, to = kNewBreakId + i;
            X26Add(r.rva + i * r.stride, &from, &to, r.size, r.what);
        }
    for (const auto& n : g_x26Names) X26Add(n.rva, n.expect, n.patch, 8, "carcols extra name");
    for (int i = kX26Extras - 1; i >= 0; --i)
        X26Add(kTagArray + (kX26FirstSlot + i) * 2, zero, &g_x26Extras[i].tag, 2, "bone name tag slot");
    for (int i = kX26Extras - 1; i >= 0; --i) {
        const NameId e = { g_x26Extras[i].name, g_x26Extras[i].id };
        X26Add(kNameTable + (kX26FirstSlot + i) * 16, zero, &e, 16, "bone name slot");
    }
}

static int X26Mismatches(int from, int to, bool log) {
    int bad = 0;
    for (int i = from; i < to; ++i) {
        const X26Site& s = g_x26Sites[i];
        if (memcmp(s.at, s.expect, s.len) == 0) continue;
        ++bad;
        if (log) Log("Extras26: MISMATCH %s @%p (game +0x%llx)", s.what, s.at,
                     (unsigned long long)((uintptr_t)s.at - g_base));
    }
    return bad;
}

// Slots 609 to 612 must hold extras 13 to 16, in any order, so that no gap
// hides the new names from the game.
static bool X26SlotsBefore() {
    const NameId* t = (const NameId*)(g_base + kNameTable);
    unsigned seen = 0;
    for (int slot = kX26FirstSlot - 4; slot < kX26FirstSlot; ++slot)
        if (t[slot].name && t[slot].id >= 0x1b0 && t[slot].id <= 0x1b3) seen |= 1u << (t[slot].id - 0x1b0);
    return seen == 15;
}

static bool X26PrepareHooks(size_t imageSize) {
    unsigned char* page = AllocNearGame(g_base, imageSize);
    if (!page) { Log("Extras26: no trampoline memory near game"); return false; }
    Log("Extras26: trampoline page at %p", page);
    g_rand      = g_base + 0x18808b0;
    g_resumeReq = g_base + 0xf75e00;
    g_boneNext  = g_base + 0x652883;
    g_boneClear = g_base + 0x65289a;
    g_boneKeep  = g_base + 0x6528ad;
    for (int i = 0; i < kX26Hooks; ++i) {
        X26Site& s = g_x26Sites[kX26Patches + i];
        unsigned char* slot = page + i * 16;
        slot[0] = 0xFF; slot[1] = 0x25;
        memset(slot + 2, 0, 4);
        memcpy(slot + 6, &g_x26Hooks[i].detour, 8);
        const int64_t rel = (int64_t)(slot - (s.at + 5));
        if (rel != (int32_t)rel) { Log("Extras26: %s out of rel32 reach", s.what); return false; }
        const int32_t rel32 = (int32_t)rel;
        s.bytes[0] = 0xE9;
        memcpy(s.bytes + 1, &rel32, 4);
    }
    DWORD old;
    if (!VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old)) {
        Log("Extras26: trampoline page not executable: %lu", GetLastError());
        return false;
    }
    return true;
}

static void X26Relock(int n) {     // reverse order, because sites can share a page
    for (int i = n - 1; i >= 0; --i) {
        DWORD tmp;
        if (!VirtualProtect(g_x26Sites[i].at, g_x26Sites[i].len, g_x26Sites[i].old, &tmp))
            Log("WARN: protection not restored at %s: %lu", g_x26Sites[i].what, GetLastError());
    }
}

static bool CarcolsLoaded() { return *(volatile uintptr_t*)(g_base + kCarcolsKits) != 0; }

static void X26Refuse(const char* why) {
    g_x26State = X26_REFUSED;
    Log("Extras26: skipped, %s. Nothing in this feature was changed.", why);
}

// Tries to apply extras 17 to 26. Returns quietly while the code is not
// readable yet, and the caller retries. With last set it decides either way.
static void TryExtras26(size_t imageSize, const char* when, bool last) {
    if (!g_x26On || g_x26State != X26_WAIT) return;
    if (!g_extrasOn) {
        g_x26State = X26_SKIPPED;
        Log("Extras26: skipped, it needs Extras16 and Extras16 is off in UnifiedLimitAdjuster.ini");
        return;
    }
    if (g_extrasState == 2) { X26Refuse("extras 13 to 16 could not be registered"); return; }
    if (CarcolsLoaded()) { X26Refuse("too late, the game has already loaded its vehicle colour data"); return; }
    if (g_extrasState == 0) {
        if (last) X26Refuse("the bone name table was not readable");
        return;
    }
    if (!g_x26Built) X26Build();
    if (g_x26Built != kX26Total) { X26Refuse("internal error, wrong number of sites"); return; }
    if (X26Mismatches(0, kX26Code, last)) {
        if (last) X26Refuse("the code above is not the code of build 3889, or another mod has changed it");
        return;
    }
    if (!X26SlotsBefore()) { X26Refuse("extras 13 to 16 are not in bone name slots 609 to 612"); return; }
    if (X26Mismatches(kX26Code, kX26Total, true)) { X26Refuse("another mod has changed this data"); return; }
    if (!X26PrepareHooks(imageSize)) { X26Refuse("the hooks could not be prepared"); return; }

    // Every call that can fail happens before the first write.
    for (int i = 0; i < kX26Total; ++i) {
        X26Site& s = g_x26Sites[i];
        if (!VirtualProtect(s.at, s.len, i < kX26Code ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE, &s.old)) {
            Log("Extras26: VirtualProtect %s: %lu", s.what, GetLastError());
            X26Relock(i);
            X26Refuse("a page could not be unlocked");
            return;
        }
    }
    const bool changed = X26Mismatches(0, kX26Total, true) != 0;
    if (changed || CarcolsLoaded()) {
        X26Relock(kX26Total);
        X26Refuse(changed ? "another mod changed a site at the last moment"
                          : "too late, the game has already loaded its vehicle colour data");
        return;
    }
    const bool hashed = *(uintptr_t*)(g_base + kStructSingleton) != 0;
    for (const X26Site& s : g_x26Sites) memcpy(s.at, s.bytes, s.len);
    X26Relock(kX26Total);
    for (int i = 0; i < kX26Code; ++i) FlushInstructionCache(GetCurrentProcess(), g_x26Sites[i].at, g_x26Sites[i].len);
    g_x26State = X26_DONE;
    Log("Extras26: applied %s, %lu ms after load", when, GetTickCount() - g_t0);
    Log("Extras26: %d code sites, %d bone ids, %d carcols names, extra_17 to extra_26 in slots %d to %d",
        kX26Code, kX26IdWords, kX26Names, kX26FirstSlot, kX26FirstSlot + kX26Extras - 1);
    Log("Extras26: table already hashed: %s", hashed ? "yes" : "no");
    if (hashed) Log("Extras26: WARN vehicle models loaded before this point will not see extras 17 to 26, and may lose break_extra parts");
}

static size_t ImageSize() {
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)g_base;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(g_base + dos->e_lfanew);
    return nt->OptionalHeader.SizeOfImage;
}

// ------------------------------------------------------- vehicle model pool
// The game creates this pool from its gameconfig when a session starts, and
// again for each new session. The hook raises the size to 768 if it is lower.
// It only helps when it is in place before the pool is created, so DllMain
// tries first and the worker tries again if the code was not readable yet.
static const uint32_t kModelFactory = 0x1d77188;   // map from pool key to pool
static const uint32_t kExtraPoolKey = 0xf000;      // pool for DLC and add-on vehicles
enum { POOL_OPEN, POOL_APPLIED, POOL_LATE };
static int g_poolState = POOL_OPEN;

// Only call this when the code sites have shown that this is build 3889.
static bool ModelPoolExists() {
    struct Node { uint32_t key; void* pool; Node* next; };
    Node* const* buckets = *(Node* const**)(g_base + kModelFactory + 8);
    const uint32_t count = *(uint16_t*)(g_base + kModelFactory + 0x10);
    if (!buckets || !count) return false;
    for (const Node* n = buckets[kExtraPoolKey % count]; n; n = n->next)
        if (n->key == kExtraPoolKey) return n->pool != nullptr;
    return false;
}

static void PoolTooLate() {
    g_poolState = POOL_LATE;
    Log("%s: too late, the game has already created the vehicle model pool. Nothing in this feature was changed.",
        kGroupKey[G_POOL]);
}

// The detour runs inside the game and only stores the size it found. This
// thread writes it to the log.
static DWORD WINAPI PoolWatch(LPVOID) {
    for (int i = 0; i < 3600 && g_poolFound == INT32_MIN; ++i) Sleep(500);
    const int found = g_poolFound;
    if (found == INT32_MIN) Log("model pool: not created within 30 minutes");
    else if (found < g_poolFloor) Log("model pool: game asked for %d, raised to %d", found, g_poolFloor);
    else Log("model pool: game asked for %d, kept", found);
    return 0;
}

static void PoolApplied() {
    g_poolState = POOL_APPLIED;
    Log("timing: model pool hook placed %lu ms after load, pool %s", GetTickCount() - g_t0,
        ModelPoolExists() ? "CREATED MEANWHILE" : "not created yet");
    HANDLE t = CreateThread(nullptr, 0, PoolWatch, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
}

// Called from DllMain. Leaves everything to the worker unless the code is
// readable, which means this site and at least half of all sites match.
static void TryPoolEarly(size_t imageSize) {
    if (!g_on[G_POOL]) return;
    BuildSites();
    int matched = 0;
    for (const Site& s : g_sites) if (memcmp(s.at, s.expect, s.len) == 0) ++matched;
    if (matched * 2 < kSites || CountMismatches(G_POOL, false)) return;
    if (ModelPoolExists()) { PoolTooLate(); return; }
    g_apply[G_POOL] = true;
    const bool ok = PrepareHooks(imageSize) && Commit();
    g_apply[G_POOL] = false;          // the worker must not write it again
    if (!ok) return;
    for (Site& s : g_sites) if (s.group == G_POOL) s.expect = s.bytes;   // our bytes are right from now on
    Log("%s: applied", kGroupKey[G_POOL]);
    PoolApplied();
}

// --------------------------------------------- named bones above index 127
// For each vehicle model the game keeps one signed byte per bone id: the
// position of that bone in the skeleton, or -1 when the model lacks it. A bone
// at 128 to 254 reads back as a negative number other than -1. Some code then
// drops the part, other code uses the number and reads memory that is not a
// bone. The loader 0x65219c writes that table with one store, for every name
// table and vehicle type. The hook on it writes -1 for a bone above 127.
//
// The detour runs on the game's loading thread. It takes no lock, allocates
// nothing and writes no file. It notes each bone once in a fixed table, and a
// ULA thread writes the log.
struct NamedNote { char bone[32]; char model[13]; volatile LONG ready; };   // ready: 0 = being filled, 1 = to log, 2 = logged
static const int kNamedMax = 512;             // bones listed in one game session
static const int kNamedIndexLimit = 127;
static volatile LONG64 g_namedKeys[kNamedMax];   // model hash, bone id, bone index. 0 = free. Filled from the front
static NamedNote g_namedNotes[kNamedMax];
static volatile LONG g_namedFull = 0;
static HANDLE g_namedEvent = nullptr;

static void CopyText(char* to, const char* from, int size) {   // printable ASCII only
    int n = 0;
    for (; n < size - 1 && from[n] > ' ' && from[n] < 0x7f; ++n) to[n] = from[n];
    to[n] = 0;
}

// Called by the detour for each bone it refuses.
extern "C" void NamedBoneMissing(const uint8_t* modelInfo, const NameId* entry, uint32_t index) {
    const LONG64 key = (LONG64)((uint64_t)*(const uint32_t*)(modelInfo + 0x18) << 32 | (entry->id & 0xffff) << 16 | (index & 0xffff));
    for (int i = 0; i < kNamedMax; ++i) {
        LONG64 k = g_namedKeys[i];
        if (!k) k = _InterlockedCompareExchange64(&g_namedKeys[i], key, 0);
        if (k == key) return;                 // already noted, the model was loaded before
        if (k) continue;
        NamedNote& n = g_namedNotes[i];
        CopyText(n.bone, entry->name, sizeof(n.bone));
        CopyText(n.model, (const char*)modelInfo + 0x298, sizeof(n.model));   // gameName from vehicles.meta, 12 bytes
        _InterlockedExchange(&n.ready, 1);
        if (g_namedEvent) SetEvent(g_namedEvent);
        return;
    }
    if (!_InterlockedExchange(&g_namedFull, 1) && g_namedEvent) SetEvent(g_namedEvent);
}

static void NamedBoneFlush() {
    for (int i = 0; i < kNamedMax && g_namedKeys[i]; ++i) {
        NamedNote& n = g_namedNotes[i];
        if (_InterlockedCompareExchange(&n.ready, 2, 1) != 1) continue;
        const uint64_t key = (uint64_t)g_namedKeys[i];
        Log("NamedBoneGuard: model %s (hash 0x%08x) bone %s is at index %u; bones the game knows by name must be at %d or lower, treated as missing",
            n.model[0] ? n.model : "without a name", (uint32_t)(key >> 32), n.bone, (uint32_t)(key & 0xffff), kNamedIndexLimit);
    }
    if (_InterlockedCompareExchange(&g_namedFull, 2, 1) == 1)
        Log("NamedBoneGuard: %d bones listed, further ones are treated as missing but not listed", kNamedMax);
}

static DWORD WINAPI NamedBoneLog(LPVOID) {
    while (WaitForSingleObject(g_namedEvent, INFINITE) == WAIT_OBJECT_0) NamedBoneFlush();
    return 0;
}

// The ids under which the guard refused this bone. Returns how many.
static int NamedBoneIds(uint32_t model, uint32_t bone, uint16_t* ids, int max) {
    int n = 0;
    for (int i = 0; i < kNamedMax && n < max; ++i) {
        const uint64_t key = (uint64_t)g_namedKeys[i];
        if (!key) break;
        if ((uint32_t)(key >> 32) == model && (key & 0xffff) == bone) ids[n++] = (uint16_t)(key >> 16);
    }
    return n;
}

static const uint32_t kNamedSite = 0x65225f, kNamedLen = 8, kNamedResume = 0x652267;
// The game code from 0x652251 to 0x65226a. It loads the registers the detour
// uses, so all of it must match. Only the 8 bytes at kNamedSite are written.
static const uint32_t kNamedCode = 0x652251;
static const unsigned char kNamedExpect[] = {
    0x48, 0x8b, 0x87, 0xb0, 0x00, 0x00, 0x00,        // mov rax, [rdi+0B0h]
    0x49, 0x63, 0x56, 0x08,                          // movsxd rdx, dword ptr [r14+8]
    0x48, 0x8b, 0x08,                                // mov rcx, [rax]
    0x41, 0x8a, 0x40, 0x42, 0x88, 0x44, 0x0a, 0x10,  // mov al, [r8+42h] / mov [rdx+rcx+10h], al
    0x48, 0xff, 0xc5,                                // inc rbp
};
static const uint32_t kModelDataPool = 0x24e4440;    // pool of the per model tables, null until the game creates it
enum { NAMED_WAIT, NAMED_DONE, NAMED_REFUSED };
static int g_namedState = NAMED_WAIT;

static void NamedRefuse(const char* why) {
    g_namedState = NAMED_REFUSED;
    Log("NamedBoneGuard: skipped, %s. Nothing in this feature was changed.", why);
}
static bool NamedMatches() { return memcmp((void*)(g_base + kNamedCode), kNamedExpect, sizeof(kNamedExpect)) == 0; }

// Returns quietly while the code is not readable yet, and the caller retries.
// With last set it decides either way. Depends on no other feature.
static void TryNamedGuard(size_t imageSize, const char* when, bool last) {
    if (!g_namedOn || g_namedState != NAMED_WAIT) return;
    unsigned char* at = (unsigned char*)(g_base + kNamedSite);
    if (!NamedMatches()) {
        if (last) NamedRefuse("the code at game +0x65225f is not the code of build 3889, or another mod has changed it");
        return;
    }
    unsigned char* page = AllocNearGame(g_base, imageSize);
    if (!page) { NamedRefuse("no trampoline memory near game"); return; }
    void* const detour = (void*)NamedBoneStore;
    page[0] = 0xFF; page[1] = 0x25;
    memset(page + 2, 0, 4);
    memcpy(page + 6, &detour, 8);
    g_resumeNamed = g_base + kNamedResume;
    const int64_t rel = (int64_t)(page - (at + 5));
    DWORD old, tmp;
    if (rel != (int32_t)rel || !VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old)) {
        NamedRefuse("the hook could not be prepared");
        return;
    }
    const int32_t rel32 = (int32_t)rel;
    unsigned char bytes[kNamedLen] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 };
    memcpy(bytes + 1, &rel32, 4);

    // Every call that can fail happens before the write.
    if (!VirtualProtect(at, kNamedLen, PAGE_EXECUTE_READWRITE, &old)) { NamedRefuse("the page could not be unlocked"); return; }
    const bool same = NamedMatches();
    if (same) {
        LONG64 value;
        memcpy(&value, bytes, kNamedLen);
        _InterlockedExchange64((volatile LONG64*)at, value);       // one write, the site lies in one cache line
    }
    if (!VirtualProtect(at, kNamedLen, old, &tmp)) Log("WARN: protection not restored at named bone store: %lu", GetLastError());
    if (!same) { NamedRefuse("another mod changed the site at the last moment"); return; }
    FlushInstructionCache(GetCurrentProcess(), at, kNamedLen);
    g_namedState = NAMED_DONE;
    Log("NamedBoneGuard: applied %s, %lu ms after load, trampoline page at %p", when, GetTickCount() - g_t0, page);
    if (*(uintptr_t*)(g_base + kModelDataPool))
        Log("NamedBoneGuard: WARN vehicle models loaded before this point are not covered");
    g_namedEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE t = g_namedEvent ? CreateThread(nullptr, 0, NamedBoneLog, nullptr, 0, nullptr) : nullptr;
    if (t) { CloseHandle(t); SetEvent(g_namedEvent); }             // in case a bone was noted before the event existed
    else Log("NamedBoneGuard: no log thread, bones treated as missing will not be listed");
}

// ------------------------------------------------------- bone repair at load
// AutoBoneFix. Two faults of cars with more than 128 bones are repaired in the
// loaded copy of the file, before the game reads it. The file stays as it is.
//
// Renumber: the game keeps the number of each bone it knows by name in a signed
// byte, so such a bone must sit at 127 or lower. The skeleton must also stay in
// strict depth-first order, so only the order of brothers may change.
// Expand: the game takes the bone number in a vertex as the bone of the
// skeleton and ignores the bone list of the mesh. A mesh with a short list
// follows the wrong bones. Its vertices get the bones the list names, and the
// list becomes 0, 1, 2 ... like in every vehicle of the game.
//
// The hook is the entry of the fragment constructor 0x6baa0c. At that point the
// file is in memory, its pointers are still those of the file, and no vertex
// has gone to the graphics card. Everything is read and checked first. A
// fragment that fails one check is not changed at all.
//
// The code runs on the game's loading threads, on several at once. Its work
// memory comes from VirtualAlloc and is freed before the constructor runs. It
// takes no lock, uses no heap and writes no file.
struct FixSpan { uintptr_t at, end; };
struct FixModel { uint8_t* m; bool skinned; };
struct FixMesh { uint8_t* g; const uint16_t* list; uint8_t* verts; uint32_t count, vertices, stride, weights, bones; bool full, again; };
static const uint32_t kFixBones = 255, kFixLow = 128;       // a bone number of 255 means no bone
static const uint32_t kFixModels = 1024, kFixMeshes = 2048, kFixTags = 1024, kFixPairs = 2048, kFixSpans = 8192;
struct FixWork {
    // skeleton
    uint8_t* skel; uint8_t* bone; uint8_t* bind; uint8_t* rest; int16_t* parents; int16_t* pairs; uint32_t pairCount, n;
    int16_t parent[256]; uint8_t tier[256], order[256], inv[256];
    uint32_t* tag[kFixTags]; uint32_t tags;
    uint8_t* matrices;                                        // matrix set of the fragment, when it must move too
    // plan
    uint16_t size[256]; uint64_t whole[256];
    uint64_t cost[256][128]; uint8_t part[256][128], seq[256][128], seqCount[256];
    struct Choice { uint8_t kind, from, take; } choice[256][256];
    uint8_t mark[256], level[256];
    uint64_t now[256], then[256];                             // here and not on the stack of a game thread
    // meshes
    FixModel model[kFixModels]; uint32_t models;
    FixMesh mesh[kFixMeshes]; uint32_t meshes;
    FixSpan span[kFixSpans]; uint32_t spans;
    uint8_t known[0x2000], knownType[0x2000];                 // one bit per bone tag
    uint8_t copy[kFixBones * 0x50];
    char detail[40];
};
extern "C" uintptr_t g_fragCtor = 0;                          // trampoline slot that runs the game's constructor
extern "C" uintptr_t g_gameFree = 0;                          // 0x101c
extern "C" uintptr_t g_resumeList = 0;                        // 0x141bfd3
extern "C" void MeshListFree(void);
#define R8(x) x, x + 1, x + 2, x + 3, x + 4, x + 5, x + 6, x + 7
#define R64(x) R8(x), R8(x + 8), R8(x + 16), R8(x + 24), R8(x + 32), R8(x + 40), R8(x + 48), R8(x + 56)
extern "C" const uint16_t g_fullList[256];
alignas(16) const uint16_t g_fullList[256] = { R64(0), R64(64), R64(128), R64(192) };   // the bone list of every repaired mesh
#undef R64
#undef R8

template <typename T> static T& Fld(uint8_t* p, uint32_t at) { return *(T*)(p + at); }

// Finds file addresses in memory. map is the game's relocation map: the file
// pages in rising order from +0x18, address then size with the page number in
// the top byte, and their count at +0x1018. The game's own helper 0x13541d8
// ends the game on an address outside the file. This returns null instead, and
// also when the block would leave its page, since pages are not neighbours.
struct FixView {
    const uint8_t* map;                                       // null once the constructor has put real pointers in place
    uint8_t* At(uint64_t p, uint64_t len) const {
        if (!map) return (uint8_t*)p;
        uint64_t left;
        uint8_t* r = Page(p, &left);
        return r && len <= left ? r : nullptr;
    }
    uint8_t* Page(uint64_t p, uint64_t* left) const {
        struct Entry { uint64_t at, size; };
        const Entry* e = (const Entry*)(map + 0x18);
        int lo = 0, hi = *(map + 0x1018);
        while (lo < hi) { const int mid = (lo + hi) / 2; if (e[mid].at <= p) lo = mid + 1; else hi = mid; }
        if (!lo) return nullptr;
        const uint64_t size = e[lo - 1].size & 0xffffffffffffffull, off = p - e[lo - 1].at;
        if (off >= size) return nullptr;
        const uint8_t* to = *(const uint8_t* const*)(*(const uint8_t* const*)map + (e[lo - 1].size >> 56) * 0x18 + 0x18);
        *left = size - off;
        return to ? (uint8_t*)to + off : nullptr;
    }
    // Length of a name, or -1. Names longer than 63 characters do not occur.
    int Name(uint64_t p, const char** out) const {
        uint64_t left;
        const char* s = (const char*)Page(p, &left);
        if (!s) return -1;
        *out = s;
        for (int i = 0; i < 64 && (uint64_t)i < left; ++i) if (!s[i]) return i;
        return -1;
    }
};

static const char* const kFixBadPointer = "a pointer or count in the file is wrong";

// Calls drawable(d) for each drawable of the fragment and model(m) for each of
// its models. Both return null to go on, or the reason to stop.
template <typename D, typename M>
static const char* FixWalk(const FixView& v, uint8_t* frag, D&& drawable, M&& model) {
    const auto one = [&](uint64_t p) -> const char* {
        uint8_t* d = v.At(p, 0x150);
        if (!d) return kFixBadPointer;
        if (const char* why = drawable(d)) return why;
        for (uint32_t l = 0; l < 4; ++l) {
            const uint64_t lod = Fld<uint64_t>(d, 0x50 + 8 * l);
            if (!lod) continue;
            uint8_t* g = v.At(lod, 0x10);
            if (!g) return kFixBadPointer;
            const uint32_t count = Fld<uint16_t>(g, 8);
            if (!count) continue;
            uint8_t* list = v.At(Fld<uint64_t>(g, 0), 8ull * count);
            if (!list) return kFixBadPointer;
            for (uint32_t i = 0; i < count; ++i) {
                uint8_t* m = v.At(Fld<uint64_t>(list, 8 * i), 0x30);
                if (!m) return kFixBadPointer;
                if (const char* why = model(m)) return why;
            }
        }
        return nullptr;
    };
    if (const char* why = one(Fld<uint64_t>(frag, 0x30))) return why;
    const int32_t extra = Fld<int32_t>(frag, 0x48);
    if (Fld<uint64_t>(frag, 0x38) && extra > 0) {
        uint8_t* list = v.At(Fld<uint64_t>(frag, 0x38), 8ull * extra);
        if (!list) return kFixBadPointer;
        for (int32_t i = 0; i < extra; ++i)
            if (const char* why = one(Fld<uint64_t>(list, 8 * i))) return why;
    }
    if (!Fld<uint64_t>(frag, 0xf0)) return nullptr;
    uint8_t* lods = v.At(Fld<uint64_t>(frag, 0xf0), 0x28);     // physics detail levels
    if (!lods) return kFixBadPointer;
    for (uint32_t l = 0; l < 3; ++l) {
        if (!Fld<uint64_t>(lods, 0x10 + 8 * l)) continue;
        uint8_t* p = v.At(Fld<uint64_t>(lods, 0x10 + 8 * l), 0x120);
        if (!p) return kFixBadPointer;
        const uint32_t count = p[0x11e];
        if (!count) continue;
        uint8_t* list = v.At(Fld<uint64_t>(p, 0xd0), 8ull * count);
        if (!list) return kFixBadPointer;
        for (uint32_t i = 0; i < count; ++i) {
            uint8_t* child = v.At(Fld<uint64_t>(list, 8 * i), 0xb0);
            if (!child) return kFixBadPointer;
            for (uint32_t o = 0xa0; o <= 0xa8; o += 8)         // the part, and the part when damaged
                if (Fld<uint64_t>(child, o)) if (const char* why = one(Fld<uint64_t>(child, o))) return why;
        }
    }
    return nullptr;
}

// Calls mesh(model, g) for each mesh of a model.
template <typename G>
static const char* FixMeshesOf(const FixView& v, uint8_t* m, G&& mesh) {
    const uint32_t count = Fld<uint16_t>(m, 0x10);
    if (!count) return nullptr;
    uint8_t* list = v.At(Fld<uint64_t>(m, 8), 8ull * count);
    if (!list) return kFixBadPointer;
    for (uint32_t i = 0; i < count; ++i) {
        uint8_t* g = v.At(Fld<uint64_t>(list, 8 * i), 0x98);
        if (!g) return kFixBadPointer;
        if (const char* why = mesh(g)) return why;
    }
    return nullptr;
}

// ---- which names the game knows
// The game's 16-bit name hash. It fills its tag arrays with it at start-up.
static uint16_t FixTag(const char* s) {
    uint32_t h = 0;
    for (int i = 0; i < 64 && s[i]; ++i) {
        uint32_t c = (uint8_t)s[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        h = (h << 4) + c;
        const uint32_t g = h & 0xf0000000u;
        if (g) h ^= g >> 24;
        h &= ~g;
    }
    return (uint16_t)(h % 0xfe8f + 0x170);
}
static const uint32_t kTypeTables = 0x28dd460, kPlaneTable = 0x1e05140;   // one table per vehicle type 0 to 15, and a third one for aircraft
static bool FixBit(const uint8_t* bits, uint32_t tag) { return bits[tag >> 3] >> (tag & 7) & 1; }

// Reads the name tables as they are now, so the names of Extras16 and Extras26
// count from the moment they are registered. The vehicle type is not known
// here, so the names of every type are taken.
static void FixKnownNames(FixWork* w) {
    const NameId* base = (const NameId*)(g_base + kNameTable);
    const auto take = [](const NameId* t, int max, uint8_t* bits) {
        for (int i = 0; i < max && t[i].name; ++i) { const uint32_t tag = FixTag(t[i].name); bits[tag >> 3] |= 1 << (tag & 7); }
    };
    take(base, kSlots, w->known);
    const size_t image = ImageSize();
    for (int i = 0; i < 17; ++i) {
        const NameId* t = *(const NameId* const*)(g_base + (i < 16 ? kTypeTables + 8 * i : kPlaneTable));
        if (t && t != base && InImage(t, image)) take(t, 64, w->knownType);
    }
}

// What it costs to put a bone above 127. A lower tier is worse.
enum { FIX_KNOWN, FIX_KNOWN_TYPE, FIX_SIREN, FIX_PART, FIX_FREE };
static bool FixStarts(const char* s, const char* with) { while (*with) if (*s++ != *with++) return false; return true; }
static uint8_t FixTier(const FixWork* w, uint16_t tag, const char* name) {
    if (FixBit(w->known, tag)) return FIX_KNOWN;
    if (FixBit(w->knownType, tag)) return FIX_KNOWN_TYPE;
    if (FixStarts(name, "siren")) {                           // siren21 and up, siren_glass21 and up, for siren plugins
        const char* d = name + (FixStarts(name + 5, "_glass") ? 11 : 5);
        const char* e = d;
        while (*e >= '0' && *e <= '9') ++e;
        if (e > d && !*e) return FIX_SIREN;
    }
    return FixStarts(name, "seat_") || FixStarts(name, "misc_") ? FIX_PART : FIX_FREE;
}

// ---- skeleton
static bool FixSpanAdd(FixWork* w, const void* at, size_t len) {
    if (w->spans >= kFixSpans) return false;
    w->span[w->spans++] = { (uintptr_t)at, (uintptr_t)at + len };
    return true;
}
static const char* FixReadSkeleton(FixWork* w, const FixView& v, uint8_t* sk) {
    const uint32_t n = Fld<uint16_t>(sk, 0x5e);
    w->skel = sk; w->n = n;
    w->bone = v.At(Fld<uint64_t>(sk, 0x20), 0x50ull * n);
    w->bind = v.At(Fld<uint64_t>(sk, 0x28), 64ull * n);
    w->rest = v.At(Fld<uint64_t>(sk, 0x30), 64ull * n);
    w->parents = (int16_t*)v.At(Fld<uint64_t>(sk, 0x38), 2ull * n);
    w->pairCount = Fld<uint64_t>(sk, 0x40) ? Fld<uint16_t>(sk, 0x60) : 0;
    w->pairs = w->pairCount ? (int16_t*)v.At(Fld<uint64_t>(sk, 0x40), 2ull * w->pairCount) : nullptr;
    if (!w->bone || !w->bind || !w->rest || !w->parents || (w->pairCount && !w->pairs)) return "a skeleton pointer in the file is wrong";
    if (w->pairCount > kFixPairs) return "the skeleton has too many child and parent pairs";
    int16_t next[256];                                        // number of the next brother, found from the end
    for (uint32_t i = 0; i < n; ++i) next[i] = -1;
    for (uint32_t i = n; i-- > 0;) {
        uint8_t* b = w->bone + 0x50 * i;
        const int parent = Fld<int16_t>(b, 0x32);
        if (Fld<uint16_t>(b, 0x42) != i || Fld<uint16_t>(b, 0x46) != i) return "a bone does not hold its own number";
        if (i ? parent < 0 || parent >= (int)i : parent != -1) return "a bone comes before its parent, or there are two roots";
        if (w->parents[i] != parent) return "the two parent lists differ";
        if (Fld<uint16_t>(b, 0x40) & 0x2000) return "the skeleton has bones for a second detail skeleton";
        w->parent[i] = (int16_t)parent;
        if (!i) continue;
        if (Fld<int16_t>(b, 0x30) != next[parent]) return "the chain of brothers is broken";
        next[parent] = (int16_t)i;
    }
    if (Fld<int16_t>(w->bone, 0x30) != -1) return "the chain of brothers is broken";
    for (uint32_t i = 1; i < n; ++i) {                        // depth-first: the parent is the bone before or above it
        int a = (int)i - 1;
        while (a >= 0 && a != w->parent[i]) a = w->parent[a];
        if (a < 0) return "the bones are not in depth-first order";
    }
    for (uint32_t i = 0; i < w->pairCount; ++i) if (w->pairs[i] < -1 || w->pairs[i] >= (int)n) return "a child and parent pair is wrong";
    for (uint32_t i = 0; i < n; ++i) {
        const char* name;
        uint8_t* b = w->bone + 0x50 * i;
        if (v.Name(Fld<uint64_t>(b, 0x38), &name) < 0) return "a bone has no readable name";
        w->tier[i] = FixTier(w, Fld<uint16_t>(b, 0x44), name);
    }
    const uint32_t buckets = Fld<uint16_t>(sk, 0x18);
    if (Fld<uint64_t>(sk, 0x10) && buckets) {                 // map from bone tag to number
        uint8_t* list = v.At(Fld<uint64_t>(sk, 0x10), 8ull * buckets);
        if (!list) return "a skeleton pointer in the file is wrong";
        for (uint32_t i = 0; i < buckets; ++i)
            for (uint64_t p = Fld<uint64_t>(list, 8 * i); p;) {
                uint8_t* e = v.At(p, 0x10);
                if (!e || w->tags >= kFixTags || Fld<uint32_t>(e, 4) >= n) return "the map of bone tags is wrong";
                w->tag[w->tags++] = (uint32_t*)(e + 4);
                p = Fld<uint64_t>(e, 8);
            }
    }
    return nullptr;
}

// Chooses the n - 128 bones that go to the end. In a depth-first order the end
// of the list holds whole branches and at most one split branch per level, so
// this is a knapsack over the tree. Depends on the tree, the names and nothing
// else: the two files of a car get the same answer. order[new] = old.
static uint64_t FixCost(uint32_t tier, uint32_t travel) { return (tier < FIX_FREE ? 1ull << (40 - 8 * tier) : 0) + travel; }
static bool FixPlan(FixWork* w) {
    const uint32_t n = w->n, k = n - kFixLow;
    for (uint32_t i = 0; i < n; ++i) { w->size[i] = 1; w->whole[i] = FixCost(w->tier[i], n - 1 - i); }
    for (uint32_t i = n - 1; i > 0; --i) { w->size[w->parent[i]] += w->size[i]; w->whole[w->parent[i]] += w->whole[i]; }
    // A state is 2 * (bones taken) + (a branch is split). list keeps the order
    // in which states were found, which settles ties.
    uint64_t* const now = w->now;
    uint64_t* const then = w->then;
    bool has[256];
    uint8_t list[256];
    for (uint32_t i = n; i-- > 0;) {
        memset(has, 0, sizeof(has));
        has[0] = true; now[0] = 0; list[0] = 0;
        uint32_t states = 1;
        for (uint32_t c = i + 1; c < i + w->size[i]; c += w->size[c]) {
            const uint32_t old = states, whole = w->size[c];
            for (uint32_t s = 0; s < old; ++s) { then[list[s]] = now[list[s]]; w->choice[c][list[s]] = { 0, list[s], 0 }; }
            const auto offer = [&](uint32_t to, uint64_t cost, uint8_t kind, uint32_t from, uint32_t take) {
                if (!has[to]) { has[to] = true; list[states++] = (uint8_t)to; }
                else if (cost >= now[to]) return;
                now[to] = cost; w->choice[c][to] = { kind, (uint8_t)from, (uint8_t)take };
            };
            for (uint32_t s = 0; s < old; ++s) {
                const uint32_t from = list[s], taken = from >> 1;
                if (taken + whole <= k) offer(from + 2 * whole, then[from] + w->whole[c], 1, from, whole);
                if (from & 1) continue;
                for (uint32_t q = 0; q < w->seqCount[c]; ++q) {
                    const uint32_t take = w->seq[c][q];
                    if (take && take < whole && taken + take <= k) offer((taken + take) * 2 + 1, then[from] + w->cost[c][take], 2, from, take);
                }
            }
        }
        for (uint32_t s = 0; s < states; ++s) {
            const uint32_t taken = list[s] >> 1;
            bool seen = false;
            for (uint32_t q = 0; q < w->seqCount[i]; ++q) if (w->seq[i][q] == taken) seen = true;
            if (!seen) w->seq[i][w->seqCount[i]++] = (uint8_t)taken;
            else if (now[list[s]] >= w->cost[i][taken]) continue;
            w->cost[i][taken] = now[list[s]]; w->part[i][taken] = list[s] & 1;
        }
    }
    bool found = false;
    for (uint32_t q = 0; q < w->seqCount[0]; ++q) if (w->seq[0][q] == k) found = true;
    if (!found) return false;
    uint32_t out = 0, levels = 0, at = 0, take = k;
    const auto branch = [&](uint32_t c) { for (uint32_t i = 0; i < w->size[c]; ++i) w->order[out++] = (uint8_t)(c + i); };
    const auto kids = [&](uint32_t i, auto&& f) { for (uint32_t c = i + 1; c < i + w->size[i]; c += w->size[c]) f(c); };
    for (;;) {                                                // down the split branch, what stays first
        uint8_t kid[256]; uint32_t count = 0, split = 0, splitTake = 0;
        kids(at, [&](uint32_t c) { kid[count++] = (uint8_t)c; });
        uint32_t state = take * 2 + w->part[at][take];
        while (count--) {
            const FixWork::Choice& c = w->choice[kid[count]][state];
            w->mark[kid[count]] = c.kind;
            if (c.kind == 2) { split = kid[count]; splitTake = c.take; }
            state = c.from;
        }
        w->order[out++] = (uint8_t)at; w->level[levels++] = (uint8_t)at;
        kids(at, [&](uint32_t c) { if (!w->mark[c]) branch(c); });
        if (!split) break;
        at = split; take = splitTake;
    }
    while (levels) kids(w->level[--levels], [&](uint32_t c) { if (w->mark[c] == 1) branch(c); });
    return out == n;
}

// ---- meshes
static const char* FixReadMesh(FixWork* w, const FixView& v, uint8_t* g) {
    for (uint32_t i = 0; i < w->meshes; ++i) if (w->mesh[i].g == g) return nullptr;
    if (w->meshes >= kFixMeshes) return "it has too many meshes";
    FixMesh& m = w->mesh[w->meshes];
    m.g = g; m.again = false;
    m.count = Fld<uint16_t>(g, 0x72);
    m.list = m.count && Fld<uint64_t>(g, 0x68) ? (const uint16_t*)v.At(Fld<uint64_t>(g, 0x68), 2ull * m.count) : nullptr;
    if (!m.list) return "a mesh has no bone list";
    m.full = m.count == w->n;
    for (uint32_t i = 0; i < m.count; ++i) {
        if (m.list[i] >= w->n) return "a mesh names a bone the skeleton does not have";
        if (m.list[i] != i) m.full = false;
    }
    if (Fld<uint64_t>(g, 0x20) || Fld<uint64_t>(g, 0x28) || Fld<uint64_t>(g, 0x30) || g[0x63] & 5) return "a mesh has more than one vertex buffer";
    uint8_t* vb = v.At(Fld<uint64_t>(g, 0x18), 0x38);
    uint8_t* decl = vb ? v.At(Fld<uint64_t>(vb, 0x30), 0x10) : nullptr;
    if (!decl) return kFixBadPointer;
    // One bit per vertex element and four bits for its type: position, weights, bones.
    const uint32_t has = Fld<uint32_t>(decl, 0);
    const uint64_t type = Fld<uint64_t>(decl, 8);
    const uint32_t position = type & 15;
    m.stride = Fld<uint16_t>(decl, 4);
    if ((has & 7) != 7 || (type >> 4 & 0xff) != 0x99 || position < 5 || position > 7) return "a mesh has an unknown vertex format";
    m.weights = position == 5 ? 8 : position == 6 ? 12 : 16;
    m.bones = m.weights + 4;
    if (m.stride != Fld<uint16_t>(vb, 8) || m.bones + 4 > m.stride) return "a mesh has an unknown vertex format";
    const uint64_t data = Fld<uint64_t>(vb, 0x10);
    m.vertices = Fld<uint32_t>(vb, 0x18);
    if (!data || data != Fld<uint64_t>(vb, 0x20)) return "a vertex buffer has no data or two blocks of data";
    m.verts = v.At(data, (uint64_t)m.stride * m.vertices);
    if (!m.verts) return "a vertex buffer leaves the file";
    for (uint32_t i = 0; i < w->meshes; ++i) {
        const FixMesh& o = w->mesh[i];
        if (o.verts != m.verts) continue;
        if (o.vertices != m.vertices || o.stride != m.stride || o.bones != m.bones || o.count != m.count || memcmp(o.list, m.list, 2 * m.count))
            return "two meshes share vertices but not their bone list";
        m.again = true;
        break;
    }
    ++w->meshes;
    if (!FixSpanAdd(w, g, 0x98) || (!m.again && !FixSpanAdd(w, m.verts, (size_t)m.stride * m.vertices))) return "it has too many meshes";
    return nullptr;
}
static const char* FixReadMeshes(FixWork* w, const FixView& v, uint8_t* frag, uint64_t skel) {
    if (Fld<uint16_t>(frag, 0x68) || Fld<uint16_t>(frag, 0x78) || Fld<uint64_t>(frag, 0xf8)) return "it has cloth";
    if (Fld<uint64_t>(frag, 0x50)) return "it has a root part, which no known vehicle has";
    return FixWalk(v, frag, [&](uint8_t* d) -> const char* {
        if (Fld<uint64_t>(d, 0x18) && Fld<uint64_t>(d, 0x18) != skel) return "a part has its own skeleton";
        const uint32_t ids = Fld<uint16_t>(d, 0x100);
        if (!Fld<uint64_t>(d, 0xf8) || !ids) return nullptr;
        uint8_t* list = v.At(Fld<uint64_t>(d, 0xf8), 8ull * ids);
        if (!list) return kFixBadPointer;
        for (uint32_t i = 0; i < ids; ++i) if (Fld<uint64_t>(list, 8 * i)) return "a part has matrix numbers of its own";
        return nullptr;
    }, [&](uint8_t* m) -> const char* {
        for (uint32_t i = 0; i < w->models; ++i) if (w->model[i].m == m) return nullptr;
        if (w->models >= kFixModels) return "it has too many models";
        const bool skinned = m[0x29] & 1;
        if (m[0x29] > 1) return "a model has an unknown skinned mark";
        if (skinned != (m[0x2d] & 1)) return "a model is marked both skinned and rigid";
        if (!skinned && m[0x2b] >= w->n) return "a model names a bone the skeleton does not have";
        w->model[w->models++] = { m, skinned };
        if (!FixSpanAdd(w, m, 0x30)) return "it has too many meshes";
        return skinned ? FixMeshesOf(v, m, [&](uint8_t* g) { return FixReadMesh(w, v, g); }) : nullptr;
    });
}
static const char* FixReadVertices(const FixWork* w) {
    for (uint32_t i = 0; i < w->meshes; ++i) {
        const FixMesh& m = w->mesh[i];
        const uint8_t* p = m.verts + m.weights;
        for (uint32_t j = 0; j < m.vertices && !m.again; ++j, p += m.stride)
            for (uint32_t c = 0; c < 4; ++c)
                if (p[c] && p[4 + c] >= m.count) return "a vertex names a bone its mesh does not have";
    }
    return nullptr;
}
// The matrix set of the fragment has one matrix per bone. It only has to move when the matrices differ.
static const char* FixReadMatrices(FixWork* w, const FixView& v, uint8_t* frag) {
    if (!Fld<uint64_t>(frag, 0xa8)) return nullptr;
    uint8_t* set = v.At(Fld<uint64_t>(frag, 0xa8), 0x20);
    const uint32_t count = set ? set[0x10] : 0;
    if (!set || !v.At(Fld<uint64_t>(frag, 0xa8), 0x20 + 0x30ull * count)) return kFixBadPointer;
    bool same = true;
    for (uint32_t i = 1; i < count; ++i) if (memcmp(set + 0x20, set + 0x20 + 0x30 * i, 0x30)) same = false;
    if (same) return nullptr;
    if (count != w->n) return "its matrix set does not fit the skeleton";
    w->matrices = set + 0x20;
    return nullptr;
}
// Blocks that are written must not lie on top of each other.
static bool FixOverlap(FixWork* w) {
    FixSpan* s = w->span;
    for (uint32_t gap = w->spans / 2; gap; gap /= 2)
        for (uint32_t i = gap; i < w->spans; ++i) {
            const FixSpan x = s[i];
            uint32_t j = i;
            for (; j >= gap && s[j - gap].at > x.at; j -= gap) s[j] = s[j - gap];
            s[j] = x;
        }
    for (uint32_t i = 1; i < w->spans; ++i) if (s[i].at < s[i - 1].end) return true;
    return false;
}

// ---- writing. Nothing here can fail.
static void FixMove(FixWork* w, uint8_t* at, uint32_t size) {
    __movsb(w->copy, at, size * w->n);
    for (uint32_t i = 0; i < w->n; ++i) __movsb(at + size * i, w->copy + size * w->order[i], size);
}
static void FixWriteSkeleton(FixWork* w) {
    const uint32_t n = w->n;
    const auto to = [&](int old) { return (int16_t)(old < 0 ? old : w->inv[old]); };
    FixMove(w, w->bone, 0x50); FixMove(w, w->bind, 64); FixMove(w, w->rest, 64);
    if (w->matrices) FixMove(w, w->matrices, 0x30);
    int16_t next[256];
    for (uint32_t i = 0; i < n; ++i) next[i] = -1;
    for (uint32_t i = n; i-- > 0;) {
        uint8_t* b = w->bone + 0x50 * i;
        const int16_t parent = to(w->parent[w->order[i]]);
        Fld<int16_t>(b, 0x30) = parent < 0 ? (int16_t)-1 : next[parent];
        if (parent >= 0) next[parent] = (int16_t)i;
        Fld<int16_t>(b, 0x32) = parent;
        Fld<uint16_t>(b, 0x42) = Fld<uint16_t>(b, 0x46) = (uint16_t)i;
        w->parents[i] = parent;
    }
    for (uint32_t i = 0; i < w->pairCount; ++i) w->pairs[i] = to(w->pairs[i]);      // the order of the list stays
    for (uint32_t i = 0; i < w->tags; ++i) *w->tag[i] = w->inv[*w->tag[i]];
}
// Returns the number of vertices that changed.
static uint32_t FixWriteVertices(const FixWork* w, const FixMesh& m) {
    uint8_t to[256];
    for (uint32_t i = 0; i < 256; ++i) to[i] = i < m.count ? w->inv[m.list[i]] : (uint8_t)i;
    uint32_t changed = 0;
    uint8_t* p = m.verts + m.weights;
    for (uint32_t j = 0; j < m.vertices; ++j, p += m.stride) {
        uint8_t now[4];
        for (uint32_t c = 0; c < 4; ++c) now[c] = p[c] ? to[p[4 + c]] : m.full ? p[4 + c] : 0;     // the game's files have 0 in unused places
        if (*(uint32_t*)now == *(uint32_t*)(p + 4)) continue;
        *(uint32_t*)(p + 4) = *(uint32_t*)now;
        ++changed;
    }
    return changed;
}

// ---- notes for the log
// One line per file and outcome in a game session. A game thread fills a place
// in a fixed table and sets an event, and a ULA thread writes the line.
struct FixNote { char name[48]; char detail[40]; const char* why; uint32_t bones, moved, vertices, meshes, order; bool both, split; volatile LONG ready; };
static const int kFixNotes = 256;
static volatile LONG64 g_fixKeys[kFixNotes];
static FixNote g_fixNotes[kFixNotes];
static volatile LONG g_fixFull = 0;
static HANDLE g_fixEvent = nullptr;

static uint64_t FixHash(uint64_t h, const void* p, size_t n) {       // FNV-1a
    for (size_t i = 0; i < n; ++i) h = (h ^ ((const uint8_t*)p)[i]) * 0x100000001b3ull;
    return h;
}
static const uint64_t kFixSeed = 0xcbf29ce484222325ull;

static void FixNoteAdd(const FixNote& note) {
    uint64_t key = FixHash(kFixSeed, note.name, strlen(note.name));
    key = FixHash(key, &note.why, sizeof(note.why));
    key = FixHash(key, &note.bones, offsetof(FixNote, both) - offsetof(FixNote, bones)) | 1;
    for (int i = 0; i < kFixNotes; ++i) {
        LONG64 k = g_fixKeys[i];
        if (!k) k = _InterlockedCompareExchange64(&g_fixKeys[i], (LONG64)key, 0);
        if (k == (LONG64)key) return;
        if (k) continue;
        FixNote& to = g_fixNotes[i];
        __movsb((uint8_t*)&to, (const uint8_t*)&note, offsetof(FixNote, ready));
        _InterlockedExchange(&to.ready, 1);
        if (g_fixEvent) SetEvent(g_fixEvent);
        return;
    }
    if (!_InterlockedExchange(&g_fixFull, 1) && g_fixEvent) SetEvent(g_fixEvent);
}
static void FixFlush() {
    for (int i = 0; i < kFixNotes && g_fixKeys[i]; ++i) {
        FixNote& n = g_fixNotes[i];
        if (_InterlockedCompareExchange(&n.ready, 2, 1) != 1) continue;
        if (!n.why)
            Log("AutoBoneFix: %s, %u bones: %u bones moved (order %08x), %u meshes given the full bone list, %u vertices rewritten",
                n.name, n.bones, n.moved, n.order, n.meshes, n.vertices);
        else
            Log("AutoBoneFix: %s, %u bones: left as it is, %s%s%s%s", n.name, n.bones, n.why, n.detail[0] ? ": " : "", n.detail,
                n.split ? ". The other file of this car was repaired before, so near and far model will not agree" :
                n.both ? ". The other file of this car is left as it is too" : "");
    }
    if (_InterlockedCompareExchange(&g_fixFull, 2, 1) == 1) Log("AutoBoneFix: %d files listed, further ones are handled but not listed", kFixNotes);
}
static DWORD WINAPI FixLog(LPVOID) {
    while (WaitForSingleObject(g_fixEvent, INFINITE) == WAIT_OBJECT_0) FixFlush();
    return 0;
}

// ---- the two files of a car
// name.yft and name_hi.yft load at different times but are drawn with one
// skeleton. Order and need depend on the skeleton alone, so both files agree on
// those. Only damage in one of the files can part them. The first file of a car
// to get here decides: once one was refused, the other is refused too. The key
// is the name without _hi and the new order, or the number of bones when the
// skeleton itself was refused.
enum { PAIR_OPEN, PAIR_REPAIRED, PAIR_REFUSED };
static volatile LONG64 g_pairKeys[kFixNotes];
static volatile LONG g_pairState[kFixNotes];
static LONG FixPair(uint64_t key, LONG want) {                // returns what was decided before
    for (int i = 0; i < kFixNotes; ++i) {
        LONG64 k = g_pairKeys[i];
        if (!k) k = _InterlockedCompareExchange64(&g_pairKeys[i], (LONG64)key, 0);
        if (k && k != (LONG64)key) continue;
        return _InterlockedCompareExchange(&g_pairState[i], want, PAIR_OPEN);
    }
    return PAIR_OPEN;                                         // table full: each file decides for itself
}

static void FixName(const FixView& v, uint8_t* frag, char* to, int size) {
    const char* s = nullptr;
    if (v.Name(Fld<uint64_t>(frag, 0x58), &s) <= 0) s = "a file without a name";
    if (FixStarts(s, "pack:/")) s += 6;
    int i = 0;
    for (; i < size - 1 && s[i] >= ' ' && s[i] < 0x7f; ++i) to[i] = s[i];
    to[i] = 0;
}
static uint64_t FixPairKey(const FixNote& note, const void* skeleton, size_t size) {
    int len = 0;
    while (note.name[len] && note.name[len] != '.') ++len;
    if (len > 3 && note.name[len - 3] == '_' && (note.name[len - 2] | 32) == 'h' && (note.name[len - 1] | 32) == 'i') len -= 3;
    char low[48];
    for (int i = 0; i < len; ++i) low[i] = note.name[i] >= 'A' && note.name[i] <= 'Z' ? note.name[i] + 32 : note.name[i];
    return FixHash(FixHash(kFixSeed, low, len), skeleton, size) | 1;
}

// Checks and repairs. Fills the note, and says whether the fragment was
// changed or refused. True when lists were cleared for the full list.
static bool FixRepair(FixWork* w, const FixView& v, uint8_t* frag, uint8_t* sk, uint64_t skel, FixNote* note, bool* tell) {
    const uint64_t pairBones = FixPairKey(*note, &note->bones, sizeof(note->bones));
    const auto refuse = [&](const char* why) { note->why = why; note->moved = 0; *tell = true; return false; };
    const auto refuseSkeleton = [&](const char* why) { note->split = FixPair(pairBones, PAIR_REFUSED) == PAIR_REPAIRED; return refuse(why); };
    // First the skeleton, which both files of a car share.
    FixKnownNames(w);
    if (const char* why = FixReadSkeleton(w, v, sk)) return refuseSkeleton(why);
    bool renumber = false;
    for (uint32_t i = kFixLow; i < w->n; ++i) if (w->tier[i] <= FIX_KNOWN_TYPE) renumber = true;
    for (uint32_t i = 0; i < w->n; ++i) w->order[i] = (uint8_t)i;
    if (renumber) {
        if (!FixPlan(w)) return refuseSkeleton("no bones can go to the end without breaking up a branch");
        uint32_t stuck = 0;
        for (uint32_t i = w->n; i-- > kFixLow;)
            if (w->tier[w->order[i]] == FIX_KNOWN) {
                const char* s; ++stuck;
                if (v.Name(Fld<uint64_t>(w->bone + 0x50 * w->order[i], 0x38), &s) > 0) CopyText(note->detail, s, sizeof(note->detail));
            }
        if (stuck) return refuseSkeleton("no order puts every bone the game knows by name at 127 or lower");
        for (uint32_t i = 0; i < w->n; ++i) note->moved += w->order[i] != i;
        renumber = note->moved != 0;
    }
    for (uint32_t i = 0; i < w->n; ++i) w->inv[w->order[i]] = (uint8_t)i;
    note->order = (uint32_t)FixHash(kFixSeed, w->order, w->n);

    // Then the meshes of this file.
    const uint64_t pairOrder = FixPairKey(*note, w->order, w->n);
    const char* why = FixReadMeshes(w, v, frag, skel);
    if (!why && renumber) why = FixReadMatrices(w, v, frag);
    bool expand = false;
    if (!why) for (uint32_t i = 0; i < w->meshes; ++i) if (!w->mesh[i].full) expand = true;
    if (!why && !renumber && !expand) return false;           // nothing to repair, and nothing to say
    if (!why) why = FixReadVertices(w);
    if (!why) {
        bool room = true;
        for (uint32_t i = 0; i < w->tags; ++i) room = room && FixSpanAdd(w, w->tag[i], 4);
        room = room && FixSpanAdd(w, w->bone, 0x50ull * w->n) && FixSpanAdd(w, w->bind, 64ull * w->n) && FixSpanAdd(w, w->rest, 64ull * w->n) &&
               FixSpanAdd(w, w->parents, 2ull * w->n) && (!w->pairs || FixSpanAdd(w, w->pairs, 2ull * w->pairCount)) &&
               (!w->matrices || FixSpanAdd(w, w->matrices, 0x30ull * w->n)) && FixSpanAdd(w, w->skel, 0x70);
        if (!room) why = "it has too many meshes";
        else if (FixOverlap(w)) why = "parts of the file lie on top of each other";
    }
    if (why) {
        if (renumber) { note->split = FixPair(pairOrder, PAIR_REFUSED) == PAIR_REPAIRED; note->both = !note->split; }
        return refuse(why);
    }
    if (renumber && (FixPair(pairOrder, PAIR_REPAIRED) == PAIR_REFUSED || FixPair(pairBones, PAIR_REPAIRED) == PAIR_REFUSED))
        return refuse("the other file of this car could not be repaired");

    // Everything is checked. From here on only writes.
    if (renumber) FixWriteSkeleton(w);
    for (uint32_t i = 0; i < w->models; ++i) {
        uint8_t* m = w->model[i].m;
        if (!w->model[i].skinned) m[0x2b] = w->inv[m[0x2b]];
        else if (expand) m[0x28] = (uint8_t)w->n;
    }
    for (uint32_t i = 0; i < w->meshes; ++i) {
        const FixMesh& m = w->mesh[i];
        if (!m.again && (renumber || !m.full)) note->vertices += FixWriteVertices(w, m);
        if (!m.full) ++note->meshes;
    }
    for (uint32_t i = 0; i < w->meshes; ++i) {                // after the vertices, which still need the lists
        const FixMesh& m = w->mesh[i];
        if (m.full) continue;
        Fld<uint64_t>(m.g, 0x68) = 0;                         // the constructor would not find our list in the file
        Fld<uint16_t>(m.g, 0x72) = (uint16_t)w->n;
    }
    *tell = true;
    return expand;
}

static const uint32_t kFragVtable = 0x1a63560;                // written by the constructor
static bool FixIsConstructed(uint8_t* frag) { return Fld<uint64_t>(frag, 0) == g_base + kFragVtable; }

// Skeleton of a vehicle with more than 128 bones, else null. Everything else in
// the game leaves here after three look-ups.
static uint8_t* FixBigVehicle(const FixView& v, uint8_t* frag, uint64_t* skel) {
    uint8_t* d = v.At(Fld<uint64_t>(frag, 0x30), 0x150);
    if (!d) return nullptr;
    *skel = Fld<uint64_t>(d, 0x18);
    uint8_t* sk = *skel ? v.At(*skel, 0x70) : nullptr;
    if (!sk || Fld<uint16_t>(sk, 0x5e) <= kFixLow) return nullptr;
    uint8_t* root = v.At(Fld<uint64_t>(sk, 0x20), 0x50);
    const char* name;
    return root && v.Name(Fld<uint64_t>(root, 0x38), &name) == 7 && FixStarts(name, "chassis") ? sk : nullptr;
}

// Before the constructor. True when lists were cleared.
static bool FixBefore(uint8_t* frag, const uint8_t* map) {
    const FixView v = { map };
    uint64_t skel;
    uint8_t* sk = FixBigVehicle(v, frag, &skel);
    if (!sk) return false;
    if (FixIsConstructed(frag)) {
        // 0x7f6a10 runs the constructor again on a loaded fragment whose memory
        // has moved. The work is done, but our list is not in the game's map.
        bool ours = false;
        FixWalk(v, frag, [](uint8_t*) -> const char* { return nullptr; }, [&](uint8_t* m) -> const char* {
            return FixMeshesOf(v, m, [&](uint8_t* g) -> const char* {
                if (Fld<uint64_t>(g, 0x68) == (uint64_t)g_fullList) { Fld<uint64_t>(g, 0x68) = 0; ours = true; }
                return nullptr;
            });
        });
        return ours;
    }
    FixNote note;
    memset(&note, 0, sizeof(note));
    note.bones = Fld<uint16_t>(sk, 0x5e);
    FixName(v, frag, note.name, sizeof(note.name));
    if (note.bones > kFixBones) { note.why = "no more than 255 bones are possible"; FixNoteAdd(note); return false; }
    FixWork* w = (FixWork*)VirtualAlloc(nullptr, sizeof(FixWork), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!w) { note.why = "no memory"; FixNoteAdd(note); return false; }
    bool tell = false;
    const bool lists = FixRepair(w, v, frag, sk, skel, &note, &tell);
    VirtualFree(w, 0, MEM_RELEASE);
    if (tell) FixNoteAdd(note);
    return lists;
}
// After the constructor: the cleared lists become the full list.
static void FixAfter(uint8_t* frag) {
    const FixView v = { nullptr };
    FixWalk(v, frag, [](uint8_t*) -> const char* { return nullptr; }, [&](uint8_t* m) -> const char* {
        if (!(m[0x2d] & 1)) return nullptr;
        return FixMeshesOf(v, m, [](uint8_t* g) -> const char* {
            if (!Fld<uint64_t>(g, 0x68) && Fld<uint16_t>(g, 0x72)) Fld<uint64_t>(g, 0x68) = (uint64_t)g_fullList;
            return nullptr;
        });
    });
}
extern "C" void* FragmentCtor(uint8_t* frag, const uint8_t* map) {
    const bool lists = FixBefore(frag, map);
    void* r = ((void* (*)(uint8_t*, const uint8_t*))g_fragCtor)(frag, map);
    if (lists) FixAfter(frag);
    return r;
}

// Two sites in one transaction. The second keeps the game's allocator away from
// our list: a mesh frees its list when it is destroyed, and the allocator ends
// the game on an address it does not own.
static const uint32_t kFixCtorSite = 0x6baa0c, kFixFreeSite = 0x141bfca;
static const unsigned char kFixCtorExpect[] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xec, 0x20,   // the entry, 5 bytes are replaced
    0x48, 0x8b, 0xf2, 0x48, 0x8b, 0xd9, 0xe8, 0x86, 0x1b, 0xb6, 0x00,                           // rsi = map, rbx = fragment, call 0x121c5ac
};
static const unsigned char kFixFreeExpect[] = {
    0x48, 0x8b, 0x4b, 0x68, 0xe8, 0x49, 0x50, 0xbe, 0xfe,     // mov rcx, [rbx+68h] / call 0x101c, 9 bytes are replaced
};
static const int kFixSites = 2;
enum { FIX_OFF, FIX_DONE, FIX_REFUSED, FIX_SKIPPED };
static int g_fixState = FIX_OFF;

static void FixRefuse(const char* why) {
    g_fixState = FIX_REFUSED;
    Log("AutoBoneFix: skipped, %s. Nothing in this feature was changed.", why);
}
static bool FixMatches() {
    return !memcmp((void*)(g_base + kFixCtorSite), kFixCtorExpect, sizeof(kFixCtorExpect)) &&
           !memcmp((void*)(g_base + kFixFreeSite), kFixFreeExpect, sizeof(kFixFreeExpect));
}

// Runs right after Bones255 is in place. bonesIn says whether it is.
static void ApplyFix(size_t imageSize, bool bonesIn) {
    if (!g_fixOn) return;
    if (!g_on[G_BONES]) {
        g_fixState = FIX_SKIPPED;
        Log("AutoBoneFix: skipped, it needs Bones255 and Bones255 is off in UnifiedLimitAdjuster.ini");
        return;
    }
    if (!bonesIn) { FixRefuse("it needs Bones255 and Bones255 was not applied"); return; }
    for (int i = 0; i < 4 && !FixMatches(); ++i) Sleep(50);
    if (!FixMatches()) { FixRefuse("the code at game +0x6baa0c or +0x141bfca is not the code of build 3889, or another mod has changed it"); return; }
    unsigned char* page = AllocNearGame(g_base, imageSize);
    if (!page) { FixRefuse("no trampoline memory near game"); return; }
    // Slot 0 and 1 lead to the detours. Slot 2 is the replaced first
    // instruction of the constructor, then a jump to the second one.
    const auto jump = [](unsigned char* at, uint64_t to) { at[0] = 0xFF; at[1] = 0x25; memset(at + 2, 0, 4); memcpy(at + 6, &to, 8); };
    jump(page, (uint64_t)FragmentCtor);
    jump(page + 16, (uint64_t)MeshListFree);
    memcpy(page + 32, kFixCtorExpect, 5);
    jump(page + 37, g_base + kFixCtorSite + 5);
    g_fragCtor = (uintptr_t)page + 32;
    g_gameFree = g_base + 0x101c;
    g_resumeList = g_base + kFixFreeSite + sizeof(kFixFreeExpect);
    unsigned char* const ctor = (unsigned char*)(g_base + kFixCtorSite);
    unsigned char* const list = (unsigned char*)(g_base + kFixFreeSite);
    const int64_t relCtor = (int64_t)(page - (ctor + 5)), relList = (int64_t)(page + 16 - (list + 5));
    DWORD old, oldCtor, oldList, tmp;
    if (relCtor != (int32_t)relCtor || relList != (int32_t)relList || !VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old)) {
        FixRefuse("the hooks could not be prepared");
        return;
    }
    // Every call that can fail happens before the first write.
    if (!VirtualProtect(ctor, 8, PAGE_EXECUTE_READWRITE, &oldCtor)) { FixRefuse("a page could not be unlocked"); return; }
    if (!VirtualProtect(list, 9, PAGE_EXECUTE_READWRITE, &oldList)) {
        VirtualProtect(ctor, 8, oldCtor, &tmp);
        FixRefuse("a page could not be unlocked");
        return;
    }
    const bool same = FixMatches();
    if (same) {
        // Each site changes with one write inside one cache line. The list site
        // comes first, so our list never exists without it.
        unsigned char a[8] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 }, b[8];
        const int32_t relA = (int32_t)relList, relB = (int32_t)relCtor;
        memcpy(a + 1, &relA, 4);
        memcpy(b, ctor, 8);
        b[0] = 0xE9; memcpy(b + 1, &relB, 4);
        LONG64 value;
        memcpy(&value, a, 8); _InterlockedExchange64((volatile LONG64*)list, value);
        list[8] = 0x90;                                       // no longer reached
        memcpy(&value, b, 8); _InterlockedExchange64((volatile LONG64*)ctor, value);
    }
    if (!VirtualProtect(list, 9, oldList, &tmp) || !VirtualProtect(ctor, 8, oldCtor, &tmp))
        Log("WARN: protection not restored at the bone repair sites: %lu", GetLastError());
    if (!same) { FixRefuse("another mod changed a site at the last moment"); return; }
    FlushInstructionCache(GetCurrentProcess(), list, 9);
    FlushInstructionCache(GetCurrentProcess(), ctor, 8);
    g_fixState = FIX_DONE;
    Log("AutoBoneFix: applied, %lu ms after load, trampoline page at %p", GetTickCount() - g_t0, page);
    if (*(uintptr_t*)(g_base + kModelDataPool))
        Log("AutoBoneFix: WARN vehicle models loaded before this point are not covered");
    g_fixEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HANDLE t = g_fixEvent ? CreateThread(nullptr, 0, FixLog, nullptr, 0, nullptr) : nullptr;
    if (t) { CloseHandle(t); SetEvent(g_fixEvent); }
    else Log("AutoBoneFix: no log thread, repaired files will not be listed");
}

// --------------------------------------------- decals on bones 128 to 254
// For each entity a decal touches, one of three game functions lists the
// bones that may take it: one matrix, one bone id and one detail level id per
// bone. They keep the ids in 128-byte stack arrays, and the set of bones that
// may take decals has 128 bits. The functions below replace them.
//
// An entity with 128 bones or fewer goes through the same steps as in the
// game and uses the game's own memory. An entity with more bones keeps its
// matrices in g_decalMats, because the game's block holds only 163. Its ids
// stay in the game's block, where the callers expect them.
struct alignas(16) DecalRow { float f[4]; };
struct DecalMat34 { DecalRow r[3]; };
struct DecalMat44 { DecalRow c[4]; };
enum { DECAL_FULL = 0, DECAL_FOUND = 1, DECAL_NEW = 2, DECAL_NONE = 3 };   // return values of the three functions

static const uint32_t kStockBones = 128, kDecalBones = 255;   // 0xff means no bone, so bone 255 cannot be used
alignas(16) static uint8_t g_decalMats[0x10000];              // room for five entities with 255 bones each

// Looks for a list already made for this entity since the last reset.
static bool DecalFind(uint8_t* mgr, uint32_t* outCount, DecalMat34** outMats, uint8_t** outBones, uint32_t* outLods,
                      uint32_t* outMask, uint8_t** outLodIds, void** outDraw, void* entity, uint8_t filter) {
    typedef bool (*Fn)(uint8_t*, uint32_t*, DecalMat34**, uint8_t**, uint32_t*, uint32_t*, uint8_t**, void**, void*, uint8_t);
    return ((Fn)(g_base + 0x16f6fe4))(mgr, outCount, outMats, outBones, outLods, outMask, outLodIds, outDraw, entity, filter);
}

// The game clears some bones in its set when it loads a model (0x65283c):
// chassis, wheels, windows, lights, sirens and more. It skips bones above 127
// there, so the same rule is applied here. bone is 128 to 254.
static bool DecalHighBoneAllowed(const uint8_t* modelInfo, uint32_t bone) {
    static const uint16_t kCleared[][2] = { { 0, 2 }, { 7, 0x2f }, { 0x38, 0x7f }, { 0x82, 0xb0 }, { 0x1ce, 0x1d1 } };
    const uint8_t* ids = **(const uint8_t* const* const*)(modelInfo + 0xb0) + 0x10;   // bone of each bone id
    // NamedBoneGuard stores this bone as missing, but the rule must still know it.
    uint16_t refused[8];
    const int n = NamedBoneIds(*(const uint32_t*)(modelInfo + 0x18), bone, refused, 8);
    const auto is = [&](uint32_t id) {
        for (int i = 0; i < n; ++i) if (refused[i] == id) return true;
        return ids[id] == bone;
    };
    bool cleared = false;
    for (const auto& range : kCleared)
        for (uint32_t i = range[0]; i <= range[1]; ++i) {
            if (!is(i)) continue;
            if (g_x26State == X26_DONE && i >= kNewBreakId && i < kNewBreakId + 10) continue;   // break_extra, see BoneMaskSplit
            cleared = true;
        }
    if (!cleared) return true;
    const uint32_t type = *(const uint32_t*)(modelInfo + 0x340);      // some types get a few bones back
    if (type == 11 || type == 12) return is(0x1d) || is(0x15) || is(0x16);
    if (type != 1) return false;
    for (uint32_t i = 0x9d; i <= 0xa2; ++i) if (is(i)) return true;
    return is(0x16) || is(0x1a);
}

// filter is the only bone wanted, or 0xff for all. The game reads it as a
// signed byte, so 128 and up means all there too. That stays so for entities
// with 128 bones or fewer.
static bool DecalWantsBone(uint8_t* mgr, uint8_t filter, uint8_t* entity, uint32_t bone, bool high) {
    if (high && filter != 0xff && bone != filter) return false;
    if (bone < kStockBones)
        return ((bool (*)(uint8_t*, uint8_t, void*, uint8_t))(g_base + 0x170f010))(mgr, filter, entity, (uint8_t)bone);
    return entity[0x28] != 3 || DecalHighBoneAllowed(*(const uint8_t**)(entity + 0x20), bone);   // 3 = vehicle
}

// The functions below run inside the game, so they use __movsb and __stosb
// and call nothing in the C runtime.

// The list while it is being made. The game's block is filled from both ends:
// matrices from the front, ids from the back.
struct DecalList {
    uint8_t** front; uint8_t** back;
    uint8_t* mats; uint8_t* next; uint8_t* limit;
    bool high; uint32_t count;
    uint8_t bones[256], lods[256];

    DecalList(uint8_t* mgr, bool isHigh) : high(isHigh), count(0) {
        front = (uint8_t**)(mgr + 0x3a50); back = (uint8_t**)(mgr + 0x3a58);
        mats = high ? g_decalMats + g_decalUsed : (uint8_t*)(((uintptr_t)*front + 15) & ~(uintptr_t)15);
        limit = high ? g_decalMats + sizeof(g_decalMats) : *back;
        next = mats;
    }
    DecalMat34* Slot() const { return next + sizeof(DecalMat34) > limit ? nullptr : (DecalMat34*)next; }
    void Add(uint32_t bone, uint32_t lod) {
        bones[count] = (uint8_t)bone; lods[count] = (uint8_t)lod;
        ++count; next += sizeof(DecalMat34);
    }
    // Stores the ids and claims the memory. False when the game's block is full.
    bool Close(bool withLods, uint32_t* outCount, DecalMat34** outMats, uint8_t** outBones, uint8_t** outLodIds) {
        uint8_t* b = *back - count;
        uint8_t* l = withLods ? b - count : b;
        if (l < (high ? *front : next)) return false;
        __movsb(b, bones, count);
        if (withLods) { __movsb(l, lods, count); *outLodIds = l; }
        if (high) g_decalUsed = (uint32_t)(next - g_decalMats); else *front = next;
        *back = l;
        *outCount = count; *outMats = (DecalMat34*)mats; *outBones = b;
        return true;
    }
};

static bool DecalZero(const DecalRow& r, int lanes) {
    for (int i = 0; i < lanes; ++i) if (!(r.f[i] == 0.0f)) return false;
    return true;
}
static void DecalTranspose(DecalMat34* d, const DecalMat44& m) {
    for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) d->r[r].f[c] = m.c[c].f[r];
}
static uint32_t DecalBoneCount(uint32_t n) { return n > kDecalBones ? kDecalBones : n; }

// Replaces 0x17021e0: matrices shared by all vehicles of a model.
extern "C" uint32_t DecalMatsShared(uint8_t* mgr, uint32_t* outCount, DecalMat34** outMats, uint8_t** outBones, uint32_t* outLods,
                                    uint32_t* outMask, uint8_t** outLodIds, void** outDraw, uint8_t* entity, uint8_t filter,
                                    const uint8_t* skelData, const uint8_t* matrixSet) {
    if (DecalFind(mgr, outCount, outMats, outBones, outLods, outMask, outLodIds, outDraw, entity, filter)) return DECAL_FOUND;
    const uint32_t count = DecalBoneCount(*(const uint16_t*)(skelData + 0x5e));
    const DecalMat34* src = (const DecalMat34*)(matrixSet + 0x20);
    DecalList list(mgr, count > kStockBones);
    for (uint32_t b = 0; b < count; ++b) {
        if (!DecalWantsBone(mgr, filter, entity, b, list.high) || DecalZero(src[b].r[0], 4)) continue;
        DecalMat34* d = list.Slot();
        if (!d) return DECAL_FULL;
        *d = src[b];
        list.Add(b, 0);
    }
    if (!list.count) return DECAL_NONE;
    if (!list.Close(true, outCount, outMats, outBones, outLodIds)) return DECAL_FULL;
    *outLods = 1; *outMask = 0;
    return DECAL_NEW;
}

// Replaces 0x17023f8: no live skeleton, so the bones stand in their rest pose.
extern "C" uint32_t DecalMatsSkelData(uint8_t* mgr, uint32_t* outCount, DecalMat34** outMats, uint8_t** outBones,
                                      uint8_t* entity, uint8_t filter, uint8_t* skelData) {
    uint32_t lods, mask; uint8_t* lodIds; void* draw[2];      // not wanted by this caller
    if (DecalFind(mgr, outCount, outMats, outBones, &lods, &mask, &lodIds, draw, entity, filter)) return DECAL_FOUND;
    const uint32_t count = DecalBoneCount(*(const uint16_t*)(skelData + 0x5e));
    DecalList list(mgr, count > kStockBones);
    for (uint32_t b = 0; b < count; ++b) {
        if (!DecalWantsBone(mgr, filter, entity, b, list.high)) continue;
        DecalMat44 m;
        ((void (*)(void*, int, DecalMat44*))(g_base + 0x1413d88))(skelData, (int)b, &m);
        if (DecalZero(m.c[0], 3)) continue;
        DecalMat34* d = list.Slot();
        if (!d) return DECAL_FULL;
        DecalTranspose(d, m);
        list.Add(b, 0);
    }
    if (!list.count) return DECAL_NONE;
    return list.Close(false, outCount, outMats, outBones, nullptr) ? DECAL_NEW : DECAL_FULL;
}

// Replaces 0x1702658: live skeleton, and the damaged one for bones the first hides.
extern "C" uint32_t DecalMatsSkeleton(uint8_t* mgr, uint32_t* outCount, DecalMat34** outMats, uint8_t** outBones, uint32_t* outLods,
                                      uint32_t* outMask, uint8_t** outLodIds, void** outDraw, uint8_t* entity, uint8_t filter,
                                      const uint8_t* skel, const uint8_t* skelDamaged) {
    if (DecalFind(mgr, outCount, outMats, outBones, outLods, outMask, outLodIds, outDraw, entity, filter)) return DECAL_FOUND;
    void* model = *(void**)(entity + 0x20);
    const uint32_t count = DecalBoneCount(*(const uint32_t*)(skel + 0x20));
    uint8_t used[256];                                        // bones the mesh uses, all when it has no list
    const uint16_t* map = (*(const uint16_t* (***)(void*))model)[0x80 / 8](model);
    __stosb(used, map ? 0 : 1, sizeof(used));
    if (map) {
        const uint32_t n = (*(uint16_t (***)(void*))model)[0x88 / 8](model);
        for (uint32_t i = 0; i < n; ++i) if (map[i] < 256) used[map[i]] = 1;
    }
    DecalList list(mgr, count > kStockBones);
    uint32_t lods = 1;
    for (uint32_t b = 0; b < count; ++b) {
        if (!used[b] || !DecalWantsBone(mgr, filter, entity, b, list.high)) continue;
        uint32_t lod = 0;
        const DecalMat44* m = *(const DecalMat44* const*)(skel + 0x18) + b;
        if (DecalZero(m->c[0], 3)) {
            if (!skelDamaged) continue;
            lod = 1;
            m = *(const DecalMat44* const*)(skelDamaged + 0x18) + b;
            if (DecalZero(m->c[0], 3)) continue;
        }
        DecalMat34* d = list.Slot();
        if (!d) return DECAL_FULL;
        DecalTranspose(d, *m);
        list.Add(b, lod);
        if (lod) lods = 2;
    }
    if (!list.count) return DECAL_NONE;
    if (!list.Close(true, outCount, outMats, outBones, outLodIds)) return DECAL_FULL;
    *outLods = lods; *outMask = lods > 1 ? 2 : 0;
    return DECAL_NEW;
}

#define B(s) ((const unsigned char*)(s))
static const X26Patch g_decalPatches[] = {
    { 0x1709c0e, B("\x0f\xbe\x4c\x35\x68"), B("\x0f\xb6\x4c\x35\x68"), 5, "decal bone index, unsigned" },
    { 0x1709c90, B("\x0f\xbe\x4c\x35\x68"), B("\x0f\xb6\x4c\x35\x68"), 5, "decal bone index, unsigned" },
};
// Sites with no expected bytes here belong to Bones255. They must hold the
// jump Bones255 wrote, and are turned to a detour that knows bones above 127.
// The three functions come last: until then no bone above 127 gets this far.
static const struct { uint32_t rva; const unsigned char* expect; uint32_t len; void* detour; uintptr_t* resumeSlot; uint32_t resumeRva; const char* what; } g_decalHooks[] = {
    { 0x1708066, B("\x0f\xbe\xdb\x66\x89\x5c\x24\x50"), 8, (void*)DecalBoneWord,     &g_resumeWord,  0x170806e, "decal bone index, rigid mesh" },
    { 0x1710434, B("\x48\x05\x00\x20\x00\x00"),         6, (void*)DecalArenaReset,   &g_resumeReset, 0x171043a, "decal matrix memory reset" },
    { 0x1709a6b, nullptr,                               5, (void*)BoneRemapHigh,     &g_resumeA,     0x1709ad1, "remap-init loop" },
    { 0x1707aa2, nullptr,                               6, (void*)EntryInitHigh,     &g_resumeB,     0x1707c30, "entry-init chunk" },
    { 0x17021e0, B("\x48\x8b\xc4\x48\x89\x58\x08"),     7, (void*)DecalMatsShared,   nullptr, 0, "decal bone list, shared matrices" },
    { 0x17023f8, B("\x48\x8b\xc4\x48\x89\x58\x08"),     7, (void*)DecalMatsSkelData, nullptr, 0, "decal bone list, rest pose" },
    { 0x1702658, B("\x48\x8b\xc4\x48\x89\x58\x08"),     7, (void*)DecalMatsSkeleton, nullptr, 0, "decal bone list, live skeleton" },
};
#undef B
static const int kDecalPatches = CountOf(g_decalPatches), kDecalHooks = CountOf(g_decalHooks);
static const int kDecalSites = kDecalPatches + kDecalHooks;
static const int kDecalShared = 2;                         // sites already counted by Bones255
static const int kDecalNew = kDecalSites - kDecalShared;   // what the last log line counts
static X26Site g_decalSites[kDecalSites];
enum { DECALS_OFF, DECALS_DONE, DECALS_REFUSED, DECALS_SKIPPED };
static int g_decalsState = DECALS_OFF;

// Only call this after Bones255 is in place. False when a Bones255 site is missing.
static bool DecalBuild() {
    int n = 0, shared = 0;
    for (const X26Patch& p : g_decalPatches) {
        X26Site& s = g_decalSites[n++];
        s.at = (unsigned char*)(g_base + p.rva); s.len = p.len; s.what = p.what;
        memcpy(s.expect, p.expect, p.len); memcpy(s.bytes, p.patch, p.len);
    }
    for (const auto& h : g_decalHooks) {
        X26Site& s = g_decalSites[n++];
        s.at = (unsigned char*)(g_base + h.rva); s.len = h.len; s.what = h.what;
        memset(s.bytes, 0x90, sizeof(s.bytes));            // DecalPrepareHooks writes the E9 jump here
        if (h.expect) { memcpy(s.expect, h.expect, h.len); continue; }
        for (const Site& o : g_sites)
            if (o.at == s.at && o.len == s.len) { memcpy(s.expect, o.bytes, s.len); ++shared; }
    }
    return shared == kDecalShared;
}

static int DecalMismatches(bool log) {
    int bad = 0;
    for (const X26Site& s : g_decalSites) {
        if (memcmp(s.at, s.expect, s.len) == 0) continue;
        ++bad;
        if (log) Log("DecalsHighBones: MISMATCH %s @%p (game +0x%llx)", s.what, s.at,
                     (unsigned long long)((uintptr_t)s.at - g_base));
    }
    return bad;
}

static bool DecalPrepareHooks(size_t imageSize) {
    unsigned char* page = AllocNearGame(g_base, imageSize);
    if (!page) { Log("DecalsHighBones: no trampoline memory near game"); return false; }
    Log("DecalsHighBones: trampoline page at %p", page);
    for (int i = 0; i < kDecalHooks; ++i) {
        X26Site& s = g_decalSites[kDecalPatches + i];
        unsigned char* slot = page + i * 16;
        slot[0] = 0xFF; slot[1] = 0x25;
        memset(slot + 2, 0, 4);
        memcpy(slot + 6, &g_decalHooks[i].detour, 8);
        if (g_decalHooks[i].resumeSlot) *g_decalHooks[i].resumeSlot = g_base + g_decalHooks[i].resumeRva;
        const int64_t rel = (int64_t)(slot - (s.at + 5));
        if (rel != (int32_t)rel) { Log("DecalsHighBones: %s out of rel32 reach", s.what); return false; }
        const int32_t rel32 = (int32_t)rel;
        s.bytes[0] = 0xE9;
        memcpy(s.bytes + 1, &rel32, 4);
    }
    DWORD old;
    if (!VirtualProtect(page, 0x1000, PAGE_EXECUTE_READ, &old)) {
        Log("DecalsHighBones: trampoline page not executable: %lu", GetLastError());
        return false;
    }
    return true;
}

static void DecalRelock(int n) {     // reverse order, because sites can share a page
    for (int i = n - 1; i >= 0; --i) {
        DWORD tmp;
        if (!VirtualProtect(g_decalSites[i].at, g_decalSites[i].len, g_decalSites[i].old, &tmp))
            Log("WARN: protection not restored at %s: %lu", g_decalSites[i].what, GetLastError());
    }
}

static void DecalRefuse(const char* why) {
    g_decalsState = DECALS_REFUSED;
    Log("DecalsHighBones: skipped, %s. Nothing in this feature was changed, bones 128 and up take no decals.", why);
}

// Runs after the other features. bonesIn says whether Bones255 is in place.
// Until this succeeds the game is in the same state as without the feature.
static void ApplyDecals(size_t imageSize, bool bonesIn) {
    if (!g_decalsOn) return;
    if (!g_on[G_BONES]) {
        g_decalsState = DECALS_SKIPPED;
        Log("DecalsHighBones: skipped, it needs Bones255 and Bones255 is off in UnifiedLimitAdjuster.ini");
        return;
    }
    if (!bonesIn) { DecalRefuse("it needs Bones255 and Bones255 was not applied"); return; }
    if (!DecalBuild()) { DecalRefuse("internal error, wrong number of sites"); return; }
    for (int i = 0; i < 40 && DecalMismatches(false); ++i) Sleep(50);
    if (DecalMismatches(true)) { DecalRefuse("another mod has changed this code"); return; }
    if (!DecalPrepareHooks(imageSize)) { DecalRefuse("the hooks could not be prepared"); return; }

    // Every call that can fail happens before the first write.
    for (int i = 0; i < kDecalSites; ++i) {
        X26Site& s = g_decalSites[i];
        if (!VirtualProtect(s.at, s.len, PAGE_EXECUTE_READWRITE, &s.old)) {
            Log("DecalsHighBones: VirtualProtect %s: %lu", s.what, GetLastError());
            DecalRelock(i);
            DecalRefuse("a page could not be unlocked");
            return;
        }
    }
    if (DecalMismatches(true)) {
        DecalRelock(kDecalSites);
        DecalRefuse("another mod changed a site at the last moment");
        return;
    }
    for (const X26Site& s : g_decalSites) memcpy(s.at, s.bytes, s.len);
    DecalRelock(kDecalSites);
    for (const X26Site& s : g_decalSites) FlushInstructionCache(GetCurrentProcess(), s.at, s.len);
    g_decalsState = DECALS_DONE;
    Log("DecalsHighBones: applied, %d code sites, and %d Bones255 hooks now handle bones 128 to 254", kDecalNew, kDecalShared);
}

// ------------------------------------------------------------------- worker
// Extras26, AddonCapacity and NamedBoneGuard commit on their own and stay in
// place when the other features fail. Says which of them did, for the last log line.
static const char* InPlace(const char* none) {
    const bool x26 = g_x26State == X26_DONE, pool = g_poolState == POOL_APPLIED;
    if (g_namedState == NAMED_DONE)
        return x26 && pool ? "only Extras26, AddonCapacity and NamedBoneGuard were applied" :
               x26 ? "only Extras26 and NamedBoneGuard were applied" :
               pool ? "only AddonCapacity and NamedBoneGuard were applied" : "only NamedBoneGuard was applied";
    if (x26 && pool) return "only Extras26 and AddonCapacity were applied";
    return x26 ? "only Extras26 was changed" : pool ? "only AddonCapacity was applied" : none;
}

static DWORD WINAPI Worker(LPVOID) {
    if (!g_base) return 1;
    const size_t len = ImageSize();
    if (len < 0x2854a58) { Log("image too small, not build 3889, nothing changed"); return 2; }
    if (g_extrasOn && !g_extrasState && !RegisterExtras(len, "late"))
        Log("extras: name table not readable. Not registered.");
    TryExtras26(len, "from the worker", false);
    TryNamedGuard(len, "from the worker", false);
    g_fill = g_base + 0x1881a50;
    g_buildMask = g_base + 0x574f40;
    if (!g_sites[0].at) BuildSites();   // TryPoolEarly may have done it

    // Wait until the sites of every enabled feature are decrypted. Once at
    // least half of all sites match, the code is decrypted, so a site that
    // still differs after a short grace period was changed by another mod.
    int matched = 0;
    for (int tries = 0, grace = 0; ; ++tries) {
        matched = 0;
        for (const Site& s : g_sites) if (memcmp(s.at, s.expect, s.len) == 0) ++matched;
        bool pending = false;
        for (int g = 0; g < G_COUNT; ++g) if (g_on[g] && CountMismatches(g, false)) pending = true;
        // With the other code features off, Extras26 alone still waits for the code.
        if (g_x26On && g_x26State == X26_WAIT && matched * 2 < kSites) pending = true;
        const bool named = g_namedOn && g_namedState == NAMED_WAIT;     // and so does NamedBoneGuard
        if (named && matched * 2 < kSites) pending = true;
        if (!pending || tries >= 240) break;
        if (matched * 2 >= kSites && ++grace > 4) break;
        if ((!g_x26On || g_x26State != X26_WAIT) && !named) { Sleep(500); continue; }
        // Extras26 and NamedBoneGuard have a deadline, so look more often while they wait.
        for (int i = 0; i < 10; ++i) {
            Sleep(50);
            TryExtras26(len, "from the worker", false);
            TryNamedGuard(len, "from the worker", false);
        }
    }
    if (matched * 2 < kSites) {
        for (int g = 0; g < G_COUNT; ++g) CountMismatches(g, true);
        TryExtras26(len, "from the worker", true);
        TryNamedGuard(len, "from the worker", true);
        ApplyFix(len, false);
        ApplyDecals(len, false);
        Log("sites do not match build 3889, %s", InPlace("nothing changed"));
        return 2;
    }

    int applied = 0, refused = 0;
    for (int g = 0; g < G_COUNT; ++g) {
        int count = 0;
        for (const Site& s : g_sites) if (s.group == g) ++count;
        if (!g_on[g]) { Log("%s: off in UnifiedLimitAdjuster.ini", kGroupKey[g]); continue; }
        if (g == G_POOL && g_poolState == POOL_APPLIED) { applied += count; continue; }   // done in DllMain
        if (g == G_POOL && g_poolState == POOL_LATE) { refused += count; continue; }
        if (CountMismatches(g, true)) {
            Log("%s: skipped, another mod has changed this code. Nothing in this feature was changed.", kGroupKey[g]);
            refused += count;
            continue;
        }
        if (g == G_POOL && ModelPoolExists()) { PoolTooLate(); refused += count; continue; }
        g_apply[g] = true;
        applied += count;
    }
    Log("base=%p, %d of %d sites match", (void*)g_base, matched, kSites);
    Log("timing: code readable %lu ms after load, vehicle colour data %s", GetTickCount() - g_t0,
        *(uintptr_t*)(g_base + kCarcolsKits) ? "ALREADY LOADED" : "not loaded yet");

    const bool failed = applied && (!PrepareHooks(len) || !Commit());
    // AutoBoneFix must be in place before the first vehicle loads, so it does not
    // wait for the features below.
    if (!g_fixOn) Log("AutoBoneFix: off in UnifiedLimitAdjuster.ini");
    ApplyFix(len, !failed && g_apply[G_BONES]);
    if (g_fixState == FIX_DONE) applied += kFixSites;
    if (g_fixState == FIX_REFUSED) refused += kFixSites;
    // Before the wait below, so that the logged time is right.
    if (!failed && g_apply[G_POOL]) { Log("%s: applied", kGroupKey[G_POOL]); PoolApplied(); }

    // The code is readable now. Give Extras26 the same short grace period, then
    // decide. The other features are already in place and do not wait for it.
    for (int i = 0; i < 40 && g_x26On && g_x26State == X26_WAIT; ++i) {
        TryExtras26(len, "from the worker", false);
        if (g_x26State == X26_WAIT) Sleep(50);
    }
    TryExtras26(len, "from the worker", true);
    if (g_x26State == X26_DONE) applied += kX26Code;
    if (g_x26State == X26_REFUSED) refused += kX26Code;
    for (int i = 0; i < 40 && g_namedOn && g_namedState == NAMED_WAIT; ++i) {
        TryNamedGuard(len, "from the worker", false);
        if (g_namedState == NAMED_WAIT) Sleep(50);
    }
    TryNamedGuard(len, "from the worker", true);
    if (g_namedState == NAMED_DONE) ++applied;
    if (g_namedState == NAMED_REFUSED) ++refused;

    if (failed) {
        ApplyDecals(len, false);
        Log("=== ULA aborted: %s ===", InPlace("no code sites changed"));
        return 3;
    }
    for (int g = 0; g < G_COUNT; ++g) if (g_apply[g] && g != G_POOL) Log("%s: applied", kGroupKey[g]);

    // Last, because it builds on Bones255. It has no deadline.
    if (!g_decalsOn) Log("DecalsHighBones: off in UnifiedLimitAdjuster.ini");
    ApplyDecals(len, g_apply[G_BONES]);
    if (g_decalsState == DECALS_DONE) applied += kDecalNew;
    if (g_decalsState == DECALS_REFUSED) refused += kDecalNew;
    Log("=== ULA done: %d applied, %d refused ===", applied, refused);
    return refused ? 4 : 0;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        GetModuleFileNameA(h, g_logpath, MAX_PATH);
        char* s = strrchr(g_logpath, '\\');
        if (s) strcpy(s + 1, "ula.log"); else g_logpath[0] = 0;
        g_t0 = GetTickCount();
        Log("=== ULA 0.2.0 starting ===");
        LoadSettings();
        g_base = (uintptr_t)GetModuleHandleW(nullptr);
        // The name table is plain data, so register extras here, before the
        // game hashes the table. If it is not readable yet the worker retries.
        if (!g_extrasOn) Log("Extras16: off in UnifiedLimitAdjuster.ini");
        else if (g_base && ImageSize() >= 0x2854a58) RegisterExtras(ImageSize(), "early");
        if (g_base && ImageSize() >= 0x2854a58)
            Log("timing: at load, vehicle colour data %s, first code site %s",
                *(uintptr_t*)(g_base + kCarcolsKits) ? "ALREADY LOADED" : "not loaded yet",
                *(uint8_t*)(g_base + 0x4e4df2) == 0xb9 ? "readable" : "not readable yet");
        // Extras26 must be in place before the game reads its vehicle data. Try it
        // here. If the code is not decrypted yet the worker tries again.
        if (!g_x26On) Log("Extras26: off in UnifiedLimitAdjuster.ini");
        else if (g_base && ImageSize() >= 0x2854a58) {
            TryExtras26(ImageSize(), "in DllMain", false);
            if (g_x26State == X26_WAIT) Log("Extras26: code sites do not all match in DllMain, the worker will try again");
        }
        // The vehicle model pool comes second. It shares no trampoline page and no
        // commit with Extras26, so neither feature depends on the other.
        if (g_base && ImageSize() >= 0x2854a58) TryPoolEarly(ImageSize());
        // Before the game loads its first vehicle model. Own page, own commit.
        if (!g_namedOn) Log("NamedBoneGuard: off in UnifiedLimitAdjuster.ini");
        else if (g_base && ImageSize() >= 0x2854a58) TryNamedGuard(ImageSize(), "in DllMain", false);
        HANDLE t = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
