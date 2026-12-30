#pragma once

#include <cstdint>
#include <optional>

namespace lingua {

// The text position a page was opened at, used only while that page is shown. A new layout shows the page that
// contains the position, and that page usually starts before it. Storing the page's start instead would move the
// reader back by up to a page at every mode switch.
class PositionPin {
 public:
  void set(const int spine, const int page, const std::optional<uint32_t> offset) {
    spine_ = spine;
    page_ = page;
    offset_ = offset;
  }
  // The pinned position when this page still shows it, otherwise the page's own start.
  std::optional<uint32_t> positionOf(const int spine, const int page, const std::optional<uint32_t> pageStart) const {
    return offset_ && spine == spine_ && page == page_ ? offset_ : pageStart;
  }

 private:
  int spine_ = -1;
  int page_ = -1;
  std::optional<uint32_t> offset_;
};

}  // namespace lingua
