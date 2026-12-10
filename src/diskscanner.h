#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <stop_token>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "directorytree.h"
#include "repository.h"
#include "worktree.h"

/// \brief repositories and worktrees found on the local fixed drives.
struct ScanResult
{
   std::vector<Repository> _repositories;
   std::vector<Worktree> _worktrees;
   std::vector<std::filesystem::path> _pre_commit_stores;  ///< pre-commit hook caches, offered for clearing
};

/// \brief returns the root folders of all fixed drives, such as C:\ and D:\.
std::vector<std::filesystem::path> fixedDriveRoots();

/// \brief walks folders and collects git repositories and their worktrees.
/// It does not descend into system folders, dependency folders, build outputs inside repositories, or worktrees themselves,
/// because a worktree's own files are a copy of its repository and only the repository records matter.
/// Folders next to worktrees in a folder that mostly holds worktrees are reported as leftovers.
class DiskScanner
{
public:
   /// \brief scans the given folders and everything below them.
   /// \param visited_directories counts the folders looked at so far, for progress display.
   ScanResult scan(const std::vector<std::filesystem::path>& roots, std::stop_token stop_token, std::atomic<uint64_t>& visited_directories);

private:
   struct PendingDirectory
   {
      std::filesystem::path _path;
      bool _inside_repository = false;
      int32_t _levels_to_agent_worktree = 0;  ///< 1: this folder sits where an agent puts its worktrees
   };

   void visitPendingDirectories(std::stop_token stop_token, std::atomic<uint64_t>& visited_directories);
   void visitDirectory(const PendingDirectory& directory, const std::vector<DirectoryEntry>& entries);
   void addLeftoverFolders();
   void addRepository(const std::filesystem::path& checkout, const std::filesystem::path& git_directory);
   void addWorktreeFromGitFile(const std::filesystem::path& directory);
   void addOrphanedFolder(const std::filesystem::path& directory);
   void addWorktree(Worktree worktree);

   std::mutex _mutex;
   std::condition_variable _pending_changed;
   std::vector<PendingDirectory> _pending;
   int32_t _busy_workers = 0;

   ScanResult _result;
   std::unordered_set<std::wstring> _repository_keys;  ///< checkouts
   std::unordered_set<std::wstring> _git_directory_keys;
   std::unordered_map<std::wstring, size_t> _worktree_indices;
};
