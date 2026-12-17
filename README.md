# MeowTV

### A strong IPTV player for cats.

MeowTV is a Windows IPTV player built with C++23. It supports live TV, movies, series, and multiple IPTV providers, with a flexible and dockable interface.

## ✨ Features

- **Live TV** – Browse and watch live television channels.
- **Movies & Series** – Explore video-on-demand and series libraries.
- **Multiple Providers** – Support for M3U, Xtream Codes, and Stalker Portal.
- **Electronic Program Guide (EPG)** – Browse television schedules and program information.
- **Search** – Find content across the library.
- **Dockable GUI** – Arrange and dock panels to customize the interface.

## 🛠️ Built With

MeowTV is written in modern C++ and uses the following technologies and libraries:

| Technology | Purpose |
|---|---|
| **C++23** | Core application development |
| **CMake** | Build system and dependency management |
| [**Dear ImGui**](https://github.com/ocornut/imgui) | User interface |
| **OpenGL** | Graphics rendering |
| **Win32 API** | Windows desktop integration |
| [**libmpv**](https://github.com/shinchiro/mpv-winbuild-cmake) | Media playback engine |
| [**libcurl**](https://github.com/curl/curl) | HTTP requests and network communication |
| [**nlohmann/json**](https://github.com/nlohmann/json) | JSON parsing and serialization |

## 📦 Downloads

Download the latest version of MeowTV from the [**GitHub Releases**](https://github.com/kurumimeow/MeowTV/releases) page.

- **x64** – For 64-bit Windows.
- **x86** – For 32-bit Windows.

Download the ZIP matching your system, extract it, and run `MeowTV.exe`.

## 🔨 Building from Source

### Requirements

- Windows
- Visual Studio 2022 or higher with C++ development tools
- CMake
- Ninja
- Git

### Build

Clone the repository:

```bash
git clone https://github.com/kurumimeow/MeowTV.git
cd MeowTV
```

Configure and build using the included CMake presets:

**x64 Release**

```bash
cmake --preset x64-release
cmake --build --preset x64-release
```

**x86 Release**

```bash
cmake --preset x86-release
cmake --build --preset x86-release
```

CMake automatically downloads and configures the required dependencies.

## 📜 License

MeowTV is licensed under the **GNU General Public License v3.0 or later (GPL-3.0-or-later)**.

You are free to use, study, modify, and redistribute MeowTV under the terms of the license. Distributed modified versions must comply with the GPL's requirements, including providing the corresponding source code.

See [LICENSE](LICENSE) for details.

---

<p align="center">
  Made with ❤️ and a little bit of cat energy. 🐾
</p>