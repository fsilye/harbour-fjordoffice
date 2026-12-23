# FjordOffice

Office documents on Sailfish OS, for 64-bit phones (aarch64). FjordOffice is a port of the [Euro-Office](https://github.com/Euro-Office) mobile editors with a native Silica interface.

**Early version:** it shows text documents, spreadsheets, presentations, and PDF, XPS and DjVu files. Text documents can be edited too: typing, text format, paragraphs and lists from a ribbon, and saving. Presentations as well: their text, new, moved, hidden and deleted slides, layouts, text boxes and tables. And spreadsheets: values and formulas in the cells, with a list of the functions, saved as xlsx or copied as ods, csv and PDF. PDFs can be annotated (highlight, pen, eraser and text boxes), and PDF forms filled in and signed. Open them from the app, from the file manager, or from your Nextcloud (log in under Settings, through the web browser, so single sign-on works); saving puts a document back in Nextcloud, and a file changed there in the meantime is never overwritten silently. The plan is in [docs/ROADMAP.md](docs/ROADMAP.md), and what is left in [docs/GJENSTAAR.md](docs/GJENSTAAR.md) (in Norwegian).

## Install

Every build on GitHub makes an RPM: open the newest run under **Actions**, download the artifact `rpm`, unpack it on the phone and tap the RPM. Versions with a tag are also under **Releases**. The source code of exactly that version is beside it, as the artifact `source` or the file `...-source.tar`. Installing apps from outside the store must be allowed in **Settings > Untrusted software**.

## Build

GitHub Actions does everything (`.github/workflows/build.yml`): it builds Euro-Office's JavaScript, fetches core's prebuilt libraries, builds and tests the engine, and packs the app with the Sailfish SDK. `versions.env` has the exact upstream versions.

## Licence

GNU AGPL 3.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). The complete source code, with the libraries inside the engine, is what `tools/make-source-archive.sh` collects; every build and release has it. Whoever passes the app on has to offer it too. FjordOffice is a modified version of, and based on, ONLYOFFICE, originally developed by Ascensio System SIA, as modified by the Euro-Office contributors. It is not made, approved or supported by either. ONLYOFFICE is a trademark of Ascensio System SIA.
