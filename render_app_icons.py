#!/usr/bin/env python3
"""Export the approved Atlas icon and wordmark for Sailfish."""
from base64 import b64encode
import hashlib
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parent
ARTWORK = ROOT / "docs/branding"
MASTER = ARTWORK / "atlas.webp"
BRANDING = ROOT / "source/sailfish/icons/branding"


def render_icon(destination, size):
    subprocess.run([
        "convert", str(MASTER), "-resize", f"{size}x{size}", "-strip",
        f"PNG32:{destination}",
    ], check=True)


def main():
    icon = BRANDING / "atlasfish.png"
    render_icon(icon, 512)
    for size in (86, 108, 128, 172):
        render_icon(ROOT / f"source/sailfish/icons/{size}x{size}/atlasfish.png", size)

    encoded = b64encode(icon.read_bytes()).decode("ascii")
    header = '<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink"'
    credit = '  <!-- Sailfish icon base adapted from Jolla, CC BY 3.0. See docs/branding/README.md. -->'
    image = f'  <image width="86" height="86" xlink:href="data:image/png;base64,{encoded}"/>'
    icon_svg = f'{header} width="86" height="86" viewBox="0 0 86 86">\n  <title>Atlas compass rose</title>\n{credit}\n{image}\n</svg>\n'
    wordmark = (
        f'{header} width="800" height="200" viewBox="0 0 344 86">\n'
        f'  <title>Newuser Atlas wordmark</title>\n{credit}\n{image}\n'
        '  <text x="103" y="55" font-family="DejaVu Sans,sans-serif" font-size="29" '
        'font-weight="700" fill="#164E63">Newuser Atlas</text>\n</svg>\n'
    )
    for folder in (ARTWORK, BRANDING):
        (folder / "atlasfish.svg").write_text(icon_svg)
        (folder / "atlasfish-wordmark.svg").write_text(wordmark)
    subprocess.run([
        "inkscape", str(BRANDING / "atlasfish-wordmark.svg"), "--export-area-page",
        "--export-type=png", "--export-background-opacity=0", "--export-png-color-mode=RGBA_8",
        f"--export-filename={BRANDING / 'atlasfish-wordmark.png'}",
    ], check=True)

    for manifest_path in (ROOT / "source/comapsfish-dev/integration.json", ROOT / "source-manifest.json"):
        manifest = json.loads(manifest_path.read_text())
        for name in manifest["sha256"]:
            if name.startswith("sailfish/icons/") and name.endswith(("/atlasfish.png", "/atlasfish.svg", "/atlasfish-wordmark.svg", "/atlasfish-wordmark.png")):
                manifest["sha256"][name] = hashlib.sha256((ROOT / "source" / name).read_bytes()).hexdigest()
        if manifest_path.name == "source-manifest.json":
            name = "comapsfish-dev/integration.json"
            manifest["sha256"][name] = hashlib.sha256((ROOT / "source" / name).read_bytes()).hexdigest()
        manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    main()
