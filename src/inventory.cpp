#include "inventory.h"

#include <algorithm>
#include <format>

#include "agentsessions.h"
#include "directorytree.h"
#include "diskscanner.h"
#include "pathutils.h"
#include "worktreeinspector.h"
#include "worktreeremover.h"

namespace
{
// git and folder walks mostly wait for the disk, so a few more workers than cores keep it busy
constexpr auto inspection_workers = 8u;
constexpr auto measurement_workers = 4u;

void runInParallel(size_t count, size_t workers, std::stop_token stop_token, const std::function<void(size_t)>& work)
{
   std::atomic<size_t> next_index = 0;
   std::vector<std::jthread> threads;
   for (auto worker = 0u; worker < std::min(workers, count); ++worker)
   {
      threads.emplace_back(
         [&]()
         {
            for (auto index = next_index++; (index < count) && !stop_token.stop_requested(); index = next_index++)
            {
               work(index);
            }
         }
      );
   }
   // the threads join when they go out of scope
}

bool isSamePath(const std::filesystem::path& a, const std::filesystem::path& b)
{
   return PathUtils::toComparableKey(a) == PathUtils::toComparableKey(b);
}
}  // namespace

void Inventory::startScan()
{
   if (_phase != Phase::Idle)
   {
      return;
   }

   _phase = Phase::Scanning;
   startJob([this](std::stop_token stop_token) { scan(stop_token); });
}

void Inventory::removeWorktrees(const std::vector<std::filesystem::path>& paths)
{
   std::vector<Worktree> to_remove;
   {
      auto guard = lock();
      for (const auto& path : paths)
      {
         if (auto* worktree = findWorktree(path); (worktree != nullptr) && !worktree->_busy)
         {
            worktree->_busy = true;
            worktree->_selected = false;
            to_remove.push_back(*worktree);
            ++_removal_progress._total;
            _removal_progress._total_bytes += worktree->_size_bytes.value_or(0);
         }
      }
   }

   ++_running_actions;
   startJob(
      [this, to_remove](std::stop_token stop_token)
      {
         for (const auto& worktree : to_remove)
         {
            if (stop_token.stop_requested())
            {
               break;
            }

            {
               auto guard = lock();
               _removal_progress._current = worktree._path;
            }

            const auto result = removeWorktree(worktree);
            {
               auto guard = lock();
               finishRemovalStep(result._removed ? worktree._size_bytes.value_or(0) : 0);
               if (result._removed)
               {
                  std::erase_if(_worktrees, [&worktree](const Worktree& known) { return isSamePath(known._path, worktree._path); });
               }
               else if (auto* known = findWorktree(worktree._path))
               {
                  known->_busy = false;
                  known->_removal_error = result._message;
               }
            }
            appendLog(result._removed ? LogSeverity::Success : LogSeverity::Error, result._message);
         }
         --_running_actions;
      }
   );
}

void Inventory::runRepositoryAction(const std::vector<std::filesystem::path>& repository_paths, RepositoryAction action)
{
   std::vector<std::filesystem::path> to_process;
   {
      auto guard = lock();
      for (const auto& path : repository_paths)
      {
         if (auto* repository = findRepository(path); (repository != nullptr) && !repository->_busy)
         {
            repository->_busy = true;
            to_process.push_back(path);
         }
      }
   }

   ++_running_actions;
   startJob(
      [this, to_process, action](std::stop_token stop_token)
      {
         for (const auto& path : to_process)
         {
            if (stop_token.stop_requested())
            {
               break;
            }

            const auto result = ::runRepositoryAction(path, action);
            const auto summary = result.succeeded() ? std::string{"done"} : "failed: " + result.message();
            measureRepository(path, stop_token);
            {
               auto guard = lock();
               if (auto* repository = findRepository(path))
               {
                  repository->_busy = false;
                  repository->_last_result = std::format("{}: {}", repositoryActionName(action), summary);
                  repository->_last_failed = !result.succeeded();
               }
            }
            appendLog(
               result.succeeded() ? LogSeverity::Success : LogSeverity::Error,
               std::format("{}: {} {}", PathUtils::toUtf8(path), repositoryActionName(action), summary)
            );
         }
         --_running_actions;
      }
   );
}

