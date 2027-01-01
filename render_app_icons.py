#!/usr/bin/env python3
"""Export the Atlas vector artwork and refresh the corresponding source records."""
import csv
import hashlib
import io
import json
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent
ARTWORK = ROOT / "docs/branding"
MASTER = ARTWORK / "atlasfish.svg"
BRANDING = ROOT / "source/sailfish/icons/branding"
SIZES = (86, 108, 128, 172)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def render(source, destination, width, height):
    subprocess.run([
        "inkscape", str(source), "--export-area-page", "--export-type=png",
        "--export-background-opacity=0", "--export-png-color-mode=RGBA_8",
        f"--export-width={width}", f"--export-height={height}",
        f"--export-filename={destination}",
    ], check=True)


def wordmark(master):
    svg = master.read_text(encoding="utf-8")
    svg = svg[svg.index("<svg "):].strip()
    return (
        '<svg xmlns="http://www.w3.org/2000/svg" width="800" height="200" '
        'viewBox="0 0 344 86" role="img">\n'
        '  <title>Newuser Atlas wordmark</title>\n'
        f'{svg}\n'
        '  <text x="103" y="55" font-family="DejaVu Sans,sans-serif" font-size="29" '
        'font-weight="700" fill="#164E63">Newuser Atlas</text>\n</svg>\n'
    )


def write_text(path, content):
    path.write_bytes(content.encode("utf-8"))


def update_digests(manifest, base, changed):
    data = json.loads(manifest.read_text(encoding="utf-8"))
    records = data["sha256"]
    updates = {name: digest(base / name) for name in changed if name in records}
    records.update(updates)
    write_text(manifest, json.dumps(data, indent=2, ensure_ascii=False) + "\n")
    return updates


def refresh_records(artwork_paths):
    integration = ROOT / "source/comapsfish-dev/integration.json"
    manifest = ROOT / "source-manifest.json"
    inventory = ROOT / "docs/provenance.tsv"
    managed = [p.relative_to(ROOT / "source").as_posix()
               for p in artwork_paths if (ROOT / "source") in p.parents]
    update_digests(integration, ROOT / "source", managed)
    managed.append(integration.relative_to(ROOT / "source").as_posix())
    changed = update_digests(manifest, ROOT / "source", managed)

    with inventory.open(encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        fields = reader.fieldnames
        rows = list(reader)
    output = io.StringIO(newline="")
    writer = csv.DictWriter(output, fieldnames=fields, delimiter="\t", lineterminator="\n")
    writer.writeheader()
    for row in rows:
        if row["path"] in changed:
            row["sha256"] = changed[row["path"]]
        writer.writerow(row)
    write_text(inventory, output.getvalue())

    checked = [*artwork_paths, integration, manifest, inventory]
    update_digests(ROOT / "release-payload.json", ROOT,
                   [path.relative_to(ROOT).as_posix() for path in checked])


def main():
    icon = BRANDING / "atlasfish.png"
    render(MASTER, icon, 512, 512)
    local_svg = BRANDING / MASTER.name
    shutil.copyfile(MASTER, local_svg)
    artwork_paths = [MASTER, icon, local_svg]
    for size in SIZES:
        destination = BRANDING.parent / f"{size}x{size}" / "atlasfish.png"
        render(MASTER, destination, size, size)
        artwork_paths.append(destination)

    text = wordmark(MASTER)
    for directory in (ARTWORK, BRANDING):
        path = directory / "atlasfish-wordmark.svg"
        write_text(path, text)
        artwork_paths.append(path)
    path = BRANDING / "atlasfish-wordmark.png"
    render(BRANDING / "atlasfish-wordmark.svg", path, 800, 200)
    artwork_paths.append(path)

    preview = ARTWORK / "atlas.webp"
    imagemagick = shutil.which("magick") or "convert"
    subprocess.run([imagemagick, str(icon), "-strip", "-define", "webp:lossless=true",
                    str(preview)], check=True)
    artwork_paths.append(preview)
    refresh_records(artwork_paths)


if __name__ == "__main__":
    main()
