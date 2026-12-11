# FjordOffice

Office documents on Sailfish OS, for 64-bit phones (aarch64). FjordOffice is a port of the [Euro-Office](https://github.com/Euro-Office) mobile editors with a native Silica interface.

**Early version:** it can't open your documents yet. It has the app's frame and an engine test, which opens, draws, edits and saves sample documents on the phone and measures the time and memory it takes. The plan is in [docs/ROADMAP.md](docs/ROADMAP.md).

## Install

Every build on GitHub makes an RPM: open the newest run under **Actions**, download the artifact `rpm`, unpack it on the phone and tap the RPM. Versions with a tag are also under **Releases**. Installing apps from outside the store must be allowed in **Settings > Untrusted software**.

## Test the engine

1. Open FjordOffice, pull down and choose **Engine test**.
2. Tap **Run the test** and keep the app open with the screen on.
3. The log and pictures are saved in `Documents/engine-test-<time>`. **Copy log** in the pulley menu copies the log.

If the app closes during the test, open it again: the log up to that point is kept. Then try **Run without JIT**.

## Build

GitHub Actions does everything (`.github/workflows/build.yml`): it builds Euro-Office's JavaScript, fetches core's prebuilt libraries, builds and tests the engine, and packs the app with the Sailfish SDK. `versions.env` has the exact upstream versions.

## Licence

GNU AGPL 3.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). FjordOffice is a modified version of, and based on, ONLYOFFICE, originally developed by Ascensio System SIA, as modified by the Euro-Office contributors. It is not made, approved or supported by either. ONLYOFFICE is a trademark of Ascensio System SIA.
