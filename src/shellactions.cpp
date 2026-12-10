#include "shellactions.h"

#include <windows.h>

#include <shellapi.h>

namespace ShellActions
{

void openInFileManager(const std::filesystem::path& folder)
{
   ShellExecuteW(nullptr, L"explore", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

}  // namespace ShellActions
