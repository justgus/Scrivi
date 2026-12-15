# Reader fixtures — shared by the core, the Mac and Linux (EP-069 S6a, SP-289 Q9)

`marks-golden.json` names words in each fixture and the exact locator a mark on that word must carry: the same on every
platform, or a mark made on one would land on other words on the other.

- `golden.md` — a readable work: offsets in the DRAWN text (`scrivi_reader_text`), not in this file.
- `golden.epub` — a reflowable EPUB (stored zip): a range CFI and its `href` from `Resources/Reader/inkwyn-reader.js`.
- `golden.pdf` — one page, Helvetica: `{page, quads}` in PDF page space, origin at the bottom left (PDFKit's); across the line the
  characters must agree (within `quadToleranceX` points); up and down two text engines measure differently — pdfium the
  glyphs, PDFKit the line — so `quadToleranceY` is looser.

The core test checks the text and the readable offsets; the Mac's interop tests check all three through its own readers and that
the core's text equals Apple's `EditionReaderText`; Linux's smokes check all three through its Reader hosts.
