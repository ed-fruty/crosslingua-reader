# CrossLingua differences from the user guide

The [user guide](../../USER_GUIDE.md) describes CrossPoint. CrossLingua works the same way, except for
what is listed here.

## Settings

- **Reader Font Family**: the built-in fonts are "EdsLab" (default), CrossLingua's slab-serif reading
  font, and "Noto Sans". See [EdsLab](./sd-card-fonts.md).
- **Noto Serif**: EdsLab replaced the built-in Noto Serif, so an old Noto Serif selection opens in EdsLab.
  To keep Noto Serif, install `NotoSerif` on the SD card and select it in
  **Settings → Reader → Font Family**.
- **Lingua** (**Settings → Reader**): translate EPUBs on-device using Google, Azure, DeepL, OpenAI,
  DeepSeek, or Gemini, or read a language-tagged bilingual EPUB prepared in Calibre.
- **Bluetooth Page Turner**: not included in CrossLingua builds (it does not fit the X3/X4's flash and RAM
  budget), so this setting is not shown.

## Lingua

While reading, open the Reader Menu and select **Lingua** to translate the
current chapter or whole book, switch between display modes, and configure the
translation engine.

Available display modes:

- **Normal** — original and translation interleaved
- **Interleaved** — same as Normal but with translated paragraphs rendered in gray (Dimmed or Dimmed Light shade)
- **Original Only** — drops translated paragraphs
- **Translation Only** — drops original paragraphs
- **Side by Side** — original and translation in synchronized left and right columns
- **Tooltip** — original page with one sentence translation at a time; on touch devices, tap a sentence
- **Page Translation** — shows only original text on page; long-press either side button to open an overlay with translations for paragraphs visible on the current page
- **Interlinear** — compact translated annotations above their source lines
- **Word Lens** — short glosses above hard words, from a downloaded word pack; needs no translation

For full instructions including all display modes, engine setup, and storage
location, see the standalone [Lingua guide](../lingua.md).
