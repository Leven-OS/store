# Store

Finding, installing and removing apps, and opening downloaded installers. Part of [Leven OS](https://github.com/Leven-OS).

![Store](docs/screenshot.png)

## What it does
- App Store over Flatpak with a curated selection
- Downloaded files: `.deb`, AppImage, Flatpak references, Windows programs
- Asks before an update that wants more permissions

## Layout
| Folder | Contents |
|---|---|
| `store/` | Store window, background service, command line, confirmation dialog |
| `downloads/` | window that opens a downloaded installer |
| `bazaar/` | curated selection and pictures |

Translations are in `translations/` folders; texts in code are English.

## Depends on
[design](https://github.com/Leven-OS/design) (elements and colours), [platform](https://github.com/Leven-OS/platform) (`services, programs`).

## Install
Ubuntu 26.04. Download `leven-store` from [Releases](https://github.com/Leven-OS/store/releases) and `leven-design` from [design](https://github.com/Leven-OS/design/releases), then:

```bash
sudo apt install ./leven-design_*.deb ./leven-store_*.deb
```

Flatpak: no: it installs apps on the host system.

## Build and test
Ubuntu 26.04 with Qt 6 and KF6.

```bash
cmake -S . -B build -G Ninja && ninja -C build && ctest --test-dir build
```
The shared parts are downloaded from Leven-OS. To use local copies, add `-DPARTS=<folder with design and platform>`.
Click tests that need the whole system are in [leven](https://github.com/Leven-OS/leven).

## Before you change it
Look and behaviour: [9. Design language of the apps](https://github.com/Leven-OS/docs/blob/main/docs/specification/09-app-language.md). Shared elements belong to `design`, no private copies here.
Specifications: 14, 16, 18, 23.

Licence: GPL-3.0-or-later.
