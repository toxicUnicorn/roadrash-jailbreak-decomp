# PC and Switch port on PsyCross

Builds in WSL, no `sudo`. The matching build (`make`, 4×OK) must be done first: `port/gen_syms.py` takes the data
symbol addresses from its map files.

```sh
bash port/setup.sh   # third-party code into port/third_party (not in git) and ~/rrdec-tools
bash port/build.sh   # → port/build-win32/rrj.exe + SDL2.dll (RRJ_ARCH=x86_64: the 64-bit build in port/build-win64)
bash port/run.sh 20  # (Git Bash on Windows) run for 20 s, log in port/build_scan/run.log
```

`setup.sh` fetches, with the versions and SHA-256 checksums from `port/versions.env`:
1. PsyCross at a pinned commit and applies `port/patches/psycross.patch` (all our PsyCross changes live in this
   patch; after editing PsyCross regenerate it with
   `cd port/third_party/PsyCross && git add -N . && git diff > ../../patches/psycross.patch`; `-N` is for the files we
   add, such as the deko3d renderer);
2. SDL2 (mingw devel);
3. the llvm-mingw toolchain into `~/rrdec-tools`;
4. devkitPro for the Switch, see [below](#nintendo-switch).

`build.sh` builds the game's C into `libgame.a` (`build_game.sh` + `game.mk`: incremental, parallel, header
dependencies tracked), then PsyCross and `rrj.exe` with CMake. `RRJ_ARCH` picks the target: `i686`, `x86_64`
or `aarch64` (the Switch); without it the two release targets, `i686` and `aarch64`, are built. `-DRRJ_DEBUG_WRAPS=ON` (pass it through
`CMAKE_ARGS` or run CMake yourself) links the GPU/MDEC logging wrappers for `RRJ_GPULOG` and `RRJ_MDECLOG`.

## How it works
- PS1 RAM is a 2 MB section mapped at 0x80000000 and 0xA0000000 (a 32-bit process built with
  `/LARGEADDRESSAWARE`, so it needs 64-bit Windows); the scratchpad and I/O registers are at
  0x1F800000..0x1F802FFF. The EXE's data is copied from `SLUS_010.53` read out of the disc image; the game loads
  its overlays from the image itself through the port's CD drive.
