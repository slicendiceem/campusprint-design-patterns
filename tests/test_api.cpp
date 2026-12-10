// HTTP API tests: requests go straight into ApiRouter::handle (no sockets).
// Every request carries the simulated sign-in in the X-User header.
#include "api/api_router.h"
#include "api/samples.h"
#include "common/base64.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

const std::string kStudent = "S-1001";
const std::string kOtherStudent = "S-1002";
const std::string kStaff = "T-2001";
const std::string kGuest = "V-3001";
const std::string kOperator = "OP-01";

struct Api {
    LocalQueue queue;
    campusprint::EventFeed feed;
    campusprint::CampusPrintService service{queue, feed};
    api::ApiRouter router{service, feed, "web"};

    http::Response call(const std::string& user, const std::string& method, const std::string& target,
                        const std::string& body = "") {
        http::Request request;
        request.method = method;
        const auto question = target.find('?');
        request.path = target.substr(0, question);
        if (question != std::string::npos) request.query = target.substr(question + 1);
        if (!user.empty()) request.headers["x-user"] = user;
        request.body = body;
        return router.handle(request);
    }

    json::Value ok(const std::string& user, const std::string& method, const std::string& target,
                   const std::string& body = "") {
        const http::Response response = call(user, method, target, body);
        if (response.status >= 300)
            throw std::runtime_error(target + " -> " + std::to_string(response.status) + " " + response.body);
        return json::parse(response.body);
    }

    long long upload(const std::string& user, const std::string& bytes = samples::text(500)) {
        const json::Value body =
            json::Value::object().set("fileName", "essay.txt").set("contentBase64", base64::encode(bytes));
        return ok(user, "POST", "/api/documents", body.dump())["id"].asInt();
    }

    json::Value quote(const std::string& user, const std::string& extras = "[]", int copies = 1) {
        const long long doc = upload(user);
        return ok(user, "POST", "/api/quotes",
                  R"({"documentId":)" + std::to_string(doc) + R"(,"copies":)" + std::to_string(copies) +
                      R"(,"extras":)" + extras + "}");
    }

    long long submit(const std::string& user, const std::string& extras = "[]") {
        const long long quoteId = quote(user, extras)["id"].asInt();
        return ok(user, "POST", "/api/jobs", R"({"quoteId":)" + std::to_string(quoteId) + "}")["id"].asInt();
    }
};

}  // namespace

TEST(api_full_customer_and_operator_flow) {
    Api api;
    const json::Value quote = api.quote(kStudent, R"(["binding"])");
    CHECK_EQ(quote["subtotal"].asInt(), 1000LL);
    CHECK_EQ(quote["total"].asInt(), 900LL);

    const json::Value job = api.ok(kStudent, "POST", "/api/jobs", R"({"quoteId":)" + std::to_string(quote["id"].asInt()) + "}");
    CHECK_EQ(job["status"].asString(), std::string("Queued"));
    CHECK_EQ(api.ok(kStudent, "GET", "/api/jobs")["jobs"].asArray().size(), std::size_t(1));
    CHECK_EQ(api.ok(kOperator, "GET", "/api/queue")["pending"].asArray().size(), std::size_t(1));

    const json::Value started = api.ok(kOperator, "POST", "/api/queue/next");
    CHECK_EQ(started["job"]["status"].asString(), std::string("Printing"));
    const std::string jobPath = "/api/jobs/" + std::to_string(job["id"].asInt());
    CHECK_EQ(api.ok(kOperator, "POST", jobPath + "/finish", R"({"outcome":"Completed"})")["status"].asString(),
             std::string("Completed"));
    CHECK(api.ok(kOperator, "POST", "/api/queue/next")["job"].isNull());

    CHECK_EQ(api.ok(kOperator, "GET", "/api/activity")["entries"].asArray().size(), std::size_t(2));
    CHECK_EQ(api.ok(kOperator, "GET", "/api/dashboard")["completed"].asInt(), 1LL);
}

TEST(api_never_accepts_a_price_category_or_customer_from_the_client) {
    Api api;
    const long long doc = api.upload(kStudent);
    const json::Value quote = api.ok(kStudent, "POST", "/api/quotes",
                                     R"({"documentId":)" + std::to_string(doc) +
                                         R"(,"customerId":"T-2001","copies":1,"extras":[],"total":1,"category":"Staff"})");
    CHECK_EQ(quote["total"].asInt(), 450LL);  // 500 at the student rate; client fields ignored
    CHECK_EQ(quote["category"].asString(), std::string("Student"));
    CHECK_EQ(quote["customerId"].asString(), kStudent);
}

