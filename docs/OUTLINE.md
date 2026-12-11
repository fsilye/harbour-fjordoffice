# FjordOffice: outline of a Sailfish OS port of Euro-Office Mobile

Package `harbour-fjordoffice`. Researched 11 December 2026. Target: Jolla Phone (2026), aarch64 only.

## Summary

Port the **editors**, not the Android app. Euro-Office has already separated its mobile editors into a platform-neutral engine in C++ and JavaScript and a native UI per platform. We reuse the engine unchanged and write a new Silica UI, as Euro-Office plans to do for iOS.

The port looks feasible on 64-bit phones. The first step is a small test on the phone that decides whether to continue.

## What exists upstream

| Repository | Contents | What we do |
|---|---|---|
| `core` | File conversion, V8 JavaScript host, page rendering | Use the prebuilt Linux arm64 package |
| `sdkjs`, `sdkjs-forms` | Document model, layout, editing | Use unchanged |
| `editors-engine` | `eo::Document` (C++) and the `eoEngine.*` commands; about 9,000 lines | Use unchanged, send fixes upstream |
| `editors-android` | JNI binding (about 450 lines), engine API (about 2,600) and editor UI (about 13,900) in Kotlin | Rewrite in C++ and QML, with this as the reference |
| `documents-app-android` | Files, accounts, storage; a fork of ONLYOFFICE Documents 9.3.1 | Do not port; use only as a reference for Nextcloud |
| `MobileEditors` | Pins matching versions of all the above | Pin one commit of this |

Upstream is early: one release, 0.1.0-alpha.1 (29 October 2026). Its README says the Android editors open, edit, save and co-edit documents, spreadsheets, presentations and PDFs. The engine commands can change without notice, so we pin a commit and update on purpose.

## Why it should work on Sailfish OS

| Requirement | Found |
|---|---|
| Engine on ordinary Linux | Yes. Upstream builds and tests it on Linux |
| Prebuilt `core` for Linux arm64 | Yes, public, for the exact commit `MobileEditors` pins |
| C library | Package needs glibc 2.38 or older; the Sailfish 5.1.0.11 target has 2.41 |
| C++ library | Package needs GLIBCXX 3.4.32 (GCC 13); the SDK compiler is GCC 13.4. The phone's own library is still to be checked |
| 32-bit ARM | No. The V8 build supports only x64 and arm64 |

Consequences:

- **aarch64 only**, which is what we want. The SDK emulator (i486) cannot run the engine, so UI testing needs the phone.
- `libatomic.so.1` is needed but is not on Harbour's list of allowed libraries, so we ship it with the app.

The engine test passes on Linux x64 and arm64 in GitHub Actions, with and without JIT, and so do the 47 regression tests of `editors-engine` (x64). It also passed on the Jolla Phone, in the sandbox.

## Architecture

```
Silica UI (QML)
   |
DocumentView, SheetView      QQuickItem: tiles, gestures, cursor, keyboard
EditorController             state and commands for QML
   |  queued signals
EngineThread                 the only thread that touches the engine
   |
eo::Document                 editors-engine, unchanged
   |
core (V8, x2t, graphics) + sdkjs
```

| Android | Sailfish OS |
|---|---|
| `DocumentJni.cpp` | `src/engine/`: direct C++ calls, no JNI |
| `EditorEngine`, `EditorDocument`, `EditorState` | `EngineThread`, `EditorController`, `EditorState` (JSON) |
| `DocumentView.kt`, `SheetView.kt` | C++ `QQuickItem`s that draw `QImage` tiles as textures |
| `InputConnection` | `inputMethodEvent()` to `setComposingText` / `commitText` |
| Format panels, dialogs | Docked toolbar, pulley menus, Silica pages |
| `CoEditingConnection` (socket.io library) | Small socket.io client over WebSocket, on its own thread |
| File manager, accounts | New QML pages, Sailfish pickers, Nextcloud |

Design points:

- **One engine thread.** Layout, editing and drawing share it. The UI scrolls on cached tiles and never waits for the engine.
- **Writable runtime folder.** The engine writes its code cache and slide themes beside `sdkjs`, but `/usr/share` is read-only. We create a folder under `~/.local/share` that links to the installed files.
- **Conversion inside the process.** Android does this already; on Linux the engine starts a separate `x2t` program. The prebuilt package exports what we need; the engine itself needs a small change, which we offer upstream. Since version 0.6 our part of it starts the app's own program once more to convert: damaged files made the converter run forever or fill the memory, which can't be stopped inside the app.
- **Safe saving.** Write to a temporary file, then replace the original. Keep a recovery copy while editing.
- **Look.** As native as possible: Silica and system icons, with Euro-Office's app icon and document colours. Euro-Office's symbol is a Material icon by Google (Apache-2.0), so using it is allowed. No icons from ONLYOFFICE, which are CC BY-SA.

## Project conventions

Taken from FjordTalk, Hockey Live and the `sailfishos-app` skill (copied to `.claude/skills/`):

