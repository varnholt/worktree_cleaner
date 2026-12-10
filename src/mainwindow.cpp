#include "mainwindow.h"

#include <algorithm>
#include <format>

#include "applicationinfo.h"
#include "formatting.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "pathutils.h"
#include "uistyle.h"
#include "uiwidgets.h"

namespace
{
// pane limits in font heights
constexpr auto minimum_sidebar_width = 10.0f;
constexpr auto maximum_sidebar_share = 0.4f;  // of the window width
constexpr auto minimum_log_height = 4.0f;
constexpr auto minimum_content_height = 8.0f;
constexpr auto stat_card_width = 11.0f;
constexpr auto sidebar_entry_height = 2.2f;
constexpr auto status_bar_padding = 0.3f;
constexpr auto progress_bar_share = 0.45f;  // of the status bar width

constexpr ImVec4 log_background_color{0.075f, 0.08f, 0.09f, 1.0f};

}  // namespace

struct MainWindow::Totals
{
   int32_t _worktrees = 0;
   uint64_t _worktree_bytes = 0;
   int32_t _candidates = 0;
   uint64_t _candidate_bytes = 0;
   size_t _repositories = 0;
   uint64_t _store_bytes = 0;
   size_t _caches = 0;
   uint64_t _cache_bytes = 0;
};

namespace
{

const char* describePhase(Inventory::Phase phase)
{
   switch (phase)
   {
      case Inventory::Phase::Scanning:
         return "Scanning drives";
      case Inventory::Phase::Inspecting:
         return "Asking git about each worktree";
      case Inventory::Phase::Measuring:
         return "Measuring folder sizes";
      case Inventory::Phase::Idle:
         break;
   }

   return "Ready";
}

/// \brief a child window used as a pane of the main layout: square corners, its own background, padded content.
void beginPane(const char* id, const ImVec2& size, const ImVec4& background, ImGuiWindowFlags flags = ImGuiWindowFlags_None)
{
   ImGui::PushStyleColor(ImGuiCol_ChildBg, background);
   ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);
   ImGui::BeginChild(id, size, ImGuiChildFlags_AlwaysUseWindowPadding, flags);
   ImGui::PopStyleVar();
   ImGui::PopStyleColor();
}

float headerHeight()
{
   const auto& style = ImGui::GetStyle();
   const auto card_height = ImGui::GetTextLineHeight() + ImGui::GetFontSize() * 1.3f + style.FramePadding.y * 3.0f;
   return card_height + style.WindowPadding.y * 2.0f;
}

ImVec4 logColor(Inventory::LogSeverity severity)
{
   switch (severity)
   {
      case Inventory::LogSeverity::Success:
         return UiStyle::cleanup_candidate_color;
      case Inventory::LogSeverity::Error:
         return UiStyle::error_color;
      case Inventory::LogSeverity::Info:
         break;
   }

   return UiStyle::pending_color;
}
}  // namespace

MainWindow::Totals MainWindow::computeTotals()
{
   const auto now = std::chrono::system_clock::now();
   Totals totals;
   auto guard = _inventory.lock();
   for (const auto& worktree : _inventory.worktrees())
   {
      if (!_settings.isShown(worktree))
      {
         continue;
      }

      const auto size = worktree._size_bytes.value_or(0);
      ++totals._worktrees;
      totals._worktree_bytes += size;
      if (_settings.isCleanupCandidate(worktree, now))
      {
         ++totals._candidates;
         totals._candidate_bytes += size;
      }
   }

   totals._repositories = _inventory.repositories().size();
   for (const auto& repository : _inventory.repositories())
   {
      totals._store_bytes += repository._store_size_bytes.value_or(0);
   }

   totals._caches = _inventory.caches().size();
   for (const auto& cache : _inventory.caches())
   {
      totals._cache_bytes += cache._size_bytes.value_or(0);
   }

   return totals;
}

MainWindow::MainWindow(UiLayout& layout, CleanupSettings& settings) : _layout(layout), _settings(settings)
{
   _inventory.startScan();
}

