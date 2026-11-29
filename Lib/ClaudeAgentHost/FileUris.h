#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace claudehost
{
// file: URIs for native paths, as AHP carries working directories:
// "/Users/a b" is "file:///Users/a%20b", "C:\work" is "file:///C:/work".
std::string makeFileUri(std::string_view path);

// The native path a file: URI names; nullopt for any other URI.
std::optional<std::string> readFilePathFromUri(std::string_view uri);

// The last component of a path, for a project's display name.
std::string getLastPathComponent(std::string_view path);
} // namespace claudehost
