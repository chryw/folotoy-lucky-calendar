#!/usr/bin/env python3
"""Package the exact verified firmware and repository listing materials."""

import hashlib
import os
from pathlib import Path
import re
import zipfile

from archive_firmware import FULL_BIN, verify_archive

FLASHER = "https://ai-passport.folotoy.cn/tools/web-flasher/"
RELEASE_FOOTER = {
    "en": (
        f"- Flash `lucky-calendar-full.bin` from `0x0` with the [browser flasher]({FLASHER}). "
        "Flashing the merged image may reset stored settings.\n"
        "- To build from source, activate ESP-IDF 5.5.3 and run `./tools/validate.sh --firmware`.\n"
        "- `lucky-calendar-preview.zip` is the Creator Center package. "
        "This release does not update the FoloToy listings by itself."
    ),
    "zh": (
        f"- 用[在线刷机工具]({FLASHER})从 `0x0` 写入 `lucky-calendar-full.bin`。刷入合并镜像可能重置已保存的设置。\n"
        "- 如需自行构建，启用 ESP-IDF 5.5.3 后运行 `./tools/validate.sh --firmware`。\n"
        "- `lucky-calendar-preview.zip` 是创作者中心投稿包；GitHub 发布不会自动更新社区页面。"
    ),
}


def release_notes(path: Path, tag: str | None) -> str:
    """Return the notes body. The first line names the release they were written for."""
    version, _, body = path.read_text(encoding="utf-8").partition("\n")
    body = body.strip()
    if not body:
        raise SystemExit(f"{path} has no release notes under its version line")
    if tag and version.strip() != tag:
        raise SystemExit(f"{path} is for {version.strip()!r}; update it for {tag!r} before tagging")
    return body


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
    tag = os.environ.get("GITHUB_REF_NAME") if os.environ.get("GITHUB_REF_TYPE") == "tag" else None
    github_notes = []
    for locale, readme in (("en", "README.md"), ("zh", "README.zh_CN.md")):
        title, description = listing_copy(root / readme)
        members[f"title.{locale}.txt"] = title.encode("utf-8")
        members[f"description.{locale}.txt"] = description.encode("utf-8")
        notes = release_notes(instructions / f"release-notes.{locale}.txt", tag)
        members[f"changelog.{locale}.txt"] = notes.encode("utf-8")
        github_notes.append(f"{notes}\n\n{RELEASE_FOOTER[locale]}")
        for name in artwork_names(locale):
            members[name] = (images / name).read_bytes()
    (build / "release-notes.md").write_text("\n\n".join(github_notes) + "\n", encoding="utf-8")
    package = build / "lucky-calendar-preview.zip"
    with zipfile.ZipFile(package, "w", compression=zipfile.ZIP_DEFLATED) as bundle:
        bundle.writestr(firmware.name, firmware_bytes)
        for name, content in members.items():
            bundle.writestr(name, content)
    print(f"Preview package: {package} (firmware SHA-256: {digest})")
    print(f"Release notes: {'checked for ' + tag if tag else 'not a tag build; version line not checked'}")


if __name__ == "__main__":
    main()
