# PC Setup & Optimizer

A lightweight, native GUI utility designed to automate essential software deployment and optimize Windows right after a clean installation. Built purely with C++ and Win32 API without heavy external frameworks.

[![Download](https://img.shields.io/badge/Download-Release_v1.3-blue?style=for-the-badge&logo=windows&logoColor=white)](https://github.com/Lukemcpe/PCOptimizerByLukeMCPE/releases/download/1.3/PCOptimizerByLukeMCPE.exe)

---

## Screenshots

| Main Interface | Winget Search |
| :---: | :---: |
| ![Main Interface](images/image.png) | ![Winget Search](images/image2.png) |

---

## Features

### Automated Software Installation (via Winget)
* **Browsers & Communication:** Google Chrome, Discord
* **Development & AI:** IntelliJ IDEA Community, LM Studio
* **Gaming & Launchers:** Steam, Prism Launcher, Minecraft Launcher, Epic Games Launcher

### System Optimization
* **Safety First:** Creates a native System Restore Point (`Checkpoint-Computer`).
* **Power Plan:** Enables hidden **Ultimate Performance** power scheme (`powercfg`).
* **Deep Cleanup:** Wipes temporary directories (`%temp%`, `C:\Windows\Temp`), clears Prefetch cache, and empties the Recycle Bin via PowerShell.
* **Latency Reduction:** Preloads core system DLLs (`shell32.dll`, `ole32.dll`, `shlwapi.dll`, etc.) directly into RAM to bypass Disk I/O delays and remove micro-stutters.

---

## Prerequisites

* **OS:** Windows 10 / 11 (x64)
* **Package Manager:** Winget (pre-installed on modern Windows builds)
* **Privileges:** Administrator privileges required for registry, power plan, and cache management.

---

## Building from Source

### Requirements
* MinGW-w64 compiler (`g++`)
* Standard Win32 development headers

---

## About

Project maintained by the SingLand community.

* **YouTube:** [youtube.com/@SingLandST](https://www.youtube.com/@SingLandST)
* **Discord:** [discord.gg/uauTcR2Emz](https://discord.gg/uauTcR2Emz)

---

## License

Distributed under the **MIT License**. Free for personal and commercial use.
