#include "worktreespanel.h"

#include <algorithm>
#include <format>

#include "formatting.h"
#include "imgui.h"
#include "pathutils.h"
#include "shellactions.h"
#include "uistyle.h"
#include "uiwidgets.h"

namespace
{
// sizes in font heights
constexpr auto search_box_width = 18.0f;
constexpr auto minimum_table_width = 30.0f;
constexpr auto minimum_details_width = 16.0f;

enum Column
{
   ColumnSelected,
   ColumnWorktree,
   ColumnRepository,
   ColumnBranch,
   ColumnAgent,
   ColumnActivity,
   ColumnSize,
   ColumnState,
   ColumnCount,
};

std::string folderName(const std::filesystem::path& path)
{
   return path.empty() ? std::string{"-"} : PathUtils::toUtf8(path.filename());
}

bool matchesFilter(const Worktree& worktree, const std::string& filter)
{
   return UiWidgets::matchesFilter(PathUtils::toUtf8(worktree._path), filter) || UiWidgets::matchesFilter(worktree._branch, filter);
}

int compareRows(const Worktree& a, const Worktree& b, int column)
{
   const auto compare = [](const auto& left, const auto& right) { return (left < right) ? -1 : ((right < left) ? 1 : 0); };
   switch (column)
   {
      case ColumnAgent:
         return compare(a._agent, b._agent);
      case ColumnRepository:
         return compare(a._repository_path, b._repository_path);
      case ColumnBranch:
         return compare(a._branch, b._branch);
      case ColumnActivity:
         return compare(a._last_activity, b._last_activity);
      case ColumnSize:
         return compare(a._size_bytes.value_or(0), b._size_bytes.value_or(0));
      case ColumnState:
         return compare(describeState(a), describeState(b));
      default:
         return compare(a._path.filename(), b._path.filename());
   }
}

void drawPathActions(const Worktree& worktree)
{
   if (ImGui::MenuItem(
          UiStyle::withIcon(UiStyle::Icon::open_folder, "Open folder").c_str(),
          nullptr,
          false,
          worktree._kind != WorktreeKind::MissingFolder
       ))
   {
      ShellActions::openInFileManager(worktree._path);
   }

   if (ImGui::MenuItem(UiStyle::withIcon(UiStyle::Icon::copy, "Copy path").c_str()))
   {
      ImGui::SetClipboardText(PathUtils::toUtf8(worktree._path).c_str());
   }

   if (ImGui::MenuItem(
          UiStyle::withIcon(UiStyle::Icon::repositories, "Open repository folder").c_str(),
          nullptr,
          false,
          !worktree._repository_path.empty()
       ))
   {
      ShellActions::openInFileManager(worktree._repository_path);
   }
}

void drawDetailRow(const char* label, const std::string& value, const ImVec4* color = nullptr)
{
   ImGui::TableNextRow();
   ImGui::TableNextColumn();
   ImGui::TextDisabled("%s", label);
   ImGui::TableNextColumn();
   if (color != nullptr)
   {
      ImGui::PushStyleColor(ImGuiCol_Text, *color);
   }
   ImGui::TextWrapped("%s", value.c_str());
   if (color != nullptr)
   {
      ImGui::PopStyleColor();
   }
}

}  // namespace

WorktreesPanel::WorktreesPanel(RemovalDialog& removal_dialog) : _removal_dialog(removal_dialog)
{
}

void WorktreesPanel::draw(Inventory& inventory, const CleanupSettings& settings, UiLayout& layout)
{
   const auto now = std::chrono::system_clock::now();
   {
      auto guard = inventory.lock();
      UiWidgets::heading("Worktrees");
      ImGui::TextDisabled("Each row is a worktree or a leftover folder next to worktrees. Green rows are old and safe to remove.");
      ImGui::Spacing();
      drawToolbar(inventory, settings, now);
      ImGui::Spacing();

      const auto font = ImGui::GetFontSize();
      const auto available = ImGui::GetContentRegionAvail();
      const auto splitter = UiWidgets::splitterThickness();
      const auto maximum_details = std::max(font * minimum_details_width, available.x - font * minimum_table_width - splitter);
      const auto details_width = std::clamp(layout._details_width * font, font * minimum_details_width, maximum_details);

      ImGui::BeginChild("table_pane", ImVec2{available.x - details_width - splitter, available.y});
      drawTable(inventory, settings, now);
      ImGui::EndChild();

      ImGui::SameLine(0.0f, 0.0f);
      if (const auto dragged = UiWidgets::splitter("##details_splitter", UiWidgets::SplitterDirection::Vertical, available.y);
          dragged != 0.0f)
      {
         layout._details_width = (details_width - dragged) / font;
      }

      ImGui::SameLine(0.0f, 0.0f);
      ImGui::PushStyleColor(ImGuiCol_ChildBg, UiStyle::card_color);
      ImGui::BeginChild("details_pane", ImVec2{0.0f, available.y}, ImGuiChildFlags_AlwaysUseWindowPadding);
      ImGui::PopStyleColor();
      drawDetails(inventory, settings, now);
      ImGui::EndChild();
   }
}

