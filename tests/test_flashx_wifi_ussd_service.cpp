//
// FlashX WiFi USSD blueprint: menus, Magma plan loading, pagination, and checkout.
// All HTTP calls are served by MockTransport so these tests never hit a real API.
//
#include "test_helpers.hpp"

#include <cstdlib>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

using namespace sapo;
using nlohmann::json;

namespace {

    constexpr const char *kDialerMsisdn = "0244256444";
    constexpr const char *kVolumeUrl =
        "GET http://localhost:5702/api/v1/magma/portal/plans?zone=HQ&planType=VOLUME";
    constexpr const char *kUnlimitedUrl =
        "GET http://localhost:5702/api/v1/magma/portal/plans?zone=HQ&planType=UNLIMITED";
    constexpr const char *kCheckoutUrl =
        "POST http://localhost:5702/api/v1/magma/portal/checkout/ussd";
    constexpr const char *kClientId = "ceQlCEgRYWds";
    constexpr const char *kClientSecret = "ZmCEESPQBouBwFnvarMS";
    constexpr const char *kZoneId = "fc08f356-2e47-d0fb-84b5-6cf23ceba67d";

    constexpr const char *kMainMenu =
        "Welcome to FlashX WiFi\n"
        "1. Buy Internet Plan\n"
        "2. Check Balance\n"
        "3. Manage Account\n"
        "4. Customer Support";
    constexpr const char *kBuyPlanMenu =
        "Buy Internet Plan\n"
        "1. Limited Plans\n"
        "2. Unlimited Plans\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kManageMenu =
        "Manage Account\n"
        "1. Create Account\n"
        "2. Change Username\n"
        "3. Change PIN\n"
        "4. Pending Payments\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kPurchaseMenu =
        "Purchase Options\n"
        "1. Buy for Myself\n"
        "2. Buy for Someone Else\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kBeneficiaryPrompt =
        "Enter Beneficiary Phone Number\n"
        "0. Back\n"
        "00. Main Menu";

    json loadBlueprint() {
        const char *dir = std::getenv("SAPO_BLUEPRINT_DIR");
        std::ifstream in(std::string(dir != nullptr ? dir : "examples") + "/flashx_wifi_ussd_service.json");
        REQUIRE(in.good());
        return json::parse(in);
    }

    json volumePlans() {
        return json::parse(R"({
          "error": null, "message": "Active plans", "success": true, "targetUrl": "",
          "result": [
            {"id":"35dac097-12b6-401b-64d6-f648d82cf16d","name":"1 GB","planCode":"GB-1","planType":"VOLUME","price":5},
            {"id":"4a166538-91c6-198a-0bb6-5be0c1d7300b","name":"2 GB","planCode":"GB-2","planType":"VOLUME","price":10},
            {"id":"e580628e-84c5-e0b4-881d-807c0f53a476","name":"3 GB","planCode":"GB-3","planType":"VOLUME","price":15},
            {"id":"eb3581e8-6be1-29a5-0945-f6e7eaeabfb0","name":"7 GB","planCode":"GB-7","planType":"VOLUME","price":34}
          ]
        })");
    }

    json unlimitedPlans() {
        return json::parse(R"({
          "error": null, "message": "Active plans", "success": true, "targetUrl": "",
          "result": [
            {"id":"ab00b93c-6921-5a98-7a6a-0e356b2289be","name":"24 Hours","planCode":"UNL-24H","planType":"UNLIMITED","price":13},
            {"id":"ad692a1c-ad35-c958-7971-8e2e6ca39d21","name":"7 Days","planCode":"UNL-7D","planType":"UNLIMITED","price":72},
            {"id":"1ff6b4ad-d5fb-37a0-ad19-fe6cc6abe578","name":"30 Days","planCode":"UNL-30D","planType":"UNLIMITED","price":286},
            {"id":"32b32e1a-cfff-d01a-359c-f936002e4560","name":"60 Days","planCode":"UNL-60D","planType":"UNLIMITED","price":551}
          ]
        })");
    }

    void scriptPlans(testing::Fixture &fixture) {
        fixture.transport->jsonResponse(kVolumeUrl, volumePlans());
        fixture.transport->jsonResponse(kUnlimitedUrl, unlimitedPlans());
    }

    runtime::ExecutionOutcome openPlanMenu(runtime::VirtualMachine &vm, const json &blueprint,
                                           const std::string &plan_type) {
        auto outcome = vm.runBlueprint(blueprint, {{"msisdn", kDialerMsisdn}});
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "main_menu");
        outcome = vm.resumeSession(outcome.session_id, "1");
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "buy_plan_menu");
        outcome = vm.resumeSession(outcome.session_id, plan_type);
        REQUIRE(outcome.status == "awaiting_input");
        return outcome;
    }

    void checkMagmaHeaders(const http::Request &request) {
        CHECK(request.headers.value("ClientId", "") == kClientId);
        CHECK(request.headers.value("ClientSecret", "") == kClientSecret);
        CHECK(request.headers.value("Accept", "") == "application/json");
    }

} // namespace

