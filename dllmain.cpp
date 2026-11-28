#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace {

// Core 1-attempt addresses
constexpr uintptr_t kAddrIsLastHeat       = 0x006563A0;
constexpr uintptr_t kAddrAdvanceHeat      = 0x0068BA1B;
constexpr uintptr_t kAddrCareerDrag       = 0x0068BC93;
constexpr uintptr_t kAddrCareerDrift      = 0x0068BD02;

// Post-race 3-attempts table (keep only "Best" column)
constexpr uintptr_t kAddrHeaderRun1       = 0x005751AB;
constexpr uintptr_t kAddrHeaderRun2       = 0x005751CF;
constexpr uintptr_t kAddrHeaderRun3       = 0x005751F4;
constexpr uintptr_t kAddrSeriesSlotUpdate = 0x00614A8F;

// Race Day Hub visual 3 -> 1
constexpr uintptr_t kAddrHubHeats1        = 0x005679E2;
constexpr uintptr_t kAddrHubHeats2        = 0x00578D2C;
constexpr uintptr_t kAddrHubHeats3        = 0x00579478;
constexpr uintptr_t kAddrDalHeatsGetter   = 0x00538DBF;

// Pre-race banners & matchup header
constexpr uintptr_t kAddrDriftBannerHook  = 0x0061E22E;
constexpr uintptr_t kAddrMatchupHeader    = 0x005FAC5B;
constexpr uintptr_t kAddrDragOpponentCall = 0x0061C70B;

constexpr uintptr_t kAddrGetLocStr        = 0x005B8410;
constexpr uintptr_t kEmptyStr             = 0x009EE914; // ""

// Static function/return targets in .data for indirect call/jmp inside __asm
static uintptr_t gSeriesSlotRet = 0x00614A97;
static uintptr_t gDriftCarRet   = 0x0061E250;
static uintptr_t gFnGetCarHP    = 0x00613640;
static uintptr_t gFnGetCarName  = 0x00613670;
static uintptr_t gFnGetLocStr   = 0x005B8410;
static uintptr_t gFnFEPrintf    = 0x005CE4F0;

static HMODULE gModule = nullptr;

struct BytePatch {
    uintptr_t addr;
    const uint8_t* orig;
    const uint8_t* mod;
    size_t len;
};

bool WriteMemory(uintptr_t addr, const void* data, size_t len) {
    DWORD oldProtect = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), len, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        return false;
    }
    std::memcpy(reinterpret_cast<void*>(addr), data, len);
    VirtualProtect(reinterpret_cast<void*>(addr), len, oldProtect, &oldProtect);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(addr), len);
    return true;
}

bool CheckBytes(uintptr_t addr, const uint8_t* expected, size_t len) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(addr), &mbi, sizeof(mbi))) {
        return false;
    }
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) {
        return false;
    }
    return std::memcmp(reinterpret_cast<const void*>(addr), expected, len) == 0;
}

bool ApplyPatch(const BytePatch& p) {
    if (!CheckBytes(p.addr, p.orig, p.len)) {
        return false;
    }
    return WriteMemory(p.addr, p.mod, p.len);
}

bool InstallRelJumpOrCall(uintptr_t addr, uint8_t opcode, void* target, const uint8_t* orig, size_t len) {
    if (len < 5 || len > 16 || !CheckBytes(addr, orig, len)) {
        return false;
    }
    uint8_t buf[16]{};
    std::memset(buf, 0x90, len);
    buf[0] = opcode; // 0xE9 = jmp, 0xE8 = call
    intptr_t rel = reinterpret_cast<intptr_t>(target) - static_cast<intptr_t>(addr + 5);
    std::memcpy(&buf[1], &rel, 4);
    return WriteMemory(addr, buf, len);
}

// Automatically resolves <ModuleName>.ini next to the .asi file
bool BuildIniPath(char* outPath, DWORD outSize) {
    DWORD len = GetModuleFileNameA(gModule, outPath, outSize);
    if (len == 0 || len >= outSize) {
        return false;
    }
    char* dot = std::strrchr(outPath, '.');
    char* slash = std::strrchr(outPath, '\\');
    if (dot && (!slash || dot > slash) && static_cast<size_t>((dot - outPath) + 5) <= outSize) {
        std::strcpy(dot, ".ini");
        return true;
    }
    return false;
}