void WorktreesPanel::drawToolbar(Inventory& inventory, const CleanupSettings& settings, std::chrono::system_clock::time_point now)
{
   auto& worktrees = inventory.worktrees();
   uint64_t shown_bytes = 0;
   uint64_t candidate_bytes = 0;
   uint64_t selected_bytes = 0;
   int32_t shown = 0;
   int32_t candidates = 0;
   std::vector<std::filesystem::path> selected;
   for (const auto& worktree : worktrees)
   {
      if (!settings.isShown(worktree))
      {
         continue;
      }

      const auto size = worktree._size_bytes.value_or(0);
      if (matchesFilter(worktree, _filter))
      {
         ++shown;
         shown_bytes += size;
      }

      if (settings.isCleanupCandidate(worktree, now))
      {
         ++candidates;
         candidate_bytes += size;
      }

      if (worktree._selected)
      {
         selected.push_back(worktree._path);
         selected_bytes += size;
      }
   }

   const auto font = ImGui::GetFontSize();
   UiWidgets::searchBox("##filter", "Filter by path or branch", _filter, font * search_box_width);

   ImGui::SameLine(0.0f, font);
   const auto checked = (inventory.phase() != Inventory::Phase::Scanning) && (inventory.phase() != Inventory::Phase::Inspecting);
   ImGui::BeginDisabled(!checked || (candidates == 0));
   const auto select_old_label = UiStyle::withIcon(
      UiStyle::Icon::check, std::format("Select old and safe ({}, {})", candidates, Formatting::formatSize(candidate_bytes)).c_str()
   );
   if (UiWidgets::coloredButton(select_old_label.c_str(), UiStyle::primary_button_color))
   {
      for (auto& worktree : worktrees)
      {
         worktree._selected = settings.isCleanupCandidate(worktree, now);
      }
   }
   ImGui::EndDisabled();
   UiWidgets::tooltip("Selects every worktree that is old by the cleanup rules and loses nothing when removed.");

   ImGui::SameLine();
   if (ImGui::Button(UiStyle::withIcon(UiStyle::Icon::select_all, "All").c_str()))
   {
      for (auto& worktree : worktrees)
      {
         worktree._selected = !worktree._busy && settings.isShown(worktree) && matchesFilter(worktree, _filter);
      }
   }
   UiWidgets::tooltip("Selects every row the list shows, including ones that hold work.");

   ImGui::SameLine();
   if (ImGui::Button(UiStyle::withIcon(UiStyle::Icon::select_none, "None").c_str()))
   {
      for (auto& worktree : worktrees)
      {
         worktree._selected = false;
      }
   }

   const auto remove_label = UiStyle::withIcon(
      UiStyle::Icon::remove, std::format("Remove {} selected ({})...", selected.size(), Formatting::formatSize(selected_bytes)).c_str()
   );
   ImGui::SameLine();
   UiWidgets::alignRight(UiWidgets::buttonWidth(remove_label.c_str()));
   ImGui::BeginDisabled(selected.empty());
   if (UiWidgets::coloredButton(remove_label.c_str(), UiStyle::danger_button_color))
   {
      _removal_dialog.request(selected);
   }
   ImGui::EndDisabled();

   ImGui::TextDisabled(
      "%d shown, %s  ·  %d old and safe, %s",
      shown,
      Formatting::formatSize(shown_bytes).c_str(),
      candidates,
      Formatting::formatSize(candidate_bytes).c_str()
   );
}

std::vector<size_t> WorktreesPanel::sortedVisibleRows(const std::vector<Worktree>& worktrees, const CleanupSettings& settings) const
{
   std::vector<size_t> rows;
   for (auto index = 0u; index < worktrees.size(); ++index)
   {
      if (settings.isShown(worktrees[index]) && matchesFilter(worktrees[index], _filter))
      {
         rows.push_back(index);
      }
   }

   const auto* sort_specs = ImGui::TableGetSortSpecs();
   if ((sort_specs == nullptr) || (sort_specs->SpecsCount == 0))
   {
      return rows;
   }

   const auto& spec = sort_specs->Specs[0];
   std::ranges::stable_sort(
      rows,
      [&](size_t a, size_t b)
      {
         const auto order = compareRows(worktrees[a], worktrees[b], spec.ColumnIndex);
         return (spec.SortDirection == ImGuiSortDirection_Ascending) ? (order < 0) : (order > 0);
      }
   );
   return rows;
}

