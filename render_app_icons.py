#!/usr/bin/env python3
"""Render AtlasFish branding with Inkscape 1.x (development host only)."""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent
MASTER = ROOT / "docs/branding/atlasfish.svg"
BRANDING = ROOT / "source/sailfish/icons/branding"


def render(source, destination, width, height):
    destination.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([
        "inkscape", str(source), "--export-area-page", "--export-type=png",
        "--export-background-opacity=0", "--export-png-color-mode=RGBA_8",
        f"--export-width={width}", f"--export-height={height}",
        f"--export-filename={destination}",
    ], check=True)


def main():
    BRANDING.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(MASTER, BRANDING / "atlasfish.svg")
    # Embed the same vector artwork so the wordmark cannot retain an old icon.
    master = ET.parse(MASTER).getroot()
    artwork = "\n".join(ET.tostring(node, encoding="unicode").rstrip() for node in master
                        if node.get("id") in ("background", "symbol"))
    wordmark = (
        '<svg xmlns="http://www.w3.org/2000/svg" width="800" height="200" viewBox="0 0 344 86">\n'
        '  <title>AtlasFish wordmark</title>\n'
        '  <!-- Background geometry: Jolla, CC BY 3.0; see docs/branding/README.md. -->\n'
        f'{artwork}\n'
        '  <text x="105" y="58" font-family="DejaVu Sans,sans-serif" font-size="42" '
        'font-weight="700" fill="#164E63">AtlasFish</text>\n</svg>\n'
    )
    (ROOT / "docs/branding/atlasfish-wordmark.svg").write_text(wordmark)
    (BRANDING / "atlasfish-wordmark.svg").write_text(wordmark)
    render(MASTER, BRANDING / "atlasfish.png", 512, 512)
    render(BRANDING / "atlasfish-wordmark.svg", BRANDING / "atlasfish-wordmark.png", 800, 200)
    for size in (86, 108, 128, 172):
        render(MASTER, ROOT / f"source/sailfish/icons/{size}x{size}/atlasfish.png", size, size)

    # Keep source preparation and integration verification aligned with the assets.
    for manifest_path in (ROOT / "source/comapsfish-dev/integration.json", ROOT / "source-manifest.json"):
        manifest = json.loads(manifest_path.read_text())
        for name in manifest["sha256"]:
            if name.startswith("sailfish/icons/") and name.endswith(("/atlasfish.png", "/atlasfish.svg", "/atlasfish-wordmark.svg", "/atlasfish-wordmark.png")):
                manifest["sha256"][name] = hashlib.sha256((ROOT / "source" / name).read_bytes()).hexdigest()
        if manifest_path.name == "source-manifest.json":
            name = "comapsfish-dev/integration.json"
            manifest["sha256"][name] = hashlib.sha256((ROOT / "source" / name).read_bytes()).hexdigest()
        manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")
    print("Rendered AtlasFish launcher icons and wordmark; refreshed asset checksums.")


if __name__ == "__main__":
    ET.register_namespace("", "http://www.w3.org/2000/svg")
    main()
