"""Pack both native ICO groups from the approved README artwork.

Only regenerating assets requires ImageMagick 7. Normal builds use the checked-in ICOs.
"""
import struct
import subprocess
from pathlib import Path

SIZES = (16, 20, 24, 32, 48, 64, 256)
RES = Path(__file__).resolve().parents[1] / "resources"
SOURCE = RES / "MouseSide.png"


def png(size, paused):
    if size == 256 and not paused:
        return SOURCE.read_bytes()
    args = ["magick", str(SOURCE)]
    if paused:
        args += ["-colorspace", "Gray", "-colorspace", "sRGB",
                 "-fill", "#363636", "-stroke", "white", "-strokewidth", "5",
                 "-draw", "circle 191,191 247,191",
                 "-fill", "white", "-stroke", "none",
                 "-draw", "rectangle 166,163 183,219 rectangle 199,163 216,219"]
    args += ["-resize", f"{size}x{size}", "-depth", "8", "-strip", "PNG32:-"]
    return subprocess.check_output(args)


def ico(images):
    directory = bytearray(struct.pack("<HHH", 0, 1, len(SIZES)))
    offset = 6 + len(SIZES)*16
    for size, image in zip(SIZES, images):
        directory.extend(struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(image), offset))
        offset += len(image)
    return bytes(directory) + b"".join(images)


if __name__ == "__main__":
    normal = [png(size, False) for size in SIZES]
    (RES / "app.ico").write_bytes(ico(normal))
    (RES / "app_paused.ico").write_bytes(ico([png(size, True) for size in SIZES]))
