#include "diskscanner.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cwctype>
#include <string_view>
#include <thread>

#include "directorytree.h"
#include "pathutils.h"

namespace
{
constexpr std::array<std::wstring_view, 12> skipped_everywhere = {
   L"$recycle.bin",
   L"system volume information",
   L"windows",
   L"program files",
   L"program files (x86)",
   L"programdata",
   L"recovery",
   L"config.msi",
   L"$windows.~bt",
   L"$windows.~ws",
   L"node_modules",
   L".git",
};

// inside a repository these hold generated files that never contain repositories of their own
constexpr std::array<std::wstring_view, 8> skipped_inside_repository = {
   L".venv",
   L"venv",
   L"__pycache__",
   L"target",
   L"obj",
   L"out",
   L"dist",
   L".vs",
};

constexpr std::array<std::wstring_view, 2> skipped_prefixes_inside_repository = {
   L"build",
   L"cmake-build",
};

// folder walks wait on the disk; several in flight keep an SSD busy
constexpr auto scan_workers = 8u;

// a folder holding at least this many worktrees, which also make up most of its subfolders, is where an agent keeps worktrees
constexpr auto minimum_worktrees_in_worktree_folder = 2;

// Claude Code places worktrees in <repository>/.claude/worktrees/<name>, Codex in ~/.codex/worktrees/<id>/<repository>
constexpr auto claude_levels_below_container = 1;
constexpr auto codex_levels_below_container = 2;

std::wstring toLower(std::wstring text)
{
   std::ranges::transform(text, text.begin(), [](wchar_t character) { return static_cast<wchar_t>(std::towlower(character)); });
   return text;
}

bool isSkipped(const std::wstring& lower_name, bool inside_repository)
{
   if (std::ranges::find(skipped_everywhere, lower_name) != skipped_everywhere.end())
   {
      return true;
   }

   if (!inside_repository)
   {
      return false;
   }

   if (std::ranges::find(skipped_inside_repository, lower_name) != skipped_inside_repository.end())
   {
      return true;
   }

   return std::ranges::any_of(skipped_prefixes_inside_repository, [&lower_name](auto prefix) { return lower_name.starts_with(prefix); });
}

int32_t levelsBelowAgentContainer(const std::filesystem::path& directory)
{
   if (toLower(directory.filename().native()) != L"worktrees")
   {
      return 0;
   }

   const auto parent_name = toLower(directory.parent_path().filename().native());
   if (parent_name == L".claude")
   {
      return claude_levels_below_container;
   }

   if (parent_name == L".codex")
   {
      return codex_levels_below_container;
   }

   return 0;
}

// "gitdir: <path>" as written by git into a worktree's .git file and into <admin>/gitdir
std::filesystem::path readGitDirectoryReference(const std::filesystem::path& file, const std::filesystem::path& relative_to)
{
   auto content = PathUtils::trim(PathUtils::readTextFile(file));
   constexpr std::string_view prefix = "gitdir:";
   if (content.starts_with(prefix))
   {
      content = PathUtils::trim(content.substr(prefix.size()));
   }

   if (content.empty())
   {
      return {};
   }

   std::filesystem::path reference{PathUtils::toWide(content)};
   if (reference.is_relative())
   {
      reference = relative_to / reference;
   }

   return reference.lexically_normal().make_preferred();
}
}  // namespace

bool hasEntry(const std::vector<DirectoryEntry>& entries, std::wstring_view lower_name, bool is_directory)
{
   return std::ranges::any_of(
      entries,
      [lower_name, is_directory](const DirectoryEntry& entry)
      { return (entry._is_directory == is_directory) && (toLower(entry._name) == lower_name); }
   );
}

// a bare repository or a submodule store: its folders hold git objects, never repositories
bool isGitStore(const std::vector<DirectoryEntry>& entries)
{
   return hasEntry(entries, L"objects", true) && hasEntry(entries, L"refs", true) && hasEntry(entries, L"head", false);
}

// a CMake build folder only holds generated files; dependencies fetched into it are not the user's repositories
bool isBuildTree(const std::vector<DirectoryEntry>& entries)
{
   return hasEntry(entries, L"cmakecache.txt", false) || hasEntry(entries, L"build.ninja", false);
}

WorktreeKind classifyLeftover(const std::filesystem::path& folder)
{
   const auto entries = listDirectory(folder);
   const auto is_build_output = isBuildTree(entries) || (toLower(folder.filename().native()).find(L"build") != std::wstring::npos);
   return (entries.empty() || is_build_output) ? WorktreeKind::DisposableFolder : WorktreeKind::UnknownFolder;
}

// pre-commit keeps clones of hook repositories next to its db.db; they are a tool cache, not the user's repositories
bool isPreCommitStore(const std::vector<DirectoryEntry>& entries)
{
   return hasEntry(entries, L"db.db", false) && hasEntry(entries, L".lock", false);
}

