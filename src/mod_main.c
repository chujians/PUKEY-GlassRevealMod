#include "win32_min.h"

// 零 CRT 依赖的极简内存与字符串辅助函数
static void MemCopy(void* dst, const void* src, size_t n) {
    uint8_t* d = (uint8_t*)dst;
    const uint8_t* s = (const uint8_t*)src;
    for (size_t i = 0; i < n; ++i) d[i] = s[i];
}

static int MemEqual(const void* a, const void* b, size_t n) {
    const uint8_t* pa = (const uint8_t*)a;
    const uint8_t* pb = (const uint8_t*)b;
    for (size_t i = 0; i < n; ++i) {
        if (pa[i] != pb[i]) return 0;
    }
    return 1;
}

static size_t StrLenA(const char* s) {
    size_t n = 0;
    while (s && s[n]) ++n;
    return n;
}

static const char* StrRChrA(const char* s, char ch) {
    const char* last = NULL;
    while (s && *s) {
        if (*s == ch) last = s;
        ++s;
    }
    return last;
}

// ============================================================================
// PUKEY GODDESS SHOT TRICK (UE 5.8 / Project Bacchus) 酒杯酒精度数揭示 Mod
// 已验证版本：1.0.2.3104 / 1.0.1.3088，并支持后续小版本 PE 特征码自动适配
// ============================================================================

typedef struct {
    const char* versionTag;
    uintptr_t   rvaGetWorld;
    uintptr_t   rvaGetMainGameSubsys;
    uintptr_t   rvaOpenToPlayerThunk;
    uintptr_t   rvaCloseFromPlayerThunk;
    uintptr_t   rvaPcVtableTickSlot;
    uintptr_t   rvaPcTickOrig;
    uintptr_t   rvaGphVtableAddGlassSlot;
    uintptr_t   rvaGphAddGlassOrig;
    uintptr_t   rvaGphVtableResetSlot;
    uintptr_t   rvaGphResetOrig;
    uintptr_t   rvaGlassVtableOpenImplSlot;
    uintptr_t   rvaGlassOpenImplOrig;
    uintptr_t   rvaGphShuffle;
    uintptr_t   rvaCountUnopenedGlasses;
    uintptr_t   rvaBartenderSelectGlass;
} GameRvaProfile;

// 已知版本的实测 RVA 表（优先 0ms 直接命中并逐项校验）
static const GameRvaProfile kKnownProfiles[] = {
    {
        "1.0.2.3104",
        0x024009C0ULL, // AActor::GetWorld
        0x04D49B10ULL, // UBCS_MainGameSubsystem::Get
        0x04D19A80ULL, // ABCS_Glass::OpenToPlayer thunk
        0x04D18670ULL, // ABCS_Glass::CloseFromPlayer thunk
        0x07918808ULL, // ABCS_PlayerController vtable + 0x4f8
        0x04DBBD40ULL, // ABCS_PlayerController::Tick
        0x07907F40ULL, // ABCS_GlassPlacementHandler vtable + 0x738
        0x04DC54A0ULL, // ABCS_GlassPlacementHandler::AddGlassToBoard_Implementation
        0x07907ED8ULL, // ABCS_GlassPlacementHandler vtable + 0x6d0
        0x04DC6B10ULL, // ABCS_GlassPlacementHandler::Reset
        0x07907738ULL, // ABCS_Glass vtable + 0x738
        0x04DC4A90ULL, // ABCS_Glass::OpenToPlayer_Implementation
        0x04DC6C00ULL, // ABCS_GlassPlacementHandler::Shuffle
        0x04DEED80ULL, // CountUnopenedGlasses
        0x04D9CEE0ULL  // ABCS_Drinker_Bartender::SelectGlass
    },
    {
        "1.0.1.3088",
        0x02400A80ULL,
        0x04D49EA0ULL,
        0x04D19E40ULL,
        0x04D18A30ULL,
        0x07919798ULL,
        0x04DBC0D0ULL,
        0x07908ED0ULL,
        0x04DC5830ULL,
        0x07908E68ULL,
        0x04DC6EA0ULL,
        0x079086C8ULL,
        0x04DC4E20ULL,
        0x04DC6F90ULL,
        0x04DEEE70ULL,
        0x04D9D270ULL
    }
};

// 对象成员偏移量（1.0.1.3088 与 1.0.2.3104 实测一致）
#define OFF_SUBSYS_GLASS_HANDLER             0x01E8ULL // UBCS_MainGameSubsystem::GlassPlacementHandler
#define OFF_GPH_GLASSES_DATA                 0x0310ULL // ABCS_GlassPlacementHandler::GlassesOnBoard.Data
#define OFF_GPH_GLASSES_NUM                  0x0318ULL // ABCS_GlassPlacementHandler::GlassesOnBoard.ArrayNum
#define OFF_GLASS_IS_OPENED_TO_PLAYER        0x02EDULL // ABCS_Glass::bIsOpenedToPlayer
#define OFF_GLASS_IS_KNOWN_TO_PLAYER         0x02EEULL // ABCS_Glass::bIsKnownToPlayer

// 函数指针类型
typedef void*    (__fastcall *FnGetWorld_t)(void* Actor);
typedef void*    (__fastcall *FnGetMainGameSubsys_t)(void* World);
typedef void     (__fastcall *FnOpenToPlayer_t)(void* Glass, uint8_t bUseSkillEffect, void* Flipbook);
typedef void     (__fastcall *FnCloseFromPlayer_t)(void* Glass);

typedef void     (__fastcall *FnPCTick_t)(void* PC, float DeltaSeconds);
typedef void*    (__fastcall *FnAddGlass_t)(void* Handler, void* DrinkData, void* Placer);
typedef void     (__fastcall *FnReset_t)(void* Handler);
typedef void     (__fastcall *FnOpenImpl_t)(void* Glass, uint8_t bUseSkillEffect, void* Flipbook);
typedef void     (__fastcall *FnShuffle_t)(void* Handler, uint8_t bArg);
typedef uint64_t (__fastcall *FnCountUnopened_t)(void* World);
typedef void*    (__fastcall *FnSelectGlass_t)(void* Bartender, void* p1, void* p2, void* p3);

// 全局游戏基址与原函数指针
static uintptr_t             g_gameBase = 0;
static FnGetWorld_t          g_fnGetWorld = NULL;
static FnGetMainGameSubsys_t g_fnGetMainGameSubsys = NULL;
static FnOpenToPlayer_t      g_fnOpenToPlayer = NULL;
static FnCloseFromPlayer_t   g_fnCloseFromPlayer = NULL;

static FnPCTick_t            g_origPCTick = NULL;
static FnAddGlass_t          g_origAddGlass = NULL;
static FnReset_t             g_origReset = NULL;
static FnOpenImpl_t          g_origOpenImpl = NULL;
static FnShuffle_t           g_origShuffle = NULL;
static FnCountUnopened_t     g_origCountUnopened = NULL;
static FnSelectGlass_t       g_origSelectGlass = NULL;

