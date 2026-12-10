#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace Formatting
{

/// \brief formats a byte count as a short size such as "1.4 GB".
std::string formatSize(uint64_t bytes);

/// \brief formats how long ago a moment was, such as "3 d" or "5 h"; "?" when unknown.
std::string formatAge(const std::optional<std::chrono::system_clock::time_point>& time, std::chrono::system_clock::time_point now);

}  // namespace Formatting
