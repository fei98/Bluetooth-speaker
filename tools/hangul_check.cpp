// Standalone checker for the Hangul API declared in ../src/hangul.h.
#undef NDEBUG
#include "../src/text_code.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

using Glyph = std::array<uint8_t, 128>;

// Guards on both sides detect writes outside the 128-byte, row-major bitmap.
constexpr std::size_t kGuard = 32;

static Glyph drawChecked(uint16_t cp) {
  std::array<uint8_t, kGuard + 128 + kGuard> first, second;
  first.fill(0xA5);
  second.fill(0x5A);
  hangul::draw(cp, first.data() + kGuard);
  hangul::draw(cp, second.data() + kGuard);
  for (std::size_t i = 0; i < kGuard; ++i) {
    assert(first[i] == 0xA5 && first[kGuard + 128 + i] == 0xA5);
    assert(second[i] == 0x5A && second[kGuard + 128 + i] == 0x5A);
  }
  // Distinct initial fills prove all 128 bytes are overwritten identically.
  assert(std::equal(first.begin() + kGuard, first.begin() + kGuard + 128,
                    second.begin() + kGuard));
  Glyph glyph;
  std::copy_n(first.begin() + kGuard, 128, glyph.begin());
  assert(std::any_of(glyph.begin(), glyph.end(),
                     [](uint8_t byte) { return byte != 0; }));
  return glyph;
}

int main() {
  std::puts("Checking all 11172 Hangul syllables...");
  std::vector<Glyph> glyphs;
  glyphs.reserve(11172);
  for (int initial = 0; initial < 19; ++initial) {
    for (int vowel = 0; vowel < 21; ++vowel) {
      for (int tail = 0; tail < 28; ++tail) {
        const uint16_t cp = static_cast<uint16_t>(
            0xAC00 + (initial * 21 + vowel) * 28 + tail);
        assert(hangul::compose(initial, vowel, tail) == cp);
        assert(hangul::supports(cp));
        glyphs.push_back(drawChecked(cp));
      }
    }
  }
  assert(glyphs.size() == 11172);
  std::sort(glyphs.begin(), glyphs.end());
  assert(std::adjacent_find(glyphs.begin(), glyphs.end()) == glyphs.end());

  std::puts("Checking compatibility letters U+3131..U+3163...");
  for (uint16_t cp = 0x3131; cp <= 0x3163; ++cp) {
    assert(hangul::supports(cp));
    (void)drawChecked(cp);
  }

  std::puts("Checking unsupported negative cases...");
  const uint16_t unsupported[] = {
      0x0000, 0x0020, 0x0041, 0x007A, 0x00A9, 0x2605, 0x4E00, 0x4E2D,
      0xABFF, 0xD7A4, 0xFFFF};
  for (uint16_t cp : unsupported) {
    assert(!hangul::supports(cp));
  }

  const char *mixed = u8"한\u1112\u1161\u11ab하\u11ab中A";
  for(int i=0;i<3;i++)assert(music::next(mixed)==0xd55c);
  assert(music::next(mixed)==0x4e2d&&music::next(mixed)=='A'&&!*mixed);
  std::puts("All Hangul checks passed.");
  return 0;
}