void Inventory::runCacheAction(const std::filesystem::path& cache_path, size_t action_index)
{
   CacheAction action;
   {
      auto guard = lock();
      auto* cache = findCache(cache_path);
      if ((cache == nullptr) || cache->_busy || (action_index >= cache->_actions.size()))
      {
         return;
      }

      cache->_busy = true;
      action = cache->_actions[action_index];
   }

   ++_running_actions;
   startJob(
      [this, cache_path, action](std::stop_token stop_token)
      {
         const auto result = runShellCommand(action._command);
         const auto summary = result.succeeded() ? std::string{"done"} : "failed: " + result.message();
         measureCache(cache_path, stop_token);
         {
            auto guard = lock();
            if (auto* cache = findCache(cache_path))
            {
               cache->_busy = false;
               cache->_last_result = std::format("{}: {}", action._label, summary);
               cache->_last_failed = !result.succeeded();
            }
         }
         appendLog(
            result.succeeded() ? LogSeverity::Success : LogSeverity::Error,
            std::format("cache {}: {} {}", PathUtils::toUtf8(cache_path), action._label, summary)
         );
         --_running_actions;
      }
   );
}

Inventory::Phase Inventory::phase() const
{
   return _phase;
}

uint64_t Inventory::visitedDirectories() const
{
   return _visited_directories;
}

bool Inventory::hasRunningActions() const
{
   return _running_actions > 0;
}

std::unique_lock<std::mutex> Inventory::lock()
{
   return std::unique_lock{_mutex};
}

std::vector<Worktree>& Inventory::worktrees()
{
   return _worktrees;
}

std::vector<Repository>& Inventory::repositories()
{
   return _repositories;
}

std::vector<CacheLocation>& Inventory::caches()
{
   return _caches;
}

const std::vector<Inventory::LogEntry>& Inventory::log() const
{
   return _log;
}

void Inventory::clearLog()
{
   _log.clear();
}

const Inventory::RemovalProgress& Inventory::removalProgress() const
{
   return _removal_progress;
}

void Inventory::finishRemovalStep(uint64_t freed_bytes)
{
   ++_removal_progress._done;
   _removal_progress._freed_bytes += freed_bytes;
   _removal_progress._current.clear();

   // keep the totals while any removal job still runs, so a second batch adds to the same bar
   if (_removal_progress._done >= _removal_progress._total)
   {
      _removal_progress = {};
   }
}

void Inventory::scan(std::stop_token stop_token)
{
   _visited_directories = 0;
   const auto started = std::chrono::steady_clock::now();

   // reading the agents' session logs takes a while too, so it runs alongside the drive scan
   AgentSessions sessions;
   std::jthread session_reader([&sessions, stop_token]() { sessions.load(stop_token); });

   DiskScanner scanner;
   auto result = scanner.scan(fixedDriveRoots(), stop_token, _visited_directories);
   auto caches = locateCaches();
   for (const auto& store : result._pre_commit_stores)
   {
      caches.push_back(describePreCommitStore(store));
   }
   {
      auto guard = lock();
      _worktrees = std::move(result._worktrees);
      _repositories = std::move(result._repositories);
      _caches = std::move(caches);
   }

   const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
   appendLog(LogSeverity::Info, std::format("scanned {} folders in {:.1f} s", _visited_directories.load(), seconds));

   session_reader.join();
   _phase = Phase::Inspecting;
   inspectWorktrees(sessions, stop_token);

   _phase = Phase::Measuring;
   measureEverything(stop_token);

   _phase = Phase::Idle;
}

