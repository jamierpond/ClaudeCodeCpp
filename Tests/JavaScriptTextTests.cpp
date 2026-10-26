#include <JavaScriptText.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace javascripttext;

auto tJavaScriptNumbers =
    test("PrintOutput/numbers print as JavaScript prints them") = []
{
    check(formatJavaScriptNumber(0.000001) == "0.000001");
    check(formatJavaScriptNumber(0.0000001) == "1e-7");
    check(formatJavaScriptNumber(1.5) == "1.5");
    check(formatJavaScriptNumber(100.0) == "100");
    check(formatJavaScriptNumber(0.1) == "0.1");
    check(formatJavaScriptNumber(1e21) == "1e+21");
    check(formatJavaScriptNumber(123456789012.0) == "123456789012");
    check(formatJavaScriptNumber(2.5e-8) == "2.5e-8");
};

auto tRemoveMember = test("PrintOutput/one member removed, the rest untouched") = []
{
    check(removeTopLevelMember("{\"a\":1,\"b\":{\"c\":\"}\"},\"d\":[1,2]}", "b")
          == "{\"a\":1,\"d\":[1,2]}");
    check(removeTopLevelMember("{\"a\":1,\"b\":\"x,y\"}", "b") == "{\"a\":1}");
    check(removeTopLevelMember("{\"b\":2,\"a\":1}", "b") == "{\"a\":1}");
    check(removeTopLevelMember("{\"a\":{\"b\":2}}", "b") == "{\"a\":{\"b\":2}}");
    check(removeTopLevelMember("{\"a\":\"\\\"b\\\"\"}", "b")
          == "{\"a\":\"\\\"b\\\"\"}");
};

auto tUtf16 = test("JavaScriptText/UTF-16 code units of UTF-8 text") = []
{
    check(convertToUtf16("a\xC3\xA9") == std::u16string {u"a\u00E9"});
    check(convertToUtf16("\xF0\x9F\x98\x80") == std::u16string {u"\U0001F600"});
    check(convertToUtf16("\xFF") == std::u16string {u"\uFFFD"});
};

auto tHash = test("JavaScriptText/the (h << 5) - h string hash") = []
{
    // Java's "hello".hashCode() and the same loop in JavaScript.
    constexpr auto helloHash = std::int32_t {99162322};
    constexpr auto overflowingHash = std::int32_t {-2053640444};

    check(hashString(u"hello") == helloHash);
    check(hashString(u"Hello, wraparound!") == overflowingHash);
};

auto tBase = test("JavaScriptText/integers in any base") = []
{
    constexpr auto base36 = 36U;
    constexpr auto base16 = 16U;
    constexpr auto sample = std::int64_t {1094063863};
    constexpr auto negative = std::int64_t {-255};

    check(formatIntegerInBase(sample, base36) == "i3dl2v");
    check(formatIntegerInBase(negative, base16) == "-ff");
    check(formatIntegerInBase(0, base36) == "0");
};
