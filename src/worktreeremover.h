#pragma once

#include <string>

#include "worktree.h"

/// \brief what happened when removing one worktree.
struct RemovalResult
{
   bool _removed = false;
   std::string _message;
};

/// \brief removes a worktree folder and the repository's record of it.
/// The worktree's branch is deleted too when it is a Claude or Codex worktree and holds no commits of its own;
/// a branch with own commits stays, so those commits remain reachable.
RemovalResult removeWorktree(const Worktree& worktree);
