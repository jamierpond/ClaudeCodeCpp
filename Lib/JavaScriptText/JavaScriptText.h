#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace javascripttext
{
// Text the way JavaScript produces it, for matching what a Node or Bun
// program printed or computed byte for byte.

// Number.prototype.toString(): the shortest round-trip digits, in exponent
// form below 1e-6 and from 1e21.
std::string formatJavaScriptNumber(double value);

// Number.prototype.toString(base) for an integer: digits 0-9 then a-z.
std::string formatIntegerInBase(std::int64_t value, unsigned base);

// The UTF-16 code units a JavaScript string holds for UTF-8 text; malformed
// bytes become U+FFFD.
std::u16string convertToUtf16(std::string_view utf8);

// `h = (h << 5) - h + s.charCodeAt(i) | 0` over the string: Java's
// String.hashCode, the hash JavaScript code most often hand-rolls.
std::int32_t hashString(const std::u16string& units);

// The JSON object's text without one top-level member, every other byte as it
// was. Expects JSON.stringify's compact form.
std::string removeTopLevelMember(std::string_view objectText, std::string_view key);
} // namespace javascripttext