void WorktreesPanel::drawTable(Inventory& inventory, const CleanupSettings& settings, std::chrono::system_clock::time_point now)
{
   auto& worktrees = inventory.worktrees();
   if (worktrees.empty())
   {
      if (inventory.phase() == Inventory::Phase::Scanning)
      {
         UiWidgets::emptyState("Scanning drives...", std::format("{} folders so far", inventory.visitedDirectories()).c_str());
      }
      else
      {
         UiWidgets::emptyState("No worktrees found", "Nothing to clean up. Rescan after your agents made new ones.");
      }
      return;
   }

   const auto visible = [&](const Worktree& worktree) { return settings.isShown(worktree) && matchesFilter(worktree, _filter); };
   if (std::ranges::none_of(worktrees, visible))
   {
      UiWidgets::emptyState("Nothing matches", "Clear the filter or show worktrees of other tools.");
      return;
   }

   const auto flags = ImGuiTableFlags_Sortable | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                      ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_Hideable |
                      ImGuiTableFlags_Reorderable;
   if (!ImGui::BeginTable("worktrees", ColumnCount, flags))
   {
      return;
   }

   ImGui::TableSetupScrollFreeze(1, 1);
   ImGui::TableSetupColumn(
      "##selected",
      ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_NoHide | ImGuiTableColumnFlags_NoReorder
   );
   ImGui::TableSetupColumn("Worktree", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_NoHide, 1.4f);
   ImGui::TableSetupColumn("Repository", ImGuiTableColumnFlags_WidthStretch, 1.0f);
   ImGui::TableSetupColumn("Branch", ImGuiTableColumnFlags_WidthStretch, 1.2f);
   ImGui::TableSetupColumn("Tool", ImGuiTableColumnFlags_WidthFixed);
   ImGui::TableSetupColumn("Idle", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_PreferSortDescending);
   ImGui::TableSetupColumn(
      "Size", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortDescending
   );
   ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthStretch, 1.6f);
   ImGui::TableHeadersRow();

   for (const auto index : sortedVisibleRows(worktrees, settings))
   {
      drawRow(worktrees[index], settings, now);
   }

   ImGui::EndTable();
}

void WorktreesPanel::drawRow(Worktree& worktree, const CleanupSettings& settings, std::chrono::system_clock::time_point now)
{
   const auto color = UiStyle::worktreeColor(worktree, settings.isCleanupCandidate(worktree, now));
   const auto focused = (worktree._path == _focused_path);

   ImGui::PushID(PathUtils::toUtf8(worktree._path).c_str());
   ImGui::TableNextRow();

   ImGui::TableSetColumnIndex(ColumnSelected);
   if (ImGui::Selectable(
          "##row", focused, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap, ImVec2{0.0f, ImGui::GetFrameHeight()}
       ))
   {
      _focused_path = worktree._path;
   }

   if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && (worktree._kind != WorktreeKind::MissingFolder))
   {
      ShellActions::openInFileManager(worktree._path);
   }

   if (ImGui::BeginPopupContextItem("row_menu"))
   {
      drawPathActions(worktree);
      ImGui::Separator();
      if (ImGui::MenuItem(UiStyle::withIcon(UiStyle::Icon::remove, "Remove...").c_str(), nullptr, false, !worktree._busy))
      {
         _removal_dialog.request({worktree._path});
      }
      ImGui::EndPopup();
   }

   // the selectable takes no width of its own, so the checkbox lands at the start of the cell, on top of it
   ImGui::SameLine(0.0f, 0.0f);
   ImGui::BeginDisabled(worktree._busy);
   ImGui::Checkbox("##selected", &worktree._selected);
   ImGui::EndDisabled();

   ImGui::TableSetColumnIndex(ColumnWorktree);
   ImGui::AlignTextToFramePadding();
   UiWidgets::statusDot(color);
   ImGui::SameLine();
   ImGui::TextUnformatted(folderName(worktree._path).c_str());

   ImGui::TableSetColumnIndex(ColumnRepository);
   ImGui::AlignTextToFramePadding();
   ImGui::TextUnformatted(folderName(worktree._repository_path).c_str());

   ImGui::TableSetColumnIndex(ColumnBranch);
   ImGui::AlignTextToFramePadding();
   ImGui::TextUnformatted(worktree._branch.empty() ? "-" : worktree._branch.c_str());

   ImGui::TableSetColumnIndex(ColumnAgent);
   ImGui::AlignTextToFramePadding();
   ImGui::TextDisabled("%s", agentName(worktree._agent));

   ImGui::TableSetColumnIndex(ColumnActivity);
   ImGui::AlignTextToFramePadding();
   UiWidgets::rightAlignedText(Formatting::formatAge(worktree._last_activity, now));

   ImGui::TableSetColumnIndex(ColumnSize);
   ImGui::AlignTextToFramePadding();
   UiWidgets::rightAlignedText(worktree._size_bytes.has_value() ? Formatting::formatSize(*worktree._size_bytes) : std::string{"..."});

   ImGui::TableSetColumnIndex(ColumnState);
   ImGui::AlignTextToFramePadding();
   const auto state = describeState(worktree);
   ImGui::TextColored(color, "%s", state.c_str());
   ImGui::SetItemTooltip("%s", state.c_str());

   ImGui::PopID();
}

