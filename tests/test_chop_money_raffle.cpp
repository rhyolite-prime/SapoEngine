//
//  Sapo Engine — Chop Money raffle flow: the "Select Tickets" stage.
//
//  Runs examples/chop_money_raffle.json through the VirtualMachine with a
//  scripted transport, so the exact USSD screen shown to the customer is
//  covered: active ticket groups only, one line per package as
//  "<n>. <name> (GHS <unitPrice * quantity>)", plus "0. Back".
//
#include "test_helpers.hpp"

#include <cstdlib>
#include <fstream>
#include <string>

using namespace sapo;
using nlohmann::json;

namespace {

    constexpr const char *kRafflesUrl = "GET https://nsaa-api.rhyoliteprime.com/api/v1/raffle/get-active-raffles";
    constexpr const char *kOptionsUrl = "GET https://nsaa-api.rhyoliteprime.com/api/v1/raffle/get-active-raffle-options";
    constexpr const char *kGroupsUrl = "GET https://nsaa-api.rhyoliteprime.com/api/v1/cms/tickets/get-groups";
    constexpr const char *kBuyUrl = "POST https://nsaa-api.rhyoliteprime.com/api/v1/ticket/buy";

    constexpr const char *kExpectedMenu =
        "Select Tickets:\n"
        "1. 10 Tickets (GHS 50.00)\n"
        "2. 5 Tickets (GHS 25.00)\n"
        "3. 2 Tickets (GHS 10.00)\n"
        "0. Back\n"
        "00. Main Menu";

    constexpr const char *kOptionMenu = "Select Option for Weekly Chop Money:\n1. Chop Money GHS 10\n0. Back\n00. Main Menu";

    constexpr const char *kMainMenu =
        "Welcome to Chop Money Raffle\n"
        "1. Buy Tickets\n"
        "2. My Tickets\n"
        "3. Upcoming Raffles\n"
        "4. Account\n"
        "5. Help and Support";

    /// The live `get-groups` payload: the "1 Ticket" package is isActive=false.
    json groupsPayload() {
        return json::parse(R"({
          "error": null, "message": "", "success": true, "targetUrl": "",
          "result": { "data": [
            {"createdAt":"2026-07-25 00:24:21.373194","id":"e8036a4a-1879-4fdf-88d3-b65a53c42ed6","isActive":true,"name":"10 Tickets","quantity":10,"unitPrice":"5.00"},
            {"createdAt":"2026-07-25 00:24:09.434145","id":"961ae756-86e2-43c9-8667-c6c194f75526","isActive":true,"name":"5 Tickets","quantity":5,"unitPrice":"5.00"},
            {"createdAt":"2026-07-25 00:24:21.000000","id":"18439554-2a20-4c34-8f4b-95214b6cef41","isActive":true,"name":"2 Tickets","quantity":2,"unitPrice":"5.00"},
            {"createdAt":"2026-07-25 00:19:52.421009","id":"e51ff197-6831-4291-b490-d7cd0a9b027f","isActive":false,"name":"1 Ticket","quantity":1,"unitPrice":"5.00"}
          ]},
          "lowerBound":1,"pageNo":1,"pageSize":10,"totalCount":4,"totalPages":1,"upperBound":4
        })");
    }

    json loadRaffleBlueprint() {
        const char *dir = std::getenv("SAPO_BLUEPRINT_DIR");
        std::ifstream in(std::string(dir != nullptr ? dir : "examples") + "/chop_money_raffle.json");
        REQUIRE(in.good());
        return json::parse(in);
    }

    /// Wires the three upstream calls the buy-ticket path makes.
    void scriptUpstream(testing::Fixture &fixture, const json &groups) {
        fixture.transport->jsonResponse(kRafflesUrl, json::parse(R"({
            "success": true, "message": "", "result": {"data": [{"id":"raffle-1","name":"Weekly Chop Money"}]}})"));
        fixture.transport->jsonResponse(kOptionsUrl, json::parse(R"({
            "success": true, "message": "", "result": {"data": [{"id":"opt-1","name":"Chop Money GHS 10"}]}})"));
        fixture.transport->jsonResponse(kGroupsUrl, groups);
        fixture.transport->jsonResponse("GET https://nsaa-api.rhyoliteprime.com/api/v1/raffle/get-weekly",
            json::parse(R"({"success": true, "message": "", "result": [{"id":"raffle-9","name":"Friday Draw"}]})"));
        fixture.transport->jsonResponse(kBuyUrl, json::parse(R"({
            "success": true, "message": "Authorize the payment on your phone to complete your purchase."})"));
        fixture.transport->jsonResponse("POST https://nsaa-api.rhyoliteprime.com/api/v1/customers/get-ticket-summary",
            json::parse(R"({"success": true, "message": "", "result": {"data": [
                {"raffleId":"raffle-1","raffleName":"Weekly Chop Money","ticketAlias":"CM-001","quantity":2}]}})"));
    }

    /// Walks main menu → Buy Tickets → raffle → raffle option and returns the
    /// outcome of choosing that option (the Select Tickets stage).
    runtime::ExecutionOutcome chooseRaffleOption(runtime::VirtualMachine &vm, const json &blueprint) {
        auto outcome = vm.runBlueprint(blueprint, {{"msisdn", "0242602262"}});
        REQUIRE(outcome.status == "awaiting_input");            // main menu
        outcome = vm.resumeSession(outcome.session_id, "1");    // Buy Tickets
        REQUIRE(outcome.status == "awaiting_input");
        outcome = vm.resumeSession(outcome.session_id, "1");    // raffle
        REQUIRE(outcome.status == "awaiting_input");
        return vm.resumeSession(outcome.session_id, "1");       // raffle option
    }

} // namespace

