  // Lingua members of Section (Epub/Section.h), defined in services/LinguaSectionSupport.cpp.
  private:
  // ---- Hooks called by Section.cpp ----
  // The Lingua header block follows upstream's header: a format byte, the Lingua cache key, and the
  // embedded-translation memo. startBuild() writes it after resolving, from the chapter HTML, which
  // file and layout this build uses; linguaRedirectParse() and linguaConfigureParser() apply that.
  void linguaWriteHeader(const ReaderRenderSpec& spec, const std::string& chapterHtmlPath);
  void linguaRedirectParse(std::string& parsePath) const;
  void linguaConfigureParser(ChapterHtmlSlimParser& parser) const;
  // False, with the file closed and the stale cache cleared, when the stored key does not match.
  bool linguaHeaderMatches(const ReaderRenderSpec& spec, uint32_t offset);
  // Remove a ".part" an interrupted translation left behind. Finished translations stay: they depend on
  // the book, not on the page layout.
  void linguaClearPartials() const;

  LinguaRenderSpec linguaBuildSpec_;  // the current build's effective spec (after the fallback below)
  bool linguaBuildsFromSidecar_ = false;

  // Lingua per-chapter fallback: a filtering/pairing layout on a chapter with no committed
  // translated HTML would filter for translated words that do not exist and render a blank chapter,
  // so such a chapter is laid out (and cache-keyed) as LinguaLayout::Both instead -- which on an
  // untranslated chapter is simply the plain original. This is the single source of truth for the
  // fallback, shared by loadSectionFile() (cache-key match) and startBuild() (layout) so the .bin is
  // written and looked up under the SAME effective layout -- an untranslated chapter caches under
  // Both and reloads as a cache HIT, never a permanent key mismatch that forces a rebuild on every
  // visit. The fallback is per-chapter only: it never touches the persisted display-mode setting,
  // so re-entering a translated chapter restores the mode.
  //
  // The layout is only HALF the Lingua cache key: Both is what an untranslated chapter and
  // a chapter merely requesting Normal both resolve to, so `translatedSource` (hasTranslation()) is
  // stamped into the header alongside it and compared on load. Taken as a parameter rather than
  // read inside, so each caller resolves the presence once and keys the layout and the source flag
  // off the SAME observation.
  static LinguaLayout effectiveLayout(LinguaLayout requested, bool translatedSource);

  // Lingua: one-shot page hint for a tie in getPageForVisibleTextOffset (see linguaSetTieBreakPage).
  mutable int linguaTieBreakPage_ = -1;
  // getPageForVisibleTextOffset's Lingua front end: true when it decided the answer (`out`).
  bool linguaPageForVisibleTextOffset(uint32_t offset, std::optional<uint16_t>& out) const;
  // Memoized answer to hasTranslation(). Resolving it can cost a SAX scan of the chapter HTML, and
  // the reader asks several times per chapter load (fallback gate, cache key, reposition
  // compatibility, build-popup hint), so it is computed at most once per Section -- i.e. at most
  // once per chapter entry, never on a page-turn or redraw path. `Unknown` is the pre-scan state;
  // see hasTranslation() for what it answers while unknown and why.
  enum class TranslationPresence : uint8_t { Unknown, No, Yes };
  mutable TranslationPresence translationPresence_ = TranslationPresence::Unknown;
  // Memoized answer to isTextless(), filled by the SAME scans that resolve translationPresence_ --
  // the detector reports both from one pass, so knowing this costs no extra read and, crucially, no
  // second zip inflate on a chapter opened for the first time.
  enum class TextPresence : uint8_t { Unknown, HasText, Textless };
  mutable TextPresence textPresence_ = TextPresence::Unknown;
  // `<cache>/html/<spineIndex>.html` -- this spine's unzipped chapter HTML.
  std::string getCachedHtmlPath() const;
  // Inflate the chapter HTML into the per-book html cache if it isn't already there. On success
  // `outParsePath` names the file to read and `outPromoted` says whether it is the persistent cache
  // (true) or an un-promoted temp the caller must clean up (false, rename failed). startBuild() then
  // finds the cached file, so the inflate happens once.
  bool ensureChapterHtml(std::string& outParsePath, bool& outPromoted);
  // True only for a translation the READER produced: `<spine>.translated.html` exists. This is
  // "which file does the build parse", NOT "does this chapter have a translation" -- see
  // hasTranslation().
  bool hasTranslatedSidecar() const;

  public:
  // Lingua: path to the persisted bilingual HTML for this spine
  // (`<cache>/sections/<spineIndex>.translated.html`). The translator subsystem writes it;
  // startBuild() prefers it over the unzipped chapter HTML when present, and it survives
  // layout-cache invalidation (font/size/mode changes only invalidate the `.bin`).
  std::string getTranslatedHtmlPath() const;
  // The file the Lingua overlays read this chapter's translation from: the sidecar when one is
  // committed, otherwise the chapter's own cached XHTML (a plugin-translated book has no sidecar).
  std::string getTranslationSourcePath() const;
  // Memo of the walker's pairs for this chapter (lingua::writeTranslationPairCache). Keyed on the
  // source, not the render spec, so it survives .bin invalidation -- like the translated sidecar.
  std::string getTranslationPairCachePath() const;

  // Does this chapter have a translation to display? True for EITHER source:
  //   • a reader-produced `.translated.html` sidecar, or
  //   • translations embedded in the chapter's own XHTML (a Calibre-plugin book interleaves
  //     `<p lang="uk">` after each `lang="en"` original; there is no sidecar and no marker
  //     attribute -- the language tag is the whole signal).
  // Answering only the first question is what locked plugin-translated books out of every
  // bilingual display mode: the reader's per-chapter fallback fired on every chapter and persisted
  // the mode back to Normal. See TranslatedContentDetector.h for the shared rule.
  //
  // Memoized (translationPresence_): the first call may SAX-scan the chapter HTML, later calls are
  // free. Callers may treat this as a per-chapter-load cost.
  //
  // While the answer is not yet knowable for free -- no sidecar and no unzipped chapter HTML, i.e.
  // a chapter never opened on this device -- it returns TRUE, and the presence stays Unknown so a
  // later call re-resolves. True is the safe direction at every call site: it declines to downgrade
  // the display mode (a wrong `false` there is sticky -- it PERSISTS Normal, the reported bug), and
  // makes the cache key conservative (a wrong `true` only forces a rebuild). The reader closes the
  // gap by calling resolveTranslationPresence() inside the build's popup/framebuffer-loan window
  // before it reads the answer for real.
  bool hasTranslation() const;
  // True when this spine holds NO body text at all -- a cover, a full-page illustration, an
  // <img>-only plate. Such a chapter can never carry an embedded translation, so hasTranslation()
  // says "no" about it for a reason that has nothing to do with the book being monolingual; the
  // reader's per-chapter fallback must NOT read that as "downgrade the display mode".
  //
  // Memoized (textPresence_), and resolved by the same scan as hasTranslation()/
  // resolveTranslationPresence(), so asking costs no I/O of its own. Answers false while unknown --
  // the safe direction, since it only ever declines to suppress the fallback.
  bool isTextless() const;
  // True once hasTranslation() is answering from an observation rather than the safe default.
  bool isTranslationPresenceKnown() const { return translationPresence_ != TranslationPresence::Unknown; }
  // Force hasTranslation() to a definitive answer, inflating this spine's chapter HTML if that is
  // what it takes. Costs at most the zip inflate a build of this chapter would pay moments later --
  // and never pays it twice, because the inflate is promoted to the html cache startBuild() reuses.
  // Call it from a context that can afford (and indicate) that inflate; see EpubReaderActivity.
  void resolveTranslationPresence();
  // Lingua: the book's dc:language, for the Word Lens pack choice.
  std::string linguaBookLanguage() const;
  // A translated sidecar's inserted translations add no visible-text offset, so consecutive pages
  // inside one long translation START AT THE SAME offset. For a chapter laid out from a sidecar, the
  // next getPageForVisibleTextOffset() call returns `page` when it is one of such tied pages;
  // otherwise (or with no hint) it answers exactly as upstream. Consumed by that call.
  void linguaSetTieBreakPage(const int page) const { linguaTieBreakPage_ = page; }

  private:
