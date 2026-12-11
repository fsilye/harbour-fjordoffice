# Measurements on the phone

## Version 0.10, 11 December 2026

Not on the phone yet. On the laptop, a sheet of 28 columns, at 7.5 pixels per mm:

| | 5 000 rows | 50 000 rows |
|---|---|---|
| Opened in | 1.2 s | 3.7 s |
| A tile of 512 × 512 pixels, drawn before | 7 ms (22 ms without `KeepFonts`) | the same |
| The first tile among 64 rows never shown | 70 to 170 ms | not measured |

## Version 0.12, 11 December 2026

On the laptop only. PDFs are opened without `sdkjs`: the sample, 6 pages, in 23 ms, and its first page is drawn at 800 pixels' width in 31 ms. Until then just one of its pages was shown, so the times for PDF under version 0.5 are for that one.

## Version 0.7, 11 December 2026

The 94 pages of the long text document scroll smoothly, with the page number. Not noted yet: "Drawing a page" and "Memory, at most" from the app's details.

## Version 0.5, 11 December 2026

Jolla Phone (2026), 12 GB, inside the sandbox. Read from the app ("Opened in", "All pages after"), one reading each. Not noted: whether a document had been opened before, and whether the time includes starting the engine.

| Sample | Opened in | All pages after | Laptop, 0.5 |
|---|---|---|---|
| Text document, 1 page | 2.7 s | | |
| Long text document, 94 pages | 1.5 s | 4.9 s | 0.7 s / 2.0 s |
| Spreadsheet | 2.4 s | | |
| Presentation, 7 slides | 3.1 s | | |
| PDF, 1 page | 3.3 s | 3.5 s | |

Against the limits of stage 2:

| Measurement | Limit | Result |
|---|---|---|
| Open 1 page, second time | under 3 s | 2.7 s: within, with little to spare |
| Open 95 pages, first page ready | under 5 s | 1.5 s: well within |
| One typed letter, until drawn | under 100 ms | not noted; version 0.4's engine test logged it |
| Peak memory, 95 pages | under 800 MB | not noted; the same log has it |

V8's JIT most likely works in the sandbox: the phone lays out the long document faster than the laptop does without JIT (4.9 s against 7.2 s).
