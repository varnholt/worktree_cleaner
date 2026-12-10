#include "repositorymaintenance.h"

const char* repositoryActionName(RepositoryAction action)
{
   switch (action)
   {
      case RepositoryAction::CollectGarbage:
         return "git gc";
      case RepositoryAction::PruneLfs:
         return "lfs prune";
   }

   return "";
}

ProcessResult runRepositoryAction(const std::filesystem::path& repository_path, RepositoryAction action)
{
   switch (action)
   {
      case RepositoryAction::CollectGarbage:
         return runGit(repository_path, {L"gc", L"--quiet"});
      case RepositoryAction::PruneLfs:
         return runGit(repository_path, {L"lfs", L"prune"});
   }

   return {};
}
