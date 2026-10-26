#include <Background.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace claudecli;

auto tStartLine = test("Background/the id --bg prints") = []
{
    auto started = parseBackgroundStartOutput(
        "Starting background service\xE2\x80\xA6\n"
        "backgrounded \xC2\xB7 b818d30b \xC2\xB7 echo hello; sleep 3\n"
        "  claude agents             list sessions\n");

    check(started.has_value());
    check(started && started->shortId == "b818d30b");
    check(started && started->name == "echo hello; sleep 3");
    check(!parseBackgroundStartOutput("Workspace not trusted."));
};

auto tAgentListing = test("Background/agents --json entries") = []
{
    auto listing = parseAgentListing(
        R"([{"pid":90316,"cwd":"/a","kind":"interactive","startedAt":1792741503786,)"
        R"("sessionId":"df2df0c9","name":"10-oct-e8","status":"idle"},)"
        R"({"id":"b818d30b","cwd":"/b","kind":"background","startedAt":1793042666110,)"
        R"("sessionId":"b818d30b-27c2","state":"done"}])");

    constexpr auto agentCount = std::size_t {2};
    check(listing.parseError.empty());
    check(listing.agents.size() == agentCount);
    check(!listing.agents[0].id);
    check(listing.agents[0].status == std::optional<std::string> {"idle"});
    check(listing.agents[1].id == std::optional<std::string> {"b818d30b"});
    check(listing.agents[1].state == std::optional<std::string> {"done"});
    check(!parseAgentListing("{}").parseError.empty());
};
