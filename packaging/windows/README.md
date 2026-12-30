# Windows

The Windows version is the native Win32 app in `apps/windows/`, shipped as `StudyTimer-Setup.exe` and `StudyTimer-portable.exe`
in the GitHub releases. It stays as it is.

The Qt app in `apps/linux/` also builds on Windows (CMake sets the GUI
subsystem and icon automatically) if a single codebase is ever wanted:

```powershell
cmake -S apps/linux -B build -DCMAKE_PREFIX_PATH=C:\Qt\6.x\msvc2022_64
cmake --build build --config Release
```
