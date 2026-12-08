# Markion

Markion is a native Markdown reader for Sailfish OS. It is written in Qt 5.6, C++ and QML with Silica components,
works fully offline and renders without a web view. The app is built to the Harbour rules and runs under Sailjail.
Markdown is parsed with the bundled MD4C 0.5.2 (MIT), kept at a fixed version with its checksums in
`third_party/md4c/PROVENANCE.json`.

## Features

### Opening documents

- Open files with the native file picker, which shows the home folder and memory cards and lists Markdown files only.
- Open `.md` and `.markdown` files from the file manager and other apps (MIME types `text/markdown` and
  `text/x-markdown`), whether Markion is closed or already running.
- Pass a path or a `file://` URI on the command line.
- The start page lists recent documents with their name, title and folder. Entries can be removed one at a time
  or all at once, and moved or deleted files are marked.

### Rendering

- Headings, bold, italic, strikethrough, inline code and rules.
- Ordered, unordered and nested lists, read-only task lists, and nested quotes.
- Code blocks in a monospace font that scroll sideways and have a copy button.
- GFM tables with column widths taken from the content, scrolling sideways when wider than the screen.
- Links and autolinks (URLs, `www.` addresses and e-mail addresses).
- Local images, scaled to the screen width with their aspect ratio kept.
- UTF-8 text in any script.

### Reading

- Adjustable text size (70–200 %), remembered between sessions.
- Colour schemes for documents:
  - Ambience follows the system theme.
  - The others are Paper, Sepia, Night, Black, Gruvbox (dark and light), Solarized (dark and light), Nord and Dracula.
  - Menus and the search field take the scheme's colours too.
- An optional fine grain texture behind all pages and the cover.
- Find in document, with highlighted matches and previous/next navigation.
- A table of contents built from the headings.
- A switch between the formatted view and the Markdown source.
- Go to the top or the end of the document.
- The reading position is restored when a document is opened again.
- Portrait and landscape.

### Copying and selecting

- Press and hold a block to copy it, or to select several blocks starting from it.
- While several blocks are selected, tapping another block extends the selection up to it. The selection can then
  be copied in one go or opened for character-level selection.
- On the text selection page, press and hold a word and drag the handles. Selected text is copied automatically.

### Links

- Relative links to other Markdown files open in Markion, and the back gesture returns to the previous document.
- `#anchors` jump to headings, using GitHub-style heading slugs, and also work across files.
- A link to a folder opens its `README.md` or `index.md`.
- Relative image paths are resolved from the document's folder.
- Web and e-mail links show where they lead and open only after confirmation.

### Languages

The interface is in English, with translations into Danish, Estonian, Finnish, French, German, Icelandic, Italian,
Latvian, Lithuanian, Norwegian Bokmål, Polish, Spanish and Swedish.

## Security and privacy

- **No network.** Markion has no network access and no telemetry. Remote images are never loaded; a placeholder
  offers to open them in the browser.
- **No raw HTML.** HTML in documents is disabled in the parser (`MD_FLAG_NOHTML`) and shown as text. All text is
  escaped before it reaches a rich text item, and links carry only an index into the document's own link table.
- **Checked links.** Link targets are validated in C++ (`src/paths.cpp`):
  - `http`, `https` and `mailto` open in another app only after confirmation.
  - Every other scheme, including `javascript:` and `data:`, is refused.
  - Local links open Markdown files only; Markion never hands other files to other apps.
- **Minimal Sailjail permissions.** Markion asks only for `Documents`, `Downloads` and `RemovableMedia`, and owns
  only its own D-Bus name, `local.markion.Markion`.
- **Resource limits.**
  - Files up to 16 MB, with block nesting up to 64 levels deep.
  - Tables up to 2000 cells; larger tables are shown as text.
  - Long paragraphs and code blocks are split into smaller list rows.
  - Parsing runs in a worker thread, so the interface stays responsive.

## Opening from other apps

`harbour-markion.desktop` sets the `X-Maemo-Service`, `X-Maemo-Object-Path` and `X-Maemo-Method` keys, so the system
calls `local.markion.Markion.openFiles(as)` on `/local/markion/Markion` to open a file.

- If Markion is not running, sailjaild starts it for that D-Bus name through `ExecDBus` in the `[X-Sailjail]`
  section.
- Running `harbour-markion <file>` while Markion is already open hands the file to the running instance and exits.

## Building