TEST(api_requests_without_a_known_sign_in_get_401) {
    Api api;
    CHECK_EQ(api.call("", "GET", "/api/jobs").status, 401);
    CHECK_EQ(api.call("", "POST", "/api/queue/next").status, 401);
    CHECK_EQ(api.call("nobody", "GET", "/api/queue").status, 401);
    CHECK_EQ(api.call("", "GET", "/api/bootstrap").status, 200);  // the sign-in screen needs the account list
}

TEST(api_customers_cannot_operate_the_print_room) {
    Api api;
    const long long jobId = api.submit(kStudent);
    const std::string jobPath = "/api/jobs/" + std::to_string(jobId);
    CHECK_EQ(api.call(kStudent, "GET", "/api/queue").status, 403);
    CHECK_EQ(api.call(kStudent, "POST", "/api/queue/next").status, 403);
    CHECK_EQ(api.call(kStudent, "POST", jobPath + "/finish", R"({"outcome":"Completed"})").status, 403);
    CHECK_EQ(api.call(kStudent, "POST", "/api/pricing", R"({"category":"Student","strategy":"promotion"})").status, 403);
    CHECK_EQ(api.call(kStudent, "GET", "/api/activity").status, 403);
    CHECK_EQ(api.call(kStudent, "GET", "/api/dashboard").status, 403);
    CHECK_EQ(api.queue.pendingCount(), std::size_t(1));  // nothing was started
}

TEST(api_operator_cannot_place_print_orders) {
    Api api;
    const json::Value body = json::Value::object().set("fileName", "a.txt").set("contentBase64", base64::encode("hi"));
    CHECK_EQ(api.call(kOperator, "POST", "/api/documents", body.dump()).status, 403);
    const long long doc = api.upload(kStudent);
    CHECK_EQ(api.call(kOperator, "POST", "/api/quotes", R"({"documentId":)" + std::to_string(doc) + R"(,"copies":1,"extras":[]})").status, 403);
}

TEST(api_customers_only_reach_their_own_documents_quotes_and_jobs) {
    Api api;
    const long long doc = api.upload(kStudent);
    CHECK_EQ(api.call(kOtherStudent, "POST", "/api/quotes", R"({"documentId":)" + std::to_string(doc) + R"(,"copies":1,"extras":[]})").status, 403);

    const long long quoteId = api.quote(kStudent)["id"].asInt();
    CHECK_EQ(api.call(kOtherStudent, "POST", "/api/jobs", R"({"quoteId":)" + std::to_string(quoteId) + "}").status, 403);

    const long long jobId = api.submit(kStudent);
    CHECK_EQ(api.ok(kOtherStudent, "GET", "/api/jobs")["jobs"].asArray().size(), std::size_t(0));
    CHECK_EQ(api.call(kOtherStudent, "GET", "/api/jobs?customerId=S-1001").status, 403);
    CHECK_EQ(api.call(kOtherStudent, "POST", "/api/jobs/" + std::to_string(jobId) + "/subscriptions",
                      R"({"subscriber":"customer-view","subscribed":false})").status, 403);
    CHECK_EQ(api.ok(kOperator, "GET", "/api/jobs")["jobs"].asArray().size(), std::size_t(1));
}

TEST(api_each_role_controls_only_its_own_status_consumers) {
    Api api;
    const std::string path = "/api/jobs/" + std::to_string(api.submit(kStudent)) + "/subscriptions";
    const json::Value mine = api.ok(kStudent, "POST", path, R"({"subscriber":"customer-view","subscribed":false})");
    CHECK_EQ(mine["subscribers"].asArray().size(), std::size_t(3));
    CHECK_EQ(api.call(kStudent, "POST", path, R"({"subscriber":"dashboard","subscribed":false})").status, 403);
    CHECK_EQ(api.call(kOperator, "POST", path, R"({"subscriber":"customer-view","subscribed":true})").status, 403);
    const json::Value operatorChange = api.ok(kOperator, "POST", path, R"({"subscriber":"dashboard","subscribed":false})");
    CHECK_EQ(operatorChange["subscribers"].asArray().size(), std::size_t(2));
}

TEST(api_events_are_filtered_for_the_signed_in_viewer) {
    Api api;
    api.submit(kStudent);
    api.submit(kOtherStudent);
    api.ok(kOperator, "POST", "/api/queue/next");
    const auto studentEvents = api.ok(kStudent, "GET", "/api/events?since=0")["events"].asArray();
    CHECK_EQ(studentEvents.size(), std::size_t(1));
    CHECK_EQ(studentEvents[0]["channel"].asString(), std::string("customer:S-1001"));
    CHECK_EQ(api.ok(kOtherStudent, "GET", "/api/events?since=0")["events"].asArray().size(), std::size_t(0));
    const auto operatorEvents = api.ok(kOperator, "GET", "/api/events?since=0")["events"].asArray();
    CHECK_EQ(operatorEvents.size(), std::size_t(1));
    CHECK_EQ(operatorEvents[0]["channel"].asString(), std::string("operator"));
}

