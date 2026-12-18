# Status

**Decompilation:** 1532 of 1720 game functions match the original byte for byte (58.2% of the code bytes).
Every other function already has equivalent C under `#ifdef NON_MATCHING`, checked against the original assembly,
so the whole game builds from C. See the table in [README.md](README.md#decompilation-status).
Those drafts keep getting closer to the original: on 2026-12-16 two more functions matched, and the 188 drafts
left went from 37,099 differing instructions in all to 32,408.

**Ports 0.4-alpha (Windows and Nintendo Switch):** both come from the same source, under the same version. Menus,
movies, saves, sound and races at 60 fps work, with a Classic and a Modern (analog) control scheme. A settings menu (Esc, or
Select+Start on a gamepad) chooses the aspect ratio (4:3, 16:9, fit window; in 16:9 races show more of the road at the
sides), the draw distance (up to 4× the original), the shadow distance (up to 10×) and the wobble fix (perspective-correct textures and no 3D jitter, like
PGXP), the resolution (on the Switch in the dock only, up to 4K scaled down to the
screen), and on Windows also window or full screen. The Switch version is homebrew (`rrj.nro`), draws
with deko3d (1080p in the dock, 720p in handheld mode) and has been played on a real console. The game has not been
played through to the end yet, but most likely it can be: 89% of its functions match the original byte for byte.

**Next:** the original 320×240 look as a resolution option and a frame rate setting, the far-away panorama across the
whole 16:9 view, ports to other platforms (Linux, macOS and more), playing the game through to the end, and matching the
remaining functions (overlay G, the race code, has the most left).
