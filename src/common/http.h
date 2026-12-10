// Minimal HTTP/1.1 server over POSIX sockets. One short-lived thread per connection,
// every response closes the connection. Enough for a local coursework UI, not for production.
#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>

#include "common/json.h"

namespace http {

struct Request {
    std::string method;
    std::string path;   // decoded path without the query string
    std::string query;  // raw query string
    std::map<std::string, std::string> headers;  // lower-case names
    std::string body;

    std::string header(const std::string& lowerName) const;
    std::string queryParam(const std::string& name) const;  // "" when absent
};

struct Response {
    int status = 200;
    std::string contentType = "application/json; charset=utf-8";
    std::string body;

    static Response json(int status, const json::Value& value);
    static Response error(int status, const std::string& message);
};

std::string urlDecode(const std::string& text, bool plusIsSpace);
std::optional<Request> parseRequestHead(const std::string& head);
std::string serialize(const Response& response);
const char* reasonPhrase(int status);

class Server {
public:
    using Handler = std::function<Response(const Request&)>;

    Server(std::string host, int port, Handler handler, std::size_t maxBodyBytes);

    // Binds and serves until stop() is called. onListening runs once the port is bound.
    // Throws std::runtime_error if binding fails (onListening is then never called).
    void run(const std::function<void()>& onListening = {});
    void stop();

private:
    void serveConnection(int clientSocket) const;

    std::string host_;
    int port_;
    Handler handler_;
    std::size_t maxBodyBytes_;
    std::atomic<bool> running_{false};
    std::atomic<int> listenSocket_{-1};
};

}  // namespace http
