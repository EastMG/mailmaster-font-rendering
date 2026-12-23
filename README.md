# MailMaster Hinted Font Hook

[![Windhawk](https://img.shields.io/badge/Windhawk-1.7.3%2B-6f42c1)](https://windhawk.net/)
[![Platform](https://img.shields.io/badge/Windows-10%20%7C%2011-0078d4)](#requirements)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)

A local **Windhawk mod** that makes NetEase MailMaster use the installed hinted MiSans font through Qt's native DirectWrite path — without touching a single MailMaster file, shortcut, or startup entry.

一个给 **网易邮箱大师** 用的 Windhawk 本地 mod：每次进程启动时只在内存中修正三处渲染问题，让邮箱大师使用系统里安装的 hinted MiSans。官方 DLL、主题资源保持原样，更新可覆盖它们；从任何方式启动都生效，不需要启动器，也不需要每次重新打文件补丁。

> 非网易、非 Windhawk 官方项目。仅在 Windows 上针对网易邮箱大师 5.7.5.1011（32 位 Qt 5.15.2）真机验证。

## Why this exists

MailMaster's 32-bit UI bundles an old Qt 5 build with awkward Chinese text rendering:

- it forces Qt's bundled FreeType engine, which loses subpixel glyph positioning;
- `qwindows.dll` defaults to a sharper, rougher DirectWrite antialias mode;
- its theme passes the malformed family string `"Microsoft YaHei, NSimSun"` as one family, so regular/bold fallback is wrong.

File-patching these three things works only until the next official update replaces the files, and a launcher wrapper interferes with how the app is started. This mod instead hooks the process at load time through Windhawk. Windhawk lives outside MailMaster, injects into every new `mailmaster.exe`, and the changes exist only in that process's memory.

## What it changes (memory only)

| Target | In-memory change | Fresh-start timing observed |
|---|---|---:|
| `mastercore.dll` | `windows:fontengine=freetype` → equal-length `windows:fontengine=native\0\0` | ~78 ms |
| `qwindows.dll` | Two DirectWrite mode branches: opcode `11 → 0A`, immediate `02 → 05`, selecting `NATURAL_SYMMETRIC` (mode 5) | ~611 ms |
| Loaded RCC buffer for `res/themes/default.rcc` | `font-family: "Microsoft YaHei, NSimSun";` → `font-family: "Microsoft YaHei UI";` plus six padding spaces (same length, same CSS weight) | ~109 ms |

How it stays safe and update-friendly:

- `mastercore.dll` is searched across its mapped image for the unique original string; no file offset is hardcoded.
- `qwindows.dll` is matched by a 37-byte instruction signature that excludes relocated IAT addresses. Both branches must have the expected original bytes before anything is written.
- The theme is patched only when exactly one original declaration is found in a writable ~8 MiB RCC allocation; the surrounding binary resource is never rebuilt.
- Wrong counts, changed bytes or missing modules are logged as unsupported and skipped — the mod does not write to unrecognized memory.
- On process exit all changes disappear. There is no on-disk patch state to clean up.

The mod installs a loader DLL-notification callback and one short-lived watcher thread. The watcher exits as soon as it patches the RCC buffer (about 0.1 s in testing). It is not a background service or polling daemon; Windhawk itself is the only resident host.

## Requirements

- Windows 10/11 x64
- [Windhawk](https://windhawk.net/) **1.7.3 or newer**, installed and its service running
- NetEase MailMaster 32-bit (`mailmaster.exe`)
- The system-level **hinted MiSans font replacement already installed**. This repository does **not** include fonts and does not modify fonts. The mod only tells MailMaster to use `Microsoft YaHei UI`; if that family is still stock Microsoft YaHei, you get the improved spacing but not MiSans.

The prebuilt `dist/local@mailmaster-font-hook_1.0.0_240001.dll` targets the 32-bit Windhawk engine (`i686-w64-windows-gnu`). MailMaster's main UI process is 32-bit even on 64-bit Windows.

## Install

Download the latest release ZIP (or use the checked-in `dist/` files), then from an **elevated PowerShell 7** in the package directory:

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File .\Install-WindhawkMod.ps1 -Apply
```

Preview first (read-only) without `-Apply`. The script only:

1. copies the 15,360-byte DLL to `C:\ProgramData\Windhawk\Engine\Mods\32\`;
2. writes the local Windhawk mod key
   `HKLM\SOFTWARE\Windhawk\Engine\Mods\local@mailmaster-font-hook`.

Windhawk picks it up immediately for new processes. Fully exit MailMaster (including tray) and launch it again using whichever normal method you like: desktop shortcut, Start menu, HKCU Run, command line, or updater. The normal launchers and Run entry stay completely untouched.

To verify locally, check `%TEMP%\MailMasterFontHook.log`. A successful fresh start looks like:

```text
... [67528] INIT uid main process
... [67528] DllNotification register status=0x0 ...
... [67528] MASTERCORE PATCHED ... native ... at RVA 0x1308200 ... elapsed=78 ms
... [67528] THEME PATCHED in-memory RCC declaration at ... elapsed=109 ms
... [67528] QWINDOWS PATCHED: directwrite mode 5 ... base=... size=1236992
```

PIDs and addresses vary per process. Only the main UI process is touched; helper processes launched with `--type=...` make `Wh_ModInit` return without installing anything.

## Uninstall

With MailMaster closed, from elevated PowerShell 7:

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File .\Uninstall-WindhawkMod.ps1 -Apply
```

This removes only this local mod's Windhawk registry key and DLL. If you instead disable/remove it in the Windhawk UI, already-running MailMaster processes keep their in-memory state until you restart them.

## Verified behavior

Tested on 2026-12-24 with official, unmodified MailMaster files on disk:

| File | SHA-256 while hooked process was running |
|---|---|
| `mastercore.dll` | `BB024C4219A97E3261DF785964CE81223D2E618B514F8EC67A53873A45C84FE2` |
| `platforms\qwindows.dll` | `4D1EAF41136AC3FAEFB76F5CF2EFE8E7F8A11FD6A943A8B11F2F2A8BE5CFE19B` |
| `res\themes\default.rcc` | `9AC7947331FCB9EA87306BE1582CBF51989E438B219691D149F7B45234736B14` |

At the same time reading process memory confirmed `windows:fontengine=native`, qwindows opcode/immediate `0A`/`05`, and the `Microsoft YaHei UI` CSS padded to the original length. A Frida probe recorded **295 actual glyph draws** in one inbox frame: all DirectWrite engine type 8, all family `Microsoft YaHei UI`, weights 50/75/87 at 11–16 px, fractional positions preserved, no dedicated `DHintN`/`Mail Display` fonts. The regular inbox UI and bold unread titles rendered normally.

More detail: [docs/VALIDATION.md](docs/VALIDATION.md).

## Update behavior and limits

- **Disk files are never modified.** An official update can replace `mastercore.dll`, `qwindows.dll` and `default.rcc`; there is nothing to restore or re-patch.
- **The hook lives outside the app.** Windhawk's local mod configuration/DLL survive normal MailMaster updates.
- **Injection is by process image name**, `mailmaster.exe`, not by installation path, version folder, parent process, or shortcut. An updater relaunching the app also gets the hook.
- Each new process starts with a fresh official copy in memory, and the rules run again.

**Honest compatibility boundary:** this is a version-specific hook, not a promise against every future rewrite. It was tested against 5.7.5.1011. Rules use runtime signatures rather than version directories, so builds sharing the same Qt functions and theme declaration should continue to work. If NetEase upgrades Qt, obfuscates/packs the theme, or changes those branches, the affected rule logs `unsupported` and is skipped safely; a mod update would be needed. This project never downloads or executes code from the network.

## Build from source

The source is the standard Windhawk `.wh.cpp` at the repository root. With Windhawk 1.7.3 installed in its default `C:\Program Files\Windhawk` location:

```powershell
python .\scripts\build_mod.py
```

The script invokes Windhawk's bundled `Compiler\bin\clang++.exe` with the public v1.7.3 flags and links `Engine\1.7.3\32\windhawk.lib`; it writes `build\local@mailmaster-font-hook_1.0.0_240001.dll`. Python 3 is the only build-script dependency. Review `dist\SHA256SUMS.txt` for the published binary hashes. The Windhawk compiler may produce a different binary hash on rebuild due to build metadata; source behavior is the same.

## Privacy and scope

- No network access, downloads, telemetry, analytics, or credential access.
- Reads/writes only the MailMaster UI process's memory and an optional diagnostic file in `%TEMP%`.
- No changes to MailMaster files, registry, shortcuts, Run entries, services, drivers, or scheduled tasks.
- Windhawk remains a system-wide resident hook host, installed and managed separately by the user.
- The bundled installer requires elevation only to write Windhawk's own protected program-data DLL and HKLM mod configuration.

## License

[MIT](LICENSE). This is an independent community project; MailMaster and Windhawk are trademarks of their respective owners. Fonts, including MiSans, are not included and remain under their own licenses.
