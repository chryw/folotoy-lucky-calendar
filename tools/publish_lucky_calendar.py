#!/usr/bin/env python3
"""Update Lucky Calendar on the FoloToy community sites.

Run on the creator's machine after a GitHub release:
`python3 -B tools/publish_lucky_calendar.py --tag <release tag>`. It downloads that
release's preview package, asks for the one-time Creator Center update code when
no matching grant is saved, and submits China (`cn`, Chinese source) first. Its
success issues the synced Global (`com`) credential; the English listing follows.
Each site is previewed, checked, and uploaded once. Credentials never enter this repo.
"""

import argparse
from getpass import getpass
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import urllib.request
import zipfile

from package_lucky_calendar import artwork_names

CN_URL = "https://ai-passport.folotoy.cn"
SOURCE_URL = "https://github.com/chryw/folotoy-lucky-calendar"
RELEASE_ZIP = SOURCE_URL + "/releases/download/{tag}/lucky-calendar-preview.zip"
PUBLISHER_ZIP = CN_URL + "/skills/folotoy-ai-passport-publisher.zip"
COMPATIBILITY = "standard"
PROJECT_IDS = {"cn": 3802, "com": 403}
DEFAULT_PUBLISHER = (
    Path.home() / ".copilot" / "skills" / "folotoy-ai-passport-publisher" / "scripts" / "publisher.py"
)
GRANT_HELP = (
    f"Open Creator Center ({CN_URL}/account/), choose 黄历 (project {PROJECT_IDS['cn']}), "
    "request an update with overseas sync, and copy the authorization code."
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
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--tag", help="Publish this GitHub release's preview package, e.g. v0.2.0-lucky-calendar")
    source.add_argument("--package", type=Path, help="Local preview ZIP (default: build/lucky-calendar-preview.zip)")
    parser.add_argument("--publisher", type=Path, default=DEFAULT_PUBLISHER)
    parser.add_argument("--changelog-zh-file", type=Path, help="Override the packaged Chinese release notes")
    parser.add_argument("--changelog-en-file", type=Path, help="Override the packaged English release notes")
    parser.add_argument("--dry-run", action="store_true", help="Preview both sites without uploading")
    opts = parser.parse_args()
    if not opts.publisher.is_file():
        raise SystemExit(f"Install the official publisher skill (1.16.0+) from {PUBLISHER_ZIP}, "
                         "or pass --publisher")
    publisher_path = opts.publisher.resolve()

    env = {**os.environ, "FOLOTOY_AI_PASSPORT_URL": CN_URL, "PYTHONUTF8": "1"}

    def publisher(args: list[str], cwd: Path, stdin: str | None = None) -> dict:
        run = subprocess.run([sys.executable, "-B", str(publisher_path), *args], input=stdin,
                             cwd=cwd, env=env, capture_output=True, encoding="utf-8")
        if run.returncode:
            raise SystemExit(f"publisher {args[0]} failed (exit {run.returncode}); "
                             "check the official publisher and project status before retrying")
        return json.loads(run.stdout)

    def grant_ready(files: Path) -> bool:
        grant = publisher(["profiles"], files)["profiles"].get("cn") or {}
        if (not grant.get("valid") or grant.get("scope") != "update_once"
                or grant.get("projectId") != PROJECT_IDS["cn"]
                or not (grant.get("crossSiteSync") or {}).get("enabled")):
            return False
        # A one-time grant that already produced a revision cannot submit again.
        return not publisher(["projects", "--profile", "cn"], files).get("submissionResult")

    with tempfile.TemporaryDirectory(prefix="lucky-calendar-publish-") as temp:
        files = Path(temp)
        package = opts.package or Path("build/lucky-calendar-preview.zip")
        if opts.tag:
            package = files / "preview.zip"
            print(f"Downloading the {opts.tag} preview package")
            urllib.request.urlretrieve(RELEASE_ZIP.format(tag=opts.tag), package)
        with zipfile.ZipFile(package) as bundle:
            bundle.extractall(files)
        for lang, path in (("zh", opts.changelog_zh_file), ("en", opts.changelog_en_file)):
            notes = files / f"changelog.{lang}.txt"
            if path:
                notes.write_bytes(path.read_bytes())
            if not notes.is_file() or not notes.read_text(encoding="utf-8").strip():
                raise SystemExit(f"Missing {lang} release notes; rebuild the package or pass --changelog-{lang}-file")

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

        if not grant_ready(files):
            print(GRANT_HELP)
            pasted = getpass("Paste the code or the whole copied prompt (hidden): ") \
                if sys.stdin.isatty() else sys.stdin.readline()
            code = re.search(r"fapc_[\w-]+", pasted)
            if not code:
                raise SystemExit("No FoloToy authorization code (fapc_...) was provided; nothing uploaded")
            publisher(["authorize", "--code-stdin", "--profile", "cn"], files, stdin=code.group() + "\n")
            if not grant_ready(files):
                raise SystemExit(f"That code is not an unused update grant for China project "
                                 f"{PROJECT_IDS['cn']} with overseas sync; nothing uploaded")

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