void MainWindow::draw()
{
   const auto layout_before = _layout;
   const auto settings_before = _settings;
   handleZoomShortcuts();

   const auto* viewport = ImGui::GetMainViewport();
   ImGui::SetNextWindowPos(viewport->WorkPos);
   ImGui::SetNextWindowSize(viewport->WorkSize);
   ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0.0f, 0.0f});
   const auto flags =
      ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse;
   ImGui::Begin("main", nullptr, flags);
   ImGui::PopStyleVar();

   const auto font = ImGui::GetFontSize();
   const auto splitter = UiWidgets::splitterThickness();
   const auto origin = ImGui::GetCursorScreenPos();
   const auto full = ImGui::GetContentRegionAvail();
   const auto header_height = headerHeight();
   const auto status_height = ImGui::GetFrameHeight() + font * status_bar_padding * 2.0f;
   const auto body_height = full.y - header_height - status_height;

   auto log_height = 0.0f;
   if (_layout._log_visible)
   {
      const auto maximum = std::max(font * minimum_log_height, body_height - font * minimum_content_height - splitter);
      log_height = std::clamp(_layout._log_height * font, font * minimum_log_height, maximum);
   }
   const auto content_height = body_height - (_layout._log_visible ? (log_height + splitter) : 0.0f);

   const auto totals = computeTotals();
   ImGui::SetCursorScreenPos(origin);
   beginPane("header", ImVec2{full.x, header_height}, UiStyle::sidebar_color, ImGuiWindowFlags_NoScrollbar);
   drawHeader(totals);
   ImGui::EndChild();

   ImGui::SetCursorScreenPos(ImVec2{origin.x, origin.y + header_height});
   ImGui::BeginChild("body", ImVec2{full.x, content_height}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
   {
      const auto maximum_sidebar = std::max(font * minimum_sidebar_width, full.x * maximum_sidebar_share);
      const auto sidebar_width = std::clamp(_layout._sidebar_width * font, font * minimum_sidebar_width, maximum_sidebar);
      beginPane("sidebar", ImVec2{sidebar_width, content_height}, UiStyle::sidebar_color);
      drawSidebar(totals);
      ImGui::EndChild();

      ImGui::SameLine(0.0f, 0.0f);
      if (const auto dragged = UiWidgets::splitter("##sidebar_splitter", UiWidgets::SplitterDirection::Vertical, content_height);
          dragged != 0.0f)
      {
         _layout._sidebar_width = (sidebar_width + dragged) / font;
      }

      ImGui::SameLine(0.0f, 0.0f);
      beginPane("content", ImVec2{0.0f, content_height}, UiStyle::window_color, ImGuiWindowFlags_NoScrollbar);
      drawContent();
      ImGui::EndChild();
   }
   ImGui::EndChild();

   if (_layout._log_visible)
   {
      const auto log_top = origin.y + header_height + content_height;
      ImGui::SetCursorScreenPos(ImVec2{origin.x, log_top});
      if (const auto dragged = UiWidgets::splitter("##log_splitter", UiWidgets::SplitterDirection::Horizontal, full.x); dragged != 0.0f)
      {
         _layout._log_height = (log_height - dragged) / font;
      }

      ImGui::SetCursorScreenPos(ImVec2{origin.x, log_top + splitter});
      beginPane("log", ImVec2{full.x, log_height}, log_background_color, ImGuiWindowFlags_NoScrollbar);
      drawLog();
      ImGui::EndChild();
   }

   ImGui::SetCursorScreenPos(ImVec2{origin.x, origin.y + full.y - status_height});
   ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{ImGui::GetStyle().WindowPadding.x, font * status_bar_padding});
   beginPane("status", ImVec2{full.x, status_height}, UiStyle::sidebar_color, ImGuiWindowFlags_NoScrollbar);
   ImGui::PopStyleVar();
   drawStatusBar();
   ImGui::EndChild();

   ImGui::End();

   // ImGui writes its settings file only when told something changed
   if ((_layout != layout_before) || (_settings != settings_before))
   {
      ImGui::MarkIniSettingsDirty();
   }
}

void MainWindow::handleZoomShortcuts()
{
   if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Equal) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadAdd))
   {
      _layout.zoomBy(1);
   }

   if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Minus) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadSubtract))
   {
      _layout.zoomBy(-1);
   }

   if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_0) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Keypad0))
   {
      _layout._zoom = 1.0f;
   }
}

