// Base64 helpers: the UI sends uploaded file bytes as base64 inside JSON.
#pragma once

#include <string>

namespace base64 {

std::string encode(const std::string& bytes);

// Throws std::invalid_argument on characters outside the base64 alphabet.
// Whitespace is ignored; padding is optional.
std::string decode(const std::string& text);

}  // namespace base64
