# Every room with the effects on

What washes out, what is too bright or too dark, and which part does it. Work: `~/aos-work/pass24` (game art, WSL only). In order:
`ps_cap.py`, `ps_cap2.py` (every screen of every room), `ps_strip.py` (takes out events saved up between looks), `ps_run.py ref`, `ps_run.py now` (draw and measure; about a minute or two each),
`ps_abl.py nobase nolamp noshadow noedge noglow nofog noshine` and `ps_cause.py` (causes), `ps_run.py v08` (the strengths up to 0.8, `ps_var.py`), `ps_sheet.py out.png up 24 v08 now`, `ps_hit.py` (the bursts).
`ps_ramp.py` makes `ramp.npy` (every grey through the grid alone), which has to be in the work folder: run it after any change to the grid.

In the report of Dec 24, "now" is 0.8 (`v08` here) and "gentler" (`b2`) is what 0.9 has (`now` here).
`FRESH=1` before `ps_run.py` lights each screen as on arriving there; without it a room's later screens are lit as after walking through the earlier ones (the app goes by the brightest screen seen in the room so far).
From 0.10 use `FRESH=1`: the light is eased from frame to frame and this check draws only the first and last frame of each look, so a second look at the same spot would keep the first one's light.

**After the grid's mend (0.15, Dec 24):** the old grid gave about 5% more light, and the strengths were set with it on. With everything on, 67 of 341 rooms now go over a limit (46 with the old grid, 75 with none), the new ones nearly all by a patch 60 to 65 of 255 darker than the game's (the limit is 60). That is Light and mood's doing, not the grid's. To make it gentler, raise the `.88f` of `want` in `LookRenderer.java` (it is `.92f` in Circle of the Moon and Harmony of Dissonance). Worked out from 0.10's saved pictures and the two ramps (`ramp_old_grid.npy` is the old one), and checked against 25 drawn by the mended app.
