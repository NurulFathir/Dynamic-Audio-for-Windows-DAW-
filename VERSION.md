# Version History & Changelog

All notable changes to **Dynamic Audio for Windows (DAW)** are documented in this file.

---

## [0.3.0] — 2026-11-29

### Added
- **Modern Native Dark UI**: Redesigned owner-drawn Win32 & GDI interface with custom rounded cards, ClearType `Segoe UI` typography, and high-contrast emerald accents (`#28E18B`).
- **Optional Liquid Glass Theme**: Integrated Windows Desktop Window Manager (DWM) System Backdrop (`DWMWA_SYSTEMBACKDROP_TYPE` Desktop Acrylic on supported Windows 11 builds) with automatic fallback to Standard Dark on unsupported systems.
- **Live Application Icon Extraction**: Automatically extracts and caches 24×24 executable icons (`ExtractIconExW`) via process image paths for both the *Open applications* and *Priority order* lists.
- **Custom Application & System Tray Icon**: Bundled dedicated multi-resolution waveform icon (`dynamic_audio.ico`) via Win32 resource script (`app.rc`).
- **Theme Persistence**: Stores the user's `Glass` backdrop preference (`REG_DWORD`) alongside the application priority list in `HKCU\Software\DynamicAudio`.
- **Double-Click Quick Add**: Double-clicking any application in the *Open applications* list immediately appends it to the active priority order.

### Changed
- **Idle-Zero GUI Polling**: Suspended the `1500 ms` window enumeration timer (`WM_TIMER`) whenever the settings window is minimized or hidden to the system tray, reducing background GUI CPU overhead to zero.
- **Opaque Readability Panels**: Kept card surfaces opaque (`RGB(28, 33, 39)`) when Liquid Glass is active so list items and controls maintain crisp contrast over translucent desktop backdrops.

---

## [0.2.0] — 2026-11-28

### Added
- **Win32 GUI Prototype**: Replaced command-line argument configuration with an interactive dual-list window (*Open applications* vs. *Priority order*).
- **Real-Time Priority Controls**: Added `+ Add to priority`, `Move up`, `Move down`, `Remove`, and an `Enable audio control` master toggle that apply changes instantaneously without restarting the audio engine.
- **System Tray Integration**: Closing the main window (`X`) hides DAW unobtrusively to the Windows notification area (`Shell_NotifyIconW`) with left-click restore, right-click context menu (`Open settings` / `Exit Dynamic Audio`), and `Explorer.exe` restart recovery (`TaskbarCreated`).
- **Windows Registry Persistence**: Automatically saves and loads the ordered priority list under `HKCU\Software\DynamicAudio` (`Priority` `REG_SZ`).
- **Single-Instance Guard**: Added named kernel mutex (`Local\DynamicAudioMVP`) to prevent duplicate background instances from competing over audio sessions.
- **Decoupled Thread Architecture**: Separated the Win32 message loop thread from the Core Audio MTA worker thread (`COINIT_MULTITHREADED`) synchronized via `std::mutex` and `std::atomic<bool>`.

---

## [0.1.0] — 2026-11-27

### Added
- **Core Audio Priority Engine (MVP)**: Initial native C++17 implementation utilizing the Windows Core Audio API (`IMMDeviceEnumerator`, `IAudioSessionManager2`, `IAudioSessionControl2`, `IAudioMeterInformation`, `ISimpleAudioVolume`).
- **50 ms Peak Meter Polling**: Samples active audio session peak meters (`peak >= 0.001f`) every `50 ms` to detect real-time playback onset.
- **800 ms Silence Hold Mechanism**: Holds active priority state for `800 ms` during brief speech or timeline pauses to prevent rapid mute/unmute flickering.
- **500 ms Session & Endpoint Discovery**: Periodically scans for newly launched audio sessions and automatically recovers when the default Windows multimedia output device changes.
- **Safe Session Ownership Tracking**: Tags engine-applied mutes with a dedicated GUID context (`{7c813e21-412a-4a88-9243-711a8b132217}`) and tracks session ownership (`owned`) so user-muted applications are never accidentally unmuted and all suppressed sessions are cleanly restored on exit.
