#!/usr/bin/env python3
"""Test the scoped community update workflow without making network calls."""

from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from publish_lucky_calendar import main, submit_args  # noqa: E402


class SubmitArgsTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.files = Path(self.temp.name)
        for lang in ("zh", "en"):
            for field in ("title", "description"):
                (self.files / f"{field}.{lang}.txt").write_text(f"{field}-{lang}\n", encoding="utf-8")

    def tearDown(self):
        self.temp.cleanup()

    def value(self, args, flag):
        return args[args.index(flag) + 1]

    def test_china_update_sends_both_locales_and_links_global_project(self):
        args = submit_args("cn", self.files)
        self.assertEqual(self.value(args, "--source-locale"), "zh")
        self.assertEqual(self.value(args, "--project-id"), "3802")
        self.assertEqual(self.value(args, "--us-project-id"), "403")
        self.assertEqual(self.value(args, "--title-zh"), "title-zh")
        self.assertEqual(self.value(args, "--instructions-en-file"), "how-to-play.en.txt")
        self.assertEqual(self.value(args, "--changelog-zh-file"), "changelog.zh.txt")

    def test_global_sends_english_only(self):
        args = submit_args("com", self.files)
        self.assertEqual(self.value(args, "--project-id"), "403")
        self.assertEqual(self.value(args, "--source-locale"), "en")
        self.assertFalse(any(arg.endswith("-zh") or arg.endswith("-zh-file") for arg in args))
        self.assertEqual(self.value(args, "--changelog-en-file"), "changelog.en.txt")

    def test_artwork_is_localized_and_in_gallery_order(self):
        for profile, locale in (("cn", "zh"), ("com", "en")):
            with self.subTest(profile=profile):
                args = submit_args(profile, self.files)
                self.assertEqual(self.value(args, "--cover"), f"lucky-calendar-cover.{locale}.png")
                self.assertEqual(
                    [args[i + 1] for i, arg in enumerate(args) if arg == "--image"],
                    [
                        f"lucky-calendar-almanac.{locale}.png",
                        f"lucky-calendar-haircut.{locale}.png",
                        f"lucky-calendar-fortune.{locale}.png",
                    ],
                )

    def test_upload_requires_matching_update_and_synced_global_grant(self):
        package = self.files / "preview.zip"
        with ZipFile(package, "w") as archive:
            for path in self.files.glob("*.txt"):
                archive.write(path, path.name)
        argv = [
            "publish_lucky_calendar.py", "--package", str(package), "--publisher", __file__,
            "--changelog-zh-file", str(self.files / "description.zh.txt"),
            "--changelog-en-file", str(self.files / "description.en.txt"),
        ]
        for project_id, scope, synced_id, dry_run, expected in (
            (10, "update_once", 403, False, []),
            (3802, "create_once", 403, False, []),
            (3802, "update_once", 404, False, ["cn"]),
            (3802, "update_once", 403, False, ["cn", "com"]),
            (3802, "update_once", 403, True, []),
        ):
            with self.subTest(project_id=project_id, scope=scope, synced_id=synced_id, dry_run=dry_run):
                uploads = []
                previews = []

                def publisher(command, **_):
                    if "profiles" in command:
                        self.assertFalse(dry_run)
                        result = {"profiles": {"cn": {"scope": scope, "projectId": project_id,
                                                      "crossSiteSync": {"enabled": True}}}}
                    elif "--auto" in command:
                        uploads.append(self.value(command, "--profile"))
                        result = {"projectId": 3802, "revisionId": 1, "status": "pending",
                                  "crossSiteSync": {"ok": True, "scope": "update_once", "projectId": synced_id}}
                    else:
                        previews.append(self.value(command, "--profile"))
                        result = {"preview": {
                            "projectId": int(self.value(command, "--project-id")),
                            "fields": {"device_compatibility": "standard",
                                       "source_locale": self.value(command, "--source-locale")},
                        }}
                    return subprocess.CompletedProcess(command, 0, stdout=json.dumps(result))

                with patch.object(sys, "argv", argv + (["--dry-run"] if dry_run else [])), \
                        patch.object(subprocess, "run", side_effect=publisher):
                    with redirect_stdout(StringIO()):
                        if dry_run or expected == ["cn", "com"]:
                            self.assertEqual(main(), 0)
                        else:
                            with self.assertRaises(SystemExit):
                                main()
                self.assertEqual(previews, ["cn", "com"])
                self.assertEqual(uploads, expected)


if __name__ == "__main__":
    unittest.main()
