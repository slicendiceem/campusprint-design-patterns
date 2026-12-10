// C++ request handlers: parse HTTP/JSON, call one application-service operation, serialise the
// result. No business rule lives here. Also serves the static UI files from the web root.
#pragma once

#include <mutex>
#include <string>

#include "common/http.h"
#include "refactored/campus_print_service.h"

namespace api {

class ApiRouter {
public:
    ApiRouter(campusprint::CampusPrintService& service, campusprint::EventFeed& feed, std::string webRoot);

    // Thread-safe: every request runs under one mutex (the backend's single event thread).
    http::Response handle(const http::Request& request);

private:
    http::Response route(const http::Request& request);
    http::Response serveStatic(const std::string& path) const;

    campusprint::CampusPrintService& service_;
    campusprint::EventFeed& feed_;
    std::string webRoot_;
    std::mutex mutex_;
};

}  // namespace api
