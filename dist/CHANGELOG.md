# Changelog

## 1.1.0 — 2026-12-24

- Renamed the product from **MailMaster Hinted Font Hook** to **MailMaster Font Rendering**, with public id `mailmaster-font-rendering`. The old name exposed implementation details (`Hinted`, `Hook`) rather than the user-visible text-rendering improvement.
- Moved canonical source to `mods/mailmaster-font-rendering.wh.cpp`, updated Windhawk metadata, documentation URLs, diagnostic log name and package naming.
- Local installer now removes the earlier `local@mailmaster-font-hook` Windhawk entry and its DLL files before the new id takes over. Close MailMaster first. Hook logic is unchanged from 1.0.0/1.0.1.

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
