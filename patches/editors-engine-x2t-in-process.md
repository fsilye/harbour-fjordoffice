# Proposal to Euro-Office/editors-engine

**Title:** Let other platforms than Android supply their own X2T_Convert

On Android the engine converts documents by calling `X2T_Convert` instead of starting the `x2t` program. This change makes that route available elsewhere, with the compile definition `EO_X2T_IN_PROCESS`. Nothing changes for builds that don't set it.

**Why.** We are porting the mobile editors to Sailfish OS, where apps run in a sandbox and the store doesn't accept extra programs in the package. The app has to supply the conversion itself.

**What changes.** Three `#ifdef __ANDROID__` in `src/Document.cpp` become `#if defined(__ANDROID__) || defined(EO_X2T_IN_PROCESS)`: the declaration of `X2T_Convert`, `ConvertWithX2t` with `RunX2t`, and the call to `CDocBuilder::SetX2tConverter`.

**What the embedding app does.** It defines `X2T_Convert(int argc, char* argv[])` itself, because core's Linux library doesn't export it. Ours runs the conversion in a second process of the app, with a memory limit, so that a damaged file can be cancelled.

**Tested.** On Linux x86-64 and arm64 the engine's own tests pass with the definition set. On a phone with Sailfish OS 5.1 (arm64) text documents, spreadsheets, presentations and PDFs open.