TEST_CASE("FlashX WiFi: main menu and pending Check Balance API placeholder",
          "[examples][flashx-wifi]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    const auto menu = vm->runBlueprint(blueprint, {{"msisdn", kDialerMsisdn}});
    REQUIRE(menu.status == "awaiting_input");
    REQUIRE(menu.cursor == "main_menu");
    CHECK(menu.prompt["message"] == kMainMenu);

    const auto balance = vm->resumeSession(menu.session_id, "2");
    REQUIRE(balance.status == "terminated");
    CHECK(balance.output.value("action", "") == "check_balance");
    CHECK(balance.output.value("success", true) == false);
    CHECK(balance.output.value("msisdn", "") == kDialerMsisdn);
    CHECK(balance.output.value("message", "").find("Magma Net API request and response details are pending") != std::string::npos);
    CHECK(fixture.transport->callCount() == 0); // Do not invent or call an unprovided endpoint.
}

TEST_CASE("FlashX WiFi: Manage Account routes and placeholders",
          "[examples][flashx-wifi]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto menu = vm->runBlueprint(blueprint, {{"msisdn", kDialerMsisdn}});
    menu = vm->resumeSession(menu.session_id, "3");
    REQUIRE(menu.status == "awaiting_input");
    REQUIRE(menu.cursor == "manage_account_menu");
    CHECK(menu.prompt["message"] == kManageMenu);

    const auto back = vm->resumeSession(menu.session_id, "0");
    REQUIRE(back.status == "awaiting_input");
    CHECK(back.cursor == "main_menu");
    CHECK(back.prompt["message"] == kMainMenu);

    const std::vector<std::pair<std::string, std::string>> account_options = {
        {"1", "Create Account is not configured yet."},
        {"2", "Change Username is not configured yet."},
        {"3", "Change PIN is not configured yet."},
        {"4", "Pending Payments is not configured yet."},
    };
    for (const auto &[choice, expected] : account_options) {
        auto run = vm->runBlueprint(blueprint, {{"msisdn", kDialerMsisdn}});
        run = vm->resumeSession(run.session_id, "3");
        run = vm->resumeSession(run.session_id, choice);
        REQUIRE(run.status == "terminated");
        CHECK(run.output.value("message", "").find(expected) != std::string::npos);
    }

    auto home_run = vm->runBlueprint(blueprint, {{"msisdn", kDialerMsisdn}});
    home_run = vm->resumeSession(home_run.session_id, "3");
    const auto home = vm->resumeSession(home_run.session_id, "00");
    REQUIRE(home.status == "awaiting_input");
    CHECK(home.cursor == "main_menu");
    CHECK(home.prompt["message"] == kMainMenu);
}

TEST_CASE("FlashX WiFi: Customer Support displays the provided contact details",
          "[examples][flashx-wifi]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto outcome = vm->runBlueprint(blueprint, {{"msisdn", kDialerMsisdn}});
    outcome = vm->resumeSession(outcome.session_id, "4");

    REQUIRE(outcome.status == "terminated");
    CHECK(outcome.output.value("message", "") ==
          "Contact Us\nCall: 0241880233\nWhatsApp: 0241880233\nEmail: info@peroapextechnologies.com");
}

