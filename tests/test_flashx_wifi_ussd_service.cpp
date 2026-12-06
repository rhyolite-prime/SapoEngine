//
// FlashX WiFi USSD blueprint: menus, balance lookup, Magma plans, and checkout.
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
    constexpr const char *kBalanceUrl = "GET https://api.getflashx.com/ussd/balance";
    constexpr const char *kWaecSellUrl = "POST https://erp-api.rhyoliteprime.com/api/v1/pos/ussd/sell";
    constexpr const char *kMerchantRegistrationUrl =
        "POST https://erp-api.rhyoliteprime.com/api/v1/pos/merchant-registration";
    constexpr const char *kAffiliateSubmitUrl =
        "POST https://api.graphicnewsplus.com/api/v1/affiliate/submit-application";
    constexpr const char *kWaecServiceId = "fc08f356-2e47-d0fb-84b5-6cf23ceba37d";
    constexpr const char *kClientId = "ceQlCEgRYWds";
    constexpr const char *kClientSecret = "ZmCEESPQBouBwFnvarMS";
    constexpr const char *kZoneId = "fc08f356-2e47-d0fb-84b5-6cf23ceba67d";

    constexpr const char *kMainMenu =
        "Welcome to FlashX WiFi\n"
        "1. Buy Internet Plan\n"
        "2. Check Balance\n"
        "3. Manage Account\n"
        "4. Extra Services\n"
        "5. Customer Support";
    constexpr const char *kExtraServicesMenu =
        "Extra Services\n"
        "1. WAEC Results Voucher\n"
        "2. Graphic NewsPlus\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kGraphicNewsPlusMenu =
        "Welcome to Graphic News Plus\n"
        "1. Newspapers\n"
        "2. Combo Packages\n"
        "3. Affiliate Program\n"
        "4. My Account\n"
        "5. Help\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kGraphicNewspaperMenu =
        "Select Newspaper\n"
        "1. Daily Graphic\n"
        "2. The Mirror\n"
        "3. Graphic Business\n"
        "4. Graphic Showbiz\n"
        "5. Junior Graphic\n"
        "6. Graphic Archives\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kGraphicComboMenu =
        "Select Package\n"
        "1. Special\n"
        "2. Diva\n"
        "3. Corporate\n"
        "4. Lifestyle\n"
        "5. Family\n"
        "6. Suave\n"
        "7. Combo\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kGraphicAffiliateMenu =
        "Earn by referring subscribers!\n"
        "1. Join Affiliate Program\n"
        "2. My Affiliate Dashboard\n"
        "3. Referral Link\n"
        "4. Earnings & Commissions\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kGraphicAffiliateJoinMenu =
        "Become a Graphic News Plus\n"
        "Affiliate and earn commissions\n"
        "from referrals.\n\n"
        "1. Register\n"
        "2. Program Terms\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kGraphicAffiliateDashboard =
        "Affiliate Dashboard\n\n"
        "Referrals: 25\n"
        "Active: 18\n"
        "Pending: 7\n"
        "Earnings: GHS 250.00\n\n"
        "1. Referral Details\n"
        "2. Commission History\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kGraphicEarningsMenu =
        "Earnings & Commissions\n"
        "1. Available Balance\n"
        "2. Pending Commissions\n"
        "3. Transaction History\n"
        "4. Commission Rates\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kWaecResultsMenu =
        "WAEC Results Voucher\n"
        "1. Buy Results Checker\n"
        "2. Retrieve Lost Voucher\n"
        "3. Become a Wholesaler\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kBuyResultsCheckerMenu =
        "Buy Results Checker\n"
        "1. Buy For Self\n"
        "2. Buy In Bulk (Wholesaler PIN required)\n"
        "3. Affilliate Reseller (Earn Instantly)\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kBuyForSelfMenu =
        "Buy For Self\n"
        "1. BECE\n"
        "2. WASSCE & NOV/DEC\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kBeceSummary =
        "Purchase Summary\n"
        "Exam Type: BECE\n"
        "Sub Total: GHS 28.00\n"
        "Discount: GHS 3.00\n"
        "Total: GHS 25.00\n"
        "1. Confirm\n"
        "0. Back\n"
        "00. Main Menu";
    constexpr const char *kWassceSummary =
        "Purchase Summary\n"
        "Exam Type: WASSCE & NOV/DEC\n"
        "Sub Total: GHS 28.00\n"
        "Discount: GHS 3.00\n"
        "Total: GHS 25.00\n"
        "1. Confirm\n"
        "0. Back\n"
        "00. Main Menu";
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

    void assertBalanceFlow(const json &blueprint, const json &api_response,
                           const std::string &dialer_msisdn, const std::string &expected_api_msisdn) {
        testing::Fixture fixture;
        fixture.transport->jsonResponse(kBalanceUrl, api_response);
        auto vm = fixture.machine();

        auto menu = vm->runBlueprint(blueprint, {{"msisdn", dialer_msisdn}});
        REQUIRE(menu.status == "awaiting_input");
        REQUIRE(menu.cursor == "main_menu");
        const auto balance = vm->resumeSession(menu.session_id, "2");

        REQUIRE(balance.status == "terminated");
        CHECK(balance.output.value("action", "") == "check_balance");
        CHECK(balance.output.value("success", false) == api_response.value("success", false));
        CHECK(balance.output.value("message", "") == api_response.value("message", ""));
        CHECK(balance.output.value("msisdn", "") == expected_api_msisdn);
        CHECK(balance.output.value("data", json()) == api_response.value("data", json()));

        const auto request = fixture.transport->lastRequest();
        REQUIRE(request.has_value());
        CHECK(request->method == "GET");
        CHECK(request->url == "https://api.getflashx.com/ussd/balance");
        CHECK(request->query.value("phone", "") == expected_api_msisdn);
    }

    runtime::ExecutionOutcome enterExtraServices(runtime::VirtualMachine &vm, const json &blueprint) {
        auto outcome = vm.runBlueprint(blueprint, {{"msisdn", kDialerMsisdn}});
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "main_menu");
        return vm.resumeSession(outcome.session_id, "4");
    }

    runtime::ExecutionOutcome enterGraphicNewsPlusMenu(runtime::VirtualMachine &vm, const json &blueprint) {
        auto outcome = enterExtraServices(vm, blueprint);
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "extra_services_menu");
        return vm.resumeSession(outcome.session_id, "2");
    }

    runtime::ExecutionOutcome enterGraphicAffiliateMenu(runtime::VirtualMachine &vm, const json &blueprint) {
        auto outcome = enterGraphicNewsPlusMenu(vm, blueprint);
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "graphic_newsplus_main_menu");
        return vm.resumeSession(outcome.session_id, "3");
    }

    runtime::ExecutionOutcome enterAffiliateRegistration(runtime::VirtualMachine &vm, const json &blueprint) {
        auto outcome = enterGraphicAffiliateMenu(vm, blueprint);
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "graphic_affiliate_menu");
        outcome = vm.resumeSession(outcome.session_id, "1");
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "graphic_affiliate_join_menu");
        return vm.resumeSession(outcome.session_id, "1");
    }

    runtime::ExecutionOutcome enterWaecResultsMenu(runtime::VirtualMachine &vm, const json &blueprint) {
        auto outcome = enterExtraServices(vm, blueprint);
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "extra_services_menu");
        return vm.resumeSession(outcome.session_id, "1");
    }

    runtime::ExecutionOutcome enterBuyResultsCheckerMenu(runtime::VirtualMachine &vm, const json &blueprint) {
        auto outcome = enterWaecResultsMenu(vm, blueprint);
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "waec_results_menu");
        return vm.resumeSession(outcome.session_id, "1");
    }

    void checkErpHeaders(const http::Request &request) {
        CHECK(request.headers.value("ClientId", "") == kClientId);
        CHECK(request.headers.value("ClientSecret", "") == kClientSecret);
        CHECK(request.headers.value("Accept", "") == "application/json");
        CHECK(request.headers.value("Content-Type", "") == "application/json");
    }

    void assertWaecCheckout(const json &blueprint, const std::string &exam_choice,
                            const std::string &expected_exam_type, const std::string &expected_summary) {
        testing::Fixture fixture;
        fixture.transport->jsonResponse(kWaecSellUrl, json::parse(R"({
          "success": true, "message": "Payment prompt initiated."
        })"));
        auto vm = fixture.machine();
        auto outcome = enterBuyResultsCheckerMenu(*vm, blueprint);
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "buy_results_checker_menu");
        outcome = vm->resumeSession(outcome.session_id, "1"); // Buy For Self
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "buy_for_self_menu");
        CHECK(outcome.prompt["message"] == kBuyForSelfMenu);
        outcome = vm->resumeSession(outcome.session_id, exam_choice);
        REQUIRE(outcome.status == "awaiting_input");
        REQUIRE(outcome.cursor == "waec_purchase_summary");
        CHECK(outcome.prompt["message"] == expected_summary);
        outcome = vm->resumeSession(outcome.session_id, "1"); // Confirm
        REQUIRE(outcome.status == "terminated");
        CHECK(outcome.output.value("success", false) == true);
        CHECK(outcome.output.value("message", "") == "Payment prompt initiated.");
        CHECK(outcome.output.value("examType", "") == expected_exam_type);
        CHECK(outcome.output.value("phoneNo", "") == kDialerMsisdn);

        const auto request = fixture.transport->lastRequest();
        REQUIRE(request.has_value());
        CHECK(request->method == "POST");
        CHECK(request->url == "https://erp-api.rhyoliteprime.com/api/v1/pos/ussd/sell");
        checkErpHeaders(*request);
        REQUIRE(request->body.has_value());
        CHECK(request->body->value("serviceId", "") == kWaecServiceId);
        CHECK(request->body->value("phoneNo", "") == kDialerMsisdn);
        CHECK(request->body->value("provider", "") == "mtn");
        CHECK(request->body->value("metaData", "") == expected_exam_type);
    }

} // namespace

