#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "agentsessions.h"
#include "cachecleaner.h"
#include "repository.h"
#include "repositorymaintenance.h"
#include "worktree.h"

/// \brief everything found on disk, kept up to date by background jobs.
/// Read and change the lists only while holding lock(); the jobs publish their results under the same lock.
class Inventory
{
public:
   /// \brief how far the running removals are; all zero when none run.
   struct RemovalProgress
   {
      int32_t _done = 0;
      int32_t _total = 0;
      uint64_t _freed_bytes = 0;
      uint64_t _total_bytes = 0;
      std::filesystem::path _current;
   };

   /// \brief how a log line reads at a glance.
   enum class LogSeverity
   {
      Info,
      Success,
      Error,
   };

   struct LogEntry
   {
      std::string _time;  ///< local time of day, such as 14:05:31
      std::string _text;
      LogSeverity _severity = LogSeverity::Info;
   };

   enum class Phase
   {
      Idle,
      Scanning,    ///< walking the drives
      Inspecting,  ///< asking git about each worktree
      Measuring,   ///< adding up folder sizes
   };

   /// \brief forgets the current lists and scans all fixed drives again in the background.
   void startScan();

   /// \brief removes worktrees in the background, one after another.
   void removeWorktrees(const std::vector<std::filesystem::path>& paths);

   /// \brief runs a housekeeping action in each repository in the background, then measures the repository again.
   void runRepositoryAction(const std::vector<std::filesystem::path>& repository_paths, RepositoryAction action);

   /// \brief runs one of a cache's actions in the background, then measures the cache again.
   void runCacheAction(const std::filesystem::path& cache_path, size_t action_index);

   Phase phase() const;
   uint64_t visitedDirectories() const;

   /// \brief reports whether removals or housekeeping actions are still running.
   bool hasRunningActions() const;

   std::unique_lock<std::mutex> lock();
   std::vector<Worktree>& worktrees();
   std::vector<Repository>& repositories();
   std::vector<CacheLocation>& caches();
   const std::vector<LogEntry>& log() const;
   void clearLog();  ///< call with the lock held
   const RemovalProgress& removalProgress() const;

private:
   void scan(std::stop_token stop_token);
   void inspectWorktrees(const AgentSessions& sessions, std::stop_token stop_token);
   void measureEverything(std::stop_token stop_token);
   void measureRepository(const std::filesystem::path& repository_path, std::stop_token stop_token);
   void measureCache(const std::filesystem::path& cache_path, std::stop_token stop_token);
   void appendLog(LogSeverity severity, const std::string& text);
   void finishRemovalStep(uint64_t freed_bytes);  ///< call with the lock held
   void startJob(std::function<void(std::stop_token)> job);

   Worktree* findWorktree(const std::filesystem::path& path);
   Repository* findRepository(const std::filesystem::path& path);
   CacheLocation* findCache(const std::filesystem::path& path);

   std::mutex _mutex;
   std::vector<Worktree> _worktrees;
   std::vector<Repository> _repositories;
   std::vector<CacheLocation> _caches;
   std::vector<LogEntry> _log;
   RemovalProgress _removal_progress;

   std::atomic<Phase> _phase = Phase::Idle;
   std::atomic<uint64_t> _visited_directories = 0;
   std::atomic<int32_t> _running_actions = 0;

   // declared last so the jobs are stopped and joined before the data they write to is destroyed
   std::vector<std::jthread> _jobs;
};
