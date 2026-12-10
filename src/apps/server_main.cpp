// CampusPrint backend: one C++ process that serves the UI and the JSON API.
//   ./build/campusprint [--port 8080] [--web web]
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>

#include "api/api_router.h"
#include "common/http.h"
#include "refactored/campus_print_service.h"
#include "refactored/queue.h"

namespace {
http::Server* runningServer = nullptr;

void onSignal(int) {
    if (runningServer) runningServer->stop();
}
}  // namespace

int main(int argc, char** argv) {
    int port = 8080;
    std::string webRoot = "web";
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string option = argv[i];
        if (option == "--port") port = std::atoi(argv[i + 1]);
        else if (option == "--web") webRoot = argv[i + 1];
    }
    if (port <= 0 || port > 65535) {
        std::cerr << "Invalid --port\n";
        return 2;
    }

    campusprint::EventFeed feed;
    // Startup obtains the Singleton once and injects it; services only see JobQueue&.
    campusprint::CampusPrintService service(campusprint::PrintQueue::instance(), feed);
    api::ApiRouter router(service, feed, webRoot);

    http::Server server("127.0.0.1", port, [&router](const http::Request& request) { return router.handle(request); },
                        8 * 1024 * 1024);
    runningServer = &server;
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    try {
        server.run([port] {
            std::cout << "CampusPrint is running at http://localhost:" << port << "  (Ctrl+C to stop)\n" << std::flush;
        });
    } catch (const std::exception& error) {
        std::cerr << error.what() << "\nIs another CampusPrint already running? Try: make run PORT=8081\n";
        return 1;
    }
    std::cout << "Stopped.\n";
    return 0;
}
