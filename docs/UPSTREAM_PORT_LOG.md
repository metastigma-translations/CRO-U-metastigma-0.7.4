# Upstream integration log

**Status:** in progress. This file is the durable handoff for the upstream port. Update it in every integration batch and after every verification run.

## Repositories and pinned refs

- Fork: `metastigma-translations/CRO-U-metastigma-0.7.4`
- Fork target branch: `main`
- Upstream: `DuIslingr/CRO-U`
- Upstream integration branch: `platforms` (not upstream `main`: `main` is behind this branch)
- Snapshot date: 2027-01-01
- Fork `main` before this work: `bcaa15f01b3c34113c6c35ee028d1f7d74d9e7c0`
- Upstream `platforms` at snapshot: `1f4a99c0bd62eb55d07ea4b962ac74354bc650cd` (v0.8.2)
- Common ancestor used for file-ownership checks: `65e252c3e7dfce528b220d62ec22689b8d60e091`
- Comparison at snapshot: 119 upstream-only commits and 616 fork-only commits from the common ancestor. The trees have substantial independent work; a wholesale merge is not the plan.

## Non-negotiable preservation rules

1. Never reset, rebase, force-push, or replace the fork's `main` as part of this port.
2. Work on a dedicated integration branch. Bring changes to `main` only through a reviewed pull request.
3. Before replacing any file with its upstream version, compare its fork blob SHA with the common-ancestor blob SHA. Whole-file replacement is permitted only when they are identical and its relevant headers/dependencies are also unchanged.
4. Any file changed on both sides is protected. Do not copy upstream's whole file over it. Later integration must be by reviewed, minimal hunks with fork behavior explicitly preserved and tested.
5. Keep fork-only features and assets: external music replacements and their decoders, HD art/text/menu additions, font and glyph changes, renderer/Vulkan performance work, translation content, and the fork's investigation documents.
6. If a change depends on a protected/modified file, defer it until that dependency can be adapted safely. A green build does not waive these rules.

## Existing upstream work already integrated

The old integration branch `upstream/platforms-2026-11-24` was merged as PR #5 on 2026-11-24 (merge commit `368f0de99706bd51aade342f7af04f99bd518c9a`). PR #5 selectively integrated:
- Voice Volume sample playback on keyboard/controller gauge steps and its self-test.
- Vita Scenarios masks and their placement behind TIME/OZ digits.
- `--new-game` routing through the normal title/new-save flow.
- Viewer-only diagnostic window titles.
- UI catalog/reference maintenance associated with those changes.

PR #5 explicitly deferred upstream Quit-confirmation and iOS-only changes because the fork's title/menu rendering needed separate treatment. Do not re-port PR #5.

## Current batch: Stage 1 — isolated core/resource parser hardening

Working branch: `sync/upstream-v0.8.2-stage1-safe`

The following files were checked against the common ancestor. For every listed file the fork blob SHA matched the common-ancestor blob SHA before integration. Their relevant headers were also checked unchanged in the fork. These are therefore eligible for a controlled upstream file update:

- `engine/src/core/text.cpp`
- `engine/src/core/lzw.cpp`
- `engine/src/crypto/crypto.cpp`
- `engine/src/assets/collision.cpp`
- `engine/src/assets/event.cpp`
- `engine/src/assets/gxt.cpp`
- `engine/src/assets/obb.cpp`
- `engine/src/assets/psarc.cpp`
- `engine/src/assets/vita_pfs.cpp`
- `engine/tools/vita_pfs_test.cpp`

The intent of this batch is the upstream's narrow input/bounds/format hardening in low-level parsers plus the Vita PFS test update. No fork-modified feature file is in this list.

### Explicitly deferred from this area

- `engine/src/assets/battle_data.cpp`: depends on `engine/src/assets/battle_data.hpp`, which is fork-modified; do not replace until adapted against the fork's header.
- `engine/src/assets/texture.cpp`: depends on `engine/src/assets/texture.hpp`, which is fork-modified for the fork's texture/HD work; do not replace until adapted.
- `engine/src/assets/gltf_model.cpp` and rendering/font/UI files: defer for separate graphics/HD review.
- Game/app files, audio/music, platform setup/import, language catalogs, and CI/build changes: separate batches with explicit dependency review.

### Batch 2 — isolated game/save logic hardening

The following four implementation files were checked against the common ancestor. Their fork blob SHAs matched the common-ancestor versions before import. Their directly included project headers were also checked and matched the common ancestor:

- `engine/src/game/event_vm.cpp`
- `engine/src/game/field_walker.cpp`
- `engine/src/game/genes.cpp`
- `engine/src/game/save.cpp`

Included dependency headers checked unchanged: `event_vm.hpp`, `field_walker.hpp`, `genes.hpp`, `party.hpp`, `shop.hpp`, `stage_tables.hpp`, `save.hpp`, and `platform/atomic_file.hpp`.

What this batch covers:
- Stop malformed/truncated event expressions from recursing after a failed read; enforce 32-bit game arithmetic behavior, validate Gosub depth/frame bounds, clear completed loop counts, and refuse partial warp operands.
- Correct polygon-inside testing and recalculate floor height after collision pushback.
- Saturate Ohm growth instead of overflowing on damaged save values.
- Validate party records individually; clamp parsed save values and bag counts; restore missing starting gene plates from the save's own scenario rather than scenario 0.

Deliberately excluded:
- `engine/src/game/battle_rules.cpp`: although unchanged in the fork, it depends on fork-modified `engine/src/assets/battle_data.hpp`. It must be adapted and compiled against the fork's extended header, not wholesale replaced.
- App/menu files calling these routines remain unchanged; no app/UI/HD/audio files were modified in this batch.

Commit: `ea915321e9a18210a2f0e52ee6883606e7d3cd78`.

### Batch 8a — Vita/iOS save import core and matching Python safety protocol

Imported:
- `engine/src/platform/vita_import.hpp`
- `tools/import_vita_save.py`
- `tools/test_import_vita_save.py`

Pre-import checks:
- All three files were unchanged in the fork relative to the common ancestor.
- The C++ importer remains header-only and uses dependencies already present in the fork: standard filesystem/OS locking APIs and zlib.
- The existing UI `Session::prepareFolder()` still calls `prepare(path, game)`; the upstream `prepare()` now detects iOS save folder layouts in addition to Vita exports. This enables folder-based iOS save import even before the separate UI label/archive-picker batch.
- Python converter and tests were updated together so they share the native installer's lock, pending/done marker and recovery protocol. This avoids leaving the native and Python import paths with incompatible concurrent-write behavior.
- `vita_import_ui.hpp`, `menus.cpp`, UI catalogs, archive modules and CMake are deliberately not changed in this batch.
- Commit: `d13185f90f256a7ad59e96623aeb2a3e07ee92d8`.

### Batch 7 — MCT/PVRTC decoder fix

- Imported only `engine/src/assets/texture.cpp`.
- The source file was unchanged in the fork relative to the common ancestor before import.
- Preserved the fork-modified `texture.hpp` exactly. The source still uses the shared `Image` member names and does not rely on aggregate initialization of the expanded HD/BC image struct.
- Corrected PVRTC1 translucent alpha expansion (three encoded bits expanded with a low zero bit, matching the reference decoder) and rejects non-power-of-two PVRTC dimensions before block/twiddle access.
- This is a source decoder fix; the fork's HD DDS/BC1/BC3 implementation in `texture.hpp` and `hd_texture.cpp` was not replaced.
- Commit: `99e240fde94c62dbd488cb5b0d429da0fb4e7114`.

### Batch 6 — original audio decoders and sound playback

Imported:
- `engine/src/audio/at9.cpp`
- `engine/src/audio/scream.cpp`
- `engine/src/audio/sound.cpp`
- `engine/src/audio/sound.hpp`

