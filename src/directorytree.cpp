#include "directorytree.h"

#include <windows.h>

#include <algorithm>
#include <format>

#include "pathutils.h"

namespace
{
bool isDotEntry(const wchar_t* name)
{
   return (std::wcscmp(name, L".") == 0) || (std::wcscmp(name, L"..") == 0);
}

uint64_t combine(DWORD high, DWORD low)
{
   return (static_cast<uint64_t>(high) << 32) | low;
}

std::string describeLastError()
{
   const auto error = GetLastError();
   wchar_t* buffer = nullptr;
   const auto flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
   FormatMessageW(flags, nullptr, error, 0, reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);
   const auto message = (buffer != nullptr) ? PathUtils::trim(PathUtils::toUtf8(std::wstring{buffer})) : std::format("error {}", error);
   LocalFree(buffer);
   return message;
}

std::vector<DirectoryEntry> listExtendedDirectory(const std::wstring& extended_directory)
{
   std::vector<DirectoryEntry> entries;
   WIN32_FIND_DATAW data{};
   const auto pattern = extended_directory + L"\\*";
   const auto handle = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
   if (handle == INVALID_HANDLE_VALUE)
   {
      return entries;
   }

   do
   {
      if (isDotEntry(data.cFileName))
      {
         continue;
      }

      DirectoryEntry entry;
      entry._name = data.cFileName;
      entry._is_directory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
      entry._is_link = (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
      entry._size_bytes = combine(data.nFileSizeHigh, data.nFileSizeLow);
      entry._write_ticks = combine(data.ftLastWriteTime.dwHighDateTime, data.ftLastWriteTime.dwLowDateTime);
      entries.push_back(std::move(entry));
   } while (FindNextFileW(handle, &data));

   FindClose(handle);
   return entries;
}

void clearReadOnly(const std::wstring& path)
{
   const auto attributes = GetFileAttributesW(path.c_str());
   if ((attributes != INVALID_FILE_ATTRIBUTES) && ((attributes & FILE_ATTRIBUTE_READONLY) != 0))
   {
      SetFileAttributesW(path.c_str(), attributes & ~FILE_ATTRIBUTE_READONLY);
   }
}

void removeTree(const std::wstring& extended_directory, std::string& first_error)
{
   const auto noteError = [&first_error](const std::wstring& path)
   {
      if (first_error.empty())
      {
         first_error = std::format("{}: {}", PathUtils::toUtf8(path.substr(4)), describeLastError());
      }
   };

   for (const auto& entry : listExtendedDirectory(extended_directory))
   {
      const auto path = extended_directory + L"\\" + entry._name;
      clearReadOnly(path);

      if (entry._is_directory && !entry._is_link)
      {
         removeTree(path, first_error);
         continue;
      }

      // a directory link is removed like an empty directory, which leaves its target alone
      const auto removed = entry._is_directory ? RemoveDirectoryW(path.c_str()) : DeleteFileW(path.c_str());
      if (!removed)
      {
         noteError(path);
      }
   }

   clearReadOnly(extended_directory);
   if (!RemoveDirectoryW(extended_directory.c_str()))
   {
      noteError(extended_directory);
   }
}
}  // namespace

std::vector<DirectoryEntry> listDirectory(const std::filesystem::path& directory)
{
   return listExtendedDirectory(PathUtils::toExtendedLengthPath(directory));
}

DirectoryContents measureDirectory(const std::filesystem::path& directory, std::stop_token stop_token)
{
   DirectoryContents contents;
   uint64_t newest_ticks = 0;
   std::vector<std::wstring> pending = {PathUtils::toExtendedLengthPath(directory)};

   while (!pending.empty() && !stop_token.stop_requested())
   {
      const auto current = std::move(pending.back());
      pending.pop_back();

      for (const auto& entry : listExtendedDirectory(current))
      {
         newest_ticks = std::max(newest_ticks, entry._write_ticks);
         if (entry._is_link)
         {
            continue;
         }

         if (entry._is_directory)
         {
            pending.push_back(current + L"\\" + entry._name);
            continue;
         }

         contents._size_bytes += entry._size_bytes;
      }
   }

   if (newest_ticks > 0)
   {
      contents._newest_write = PathUtils::fromFileTimeTicks(newest_ticks);
   }

   return contents;
}

std::expected<void, std::string> removeDirectoryTree(const std::filesystem::path& directory)
{
   const auto extended_directory = PathUtils::toExtendedLengthPath(directory);
   if (GetFileAttributesW(extended_directory.c_str()) == INVALID_FILE_ATTRIBUTES)
   {
      return {};
   }

   std::string first_error;
   removeTree(extended_directory, first_error);
   if (!first_error.empty())
   {
      return std::unexpected(first_error);
   }

   return {};
}