// 配置项（从 GlassRevealMod.ini 读取）
static int   g_toggleVk = VK_F8;
static int   g_enabled = 0;
static int   g_keepRevealCardsUsable = 1;
static int   g_keepAIOriginal = 1;
static int   g_beepOnToggle = 0;
static int   g_enableLog = 1;

// 运行期状态（仅在 GameThread 访问）
static int   g_prevKeyDown = 0;
static int   g_inModCall = 0;
static int   g_inShuffle = 0;
static char  g_modDir[MAX_PATH] = { 0 };
static char  g_logPath[MAX_PATH] = { 0 };

// 跟踪“仅由 Mod 临时揭示、并非游戏合法揭示”的酒杯列表
#define MAX_TRACKED_GLASSES 64
typedef struct {
    void*   glass;
    uint8_t origKnownToPlayer;
} ModGlassEntry;

static ModGlassEntry g_modOpened[MAX_TRACKED_GLASSES];
static int           g_modOpenedCount = 0;

// ============================================================================
// 日志工具（纯 Win32 CreateFileA / WriteFile，零 CRT 依赖）
// ============================================================================
static void ModLogWriteRaw(const char* text, int truncate) {
    if (!g_enableLog || g_logPath[0] == '\0') return;
    HANDLE h = CreateFileA(g_logPath, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, truncate ? CREATE_ALWAYS : OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    if (!truncate) {
        SetFilePointer(h, 0, NULL, FILE_END);
    }
    if (text && text[0]) {
        DWORD written = 0;
        WriteFile(h, text, (DWORD)StrLenA(text), &written, NULL);
    }
    CloseHandle(h);
}

static void ModLog(const char* fmt, ...) {
    if (!g_enableLog || g_logPath[0] == '\0') return;
    char body[512];
    char line[600];

    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    wvsprintfA(body, fmt, (char*)ap);
    __builtin_va_end(ap);

    SYSTEMTIME st;
    GetLocalTime(&st);
    wsprintfA(line, "[%02u:%02u:%02u.%03u] %s\r\n",
              (unsigned)st.wHour, (unsigned)st.wMinute, (unsigned)st.wSecond, (unsigned)st.wMilliseconds, body);
    ModLogWriteRaw(line, 0);
}

// ============================================================================
// 配置文件与热键解析
// ============================================================================
static int AsciiLower(int c) {
    return (c >= 'A' && c <= 'Z') ? (c + 32) : c;
}

static int AsciiUpper(int c) {
    return (c >= 'a' && c <= 'z') ? (c - 32) : c;
}

static int AsciiIsDigit(int c) {
    return (c >= '0' && c <= '9');
}

static int StrIEq(const char* a, const char* b) {
    while (*a && *b) {
        if (AsciiLower((unsigned char)*a) != AsciiLower((unsigned char)*b)) return 0;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static int StrNIEq(const char* a, const char* b, size_t len) {
    for (size_t i = 0; i < len; ++i) {
        if (!a[i] || !b[i]) return 0;
        if (AsciiLower((unsigned char)a[i]) != AsciiLower((unsigned char)b[i])) return 0;
    }
    return 1;
}

static int ParseIntBase(const char* s, int base) {
    int val = 0;
    while (*s) {
        int d = -1;
        char c = *s++;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = 10 + (c - 'a');
        else if (c >= 'A' && c <= 'F') d = 10 + (c - 'A');
        if (d < 0 || d >= base) return -1;
        val = val * base + d;
    }
    return val;
}

static int ParseVirtualKey(const char* s) {
    if (!s) return VK_F8;
    while (*s == ' ' || *s == '\t') ++s;
    char buf[64];
    size_t n = 0;
    while (*s && *s != ' ' && *s != '\t' && *s != '\r' && *s != '\n' && *s != ';' && n + 1 < sizeof(buf)) {
        buf[n++] = *s++;
    }
    buf[n] = '\0';
    if (n == 0) return VK_F8;

    // 十六进制虚拟键码（如 0x77）或纯十进制（如 119）
    if (n > 2 && buf[0] == '0' && (buf[1] == 'x' || buf[1] == 'X')) {
        int v = ParseIntBase(buf + 2, 16);
        if (v > 0 && v < 256) return v;
    }
    if (n >= 2 && AsciiIsDigit((unsigned char)buf[0])) {
        int v = ParseIntBase(buf, 10);
        if (v > 0 && v < 256) return v;
    }

    // 单字母 A~Z / 单数字 0~9
    if (n == 1) {
        char c = (char)AsciiUpper((unsigned char)buf[0]);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return (int)c;
    }

    // F1 ~ F24
    if ((buf[0] == 'F' || buf[0] == 'f') && n >= 2 && n <= 3 && AsciiIsDigit((unsigned char)buf[1])) {
        int fnum = ParseIntBase(buf + 1, 10);
        if (fnum >= 1 && fnum <= 24) return VK_F1 + (fnum - 1);
    }

    // Numpad0 ~ Numpad9
    if ((n == 7) && StrNIEq(buf, "Numpad", 6) && buf[6] >= '0' && buf[6] <= '9') {
        return VK_NUMPAD0 + (buf[6] - '0');
    }

    // 常见功能键
    if (StrIEq(buf, "Insert") || StrIEq(buf, "Ins"))       return VK_INSERT;
    if (StrIEq(buf, "Delete") || StrIEq(buf, "Del"))       return VK_DELETE;
    if (StrIEq(buf, "Home"))                               return VK_HOME;
    if (StrIEq(buf, "End"))                                return VK_END;
    if (StrIEq(buf, "PageUp") || StrIEq(buf, "PgUp"))      return VK_PRIOR;
    if (StrIEq(buf, "PageDown") || StrIEq(buf, "PgDn"))    return VK_NEXT;
    if (StrIEq(buf, "Tab"))                                return VK_TAB;
    if (StrIEq(buf, "Pause"))                              return VK_PAUSE;
    if (StrIEq(buf, "ScrollLock"))                         return VK_SCROLL;
    if (StrIEq(buf, "CapsLock"))                           return VK_CAPITAL;
    if (StrIEq(buf, "NumLock"))                            return VK_NUMLOCK;
    if (StrIEq(buf, "Space"))                              return VK_SPACE;
    if (StrIEq(buf, "Backquote") || StrIEq(buf, "Tilde") || StrIEq(buf, "Oem3") || StrIEq(buf, "`")) return VK_OEM_3;
    if (StrIEq(buf, "Minus") || StrIEq(buf, "-"))          return VK_OEM_MINUS;
    if (StrIEq(buf, "Plus") || StrIEq(buf, "="))           return VK_OEM_PLUS;

    return VK_F8;
}

static void LoadConfig(HMODULE hSelf) {
    char modPath[MAX_PATH];
    modPath[0] = '\0';
    GetModuleFileNameA(hSelf, modPath, MAX_PATH);
    const char* slash = StrRChrA(modPath, '\\');
    if (slash) {
        size_t dirLen = (size_t)(slash - modPath);
        if (dirLen < MAX_PATH - 32) {
            MemCopy(g_modDir, modPath, dirLen);
            g_modDir[dirLen] = '\0';
        }
    }

    char iniPath[MAX_PATH];
    wsprintfA(iniPath, "%s\\GlassRevealMod.ini", g_modDir);
    wsprintfA(g_logPath, "%s\\GlassRevealMod.log", g_modDir);

    g_enableLog             = GetPrivateProfileIntA("Settings", "EnableLog", 1, iniPath) != 0;
    g_enabled               = GetPrivateProfileIntA("Settings", "DefaultEnabled", 0, iniPath) != 0;
    g_keepRevealCardsUsable = GetPrivateProfileIntA("Settings", "KeepRevealCardsUsable", 1, iniPath) != 0;
    g_keepAIOriginal        = GetPrivateProfileIntA("Settings", "KeepAIOriginalBehavior", 1, iniPath) != 0;
    g_beepOnToggle          = GetPrivateProfileIntA("Settings", "BeepOnToggle", 0, iniPath) != 0;

    char keyBuf[64];
    keyBuf[0] = '\0';
    GetPrivateProfileStringA("Settings", "ToggleKey", "F8", keyBuf, sizeof(keyBuf), iniPath);
    g_toggleVk = ParseVirtualKey(keyBuf);

    // 清空上次日志，记录本次启动信息
    if (g_enableLog) {
        ModLogWriteRaw("", 1);
    }
    ModLog("GlassRevealMod started | ini=%s", iniPath);
    ModLog("Config: ToggleKey=%s (VK=0x%02X), DefaultEnabled=%d, KeepRevealCardsUsable=%d, KeepAIOriginal=%d, BeepOnToggle=%d",
           keyBuf, g_toggleVk, g_enabled, g_keepRevealCardsUsable, g_keepAIOriginal, g_beepOnToggle);
}

// ============================================================================
// 追踪列表辅助函数（全部在 GameThread 调用）
// ============================================================================
static int FindModGlassIndex(void* glass) {
    for (int i = 0; i < g_modOpenedCount; ++i) {
        if (g_modOpened[i].glass == glass) return i;
    }
    return -1;
}

static void AddModGlass(void* glass, uint8_t origKnown) {
    int idx = FindModGlassIndex(glass);
    if (idx >= 0) return;
    if (g_modOpenedCount < MAX_TRACKED_GLASSES) {
        g_modOpened[g_modOpenedCount].glass = glass;
        g_modOpened[g_modOpenedCount].origKnownToPlayer = origKnown;
        ++g_modOpenedCount;
    }
}

static void RemoveModGlassAt(int idx) {
    if (idx < 0 || idx >= g_modOpenedCount) return;
    g_modOpened[idx] = g_modOpened[g_modOpenedCount - 1];
    --g_modOpenedCount;
}

static void ClearModGlasses(void) {
    g_modOpenedCount = 0;
}

// 检查 UObject 是否处于有效存活状态（排除空指针与正在销毁的 BeginDestroyed/FinishDestroyed 对象）
static int IsAliveUObject(void* obj) {
    if (!obj) return 0;
    uint32_t objFlags = *(uint32_t*)((uint8_t*)obj + 0x08);
    // RF_BeginDestroyed (0x8000) | RF_FinishDestroyed (0x10000)
    if ((objFlags & 0x18000U) != 0) return 0;
    return 1;
}

// 安全读取当前 ABCS_GlassPlacementHandler 的 GlassesOnBoard 数组
static int GetGlassesOnBoard(void* handler, void*** outData, int32_t* outNum) {
    if (!IsAliveUObject(handler)) return 0;
    void** data = *(void***)((uint8_t*)handler + OFF_GPH_GLASSES_DATA);
    int32_t num = *(int32_t*)((uint8_t*)handler + OFF_GPH_GLASSES_NUM);
    if (!data || num <= 0 || num > MAX_TRACKED_GLASSES) {
        *outData = NULL;
        *outNum = 0;
        return 0;
    }
    *outData = data;
    *outNum = num;
    return 1;
}

// 清理已经离开桌面的旧酒杯指针（杜绝 UE 对象复用导致的误判或悬垂指针）
static void PruneModGlasses(void* handler) {
    void** data = NULL;
    int32_t num = 0;
    if (!GetGlassesOnBoard(handler, &data, &num)) {
        g_modOpenedCount = 0;
        return;
    }
    for (int i = g_modOpenedCount - 1; i >= 0; --i) {
        void* g = g_modOpened[i].glass;
        int found = 0;
        for (int j = 0; j < num; ++j) {
            if (data[j] == g) { found = 1; break; }
        }
        if (!found) {
            RemoveModGlassAt(i);
        }
    }
}

static void* GetCurrentGlassHandlerFromWorld(void* world) {
    if (!world || !g_fnGetMainGameSubsys) return NULL;
    void* subsys = g_fnGetMainGameSubsys(world);
    if (!subsys) return NULL;
    return *(void**)((uint8_t*)subsys + OFF_SUBSYS_GLASS_HANDLER);
}

// 用游戏原生静默接口 OpenToPlayer(false, nullptr) 揭示单杯酒
static void RevealGlassByMod(void* glass) {
    if (!IsAliveUObject(glass) || !g_fnOpenToPlayer) return;
    uint8_t* pOpened = (uint8_t*)glass + OFF_GLASS_IS_OPENED_TO_PLAYER;
    uint8_t* pKnown  = (uint8_t*)glass + OFF_GLASS_IS_KNOWN_TO_PLAYER;
    if (*pOpened != 0) {
        // 已经处于揭示状态（原版合法揭示或本 Mod 已揭示），不重复触发
        return;
    }
    uint8_t origKnown = *pKnown;
    AddModGlass(glass, origKnown);
    g_inModCall = 1;
    g_fnOpenToPlayer(glass, 0, NULL);
    g_inModCall = 0;
}

// 将桌上所有未揭示的酒杯立刻揭示
static void RevealAllOnBoard(void* handler) {
    PruneModGlasses(handler);
    void** data = NULL;
    int32_t num = 0;
    if (!GetGlassesOnBoard(handler, &data, &num)) return;
    for (int32_t i = 0; i < num; ++i) {
        if (IsAliveUObject(data[i])) {
            RevealGlassByMod(data[i]);
        }
    }
}

// 关闭 Mod 时：仅把“由 Mod 临时揭示”的酒杯还原回问号，游戏合法揭示的酒杯保持不动
static void HideAllModGlasses(void* handler) {
    PruneModGlasses(handler);
    if (!g_fnCloseFromPlayer) {
        ClearModGlasses();
        return;
    }
    for (int i = 0; i < g_modOpenedCount; ++i) {
        void* glass = g_modOpened[i].glass;
        uint8_t origKnown = g_modOpened[i].origKnownToPlayer;
        if (!IsAliveUObject(glass)) continue;
        g_inModCall = 1;
        g_fnCloseFromPlayer(glass);
        *((uint8_t*)glass + OFF_GLASS_IS_KNOWN_TO_PLAYER) = origKnown;
        g_inModCall = 0;
    }
    ClearModGlasses();
}

// 仅当前游戏进程窗口位于前台时才响应热键
static int IsGameWindowForeground(void) {
    HWND fg = GetForegroundWindow();
    if (!fg) return 0;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

// ============================================================================
// Hook 回调函数
// ============================================================================

// Hook 1: ABCS_PlayerController::Tick (Vtable +0x4f8)
// 在游戏主线程安全检测热键，并在开启状态下实时保持桌上酒杯揭示
static void __fastcall Hook_PCTick(void* pc, float deltaSeconds) {
    g_origPCTick(pc, deltaSeconds);

    if (!pc || !g_fnGetWorld) return;
    void* world = g_fnGetWorld(pc);
    void* handler = GetCurrentGlassHandlerFromWorld(world);

    // 检测热键上升沿
    int keyDown = (IsGameWindowForeground() && ((GetAsyncKeyState(g_toggleVk) & 0x8000) != 0)) ? 1 : 0;
    if (keyDown && !g_prevKeyDown) {
        g_enabled = !g_enabled;
        ModLog("热键触发 -> 揭示模式: %s", g_enabled ? "开启" : "关闭");
        if (g_beepOnToggle) {
            Beep(g_enabled ? 880 : 440, 60);
        }
        if (handler) {
            if (g_enabled) {
                RevealAllOnBoard(handler);
            } else {
                HideAllModGlasses(handler);
            }
        }
    }
    g_prevKeyDown = keyDown;

    // 若开启中且非洗牌中，轻量同步桌上酒杯（覆盖读档、特殊事件直接放杯等所有场景）
    if (g_enabled && !g_inShuffle && handler) {
        RevealAllOnBoard(handler);
    }
}

// Hook 2: ABCS_GlassPlacementHandler::AddGlassToBoard_Implementation (Vtable +0x738)
static void* __fastcall Hook_AddGlass(void* handler, void* drinkData, void* placer) {
    void* glass = g_origAddGlass(handler, drinkData, placer);
    if (glass && g_enabled && !g_inShuffle) {
        RevealGlassByMod(glass);
    }
    return glass;
}

// Hook 3: ABCS_GlassPlacementHandler::Reset (Vtable +0x6d0)
static void __fastcall Hook_Reset(void* handler) {
    ClearModGlasses();
    g_origReset(handler);
}

// Hook 4: ABCS_Glass::OpenToPlayer_Implementation (Vtable +0x738)
// 若游戏自身合法揭示了某个已被 Mod 揭示的杯子（如玩家使用了透视技能卡），将其转为正式合法揭示状态
static void __fastcall Hook_OpenImpl(void* glass, uint8_t bUseSkillEffect, void* flipbook) {
    if (!g_inModCall && glass) {
        int idx = FindModGlassIndex(glass);
        if (idx >= 0) {
            RemoveModGlassAt(idx);
            // 临时置 0 使原版 OpenToPlayer_Implementation 正常广播技能条件更新通知
            *((uint8_t*)glass + OFF_GLASS_IS_OPENED_TO_PLAYER) = 0;
        }
    }
    g_origOpenImpl(glass, bUseSkillEffect, flipbook);
}

// Hook 5: ABCS_GlassPlacementHandler::Shuffle (Inline Hook)
// 洗牌前临时还原真实状态让原版洗牌逻辑完全正常执行，洗牌结束后立刻重新揭示
static void __fastcall Hook_Shuffle(void* handler, uint8_t bArg) {
    g_inShuffle = 1;
    if (g_enabled && handler) {
        PruneModGlasses(handler);
        for (int i = 0; i < g_modOpenedCount; ++i) {
            void* g = g_modOpened[i].glass;
            if (!g) continue;
            *((uint8_t*)g + OFF_GLASS_IS_OPENED_TO_PLAYER) = 0;
            *((uint8_t*)g + OFF_GLASS_IS_KNOWN_TO_PLAYER)  = g_modOpened[i].origKnownToPlayer;
        }
        ClearModGlasses();
    }

    g_origShuffle(handler, bArg);
    g_inShuffle = 0;

    if (g_enabled && handler) {
        RevealAllOnBoard(handler);
    }
}

// Hook 6: CountUnopenedGlasses (Inline Hook @ RVA 0x4deee70)
// 保持透视类技能卡可点击：统计未揭示酒杯数时，把“仅由 Mod 揭示”的杯子临时视为未揭示
static uint64_t __fastcall Hook_CountUnopened(void* world) {
    if (!g_enabled || !g_keepRevealCardsUsable || g_modOpenedCount == 0 || !world) {
        return g_origCountUnopened(world);
    }

    void* handler = GetCurrentGlassHandlerFromWorld(world);
    PruneModGlasses(handler);

    void* masked[MAX_TRACKED_GLASSES];
    int maskedCount = 0;
    for (int i = 0; i < g_modOpenedCount; ++i) {
        void* g = g_modOpened[i].glass;
        if (g && *((uint8_t*)g + OFF_GLASS_IS_OPENED_TO_PLAYER) != 0) {
            *((uint8_t*)g + OFF_GLASS_IS_OPENED_TO_PLAYER) = 0;
            masked[maskedCount++] = g;
        }
    }

    uint64_t result = g_origCountUnopened(world);

    for (int i = 0; i < maskedCount; ++i) {
        *((uint8_t*)masked[i] + OFF_GLASS_IS_OPENED_TO_PLAYER) = 1;
    }
    return result;
}

// Hook 7: ABCS_Drinker_Bartender::SelectGlass (Inline Hook @ RVA 0x4d9d270)
// 保持对手 AI 选杯策略不受 Mod 临时揭示影响
static void* __fastcall Hook_SelectGlass(void* bartender, void* p1, void* p2, void* p3) {
    if (!g_enabled || !g_keepAIOriginal || g_modOpenedCount == 0 || !bartender || !g_fnGetWorld) {
        return g_origSelectGlass(bartender, p1, p2, p3);
    }

    void* world = g_fnGetWorld(bartender);
    void* handler = GetCurrentGlassHandlerFromWorld(world);
    PruneModGlasses(handler);

    void* masked[MAX_TRACKED_GLASSES];
    int maskedCount = 0;
    for (int i = 0; i < g_modOpenedCount; ++i) {
        void* g = g_modOpened[i].glass;
        if (g && *((uint8_t*)g + OFF_GLASS_IS_OPENED_TO_PLAYER) != 0) {
            *((uint8_t*)g + OFF_GLASS_IS_OPENED_TO_PLAYER) = 0;
            masked[maskedCount++] = g;
        }
    }

    void* chosen = g_origSelectGlass(bartender, p1, p2, p3);

    for (int i = 0; i < maskedCount; ++i) {
        *((uint8_t*)masked[i] + OFF_GLASS_IS_OPENED_TO_PLAYER) = 1;
    }
    return chosen;
}

// ============================================================================
// 轻量级 Vtable Hook & 14 字节绝对跳转 Inline Hook 引擎
// ============================================================================
static int PatchVtableSlot(uintptr_t slotVa, uintptr_t expectedOrigVa, void* hookFn, void** outOrigFn) {
    uintptr_t* slot = (uintptr_t*)slotVa;
    if (*slot != expectedOrigVa) {
        ModLog("Skip Vtable Hook: slot=0x%08X%08X mismatch",
               (unsigned)(slotVa >> 32), (unsigned)(slotVa & 0xFFFFFFFFULL));
        return 0;
    }
    DWORD oldProt = 0;
    if (!VirtualProtect(slot, sizeof(uintptr_t), PAGE_READWRITE, &oldProt)) {
        ModLog("Vtable VirtualProtect failed: err=%u", (unsigned)GetLastError());
        return 0;
    }
    *outOrigFn = (void*)(*slot);
    *slot = (uintptr_t)hookFn;
    VirtualProtect(slot, sizeof(uintptr_t), oldProt, &oldProt);
    return 1;
}

static int InstallInlineHook(uintptr_t targetVa, const uint8_t* expectedBytes, size_t stealLen,
                             void* hookFn, void** outTrampoline) {
    if (stealLen < 14 || stealLen > 32) return 0;
    uint8_t* target = (uint8_t*)targetVa;
    if (!MemEqual(target, expectedBytes, stealLen)) {
        ModLog("Skip Inline Hook: addr=0x%08X%08X sig mismatch",
               (unsigned)(targetVa >> 32), (unsigned)(targetVa & 0xFFFFFFFFULL));
        return 0;
    }

    // 分配可执行蹦床内存：stolen bytes + FF 25 00 00 00 00 <return_addr>
    uint8_t* tramp = (uint8_t*)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) {
        ModLog("VirtualAlloc trampoline failed: err=%u", (unsigned)GetLastError());
        return 0;
    }

    MemCopy(tramp, target, stealLen);
    tramp[stealLen + 0] = 0xFF;
    tramp[stealLen + 1] = 0x25;
    tramp[stealLen + 2] = 0x00;
    tramp[stealLen + 3] = 0x00;
    tramp[stealLen + 4] = 0x00;
    tramp[stealLen + 5] = 0x00;
    uintptr_t retAddr = targetVa + stealLen;
    MemCopy(tramp + stealLen + 6, &retAddr, sizeof(uintptr_t));
    FlushInstructionCache(GetCurrentProcess(), tramp, stealLen + 14);

    DWORD oldProt = 0;
    if (!VirtualProtect(target, stealLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
        ModLog("Inline VirtualProtect failed: err=%u", (unsigned)GetLastError());
        VirtualFree(tramp, 0, MEM_RELEASE);
        return 0;
    }

    target[0] = 0xFF;
    target[1] = 0x25;
    target[2] = 0x00;
    target[3] = 0x00;
    target[4] = 0x00;
    target[5] = 0x00;
    uintptr_t dstAddr = (uintptr_t)hookFn;
    MemCopy(target + 6, &dstAddr, sizeof(uintptr_t));
    for (size_t i = 14; i < stealLen; ++i) {
        target[i] = 0x90;
    }
    VirtualProtect(target, stealLen, oldProt, &oldProt);
    FlushInstructionCache(GetCurrentProcess(), target, stealLen);

    *outTrampoline = (void*)tramp;
    return 1;
}

static const uint8_t kSigShuffle[17] = {
    0x88, 0x54, 0x24, 0x10, 0x55, 0x53, 0x56, 0x57,
    0x41, 0x55, 0x41, 0x56, 0x48, 0x8D, 0x6C, 0x24, 0xD1
};

static const uint8_t kSigCountUnopened[19] = {
    0x40, 0x55, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48,
    0x8D, 0x6C, 0x24, 0xC1, 0x48, 0x81, 0xEC, 0xA8, 0x00, 0x00, 0x00
};

static const uint8_t kSigSelectGlass[17] = {
    0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
    0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x33, 0xF6
};

typedef struct {
    uintptr_t textVa;
    size_t    textSize;
    uintptr_t rdataVa;
    size_t    rdataSize;
    size_t    sizeOfImage;
} GamePeLayout;

static int ParseGamePeLayout(uintptr_t base, GamePeLayout* out) {
    const uint8_t* p = (const uint8_t*)base;
    if (!p || p[0] != 'M' || p[1] != 'Z') return 0;
    uint32_t peOff = *(const uint32_t*)(p + 0x3C);
    if (peOff < 0x40 || peOff > 0x1000) return 0;
    if (*(const uint32_t*)(p + peOff) != 0x00004550U) return 0; // "PE\0\0"

    uint16_t numSec   = *(const uint16_t*)(p + peOff + 6);
    uint16_t optHdrSz = *(const uint16_t*)(p + peOff + 20);
    if (numSec == 0 || numSec > 64 || optHdrSz < 0x70) return 0;

    out->textVa      = 0;
    out->textSize    = 0;
    out->rdataVa     = 0;
    out->rdataSize   = 0;
    out->sizeOfImage = *(const uint32_t*)(p + peOff + 24 + 56);

    const uint8_t* sec = p + peOff + 24 + optHdrSz;
    for (uint16_t i = 0; i < numSec; ++i) {
        const uint8_t* sh = sec + (size_t)i * 40;
        uint32_t vSize = *(const uint32_t*)(sh + 8);
        uint32_t vAddr = *(const uint32_t*)(sh + 12);
        uint32_t rSize = *(const uint32_t*)(sh + 16);
        size_t   span  = (rSize > 0 && rSize < vSize) ? (size_t)rSize : (size_t)vSize;
        if (MemEqual(sh, ".text\0\0\0", 8)) {
            out->textVa   = vAddr;
            out->textSize = span;
        } else if (MemEqual(sh, ".rdata\0\0", 8)) {
            out->rdataVa   = vAddr;
            out->rdataSize = span;
        }
    }
    return (out->textVa != 0 && out->textSize > 0x1000 &&
            out->rdataVa != 0 && out->rdataSize > 0x1000 &&
            out->sizeOfImage > out->rdataVa);
}

static int IsRvaInRange(uintptr_t rva, size_t len, uintptr_t start, size_t size) {
    return (rva >= start && len <= size && (rva - start) <= (size - len));
}

// 在 [secVa, secVa + secSize) 中搜索带通配符字节模式，仅当唯一命中（count == 1）时返回 1
static int FindUniquePattern(uintptr_t base, uintptr_t secVa, size_t secSize,
                             const uint8_t* pat, const uint8_t* mask, size_t patLen,
                             uintptr_t* outRva) {
    if (patLen < 4 || secSize < patLen) return 0;
    const uint8_t* buf = (const uint8_t*)(base + secVa);
    size_t limit = secSize - patLen;
    uintptr_t foundRva = 0;
    int hitCount = 0;

    uint8_t b0 = pat[0], b1 = pat[1], b2 = pat[2], b3 = pat[3];
    for (size_t i = 0; i <= limit; ++i) {
        if (buf[i] != b0 || buf[i + 1] != b1 || buf[i + 2] != b2 || buf[i + 3] != b3) {
            continue;
        }
        int matched = 1;
        for (size_t j = 4; j < patLen; ++j) {
            if (mask[j] && buf[i + j] != pat[j]) {
                matched = 0;
                break;
            }
        }
        if (matched) {
            foundRva = secVa + i;
            ++hitCount;
            if (hitCount > 1) return 0; // 非唯一匹配，拒绝使用
        }
    }
    if (hitCount == 1) {
        *outRva = foundRva;
        return 1;
    }
    return 0;
}

// 在 .rdata 中按 8 字节对齐查找唯一指向 targetVa 的 Vtable 槽位
static int FindUniqueRdataPtr(uintptr_t base, const GamePeLayout* pe, uintptr_t targetVa, uintptr_t* outSlotRva) {
    const uint8_t* buf = (const uint8_t*)(base + pe->rdataVa);
    uintptr_t foundRva = 0;
    int hitCount = 0;
    for (size_t off = 0; off + sizeof(uintptr_t) <= pe->rdataSize; off += sizeof(uintptr_t)) {
        if (*(const uintptr_t*)(buf + off) == targetVa) {
            foundRva = pe->rdataVa + off;
            ++hitCount;
            if (hitCount > 1) return 0;
        }
    }
    if (hitCount == 1) {
        *outSlotRva = foundRva;
        return 1;
    }
    return 0;
}

static int ResolveRel32Call(uintptr_t base, const GamePeLayout* pe, uintptr_t callInstrRva, uintptr_t* outTargetRva) {
    if (!IsRvaInRange(callInstrRva, 5, pe->textVa, pe->textSize)) return 0;
    const uint8_t* p = (const uint8_t*)(base + callInstrRva);
    if (p[0] != 0xE8 && p[0] != 0xE9) return 0;
    int32_t disp = *(const int32_t*)(p + 1);
    int64_t target = (int64_t)callInstrRva + 5 + (int64_t)disp;
    if (target <= 0) return 0;
    uintptr_t tgtRva = (uintptr_t)target;
    if (!IsRvaInRange(tgtRva, 16, pe->textVa, pe->textSize)) return 0;
    *outTargetRva = tgtRva;
    return 1;
}

static int VerifyStaticProfile(uintptr_t base, const GamePeLayout* pe, const GameRvaProfile* prof) {
    if (!IsRvaInRange(prof->rvaPcVtableTickSlot, 8, pe->rdataVa, pe->rdataSize)) return 0;
    if (!IsRvaInRange(prof->rvaGphVtableAddGlassSlot, 8, pe->rdataVa, pe->rdataSize)) return 0;
    if (!IsRvaInRange(prof->rvaGphVtableResetSlot, 8, pe->rdataVa, pe->rdataSize)) return 0;
    if (!IsRvaInRange(prof->rvaGlassVtableOpenImplSlot, 8, pe->rdataVa, pe->rdataSize)) return 0;

    if (!IsRvaInRange(prof->rvaGphShuffle, sizeof(kSigShuffle), pe->textVa, pe->textSize)) return 0;
    if (!IsRvaInRange(prof->rvaCountUnopenedGlasses, sizeof(kSigCountUnopened), pe->textVa, pe->textSize)) return 0;
    if (!IsRvaInRange(prof->rvaBartenderSelectGlass, sizeof(kSigSelectGlass), pe->textVa, pe->textSize)) return 0;

    if (*(const uintptr_t*)(base + prof->rvaPcVtableTickSlot) != base + prof->rvaPcTickOrig) return 0;
    if (*(const uintptr_t*)(base + prof->rvaGphVtableAddGlassSlot) != base + prof->rvaGphAddGlassOrig) return 0;
    if (*(const uintptr_t*)(base + prof->rvaGphVtableResetSlot) != base + prof->rvaGphResetOrig) return 0;
    if (*(const uintptr_t*)(base + prof->rvaGlassVtableOpenImplSlot) != base + prof->rvaGlassOpenImplOrig) return 0;

    if (!MemEqual((const void*)(base + prof->rvaGphShuffle), kSigShuffle, sizeof(kSigShuffle))) return 0;
    if (!MemEqual((const void*)(base + prof->rvaCountUnopenedGlasses), kSigCountUnopened, sizeof(kSigCountUnopened))) return 0;
    if (!MemEqual((const void*)(base + prof->rvaBartenderSelectGlass), kSigSelectGlass, sizeof(kSigSelectGlass))) return 0;

    return 1;
}

// 后续游戏更新时的自动特征码定位（全部采用唯一命中 + 交叉校验，任何一项存疑则放弃）
static int ResolveProfileBySignature(uintptr_t base, const GamePeLayout* pe, GameRvaProfile* out) {
    static const uint8_t patOpenImpl[] = {
        0x48, 0x83, 0xEC, 0x28, 0x0F, 0xB6, 0x81, 0xED, 0x02, 0x00, 0x00,
        0x66, 0xC7, 0x81, 0xED, 0x02, 0x00, 0x00, 0x01, 0x01, 0x84, 0xC0,
        0x75, 0x23, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x74,
        0x19, 0x48, 0x8B, 0xC8, 0xE8
    };
    static const uint8_t mskOpenImpl[] = {
        1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,0,0,0,0,1,1,1,1,
        1,1,1,1,1
    };

    static const uint8_t patOpenThunk[] = {
        0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57,
        0x48, 0x83, 0xEC, 0x30, 0x0F, 0xB6, 0xF2, 0x49, 0x8B, 0xF8, 0x48, 0x8B, 0x15, 0x00, 0x00, 0x00,
        0x00, 0x48, 0x8B, 0xD9, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xC8, 0x48, 0x8B, 0xE8, 0xE8,
        0x00, 0x00, 0x00, 0x00, 0x4C, 0x8B, 0x0B, 0x48, 0x8B, 0xCB, 0xF6, 0x80, 0xD8, 0x00, 0x00, 0x00,
        0x80, 0x75, 0x1B, 0x4C, 0x8D, 0x44, 0x24, 0x20, 0x40, 0x88, 0x74, 0x24, 0x20, 0x48, 0x8B, 0xD5,
        0x48, 0x89, 0x7C, 0x24, 0x28, 0x41, 0xFF, 0x91, 0x50, 0x02, 0x00, 0x00, 0xEB, 0x0E, 0x4C, 0x8B,
        0xC7, 0x40, 0x0F, 0xB6, 0xD6, 0x41, 0xFF, 0x91, 0x38, 0x07, 0x00, 0x00
    };
    static const uint8_t mskOpenThunk[] = {
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,
        0,1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,
        0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1
    };

    static const uint8_t patCloseThunk[] = {
        0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x15, 0x00, 0x00, 0x00,
        0x00, 0x48, 0x8B, 0xD9, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xC8, 0x48, 0x8B, 0xF8, 0xE8,
        0x00, 0x00, 0x00, 0x00, 0x4C, 0x8B, 0x0B, 0x48, 0x8B, 0xCB, 0xF6, 0x80, 0xD8, 0x00, 0x00, 0x00,
        0x80, 0x75, 0x17, 0x45, 0x33, 0xC0, 0x48, 0x8B, 0xD7, 0x48, 0x8B, 0x5C, 0x24, 0x30, 0x48, 0x83,
        0xC4, 0x20, 0x5F, 0x49, 0xFF, 0xA1, 0x50, 0x02, 0x00, 0x00, 0x48, 0x8B, 0x5C, 0x24, 0x30, 0x48,
        0x83, 0xC4, 0x20, 0x5F, 0x49, 0xFF, 0xA1, 0x40, 0x07, 0x00, 0x00
    };
    static const uint8_t mskCloseThunk[] = {
        1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,
        0,1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,
        0,0,0,0,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1
    };

    static const uint8_t patPcTick[] = {
        0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0xE8, 0x00, 0x00,
        0x00, 0x00, 0x33, 0xD2, 0x48, 0x8B, 0xCB, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x84, 0xC0, 0x74, 0x10,
        0x48, 0x8B, 0xCB, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x84, 0xC0, 0x75, 0x04, 0xB2, 0x01, 0xEB, 0x02,
        0x33, 0xD2, 0x48, 0x8B, 0xCB, 0xE8
    };
    static const uint8_t mskPcTick[] = {
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,
        0,0,1,1,1,1,1,1,0,0,0,0,1,1,1,1,
        1,1,1,1,0,0,0,0,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1
    };

    static const uint8_t patGphReset[] = {
        0x41, 0x56, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x89, 0x74, 0x24, 0x48, 0x4C, 0x8D, 0xB1, 0x10, 0x03,
        0x00, 0x00, 0x49, 0x63, 0x46, 0x08, 0x48, 0x89, 0x7C, 0x24, 0x50, 0x49, 0x8B, 0x3E
    };
    static const uint8_t mskGphReset[sizeof(patGphReset)] = {
        1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1,1,1
    };

    static const uint8_t patGphShuffle[] = {
        0x88, 0x54, 0x24, 0x10, 0x55, 0x53, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56,
        0x48, 0x8D, 0x6C, 0x24, 0xD1, 0x48, 0x81, 0xEC, 0x98, 0x00, 0x00, 0x00
    };
    static const uint8_t mskGphShuffle[sizeof(patGphShuffle)] = {
        1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1
    };

    static const uint8_t patHasUnopened[] = {
        0x48, 0x83, 0xEC, 0x28, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xC8, 0xE8, 0x00, 0x00, 0x00,
        0x00, 0x48, 0xC1, 0xE8, 0x20, 0x85, 0xC0, 0x0F, 0x9F, 0xC0, 0x48, 0x83, 0xC4, 0x28, 0xC3
    };
    static const uint8_t mskHasUnopened[] = {
        1,1,1,1,1,0,0,0,0,1,1,1,1,0,0,0,
        0,1,1,1,1,1,1,1,1,1,1,1,1,1,1
    };

    static const uint8_t patSelectGlass[] = {
        0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48,
        0x83, 0xEC, 0x40, 0x33, 0xF6, 0x0F, 0x29, 0x74, 0x24, 0x30, 0x49, 0x8B
    };
    static const uint8_t mskSelectGlass[sizeof(patSelectGlass)] = {
        1,1,1,1,1,1,1,1,1,1,1,1,
        1,1,1,1,1,1,1,1,1,1,1,1
    };

    uintptr_t rvaHasUnopened = 0;

    if (!FindUniquePattern(base, pe->textVa, pe->textSize, patOpenImpl, mskOpenImpl, sizeof(patOpenImpl), &out->rvaGlassOpenImplOrig)) {
        ModLog("AutoScan failed: OpenToPlayer_Impl");
        return 0;
    }
    if (!ResolveRel32Call(base, pe, out->rvaGlassOpenImplOrig + 0x18, &out->rvaGetWorld) ||
        !ResolveRel32Call(base, pe, out->rvaGlassOpenImplOrig + 0x25, &out->rvaGetMainGameSubsys)) {
        ModLog("AutoScan failed: GetWorld / GetMainGameSubsys");
        return 0;
    }
    if (!FindUniqueRdataPtr(base, pe, base + out->rvaGlassOpenImplOrig, &out->rvaGlassVtableOpenImplSlot)) {
        ModLog("AutoScan failed: Glass OpenImpl vtable slot");
        return 0;
    }

    if (!FindUniquePattern(base, pe->textVa, pe->textSize, patOpenThunk, mskOpenThunk, sizeof(patOpenThunk), &out->rvaOpenToPlayerThunk)) {
        ModLog("AutoScan failed: OpenToPlayer thunk");
        return 0;
    }
    if (!FindUniquePattern(base, pe->textVa, pe->textSize, patCloseThunk, mskCloseThunk, sizeof(patCloseThunk), &out->rvaCloseFromPlayerThunk)) {
        ModLog("AutoScan failed: CloseFromPlayer thunk");
        return 0;
    }

    if (!FindUniquePattern(base, pe->textVa, pe->textSize, patPcTick, mskPcTick, sizeof(patPcTick), &out->rvaPcTickOrig) ||
        !FindUniqueRdataPtr(base, pe, base + out->rvaPcTickOrig, &out->rvaPcVtableTickSlot)) {
        ModLog("AutoScan failed: PC::Tick");
        return 0;
    }

    if (!FindUniquePattern(base, pe->textVa, pe->textSize, patGphReset, mskGphReset, sizeof(patGphReset), &out->rvaGphResetOrig) ||
        !FindUniqueRdataPtr(base, pe, base + out->rvaGphResetOrig, &out->rvaGphVtableResetSlot)) {
        ModLog("AutoScan failed: GPH::Reset");
        return 0;
    }
    // AddGlassToBoard_Implementation 位于同一张 Vtable 的 Reset 槽位 + 0x68 (+0x6d0 -> +0x738)
    out->rvaGphVtableAddGlassSlot = out->rvaGphVtableResetSlot + 0x68;
    if (!IsRvaInRange(out->rvaGphVtableAddGlassSlot, 8, pe->rdataVa, pe->rdataSize)) {
        ModLog("AutoScan failed: GPH::AddGlass slot OOB");
        return 0;
    }
    uintptr_t addGlassVa = *(const uintptr_t*)(base + out->rvaGphVtableAddGlassSlot);
    if (addGlassVa <= base || !IsRvaInRange(addGlassVa - base, 16, pe->textVa, pe->textSize)) {
        ModLog("AutoScan failed: GPH::AddGlass target invalid");
        return 0;
    }
    out->rvaGphAddGlassOrig = addGlassVa - base;

    if (!FindUniquePattern(base, pe->textVa, pe->textSize, patGphShuffle, mskGphShuffle, sizeof(patGphShuffle), &out->rvaGphShuffle)) {
        ModLog("AutoScan failed: GPH::Shuffle");
        return 0;
    }

    if (!FindUniquePattern(base, pe->textVa, pe->textSize, patHasUnopened, mskHasUnopened, sizeof(patHasUnopened), &rvaHasUnopened) ||
        !ResolveRel32Call(base, pe, rvaHasUnopened + 0x0C, &out->rvaCountUnopenedGlasses) ||
        !MemEqual((const void*)(base + out->rvaCountUnopenedGlasses), kSigCountUnopened, sizeof(kSigCountUnopened))) {
        ModLog("AutoScan failed: CountUnopenedGlasses");
        return 0;
    }

    if (!FindUniquePattern(base, pe->textVa, pe->textSize, patSelectGlass, mskSelectGlass, sizeof(patSelectGlass), &out->rvaBartenderSelectGlass)) {
        ModLog("AutoScan failed: Bartender::SelectGlass");
        return 0;
    }

    out->versionTag = "auto-sigscan";
    return 1;
}

static int IsTargetGameProcess(void) {
    char exePath[MAX_PATH];
    exePath[0] = '\0';
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    const char* base = StrRChrA(exePath, '\\');
    base = base ? (base + 1) : exePath;
    return StrIEq(base, "PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe");
}

static void InstallMod(HMODULE hSelf) {
    if (!IsTargetGameProcess()) {
        // 非目标主程序（如启动器/崩溃报告器），仅作为普通 version.dll 透明转发
        return;
    }

    LoadConfig(hSelf);

    g_gameBase = (uintptr_t)GetModuleHandleA(NULL);
    if (!g_gameBase) {
        ModLog("获取主模块基址失败");
        return;
    }

    GamePeLayout pe;
    if (!ParseGamePeLayout(g_gameBase, &pe)) {
        ModLog("解析游戏 PE 区段失败，安全跳过 Hook 安装");
        return;
    }

    GameRvaProfile active;
    int resolved = 0;
    const size_t numProfiles = sizeof(kKnownProfiles) / sizeof(kKnownProfiles[0]);
    for (size_t i = 0; i < numProfiles; ++i) {
        if (VerifyStaticProfile(g_gameBase, &pe, &kKnownProfiles[i])) {
            active = kKnownProfiles[i];
            resolved = 1;
            break;
        }
    }

    if (!resolved) {
        ModLog("未命中已知静态版本表，尝试特征码自动定位...");
        if (ResolveProfileBySignature(g_gameBase, &pe, &active)) {
            resolved = 1;
        }
    }

    if (!resolved) {
        ModLog("所有定位方式均未通过校验，已安全跳过 Hook 安装 (GameBase=0x%08X%08X)",
               (unsigned)(g_gameBase >> 32), (unsigned)(g_gameBase & 0xFFFFFFFFULL));
        return;
    }

    ModLog("Target profile matched: %s | GetWorld=0x%08X Subsys=0x%08X Open=0x%08X Close=0x%08X",
           active.versionTag,
           (unsigned)active.rvaGetWorld,
           (unsigned)active.rvaGetMainGameSubsys,
           (unsigned)active.rvaOpenToPlayerThunk,
           (unsigned)active.rvaCloseFromPlayerThunk);

    g_fnGetWorld          = (FnGetWorld_t)(g_gameBase + active.rvaGetWorld);
    g_fnGetMainGameSubsys = (FnGetMainGameSubsys_t)(g_gameBase + active.rvaGetMainGameSubsys);
    g_fnOpenToPlayer      = (FnOpenToPlayer_t)(g_gameBase + active.rvaOpenToPlayerThunk);
    g_fnCloseFromPlayer   = (FnCloseFromPlayer_t)(g_gameBase + active.rvaCloseFromPlayerThunk);

    int okCount = 0;

    // 1. Vtable Hooks
    okCount += PatchVtableSlot(g_gameBase + active.rvaPcVtableTickSlot,
                               g_gameBase + active.rvaPcTickOrig,
                               (void*)Hook_PCTick, (void**)&g_origPCTick);

    okCount += PatchVtableSlot(g_gameBase + active.rvaGphVtableAddGlassSlot,
                               g_gameBase + active.rvaGphAddGlassOrig,
                               (void*)Hook_AddGlass, (void**)&g_origAddGlass);

    okCount += PatchVtableSlot(g_gameBase + active.rvaGphVtableResetSlot,
                               g_gameBase + active.rvaGphResetOrig,
                               (void*)Hook_Reset, (void**)&g_origReset);

    okCount += PatchVtableSlot(g_gameBase + active.rvaGlassVtableOpenImplSlot,
                               g_gameBase + active.rvaGlassOpenImplOrig,
                               (void*)Hook_OpenImpl, (void**)&g_origOpenImpl);

    // 2. Inline Hooks（均先验证精确特征字节，版本不符则安全跳过）
    okCount += InstallInlineHook(g_gameBase + active.rvaGphShuffle,
                                 kSigShuffle, sizeof(kSigShuffle),
                                 (void*)Hook_Shuffle, (void**)&g_origShuffle);

    okCount += InstallInlineHook(g_gameBase + active.rvaCountUnopenedGlasses,
                                 kSigCountUnopened, sizeof(kSigCountUnopened),
                                 (void*)Hook_CountUnopened, (void**)&g_origCountUnopened);

    okCount += InstallInlineHook(g_gameBase + active.rvaBartenderSelectGlass,
                                 kSigSelectGlass, sizeof(kSigSelectGlass),
                                 (void*)Hook_SelectGlass, (void**)&g_origSelectGlass);

    ModLog("Hooks installed: %d/7 (Profile=%s, GameBase=0x%08X%08X)",
           okCount, active.versionTag,
           (unsigned)(g_gameBase >> 32), (unsigned)(g_gameBase & 0xFFFFFFFFULL));
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpReserved) {
    (void)lpReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hinstDLL);
        InstallMod(hinstDLL);
    }
    return TRUE;
}
