// HTTP API tests: requests go straight into ApiRouter::handle (no sockets).
#include "api/api_router.h"
#include "api/samples.h"
#include "common/base64.h"
#include "test_framework.h"
#include "test_support.h"

namespace {

struct Api {
    LocalQueue queue;
    campusprint::EventFeed feed;
    campusprint::CampusPrintService service{queue, feed};
    api::ApiRouter router{service, feed, "web"};

    http::Response call(const std::string& method, const std::string& target, const std::string& body = "") {
        http::Request request;
        request.method = method;
        const auto question = target.find('?');
        request.path = target.substr(0, question);
        if (question != std::string::npos) request.query = target.substr(question + 1);
        request.body = body;
        return router.handle(request);
    }

    json::Value ok(const std::string& method, const std::string& target, const std::string& body = "") {
        const http::Response response = call(method, target, body);
        if (response.status >= 300) throw std::runtime_error(target + " -> " + std::to_string(response.status) + " " + response.body);
        return json::parse(response.body);
    }

    long long upload(const std::string& name, const std::string& bytes) {
        const json::Value body = json::Value::object().set("fileName", name).set("contentBase64", base64::encode(bytes));
        return ok("POST", "/api/documents", body.dump())["id"].asInt();
    }
};

}  // namespace

TEST(api_full_customer_and_operator_flow) {
    Api api;
    const long long doc = api.upload("essay.txt", samples::text(500));
    const json::Value quote = api.ok("POST", "/api/quotes",
                                     R"({"documentId":)" + std::to_string(doc) +
                                         R"(,"customerId":"S-1001","copies":1,"extras":["binding"]})");
    CHECK_EQ(quote["subtotal"].asInt(), 1000LL);
    CHECK_EQ(quote["total"].asInt(), 900LL);

    const json::Value job = api.ok("POST", "/api/jobs", R"({"quoteId":)" + std::to_string(quote["id"].asInt()) + "}");
    CHECK_EQ(job["status"].asString(), std::string("Queued"));
    CHECK_EQ(api.ok("GET", "/api/jobs?customerId=S-1001")["jobs"].asArray().size(), std::size_t(1));
    CHECK_EQ(api.ok("GET", "/api/queue")["pending"].asArray().size(), std::size_t(1));

    const json::Value started = api.ok("POST", "/api/queue/next");
    CHECK_EQ(started["job"]["status"].asString(), std::string("Printing"));
    const std::string jobPath = "/api/jobs/" + std::to_string(job["id"].asInt());
    CHECK_EQ(api.ok("POST", jobPath + "/finish", R"({"outcome":"Completed"})")["status"].asString(),
             std::string("Completed"));
    CHECK(api.ok("POST", "/api/queue/next")["job"].isNull());

    const json::Value events = api.ok("GET", "/api/events?since=0");
    CHECK_EQ(events["events"].asArray().size(), std::size_t(4));
    CHECK_EQ(api.ok("GET", "/api/activity")["entries"].asArray().size(), std::size_t(2));
    CHECK_EQ(api.ok("GET", "/api/dashboard")["completed"].asInt(), 1LL);
}

TEST(api_never_accepts_a_price_from_the_client) {
    Api api;
    const long long doc = api.upload("essay.txt", samples::text(500));
    const json::Value quote = api.ok("POST", "/api/quotes",
                                     R"({"documentId":)" + std::to_string(doc) +
                                         R"(,"customerId":"S-1001","copies":1,"extras":[],"total":1,"category":"Staff"})");
    CHECK_EQ(quote["total"].asInt(), 450LL);  // 500 student price, client fields ignored
    CHECK_EQ(quote["category"].asString(), std::string("Student"));
}

