#!/usr/bin/env python3
"""Makes palette.pal: the 64 colours of the 8-bit console's picture chip, for each of the 8 colour
emphasis settings, as 512 red-green-blue triples.

Written for Twinpak from the published description of the chip's video signal (the voltage levels
and the 12-step colour wave on the NESdev wiki's "NTSC video" page) and ordinary NTSC decoding. It
is our own table: no other emulator's palette file is used. Licence: MPL 2.0, like the rest of this folder.
"""
import math, sys

LOW = [0.228, 0.312, 0.552, 0.880]    # signal level in the low half of the colour wave, by brightness
HIGH = [0.616, 0.840, 1.100, 1.100]   # and in the high half
BLACK, WHITE, DIM = 0.312, 1.100, 0.746
TINT, COLOUR = math.radians(-15), 0.85   # the two knobs every television had

def wave_high(hue, step):
    return (hue + step) % 12 < 6

def colour(index, emphasis):
    level, hue = (index >> 4) & 3, index & 15
    y = u = v = 0.0
    for step in range(12):
        if hue >= 14: signal = LOW[1]                      # the two black columns
        elif hue == 0: signal = HIGH[level]                # greys: always high
        elif hue == 13: signal = LOW[level]                # dark greys: always low
        else: signal = HIGH[level] if wave_high(hue, step) else LOW[level]
        if hue < 14 and ((emphasis & 1 and wave_high(12, step)) or (emphasis & 2 and wave_high(4, step)) or (emphasis & 4 and wave_high(8, step))):
            signal *= DIM
        s = (signal - BLACK) / (WHITE - BLACK)
        angle = TINT + math.pi - 2 * math.pi * (step - 6.5) / 12  # the colour burst (hue 8) sits at 180 degrees
        y += s / 12
        u += COLOUR * s * math.cos(angle) / 6
        v += COLOUR * s * math.sin(angle) / 6
    rgb = (y + 1.140 * v, y - 0.395 * u - 0.581 * v, y + 2.032 * u)
    return bytes(max(0, min(255, round(c * 255))) for c in rgb)

out = b''.join(colour(i & 63, i >> 6) for i in range(512))
open(sys.argv[1] if len(sys.argv) > 1 else 'palette.pal', 'wb').write(out)
