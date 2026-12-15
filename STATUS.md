# Status

**Decompilation:** 1524 of 1720 game functions match the original byte for byte (57.7% of the code bytes).
Every other function already has equivalent C under `#ifdef NON_MATCHING`, checked against the original assembly,
so the whole game builds from C. See the table in [README.md](README.md#decompilation-status).

**PC port 0.1.1-alpha (Windows):** menus, movies, saves, sound and races at 60 fps work; keyboard and gamepads
work. The whole game should be playable to the end, but only the first three levels have been tested. Fixed in
0.1.1: no direction arrow at road forks; no loading window when restarting a race from the pause menu; the arrest
count box in a police race had no left side. The small blue patch in the EA logo movie is in the original too.

**Next:** test the later levels, resolution choice, 4:3 / 16:9 option, ports to other platforms, and keep matching
the remaining functions (overlay G — the race code — has the most left).
