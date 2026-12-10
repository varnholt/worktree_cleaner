#pragma once

#include <filesystem>
#include <stop_token>
#include <string>
#include <vector>

/// \brief knows which folders Claude Code and Codex worked with, read from their local session logs.
/// A folder counts when a session ran in it or a session log mentions its path, for example in the
/// "git worktree add" command that created it.
class AgentSessions
{
public:
   /// \brief reads ~/.claude/projects and the session logs in ~/.codex.
   void load(std::stop_token stop_token);

   /// \brief reports whether a Claude Code session ran in the folder or mentioned it.
   bool wasUsedByClaude(const std::filesystem::path& directory) const;

   /// \brief reports whether a Codex session ran in the folder or mentioned it.
   bool wasUsedByCodex(const std::filesystem::path& directory) const;

private:
   /// \brief every absolute path mentioned in an agent's logs, lowercase with backslashes, sorted.
   using MentionedPaths = std::vector<std::string>;

   static MentionedPaths collectMentionedPaths(const std::vector<std::filesystem::path>& log_folders, std::stop_token stop_token);
   static bool isMentioned(const MentionedPaths& mentioned_paths, const std::filesystem::path& directory);

   MentionedPaths _claude_paths;
   MentionedPaths _codex_paths;
};
