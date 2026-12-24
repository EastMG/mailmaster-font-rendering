# Validation record — v1.0.0 through v1.1.1

Date: 2026-12-24 (Asia/Shanghai) · Windows 10.0.26340 · Windhawk 1.7.3.

Runtime tests in sections 1–6 were performed on pristine MailMaster 5.7.5.1011 with the v1.0.0 source code. Section 7 records the real in-app official update to MailMaster 5.7.6.1003 and its successful runtime validation with the unchanged v1.0.0 binary. v1.0.1 changes submission metadata and documentation only; hook logic is unchanged. Section 8 records the v1.1.0 naming migration and the separate runtime check of the rebuilt mod under its new Windhawk id. Section 9 records the v1.1.1 fix for Windhawk UI source metadata/readme and final re-validation.

This is a technical record from the machine where the mod was developed. Paths with usernames and personal data are omitted. No screenshot, mailbox content, account data, or font binaries are part of this repository.

## 1. Baseline restored to official files

Before installing the hook, the three files in MailMaster's active `5.7.5.1011` directory were restored to pristine originals. SHA-256:

| Relative path | Official original SHA-256 |
|---|---|
| `mastercore.dll` | `BB024C4219A97E3261DF785964CE81223D2E618B514F8EC67A53873A45C84FE2` |
| `platforms\qwindows.dll` | `4D1EAF41136AC3FAEFB76F5CF2EFE8E7F8A11FD6A943A8B11F2F2A8BE5CFE19B` |
| `res\themes\default.rcc` | `9AC7947331FCB9EA87306BE1582CBF51989E438B219691D149F7B45234736B14` |

The original UI rendered through FreeType type 4. Memory probing showed `mastercore.dll` contained `windows:fontengine=freetype` at module RVA `0x1308200`, and qwindows' two mode-selection signatures were unmodified.

## 2. Installed local Windhawk mod

- Mod ID: `local@mailmaster-font-hook`
- Version: `1.0.0`
- Config key: `HKLM\SOFTWARE\Windhawk\Engine\Mods\local@mailmaster-font-hook`
- `Include=mailmaster.exe`, `Architecture=x86`, `Disabled=0`
- DLL in `C:\ProgramData\Windhawk\Engine\Mods\32\`.

The DLL was built with the installed Windhawk toolchain. Because Windhawk embeds build metadata, rebuilding can produce a different file hash; the source and behavior remain the same. See `dist\SHA256SUMS.txt` for the release artifact built for the repository.

## 3. Fresh official-process startup

After killing all MailMaster processes, the app was started directly as the official root executable with `--auto-run` from a shell. No launcher, file patch, shortcut redirect or custom environment was involved. The hook log for the fresh PID:

```text
2026-12-24 07:37:33.396 [67528] INIT uid main process
2026-12-24 07:37:33.396 [67528] DllNotification register status=0x0 cookie=009CF568
2026-12-24 07:37:33.396 [67528] ThemeWatcher thread=00000210
2026-12-24 07:37:33.474 [67528] MASTERCORE PATCHED: windows:fontengine=freetype -> native at RVA 0x1308200 (base=634A0000, elapsed=78 ms)
2026-12-24 07:37:33.501 [67528] THEME PATCHED in-memory RCC declaration at 035CAFB5; candidates=1 elapsed=109 ms
2026-12-24 07:37:34.007 [67528] QWINDOWS PATCHED: directwrite mode 5 at 60BB0B00 (opcode) / 60BB0B0C (immediate); base=60B50000 size=1236992
```

Addresses are per-process ASLR results. The qwindows DLL is loaded after process start; the loader notification callback patches it immediately before Qt creates its font engines.

An earlier install while a pre-existing MailMaster process was already running also patched that process's memory, which confirms Windhawk was watching mod config. That old process had already chosen FreeType at startup, so it was restarted for all visual and font-draw validation below.

## 4. Memory readback from the hooked process

Read through `ReadProcessMemory` while PID 67528 was running:

- `mastercore.dll + 0x1308200`: `windows:fontengine=native\0\0\0QT_QPA_PLATF...`
- `qwindows.dll + 0x60af9`, 37-byte signature:

  ```text
  84 c0 74 04 85 f6 74 0a 83 ee 01 74 13 83 ee 01 74 07 ba 05 00 00 00 eb 0c ba 04 00 00 00 eb 05 ba 05 00 00 00
  ```

  The original bytes at signature+7 / +19 were `11` / `02`; live bytes became `0a` / `05`.
- RCC heap address `0x035CAFB5`: `font-family: "Microsoft YaHei UI";      \r\n    outl...` (six trailing spaces keep the original 40-byte declaration length).

Immediately afterward the files on disk still matched the three original SHA-256 values in section 1. The hook does not open those files for writing.

## 5. Actual font-engine / glyph rendering

A Frida probe attached read-only to the main UI process and hooked Qt's `QFontEngine::drawCachedGlyphs` arguments. One inbox render produced **295 records, 0 errors**, all with DirectWrite engine type `8`:

| Requested family | Qt weight | Pixel size | Draw records |
|---|---:|---:|---:|
| `Microsoft YaHei UI` | 50 | 11 | 13 |
| `Microsoft YaHei UI` | 50 | 12 | 15 |
| `Microsoft YaHei UI` | 50 | 13 | 144 |
| `Microsoft YaHei UI` | 50 | 14 | 104 |
| `Microsoft YaHei UI` | 75 | 13 | 15 |
| `Microsoft YaHei UI` | 75 | 14 | 3 |
| `Microsoft YaHei UI` | 87 | 16 | 1 |

There were no `DHintN` or `Mail Display` family requests. Example fractional glyph positions from an unread title:

```text
Steam, weight 75, 14 px:
x = 609, 1281.484375, 622.78125, 1281.484375, 631.921875, 1281.484375,
    644.828125, 1281.484375, 657.328125, 1281.484375
