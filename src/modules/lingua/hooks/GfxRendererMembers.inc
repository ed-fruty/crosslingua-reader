  // Lingua members of GfxRenderer; defined in hooks/GfxRendererLingua.inl.
  public:
  // FREE the 48 KB framebuffer to the heap for the translation TLS handshake. Unlike
  // releaseFrameBufferForBuild(), which lends the bytes, this gives malloc the hole. Until a successful
  // restore nothing may draw or display; the panel keeps its last image. release returns false when the
  // buffer is already released or lent; restore returns false when the realloc fails, and otherwise
  // gives back a WHITE buffer that the caller must redraw.
  bool releaseFrameBufferForNetwork();
  bool restoreFrameBufferAfterNetwork();

  private:
  // The SDK dereferences the framebuffer with no null check. The translator already suppresses drawing
  // during the network phase; this keeps a stray call from crashing.
  bool linguaFrameBufferMissing(const char* where) const;
