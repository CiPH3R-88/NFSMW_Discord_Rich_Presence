# NFSMW Discord Rich Presence ![Latest Release Downloads](https://img.shields.io/github/downloads/CiPH3R-88/NFSMW_Discord_Rich_Presence/total)

A lightweight Discord Rich Presence (`.asi`) mod for **Need for Speed: Most Wanted (2005)** (`speed.exe`).

![NFSMW Discord Rich Presence](source/NFSMW_Discord_RPC.png)

---

## Features

- **Current Driven Vehicle:** Automatically displays your active vehicle using the game's `Languages\*.bin` (`CARNAME_*`) and `GLOBAL\*.bin` (`attributes.bin`, `fe_attrib.bin`) databases—supports vanilla cars, bonus/cop cars, and addon car mods (including NFSMW Unlimiter `84+` slots) with no hardcoded car list.
- **Free Roam District Detection:** Shows your current Rockport district/location name (e.g. _Downtown Rockport_, _Central Rosewood_, _North Rosewood_, _Point Camden_).
- **All Race & Event Types:** Supports **Sprint**, **Circuit** (with lap counter), **Drag**, **Lap Knockout** (with lap counter), **Tollbooth**, **Speedtrap**, and **Challenge Series** with dedicated icons.
- **Police Pursuits:** Displays active pursuit status and live **Heat Level** (`heat_1`–`heat_10`).
- **Menus & Pause State:** Accurately detects **Main Menu**, **Career Safehouse**, **My Cars**, **Car Lot / Car Select**, **Customization Shop**, **Backroom**, **Quick Race / Quick Play / Custom Race**, **Challenge Series Menu**, **World Map**, and **Game Paused**.

---

## Requirements

- **Need for Speed: Most Wanted (2005)** PC **v1.3** (`speed.exe`)
- **Ultimate ASI Loader** (`dinput8.dll` placed in your main game folder next to `speed.exe`)
- **Discord Desktop App** running on Windows

---

## Installation (Users)

1. Download the latest release archive.
2. Copy **`NFSMW_Discord_RPC.asi`** and **`discord-rpc.dll`** into your game's **`scripts\`** folder:
   ```text
   <NFS Most Wanted Directory>\
   ├── speed.exe
   ├── dinput8.dll              (Ultimate ASI Loader)
   └── scripts\
       ├── NFSMW_Discord_RPC.asi
       └── discord-rpc.dll
   ```
3. Launch Discord, then launch `speed.exe`.

---

## Building from Source

### Prerequisites

- **Visual Studio 2022** (or newer) with **Desktop development with C++** and **CMake**
- **32-bit (Win32 / x86)** build target
- `third_party/discord-rpc` (`discord-rpc` v3.4.0 `win32-dynamic` is already included in the repository)

### Setup Steps

1. Create an application in the [Discord Developer Portal](https://discord.com/developers/applications) and copy your **Application ID (Client ID)**.
2. Replace `kDiscordClientId` in [`src/rpc_manager.cpp`](src/rpc_manager.cpp) with your Client ID.
3. Upload your **Rich Presence Art Assets** in the Developer Portal using the keys below.
4. Run [`build.cmd`](build.cmd) (or configure with `cmake -S . -B build -A Win32` and build `Release`).
   Outputs are written to `Release\NFSMW_Discord_RPC.asi` and `Release\discord-rpc.dll`.

---

## Discord Developer Portal Asset Keys

| Category                | Asset Keys                                                                                                                                       |
| :---------------------- | :----------------------------------------------------------------------------------------------------------------------------------------------- |
| **Main Logo**           | `nfsmw_logo`                                                                                                                                     |
| **Menus & Modes**       | `main_menu`, `mode_safehouse`, `mode_mycars`, `mode_carlot`, `mode_customizeshop`, `mode_freeroam`, `mode_challenge`, `mode_race`, `mode_paused` |
| **Race Types**          | `race_sprint`, `race_circuit`, `race_drag`, `race_knockout`, `race_tollbooth`, `race_speedtrap`                                                  |
| **Pursuit Heat Levels** | `heat_1`, `heat_2`, `heat_3`, `heat_4`, `heat_5`, `heat_6`, `heat_7`, `heat_8`, `heat_9`, `heat_10`                                              |

---

## Credits & Dependencies

- [discord/discord-rpc](https://github.com/discord/discord-rpc) — Discord Rich Presence C++ library
- [TsudaKageyu/minhook](https://github.com/TsudaKageyu/minhook) — Minimalistic x86 API hooking library
- [PepegaModTeam/attribulina](https://github.com/PepegaModTeam/attribulina) — Inspiration for `GLOBAL\*.bin` VLT string scanning
- [nlgxzef](https://github.com/nlgxzef) — IDA Pro database / reverse-engineering reference
