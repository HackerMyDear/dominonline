"""Create small seamless material-detail maps with only Python's stdlib."""

import math
import struct
import zlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
OUTPUT = ROOT / "ArtSource" / "Blender" / "Textures"
SIZE = 128


def write_png(path, pixels):
    raw = b"".join(b"\0" + bytes(row) for row in pixels)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 0, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    path.write_bytes(png)


OUTPUT.mkdir(parents=True, exist_ok=True)
felt_rows = []
wood_rows = []
for y in range(SIZE):
    felt_row, wood_row = [], []
    for x in range(SIZE):
        # Very low contrast crossing fibers: repeatable, tileable and subtle.
        fiber = 5 if (x % 4 in (0, 1)) == (y % 4 in (0, 1)) else -4
        fleck = ((x * 17 + y * 31 + x * y * 7) % 7) - 3
        felt_row.append(max(0, min(255, 226 + fiber + fleck)))

        u = x / SIZE
        v = y / SIZE
        wave = math.sin(2 * math.pi * (6 * v + 0.18 * math.sin(2 * math.pi * 3 * u)))
        grain = 5 * math.sin(2 * math.pi * (17 * v + 0.07 * math.sin(2 * math.pi * 5 * u)))
        wood_row.append(max(0, min(255, int(222 + 8 * wave + grain))))
    felt_rows.append(felt_row)
    wood_rows.append(wood_row)

write_png(OUTPUT / "T_V2_FeltWeave.png", felt_rows)
write_png(OUTPUT / "T_V2_WalnutGrain.png", wood_rows)
print("TEXTURES_OK", SIZE, SIZE, OUTPUT)