void MainWindow::drawHeader(const Totals& totals)
{
   const auto& style = ImGui::GetStyle();
   const auto font = ImGui::GetFontSize();
   const auto top = ImGui::GetCursorPosY();

   ImGui::BeginGroup();
   UiWidgets::heading(ApplicationInfo::display_name);
   ImGui::TextDisabled("Agent worktrees and what they cost, on all drives");
   ImGui::EndGroup();

   ImGui::SameLine(0.0f, font * 3.0f);
   ImGui::SetCursorPosY(top);
   const auto card_width = font * stat_card_width;
   UiWidgets::statCard(
      std::format("Old and safe to remove ({})", totals._candidates).c_str(),
      Formatting::formatSize(totals._candidate_bytes),
      UiStyle::cleanup_candidate_color,
      card_width * 1.3f
   );
   ImGui::SameLine();
   UiWidgets::statCard(
      std::format("Worktrees ({})", totals._worktrees).c_str(),
      Formatting::formatSize(totals._worktree_bytes),
      UiStyle::safe_color,
      card_width
   );
   ImGui::SameLine();
   UiWidgets::statCard(
      std::format("Repository stores ({})", totals._repositories).c_str(),
      Formatting::formatSize(totals._store_bytes),
      UiStyle::repository_store_color,
      card_width
   );
   ImGui::SameLine();
   UiWidgets::statCard(
      std::format("Caches ({})", totals._caches).c_str(), Formatting::formatSize(totals._cache_bytes), UiStyle::cache_color, card_width
   );

   const auto rescan_label = UiStyle::withIcon(UiStyle::Icon::refresh, "Rescan drives");
   ImGui::SameLine();
   UiWidgets::alignRight(UiWidgets::buttonWidth(rescan_label.c_str()));
   ImGui::SetCursorPosY(top + (headerHeight() - style.WindowPadding.y * 2.0f - ImGui::GetFrameHeight()) * 0.5f);
   ImGui::BeginDisabled(_inventory.phase() != Inventory::Phase::Idle);
   if (ImGui::Button(rescan_label.c_str()))
   {
      _inventory.startScan();
   }
   ImGui::EndDisabled();
   UiWidgets::tooltip("Forgets the lists and walks all fixed drives again.");
}

void MainWindow::drawSidebar(const Totals& totals)
{
   ImGui::TextDisabled("VIEWS");
   drawSidebarEntry(View::Worktrees, UiStyle::Icon::worktrees, "Worktrees", std::to_string(totals._worktrees));
   drawSidebarEntry(
      View::Space,
      UiStyle::Icon::space,
      "Disk space",
      Formatting::formatSize(totals._worktree_bytes + totals._store_bytes + totals._cache_bytes)
   );
   drawSidebarEntry(View::Repositories, UiStyle::Icon::repositories, "Repositories", std::to_string(totals._repositories));
   drawSidebarEntry(View::Caches, UiStyle::Icon::caches, "Caches", Formatting::formatSize(totals._cache_bytes));

   ImGui::Dummy(ImVec2{0.0f, ImGui::GetFontSize()});
   drawCleanupRules();
}

void MainWindow::drawSidebarEntry(View view, const char* icon, const char* label, const std::string& badge)
{
   const auto selected = (_layout._view == view);
   const auto height = ImGui::GetFontSize() * sidebar_entry_height;
   const auto start = ImGui::GetCursorScreenPos();
   const auto width = ImGui::GetContentRegionAvail().x;

   ImGui::PushID(label);
   if (ImGui::Selectable("##view", selected, ImGuiSelectableFlags_None, ImVec2{width, height}))
   {
      _layout._view = view;
   }
   ImGui::PopID();

   auto& draw_list = *ImGui::GetWindowDrawList();
   const auto padding = ImGui::GetStyle().FramePadding.x;
   const auto text_y = start.y + (height - ImGui::GetTextLineHeight()) * 0.5f;
   if (selected)
   {
      const auto bar_width = ImGui::GetFontSize() * 0.18f;
      draw_list.AddRectFilled(
         ImVec2{start.x, start.y + height * 0.2f},
         ImVec2{start.x + bar_width, start.y + height * 0.8f},
         ImGui::GetColorU32(UiStyle::accent_color),
         bar_width
      );
   }

   const auto text = UiStyle::withIcon(icon, label);
   draw_list.AddText(ImVec2{start.x + padding * 1.5f, text_y}, ImGui::GetColorU32(ImGuiCol_Text), text.c_str());
   const auto badge_width = ImGui::CalcTextSize(badge.c_str()).x;
   draw_list.AddText(ImVec2{start.x + width - badge_width - padding, text_y}, ImGui::GetColorU32(ImGuiCol_TextDisabled), badge.c_str());
}

