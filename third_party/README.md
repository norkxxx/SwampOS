# Upstream application source

The working tree contains selected files from two projects. Their original notices are retained.

* [Notepad++](https://github.com/notepad-plus-plus/notepad-plus-plus/tree/dc2b371480f82ae25ce6a506713531a1d0edb2ac) supplies PowerEditor UTF-8 navigation and validation, language definitions and Scintilla character comparisons. See the [Notepad++ license](notepad-plus-plus/LICENSE) and [Scintilla license](notepad-plus-plus/scintilla/License.txt).
* [LibreSprite](https://github.com/LibreSprite/LibreSprite/tree/a5a7ca86279fdeb45dd6aa1c71bdc56d8491abf0/src/doc) supplies integer line and ellipse routines from the document library. See its [license](libresprite/src/doc/LICENSE.txt).

The desktop uses native controls. The original Win32 Notepad++ GUI, plug-in host and LibreSprite application framework have not been ported. Run `python3 tools/editor_imports.py` after updating the upstream source files to regenerate the language subset and integer-only raster implementation. Retain the source provenance and review distribution terms before a public release.
