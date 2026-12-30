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

    def run_publish(self, *, profile, receipt=None, code="", dry_run=False, flags=(), synced_id=403):
        """Run main() against a fake publisher; return (previews, uploads, authorized codes, exited)."""
        package = self.files / "preview.zip"
        with ZipFile(package, "w") as archive:
            for path in self.files.glob("*.txt"):
                archive.write(path, path.name)
        argv = ["publish_lucky_calendar.py", "--package", str(package), "--publisher", __file__, *flags]
        state = {"profile": profile, "receipt": receipt}
        previews, uploads, codes = [], [], []

        def publisher(command, input=None, **_):
            if "profiles" in command:
                result = {"profiles": {"cn": state["profile"]}}
            elif "projects" in command:
                result = {"submissionResult": state["receipt"]}
            elif "authorize" in command:
                codes.append(input.strip())
                state["profile"] = {"valid": True, "scope": "update_once", "projectId": 3802,
                                    "crossSiteSync": {"enabled": True}}
                result = {"ok": True}
            elif "--auto" in command:
                uploads.append(self.value(command, "--profile"))
                result = {"projectId": 3802, "revisionId": 1, "status": "pending",
                          "crossSiteSync": {"ok": True, "scope": "update_once", "projectId": synced_id}}
            else:
                previews.append((self.value(command, "--profile"),
                                 self.value(command, f"--changelog-{self.value(command, '--source-locale')}-file")))
                result = {"preview": {
                    "projectId": int(self.value(command, "--project-id")),
                    "fields": {"device_compatibility": "standard",
                               "source_locale": self.value(command, "--source-locale")},
                }}
            return subprocess.CompletedProcess(command, 0, stdout=json.dumps(result))

        with patch.object(sys, "argv", argv + (["--dry-run"] if dry_run else [])), \
                patch.object(subprocess, "run", side_effect=publisher), \
                patch.object(sys, "stdin", StringIO(code)), redirect_stdout(StringIO()):
            try:
                main()
                exited = False
            except SystemExit:
                exited = True
        return previews, uploads, codes, exited

    def test_upload_requires_matching_update_and_synced_global_grant(self):
        for lang in ("zh", "en"):
            (self.files / f"changelog.{lang}.txt").write_text("notes\n", encoding="utf-8")
        good = {"valid": True, "scope": "update_once", "projectId": 3802, "crossSiteSync": {"enabled": True}}
        for name, kwargs, uploads, exited in (
            ("other project", {"profile": {**good, "projectId": 10}}, [], True),
            ("create grant", {"profile": {**good, "scope": "create_once"}}, [], True),
            ("used grant", {"profile": good, "receipt": {"revisionId": 9}}, [], True),
            ("unsynced global", {"profile": good, "synced_id": 404}, ["cn"], True),
            ("ready grant", {"profile": good}, ["cn", "com"], False),
            ("dry run", {"profile": {}, "dry_run": True}, [], False),
        ):
            with self.subTest(name):
                result = self.run_publish(**kwargs)
                self.assertEqual([p for p, _ in result[0]], ["cn", "com"])
                self.assertEqual((result[1], result[3]), (uploads, exited))

    def test_packaged_notes_and_pasted_prompt_complete_a_release(self):
        for lang in ("zh", "en"):
            (self.files / f"changelog.{lang}.txt").write_text(f"notes-{lang}\n", encoding="utf-8")
        previews, uploads, codes, exited = self.run_publish(
            profile={}, code="I authorize ONE revision. Authorization code: fapc_abc-123 Immediately...\n")
        self.assertFalse(exited)
        self.assertEqual(codes, ["fapc_abc-123"])
        self.assertEqual(previews, [("cn", "changelog.zh.txt"), ("com", "changelog.en.txt")])
        self.assertEqual(uploads, ["cn", "com"])

    def test_missing_notes_or_code_uploads_nothing(self):
        self.assertTrue(self.run_publish(profile={})[3])  # no packaged notes
        for lang in ("zh", "en"):
            (self.files / f"changelog.{lang}.txt").write_text("notes\n", encoding="utf-8")
        previews, uploads, codes, exited = self.run_publish(profile={}, code="\n")
        self.assertEqual((uploads, codes, exited), ([], [], True))


class ReleaseNotesTest(unittest.TestCase):
    def test_tag_builds_require_notes_written_for_that_tag(self):
        from package_lucky_calendar import release_notes
        with tempfile.TemporaryDirectory() as temp:
            notes = Path(temp) / "release-notes.en.txt"
            notes.write_text("v1.0.0-app\nNew seal.\n", encoding="utf-8")
            self.assertEqual(release_notes(notes, None), "New seal.")
            self.assertEqual(release_notes(notes, "v1.0.0-app"), "New seal.")
            with self.assertRaises(SystemExit):
                release_notes(notes, "v1.1.0-app")
            notes.write_text("v1.1.0-app\n\n", encoding="utf-8")
            with self.assertRaises(SystemExit):
                release_notes(notes, "v1.1.0-app")


if __name__ == "__main__":
    unittest.main()