Release packages are built for aarch64 and armv7hl against the Sailfish OS 5.0 targets
(`SailfishOS-5.0.0.62-aarch64`, `SailfishOS-5.0.0.62-armv7hl`), so they install on 5.0 and newer. Packages built
against 5.1 require glibc 2.34 and do not install on 5.0.

The build runs in the project folder, so remove the previous architecture's build output before switching target:

    rm -f *.o moc_*.cpp *.moc Makefile .qmake.stash harbour-markion translations/*.qm
    sfdk -c target=SailfishOS-5.0.0.62-armv7hl -c no-pull-build-requires -c no-fix-version build

Repeat for `SailfishOS-5.0.0.62-aarch64`.

The Harbour validators bundled with the SDK predate the rules the store applies: the 5.0 one rejects the
`mimehandler` provides from the desktop file, and the 5.1 one rejects binaries not linked against glibc 2.34. Check
the packages with the current validator from
[sdk-harbour-rpmvalidator](https://github.com/sailfishos/sdk-harbour-rpmvalidator) instead. With it cloned to
`../.rpmvalidator`:

    sfdk -c target=SailfishOS-5.1.0.11-armv7hl build-shell ../.rpmvalidator/rpmvalidation.sh \
        -g ../.rpmvalidator RPMS/harbour-markion-*.armv7hl.rpm

It warns that the binary does not link to `__libc_start_main@GLIBC_2.34`. That is expected for a 5.0 build.

With the Docker build engine, if your user is not yet in the `docker` group, wrap each command in
`sg docker -c '…'`.

Generated assets:

- **Version.** The version is set in one place, `rpm/harbour-markion.spec`.
- **App icon.** The icon is drawn in `icons/harbour-markion.svg` and exported to the four required sizes with
  `rsvg-convert -w N -h N`.
  - It follows the Sailfish app icon system: the base shape fills the whole canvas and uses the shape of the Notes
    icon, a quarter-circle bottom-left corner and slightly rounded other corners.
  - The document inside repeats that shape, inset.
- **Grain texture.** `qml/components/grain.png` is generated by `docs/generate-grain.py`.
- **Translations.** The files live in `translations/` and are kept in sync with `lupdate`. English is the source
  language.

## Tests

The tests run in the SDK build shell (under qemu). If `sfdk` is not on your `PATH`, set `SFDK`, for example
`SFDK='/path/to/SailfishOS/bin/sfdk -c target=SailfishOS-5.0.0.62-aarch64' tests/run.sh`.

- **`tests/run.sh`** covers:
  - parsing and rich text output
  - search and copying
  - link and path validation
  - file loading, including encodings and errors
  - history
  - a 390 KiB performance document
- **`tests/gui/run.sh`** runs the unmodified QML app with the real Silica components, headless
  (`QT_QPA_PLATFORM=minimal`). It drives the app through its main flows from `tests/gui/Driver.qml`, and any QML
  warning from the app fails the run.
- **`tests/dbus/run.sh`** checks that the exported D-Bus interface is exactly `openFiles(as)` and `activate()`.

## Known limitations

- Sailjail lets Markion read only the Documents and Downloads folders and memory cards. Opening a file elsewhere,
  such as a hidden folder in the home directory, gives a message saying that Markion may not open files there.
- When several files are opened at once, only the first is shown.
- In the document view, selection works on whole blocks. Selecting part of a block is done on the text selection
  page.
- Search scrolls to the block that contains a match. Inside a very tall block, such as a long table, the match
  itself may be below the visible area.
- Images inside table cells are shown as their description, and inline images are shown as blocks of their own.
- SVG and WebP images depend on the image format plugins installed on the device.
- Switching between the formatted view and the source keeps the relative position in the document, not the exact
  line.
- Editing, Mermaid diagrams, LaTeX and HTML rendering are out of scope.

## Privacy

See [Privacy Policy](PRIVACY.md).

## Development and AI disclosure

This project was created primarily for my own use and is shared publicly in case others find it useful.

Development has been carried out in collaboration with AI. I have directed the project, defined requirements, made
design decisions, and tested and verified the results, while the code itself has been generated by AI.

This is a personal project, not a commercial product. It is provided as-is, without guarantees of ongoing
maintenance, support, or suitability for any particular purpose.

## License

Markion is released under the MIT license (`LICENSE`), © 2026 Alexander Eriksson (speactra).
MD4C is © Martin Mitáš and contributors, MIT license (`third_party/md4c/LICENSE`).
Both license texts are installed under `/usr/share/harbour-markion/licenses`.
