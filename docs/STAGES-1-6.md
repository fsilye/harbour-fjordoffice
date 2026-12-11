# Stages 1-6: the foundation

**Status, 11 December 2026:** stages 1 and 2 are one test, built into the app as the page "Engine test", so that it runs with the app's own sandbox and libraries and needs no SSH. It passed on the phone on 11 December 2026, in the sandbox: all samples opened and were drawn correctly; the timings are not written down yet. Stage 3 is `.github/workflows/build.yml`. Upstream sources are pinned in `versions.env` instead of submodules, and a copy of the `core` package is kept with each release. Stage 4 is version 0.4. Stage 5 is version 0.5; the page of the engine test is gone, and the test runs in the pipeline. Stage 6 is version 0.6.

Goal: the Euro-Office engine running inside an installed Sailfish app on the Jolla Phone. No document is shown on screen before stage 7.

Order: 1 → 2 → decision → 3 → 4 → 5 → 6. Stages 1 and 2 are a test and may be thrown away. From stage 3 everything is kept.

## Before we start

| Needed | Why | When |
|---|---|---|
| A place to build | Building `sdkjs` needs Docker, and building for the phone needs the SDK. Claude can run neither on this computer | Stage 1 |
| Developer mode and SSH on the phone | To copy and run the tests | Stage 1 |
| Sailfish version and memory of the phone | The SDK here is 5.1.0.11; the phone may be newer | Stage 1 |
| App name, licence, organisation name | They are in the package name, folder paths and permissions, and are hard to change later | Stage 4 |

**Recommended place to build:** a private GitHub repository with GitHub Actions, on an arm64 runner. The alternative is that you run the Docker and `sfdk` commands here yourself.

## Stage 1: Engine on the phone

**Question:** does the engine start and draw a page on this phone?

1. Write down the pinned commits: `MobileEditors` a635d1b and the versions it points to.
2. Download the matching `core` package for Linux arm64 and check its SHA-256.
3. Build `sdkjs` for the engine with upstream's own recipe.
4. Build `eo-render`, upstream's test tool, for arm64.
5. Pack these with the fonts, a font index and `libatomic` into one folder.
6. Copy the folder to the phone, check that every library is found, and render `sample.docx`.

**You do:** copy the folder, run one script, send back the output and the picture.

**Done when:** the picture shows the document with correct text and images. Also try one xlsx, pptx and pdf.

**If it fails:** a missing C++ library version can be solved by shipping that library. A crash in V8 means building `core` ourselves, which makes the project much heavier.

## Stage 2: Engine in the sandbox (go or no-go)

**Question:** does it also work under Sailjail, and fast enough?

1. Make a small test package with a `.desktop` file and the planned permissions.
2. Convert documents **inside the process**. The usual way starts the separate program `x2t`, partly through a shell, which the sandbox may not allow. The functions we need are exported by the prebuilt package.
3. Run with V8's JIT on. If that is blocked, run with `--jitless`, which needs no rebuild.
4. Measure with a 1-page and a 95-page document: opening the first and second time, drawing a page, typing one letter, and peak memory.

**You do:** install the package, run the script, send back the log.

| Measurement | Go | Think again |
|---|---|---|
| Open 1 page, second time | Under 3 s | Over 6 s |
| Open 95 pages, first page ready | Under 5 s | Over 10 s |
| One typed letter, until drawn | Under 100 ms | Over 250 ms |
| Peak memory, 95 pages | Under 800 MB | Over 1.5 GB |

These limits are proposals. For comparison, upstream measured 26 ms for Enter on page 1 of a 95-page document on a desktop computer, without drawing.

**Done when:** the numbers are in `docs/MEASUREMENTS.md` and you have decided. If it works only without JIT and typing is slow, a viewer may still be worth making.

## Stage 3: Build pipeline

**Result:** one CI run turns the repository into an installable RPM.

1. Create the repository: pinned upstream sources as submodules, `AGENTS.md`, `CLAUDE.md`, licence and notices.
2. Keep our own checked copy of the `core` package, since upstream may remove it.
3. CI job 1 builds `sdkjs`, and is skipped when its version has not changed.
4. CI job 2 runs the engine's own regression tests on Linux.
5. CI job 3 builds the RPM for aarch64 with the Sailfish SDK image.
6. CI job 4 makes the source archive that AGPL requires: our code and the exact upstream sources.
7. List what the package contains and remove libraries we do not use.

**You do:** create the repository and approve the first push.

**Done when:** a clean run gives an RPM and a source archive, and the engine tests pass.

## Stage 4: App skeleton (version 0.4)

**Result:** an app that installs, starts and looks like a Sailfish app, but opens nothing yet.

1. CMake project, spec file and `.desktop` file from the `sailfishos-app` skill, in FjordTalk's folder structure.
2. Start page with an empty "Recent documents" list and a pulley menu.
3. Cover, icon, and English and Norwegian texts.
4. About page: version, AGPL-3.0, link to the source, "modified version, based on ONLYOFFICE by Ascensio System SIA", and the third-party licences.
5. Private libraries in `/usr/share/<package>/lib`, with the right rpath.
6. Run the Harbour validator and fix what it reports.

**You do:** choose the name, look at the icon and start page, install and try it.

**Done when:** it starts from the app grid, and the validator has no errors we cannot explain.

## Stage 5: Engine inside the app (version 0.5)

**Result:** the app opens a built-in sample and shows its page count.

1. `EngineThread`: the only thread that touches the engine. Requests go in and results come out as signals.
2. Runtime folder under `~/.local/share`: links to the installed files, with room for the code cache and slide themes. It is renewed when the app is updated.
3. Font index from the bundled fonts and the phone's own, rebuilt when the fonts change.
4. `EditorController` for QML: state (starting, opening, ready, failed), page count, page sizes.
5. The engine starts only when a document is opened, so that the app itself starts quickly.
6. Clean shutdown, also while a document is opening.
7. Unit tests for the state parsing and the runtime folder.

**You do:** open the sample, close the app while it is opening, then update the app and open it again.

**Done when:** the page count is right, the interface never freezes, and 20 openings in a row do not make memory grow steadily.

## Stage 6: Errors and robustness (version 0.6)

**Result:** bad files give a clear message. This matters because a crash during conversion takes the whole app with it.

1. Turn the engine's error codes into messages: damaged, unsupported, password needed, no space, no access.
2. Set of bad test files: empty, cut off, wrong extension, huge, encrypted.
3. If the app crashed while opening a file, say so at the next start and do not open that file automatically.
4. Remove temporary files after closing and after a crash.
5. Cancel button for slow files. The result is thrown away if the engine cannot stop.
6. Offer the small engine change for in-process conversion to Euro-Office. You review and send it.

**You do:** try a few of your own difficult files.

**Done when:** no file in the test set crashes or hangs the app. If one still does, decide whether conversion should move to a separate helper process.

**Decided:** conversion moved to a separate process in 0.6. Of 318 bad files none crashed the app, but one ran forever and two filled the memory. After the change, 972 public test documents from Apache POI, many of them damaged on purpose, went through the app's code on Linux without a crash or a hang.

## After stage 6

Stage 7 draws the pages on screen. It is version 0.7; see [ROADMAP.md](ROADMAP.md).
