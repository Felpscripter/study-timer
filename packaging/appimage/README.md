# AppImage (any Linux distro)

`StudyTimer-x86_64.AppImage` is a single file that runs on most Linux
distributions, no installation needed:

```bash
chmod +x StudyTimer-x86_64.AppImage
./StudyTimer-x86_64.AppImage
```

To build it yourself (needs CMake, a C++ compiler, Qt 6 development
packages and curl):

```bash
./packaging/appimage/build-appimage.sh
```

The script builds the app, installs it into an AppDir, downloads
linuxdeploy and its Qt plugin, bundles Qt, and writes the AppImage to
`dist/`.
