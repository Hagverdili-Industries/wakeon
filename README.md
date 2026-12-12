# WakeOn — Cross-Platform Qt 6 / QML Wake-on-LAN Manager

[![CI](https://github.com/Hagverdili-Industries/wakeon/actions/workflows/ci.yml/badge.svg)](https://github.com/Hagverdili-Industries/wakeon/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-sky.svg)](LICENSE)

**WakeOn** is a modern, fast, cross-platform desktop Wake-on-LAN (WoL) and remote power manager built with **C++20**, **Qt 6**, and **Qt Quick / QML**. It works natively on **Linux** (Wayland & X11) and **Windows**.

## Key Features

- **Persistent Device Library**: Add, edit, pin, search, and filter devices. Saved atomically in JSON (`QSaveFile`) inside your OS application data directory (`~/.local/share/WakeOn/devices.json` on Linux, `%APPDATA%\WakeOn\devices.json` on Windows), plus portable JSON Import/Export backups.
- **Automatic Online / Offline Detection**:
  - Immediately checks all saved devices when the app opens and monitors them periodically in the background without blocking the UI.
  - Combines **platform-aware ICMP Ping** (handling Linux `iputils-ping` and Windows `ping.exe` `TTL=` verification) with **asynchronous TCP reachability probing** (`QTcpSocket`), accurately detecting hosts even when Windows Firewall blocks ICMP echo requests on local subnets.
- **Multi-Interface Wake-on-LAN Engine**:
  - Supports `AA:BB:CC:DD:EE:FF`, `AA-BB-CC-DD-EE-FF`, `AABB.CCDD.EEFF`, and raw 12-digit hex MAC formats, plus optional 4-byte or 6-byte **SecureOn** passwords.
  - Broadcasts standard 102-byte Magic Packets across all active broadcast-capable IPv4 interfaces (both directed subnet broadcast and interface-bound `255.255.255.255`) so machines with VPNs, WSL2/Hyper-V switches (Windows), or Docker bridges (Linux) still reliably reach the physical LAN.
  - Enters an accelerated **Waking…** polling mode after sending a Magic Packet and notifies you as soon as the machine comes **Online**.
- **Remote Power Off, Sleep & Reboot (SSH)**:
  - When a device is **Online**, its action button switches to a **Power ▾** menu offering **Power Off**, **Sleep / Suspend**, and **Reboot** (with a safety confirmation dialog) over passwordless SSH key authentication.
  - Built-in OS presets for **Linux / macOS** and **Windows 10/11 OpenSSH Server**, optional custom command overrides, an in-dialog **Test SSH** button, and automatic status tracking (`Stopping…` -> `Offline`, or `Rebooting…` -> `Online`).
- **LAN Neighbor Quick-Picker**: Reads the OS ARP cache (`/proc/net/arp` on Linux, `arp -a` on Windows) so you can autofill a device's IP, MAC address, and subnet broadcast in one click.
- **Modern Dark & Light UI**: Clean responsive QML interface with animated status indicators, summary filter cards, copy-to-clipboard chips, and keyboard shortcuts (`Ctrl+N` Add Device, `Ctrl+F` Search, `F5` / `Ctrl+R` Refresh).

---

## Building on Linux

### 1. Install Dependencies

**Debian / Ubuntu:**
```bash
sudo apt-get update
sudo apt-get install -y \
  build-essential cmake ninja-build \
  qt6-base-dev qt6-base-dev-tools \
  qt6-declarative-dev qt6-declarative-dev-tools \
  qt6-svg-dev qt6-svg-plugins qt6-wayland \
  qml6-module-qtqml qml6-module-qtqml-workerscript qml6-module-qtqml-models \
  qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtquick-dialogs \
  qml6-module-qtquick-effects qml6-module-qtquick-shapes qml6-module-qttest \
  iputils-ping iproute2
```

### 2. Configure, Build & Run
```bash
cmake --preset linux-release
cmake --build --preset linux-release
./build-release/wakeon
```

---

## Cross-Compiling for Windows on Linux (One Command)

You can build a **completely self-contained, zero-install Windows 10/11 (x64) portable package** directly from Linux using MinGW-w64:

```bash
# First time on Debian/Ubuntu (if MinGW-w64 isn't installed yet):
./scripts/build-windows.sh --install-deps

# Subsequent builds:
./scripts/build-windows.sh
```

What `scripts/build-windows.sh` does automatically:
1. Detects your MinGW-w64 cross-compiler (`x86_64-w64-mingw32-g++-posix` matching Qt's `win64_mingw` ABI, with UCRT64 fallback).
2. Fetches and caches the official prebuilt Qt 6 `win64_mingw` target SDK into `.qt-mingw/` using `aqtinstall` (and automatically matches your Linux host Qt tools `moc`, `rcc`, `qmlcachegen`, downloading matching Linux host Qt if needed).
3. Cross-compiles `wakeon.exe` in Release mode using `cmake/toolchain-mingw64.cmake`.
4. Runs `scripts/deploy-windows-mingw.py` to bundle `qt.conf`, Qt platform/SVG/TLS plugins, Qt Quick/QML runtime modules, and every transitive Qt & MinGW runtime `.dll` verified via `objdump -p` PE header inspection, and compiles a zero-dependency native Win32 single-file launcher (`scripts/single_exe_stub.cpp`).
5. Outputs:
   - **`dist/WakeOn.exe`** — **Single-file standalone Windows executable** (copy just this one `.exe` to any 64-bit Windows 10/11 PC and double-click it; extracts once to `%LOCALAPPDATA%\WakeOn\runtime-<hash>\` and launches instantaneously on subsequent runs!)
   - **`dist/WakeOn-Windows-x64.zip`** — Traditional unpacked portable `.zip` archive
   - **`dist/WakeOn-Windows-x64/`** — Unpacked portable directory

---

## Building Natively on Windows

### Prerequisites
- **Qt 6.5+** (e.g., Qt 6.8 via the official Qt Online Installer or `aqtinstall`, with **MSVC 2022 64-bit** or **MinGW 64-bit**)
- **CMake 3.21+** and **Ninja**

### Configure, Build & Package Standalone `.exe`
Open an **x64 Native Tools Command Prompt for VS 2022** (with Qt's `bin` directory in `PATH`, or pass `-DCMAKE_PREFIX_PATH="C:/Qt/6.8.2/msvc2022_64"`):

```bat
cmake --preset windows-release -DCMAKE_PREFIX_PATH="C:/Qt/6.8.2/msvc2022_64"
cmake --build --preset windows-release

:: Bundle required Qt DLLs & QML plugins for standalone distribution:
mkdir dist
copy build-win-release\wakeon.exe dist\
windeployqt --qmldir qml --release dist\wakeon.exe
```

`wakeon.exe` is built with `WIN32_EXECUTABLE TRUE` (no background console window) and embeds Windows version metadata (`resources/app.rc`).

---

## Running Automated Tests

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug --output-on-failure
```

---

## Project Layout & Storage Paths

```text
wakeon/
├── CMakeLists.txt              # Root CMake 3.21+ build (wakeon_core, wakeon_ui, wakeon, tests)
├── CMakePresets.json           # Linux, Windows native, and Linux->Windows MinGW presets
├── cmake/
│   └── toolchain-mingw64.cmake # Linux -> Windows x64 MinGW-w64 CMake toolchain
├── src/
│   ├── Device.h/.cpp           # Device data model & JSON serialization
│   ├── DeviceStorage.h/.cpp    # Crash-safe atomic JSON persistence (QSaveFile)
│   ├── WolSender.h/.cpp        # Magic Packet + SecureOn builder & multi-NIC broadcaster
│   ├── HostProber.h/.cpp       # Async cross-platform ICMP ping + TCP status prober
│   ├── RemotePowerManager.h/.cpp # Non-blocking SSH Power Off, Sleep, Reboot & connection tester
│   ├── ArpScanner.h/.cpp       # Linux (/proc/net/arp) & Windows (arp -a) LAN discovery
│   ├── DeviceListModel.h/.cpp  # QAbstractListModel for saved devices & live counts
│   ├── DeviceFilterModel.h/.cpp# Search & status QSortFilterProxyModel
│   ├── WakeController.h/.cpp   # QML controller, polling timers, import/export, settings
│   └── main.cpp                # Application entry point
├── qml/
│   ├── Main.qml                # Main ApplicationWindow, toolbar, stat filters, shortcuts
│   ├── Theme.qml               # Dark & Light color palette singleton
│   └── components/             # DeviceCard, StatusBadge, DeviceDialog, SettingsDialog, etc.
├── scripts/
│   ├── build-windows.sh        # One-command Linux -> Windows cross-compiler & packager
│   ├── deploy-windows-mingw.py # Recursive PE DLL/QML bundler & single-EXE builder
│   └── single_exe_stub.cpp     # Native Win32 streaming zlib self-extracting launcher
├── resources/                  # App SVG icon, Linux .desktop entry, Windows .rc metadata
└── tests/                      # Unit/network tests (tst_wakeon) & headless QML UI tests (tst_qml_ui)
```

### Runtime File Locations

| Purpose | Linux | Windows |
| --- | --- | --- |
| Saved Devices (`devices.json`) | `~/.local/share/WakeOn/devices.json` | `%APPDATA%\WakeOn\devices.json` |
| Single-EXE Unpacked Runtime Cache | *(N/A — native binary)* | `%LOCALAPPDATA%\WakeOn\runtime-<hash>\` |

---

## Target PC Setup Tip (BIOS & OS)

For a remote computer to power on from shutdown/sleep via Wake-on-LAN:
1. Enable **Wake on PCI-E / Wake on LAN** in BIOS/UEFI (and disable **ErP / Deep Sleep** if enabled).
2. **On Windows targets**: In *Device Manager -> Network Adapters -> Properties -> Power Management*, enable *"Allow this device to wake the computer"* and *"Only allow a magic packet to wake the computer"*; under *Advanced*, enable *Wake on Magic Packet*. (Disabling Windows *Fast Startup* is also recommended if WoL from S5 shutdown is ignored by your NIC driver.)
3. **On Linux targets**: Enable Magic Packet wake via `sudo ethtool -s <iface> wol g` or NetworkManager (`nmcli connection modify "<conn>" 802-3-ethernet.wake-on-lan magic`).

---

## Setting Up Remote Power Off / Sleep / Reboot (SSH)

WakeOn uses your OS's OpenSSH client (`ssh`, built into both Linux and Windows 10/11) with **key-based authentication** (`BatchMode=yes`), so no plaintext passwords are ever stored.

1. **Generate an SSH key on the machine running WakeOn** (if you don't already have one):
   ```bash
   ssh-keygen -t ed25519
   ```
2. **For a Linux Target PC**:
   - Copy your public key to the target PC:
     ```bash
     ssh-copy-id user@192.168.1.50
     ```
   - **Grant passwordless `sudo` for power commands** (fixes *"SSH connected, but remote user requires passwordless power permissions"*). Run this one-liner **on the target Linux PC**:
     ```bash
     SCTL="$(command -v systemctl)"
     printf '%s ALL=(ALL) NOPASSWD: %s poweroff, %s suspend, %s reboot\n' "$USER" "$SCTL" "$SCTL" "$SCTL" \
       | sudo tee /etc/sudoers.d/wakeon >/dev/null
     sudo chmod 0440 /etc/sudoers.d/wakeon
     ```
     *(Or edit manually via `sudo visudo -f /etc/sudoers.d/wakeon`.)*
3. **For a Windows 10 / 11 Target PC**:
   - Enable **OpenSSH Server** (*Settings -> System -> Optional Features -> Add an optional feature -> OpenSSH Server*), then start and set `sshd` to *Automatic* in **PowerShell (Admin)**:
     ```powershell
     Start-Service sshd
     Set-Service -Name sshd -StartupType Automatic
     ```
   - Add your public key (`id_ed25519.pub`) to:
     - **Standard user account**: `%USERPROFILE%\.ssh\authorized_keys`
     - **Administrator account**: `C:\ProgramData\ssh\administrators_authorized_keys`, and set the required ACL permissions in **PowerShell (Admin)**:
       ```powershell
       icacls.exe "C:\ProgramData\ssh\administrators_authorized_keys" /inheritance:r /grant "Administrators:F" /grant "SYSTEM:F"
       ```
4. In WakeOn, edit the device, enable **Remote Power Off / Sleep / Reboot (SSH)**, pick the **Target OS** (`Linux / macOS` or `Windows 10 / 11`), enter your SSH username, and click **Test SSH** to verify connectivity.

---

## License

Released under the [MIT License](LICENSE). Built with Qt 6 (dynamically linked under LGPLv3).
