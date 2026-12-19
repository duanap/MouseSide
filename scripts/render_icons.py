"""Generate the native normal/paused icons and the README preview (Python stdlib only)."""
import math
import struct
import zlib
from pathlib import Path

SIZES = (16, 20, 24, 32, 48, 64, 256)
RES = Path(__file__).resolve().parents[1] / "resources"


def rounded(x, y, left, top, right, bottom, radius):
    cx, cy = (left + right) * .5, (top + bottom) * .5
    dx = abs(x - cx) - (right - left) * .5 + radius
    dy = abs(y - cy) - (bottom - top) * .5 + radius
    return math.hypot(max(dx, 0), max(dy, 0)) + min(max(dx, dy), 0) <= radius


def pixel(x, y, paused):
    ink = (18, 40, 73, 255)
    if paused and (x - 24.1)**2 + (y - 24.3)**2 <= 6.1**2:
        if rounded(x, y, 21.4, 21, 23.2, 27.6, .65) or rounded(x, y, 25, 21, 26.8, 27.6, .65):
            return (254, 254, 255, 255)
        if (x - 24.1)**2 + (y - 24.3)**2 <= 5.3**2:
            return (59, 73, 92, 255)
        return (224, 233, 245, 255)
    upper = rounded(x, y, 4.1, 8.4, 10.1, 14.8, 1.9)
    lower = rounded(x, y, 4.1, 17.1, 10.1, 23.5, 1.9)
    if rounded(x, y, 7.3, 1.1, 27.7, 30.5, 8.8):
        if not rounded(x, y, 8.75, 2.55, 26.25, 29.05, 7.35):
            return ink
        if rounded(x, y, 15.65, 5.2, 19.35, 10.1, 1.75):
            return (244, 249, 255, 255)
        if rounded(x, y, 16.75, 3.0, 18.25, 12.25, .65) or rounded(x, y, 9.1, 11.7, 25.95, 13.1, .65):
            return ink
        t = (y - 2.55) / 26.5
        return (35 - round(19*t), 169 - round(68*t), 243 - round(30*t), 255)
    if upper or lower:
        offset = 0 if upper else 8.7
        if rounded(x, y, 5.15, 9.35 + offset, 10.1, 13.85 + offset, 1.05):
            return (91, 214, 255, 255)
        return ink
    return (0, 0, 0, 0)


def png(width, paused):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind+data))
    raw = bytearray()
    scale = 32.0 / width
    for row in range(width):
        raw.append(0)
        for col in range(width):
            samples = [pixel((col + (i+.5)/3)*scale, (row + (j+.5)/3)*scale, paused)
                       for i in range(3) for j in range(3)]
            covered = [s for s in samples if s[3]]
            n = len(covered)
            if n:
                raw.extend([round(sum(s[k] for s in covered)/n) for k in range(3)] + [round(n*255/9)])
            else:
                raw.extend((0, 0, 0, 0))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, width, 8, 6, 0, 0, 0)) \
        + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def ico(images):
    directory = bytearray(struct.pack("<HHH", 0, 1, len(SIZES)))
    offset = 6 + len(SIZES)*16
    for size, image in zip(SIZES, images):
        directory.extend(struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(image), offset))
        offset += len(image)
    return bytes(directory) + b"".join(images)


if __name__ == "__main__":
    normal = [png(size, False) for size in SIZES]
    (RES / "MouseSide.png").write_bytes(normal[-1])
    (RES / "app.ico").write_bytes(ico(normal))
    (RES / "app_paused.ico").write_bytes(ico([png(size, True) for size in SIZES]))