TEST_CASE("FlashX WiFi: Check Balance normalizes the dialer number and returns each API message",
          "[examples][flashx-wifi]") {
    const auto blueprint = loadBlueprint();

    SECTION("no active plan keeps an already-local number and returns the API message") {
        assertBalanceFlow(blueprint,
            json::parse(R"({"success":true,"message":"No active plan.","data":{"hasActivePlan":false}})"),
            "0241880233", "0241880233");
    }

    SECTION("unlimited plan converts a +233 number to a leading zero") {
        assertBalanceFlow(blueprint,
            json::parse(R"({"success":true,"message":"Plan: FlashX 24 Hours\nDays: 1\nExpires: 07 Dec 2026\nStatus: Active","data":{"hasActivePlan":true,"plan":"FlashX 24 Hours","daysLeft":1,"expiryDate":"2026-12-07T01:23:01.529Z"}})"),
            "+233241880233", "0241880233");
    }

    SECTION("volume plan converts a 233 number to a leading zero") {
        assertBalanceFlow(blueprint,
            json::parse(R"({"success":true,"message":"Plan: FlashX Daily\nTotal: 1024MB\nUsed: 463MB\nRemaining: 561MB\nStatus: Active","data":{"hasActivePlan":true,"plan":"FlashX Daily","totalDataMB":"1024","usedMB":"463","remainingMB":"561","totalBytes":485735532,"dataLimit":1073741824}})"),
            "233241880233", "0241880233");
    }
}