```

These match the separately verified mode-5 rendering setup from the earlier file-based prototype. A UI Automation screenshot also showed the normal inbox, readable Chinese labels and bold unread subjects; that personal screenshot is not published here.

## 6. Safety / rollback properties observed

- Only the main process logged `INIT uid main process`; GPU/network/renderer helpers are skipped by command-line `--type=` detection. The shared image name `mailmaster.exe` causes Windhawk to load the DLL into those helpers, but it returns before allocating a thread or patching anything.
- `Wh_ModUninit` unregisters the loader callback, signals the watcher and waits for it to exit. In-memory module changes are deliberately left until process exit; restart MailMaster after disabling the mod.
- Removing the mod's Windhawk key and DLL requires elevation only because Windhawk's own storage is under HKLM/ProgramData. It does not revert any MailMaster files because none were changed.
- Existing MailMaster shortcuts and the HKCU Run value remained byte-for-byte/string original throughout the Windhawk validation.
- The abandoned FontKit launcher was never applied to real shortcuts or HKCU Run and is not required by this repository.

## Reproduce the inspection

1. Install Windhawk 1.7.3+ and the hinted system font, then install this mod with `dist\Install-WindhawkMod.ps1 -Apply` from elevated PowerShell.
2. Restart MailMaster normally and check `%TEMP%\MailMasterFontHook.log`.
3. Verify the three files against the official original hashes in section 1.
4. For deeper verification, attach Frida to the main process and inspect `QFontEngine::drawCachedGlyphs`; or use any process-memory viewer on the RVAs logged for that run.

## 7. Real official-update survival test — MailMaster 5.7.6.1003

The next check happened after the repo/public v1.0.0 release, with the original local Windhawk mod left installed and untouched.

### Update applied through MailMaster itself

1. Opened the app's **设置 → 关于** page. It showed `当前版本号：网易邮箱大师 V5.7.5.1011 (261125.135230)`.
2. Clicked **检查新版本**. The app's own Qt update dialog (`class=ui::UpdateWindow`, separate top-level window) appeared with **发现新版本 5.7.6.1003**, release notes, and buttons **立即更新** / **暂不更新**. Its native UI Automation tree exposed both buttons as `ControlType.Button` with `InvokePattern`.
3. Invoked **立即更新**. The app downloaded its official installer and launched:

   ```text
   mailmaster_installer.exe --silent-install --verbose-logging
   setup.exe --install-archive=...\MAILMASTER.PACKED.7Z ... --mini_installer=...\mailmaster_installer.exe --silent-install --verbose-logging
   ```

   Downloaded installer version was `5.7.6.1003`. The app log recorded `DidInstall: Install success.` at `08:00:26`. No third-party installer or manual replacement was used.
4. The dialog changed to **更新完成，请重新启动网易邮箱大师** with **立即重启**. Invoked that official button. The updater relaunched the app; process command lines included `--wait-for-relaunch=67528` for the transient launcher and the final UI main PID was `15680`.

After update the installed files were under the new version directory `5.7.6.1003`; the root launcher was version 5.7.6.1003 with SHA-256 `A2BFD5EBDEA9945B1AFDE974A20C6A934BF4FE1A86D6F5749A5273FD754C6354`. The prior `5.7.5.1011` directory remained on disk alongside it as left by the official updater.

### Existing v1.0.0 mod loaded into the new version automatically

No changes were made to Windhawk configuration, source, or installed DLL. Hook log for new main PID `15680`:

```text
2026-12-24 08:00:46.789 [15680] INIT uid main process
2026-12-24 08:00:46.789 [15680] DllNotification register status=0x0 cookie=006C2988
2026-12-24 08:00:46.790 [15680] ThemeWatcher thread=00000204
2026-12-24 08:00:48.624 [15680] MASTERCORE PATCHED: windows:fontengine=freetype -> native at RVA 0x130f220 (base=63490000, elapsed=1843 ms)
2026-12-24 08:00:48.650 [15680] THEME PATCHED in-memory RCC declaration at 0359BFB5; candidates=1 elapsed=1875 ms
2026-12-24 08:00:49.309 [15680] QWINDOWS PATCHED: directwrite mode 5 at 60490B00 (opcode) / 60490B0C (immediate); base=60430000 size=1236992
```

The `mastercore.dll` pattern moved to a different RVA and load base; scanning found exactly one original string without changes. The helper Chromium processes (`--type=...`) did not log PATCHED. A short-lived launcher process PID `70992` logged INIT but never patched; the actual UI main PID `15680` applied all three.

Direct `ReadProcessMemory` from PID `15680`:

```text
mastercore base+0x130f220: windows:fontengine=native\0\0\0QT_QPA_PLATF...
qwindows base+0x60af9: ... 74 0a ... ba 05 00 00 00 ...
opcode=0x0a immediate=0x05
RCC heap 0x0359BFB5: font-family: "Microsoft YaHei UI";      \r\n    outl...
```

Official new-version disk hashes while that hooked process rendered:

| File in `5.7.6.1003` | Size | SHA-256 |
|---|---:|---|
| `mastercore.dll` | 24,280,056 | `4778233335870BC609D1ED84EE3CC8CB9E104168D13232F76895E8FBB19CCBF6` |
| `platforms\qwindows.dll` | 1,219,568 | `4D1EAF41136AC3FAEFB76F5CF2EFE8E7F8A11FD6A943A8B11F2F2A8BE5CFE19B` |
| `res\themes\default.rcc` | 8,431,792 | `EA60E034546F80224CA52A50C70C27FF0D6497FB583500E6BB4D18B51B8808B0` |

The qwindows binary is unchanged between the two MailMaster versions. mastercore and RCC grew in the update but retained the patchable runtime structures.

### Actual rendering in 5.7.6.1003

A read-only Frida probe of the new UI main process recorded **184 draws, 0 errors**. All were DirectWrite engine type `8`:

| Requested family | Qt weight | Pixel size | Draw records |
|---|---:|---:|---:|
| `Microsoft YaHei UI` | 50 | 11 | 9 |
| `Microsoft YaHei UI` | 50 | 12 | 11 |
| `Microsoft YaHei UI` | 50 | 13 | 96 |
| `Microsoft YaHei UI` | 50 | 14 | 63 |
| `Microsoft YaHei UI` | 75 | 13 | 2 |
| `Microsoft YaHei UI` | 75 | 14 | 2 |
| `Microsoft YaHei UI` | 87 | 16 | 1 |

No `DHintN` or `Mail Display` requests. Unread `Steam` 14 px weight 75 again used fractional positions `[609, 156.484375, 622.78125, 631.921875, 644.828125, 657.328125]`; y differs from the earlier screenshot because the new UI moved the inbox list. The new sidebar/quick views UI screenshot showed normal Chinese text, bold unread rows and no crash or missing glyphs.

### Conclusion

The exact installed local v1.0.0 hook survived a real official in-app update from 5.7.5.1011 to 5.7.6.1003 with no configuration or binary change.

### v1.0.1 rebuilt artifact audit

The refactored v1.0.1 source was rebuilt with the same Windhawk 1.7.3 toolchain. Result: x86 DLL, 15,360 bytes, SHA-256 `DF760DEBF59898A5E549406158B1D53D35804CE34BA319BBFCDF7129AF77FCF9`, exports `Wh_ModInit` / `Wh_ModUninit`, imports `KERNEL32.dll` + `msvcrt.dll`.

The PE `.text` section of the rebuilt v1.0.1 artifact is **byte-for-byte identical** to the actually installed/runtime-tested v1.0.0 binary:

```text
.text SHA-256 = 0ae9f6f242118368f7264413c8562cb99fa112daa998093b1eab54f4022d1675
same .data / .eh_fram / .tls / .reloc sections as well
```

Only `.rdata` (embedded Windhawk metadata/readme/version), the PE timestamp and file hashes differ. Therefore the runtime evidence above applies to the same machine code shipped in v1.0.1; the rebuilt artifact was compile/PE-audited and not separately hot-swapped into the local Windhawk installation.

The official upstream `windhawk-mods` PR validator was run on `mods/mailmaster-font-hook.wh.cpp` with author EastMG (GitHub id 49364679): **error_count=0, review_items=0**. This is the automated static validation only, not an upstream acceptance or human review.

## 8. Rename migration and runtime test of v1.1.0

The project was renamed from **MailMaster Hinted Font Hook** (`mailmaster-font-hook`, versions 1.0.x) to **MailMaster Font Rendering** (`mailmaster-font-rendering`) so its public title describes the visible feature rather than font-production or hooking implementation details. Version `1.1.0` contains the new id, embedded readme, user-facing name and diagnostic filename.

### Build and local Windhawk migration

Canonical source: `mods/mailmaster-font-rendering.wh.cpp`.

Built x86 DLL: `local@mailmaster-font-rendering_1.1.0_240003.dll`, 15,360 bytes, SHA-256 `11CFDD082D8C3CB60EB7A6464E37CCCA5A22019EFAA72C8306D16BB929EAC7A6`. PE exports `Wh_ModInit` / `Wh_ModUninit`; imports `KERNEL32.dll` and `msvcrt.dll`.

MailMaster was fully exited and the v1.1.0 `Install-WindhawkMod.ps1 -Apply` migration helper ran elevated. Post-migration readback:

```text
HKLM\SOFTWARE\Windhawk\Engine\Mods\local@mailmaster-font-rendering
  LibraryFileName = local@mailmaster-font-rendering_1.1.0_240003.dll
  Include = mailmaster.exe
  Architecture = x86
  Disabled = 0
  Version = 1.1.0

