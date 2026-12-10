#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

/// \brief a git repository found on disk, with the size of its object store.
struct Repository
{
   std::filesystem::path _path;                ///< main checkout, where git commands run
   std::filesystem::path _git_directory;       ///< its .git folder, or the store of a submodule
   std::optional<uint64_t> _store_size_bytes;  ///< everything inside the git directory
   std::optional<uint64_t> _lfs_size_bytes;    ///< lfs folder, part of the store
   bool _busy = false;
   std::string _last_result;
   bool _last_failed = false;  ///< the last housekeeping action failed
};
