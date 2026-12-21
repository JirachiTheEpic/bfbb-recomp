# Battle for Bikini Bottom Recomp

A static recompilation project for **SpongeBob SquarePants: Battle for Bikini Bottom** on the Nintendo GameCube. It translates the PowerPC game executable into portable C code, compiles that code into a native library, and runs it in a GameCube runtime with video, audio, and controller support.

**Supported release:** NTSC-U GameCube, disc ID `GQPE78`.

- `sys/main.dol` SHA-1: `306526d90b48e99894c3138f5fc8f2716d9fecf6`
- Title: `SpongeBob SquarePants: Battle for Bikini Bottom`
- Platform: Nintendo GameCube

**This repository contains no ROM, ISO, game executable, game assets, or generated game code.** You must supply your own legally owned disc image. Extraction, verification, and recompilation happen on your computer. The generated files stay in ignored folders and are never uploaded.

The project uses [DolRecomp](https://github.com/ExpansionPak/DolRecomp) for static recompilation and [ModernGekko](https://github.com/ExpansionPak/ModernGekko) for the runtime.

## Status

The project sets up the complete local pipeline: build the tools, extract the NTSC-U disc, verify the exact game build, recompile `main.dol`, compile the native module, and launch the game. It includes the game's default EFB copy fix, higher-resolution shadow fix, a default keyboard profile, automatic 16:9 widescreen, and a default static recompiled runtime.

This is an early recompilation project. Expect scene-specific compatibility issues. The pipeline is set up so that game-specific fixes can be added as they are found. If a scene fails, keep the console output when reporting the problem.

## Release zip

The Windows release zip contains `launcher.exe` and the source files it needs to build the game. It does not contain an ISO or game data. Extract the zip, then follow the Windows launcher steps below.

## Requirements

A 64-bit computer with a 64-bit C and C++ compiler, CMake 3.20 or newer, Ninja, Git, Python 3, and GNU Make. The game module uses C11 and C++23.

### Linux (Ubuntu or Debian)

```sh
sudo apt-get install -y build-essential cmake ninja-build pkg-config git python3 make \
  libevdev-dev libudev-dev libgtk-3-dev libsystemd-dev \
  libbluetooth-dev libasound2-dev libpulse-dev libgl1-mesa-dev \
  libxrandr-dev libxi-dev
```

A Vulkan-capable graphics driver is recommended. You can try OpenGL with `RUN_ARGS="--graphics OpenGL"` if Vulkan is unavailable.

### macOS

```sh
brew install cmake ninja pkg-config python git make
```

Xcode command line tools are also required.

### Windows

Install Visual Studio 2022 (or Build Tools) with the **Desktop development with C++** workload, plus CMake, Ninja, Python 3, Git, and a POSIX shell with GNU Make such as Git Bash or MSYS2. Run `make` commands in **Git Bash** or **MSYS2**, not Command Prompt or PowerShell. On Windows, the Makefile loads the Visual Studio x64 MSVC environment automatically, so another compiler such as Clang or GCC on your `PATH` will not be used. Set `PYTHON=python` if `python3` is not on your `PATH`. If an earlier build used a different compiler, run `make clean-tools` before building again.

## Quick start

1. Clone the repository with its dependencies:

   ```sh
   git clone --recurse-submodules https://github.com/JirachiTheEpic/bfbb-recomp.git
   cd bfbb-recomp
   ```

   If you already cloned it without submodules, run `make check FETCH=1` or `make submodules`.

2. Put your legally owned NTSC-U GameCube disc image (`.iso` or `.ciso`) at `iso/bfbb.iso` or `iso/bfbb.ciso`. The `iso/` folder is ignored by Git.

3. Extract, verify, recompile, and launch:

   ```sh
   make run ISO=iso/bfbb.iso
   ```

   CISO files work directly. You do not need to convert them to ISO:

   ```sh
   make run ISO=iso/bfbb.ciso
   ```

   You can also pass any other path directly:

   ```sh
   make run ISO="/path/to/SpongeBob Battle for Bikini Bottom (USA).iso"
   ```

The first run builds DolRecomp and ModernGekko, which takes several minutes. Later runs reuse the tools, the extracted game, and the compiled game module. After the first extraction, launch the game with:

```sh
make run
```

The build fails with a clear error if the image is not `GQPE78` or if `sys/main.dol` does not match the required SHA-1.

## Windows launcher

`launcher.exe` in the project folder gives you buttons instead of make commands.

1. Double-click `launcher.exe`.
2. If the build tools are missing, click **Install Requirements**. It uses winget to install Git for Windows, Python 3, CMake, Ninja, GNU Make, and Visual Studio 2022 Build Tools with the C++ workload. It needs internet and may show Windows permission prompts. Visual Studio is large and can take 10-20 minutes. The log is `launcher-install.log`.
3. Pick **ISO (.iso)** or **CISO (.ciso)**, click **Select Image...**, and pick your NTSC-U Battle for Bikini Bottom disc image. The launcher remembers both paths, so you can switch between your ISO and CISO.
4. Click **Build**. The first build can take several minutes.
5. Click **Play**.

**Build** saves the finished game in the `Spongebob` folder next to `launcher.exe`:

- `Spongebob\Spongebob.exe` starts the game.
- `Spongebob\Game.iso` or `Spongebob\Game.ciso` is a copy of the disc image you selected. CISO files are used directly; no conversion is needed.
- `Spongebob\` also holds the game module, the runtime, and the needed DLLs.

On the first play, `Spongebob.exe` unpacks `Game.iso` or `Game.ciso` into `Spongebob\Game`. Later plays start at once. You can copy the whole `Spongebob` folder to another place and run `Spongebob.exe` from there.

`Spongebob.exe` runs the game in 16:9 widescreen with the static recompiled game module as the default CPU core. The build compiles and packages the module from `main.dol`.

The launcher uses Git Bash and the tools from the Quick start. To rebuild `launcher.exe` from source, run `make launcher` in Git Bash.

Both `launcher.exe` and `Spongebob.exe` have a **Game core (CPU)** option:

- **Static recompiled module** is the default. It uses the static game module in `Spongebob`.
- **JIT core** uses Dolphin's JIT core instead of the static game module. It can be faster at higher render resolution on some computers.

The choice is saved in `launcher.ini` in the same folder.

## What each step does

| Step | Where it goes | What happens |
| --- | --- | --- |
| `make extract ISO=...` | `extracted/GQPE78/` | Extracts the GameCube disc (ISO or CISO) with DolRecomp, then checks the disc ID, GameCube magic, and `main.dol` SHA-1. |
| `make recompile` | `build/modules/GQPE78/` | Runs DolRecomp on `main.dol`, compiles the generated C with your host compiler, and saves a native game module. |
| `make run` | - | Does the steps above when needed, installs a keyboard profile if none exists, and starts the ModernGekko runner. |
| `make verify` | - | Re-checks the extracted files and prints the DOL hashes and entry point. |

All extracted data and generated code are local only. They are listed in `.gitignore`.

## Commands

```sh
make help                         # List all targets
make check                        # Check compilers and build tools
make check FETCH=1                # Same, and fetch the source submodules if missing
make tools                        # Build DolRecomp and ModernGekko
make extract ISO=iso/bfbb.iso     # Extract and verify the game (ISO or CISO)
make recompile ISO=iso/bfbb.iso   # Build the game module without launching
make run ISO=iso/bfbb.iso         # Extract, recompile, and play
make run ISO=iso/bfbb.ciso        # Same, with a CISO disc image
make run                          # Play an already extracted game
make input-profile                # Install the default keyboard profile if missing
make llvm ISO=iso/bfbb.iso        # Build with the LLVM backend and play
make clean-extracted              # Delete extracted game files and local game modules
make clean-tools                  # Delete DolRecomp and ModernGekko build trees
make clean                        # Delete all build output and extracted game files
```

### Options

| Variable | Default | Description |
| --- | --- | --- |
| `ISO` | none | Path to your NTSC-U GameCube disc image (`.iso` or `.ciso`). Needed only for the first extraction. |
| `JOBS` | CPU count | Parallel build jobs. |
| `BACKEND` | `c` | Code generator: `c` (portable) or `llvm`. |
| `LLVM_DIR` | CMake search | Path to LLVM 19 or 20's CMake package when using `BACKEND=llvm`. |
| `TOOLCHAIN` | `auto` | Compiler for the game module: `auto`, `clang`, `gcc`, or `msvc`. |
| `OPT_LEVEL` | tool default | Optimisation level for the generated module: `0` to `3`. |
| `RUN_ARGS` | empty | Extra arguments for `moderngekko-run`, for example `RUN_ARGS="--graphics OpenGL"`. |
| `FORCE_INPUT_PROFILE` | `0` | Set to `1` to overwrite an existing keyboard profile. |
| `PYTHON` | `python3` | Python executable. |

The LLVM backend needs LLVM development files for version 19 or 20:

```sh
make llvm-run ISO=iso/bfbb.iso LLVM_DIR=/usr/lib/llvm-19/lib/cmake/llvm
```

## Performance

`Spongebob.exe` uses the static recompiled game module by default. The module uses indexed chunk lookup (`DOLRECOMP_DISPATCH_LOOKUP=indexed`) with shift-based stride lookup for indirect branches, local loops with a 4096-cycle budget, and direct host calls. Generated C functions are `restrict`-qualified so hot guest state stays in host registers across memory stores. The memory path checks GameCube MEM1 first, and common finite floating-point and paired-single add/sub/mul/div/sum/FMA and FRSP/FCTIWZ operations use inline fast paths with an exact fallback for special values. The module also skips mod interception checks when no mods are loaded, stores the host rounding mode only when it changes, and builds with MSVC `/O2 /Ob3` and link-time optimization (IPO/LTCG) by default. The default C backend can still be slower than the Dolphin JIT core on some scenes, so FPS depends on your CPU.

- The first build after an update can take longer because LTO is enabled. Later builds reuse the cached module.
- Set `MODERNGEKKO_STATICRECOMP=0` before you start `Spongebob.exe` to use the built-in Dolphin JIT64 core instead. The **Game core (CPU)** option in the launcher does the same without an environment variable.
- Set `MODERNGEKKO_CACHE_AFFINITY=1` to pin the runtime to the cores with the largest shared cache. This can help some CPUs.
- Set `TOOLCHAIN=clang OPT_LEVEL=3` when you run `make recompile` to build the module with Clang and thin LTO.

## Controls

Click **Controls...** in `launcher.exe` or `Spongebob.exe` to set up Player 1 keyboard and controller controls. When you start `Spongebob.exe` directly, it shows a small menu with **Play** and **Controls...**. The setup window detects connected gamepads and lets you click any GameCube control, then press a key or a controller button. Press **Save and Close** to write the bindings to `GCPadNew.ini` in the user folder. Keyboard and controller bindings work at the same time.

ModernGekko has no in-game controller setup screen. It reads bindings from `GCPadNew.ini` in the user folder.

In the game window, the **View** menu has **Render at Window Resolution** and **Uncap FPS**:

- **Render at Window Resolution** uses Dolphin's automatic integer EFB scale for the current window size, and updates when you resize the window. The launcher also offers **Window resolution** (`resolution=window` in `config.ini`).
- **Uncap FPS** turns off the speed limiter and VSync, so the game runs as fast as the CPU allows. Battle for Bikini Bottom ties its game logic to the 60 Hz frame clock, so at higher FPS the game runs faster (fast-forward). True delta-time while keeping normal game speed is not possible for this frame-locked console game without game-specific code changes.

`Spongebob.exe` and `make run` install a keyboard profile for player 1 if `GCPadNew.ini` does not exist yet:

| Key | GameCube control |
| --- | --- |
| Arrow keys | Main stick and D-pad |
| `Z` / `X` / `C` / `V` | A / B / X / Y |
| `F` | Z |
| `A` / `S` | L / R triggers |
| `I` / `J` / `K` / `L` | C-stick up / left / down / right |
| `Return` | Start |

To replace the profile, run `make input-profile FORCE_INPUT_PROFILE=1`.

To use a real controller without the Controls window, edit `GCPadNew.ini`. ModernGekko uses SDL device names such as `SDL/0/Your Controller Name` and the standard Dolphin GameCube bindings. The profile is stored here:

- **Linux:** `${XDG_DATA_HOME:-~/.local/share}/bfbb-recomp/Config/GCPadNew.ini`
- **macOS:** `~/.local/share/bfbb-recomp/Config/GCPadNew.ini`
- **Windows:** `%LOCALAPPDATA%\bfbb-recomp\Config\GCPadNew.ini`

## Game-specific fixes

The NTSC-U release needs a few settings that are included in this project:

- [config/GQPE78.ini](config/GQPE78.ini) sets `CPUThread = False`, enables `VertexRounding`, and enables the `EFB Copy Fix`. The EFB fix prevents broken copies at resolutions above 1x, and vertex rounding fixes the shadows at those resolutions.
- [config/GQPE78.ini](config/GQPE78.ini) also sets `AspectRatio = 1` (Force 16:9) and `wideScreenHack = True`, and enables the NTSC-U `16:9 Widescreen` Gecko code. The Widescreen Hack widens the 3D view without stretching it; the game HUD keeps its normal shape. The Gecko code fixes clipping at the edges of the wider view.
- [patches/moderngekko/0001-support-byte-dol-patches.patch](patches/moderngekko/0001-support-byte-dol-patches.patch) adds `byte` patch support to `moderngekko-port`. Battle for Bikini Bottom's default `GQPE78.ini` uses `0x803CD04C:byte:0x00000000` for the EFB fix, which the pinned upstream tool rejects. `make moderngekko` applies this patch to `lib/ModernGekko` automatically.
- `patches/recompcore/0001-static-recomp-performance.patch` adds the memory and floating-point fast paths, the host-call fast path, the Win32 View menu options, and module LTO settings to the nested `lib/ModernGekko/vendor/dolphin` tree.
- `patches/dolrecomp/0001-static-recomp-performance.patch` adds `restrict`-qualified generated functions, the larger loop cycle budget, direct host calls, indexed dispatch shift lookup, and inline paired-single/single/double arithmetic fast paths to `lib/DolRecomp`.
- `patches/dolrecomp/0002-ciso-support.patch` adds direct GameCube CISO disc image reading to `dolrecomp extract` in `lib/DolRecomp`, so ISO and CISO files both extract without conversion.
- `patches/moderngekko/0004-window-resolution-and-fps-menu.patch` adds the `resolution=window` option, launcher label, and module optimization revision bump to `lib/ModernGekko`.

The upstream revisions are pinned as Git submodule commits. If `scripts/apply-patches.sh` reports a conflict, one of the submodule checkouts is not at the pinned revision or has local changes.

## Repository layout

```text
config/GQPE78.ini                                GameCube game settings override
patches/moderngekko/                             Patches for the pinned ModernGekko source
patches/recompcore/                              Patches for the nested RecompCore source
patches/dolrecomp/                               Patches for the pinned DolRecomp source
scripts/apply-patches.sh                         Applies all project patches safely
scripts/check-build.sh                           Checks compiler and build tools
scripts/extract-game.sh                          Extracts and verifies the disc image
scripts/install_input_profile.py                 Creates the default keyboard profile
scripts/verify_game.py                           Checks disc ID and main.dol SHA-1
scripts/compiler-check/                          Compile checks used by `make check`
lib/DolRecomp/                                   Git submodule: static recompiler
lib/ModernGekko/                                 Git submodule: runtime (with RecompCore vendor tree)
Makefile                                         Build, extract, recompile, and run targets
```

## Credits

- [DolRecomp](https://github.com/ExpansionPak/DolRecomp) by ExpansionPak and contributors.
- [ModernGekko](https://github.com/ExpansionPak/ModernGekko) by ExpansionPak and contributors, built on Dolphin, RecompCore, and GXRuntime.
- [bfbbdecomp/bfbb](https://github.com/bfbbdecomp/bfbb) provided the public NTSC-U `GQPE78` DOL SHA-1 used for release verification. No decompiled source is included or used by the build.
- SpongeBob SquarePants: Battle for Bikini Bottom is owned by its respective rights holders. This project is not affiliated with or endorsed by them.

## License

The project's own scripts and configuration are licensed under the GNU General Public License v3.0 or later. See [LICENSE](LICENSE). DolRecomp and ModernGekko are distributed under their own upstream licenses; see `lib/DolRecomp/LICENSE` and `lib/ModernGekko/LICENSE` after fetching the submodules.
