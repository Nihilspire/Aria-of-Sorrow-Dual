"""looks_flicker.py - LOOKS: what the game blinks (a save point, the Top Floor's fire) mustn't blink the room's light with it (0.10; 0.9 made it two or three times as strong).
40 frames in a row by the fire of Top Floor 9/7, all effects on (a save room's stone stands still since 0.11: looks_calm.py): the whole picture may change from frame to frame at most a quarter more than the game's own does, and
the light must still be there. The same with the easing taken out must fail, or this test sees nothing."""
import sys, os; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'effects_pass'))
import tempfile, shutil, am, rooms
d = tempfile.mkdtemp(prefix='flick_', dir=am.W)
try:
    import ps_lib as P, ps_var, numpy as np
    P.D = d + '/'; F = ['%s/%02d.look' % (d, k) for k in range(40)]
    am.run(rooms.enter(9, 7, pos=(144, 112))[:-1] + ['poke 0201327A E7', 'poke 0201327B 03', 'wide 284', 'look 1', 'run 60'] + sum([['run 1', 'lookshot ' + f] for f in F], [])); G = [P.raw(f) for f in F]; wd = np.all([g[1] < 6 for g in G], 0)
    def step(v): m = np.array([P.lum(x.astype(float))[wd].mean() for x in v])[16:]; return np.abs(np.diff(m)).mean(), m.max() - m.min(), m.mean()       # from the 17th: the light has settled
    game = step([g[0] for g in G]); R = {}
    for n in ('now', 'noease'): r = P.draw(P.build(n, ps_var.V[n]), F, ('fx', 'water'), movie=True); R[n] = step([r[f][0] for f in F])
finally: shutil.rmtree(d, ignore_errors=True)
for n, x in [('game', game)] + list(R.items()): print('%-7s from frame to frame %.2f, swing %.1f, light %.1f' % (n, *x))
ok = game[0] > .3 and R['now'][0] < game[0] * 1.25 and R['noease'][0] > game[0] * 2 and abs(R['now'][2] - R['noease'][2]) < 2
print('looks_flicker', 'PASS' if ok else 'FAILED'); sys.exit(not ok)