void MainWindow::drawCleanupRules()
{
   constexpr auto maximum_inactive_days = 120;
   ImGui::TextDisabled("CLEANUP RULES");
   ImGui::TextUnformatted("Old means untouched for");
   ImGui::SetNextItemWidth(-FLT_MIN);
   ImGui::SliderInt("##inactive_days", &_settings._inactive_days, 1, maximum_inactive_days, "%d days");
   UiWidgets::tooltip("Bulk cleanup only picks worktrees nobody worked in for this long. Ctrl+click to type a number.");

   ImGui::Checkbox("Show worktrees of other tools", &_settings._include_other_worktrees);
   UiWidgets::tooltip("Also list worktrees no Claude or Codex session is known for. They are never picked by bulk cleanup unless shown.");

   const auto hint_height = ImGui::GetTextLineHeightWithSpacing() * 2.0f;
   const auto remaining = ImGui::GetContentRegionAvail().y;
   if (remaining > hint_height)
   {
      ImGui::SetCursorPosY(ImGui::GetCursorPosY() + remaining - hint_height);
      ImGui::TextDisabled("Ctrl + mouse wheel zooms");
      ImGui::TextDisabled("Drag the dividers to resize");
   }
}

void MainWindow::drawContent()
{
   switch (_layout._view)
   {
      case View::Worktrees:
         _worktrees_panel.draw(_inventory, _settings, _layout);
         break;
      case View::Space:
         _space_panel.draw(_inventory, _settings, _layout);
         break;
      case View::Repositories:
         _repositories_panel.draw(_inventory);
         break;
      case View::Caches:
         _caches_panel.draw(_inventory);
         break;
   }

   _removal_dialog.draw(_inventory);
}

