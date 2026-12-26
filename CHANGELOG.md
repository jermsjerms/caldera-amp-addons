# Changelog

All notable changes to this project are documented here. Versions will match the GitHub releases.

## [1.0.0] - 2026-12-26
- Initial addon: move and resize the now-playing art and text in Caldera Amp.
- Hotkeys: Ctrl+Alt+M cycles art/text position (original + 9 positions), Ctrl+Alt+S cycles size (100/80/60/40%).
- Proxy-DLL architecture (`version.dll` + MinHook + Direct3D 11 draw-call hooks); `caldera-amp.exe` itself is never modified.
- `install.ps1` / `uninstall.ps1` / `package.ps1` / `build.ps1` scripts.
- Supports Caldera Amp 1.2.0.
