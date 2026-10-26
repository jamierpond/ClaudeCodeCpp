#include <LineSplitter.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace textlines;

auto tWholeLines = test("LineSplitter/lines across chunk boundaries") = []
{
    auto splitter = LineSplitter {};

    check(splitter.appendChunk("{\"a\":").empty());

    auto lines = splitter.appendChunk("1}\n{\"b\":2}\n{\"c\"");
    check(lines == std::vector<std::string> {"{\"a\":1}", "{\"b\":2}"});

    check(splitter.appendChunk(":3}\n") == std::vector<std::string> {"{\"c\":3}"});
    check(!splitter.takeUnterminatedLine());
};

auto tSplitUtf8 = test("LineSplitter/a UTF-8 sequence split between reads") = []
{
    auto splitter = LineSplitter {};
    auto text = std::string {"{\"t\":\"caf\xC3\xA9 \xE2\x9C\x93\"}\n"};
    auto lines = std::vector<std::string> {};

    for (auto character: text)
    {
        for (auto& line: splitter.appendChunk(std::string_view {&character, 1}))
            lines.push_back(std::move(line));
    }

    check(lines.size() == 1);
    check(lines[0] + "\n" == text);
};

auto tUnterminated = test("LineSplitter/the last line without a newline") = []
{
    auto splitter = LineSplitter {};
    splitter.appendChunk("x\ny");

    check(splitter.takeUnterminatedLine() == std::optional<std::string> {"y"});
    check(!splitter.takeUnterminatedLine());
};

auto tEmptyLines = test("LineSplitter/empty lines are lines") = []
{
    auto splitter = LineSplitter {};
    check(splitter.appendChunk("\n\n") == std::vector<std::string> {"", ""});
};

auto tTerminate = test("LineSplitter/terminating a line") = []
{
    check(terminateLine("a") == "a\n");
    check(terminateLine("a\n") == "a\n");
    check(terminateLine("") == "\n");
};
