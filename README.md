# Road Rash: Jailbreak — decompilation, PC and Nintendo Switch ports

A matching decompilation of **Road Rash: Jailbreak** for the PlayStation (USA, `SLUS-01053`), plus native
ports to Windows and Nintendo Switch (homebrew) built from the decompiled C code.

- **Matching:** the C code compiles back into byte-identical copies of the original EXE and the three overlays.
- **Ports:** the same C code on top of [PsyCross](https://github.com/OpenDriver2/PsyCross) (a PsyQ SDK replacement on
  SDL2 + OpenGL); the Switch draws with deko3d. Both platforms are built from the same source and released together
  under the same version.

> **No game assets are included — not in this repository and not in the release binaries.**
> `rrj.exe`, `SDL2.dll` and `rrj.nro` contain no graphics, sound, music, video or game code from the original disc.
> Everything is read at run time from **your own copy of the game, obtained legally** (a disc image made from a
> disc you own). This project does not provide, and will not help you obtain, a copy of the game.
>
> This project contains no code or data copied from the game's disc. The C code was written by hand from analysis
> of the original program, for interoperability and preservation. Please do not open issues or pull requests
> containing game files, disc images, extracted assets or links to them; they will be deleted.

## Required disc image

**Road Rash: Jailbreak (USA)**, serial `SLUS-01053`, one data track `MODE2/2352` (`.cue` + `.bin`).

| File | SHA-1 |
|---|---|
| `Road Rash - Jailbreak (USA).bin` (586 021 968 bytes) | `be1853fa0373560cc592bdd697167663183ad8fc` |
| `SLUS_010.53` on the disc | `67ed165a2c517d4e6106fb0dfa324d66dd9a76f1` |

Make the image from your own disc with a disc-ripping tool (for example, following the Redump dumping guide).
Other regions (Europe/PAL) are not supported.

## The ports

Download from [Releases](../../releases): `RoadRashJailbreak-PC-…zip` for Windows, `RoadRashJailbreak-Switch-…zip` for a
Nintendo Switch that runs homebrew. How to start: [Windows](#windows), [Nintendo Switch](#nintendo-switch).

**What works** (on both platforms unless noted)
- intro movies, all menus, memory card saves, music and sound (with reverb);
- races load (with the track-map loading screen) and run at **60 fps**;
- **3D is rendered at the window's resolution**: resize or maximize the window and the polygons get sharp (like a
  raised internal resolution in an emulator). On the Switch it is 720p in handheld mode and 1080p in the dock, where
  1440p and 4K can be chosen too: they are scaled down to the 1080p the dock shows, for smoother edges. Textures, movies
  and 2D screens stay at the original PS1 resolution and are scaled up. The picture keeps its proportions in any window
  (black bars at the sides);
- **widescreen**: in 16:9 (or "fit window") races show more of the road at the sides instead of a stretched
  picture, up to the far-away panorama, and the HUD, the pause menu and the loading window keep their shape; menus and movies stay 4:3;
- **settings menu** (Esc, or Select+Start on a gamepad; − and + on the Switch): aspect ratio (4:3, 16:9, fit window),
  draw distance, shadow distance, wobble fix, control scheme (classic or modern), the resolution (on the Switch only in
  the dock; handheld is always 720p), and on Windows also window or full screen (Alt+Enter switches it);
- **draw distance** up to 4× the original: cars, riders, the road with its lane markings and the roadside are drawn
  farther ahead, and models keep their detailed versions farther away;
- **shadow distance** up to 10× the original, a setting of its own: distant riders have shadows too, instead of getting
  them right in front of you;
- **graphics options** (settings menu → GRAPHICS, all off at first): anti-aliasing (FXAA, FXAA HQ and, on Windows, 2X / 4X
  supersampling), soft shadows, bloom, sharpening, livelier colour, vignette and
  scanlines; VSync, and a switch that hides the race HUD. On the Switch the scene's resolution goes down by itself when the GPU needs longer than a frame, and back up
  when it can (DYNAMIC RES turns this off);
- **smooth lighting**: riders and cars no longer flicker under trees, where the original switched them between light and dark
  several times a second (switchable, GRAPHICS → LIGHTING);
- **wobble fix**: textures with correct perspective and 3D without the PS1's whole-pixel jitter (like PGXP in
  emulators), switchable;
- keyboard and gamepads: Xbox, PlayStation 4/5, Switch Pro, Steam Controller and others supported by SDL2,
  hot-plugging at any time; two control schemes for gamepads: Classic (the original layout) and Modern (analog
  stick steering, triggers for the throttle and the brake).

