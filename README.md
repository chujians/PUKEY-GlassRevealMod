# PUKEY GODDESS SHOT TRICK — Glass Reveal Mod

A lightweight, zero-dependency, open-source native mod for **PUKEY GODDESS SHOT TRICK** (*Drunken Goddess Reflux*, Steam AppID `4150720`) that lets you toggle revealing the hidden alcohol degree numbers (`?` -> actual number) above every glass on the table with a single hotkey.

一款面向 **《PUKEY GODDESS SHOT TRICK》（《酒鬼女神的酒诡》 / Drunken Goddess Reflux）** 的超轻量、零依赖、开源单功能 Mod：通过自定义快捷键一键将桌上所有酒杯上方的问号 `?` 切换为游戏原版揭示后的真实酒精度数，并保持透视类技能卡和对手 AI 逻辑不受影响。

---

## Features / 核心特性

- **Zero Dependencies & Non-Invasive / 零依赖、不改原文件**
  - Single 24 KB pure-Win32 `version.dll` proxy + `GlassRevealMod.ini`.
  - No UE4SS, no overlay menu, no external background process, and **no modifications to the original game `.exe` or `.pak` files**.
  - 仅需放入 `version.dll` 和 `GlassRevealMod.ini`，无需安装 UE4SS 或打开外部修改器窗口，不修改任何游戏原文件，删除即 100% 卸载。
- **Hotkey Toggle (OFF by default) / 默认关闭，一键实时切换**
  - Press **`F8`** in-game (configurable in `GlassRevealMod.ini` to avoid conflicts with other mods) to instantly reveal or hide glasses currently on the table.
  - Only responds when the game window is in the foreground.
  - 游戏中按 `F8`（可在配置文件中自由修改）即时切换，仅前台游戏窗口响应；关闭时**仅隐藏由本 Mod 临时揭示的酒杯**，游戏内合法通过技能揭示的酒杯保持不变。
- **Native Visuals / 原汁原味原生渲染**
  - Calls the game's built-in silent reveal function `ABCS_Glass::OpenToPlayer(false, nullptr)`, rendering the game's own hand-drawn digits (including two-digit numbers and focus scaling) without skill VFX spam.
  - 洗杯子（Shuffle）与新放酒杯上桌时自动保持状态，无违和感。