void Inventory::inspectWorktrees(const AgentSessions& sessions, std::stop_token stop_token)
{
   std::vector<Worktree> pending;
   {
      auto guard = lock();
      pending = _worktrees;
   }

   runInParallel(
      pending.size(),
      inspection_workers,
      stop_token,
      [&](size_t index)
      {
         auto inspected = pending[index];
         inspectWorktree(inspected, sessions);

         auto guard = lock();
         if (auto* known = findWorktree(inspected._path); (known != nullptr) && !known->_busy)
         {
            const auto selected = known->_selected;
            *known = std::move(inspected);
            known->_selected = selected;
         }
      }
   );
}

void Inventory::measureEverything(std::stop_token stop_token)
{
   std::vector<std::function<void()>> measurements;
   {
      auto guard = lock();
      for (const auto& worktree : _worktrees)
      {
         if (worktree._kind == WorktreeKind::MissingFolder)
         {
            continue;
         }

         measurements.emplace_back(
            [this, path = worktree._path, stop_token]()
            {
               const auto contents = measureDirectory(path, stop_token);

               // an empty folder has no files to date it, so its own write time counts
               const auto newest_write = contents._newest_write.has_value() ? contents._newest_write : PathUtils::lastWriteTime(path);
               auto guard = lock();
               if (auto* known = findWorktree(path))
               {
                  known->_size_bytes = contents._size_bytes;
                  if (newest_write.has_value())
                  {
                     noteActivity(*known, *newest_write);
                  }
               }
            }
         );
      }

      for (const auto& repository : _repositories)
      {
         measurements.emplace_back([this, path = repository._path, stop_token]() { measureRepository(path, stop_token); });
      }

      for (const auto& cache : _caches)
      {
         measurements.emplace_back([this, path = cache._path, stop_token]() { measureCache(path, stop_token); });
      }
   }

   runInParallel(measurements.size(), measurement_workers, stop_token, [&measurements](size_t index) { measurements[index](); });
}

void Inventory::measureRepository(const std::filesystem::path& repository_path, std::stop_token stop_token)
{
   std::filesystem::path git_directory;
   {
      auto guard = lock();
      if (const auto* repository = findRepository(repository_path))
      {
         git_directory = repository->_git_directory;
      }
   }

   if (git_directory.empty())
   {
      return;
   }

   const auto store = measureDirectory(git_directory, stop_token);
   const auto lfs = measureDirectory(git_directory / "lfs", stop_token);

   auto guard = lock();
   if (auto* repository = findRepository(repository_path))
   {
      repository->_store_size_bytes = store._size_bytes;
      repository->_lfs_size_bytes = lfs._size_bytes;
   }
}

void Inventory::measureCache(const std::filesystem::path& cache_path, std::stop_token stop_token)
{
   const auto contents = measureDirectory(cache_path, stop_token);
   auto guard = lock();
   if (auto* cache = findCache(cache_path))
   {
      cache->_size_bytes = contents._size_bytes;
   }
}

void Inventory::appendLog(LogSeverity severity, const std::string& text)
{
   const auto now = std::chrono::current_zone()->to_local(std::chrono::system_clock::now());
   auto guard = lock();
   _log.push_back({std::format("{:%H:%M:%S}", std::chrono::floor<std::chrono::seconds>(now)), text, severity});
}

void Inventory::startJob(std::function<void(std::stop_token)> job)
{
   _jobs.emplace_back(std::move(job));
}

Worktree* Inventory::findWorktree(const std::filesystem::path& path)
{
   const auto found = std::ranges::find_if(_worktrees, [&path](const Worktree& worktree) { return isSamePath(worktree._path, path); });
   return (found != _worktrees.end()) ? &*found : nullptr;
}

Repository* Inventory::findRepository(const std::filesystem::path& path)
{
   const auto found =
      std::ranges::find_if(_repositories, [&path](const Repository& repository) { return isSamePath(repository._path, path); });
   return (found != _repositories.end()) ? &*found : nullptr;
}

CacheLocation* Inventory::findCache(const std::filesystem::path& path)
{
   const auto found = std::ranges::find_if(_caches, [&path](const CacheLocation& cache) { return isSamePath(cache._path, path); });
   return (found != _caches.end()) ? &*found : nullptr;
}