void WorktreesPanel::drawDetails(Inventory& inventory, const CleanupSettings& settings, std::chrono::system_clock::time_point now)
{
   const auto* worktree = findWorktree(inventory.worktrees(), _focused_path);
   if (worktree == nullptr)
   {
      UiWidgets::emptyState("No worktree chosen", "Click a row to see its details.");
      return;
   }

   const auto candidate = settings.isCleanupCandidate(*worktree, now);
   const auto color = UiStyle::worktreeColor(*worktree, candidate);
   ImGui::PushTextWrapPos(0.0f);
   UiWidgets::heading(folderName(worktree->_path).c_str());
   ImGui::PopTextWrapPos();
   UiWidgets::statusDot(color);
   ImGui::SameLine();
   ImGui::TextColored(color, "%s", UiStyle::worktreeVerdict(*worktree, candidate));
   ImGui::Spacing();

   if (!worktree->_removal_error.empty())
   {
      ImGui::PushTextWrapPos(0.0f);
      ImGui::TextColored(UiStyle::error_color, "%s", worktree->_removal_error.c_str());
      ImGui::PopTextWrapPos();
      ImGui::Spacing();
   }

   if (ImGui::BeginTable("facts", 2, ImGuiTableFlags_SizingStretchProp))
   {
      ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
      drawDetailRow("Path", PathUtils::toUtf8(worktree->_path));
      drawDetailRow(
         "Repository", worktree->_repository_path.empty() ? std::string{"unknown"} : PathUtils::toUtf8(worktree->_repository_path)
      );
      drawDetailRow("Branch", worktree->_branch.empty() ? std::string{"-"} : worktree->_branch);
      drawDetailRow("Made by", agentName(worktree->_agent));
      drawDetailRow("Kind", describeKind(worktree->_kind));
      drawDetailRow("Idle for", Formatting::formatAge(worktree->_last_activity, now));
      drawDetailRow(
         "Size", worktree->_size_bytes.has_value() ? Formatting::formatSize(*worktree->_size_bytes) : std::string{"measuring..."}
      );
      if (worktree->_kind == WorktreeKind::Linked)
      {
         const auto blocking = UiStyle::unsafe_color;
         drawDetailRow(
            "Staged", Formatting::formatCount(worktree->_staged_files, "file", "files"), (worktree->_staged_files > 0) ? &blocking : nullptr
         );
         drawDetailRow(
            "Not staged", Formatting::formatCount(worktree->_unstaged_files, "file, dropped on removal", "files, dropped on removal")
         );
         drawDetailRow(
            "Only here",
            Formatting::formatCount(worktree->_own_commits, "commit", "commits"),
            (worktree->_own_commits > 0) ? &blocking : nullptr
         );
         if (worktree->_locked)
         {
            drawDetailRow("Locked", "yes, git keeps it until unlocked", &blocking);
         }
         drawDetailRow("Last commit", worktree->_last_commit_subject.empty() ? std::string{"-"} : worktree->_last_commit_subject);
      }

      if (!worktree->_inspect_error.empty())
      {
         drawDetailRow("Git error", worktree->_inspect_error, &UiStyle::error_color);
      }
      ImGui::EndTable();
   }

   ImGui::Spacing();
   ImGui::Separator();
   ImGui::Spacing();
   if (ImGui::Button(UiStyle::withIcon(UiStyle::Icon::open_folder, "Open").c_str()) && (worktree->_kind != WorktreeKind::MissingFolder))
   {
      ShellActions::openInFileManager(worktree->_path);
   }

   ImGui::SameLine();
   if (ImGui::Button(UiStyle::withIcon(UiStyle::Icon::copy, "Copy path").c_str()))
   {
      ImGui::SetClipboardText(PathUtils::toUtf8(worktree->_path).c_str());
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(worktree->_busy);
   if (UiWidgets::coloredButton(UiStyle::withIcon(UiStyle::Icon::remove, "Remove...").c_str(), UiStyle::danger_button_color))
   {
      _removal_dialog.request({worktree->_path});
   }
   ImGui::EndDisabled();
}