TEST_CASE("FlashX WiFi: Extra Services and WAEC menus route with Back and Main Menu options",
          "[examples][flashx-wifi][extra-services]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto main = vm->runBlueprint(blueprint, {{"msisdn", kDialerMsisdn}});
    REQUIRE(main.status == "awaiting_input");
    CHECK(main.prompt["message"] == kMainMenu);

    auto extra = vm->resumeSession(main.session_id, "4");
    REQUIRE(extra.status == "awaiting_input");
    REQUIRE(extra.cursor == "extra_services_menu");
    CHECK(extra.prompt["message"] == kExtraServicesMenu);

    auto waec = vm->resumeSession(extra.session_id, "1");
    REQUIRE(waec.status == "awaiting_input");
    REQUIRE(waec.cursor == "waec_results_menu");
    CHECK(waec.prompt["message"] == kWaecResultsMenu);

    const auto back_to_extra = vm->resumeSession(waec.session_id, "0");
    REQUIRE(back_to_extra.status == "awaiting_input");
    CHECK(back_to_extra.cursor == "extra_services_menu");
    CHECK(back_to_extra.prompt["message"] == kExtraServicesMenu);

    auto from_extra = enterExtraServices(*vm, blueprint);
    const auto home = vm->resumeSession(from_extra.session_id, "00");
    REQUIRE(home.status == "awaiting_input");
    CHECK(home.cursor == "main_menu");
    CHECK(home.prompt["message"] == kMainMenu);

    auto graphic_services = enterExtraServices(*vm, blueprint);
    auto graphic = vm->resumeSession(graphic_services.session_id, "2");
    REQUIRE(graphic.status == "awaiting_input");
    REQUIRE(graphic.cursor == "graphic_newsplus_main_menu");
    CHECK(graphic.prompt["message"] == kGraphicNewsPlusMenu);

    const auto graphic_back = vm->resumeSession(graphic.session_id, "0");
    REQUIRE(graphic_back.status == "awaiting_input");
    CHECK(graphic_back.cursor == "extra_services_menu");
    CHECK(graphic_back.prompt["message"] == kExtraServicesMenu);

    auto graphic_again = enterGraphicNewsPlusMenu(*vm, blueprint);
    const auto graphic_home = vm->resumeSession(graphic_again.session_id, "00");
    REQUIRE(graphic_home.status == "awaiting_input");
    CHECK(graphic_home.cursor == "main_menu");
    CHECK(graphic_home.prompt["message"] == kMainMenu);
}

