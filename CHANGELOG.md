# Changelog

## 1.1.1 — 2026-12-24

- Fixed Windhawk UI details page for the local install: the installer now also copies the canonical `.wh.cpp` source to `C:\ProgramData\Windhawk\ModsSource\local@mailmaster-font-rendering.wh.cpp`, which Windhawk reads for the friendly title, description and embedded readme. Previously the manually registered DLL worked but its details view showed `ENOENT`.
- The release ZIP now includes `mailmaster-font-rendering.wh.cpp` beside the DLL, so details, source and edit actions use the same audited source that built the DLL. Uninstall and legacy migration also manage the old/new ModsSource entries. Hook behavior is unchanged.
- Installer also removes superseded DLLs from the same local mod id, keeping only the newly registered LibraryFileName.

## 1.1.0 — 2026-12-24

- Renamed the product from **MailMaster Hinted Font Hook** to **MailMaster Font Rendering**, with public id `mailmaster-font-rendering`. The old name exposed implementation details (`Hinted`, `Hook`) rather than the user-visible text-rendering improvement.
- Moved canonical source to `mods/mailmaster-font-rendering.wh.cpp`, updated Windhawk metadata, documentation URLs, diagnostic log name and package naming.
- Local installer now removes the earlier `local@mailmaster-font-hook` Windhawk entry and its DLL files before the new id takes over. Close MailMaster first. Hook logic is unchanged from 1.0.0/1.0.1.
- Local installer now also installs the canonical source into Windhawk's `ModsSource\local@mailmaster-font-rendering.wh.cpp`, so the Windhawk UI details/source view shows the friendly name, description and embedded readme instead of an ENOENT error. The release package carries this source beside the DLL.

## 1.0.1 — 2026-12-24

- Verified the unchanged v1.0.0 hook across the official in-app update from MailMaster 5.7.5.1011 to 5.7.6.1003, including actual DirectWrite glyph draws in the new UI.
- Aligned repository layout and metadata with Windhawk submission conventions: canonical source at `mods/mailmaster-font-hook.wh.cpp`, explicit `@license MIT`, explicit `@architecture x86`, removed the repo URL from the `@homepage` author-website field.
- Expanded the embedded `WindhawkModReadme` with requirements, behavior, compatibility, diagnostics and limitations.
- Documented that the GitHub ZIP/installer is a developer-local fallback until the mod is accepted into Windhawk's official catalog. Hook logic is unchanged from 1.0.0.

## 1.0.0 — 2026-12-24

- Initial public release.
- In-memory Qt native font engine selection for MailMaster `mastercore.dll`.
- In-memory DirectWrite `NATURAL_SYMMETRIC` (mode 5) qwindows patch using a relocation-safe signature.
- In-memory repair of the malformed `Microsoft YaHei UI` theme declaration inside Qt's loaded RCC buffer.
- Local Windhawk mod installer/uninstaller and x86 prebuilt DLL.
- Verified on Windows with official MailMaster 5.7.5.1011 files untouched on disk.
