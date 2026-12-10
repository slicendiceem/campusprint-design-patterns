#include "api/api_router.h"

#include <climits>
#include <fstream>
#include <sstream>

#include "api/demonstrations.h"
#include "api/samples.h"
#include "common/base64.h"
#include "refactored/errors.h"

namespace api {

using campusprint::JobStatus;
using json::Value;

namespace {

// ---------- request parsing ----------

Value parseBody(const http::Request& request) {
    if (request.body.empty()) return Value::object();
    Value body = json::parse(request.body);
    if (!body.isObject()) throw std::invalid_argument("Request body must be a JSON object");
    return body;
}

const Value& field(const Value& body, const std::string& name) {
    const Value* value = body.find(name);
    if (!value || value->isNull()) throw std::invalid_argument("Missing field '" + name + "'");
    return *value;
}

int intField(const Value& body, const std::string& name) {
    const Value& value = field(body, name);
    long long number = 0;
    try {
        number = value.asInt();
    } catch (const std::invalid_argument&) {
        throw std::invalid_argument("Field '" + name + "' must be a whole number");
    }
    if (number < INT_MIN || number > INT_MAX) throw std::invalid_argument("Field '" + name + "' is out of range");
    return static_cast<int>(number);
}

std::string stringField(const Value& body, const std::string& name) {
    const Value& value = field(body, name);
    if (!value.isString()) throw std::invalid_argument("Field '" + name + "' must be a string");
    return value.asString();
}

std::vector<std::string> stringList(const Value& body, const std::string& name) {
    const Value* value = body.find(name);
    if (!value || value->isNull()) return {};
    if (!value->isArray()) throw std::invalid_argument("Field '" + name + "' must be a list");
    std::vector<std::string> result;
    for (const Value& item : value->asArray()) {
        if (!item.isString()) throw std::invalid_argument("Field '" + name + "' must contain strings");
        result.push_back(item.asString());
    }
    return result;
}

// ---------- simulated sign-in ----------
// The browser sends the selected account in the X-User header. A real system would use an
// authenticated session; the role checks below are what matters for this project.

struct Caller {
    std::string id;
    bool isOperator;
};

Caller signedIn(const http::Request& request, const campusprint::CampusPrintService& service) {
    const std::string id = request.header("x-user");
    if (id.empty()) throw campusprint::UnauthenticatedError("Sign in first");
    if (service.isOperator(id)) return {id, true};
    if (service.isCustomer(id)) return {id, false};
    throw campusprint::UnauthenticatedError("Unknown account '" + id + "'");
}

void requireOperator(const Caller& caller, const std::string& action) {
    if (!caller.isOperator) throw campusprint::ForbiddenError("Only the print room operator can " + action);
}

void requireCustomer(const Caller& caller, const std::string& action) {
    if (caller.isOperator) throw campusprint::ForbiddenError("Only customers can " + action);
}

int pathId(const std::string& segment) {
    if (segment.empty() || segment.size() > 9 || segment.find_first_not_of("0123456789") != std::string::npos)
        throw campusprint::NotFoundError("Unknown job '" + segment + "'");
    return std::stoi(segment);
}

std::vector<std::string> splitPath(const std::string& path) {
    std::vector<std::string> parts;
    std::stringstream stream(path);
    std::string part;
    while (std::getline(stream, part, '/'))
        if (!part.empty()) parts.push_back(part);
    return parts;
}

// ---------- serialisation ----------

Value strings(const std::vector<std::string>& items) {
    Value list = Value::array();
    for (const auto& item : items) list.push(item);
    return list;
}

Value toJson(const campusprint::DocumentRecord& d) {
    return Value::object()
        .set("id", d.id)
        .set("name", d.name)
        .set("format", d.format)
        .set("workflow", d.workflow)
        .set("product", d.product)
        .set("pages", d.pages)
        .set("preview", d.preview)
        .set("uploadedAt", d.uploadedAt);
}

Value toJson(const campusprint::QuoteRecord& q) {
    Value items = Value::array();
    for (const auto& item : q.lineItems)
        items.push(Value::object().set("label", item.label).set("detail", item.detail).set("amount", item.amount));
    return Value::object()
        .set("id", q.id)
        .set("documentId", q.documentId)
        .set("documentName", q.documentName)
        .set("customerId", q.customerId)
        .set("category", q.category)
        .set("pages", q.pages)
        .set("copies", q.copies)
        .set("extras", strings(q.extras))
        .set("description", q.description)
        .set("lineItems", items)
        .set("subtotal", q.subtotal)
        .set("discount", q.discount)
        .set("total", q.total)
        .set("pricingKey", q.pricingKey)
        .set("pricingName", q.pricingName)
        .set("trace", strings(q.trace))
        .set("createdAt", q.createdAt)
        .set("jobId", q.jobId ? Value(*q.jobId) : Value(nullptr));
}

Value toJson(const campusprint::JobView& j) {
    return Value::object()
        .set("id", j.id)
        .set("customerId", j.customerId)
        .set("customerName", j.customerName)
        .set("documentName", j.documentName)
        .set("description", j.description)
        .set("pages", j.pages)
        .set("copies", j.copies)
        .set("subtotal", j.subtotal)
        .set("total", j.total)
        .set("pricingName", j.pricingName)
        .set("status", campusprint::toString(j.status))
        .set("submittedAt", j.submittedAt)
        .set("subscribers", strings(j.subscribers));
}

Value jobList(const std::vector<campusprint::JobView>& jobs) {
    Value list = Value::array();
    for (const auto& job : jobs) list.push(toJson(job));
    return list;
}

Value pricingJson(const campusprint::CampusPrintService& service) {
    Value strategies = Value::array();
    for (const auto& s : service.pricing().strategies())
        strategies.push(Value::object().set("key", s.key).set("label", s.label));
    Value assignments = Value::object();
    for (const auto category : campusprint::allCategories())
        assignments.set(campusprint::toString(category), service.pricing().assignedKey(category));
    return Value::object().set("strategies", strategies).set("assignments", assignments);
}

Value dashboardJson(const campusprint::DashboardObserver::Snapshot& s) {
    return Value::object()
        .set("eventsReceived", s.eventsReceived)
        .set("started", s.started)
        .set("completed", s.completed)
        .set("failed", s.failed)
        .set("printingNow", s.printingNow);
}

Value bootstrap(const campusprint::CampusPrintService& service) {
    Value accounts = Value::array();
    for (const auto& c : service.customers()) {
        accounts.push(Value::object()
                          .set("id", c.id)
                          .set("name", c.name)
                          .set("role", "customer")
                          .set("category", campusprint::toString(c.category)));
    }
    for (const auto& o : service.operators())
        accounts.push(Value::object().set("id", o.id).set("name", o.name).set("role", "operator"));
    Value extras = Value::array();
    for (const auto& e : service.extras().options()) {
        extras.push(Value::object()
                        .set("key", e.key)
                        .set("label", e.label)
                        .set("priceNote", e.priceNote)
                        .set("incompatibleWith", strings(e.incompatibleWith)));
    }
    Value subscribers = Value::array();
    for (const auto& s : service.subscribers())
        subscribers.push(Value::object().set("key", s.key).set("label", s.label).set("className", s.className));
    Value sampleFiles = Value::array();
    for (const auto& s : samples::catalog())
        sampleFiles.push(Value::object().set("name", s.name).set("note", s.note).set("contentBase64", base64::encode(s.bytes)));
    Value demoList = Value::array();
    for (const auto& d : demos()) {
        demoList.push(Value::object()
                          .set("id", d.id)
                          .set("pattern", d.pattern)
                          .set("title", d.title)
                          .set("changeRequest", d.changeRequest));
    }
    return Value::object()
        .set("accounts", accounts)
        .set("extras", extras)
        .set("extensions", strings(service.workflows().extensions()))
        .set("subscribers", subscribers)
        .set("samples", sampleFiles)
        .set("demos", demoList)
        .set("pricing", pricingJson(service))
        .set("limits", Value::object().set("maxCopies", campusprint::kMaxCopies).set("maxPages", campusprint::kMaxPages));
}

std::string contentTypeFor(const std::string& path) {
    const auto dot = path.find_last_of('.');
    const std::string ext = dot == std::string::npos ? "" : path.substr(dot + 1);
    if (ext == "html") return "text/html; charset=utf-8";
    if (ext == "css") return "text/css; charset=utf-8";
    if (ext == "js") return "text/javascript; charset=utf-8";
    if (ext == "svg") return "image/svg+xml";
    if (ext == "png") return "image/png";
    return "";
}

}  // namespace

ApiRouter::ApiRouter(campusprint::CampusPrintService& service, campusprint::EventFeed& feed, std::string webRoot)
    : service_(service), feed_(feed), webRoot_(std::move(webRoot)) {}

http::Response ApiRouter::handle(const http::Request& request) {
    std::lock_guard<std::mutex> lock(mutex_);
    try {
        return route(request);
    } catch (const campusprint::UnauthenticatedError& error) {
        return http::Response::error(401, error.what());
    } catch (const campusprint::ForbiddenError& error) {
        return http::Response::error(403, error.what());
    } catch (const campusprint::NotFoundError& error) {
        return http::Response::error(404, error.what());
    } catch (const std::invalid_argument& error) {  // derives from logic_error: must come first
        return http::Response::error(400, error.what());
    } catch (const std::logic_error& error) {
        return http::Response::error(409, error.what());
    } catch (const std::exception& error) {
        return http::Response::error(500, error.what());
    }
}

http::Response ApiRouter::route(const http::Request& request) {
    const std::string& method = request.method;
    const std::string& path = request.path;
    if (path.rfind("/api/", 0) != 0) {
        if (method != "GET") return http::Response::error(405, "Method not allowed");
        return serveStatic(path);
    }

    const std::vector<std::string> parts = splitPath(path);  // parts[0] == "api"
    const std::string resource = parts.size() > 1 ? parts[1] : "";
    auto methodNotAllowed = [] { return http::Response::error(405, "Method not allowed"); };

    if (resource == "bootstrap" && parts.size() == 2) {
        if (method != "GET") return methodNotAllowed();
        return http::Response::json(200, bootstrap(service_));
    }

    if (resource == "documents" && parts.size() == 2) {
        if (method != "POST") return methodNotAllowed();
        const Caller caller = signedIn(request, service_);
        requireCustomer(caller, "upload documents");
        const Value body = parseBody(request);
        const campusprint::Upload upload{stringField(body, "fileName"), base64::decode(stringField(body, "contentBase64"))};
        return http::Response::json(201, toJson(service_.prepareDocument(upload, caller.id)));
    }

    if (resource == "quotes" && parts.size() == 2) {
        if (method != "POST") return methodNotAllowed();
        const Caller caller = signedIn(request, service_);
        requireCustomer(caller, "request quotes");
        // Only the document and the choices are read. The customer is the signed-in account; any
        // price, category or customer sent by the client is ignored.
        const Value body = parseBody(request);
        const campusprint::QuoteOptions options{intField(body, "copies"), stringList(body, "extras")};
        return http::Response::json(201, toJson(service_.createQuote(intField(body, "documentId"), caller.id, options)));
    }

    if (resource == "jobs" && parts.size() == 2) {
        if (method != "POST" && method != "GET") return methodNotAllowed();
        const Caller caller = signedIn(request, service_);
        if (method == "POST") {
            requireCustomer(caller, "submit jobs");
            const Value body = parseBody(request);
            return http::Response::json(201, toJson(service_.submitJob(intField(body, "quoteId"), caller.id)));
        }
        const std::string customerId = request.queryParam("customerId");
        if (caller.isOperator) {
            const auto jobs = customerId.empty() ? service_.listAllJobs() : service_.listJobs(customerId);
            return http::Response::json(200, Value::object().set("jobs", jobList(jobs)));
        }
        if (!customerId.empty() && customerId != caller.id)
            throw campusprint::ForbiddenError("You can only see your own jobs");
        return http::Response::json(200, Value::object().set("jobs", jobList(service_.listJobs(caller.id))));
    }

    if (resource == "jobs" && parts.size() == 4) {
        if (method != "POST") return methodNotAllowed();
        const Caller caller = signedIn(request, service_);
        const int jobId = pathId(parts[2]);
        const Value body = parseBody(request);
        if (parts[3] == "finish") {
            requireOperator(caller, "finish jobs");
            const std::string outcome = stringField(body, "outcome");
            const auto status = campusprint::parseStatus(outcome);
            if (!status) throw std::invalid_argument("Unknown status '" + outcome + "'");
            return http::Response::json(200, toJson(service_.finishJob(jobId, *status)));
        }
        if (parts[3] == "subscriptions") {
            const std::string subscriber = stringField(body, "subscriber");
            const Value* subscribed = body.find("subscribed");
            if (!subscribed || !subscribed->isBool())
                throw std::invalid_argument("Field 'subscribed' must be true or false");
            if (subscribed->asBool()) service_.subscribeToJob(jobId, subscriber, caller.id);
            else service_.unsubscribeFromJob(jobId, subscriber, caller.id);
            return http::Response::json(200, toJson(service_.job(jobId)));
        }
        return http::Response::error(404, "Unknown route " + path);
    }

    if (resource == "queue" && parts.size() == 2) {
        if (method != "GET") return methodNotAllowed();
        requireOperator(signedIn(request, service_), "view the queue");
        const auto printing = service_.printingJobId();
        return http::Response::json(200, Value::object()
                                             .set("pending", jobList(service_.listPendingJobs()))
                                             .set("printingJobId", printing ? Value(*printing) : Value(nullptr)));
    }

    if (resource == "queue" && parts.size() == 3 && parts[2] == "next") {
        if (method != "POST") return methodNotAllowed();
        requireOperator(signedIn(request, service_), "start jobs");
        const auto job = service_.processNextJob();
        return http::Response::json(200, Value::object().set("job", job ? toJson(*job) : Value(nullptr)));
    }

    if (resource == "events" && parts.size() == 2) {
        if (method != "GET") return methodNotAllowed();
        const Caller caller = signedIn(request, service_);
        const std::string channel = caller.isOperator ? "operator" : "customer:" + caller.id;
        long long since = 0;
        const std::string sinceText = request.queryParam("since");
        if (!sinceText.empty()) {
            if (sinceText.size() > 15 || sinceText.find_first_not_of("0123456789") != std::string::npos)
                throw std::invalid_argument("Parameter 'since' must be a whole number");
            since = std::stoll(sinceText);
        }
        Value events = Value::array();
        for (const auto& e : feed_.since(since)) {
            if (e.channel != channel) continue;  // each viewer only receives its own channel
            events.push(Value::object()
                            .set("sequence", e.sequence)
                            .set("channel", e.channel)
                            .set("jobId", e.jobId)
                            .set("previous", e.previous)
                            .set("status", e.status)
                            .set("message", e.message)
                            .set("timestamp", e.timestamp));
        }
        return http::Response::json(200, Value::object().set("latest", feed_.latestSequence()).set("events", events));
    }

    if (resource == "activity" && parts.size() == 2) {
        if (method != "GET") return methodNotAllowed();
        requireOperator(signedIn(request, service_), "view the activity log");
        Value entries = Value::array();
        for (const auto& e : service_.activity()) {
            entries.push(Value::object()
                             .set("jobId", e.jobId)
                             .set("previous", campusprint::toString(e.previous))
                             .set("status", campusprint::toString(e.status))
                             .set("timestamp", e.timestamp));
        }
        return http::Response::json(200, Value::object().set("entries", entries));
    }

    if (resource == "dashboard" && parts.size() == 2) {
        if (method != "GET") return methodNotAllowed();
        requireOperator(signedIn(request, service_), "view the dashboard");
        return http::Response::json(200, dashboardJson(service_.dashboard()));
    }

    if (resource == "pricing" && parts.size() == 2) {
        if (method != "POST" && method != "GET") return methodNotAllowed();
        const Caller caller = signedIn(request, service_);
        if (method == "POST") {
            requireOperator(caller, "change pricing policies");
            const Value body = parseBody(request);
            service_.assignPricing(campusprint::parseCategory(stringField(body, "category")), stringField(body, "strategy"));
        }
        return http::Response::json(200, pricingJson(service_));
    }

    if (resource == "demos" && parts.size() == 2) {
        if (method != "GET") return methodNotAllowed();
        Value list = Value::array();
        for (const auto& d : demos()) list.push(Value::object().set("id", d.id).set("pattern", d.pattern).set("title", d.title));
        return http::Response::json(200, Value::object().set("demos", list));
    }

    if (resource == "demos" && parts.size() == 4 && parts[3] == "run") {
        if (method != "POST") return methodNotAllowed();
        const DemoResult r = runDemo(parts[2], service_);
        return http::Response::json(200, Value::object()
                                             .set("id", r.info.id)
                                             .set("pattern", r.info.pattern)
                                             .set("title", r.info.title)
                                             .set("changeRequest", r.info.changeRequest)
                                             .set("problem", r.problem)
                                             .set("legacyLog", strings(r.legacyLog))
                                             .set("refactoredLog", strings(r.refactoredLog))
                                             .set("legacyChanges", strings(r.legacyChanges))
                                             .set("refactoredChanges", strings(r.refactoredChanges)));
    }

    return http::Response::error(404, "Unknown route " + path);
}

http::Response ApiRouter::serveStatic(const std::string& path) const {
    const std::string relative = path == "/" ? "/index.html" : path;
    const std::string type = contentTypeFor(relative);
    if (relative.find("..") != std::string::npos || relative.find('\\') != std::string::npos || type.empty())
        return http::Response::error(404, "Not found");
    std::ifstream file(webRoot_ + relative, std::ios::binary);
    if (!file) return http::Response::error(404, "Not found");
    std::ostringstream content;
    content << file.rdbuf();
    http::Response response;
    response.contentType = type;
    response.body = content.str();
    return response;
}

}  // namespace api