TEST_CASE("FlashX WiFi: Graphic News Plus newspaper and combo selections",
          "[examples][flashx-wifi][graphic-newsplus]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto graphic = enterGraphicNewsPlusMenu(*vm, blueprint);
    auto newspapers = vm->resumeSession(graphic.session_id, "1");
    REQUIRE(newspapers.status == "awaiting_input");
    REQUIRE(newspapers.cursor == "graphic_newspaper_menu");
    CHECK(newspapers.prompt["message"] == kGraphicNewspaperMenu);
    const auto newspaper_back = vm->resumeSession(newspapers.session_id, "0");
    REQUIRE(newspaper_back.status == "awaiting_input");
    CHECK(newspaper_back.cursor == "graphic_newsplus_main_menu");

    auto newspaper_session = enterGraphicNewsPlusMenu(*vm, blueprint);
    auto newspaper_menu = vm->resumeSession(newspaper_session.session_id, "1");
    const auto selected_newspaper = vm->resumeSession(newspaper_menu.session_id, "6");
    REQUIRE(selected_newspaper.status == "terminated");
    CHECK(selected_newspaper.output.value("action", "") == "graphic_newspaper_purchase");
    CHECK(selected_newspaper.output.value("newspaper", "") == "Graphic Archives");
    CHECK(selected_newspaper.output.value("message", "").find("Graphic Archives") != std::string::npos);

    auto combo_session = enterGraphicNewsPlusMenu(*vm, blueprint);
    auto combos = vm->resumeSession(combo_session.session_id, "2");
    REQUIRE(combos.status == "awaiting_input");
    REQUIRE(combos.cursor == "graphic_combo_menu");
    CHECK(combos.prompt["message"] == kGraphicComboMenu);
    const auto selected_combo = vm->resumeSession(combos.session_id, "3");
    REQUIRE(selected_combo.status == "terminated");
    CHECK(selected_combo.output.value("action", "") == "graphic_combo_purchase");
    CHECK(selected_combo.output.value("package", "") == "Corporate");
    CHECK(fixture.transport->callCount() == 0); // No newspaper or combo purchase API was specified.
}