// the folder git runs in for a git directory: <checkout>/.git, or for a submodule <repository>/.git/modules/<path> its checkout
// <repository>/<path>; a bare repository is its own checkout
std::filesystem::path checkoutOf(const std::filesystem::path& git_directory)
{
   if (toLower(git_directory.filename().native()) == L".git")
   {
      return git_directory.parent_path();
   }

   std::filesystem::path repository;
   std::filesystem::path relative;
   auto inside_modules = false;
   for (const auto& part : git_directory)
   {
      if (inside_modules)
      {
         relative /= part;
      }
      else if ((toLower(part.native()) == L"modules") && (toLower(repository.filename().native()) == L".git"))
      {
         inside_modules = true;
      }
      else
      {
         repository /= part;
      }
   }

   const auto submodule_checkout = repository.parent_path() / relative;
   return (inside_modules && PathUtils::exists(submodule_checkout / ".git")) ? submodule_checkout : git_directory;
}

std::vector<std::filesystem::path> fixedDriveRoots()
{
   std::vector<std::filesystem::path> roots;
   const auto drives = GetLogicalDrives();
   constexpr auto drive_letters = 26;
   for (auto index = 0; index < drive_letters; ++index)
   {
      if ((drives & (1u << index)) == 0)
      {
         continue;
      }

      const std::wstring root = {static_cast<wchar_t>(L'A' + index), L':', L'\\'};
      if (GetDriveTypeW(root.c_str()) == DRIVE_FIXED)
      {
         roots.emplace_back(root);
      }
   }

   return roots;
}

ScanResult
DiskScanner::scan(const std::vector<std::filesystem::path>& roots, std::stop_token stop_token, std::atomic<uint64_t>& visited_directories)
{
   _result = {};
   _repository_keys.clear();
   _git_directory_keys.clear();
   _worktree_indices.clear();
   _pending.clear();
   _busy_workers = 0;

   for (const auto& root : roots)
   {
      _pending.push_back({root, false, 0});
   }

   {
      std::vector<std::jthread> workers;
      for (auto worker = 0u; worker < scan_workers; ++worker)
      {
         workers.emplace_back([this, stop_token, &visited_directories]() { visitPendingDirectories(stop_token, visited_directories); });
      }
   }

   addLeftoverFolders();
   return std::move(_result);
}

void DiskScanner::visitPendingDirectories(std::stop_token stop_token, std::atomic<uint64_t>& visited_directories)
{
   while (true)
   {
      PendingDirectory directory;
      {
         std::unique_lock guard{_mutex};
         _pending_changed.wait(
            guard, [this, &stop_token]() { return !_pending.empty() || (_busy_workers == 0) || stop_token.stop_requested(); }
         );
         if (_pending.empty() || stop_token.stop_requested())
         {
            _pending_changed.notify_all();
            return;
         }

         directory = std::move(_pending.back());
         _pending.pop_back();
         ++_busy_workers;
      }

      // listing is the slow part and runs unlocked; recording what it found is quick
      const auto entries = listDirectory(directory._path);
      {
         std::scoped_lock guard{_mutex};
         visitDirectory(directory, entries);
         --_busy_workers;
      }
      _pending_changed.notify_all();
      ++visited_directories;
   }
}

void DiskScanner::visitDirectory(const PendingDirectory& directory, const std::vector<DirectoryEntry>& entries)
{
   const auto git_entry = std::ranges::find_if(entries, [](const DirectoryEntry& entry) { return toLower(entry._name) == L".git"; });

   auto inside_repository = directory._inside_repository;
   if (git_entry != entries.end())
   {
      if (!git_entry->_is_directory)
      {
         addWorktreeFromGitFile(directory._path);
         return;
      }

      addRepository(directory._path, directory._path / ".git");
      inside_repository = true;
   }
   else if (directory._levels_to_agent_worktree == 1)
   {
      if (!entries.empty())
      {
         addOrphanedFolder(directory._path);
      }
      return;
   }
   else if (isPreCommitStore(entries))
   {
      _result._pre_commit_stores.push_back(directory._path);
      return;
   }
   else if (isGitStore(entries) || isBuildTree(entries))
   {
      return;
   }

   for (const auto& entry : entries)
   {
      if (!entry._is_directory || entry._is_link || isSkipped(toLower(entry._name), inside_repository))
      {
         continue;
      }

      const auto child_path = directory._path / entry._name;
      const auto levels =
         (directory._levels_to_agent_worktree > 1) ? directory._levels_to_agent_worktree - 1 : levelsBelowAgentContainer(child_path);
      _pending.push_back({child_path, inside_repository, levels});
   }
}

