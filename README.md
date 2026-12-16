# Road Rash: Jailbreak — decompilation and PC port

A matching decompilation of **Road Rash: Jailbreak** for the PlayStation (USA, `SLUS-01053`), plus a native
Windows port built from the decompiled C code.

- **Matching:** the C code compiles back into byte-identical copies of the original EXE and the three overlays.
- **PC port:** the same C code, compiled for Windows on top of [PsyCross](https://github.com/OpenDriver2/PsyCross)
  (a PsyQ SDK replacement on SDL2 + OpenGL).

> **No game assets are included — not in this repository and not in the release binaries.**
> `rrj.exe` and `SDL2.dll` contain no graphics, sound, music, video or game code from the original disc.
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

## PC port 0.2-alpha

Download the zip from [Releases](../../releases), unpack it anywhere and run `rrj.exe`.

**What works**
- intro movies, all menus, memory card saves, music and sound (with reverb);
- races load (with the track-map loading screen) and run at **60 fps**;
- **3D is rendered at the window's resolution**: resize or maximize the window and the polygons get sharp (like
  a raised internal resolution in an emulator). Textures, movies and 2D screens stay at the original PS1
  resolution and are scaled up. The picture keeps its proportions in any window (black bars at the sides);
- **widescreen**: in 16:9 (or "fit window") races show more of the road at the sides instead of a stretched
  picture, and the HUD, the pause menu and the loading window keep their shape; menus and movies stay 4:3;
- **settings menu** (Esc, or Select+Start on a gamepad): window or full screen, resolution, aspect ratio (4:3,
  16:9, fit window), draw distance, wobble fix, control scheme (classic or modern); Alt+Enter switches full screen;
- **draw distance** up to 4× the original: cars, riders, the road and the roadside are drawn farther ahead, and models
  keep their detailed versions farther away;
- **wobble fix**: textures with correct perspective and 3D without the PS1's whole-pixel jitter (like PGXP in
  emulators), switchable;
- keyboard and gamepads: Xbox, PlayStation 4/5, Switch Pro, Steam Controller and others supported by SDL2,
  hot-plugging at any time.

**Status:** the whole game should be playable to the end, but only the first three levels have been tested so far.
This is an alpha, so expect bugs.

**New in 0.2:**
- The settings menu: Esc on the keyboard or Select+Start on a gamepad. Display (window / full screen), resolution
  (the window size, or in full screen the resolution the picture is drawn at), aspect ratio (4:3, 16:9, fit window).
  The game is paused while the menu is open. Settings are saved in `rrj.ini`.
- Two control schemes for gamepads: Classic (the original layout) and Modern (analog stick steering and
  triggers for the throttle and the brake, nitro on A).
- Draw distance (CLASSIC or a slider up to 4.00X): cars, riders, the road surface and roadside objects appear
  farther ahead, detailed models are kept farther away.
- Wobble fix (OFF/ON): perspective-correct textures and sub-pixel 3D vertices, so the road markings and walls no
  longer bend and float.
- The picture is no longer stretched: a maximized or resized window shows it with black bars.
- Widescreen 16:9: races show more at the sides; the HUD, the pause menu and the loading window are not stretched.
  The far-away city panorama is still drawn for a 4:3 view only, so it may end before the edges of the screen.

The small blue patch near the bottom-left corner of the EA logo movie is not a bug: the original shows it too.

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

### Roadmap
- the original 320×240 look as a resolution option, and a frame rate setting;
- the far-away panorama drawn across the whole 16:9 view;
- ports to other platforms (Linux, macOS and more);
- more testing of the later levels and fixing what turns up.

## Decompilation status

`python3 -I tools/list_funcs.py --stats` (EXE counted without crt0 and the PsyQ libraries):

| Part | Functions matching | Bytes matching |
|---|---|---|
| EXE (`SLUS_010.53`, game code) | 629 / 675 | 77.5% |
| Overlay F (`RASHCDF.BIN`, frontend/menus) | 305 / 319 | 73.9% |
| Overlay G (`RASHCDG.BIN`, race) | 419 / 529 | 43.6% |
| Overlay I (`RASHCDI.BIN`) | 179 / 197 | 68.4% |
| **Total** | **1532 / 1720** | **58.2%** |

Every function that does not match yet still has equivalent C under `#ifdef NON_MATCHING` (the matching build
uses the original assembly for it); the PC port compiles that C. See [STATUS.md](STATUS.md) for a short overview.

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

**Decompiling a function:** take `asm/nonmatchings/<file>/<function>.s`, replace its `INCLUDE_ASM(...)` line in
`src/...c` with C, and run `make`. Useful tools: `tools/diff_func.py <function> [main|f|g|i]` (instruction diff
against the original), `tools/cc_asm.sh`, `tools/try_flags.sh`.

### PC port

Requires the matching build first (the port takes the data symbol addresses from its map files).

```sh
bash port/setup.sh   # PsyCross at a pinned commit + port/patches/psycross.patch, SDL2, llvm-mingw (versions: port/versions.env)
bash port/build.sh   # → port/build-win32/rrj.exe + SDL2.dll (a 32-bit exe; runs on 64-bit Windows)
```

How the port works, in short:
- PS1 RAM (2 MB) is mapped at its PS1 address 0x80000000 (32-bit process with `/LARGEADDRESSAWARE`); the EXE's
  data is copied from `SLUS_010.53` read out of the disc image, and the game loads its overlays from the image
  itself.
- Accesses through NULL + offset (PS1 kernel RAM) are caught by an exception handler and redirected.
- Own libcd, libapi and SPU mixer (`port/src`); the rest of PsyQ is PsyCross with the patches in `port/patches`.

Details and debug environment variables: [port/README.md](port/README.md).

## Repository layout

| Path | Contents |
|---|---|
| `src/`, `include/` | decompiled C code and headers (EXE in `src/`, overlays in `src/ovl_*`) |
| `nonmatching/` | older drafts of functions that do not match yet |
| `splat.yaml`, `ovl_*.yaml`, `symbol_addrs*.txt` | splitting configs and symbol names |
| `tools/` | helper scripts (diffing, renaming, statistics, emulator tests) |
| `port/` | the PC port: platform layer, PsyCross patch, build scripts |

## Credits and licences

- Made with the help of **Claude Opus 5.5** (Anthropic) as a coding assistant.
- [PsyCross](https://github.com/OpenDriver2/PsyCross) (MIT), [SDL2](https://www.libsdl.org/) (zlib),
  [splat](https://github.com/ethteck/splat), [maspsx](https://github.com/mkst/maspsx),
  [decomp-permuter](https://github.com/simonlindholm/decomp-permuter), Ghidra.
- The code in this repository is released under the [MIT License](LICENSE). It does not cover the original game,
  its data or its trademarks. `include/macro.inc`, `include/labels.inc`, `include/include_asm.h` and
  `include/gte_macros.inc` are generated by splat (MIT); `port/patches/psycross.patch` and the reverb tables in
  `port/src/spu_mix.c` come from PsyCross (MIT, see `port/patches/PsyCross-LICENSE.txt`).

Road Rash is a trademark of Electronic Arts. PlayStation is a trademark of Sony Interactive Entertainment. This is
an unofficial fan project, not affiliated with or endorsed by Electronic Arts or Sony. Provided "as is", without
warranty of any kind.
