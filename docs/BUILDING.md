# Building JCam

JCam is a C++17 / Qt 6 application. It needs CMake 3.22 or newer, a C++17 compiler and Qt **6.8 or newer** with the **Widgets**, **Multimedia** and (for tests) **Test** modules. The application code is pure Qt; no platform-specific APIs are called from `src/`.

## Windows

Requirements:

- Visual Studio 2022 with the **Desktop development with C++** workload (Build Tools are enough)
- Qt 6 MSVC 2022 64-bit kit with Qt Multimedia

If Qt Multimedia is missing from an existing Qt installation, add it with [`aqtinstall`](https://github.com/miurahr/aqtinstall):

```powershell
python -m pip install aqtinstall
python -m aqt install-qt windows desktop 6.11.2 win64_msvc2022_64 -m qtmultimedia -O C:\Qt
```

### Quick build

```powershell
.\build.ps1
```

`build.ps1` finds Qt in `C:\Qt\<version>\msvc2022_64` (or uses `-QtDir` / `$env:QT_ROOT`), configures with the Visual Studio 17 2022 generator (x64), builds `Release`, runs the tests, and creates a self-contained folder in `dist\` using `windeployqt` plus the MSVC runtime.

```powershell
.\build.ps1 -QtDir C:\Qt\6.11.2\msvc2022_64
.\dist\JCam.exe
```

Useful switches: `-Config Debug`, `-SkipTests`, `-NoDeploy`.

### Manual build

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:/Qt/6.11.2/msvc2022_64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

To run `build\Release\JCam.exe` directly, make sure Qt's `bin` directory is on `PATH`, or use the deployed `dist\JCam.exe`.

### Windows packages

```powershell
.\packaging\windows\build-packages.ps1
```

This produces versioned files in `packages\`:

- `JCam-<version>-win64-setup.exe` — Inno Setup installer (per-user install, Start Menu shortcut, uninstaller)
- `JCam-<version>-win64-portable.exe` — single-file portable launcher (self-extracting 7-Zip SFX)
- `JCam-<version>-win64-portable.zip` — portable folder archive

The script needs 7-Zip and Inno Setup 7 (`ISCC.exe`). It looks for them on `PATH` or in the default install locations; `-SevenZip` and `-InnoSetupDir` select specific copies, and `-DownloadTools` downloads/installs Inno Setup into `packaging\.tools` when it is missing.

The single-file portable exe is a small `asInvoker` launcher (`packaging\windows\portable\portable_launcher.cpp`) that embeds the application as a zip payload. On first run it unpacks to `%LOCALAPPDATA%\JCam\portable\<version>\` using Windows' built-in `tar.exe`, then starts `JCam.exe`; later runs start the cached copy directly. It does not require admin rights or Qt on the machine.

## macOS

```sh
brew install qt cmake
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/JCam.app
```

`JCam` is built as a `JCam.app` bundle. `resources/macos/Info.plist.in` includes `NSCameraUsageDescription`, so macOS shows the camera permission prompt correctly. Build with Xcode Command Line Tools installed.

## Linux

Install Qt 6.8+ with Widgets, Multimedia and Test, plus CMake and a C++ compiler. For example:

```sh
# Debian / Ubuntu (Qt 6.8+; use the Qt Online Installer or aqtinstall on releases with older Qt)
sudo apt install build-essential cmake qt6-base-dev qt6-multimedia-dev

# Fedora
sudo dnf install cmake gcc-c++ qt6-qtbase-devel qt6-qtmultimedia-devel

# Arch Linux
sudo pacman -S cmake base-devel qt6-multimedia
```

Camera access usually requires your user to be in the `video` group (`sudo usermod -aG video "$USER"`, then sign out and back in). Qt Multimedia's FFmpeg or GStreamer backend must be available. Wayland/X11 portal permissions may also apply.

### Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/jcam
```

Optional install (installs `jcam`, the `.desktop` entry, icon and AppStream metadata):

```sh
cmake --install build --prefix ~/.local
```

### Debian / Ubuntu package

`packaging/linux/build-deb.sh` bundles the Qt libraries and plugins used by the build and generates a `.deb` targeting `/opt/jcam` with a `/usr/bin/jcam` symlink, desktop entry and icon.

```sh
bash packaging/linux/build-deb.sh 1.0.1 build /path/to/Qt/6.x.y/gcc_64 packages
sudo apt install ./packages/JCam-1.0.1-amd64.deb
```

Requirements on the build machine: `dpkg-deb`, `patchelf`, `binutils` (`ldd`), `dpkg` (for dependency detection) and a working Qt build directory. Dependencies are detected from `ldd` and mapped back to Debian packages installed on the build host; build the package on the oldest Ubuntu/Debian release you want to support (the bundled workflow uses Ubuntu 24.04).

### Flatpak

The Flatpak manifest lives in `packaging/flatpak/dev.jcam.JCam.yml` and uses `org.kde.Platform` / `org.kde.Sdk` 6.11 (Qt 6.11). Build a single-file bundle with:

```sh
flatpak remote-add --if-not-exists --user flathub https://flathub.org/repo/flathub.flatpakrepo
flatpak install --user -y flathub org.kde.Sdk//6.11 org.kde.Platform//6.11

flatpak-builder --user --repo="$PWD/.flatpak-repo" --force-clean "$PWD/.flatpak-build" packaging/flatpak/dev.jcam.JCam.yml
mkdir -p packages
flatpak build-bundle --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo \
  "$PWD/.flatpak-repo" packages/JCam-1.0.1-x86_64.flatpak dev.jcam.JCam
```

Install the resulting bundle with `flatpak install --user packages/JCam-1.0.1-x86_64.flatpak`.

The Flatpak requests `--device=all` (camera access), X11/Wayland sockets, shared IPC and access to the PipeWire runtime directory for camera sharing on Wayland.

## Tests

```sh
ctest --test-dir build -C Release --output-on-failure   # Visual Studio / multi-config generators
ctest --test-dir build --output-on-failure              # Makefiles / Ninja (single-config)
```

The suite runs on Qt's `offscreen` platform plugin and uses `FakeCameraBackend`, so it needs no webcam. It covers startup idle behavior, mouse activation, live frames, switching cameras, error + retry, blank errors, refresh with reorder/rename, active-camera removal, empty state, keyboard navigation, and ignored/stale frames.

## How it works

- `QtCameraBackend` enumerates devices with `QMediaDevices::videoInputs()`. Clicking a camera creates a `QCamera` + `QMediaCaptureSession` + `QVideoSink`. Frames from `QVideoSink::videoFrameChanged` are converted with `QVideoFrame::toImage()` and emitted to the UI. On error, the camera is torn down and a readable message is emitted. Common busy/permission/disconnected errors are normalized to friendlier text.
- For lower memory use, JCam prefers 960×540 and 640×480 camera modes before 720p/1080p. On Windows, `main.cpp` selects Qt's native Media Foundation backend (`QT_MEDIA_BACKEND=windows`) unless the variable is already set; this avoids loading the FFmpeg libraries and cuts the live-preview footprint. On the test machine (Logi C270 at 640×480), the process uses about 79 MB working set / 130 MB private bytes while previewing, versus about 89 MB working set / 147 MB private bytes with the FFmpeg backend at 720p.
- `MainWindow` owns all state (`Idle`, `Connecting`, `Live`, `Error`). It never keeps a failed session alive; clicking the selected camera again simply calls the backend again. A five-second first-frame timeout turns a silent "starting" hang (for example a busy camera on the Windows backend) into the normal error-and-retry state. Status is shown only in the plain sidebar subtitle and the centered connecting/error messages; nothing is overlaid on the preview.
- `PreviewWidget` does all drawing with `QPainter` and `QImage`. The live image is centered at the largest aspect-correct size that fits, with softly rounded corners and no visible frame.
- `CameraItemDelegate` paints plain, softly rounded sidebar rows with no outlines or selection bars.
- The camera backend is behind the pure-virtual `CameraBackend` interface. Tests substitute `FakeCameraBackend`.

## Project layout

```text
CMakeLists.txt
build.ps1                      Windows build + test + deploy helper
packaging/
  windows/                     Inno Setup script + portable/installer packager
  linux/                       Debian package builder + .desktop entry
  flatpak/                     Flatpak manifest, .desktop and AppStream metadata
src/
  main.cpp                     QApplication setup, palette, icon, main window
  camera/
    CameraBackend.h            UI-facing camera interface
    QtCameraBackend.h/.cpp     Qt Multimedia implementation
  ui/
    MainWindow.h/.cpp          Sidebar, camera list, icon-only refresh, state handling
    PreviewWidget.h/.cpp       QPainter preview area (idle, spinner, live frames, error)
    CameraItemDelegate.h/.cpp  Flat camera rows and status subtitles
    Theme.h/.cpp               Dark-grey palette, camera glyph, refresh icon
tests/
  tst_jcam.cpp                 Qt Test suite
  FakeCameraBackend.h          Deterministic in-memory backend
resources/                     Icons, .qrc, Windows .rc, macOS Info.plist
.github/workflows/             Linux package workflow (.deb + Flatpak)
tools/generate_icons.py        Regenerates the icon assets (needs Pillow)
docs/BUILDING.md               This file
```

Platform-specific files are packaging metadata only: `resources/win/jcam.rc` embeds the Windows executable icon, `resources/macos/Info.plist.in` declares the camera usage description, and the Linux/Flatpak files provide launcher entries and AppStream metadata. No Windows/macOS/Linux APIs are called from application code.

## License

JCam is licensed under the Zeax Source-Available License v1 (ZSAL v1). See [../LICENSE](../LICENSE).
