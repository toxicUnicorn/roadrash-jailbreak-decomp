# Status

**Decompilation:** 1532 of 1720 game functions match the original byte for byte (58.2% of the code bytes).
Every other function already has equivalent C under `#ifdef NON_MATCHING`, checked against the original assembly,
so the whole game builds from C. See the table in [README.md](README.md#decompilation-status).
Those drafts keep getting closer to the original: on 2026-12-16 two more functions matched, and the 188 drafts
left went from 37,099 differing instructions in all to 32,408.

**Ports 0.4-alpha (Windows and Nintendo Switch):** both come from the same source, under the same version. Menus,
movies, saves, sound and races at 60 fps work, with a Classic and a Modern (analog) control scheme. A settings menu (Esc,
Select+Start on a gamepad, − and + on the Switch) chooses:
- the aspect ratio: 4:3, 16:9 or fit window; wide, races show more of the road at the sides;
- the draw distance, up to 4× the original, with the road surface and its lane markings;
- the shadow distance, up to 10× the original;
- the wobble fix: perspective-correct textures and no 3D jitter, like PGXP;
- the resolution: on Windows the window's or the full screen's; on the Switch in the dock 1080p, or 1440p and 4K scaled
  down to it, while handheld is always 720p;
- on Windows, window or full screen.

The Switch version is homebrew (`rrj.nro`) and draws with deko3d. On a real console, at stock clocks and with 4K and the
longest distances, races ran at 60 fps. The game has not been played through to the end yet, but most likely it can be:
89% of its functions match the original byte for byte.

**Next:** the original 320×240 look as a resolution option and a frame rate setting, the far-away panorama across the
whole 16:9 view, ports to other platforms (Linux, macOS and more), playing the game through to the end, and the full
decompilation: matching the remaining 188 functions (overlay G, the race code, has the most left: 110).