HKLM\SOFTWARE\Windhawk\Engine\Mods\local@mailmaster-font-hook -> absent
C:\ProgramData\Windhawk\Engine\Mods\32\local@mailmaster-font-hook_*.dll -> none
C:\ProgramData\Windhawk\Engine\Mods\32\local@mailmaster-font-rendering_1.1.0_240003.dll -> SHA-256 11CFDD08...EAC7A6
```

Only the new id's DLL existed in Windhawk's Mods\32 directory. The old diagnostic log was removed before restart; no old log was recreated.

### Fresh official launch with new id

MailMaster 5.7.6.1003 was started directly from the official root `Application\mailmaster.exe --auto-run`; no launcher or wrapper was used. The new log `%TEMP%\MailMasterFontRendering.log` contained:

```text
2026-12-24 08:24:58.875 [45424] INIT uid main process
2026-12-24 08:24:58.875 [45424] DllNotification register status=0x0 cookie=00F420F8
2026-12-24 08:24:58.875 [45424] ThemeWatcher thread=0000020C
2026-12-24 08:24:58.969 [45424] MASTERCORE PATCHED: windows:fontengine=freetype -> native at RVA 0x130f220 (base=63490000, elapsed=94 ms)
2026-12-24 08:24:58.999 [45424] THEME PATCHED in-memory RCC declaration at 03B12FB5; candidates=1 elapsed=125 ms
2026-12-24 08:24:59.461 [45424] QWINDOWS PATCHED: directwrite mode 5 at 60BB0B00 (opcode) / 60BB0B0C (immediate); base=60B50000 size=1236992
```

Reading memory from PID `45424` through `ReadProcessMemory` confirmed:

```text
mastercore base+0x130f220: windows:fontengine=native\0\0\0QT_QPA_PLATF...
qwindows base+0x60af9: ... 74 0a ... ba 05 00 00 00 ...
opcode=0x0a immediate=0x05
RCC heap 0x03B12FB5: font-family: "Microsoft YaHei UI";      \r\n    outl...
```

The three files in `5.7.6.1003` on disk still had the official updated hashes recorded in section 7. The app rendered the inbox normally in a 1881×996 restored window.

### Glyph rendering with the renamed artifact

A read-only Frida probe of the new process recorded **219 draws, 0 errors**, all DirectWrite engine type `8` and family `Microsoft YaHei UI`:

| Qt weight | Pixel sizes observed |
|---:|---|
| 50 | 11, 12, 13, 14 |
| 75 | 13, 14 |
| 87 | 16 |

No `DHintN` or `Mail Display` requests. Fractional positions remained intact; for example unread `Steam`, 14 px weight 75, started at `[609, 156.484375, 622.78125, 631.921875, 644.828125, 657.328125]`. The visual UI, weights and layout matched the earlier successful v1.0.0 update test.

The official `windhawk-mods` PR validator was run on the renamed canonical source `mods/mailmaster-font-rendering.wh.cpp` with author EastMG (GitHub id 49364679): **error_count=0, review_items=0**. This remains an automated static check, not upstream approval or listing.

## 9. v1.1.1 — Windhawk local-mod UI metadata fix and final check

### Symptom and root cause

After the v1.1.0 id migration, opening the local mod in Windhawk 1.7.3 showed the raw id `mailmaster-font-rendering` twice and an empty details page with a truncated `ENOENT: no such file or directory, open 'C:\ProgramData\Windhawk...` notification. The mod still loaded and rendered correctly in MailMaster; this was an installation metadata-completeness bug.

