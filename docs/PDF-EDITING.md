# Editing PDFs

Stages 26, 27 and 34 of the [roadmap](ROADMAP.md) (the last one comes after the Nextcloud stages 28, 29, 32 and 33, presentations in 30 and spreadsheet cells in 31). This is how they are built.

## What is there already

The pinned editors-engine (`8e60cfab`) has sdkjs' PDF editor: `src/pdf.js`, started by `Document::OpenPdf`. `Document::Open` uses it for every PDF that isn't an ONLYOFFICE form. In it, sdkjs reads the PDF through core's reader, as x2t does, and the engine draws the pages with the same reader. sdkjs draws its own objects on top: annotations, form fields, and added pictures, shapes and text boxes.

`pdf.js` gives the same `eoEngine` interface as the other editors (`getState`, `mouse`, `select`, `keyDown`, `enterText`, `undo`, `copy`), plus what PDFs need:

| Group | Functions |
|---|---|
| Annotations | `markup(kind, colour)`, `startInk(colour, width, opacity)`, `stopInk`, `startInkEraser`, `addFreeText(page, x, y)` |
| Comments | `getComments`, `addComment`, `replyComment`, `resolveComment`, `deleteComment`, `gotoComment` |
| Forms | `selectFieldOption`, `placeImage`, state `pdf.field` |
| Pages | `insertPage`, `deletePage`, `rotatePage`, `editPage`, `canEditPage`, `insertShape` |
| Saving | `savePdf`: sdkjs' changes as edit commands, which core applies to a copy of the original file |

`getState()` has a `pdf` object: the pen and the eraser, the selected annotation, whether text is selected, whether a text box has the cursor, and the field being filled.

Measured on the PC with `contents.pdf` (8 pages): opened in 0.3–0.7 s, all pages there and drawn. Highlight, strike-out, ink and a text box were saved in 0.02 s, and poppler (`pdftoppm`) shows all four. So the old note that "only a PDF's first page was there" is out of date.

## Viewing and editing

PDFs still open in the viewer (`DrawingDocument`). It is quick, needs no sdkjs, and has the contents list and links. **Edit** opens the file again in the PDF editor (`fo_set_pdf_editing(1)` before `fo_open`) and stays on the same page. XPS and DjVu files stay view-only.

| | Viewer | Editor |
|---|---|---|
| Engine | `DrawingDocument`, `fo_finished_pages()` | `eo::Document` with pdf.js |
| App | `DocumentInfo::finished` | `DocumentInfo::pdfEditor`, kind still `Pdf` |
| Contents list, links | yes | yes, from sdkjs: `getFileOutline` and the link annotations (not web addresses in plain text) |
| Saving | no | `fo_save(path, "pdf")`, the same safe replace as documents |
| Recovery copies | – | PDF, not docx (`Recovery::formatFor`) |

Editing uses the same pipeline as text documents: `TextEdit` scripts, `getState()`, and `TextSelection` for the selection and its handles. The difference is the ribbon: a PDF has the tab **Annotate** (with the group Forms), later also **Pages**, and not the text tabs. sdkjs' Word-only functions (`boundsScript`, headings, find) are not used for PDFs. The handles come from the selected areas.

## Touch

- **Tap:** selects an annotation, or puts the cursor in a text box. The keyboard comes only for a text box.
- **Hold and drag**, then the handles: select text, as in documents. Highlight, underline and strike-out work on the selection.
- **Pen and eraser** (toggles): a finger draws instead of scrolling (`InkLayer`). The stroke shows at once and goes to the engine when the finger is lifted, as mouse down, moves and up (one call), and stays on screen until the page is drawn again. Turn the pen off to scroll or zoom.
- **Text box:** put in the middle of what is on screen, with the cursor in it. sdkjs reports the cursor of a free text annotation as `cursor` in the state, not as `pdf.textBox`; `TextFormat::textBox` is either.
- **Marks** from the row use the colour chosen last (yellow, blue, red at first); the tab has the colours.
- **Form fields:** a tap fills them as in the web editor's viewer. A text field gets the cursor and the keyboard; a check box or radio button changes; a list box chooses the line tapped. A combo box opens a Silica page with its options (`pdf.field`, then `selectFieldOption`). Fields that must be filled in and are empty have a red frame (`FieldFrames`), and saving says how many are left. Two taps in quick succession count as one (`PutCursor` is replaceable).
- **Signature:** drawn with a finger on white in a dialog, saved as a PNG that can be seen through, cut to what was drawn, and put in the middle of the screen with `placeImage`, as wide on the page as on the dialog's 80 mm "paper". It is then a selected picture, which can be moved and resized.

