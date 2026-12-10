#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace PathUtils
{

/// \brief converts a wide Windows string to UTF-8.
std::string toUtf8(const std::wstring& text);

/// \brief converts a path to UTF-8 for display.
std::string toUtf8(const std::filesystem::path& path);

/// \brief converts a UTF-8 string to a wide Windows string.
std::wstring toWide(const std::string& text);

/// \brief builds a key that is equal for the same location regardless of case, separators and trailing separators.
std::wstring toComparableKey(const std::filesystem::path& path);

/// \brief prefixes an absolute path with \\?\ so Windows file functions accept paths longer than MAX_PATH.
std::wstring toExtendedLengthPath(const std::filesystem::path& path);

/// \brief converts Windows file time ticks (100 ns steps since 1601) to a system clock time point.
std::chrono::system_clock::time_point fromFileTimeTicks(uint64_t ticks);

/// \brief reads when a file or directory was last written, if it exists.
std::optional<std::chrono::system_clock::time_point> lastWriteTime(const std::filesystem::path& path);

/// \brief reports whether a file or directory exists without throwing on access errors.
bool exists(const std::filesystem::path& path);

/// \brief reads a small text file completely, returning an empty string when it cannot be read.
std::string readTextFile(const std::filesystem::path& path);

/// \brief removes leading and trailing whitespace.
std::string trim(const std::string& text);

}  // namespace PathUtils