TEST_CASE("chop money raffle: Select Tickets lists active packages with unit price x quantity",
          "[examples][chop-money]") {
    testing::Fixture fixture;
    scriptUpstream(fixture, groupsPayload());
    auto vm = fixture.machine();

    const auto parked = chooseRaffleOption(*vm, loadRaffleBlueprint());
    REQUIRE(parked.status == "awaiting_input");
    REQUIRE(parked.cursor == "menu_groups");
    CHECK(parked.prompt["message"] == kExpectedMenu);          // inactive "1 Ticket" is not offered

    SECTION("an out-of-range choice re-renders the same menu") {
        const auto again = vm->resumeSession(parked.session_id, "9");
        CHECK(again.status == "awaiting_input");
        CHECK(again.prompt["message"] == kExpectedMenu);
    }

    SECTION("0 goes back to the raffle option menu") {
        const auto back = vm->resumeSession(parked.session_id, "0");
        CHECK(back.status == "awaiting_input");
        CHECK(back.prompt["message"] == kOptionMenu);
    }

    SECTION("the chosen package drives the purchase and reports its total") {
        const auto buy = vm->resumeSession(parked.session_id, "3");   // "2 Tickets"
        REQUIRE(buy.status == "terminated");
        CHECK(buy.output.value("ticketGroup", "") == "2 Tickets");
        CHECK(buy.output.value("ticketGroupId", "") == "18439554-2a20-4c34-8f4b-95214b6cef41");
        CHECK(buy.output.value("selectedOptionValue", "") == "opt-1");
        CHECK(buy.output.value("quantity", 0) == 2);
        CHECK(buy.output.value("ticketUnitPrice", "") == "5.00");
        CHECK(buy.output.value("ticketTotalPrice", "") == "10.00");
        CHECK(buy.output.value("api_success", false) == true);
    }
}

TEST_CASE("chop money raffle: no active package falls through to the unavailable notice",
          "[examples][chop-money]") {
    testing::Fixture fixture;
    scriptUpstream(fixture, json::parse(R"({
        "success": true, "message": "", "result": {"data": [
          {"id":"e51ff197-6831-4291-b490-d7cd0a9b027f","isActive":false,"name":"1 Ticket","quantity":1,"unitPrice":"5.00"}]}})"));
    auto vm = fixture.machine();

    const auto outcome = chooseRaffleOption(*vm, loadRaffleBlueprint());

    REQUIRE(outcome.status == "terminated");
    CHECK(outcome.output.value("action", "") == "get_ticket_groups");
    CHECK(outcome.output.value("message", "") == "No ticket packages are available at the moment. Please check back later.");
}

TEST_CASE("chop money raffle: every screen but the main menu offers 00 back to the main menu",
          "[examples][chop-money]") {
    testing::Fixture fixture;
    scriptUpstream(fixture, groupsPayload());
    auto vm = fixture.machine();
    const auto blueprint = loadRaffleBlueprint();

    struct Screen {
        std::string id;
        std::vector<std::string> path;      // answers that walk there from the main menu
    };
    const std::vector<Screen> screens = {
        {"main_menu",       {}},
        {"menu_raffles",    {"1"}},
        {"menu_options",    {"1", "1"}},
        {"menu_groups",     {"1", "1", "1"}},
        {"my_tickets",      {"2"}},
        {"menu_tickets",    {"2", "1234"}},
        {"menu_weekly",     {"3"}},
        {"menu_account",    {"4"}},
        {"account_old_pin", {"4", "3"}},
        {"account_new_pin", {"4", "3", "1234"}},
    };

    for (const auto &screen : screens) {
        DYNAMIC_SECTION(screen.id) {
            auto outcome = vm->runBlueprint(blueprint, {{"msisdn", "0242602262"}});
            for (const auto &answer : screen.path) {
                REQUIRE(outcome.status == "awaiting_input");
                outcome = vm->resumeSession(outcome.session_id, answer);
            }
            REQUIRE(outcome.status == "awaiting_input");
            REQUIRE(outcome.cursor == screen.id);
            const std::string message = outcome.prompt.value("message", std::string());

            if (screen.id == "main_menu") {
                CHECK(message == kMainMenu);                                   // no escape hatch needed here
                CHECK(message.find("00. Main Menu") == std::string::npos);
            } else {
                const std::string option = "\n00. Main Menu";
                REQUIRE(message.size() > option.size());
                CHECK(message.compare(message.size() - option.size(), option.size(), option) == 0);

                const auto home = vm->resumeSession(outcome.session_id, "00");
                REQUIRE(home.status == "awaiting_input");
                CHECK(home.cursor == "main_menu");                             // main menu is (re)initialised
                CHECK(home.prompt.value("message", std::string()) == kMainMenu);

                const auto routed = vm->resumeSession(home.session_id, "5");   // and is fully usable again
                CHECK(routed.status == "terminated");
                CHECK(routed.output.value("action", "") == "help_support");
            }
        }
    }
}

TEST_CASE("chop money raffle: 00 on an out-of-range entry is not mistaken for 0 (Back)",
          "[examples][chop-money]") {
    testing::Fixture fixture;
    scriptUpstream(fixture, groupsPayload());
    auto vm = fixture.machine();

    const auto parked = chooseRaffleOption(*vm, loadRaffleBlueprint());
    REQUIRE(parked.cursor == "menu_groups");

    const auto home = vm->resumeSession(parked.session_id, "00");
    REQUIRE(home.status == "awaiting_input");
    CHECK(home.cursor == "main_menu");
    CHECK(home.prompt.value("message", std::string()) == kMainMenu);
}
