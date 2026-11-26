"""saa.py -- the SAA1099's pitch (the MIF 85's, 8 MHz), for tools/pmd85/mksaa.py
and mkmus_pmd85.py: f = (15625 << octave) / (511 - offset)."""


def tone(hz):
    """hz -> (octave 0-7, offset 0-255): the nearest pitch the chip has"""
    best = None
    for o in range(8):
        n = round(511 - (15625 << o) / hz)
        if 0 <= n <= 255:
            err = abs((15625 << o) / (511 - n) - hz)
            if best is None or err < best[0]:
                best = (err, o, n)
    if best is None:
        raise SystemExit("saa: %.1f Hz is outside the SAA1099's range" % hz)
    return best[1], best[2]


def hz(octave, offset):
    return (15625 << octave) / (511 - offset)
