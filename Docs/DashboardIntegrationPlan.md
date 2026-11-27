# Manual dashboard upload implementation plan

## Agreed behavior

Uploads start only from **Upload Statistics** on the title menu. Windows x64 is the initial integrated-upload platform. Python calculations run in GitHub Actions; GitHub Pages serves generated files. Connection settings live in Preferences.ini, with a Windows Credential Manager reference instead of a plaintext token. Explicitly select one profile. Upload only dashboard statistics, metadata and small banner copies. Store data separately from code on `dashboard-data`; preserve existing history and per-play identities.

## Checkpoints

1. Record this plan and progress before implementation.
2. Define a versioned, allowlisted export; implement dashboard ingestion, duplicate handling, migration checks, tests and a Pages workflow.
3. Add game preferences, a persistent local upload snapshot, native Windows HTTPS/credential support and resumable batch publication. The main thread owns live profile access; workers own immutable export files and network operations.
4. Add a title-menu upload/status screen with progress, cancellation, retry, setup guidance and distinct accepted/published states. Develop Chiikawa-specific presentation on its feature branch and promote only completed runtime files.
5. Test the complete export/import contract, historic-data preservation, duplicate/retry/offline/auth failures and banner persistence. Build Windows x64 and document installation/setup. Commit completed checkpoints.

## Data and publication rules

- Preserve existing Upload score GUIDs; legacy identities are deterministic. Cumulative profile totals replace prior snapshots and are never added repeatedly.
- Filter uploads to the selected profile. Score recording, rate changes and replay eligibility keep their existing semantics.
- Remote commits update the data branch without force-pushing. A separate repository_dispatch triggers trusted code on the default branch; retry dispatch independently after an accepted upload.
- Validate uploads before building. Compare the first generated site against the existing published baseline; incomplete history must not replace the live site.
- Store banner copies by content hash, reuse unchanged copies and retain historical banners.
- Retain an outbox and report accepted versus published separately. No startup, per-song or session-end network activity.
- Do not switch the live Pages source until a complete baseline passes migration checks. Any unavailable user data or Windows credential setup is reported explicitly.

## Validation

Use importer fixtures for malformed/duplicate/wrong-profile input, repeated imports, cumulative totals, missing historical records and banners. Exercise engine export and uploader state transitions with focused tests and a native UI smoke check. Run the Windows workflow for compilation, package checks and executable startup. Publishing personal source history requires the user's matching local Save data; never substitute test plays for that history.

## First Windows upload follow-up

Accept old calibration entries in cumulative profiles without weakening song-path
or published-history checks. Reproduce the actual uploaded revision, distinguish
omitted legacy logs from missing files, and retain the old site until complete
history passes. Resolve native song metadata through SongID so serialized paths
find the loaded songs and banners. Verify the native export/import locally and
commit with CI skipped; Windows builds remain deferred at the user's request.

## Machine-to-local profile history

The user confirmed sole ownership of all plays and supplied `/tmp/StepMania 5.rar`.
Migrate its play logs directly by assigning each record's PlayerGuid to the named
profile, keeping individual event Guid values and score data unchanged. Retain
the original archive and verify an output archive containing corrected logs.
Validate the corrected history through the existing exporter/importer before
handing it back for local replacement. No new game preference or Windows build
is required for this migration. Keep personal logs and work files untracked.

## Missing dashboard banners

Audit the public dashboard against the supplied Windows game folder, including
Cache/Banner and archived Songs 2 packs. Fix the native cache-directory lookup
and verify recovery when the original image is absent. Prepare a separate,
reviewable metadata/banner backfill from exact song matches, preserving play
records and existing published images. Keep missing media distinguishable from
lookup failures. Do not build Windows or start an automatic data upload.


## Automatic artwork discovery during manual uploads

For every manual upload, resolve all previously played installed songs, including
new packs. Capture banner/jacket/background/group paths on the main thread and
prepare small PNGs on the export worker. Preserve existing good artwork and fall
back to jacket, still background, then pack banner when necessary. Report local
artwork coverage and accepted new image counts, keeping per-song diagnostics in
Save/Dashboard/artwork-report.json rather than publishing filesystem paths.
Validate fallback priority, failure handling, cache-only images, idempotence and
the unchanged Python import contract. The user has now approved a new Windows
package containing these improvements and the earlier lookup fixes.

The recheck found declared MP4 banners among the affected tracks. Sample those
with bundled FFmpeg, reuse unchanged thumbnails, and upgrade fallback artwork
as better sources become available. Publish optional pack references separately
so Pages can keep older song images and share one thumbnail across missing
songs. Test a real movie frame, legacy exports, exact pack identity, and an
upgrade from shared to song-specific artwork.
