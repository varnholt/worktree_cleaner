#pragma once

/// \brief the program's name, set once in CMakeLists.txt.
namespace ApplicationInfo
{

constexpr auto display_name = APPLICATION_DISPLAY_NAME;           ///< shown to people, such as "Worktree Cleaner"
constexpr auto identifier = L"" APPLICATION_IDENTIFIER;           ///< for folders and system names, without spaces
constexpr auto wide_display_name = L"" APPLICATION_DISPLAY_NAME;  ///< the display name for Windows calls

}  // namespace ApplicationInfo