Official v1.7.3 sources inspected:

- `ModsBrowserLocal.tsx` falls back to `mod.metadata?.name || modId.replace(/^local@/, '')` when installed metadata is unavailable.
- `extension.ts` `getModSourceData` obtains metadata, readme and settings through `ModSourceUtils.getSource(modId)`.
- `modSourceUtils.ts` stores/reads local sources as `C:\ProgramData\Windhawk\ModsSource\<modId>.wh.cpp`.

The earlier hand-built installer copied only the compiled DLL to `Engine\Mods\32` and wrote registry values. It did not copy `.wh.cpp` to `ModsSource`, so the engine ran the mod but the UI's details/source reader failed. The canonical repo source existed only in the cloned GitHub checkout, not at Windhawk's expected local path.

### Fix in v1.1.1

- The release ZIP now includes `mailmaster-font-rendering.wh.cpp` beside the DLL.
- `Install-WindhawkMod.ps1 -Apply` copies it to `C:\ProgramData\Windhawk\ModsSource\local@mailmaster-font-rendering.wh.cpp` and verifies its SHA-256.
- The uninstaller removes both current and legacy `ModsSource` entries. The legacy migration removes `local@mailmaster-font-hook.wh.cpp` if a prior build created it.
- The installer also removes superseded DLLs for the same local id, leaving only the registered `LibraryFileName`. Earlier v1.0.x ids and DLLs are likewise removed as legacy entries.

