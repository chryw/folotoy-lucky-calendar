#!/usr/bin/env python3
"""Package the exact verified firmware and repository listing materials."""

import hashlib
from pathlib import Path
import re
import zipfile

from archive_firmware import FULL_BIN, verify_archive


def artwork_names(locale: str) -> tuple[str, ...]:
    return tuple(
        f"lucky-calendar-{name}.{locale}.png"
        for name in ("cover", "almanac", "haircut", "fortune")
    )


def listing_copy(readme: Path) -> tuple[str, str]:
    listing = re.search(r"^# ([^\n]+)\n\n(.+?)\n\n", readme.read_text(encoding="utf-8"), re.M | re.S)
    if not listing:
        raise ValueError(f"{readme} must start with an app heading and description paragraph")
    title, description = listing.groups()
    return title.split(" · ", 1)[0], " ".join(description.splitlines())


def main() -> None:
    root = Path(__file__).resolve().parents[1]
    build = root / "build"
    firmware = build / "lucky-calendar-full.bin"
    firmware_bytes = firmware.read_bytes()
    digest = hashlib.sha256(firmware_bytes).hexdigest()
    manifest = verify_archive(build / "firmware" / digest)
    if manifest["files"][FULL_BIN]["sha256"] != digest:
        raise SystemExit("Lucky Calendar firmware does not match its verified archive")

    images = root / "assets" / "images" / "lucky-calendar"
    instructions = root / "docs" / "development" / "release" / "lucky-calendar"
    members = {
        path.name: path.read_bytes()
        for path in (
            instructions / "how-to-play.en.txt",
            instructions / "how-to-play.zh.txt",
        )
    }
    for locale, readme in (("en", "README.md"), ("zh", "README.zh_CN.md")):
        title, description = listing_copy(root / readme)
        members[f"title.{locale}.txt"] = title.encode("utf-8")
        members[f"description.{locale}.txt"] = description.encode("utf-8")
        for name in artwork_names(locale):
            members[name] = (images / name).read_bytes()
    package = build / "lucky-calendar-preview.zip"
    with zipfile.ZipFile(package, "w", compression=zipfile.ZIP_DEFLATED) as bundle:
        bundle.writestr(firmware.name, firmware_bytes)
        for name, content in members.items():
            bundle.writestr(name, content)
    print(f"Preview package: {package} (firmware SHA-256: {digest})")


if __name__ == "__main__":
    main()
