<p align="center">
  <img src="logo.png" alt="JCam logo" width="160">
</p>

<h1 align="center">JCam</h1>

<p align="center">A tiny, cross-platform webcam viewer for Windows, Linux and macOS.</p>

<p align="center">
  <a href="https://github.com/Yzedeka/Jcam/releases/latest/download/JCam-Setup.exe">
    <img src="https://img.shields.io/badge/Download-JCam%20Installer-2ea44f?style=for-the-badge&logo=windows&logoColor=white" alt="Download JCam Installer for Windows">
  </a>
  <a href="https://github.com/Yzedeka/Jcam/releases/latest">
    <img src="https://img.shields.io/badge/Download-Linux%20Packages-4a5568?style=for-the-badge&logo=linux&logoColor=white" alt="Download JCam for Linux">
  </a>
</p>

## Features

- Lists your webcams on launch; click one to see it
- Live, aspect-correct preview centered in the main area
- Switch cameras from the sidebar
- Automatic camera list updates when devices are plugged in or removed
- Clean dark-grey interface with a small icon-only refresh button
- Low-memory preview: native Windows backend and 960×540 / 640×480 camera modes preferred
- Plain error messages with click-to-retry when a camera is busy or unavailable
- Keyboard navigation and `F5` refresh
- Tests and packaging included

## Download

- **Windows installer:** [JCam-Setup.exe](https://github.com/Yzedeka/Jcam/releases/latest/download/JCam-Setup.exe)
- **Windows portable:** [JCam-Portable.exe](https://github.com/Yzedeka/Jcam/releases/latest/download/JCam-Portable.exe) or [JCam-Portable.zip](https://github.com/Yzedeka/Jcam/releases/latest/download/JCam-Portable.zip)
- **Linux (.deb, Debian/Ubuntu):** [JCam-amd64.deb](https://github.com/Yzedeka/Jcam/releases/latest/download/JCam-amd64.deb)
- **Linux (Flatpak):** [JCam-x86_64.flatpak](https://github.com/Yzedeka/Jcam/releases/latest/download/JCam-x86_64.flatpak)

## Shortcuts

| Shortcut | Action |
| --- | --- |
| Click | Open a camera / switch cameras |
| `Tab` | Move focus to the camera list / refresh button |
| `↑` / `↓` | Open previous / next camera |
| `Home` / `End` | Open first / last camera |
| `Enter` / `Space` | Retry the selected camera or open the highlighted camera |
| `F5` | Refresh the camera list |

## Building

Needs CMake 3.22+, a C++17 compiler and Qt 6.8+ with the Widgets and Multimedia modules.

**Windows**

```powershell
.\build.ps1
```

This builds `Release`, runs the tests and creates a self-contained folder in `dist\`. For packaging the installer and portable builds:

```powershell
.\packaging\windows\build-packages.ps1
```

**Linux / macOS**

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x.y/gcc_64
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Run with `./build/jcam` on Linux or `open build/JCam.app` on macOS. Linux packages are built with `packaging/linux/build-deb.sh` and `packaging/flatpak/dev.jcam.JCam.yml`.

Full per-platform instructions, tests and packaging notes are in [docs/BUILDING.md](docs/BUILDING.md).

## License

Licensed under the Zeax Source-Available License v1 (ZSAL v1). See [LICENSE](LICENSE).