void MainWindow::drawLog()
{
   auto guard = _inventory.lock();
   const auto& log = _inventory.log();

   ImGui::AlignTextToFramePadding();
   ImGui::TextUnformatted(UiStyle::withIcon(UiStyle::Icon::log, "Activity").c_str());
   ImGui::SameLine();
   ImGui::TextDisabled("%zu", log.size());

   const auto hide_label = UiStyle::withIcon(UiStyle::Icon::chevron_down, "Hide");
   const auto clear_label = std::string{"Clear"};
   const auto copy_label = UiStyle::withIcon(UiStyle::Icon::copy, "Copy");
   const auto& style = ImGui::GetStyle();
   ImGui::SameLine();
   UiWidgets::alignRight(
      UiWidgets::buttonWidth(copy_label.c_str()) + UiWidgets::buttonWidth(clear_label.c_str()) +
      UiWidgets::buttonWidth(hide_label.c_str()) + style.ItemSpacing.x * 2.0f
   );
   if (ImGui::Button(copy_label.c_str()))
   {
      std::string text;
      for (const auto& entry : log)
      {
         text += std::format("{}  {}\n", entry._time, entry._text);
      }
      ImGui::SetClipboardText(text.c_str());
   }
   UiWidgets::tooltip("Copies the whole log to the clipboard.");

   ImGui::SameLine();
   ImGui::BeginDisabled(log.empty());
   if (ImGui::Button(clear_label.c_str()))
   {
      _inventory.clearLog();
      _shown_log_lines = 0;
   }
   ImGui::EndDisabled();

   ImGui::SameLine();
   if (ImGui::Button(hide_label.c_str()))
   {
      _layout._log_visible = false;
   }

   ImGui::BeginChild("lines", ImVec2{0.0f, 0.0f}, ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar);
   const auto was_at_bottom = ImGui::GetScrollY() >= (ImGui::GetScrollMaxY() - 1.0f);
   const auto time_width = ImGui::CalcTextSize("00:00:00").x + ImGui::GetFontSize();

   ImGuiListClipper clipper;
   clipper.Begin(static_cast<int>(log.size()));
   while (clipper.Step())
   {
      for (auto index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
      {
         const auto& entry = log[static_cast<size_t>(index)];
         const auto line_start = ImGui::GetCursorPosX();
         ImGui::TextDisabled("%s", entry._time.c_str());
         ImGui::SameLine(line_start + time_width);
         UiWidgets::statusDot(logColor(entry._severity));
         ImGui::SameLine();
         if (entry._severity == Inventory::LogSeverity::Error)
         {
            ImGui::TextColored(UiStyle::error_color, "%s", entry._text.c_str());
         }
         else
         {
            ImGui::TextUnformatted(entry._text.c_str());
         }
      }
   }

   if (log.size() != _shown_log_lines)
   {
      _shown_log_lines = log.size();
      if (was_at_bottom)
      {
         ImGui::SetScrollHereY(1.0f);
      }
   }
   ImGui::EndChild();
}

void MainWindow::drawStatusBar()
{
   const auto phase = _inventory.phase();
   const auto busy = (phase != Inventory::Phase::Idle);
   ImGui::AlignTextToFramePadding();
   if (busy)
   {
      UiWidgets::spinner(UiStyle::accent_color);
   }
   else
   {
      UiWidgets::statusDot(UiStyle::cleanup_candidate_color);
   }

   ImGui::SameLine();
   ImGui::TextUnformatted(describePhase(phase));
   ImGui::SameLine();
   ImGui::TextDisabled("%llu folders scanned", static_cast<unsigned long long>(_inventory.visitedDirectories()));

   const auto width = ImGui::GetContentRegionAvail().x;
   ImGui::SameLine(0.0f, ImGui::GetFontSize() * 2.0f);
   drawRemovalProgress(width * progress_bar_share);

   const auto zoom_text = std::format("{:.0f} %", _layout._zoom * 100.0f);
   const auto log_label = UiStyle::withIcon(UiStyle::Icon::chevron_up, "Show activity");
   const auto right_width = ImGui::CalcTextSize(zoom_text.c_str()).x + ImGui::GetStyle().ItemSpacing.x +
                            (_layout._log_visible ? 0.0f : UiWidgets::buttonWidth(log_label.c_str()) + ImGui::GetStyle().ItemSpacing.x);
   ImGui::SameLine();
   UiWidgets::alignRight(right_width);
   if (!_layout._log_visible)
   {
      if (ImGui::SmallButton(log_label.c_str()))
      {
         _layout._log_visible = true;
      }
      ImGui::SameLine();
   }

   ImGui::TextDisabled("%s", zoom_text.c_str());
   UiWidgets::tooltip("Text size. Ctrl + mouse wheel, Ctrl + plus or minus to change, Ctrl + 0 to reset.");
}

void MainWindow::drawRemovalProgress(float width)
{
   auto guard = _inventory.lock();
   const auto& progress = _inventory.removalProgress();
   if (progress._total == 0)
   {
      if (_inventory.hasRunningActions())
      {
         UiWidgets::spinner(UiStyle::cache_color);
         ImGui::SameLine();
         ImGui::TextDisabled("housekeeping running");
      }
      return;
   }

   const auto fraction = static_cast<float>(progress._done) / static_cast<float>(progress._total);
   const auto label = std::format(
      "Removing {} of {}  ·  freed {} of {}",
      progress._done + 1,
      progress._total,
      Formatting::formatSize(progress._freed_bytes),
      Formatting::formatSize(progress._total_bytes)
   );
   ImGui::ProgressBar(fraction, ImVec2{width, 0.0f}, label.c_str());
   ImGui::SameLine();
   ImGui::TextDisabled("%s", PathUtils::toUtf8(progress._current.filename()).c_str());
   UiWidgets::tooltip(PathUtils::toUtf8(progress._current).c_str());
}
