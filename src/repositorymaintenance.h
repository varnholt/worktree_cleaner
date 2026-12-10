#pragma once

#include <filesystem>

#include "processrunner.h"

/// \brief housekeeping that shrinks a repository's .git folder without losing anything reachable.
enum class RepositoryAction
{
   CollectGarbage,  ///< git gc: packs objects, drops unreachable ones older than two weeks, prunes worktree records
   PruneLfs,        ///< git lfs prune: drops LFS files no recent or unpushed commit needs
};

/// \brief returns the button label of an action.
const char* repositoryActionName(RepositoryAction action);

/// \brief runs a housekeeping action in a repository.
ProcessResult runRepositoryAction(const std::filesystem::path& repository_path, RepositoryAction action);
