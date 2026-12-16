# Status

**Decompilation:** 1532 of 1720 game functions match the original byte for byte (58.2% of the code bytes).
Every other function already has equivalent C under `#ifdef NON_MATCHING`, checked against the original assembly,
so the whole game builds from C. See the table in [README.md](README.md#decompilation-status).
Those drafts keep getting closer to the original: on 2026-12-16 two more functions matched, and the 188 drafts
left went from 37,099 differing instructions in all to 32,408.

**PC port 0.2-alpha (Windows):** menus, movies, saves, sound and races at 60 fps work; keyboard and gamepads
work. 3D is drawn at the window's resolution, and a settings menu (Esc, or Select+Start on a gamepad) chooses window
or full screen, the resolution and the aspect ratio (4:3, 16:9, fit window); in 16:9 races show more of the road at
the sides. The whole game should be playable to the end, but only the first three levels have been tested.

**Next:** the original 320×240 look as a resolution option and a frame rate setting, the far-away panorama across the
whole 16:9 view, ports to other platforms (Linux, macOS and more), testing the later levels, and matching the
remaining functions (overlay G, the race code, has the most left).