- **Skill Cards & AI Friendly / 保持透视类技能卡可点 & 不破坏 AI**
  - `KeepRevealCardsUsable=1`: Glasses revealed solely by this mod are still counted as unopened by `HasUnopenedGlass` / trick availability checks, so reveal-type skill cards stay clickable (and won't softlock tutorials). If you legitimately play a reveal skill card on a glass, it transitions cleanly into a legitimately revealed glass.
  - `KeepAIOriginalBehavior=1`: The opponent's glass selection AI (`SelectGlass`) continues to make decisions based on the true unmodded reveal state.
- **Update-Safe Auto-Adaptation & Signature Checks / 跨版本自动适配与防更新崩溃保护**
  - Built-in verified RVA tables for `v1.0.2.3104` and `v1.0.1.3088` (0 ms startup check) with an automatic PE `.text`/`.rdata` unique-signature resolver fallback for future minor patches.
  - Every hook validates PE section bounds, exact vtable pointers, and instruction prologues before patching; if a major game update alters function logic, hooks safely skip instead of crashing the game.

---

## Supported Game Version / 适配版本

- **Steam Windows x64**: `PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe` **v1.0.2.3104** & **v1.0.1.3088** (Unreal Engine 5.8)
- **Future Minor Updates / 后续小版本更新**: Automatic PE signature fallback when offsets shift without structural changes.

---

## Installation / 安装方法

1. Download `PUKEY_GlassRevealMod_v1.1.0.zip` from **Releases**.
2. Extract **`version.dll`** and **`GlassRevealMod.ini`** into the game's `Binaries\Win64` folder:
   ```text
   <SteamLibrary>\steamapps\common\PUKEY_GODDESS_SHOT_TRICK\PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64\
   ```
   *(The same folder containing `PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe`.)*
3. Launch the game normally from Steam.
4. During a match, press **`F8`** to toggle revealing / hiding the alcohol degrees on the glasses.

> **中文步骤**：从 Releases 下载 `PUKEY_GlassRevealMod_v1.1.0.zip`，将其中的 `version.dll` 和 `GlassRevealMod.ini` 解压到游戏目录的 `PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64\`（与 `PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe` 同级），直接从 Steam 启动游戏即可。默认关闭，对局中按 `F8` 随时开关。

---

## Configuration / 配置说明 (`GlassRevealMod.ini`)

Open `GlassRevealMod.ini` with any text editor (restart the game after editing):

```ini
[Settings]
ToggleKey=F8
DefaultEnabled=0
KeepRevealCardsUsable=1
KeepAIOriginalBehavior=1
BeepOnToggle=0
EnableLog=1
```

| Key | Default | Description |
| :--- | :--- | :--- |
| `ToggleKey` | `F8` | Hotkey to toggle reveal. Supports `F1`–`F24`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown`, `Tab`, `Pause`, `ScrollLock`, `CapsLock`, `NumLock`, `Space`, `Numpad0`–`9`, `A`–`Z`, `0`–`9`, or hex Virtual-Key codes (e.g. `0x77`). |
| `DefaultEnabled` | `0` | `0` = OFF on launch (press hotkey to enable); `1` = ON automatically on launch. |
| `KeepRevealCardsUsable` | `1` | `1` = Keep reveal-type trick cards clickable when mod reveal is active; `0` = Vanilla check. |
| `KeepAIOriginalBehavior` | `1` | `1` = Opponent AI decides based on true (non-mod) state; `0` = AI sees mod-revealed state. |
| `BeepOnToggle` | `0` | `1` = Play a brief system beep on toggle; `0` = Silent. |
| `EnableLog` | `1` | `1` = Write diagnostics (`Hooks installed: 7/7`, toggle events) to `GlassRevealMod.log`. |

---

## Uninstallation / 卸载方法

Delete these files from `PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64\` (or run `scripts/uninstall.ps1`):
- `version.dll`
- `GlassRevealMod.ini`
- `GlassRevealMod.log` (if generated)

Because original game files are never modified, deleting these files restores the game to 100% vanilla state.

---

## Compatibility / 兼容性说明

- **UE4SS / other mods**: UE4SS typically uses `dwmapi.dll` and does not conflict with `version.dll`. If you use another mod that also ships `version.dll`, only one `version.dll` can reside in `Binaries\Win64` unless chained or recompiled as a different proxy DLL.
- **Antivirus Notice**: Proxy DLLs that hook game functions in memory may occasionally trigger heuristic false positives in antivirus software. All source code is included in `src/` so you can inspect and compile `version.dll` yourself.

---

## Building from Source / 从源码编译

Requires any Windows x64 C toolchain (`zig` or MinGW-w64 `gcc` / `clang`):

```powershell
# Using scripts/build.ps1 (auto-detects zig / gcc / clang on PATH)
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

Or compile directly with MinGW-w64 `gcc`:

```powershell
gcc -shared -O2 -fno-builtin -mno-stack-arg-probe -nostdlib -e DllMain `
    -o version.dll src/version_proxy.c src/mod_main.c src/version.def `
    -lkernel32 -luser32
```

---

## Technical Overview / 实现原理简述

The proxy DLL forwards all 17 standard `version.dll` exports transparently to `%SystemRoot%\System32\version.dll` (lazy-loaded outside `DllMain` to avoid loader-lock issues). When hosted by `PUKEY_GODDESS_SHOT_TRICK-Win64-Shipping.exe`, it installs 7 verified hooks:

1. `ABCS_PlayerController::Tick` (vtable `+0x4f8`) — Safe GameThread hotkey polling and board sync.
2. `ABCS_GlassPlacementHandler::AddGlassToBoard_Implementation` (vtable `+0x738`) — Auto-reveals newly placed glasses while enabled.
3. `ABCS_GlassPlacementHandler::Reset` (vtable `+0x6d0`) — Clears tracked glass list on board reset.
4. `ABCS_Glass::OpenToPlayer_Implementation` (vtable `+0x738`) — Promotes glasses legitimately revealed by game skills out of the mod-tracked set.
5. `ABCS_GlassPlacementHandler::Shuffle` (inline hook) — Restores true flags during shuffle, then re-reveals afterward.
6. `CountUnopenedGlasses` (inline hook) — Temporarily masks mod-only revealed glasses so `HasUnopenedGlass` and reveal trick cards remain usable.
7. `ABCS_Drinker_Bartender::SelectGlass` (inline hook) — Temporarily masks mod-only revealed glasses to preserve original AI behavior.

---

## Changelog / 更新日志

### v1.1.0
- Updated verified RVA profile for game version **v1.0.2.3104** (retaining compatibility with **v1.0.1.3088**).
- Added PE section bounds validation and automatic unique-match signature scanning fallback (`ResolveProfileBySignature`) to better survive future minor game updates.
- 适配游戏最新版本 **v1.0.2.3104**（同时保留 **v1.0.1.3088** 兼容），新增 PE 区段边界校验与特征码自动定位回退机制。

### v1.0.0
- Initial release for **v1.0.1.3088** with `F8` hotkey toggle, skill-card & AI preservation, and pure-Win32 `version.dll` proxy.

---

## License

Released under the [MIT License](LICENSE).