void DiskScanner::addRepository(const std::filesystem::path& checkout, const std::filesystem::path& git_directory)
{
   if (!_git_directory_keys.insert(PathUtils::toComparableKey(git_directory)).second)
   {
      return;
   }

   _repository_keys.insert(PathUtils::toComparableKey(checkout));
   _result._repositories.push_back({._path = checkout, ._git_directory = git_directory});

   for (const auto& entry : listDirectory(git_directory / "worktrees"))
   {
      if (!entry._is_directory)
      {
         continue;
      }

      const auto admin_directory = git_directory / "worktrees" / entry._name;
      const auto git_file = readGitDirectoryReference(admin_directory / "gitdir", admin_directory);
      if (git_file.empty())
      {
         continue;
      }

      Worktree worktree;
      worktree._path = git_file.parent_path();
      worktree._repository_path = checkout;
      worktree._admin_directory = admin_directory;
      worktree._kind = PathUtils::exists(worktree._path) ? WorktreeKind::Linked : WorktreeKind::MissingFolder;
      worktree._locked = PathUtils::exists(admin_directory / "locked");
      addWorktree(std::move(worktree));
   }
}

void DiskScanner::addWorktreeFromGitFile(const std::filesystem::path& directory)
{
   const auto admin_directory = readGitDirectoryReference(directory / ".git", directory);

   // a submodule's .git file points into .git/modules; only worktrees point into .git/worktrees
   if (admin_directory.empty() || (toLower(admin_directory.parent_path().filename().native()) != L"worktrees"))
   {
      return;
   }

   if (!PathUtils::exists(admin_directory))
   {
      addOrphanedFolder(directory);
      return;
   }

   // <git directory>/worktrees/<name>: the repository's records usually list this folder already
   const auto git_directory = admin_directory.parent_path().parent_path();
   const auto checkout = checkoutOf(git_directory);
   addRepository(checkout, git_directory);

   // when the records spell the path differently (junction, moved folder), git still works in the folder, so ask git rather than
   // treating it as orphaned
   Worktree worktree;
   worktree._path = directory;
   worktree._repository_path = checkout;
   worktree._admin_directory = admin_directory;
   worktree._locked = PathUtils::exists(admin_directory / "locked");
   addWorktree(std::move(worktree));
}
void DiskScanner::addLeftoverFolders()
{
   struct WorktreeFolder
   {
      std::filesystem::path _path;
      int32_t _worktree_count = 0;
   };

   std::unordered_map<std::wstring, WorktreeFolder> worktree_folders;
   for (const auto& worktree : _result._worktrees)
   {
      if (worktree._kind == WorktreeKind::MissingFolder)
      {
         continue;
      }

      const auto parent = worktree._path.parent_path();
      auto& folder = worktree_folders[PathUtils::toComparableKey(parent)];
      folder._path = parent;
      ++folder._worktree_count;
   }

   for (const auto& [key, folder] : worktree_folders)
   {
      if ((folder._worktree_count < minimum_worktrees_in_worktree_folder) || _repository_keys.contains(key))
      {
         continue;
      }

      std::vector<std::filesystem::path> other_folders;
      for (const auto& entry : listDirectory(folder._path))
      {
         const auto path = folder._path / entry._name;
         const auto entry_key = PathUtils::toComparableKey(path);
         if (entry._is_directory && !entry._is_link && !_worktree_indices.contains(entry_key) && !_repository_keys.contains(entry_key))
         {
            other_folders.push_back(path);
         }
      }

      // a folder mostly holding other things, such as a folder of repositories with two worktrees in it, keeps its other folders
      if (static_cast<size_t>(folder._worktree_count) <= other_folders.size())
      {
         continue;
      }

      for (const auto& path : other_folders)
      {
         Worktree leftover;
         leftover._path = path;
         leftover._kind = classifyLeftover(path);
         addWorktree(std::move(leftover));
      }
   }
}

void DiskScanner::addOrphanedFolder(const std::filesystem::path& directory)
{
   Worktree worktree;
   worktree._path = directory;
   worktree._kind = WorktreeKind::Orphaned;
   addWorktree(std::move(worktree));
}

void DiskScanner::addWorktree(Worktree worktree)
{
   const auto key = PathUtils::toComparableKey(worktree._path);
   const auto existing = _worktree_indices.find(key);
   if (existing == _worktree_indices.end())
   {
      _worktree_indices.emplace(key, _result._worktrees.size());
      _result._worktrees.push_back(std::move(worktree));
      return;
   }

   // a repository's record is more precise than a folder found on its own
   auto& known = _result._worktrees[existing->second];
   if ((known._kind == WorktreeKind::Orphaned) && (worktree._kind != WorktreeKind::Orphaned))
   {
      known = std::move(worktree);
   }
}
