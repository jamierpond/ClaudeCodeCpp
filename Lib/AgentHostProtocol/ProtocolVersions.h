#pragma once

#include <optional>
#include <string>
#include <vector>

namespace ahp
{
// The specification release this library implements.
inline constexpr auto implementedProtocolVersion = "1.1.0";

// What a host names in UnsupportedProtocolVersion's data.supportedVersions,
// and what a client offers: the compatibility baseline whose caret range
// (>=1.0.0 <2.0.0) this library accepts.
std::vector<std::string> getSupportedProtocolVersions();

// The highest offered version within ^1.0.0, as the reference
// negotiateProtocolVersion picks it; nullopt when none is acceptable or
// any offered version is malformed (where the reference throws). Unlike the
// reference, the 0.9 baseline is not accepted: this library speaks 1.x shapes.
std::optional<std::string>
    negotiateProtocolVersion(const std::vector<std::string>& offeredVersions);
} // namespace ahp