**Status:** the game has not been played through to the end yet, but most likely it can be: all 1717 game functions
compile back into PS1 code byte-identical to the original, and an automated test rider has finished the first two levels of the
campaign on Windows. The ports are a beta: nearly everything works, but expect some bugs.

The small blue patch near the bottom-left corner of the EA logo movie is not a bug: the original shows it too.

### Windows

Unpack the zip anywhere and run `rrj.exe`.

**Finding the disc image.** `rrj.exe` looks for a `.bin` next to itself and in the folders next to it. If it finds
none, it asks you to choose the `.cue` or `.bin`. You can also drag a `.cue`/`.bin` onto `rrj.exe`. The choice is
remembered.

**Requirements:** 64-bit Windows 10/11, a GPU with OpenGL 3.3.

**Keyboard**

| Key | PS1 button | Key | PS1 button |
|---|---|---|---|
| Arrows | D-pad | Enter | Start |
| C | Cross | Space | Select |
| X | Square | Left/Right Shift | L1/R1 |
| Z | Triangle | Left/Right Ctrl | L2/R2 |
| V | Circle | F12 | screenshot |
| Esc | settings menu | Alt+Enter | full screen |

Gamepads use button positions (the bottom face button is Cross); the left stick also works as the D-pad. Select+Start
opens the settings menu. Two control schemes for gamepads, chosen in the settings menu (it lists the buttons under the
names of the pad you have):

- **Classic** (the default): the original PlayStation layout. The D-pad steers, Cross is the throttle, Square the
  brake; Down and a quick second throttle press start the nitro.
- **Modern**, in races: the left stick steers and the triggers are the throttle (right) and the brake (left), all of
  them by how far they are pushed, as with the PlayStation's analog pad; the bumpers punch (both together look
  back), B kicks, X changes the weapon, Y taunts, and A with the throttle held starts the nitro. In the menus the
  pad works as in Classic, so A confirms.

**Your files** are in `Documents\My Games\Road Rash Jailbreak`: `memcard1.mcd` (saves), `rrj.ini` (the chosen
image and the video settings), `rrj.log` (log of the last run), `Screenshots`.

**Found a bug?** Open an issue and attach `rrj.log` from that folder (right after the run where it happened).

### Nintendo Switch

Needs a Switch that runs homebrew (tested with Atmosphère). It is a homebrew program, not an installable title.

1. Unpack the zip to the root of the SD card: it puts `rrj.nro` into `sdmc:/switch/rrj/`.
2. Copy your disc image (`.bin`, optionally the `.cue`) to the same folder, or anywhere on the card.
3. Start **Road Rash: Jailbreak** from the homebrew menu opened with the full memory (hold R while starting a game),
   not from the album. If there is no image in `switch/rrj`, a file browser opens; the choice is remembered. Hold L
   while the program starts to choose another image.

The Joy-Con and the Pro Controller use button positions as in the table above (B is Cross, A Circle, Y Square,
X Triangle; − is Select, + is Start). Press − and + together for the settings menu; its QUIT item returns to the
homebrew menu. In the Modern scheme the triggers are ZL/ZR; they have no analog travel on the Switch, so the
throttle and the brake are either on or off. The engine's low hum is hard to hear from the console's own speakers; use headphones or a TV.

Saves, settings and the log are in `sdmc:/switch/rrj/`: `memcard1.mcd`, `rrj.ini`, `rrj.log` (and `rrj.prev.log`, the run
before). **Found a bug?** Open an issue and attach both logs.

### Roadmap
- the original 320×240 look as a resolution option, and a frame rate setting;
- ports to other platforms (Linux, macOS and more);
- playing the game through to the end and fixing what turns up;
- clearer names and types in the decompiled code.

## Decompilation status

`python3 -I tools/list_funcs.py --stats` (EXE counted without crt0 and the PsyQ libraries):

| Part | Functions matching | Bytes matching |
|---|---|---|
| EXE (`SLUS_010.53`, game code) | 673 / 673 | 100.0% |
| Overlay F (`RASHCDF.BIN`, frontend/menus) | 319 / 319 | 100.0% |
| Overlay G (`RASHCDG.BIN`, race) | 528 / 528 | 100.0% |
| Overlay I (`RASHCDI.BIN`) | 197 / 197 | 100.0% |
| **Total** | **1717 / 1717** | **100.0%** |

