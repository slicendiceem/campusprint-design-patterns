#include "common/http.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace http {

namespace {

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

std::string trim(const std::string& s) {
    const auto first = s.find_first_not_of(" \t");
    if (first == std::string::npos) return "";
    const auto last = s.find_last_not_of(" \t\r");
    return s.substr(first, last - first + 1);
}

int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool sendAll(int socket, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const ssize_t n = ::send(socket, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

}  // namespace

std::string Request::header(const std::string& lowerName) const {
    const auto it = headers.find(lowerName);
    return it == headers.end() ? "" : it->second;
}

std::string Request::queryParam(const std::string& name) const {
    std::size_t start = 0;
    while (start <= query.size()) {
        const std::size_t end = std::min(query.find('&', start), query.size());
        const std::string pair = query.substr(start, end - start);
        const std::size_t eq = pair.find('=');
        const std::string key = urlDecode(pair.substr(0, eq), true);
        if (key == name) return eq == std::string::npos ? "" : urlDecode(pair.substr(eq + 1), true);
        start = end + 1;
    }
    return "";
}

Response Response::json(int status, const json::Value& value) {
    Response response;
    response.status = status;
    response.body = value.dump();
    return response;
}

Response Response::error(int status, const std::string& message) {
    return json(status, json::Value::object().set("error", message));
}

std::string urlDecode(const std::string& text, bool plusIsSpace) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '%' && i + 2 < text.size() && hexValue(text[i + 1]) >= 0 && hexValue(text[i + 2]) >= 0) {
            out += static_cast<char>(hexValue(text[i + 1]) * 16 + hexValue(text[i + 2]));
            i += 2;
        } else if (c == '+' && plusIsSpace) {
            out += ' ';
        } else {
            out += c;
        }
    }
    return out;
}

std::optional<Request> parseRequestHead(const std::string& head) {
    std::istringstream lines(head);
    std::string requestLine;
    if (!std::getline(lines, requestLine)) return std::nullopt;
    if (!requestLine.empty() && requestLine.back() == '\r') requestLine.pop_back();

    std::istringstream parts(requestLine);
    std::string method, target, version;
    if (!(parts >> method >> target >> version)) return std::nullopt;
    if (version.rfind("HTTP/1.", 0) != 0 || target.empty() || target[0] != '/') return std::nullopt;

    Request request;
    request.method = method;
    const std::size_t question = target.find('?');
    request.path = urlDecode(target.substr(0, question), false);
    if (question != std::string::npos) request.query = target.substr(question + 1);

    std::string line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) return std::nullopt;
        request.headers[toLower(trim(line.substr(0, colon)))] = trim(line.substr(colon + 1));
    }
    return request;
}

const char* reasonPhrase(int status) {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        default: return "Unknown";
    }
}

std::string serialize(const Response& response) {
    std::string out = "HTTP/1.1 " + std::to_string(response.status) + " " + reasonPhrase(response.status) + "\r\n";
    out += "Content-Type: " + response.contentType + "\r\n";
    out += "Content-Length: " + std::to_string(response.body.size()) + "\r\n";
    out += "Cache-Control: no-store\r\n";
    out += "X-Content-Type-Options: nosniff\r\n";
    out += "Connection: close\r\n\r\n";
    out += response.body;
    return out;
}

Server::Server(std::string host, int port, Handler handler, std::size_t maxBodyBytes)
    : host_(std::move(host)), port_(port), handler_(std::move(handler)), maxBodyBytes_(maxBodyBytes) {}

void Server::run(const std::function<void()>& onListening) {
    const int listenSocket = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listenSocket < 0) throw std::runtime_error("socket() failed");
    const int yes = 1;
    ::setsockopt(listenSocket, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<uint16_t>(port_));
    if (::inet_pton(AF_INET, host_.c_str(), &address.sin_addr) != 1) {
        ::close(listenSocket);
        throw std::runtime_error("Invalid host address " + host_);
    }
    if (::bind(listenSocket, reinterpret_cast<sockaddr*>(&address), sizeof address) < 0 ||
        ::listen(listenSocket, 64) < 0) {
        const std::string reason = std::strerror(errno);
        ::close(listenSocket);
        throw std::runtime_error("Cannot listen on " + host_ + ":" + std::to_string(port_) + " (" + reason + ")");
    }

    listenSocket_ = listenSocket;
    running_ = true;
    if (onListening) onListening();
    while (running_) {
        const int client = ::accept(listenSocket, nullptr, nullptr);
        if (client < 0) {
            if (errno == EINTR) continue;
            if (!running_) break;
            continue;
        }
        std::thread([this, client] { serveConnection(client); }).detach();
    }
    ::close(listenSocket);
}

void Server::stop() {
    running_ = false;
    const int socket = listenSocket_.exchange(-1);
    if (socket >= 0) ::shutdown(socket, SHUT_RDWR);
}

void Server::serveConnection(int client) const {
    timeval timeout{};
    timeout.tv_sec = 5;
    ::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);

    std::string data;
    char buffer[16384];
    std::size_t headerEnd = std::string::npos;
    Response response;
    std::optional<Request> request;

    // Read until the blank line that ends the headers.
    while (headerEnd == std::string::npos) {
        const ssize_t n = ::recv(client, buffer, sizeof buffer, 0);
        if (n <= 0) {
            ::close(client);
            return;
        }
        data.append(buffer, static_cast<std::size_t>(n));
        headerEnd = data.find("\r\n\r\n");
        if (headerEnd == std::string::npos && data.size() > 64 * 1024) {
            sendAll(client, serialize(Response::error(400, "Request headers too large")));
            ::close(client);
            return;
        }
    }

    request = parseRequestHead(data.substr(0, headerEnd + 2));
    if (!request) {
        sendAll(client, serialize(Response::error(400, "Malformed HTTP request")));
        ::close(client);
        return;
    }

    std::size_t contentLength = 0;
    const std::string lengthHeader = request->header("content-length");
    if (!lengthHeader.empty()) {
        try {
            contentLength = static_cast<std::size_t>(std::stoull(lengthHeader));
        } catch (const std::exception&) {
            sendAll(client, serialize(Response::error(400, "Invalid Content-Length")));
            ::close(client);
            return;
        }
    }
    if (contentLength > maxBodyBytes_) {
        sendAll(client, serialize(Response::error(413, "Upload is too large (limit " +
                                                       std::to_string(maxBodyBytes_ / (1024 * 1024)) + " MiB)")));
        ::close(client);
        return;
    }

    std::string body = data.substr(headerEnd + 4);
    while (body.size() < contentLength) {
        const ssize_t n = ::recv(client, buffer, sizeof buffer, 0);
        if (n <= 0) {
            ::close(client);
            return;
        }
        body.append(buffer, static_cast<std::size_t>(n));
    }
    body.resize(contentLength);
    request->body = std::move(body);

    try {
        response = handler_(*request);
    } catch (const std::exception& error) {
        response = Response::error(500, std::string("Internal error: ") + error.what());
    }
    sendAll(client, serialize(response));
    ::close(client);
}

}  // namespace http
