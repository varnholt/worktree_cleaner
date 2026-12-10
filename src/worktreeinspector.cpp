#include "worktreeinspector.h"

#include <charconv>
#include <sstream>

#include "pathutils.h"
#include "processrunner.h"

namespace
{
constexpr auto unit_separator = '\x1f';

int32_t parseCount(const std::string& text)
{
   const auto trimmed = PathUtils::trim(text);
   int32_t value = 0;
   std::from_chars(trimmed.data(), trimmed.data() + trimmed.size(), value);
   return value;
}

// first line of "git status --branch": "## main...origin/main [ahead 1]", "## HEAD (no branch)", "## No commits yet on main"
std::string parseBranch(const std::string& status_line)
{
   constexpr std::string_view prefix = "## ";
   constexpr std::string_view no_commits = "No commits yet on ";
   if (!status_line.starts_with(prefix))
   {
      return {};
   }

   auto branch = status_line.substr(prefix.size());
   if (branch.starts_with(no_commits))
   {
      return branch.substr(no_commits.size());
   }

   if (branch.starts_with("HEAD (no branch)"))
   {
      return {};
   }

   return branch.substr(0, std::min(branch.find("..."), branch.find(' ')));
}

bool startsWithAny(const std::string& text, std::initializer_list<std::string_view> prefixes)
{
   for (const auto prefix : prefixes)
   {
      if (text.starts_with(prefix))
      {
         return true;
      }
   }
   return false;
}

Agent detectAgent(const Worktree& worktree, const AgentSessions& sessions)
{
   const auto key = PathUtils::toComparableKey(worktree._path);
   if ((key.find(L"\\.claude\\worktrees\\") != std::wstring::npos) || startsWithAny(worktree._branch, {"claude/", "worktree-"}))
   {
      return Agent::Claude;
   }

   if ((key.find(L"\\.codex\\worktrees\\") != std::wstring::npos) || startsWithAny(worktree._branch, {"codex/"}))
   {
      return Agent::Codex;
   }

   if (sessions.wasUsedByClaude(worktree._path))
   {
      return Agent::Claude;
   }

   if (sessions.wasUsedByCodex(worktree._path))
   {
      return Agent::Codex;
   }

   return Agent::Other;
}

void readStatus(Worktree& worktree)
{
   const auto status = runGit(worktree._path, {L"status", L"--porcelain=v1", L"--branch", L"--untracked-files=normal"});
   if (!status.succeeded())
   {
      // the folder's .git link points at a repository store that is gone, so no git history is left to lose
      if (status.message().find("not a git repository") != std::string::npos)
      {
         worktree._kind = WorktreeKind::Orphaned;
         return;
      }

      worktree._inspect_error = status.message();
      return;
   }

   std::istringstream lines(status._output);
   std::string line;
   std::getline(lines, line);
   worktree._branch = parseBranch(line);

   // each line is "XY path": X is the staged state, Y the unstaged one, "??" an untracked file
   worktree._staged_files = 0;
   worktree._unstaged_files = 0;
   constexpr auto status_columns = 2u;
   while (std::getline(lines, line))
   {
      if (line.size() < status_columns)
      {
         continue;
      }

      const auto staged = (line[0] != ' ') && (line[0] != '?');
      ++(staged ? worktree._staged_files : worktree._unstaged_files);
   }
}

void readLastCommit(Worktree& worktree)
{
   const auto log = runGit(worktree._path, {L"log", L"-1", L"--format=%ct%x1f%s"});
   if (!log.succeeded())
   {
      return;
   }

   const auto separator = log._output.find(unit_separator);
   const auto seconds = parseCount(log._output.substr(0, separator));
   if (seconds > 0)
   {
      noteActivity(worktree, std::chrono::system_clock::time_point{std::chrono::seconds{seconds}});
   }

   if (separator != std::string::npos)
   {
      worktree._last_commit_subject = PathUtils::trim(log._output.substr(separator + 1));
   }
}

// commits reachable from HEAD but from no other branch and no remote: removing the worktree and its branch loses exactly these
void countOwnCommits(Worktree& worktree)
{
   std::vector<std::wstring> arguments = {L"rev-list", L"--count", L"HEAD", L"--not"};
   if (!worktree._branch.empty())
   {
      arguments.push_back(L"--exclude=" + PathUtils::toWide(worktree._branch));
   }
   arguments.push_back(L"--branches");
   arguments.push_back(L"--remotes");

   const auto count = runGit(worktree._path, arguments);
   worktree._own_commits = count.succeeded() ? parseCount(count._output) : 0;
}

// the index changes on every git add and checkout, HEAD's log on every commit, checkout and reset
void readAdminActivity(Worktree& worktree)
{
   for (const auto* file : {"index", "HEAD", "logs/HEAD"})
   {
      if (const auto time = PathUtils::lastWriteTime(worktree._admin_directory / file))
      {
         noteActivity(worktree, *time);
      }
   }
}
}  // namespace

void inspectWorktree(Worktree& worktree, const AgentSessions& sessions)
{
   if (worktree._kind == WorktreeKind::Linked)
   {
      readStatus(worktree);
      if (worktree._inspect_error.empty())
      {
         readLastCommit(worktree);
         countOwnCommits(worktree);
      }
      readAdminActivity(worktree);
   }

   worktree._agent = detectAgent(worktree, sessions);
   worktree._inspected = true;
}
