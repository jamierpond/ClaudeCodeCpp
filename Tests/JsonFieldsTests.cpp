#include <JsonFields.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace jsonfields;

auto tLooseReads = test("JsonFields/missing or mistyped members read as empty") = []
{
    auto value = Miro::Json::parse(R"({"a":"x","n":1,"errors":["first",2]})");

    check(readStringField(value, "a") == "x");
    check(readStringField(value, "n").empty());
    check(readStringField(value, "missing").empty());
    check(readStringField(Miro::JSON {"not an object"}, "a").empty());
    check(readField(value, "missing").isNull());
    check(hasField(value, "n"));
    check(!hasField(value, "missing"));
    check(readFirstStringInArray(value, "errors") == "first");
    check(readFirstStringInArray(value, "a").empty());
};
