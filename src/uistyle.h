#pragma once

#include <string>

#include "imgui.h"

#include "worktree.h"

namespace UiStyle
{

constexpr ImVec4 cleanup_candidate_color{0.40f, 0.82f, 0.50f, 1.0f};  ///< old and safe: what bulk cleanup removes
constexpr ImVec4 safe_color{0.45f, 0.70f, 0.95f, 1.0f};               ///< safe, but still in use recently
constexpr ImVec4 unsafe_color{0.98f, 0.62f, 0.30f, 1.0f};             ///< removing loses work
constexpr ImVec4 error_color{0.95f, 0.40f, 0.40f, 1.0f};              ///< something failed
constexpr ImVec4 pending_color{0.55f, 0.57f, 0.62f, 1.0f};            ///< not checked yet or busy
constexpr ImVec4 repository_store_color{0.62f, 0.52f, 0.90f, 1.0f};
constexpr ImVec4 cache_color{0.90f, 0.80f, 0.40f, 1.0f};
constexpr ImVec4 muted_text_color{0.58f, 0.60f, 0.66f, 1.0f};
constexpr ImVec4 accent_color{0.26f, 0.52f, 0.96f, 1.0f};
constexpr ImVec4 primary_button_color{0.18f, 0.48f, 0.28f, 1.0f};
constexpr ImVec4 danger_button_color{0.66f, 0.21f, 0.21f, 1.0f};
constexpr ImVec4 window_color{0.105f, 0.11f, 0.125f, 1.0f};
constexpr ImVec4 sidebar_color{0.085f, 0.09f, 0.10f, 1.0f};
constexpr ImVec4 card_color{0.135f, 0.14f, 0.16f, 1.0f};

/// \brief glyphs of the Segoe MDL2 Assets font that ships with Windows 10 and 11.
namespace Icon
{
constexpr auto refresh = "";
constexpr auto remove = "";
constexpr auto search = "";
constexpr auto open_folder = "";
constexpr auto copy = "";
constexpr auto warning = "";
constexpr auto check = "";
constexpr auto close = "";
constexpr auto info = "";
constexpr auto worktrees = "";
constexpr auto space = "";
constexpr auto repositories = "";
constexpr auto caches = "";
constexpr auto log = "";
constexpr auto select_all = "";
constexpr auto select_none = "";
constexpr auto repair = "";
constexpr auto chevron_up = "";
constexpr auto chevron_down = "";
}  // namespace Icon

/// \brief loads the fonts and sizes the style for the given scale, the monitor's DPI scale times the user's zoom.
/// Call between frames; the renderer has to upload the font texture again afterwards.
void applyScale(float scale);

/// \brief a larger, semibold font for titles; the default font when it could not be loaded.
ImFont* headingFont();

/// \brief puts an icon in front of a label when the icon font is available; just the label otherwise.
std::string withIcon(const char* icon, const char* label);

/// \brief returns the icon alone, or the fallback text when the icon font is not available.
const char* iconOr(const char* icon, const char* fallback);

/// \brief picks the color that tells how safe a worktree is to remove.
ImVec4 worktreeColor(const Worktree& worktree, bool is_cleanup_candidate);

/// \brief says in a few words what the worktree's color means.
const char* worktreeVerdict(const Worktree& worktree, bool is_cleanup_candidate);

}  // namespace UiStyle
