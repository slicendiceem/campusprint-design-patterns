// Error categories used by the application service. The API layer maps them to HTTP status codes:
//   std::invalid_argument -> 400 (bad input)      NotFoundError        -> 404 (unknown identifier)
//   UnauthenticatedError  -> 401 (no sign-in)     ForbiddenError       -> 403 (not this account's to do)
//   std::logic_error      -> 409 (rule conflict, e.g. invalid status transition or double submission)
#pragma once

#include <stdexcept>
#include <string>

namespace campusprint {

class NotFoundError : public std::runtime_error {
public:
    explicit NotFoundError(const std::string& what) : std::runtime_error(what) {}
};

class UnauthenticatedError : public std::runtime_error {
public:
    explicit UnauthenticatedError(const std::string& what) : std::runtime_error(what) {}
};

class ForbiddenError : public std::runtime_error {
public:
    explicit ForbiddenError(const std::string& what) : std::runtime_error(what) {}
};

}  // namespace campusprint