TEST_CASE("FlashX WiFi: Graphic News Plus affiliate menus and provided dashboard values",
          "[examples][flashx-wifi][graphic-newsplus]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto affiliate = enterGraphicAffiliateMenu(*vm, blueprint);
    REQUIRE(affiliate.status == "awaiting_input");
    REQUIRE(affiliate.cursor == "graphic_affiliate_menu");
    CHECK(affiliate.prompt["message"] == kGraphicAffiliateMenu);

    auto join = vm->resumeSession(affiliate.session_id, "1");
    REQUIRE(join.status == "awaiting_input");
    REQUIRE(join.cursor == "graphic_affiliate_join_menu");
    CHECK(join.prompt["message"] == kGraphicAffiliateJoinMenu);
    const auto terms = vm->resumeSession(join.session_id, "2");
    REQUIRE(terms.status == "terminated");
    CHECK(terms.output.value("action", "") == "graphic_affiliate_terms");

    auto dashboard_menu = enterGraphicAffiliateMenu(*vm, blueprint);
    auto dashboard = vm->resumeSession(dashboard_menu.session_id, "2");
    REQUIRE(dashboard.status == "awaiting_input");
    REQUIRE(dashboard.cursor == "graphic_affiliate_dashboard");
    CHECK(dashboard.prompt["message"] == kGraphicAffiliateDashboard);
    const auto dashboard_back = vm->resumeSession(dashboard.session_id, "0");
    REQUIRE(dashboard_back.status == "awaiting_input");
    CHECK(dashboard_back.cursor == "graphic_affiliate_menu");

    auto earnings_menu = enterGraphicAffiliateMenu(*vm, blueprint);
    auto earnings = vm->resumeSession(earnings_menu.session_id, "4");
    REQUIRE(earnings.status == "awaiting_input");
    REQUIRE(earnings.cursor == "graphic_earnings_menu");
    CHECK(earnings.prompt["message"] == kGraphicEarningsMenu);
    const auto commission_rates = vm->resumeSession(earnings.session_id, "4");
    REQUIRE(commission_rates.status == "terminated");
    CHECK(commission_rates.output.value("action", "") == "graphic_commission_rates");
    CHECK(fixture.transport->callCount() == 0); // Affiliate APIs were not specified.
}

TEST_CASE("FlashX WiFi: Affiliate registration submits form details and dialer MSISDN",
          "[examples][flashx-wifi][graphic-newsplus]") {
    testing::Fixture fixture;
    fixture.transport->jsonResponse(kAffiliateSubmitUrl, json::parse(R"({
      "error": null,
      "message": "Your application was submitted successfully. We'll review it and get back to you shortly",
      "result": null,
      "success": true,
      "targetUrl": ""
    })"));
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto first_name = enterAffiliateRegistration(*vm, blueprint);
    REQUIRE(first_name.status == "awaiting_input");
    REQUIRE(first_name.cursor == "graphic_affiliate_first_name_input");
    CHECK(first_name.prompt["message"] == "Enter your first name:\n0. Back\n00. Main Menu");

    auto last_name = vm->resumeSession(first_name.session_id, "Ann");
    REQUIRE(last_name.status == "awaiting_input");
    REQUIRE(last_name.cursor == "graphic_affiliate_last_name_input");
    CHECK(last_name.prompt["message"] == "Enter your last name:\n0. Back\n00. Main Menu");

    auto email = vm->resumeSession(last_name.session_id, "Addo");
    REQUIRE(email.status == "awaiting_input");
    REQUIRE(email.cursor == "graphic_affiliate_email_input");
    CHECK(email.prompt["message"] == "Enter your email address:\n0. Back\n00. Main Menu");

    const auto submitted = vm->resumeSession(email.session_id, "annaddo2020@gmail.com");
    REQUIRE(submitted.status == "terminated");
    CHECK(submitted.output.value("action", "") == "graphic_affiliate_register");
    CHECK(submitted.output.value("success", false) == true);
    CHECK(submitted.output.value("message", "") ==
          "Your application was submitted successfully. We'll review it and get back to you shortly");
    CHECK(submitted.output.value("phoneNo", "") == kDialerMsisdn);

    const auto request = fixture.transport->lastRequest();
    REQUIRE(request.has_value());
    CHECK(request->method == "POST");
    CHECK(request->url == "https://api.graphicnewsplus.com/api/v1/affiliate/submit-application");
    CHECK(request->headers.value("Content-Type", "") == "application/json");
    REQUIRE(request->body.has_value());
    CHECK(request->body->value("firstName", "") == "Ann");
    CHECK(request->body->value("lastName", "") == "Addo");
    CHECK(request->body->value("email", "") == "annaddo2020@gmail.com");
    CHECK(request->body->value("phoneNo", "") == kDialerMsisdn);
}

