# caldera-amp-addons

![License: MIT](https://img.shields.io/badge/License-MIT-yellow?style=flat-square)

Unofficial addons for Caldera Amp. Not affiliated with, or endorsed by, Caldera Music or Plex.

<!-- Screenshot: drop docs/screenshots/overlay-demo.gif then uncomment the next line -->
<!-- ![Screenshot](docs/screenshots/overlay-demo.gif) -->

## Features

- Move the now-playing art and text anywhere on screen.
- The seek bar and timers stay where they are.
- Right-hand positions mirror the art/text layout.

## Hotkeys

- **Ctrl+Alt+M** - cycles the art/text position: original, then 9 positions.
- **Ctrl+Alt+S** - cycles art/text size: 100% / 80% / 60% / 40%.

Settings are saved in `%LOCALAPPDATA%\caldera-addons\overlay.cfg`.

## Install

1. Download the release zip and extract it.
2. Close Caldera Amp.
3. Open an **admin PowerShell** in the extracted folder and run:

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\install.ps1
   ```

## Uninstall

Close Caldera Amp, then run this from an admin PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\uninstall.ps1
```

## Supported build

Works with Caldera Amp 1.2.0 (`caldera-amp.exe` SHA256 343e2277f9612523fbfff9749a282496c06763a0e05db59ae2d6ffc703733724). On any other build the add-on stays inactive.

## Build from source

Requires LLVM and Visual Studio Build Tools. Run:

```powershell
.\build.ps1
```

## Cutting a release

The version lives in the `VERSION` file and drives everything: the zip filename
and the GitHub release tag.

1. Update `VERSION` (and `CHANGELOG.md`) with the new features, commit, and push to `main`.
   CI builds it and a green run means the code compiles and packages cleanly.
2. Tag the commit you want to ship and push the tag:

   ```powershell
   git tag v<version>
   git push origin v<version>
   ```

3. GitHub Actions rebuilds that exact commit and attaches
   `caldera-amp-addons-v<version>.zip` to a new release. The release step fails
   if the tag does not match `VERSION`, so a mistyped tag can never ship.
   Re-pushing an existing tag replaces its zip.

## How it works

`version.dll` is a proxy DLL loaded by Caldera Amp. It hooks Direct3D 11 draw calls to
move and resize the now-playing art/text. The executable itself is not modified on disk.

## Limitations

- The compact view moves as one unit and is not mirrored.
- Brief settle after launch or first size change.
- Tested on one PC.
- Antivirus software may flag proxy DLLs.
- An app update may disable the addon.
- The compact chip view is toggled by Caldera itself; return with the O key or right-click > Display > Now Playing.

## Third party

- MinHook v1.3.3 - BSD license, see `third_party\minhook\LICENSE.txt`.

## License

MIT â€” see [LICENSE](LICENSE).
