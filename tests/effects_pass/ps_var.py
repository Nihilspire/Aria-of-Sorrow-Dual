"""The copies: each a list of (text in the source, what it becomes). "now" is the app as it is: 0.9's strengths, which were "b2" in the report, and 0.10's eased light."""
OPTS = {'noshine': ('fx', 'lcd'), 'nofx': ('water', 'lcd')}
FOGL = "lit = mix(lit, lit * .55 + uTint * .16 + e * .35, fog) + e1;"
E = "e = e2 * .55 + e3 * .85 + e4 * .9; e /= 1. + 1.5 * max(e.r, max(e.g, e.b));"
WANT = "float want = Math.max(.88f, Math.min(1f, .44f / Math.max(mean, .05f)));"
EDGE = "lit *= 1. - .10 * smoothstep(.55, 1.9, dot(c, c));"
SHADOW = "col *= 1. - uDepth * wall * (.12 + .50 * smoothstep(.0, .75, ms.r) + .38 * ms.g * (1. - ms.r));"
V = {
    'now': [],
    'nolamp': [(E, "e = vec3(0.);")],                                                                # what shines lights nothing round it
    'noglow': [(FOGL, FOGL.replace(' + e1;', ';'))],                                                 # no glow laid over it
    'nofog': [(FOGL, "lit += e1;")],                                                                 # no mist
    'nobase': [("vec3 amb = uTint * uLevel;", "vec3 amb = vec3(1.);"), ("amb = amb * (.86 * wall + 1.12 *", "amb = amb * (1. * wall + 1. *")],  # the stone as light as the game has it
    'noedge': [(EDGE, "")],                                                                          # no dark corners
    'noshadow': [(SHADOW, "")],
    'noshine': [], 'nofx': [],
    'noease': [('EASE = .10f', 'EASE = 1f')],                                                        # what shines followed at once, as in 0.9
    # 0.5 to 0.8, as the report's "now"
    'v08': [(WANT, "float want = Math.max(.52f, Math.min(.95f, .27f / Math.max(mean, .05f)));"), ("tint[i] += (1 + (to[i] - 1) * .5f - tint[i])", "tint[i] += (to[i] - tint[i])"), ("mix(1.5, .35, spr)", "mix(2.3, .8, spr)"),
            (E, "e = e2 * .55 + e3 * .85 + e4 * .9;"), (EDGE, EDGE.replace('.10', '.22')), (SHADOW, SHADOW.replace('.50', '.62')), ("cool * .2) * .22;", "cool) * .22;"), ("(.25 + .55 * smoothstep(.55, .8, c.r)));", ".8);"), ('EASE = .10f', 'EASE = 1f')],
}