Every game function is C; only crt0 and the PsyQ libraries are still built from the original assembly (the ports
replace them). The PC port compiles the same C. See [STATUS.md](STATUS.md) for a short overview.

## Building

Everything builds in WSL (Ubuntu 24.04). The tools are installed into `~/rrdec-tools` without `sudo`, but a
stock Ubuntu needs these packages once:

```sh
sudo apt install make gcc cpp python3-venv git curl cmake
```

### Matching build

```sh
python3 -I tools/extract_iso.py "Road Rash - Jailbreak (USA)/Road Rash - Jailbreak (USA).bin" disc
make setup   # tools into ~/rrdec-tools (GCC 2.8.1 for PsyQ, maspsx, splat, binutils)
make split   # disc/ → asm/ (generated, not in git)
make         # builds and checks the SHA-1 of all four binaries: four lines ending in OK
```

Compiler: GCC 2.8.1 (PsyQ) `-O2 -G8` + maspsx.

**Changing the code:** every game function already matches, so any edit in `src/` or `include/` (a clearer name, a
better type) must keep it that way: run `make` and check for four lines ending in OK. If a function stops matching,
`tools/diff_func.py <function> [main|f|g|i]` shows the instructions that differ from the original. The tools that were
used to match the functions are described in [tools/match/README.md](tools/match/README.md).

### Ports

Requires the matching build first (the port takes the data symbol addresses from its map files).

```sh
bash port/setup.sh   # PsyCross at a pinned commit + port/patches/psycross.patch, SDL2, llvm-mingw, devkitPro (versions: port/versions.env)
bash port/build.sh   # → port/build-win32/rrj.exe + SDL2.dll (a 32-bit exe; runs on 64-bit Windows)
                     #   and port/build-switch/rrj.nro; RRJ_ARCH=i686 or aarch64 builds only one of them
```

How the port works, in short:
- PS1 RAM (2 MB) is mapped at its PS1 address 0x80000000 (32-bit process with `/LARGEADDRESSAWARE`); the EXE's
  data is copied from `SLUS_010.53` read out of the disc image, and the game loads its overlays from the image
  itself.
- Accesses through NULL + offset (PS1 kernel RAM) are caught by an exception handler and redirected.
- Own libcd, libapi and SPU mixer (`port/src`); the rest of PsyQ is PsyCross with the patches in `port/patches`.
- On the Switch (AArch64) the pointers kept in PS1 memory stay 32 bits wide, a small loader puts the game below 4 GB,
  and the picture goes through deko3d.

Details and debug environment variables: [port/README.md](port/README.md).

## Repository layout

| Path | Contents |
|---|---|
| `src/`, `include/` | decompiled C code and headers (EXE in `src/`, overlays in `src/ovl_*`) |
| `nonmatching/` | old drafts kept for history; nothing is built from them |
| `splat.yaml`, `ovl_*.yaml`, `symbol_addrs*.txt` | splitting configs and symbol names |
| `tools/` | helper scripts (diffing, renaming, statistics, emulator tests); `tools/match/` is the matching toolset |
| `port/` | the PC and Switch ports: platform layer, PsyCross patch, build scripts |

## Credits and licences

- Made with the help of **Claude Opus 5.5** (Anthropic) as a coding assistant.
- [PsyCross](https://github.com/OpenDriver2/PsyCross) (MIT), [SDL2](https://www.libsdl.org/) (zlib),
  [devkitPro](https://devkitpro.org/) with [libnx](https://github.com/switchbrew/libnx) (ISC) and
  [deko3d](https://github.com/devkitPro/deko3d) (zlib),
  [splat](https://github.com/ethteck/splat), [maspsx](https://github.com/mkst/maspsx),
  [decomp-permuter](https://github.com/simonlindholm/decomp-permuter), Ghidra.
- The code in this repository is released under the [MIT License](LICENSE). It does not cover the original game,
  its data or its trademarks. `include/macro.inc`, `include/labels.inc`, `include/include_asm.h` and
  `include/gte_macros.inc` are generated by splat (MIT); `port/patches/psycross.patch` and the reverb tables in
  `port/src/spu_mix.c` come from PsyCross (MIT, see `port/patches/PsyCross-LICENSE.txt`).

Road Rash is a trademark of Electronic Arts. PlayStation is a trademark of Sony Interactive Entertainment. Nintendo
Switch is a trademark of Nintendo. This is an unofficial fan project, not affiliated with or endorsed by Electronic Arts,
Sony or Nintendo. Provided "as is", without warranty of any kind.