TEST_CASE("FlashX WiFi: Limited plans paginate, preserve ids, and initialize self checkout",
          "[examples][flashx-wifi]") {
    testing::Fixture fixture;
    scriptPlans(fixture);
    fixture.transport->jsonResponse(kCheckoutUrl, json::parse(R"({
      "success": true,
      "message": "Authorize the payment on your phone to complete your purchase."
    })"));
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto page1 = openPlanMenu(*vm, blueprint, "1");
    REQUIRE(page1.cursor == "menu_limited_plans");
    CHECK(page1.prompt["message"] ==
          "Select a Limited Plan:\n"
          "1. 1 GB (GHS 5)\n"
          "2. 2 GB (GHS 10)\n"
          "3. 3 GB (GHS 15)\n"
          "n. Next\n"
          "0. Back\n"
          "00. Main Menu");
    CHECK(page1.prompt["page"] == 1);
    CHECK(page1.prompt["page_count"] == 2);

    const auto get_request = fixture.transport->lastRequest();
    REQUIRE(get_request.has_value());
    CHECK(get_request->url == "http://localhost:5702/api/v1/magma/portal/plans?zone=HQ&planType=VOLUME");
    checkMagmaHeaders(*get_request);

    auto page2 = vm->resumeSession(page1.session_id, "n");
    REQUIRE(page2.status == "awaiting_input");
    CHECK(page2.cursor == "menu_limited_plans");
    CHECK(page2.prompt["page"] == 2);
    CHECK(page2.prompt["message"] ==
          "Select a Limited Plan:\n"
          "1. 7 GB (GHS 34)\n"
          "p. Previous\n"
          "0. Back\n"
          "00. Main Menu");

    auto first_page_again = vm->resumeSession(page2.session_id, "p");
    REQUIRE(first_page_again.status == "awaiting_input");
    CHECK(first_page_again.prompt["page"] == 1);
    auto purchase = vm->resumeSession(first_page_again.session_id, "3");
    REQUIRE(purchase.status == "awaiting_input");
    REQUIRE(purchase.cursor == "purchase_options");
    CHECK(purchase.prompt["message"] == kPurchaseMenu);

    const auto bought = vm->resumeSession(purchase.session_id, "1");
    REQUIRE(bought.status == "terminated");
    CHECK(bought.output.value("message", "") ==
          "Authorize the payment on your phone to complete your purchase.");
    CHECK(bought.output.value("success", false) == true);
    CHECK(bought.output.value("planId", "") == "e580628e-84c5-e0b4-881d-807c0f53a476");
    CHECK(bought.output.value("msisdn", "") == kDialerMsisdn);

    const auto post = fixture.transport->lastRequest();
    REQUIRE(post.has_value());
    CHECK(post->method == "POST");
    CHECK(post->url == "http://localhost:5702/api/v1/magma/portal/checkout/ussd");
    checkMagmaHeaders(*post);
    CHECK(post->headers.value("Content-Type", "") == "application/json");
    REQUIRE(post->body.has_value());
    CHECK(post->body->value("zoneId", "") == kZoneId);
    CHECK(post->body->value("planId", "") == "e580628e-84c5-e0b4-881d-807c0f53a476");
    CHECK(post->body->value("msisdn", "") == kDialerMsisdn);
    CHECK(post->body->value("provider", "") == "mtn");
    CHECK_FALSE(post->body->contains("beneficiaryMsisdn"));
}

TEST_CASE("FlashX WiFi: dynamic plan menu Back and Main Menu escapes are distinct",
          "[examples][flashx-wifi]") {
    testing::Fixture fixture;
    scriptPlans(fixture);
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto back_session = openPlanMenu(*vm, blueprint, "1");
    const auto back = vm->resumeSession(back_session.session_id, "0");
    REQUIRE(back.status == "awaiting_input");
    CHECK(back.cursor == "buy_plan_menu");
    CHECK(back.prompt["message"] == kBuyPlanMenu);

    auto home_session = openPlanMenu(*vm, blueprint, "1");
    const auto home = vm->resumeSession(home_session.session_id, "00");
    REQUIRE(home.status == "awaiting_input");
    CHECK(home.cursor == "main_menu");
    CHECK(home.prompt["message"] == kMainMenu);

    auto purchase_session = openPlanMenu(*vm, blueprint, "1");
    auto purchase = vm->resumeSession(purchase_session.session_id, "1");
    REQUIRE(purchase.cursor == "purchase_options");
    const auto purchase_back = vm->resumeSession(purchase.session_id, "0");
    REQUIRE(purchase_back.status == "awaiting_input");
    CHECK(purchase_back.cursor == "menu_limited_plans");
    CHECK(purchase_back.prompt["message"].get<std::string>().find("0. Back\n00. Main Menu") != std::string::npos);
}

