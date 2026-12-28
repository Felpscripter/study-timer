# Study Timer

A project I developed to time my study sessions. Available for Windows and Linux.

## Features

- Stopwatch with laps
- Countdown timer with a duration set by the user
- Alarm sound when the countdown ends
- Light and dark themes
- English and Portuguese interface, following the system language
- Fullscreen mode
- The current time is saved, so closing the app does not lose it

Keyboard shortcuts are listed in the app, under **Help** at the top.
The interface follows the system language (English or Portuguese) and
can be switched with the **EN/PT** button.

## Download

**Windows:** download `StudyTimer-Setup.exe` from the
[latest release](https://github.com/Felpscripter/study-timer/releases/latest)
and run it to install. A portable version, `StudyTimer-portable.exe`, is also
available there and needs no installation.

**Linux:** download `StudyTimer-x86_64.AppImage` from the same release, make
it executable (`chmod +x`) and run it on any distro. On Arch Linux and
CachyOS, the native package in `packaging/arch` builds with `makepkg -si`.

Windows may show a SmartScreen warning because the app is not signed yet.
Click **More info**, then **Run anyway**.

## Build

Windows: native C++ (Win32 + GDI+), no external dependencies. Linux: Qt 6
Widgets app in `app/`, built with CMake (see `app/README.md`). With the mingw-w64
compiler and Python with Pillow installed:

```bash
python3 tools/make_icon.py
mkdir -p dist
x86_64-w64-mingw32-windres src/app.rc -O coff -o src/app.res
x86_64-w64-mingw32-g++ -O2 -std=c++17 -mwindows -static \
  src/main.cpp src/app.res -o dist/StudyTimer.exe \
  -lgdiplus -lcomdlg32 -lshell32 -ldwmapi -lwinmm -luser32 -lgdi32 -ladvapi32
makensis installer.nsi
```

The last step is optional and generates the installer,
`dist/StudyTimer-Setup.exe`. Releases are built automatically by
GitHub Actions from this repository.

## Code signing policy

Free code signing provided by [SignPath.io](https://about.signpath.io),
certificate by [SignPath Foundation](https://signpath.org).

- Author: Luiz Felipe Ribeiro
- Reviewer: Luiz Felipe Ribeiro
- Approver: Luiz Felipe Ribeiro

## License

MIT. See [LICENSE](LICENSE).
