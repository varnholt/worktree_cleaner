#include "cachecleaner.h"

#include <sstream>

#include "pathutils.h"
#include "processrunner.h"

namespace
{
struct CacheDefinition
{
   std::string _name;
   std::wstring _locate_command;  ///< prints the cache folder
   std::vector<CacheAction> _actions;
};

std::vector<CacheDefinition> cacheDefinitions()
{
   return {
      {"uv",
       L"uv cache dir",
       {{"Prune unused", L"uv cache prune", "removes entries no installed environment uses"},
        {"Clear all", L"uv cache clean", "removes everything; uv downloads again on demand"}}},
      {"pip", L"pip cache dir", {{"Clear all", L"pip cache purge", "removes all cached wheels"}}},
      {"npm",
       L"npm config get cache",
       {{"Verify", L"npm cache verify", "drops unneeded and corrupt data"},
        {"Clear all", L"npm cache clean --force", "removes everything; npm downloads again on demand"}}},
   };
}

std::string firstLine(const std::string& text)
{
   std::istringstream lines(text);
   std::string line;
   std::getline(lines, line);
   return PathUtils::trim(line);
}
}  // namespace

std::vector<CacheLocation> locateCaches()
{
   std::vector<CacheLocation> caches;
   for (auto& definition : cacheDefinitions())
   {
      const auto located = runShellCommand(definition._locate_command);
      const auto path = firstLine(located._output);
      if (!located.succeeded() || path.empty() || !PathUtils::exists(PathUtils::toWide(path)))
      {
         continue;
      }

      CacheLocation cache;
      cache._name = std::move(definition._name);
      cache._path = PathUtils::toWide(path);
      cache._actions = std::move(definition._actions);
      caches.push_back(std::move(cache));
   }

   return caches;
}

CacheLocation describePreCommitStore(const std::filesystem::path& store)
{
   CacheLocation cache;
   cache._name = "pre-commit";
   cache._path = store;
   cache._actions = {
      {"Clear all", L"rmdir /s /q \"" + store.native() + L"\"", "removes the hook clones; pre-commit fetches them again on its next run"}
   };
   return cache;
}