TEST_CASE("FlashX WiFi: Unlimited plan id is sent for beneficiary bill prompt",
          "[examples][flashx-wifi]") {
    testing::Fixture fixture;
    scriptPlans(fixture);
    fixture.transport->jsonResponse(kCheckoutUrl, json::parse(R"({
      "success": true,
      "message": "A payment prompt was sent to the beneficiary."
    })"));
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto plans = openPlanMenu(*vm, blueprint, "2");
    REQUIRE(plans.cursor == "menu_unlimited_plans");
    CHECK(plans.prompt["message"] ==
          "Select an Unlimited Plan:\n"
          "1. 24 Hours (GHS 13)\n"
          "2. 7 Days (GHS 72)\n"
          "3. 30 Days (GHS 286)\n"
          "n. Next\n"
          "0. Back\n"
          "00. Main Menu");
    const auto get_request = fixture.transport->lastRequest();
    REQUIRE(get_request.has_value());
    CHECK(get_request->url == "http://localhost:5702/api/v1/magma/portal/plans?zone=HQ&planType=UNLIMITED");
    checkMagmaHeaders(*get_request);

    auto purchase = vm->resumeSession(plans.session_id, "2"); // 7 Days
    REQUIRE(purchase.status == "awaiting_input");
    CHECK(purchase.cursor == "purchase_options");
    auto beneficiary = vm->resumeSession(purchase.session_id, "2");
    REQUIRE(beneficiary.status == "awaiting_input");
    CHECK(beneficiary.cursor == "beneficiary_phone_input");
    CHECK(beneficiary.prompt["message"] == kBeneficiaryPrompt);

    const auto bought = vm->resumeSession(beneficiary.session_id, "0242999000");
    REQUIRE(bought.status == "terminated");
    CHECK(bought.output.value("message", "") == "A payment prompt was sent to the beneficiary.");
    CHECK(bought.output.value("planId", "") == "ad692a1c-ad35-c958-7971-8e2e6ca39d21");

    const auto post = fixture.transport->lastRequest();
    REQUIRE(post.has_value());
    CHECK(post->method == "POST");
    CHECK(post->url == "http://localhost:5702/api/v1/magma/portal/checkout/ussd");
    checkMagmaHeaders(*post);
    REQUIRE(post->body.has_value());
    CHECK(post->body->value("zoneId", "") == kZoneId);
    CHECK(post->body->value("planId", "") == "ad692a1c-ad35-c958-7971-8e2e6ca39d21");
    CHECK(post->body->value("msisdn", "") == kDialerMsisdn);
    CHECK(post->body->value("provider", "") == "mtn");
    CHECK(post->body->value("beneficiaryMsisdn", "") == "0242999000");
}

TEST_CASE("FlashX WiFi: Beneficiary input can return to Purchase Options or Main Menu",
          "[examples][flashx-wifi]") {
    testing::Fixture fixture;
    scriptPlans(fixture);
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto plans = openPlanMenu(*vm, blueprint, "1");
    auto purchase = vm->resumeSession(plans.session_id, "1");
    auto beneficiary = vm->resumeSession(purchase.session_id, "2");
    REQUIRE(beneficiary.cursor == "beneficiary_phone_input");
    const auto back = vm->resumeSession(beneficiary.session_id, "0");
    REQUIRE(back.status == "awaiting_input");
    CHECK(back.cursor == "purchase_options");
    CHECK(back.prompt["message"] == kPurchaseMenu);

    auto plans_again = openPlanMenu(*vm, blueprint, "1");
    auto purchase_again = vm->resumeSession(plans_again.session_id, "1");
    auto beneficiary_again = vm->resumeSession(purchase_again.session_id, "2");
    const auto home = vm->resumeSession(beneficiary_again.session_id, "00");
    REQUIRE(home.status == "awaiting_input");
    CHECK(home.cursor == "main_menu");
    CHECK(home.prompt["message"] == kMainMenu);
}