// 1) SeriesSlot::Update (0x00614A8F) — hide Attempt 1 / 2 / 3 cells, keep only "Best"
// esi: 0=Pos, 1=Racer, 2=Run1, 3=Run2, 4=Run3, 5=Best
__declspec(naked) void SeriesSlotUpdateHook() {
    __asm {
        cmp esi, 2
        je short blank_col
        cmp esi, 3
        je short blank_col
        cmp esi, 4
        je short blank_col
        jmp short done_col

    blank_col:
        mov eax, 0x009EE914

    done_col:
        mov ecx, [edi]
        push eax
        push 0x0097C01C
        jmp dword ptr [gSeriesSlotRet]
    }
}

// 2) Drift intro banner (0x0061E22E) — show "CAR @ HP" instead of "ROUND 1 OF 3"
__declspec(naked) void DriftCarInfoHook() {
    __asm {
        mov eax, [esp+0x20]
        push 3
        push eax
        mov ecx, esi
        call dword ptr [gFnGetCarHP]
        sub esp, 8
        fstp qword ptr [esp]
        mov eax, [esp+0x28]
        push eax
        mov ecx, esi
        call dword ptr [gFnGetCarName]
        push eax
        push 0x7AF91F86
        call dword ptr [gFnGetLocStr]
        add esp, 4
        push eax
        push 0xD90346ED
        push ebx
        call dword ptr [gFnFEPrintf]
        add esp, 4
        jmp dword ptr [gDriftCarRet]
    }
}

// 3) Drag intro banner (0x0061C70B) — strip "ROUND 1 - " prefix, keep only "OPPONENT"
const char* __cdecl DragOpponentHook(uint32_t hash) {
    using GetLocStrFn = const char* (__cdecl*)(uint32_t);
    const char* s = reinterpret_cast<GetLocStrFn>(kAddrGetLocStr)(hash);
    if (!s) {
        return s;
    }
    const char* p = s;
    while (*p != '\0') {
        unsigned char c = static_cast<unsigned char>(*p);
        if (c == '-' || c == 0x96 || c == 0x97) {
            ++p;
            while (*p == ' ') {
                ++p;
            }
            if (*p != '\0') {
                return p;
            }
            break;
        }
        ++p;
    }
    return s;
}

