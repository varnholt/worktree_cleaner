#pragma once

#include <filesystem>

namespace ShellActions
{

/// \brief opens the folder in the system's file manager.
void openInFileManager(const std::filesystem::path& folder);

}  // namespace ShellActions
