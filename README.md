# Legend of Mana (Switch) Recompilation

A static recompilation of the Nintendo Switch version of **Legend of Mana** into a native Windows or Linux program. You rebuild the game yourself from your own game image (`.nsp`) and your own `prod.keys`.

**No game files, keys or firmware are included, and none are downloaded.** Use only a copy of the game that you own.

![Legend of Mana running on PC](https://github.com/kuriel07/LoM_recomp/blob/master/assets/scr1.jpg?raw=true)

## How it works

1. [nsromexefs](https://github.com/SirEdmundiumRockwell/nsromexefs) extracts `exefs/` and `romfs/` from your NSP into `./data`.
2. `switchrecomp.py` translates the game's ARM64 code into C in `./src`.
3. GCC compiles that code (`LoM_code.so` / `.dll`) and the runtime (`LoM` / `LoM.exe`).

The launcher, `LoM_Launcher`, runs all of these from one **BUILD GAME** button and also holds the game, graphics, performance, audio and controller settings.

## Requirements

- Your own Legend of Mana `.nsp` and `prod.keys`
- Git, CMake 3.20+, Python 3.8+, GCC
- At least 5 GB of free disk space
- An internet connection for the first CMake configure (it downloads Dear ImGui, stb and, if not installed, SDL2)

## Build from source

### Linux (Debian / Ubuntu)

```bash
sudo apt install build-essential git cmake python3 libsdl2-dev libgl-dev libx11-dev
git clone https://github.com/kuriel07/LoM_recomp.git
cd LoM_recomp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./LoM_Launcher
```

The Linux `nsromexefs` binary is in `tools/nsromexefs/`.

### Windows (MSYS2)

1. Install [MSYS2](https://www.msys2.org/) and open the **MSYS2 UCRT64** shell.
2. Install the tools:

   ```bash
   pacman -S git mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,python,SDL2}
   ```

3. Clone and build:

   ```bash
   git clone https://github.com/kuriel07/LoM_recomp.git
   cd LoM_recomp
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   ```

4. Download the Windows CLI from the [nsromexefs releases](https://github.com/SirEdmundiumRockwell/nsromexefs/releases) and save it as `tools/nsromexefs/nsromexefs.exe`.
5. Start the launcher from the same shell, so it can find GCC and Python:

   ```bash
   ./LoM_Launcher.exe
   ```

## Build the game in the launcher

1. On the **Game** tab, press **Check requirements**.
2. Enter the paths of your `.nsp` and `prod.keys`, or drag both files onto the window.
3. Press **BUILD GAME** and wait for the progress bar to finish.
4. Press **PLAY**.

To rebuild from an existing `./data`, leave the NSP field empty. Tick **Recompile** to regenerate `./src`.

## Build the game with CMake only

Put your extracted `exefs/` and `romfs/` folders in `./data`, then:

```bash
cmake -S . -B build -DLOM_RECOMPILE=ON
cmake --build build
```

| Option | Effect |
|---|---|
| `LOM_BUILD_GAME=ON` | Also builds the game from `./src` (recompiles only if `./src` has no C files) |
| `LOM_RECOMPILE=ON` | Regenerates `./src` from `./data/exefs`, then builds |

CMake remembers these options in `build/`. Set them back to `OFF` to build only the launcher. CMake does not extract NSP files.

## Folders

| Path | Contents |
|---|---|
| `data/` | Extracted game files (yours, not committed) |
| `src/` | Generated C code |
| `runtime/` | C runtime: system services, GPU, audio, input |
| `launcher/` | Launcher (C++, Dear ImGui, SDL2) |
| `tools/` | Build scripts and nsromexefs |
| `assets/` | Launcher background and screenshots |

## Credits and license

This project is a fork of [Switch2Recomp](https://github.com/SwitchRECOMP-Dev/Switch2RECOMP). **SwitchRecomp by MZ Labs.**

It is licensed under the GNU AGPL v3 ([LICENSE.txt](LICENSE.txt)) with the additional terms in [NOTICE.txt](NOTICE.txt), which require forks to keep the credit above and the SwitchRECOMP startup screen. Third-party components keep their own licenses.

This is an unofficial fan project, not affiliated with or endorsed by Square Enix or Nintendo. Legend of Mana belongs to its owners.
