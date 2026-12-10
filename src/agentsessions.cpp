#include "agentsessions.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <unordered_set>

#include "pathutils.h"

namespace
{
constexpr auto longest_path_characters = 1024u;

std::filesystem::path homeDirectory()
{
   wchar_t profile[MAX_PATH] = {};
   const auto length = GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH);
   return ((length > 0) && (length < MAX_PATH)) ? std::filesystem::path{profile} : std::filesystem::path{};
}

std::string readFile(const std::filesystem::path& file)
{
   std::ifstream stream(file, std::ios::binary | std::ios::ate);
   if (!stream)
   {
      return {};
   }

   std::string content(static_cast<size_t>(stream.tellg()), '\0');
   stream.seekg(0);
   stream.read(content.data(), static_cast<std::streamsize>(content.size()));
   return content;
}

bool isSeparator(char character)
{
   return (character == '\\') || (character == '/');
}

// characters that end a path inside a JSON log line: quotes, whitespace and the punctuation that surrounds paths in commands
bool endsPath(char character)
{
   constexpr std::string_view terminators = "\"'`<>|,;*?()[]{}\r\n\t ";
   return terminators.find(character) != std::string_view::npos;
}

// a drive path starts with a letter that is not part of a word, a colon and a separator, e.g. D:\\worktrees or D:/worktrees
bool startsDrivePath(const std::string& text, size_t index)
{
   return (index + 2 < text.size()) && std::isalpha(static_cast<unsigned char>(text[index])) && (text[index + 1] == ':') &&
          isSeparator(text[index + 2]) && ((index == 0) || !std::isalnum(static_cast<unsigned char>(text[index - 1])));
}

// reads a path at the index, lowercases it and collapses JSON-escaped and forward separators to single backslashes
std::string readNormalizedPath(const std::string& text, size_t index)
{
   std::string path;
   for (; (index < text.size()) && (path.size() < longest_path_characters) && !endsPath(text[index]); ++index)
   {
      const auto character = text[index];
      if (isSeparator(character))
      {
         if (path.empty() || (path.back() != '\\'))
         {
            path.push_back('\\');
         }
         continue;
      }

      path.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
   }
   return path;
}

void collectPathsFromLog(const std::string& log, std::unordered_set<std::string>& paths)
{
   for (auto index = log.find(':'); index != std::string::npos; index = log.find(':', index + 1))
   {
      if ((index > 0) && startsDrivePath(log, index - 1))
      {
         paths.insert(readNormalizedPath(log, index - 1));
      }
   }
}

std::string toLowerUtf8Key(const std::filesystem::path& directory)
{
   auto key = PathUtils::toUtf8(PathUtils::toComparableKey(directory));
   std::ranges::transform(key, key.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
   return key;
}
}  // namespace

void AgentSessions::load(std::stop_token stop_token)
{
   const auto home = homeDirectory();
   if (home.empty())
   {
      return;
   }

   _claude_paths = collectMentionedPaths({home / ".claude" / "projects"}, stop_token);
   _codex_paths = collectMentionedPaths({home / ".codex" / "sessions", home / ".codex" / "archived_sessions"}, stop_token);
}

bool AgentSessions::wasUsedByClaude(const std::filesystem::path& directory) const
{
   return isMentioned(_claude_paths, directory);
}

bool AgentSessions::wasUsedByCodex(const std::filesystem::path& directory) const
{
   return isMentioned(_codex_paths, directory);
}

AgentSessions::MentionedPaths
AgentSessions::collectMentionedPaths(const std::vector<std::filesystem::path>& log_folders, std::stop_token stop_token)
{
   std::unordered_set<std::string> paths;
   for (const auto& folder : log_folders)
   {
      std::error_code error;
      const auto options = std::filesystem::directory_options::skip_permission_denied;
      for (auto it = std::filesystem::recursive_directory_iterator(folder, options, error);
           (it != std::filesystem::recursive_directory_iterator()) && !stop_token.stop_requested();
           it.increment(error))
      {
         if (!error && (it->path().extension() == ".jsonl"))
         {
            collectPathsFromLog(readFile(it->path()), paths);
         }
      }
   }

   MentionedPaths sorted(paths.begin(), paths.end());
   std::ranges::sort(sorted);
   return sorted;
}

// the folder counts when a log names it or anything inside it
bool AgentSessions::isMentioned(const MentionedPaths& mentioned_paths, const std::filesystem::path& directory)
{
   const auto key = toLowerUtf8Key(directory);
   if (std::ranges::binary_search(mentioned_paths, key))
   {
      return true;
   }

   // searching for "<key>\" skips siblings such as "<key>-copy", which sort between the folder and its contents
   const auto inside = key + "\\";
   const auto candidate = std::ranges::lower_bound(mentioned_paths, inside);
   return (candidate != mentioned_paths.end()) && candidate->starts_with(inside);
}
