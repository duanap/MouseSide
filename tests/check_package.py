"""Check the packaged native icons without requiring a desktop session."""
import itertools
import re
import struct
import sys
from pathlib import Path

import pefile

root = Path(__file__).resolve().parents[1]
pe = pefile.PE(sys.argv[1])
assert pe.FILE_HEADER.Machine == 0x8664
groups = {entry.id: entry.directory.entries for entry in pe.DIRECTORY_ENTRY_RESOURCE.entries}


def resource(kind, number):
    entry = next(x for x in groups[kind] if x.id == number)
    data = entry.directory.entries[0].data.struct
    return pe.get_data(data.OffsetToData, data.Size)


for number, name in [(101, 'app.ico'), (102, 'app_paused.ico')]:
    source = (root / 'resources' / name).read_bytes()
    group = resource(14, number)
    assert source[:6] == group[:6]
    sizes = set()
    for i in range(struct.unpack_from('<H', source, 4)[0]):
        pos = 6 + i * 16
        sizes.add(source[pos] or 256)
        length, offset = struct.unpack_from('<II', source, pos + 8)
        icon_id = struct.unpack_from('<H', group, 6 + i * 14 + 12)[0]
        assert resource(3, icon_id) == source[offset:offset + length], (name, i)
    assert sizes == {16, 20, 24, 32, 48, 64, 256}
    print(name, sorted(sizes))

layout = (root / 'src/ui/Layout.h').read_text(encoding='utf-8')
rows = re.findall(r'\{kId\w+,\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+),', layout)
assert len(rows) == 10
for dpi in (96, 120, 144, 168, 192):
    def px(n):
        return (int(n)*dpi + 48)//96
    rects = []
    for row in rows:
        x, y, w, h = map(px, row)
        assert x + w <= px(456) and y + h <= px(420)
        rects.append((x, y, x+w, y+h))
    for a, b in itertools.combinations(rects, 2):
        assert a[2] <= b[0] or b[2] <= a[0] or a[3] <= b[1] or b[3] <= a[1], (dpi, a, b)
    print('Control bounds OK', dpi)
