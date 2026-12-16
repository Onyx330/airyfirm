#!/usr/bin/env python3
"""Read RGB_ALPHA PAM files (kestrel-ui-shot, AIRYFIRM canopy_render) into PIL.

usage: airy_pam.py IN.pam OUT.png [background #RRGGBB]
"""
import sys

from PIL import Image


def read_pam(path):
    data = open(path, "rb").read()
    end = data.index(b"ENDHDR\n") + len(b"ENDHDR\n")
    head = dict(line.split(b" ", 1) for line in data[:end].split(b"\n")[1:-2] if b" " in line)
    w, h, d = int(head[b"WIDTH"]), int(head[b"HEIGHT"]), int(head[b"DEPTH"])
    mode = {4: "RGBA", 3: "RGB"}[d]
    return Image.frombytes(mode, (w, h), data[end:end + w * h * d])


def flatten(img, bg):
    base = Image.new("RGBA", img.size, bg)
    return Image.alpha_composite(base, img.convert("RGBA")).convert("RGB")


if __name__ == "__main__":
    im = read_pam(sys.argv[1])
    if len(sys.argv) > 3:
        im = flatten(im, sys.argv[3])
    im.save(sys.argv[2])
