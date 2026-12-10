#pragma once

#include "agentsessions.h"
#include "worktree.h"

/// \brief asks git what a worktree holds: branch, uncommitted files, commits that exist only there, last commit.
/// Also decides which agent the worktree belongs to.
void inspectWorktree(Worktree& worktree, const AgentSessions& sessions);
