# Study Timer for Linux

A project I developed to time my study sessions. This is the Linux
version, built with Qt 6. It has the same features as the Windows
version: stopwatch with laps, countdown timer with a duration set by
the user, alarm sound when the countdown ends, light and dark themes,
English and Portuguese interface following the system language
(switchable with the EN/PT button), fullscreen mode, and the current
time is saved, so closing the app does not lose it.

Keyboard shortcuts are listed in the app, under **Help** at the top.

## Install

**Any distro (AppImage):** download `StudyTimer-x86_64.AppImage` from
the [latest release](https://github.com/Felpscripter/study-timer/releases/latest),
then:

```bash
chmod +x StudyTimer-x86_64.AppImage
./StudyTimer-x86_64.AppImage
```

**Arch Linux / CachyOS:** build the package from `packaging/arch`:

```bash
cd packaging/arch
makepkg -si
```

## Build from source

You need CMake, a C++17 compiler and Qt 6 (Widgets and Multimedia).
On Debian/Ubuntu: `sudo apt install cmake g++ qt6-base-dev qt6-multimedia-dev`.
On Arch/CachyOS: `sudo pacman -S cmake gcc qt6-base qt6-multimedia`.

```bash
cmake -S app -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/study-timer
```

State is saved in `~/.config/study-timer/state.txt`.

## License

MIT. See [LICENSE](../LICENSE).
