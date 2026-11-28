#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace {

constexpr uintptr_t kAddrIsLastHeat       = 0x006563A0;
constexpr uintptr_t kAddrAdvanceHeat      = 0x0068BA1B;
constexpr uintptr_t kAddrCareerDrag       = 0x0068BC93;
constexpr uintptr_t kAddrCareerDrift      = 0x0068BD02;
constexpr uintptr_t kAddrHeaderRun1       = 0x005751AB;
constexpr uintptr_t kAddrHeaderRun2       = 0x005751CF;
constexpr uintptr_t kAddrHeaderRun3       = 0x005751F4;
constexpr uintptr_t kAddrSeriesSlotUpdate = 0x00614A8F;

// Не-const переменная в .data для корректного indirect jmp в __asm
static uintptr_t gSeriesSlotRet = 0x00614A97;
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

// Автоматически подставляет .ini вместо .asi (NFSProStreet.FastStreet.ini)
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

// Хук на SeriesSlot::Update (0x00614A8F)
// esi: 0=Место, 1=Гонщик, 2=Попытка 1, 3=Попытка 2, 4=Попытка 3, 5=Лучшая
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

bool InstallSeriesSlotHook() {
    static const uint8_t kOrig[8] = { 0x8B, 0x0F, 0x50, 0x68, 0x1C, 0xC0, 0x97, 0x00 };
    if (!CheckBytes(kAddrSeriesSlotUpdate, kOrig, sizeof(kOrig))) {
        return false;
    }

    uint8_t jmpPatch[8] = { 0xE9, 0x00, 0x00, 0x00, 0x00, 0x90, 0x90, 0x90 };
    intptr_t rel = reinterpret_cast<intptr_t>(&SeriesSlotUpdateHook) - static_cast<intptr_t>(kAddrSeriesSlotUpdate + 5);
    std::memcpy(&jmpPatch[1], &rel, 4);

    return WriteMemory(kAddrSeriesSlotUpdate, jmpPatch, sizeof(jmpPatch));
}

DWORD WINAPI InitThread(LPVOID) {
    char iniPath[MAX_PATH]{};
    bool enabled = true;
    bool hideCols = true;

    if (BuildIniPath(iniPath, MAX_PATH)) {
        enabled  = (GetPrivateProfileIntA("Settings", "Enabled", 1, iniPath) != 0);
        hideCols = (GetPrivateProfileIntA("Settings", "HideAttemptColumns", 1, iniPath) != 0);
    }

    // При Enabled = 0 не трогаем память игры
    if (!enabled) {
        return 0;
    }

    static const uint8_t kOrigIsLastHeat[6] = { 0x8B, 0x81, 0x2C, 0x04, 0x00, 0x00 };
    static const uint8_t kModIsLastHeat[6]  = { 0xB8, 0x01, 0x00, 0x00, 0x00, 0x90 };

    static const uint8_t kOrigAdvance[6]    = { 0x8B, 0x91, 0x2C, 0x04, 0x00, 0x00 };
    static const uint8_t kModAdvance[6]     = { 0xBA, 0x01, 0x00, 0x00, 0x00, 0x90 };

    static const uint8_t kOrigDragStat[6]   = { 0x8B, 0x88, 0x2C, 0x04, 0x00, 0x00 };
    static const uint8_t kModDragStat[6]    = { 0xB9, 0x01, 0x00, 0x00, 0x00, 0x90 };

    static const uint8_t kOrigDriftStat[6]  = { 0x8B, 0x90, 0x2C, 0x04, 0x00, 0x00 };
    static const uint8_t kModDriftStat[6]   = { 0xBA, 0x01, 0x00, 0x00, 0x00, 0x90 };

    static const uint8_t kOrigHdr1[5]       = { 0xE8, 0x60, 0x32, 0x04, 0x00 };
    static const uint8_t kOrigHdr2[5]       = { 0xE8, 0x3C, 0x32, 0x04, 0x00 };
    static const uint8_t kOrigHdr3[5]       = { 0xE8, 0x17, 0x32, 0x04, 0x00 };
    static const uint8_t kModEmptyHdr[5]    = { 0xB8, 0x14, 0xE9, 0x9E, 0x00 };

    // Ждём распаковки nfs.exe в памяти (до 15 секунд)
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

    if (hideCols) {
        const BytePatch uiPatches[] = {
            { kAddrHeaderRun1, kOrigHdr1, kModEmptyHdr, 5 },
            { kAddrHeaderRun2, kOrigHdr2, kModEmptyHdr, 5 },
            { kAddrHeaderRun3, kOrigHdr3, kModEmptyHdr, 5 },
        };
        for (const auto& p : uiPatches) {
            ApplyPatch(p);
        }
        InstallSeriesSlotHook();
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