All four files were unchanged in the fork relative to the common ancestor before import; their own include dependencies `at9.hpp`, `scream.hpp`, and `sound.hpp` were checked unchanged before the source updates (the included headers' public signatures remain compatible).
- ATRAC9 decoder reserve size is capped by the actual superframe capacity, and negative sample counts are refused.
- HE-VAG sound bank parsing now checks offsets without integer wrap, deduplicates repeated waves, and applies a bounded PCM memory budget.
- CAF parsing rejects invalid sample rates and bounds chunk lengths; reinitialising sound shuts down the old bank/voices first; failed CAF samples remain silent in their slot.
- Updating volume mid-fade preserves the fade envelope; Vita voice clip count follows the Vita voice table when present.
- The external music feature was not modified: `music.cpp`, `music.hpp`, and `external_music.*` remain untouched.
- Commit: `37e87f145fa7f9cf1663b32270b15acc2eb28d6e`.

### Batch 5 — GLTF/GLB HD-model importer/exporter hardening

- Imported only `engine/src/assets/gltf_model.cpp`.
- The source file was unchanged in the fork relative to the common ancestor before import.
- Dependency review:
  - `gltf_model.hpp` and `model.hpp` are unchanged in the fork.
  - `texture.hpp` is fork-modified for HD image formats and native BC1/BC3 upload. Its existing image fields remain present; this source creates `Image` objects by default construction and assigns named fields, so no fork-added fields are replaced or positional initializers are changed.
  - `scene/pose.hpp` is fork-modified for animation blending/loop support. Existing functions used by this source keep compatible signatures through default arguments; the fork's `MotionBlend` additions remain untouched.
  - `platform/atomic_file.hpp` was already integrated in Batch 3 and supplies the atomic export write used by this upstream source.
- The GLTF source now checks buffer-view/accessor bounds, rejects unsupported sparse accessors and cyclic node hierarchies, limits animation export samples, preserves multiple skeleton roots, checks image buffer ranges, and writes GLB exports through atomic replacement.
- Deliberately did not touch `model.cpp`, `hd_texture.cpp`, `texture.hpp`, `pose.cpp`, or `pose.hpp`.
- Commit: `fabd2982e57e13d9cd26652636e74aa139532096`.

### Batch 4 — battle rules and battle data

Imported:
- `engine/src/assets/battle_data.cpp`
- `engine/src/game/battle_rules.cpp`
- `engine/src/game/battle_rules.hpp`

Pre-import checks:
- All three files had identical fork/common-ancestor blob SHAs.
- `battle_rules.hpp` and its dependencies were unchanged in the fork.
- `battle_data.hpp` is intentionally fork-modified and was NOT replaced. Its fork additions are helper methods for attack approach, one-shot animation hold and camera interpolation; the existing data members/layout used by these source files remain intact. The upstream implementation source continues to compile against that extended header in principle; CI must verify this.
- `isPlate(item)` used by the upstream battle rule is declared in the unchanged fork `game/genes.hpp`.
- Fork-specific battle animation test files were not replaced.

Gameplay fixes included:
- Count all valid gene plates through item 504.
- Guard against negative/invalid enemy action-class bit shifts.
- Remove queued repeated actions when the first use is cancelled for insufficient MP or a missing item.
- Restrict Infinite HP cheat behavior to party members, not enemies.
- Permit revive calculations in story fights where the Break blocks ordinary healing, while only marking actual revives.
- Preserve stolen Oz without applying the double-Oz bonus to recovered money.
- Clear member statuses/element/guard state after a round-end knockout.
- Refuse invalid enemy counter actions instead of constructing a fallback with an invalid actor.

Commit: `82df5db6c9f4a129b0910bdf9b22bcffd90abefb`.

### Batch 3 — atomic save staging path and test

- `engine/src/platform/atomic_file.hpp`: converts the filesystem UTF-8 path bytes explicitly to `std::string`, avoiding the C++20 `std::u8string` type mismatch.
- `engine/tools/atomic_file_test.cpp`: verifies an intentionally empty save file actually exists; reading a missing file as an empty string is no longer sufficient for the assertion.
- Both files were checked unchanged in the fork relative to the common ancestor before import.
- The existing fork CMake configuration already contains the `atomic-file-tests` target, so no CMake file was modified.
- Commit: `e7348593acc1ad3dd41933ec9f2a9ee0285f4d1a`.

### Batch 1 progress

- [x] Created this integration branch from the pinned fork `main` baseline.
- [x] Verified the fork/common-ancestor blob identity for the ten candidate files and their relevant headers.
- [x] Apply the ten upstream files in one reviewable commit: `07698ca37f21073c6f9a3f8fdc2fb98ad30c9556`.
- [x] Verify the branch diff against fork main: exactly these ten code/test files plus this log; 11 changed paths total. No other paths changed.
- [x] Re-fetch all ten files by the integration commit SHA and verify each blob SHA matches the fetched upstream `platforms` file exactly.
- [ ] Run/check GitHub Actions and available targeted tests for the current branch head.
- [ ] Record commit SHA, exact test results, and any failures here.
- [x] Opened draft PR #26: https://github.com/metastigma-translations/CRO-U-metastigma-0.7.4/pull/26 (not merged).
- [ ] Inspect all CI jobs before treating Stages 1–3 as complete.

### CI state at handoff
- Initial workflow run: `53058805450`, triggered for the earlier journal commit `c904928c258a9bbb1628fbb1af65de1e4114755a`.
- At last inspection it had begun several jobs (Android build, MSVC/configure and Linux package preparation); no final result was available.
- Batch 2 advanced the branch to `ea915321e9a18210a2f0e52ee6883606e7d3cd78`; Batch 3 to `e7348593acc1ad3dd41933ec9f2a9ee0285f4d1a`; Batch 4 to `82df5db6c9f4a129b0910bdf9b22bcffd90abefb`; Batch 5 to `fabd2982e57e13d9cd26652636e74aa139532096`; Batch 6 to `37e87f145fa7f9cf1663b32270b15acc2eb28d6e`; Batch 7 to `99e240fde94c62dbd488cb5b0d429da0fb4e7114`; Batch 8a to `d13185f90f256a7ad59e96623aeb2a3e07ee92d8`.
- CI is pending, not a pass. Inspect Actions runs for the latest head before calling any batch verified.

### Commit details
- Journal commit: `ed6c564959ba7cd1344f42afd5459686b29a07f8`.
- Parser-hardening commit: `07698ca37f21073c6f9a3f8fdc2fb98ad30c9556`.
- The diff has no changes outside the ten explicitly approved paths and `docs/UPSTREAM_PORT_LOG.md`.
- GitHub Actions has not yet reported a run for this branch. No compile, unit-test, CI, or runtime pass is claimed.

## Future batch ledger

| Batch | Scope | Status |
|---|---|---|
| 1 | Isolated core/resource parser hardening + Vita PFS test | Ported; CI pending |
| 2 | Save/gameplay logic hardening | Ported; CI pending |
| 3 | Atomic save staging path portability + focused test | Ported; CI pending |
| 4 | Battle rules and battle data | Ported; CI pending; fork header preserved |
| 5 | GLTF/GLB HD-model importer/exporter hardening | Ported; CI pending; fork model/texture/pose files preserved |
| 6 | Original audio decoders and sound effects | Ported; CI pending; external music preserved |
| 7 | Original MCT/PVRTC texture decoding safety | Ported; CI pending; HD texture header preserved |
| 8a | Vita/iOS save import core + Python converter safety protocol | Ported; CI pending |
| 8b | Archive picking, Android file picker, import UI and catalogs | Ported; CI pending; fork-specific UI retained |
| 9a | Portable/profile paths and path discovery API | Ported; fork HD/font paths preserved |
| 9b | Setup/install code and per-folder/shared Vita locks | Ported; main startup integrated narrowly |
| 9c | Shared Vita recovery regression test | Added; CI pending; CMake adapted to fork crcore |
| 10a | Diagnostic tools, crtool, gettext checker and analysis scripts | Ported; CI pending |
| 10b | EVT/MCA/LZW/MCT tools and Android/Vita utilities | Ported; CI pending |
| 11a | SDL 3.5.0 on every platform and Android version/SDK | Ported; CMake/Gradle/workflow narrow edits |
| 11b | RecompLauncher prepare/game integration | Ported; narrow main.cpp changes |
| 11c | RecompLauncher JSON and desktop release packaging | Ported; validated JSON and names |
| 12a | Ghidra analysis scripts and Windows cross-toolchain guidance | Ported; all files unchanged in fork before replacement |
| 12b | HD texture processing tool | Ported; outputs/assets not regenerated |
| 13a | OpenType cmap glyph delta and Android font test bounds | Ported; user font renderer untouched |
| 13b | Glyph outline / text rendering | Already implemented in fork: optimized CPU + Vulkan compute + CTest; upstream code not copied |
| 14a | FSR 4 SDK files in Linux/Windows archives and license metadata | Ported; workflow/script checks pending |
| 14b | Vita/iOS save documentation | Ported; README save section narrowly updated |
| 14c | Portable profile documentation | Ported; README profile section narrowly updated |
| 15a | CAF/AAC/Vita/Ogg music stream safety + CAF parser regression test | Adapted in fork-modified music.cpp; external music preserved; CI pending |
| 15b | External music codec/features follow-ups | Protected; manual review only, no whole-file replacement |
| 15c | Remaining low-conflict gameplay safety hunks | Ported; Linux/Windows/Android/iOS compile and desktop CTest pass; macOS cancelled |
| 15d | Field warp cuts, Toughness duplicate-tap guard, no-player script clock | Ported; CI pending |
| 15e | Loop-aware quaternion animation sampling + malformed skin index guard | Ported; CI pending |
| 15f | Self-test settings sandbox + remaining explore bounds guards | Ported; CI pending |
| 15g | Battle Defend preview, item command availability and transactional stage change | Ported; CI pending |
| 15h | Capture CLI input/event validation and settle-frame write failures | Ported; CI run 53135678404 pending |
| 15i | MCM model parser bounds and index-run limits | Ported; CI pending |
| 15j | DDS row-pitch handling and atomic HD image exports | Ported; CI pending |
| 16 | Final build, packaging and runtime regression | Not started; after all source batches |

### Batch 8b — archive picking, iOS/Vita user-facing flow and catalogs

Code/import commit: `ede3f2ee4efa48c4cd7bc0e5296234fbff52a7d9`
Catalog additions commit: `417f362ad48bd54ad6195ce9431c81e68c70c16f`
C++ newline-literal correction: `5b5d35182ce15abb3cc44ced49adbaa76e17671e`
Obsolete label cleanup commit: `37cb206eb7dc3dc3910c1e1d6bcb582c53843b7f`

Imported / changed:
- Added `engine/src/platform/vita_import_archive.cpp` and `.hpp` for archive-backed imports.
- Updated `engine/src/platform/vita_import_ui.hpp` to accept folder imports on desktop and `.zip/.7z/.rar` archive picks on Android; archive unpacking is staged under the profile path.
- Updated `engine/tools/vita_import_test.cpp` with iOS-save and interrupted-import recovery cases.
- Updated `engine/src/platform/ui_text.cpp` so out-of-range placeholder indexes in translations remain literal rather than throwing during message formatting.
- Modified only the necessary hunks in the fork-modified `engine/CMakeLists.txt`: register the new archive source and link the archive library to the importer test when available.
- Modified only the necessary save-import hunks in the fork-modified `engine/src/app/scene_fx.cpp`: expose the combined Vita/iOS option, Android archive hint/picker text, and retain the result screen with an error if stale `data.dat` cannot be removed after import. A double-escaped newline in that error message was caught during review and corrected in commit `5b5d351`.
- Updated the nine existing gettext catalogs: `template.pot`, `ru.po`, `de.po`, `es.po`, `fr.po`, `ja.po`, `ko.po`, `zh-Hans.po`, `zh-Hant.po`. Seven keys were added with upstream translations; only three obsolete Vita-only labels were removed (`Import Vita Saves` and its two old Vita-specific help strings). No user-added Russian wording or any other old translation entries were replaced.

Pre-check / preservation:
- `vita_import_ui.hpp`, `vita_import_test.cpp`, and `ui_text.cpp` were unchanged in the fork relative to the common ancestor before import.
- `menus.cpp` was deliberately not modified.
- Existing app-level UI changes in `scene_fx.cpp` remain intact; only the importer block changed.
- Existing build logic in `CMakeLists.txt` remains intact; only one source-list entry and the Vita import test target were altered.
- No external music, HD textures/models, font files, rendering/Vulkan code, battle animation helper header, or research documents were replaced.
- Catalog set checks: all nine files retained all 335 original identifiers when the seven new keys were added; no duplicates were introduced. The three removed IDs were confirmed obsolete against current source. The final catalog set is expected to contain 339 unique identifiers per file.
- Source-order inspection for the modified `scene_fx.cpp` and `vita_import_ui.hpp` catalog groups found no order inversions; the real `ui-strings` CI test still needs to pass.

CI / test status:
- Current Actions run for the latest branch head at the time of this log update: `53061110079`, queued.
- This is not a build or test pass. Do not merge this PR until GitHub Actions and targeted importer tests complete successfully.

## Verification record

No build or runtime test has been claimed for this integration yet. Every subsequent result must say whether it is a local build, a GitHub Actions run, a targeted unit test, or a manual in-game check. Never label an unrun test as passed.


### Batch 9a — portable/profile paths while retaining fork additions

Commit: `4721a7b92cbfbfc121f2aa3357a474a9d33b6059`.

Changed:
- Replaced `engine/src/platform/paths.cpp` with upstream's implementation. Blob comparison before replacement showed the fork file was unchanged from the common ancestor. Upstream retains every pre-existing exported path function (`gameFolders`, `releaseFolders`, `findDataDir`, `defaultDataDirHint`, `texturesFolder`, `modelsFolder`, `saveDir`) and adds profile/portable, leftover-folder, fan-translation and launcher-data helpers.
- Kept the fork-modified `engine/src/platform/paths.hpp`; added only the required declarations for `UserDirChoice`, `setUserDirChoice`, `leftoverFolder`, `findFanTranslation` and `launcherDataDir`. The fork's `font_battle_damage/` documentation and all existing `texturesFolder` / `modelsFolder` declarations remain.
- Added a small early block in fork-modified `engine/src/main.cpp` to select `--portable`, `--per-user`, or `--user-dir` before paths, settings and log are first read. Diagnostic runs default to the per-user folder unless a mode was explicitly chosen.
- Added explicit standard-library includes needed by the new startup block. The fork's custom damage-font loader and all existing gameplay/UI paths remain.

### Batch 9b — setup/install safety and shared-folder locks

Commit: `ae5fa6c76664dff2301636ba3baa84a6ed728769`.

Changed:
- Replaced `engine/src/platform/setup.cpp` and `engine/src/platform/setup.hpp`. Both files were unchanged in the fork relative to the common ancestor before import.
- Dependency review: `paths.cpp` / the extended `paths.hpp` API from Batch 9a now supplies `leftoverFolder`, `findFanTranslation`, and `launcherDataDir`; `atomic_file.hpp` is the already-integrated Batch 3 version; the fork's CMake already configures LibArchive and the setup source/test targets.
- The upstream setup now uses port-tagged staging/backup names, atomic publication, per-folder setup locks, shared `vita/PCSG00457.lock` locking and carry/restore logic so one Chaos Rings port does not delete or overwrite another port's data in a common folder.
- Added the upstream `SetupGame::iosApp` value to the fork's `crSetupGame()` factory. The factory uses member assignment, not positional aggregate initialization, so the new defaulted member does not shift any existing fields.
- Added a small `droppedLock()` helper in fork-modified `main.cpp` and used it around dropped iOS, Android, Vita and translation installs. The rest of `main.cpp`, including `loadBattleDamageFont()`, remains.
- No changes to `menus.cpp`, `assets_io.cpp`, font rendering, external music, HD texture/model sources, or Vulkan rendering were made in this batch.

Pre-import checks:
- `setup.cpp`, `setup.hpp`, and `paths.cpp` matched their common-ancestor fork blobs before replacement.
- `paths.hpp` was not replaced: only declarations were appended to its existing user-modified content.
- `main.cpp` remains a minimal patch over the fork version (profile selection, iosApp identity, lock helper, and lock-scoped calls); user code remains.
- CMake source lists already included `setup.cpp` and `paths.cpp`; no CMake edit was needed.

Verification still pending:
- Build and compile checks for C++17, especially setup/paths headers and the extended fork main file.
- Run the setup/importer self-tests and `ui-strings` / gettext checks.
- Exercise interrupted setup recovery and two-port shared-Vita behavior.
- GitHub Actions for the latest branch head must complete before calling this batch verified.
## Latest handoff — 2027-01-01

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest source/catalog commit at this handoff: `37cb206eb7dc3dc3910c1e1d6bcb582c53843b7f`
- PR: [#26](https://github.com/metastigma-translations/CRO-U-metastigma-0.7.4/pull/26), open as draft, base is fork `main`.
- Fork `main` remains at the pinned baseline; it has not been changed by these batches.
- Latest branch diff at this handoff: 45 paths total (including this journal), all staged source/test/catalog files; no `menus.cpp`, `music.cpp`, `music.hpp`, `external_music.*`, `hd_texture.cpp`, `texture.hpp`, `model.cpp`, `pose.cpp`, `pose.hpp`, `font.*`, `menu_painter.*`, `vk_device.*`, or user research documents.
- Latest CI run `53061110079` is queued; no complete build, test, or runtime verification is claimed.
- Next planned work: Stage 9 — examine `setup.cpp`, `setup.hpp`, `paths.cpp`, `paths.hpp`, and related tooling one file/dependency at a time. Never wholesale replace a fork-modified header or CMake file.


### Batch 9c — shared Vita recovery regression test

Test commit: `7d30af40c9b47cc0f9333b1eee9fdb5495bd427f`.
CMake correction: `44b3eebd8bc6ae607855bca32b25ed61bbc390e5`.

- Added upstream `engine/tools/vita_shared_test.cpp` (336 lines) to exercise setup/paths behavior in temporary test folders: carry/restore of the Prequel Trilogy Vita directory, preservation of other ports' folders, tagged staging leftovers, and recovery after interrupted operations.
- Added a dedicated `vita-shared-tests` target to the fork's modified `engine/CMakeLists.txt` with `setup.cpp`, existing `crcore`, and the same optional LibArchive definitions as the game.
- Static CMake review caught that the fork's `crcore` already contains `src/platform/paths.cpp` (unlike upstream's core source list). The first test target draft also listed `paths.cpp`, which would duplicate symbols. Corrected the target to compile only `setup.cpp` and rely on the existing `crcore` copy of `paths.cpp`.
- The CMake file was not replaced. Only the new test target was inserted and its source list corrected.
- No test execution is claimed yet; the target awaits the current branch's CI run.

## Latest handoff update — setup/path safety

- Active branch head after Stage 9b: `ae5fa6c76664dff2301636ba3baa84a6ed728769`.
- Stage 9a and 9b are committed separately from the prior parser/gameplay/import batches.
- No claim of successful build or tests: GitHub Actions for previous heads were queued; check the workflow run for this exact head before merging.


### Batch 14a — FSR 4 SDK packaging and iOS version alignment

Commit: `b4048f98d6c2fb8f908294ec9c56bd90aa1112bb`.

Changed:
- Added executable `packaging/fsr4.sh` (mode 100755). It downloads AMD FSR SDK 2.4.0's two signed Vulkan DLLs and `docs/license.md`, verifies each SHA-256, and on Linux fetches/builds the pinned `ffx-vk-linux` bridge with its SPIRV-Tools dependency and accompanying license notices.
- Added Linux and Windows conditional FSR4 packaging steps to `.github/workflows/build.yml`. Linux builds the native bridge; Windows ships only the two unmodified AMD SDK DLLs and SDK license.
- The script does NOT download or package `amdvkffx64.dll` (AMD display driver DLL); that remains an optional file supplied by the user's installed driver.
- Updated `packaging/folders/fsr4/README.txt` to explain the included SDK files, native Linux bridge, the optional non-distributed driver DLL, and the menu/CLI option.
- Updated the existing user-modified `THIRD_PARTY.md` narrowly: SDL entry now says SDL 3.5.0/pinned commit, FSR header text references the new distribution files, and an FSR4 license section was appended. Existing external audio, compression, and other dependency notices were preserved.
- Updated `.gitignore` to unignore root `recomplauncher.json`, so local edits to the new tracked launcher descriptor won't be hidden by the repository's root ignore rule.
- Corrected the iOS workflow's default `ver` from hard-coded 0.7.4 to empty, allowing CMake's `CR_VERSION=0.8.2` to apply; tagged release builds still set it from the tag. This prevents Android/desktop/iOS version skew.
- The release workflow's existing recomplauncher descriptor copy remains, and FSR4 files land in `dist/fsr4` before archive packaging.
- The fork's Vulkan/FSR4 renderer code and user settings were not changed.

Verification pending:
- No release packaging script or archive was run locally in this chat.
- GitHub Actions must verify the Linux bridge build, Windows SDK downloads, iOS versioning, and final archives.
- Third-party notices were updated manually; CI/release artifacts need review before release.

### Batch 14c — portable profile documentation correction

Commit: `5c9a0f74f274e765a9966933f165dda7e1e1b5c2`.

- The fork README's existing profile table described only the pre-port per-user save paths. After Stage 9, Windows/Linux default to writable `user/` beside the program, while macOS/iOS/Android and non-writable installs use the per-user folder.
- Updated only the introductory paragraph and table label in the existing save section to describe the portable default, per-user fallback, and `--portable`, `--per-user`, `--user-dir <folder>` overrides.
- The paths table itself, game-specific save explanation, iOS/Vita import instructions, HD tutorials and remaining user-authored README content were preserved.

### Batch 14b — Vita/iOS save documentation

Commit: `ffd893a1090425dea33d83e5a1275d121c978bf8`.

- Replaced `docs/VITA_SAVES.md` with the upstream guide; the fork version was unchanged relative to the common ancestor before import. The updated guide documents iOS files (`data.dat`, `cont.dat`), folder discovery, backup behavior, Android archive picking (.zip/.7z/.rar), and Python converter usage.
- `README.md` is user-modified, so it was NOT replaced. Only the section heading and the short save-import paragraph were edited to say Vita/iOS, explain desktop folder vs Android archive picking, and link to `docs/VITA_SAVES.md`. The profile table, HD texture/model tutorial, translations, and all other user README content remain.
- No game code or assets changed in this documentation commit.

### Batch 13a — OpenType cmap correction and Android font test

Commit: `2c9a1ed9f00363baddb3f74f6526be45ce8ceb2b`.

- Updated `engine/third_party/stb/stb_truetype.h` (unchanged in the fork relative to the common ancestor before import): for OpenType cmap format 4, add the segment's signed `idDelta` to nonzero glyph-array entries, as required by the OpenType mapping algorithm. The font lookup previously omitted this offset.
- Updated `engine/tools/android_fonts_test.cpp` (also unchanged in the fork before import): ensure the serif-font index is both present and within the returned list, avoiding the sentinel `size_t(-1)` satisfying a mere `> 1` check.
- No font rendering implementation was replaced. `engine/src/gfx/font.cpp`, `font.hpp`, custom fallback logic and glyph metrics remain exactly as in the fork.
- The upstream's separate `font_outline.hpp`/new outline algorithm was deliberately not imported; it would require adaptation to the fork's existing Text Outline implementation and is deferred to Stage 13b.

### Batch 12a — Ghidra scripts and Windows cross-toolchain path

Commit: `4b40ae04f2565b2fed3f816cb45dba33153137ad`.

Imported 9 files, all verified unchanged in the fork relative to the common ancestor before replacement:
- `tools/ghidra/ApplyNames.java`: read tab-separated name tables as UTF-8 rather than the JVM's local default encoding.
- `tools/ghidra/ExportDecomp.java` and `ExportFeatures.java`: check PrintWriter failures after close; ExportFeatures also invalidates a stale movw half when a later instruction overwrites the register.
- `tools/ghidra/SetNames.java`: validate every address/name row before changing any symbol, so a malformed row does not partially rename the program.
- `tools/ghidra/VitaFindFunctions.java`: search every executable block rather than the last one only; do not overwrite an existing decoded instruction context.
- `tools/ghidra/VitaSetup.java`: validate five-column Vita import/export/module records and handle stubs where no function was created.
- `tools/ghidra/combine_names.py`: weak name matches alone are no longer treated as independent confidence; keep overloads' mangled names honest.
- `tools/ghidra/match_functions.py`: retain withdrawn test anchors, check string anchors before other stages, search a broader size bucket for cross-build matching, and handle an empty target build.
- `engine/cmake/llvm-mingw-x86_64.cmake`: correct the documented relative toolchain path from the engine source directory.
- No game resources, decompilation exports or Ghidra project databases were rewritten.

### Batch 12b — HD texture processing tool safety

Commit: `e7ddc0f8ab43937ce1a7819fb8a580851c5783e1`.

- Imported only `tools/hd_textures.py`, verified unchanged in the fork relative to the common ancestor before replacement.
- Edge bleed now pads the image instead of rolling pixels around opposite edges; left/right or top/bottom edges no longer bleed into each other.
- The script now finds the waifu2x and Real-ESRGAN executable files with the .exe suffix when the supplied folder is on Windows.
- The maximum output side is capped at 8192, matching the engine's accepted texture limit.
- Vita PNG alias files are kept only while they are still the same picture; stale aliases are recreated through a temporary path and atomic replacement.
- Older .crhd aliases are removed when a newer PNG is generated, because the engine checks the legacy extension first.
- This updates only the HD processing utility; no texture/model output files or folders were regenerated, deleted or modified by this integration.

Static verification only; the Python tool hasn't been executed against the user's generated HD asset set. CI and an isolated image-processing smoke test remain pending.

### Batch 11b — RecompLauncher command-line setup/start support

Commit: `6e019d9b36642fa068697f7d9f89643564eb2caf`.

- Added RecompLauncher argument parsing for both `--game <copy>` and `--game=<copy>`.
- Added `--prepare` mode: no game window, reports progress as `progress <fraction> <text>` lines on stdout, writes `prepared.txt` atomically, exits success/already-prepared or reports invalid input/cancellation with separate exit codes.
- Added a one-time `--game` start path that runs the normal copy import before the game searches for its data.
- Setup is serialized with the existing `prepare.lock`; interrupted leftovers are handled by the already-integrated `sweepLeftovers`; the prepared marker uses the already-integrated `crstorage::replaceFile`.
- Reuses the existing fork-specific `crSetupGame()`, so its iOS bundle name, Vita ID, Android OBB/package, fan-translation detection and install locks remain the source of truth.
- This is an insertion into the existing fork `main.cpp`, not a whole-file replacement. The custom `loadBattleDamageFont()`, profile-selection code and dropped-install locks remain; static checks confirmed all are present after the insertion.
- No compile/runtime claim until CI and tests complete.

### Batch 11c — fork-specific RecompLauncher profile and release packaging

Commit: `ea585ec59353a8299985fc632703b83dccc3db6`.

- Added a fork-specific `recomplauncher.json` with repository `metastigma-translations/CRO-U-metastigma-0.7.4`, exact fork binary names (`chaosringsomega.exe`, `chaosringsomega.app`, `CRO-U-metastigma-0.7.4-x86_64.AppImage`, `chaosringsomega`), game input extensions, `--prepare --game={input:game}`, prepared marker, folders, open-folder actions, and display/FPS/layout/renderer choices.
- The program names were checked against this fork's CMake target: target `chaosrings`, output name `chaosringsomega`, bundle name `chaosringsomega.app`; the AppImage archive name uses the fork repository name in the workflow.
- Added `recomplauncher.json` to the three desktop release staging directories (Linux, Windows, macOS) by changing only the three existing `cp README.md LICENSE THIRD_PARTY.md dist/` commands in `.github/workflows/build.yml`.
- No Android/iOS archive was given a desktop-only launcher descriptor.
- JSON was parsed successfully as valid JSON; no release was built or uploaded in this step.

### Stage 13b — glyph outline / menu text rendering audit (no upstream replacement)

Audited the current fork implementation against upstream's new outline code and the fork's renderer/backend dependencies. No upstream graphics/font files were copied because this subsystem is already implemented in the fork and heavily overlaps its custom menu/HD UI/rendering changes.

The existing fork implementation is retained:
- `engine/src/gfx/font_outline.hpp`: optimized CPU circular grayscale dilation, implemented as nested horizontal/vertical sliding maxima (O(radius × pixels)), including fractional antialias coverage.
- `engine/tools/font_outline_test.cpp`: CTest regression target compares the optimized sliding-window result against a direct circular-neighbourhood reference across multiple dimensions/radii and fractional alpha inputs; it also checks that drawing the edge beneath the glyph reproduces the full dilated alpha coverage.
- `engine/CMakeLists.txt`: `font-outline-tests` / CTest `font-outline` already registered.
- `engine/src/gfx/menu_painter.cpp`: caches the glyph edge texture, prefers `Renderer::makeGlyphOutline()`, then falls back to the CPU outline path; existing gradient text, HD icon atlas, button and localized UI behavior remain.
- `engine/src/gfx/renderer.hpp/.cpp` and `engine/src/gfx/vk_device.cpp`: Vulkan compute implementation of the glyph dilation; unsupported devices/backends fall back to CPU.

The upstream `font_outline.hpp` implementation is simpler and slower (per-pixel neighbourhood scan); its `menu_painter.cpp`, `font.cpp`, `renderer.cpp`, `gl_device.cpp`, `vk_device.cpp`, `menus.cpp`, shaders and `pose.cpp` overlap user-modified renderer, HD UI, fonts and animation. They remain protected and were not replaced. This batch is marked already covered by the fork, not ported from upstream. The existing CTest has not yet been executed in this session; CI must run it.

### Batch 15a — shared CAF/AAC/Vita/Ogg music playback hardening

Commits:
- `e6e27c3b6dcfcdf412b7310539e600c0473a2818` — adapted shared decoder and stream handling in the fork-modified `engine/src/audio/music.cpp`.
- `9a520611613776c1cd8a7dc0b9f28132836b65e8` — added `engine/tools/music_caf_test.cpp`, registered CTest `music-caf`, and required the CAF packet-size count to match the declared packet count.
- `f0d9abbace9200ac9fd929929cb8aa6022546d26` — reject unterminated/overflowing CAF packet-size varints and cover an unterminated-varint regression case.

The fork's `music.cpp` was changed in the fork relative to the common ancestor (it owns the external-music integration), so only targeted hunks were adapted manually. No upstream whole-file replacement was performed.

Safety changes:
- Bounded ESDS descriptor recursion and validated descriptor-body/optional-field lengths before dereferencing AAC DecoderSpecificInfo.
- Validated CAF sample rate, packet table extent, nonzero packet sizes, 32-bit data-offset limit, declared packet count and termination/overflow of each variable-length packet-size integer.
- Checked FAAD2 decoder allocation/configuration and rejected decoded channel counts that differ from the CAF track's expected channel count.
- Corrected the 64-bit FNV-1a offset basis used by the full-track PCM hash.
- Probed Vita ATRAC9 decoder availability before stopping a currently playing track.
- Added a per-pass queued-audio guard so invalid/empty Ogg, AT9 or AAC loop ranges cannot spin indefinitely; checked SDL audio-stream queue failures.
- External user music remains first priority and still uses the existing `ExternalMusic` decoder and `externalVolume_` gain path. The external branch now also checks SDL queue failures. Existing `music.hpp` APIs, `external_music.cpp/.hpp`, codec implementations and external PCM tests were not replaced or modified by these commits.
- No audio resources, decoder libraries, or external music files were regenerated or changed.

CAF parser test:
- New `music_caf_tests` builds synthetic in-memory CAF data, validates raw and nested ESDS AAC configuration, and checks rejection of invalid sample rates, zero-sized packets, packet overrun, packet-count/table mismatch, incomplete packet varints and over-nested ESDS descriptors.
- The target links the existing `crcore` and does not require the original game's CAF resources or FAAD2 playback tests; the parser is exercised regardless of whether the optional FAAD2 decoder is available.
- The test and CMake target have only been statically reviewed here; no local execution or CI pass is claimed.
- Follow-up checks: packet-size varints now require a terminating byte within ten bytes and must not overflow 64-bit arithmetic; the test also rejects a four-byte ESDS length field with no terminator. The external MusicPlayer branch already resets `finished` on a new external track, so no duplicate reset was added.

### Batch 11a — SDL 3.5.0 platform alignment and Android build versioning

Commit: `6424d196d5da5d42d4ecc71c622affd13167ef44`.

Changed only four paths:
- `engine/CMakeLists.txt` — bumped `CR_VERSION` from `0.7.4` to `0.8.2`, and replaced only the SDL discovery/fetch block with a pinned SDL 3.5.0 commit (`59ccf612c1ee00e3845947503ead7da3f46f6615`) on every platform. This removes the Linux/macOS system SDL 3.4.20 fallback while retaining the fork's external music decoders, FAAD2, Opus, all CMake targets and other build options.
- `android/app/build.gradle` — compileSdk 36; versionName/versionCode now derive from `CR_VERSION` (0.8.2 -> code 80200), avoiding the stale hard-coded 0.5.0/code 11. Existing applicationId, ABI filters, NDK selection and signing configuration remain.
- `android/build.gradle` — Android Gradle Plugin 8.9.1, matching the upstream 8.11.1 Gradle runner.
- `.github/workflows/build.yml` — only the Android SDL checkout step changed: fetch and checkout the exact same SDL commit as CMake, so the Java glue and native SDL sources match. Existing signing/secrets, matrix, packaging and checks remain.
- `AndroidManifest.xml` and the fork's custom launcher icon assets were not changed: the fork already has its own app label, round icon, game category and adaptive icon.

Static checks:
- The Android Gradle regex reads `CR_VERSION` from `engine/CMakeLists.txt`; the generated versionName is `0.8.2`, versionCode is `80200`.
- CMake and the Android workflow both pin SDL to exactly `59ccf612c1ee00e3845947503ead7da3f46f6615`.
- No build or test pass is claimed; current Actions run must be checked.

### Stage 9c CMake correction — target reuses fork's existing core path object

Commit: `44b3eebd8bc6ae607855bca32b25ed61bbc390e5`.

The fork's `crcore` already compiles `src/platform/paths.cpp`. The shared Vita test target therefore compiles `setup.cpp` only and links `crcore`; it does not compile another copy of `paths.cpp`. This was a static CMake review correction, not a test result.

### Batch 10a — diagnostic tools, crtool and standalone analysis utilities

Commit: `fa02fcd45d12fe66e4fc07967fdec69d43e79562`.

Imported 7 files:
- `engine/tools/crtool.cpp`
- `engine/tools/ui_strings.py`
- `tools/anim_check.py`
- `tools/annotate_stubs.py`
- `tools/cmp.py`
- `tools/descx.py`
- `tools/dis.sh`

All 7 were unchanged in the fork relative to the common ancestor before import.
Compatibility checks for `crtool.cpp`:
- `game/event_vm.hpp` is unchanged and declares the `EventHost::loadNpc(int)` override used by the new NPC-load trace.
- The source does not call the fork's custom `battleApproachEnabled` helper.
- The expanded `Image` and external music fields in fork headers are additional named fields; the tool constructs Image objects by default and calls the unchanged decoder/music public interfaces.
- The fork's extended `pose.hpp` methods are not removed or called with incompatible argument lists by this source.
- No header or source file implementing external music, HD textures/models, battle animation or font rendering was changed in this batch.

Functional improvements:
- `crtool`: fail nonzero on unreadable/malformed inputs, bound effects tables, report incomplete NPC-load trials, validate trace arguments and event entries, detect failed model/animation/export/OBB/sound comparisons, and avoid unaligned Vita audio reads.
- `ui_strings.py`: refuse `--new` when combined with `--check`; preserves existing catalog translations because it derives current strings from source and keeps matching msgstr entries.
- `anim_check.py`: accepts surplus empty action segments and handles reverse rotation and no-visible-edge cases.
- `annotate_stubs.py`: write temp then atomically replace disassembly listing.
- `cmp.py`: bound header/count-derived reads.
- `descx.py`: track predicated writes and stack multiple-register stores; treat out-of-file literals as unknown.
- `dis.sh`: report missing symbols and return failure.

### Batch 10b — EVT/MCA/LZW/MCT and Android/Vita analysis utilities

Commit: `9c4c1d9c4c911fb8339803e443a79ebe21499fa1`.

Imported 8 files:
- `tools/evt.py`
- `tools/gen_tables.py`
- `tools/hilzw.py`
- `tools/macho.py`
- `tools/mca.py`
- `tools/mct.py`
- `tools/re_setup_android.sh`
- `tools/vita_self.py`

All 8 were unchanged in the fork relative to the common ancestor before import.
- `evt.py`: validate headers/tables/operands, cap expression nesting, check negative/out-of-file offsets, include EvrStart entries and Break terminal semantics.
- `gen_tables.py`: bound virtual-to-file reads, add the field alpha-model table, publish generated .cpp/.hpp through temporary files, and use the explicit battle animation table width.
- The existing fork `stage_tables.hpp/.cpp` already contain the upstream alpha-model table and battle-animation width, verified before importing the generator. Those generated files were deliberately not overwritten.
- `hilzw.py`: refuse truncated sub-blocks and invalid LZW codes.
- `macho.py`: require the whole requested address range to fit a segment.
- `mca.py`: refuse animation key components truncated by end-of-file.
- `mct.py`: correctly read the last high nibble for odd texel counts; PVRTC RGB pictures are forced opaque; translucent PVRTC alpha uses the same three-bit expansion as the engine fix in Batch 7.
- `re_setup_android.sh`: place each Android ABI's analysis output in its own folder and select the correct disassembly target.
- `vita_self.py`: validate ELF segment data against file and memory sizes, close output before reporting success, and refuse tab-containing labels.

Verification:
- The 15 imported tool blobs (7 in 10a, 8 in 10b) were re-fetched at the combined branch head and their SHA values match the upstream `platforms` versions exactly.
- Static dependency review only; the scripts and crtool have not yet been executed as a test suite. CI is queued and must be checked before merging.

## Latest handoff update — shared Vita regression test

- Branch head after adding the test and correcting its CMake target: `44b3eebd8bc6ae607855bca32b25ed61bbc390e5`.
- `engine/tools/vita_shared_test.cpp` is now part of the PR; the target reuses `crcore`'s existing `paths.cpp` to avoid duplicate symbols.
- CI remains pending. Do not mark the test as passed until the Windows/Linux jobs run it.


## Latest handoff update — Stage 10 tools

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest code/tool commit: `9c4c1d9c4c911fb8339803e443a79ebe21499fa1`
- PR: [#26](https://github.com/metastigma-translations/CRO-U-metastigma-0.7.4/pull/26), open as draft; base `main` remains `bcaa15f01b3c34113c6c35ee028d1f7d74d9e7c0`.
- Stage 10 imported 15 independent developer/research tool files. Every one was unchanged in the fork against the common ancestor before replacement.
- `stage_tables.hpp/.cpp` already include the generator's added symbols and were not overwritten.
- GitHub Actions run for the current tool commit: `53062592426`, queued; no complete build or test pass claimed.
- Protected mod code remains excluded: external music, HD model/texture source and data headers, battle animation/camera helper header, font rendering, menus, Vulkan, and user research reports.
- Next: review packaging/build fixes (SDL, release packaging, Android identity/icons and RecompLauncher) one file/dependency at a time; don't replace CMake wholesale.


## Latest handoff update — Stage 11a

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest build commit: `6424d196d5da5d42d4ecc71c622affd13167ef44`
- SDL commit pinned on all platforms: `59ccf612c1ee00e3845947503ead7da3f46f6615`.
- Android compileSdk 36, Gradle Plugin 8.9.1, Gradle runner 8.11.1, versionName from CMake `CR_VERSION`; Android package ID, custom icon resources and signing config remain.
- CI for the preceding head is pending. No new build result is claimed yet.


## Latest handoff update — RecompLauncher

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest RecompLauncher config/release commit: `ea585ec59353a8299985fc632703b83dccc3db6`
- RecompLauncher `--prepare` and `--game` handlers were added in `6e019d9b36642fa068697f7d9f89643564eb2caf`.
- The fork-specific descriptor JSON parses successfully; executable names and all three desktop release copy points match this repository's CMake/workflow outputs.
- Latest GitHub Actions run for this exact branch head: `53063358633`, queued. No full build, test suite, launcher handoff, or runtime verification is claimed.
- Fork `main` remains unchanged; PR #26 remains a draft.


## Latest handoff update — Stage 12 tools

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest code/tool commit: `e7ddc0f8ab43937ce1a7819fb8a580851c5783e1`
- Ghidra and toolchain commit: `4b40ae04f2565b2fed3f816cb45dba33153137ad`
- `tools/hd_textures.py` updated, but no HD outputs or user texture/model assets were regenerated.
- The script `packaging/make_icons.py` remains deliberately excluded because it now has Android icon-generation behavior; the fork's existing launcher icon remains intact.
- CI for the latest branch head must be checked before merging; no build/test pass is claimed.


## Latest handoff update — OpenType/font parsing

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest code commit: `2c9a1ed9f00363baddb3f74f6526be45ce8ceb2b`
- The third-party cmap fix and Android font test are imported; the fork's font rendering and custom fallback remain untouched.
- The new outline implementation is not yet integrated.
- CI for the latest branch head remains pending; no build/test pass is claimed.


## Latest handoff update — FSR 4 packaging

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest FSR4/iOS workflow commit: `b4048f98d6c2fb8f908294ec9c56bd90aa1112bb`
- FSR4 packaging script is executable and pinned to upstream SDK/bridge commits; no AMD driver DLL is packaged.
- The iOS workflow now defers to the CMake default version 0.8.2 unless a release tag overrides it.
- FSR4 binary packaging has not yet been executed; CI is the required verification.


## Latest handoff update — Vita/iOS documentation

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest docs commit: `ffd893a1090425dea33d83e5a1275d121c978bf8`
- `docs/VITA_SAVES.md` describes Vita and iOS imports, including Android archive support.
- README changed only the save-import section heading and paragraph; other user README content is preserved.
- CI for current branch remains queued; no complete build/test result is claimed.


## Latest handoff update — portable profile docs

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest docs commit: `5c9a0f74f274e765a9966933f165dda7e1e1b5c2`
- README now reflects the actual portable/per-user profile behavior from Stage 9; only the profile intro and column label were changed.
- CI is still queued; no successful build/test result is claimed.


## Latest handoff update — Stage 13b and 15a

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest code/test commit: `2e803a242619fc603b8c89ee20c0fecb9e06bd40` (ESDS field-length terminator regression added after `f0d9abb`).
- Stage 13b is already implemented by the fork's optimized CPU/Vulkan outline path and existing differential CTest; no upstream rendering/animation code was copied.
- Stage 15a is adapted in fork-modified `music.cpp`; user external music and its decoder subsystem remain intact. New `music-caf` CTest covers CAF/ESDS parsing and packet table edge cases.
- Latest GitHub Actions run for this exact head: `53065548929`, queued. Do not mark the code or tests as passing until the full matrix completes.
- PR #26 remains draft; `main` remains untouched.


## Latest handoff update — CAF/ESDS boundary checks

- Active branch: `sync/upstream-v0.8.2-stage1-safe`
- Latest code/test commit: `2e803a242619fc603b8c89ee20c0fecb9e06bd40`
- New checks reject unterminated or overflowing CAF packet-size varints and unterminated ESDS descriptor-length fields; the `music-caf` CTest includes both regression cases.
- External music's existing `finished=false` reset at track start was confirmed already present; no duplicate external-music state change was made.
- CI for the latest branch head must complete before calling this parser/test verified; no local execution is claimed.


### Stage 13c — antialiased glyph-edge alpha correction (CPU/Vulkan parity)

A closer source audit found that the optimized CPU helper and Vulkan compute shader both used the raw difference `dilatedCoverage - faceCoverage`. That is not the correct alpha for an outline drawn underneath a partially transparent glyph pixel: for face alpha 128 and dilated coverage 255, edge alpha 127 composites to only about 191, leaving the background visible.

Adapted the upstream alpha-normalisation correction without replacing the fork's optimized implementation:
- CPU: edge alpha is rounded integer `(coverage - face) * 255 / (255 - face)`, guarded by `coverage > face`.
- Vulkan compute: the same relationship is applied in normalized float space as `(expanded - face) / (1 - face)`.
- Both paths now produce a composite face+outline alpha equal to the circularly dilated glyph coverage.
- Updated `font-outline` CTest to require full edge alpha under the 128-alpha antialiased sample and to compare the optimized output with the normalized circular reference, including the final composited coverage.

Upstream history:
- Commit `109c2166` (2026-11-27) explicitly says the Text Outline option/helper was ported from this fork and lists `metastigma` as co-author.
- Commit `d75c67a` (2026-12-13) adds the upstream edge-alpha normalisation for the antialiased rim.
- The integration retains the fork's faster sliding-window CPU dilation, Vulkan implementation, HD/menu renderer and fallback behavior; only the matching alpha calculation and its test were adapted here.

Verification: source/test changes are committed, but `font-outline` has not yet been executed. The current Actions run was still queued at the time of this update; the new commits will trigger CI for the updated branch head.

## Handoff update — 2027-01-01: 4K outline performance watch and CI queue

### Stage 13c — performance follow-up (conditional)

- Preserve the optimized CPU sliding-window circular dilation and Vulkan compute path. The corrected edge-alpha normalization is a per-pixel operation during outline texture generation; it does not add a per-frame dilation pass.
- The menu painter caches the glyph texture and outline texture. A cache hit reuses the generated textures; rebuilding happens on a cache miss or when density/font generation changes.
- Do not assume there is no measurable cost: if a 4K text-rendering slowdown is observed, treat outline generation/cache rebuild as a candidate cause and profile it separately from steady-state cached drawing.
- Required diagnostic split if a regression is reported: (1) cold cache build, (2) warm cached draw, (3) rebuild after font/density change. Compare old/new alpha math using the same optimized dilation implementation and same 4K workload. Do not revert the correct alpha composition without measurements.
- This is a conditional diagnostic note, not a claim that a 4K regression exists. No 4K benchmark has been run or claimed.

### CI queue diagnosis and mitigation

- On 2027-01-01 the latest PR run for head `b2c0e982ba83712038cee39972d7550e1fdb375b` (`53067328545`) and all seven jobs (Windows, Windows-DLSS, Linux, Linux-DLSS, macOS, Android, iOS) were still `queued`; no job had started and no build/test result existed.
- The 20 most recent workflow runs inspected for this branch were all queued. Each push/commit had been starting another seven-job matrix. The workflow had no per-PR concurrency group and no docs-only path filter.
- Initial mitigation commit `f4656552b68bda23c5d50362150ff6b407b90b91` added per-PR concurrency, and the next PR update caused its run `53068616030` to complete as `cancelled`; this confirms superseded-run cancellation is taking effect.
- A docs-only journal commit still created run `53068637555`. The reason is GitHub's `pull_request.paths-ignore` evaluates the aggregate PR diff against the base, which already contains non-documentation changes; it is therefore not a reliable way to skip later docs-only commits on an established PR.
- Corrective workflow design: trigger the full matrix on PR opened/reopened/ready-for-review, and on pushes to `sync/**`; apply `paths-ignore` for Markdown and `docs/**` to the push trigger (which filters the pushed commit range). Use a shared concurrency key based on `github.head_ref || github.ref_name` so PR-open and branch-push runs for the same branch supersede one another. Keep main/platforms/tag triggers intact.
- GitHub Status records an Actions runner-start-delay incident from Dec 30, 20:05 UTC to Dec 31, 00:19 UTC. It says most users had recovered but a backlog remained on one partition before resolution. This is relevant external context, but does not by itself prove that the Jan 1 run was still affected.
- GitHub's current Actions limits documentation lists 20 concurrent standard hosted jobs on the Free plan. The exact owner-level concurrency consumption could not be inspected from repository run data; do not claim that the plan cap is the confirmed cause. The repo's burst of repeated seven-job matrices clearly amplified queued work.
- The initial `paths-ignore` attempt was ineffective for later docs-only commits in this PR and must be removed from the PR trigger. Do not mark CI passed until actual compile and CTest jobs finish.

### CI follow-up after the workflow correction

- Final workflow trigger/concurrency change: commit `b9573cb35406e449b47f30af65066dcb0835b587`.
- Canonical full-matrix run created by the branch push: `53068755116`, event `push`, head `b9573cb35406e449b47f30af65066dcb0835b587`. At handoff it is still queued; all seven jobs are queued and no compilation has begun.
- A PR-synchronize run `53068749397` for the preceding documentation commit was also queued before the final trigger configuration took effect. Earlier runs `53068616030` and `53068637555` were confirmed cancelled after the first concurrency mitigation.
- Old queued runs created before concurrency was installed may remain in GitHub's queue; concurrency is not retroactive. The final workflow avoids generating more PR-synchronize matrices and sends actual branch code updates through one push-triggered matrix. Markdown/docs-only pushes are filtered. A fresh PR-open/reopen/ready-for-review event still runs the full matrix.
- Official GitHub Status now reports all systems operational and the Dec 30–31 Actions runner-start-delay incident resolved. GitHub's incident notes confirm that runner assignment delays came from a backlog of runner-update events, with one partition still clearing shortly before resolution.
- The current GitHub Actions limits reference lists 20 concurrent standard hosted jobs for the Free plan. This repository's seven-job matrix can saturate that allowance when multiple matrices overlap. Account-wide concurrent job use is not visible from this repository's run data, so treat this as a contributing capacity constraint, not a fully confirmed sole cause.
- No build or CTest pass is claimed. Preserve `main`; it remains the PR base and has not been updated by this integration.

## Stage 16 — first full-matrix test failure and catalog correction (2027-01-01)

- Run `53068755116`, Windows-DLSS job `164331048629`: MSVC setup, Vulkan SDK, DLSS SDK, CMake configure and the full Build step all succeeded. The failure occurred in step 13, `Native Vita importer tests`, when CTest returned exit code 1.
- CTest ran 18 tests: 17 passed, `gl-context-recovery` was skipped by its configured skip code, and only `ui-strings` failed. `font-outline`, Vita import/shared/PFS, Android font, atomic-file, UI text, HD texture, pose blend, input cancel, battle animation, lifecycle clock, external-music PCM, music CAF, audio lifecycle and ATRAC9 bits passed.
- Exact `ui-strings` output: all eight locale catalogs had 339 entries while current source requires 341; `template.pot` and all eight `.po` files were reported out of date. The last catalog-generation commit was `37cb206e`.
- Audited the complete file diff since that catalog generation. The source changes affecting the UI-string scan introduced two strings: `not an iOS app` and `Another Chaos Rings port is setting up the Vita trilogy in this folder. Let it finish, then try again.`. No previously translated msgids became obsolete.
- Corrected `engine/lang/template.pot` and all eight locale catalogs in commit `636d1e1afb005becfd5c5acb11ccbb6bb6f933b4`. Existing translations were retained; both new Russian entries were translated. No test was disabled or bypassed.
- New full-matrix push run for the corrected code: `53070839396`, head `636d1e1a`. At handoff it is queued; no success is claimed until Windows-DLSS and all other jobs complete.

## Stage 16b — UI catalog generator correction (2027-01-01)

- CI run `53070839396` built both Linux configurations successfully, but `linux` and `linux-dlss` failed the same CTest: `ui-strings`. The remaining native tests passed; `gl-context-recovery` was skipped by its configured skip result.
- The previous catalog update was not an exact output of `engine/tools/ui_strings.py`: it wrote absolute-looking `/src/platform/setup.cpp` references (the generator requires repo-relative `src/platform/setup.cpp`), duplicated those references on existing entries, and placed the two new messages at the top rather than at their source-order positions. Consequently the generator's `--check` rejected all nine catalogs even though the message count and Russian translation count looked correct.
- Corrected all nine files in one commit, `6814064496ad8c6b69ad6092487c1cf655733d36`: removed duplicate references, restored relative paths, and placed `not an iOS app` after `no Payload/<name>.app in it - not an iOS app`, and the shared Vita-folder lock message after `this build can't decrypt the Vita's programs`. Existing translations were retained; Russian keeps both new translations. Each catalog now contains 341 unique message identifiers.
- Verification after the correction: PR #26 head is `6814064496ad8c6b69ad6092487c1cf655733d36`; corrected push run `53072805913` was created, but all seven jobs were queued at the time of this log entry. This is not a CI pass yet.
- Fork `main` remains `bcaa15f01b3c34113c6c35ee028d1f7d74d9e7c0`; no merge or main-branch change was made.

## Stage 16c — restore generated catalogs from clean baseline (2027-01-01)

- The previous manual normalization commit `6814064496ad8c6b69ad6092487c1cf655733d36` did not fix `ui-strings`; CI run `53072805913` repeated the same failure on Linux, Linux-DLSS, Windows and Windows-DLSS. All four builds reached CTest; the single failed test was `ui-strings`. Other native tests passed, with `gl-context-recovery` skipped.
- Discarded the manually transformed catalog versions and restored the nine catalogs from their last clean 339-entry generated baseline at `67f9a831`. Added only the two source strings introduced in `engine/src/platform/setup.cpp`, each with the script's own `po_quote` serialization and source-relative reference:
  - `not an iOS app`, immediately after `no Payload/<name>.app in it - not an iOS app`;
  - the shared Vita-folder lock message, immediately after `this build can't decrypt the Vita's programs`.
- Existing catalog entries and translations are byte-preserved from the clean baseline; the Russian catalog adds the two Russian translations. All nine catalogs now contain 341 message entries and no `/src/platform/setup.cpp` paths.
- Code commit: `76ae1c164847701f2561f24c407a2b26cb0e7038`. Corrected push run: `53075162744`; it was queued at the time of this log entry. The generator test is not yet claimed as passing.
- Fork `main` remains `bcaa15f01b3c34113c6c35ee028d1f7d74d9e7c0`.

## Stage 16d — translate setup messages in every locale (2027-01-01)

- The two new setup messages were initially committed with English fallback entries in seven of the eight supported locales. This was incomplete localization.
- Added real `msgstr` translations for both messages in `de.po`, `es.po`, `fr.po`, `ja.po`, `ko.po`, `zh-Hans.po` and `zh-Hant.po`. The two Russian translations were already present. Both strings are now translated in all eight supported locales; English remains the source text in `template.pot`.
- Translation commit: `9ddc8420e13aaf98faadbeceb33378051154b06c`. Checked each of the eight catalogs directly: 341 message entries each, and non-empty translations for both new messages.
- CI run `53077245717` was created for this commit; its status was pending when this note was written. Run `53075162744` for the preceding code/catalog commit is still separate and does not include these seven locale translations.

## Stage 16e — correct the remaining UI catalog ordering mismatch (2027-01-01)

- CI run `53077245717` failed `ui-strings` on Linux, Linux-DLSS and Windows. The Windows exit code 1 was the same CTest failure as Linux exit code 8; it was not a Windows-only compiler or linker failure.
- Reproduced the exact source ordering used by `tools/ui_strings.py` for the modified UI-bearing source set. Found one remaining mismatch shared by all nine catalogs: `not a zip (no central directory) - an .ipa is one` must precede `can't be read`, matching their first occurrences in `src/platform/setup.cpp`. The two entries had been reversed in the baseline catalog; correcting only the new strings had not fixed this inherited ordering defect.
- Swapped those two existing catalog blocks in `template.pot` and all eight `.po` files in commit `5138ff7a03d3841b5049d2b1351fffa497c97a13`. No translations or other entries were changed.
- Post-edit structural verification: all nine files have 341 msgids in the same order as `template.pot`; both new setup messages have non-empty translations in all eight locales. The order of strings whose first source reference is `src/platform/setup.cpp` now matches the first-occurrence order in source.
- CI run `53080770462` was created for the ordering fix. At the time of this log entry it was pending and had not exposed jobs yet; `ui-strings` is not claimed as passed until its CTest output confirms it.
- Fork `main` remains `bcaa15f01b3c34113c6c35ee028d1f7d74d9e7c0`.

## Stage 16f — Windows release archive allowlist (2027-01-01)

- Inspected the actual Windows artifact from run `53080770462`. Its ZIP contained 17 CTest executables because the workflow copied every `build/*.exe` into the release archive.
- Narrowed the Windows package step to copy only `chaosringsomega.exe` and `crtool.exe`; test executables remain built and run by CI but are no longer staged for release.
- Workflow fix: `d9f51f75f2b632ac541fdf54a0a0fb8887d80fc4`. Its one-file diff changes only the Windows executable copy command.
- New full-matrix run: `53082394408`. It is pending; no result for the corrected Windows archive is claimed yet.
- `main` remains unchanged; PR #26 remains a draft.

## Stage 16g — correct the macOS launcher bundle path (2027-01-01)

- Cross-checked the packaged descriptor against CMake and the actual macOS packaging commands: the app bundle is produced and archived as `chaosrings.app` (target `chaosrings`); `MACOSX_BUNDLE_BUNDLE_NAME` only sets its display name.
- Corrected both RecompLauncher `prepare.program` and `start.program` entries from `chaosringsomega.app` to `chaosrings.app`.
- Descriptor fix: `eba61aa2d56f55f0725ae86266315bb51d8d59d1`. The current CI run must verify the corrected macOS bundle/package before this is called runtime-verified.

## Stage 16h — partial verification of final packaging and RecompLauncher prepare mode (2027-01-01)

- Code under test: `eba61aa2d56f55f0725ae86266315bb51d8d59d1` (`launcher: use the actual macOS app bundle name`); workflow run `53082573442`.
- Five of seven matrix jobs completed successfully: Linux, Linux-DLSS, Windows, Windows-DLSS and Android. macOS and iOS are still queued. This is not a full-matrix pass.
- CTest on Linux, Linux-DLSS, Windows and Windows-DLSS: 18 tests total, 17 passed, `gl-context-recovery` skipped by its configured skip result, 0 failed. The external-music PCM, CAF parser and audio-lifecycle tests passed in all four desktop configurations.
- Android Gradle `assembleRelease` succeeded and uploaded the APK. The release-keystore verification step was skipped, as expected for a pull-request build without the repository's signing secrets; this artifact is not evidence of the production release signature.
- Downloaded and inspected the three available artifacts:
  - Windows outer ZIP and nested release ZIP pass CRC validation. The nested package contains exactly two executables: `chaosringsomega.exe` and `crtool.exe`; no CTest executables are included.
  - Linux ZIP and TAR.GZ pass integrity checks. The TAR contains `chaosringsomega`, `crtool`, and `recomplauncher.json`; the artifact also contains the AppImage.
  - Android ZIP and APK pass ZIP integrity checks; the APK contains `AndroidManifest.xml`.
- The packaged `recomplauncher.json` parses as JSON. Its `start.program` and `prepare.program` arrays are identical in both Linux and Windows packages and name the corresponding platform executable; the macOS entry is `chaosrings.app`.
- Headless Linux smoke test of the actual packaged `chaosringsomega` binary: both `--game=PATH` and `--game PATH` forms reach `--prepare`; progress is emitted; a deliberately invalid input is rejected with exit code 2; no false `prepared.txt` is written; a second attempt using the same RecompLauncher data directory can reacquire the setup lock. This checks argument dispatch, the rejection path and lock release only, not a successful import of a real game copy.
- A GUI start and successful real-copy import have not been verified in this headless environment. The Linux binary cannot initialize SDL video here (`No available video device`); actual RecompLauncher UI handoff, in-game runtime and playback of real external-music tracks remain unverified.
- macOS packaging has not yet been inspected: its job must complete and its artifact must contain `chaosrings.app`. The iOS job must also complete; its workflow builds an unsigned `.ipa`.
- Fork `main` remains `bcaa15f01b3c34113c6c35ee028d1f7d74d9e7c0`; PR #26 remains open and Draft. No source files or build configuration were changed by this verification note.


## Stage 15c — remaining low-conflict gameplay safety hunks (2027-01-01)

- Revisited upstream `platforms` changes in files omitted from the earlier selective port because the fork had independently modified those files. Applied only four narrow, directly matching upstream hunks; no file was replaced wholesale.
- `engine/src/app/assets_io.cpp`: decode the Vita/Android model-table offset explicitly as little-endian and compare it with `file_size - 4`, avoiding 32-bit overflow in `offset + 4`.
- `engine/src/app/battle.cpp`: address `kBattleAnimTable` by row and column instead of walking a pointer beyond the first inner array.
- `engine/src/app/field_puzzle.cpp`: refuse to apply a warp when `showMap` did not load the requested collision map/area; validate the computed puzzle-grid index against the vector size so cleared rooms with an empty grid return no slot.
- No changes to `app.hpp`, battle data tables, animation/pose code, menus, font/rendering/Vulkan, HD assets, or external-music files.
- No targeted test was added for these file-local branches. The code edits have not been built or run locally here; the branch-push CI must provide the compile and regression result. Do not mark this batch verified until the new run completes.


## Stage 15d — field transition and puzzle input follow-ups (2027-01-01)

- Applied the next low-conflict group of upstream gameplay fixes without replacing fork files.
- Added an explicit `App::Between::cut` flag. Warps set it, each new simulation-step snapshot clears it, and `shownWalker` skips interpolation across a cut; short warps can no longer be rendered as a walk across the old/new field boundary.
- `toughTap` now ignores another Toughness tap while any object's previous `hit` message is still waiting for `stepTough`, preventing a second ESP charge before the first simulation update.
- Also kept field scripts and fades advancing when no player actor exists. The adjacent upstream `quitAsk` menu/input hunks were not applicable: this fork has no `App::quitAsk` state, so no upstream-only UI state was introduced.
- Files changed: `engine/src/app/app.hpp`, `engine/src/app/field_puzzle.cpp`, and this log. Existing fork-specific field, menu, puzzle, and input code was preserved.
- No local build or dedicated gameplay test was run for these hunks; the new branch-push CI run is the compile/regression check. No runtime/gameplay pass is claimed.


## Stage 16i — verification update for gameplay batch 15c (2027-01-01)

- Run `53084891795` tested code commit `061c9a45c1eb60fec1c3d6066c9eb8bfca99c0a7`.
- Linux, Linux-DLSS, Windows, Windows-DLSS, Android and iOS completed successfully. Desktop CTest on Linux, Linux-DLSS, Windows and Windows-DLSS reports 18 tests, 17 passed, `gl-context-recovery` skipped by its configured skip result, 0 failed. Android `assembleRelease` succeeded. iOS job completed successfully and uploaded its workflow artifact.
- macOS job was cancelled; the run's overall conclusion is therefore not a full matrix pass. No macOS archive or `chaosrings.app` artifact was verified.
- The 15c gameplay safety hunks compile in the six completed platform jobs, but only desktop CTest and Android/iOS builds were exercised; no manual gameplay runtime test was run.


## Stage 15e — quaternion loop sampling and skin-index safety (2027-01-01)

- `engine/src/assets/animation.cpp`: reject a fixed MCA action header whose read cursor has crossed the declared record end; expose `sampleTrackFrames` so translation tracks and pose rotations share the same adjacent-frame / exclusive-loop-boundary rules.
- Retained the fork's alternate-Euler-branch selection in `interpolateSamples`; `evaluateTrackLooped` now uses the shared sampler rather than duplicating frame-selection logic.
- `engine/src/scene/pose.cpp`: rotation tracks are converted to matrices and interpolated with quaternion slerp between adjacent authored frames. The same loop range is applied independently to each side of a motion blend. This prevents a visually large rotation detour when two keys encode nearly the same turn using different Euler branches.
- Retained fork-specific `MotionBlend` behavior and unpaired root-space skinning. Added a bounds check for malformed `mesh.posOf` entries; invalid render vertices are set to the origin instead of reading beyond the deformed-position buffer.
- `engine/tools/pose_blend_test.cpp`: added loop-frame pair assertions, the j010 equivalent-Euler-branch regression, and an out-of-range skin-index regression. Existing root-space and motion-blend tests remain.
- No whole-file replacement was used. No local build has been run for this batch; the branch-push CI must run `pose-blend` and all platform builds before this batch is marked verified.


## Stage 15f — isolate self-test settings writes and guard explore indices (2027-01-01)

- Added `SettingsSandbox` to `engine/src/app/explore.cpp`. It owns a unique temporary directory, redirects `CR_SAVE_DIR`, verifies that `settingsPath()` resolves to its exact `settings.ini`, restores the previous environment and removes only its own file/directory. Tests do not write when the redirect fails.
- Replaced ad-hoc settings redirection/cleanup in `achievementsSelfTest` and `controlHintsSelfTest`; applied the same verified sandbox to mobile orientation persistence and the Progress Tracker self-test. The latter is important because `saveDirOverride` redirects game saves but not `settingsPath()`.
- Added two upstream bounds checks in the explore/self-test code: `fieldRenderSelfTest` validates `mapIndex` before indexing `app.maps`, and the treasure-box model lookup validates `n.model` against `kNumNpcModels` before indexing `kNpcModelFile`.
- Self-test cleanup now removes only the sandbox's explicit file path, never whatever `settingsPath()` happens to resolve to after a failed environment redirect.
- No local build has been run for this batch; CI must compile all platform variants and run the native tests before marking it verified.


## Stage 15g — battle command and stage-transition corrections (2027-01-01)

- `battleCommandBarred` now requires both a held battle item and its matching battle action (`n + 79`), matching the Items page's actual availability test; an unusable item no longer leaves the Items command enabled.
- Added `dropGuardPreview`: returning to the top command page clears both members' pre-round Defend pose; choosing a new command clears that member's preview. The actual round guard still starts in `battleStartRound` and ends in `endRound`.
- `stepSetPiece` now loads a replacement stage into a temporary `LoadedModel` first. The current stage is unloaded only after the new model has meshes, so a missing/corrupt replacement resource no longer leaves an empty battle floor.
- This is a narrow edit to the fork's existing `battle.cpp`; the fork's `playSlot` / `MotionBlend`, battle animation timing, effects, and other renderer additions remain intact.
- No local build or in-game battle test was run for these hunks; the current branch-push CI must provide compile and CTest results. Manual battle-menu and set-piece runtime verification remains separate.


## Stage 15h — capture utility input and output validation (2027-01-01)

- `engine/src/app/explore.cpp`: adapted three narrow upstream changes; preserved all fork-specific explore, rendering, camera and capture behavior.
- `--give-items` now accepts only item IDs 1..1000 and rejects reversed/out-of-range ranges before writing the inventory.
- `--event` capture now returns failure when `CR_CAPTURE_AT` does not resolve to executable event code or the requested event script cannot start. It no longer proceeds to save an unrelated scene as if the requested capture succeeded.
- When `CR_CAPTURE_EVERY` requests settle-frame images, every requested readback and BMP write is checked. A failed frame is reported and makes the overall capture return nonzero, even if the final still image succeeds.
- No camera paths, camera interpolation, battle presentation, scene movement, HD rendering, or game assets were changed by this batch.
- Source commit: `e36e1096d70deb04bbb911782952569bb5f61718`. CI run `53135678404` began but was superseded by the Stage 15i source push before the platform matrix completed; no result is claimed for this run.


## Stage 15i — MCM model parser bounds and index-run validation (2027-01-01)

- `engine/src/assets/model.cpp`: reject a payload whose reader cursor has already crossed its record end; validate the MCM marker offset without 32-bit addition wrap; reject model headers shorter than the option byte; reject truncated section counts; and skip vertex buffers with no positions.
- Triangle-strip and triangle-list conversion now clamps each run to the remaining explicit index array (or sequential vertex range), preventing malformed run lengths from reading beyond the buffer.
- Preserved the fork's `skinFitsBuffer` checks, paired-skin selection, duplicate-position mapping and all existing skeleton/animation handling. Did not port the upstream parent-cycle rewrite: this batch does not change skeleton hierarchy or camera anchor transforms.
- Added desktop CTest `model-loader` for the wrapped MCM offset and truncated fixed-header regressions. CMake registers the test alongside the existing native tests.
- No changes to camera trajectories, camera interpolation, battle presentation, HD BC1/BC3 upload, HD image decoding, or Vita art.
- Code/test source commit: `a44aa7ab0f59e608f7f4cab5bf292a4a09abf5d6`; CTest registration commit: `22949ab0314e7cd4cdb74377c7b70d926ce18959`. In CI run `53136225611`, Linux build+CTest and Linux-DLSS build passed; other platform jobs were still running when the following batch was prepared.


## Stage 15j — DDS row pitch and atomic HD-image exports (2027-01-01)

- `engine/src/assets/hd_texture.cpp`: 32-bit uncompressed DDS now honours `DDSD_PITCH` row alignment. A declared pitch smaller than a row is ignored in favour of tightly packed rows; a padded image is rejected when its final row is incomplete, using a subtraction-based bounds check to avoid size arithmetic overflow.
- PNG and CRRAW export now use the fork's existing `crstorage::replaceFile` staging path. The destination is published only after the staged write, flush and close succeed; previous file contents are not replaced by a partial output.
- Added two regressions to the existing `hd-texture` CTest: a 4x4 image with 20-byte rows (including padding) decodes to the expected pixels, and an otherwise plausible but truncated padded image is rejected.
- Preserved the fork's BC1/BC3 native compressed-image retention and fallback decoder; BC2/BC4/BC5/BC7 support, named Vita layers, DDS validation and HD image metadata remain intact.
- No changes to original texture formats, model skinning, camera/pose interpolation, battle UI, or external music.
- Source/test commit: `b4f3fee942bb1512af49ab5982464c43938d9c8a`. The next branch update is expected to start the full cross-platform CI matrix; no result is claimed yet.


## Stage 15k — malformed transform-tree cycle recovery (2027-01-01)

- engine/src/assets/model.cpp: after a transform-tree record is fully validated, detect parent cycles and cut the back-edge at the last node on the walk. The parsed hierarchy is therefore a tree for downstream GLB export instead of retaining a cyclic parent graph.
- Existing acyclic parent links, node transforms, skin matching, duplicate-position mapping and the fork's pose/camera code are unchanged.
- engine/tools/model_loader_test.cpp: extended the synthetic MCM package test with a two-node cycle (one edge must be cut) and a valid two-node chain (both parent links must remain unchanged).
- No local compiler/build was run for this batch. The next CI run must compile every platform and pass model-loader; runtime camera/model presentation is not claimed.


## Stage 15l — recovered model hierarchy through GLB round trip (2027-01-01)

- Extended the desktop `model-loader` test so the synthetic two-node MCM parent cycle is not only parsed and repaired: it now receives a minimal rigid triangle, is exported through the production `exportGlb` path, and is imported again through `applyGltfReplacement`.
- The regression checks exported mesh/triangle counts, imported vertex/index data, rigid attachment to node 0, and preservation of the repaired two-node acyclic hierarchy after the GLB round trip.
- This exercises the same model-to-GLB and GLB-replacement functions used by `crtool gltfcheck` and the HD replacement path. It remains a synthetic integration test; it does not prove that a shipped game model or a user's HD asset loads correctly in a running game.
- Source/test commit: `a2f9c2869217af02f4d89ca1a709d6c606d830c4`. CI has been triggered by the push; build and CTest results are pending. No local build or in-game runtime test is claimed.


## Stage 15m — real-data model/GLB sweep tool (2027-01-01)

- `engine/tools/crtool.cpp`: added `crtool gltfcheck-all <dataHD dir>`. It sorts every top-level `.bin`, distinguishes model packages from unrelated binary files, and runs each model package through the production GLB export/import and rest/animation-pose comparison path.
- `gltfcheck` now includes matching standalone `<model>e*.mca` actions as well as package-embedded actions. The batch command enumerates the directory once and shares that sidecar list across each model check.
- Packages with no exportable triangle meshes are reported as skipped, not false failures. Unreadable model candidates, malformed animation sidecars, failed exports/imports and round-trip mismatches remain failures; the command returns nonzero if any model fails or no model packages are found.
- Added a guard against empty/malformed source or replacement vertex sets before nearest-vertex pose comparison.
- The repository intentionally excludes original game data. No real `dataHD` files are present in the checkout, so no real package has been run in this environment. The command is intended for the user's local game-data directory; CI can verify compilation, not the result against proprietary game assets.
- Source commit: `7fb6bec0b4546d6367fb6bf3999155572b19645d`. CI run `53142725134` was queued after the source push; build and CTest results are pending. No local build or in-game runtime pass is claimed.


## Stage 15n — two-bone animated skinning through the GLB bridge (2027-01-01)

- Extended desktop CTest `model-loader`: the recovered two-node MCM hierarchy now carries a skinned triangle with mixed weights across both bones, UVs and vertex colours, plus a translation action on node 0.
- The fixture uses the production `exportGlb` and `applyGltfReplacement` functions. It requires one exported GLB animation/channel, zero unmatched joints, preserved triangle indices, UVs, colours, bone mapping and influence weights.
- The test runs the production `computeWorld` + `skinMesh` path at frames 0, 2.5, 5, 7.5 and 10 before and after the GLB round trip; deformed positions must match within 1e-4 and remain finite. It also checks that the repaired parent tree survives.
- This closes the rigid-only test gap from Stage 15l. It is still a synthetic integration fixture, not a claim that proprietary shipped assets have been run.
- Test source commit: `24592208436a9ebd35d8247ee735eb2b03ee2d54`; explicit standard-library includes: `3925e29bbb26fa22e53fed326b02dffcebcecccd`. The first CI compile exposed that the fixture also needs the public `scene/pose.hpp` declarations; added that include in `ca3c2fbf6ccacf7553909f2483a06be511d3e0c7`. The corrected source commit triggers a fresh build/CTest run; no local build or in-game run is claimed.


## Stage 15o — stricter real-data GLB pose validation (2027-01-01)

- `crtool gltfcheck` now samples every fitting action at nine evenly spaced times including both endpoints, rather than only start/middle/end. The command is used by `gltfcheck-all` to validate the user's real `dataHD` models and companion `.mca` actions before accepting an HD replacement.
- Rejects non-finite rest-pose positions/UVs, invalid action durations, changed vertex counts during skinning, non-finite animated positions and invalid vertex deltas. Distance calculations are promoted to double before subtraction so finite float inputs cannot overflow during comparison.
- The result code now includes rest-pose deviation as well as animated deviation. When vertex order differs, the failed direct-index comparison is discarded before nearest-vertex matching, so the reported rest error reflects the actual fallback mapping.
- No changes to the runtime camera path, camera interpolation, battle pose rendering, HD assets or external music.
- Source commits: `3fd339653596950d33103a13af538089b5568945`, `49be901ab42f1b52e8e53c61d8f6879a6acaaa69`, `3e5e7c8418e7719c577ca5b2b6e8bc92d81090f2`, `1dae143ac45c7cd8e8627f998a50fba32ab08250`. CI build/CTest is pending; this repository does not contain proprietary game data, so no real `dataHD` sweep is claimed.


## Stage 15n correction — four-slot influence fixture layout (2027-01-01)

- CI diagnostics on Linux showed the GLB importer was correctly collapsing duplicate joint references; the synthetic test input was malformed. `Mesh::influenceBone` and `influenceWeight` are four slots per position, but the fixture had packed the six active values contiguously as pairs. That left the third position with zero weights and padding values in the wrong positions.
- Corrected the fixture to store `{0,1,0,0}` bone slots and two weights plus two zero padding values for each of the three positions. This now represents the intended 75/25, 50/50 and 25/75 two-bone blends.
- Removed temporary array dumps and retained per-assertion failure messages. No runtime skinning, GLB import/export, camera or presentation source was changed.
- Fixture correction commit: `f97eb6ed6b470ca3215867833ee0705cefa1c2d5`. CI/CTest for the corrected fixture is pending; no pass is claimed yet.


## Stage 17a — resume, modal-input, viewport bars and Android diagnostics

- `menus.cpp`: answering No to the Progress Tracker now leaves `resume.dat` intact; the existing save and Reset Data paths remain responsible for ending the resume point.
- `scene_fx.cpp` / `menus.cpp`: added `dropHeldInput` when Options or the manual opens. A held skip cannot be reacquired by keyboard repeat while either modal is open; pad direction, touch-pad, drag and pending tap state are released.
- `renderer.cpp`: black bars are cleared in every layout, with zero-area bars still skipped. No camera, projection, or trajectory logic was changed.
- `main.cpp`: Android now writes `chaosrings.log` in the game folder (iOS keeps its game-folder log; desktop keeps the profile log); capture and test runs remain excluded.
- `vk_device.cpp`: log effective Vulkan swapchain dimensions, window pixel dimensions, surface transform and present mode when the extent/transform changes.
- Adapted from upstream commits `915ada0` (resume), `f122584` (held input), `7e64ba3` (bars), and `996fc5b` (Android/Vulkan diagnostics). The fork's camera and renderer-specific code paths were preserved.
- Verification: source-level guards checked during patch creation; CI not yet run for this commit. No game-data runtime test is claimed.


## Stage 17b — independent Vita / Android asset switches

- Added explicit `vitaNone` / `androidNone` state and preserved the automatically discovered `vita/` / `android/` folders separately from user-selected paths. An explicitly disabled add-on is no longer silently reopened on the next start.
- Options now displays the discovered folder name, a selected folder, or Off / (next start), and Left / Right switches the add-on without destroying its configured path. On Android, where there is no folder picker, Enter also toggles the add-on.
- A standalone Vita or Android copy remains usable as the game's primary data even when the corresponding add-on setting is off; the off switch only suppresses overlay assets when another game data source exists.
- The selected folder clears the off state; settings.ini stores `vita=none` / `android=none` explicitly. No asset decoding, model, music, or camera code changed.
- Adapted from upstream commit `6ac07e4`, including its later MSVC-safe static `addOnPick` adjustment.
- Verification: source-level state and startup paths reviewed; CI not yet run for this commit. No game-data runtime test claimed.


## Stage 17c — Esc / Android Back confirmation before exit

- Reused the fork's existing `resetAsk == 4` Quit Game state rather than adding a second competing prompt state. The title's Quit plate and Esc / Android Back on the field or title now open the same question.
- Yes posts SDL_QUIT; No, a second Esc / Back, or the controller's cancel button dismisses it. D-pad / keyboard directions move the Yes/No cursor; mouse/touch presses are resolved on release over the plates.
- The prompt drops held inputs, prevents the field menu/player/scene skip from running behind it, and draws over the complete window including side bars. The window-close button and model viewer's Esc retain immediate close behavior; the controller's cancel button does not initiate a prompt.
- The Options Quit Game path keeps its existing UI and now shares the same answer handling. No camera, trajectory, render projection or field-camera logic was changed.
- Adapted from upstream `a2d159c`; adapted to the fork's pre-existing `resetAsk == 4` state.
- Verification: source-level routing reviewed; CI not yet run for this commit. No game-data runtime test claimed.

- Follow-up to Stage 17c: the existing Options confirmation board now darkens the full viewport too, including the side bars; README's keyboard help now documents the new Esc / Android Back confirmation. This preserves the same whole-frame behavior for both entry points.


- Stage 17b UI follow-up: corrected the Vita/Android Assets hints so desktop clearly says Left / Right toggles On/Off, and Android shows the discovered `vita/` / `android/` source plus its Enter toggle instructions. Updated only the four corresponding catalog entries in the German, Spanish, French and template catalogs in this commit; the remaining catalogs follow in the next commit.

- Stage 17b UI follow-up complete: the Japanese, Korean, Russian, Simplified Chinese and Traditional Chinese catalogs now use the same four On/Off hint entries as upstream. All eight locale catalogs plus `template.pot` have been updated without replacing unrelated translations.

## Stage 17d — readable disabled Options rows (2027-01-01)

- Raised disabled option-row alpha from 45% to 85%, matching upstream `4f3bcfc` so unavailable controls remain legible over the light bars.
- The upstream selected-button label colour change was already present in the fork's `MenuPainter::button`; it was not copied again.
- One-line adaptation in the fork's modified `engine/src/app/scene_fx.cpp`. No menu layout, control state, camera, projection, or animation path changed.
- CI/runtime verification is pending for this adaptation.

## Stage 17e — AMD FSR 4 cooperative-matrix features (2027-01-01)

- Adapted upstream `cc9b0a4` and `1ceca051` within the existing `Fsr4` feature-query path: query and enable `VK_KHR_cooperative_matrix` and `VK_EXT_shader_float8` only when advertised by the AMD GPU.
- When the GPU also exposes `VK_EXT_cooperative_matrix_maintenance1` and its conversion feature, enable it for device creation and set `FFXVK_COOPMAT_MAINTENANCE1=1` for the Linux `ffx-vk-linux` bridge without overwriting an existing user value.
- Updated the FSR 4 fallback message to identify the Linux bridge requirement. The existing FSR 4 loader, FSR 3 path, `vk_device.cpp`, camera/render paths and HD renderer were not replaced.
- Compile/CI verification pending; no RX 9000 hardware runtime test is claimed.

## Stage 17f — FSR 3 push descriptors at one-level mip sizes (2027-01-01)

- Adapted the two `vk_fsr3.cpp` fixes from upstream `cc9b0a4`: create all six SPD mip views when the image's requested mip count is automatic (`mips <= 0`), including a 1x1 image whose actual mip count is one; and include immutable sampler bindings 1000/1001 in each pushed descriptor set.
- This prevents the FSR 3 compute path from omitting the one-level SPD views or leaving immutable sampler bindings absent from a push-descriptor update.
- Only `engine/src/gfx/vk_fsr3.cpp` changed; `vk_device.cpp`, camera/render paths, and the custom menu/texture code were not changed.
- CI/CTest pending; no GPU runtime result is claimed.


## Stage 17g — Vulkan host visibility for pixel readback (2027-01-01)

- Adapted the narrow readback synchronization fix from upstream `cc9b0a4` in `engine/src/gfx/vk_device.cpp`.
- After `vkCmdCopyImageToBuffer`, add a `VkBufferMemoryBarrier` from transfer-write to host-read before submitting/waiting for the one-time command buffer and copying from `readback_.mapped`. A fence alone does not provide the required memory dependency for host visibility.
- This only affects the explicit pixel-readback path used by capture/readback consumers. It does not change rendering, frame pacing, camera paths/trajectories, projection, or animation.
- No local Vulkan runtime test was run. Cross-platform compile/CTest and capture readback behavior require CI and runtime verification; no hardware readback pass is claimed.


## Stage 17h — DLSS size recovery and MetalFX instance exports (2027-01-01)

- `vk_dlss.hpp/.cpp`: distinguish a resolution-specific DLSS creation failure from persistent NGX/driver failures. When the output size or upscale ratio changes, clear only the size-specific failure so the next frame retries DLSS at the new dimensions.
- `vk_device.cpp`: trigger that retry on target-size and ratio changes. Other DLSS failures (initialization, unsupported GPU/driver, evaluation failure) remain reported and are not cleared by this path.
- `vk_metalfx.hpp/.mm` and the Apple instance-create path in `vk_device.cpp`: declare Metal-device and command-queue exports through `VkInstanceCreateInfo::pNext`, as required before `vkExportMetalObjectsEXT` retrieves them. Existing texture export and MetalFX scaling code remain unchanged.
- No camera, projection, trajectory, render transform, or animation logic changed. This is source integration only; macOS/Windows/Linux/Android CI and Apple MetalFX runtime verification remain pending.


## Stage 17i — Break badge popup uses its own atlas piece (2027-01-01)

- Adapted the narrow rendering correction from upstream `af44bc1` in `engine/src/app/battle.cpp`: the enlarged Break badge now samples its own label region (`192/256, 120, 64, 64`) instead of the doubled HD-atlas coordinates that pointed at the neighbouring item-icon region.
- The fork's text labels, battle HUD drawing, combat state and custom capture tooling remain intact. Only the popup source rectangle changed; no camera paths, camera interpolation, scene transforms, or character animation were touched.
- No local screenshot/runtime capture was run. CI compile/CTest and an in-game Break popup visual check remain pending.


## Stage 17j — Vulkan allocation, pipeline and descriptor failure paths (2027-01-01)

- `createHostBuffer` now checks buffer binding as well as allocation/mapping, and releases partial resources on failure. The buffer is destroyed before potentially bound memory is freed.
- Dynamic vertex-ring growth now creates the replacement first; an allocation failure leaves the existing ring intact. The old ring is retired only after the new buffer and mapping are ready.
- Mesh upload releases its vertex range if allocating the index range fails, instead of leaking an unowned allocation from a non-live mesh slot.
- Draw submission now skips a quad/mesh when its pipeline or descriptor set could not be bound. A failed descriptor allocation clears the slot instead of leaving an invalid handle or drawing with stale state.
- MSAA selection now checks the actual intersection of supported colour/depth sample-count flags, not only the largest supported count.
- Filtering changes now construct all replacement samplers before retiring the current set; on partial failure, the temporary samplers are destroyed and the current filtering remains active for a later retry.
- These are targeted adaptations of upstream `cc9b0a4` to the fork's renderer and resource arenas. No whole-file replacement and no camera, projection, trajectory, render transform, or animation changes.
- No local Vulkan runtime test was run. Cross-platform CI/CTest and deliberate GPU-allocation failure testing remain pending.


## Stage 17k — Vulkan target allocation and surface recovery (2027-01-01)

- `createTarget` and `createSceneTarget` now publish their dimensions only after every required image and view has been created. Partial target sets are destroyed on failure.
- If the full-size target cannot be made, `beginFrame` skips the frame and submits an empty batch to signal the fence it already reset. If only the temporal scene target fails, that frame falls back to the ordinary full-size pass and leaves the upscaler off for that frame.
- `createSwapchain` now checks the surface-capabilities query before reading its output; a lost surface is marked stale. A failed replacement retires the previous swapchain rather than continuing to acquire from an obsolete one.
- `recreateSurface` now keeps the stale state when SDL cannot create a replacement. The following frame retries; repeated failures do not spam the log.
- Adapted narrowly from upstream `cc9b0a4` to the fork's frame-fence and offscreen-rendering flow. No camera, projection, trajectory, render transform, or animation logic changed.
- No local Vulkan runtime test was run. Cross-platform CI/CTest and deliberate out-of-memory / surface-loss runtime verification remain pending.


## Stage 17l — recover frame fence and acquired image after submit refusal (2027-01-01)

- `endFrame` now treats command-buffer end or graphics-queue submission failure as a discarded frame instead of continuing to present it.
- The discard path submits an empty batch against the frame fence; when an image was acquired, it also consumes the acquire semaphore and marks the swapchain dirty so the acquired image is retired with that swapchain.
- The failed frame is not presented and `haveFrame_` remains false. If the device is lost, the fallback submission is naturally reported by the existing Vulkan error path.
- Adapted to the fork's fence and present-semaphore handling; no camera, projection, trajectory, render transform, or animation logic changed.
- No injected queue-submit/device-loss test or hardware runtime test was run. Cross-platform CI/CTest remains pending.


## Stage 17m — roll back unsubmitted asynchronous Vulkan texture batches

- The fork batches texture copies and glyph-outline compute work asynchronously, unlike upstream's synchronous one-image upload. A failed command-buffer end or queue submission previously left staging ranges occupied and could leave live texture slots referring to images whose upload/compute commands never executed.
- Each texture slot receives a monotonically increasing upload token. The active upload slot records (texture index, token) pairs for both decoded texture uploads and generated glyph-outline images.
- On end/submit failure, the batch now frees its staging ranges and destroys only texture records whose generation still matches that failed batch. A slot reused after the original record was released cannot be accidentally destroyed by a later rollback.
- A successful submission clears the pending rollback list; staging allocations remain owned by the submitted slot until its fence is reclaimed. A threshold-triggered flush failure now returns texture id 0.
- This is an adaptation for the fork's asynchronous upload slots and deferred resource lifetimes; no whole-file upstream replacement, camera, projection, trajectory, render transform, or animation changes.
- No forced Vulkan queue-submit failure or GPU runtime test was run. Cross-platform CI/CTest remains pending.


## Stage 17n — Vulkan depth-only dynamic rendering format compatibility

- Removed the pipeline's `stencilAttachmentFormat` declaration even when the selected depth format is D24S8. The fork's dynamic-rendering passes supply `pDepthAttachment` only and do not provide `pStencilAttachment`; declaring a stencil format anyway is incompatible unless unused attachments are explicitly enabled.
- Preserved the selected depth format, depth aspect barriers, and all depth testing/writes. This changes pipeline compatibility metadata only, not depth values, camera transforms, projection, trajectories, or animation.
- Adapted the narrow fix from upstream `cc9b0a4`. No local GPU validation-layer run was performed; CI compile/test and runtime validation remain pending.
