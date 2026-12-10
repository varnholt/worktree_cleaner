#include "worktreeremover.h"

#include <format>

#include "directorytree.h"
#include "pathutils.h"
#include "processrunner.h"

namespace
{
std::string displayPath(const Worktree& worktree)
{
   return PathUtils::toUtf8(worktree._path);
}

RemovalResult pruneRecord(const Worktree& worktree)
{
   const auto prune = runGit(worktree._repository_path, {L"worktree", L"prune"});
   if (!prune.succeeded() || PathUtils::exists(worktree._admin_directory))
   {
      return {false, std::format("{}: record could not be pruned: {}", displayPath(worktree), prune.message())};
   }

   return {true, std::format("{}: stale record pruned", displayPath(worktree))};
}

RemovalResult removeFolder(const Worktree& worktree)
{
   const auto removed = removeDirectoryTree(worktree._path);
   if (!removed)
   {
      return {false, std::format("{}: {}", displayPath(worktree), removed.error())};
   }

   return {true, std::format("{}: folder deleted", displayPath(worktree))};
}

// Codex keeps each worktree in its own ~/.codex/worktrees/<id> folder, which is empty once the worktree is gone
void removeEmptyCodexContainer(const Worktree& worktree)
{
   const auto container = worktree._path.parent_path();
   if (PathUtils::toComparableKey(container.parent_path()).ends_with(L"\\.codex\\worktrees") && listDirectory(container).empty())
   {
      std::error_code error;
      std::filesystem::remove(container, error);
   }
}

std::string removeBranch(const Worktree& worktree)
{
   if (worktree._branch.empty() || (worktree._agent == Agent::Other))
   {
      return {};
   }

   if (worktree._own_commits > 0)
   {
      return std::format(", branch {} kept ({} commit(s) only there)", worktree._branch, worktree._own_commits);
   }

   // -D: every commit of the branch is also on another branch or a remote, so nothing is lost
   const auto deleted = runGit(worktree._repository_path, {L"branch", L"-D", PathUtils::toWide(worktree._branch)});
   if (!deleted.succeeded())
   {
      return std::format(", branch {} kept: {}", worktree._branch, deleted.message());
   }

   return std::format(", branch {} deleted", worktree._branch);
}

RemovalResult removeLinkedWorktree(const Worktree& worktree)
{
   // two --force flags also remove locked worktrees and worktrees with changes; the user saw both before confirming
   const auto removal = runGit(worktree._repository_path, {L"worktree", L"remove", L"--force", L"--force", worktree._path.native()});

   // git gives up on paths beyond MAX_PATH and on read-only files; finish the job and let git drop its record
   if (!removal.succeeded() || PathUtils::exists(worktree._path))
   {
      const auto removed = removeDirectoryTree(worktree._path);
      if (!removed)
      {
         return {false, std::format("{}: {}", displayPath(worktree), removed.error())};
      }
      runGit(worktree._repository_path, {L"worktree", L"prune"});
   }

   removeEmptyCodexContainer(worktree);
   return {true, std::format("{}: removed{}", displayPath(worktree), removeBranch(worktree))};
}
}  // namespace

RemovalResult removeWorktree(const Worktree& worktree)
{
   switch (worktree._kind)
   {
      case WorktreeKind::MissingFolder:
         return pruneRecord(worktree);
      case WorktreeKind::Orphaned:
      case WorktreeKind::DisposableFolder:
      case WorktreeKind::UnknownFolder:
         return removeFolder(worktree);
      case WorktreeKind::Linked:
         break;
   }

   return removeLinkedWorktree(worktree);
}
