// Error categories used by the application service. The API layer maps them to HTTP status codes:
//   std::invalid_argument -> 400 (bad input)      NotFoundError    -> 404 (unknown identifier)
//   std::logic_error      -> 409 (rule conflict, e.g. invalid status transition or double submission)
#pragma once

#include <stdexcept>
#include <string>

namespace campusprint {

class NotFoundError : public std::runtime_error {
public:
    explicit NotFoundError(const std::string& what) : std::runtime_error(what) {}
};

}  // namespace campusprint
