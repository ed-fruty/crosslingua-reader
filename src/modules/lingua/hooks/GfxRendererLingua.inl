// Lingua members of GfxRenderer. Included once, at the end of GfxRenderer.cpp.

bool GfxRenderer::releaseFrameBufferForNetwork() {
  if (!display.releaseFrameBufferStorageForNetwork()) {
    LOG_ERR("GFX", "releaseFrameBufferForNetwork: HAL refused (released or lent)");
    return false;
  }
  frameBuffer = nullptr;
  return true;
}

bool GfxRenderer::restoreFrameBufferAfterNetwork() {
  if (!display.reallocFrameBufferStorage()) {
    LOG_ERR("GFX", "restoreFrameBufferAfterNetwork: realloc failed (OOM)");
    frameBuffer = nullptr;
    return false;
  }
  frameBuffer = display.getFrameBuffer();
  return frameBuffer != nullptr;
}

bool GfxRenderer::linguaFrameBufferMissing(const char* where) const {
  if (frameBuffer) return false;
  static bool logged = false;
  if (!logged) {
    LOG_ERR("GFX", "%s while framebuffer released - no-op", where);
    logged = true;
  }
  return true;
}
