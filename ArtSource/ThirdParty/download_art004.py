"""Fetch the small, explicitly selected CC0 Poly Haven source files for ART-004.

This is an editor-side provenance step, not a runtime API integration.  The API
returns canonical URLs and MD5 hashes; each downloaded byte stream is checked.
"""
import hashlib
import json
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent / "PolyHaven"
USER_AGENT = "Dominonline-ART004-AssetResearch/1.0"
SELECTION = {
    "dark_wood": ("Dario Barresi; Dimitrios Savva; Rico Cilliers", {"Diffuse": "png", "nor_dx": "png", "Rough": "jpg"}),
    "walnut_veneer": ("Jenelle van Heerden", {"Diffuse": "png", "nor_dx": "png", "Rough": "jpg"}),
    "wooden_panels": ("Dimitrios Savva", {"Diffuse": "png", "nor_dx": "png", "Rough": "jpg"}),
    "rectangular_parquet": ("Jenelle van Heerden; Sergej Majboroda", {"Diffuse": "png", "nor_dx": "png", "Rough": "jpg"}),
    "modern_arm_chair_01": ("Vibrant Nordic", {"fbx": "fbx", "legs_diff": "png", "legs_nor_dx": "png", "legs_rough": "png", "pillow_diff": "png", "pillow_nor_dx": "png", "pillow_rough": "png"}),
    "industrial_wall_sconce": ("Ulan Cabanilla", {"fbx": "fbx", "Diffuse": "png", "nor_dx": "png", "Rough": "png", "bulb_diff": "png"}),
}


def read_url(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": USER_AGENT}), timeout=90).read()


def main():
    ROOT.mkdir(parents=True, exist_ok=True)
    manifest = []
    for asset_id, (creator, parts) in SELECTION.items():
        api = json.loads(read_url(f"https://api.polyhaven.com/files/{asset_id}"))
        target_dir = ROOT / asset_id
        target_dir.mkdir(exist_ok=True)
        files = []
        for part, ext in parts.items():
            info = api[part]["1k"][ext]
            filename = info["url"].rsplit("/", 1)[-1]
            destination = target_dir / filename
            if destination.exists() and hashlib.md5(destination.read_bytes()).hexdigest() == info["md5"]:
                data = destination.read_bytes()
            else:
                data = read_url(info["url"])
                assert hashlib.md5(data).hexdigest() == info["md5"], filename
                destination.write_bytes(data)
            assert len(data) == info["size"], filename
            files.append({"part": part, "format": ext, "path": destination.relative_to(ROOT.parent.parent.parent).as_posix(),
                          "url": info["url"], "md5": info["md5"], "bytes": len(data)})
            print(asset_id, part, len(data), flush=True)
        manifest.append({"name": asset_id, "creator": creator,
                         "source_url": f"https://polyhaven.com/a/{asset_id}", "license": "CC0",
                         "license_url": "https://polyhaven.com/license", "attribution_required": False,
                         "download_date_utc": datetime.now(timezone.utc).date().isoformat(),
                         "source_format": ", ".join(sorted(set(v for v in parts.values()))),
                         "files": files})
    (ROOT / "provenance.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("ART004_DOWNLOADS_VERIFIED", flush=True)


if __name__ == "__main__":
    main()