- Data symbols keep their absolute PS1 addresses (`gen_syms.py` from the matching build's map files);
  `irfilter.py` turns their definitions in clang's LLVM IR (before optimization) into external declarations
  with the alignment their PS1 address really has.
- 64-bit builds (x64 Windows, Switch): every pointer stored in PS1 memory is 4 bytes wide, as on the PS1. Such
  pointers are marked `P32` in the game code (clang's `__ptr32 __uptr`, `-fms-extensions`; empty on the PS1 and in
  the 32-bit build), so the structures keep their layout; calls through them go via `PCALL`. Everything they point
  to must lie below 4 GB: the exe is linked at 0x10000000. `port/tools/check_p32.py` lists PS1-data pointer
  variables that lack `P32`.
- Accesses through NULL + offset (PS1 kernel RAM) are caught by the exception handler in `main_pc.c`, checked
  against the decoded instruction and executed at 0x80000000 + address (only for code inside `rrj.exe`).
- The port's own PsyQ parts replace PsyCross's: libcd (`cd_pc.c`, the drive as a thread), libapi (`api_pc.c`: RCnt
  counters and events), the memory card (`card_pc.c`), the SPU mixer (`spu_mix.c`, SDL audio). `timer_pc.c` holds
  the clock, the precise sleep and the "interrupt" emulation; `gpu_pc.c` ends a frame; `debug_pc.c` has the
  diagnostics; `psyq_extra.c` the rest of PsyQ the game needs (including its hand-written GTE functions in C).
  `port/include/port.h` is the interface between these files, PsyCross and the game's `PC_PORT` blocks.
  Threads and locks use SDL; the few OS-specific calls (atomic file replace, events with a precise timed wait —
  Windows rounds ordinary sleeps to 15.6 ms) live in `plat_win32.c`, the only file to rewrite for another OS
  besides the crash handler and memory mapping in `main_pc.c`.
- SPU "interrupts" are queued to a separate thread; while one waits for the game, the mixer outputs silence
  (at most 0.5 s) instead of letting a streamed voice run past the end of its ring buffer.
- "Interrupts": the VSync callback runs on the game thread at its wait points (`VSync()`, `PORT_IDLE`,
  `PORT_SPIN`), because it draws and OpenGL lives on that thread. The CD, timer, SPU-transfer and memory card
  handlers run on their own threads under the "interrupt" lock (`PortIrq_Lock`, the game's
  `EnterCriticalSection`), so they never overlap the game's critical sections — but unlike on the PS1 they can
  run in parallel with game code outside them.
- Player files go to `Documents\My Games\Road Rash Jailbreak` (`rrj.log`, `rrj.prev.log`, `rrj.ini`,
  `memcard1.mcd`, `Screenshots`). When started from the repository root (`port/src/api_pc.c` exists in the current
  directory), the memory card is `port/memcard1.mcd`.

## Settings menu
Esc on the keyboard or Select+Start on a pad opens the settings menu; the game stands still while it is open
(sound paused, the CD, timer and memory card threads wait on the "interrupt" lock). It sets the display mode
(window / full screen at the desktop resolution), the resolution (the window size, or in full screen the size the
picture is drawn at) and the aspect ratio (4:3, 16:9, fit window). In 16:9 and fit window the GTE pulls the
projected X towards the centre (`g_gteWideScale` in PsyCross) and frames with 3D are shown that much wider, so more of
the sides is seen instead of a stretched picture; frames with no 3D (menus, movies) stay 4:3. The game's "is it on
screen" tests use the widened view (`PORT_WIDE_X`), and its HUD primitives are registered with the port
(`Port_HudStatic`, `Port_HudPrims`), so PsyCross narrows them towards the edge they belong to and they keep their
shape. The distant panorama gets more columns on each side
(`Port_PanoExtra`, `Pano_PortExtra`), as many as fit its ring in VRAM. Alt+Enter switches full screen too. The settings
are kept in `rrj.ini`, section `[video]` (`port/src/video_pc.c`). PsyCross draws the scene into a framebuffer of
its own and `GR_SwapWindow` fits it into the window with black bars, so a resized or maximized window keeps the
picture's shape.

DRAW DISTANCE (`[video] drawdist`, % of the original: 100 is CLASSIC, the slider goes to 400) scales the object
visibility limit (`Obj_IsVisible`), the LOD thresholds (`Obj_SelectLod`, by the square of the factor) and the road
(`Ptx_PortAddFarSections` adds ready sections ahead to the draw list; the road surface layer is drawn past the four
nearest sections, `Ptx_PortLoad` puts their textures ahead of time into VRAM slots no section in the list uses; road
faces keep their strips with lane markings farther, `ROAD_NEAR_Z`). Far objects lie deeper than the GTE's 16-bit SZ: the
patched `GTE_RotTransPers` then projects from the unclamped MAC1-3 (else they were put up in the sky), and
`Obj_PortProject` / `Cam_WorldToView` halve offsets that do not fit s16. The primitive buffer is 4 MB at
0x80400000 (`Port_PrimBuffer`) instead of the game's 120 KB.

SHADOWS (`[video] shadowdist`, % of the original: 100 is CLASSIC, the slider goes to 1000) scales the distance up to
which `Obj_IsVisible` gives an object its shadow (0x300 in the original, where riders are drawn up to 0x1E00).

WOBBLE FIX (`[video] wobblefix`) is PGXP done the way DuckStation does it, by memory address: the GTE keeps the exact
(sub-pixel, unclamped) X, Y and depth of every projected vertex beside SXY0..2; `gte_stsxy*` records it for the
address it is stored to (`Prec_Store`), the game's copies of the SXY words on into primitives carry it along
(`PREC_COPY`, `include/common.h`, empty on PS1), and PsyCross looks each primitive vertex up by its address, valid
only while the word there is unchanged (`Prec_Get`). A polygon gets the exact places and depths only when all its
vertices are known (as DuckStation does, so no seams), and the vertex shader multiplies the position by the depth,
so GL interpolates the texture with perspective. The subdivision midpoints of near faces are no longer pushed
across their edges (that hid whole-pixel cracks and made the near road edge wave).

GRAPHICS is a second page of the menu; its settings are in `[video]` too: `smoothlighting` (1 by default: riders and cars fade
between light and shade over half a second, `Shade_Update` in `src/trackobj.c`; 0: they switch at once, as on the PS1, which
flickers where the road is shaded in patches), `antialiasing` (`off`, `fxaa`, `fxaahq`, `ssaa2x`,
`ssaa4x`) and, from 0 (off) to 3, `softshadows`, `bloom`, `sharpen`, `vivid`, `vignette`,
`scanlines`; `vsync` (0 by default) and `hud` (1 by default; 0: races without the HUD, only the road and the riders). PsyCross gets the effects in `g_fx` (`PsyX_effects.h`):
- SSAA only makes the scene larger (`Port_VideoLayout`); the rest of the anti-aliasing and the effects are passes over the
  finished scene (`effects_post.inc`, the same shader text for OpenGL and deko3d; `FxPresent`, `PostPass`), with the menu
  drawn after them. With all of them off the scene is copied to the screen as before.
- The PS1 draws back to front, so every pixel was shaded several times. `SetDrawOrder` gives each primitive a depth from its
  place in that order, and `DrawAllSplits` draws the opaque ones front to back and then the semi-transparent ones in order:
  the picture is the same, but covered pixels are rejected before their shader runs. `RRJ_NOFTB=1` draws in the old order.
- A bike's shadow is recognised by the mask setting (GP0 E6 = 3), which the game uses only there. `GR_DrawSoftShadow` draws
  it up to seven times (fewer for small, far shadows), shifted, with a stencil bit for each pass, which also keeps overlapping quads from darkening twice.

On the Switch `AdaptScene` (`PsyX_render_dk.cpp`) holds 60 FPS: it sums the GPU's time over the lists of a frame, and above
13.5 ms draws the scene smaller in steps of 1/16 (no less than 3/4 of the shown height), later larger again. The chosen
resolution is thus the largest one; the first 40 changes are in the log. DYNAMIC RES OFF (`[video] dynamicres=0`, the Switch only)
turns it off: the chosen resolution stays, whatever the FPS.

The menu also picks the gamepad control scheme, kept in `[input] controls=classic|modern` (`port/src/input_pc.c`).
Classic leaves the pad to PsyCross. Modern, while a race runs, maps the SDL pad to PlayStation buttons itself
(`Port_PadRemap`, called by the patched PsyCross): the triggers become Cross and Square (with hysteresis), A becomes
L3, which the game's digital layouts leave unused, and `Pad_Frame` (`src/views.c`, under `PC_PORT`) starts the nitro
on it; the game's own Down and double throttle would sometimes give a wheelie instead. A single bumper punches 50 ms
late, so both bumpers pressed together give Circle, look back, without a punch first. The stick clicks are not
mapped. The left stick's X and the triggers also go into the game's analog axes `gAnalogAxes` (`Port_PadAnalog`), and
`gPortAnalogSteer` sets the analog bit 0x100000 of the racer (`Racers_UpdateSteer`), so the steering (`Ai_Steer`) and
the throttle and brake (`Racers_UpdatePhysics`) follow how far they are pushed, as with an analog pad; the buttons stay
digital, and the d-pad's Left/Right turn the analog control off while held. In Modern every player with a pad gets
layout 0, whatever the game's options say. Buttons held when the mapping changes (A that confirmed RESUME, or closed
the settings menu) are hidden from the game until released. Vibration: the game's motor table is sent to SDL on every
poll; an Xbox Elite 2 over Bluetooth did not vibrate in testing, through SDL or Windows.Gaming.Input directly.

