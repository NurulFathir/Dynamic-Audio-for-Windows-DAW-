<div align="center">

<img src="assets/logo.svg" width="88" height="88" alt="Dynamic Audio for Windows logo" />

# Dynamic Audio for Windows (DAW)

### One sound at a time.

**A lightweight, native Windows utility for intelligent application audio prioritization — engineered in C++17 with zero heavyweight dependencies.**

[![Version](https://img.shields.io/badge/Version-0.3.0-16a34a?style=flat-square)](VERSION.md)
[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%7C%2011-0078d4?style=flat-square)](#installation--download)
[![Language](https://img.shields.io/badge/Language-C%2B%2B17-6366f1?style=flat-square)](#technical-specifications)
[![Architecture](https://img.shields.io/badge/API-Win32%20%2B%20Core%20Audio-334155?style=flat-square)](#how-it-works)
[![Dependencies](https://img.shields.io/badge/Dependencies-Zero-10b981?style=flat-square)](#performance--privacy)
[![License: CC0-1.0](https://img.shields.io/badge/License-CC0%201.0-475569?style=flat-square)](LICENSE)

<p>
  <a href="#why-dynamic-audio">Why Dynamic Audio?</a> •
  <a href="#features">Features</a> •
  <a href="#interface-preview">Preview</a> •
  <a href="#how-it-works">Architecture</a> •
  <a href="#installation--download">Download</a> •
  <a href="#building-from-source">Build</a> •
  <a href="VERSION.md">Changelog</a>
</p>

</div>

---

## Why Dynamic Audio?

Editing videos in **CapCut** or **Premiere Pro** while listening to **Spotify**, **YouTube**, or a podcast shouldn't mean constantly fighting with your Windows Volume Mixer or pausing background tracks every time you scrub the timeline.

**Dynamic Audio for Windows (DAW)** automatically monitors your active audio sessions and prioritizes the sound that matters. Whenever a higher-priority application produces sound, DAW instantaneously mutes lower-priority background audio—and smoothly restores it the moment you pause your timeline, keeping your room free from awkward silence and your creative workflow uninterrupted.

<div align="center">
  <img src="assets/dark-theme.png" width="760" alt="Dynamic Audio v0.3 Standard Dark Interface" />
  <p><em>Dynamic Audio v0.3 — Standard Dark Interface with live executable icon extraction & real-time priority queue.</em></p>
</div>

---

## Features

| Capability | What It Does |
| :--- | :--- |
| **🎧 Automatic Audio Prioritization** | Evaluates active audio streams in real time using a deterministic **Fixed-Priority** rank order (`1` = highest priority). |
| **🔇 Smart Auto-Mute & Restoration** | Automatically mutes lower-priority applications the instant a higher-priority application produces sound (`peak >= 0.001`), and restores them once playback stops. |
| **🛡️ 800 ms Silence Hold** | Prevents jarring audio switching or rapid mute/unmute flickering during brief dialogue pauses, timeline cuts, or track transitions. |
| **⚡ Real-Time Configuration** | Add, remove, and reorder target applications (`Move up` / `Move down` / double-click) or toggle the master engine on the fly without restarting. |
| **🔍 Automatic App & Icon Discovery** | Discovers currently open Windows applications and extracts their native executable icons (`ExtractIconExW`) automatically. |
| **🔌 Hot-Swappable Audio Endpoint** | Detects changes to the default Windows multimedia output device (headphones, speakers, DACs) every `500 ms` and seamlessly rebinds sessions. |
| **🖥️ Unobtrusive System Tray Mode** | Closing the window (`X`) hides DAW cleanly to the Windows system tray and suspends GUI window scanning for zero background UI overhead. |
| **🌙 Modern Dark & Liquid Glass UI** | Built with custom owner-drawn Win32/GDI cards and an optional **Liquid Glass** theme powered by Windows 11 DWM Desktop Acrylic backdrop. |
| **💾 Persistent Registry Storage** | Saves your custom priority order and theme preference automatically in `HKCU\Software\DynamicAudio` across reboots. |
| **🔒 100% Local & Privacy-Friendly** | Zero virtual audio drivers, zero audio recording, zero telemetry, and no internet connection required. |

---

## Interface Preview

| **Standard Dark Theme (Default)** | **Liquid Glass Theme (DWM Acrylic)** |
| :---: | :---: |
| <img src="assets/dark-theme.png" width="420" alt="Standard Dark Theme" /> | <img src="assets/liquid-glass-theme.png" width="420" alt="Liquid Glass Theme" /> |
| *Low-overhead solid dark surface (`#111418`) recommended for maximum efficiency.* | *Windows DWM translucent acrylic backdrop (`DWMWA_SYSTEMBACKDROP_TYPE`) with opaque readability cards.* |

<div align="center">
  <img src="assets/system-tray.png" width="260" alt="System Tray Integration" />
  <p><em>Runs silently in the Windows Notification Area — left-click to open settings, right-click to exit and restore all audio sessions.</em></p>
</div>

---

## How It Works

DAW operates on a decoupled **dual-thread architecture** where the Win32 GUI message loop and the Core Audio Multi-Threaded Apartment (`COINIT_MULTITHREADED`) worker run independently:

| Phase | Mechanism | Effect |
| :--- | :--- | :--- |
| **1. Endpoint & Session Discovery (`500 ms`)** | Queries `IMMDeviceEnumerator::GetDefaultAudioEndpoint(eRender, eMultimedia)` and enumerates active sessions via `IAudioSessionManager2`. | Automatically binds newly opened target executables and recovers seamlessly if you switch headphones or audio devices. |
| **2. Peak Meter Sampling (`50 ms`)** | Polls each tracked session's `IAudioMeterInformation::GetPeakValue()` at **20 Hz** (`50 ms` interval). | Detects audio onset with sub-perceptual latency (`>= 0.001f` threshold) while ignoring sessions muted manually by the user. |
| **3. Silence Hold Guard (`800 ms`)** | Maintains an active timestamp (`Clock::steady_clock`) per session after peak activity drops below threshold. | Holds higher-priority ownership for `800 ms` across brief gaps so background music doesn't pop in between words or timeline cuts. |
| **4. Context-Tagged Mute Control** | Applies session-level mute/unmute via `ISimpleAudioVolume::SetMute()` tagged with a private GUID context and `owned` flag. | Ensures DAW only unmutes sessions that it suppressed itself—never overriding applications you muted manually in Windows Volume Mixer. |

---

## Technical Specifications

| Parameter | Specification |
| :--- | :--- |
| **Programming Language** | C++17 (`std::thread`, `std::mutex`, `std::atomic`, `Microsoft::WRL::ComPtr`) |
| **GUI Framework** | Native Win32 API & Windows GDI (Zero third-party GUI frameworks) |
| **Audio Engine** | Windows Core Audio API (`mmdeviceapi`, `audiopolicy`, `endpointvolume`) |
| **Priority Algorithm** | Deterministic Fixed Priority (Rank `1..N`) |
| **Audio Polling Interval** | `50 ms` (20 Hz real-time meter sampling) |
| **Audio Session Discovery** | `500 ms` |
| **Silence Hold Duration** | `800 ms` |
| **Detection Threshold** | `0.001` peak amplitude |
| **Audio Control** | Session-level Mute / Unmute (`ISimpleAudioVolume`) |
| **Visual Effects** | Desktop Window Manager (`dwmapi` Dark Mode & System Backdrop Acrylic) |
| **Configuration Storage** | Windows Registry (`HKCU\Software\DynamicAudio`) |
| **Build System & Toolchain** | CMake `3.20+` • MinGW-w64 / GCC (Static runtime linking) • JetBrains CLion |

---

## Installation & Download

### Option A — Download Prebuilt Executable (Recommended)

1. Download the latest **`DynamicAudio.exe`** from [**Releases**](https://github.com/NurulFathir/Dynamic-Audio-for-Windows-DAW-/releases) (or directly from the repository root).
2. Launch `DynamicAudio.exe` (no installation or virtual driver setup required).
3. Select an open application from the **Open applications** panel and click **`+ Add to priority`** (or double-click it).
4. Add at least **two applications** and arrange them in **Priority order** from highest (`1.`) to lowest (`2.`, `3.`, etc.) using **`Move up`** / **`Move down`**.
5. Close the window (`X`) to let DAW run silently in your system tray!

> [!TIP]
> **Example Video Editing Setup:**
> 1. `capcut.exe` *(or `Adobe Premiere Pro.exe`)* — **Priority #1** (Timeline playback takes immediate precedence)
> 2. `Spotify.exe` *(or `chrome.exe`)* — **Priority #2** (Automatically mutes when editing timeline plays; resumes 800 ms after you pause)

---

## Building from Source

DAW requires **zero external libraries** beyond the standard Windows SDK headers bundled with MinGW-w64 or Visual Studio.

### Prerequisites
- **Windows 10 / 11 (x64)**
- **CMake 3.20+**
- **MinGW-w64 (GCC with C++17 support)** or **MSVC (Visual Studio Build Tools)**

### Build with CMake (CLI or JetBrains CLion)

```powershell
# 1. Clone the repository
git clone https://github.com/NurulFathir/Dynamic-Audio-for-Windows-DAW-.git
cd Dynamic-Audio-for-Windows-DAW-

# 2. Configure and build Release binary
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The standalone executable `DynamicAudio.exe` will be generated inside the `build/` directory (statically linked with `-static-libgcc -static-libstdc++` on MinGW).

<details>
<summary><strong>Project Structure</strong></summary>

```text
.
├── CMakeLists.txt                # CMake 3.20+ build configuration (Win32 + static MinGW flags)
├── DynamicAudio.exe              # Prebuilt standalone Windows x64 executable (v0.3.0)
├── src/
│   ├── main.cpp                  # Core Audio priority engine & owner-drawn Win32/DWM GUI
│   ├── app.rc                    # Win32 resource script for executable icon embedding
│   └── dynamic_audio.ico         # Multi-resolution application & system tray icon
├── assets/
│   ├── logo.svg                  # Vector brand icon
│   ├── dark-theme.png            # Standard Dark UI preview screenshot
│   ├── liquid-glass-theme.png    # Liquid Glass (DWM Acrylic) UI preview screenshot
│   └── system-tray.png           # Windows notification area preview screenshot
├── VERSION.md                    # Monotonic release history & changelog (v0.1.0 – v0.3.0)
└── LICENSE                       # CC0 1.0 Universal Public Domain Dedication
```

</details>

---

## Performance & Privacy

DAW is engineered from the ground up to stay invisible to your CPU, RAM, and battery:
- **Zero Idle GUI Polling**: The audio engine and graphical interface run on separate threads. When you close the window to the system tray, the `1500 ms` GUI window enumeration timer is completely stopped.
- **No Virtual Drivers or Hooks**: Uses official user-mode Windows Core Audio session APIs—no kernel drivers, no DLL injection, and no audio stream interception.
- **Strict Local Execution**: No audio recording, no cloud processing, no telemetry, and zero network sockets.

> [!NOTE]
> The optional **Liquid Glass** theme utilizes the Windows Desktop Window Manager (`dwmapi`) acrylic composition pipeline, which may increase GPU usage and power consumption during window movement. **Standard Dark** (default) is recommended for resource-constrained systems.

## Current Limitations

- Audio control applies only to user-configured applications running on the default Windows multimedia audio output endpoint.
- The audio detection threshold (`0.001`) and silence hold duration (`800 ms`) are currently compiled as fixed constants.
- Suppressed media is **muted** at the session level rather than paused—streams continue playing silently in the background and unmute seamlessly once higher-priority audio stops.
- A brief audio overlap (`~50 ms`) may occur during priority transitions while peak meters re-evaluate.
- Liquid Glass backdrop availability depends on your Windows 11 build and system transparency effects settings (automatically falls back to Standard Dark if unsupported).

---

## Changelog & License

- Full release history: [**VERSION.md**](VERSION.md)
- Dedicated to the public domain under [**CC0 1.0 Universal**](LICENSE)