TEST_CASE("FlashX WiFi: Affiliate registration prompts support Back and Main Menu",
          "[examples][flashx-wifi][graphic-newsplus]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto first_name = enterAffiliateRegistration(*vm, blueprint);
    const auto back_to_join = vm->resumeSession(first_name.session_id, "0");
    REQUIRE(back_to_join.status == "awaiting_input");
    CHECK(back_to_join.cursor == "graphic_affiliate_join_menu");
    CHECK(back_to_join.prompt["message"] == kGraphicAffiliateJoinMenu);

    auto first_name_again = enterAffiliateRegistration(*vm, blueprint);
    auto last_name = vm->resumeSession(first_name_again.session_id, "Ann");
    const auto back_to_first = vm->resumeSession(last_name.session_id, "0");
    REQUIRE(back_to_first.status == "awaiting_input");
    CHECK(back_to_first.cursor == "graphic_affiliate_first_name_input");

    auto another_application = enterAffiliateRegistration(*vm, blueprint);
    auto last = vm->resumeSession(another_application.session_id, "Ann");
    auto email = vm->resumeSession(last.session_id, "Addo");
    const auto home = vm->resumeSession(email.session_id, "00");
    REQUIRE(home.status == "awaiting_input");
    CHECK(home.cursor == "main_menu");
    CHECK(home.prompt["message"] == kMainMenu);
}

TEST_CASE("FlashX WiFi: Buy Results Checker menu and WAEC exam summaries",
          "[examples][flashx-wifi][extra-services]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto checker = enterBuyResultsCheckerMenu(*vm, blueprint);
    REQUIRE(checker.status == "awaiting_input");
    REQUIRE(checker.cursor == "buy_results_checker_menu");
    CHECK(checker.prompt["message"] == kBuyResultsCheckerMenu);

    auto self = vm->resumeSession(checker.session_id, "1");
    REQUIRE(self.status == "awaiting_input");
    REQUIRE(self.cursor == "buy_for_self_menu");
    CHECK(self.prompt["message"] == kBuyForSelfMenu);
    const auto back = vm->resumeSession(self.session_id, "0");
    REQUIRE(back.status == "awaiting_input");
    CHECK(back.cursor == "buy_results_checker_menu");
    CHECK(back.prompt["message"] == kBuyResultsCheckerMenu);

    auto checker_again = enterBuyResultsCheckerMenu(*vm, blueprint);
    auto self_again = vm->resumeSession(checker_again.session_id, "1");
    auto bece = vm->resumeSession(self_again.session_id, "1");
    REQUIRE(bece.status == "awaiting_input");
    REQUIRE(bece.cursor == "waec_purchase_summary");
    CHECK(bece.prompt["message"] == kBeceSummary);
    const auto summary_back = vm->resumeSession(bece.session_id, "0");
    REQUIRE(summary_back.status == "awaiting_input");
    CHECK(summary_back.cursor == "buy_for_self_menu");

    auto summary_home_flow = enterBuyResultsCheckerMenu(*vm, blueprint);
    summary_home_flow = vm->resumeSession(summary_home_flow.session_id, "1");
    summary_home_flow = vm->resumeSession(summary_home_flow.session_id, "2");
    const auto home = vm->resumeSession(summary_home_flow.session_id, "00");
    REQUIRE(home.status == "awaiting_input");
    CHECK(home.cursor == "main_menu");
    CHECK(home.prompt["message"] == kMainMenu);
}

TEST_CASE("FlashX WiFi: Confirming either WAEC exam passes its exam type to the bill prompt",
          "[examples][flashx-wifi][extra-services]") {
    const auto blueprint = loadBlueprint();
    SECTION("BECE") {
        assertWaecCheckout(blueprint, "1", "BECE", kBeceSummary);
    }
    SECTION("WASSCE & NOV/DEC") {
        assertWaecCheckout(blueprint, "2", "WASSCE & NOV/DEC", kWassceSummary);
    }
}

