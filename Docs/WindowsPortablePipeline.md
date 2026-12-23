# Windows portable builds and updates

## For players

For a new installation, extract `StepMania-6.0-windows-x64-portable.zip`
from [Releases](https://github.com/chihduo/stepmania/releases). Launch
`StepMania/Program/StepMania.exe`. Keep `Portable.ini` at the top of the
extracted folder. The Windows x64 build and updater are unsigned.

For an existing portable installation, close StepMania and double-click
**Update StepMania.exe** beside `Portable.ini`. If the folder predates the
updater, download **Update-StepMania.exe** once from Releases and put it
there. Either filename works. The updater operates on its own folder even
when started from a shortcut.

1. Review the installed and available builds, number of files to change and
   download size. Choose **Yes** to install. A second prompt appears if
   replacing a file could discard an edit. Choose **No** to cancel.
2. Wait for the success message. The updater shows download progress and
   checks the package before changing the game. Start StepMania normally.
3. To undo the last update, close the game, open the updater and select
   **Restore previous build**. Decline any new update offer first. Restore
   works offline, even after a failed network check. Keep the
   `.stepmania-updater` folder with this installation.

The tool recognizes the original 34.1 and 40.1 executables. Other installations
without `StepMania-build.json` may show **Earlier portable build**. Without a
known baseline the updater asks about differing files and leaves obsolete files
in place. After the first update it records the new baseline automatically.

### What changes

The manifest lists the shipped files under `Program/`, `Scripts/`, `Themes/`,
`BackgroundEffects/`, `Data/Footnotes/` and the file `Data/Defaults.ini`.
The updater writes those files, its build manifest and its own working folder.
It leaves personal files outside that list alone, including `Portable.ini`,
`Save/` (settings, profiles, replays and converted charts), `Songs/`, `Songs 2/`,
`Screenshots/`, `Logs/`, `VideoManager/` and `StepMania-Video-Backups/`.
The full download follows the same rules. Documentation, bundled songs and
other installation extras are available in the full ZIP. The running updater
itself stays in place. To refresh it, close it and replace just that executable
with the standalone release asset.

- A locally edited file stays in place when its upstream version is unchanged.
  If both changed, the updater asks before replacing it. Copy edits you want
  to keep permanently to a safe location first.
- A removed file is deleted only when its current hash matches the previous
  build. A new file at an occupied path is checked for conflicts.
- A failed install rolls back. After an interruption, run the updater again
  before playing. It checks for a pending operation before accessing GitHub.
  Restore stops if it would overwrite a later edit or a backup fails validation.
  Keep copies of your own files separately. The next successful update replaces
  the single restore point.

## Publishing an update

In [Windows portable build and test](https://github.com/chihduo/stepmania/actions/workflows/ci.yml),
choose **Run workflow** on **main**, check **Publish this main build as the
latest Windows update**, then run it. The equivalent maintainer command is

```sh
gh workflow run ci.yml --repo chihduo/stepmania --ref main -f publish=true
```

Only this manual dispatch on the fork's `main` branch enables the release job.
Pushes, pull requests and unchecked runs produce a 30-day test artifact named
`StepMania-windows-x64-<run>.<attempt>`. They do not offer a new update to
players. Until the first release, the updater reports that no Windows release
has been published.

The Windows build job has read-only repository permissions. After its tests
pass, the publishing job verifies the artifact, commit, version and checksum,
uploads all assets to a draft and publishes it as `windows-<run>.<attempt>`.
Each release contains the following assets.

- `StepMania-6.0-windows-x64-portable.zip` and its `.sha256` checksum
- `Update-StepMania.exe` for existing installations
- `StepMania-build.json` with the build number, commit, managed SHA-256
  hashes and differences from the previous release
- `StepMania-from-<previous>.zip` when a previous release exists

The first release uses a full download. Later updates use the smaller patch
when it covers all required files. A player who skipped releases may need
the full ZIP. Neither requires signing into GitHub. The client reads only
the latest published release from `chihduo/stepmania`, checks its tag,
and verifies each downloaded asset against the size and SHA-256 digest from
GitHub's HTTPS API. File hashes are checked again during staging. This model
trusts the repository's release publishers and GitHub. It provides no
independent code signature. Keep the latest release reserved for this format.

## Building and testing

Use Visual Studio 2022 C++ tools, CMake, Git, PowerShell 7 and Go 1.26.x
on Windows x64. Close StepMania before testing. Run from the repository root

```powershell
pwsh -File ci/Invoke-WindowsPortablePipeline.ps1
```

The pipeline configures an x64 Release build with the static C/C++ runtime,
builds the game, installs into a clean staging tree and writes `Portable.ini`.
It checks required files, PE architecture, 6.0 version metadata and video
thumbnail decoding. It runs `StepMania.exe --ExportLuaInformation` with a
60-second timeout, checks the XML and fresh Chiikawa startup log, then removes
the generated state. Only run this smoke test on a disposable staging tree.

The pipeline runs the updater tests, compiles the standalone GUI, packages
and reopens the archives, verifies their runtime files, and writes the full
ZIP checksum. Output goes to `build/windows-x64` and `out/`. Local builds
default to `0.0`. To exercise patch creation locally, set `GITHUB_RUN_NUMBER`
and `GITHUB_RUN_ATTEMPT` to a newer build and pass `-PreviousManifest` with
the path to a previous `StepMania-build.json`. The value `latest` fetches
the previous release from GitHub.

The updater uses only the Go standard library. To run its tests separately

```powershell
Set-Location Utils/Updater
go test -count=1 ./...
```

Tests simulate release downloads, conflicting edits, additions, deletions,
invalid packages, concurrent updates, interrupted installs and offline restore.
Windows also tests the open-game guard using a temporary test executable.
Real graphics, audio, input devices, timing and gameplay still require manual
validation on Windows.

To reproduce the historical upgrade test, use disposable copies of the
Windows 34.1 and 40.1 archives from workflow runs 46564667758 and 49955222787.
Extract them under `34.1/StepMania` and `40.1/StepMania` in an empty test
directory. Set `STEPMANIA_TEST_BUILDS` to that directory. From `Utils/Updater`,
create `pack34` and `pack40` there and run `go run ./cmd/pack` twice. Supply
`-root` with each extracted StepMania directory, `-out` with the corresponding
pack directory, `-build` with the run and attempt, and `-commit` with the full
commit SHA. For 40.1 also supply `-base` with the generated
`pack34/StepMania-build.json`. Run `go test -run TestHistoricalBuild -v`.