The installer now requires the canonical source file beside it in the release ZIP root and fails clearly if it is missing. PowerShell parser checks report 0 syntax errors for both installer and uninstaller.

### Final installed state on the development machine

Elevated installation of v1.1.1 was run with MailMaster fully closed. Readback:

```text
HKLM\SOFTWARE\Windhawk\Engine\Mods\local@mailmaster-font-rendering
  LibraryFileName = local@mailmaster-font-rendering_1.1.1_240004.dll
  Version = 1.1.1, Include = mailmaster.exe, Architecture = x86, Disabled = 0

C:\ProgramData\Windhawk\Engine\Mods\32\local@mailmaster-font-rendering_*.dll
  exactly one: local@mailmaster-font-rendering_1.1.1_240004.dll (15,360 bytes)
  SHA-256 E95A55215E775F9E1F531E1D1116A92D73744FDA06A5E6B409F1BE3894E866D3

C:\ProgramData\Windhawk\ModsSource\local@mailmaster-font-rendering.wh.cpp
  15,699 bytes
  SHA-256 0CC3748FFFF5C5E7E6CFFF6E0DD8AE6A31D734ECDB80752B7F42AA94C626E2C2
  identical to repo/mods/mailmaster-font-rendering.wh.cpp at the installed revision

legacy id / old local@mailmaster-font-hook DLL / old ModsSource -> absent
```

