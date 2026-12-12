#!/usr/bin/env python3
"""Build images taken from palparepa's remake (GPL-3.0): the 3D map strips
and the data bomb explosion.

usage: make_palparepa_sprites.py <palparepa img dir> <output res dir>

The sheets come from https://github.com/palparepa/decker (img/mapNodes3D.png,
img/mapExits3D.png, img/nodeMisc.png). Output is 24-bit BMP with magenta (255,0,255) as the
transparent colour, since the sprites use black outlines.
"""
import sys
from PIL import Image

KEY = (255, 0, 255)
CELL = 32


def flatten(im):
    im = im.convert('RGBA')
    out = Image.new('RGB', im.size, KEY)
    # binary transparency only, like the original image lists
    mask = im.getchannel('A').point(lambda a: 255 if a >= 128 else 0)
    out.paste(im.convert('RGB'), (0, 0), mask)
    return out


def strip(sheet, cells):
    out = Image.new('RGB', (CELL * len(cells), CELL), KEY)
    for i, (cx, cy) in enumerate(cells):
        out.paste(sheet.crop((cx * CELL, cy * CELL, cx * CELL + CELL, cy * CELL + CELL)), (i * CELL, 0))
    return out


src, dst = sys.argv[1], sys.argv[2]
nodes = flatten(Image.open(f'{src}/mapNodes3D.png'))
exits = flatten(Image.open(f'{src}/mapExits3D.png'))
# normal node images, by node type (CPU SPU COP DS IO JUNC PORTAL_IN PORTAL_OUT)
strip(nodes, [(i, 0) for i in range(8)]).save(f'{dst}/node_il_3d.bmp')
# special node images in the original NSI order:
# DS quest, IO quest, IO alarm, IO ICE port, IO matrix, COP security
strip(nodes, [(3, 1), (4, 1), (4, 2), (4, 3), (4, 4), (2, 1)]).save(f'{dst}/il_special_nodes_3d.bmp')
# exits N E S W, then the "you are here" marker
strip(exits, [(i, 0) for i in range(5)]).save(f'{dst}/map_exits_3d.bmp')
# data bomb explosion (24x24, last image of the first row)
misc = flatten(Image.open(f'{src}/nodeMisc.png'))
misc.crop((120, 0, 144, 24)).save(f'{dst}/explosion.bmp')