TEST(api_rejects_bad_input_with_400) {
    Api api;
    const long long doc = api.upload("essay.txt", samples::text(50));
    const std::string prefix = R"({"documentId":)" + std::to_string(doc) + R"(,"customerId":"S-1001","extras":[],)";
    CHECK_EQ(api.call("POST", "/api/quotes", prefix + R"("copies":"abc"})").status, 400);
    CHECK_EQ(api.call("POST", "/api/quotes", prefix + R"("copies":2.5})").status, 400);
    CHECK_EQ(api.call("POST", "/api/quotes", prefix + R"("copies":0})").status, 400);
    CHECK_EQ(api.call("POST", "/api/quotes", prefix + R"("copies":99999999999})").status, 400);
    CHECK_EQ(api.call("POST", "/api/quotes", "{not json").status, 400);
    CHECK_EQ(api.call("POST", "/api/documents", R"({"fileName":"a.txt","contentBase64":"%%%"})").status, 400);
    CHECK_EQ(api.call("POST", "/api/documents", R"({"fileName":"a.docx","contentBase64":"aGk="})").status, 400);
    const http::Response missing = api.call("POST", "/api/quotes", R"({"documentId":1,"copies":1})");
    CHECK_EQ(missing.status, 400);
    CHECK(missing.body.find("customerId") != std::string::npos);
}

TEST(api_maps_unknown_ids_to_404_and_conflicts_to_409) {
    Api api;
    CHECK_EQ(api.call("GET", "/api/jobs?customerId=nobody").status, 404);
    CHECK_EQ(api.call("POST", "/api/jobs", R"({"quoteId":42})").status, 404);
    CHECK_EQ(api.call("POST", "/api/jobs/42/finish", R"({"outcome":"Completed"})").status, 404);

    const long long doc = api.upload("essay.txt", samples::text(50));
    const json::Value quote = api.ok("POST", "/api/quotes",
                                     R"({"documentId":)" + std::to_string(doc) +
                                         R"(,"customerId":"S-1001","copies":1,"extras":[]})");
    const std::string submit = R"({"quoteId":)" + std::to_string(quote["id"].asInt()) + "}";
    const long long jobId = api.ok("POST", "/api/jobs", submit)["id"].asInt();
    CHECK_EQ(api.call("POST", "/api/jobs", submit).status, 409);
    CHECK_EQ(api.call("POST", "/api/jobs/" + std::to_string(jobId) + "/finish", R"({"outcome":"Completed"})").status,
             409);
}

TEST(api_unknown_routes_and_methods) {
    Api api;
    CHECK_EQ(api.call("GET", "/api/nothing-here").status, 404);
    CHECK_EQ(api.call("DELETE", "/api/quotes").status, 405);
}

TEST(api_subscriptions_and_pricing_changes) {
    Api api;
    const long long doc = api.upload("essay.txt", samples::text(50));
    const json::Value quote = api.ok("POST", "/api/quotes",
                                     R"({"documentId":)" + std::to_string(doc) +
                                         R"(,"customerId":"T-2001","copies":1,"extras":[]})");
    const long long jobId = api.ok("POST", "/api/jobs", R"({"quoteId":)" + std::to_string(quote["id"].asInt()) + "}")["id"].asInt();
    const json::Value updated = api.ok("POST", "/api/jobs/" + std::to_string(jobId) + "/subscriptions",
                                       R"({"subscriber":"dashboard","subscribed":false})");
    CHECK_EQ(updated["subscribers"].asArray().size(), std::size_t(3));

    api.ok("POST", "/api/pricing", R"({"category":"Staff","strategy":"promotion"})");
    const json::Value pricing = api.ok("GET", "/api/pricing");
    CHECK_EQ(pricing["assignments"]["Staff"].asString(), std::string("promotion"));
    CHECK_EQ(api.call("POST", "/api/pricing", R"({"category":"Staff","strategy":"nope"})").status, 400);
}

TEST(api_demonstrations_run_both_versions) {
    Api api;
    const auto demos = api.ok("GET", "/api/demos")["demos"].asArray();
    CHECK_EQ(demos.size(), std::size_t(5));
    for (const auto& demo : demos) {
        const json::Value result = api.ok("POST", "/api/demos/" + demo["id"].asString() + "/run");
        CHECK(!result["legacyLog"].asArray().empty());
        CHECK(!result["refactoredLog"].asArray().empty());
        CHECK(!result["legacyChanges"].asArray().empty());
    }
    CHECK_EQ(api.call("POST", "/api/demos/visitor/run").status, 404);
}

TEST(api_static_files_refuse_path_traversal) {
    Api api;
    CHECK_EQ(api.call("GET", "/../web/index.html").status, 404);  // would resolve to a real file
    CHECK_EQ(api.call("GET", "/../Makefile").status, 404);
}