DWORD WINAPI InitThread(LPVOID) {
    char iniPath[MAX_PATH]{};
    bool activateMod = true;
    bool changeUI = true;

    if (BuildIniPath(iniPath, MAX_PATH)) {
        activateMod = (GetPrivateProfileIntA("Settings", "ActivateMod", 1, iniPath) != 0);
        changeUI    = (GetPrivateProfileIntA("Settings", "ChangeUIElements", 1, iniPath) != 0);
    }

    // Do not touch game memory when ActivateMod = 0
    if (!activateMod) {
        return 0;
    }

    static const uint8_t kOrigIsLastHeat[6]  = { 0x8B, 0x81, 0x2C, 0x04, 0x00, 0x00 };
    static const uint8_t kModIsLastHeat[6]   = { 0xB8, 0x01, 0x00, 0x00, 0x00, 0x90 };

    static const uint8_t kOrigAdvance[6]     = { 0x8B, 0x91, 0x2C, 0x04, 0x00, 0x00 };
    static const uint8_t kModAdvance[6]      = { 0xBA, 0x01, 0x00, 0x00, 0x00, 0x90 };

    static const uint8_t kOrigDragStat[6]    = { 0x8B, 0x88, 0x2C, 0x04, 0x00, 0x00 };
    static const uint8_t kModDragStat[6]     = { 0xB9, 0x01, 0x00, 0x00, 0x00, 0x90 };

    static const uint8_t kOrigDriftStat[6]   = { 0x8B, 0x90, 0x2C, 0x04, 0x00, 0x00 };
    static const uint8_t kModDriftStat[6]    = { 0xBA, 0x01, 0x00, 0x00, 0x00, 0x90 };

    // Wait for packed nfs.exe to unpack in memory (up to 15 seconds)
    for (int i = 0; i < 300; ++i) {
        if (CheckBytes(kAddrIsLastHeat, kOrigIsLastHeat, sizeof(kOrigIsLastHeat))) {
            break;
        }
        Sleep(50);
    }

    if (!CheckBytes(kAddrIsLastHeat, kOrigIsLastHeat, sizeof(kOrigIsLastHeat))) {
        return 0;
    }

    const BytePatch corePatches[] = {
        { kAddrIsLastHeat,  kOrigIsLastHeat, kModIsLastHeat, 6 },
        { kAddrAdvanceHeat, kOrigAdvance,    kModAdvance,    6 },
        { kAddrCareerDrag,  kOrigDragStat,   kModDragStat,   6 },
        { kAddrCareerDrift, kOrigDriftStat,  kModDriftStat,  6 },
    };

    for (const auto& p : corePatches) {
        ApplyPatch(p);
    }

    if (changeUI) {
        static const uint8_t kOrigHdr1[5]       = { 0xE8, 0x60, 0x32, 0x04, 0x00 };
        static const uint8_t kOrigHdr2[5]       = { 0xE8, 0x3C, 0x32, 0x04, 0x00 };
        static const uint8_t kOrigHdr3[5]       = { 0xE8, 0x17, 0x32, 0x04, 0x00 };
        static const uint8_t kModEmptyHdr[5]    = { 0xB8, 0x14, 0xE9, 0x9E, 0x00 };

        static const uint8_t kOrigHub1[5]       = { 0xE8, 0xA9, 0x02, 0x0F, 0x00 };
        static const uint8_t kOrigHub2[6]       = { 0x8A, 0x95, 0x08, 0xFF, 0xFF, 0xFF };
        static const uint8_t kOrigHub3[6]       = { 0x8A, 0x95, 0x08, 0xFF, 0xFF, 0xFF };
        static const uint8_t kOrigDalHeats[5]   = { 0xE8, 0xCC, 0xEE, 0x11, 0x00 };
        static const uint8_t kModMovEax1[5]     = { 0xB8, 0x01, 0x00, 0x00, 0x00 };
        static const uint8_t kModMovDl1[6]      = { 0xB2, 0x01, 0x90, 0x90, 0x90, 0x90 };

        static const uint8_t kOrigMatchupHdr[7] = { 0x8D, 0x8C, 0x24, 0x40, 0x01, 0x00, 0x00 };
        static const uint8_t kModMatchupHdr[7]  = { 0xB9, 0x14, 0xE9, 0x9E, 0x00, 0x90, 0x90 };

        const BytePatch uiPatches[] = {
            // Post-race table headers
            { kAddrHeaderRun1,     kOrigHdr1,       kModEmptyHdr,   5 },
            { kAddrHeaderRun2,     kOrigHdr2,       kModEmptyHdr,   5 },
            { kAddrHeaderRun3,     kOrigHdr3,       kModEmptyHdr,   5 },
            // Race Day Hub 3 -> 1
            { kAddrHubHeats1,      kOrigHub1,       kModMovEax1,    5 },
            { kAddrHubHeats2,      kOrigHub2,       kModMovDl1,     6 },
            { kAddrHubHeats3,      kOrigHub3,       kModMovDl1,     6 },
            { kAddrDalHeatsGetter, kOrigDalHeats,   kModMovEax1,    5 },
            // FeEventMatchup.fng header ("ROUND 1 OF 3" -> "")
            { kAddrMatchupHeader,  kOrigMatchupHdr, kModMatchupHdr, 7 },
        };

        for (const auto& p : uiPatches) {
            ApplyPatch(p);
        }

        static const uint8_t kOrigSlot[8]  = { 0x8B, 0x0F, 0x50, 0x68, 0x1C, 0xC0, 0x97, 0x00 };
        static const uint8_t kOrigDrift[5] = { 0x8B, 0x44, 0x24, 0x14, 0x52 };
        static const uint8_t kOrigDrag[5]  = { 0xE8, 0x00, 0xBD, 0xF9, 0xFF };

        InstallRelJumpOrCall(kAddrSeriesSlotUpdate, 0xE9, reinterpret_cast<void*>(&SeriesSlotUpdateHook), kOrigSlot, sizeof(kOrigSlot));
        InstallRelJumpOrCall(kAddrDriftBannerHook,  0xE9, reinterpret_cast<void*>(&DriftCarInfoHook),     kOrigDrift, sizeof(kOrigDrift));
        InstallRelJumpOrCall(kAddrDragOpponentCall, 0xE8, reinterpret_cast<void*>(&DragOpponentHook),     kOrigDrag, sizeof(kOrigDrag));
    }

    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        gModule = hModule;
        DisableThreadLibraryCalls(hModule);
        HANDLE hThread = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr);
        if (hThread) {
            CloseHandle(hThread);
        }
    }
    return TRUE;
}
