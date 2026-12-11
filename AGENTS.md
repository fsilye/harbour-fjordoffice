# Rules for this project

## Facts

- **What:** FjordOffice (`harbour-fjordoffice`), a port of the Euro-Office mobile editors to Sailfish OS, aarch64 only. Plan: `docs/OUTLINE.md`, `docs/ROADMAP.md`, `docs/STAGES-1-6.md`.
- **Licence:** AGPL-3.0-only. Every source file starts with the copyright line and the SPDX line. Keep `NOTICE`, the About page and the licence texts (`tools/make-payload.sh`) complete: ONLYOFFICE's additional terms ask for the origin, a notice of modification with its date, and the licence to be easy to find in the app.
- **Names:** "Euro-Office" and "ONLYOFFICE" only to say what the app is based on. No artwork from them; system theme icons or our own.
- **Toolchain:** Qt 5.6, C++17, Silica, CMake. No `QStringView`, `QRandomGenerator` or `QOverload`.
- **Versions:** roadmap stage N is version 0.N, fixes are 0.N.1, 0.N.2. Each updates `Version:` in `rpm/harbour-fjordoffice.spec` and adds an entry at the top of `rpm/harbour-fjordoffice.changes`.
- **Texts:** English with `qsTr()`, and Norwegian Bokmål; both files in `translations/`.
- **Sailjail:** ask only for permissions that are used. The app writes only to its own folders (`io.github.fsilye/harbour-fjordoffice`) and the ones it has permission for. Harbour accepts only unversioned `Requires:`.

## Layout

| Path | Contents |
|---|---|
| `src/` | The app's C++; `src/engine/` is what touches the engine |
| `qml/` | `pages/`, `components/`, `cover/` |
| `engine-test/` | The engine library, its test, and x2t inside the process. Built on Linux, not in the Sailfish SDK |
| `patches/` | Our changes to Euro-Office's code, as few as possible |
| `tools/` | Fetching, packing and testing; `render-icon.py` draws the icons |
| `versions.env` | The upstream commits and checksums. Change them together |
| `payload/` | The ready-made engine, put here by the build; not in git |

## Building

- Let GitHub Actions build. Upstream's parallel `sdkjs` build needs more memory than a 16 GB laptop has to spare.
- The engine must not need a newer glibc or libstdc++ than the phone has; `tools/make-payload.sh` checks it.
- Give the engine absolute paths: it keeps them in links and the font index.
- `LC_NUMERIC` must be `C` in the app: the engine reads numbers with a decimal point.