## Nintendo Switch
`bash port/build.sh` (without `RRJ_ARCH`) builds both the Windows exe and `port/build-switch/rrj.nro`;
`RRJ_ARCH=aarch64` builds only the Switch. `setup.sh` unpacks devkitPro (devkitA64, libnx, deko3d, SDL2) from the
layers of the pinned `devkitpro/devkita64` Docker image into `~/rrdec-tools/devkitpro`: pkg.devkitpro.org gives files
only to its pacman. The game's C is compiled by clang (`--target=aarch64-none-elf`, for `__ptr32`), the port and
PsyCross by devkitA64's GCC; the port's own files reach PS1-data pointers through `PORT_PS1_PTR` (GCC has no
`__ptr32`).

On the console (Atmosphère, the homebrew menu): copy `rrj.nro` and the disc image (`.bin`, optionally `.cue`) into
`sdmc:/switch/rrj/`. Start it with title takeover (hold R while starting a game) for the full memory. The log is
`sdmc:/switch/rrj/rrj.log` (`rrj.prev.log` — the run before); `rrj.ini` and the memory card are there too.

How it runs:
- `rrj.nro` is a loader (`port/switch/loader.c`). hbloader maps an NRO at a random address, usually above 4 GB, but
  the game keeps 32-bit pointers to its code and data, so the loader carries the game's NRO (`rrj_game.nro`) and
  maps it below 4 GB the way hbloader maps NROs (a heap copy aliased with `svcMapProcessCodeMemory`). The game gets
  hbloader's config with the heap shortened by that copy; exceptions are forwarded to it. Quitting stops the
  port's threads, the sound and the renderer and goes back through the loader to the homebrew menu (`ExitProcessNow` in
  `main_switch.c`, every step in the log); only if a thread cannot be joined does it end the process (`svcExitProcess`).
- `main_switch.c` maps PS1 RAM, the scratchpad and the primitive buffer at their PS1 addresses from heap blocks,
  finds the image (`[disc] image` in `rrj.ini`, else the largest `.bin` in the folder, else a file browser in the text
  console, which L held at the start opens too) and runs the game on a 1 MB
  stack inside its own NRO (below 4 GB).
- Accesses through NULL + offset (PS1 kernel RAM) are emulated by the exception handler (`exc_switch.c`,
  `switch_asm.S`): the AArch64 load or store is decoded and performed at 0x80000000 + address.
