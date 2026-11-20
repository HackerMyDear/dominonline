"""Deterministic transparent PNG & 1024x1024 UI derivative for the Global Dominonline logo.
Run with Python (Pillow only, no numpy required).
"""
from pathlib import Path
from collections import deque
import hashlib, json, math
from PIL import Image, ImageFilter

HERE = Path(__file__).resolve().parent
ORIGINAL = HERE / "Original" / "Dominonline_Global_Original.png"


def main():
    HERE.mkdir(parents=True, exist_ok=True)
    ORIGINAL.parent.mkdir(parents=True, exist_ok=True)
    if not ORIGINAL.exists():
        raise RuntimeError(f"Missing global original artwork: {ORIGINAL}")

    im = Image.open(ORIGINAL).convert("RGB")
    w, h = im.size
    px = im.load()

    # Sample the uniform dark charcoal exterior background from the four corners.
    corners = [px[0, 0], px[w - 1, 0], px[0, h - 1], px[w - 1, h - 1]]
    bg = tuple(sum(c[i] for c in corners) / 4.0 for i in range(3))

    def is_bg(x, y):
        r, g, b = px[x, y]
        chroma = max(r, g, b) - min(r, g, b)
        if chroma >= 18:
            return False
        dr, dg, db = r - bg[0], g - bg[1], b - bg[2]
        return (dr * dr + dg * dg + db * db) < (22.0 * 22.0)

    seen = bytearray(w * h)
    q = deque()
    for x in range(w):
        for y in (0, h - 1):
            idx = y * w + x
            if not seen[idx] and is_bg(x, y):
                seen[idx] = 1
                q.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            idx = y * w + x
            if not seen[idx] and is_bg(x, y):
                seen[idx] = 1
                q.append((x, y))

    while q:
        x, y = q.popleft()
        if x > 0:
            idx = y * w + (x - 1)
            if not seen[idx] and is_bg(x - 1, y):
                seen[idx] = 1
                q.append((x - 1, y))
        if x + 1 < w:
            idx = y * w + (x + 1)
            if not seen[idx] and is_bg(x + 1, y):
                seen[idx] = 1
                q.append((x + 1, y))
        if y > 0:
            idx = (y - 1) * w + x
            if not seen[idx] and is_bg(x, y - 1):
                seen[idx] = 1
                q.append((x, y - 1))
        if y + 1 < h:
            idx = (y + 1) * w + x
            if not seen[idx] and is_bg(x, y + 1):
                seen[idx] = 1
                q.append((x, y + 1))

    alpha_bytes = bytes(0 if s else 255 for s in seen)
    alpha = Image.frombytes("L", (w, h), alpha_bytes).filter(ImageFilter.GaussianBlur(0.55))
    rgba = im.convert("RGBA")
    rgba.putalpha(alpha)
    rgba.save(HERE / "Dominonline_Global_Transparent.png")

    ui = rgba.resize((1024, 1024), Image.Resampling.LANCZOS)
    ui.save(HERE / "T_Official_Dominonline_Global.png", optimize=True)

    preview = Image.new("RGBA", (w, h), (26, 26, 26, 255))
    preview.alpha_composite(rgba)
    preview.save(HERE / "Global_Logo_Dark_Preview.png")

    a_data = alpha.tobytes()
    opaque = a_data.count(255)
    transparent = a_data.count(0)
    manifest = {
        "canonical_sha256": hashlib.sha256(ORIGINAL.read_bytes()).hexdigest(),
        "source_dimensions": [w, h],
        "ui_dimensions": [1024, 1024],
        "bg_rgb": [round(c, 1) for c in bg],
        "opaque_pixels": opaque,
        "transparent_pixels": transparent,
        "soft_pixels": len(a_data) - opaque - transparent,
    }
    (HERE / "manifest_global.json").write_text(json.dumps(manifest, indent=2), encoding="utf8")
    print(json.dumps(manifest))


if __name__ == "__main__":
    main()
