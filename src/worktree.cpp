#include "worktree.h"

#include <algorithm>
#include <format>

void noteActivity(Worktree& worktree, std::chrono::system_clock::time_point time)
{
   if (!worktree._last_activity.has_value() || (time > *worktree._last_activity))
   {
      worktree._last_activity = time;
   }
}

bool isSafeToRemove(const Worktree& worktree)
{
   if (!worktree._inspected || worktree._busy)
   {
      return false;
   }

   switch (worktree._kind)
   {
      case WorktreeKind::MissingFolder:
      case WorktreeKind::Orphaned:
      case WorktreeKind::DisposableFolder:
         return true;
      case WorktreeKind::UnknownFolder:
         return false;
      case WorktreeKind::Linked:
         break;
   }

   return worktree._inspect_error.empty() && (worktree._staged_files == 0) && (worktree._own_commits == 0) && !worktree._locked;
}

bool isInactiveFor(const Worktree& worktree, std::chrono::hours duration, std::chrono::system_clock::time_point now)
{
   if (worktree._kind == WorktreeKind::MissingFolder)
   {
      return true;
   }

   return worktree._last_activity.has_value() && ((now - *worktree._last_activity) >= duration);
}

std::string describeState(const Worktree& worktree)
{
   if (worktree._busy)
   {
      return "working...";
   }

   if (!worktree._inspected)
   {
      return "checking...";
   }

   if (!worktree._removal_error.empty())
   {
      return "removal failed: " + worktree._removal_error;
   }

   switch (worktree._kind)
   {
      case WorktreeKind::MissingFolder:
         return "folder gone, record left";
      case WorktreeKind::Orphaned:
         return "orphaned folder";
      case WorktreeKind::DisposableFolder:
         return "leftover build output or empty folder";
      case WorktreeKind::UnknownFolder:
         return "leftover folder, check by hand";
      case WorktreeKind::Linked:
         break;
   }

   if (!worktree._inspect_error.empty())
   {
      return "git error: " + worktree._inspect_error;
   }

   std::string state;
   const auto append = [&state](const std::string& part) { state += state.empty() ? part : ", " + part; };
   if (worktree._staged_files > 0)
   {
      append(std::format("{} staged file(s)", worktree._staged_files));
   }

   if (worktree._own_commits > 0)
   {
      append(std::format("{} commit(s) only here", worktree._own_commits));
   }

   if (worktree._locked)
   {
      append("locked");
   }

   if (state.empty())
   {
      state = "clean";
   }

   if (worktree._unstaged_files > 0)
   {
      state += std::format(" ({} unstaged or untracked file(s), not kept)", worktree._unstaged_files);
   }

   return state;
}

const char* describeKind(WorktreeKind kind)
{
   switch (kind)
   {
      case WorktreeKind::Linked:
         return "worktree registered with its repository";
      case WorktreeKind::MissingFolder:
         return "repository record whose folder is gone";
      case WorktreeKind::Orphaned:
         return "worktree folder no repository tracks";
      case WorktreeKind::DisposableFolder:
         return "build output or empty folder next to worktrees";
      case WorktreeKind::UnknownFolder:
         break;
   }

   return "other folder next to worktrees";
}

const Worktree* findWorktree(const std::vector<Worktree>& worktrees, const std::filesystem::path& path)
{
   const auto found = std::ranges::find(worktrees, path, &Worktree::_path);
   return (found != worktrees.end()) ? &*found : nullptr;
}

const char* agentName(Agent agent)
{
   switch (agent)
   {
      case Agent::Claude:
         return "Claude";
      case Agent::Codex:
         return "Codex";
      case Agent::Other:
         break;
   }

   return "other";
}