- CMake, C++17, Qt 5.6, Silica. Same folders as FjordTalk: `src/{core,network,models,platform}`, `qml/{components,pages,cover}`, plus `src/engine`.
- `AGENTS.md` with the rules, and `CLAUDE.md` pointing to it.
- English and Norwegian Bokmål from the start.
- New features raise the minor version, fixes the patch version; each has a changelog entry.
- Sailjail: `Internet;Documents;Downloads;Pictures;RemovableMedia`, and `Camera` from stage 21.
- `Requires:` without version numbers. FjordTalk's spec has one with a version, which Harbour rejects.
- Own libraries in `/usr/share/harbour-fjordoffice/lib`, with rpath set and excluded from Provides and Requires.

From FjordTalk we can reuse your own code: Nextcloud login and WebDAV, accounts, settings, app lock, and opening links over D-Bus. Its lesson about never using `QSslSocket` on the main thread applies to co-editing.

## Milestones

The full plan is in [ROADMAP.md](ROADMAP.md): 50 stages, from an engine test to version 1.0.

Stages 1 and 2 test the engine on the phone and decide whether to go on. [STAGES-1-6.md](STAGES-1-6.md) has the steps and limits.

## Build and distribution

The SDK builds only our code and the engine binding. `core` comes as a prebuilt package, checked against its SHA-256 and kept in our own copy, since we do not control how long upstream keeps it. `sdkjs` is built in GitHub Actions. Building V8 ourselves takes hours and is needed only if the prebuilt package fails.

| Channel | Assessment |
|---|---|
| GitHub Releases, OpenRepos | Start here |
| Harbour | Possible. Run the validator from stage 4 on |
| Chum | Unlikely: it builds everything from source, including V8 |

Expected installed size is about 250-300 MB: the libraries are about 185 MB on Android and 260 MB in the Linux package, some of which we can drop, and `sdkjs` is 78 MB. Compressed, perhaps 80-110 MB. I found no size limit in the Harbour FAQ, but ask before relying on that.

## Licence and name

- **The app must be AGPL-3.0**, because it links to `core` and `sdkjs`. FjordTalk's Apache-2.0 does not work here, but your own FjordTalk code can be included.
- **Source code:** every release must offer the full matching source, including the pinned `core` and `sdkjs`.
- **ONLYOFFICE's extra terms** are in `core`'s licence. Keep all notices, state that the app is modified and when, and say visibly in the app that it is based on ONLYOFFICE by Ascensio System SIA. The current text has no requirement to show the logo, and it gives no right to use their trademarks.
- **The dispute:** in March 2026 ONLYOFFICE accused Euro-Office of breaking its licence. It has since changed the licence, and Nextcloud said in August that Euro-Office would follow the new text. The matter was reported as resolved in June. I found no lawsuit, and no published agreement.
- **Name:** use our own, with neither "Euro-Office" nor "ONLYOFFICE" in it. "Based on Euro-Office" in the description is a factual statement. I found no Euro-Office trademark policy, so ask them.
- **Silica is not open source.** AGPL has an exception for system libraries that should cover it, but that is a reading, not a ruling.

This is not legal advice.

## Main risks

| Risk | Effect | Response |
|---|---|---|
| Sailjail blocks V8's JIT | Slow, possibly unusable | Tested first, in stage 2 |
| Too much memory for large files | App is closed by the system | Measured in stage 2; one document at a time |
| Keyboard input with suggestions | Wrong or doubled text | Early tests in stage 15 with Norwegian and Finnish keyboards |
| Upstream changes engine commands | Breakage on update | Pinned commit, and the engine's own tests on every update |
| Co-editing needs the same `sdkjs` as the server | Damaged documents | Compare versions; refuse to join if they differ |
| Size of the editor UI | Project stalls | Usable releases along the way |

## Working with Euro-Office

- Tell them about the port early, through an issue you write. Ask about the name and about a Linux arm64 engine build.
- Their AI policy applies to anything sent to them: declare AI use, add an `Assisted-by:` line to commits, and have a person review and submit it.

## Decisions needed

1. The name. "FjordOffice" is only a suggestion.
2. Is AGPL-3.0 acceptable?

## Sources

- Code: [MobileEditors](https://github.com/Euro-Office/MobileEditors), [editors-engine](https://github.com/Euro-Office/editors-engine), [editors-android](https://github.com/Euro-Office/editors-android), [documents-app-android](https://github.com/Euro-Office/documents-app-android), [core](https://github.com/Euro-Office/core)
- [Euro-Office AI policy](https://github.com/Euro-Office/.github/blob/main/AI_POLICY.md)
- [ONLYOFFICE's accusation, March 2026](https://www.onlyoffice.com/blog/2026/03/onlyoffice-flags-license-violations-in-euro-office-project-by-nextcloud-and-ionos)
- [Nextcloud's answer, updated August 2026](https://nextcloud.com/blog/euro-office-license-compliance-and-what-open-source-means/)
- [Wikipedia: Euro-Office](https://en.wikipedia.org/wiki/Euro-Office) (dispute reported as resolved, citing Heise)
- [Harbour validator](https://github.com/sailfishos/sdk-harbour-rpmvalidator), [Harbour FAQ](https://harbour.jolla.com/faq)
