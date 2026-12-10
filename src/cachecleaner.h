#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// \brief a command that shrinks a cache.
struct CacheAction
{
   std::string _label;
   std::wstring _command;
   std::string _description;
};

/// \brief a tool's download cache on disk.
struct CacheLocation
{
   std::string _name;
   std::filesystem::path _path;
   std::optional<uint64_t> _size_bytes;
   std::vector<CacheAction> _actions;
   bool _busy = false;
   std::string _last_result;
   bool _last_failed = false;  ///< the last action failed
};

/// \brief asks uv, pip and npm where their caches are; tools that are not installed are left out.
std::vector<CacheLocation> locateCaches();

/// \brief describes a pre-commit hook store found on disk; pre-commit clones the hooks again on its next run.
CacheLocation describePreCommitStore(const std::filesystem::path& store);
