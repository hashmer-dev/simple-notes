#!/usr/bin/env python3
"""Generate a clean multi-size Windows .ico file (PNG-compressed entries) using only stdlib."""
import struct
import zlib
from pathlib import Path


def png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def render_notepad_rgba(size: int) -> bytes:
    """Render a crisp minimalist notepad icon at size x size as RGBA bytes."""
    buf = bytearray(size * size * 4)

    def blend(x: int, y: int, r: int, g: int, b: int, a: float) -> None:
        if x < 0 or x >= size or y < 0 or y >= size or a <= 0.0:
            return
        idx = (y * size + x) * 4
        dst_a = buf[idx + 3] / 255.0
        out_a = a + dst_a * (1.0 - a)
        if out_a <= 0.0:
            return
        inv = 1.0 - a
        buf[idx] = int((r * a + buf[idx] * dst_a * inv) / out_a + 0.5)
        buf[idx + 1] = int((g * a + buf[idx + 1] * dst_a * inv) / out_a + 0.5)
        buf[idx + 2] = int((b * a + buf[idx + 2] * dst_a * inv) / out_a + 0.5)
        buf[idx + 3] = int(out_a * 255.0 + 0.5)

    def sdf_round_rect(px: float, py: float, x0: float, y0: float, x1: float, y1: float, rad: float) -> float:
        cx = (x0 + x1) * 0.5
        cy = (y0 + y1) * 0.5
        hw = (x1 - x0) * 0.5 - rad
        hh = (y1 - y0) * 0.5 - rad
        dx = abs(px - cx) - hw
        dy = abs(py - cy) - hh
        outside = ((max(dx, 0.0) ** 2 + max(dy, 0.0) ** 2) ** 0.5)
        inside = min(max(dx, dy), 0.0)
        return outside + inside - rad

    # Normalized [0, 1] coordinates
    samples = 4 if size <= 64 else 2
    inv_s = 1.0 / samples
    inv_n = 1.0 / (samples * samples)

    for y in range(size):
        for x in range(size):
            r_acc = g_acc = b_acc = a_acc = 0.0
            for sy in range(samples):
                for sx in range(samples):
                    px = (x + (sx + 0.5) * inv_s) / size
                    py = (y + (sy + 0.5) * inv_s) / size

                    pr = pg = pb = pa = 0.0

                    # Subtle drop shadow
                    d_sh = sdf_round_rect(px, py - 0.025, 0.14, 0.08, 0.86, 0.94, 0.10)
                    if d_sh < 0.03:
                        sa = max(0.0, min(1.0, (0.03 - d_sh) / 0.06)) * 0.22
                        pr, pg, pb, pa = 20, 35, 60, sa

                    # Paper body (warm soft white with subtle border)
                    d_body = sdf_round_rect(px, py, 0.14, 0.08, 0.86, 0.92, 0.10)
                    if d_body <= 0.0:
                        # Subtle vertical gradient on paper
                        t = (py - 0.08) / 0.84
                        cr = 252 - 7 * t
                        cg = 250 - 9 * t
                        cb = 242 - 12 * t
                        # Blue top header bar
                        if py < 0.27:
                            # Smooth tint transition at header bottom
                            cr, cg, cb = 45, 118, 224
                            if py > 0.255:
                                cr, cg, cb = 33, 94, 188
                        # Crisp subtle border near edge
                        if d_body > -0.028 and py >= 0.27:
                            cr, cg, cb = 205, 200, 188
                        # Ruled text lines
                        if py >= 0.36 and px >= 0.24 and px <= 0.76:
                            line_specs = [
                                (0.39, 0.72),
                                (0.51, 0.76),
                                (0.63, 0.68),
                                (0.75, 0.52),
                            ]
                            for ly, lx1 in line_specs:
                                d_line = sdf_round_rect(px, py, 0.24, ly - 0.020, lx1, ly + 0.020, 0.018)
                                if d_line <= 0.0:
                                    cr, cg, cb = 120, 132, 152
                        # Little white binding rings on header
                        for rx in (0.30, 0.50, 0.70):
                            d_ring = sdf_round_rect(px, py, rx - 0.032, 0.135, rx + 0.032, 0.205, 0.030)
                            if d_ring <= 0.0:
                                cr, cg, cb = 240, 246, 255

                        pr, pg, pb, pa = cr, cg, cb, 1.0

                    # Premultiply for smooth supersampling
                    r_acc += pr * pa * inv_n
                    g_acc += pg * pa * inv_n
                    b_acc += pb * pa * inv_n
                    a_acc += pa * inv_n

            if a_acc > 0.0:
                blend(
                    x, y,
                    int(r_acc / a_acc + 0.5),
                    int(g_acc / a_acc + 0.5),
                    int(b_acc / a_acc + 0.5),
                    min(1.0, a_acc),
                )

    return bytes(buf)


def encode_png(size: int, rgba: bytes) -> bytes:
    raw = bytearray()
    stride = size * 4
    for y in range(size):
        raw.append(0)  # filter type 0 (None)
        raw.extend(rgba[y * stride : (y + 1) * stride])
    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=9)
    return b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) + png_chunk(b"IDAT", idat) + png_chunk(b"IEND", b"")


def write_ico(out_path: Path, sizes: list[int]) -> None:
    images = [encode_png(s, render_notepad_rgba(s)) for s in sizes]
    header = struct.pack("<HHH", 0, 1, len(sizes))
    offset = 6 + 16 * len(sizes)
    entries = bytearray()
    for s, data in zip(sizes, images):
        w = 0 if s >= 256 else s
        h = 0 if s >= 256 else s
        entries.extend(struct.pack("<BBBBHHII", w, h, 0, 0, 1, 32, len(data), offset))
        offset += len(data)
    out_path.write_bytes(header + bytes(entries) + b"".join(images))


if __name__ == "__main__":
    write_ico(Path(__file__).with_name("app.ico"), [16, 32, 48, 64, 256])
    print("Generated app.ico")
