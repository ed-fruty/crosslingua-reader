  // Lingua members of ChapterHtmlSlimParser. Included once in the class body, after its own members.
  // The hooks upstream's ChapterHtmlSlimParser.cpp calls are the "Hooks" group; everything is defined in
  // layout/LinguaTextFlow.cpp, layout/PairedLayoutCoordinator.cpp and modes/*/*Layout.cpp.
  public:
  struct LinguaConfig {
    LinguaLayout layout = LinguaLayout::Both;
    std::string bookPrimaryLang;  // content.opf language; a differing lang= marks a translated block
    int translationFontId = 0;
    int annotationFontId = 0;
    InterlinearPairFn interlinearPairFn = nullptr;
    WordLensGlossSource* wordLensSource = nullptr;
    bool translatedSidecar = false;  // the file is our `.translated.html`, whose inserted blocks are not original text
  };
  void setLingua(const LinguaConfig& config);

  private:
  // ---- Hooks ----
  // Every element: track translated and inserted blocks, and end the word before a language change.
  void linguaOnElementStart(const char* name, const char** atts);
  void linguaOnElementEnd();
  // A header, container or image alt text opened a block: give it its paragraph index.
  void linguaClaimBlock() { claimParagraphIndex(linguaElementTranslated()); }
  void linguaOnBlockOpen(const char* name) {
    linguaClaimBlock();
    linguaPrepareBlockMarker(name);
  }
  // A fresh ParsedText was installed (or the block dropped): it has no index and no dropped words yet.
  void linguaOnFreshBlock() { currentBlockIndexAssigned = currentBlockOpenedByBr = currentBlockDroppedWord = false; }
  // The buffered word belongs to a block the layout drops: discard it.
  bool linguaDropsWord();
  // Tag the word about to be added as translated / inserted text.
  void linguaTagInput() {
    currentTextBlock->setLinguaTranslatedInput(linguaInTranslatedText(), linguaInsideInsertedTranslation());
  }
  // The current block is empty because the layout dropped its words, so a <br> is not a blank line.
  bool linguaBlockTextDropped() const {
    return currentBlockDroppedWord && (!currentTextBlock || currentTextBlock->isEmpty());
  }
  void linguaOnBoxOpen() {
    linguaFilteredAtBoxOpen[boxScopes.size()] = linguaFilteredWords;
    linguaBufferedAtBoxOpen[boxScopes.size()] = linguaBufferedOriginals;
  }
  // The box just popped has no line yet, but had text: the layout dropped it, or holds it until its
  // translation arrives. It is not an empty rule, so no frame is drawn.
  bool linguaBoxTextDropped() const {
    return linguaFilteredWords != linguaFilteredAtBoxOpen[boxScopes.size()] ||
           linguaBufferedOriginals != linguaBufferedAtBoxOpen[boxScopes.size()];
  }
  // The paired and Word Lens layouts lay blocks out themselves, without the drop-cap pass, and a
  // dropped block has no initial letter.
  bool linguaAllowsDropCap() const {
    return !linguaPairsBlocks() && !(linguaLayout == LinguaLayout::WordLens && wordLensSource) &&
           !linguaFilters(linguaElementTranslated());
  }
  // SideBySide and Interlinear hold an original until its translation arrives. A soft flush in the
  // middle of a block would lay that part out unpaired, so they use the higher flush limit.
  bool linguaPairsBlocks() const {
    return linguaLayout == LinguaLayout::SideBySide || linguaLayout == LinguaLayout::Interlinear;
  }
  // Content that is not a text block (a rule, an image, a table) is about to be placed: an original still
  // waiting for its translation goes first. Not while its own translation is being soft-flushed.
  void linguaPlaceBufferedOriginal() {
    if (bufferedOriginalBlock && !(currentBlockIsTranslated && currentTextBlock && !currentTextBlock->isEmpty())) {
      flushBufferedOriginal();
    }
  }
  // makePages() for a block the next one replaces, for the last block of the chapter, and from inside
  // makePages() itself (true: the module laid the block out).
  void linguaMakePages(bool paragraphEnd);
  void linguaMakeTrailingPages();
  bool linguaMakesPages(const bool includeLastLine, const bool paragraphEnd) {
    if (linguaLayout != LinguaLayout::WordLens || !wordLensSource) return false;
    makePagesWordLens(includeLastLine, paragraphEnd);
    return true;
  }
  // Role of the lines addLineToPage() emits; not Body only while layoutCurrentBlock() runs.
  LineFontRole layoutLineRole = LineFontRole::Body;
  struct LinguaRoleScope {
    explicit LinguaRoleScope(ChapterHtmlSlimParser& parser) : LinguaRoleScope(parser, parser.currentLineRole()) {}
    LinguaRoleScope(ChapterHtmlSlimParser& parser, const LineFontRole role) : parser(parser) {
      parser.layoutLineRole = role;
    }
    ~LinguaRoleScope() { parser.layoutLineRole = LineFontRole::Body; }
    LinguaRoleScope(const LinguaRoleScope&) = delete;
    LinguaRoleScope& operator=(const LinguaRoleScope&) = delete;
    ChapterHtmlSlimParser& parser;
  };
  // Stamp a line with the open block's paragraph index and its font role.
  void stampLinguaLine(PageLine& line);

  // ---- State ----
  // Lingua feature: the page layout to produce. The parser never sees the user's display
  // mode -- CrossPointSettings::linguaLayoutForDisplayMode() collapses the modes onto these layouts.
  LinguaLayout linguaLayout = LinguaLayout::Both;
  // Lingua: font the TRANSLATED text is laid out in, or 0 for "same as fontId" (the ONLY
  // unset sentinel — negative ids are normal, see PageFontSet.h). A non-zero id makes translated
  // lines a second type size on the page: they are measured, broken and advanced with it, and
  // stamped LineFontRole::Translation so the renderer resolves the same id back out of the page's
  // PageFontSet. 0 keeps every line Body, which is byte-for-byte the pre-existing layout.
  int translationFontId = 0;
  // Lingua (LinguaLayout::Interlinear): font the small ANNOTATION rows are laid out in, or 0
  // for "same as fontId" (the same single sentinel as translationFontId). Rows are measured, broken
  // and advanced with it and stamped LineFontRole::Annotation, so the renderer resolves the same id
  // back out of the page's PageFontSet.
  int annotationFontId = 0;
  // Lingua (LinguaLayout::Interlinear): the app's sentence aligner (see
  // Lingua InterlinearAnnotation contract). nullptr means "no annotations": the source paragraph still lays
  // out, it just carries no rows.
  InterlinearPairFn interlinearPairFn = nullptr;
  // Reusable annotation buffer for the interlinear pass, sized once on the first annotated paragraph
  // (INTERLINEAR_MAX_ANNOTATIONS entries, 300 bytes) and reused for every paragraph after it -- no
  // per-paragraph allocation, and nothing allocated at all under any other layout.
  std::vector<InterlinearAnnotation> interlinearAnnotations;
  // Lingua (LinguaLayout::WordLens): the app's gloss decision, or nullptr for a chapter laid out
  // with no strips (no pack installed).
  WordLensGlossSource* wordLensSource = nullptr;
  // Lingua (LinguaLayout::WordLens): the hard words of the block being laid out -- the token each
  // starts at and its strip gloss, stored in wordLensGlossText. Reused block after block, so their
  // capacity is paid once per chapter. See makePagesWordLens.
  struct WordLensPending {
    uint16_t token;
    uint16_t tokenCount;
    uint16_t rank;
    uint32_t textOffset;
    uint8_t textLength;
  };
  std::vector<WordLensPending> wordLensPending;
  std::string wordLensGlossText;
  // Monotonic index over ORIGINAL content paragraphs. Advances once per content-bearing original
  // block regardless of nesting depth, matching the per-content-paragraph granularity of the
  // PageTranslationOverlay/TooltipOverlay reparsers (ParagraphBoundary.h SSOT). Empty/whitespace-only blocks
  // and translated blocks do NOT advance it.
  int16_t paragraphCounter = 0;
  // Paragraph index stamped on the currently-open block's laid-out lines; -1 before any block opens.
  int16_t currentBlockParagraphIdx = -1;
  // True once the current physical text block has been assigned a paragraph index. Reset to false
  // wherever a FRESH ParsedText is installed: startNewTextBlock, and the <table> open and close in
  // startElement / endElement, which install or drop the block directly. A wrapper container and the
  // child block that reuses its empty ParsedText (via the isEmpty / listItemBulletOnly reuse paths)
  // therefore share ONE index, and each distinct content block consumes exactly one.
  bool currentBlockIndexAssigned = false;
  // True while the current block is one a <br> opened and has no word yet (see classifyBrOpenedBlock).
  // Set after breakTextLine in startElement's <br> branch; cleared by its first word and at the same
  // fresh-block sites as currentBlockIndexAssigned.
  bool currentBlockOpenedByBr = false;
  // Lingua: words the active layout has dropped so far. Monotonic, so a border box can tell a block
  // whose words were dropped from one that is empty on purpose (see closeBoxScope).
  uint32_t linguaFilteredWords = 0;
  // Lingua: the current block dropped a word since its element opened, so a <br> in it is not a
  // blank line. Cleared where an element opens or a fresh block is installed.
  bool currentBlockDroppedWord = false;
  bool currentBlockIsTranslated = false;  // True when the currently-open block has lang= differing from bookPrimaryLang
  std::string bookPrimaryLang;            // Book's content.opf language; a differing lang= marks a translated block
  // Depth the outermost open element with a translated lang= started at, or -1. Everything inside is
  // translated text. Cleared lazily by the next element start; closed, its depth no longer matches.
  int linguaTranslatedDepth = -1;
  bool linguaInTranslatedText() const { return linguaTranslatedDepth >= 0 && depth > linguaTranslatedDepth; }
  // For use inside startElement, where depth does not count the element yet.
  bool linguaElementTranslated() const { return linguaTranslatedDepth >= 0; }
  uint32_t linguaFilteredAtBoxOpen[MAX_BOX_SCOPES + 1] = {};  // linguaFilteredWords per open box
  uint32_t linguaBufferedOriginals = 0;                       // originals held for a pair so far
  uint32_t linguaBufferedAtBoxOpen[MAX_BOX_SCOPES + 1] = {};  // linguaBufferedOriginals per open box
  // A translated sidecar's inserted blocks (lingua::content::INSERTED_TRANSLATION_ATTR) are not
  // counted in visibleTextOffset or the XPath paragraph / list-item indices, and their words carry no
  // source range, so every position means the same as in the chapter's own XHTML.
  //
  // Depth the open inserted block started at, or -1. A word flushed by the block's own closing tag
  // still sees depth > this (endElement flushes before it decrements depth).
  int linguaInsertedDepth = -1;
  bool linguaTranslatedSidecar = false;  // parsing a `.translated.html` sidecar (Section sets it)
  bool linguaInsideInsertedTranslation() const { return linguaInsertedDepth >= 0 && depth > linguaInsertedDepth; }
  // Before a block's list marker is added: the marker of a translated item is translated text, and
  // dropped with it by a layout that drops translated words.
  void linguaPrepareBlockMarker(const char* name);

  // Lingua (SideBySide and Interlinear): the current ORIGINAL outermost block is buffered
  // here until its paired translation arrives, because the parser flushes the original long before
  // the <p lang="..."> translation block is read and both layouts need the two texts in hand at once
  // (see renderSideBySide / renderInterlinear). bufferedOriginalParagraphIdx carries the original's
  // paragraph index across the buffering window — the block-level currentBlockParagraphIdx has advanced to
  // the next block by the time the pair is emitted, so the emitted PageLines would otherwise stamp
  // the wrong index for the Page Translation overlay's line->paragraph mapping.
  std::unique_ptr<ParsedText> bufferedOriginalBlock = nullptr;
  int16_t bufferedOriginalParagraphIdx = -1;
  // ...and so does the buffered original's FOOTNOTE LEDGER, for the same reason its paragraph index
  // does: the end-of-block net delivers everything still pending, so with one shared list, laying out
  // the buffered block would also deliver the footnotes of the block being parsed, on the wrong page.
  // Moving the ledger into the buffer with the block makes an entry unambiguous about which block it
  // belongs to by construction: a drain can only ever see the ledger that is installed
  // (adoptBufferedFootnoteLedger), so it can only ever match its own block.
  decltype(pendingFootnotes) bufferedOriginalFootnotes;
  int bufferedOriginalWordsExtracted = 0;
  InlineSizeState bufferedOriginalInlineSize;

  // ---- Methods ----
  bool linguaFilters(bool translated) const;
  // Lingua: true when the block currently being parsed is one the active linguaLayout
  // drops, so its words never reach the layout engine. Shared by flushPartWordBuffer (which drops
  // the word) and the <ruby>/<rt> handlers (which must not annotate words that were never added).
  bool wordIsFiltered() const;
  // Lingua: settle a <br>-opened block's translation state and paragraph index from its first
  // word. <br/> carries no lang= of its own, so a block it opens is unclassified until content
  // arrives -- which is where Calibre's plugin puts its translation. Defined in
  // modules/lingua/layout/LinguaTextFlow.cpp; a no-op on any block not opened by <br>.
  void classifyBrOpenedBlock();
  // Lingua: THE paragraph-index rule, in one place. A translated block pairs with the most recent
  // original (paragraphCounter - 1) and never advances the counter; an original block claims the
  // next index once -- currentBlockIndexAssigned latches so a wrapper container and the child that
  // reuses its still-empty ParsedText share ONE index instead of double-counting. Every context that
  // opens a content block routes through here: header open, container open, a <br>-opened block's
  // first word, and an image's alt-text fallback.
  void claimParagraphIndex(bool isTranslated);
  // Lingua: the role every line of the currently-open block carries. Reads the SAME
  // block-level translated signal as the per-block hyphenation slot and the word-drop filter
  // (currentBlockIsTranslated), so the parser keeps exactly one notion of "translated".
  LineFontRole currentLineRole() const;
  // The font id a role is MEASURED and ADVANCED with. Built through the same PageFontSet resolver
  // the renderer uses, with the same slots LinguaReaderIntegration::resolvePageFontSet() fills, so a line
  // is laid out with precisely the id it will later be drawn with — the role byte is all that
  // crosses the section cache.
  int fontIdForRole(const LineFontRole role) const {
    return PageFontSet(fontId, translationFontId, annotationFontId).forRole(role);
  }
  // Deliver every anchor still pending for the block just laid out to the page currently being built.
  // The per-line drains attribute an anchor to the page carrying it; this is the end-of-block net for
  // the entries they could not reach (a block that produced fewer lines than its anchors need), shared
  // by makePages and both custom emitters so all three behave identically.
  void flushPendingFootnotesToCurrentPage();
  // Place the link areas of a source line laid out by a paired layout, and the footnotes whose
  // reference starts on it. The same rule as addLineToPage(), which these lines never reach.
  void placeSourceLinks(TextBlock& line, int16_t xOffset, int16_t yPos, int lineHeight);
  // How far the glyphs of a body line reach below its spacing when the spacing is tight.
  int lineOverhang(int lineFontId) const;
  // Before a paired block's first row: the break the block itself asks for. A break requested after the
  // original stays pending, so it falls after the pair and not between the two languages.
  void applyBufferedPageBreak(ParsedText& block);
  // One block's footnote ledger: the anchors pending for it and its count of words already laid out.
  struct FootnoteLedger {
    decltype(pendingFootnotes) pending;
    int wordBase = 0;
  };
  // Install the BUFFERED original's ledger for the duration of laying that block out, returning the
  // in-flight block's ledger for the caller to park. Required by every path that lays the buffered
  // block out (flushBufferedOriginal, renderSideBySide, renderInterlinear): by then the in-flight block
  // has usually pushed anchors of its own, indexed from a base of its own, and draining those against
  // the buffered block's lines is what put one paragraph's footnotes on another's page.
  [[nodiscard]] FootnoteLedger adoptBufferedFootnoteLedger();
  // Undo adoptBufferedFootnoteLedger: net anything the buffered block's layout could not place, then
  // restore the parked in-flight ledger. Leaves bufferedOriginalFootnotes empty (and its capacity
  // recycled), which is the precondition the next buffered block relies on.
  void releaseFootnoteLedger(FootnoteLedger& parked);
  // Lingua (LinguaLayout::SideBySide): two-column table layout. makePagesTableMode routes an
  // outermost block to either buffering (an original, held in bufferedOriginalBlock) or pairing
  // (a translation, laid beside the buffered original). renderSideBySide lays a buffered original
  // and its paired translation into two half-width columns, emitting them as lockstep PageLine
  // rows at one shared yPos: the SOURCE at sourceColX and the TRANSLATION at transColX (today 0
  // and colWidth+gapWidth respectively). The arguments are source-then-translation, NOT
  // left-then-right — the footnote drain and the block style follow the source stream, so passing
  // them the other way round would attribute the source's footnotes to the translation.
  // flushBufferedOriginal lays an unpaired original full-width with the italic "not translated"
  // marker.
  void makePagesTableMode();
  void flushBufferedOriginal();
  void renderSideBySide(std::unique_ptr<ParsedText> sourceBlock, std::unique_ptr<ParsedText> transBlock);
  // Lingua (LinguaLayout::SideBySide): if the outermost block currently held in
  // currentTextBlock is an ORIGINAL paragraph with no translation paired to it, append a
  // short ITALIC "not translated" marker inline after its source text before it lays out, so
  // the missing translation is visible but unobtrusive. Italic rather than a gray level because no
  // per-word gray vehicle can be confined to this marker; see the body. No-op outside SideBySide.
  void appendSideBySideNoTranslationMarkerIfUnpaired();
  // Lingua (LinguaLayout::Interlinear). Same buffering shape as SideBySide --
  // makePagesInterlinearMode holds an original until its translation arrives -- but the pair is
  // emitted as one full-width flow of STRICTLY ALTERNATING rows: one small annotation strip, one
  // source line, one strip, one line, all the way down. An unpaired original falls back to plain
  // makePages() (via flushBufferedOriginal), i.e. no annotation and no marker.
  void makePagesInterlinearMode();
  // Lingua (LinguaLayout::WordLens): makePages() for the Word Lens layout. The block is broken
  // exactly as makePages() breaks it; every resulting line is then emitted with one annotation
  // strip above it holding the glosses of its hard words (modes/word_lens/WordLensLayout.cpp).
  void makePagesWordLens(bool includeLastLine, bool paragraphEnd);
  void renderInterlinear(std::unique_ptr<ParsedText> origBlock, std::unique_ptr<ParsedText> transBlock);
  // One fragment of translation sitting on one annotation strip. A strip normally carries exactly
  // one of these; it carries two when a source line holds the tail of one sentence and the head of
  // the next, which is still ONE strip and one y advance.
  struct InterlinearRun {
    std::unique_ptr<TextBlock> row;  // null is legal: the strip is reserved and nothing is drawn
    int16_t x = 0;                   // EXTRA offset added to the block's left inset at placement
    // Right edge of this run's INK, in the same measure-relative space as x. What the next run on
    // the same strip must clear, so two sentence runs sharing a line can never overprint.
    int16_t rightEdge = 0;
    // Which of the sentence's slots -- i.e. which of ITS source lines, counted from the first --
    // this row belongs over. Carried explicitly because a slot with no room left on its strip is
    // skipped, so a run's position in the vector is not its slot.
    uint16_t slot = 0;
  };
  // The geometry one sentence's annotation rows are fitted to: each row gets the horizontal room its
  // OWN source line leaves free. All measure-relative, like InterlinearRun::x.
  struct InterlinearBands {
    // The paragraph's source lines. Rows firstLine..firstLine+slots-1 must still be live — the
    // caller releases a line only once it has been emitted, which is strictly after this is read.
    const std::vector<std::unique_ptr<TextBlock>>* srcLines = nullptr;
    size_t firstLine = 0;  // index of the sentence's first source line in *srcLines
    size_t slots = 0;      // source lines the sentence occupies, i.e. rows available to it
    int16_t headX = 0;     // x its source sentence starts at: where row 0 wants to start
    int16_t tailX = 0;     // x the NEXT source sentence starts at, or the measure when it owns the line
    int16_t floorX = 0;    // ink already on row 0's strip; the row starts clear of it, never over it
  };
  // Lay ONE annotation (a group of source sentences sharing a translation) out into at most `slots`
  // rows -- one per source line the sentence occupies -- and append them to `runs` in slot order.
  //
  // Each row is wrapped at the width of its OWN band and placed as a whole box at the band's start,
  // which is what puts an LTR row's first glyph and an RTL row's last one on their sentence's x. The
  // widths are chosen so the text fills every slot in proportion rather than packing into the first
  // rows and leaving the rest of the sentence's strips blank. A row never crosses the panel edge and
  // never crosses the ink already on its strip; short of that it is free to run past its band, which
  // is how an over-long translation stretches instead of losing its tail.
  //
  // `stream` is the PARAGRAPH's annotation text, owned by the caller and drained from the front:
  // this call appends the sentence's own words behind whatever the previous sentence could not
  // place, and leaves its own unplaced tail there for the next one. So the leftover is carried
  // forward through strips that already exist rather than dropped, and only the caller -- at the end
  // of the paragraph, where no further strip exists -- can observe a real loss. Passing a stream
  // that is not empty on entry is the normal case, not an error.
  void buildAnnotationRuns(const InterlinearAnnotation& annotation, const ParsedText& transBlock,
                           const InterlinearBands& bands, uint16_t measureWidth, int annotationFont,
                           std::vector<InterlinearRun>& runs, ParsedText& stream);
  // Place one already-laid-out row at an absolute y. No page-break test and no y advance -- both
  // belong to the pair, not to a row (see emitInterlinearPair).
  void placeInterlinearRow(std::unique_ptr<TextBlock> row, int16_t xPos, int16_t yPos, LineFontRole role);
  // Emit ONE annotation strip plus ONE source line as an atomic, fixed-height group: the strip is
  // reserved whether or not anything is drawn on it, so the page keeps a dead-even
  // annotation/source/annotation/source pitch and no source line ever follows another directly.
  //
  // A null `srcLine` emits a TAIL strip: the group is the strip alone, it advances y by stripHeight
  // only, and it releases no footnote (it carries no source words). That is how a translation too
  // long for every strip above its paragraph is still drawn instead of being cut -- see the tail
  // drain at the end of renderInterlinear. srcRowHeight is ignored in that case.
  void emitInterlinearPair(std::vector<InterlinearRun>& runs, std::unique_ptr<TextBlock> srcLine, int stripHeight,
                           int srcRowHeight, int16_t leftInset, uint32_t sourceOffset);

  public:
