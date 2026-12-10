#pragma once

#include <chrono>
#include <cstdint>

#include "worktree.h"

/// \brief what counts as old enough to clean up, shared by all panels.
struct CleanupSettings
{
   int32_t _inactive_days = 7;
   bool _include_other_worktrees = false;  ///< also offer worktrees no Claude or Codex session is known for

   bool operator==(const CleanupSettings&) const = default;

   std::chrono::hours inactiveDuration() const
   {
      return std::chrono::days{_inactive_days};
   }

   bool isShown(const Worktree& worktree) const
   {
      return _include_other_worktrees || (worktree._agent != Agent::Other);
   }

   /// \brief reports whether bulk cleanup may pick the worktree: shown, safe and inactive long enough.
   bool isCleanupCandidate(const Worktree& worktree, std::chrono::system_clock::time_point now) const
   {
      return isShown(worktree) && isSafeToRemove(worktree) && isInactiveFor(worktree, inactiveDuration(), now);
   }
};
