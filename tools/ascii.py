#!/usr/bin/env python3
"""Coarse text view of an image (for checking screenshots without a display): ascii.py img [cols] [x y w h]"""
import subprocess, sys
img = sys.argv[1]; cols = int(sys.argv[2]) if len(sys.argv) > 2 else 120
crop = []
if len(sys.argv) > 6: x, y, w, h = map(int, sys.argv[3:7]); crop = ['-crop', f'{w}x{h}+{x}+{y}', '+repage']
ident = subprocess.check_output(['convert', img] + crop + ['-format', '%w %h', 'info:']).decode().split()
W, H = int(ident[0]), int(ident[1]); rows = max(1, int(cols * H / W * 0.5))
raw = subprocess.check_output(['convert', img] + crop + ['-resize', f'{cols}x{rows}!', '-depth', '8', 'rgb:-'])
ramp = ' .:-=+*#%@'
for r in range(rows):
    line = ''
    for c in range(cols):
        i = (r * cols + c) * 3; R, G, B = raw[i], raw[i + 1], raw[i + 2]
        l = (0.3 * R + 0.59 * G + 0.11 * B) / 255
        line += ramp[min(9, int(l * 3.2 * 10))] if l < 0.31 else ramp[9]
    print(line)