- `plat_switch.c` holds the OS services (files, precise waits on libnx condition variables, `rrj.ini`).
- `char` is unsigned on AArch64 but signed on the PS1 and x86, so everything is built with `-fsigned-char`.
- `[debug] env=NAME=VALUE …` in `rrj.ini` sets the debug environment variables below. `port/switch/symbolize.sh rrj.log`
  turns the addresses of a crash into function names. `RRJ_PROF` works there too (30 seconds by default); its `prof.txt`
  lies beside the log.
- The picture goes through deko3d, not OpenGL: `PsyX_render_dk.cpp` implements the same `GR_*` functions as PsyCross's
  OpenGL renderer (`PsyX_render.cpp`), and both share `PsyX_render_shared.inc` (the CPU's VRAM, the ring of captured
  frames). mesa's OpenGL made the Switch stutter: reading a frame back stalled the CPU on uncached GPU memory. The
  shaders (`port/switch/shaders`) are built by devkitPro's `uam` and linked into the NRO. SDL2 still does sound and
  input; it opens no window. Docked the swapchain shows 1080p, handheld the top-left 720p of the same images.
- Handheld the scene always fits 1280x720 (4:3 pictures 960x720) and the menu does not change it
  (`Plat_ResolutionLocked`). Docked the resolution in the settings is the size the scene is drawn at, and the last choice
  comes back with the dock: AUTO (the screen's), the display's modes, and 2560x1440 and 3840x2160
  (`Plat_SupersampleMode`, Switch only), which are scaled down to the screen — smoother edges for more GPU work. With `fps=1` in `[debug]` the log shows the scene's size and the GPU's time per frame.

## Debug environment variables

Those marked "test build" are the bot's: they work only in a build made with `RRJ_BOT=1 bash port/build.sh` (it goes to
`port/build-*-bot`); the released builds do not contain the bot.

| Variable | Effect |
|---|---|
| `RRJ_FPS=1` | once a second: frames shown, present time, idle/spin time, min..max frame interval; on the Switch also the time the GPU took to draw the scene |
| `RRJ_PROF=<s>[,<n>]` | sampling profiler: n seconds (5) from second s, writes the addresses to `prof.txt` |
| `RRJ_PAD="t:btn,t+dur:btn"` | scripted pad presses (times in seconds); with the Modern controls in races `cross`/`square` also push the triggers and `left`/`right` the stick |
| `RRJ_BENCH=1` | (test build) Switch in the dock: during a race measures what each graphics setting costs the GPU and writes it to the log (with `RRJ_AUTOPILOT=1` it needs no driver); the settings in `rrj.ini` stay |
| `RRJ_AUTOPILOT=1` | (test build) the game's AI rides player 1's bike in races, as in the demo; the place it finishes in counts. `RRJ_AUTOPILOT=<percent>` below 100 also slows the rivals down to that part of their speed, so that it wins |
| `RRJ_REMOTE=<folder>` | (test build) a script plays: it appends `<button> <seconds>` or `shot <file.bmp>` (Windows only) lines to `<folder>/cmd` and reads the game's state (menu screen, course, rank, place, speed) from `<folder>/state` |
| `RRJ_SHOT=<s>[,<s>…]` | writes `vram_N.bmp` and `screen_N.bmp` to the player data folder at these seconds |
| `RRJ_QUIT=<s>` | leaves the game at that second, as the settings menu's Quit does (tests of the exit path) |
| `RRJ_BURST=<s>,<n>,<ms>` | from second s writes n screenshots `burst_NNN.bmp`, one every ms milliseconds |
| `RRJ_STATELOG` | game mode changes |
| `RRJ_CDLOG`, `RRJ_SPULOG`, `RRJ_CARDLOG` | CD, SPU, memory card logs (SPU: key-ons and, once a second, the voices that play; `RRJ_SPULOG=2` adds every write to the sound RAM) |
| `RRJ_MOVELOG`, `RRJ_OFFLOG` | PsyCross MoveImage and off-screen drawing logs |
| `RRJ_GPULOG=1` or `=<s>`, `RRJ_MDECLOG` | GPU command / MDEC logs (build with `RRJ_DEBUG_WRAPS`) |
| `RRJ_WAV=<file>` | dump the mixed audio |
| `RRJ_MCD=<file>` | memory card file path |
| `RRJ_WATCH=<s>` | print the game thread's stack every N seconds |
| `RRJ_PSYXLOG=1` | enable PsyCross's own log file |

Crash and `RRJ_WATCH` stacks are return addresses; resolve them with `port/tools/a2l.sh <addr>…` (WSL) against
the unstripped `port/build-win32/rrj.exe`. `port/tools/shot.ps1` and `port/tools/winshot.ps1` capture the game
window (or DuckStation's, for comparison).
