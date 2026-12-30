# Study Timer

A project I developed to time my study sessions. Available for Windows and Linux.

## Features

- Stopwatch with markers
- Countdown timer with a duration set by the user
- Pomodoro mode with focus and break cycles
- Study sessions by subject (or Free mode, which counts nothing): the selected session accumulates time from all modes, with totals per day, a last-7-days chart and CSV export
- Alarm sound when the countdown ends, with four built-in melodies or your own audio file (wav, mp3, ogg, m4a or flac) under **Sound**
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

**Linux:** download `StudyTimer-x86_64.AppImage` from the same release and
run it on any distro, no installation needed:

```bash
chmod +x StudyTimer-x86_64.AppImage
./StudyTimer-x86_64.AppImage
```

On Ubuntu 24.04 and newer, if it fails with a FUSE error, install
`libfuse2t64` (`sudo apt install libfuse2t64`) and run it again, or use
`./StudyTimer-x86_64.AppImage --appimage-extract-and-run`.

On Arch Linux and CachyOS, the native package in `packaging/arch` builds
with `makepkg -si`.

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

The interface font is [Poppins](https://github.com/itfoundry/Poppins),
with [Chakra Petch](https://github.com/m4rc1e/Chakra-Petch) for titles.
Both are embedded in the app and licensed under the SIL Open Font
License 1.1. See [licenses/Poppins-OFL.txt](licenses/Poppins-OFL.txt)
and [licenses/ChakraPetch-OFL.txt](licenses/ChakraPetch-OFL.txt).
