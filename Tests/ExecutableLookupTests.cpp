#include <ExecutableLookup.h>

#include <eacp/Core/Utils/Files.h>

#include <NanoTest/NanoTest.h>

#include <sys/stat.h>

using namespace nano;
using namespace executablelookup;

namespace
{
constexpr auto executableMode = 0755;
constexpr auto plainFileMode = 0644;

std::string
    makeFile(const eacp::FilePath& directory, std::string_view name, int mode)
{
    eacp::Files::createDirectories(directory);
    auto path = (directory / name).str();
    eacp::Files::appendFile(path, std::string_view {"#!/bin/sh\n"});
    ::chmod(path.c_str(), static_cast<mode_t>(mode));
    return path;
}
} // namespace

auto tSearchPath = test("ExecutableLookup/PATH is split like a shell's") = []
{ check(splitSearchPath("/a::/b:") == std::vector<std::string> {"/a", "/b"}); };

auto tFind =
    test("ExecutableLookup/executables in order, once, never the excluded one") = []
{
    auto root = eacp::Files::nonexistentChild(
        eacp::FilePath::tempDirectory(), "ExecutableLookup", "");
    auto first = makeFile(root / "first", "tool", executableMode);
    makeFile(root / "plain", "tool", plainFileMode);
    auto second = makeFile(root / "second", "tool", executableMode);
    auto directories = std::vector<std::string> {(root / "missing").str(),
                                                 (root / "first").str(),
                                                 (root / "plain").str(),
                                                 (root / "second").str(),
                                                 (root / "first").str()};

    check(findExecutables("tool", directories, {})
          == std::vector<std::string> {first, second});
    check(findExecutables("tool", directories, first)
          == std::vector<std::string> {second});
    eacp::Files::removeAll(root);
};