TEST_CASE("FlashX WiFi: Wholesaler registration uses dialer phone and returns API message",
          "[examples][flashx-wifi][extra-services]") {
    testing::Fixture fixture;
    fixture.transport->jsonResponse(kMerchantRegistrationUrl, json::parse(R"({
      "error": null,
      "message": "Merchant account registration successful.",
      "result": null,
      "success": true,
      "targetUrl": ""
    })"));
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto waec = enterWaecResultsMenu(*vm, blueprint);
    auto name = vm->resumeSession(waec.session_id, "3");
    REQUIRE(name.status == "awaiting_input");
    REQUIRE(name.cursor == "waec_merchant_name_input");
    CHECK(name.prompt["message"] == "Enter your name:\n0. Back\n00. Main Menu");
    auto email = vm->resumeSession(name.session_id, "Ama Mensah");
    REQUIRE(email.status == "awaiting_input");
    REQUIRE(email.cursor == "waec_merchant_email_input");
    CHECK(email.prompt["message"] == "Enter your email address:\n0. Back\n00. Main Menu");

    const auto registered = vm->resumeSession(email.session_id, "ama@example.com");
    REQUIRE(registered.status == "terminated");
    CHECK(registered.output.value("action", "") == "waec_merchant_registration");
    CHECK(registered.output.value("success", false) == true);
    CHECK(registered.output.value("message", "") == "Merchant account registration successful.");
    CHECK(registered.output.value("phoneNo", "") == kDialerMsisdn);

    const auto request = fixture.transport->lastRequest();
    REQUIRE(request.has_value());
    CHECK(request->method == "POST");
    CHECK(request->url == "https://erp-api.rhyoliteprime.com/api/v1/pos/merchant-registration");
    checkErpHeaders(*request);
    REQUIRE(request->body.has_value());
    CHECK(request->body->value("merchantName", "") == "Ama Mensah");
    CHECK(request->body->value("email", "") == "ama@example.com");
    CHECK(request->body->value("phoneNumber", "") == kDialerMsisdn);
}

TEST_CASE("FlashX WiFi: Lost voucher prompts for transaction ID and purchase phone",
          "[examples][flashx-wifi][extra-services]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto waec = enterWaecResultsMenu(*vm, blueprint);
    auto transaction = vm->resumeSession(waec.session_id, "2");
    REQUIRE(transaction.status == "awaiting_input");
    REQUIRE(transaction.cursor == "waec_transaction_id_input");
    CHECK(transaction.prompt["message"] == "Enter the transaction ID:\n0. Back\n00. Main Menu");

    auto phone = vm->resumeSession(transaction.session_id, "TX-123456");
    REQUIRE(phone.status == "awaiting_input");
    REQUIRE(phone.cursor == "waec_purchase_phone_input");
    CHECK(phone.prompt["message"] ==
          "Enter the phone number used to make the purchase:\n0. Back\n00. Main Menu");

    const auto pending = vm->resumeSession(phone.session_id, "0241880233");
    REQUIRE(pending.status == "terminated");
    CHECK(pending.output.value("transactionId", "") == "TX-123456");
    CHECK(pending.output.value("phoneNo", "") == "0241880233");
    CHECK(pending.output.value("success", true) == false);
    CHECK(pending.output.value("message", "").find("recovery API details have not been provided") != std::string::npos);
    CHECK(fixture.transport->callCount() == 0); // Recovery endpoint was not specified.
}

TEST_CASE("FlashX WiFi: Bulk WAEC purchase asks for a wholesaler PIN and incomplete services remain stubs",
          "[examples][flashx-wifi][extra-services]") {
    testing::Fixture fixture;
    auto vm = fixture.machine();
    const auto blueprint = loadBlueprint();

    auto checker = enterBuyResultsCheckerMenu(*vm, blueprint);
    auto pin = vm->resumeSession(checker.session_id, "2");
    REQUIRE(pin.status == "awaiting_input");
    REQUIRE(pin.cursor == "waec_bulk_pin_input");
    CHECK(pin.prompt["message"] == "Enter your Wholesaler PIN:\n0. Back\n00. Main Menu");
    const auto bulk = vm->resumeSession(pin.session_id, "4321");
    REQUIRE(bulk.status == "terminated");
    CHECK(bulk.output.value("action", "") == "waec_bulk_purchase");
    CHECK(bulk.output.value("message", "").find("PIN validation and bulk purchase API details are pending") != std::string::npos);

    auto affiliate_checker = enterBuyResultsCheckerMenu(*vm, blueprint);
    const auto affiliate = vm->resumeSession(affiliate_checker.session_id, "3");
    REQUIRE(affiliate.status == "terminated");
    CHECK(affiliate.output.value("action", "") == "waec_affiliate_reseller");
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
    outcome = vm->resumeSession(outcome.session_id, "5");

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
