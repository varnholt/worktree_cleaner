#pragma once

#include <algorithm>
#include <cstdint>

#include "cleanupsettings.h"

/// \brief the views the sidebar switches between.
enum class View
{
   Worktrees,
   Space,
   Repositories,
   Caches,
};

/// \brief pane sizes and view choices the user can change, kept between runs.
/// Sizes are in font heights, so they keep their proportions when the text is zoomed or the window moves to another monitor.
struct UiLayout
{
   static constexpr auto minimum_zoom = 0.7f;
   static constexpr auto maximum_zoom = 2.0f;
   static constexpr auto zoom_step = 0.1f;

   float _zoom = 1.0f;
   float _sidebar_width = 13.0f;
   float _details_width = 26.0f;
   float _log_height = 7.0f;
   float _space_list_height = 12.0f;
   bool _log_visible = true;
   View _view = View::Worktrees;

   bool operator==(const UiLayout&) const = default;

   /// \brief makes the text larger (positive steps) or smaller (negative steps), within the zoom limits.
   void zoomBy(int32_t steps)
   {
      _zoom = std::clamp(_zoom + static_cast<float>(steps) * zoom_step, minimum_zoom, maximum_zoom);
   }
};

/// \brief makes Dear ImGui load and save the layout and the cleanup settings in its settings file.
/// Both objects must outlive the ImGui context.
void registerLayoutSettings(UiLayout& layout, CleanupSettings& cleanup_settings);
