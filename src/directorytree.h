#pragma once

#include <chrono>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

/// \brief one entry of a directory listing.
struct DirectoryEntry
{
   std::wstring _name;
   bool _is_directory = false;
   bool _is_link = false;  ///< junction or symbolic link; never followed
   uint64_t _size_bytes = 0;
   uint64_t _write_ticks = 0;  ///< Windows file time of the last write
};

/// \brief what a directory tree holds.
struct DirectoryContents
{
   uint64_t _size_bytes = 0;
   std::optional<std::chrono::system_clock::time_point> _newest_write;
};

/// \brief lists a directory without following links; returns an empty list when it cannot be read.
std::vector<DirectoryEntry> listDirectory(const std::filesystem::path& directory);

/// \brief adds up the file sizes below a directory and finds the newest write; links are not followed.
DirectoryContents measureDirectory(const std::filesystem::path& directory, std::stop_token stop_token);

/// \brief deletes a directory tree, including read-only files and paths beyond MAX_PATH.
/// Links inside the tree are removed themselves; their targets stay untouched.
std::expected<void, std::string> removeDirectoryTree(const std::filesystem::path& directory);
