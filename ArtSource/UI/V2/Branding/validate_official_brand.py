"""Read-only validation of official logo derivatives and platform icons.

Run with Python, Pillow, and numpy:
    python ArtSource/UI/V2/Branding/validate_official_brand.py
After the Win64 build, also validate its embedded resource (no executable launch):
    python ArtSource/UI/V2/Branding/validate_official_brand.py --exe Binaries/Win64/Dominonline.exe

Only the JSON report in Saved/BrandingValidation is written. Artwork, platform
resources, executables, and Unreal assets are never modified by this script.
"""
from __future__ import annotations

import argparse
from collections import deque
from datetime import datetime, timezone
import hashlib
import io
import json
from pathlib import Path
import struct
import sys
import xml.etree.ElementTree as ET

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[4]
HERE = Path(__file__).resolve().parent
CANONICAL_SHA256 = "5e18ad619cebf19c7141bf2409d36bf44ea11359e9192d365a834a37817e11f2"
DEFAULT_SOURCE = Path(r"C:\Users\Senan Ehmedov\Downloads\Azərbaycan üslubunda ikiqat bir dominolu emblem.png")
DENSITIES = {"ldpi": 36, "mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}
ICO_SIZES = [16, 24, 32, 48, 64, 128, 256]
ANDROID_NS = "{http://schemas.android.com/apk/res/android}"


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def reconstruct_alpha(rgb: np.ndarray) -> np.ndarray:
    """Reproduce the documented, fixed mask against the immutable RGB source."""
    h, w, _ = rgb.shape
    candidate = (rgb.max(2).astype(int) - rgb.min(2) < 38) & (rgb.min(2) > 118)
    seen = np.zeros((h, w), bool)
    queue = deque()
    if not candidate[515, 1158]:
        raise ValueError("The observed checkerboard seed no longer matches the source.")
    seen[515, 1158] = True
    queue.append((1158, 515))
    for x in range(w):
        for y in (0, h - 1):
            if candidate[y, x]:
                seen[y, x] = True
                queue.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if candidate[y, x] and not seen[y, x]:
                seen[y, x] = True
                queue.append((x, y))
    while queue:
        x, y = queue.popleft()
        for xx, yy in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= xx < w and 0 <= yy < h and candidate[yy, xx] and not seen[yy, xx]:
                seen[yy, xx] = True
                queue.append((xx, yy))
    alpha = Image.fromarray(np.uint8(~seen) * 255).filter(ImageFilter.GaussianBlur(.45))
    steam = Image.new("L", (w, h))
    ImageDraw.Draw(steam).line(
        [(1082, 278), (1095, 254), (1119, 233), (1140, 212), (1143, 195), (1129, 181),
         (1110, 168), (1098, 152), (1099, 135), (1113, 116), (1132, 99), (1151, 83)],
        fill=145, width=9, joint="curve")
    steam = steam.filter(ImageFilter.GaussianBlur(3))
    return np.maximum(np.asarray(alpha), np.asarray(steam)).astype("uint8")


def read_ico(data: bytes) -> dict:
    reserved, kind, count = struct.unpack_from("<HHH", data)
    if reserved != 0 or kind != 1 or not 0 < count <= 256:
        raise ValueError("Invalid ICO directory.")
    frames = {}
    for i in range(count):
        width, height, colors, zero, planes, bits, size, offset = struct.unpack_from("<BBBBHHII", data, 6 + i * 16)
        if zero or offset + size > len(data):
            raise ValueError("Invalid ICO image entry.")
        dimensions = (width or 256, height or 256)
        if dimensions in frames:
            raise ValueError("Duplicate ICO dimensions.")
        frames[dimensions] = {"payload": data[offset:offset + size], "bits": bits, "planes": planes}
    return frames


def read_pe_resources(data: bytes) -> dict:
    """Parse PE resource bytes without loading or executing the binary."""
    if data[:2] != b"MZ":
        raise ValueError("Not a PE executable.")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("Invalid PE signature.")
    count = struct.unpack_from("<H", data, pe + 6)[0]
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    optional = pe + 24
    magic = struct.unpack_from("<H", data, optional)[0]
    directory = optional + (112 if magic == 0x20B else 96 if magic == 0x10B else 0)
    if directory == optional:
        raise ValueError("Unsupported PE optional header.")
    resource_rva, resource_size = struct.unpack_from("<II", data, directory + 16)
    if not resource_rva or not resource_size:
        raise ValueError("PE has no resource directory.")
    sections = []
    for i in range(count):
        entry = optional + optional_size + i * 40
        virtual_size, virtual_address, raw_size, raw_offset = struct.unpack_from("<IIII", data, entry + 8)
        sections.append((virtual_address, max(virtual_size, raw_size), raw_offset, raw_size))

    def rva_offset(rva, size=1):
        for address, extent, offset, raw_size in sections:
            if address <= rva and rva + size <= address + extent:
                delta = rva - address
                if delta + size > raw_size or offset + delta + size > len(data):
                    raise ValueError("Resource extends outside PE raw data.")
                return offset + delta
        raise ValueError("Unmapped resource RVA.")

    base = rva_offset(resource_rva)

    def directory_entries(relative):
        if not 0 <= relative <= resource_size - 16:
            raise ValueError("Invalid resource directory offset.")
        pos = base + relative
        named, ids = struct.unpack_from("<HH", data, pos + 12)
        if named + ids > 65536 or relative + 16 + (named + ids) * 8 > resource_size:
            raise ValueError("Invalid resource directory size.")
        entries = []
        for i in range(named + ids):
            name, target = struct.unpack_from("<II", data, pos + 16 + i * 8)
            if name & 0x80000000:
                text_pos = base + (name & 0x7FFFFFFF)
                length = struct.unpack_from("<H", data, text_pos)[0]
                name = data[text_pos + 2:text_pos + 2 + length * 2].decode("utf-16le")
            entries.append((name, target & 0x7FFFFFFF, bool(target & 0x80000000)))
        return entries

    resources = {}
    for kind, type_dir, is_dir in directory_entries(0):
        if kind not in (3, 14) or not is_dir:
            continue
        resources[kind] = {}
        for name, name_dir, is_dir in directory_entries(type_dir):
            if not is_dir:
                raise ValueError("Invalid icon resource name directory.")
            resources[kind][name] = {}
            for language, leaf, is_dir in directory_entries(name_dir):
                if is_dir or leaf + 16 > resource_size:
                    raise ValueError("Invalid icon resource language entry.")
                rva, size = struct.unpack_from("<II", data, base + leaf)
                pos = rva_offset(rva, size)
                resources[kind][name][language] = data[pos:pos + size]
    return resources


def validate(source: Path, executable: Path | None) -> dict:
    report = {"timestamp_utc": datetime.now(timezone.utc).isoformat(), "project_root": str(ROOT),
              "canonical_sha256": CANONICAL_SHA256, "assets_modified": False,
              "checks": [], "files": {}, "limitations": [
                  "The original RGB PNG has baked checkerboard and no alpha. Steam alpha is estimated; its RGB is preserved.",
                  "Platform resource checks do not package Android artifacts or launch the executable."]}

    def check(name, passed, **details):
        report["checks"].append({"name": name, "passed": bool(passed), **details})

    def read_image(path, dimensions, mode="RGBA"):
        content = path.read_bytes()
        with Image.open(io.BytesIO(content)) as opened:
            file_format = opened.format
            opened.verify()
        with Image.open(io.BytesIO(content)) as opened:
            image = opened.copy()
        label = str(path.relative_to(ROOT))
        report["files"][label] = {"sha256": sha256(content), "dimensions": list(image.size), "mode": image.mode}
        check(label + ": PNG dimensions/mode", file_format == "PNG" and image.size == dimensions and image.mode == mode,
              expected_dimensions=list(dimensions), actual_dimensions=list(image.size), mode=image.mode, format=file_format)
        return image

    original_path = HERE / "Original/Dominonline_Official_Original.png"
    original_bytes = original_path.read_bytes()
    check("Canonical source SHA256", sha256(original_bytes) == CANONICAL_SHA256,
          actual_sha256=sha256(original_bytes), path=str(original_path))
    if source.exists():
        supplied_bytes = source.read_bytes()
        check("Supplied source matches preserved original", supplied_bytes == original_bytes,
              source_path=str(source), source_sha256=sha256(supplied_bytes))
    else:
        check("Canonical original is sufficient when Downloads source is unavailable", sha256(original_bytes) == CANONICAL_SHA256,
              source_path=str(source), source_available=False)
    original = read_image(original_path, (1254, 1254), "RGB")
    rgb = np.asarray(original)
    transparent = read_image(HERE / "Dominonline_Official_Transparent.png", original.size)
    arr = np.asarray(transparent)
    alpha = arr[:, :, 3]
    expected_alpha = reconstruct_alpha(rgb)
    check("Original artwork RGB is unchanged at source resolution", np.array_equal(arr[:, :, :3], rgb))
    check("Alpha exactly follows documented mask and steam retention", np.array_equal(alpha, expected_alpha))
    counts = {"opaque_pixels": int((alpha == 255).sum()), "transparent_pixels": int((alpha == 0).sum()),
              "soft_pixels": int(((alpha > 0) & (alpha < 255)).sum())}
    check("Alpha has transparent exterior, opaque artwork, and soft edges", all(counts.values()) and
          all(alpha[y, x] == 0 for x, y in ((0, 0), (1253, 0), (0, 1253), (1253, 1253))), **counts)
    manifest = json.loads((HERE / "manifest.json").read_text(encoding="utf8"))
    expected_manifest = {"canonical_sha256": CANONICAL_SHA256, "source_dimensions": [1254, 1254],
                         "source_mode": "RGB", "source_has_alpha": False, "checkerboard_baked_into_source": True,
                         "artwork_rgb_unchanged_at_source_resolution": True, "ui_dimensions": [1024, 1024],
                         "icon_crop": [435, 441, 952, 805], "windows_icon_sizes": ICO_SIZES, **counts}
    mismatches = {key: {"expected": value, "actual": manifest.get(key)} for key, value in expected_manifest.items()
                  if manifest.get(key) != value}
    check("Provenance manifest agrees with actual assets", not mismatches, mismatches=mismatches)
    ui = read_image(HERE / "T_Official_Dominonline.png", (1024, 1024))
    check("UI texture is exact Lanczos derivative", np.array_equal(np.asarray(ui), np.asarray(
        transparent.resize((1024, 1024), Image.Resampling.LANCZOS))))
    expected_foreground = Image.new("RGBA", (512, 512))
    expected_foreground.alpha_composite(transparent.crop((435, 441, 952, 805)).resize(
        (476, 335), Image.Resampling.LANCZOS), (18, 88))
    foreground = read_image(HERE / "Dominonline_Icon_Foreground.png", (512, 512))
    check("Launcher foreground is exact supplied double-one crop", np.array_equal(
        np.asarray(foreground), np.asarray(expected_foreground)))
    background = Image.new("RGBA", (512, 512), (26, 26, 26, 255))
    background.alpha_composite(expected_foreground)
    preview = read_image(HERE / "Official_Logo_Dark_Preview.png", original.size)
    expected_preview = Image.new("RGBA", original.size, (26, 26, 26, 255))
    expected_preview.alpha_composite(transparent)
    check("Dark preview preserves supplied logo composition", np.array_equal(np.asarray(preview), np.asarray(expected_preview)))
    android = ROOT / "Build/Android/res"
    for density, size in DENSITIES.items():
        icon = read_image(android / f"drawable-{density}/icon.png", (size, size))
        expected_icon = background.resize((size, size), Image.Resampling.LANCZOS)
        check(f"Android {density}: legacy icon pixels and opacity", np.array_equal(np.asarray(icon), np.asarray(expected_icon))
              and np.asarray(icon)[:, :, 3].min() == 255)
        edge = round(size * 108 / 48)
        center = round(edge * 66 / 108)
        margin = (edge - center) // 2
        adaptive = read_image(android / f"drawable-{density}/dominonline_icon_foreground.png", (edge, edge))
        expected_adaptive = Image.new("RGBA", (edge, edge))
        expected_adaptive.alpha_composite(expected_foreground.resize((center, center), Image.Resampling.LANCZOS), (margin, margin))
        bbox = adaptive.getchannel("A").getbbox()
        safe = bbox is not None and bbox[0] >= margin and bbox[1] >= margin and bbox[2] <= margin + center and bbox[3] <= margin + center
        check(f"Android {density}: 108dp foreground centered in 66dp safe area", safe and np.array_equal(
            np.asarray(adaptive), np.asarray(expected_adaptive)), edge_pixels=edge, safe_area_pixels=center,
            alpha_bounds=list(bbox) if bbox else None)
    fallback = read_image(android / "drawable/icon.png", (48, 48))
    check("Android fallback legacy icon", np.array_equal(np.asarray(fallback), np.asarray(
        background.resize((48, 48), Image.Resampling.LANCZOS))))
    adaptive_xml = ET.parse(android / "drawable-anydpi-v26/icon.xml").getroot()
    check("Android adaptive XML references expected resources", adaptive_xml.tag == "adaptive-icon" and
          [(item.tag, item.get(ANDROID_NS + "drawable")) for item in adaptive_xml] == [
              ("background", "@color/dominonline_launcher_background"),
              ("foreground", "@drawable/dominonline_icon_foreground")])
    colors = ET.parse(android / "values/dominonline_brand.xml").getroot()
    check("Android adaptive background matches legacy icon", colors.tag == "resources" and
          [(item.tag, item.get("name"), (item.text or "").strip()) for item in colors] == [
              ("color", "dominonline_launcher_background", "#FF1A1A1A")])
    ico_path = ROOT / "Build/Windows/Application.ico"
    ico_bytes = ico_path.read_bytes()
    ico_frames = read_ico(ico_bytes)
    report["files"][str(ico_path.relative_to(ROOT))] = {"sha256": sha256(ico_bytes),
        "sizes": [list(size) for size in sorted(ico_frames)]}
    check("Windows ICO contains all requested sizes", sorted(ico_frames) == [(n, n) for n in ICO_SIZES])
    for size, frame in sorted(ico_frames.items()):
        with Image.open(io.BytesIO(frame["payload"])) as decoded:
            pixels = np.asarray(decoded.convert("RGBA"))
        check(f"Windows ICO {size[0]}px: exact icon pixels and 32-bit frame", frame["bits"] == 32 and
              np.array_equal(pixels, np.asarray(background.resize(size, Image.Resampling.LANCZOS))))
    if executable:
        exe_bytes = executable.read_bytes()
        resources = read_pe_resources(exe_bytes)
        groups = []
        for name, languages in resources.get(14, {}).items():
            for language, group in languages.items():
                reserved, kind, count = struct.unpack_from("<HHH", group)
                entries = []
                for i in range(count):
                    width, height, colors, zero, planes, bits, byte_count, resource_id = struct.unpack_from(
                        "<BBBBHHIH", group, 6 + i * 14)
                    size = (width or 256, height or 256)
                    payload = resources.get(3, {}).get(resource_id, {}).get(language)
                    expected = ico_frames.get(size)
                    entries.append({"dimensions": list(size), "resource_id": resource_id,
                        "bytes_match_ico": payload is not None and expected is not None and
                        byte_count == len(payload) and payload == expected["payload"], "bit_depth": bits})
                matches = reserved == 0 and kind == 1 and count == len(ico_frames) and all(
                    entry["bytes_match_ico"] and entry["bit_depth"] == 32 for entry in entries) and sorted(
                    tuple(entry["dimensions"]) for entry in entries) == sorted(ico_frames)
                groups.append({"group_id": name, "language": language, "matches_application_ico": matches, "frames": entries})
        report["executable"] = {"path": str(executable), "sha256": sha256(exe_bytes),
            "size_bytes": len(exe_bytes), "icon_groups": groups, "read_only_pe_parse": True}
        check("Win64 executable embeds exact official Application.ico", any(
            group["matches_application_ico"] for group in groups), resource_groups=len(groups))
    else:
        report["executable"] = {"status": "not_requested", "command": "--exe Binaries/Win64/Dominonline.exe"}
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--exe", type=Path, help="Read-only PE embedded icon validation after a Win64 build.")
    parser.add_argument("--output", type=Path, default=ROOT / "Saved/BrandingValidation/AssetValidation.json")
    args = parser.parse_args()
    args.output = args.output.resolve()
    report_directory = (ROOT / "Saved/BrandingValidation").resolve()
    if not args.output.is_relative_to(report_directory) or args.output.suffix.lower() != ".json":
        parser.error("--output must be a JSON report under Saved/BrandingValidation.")
    executable = args.exe if args.exe is None or args.exe.is_absolute() else ROOT / args.exe
    try:
        report = validate(args.source, executable)
    except Exception as error:
        report = {"project_root": str(ROOT), "canonical_sha256": CANONICAL_SHA256,
                  "assets_modified": False, "checks": [{"name": "Validation completed", "passed": False,
                    "error": f"{type(error).__name__}: {error}"}]}
    checks = report["checks"]
    report["summary"] = {"passed": sum(check["passed"] for check in checks),
                         "failed": sum(not check["passed"] for check in checks), "total": len(checks)}
    report["all_passed"] = report["summary"]["failed"] == 0
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf8")
    print(json.dumps({"report": str(args.output), "all_passed": report["all_passed"], **report["summary"]}))
    for check in checks:
        if not check["passed"]:
            print(json.dumps(check, ensure_ascii=False))
    return 0 if report["all_passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
