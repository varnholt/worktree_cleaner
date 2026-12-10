#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

/// \brief the coding agent that created or worked in a worktree.
enum class Agent
{
   Claude,
   Codex,
   Other,
};

/// \brief how git knows about a worktree folder.
enum class WorktreeKind
{
   Linked,            ///< registered with its repository and present on disk
   MissingFolder,     ///< registered with its repository, but the folder is gone
   Orphaned,          ///< folder that looks like a worktree, but no repository tracks it any more
   DisposableFolder,  ///< build output or empty folder next to worktrees
   UnknownFolder,     ///< other folder next to worktrees; only its owner can tell whether it matters
};

/// \brief a worktree found on disk or in a repository's records, and what removing it would lose.
struct Worktree
{
   std::filesystem::path _path;
   std::filesystem::path _repository_path;  ///< main checkout; empty when unknown
   std::filesystem::path _admin_directory;  ///< <repository>/.git/worktrees/<name>
   WorktreeKind _kind = WorktreeKind::Linked;
   Agent _agent = Agent::Other;
   std::string _branch;
   std::string _last_commit_subject;
   std::optional<std::chrono::system_clock::time_point> _last_activity;
   int32_t _staged_files = 0;    ///< changes added to the index; these block removal
   int32_t _unstaged_files = 0;  ///< edits and untracked files never added; removal drops them
   int32_t _own_commits = 0;     ///< commits no branch or remote except this worktree's own branch contains
   bool _locked = false;
   bool _inspected = false;
   std::string _inspect_error;
   std::string _removal_error;  ///< why the last removal failed; the row stays until it succeeds
   std::optional<uint64_t> _size_bytes;
   bool _selected = false;
   bool _busy = false;
};

/// \brief moves the last activity forward when the given moment is newer.
void noteActivity(Worktree& worktree, std::chrono::system_clock::time_point time);

/// \brief reports whether removing the worktree loses neither uncommitted files nor commits.
bool isSafeToRemove(const Worktree& worktree);

/// \brief reports whether nothing happened in the worktree for at least the given duration.
bool isInactiveFor(const Worktree& worktree, std::chrono::hours duration, std::chrono::system_clock::time_point now);

/// \brief describes in a few words what state the worktree is in and what removing it would lose.
std::string describeState(const Worktree& worktree);

/// \brief says in a few words how git knows about the folder.
const char* describeKind(WorktreeKind kind);

/// \brief finds the worktree at the path; nullptr when there is none.
const Worktree* findWorktree(const std::vector<Worktree>& worktrees, const std::filesystem::path& path);

/// \brief returns the display name of an agent.
const char* agentName(Agent agent);
