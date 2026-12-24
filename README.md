# MailMaster Font Rendering

[![Windhawk](https://img.shields.io/badge/Windhawk-1.7.3%2B-6f42c1)](https://windhawk.net/)
[![Platform](https://img.shields.io/badge/Windows-10%20%7C%2011-0078d4)](#requirements)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)

A Windhawk mod that makes NetEase MailMaster use the installed hinted MiSans font through Qt's native DirectWrite path — without touching a single MailMaster file, shortcut, or startup entry.

一个 **Windhawk mod**：邮箱大师每次启动时只在进程内存里修正三处渲染问题，让它使用系统安装的 hinted MiSans。官方 DLL、主题资源、快捷方式和启动项都保持原样；从任何方式启动都生效，官方更新后也无需重新打文件补丁。

> 邮箱大师自带的“高清屏文字显示优化”开关实际是强制 Qt 使用 FreeType 的兼容选项，本 mod 会把开启时的 `freetype` 重定向为 `native`，关闭时官方默认路径也是 DirectWrite，两种状态都能正常使用。

> 独立社区项目，不是网易或 Windhawk 官方产品。仓库已按 Windhawk 官方的单文件源码布局与元数据规范整理，但**尚未提交/合并进官方 `windhawk-mods` 目录**；通过 Windhawk 内置商店一键安装仅在官方收录后可用，当前认证状态见下文。
>
> v1.1.0 起名称统一为 **MailMaster Font Rendering**（ID / 仓库 `mailmaster-font-rendering`），替代早期技术化的 “MailMaster Hinted Font Hook” / `mailmaster-font-hook`。旧名仅保留在本仓库历史 Release 和迁移说明中。

## Why this exists

MailMaster's 32-bit UI bundles an old Qt 5 build with awkward Chinese text rendering:

- it forces Qt's bundled FreeType engine, which loses subpixel glyph positioning;
- `qwindows.dll` defaults to a sharper, rougher DirectWrite antialias mode;
- its theme passes the malformed family string `"Microsoft YaHei, NSimSun"` as one family, so regular/bold face selection is wrong.

File-patching these three things only works until an official update replaces the files; a launcher wrapper interferes with how the app is started. This mod instead lets Windhawk inject into every new `mailmaster.exe` process, then applies the changes in that process's memory. Nothing in the installation directory is changed.

## What it changes (memory only)

| Target | In-memory change |
|---|---|
| `mastercore.dll` | `windows:fontengine=freetype` → equal-length `windows:fontengine=native\0\0` |
| `qwindows.dll` | Two DirectWrite mode branches: opcode `11 → 0A`, immediate `02 → 05`, selecting `NATURAL_SYMMETRIC` (mode 5) |
| Loaded RCC buffer for `res/themes/default.rcc` | `font-family: "Microsoft YaHei, NSimSun";` → `font-family: "Microsoft YaHei UI";` plus six padding spaces (same 40-byte length, same CSS weight) |

How it stays safe and update-friendly:

- `mastercore.dll` is searched across its mapped image for the unique original string; no file offset is hardcoded.
- `qwindows.dll` is matched by a 37-byte instruction signature that excludes relocated IAT addresses. Both branches must contain the expected original bytes before anything is written.
- The theme is patched only when the original declaration is found in the writable ~8 MiB RCC allocation; the resource structure is never rebuilt or saved.
- Wrong counts, changed bytes or missing modules are logged as unsupported and skipped — the mod does not write to unrecognized memory.
- On process exit all changes disappear. There is no on-disk patch state to clean up.

The mod registers a loader DLL-notification callback and one short-lived watcher thread. The watcher exits as soon as it patches the RCC buffer (roughly 0.1–1.9 s during cold/update-relaunch startup in testing). It is not a service or polling daemon; Windhawk itself is the only resident host.

## Requirements

- Windows 10/11 x64, 32-bit MailMaster UI (`mailmaster.exe`)
- [Windhawk](https://windhawk.net/) **1.7.3 or newer**, installed and its service running
- The system-level **hinted MiSans font replacement already installed**. This repository does **not** include fonts and does not modify fonts. The mod requests `Microsoft YaHei UI`; if that family is still stock Microsoft YaHei, spacing improves but the glyphs are not MiSans.

The mod source declares `@architecture x86`, matching MailMaster's 32-bit UI and the released x86 DLL built with Windhawk's bundled toolchain.

## Official Windhawk status and installation

### Official catalog route (not yet available)

This repository is laid out for upstream submission: the canonical mod is the single file [mods/mailmaster-font-rendering.wh.cpp](mods/mailmaster-font-rendering.wh.cpp), with a unique lowercase/hyphen id, matching `@github` author, explicit `@license MIT`, explicit `@architecture x86`, and a user-facing embedded Windhawk README.

Windhawk's official catalog is fed from [ramensoftware/windhawk-mods](https://github.com/ramensoftware/windhawk-mods). A new mod is submitted as a PR containing only `mods/<mod-id>.wh.cpp`; upstream performs automated validation plus AI/human review. **This mod has not been submitted or accepted there yet, so it is not installable from Windhawk's catalog as an official listing.** Once/if accepted, normal installation is the standard Windhawk **Install mod** button.

### Developer/local fallback for the pre-release ZIP

Until an upstream listing exists, the GitHub Release ZIP contains a prebuilt 32-bit DLL and manual local-install helper. Extract it and run from elevated PowerShell 7:

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File .\Install-WindhawkMod.ps1 -Apply
```

Omit `-Apply` for a read-only preview. The helper writes only a local Windhawk mod entry:

1. copies the DLL to `C:\ProgramData\Windhawk\Engine\Mods\32\`;
2. copies the readable `.wh.cpp` source to `C:\ProgramData\Windhawk\ModsSource\local@mailmaster-font-rendering.wh.cpp`, which is where Windhawk's details page and editor read local-mod metadata/readme;
3. registers `HKLM\SOFTWARE\Windhawk\Engine\Mods\local@mailmaster-font-rendering` with `LibraryFileName`, `Include=mailmaster.exe`, `Architecture=x86`, `Version=1.1.1`.

This is a local developer fallback, equivalent to loading a custom local mod, **not** Windhawk's official catalog installer. It requires elevation because Windhawk stores local mods under ProgramData/HKLM. The mod does not alter MailMaster's own files or registry.

Close MailMaster completely (including tray) before running the installer. On a machine with the earlier v1.0.x local mod, the helper also removes the old `local@mailmaster-font-hook` Windhawk entry, DLLs and ModsSource file, so the renamed mod does not run alongside the old one. Then launch MailMaster by any ordinary method. No launcher, shortcut edit, Run edit, or wrapper is involved. The installed local entry can be inspected or edited from Windhawk's UI like a normal locally built mod. Disable/remove it through Windhawk if the official catalog listing becomes available and you prefer that managed installation.

To inspect local behavior, see `%TEMP%\MailMasterFontRendering.log`. A successful fresh start contains lines like these for that PID:

```text
INIT uid main process
DllNotification register status=0x0 ...
MASTERCORE PATCHED: windows:fontengine=freetype -> native at RVA ... elapsed=... ms
THEME PATCHED in-memory RCC declaration at ... candidates=1 ...
QWINDOWS PATCHED: directwrite mode 5 at ... size=1236992
```

Only the main UI process is modified. Worker processes launched with `--type=...` return early from `Wh_ModInit` without installing a callback or thread.

## Uninstall the local build

With MailMaster closed, from elevated PowerShell 7 in the extracted package directory:

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File .\Uninstall-WindhawkMod.ps1 -Apply
```

This removes only this local mod's Windhawk registry key and DLL. If you disable/remove it in the Windhawk UI instead, already-running MailMaster processes keep their in-memory state until restarted.

## Verified official-update survival

On 2026-12-24, the **previously installed, unchanged v1.0.0 hook** was tested across a real in-app official update:

1. MailMaster `5.7.5.1011` → About → **检查新版本** showed **发现新版本 5.7.6.1003**.
2. Clicked official **立即更新**; installer log: `DidInstall: Install success.`
3. Clicked official **立即重启**. The updater relaunched MailMaster `5.7.6.1003` from its new version directory.
4. Without reinstalling, editing or disabling the mod, the existing hook automatically patched the new process. No files were patched on disk.

Observed hook log for new main PID `15680`:

```text
08:00:46.789 INIT uid main process
08:00:48.624 MASTERCORE PATCHED ... at RVA 0x130f220 ... elapsed=1843 ms
08:00:48.650 THEME PATCHED ... candidates=1 elapsed=1875 ms
08:00:49.309 QWINDOWS PATCHED: directwrite mode 5 ... base=60430000 size=1236992
```

New `mastercore.dll` moved from RVA `0x1308200` to `0x130f220`; the runtime pattern search handled it without code changes. The new process's memory was read back directly: `windows:fontengine=native`, qwindows opcode/immediate `0A`/`05`, and `font-family: "Microsoft YaHei UI";` padded in place in the RCC heap buffer. Files on disk at the same time were the official updated files:

| File in `5.7.6.1003` | Official SHA-256 | In memory |
|---|---|---|
| `mastercore.dll` (24,280,056 bytes) | `4778233335870BC609D1ED84EE3CC8CB9E104168D13232F76895E8FBB19CCBF6` | `native` |
| `platforms\qwindows.dll` (1,219,568 bytes) | `4D1EAF41136AC3FAEFB76F5CF2EFE8E7F8A11FD6A943A8B11F2F2A8BE5CFE19B` | mode 5 |
| `res\themes\default.rcc` (8,431,792 bytes) | `EA60E034546F80224CA52A50C70C27FF0D6497FB583500E6BB4D18B51B8808B0` | repaired CSS |

Frida recorded **184 actual glyph draws** in the updated inbox view, zero errors: all DirectWrite engine type 8, all requested family `Microsoft YaHei UI`, weights 50/75/87 at 11–16 px, fractional x positions preserved, and no dedicated `DHintN`/`Mail Display` font requests. New UI layout rendered normally.

### Renamed v1.1.0 artifact re-test on the updated version

After renaming, v1.1.0 was built from the official-layout source, installed under the new local Windhawk id, and MailMaster 5.7.6.1003 was restarted from the official root executable. The old id was absent, the old DLL was removed, and `%TEMP%\MailMasterFontRendering.log` showed all three patches from the new artifact (`mastercore.dll` RVA `0x130f220` at 94ms, theme at 125ms, qwindows at 586ms after init). Direct memory readback again confirmed `native`, `0A`/`05` and the repaired CSS while the updated official files stayed unchanged. Frida recorded **219 glyph draws, 0 errors**, all DirectWrite type 8, family `Microsoft YaHei UI`, weights 50/75/87 with fractional positions. The new name is therefore validated on the actual shipped DLL, not only on its predecessor.

v1.1.1 is a packaging/metadata fix only: the release now carries the canonical `.wh.cpp`, the installer places it in Windhawk's `ModsSource` directory so the UI details/editor can read the friendly name, description and readme, and superseded same-id DLLs are cleaned up. The rebuilt DLL's code section is byte-identical to runtime-tested v1.1.0 and was also launched successfully as v1.1.1 (three PATCHED log entries and memory readback). Windhawk's installed-mods page showed the friendly title and description with the switch enabled.

### Earlier verification on 5.7.5.1011

Fresh start of the pristine official 5.7.5.1011 files with v1.0.0: hook patched at RVA `0x1308200`; Frida recorded 295 type-8 glyph draws, all `Microsoft YaHei UI`, weights 50/75/87. Official disk hashes were `mastercore.dll BB024C42…C84FE2`, `qwindows.dll 4D1EAF41…CFE19B`, `default.rcc 9AC79473…4736B14` (full hashes in validation record).

Full technical evidence: [docs/VALIDATION.md](docs/VALIDATION.md).

## Update behavior and limits

- **Disk files are never modified.** Official updates replace DLLs/RCC; there is no static patch to restore or reapply.
- **The hook lives outside the app.** Windhawk's local config/DLL are under `ProgramData`/HKLM and survived the in-app update.
- **Injection is by process image name**, `mailmaster.exe`, not by version directory or shortcut. The updater's own relaunch into 5.7.6.1003 was hooked automatically.
- Each fresh process starts from its official mapped image and rules run again.

**Compatibility boundary:** verified on MailMaster 5.7.5.1011 and 5.7.6.1003 (qwindows identical). This is still a version-sensitive hook. If NetEase upgrades Qt, changes the mode-selection instructions, or obfuscates/packs the theme, the affected rule logs `unsupported` and is skipped without writing unknown memory; a mod update would then be needed. The mod performs no network access and never downloads code.

## Repository layout and Windhawk metadata

```text
mods/mailmaster-font-rendering.wh.cpp   canonical mod source (official upstream layout)
docs/VALIDATION.md                 test evidence for both MailMaster versions
scripts/build_mod.py               builds with installed Windhawk 1.7.3 toolchain
dist/                              optional local-install ZIP for pre-catalog testing
CHANGELOG.md, LICENSE, README.md
```

Source metadata uses the official Windhawk keys:

```text
@id            mailmaster-font-rendering     unique, [a-z0-9-]
@name          MailMaster Font Rendering
@version       1.1.1
@author        EastMG
@github        https://github.com/EastMG    matches account/profile
@license       MIT
@include       mailmaster.exe
@architecture  x86
```

The older `@homepage` value that pointed at the GitHub repository was removed because Windhawk defines `@homepage` as the author's website. The canonical source moved from the repository root to `mods/mailmaster-font-rendering.wh.cpp` to match upstream submission layout. User-facing documentation from this file is also in the `// ==WindhawkModReadme==` block inside the `.wh.cpp`, which is what Windhawk displays.

Names follow the official catalog's predominant style: a concise Title Case feature name (3–4 words) and a matching functional kebab-case id. “Hinted” was removed because the mod does not hint fonts — it uses already-hinted fonts installed system-wide. “Hook” was removed from the product name because it describes implementation, not the visible text-rendering improvement; only historical versions and the legacy-ID migration constant retain the old spelling.

## Build from source

From the repository root on Windows with Windhawk 1.7.3 installed at its default location:

```powershell
python .\scripts\build_mod.py
```

It uses Windhawk's bundled `Compiler\bin\clang++.exe` and `Engine\1.7.3\32\windhawk.lib`, producing `build\local@mailmaster-font-rendering_1.1.1_240004.dll`. Python 3 standard library only. The local build id uses Windhawk's reserved `local@` namespace; an upstream catalog build is compiled by upstream with the public mod id. Binary hashes may differ across rebuilds due to embedded build metadata; the source behavior is unchanged. `dist\SHA256SUMS.txt` records the release artifact hashes.

## Privacy and scope

- No network access, telemetry, analytics, credential access, or remote code.
- Reads/writes only the MailMaster UI process memory and an optional `%TEMP%\MailMasterFontRendering.log`.
- No changes to MailMaster files, shortcuts, Run entries, services, drivers, scheduled tasks, or fonts.
- Windhawk is a system-wide resident hook host installed and managed separately by the user.
- The local fallback installer requires admin only to write Windhawk's protected program-data DLL and HKLM configuration.

## License

[MIT](LICENSE). MailMaster, MiSans and Windhawk belong to their respective owners. Fonts are not distributed here.
