# Plan: rich snippets (branch `sac_richtext`)

Snippets that keep formatting, images and files. A keyword puts every stored format on the clipboard, sends Ctrl+V, and the target application picks the one it wants. Main applications: Outlook, Word, Excel, browsers.

Status: approved, being built.

## Decisions

| # | Topic | Decision |
|---|---|---|
| 1 | Stored formats | Plain text, HTML, RTF, image, copied files. "Keep all formats" per snippet |
| 2 | Variables | Text variables, in HTML and plain text. RTF is dropped from snippets that use them. `#{cursor}`, `#{key:}`, `#{delay:}` show a warning |
| 3 | Storage | Separate files per combo. Export and backup are a zip |
| 4 | Editing | Variables are typed in the source application before copying. No rich editor in Beeftext |
| 5 | Creating | Ctrl+Alt+Shift+N captures the selection, plus a "New combo from clipboard" menu item. "Keep formatting" checkbox, ticked by default for tables and images |
| 6 | Plain-text paste | Per-application rules, plus a per-snippet override. Terminals and code editors are plain by default |
| 7 | Preview | Preview in the combo dialog, image thumbnails in picker and popup, icons for other rich snippets. Secret groups hide the preview until clicked |
| 8 | Undo | Backspace sends Ctrl+Z, then retypes the keyword |
| 9 | Files | Paths by default. "Store a copy" per snippet. Clear warning when a path is missing |
| 10 | Size | Above 10 MB, show the size per format and ask. Restore delay grows with size |
| 11 | Delivery | Everything in one delivery |
| 12 | Older versions | Export in format 10 JSON, which older Beeftext opens. Rich snippets become their plain text |

## Design

**Data.** `comboList.json` keeps its current fields; `snippet` stays the plain-text version, so search, CSV export and the cheat sheet keep working. A rich combo adds:

```json
"rich": {
  "formats": [ { "name": "HTML Format", "file": "0.bin", "size": 5120 } ],
  "keepAll": false,
  "pasteAs": "auto",
  "storeFiles": false
}
```

Data goes in `richdata/<combo uuid>/` beside `comboList.json`. Registered formats are stored **by name**, because their numeric IDs change between Windows sessions. The file format version goes from 10 to 11, so an older Beeftext refuses the file instead of silently dropping the rich data.

**Capture.** Reuse the format enumeration in `ClipboardManagerDefault::backupClipboard`. Handle-based formats (metafiles, `CF_BITMAP`, palette) can't be copied as bytes: store the DIB for images and skip the others. "Keep all" also skips formats that only point into the source application (`DataObject`, `Ole Private Data`).

**Paste.** Set all formats in one clipboard session, marked to stay out of clipboard history, then Ctrl+V. Plain-text targets and "sensitive applications" get plain text only. The legacy clipboard mode pastes plain text only.

**Variables.** Find `#{...}` in HTML even when Word has split it with tags. Escape inserted values for HTML. Rebuild the `HTML Format` header, whose offsets are UTF-8 byte positions. A rich combo used inside another combo contributes its plain text.

**Backup.** Zip of the JSON and `richdata/`, using Qt's `QZipWriter`/`QZipReader` (needs `Qt6::CorePrivate`; a private Qt API, so a Qt upgrade may need a fix). Old JSON backups still restore. Delete, duplicate, import, export and moving the combo folder all handle the data folder.

## Build order

One delivery, built in this order:

1. **Replay check.** Capture from Outlook, Word, Excel and a browser, replay, and compare. Everything else depends on this; if it fails, stop and revise the plan.
2. Storage, format version, delete/duplicate/move.
3. Capture, "New combo from clipboard", Keep formatting, size warning.
4. Paste, per-application rules, per-snippet override, restore delay.
5. Zip backup, restore, export, import.
6. Variables in HTML.
7. Ctrl+Z undo.
8. File snippets.
9. Preview, thumbnails, icons.

Also fix `setBitmapBackup`, which discards the image it copies, so a screenshot on your clipboard is lost after an expansion.

## Checks before it's done

- Self-check for variable replacement and the `HTML Format` offsets (split tags, non-English text).
- In each of the four applications: formatted text, table, image, file, variables, undo.
- Excel while a cell is being edited.
- Backup, delete everything, restore: rich snippets come back.

## Limits

- Rich data, including in secret groups, is stored unencrypted.
- Content is edited by capturing it again.
- A replayed format can behave differently from the original copy, especially with "keep all".