## Stages

**26 Annotate** (0.26)
- Edit in the pulley menu for PDFs. Reopens in the editor, keeping the place and the password.
- Annotate tab: highlight, underline and strike out (colour, on the selected text); pen (colour, width), eraser; text box; delete the selected annotation; undo and redo.
- Save, keep unsaved work as a PDF copy and offer it again, save a copy as PDF.
- Test: annotations made in the app are in the file, and poppler draws them.

**27 Forms and signature** (0.27)
- Text fields typed with the keyboard; check boxes and radio buttons by tapping; list boxes by tapping, combo boxes from `pdf.field` in a Silica list; empty required fields framed in red, a notice when saving, and **Next required field** in the ribbon.
- Signature: drawn in a dialog, put in as a picture (`placeImage`), in the Forms group of the Annotate tab.
- Contents list and links in the editor too, from sdkjs (`DocumentInfo::contentsScript`, `linksScript`).
- Test: `engine-test/make-form.py` writes a form with every kind of field (`samples/form.pdf`); `tst_document pdfForms` fills it, signs it, saves it and reads the values back.
- Still open: ONLYOFFICE forms (opened in the document editor) need a decision: view them as PDFs, or fill them as forms.

**34 Edit pages**
- Page text (`editPage`, then the text tools of documents), pictures from the gallery and the camera, shapes.
- Add, delete and turn pages (`insertPage`, `deletePage`, `rotatePage`), with a Pages tab.
- Test: the changed PDF opens correctly in another reader.

Comments on PDFs belong with the other comments (stage 45). The engine's functions are already there.

## Found while building 0.26

- sdkjs' eraser is its ink drawer too: `isInkDrawerOn()` is true with the eraser, so the pen is "ink and not eraser".
- pdf.js' `afterSave()` resets the undo history's saved point but not `isDocumentModified()`: the worker sets it to false after saving into the file. A fix for upstream.
- sdkjs gives no selection bounds (`GetSelectionBounds`) in PDFs: the handles come from the first and last selected area.

## Found while building 0.27

- pdf.js opens a PDF with the restriction `OnlyForms`: then fields are filled. With `None`, which Edit used to set, sdkjs designs the fields instead (taps select them). Edit now sets `OnlyForms` for PDFs.
- Core's PDF reader keeps its settings in one global object (`globalParams`), made and deleted by each `CPdfReader`. A second reader beside the editor (tried for links) broke the editor's saving, so there is only one.
- sdkjs' `GetLinks` gives nothing in the editor (core's link list is commented out there), but the link annotations keep their actions in `_triggers.MouseUp.Actions`: GoTo with `GetPageIdx()` and `rect.top`, URI with `uri`.
- A widget's `GetRect()` is in points from the page's top left, before the page is turned.

## Risks

- **Memory and speed on the phone:** the editor loads sdkjs (as for documents) and reads each page's text when it is first touched. The viewer stays the default for that reason. Measure with a long PDF on the phone.
- **Large forms:** the fields are read again after every change (`fieldsScript`), for the frames. Measure typing in a form with hundreds of fields on the phone.
- **Pen input:** strokes are sent when the finger is lifted. If that feels slow, send them in parts.
- **Encrypted PDFs:** the editor gets the password. Check that a saved file keeps its encryption.
