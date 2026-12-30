#!/usr/bin/env python3
"""Update Lucky Calendar on the FoloToy community sites.

Runs on the creator's machine after a local `publisher.py authorize` with the
official grant. China (`cn`, Chinese source) goes first; its success issues the
synced Global (`com`) credential, then the English listing follows. Each site
is previewed, checked, and uploaded once. Credentials never enter this repo.
"""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

from package_lucky_calendar import artwork_names

CN_URL = "https://ai-passport.folotoy.cn"
SOURCE_URL = "https://github.com/chryw/folotoy-lucky-calendar"
COMPATIBILITY = "standard"
PROJECT_IDS = {"cn": 3802, "com": 403}
DEFAULT_PUBLISHER = (
    Path.home() / ".copilot" / "skills" / "folotoy-ai-passport-publisher" / "scripts" / "publisher.py"
)


def submit_args(profile: str, files: Path) -> list[str]:
    def text(name: str) -> str:
        return (files / name).read_text(encoding="utf-8").strip()

    locales = ("zh", "en") if profile == "cn" else ("en",)
    cover, *gallery = artwork_names(locales[0])
    args = [
        "submit", "--profile", profile, "--source-locale", locales[0],
        "--project-id", str(PROJECT_IDS[profile]),
        "--device-compatibility", COMPATIBILITY, "--source-url", SOURCE_URL,
        "--firmware", "lucky-calendar-full.bin", "--cover", cover,
    ]
    for image in gallery:
        args += ["--image", image]
    if profile == "cn":
        args += ["--us-project-id", str(PROJECT_IDS["com"])]
    for lang in locales:
        args += [
            f"--title-{lang}", text(f"title.{lang}.txt"),
            f"--description-{lang}", text(f"description.{lang}.txt"),
            f"--instructions-{lang}-file", f"how-to-play.{lang}.txt",
            f"--changelog-{lang}-file", f"changelog.{lang}.txt",
        ]
    return args


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--package", type=Path, default=Path("build/lucky-calendar-preview.zip"))
    parser.add_argument("--publisher", type=Path, default=DEFAULT_PUBLISHER)
    parser.add_argument("--changelog-zh-file", type=Path, required=True, help="Chinese release notes")
    parser.add_argument("--changelog-en-file", type=Path, required=True, help="English release notes")
    parser.add_argument("--dry-run", action="store_true", help="Preview both sites without uploading")
    opts = parser.parse_args()
    publisher_path = opts.publisher.resolve(strict=True)

    env = {**os.environ, "FOLOTOY_AI_PASSPORT_URL": CN_URL, "PYTHONUTF8": "1"}

    def publisher(args: list[str], cwd: Path) -> dict:
        run = subprocess.run([sys.executable, "-B", str(publisher_path), *args],
                             cwd=cwd, env=env, capture_output=True, encoding="utf-8")
        if run.returncode:
            raise SystemExit(f"publisher {args[0]} failed (exit {run.returncode}); "
                             "check the official publisher and project status before retrying")
        return json.loads(run.stdout)

    with tempfile.TemporaryDirectory(prefix="lucky-calendar-publish-") as temp:
        files = Path(temp)
        with zipfile.ZipFile(opts.package) as package:
            package.extractall(files)
        for lang, path in (("zh", opts.changelog_zh_file), ("en", opts.changelog_en_file)):
            (files / f"changelog.{lang}.txt").write_bytes(path.read_bytes())

        submissions = {}
        for profile, project_id in PROJECT_IDS.items():
            args = submit_args(profile, files)
            preview = publisher(args, files)["preview"]
            if preview.get("projectId") != project_id:
                raise SystemExit(f"{profile}: preview did not target project {project_id}")
            fields = preview["fields"]
            if fields["device_compatibility"] != COMPATIBILITY:
                raise SystemExit(f"{profile}: preview compatibility is {fields['device_compatibility']}")
            print(f"{profile}: preview PASS ({fields['source_locale']}, {COMPATIBILITY})")
            submissions[profile] = args
        if opts.dry_run:
            return 0

        grant = publisher(["profiles"], files)["profiles"].get("cn") or {}
        if (grant.get("scope") != "update_once" or grant.get("projectId") != PROJECT_IDS["cn"]
                or not (grant.get("crossSiteSync") or {}).get("enabled")):
            raise SystemExit(f"Authorize an update for China project {PROJECT_IDS['cn']} with overseas sync")

        for profile, args in submissions.items():
            result = publisher([*args, "--auto"], files)
            print(f"{profile}: project {result['projectId']}, revision {result['revisionId']}, "
                  f"status {result['status']}")
            if profile == "cn":
                sync = result.get("crossSiteSync") or {}
                if (not sync.get("ok") or sync.get("scope") != "update_once"
                        or sync.get("projectId") != PROJECT_IDS["com"]):
                    raise SystemExit("China update submitted, but the Global update grant was not confirmed. "
                                     "Check projects before retrying; no Global upload was sent.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
