#include "pathutils.h"

#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <fstream>
#include <sstream>

namespace
{
// offset between the Windows file time epoch (1601) and the Unix epoch (1970) in 100 ns ticks
constexpr uint64_t unix_epoch_in_file_time_ticks = 116444736000000000ULL;
using FileTimeTicks = std::chrono::duration<int64_t, std::ratio<1, 10'000'000>>;
}  // namespace

namespace PathUtils
{

std::string toUtf8(const std::wstring& text)
{
   if (text.empty())
   {
      return {};
   }

   const auto length = static_cast<int32_t>(text.size());
   const auto size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
   std::string result(static_cast<size_t>(size), '\0');
   WideCharToMultiByte(CP_UTF8, 0, text.data(), length, result.data(), size, nullptr, nullptr);
   return result;
}

std::string toUtf8(const std::filesystem::path& path)
{
   return toUtf8(path.native());
}

std::wstring toWide(const std::string& text)
{
   if (text.empty())
   {
      return {};
   }

   const auto length = static_cast<int32_t>(text.size());
   const auto size = MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0);
   std::wstring result(static_cast<size_t>(size), L'\0');
   MultiByteToWideChar(CP_UTF8, 0, text.data(), length, result.data(), size);
   return result;
}

std::wstring toComparableKey(const std::filesystem::path& path)
{
   auto key = path.lexically_normal().native();
   std::ranges::replace(key, L'/', L'\\');

   // keep the separator of a drive root such as "c:\"
   constexpr auto drive_root_length = 3u;
   while ((key.size() > drive_root_length) && (key.back() == L'\\'))
   {
      key.pop_back();
   }

   std::ranges::transform(key, key.begin(), [](wchar_t character) { return static_cast<wchar_t>(std::towlower(character)); });
   return key;
}

std::wstring toExtendedLengthPath(const std::filesystem::path& path)
{
   std::error_code error;
   auto text = std::filesystem::absolute(path, error).lexically_normal().native();
   std::ranges::replace(text, L'/', L'\\');

   if (text.starts_with(L"\\\\?\\"))
   {
      return text;
   }

   if (text.starts_with(L"\\\\"))
   {
      return L"\\\\?\\UNC\\" + text.substr(2);
   }

   return L"\\\\?\\" + text;
}

std::chrono::system_clock::time_point fromFileTimeTicks(uint64_t ticks)
{
   const auto since_unix_epoch = FileTimeTicks{static_cast<int64_t>(ticks - unix_epoch_in_file_time_ticks)};
   return std::chrono::system_clock::time_point{std::chrono::duration_cast<std::chrono::system_clock::duration>(since_unix_epoch)};
}

std::optional<std::chrono::system_clock::time_point> lastWriteTime(const std::filesystem::path& path)
{
   WIN32_FILE_ATTRIBUTE_DATA data{};
   if (!GetFileAttributesExW(toExtendedLengthPath(path).c_str(), GetFileExInfoStandard, &data))
   {
      return std::nullopt;
   }

   const auto ticks = (static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
   return fromFileTimeTicks(ticks);
}

bool exists(const std::filesystem::path& path)
{
   return GetFileAttributesW(toExtendedLengthPath(path).c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::string readTextFile(const std::filesystem::path& path)
{
   std::ifstream file(path, std::ios::binary);
   if (!file)
   {
      return {};
   }

   std::stringstream content;
   content << file.rdbuf();
   return content.str();
}

std::string trim(const std::string& text)
{
   constexpr auto whitespace = " \t\r\n";
   const auto first = text.find_first_not_of(whitespace);
   if (first == std::string::npos)
   {
      return {};
   }

   const auto last = text.find_last_not_of(whitespace);
   return text.substr(first, last - first + 1);
}

}  // namespace PathUtils
