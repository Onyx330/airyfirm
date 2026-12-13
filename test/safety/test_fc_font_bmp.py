#!/usr/bin/env python3
"""Exercise the production BMP loader with valid and malformed font atlases."""

import os
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "src/core/osd.c"
FONTS = ROOT / "mkapp/app/resource/OSD/FC"


def harness_source():
    source = SOURCE.read_text(encoding="utf-8")
    function = source[source.index("int load_fc_osd_font_bmp("):source.index("\nvoid load_fc_osd_font(")]
    constants = re.findall(r"^#define (OSD_(?:VNUM|HNUM|WIDTH_HD|HEIGHT_HD|WIDTH_FHD|HEIGHT_FHD|BOUNDRY_0|BOUNDRY_1))\s+(\d+)",
                           (ROOT / "src/core/osd.h").read_text(encoding="utf-8"), re.M)
    assert len(constants) == 8
    defines = "\n".join(f"#define {name} {value}" for name, value in constants)
    return r'''
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#define LOGI(...) ((void)0)
#define LV_IMG_CF_TRUE_COLOR 1
#define LV_COLOR_SIZE 32
''' + defines + r'''
typedef struct { uint16_t bfType; uint32_t bfSize; uint16_t bfReserved1;
                 uint16_t bfReserved2; uint32_t bfOffBits; } __attribute__((packed)) bitMAPFILEHEADER;
typedef struct { uint32_t biSize, biWidth, biHeight; uint16_t biPlanes, biBitCount;
                 uint32_t biCompression, biSizeImage, biXPelsPerMeter, biYPelsPerMeter;
                 uint32_t biClrUsed, biClrImportant; } __attribute__((packed)) bitMAPINFOHEADER;
typedef struct { bitMAPFILEHEADER file; bitMAPINFOHEADER info; } __attribute__((packed)) bmpFileHead;
typedef struct { struct { unsigned cf, always_zero, reserved, w, h; } header;
                 unsigned data_size; const uint8_t *data; } image_t;
typedef struct { image_t data[512]; } osd_font_t;
static uint32_t osdFont_hd[OSD_VNUM][OSD_HNUM][OSD_HEIGHT_HD][OSD_WIDTH_HD];
static uint32_t osdFont_fhd[OSD_VNUM][OSD_HNUM][OSD_HEIGHT_FHD][OSD_WIDTH_FHD];
static osd_font_t osd_font_hd, osd_font_fhd;
''' + function + r'''
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    int rc = load_fc_osd_font_bmp(argv[1], (uint8_t)atoi(argv[2]));
    printf("%d\n", rc);
    return 0;
}
'''


def put_u32(data, offset, value):
    struct.pack_into("<I", data, offset, value)


def main():
    compiler = os.environ.get("CC") or shutil.which("cc") or shutil.which("gcc")
    if not compiler:
        tcc = ROOT.parents[0] / "tooling/tcc/tcc/i386-win32-tcc.exe"
        compiler = str(tcc) if tcc.exists() else None
    if not compiler:
        raise RuntimeError("C compiler required (set CC)")
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        c_file, binary = tmp / "font_harness.c", tmp / ("font_harness.exe" if os.name == "nt" else "font_harness")
        c_file.write_text(harness_source(), encoding="utf-8")
        subprocess.run([compiler, "-std=gnu11", str(c_file), "-o", str(binary)], check=True)

        def check(name, data, fhd, expected):
            path = tmp / "case.bmp"
            path.write_bytes(data)
            proc = subprocess.run([str(binary), str(path), str(fhd)], capture_output=True, text=True, check=True)
            actual = int(proc.stdout.strip())
            assert actual == expected, f"{name}: expected {expected}, got {actual}"
            print(f"PASS {name}")

        for label, fhd in (("HD", 0), ("FHD", 1)):
            good = bytearray((FONTS / ("BTFL_FHD_000.bmp" if fhd else "BTFL_000.bmp")).read_bytes())
            check(f"{label} valid", good, fhd, 0)
            check(f"{label} short header", good[:53], fhd, -3)
            offset = struct.unpack_from("<I", good, 10)[0]
            width, height = struct.unpack_from("<ii", good, 18)
            bits = struct.unpack_from("<H", good, 28)[0]
            stride = ((abs(width) * bits + 31) // 32) * 4
            pixel_end = offset + stride * abs(height)
            assert pixel_end <= len(good)
            check(f"{label} truncated pixels", good[:pixel_end - 1], fhd, -3)
            for name, offset, value in (("bad magic", 0, None),
                                        ("bad offset", 10, 0),
                                        ("wrong width", 18, 1),
                                        ("wrong height", 22, 0xffffffff),
                                        ("compressed", 30, 1),
                                        ("oversized color table", 46, 0xffffffca)):
                bad = bytearray(good)
                if value is None:
                    bad[0:2] = b"XX"
                else:
                    put_u32(bad, offset, value)
                check(f"{label} {name}", bad, fhd, -3)


if __name__ == "__main__":
    main()