Windhawk's installed-mods page was then inspected. The first card showed the friendly title **MailMaster Font Rendering**, the description beginning “Improves MailMaster text rendering with the installed hinted MiSans fonts and Qt's native DirectWrite path…”, and the enabled switch. It no longer fell back to the raw id or blank presentation. The ModsSource file now exists at the exact path read by `ModDetails`; its metadata block parses under the official validator. (The UI host runs at a different integrity level, so automated interaction was limited to screenshots; the source-read precondition and rendered catalog card were verified.)

### Rebuilt binary and final runtime evidence

v1.1.1 DLL SHA-256: `E95A55215E775F9E1F531E1D1116A92D73744FDA06A5E6B409F1BE3894E866D3`; x86, same exports/imports as v1.1.0. Its `.text` section is byte-identical to runtime-tested v1.1.0 (`6ba3dba7dd48000c2fb641058ec502335e2ea24ae102eb32d107a31d0d75868e`); only version/metadata-bearing `.rdata` and timestamp differ.

MailMaster 5.7.6.1003 was again launched directly from the official root `Application\mailmaster.exe --auto-run` with only v1.1.1 installed. Final log PID `88656`:

```text
2026-12-24 08:50:19.830 [88656] INIT uid main process
2026-12-24 08:50:19.876 [88656] MASTERCORE PATCHED ... RVA 0x130f220 ... elapsed=47 ms
2026-12-24 08:50:19.904 [88656] THEME PATCHED ... candidates=1 elapsed=79 ms
2026-12-24 08:50:20.360 [88656] QWINDOWS PATCHED: directwrite mode 5 ... base=5FEE0000 size=1236992
```

Readback from PID `88656`: `native` engine string, qwindows opcode/immediate `0A`/`05`, and the padded `Microsoft YaHei UI` CSS. Disk hashes for all three files in `5.7.6.1003` still matched the official updated versions in section 7. Official `pr_validation.py` on final v1.1.1 canonical source: **error_count=0, review_items=0**.
