// Infrastructure tests: JSON, base64 and HTTP parsing.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "common/base64.h"
#include "common/http.h"
#include "common/json.h"
#include "test_framework.h"

TEST(json_parses_nested_object_and_keeps_key_order) {
    const json::Value value = json::parse(R"({"b": 2, "a": [true, null, "x"], "n": -12})");
    CHECK_EQ(value.dump(), std::string(R"({"b":2,"a":[true,null,"x"],"n":-12})"));
    CHECK_EQ(value["b"].asInt(), 2LL);
    CHECK(value["a"].asArray()[1].isNull());
}

TEST(json_escapes_quotes_controls_and_keeps_utf8) {
    json::Value value = json::Value::object();
    value.set("text", "say \"hi\"\n\tcaf\xC3\xA9 \x01");
    CHECK_EQ(value.dump(), std::string("{\"text\":\"say \\\"hi\\\"\\n\\tcaf\xC3\xA9 \\u0001\"}"));
    CHECK_EQ(json::parse(value.dump())["text"].asString(), value["text"].asString());
}

TEST(json_decodes_unicode_escapes_including_surrogate_pairs) {
    CHECK_EQ(json::parse(R"("\u00e9\ud83d\ude00")").asString(), std::string("\xC3\xA9\xF0\x9F\x98\x80"));
}

TEST(json_rejects_malformed_input) {
    CHECK_THROWS(std::invalid_argument, json::parse("{\"a\": }"));
    CHECK_THROWS(std::invalid_argument, json::parse("[1, 2"));
    CHECK_THROWS(std::invalid_argument, json::parse("{} trailing"));
    CHECK_THROWS(std::invalid_argument, json::parse(std::string(500, '[')));
}

TEST(json_integer_accessor_rejects_fractions_and_strings) {
    CHECK_THROWS(std::invalid_argument, json::parse("2.5").asInt());
    CHECK_THROWS(std::invalid_argument, json::parse("\"3\"").asInt());
    CHECK_EQ(json::parse("3.0").asInt(), 3LL);
}

TEST(json_missing_key_reports_the_key) {
    const json::Value value = json::parse("{}");
    CHECK(value.find("copies") == nullptr);
    CHECK_THROWS(std::invalid_argument, value["copies"]);
}

TEST(base64_round_trips_binary_bytes) {
    const std::string bytes("\x89PNG\r\n\x1a\n\x00\xff", 10);
    CHECK_EQ(base64::encode(bytes), std::string("iVBORw0KGgoA/w=="));
    CHECK(base64::decode("iVBORw0KGgoA/w==") == bytes);
    CHECK_THROWS(std::invalid_argument, base64::decode("abc$"));
}

TEST(http_parses_request_line_headers_and_query) {
    const auto request = http::parseRequestHead(
        "GET /api/jobs?customerId=S%2D1001&x=a+b HTTP/1.1\r\nHost: localhost\r\nContent-Length: 0\r\n");
    CHECK(request.has_value());
    CHECK_EQ(request->method, std::string("GET"));
    CHECK_EQ(request->path, std::string("/api/jobs"));
    CHECK_EQ(request->queryParam("customerId"), std::string("S-1001"));
    CHECK_EQ(request->queryParam("x"), std::string("a b"));
    CHECK_EQ(request->header("content-length"), std::string("0"));
}

TEST(http_rejects_garbage_request_line) {
    CHECK(!http::parseRequestHead("NONSENSE\r\n").has_value());
}

TEST(http_serializes_response_with_length) {
    http::Response response = http::Response::json(404, json::parse(R"({"error":"x"})"));
    const std::string wire = http::serialize(response);
    CHECK(wire.rfind("HTTP/1.1 404 Not Found\r\n", 0) == 0);
    CHECK(wire.find("Content-Length: 13\r\n") != std::string::npos);
    CHECK(wire.find("\r\n\r\n{\"error\":\"x\"}") != std::string::npos);
}

TEST(http_server_reports_busy_port_without_claiming_to_listen) {
    const int blocker = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;  // any free port
    CHECK(::bind(blocker, reinterpret_cast<sockaddr*>(&address), sizeof address) == 0);
    CHECK(::listen(blocker, 1) == 0);
    socklen_t length = sizeof address;
    ::getsockname(blocker, reinterpret_cast<sockaddr*>(&address), &length);

    http::Server server("127.0.0.1", ntohs(address.sin_port), [](const http::Request&) { return http::Response{}; }, 1024);
    bool announced = false;
    CHECK_THROWS(std::runtime_error, server.run([&] { announced = true; }));
    CHECK(!announced);
    ::close(blocker);
}