TEST(api_rejects_bad_input_with_400) {
    Api api;
    const long long doc = api.upload(kStudent, samples::text(50));
    const std::string prefix = R"({"documentId":)" + std::to_string(doc) + R"(,"extras":[],)";
    CHECK_EQ(api.call(kStudent, "POST", "/api/quotes", prefix + R"("copies":"abc"})").status, 400);
    CHECK_EQ(api.call(kStudent, "POST", "/api/quotes", prefix + R"("copies":2.5})").status, 400);
    CHECK_EQ(api.call(kStudent, "POST", "/api/quotes", prefix + R"("copies":0})").status, 400);
    CHECK_EQ(api.call(kStudent, "POST", "/api/quotes", prefix + R"("copies":99999999999})").status, 400);
    CHECK_EQ(api.call(kStudent, "POST", "/api/quotes", "{not json").status, 400);
    CHECK_EQ(api.call(kStudent, "POST", "/api/documents", R"({"fileName":"a.txt","contentBase64":"%%%"})").status, 400);
    CHECK_EQ(api.call(kStudent, "POST", "/api/documents", R"({"fileName":"a.docx","contentBase64":"aGk="})").status, 400);
    const http::Response missing = api.call(kStudent, "POST", "/api/quotes", R"({"copies":1})");
    CHECK_EQ(missing.status, 400);
    CHECK(missing.body.find("documentId") != std::string::npos);
}

TEST(api_maps_unknown_ids_to_404_and_conflicts_to_409) {
    Api api;
    CHECK_EQ(api.call(kStudent, "POST", "/api/jobs", R"({"quoteId":42})").status, 404);
    CHECK_EQ(api.call(kOperator, "POST", "/api/jobs/42/finish", R"({"outcome":"Completed"})").status, 404);

    const long long quoteId = api.quote(kStudent)["id"].asInt();
    const std::string submit = R"({"quoteId":)" + std::to_string(quoteId) + "}";
    const long long jobId = api.ok(kStudent, "POST", "/api/jobs", submit)["id"].asInt();
    CHECK_EQ(api.call(kStudent, "POST", "/api/jobs", submit).status, 409);
    CHECK_EQ(api.call(kOperator, "POST", "/api/jobs/" + std::to_string(jobId) + "/finish", R"({"outcome":"Completed"})").status,
             409);
}

TEST(api_unknown_routes_and_methods) {
    Api api;
    CHECK_EQ(api.call(kStudent, "GET", "/api/nothing-here").status, 404);
    CHECK_EQ(api.call(kStudent, "DELETE", "/api/quotes").status, 405);
}

TEST(api_operator_swaps_pricing_and_staff_quotes_follow) {
    Api api;
    api.ok(kOperator, "POST", "/api/pricing", R"({"category":"Staff","strategy":"promotion"})");
    CHECK_EQ(api.ok(kStaff, "GET", "/api/pricing")["assignments"]["Staff"].asString(), std::string("promotion"));
    CHECK_EQ(api.quote(kStaff)["total"].asInt(), 400LL);  // 500 at 20% off
    CHECK_EQ(api.call(kOperator, "POST", "/api/pricing", R"({"category":"Staff","strategy":"nope"})").status, 400);
}

TEST(api_demonstrations_run_both_versions) {
    Api api;
    const auto demos = api.ok("", "GET", "/api/demos")["demos"].asArray();
    CHECK_EQ(demos.size(), std::size_t(5));
    for (const auto& demo : demos) {
        const json::Value result = api.ok(kGuest, "POST", "/api/demos/" + demo["id"].asString() + "/run");
        CHECK(!result["legacyLog"].asArray().empty());
        CHECK(!result["refactoredLog"].asArray().empty());
        CHECK(!result["legacyChanges"].asArray().empty());
    }
    CHECK_EQ(api.call(kGuest, "POST", "/api/demos/visitor/run").status, 404);
}

TEST(api_static_files_refuse_path_traversal) {
    Api api;
    CHECK_EQ(api.call("", "GET", "/../web/index.html").status, 404);  // would resolve to a real file
    CHECK_EQ(api.call("", "GET", "/../Makefile").status, 404);
}
