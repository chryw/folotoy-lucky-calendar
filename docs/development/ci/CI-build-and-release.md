<p align="right">
  <a href="CI-build-and-release.zh_CN.md">简体中文</a> · <strong>English</strong>
</p>

# Automated Build and Release

`.github/workflows/build-firmware.yml` builds a downloadable firmware artifact on pushes to `main`, builds and publishes a GitHub Release for pushed tags, and supports manual dispatch. Keep this page synchronized with the workflow.

The build job restores ccache, runs `./tools/validate.sh --firmware` with ESP-IDF 5.5.3 for ESP32-C3, verifies the bootloader, partition table, and application at the offsets generated in `flash_args`, checks the 8 MB Flash arguments and configured partition layout, then uploads `lucky-calendar-full.bin` in the `lucky-calendar-firmware` Actions artifact. The uploaded file is identical to the verified `FoloToy-AI-Passport-full.bin` retained by the build tooling. The repository default places these images at `0x0`, `0x8000`, and `0x10000`; user-defined partition tables may change the application offset. Pushes to the app branch and manual runs publish a downloadable Actions artifact; only a tag run invokes the separate least-privilege GitHub Release job.

All Actions are pinned to full commit SHAs. The build job has `contents: read`; only the tag release job receives `contents: write`.

## Release checklist

1. Write this release's player-facing changes in
   [`release-notes.en.txt`](../release/lucky-calendar/release-notes.en.txt) and
   [`release-notes.zh.txt`](../release/lucky-calendar/release-notes.zh.txt).
   Put the new tag on the first line; describe only this release.
2. Commit, then push a tag from `main`, e.g.
   `git tag v0.2.0-lucky-calendar && git push origin v0.2.0-lucky-calendar`.
   The tag build fails if either notes file names a different tag.
   CI publishes the GitHub Release with the notes, flashing instructions,
   `lucky-calendar-full.bin`, and `lucky-calendar-preview.zip`.
3. Publishing to FoloToy is the one manual step: Creator Center issues the
   single-use update code only to a signed-in session. The tag run's summary
   repeats these steps with the exact command. Open Creator Center, choose
   project 3802, request an update with overseas sync, and copy the prompt.
   Then run
   `python3 -B tools/publish_lucky_calendar.py --tag v0.2.0-lucky-calendar`
   and paste the prompt or its `fapc_` code when asked (input is hidden).
   The script submits China, then Global, with the same notes.

## Community preview

Every build packages `lucky-calendar-preview.zip` alongside the merged image.
To reproduce it locally, run `./tools/validate.sh --firmware` followed by
`python3 -B tools/package_lucky_calendar.py`. The packager matches the firmware
to its verified archive before writing the ZIP. It reads the title and
description from each app README and includes separate quick-start files,
the release notes, and
[localized portrait artwork](../../../assets/README.md#lucky-calendar-listing-artwork).
CI does not authorize or submit to the community.

Published listings: [China 3802](https://ai-passport.folotoy.cn/plays/3802/)
and [Global 403](https://ai-passport.folotoy.com/plays/403/), both `standard`.
The [browser preview](https://apsimulator.folotoy.com/?play=403) runs the latest
approved Global firmware.

The publish script needs the
[official publisher](https://ai-passport.folotoy.cn/skills/folotoy-ai-passport-publisher.zip)
(1.16.0 or later) installed on your machine. It exchanges the one-time code
locally; never put the code, token, or publisher config in CI or the
repository. Before uploading, it previews both sites and checks `standard`
compatibility. It updates the existing listings and never creates a new one.
China gets the Chinese artwork and Global gets the English artwork.

- `--dry-run` previews without a code or upload.
- `--package` publishes a local ZIP instead of a release.
- `--changelog-zh-file` and `--changelog-en-file` override the packaged notes.
- `--publisher` points to a publisher installed elsewhere.

If a response is unclear, run `publisher.py projects --profile cn` and
`--profile com` before retrying. Never create a new project to retry. A
pending update does not replace the public firmware or the browser preview.

## Browser flashing

Open `https://ai-passport.folotoy.cn/tools/web-flasher/`, connect the USB JTAG/serial device, select the release's merged `lucky-calendar-full.bin`, choose a baud rate such as 460800, and write it from `0x0`. The browser performs local writing and verification; it does not upload the firmware file.

For board and flashing details, see [the hardware development guide](../../hardware-design/AI_HARDWARE_DEVELOPMENT_GUIDE.md).

## Release title

When this repository publishes firmware for several different applications from
the same source tree, a bare version number does not tell a user which app a
release is for. Give each tag a name that carries the version and the app, and
make sure the release title shows both.

- **Tag naming convention**: name tags as `v<version>-<app-name>` in
  lowercase-kebab-case, e.g. `v0.1.0-voice-keychain`, `v1.0.0-pocket-pomodoro`.
  The `<app-name>` is the application this release builds (see the
  repository-relative `docs/reference/<username>/<app-name>/` archive naming).
  A tag that only says a version is ambiguous when several apps share the tree.
- **After the release is published, confirm the release title.** The workflow
  sets the title to the tag name, so a correctly-named tag already reads
  `v0.1.0-voice-keychain`. If the tag did not include the app, or the title is
  not obvious at a glance, edit the release (GitHub: `Edit release`; GitLab:
  edit the tag) so the title is `<version> <app-name>`, e.g. `v0.1.0 Voice
  Keychain`. One quick scan of the release list should distinguish which app a
  release is for.
- **Keep title and tag consistent.** Use `<version>-<app-name>` so the app name
  is visible in both the tag list and the release list. Do not rely on a
  human-readable body alone to carry the app name.

## Changelog preparation

Ordinary feature, application, and documentation pull requests leave the paired
changelog files unchanged. Before creating and pushing a release tag, the
release maintainer:

1. Identifies the previous release and reviews the pull requests merged since it,
   together with the authoritative product and application documentation.
2. Collects user-visible features, fixes, compatibility changes, and release-flow
   changes. Internal refactors, CI maintenance, typo fixes, and generated-file
   refreshes are omitted.
3. Updates `docs/CHANGELOG.md` and `docs/CHANGELOG.zh_CN.md` together, places the
   released entries under a `## <tag> - YYYY-MM-DD` heading, and leaves a fresh
   `Unreleased` section before committing the release preparation.

Treat any existing `Unreleased` entries as pending input: verify them against the
merged changes and the target release instead of copying them blindly. This
release-preparation change is the owner of the shared changelog write and must be
part of the commit that is tagged.

## Release notes

A tag-triggered release succeeds only when the merged firmware and its release
notes travel together. Write the notes before tagging, in the two
`release-notes.*.txt` files from the [release checklist](#release-checklist).
Keep them short and user-facing: the features, behaviors, or fixes this release
adds or changes, not a commit log. Derive them from the release-preparation
changelog so the two stay consistent.

The packager appends the shared build and flashing instructions to each
language and writes `release-notes.md`, which becomes the GitHub Release body.
The same notes, without those instructions, go to FoloToy as the update notes.
To build locally, run `./tools/validate.sh --firmware` and flash
`lucky-calendar-full.bin` from `0x0`. `idf.py build` alone performs incremental
compilation; it does not create or verify the merged full image.

## Related documents

- Firmware publishing to the community: [publish-to-community.md](../release/publish-to-community.md)
- Post-release follow-up: [project-completion.md](../release/project-completion.md)
