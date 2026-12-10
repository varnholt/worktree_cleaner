#include "repositoriespanel.h"

#include <algorithm>
#include <format>
#include <unordered_map>

#include "formatting.h"
#include "imgui.h"
#include "pathutils.h"
#include "shellactions.h"
#include "uistyle.h"
#include "uiwidgets.h"

namespace
{
constexpr auto search_box_width = 18.0f;  // font heights

enum Column
{
   ColumnPath,
   ColumnStore,
   ColumnLfs,
   ColumnWorktrees,
   ColumnResult,
   ColumnActions,
   ColumnCount,
};

std::string sizeText(const std::optional<uint64_t>& size)
{
   return size.has_value() ? Formatting::formatSize(*size) : std::string{"..."};
}

std::unordered_map<std::wstring, int32_t> countWorktreesPerRepository(const std::vector<Worktree>& worktrees)
{
   std::unordered_map<std::wstring, int32_t> counts;
   for (const auto& worktree : worktrees)
   {
      if (!worktree._repository_path.empty())
      {
         ++counts[PathUtils::toComparableKey(worktree._repository_path)];
      }
   }
   return counts;
}

}  // namespace

void RepositoriesPanel::draw(Inventory& inventory)
{
   Requests requests;
   {
      auto guard = inventory.lock();
      UiWidgets::heading("Repositories");
      ImGui::TextDisabled(
         "Every git repository found on the drives. Housekeeping shrinks their stores without losing anything you can still reach."
      );
      ImGui::Spacing();
      drawToolbar(inventory, requests);
      ImGui::Spacing();
      drawTable(inventory, requests);
   }

   // the actions take the inventory lock themselves
   if (!requests._garbage_collection.empty())
   {
      inventory.runRepositoryAction(requests._garbage_collection, RepositoryAction::CollectGarbage);
   }

   if (!requests._lfs_prune.empty())
   {
      inventory.runRepositoryAction(requests._lfs_prune, RepositoryAction::PruneLfs);
   }
}

void RepositoriesPanel::drawToolbar(Inventory& inventory, Requests& requests)
{
   const auto& repositories = inventory.repositories();
   std::vector<std::filesystem::path> all_idle;
   std::vector<std::filesystem::path> idle_with_lfs;
   uint64_t store_bytes = 0;
   uint64_t lfs_bytes = 0;
   for (const auto& repository : repositories)
   {
      store_bytes += repository._store_size_bytes.value_or(0);
      lfs_bytes += repository._lfs_size_bytes.value_or(0);
      if (repository._busy)
      {
         continue;
      }

      all_idle.push_back(repository._path);
      if (repository._lfs_size_bytes.value_or(0) > 0)
      {
         idle_with_lfs.push_back(repository._path);
      }
   }

   UiWidgets::searchBox("##filter", "Filter by path", _filter, ImGui::GetFontSize() * search_box_width);
   ImGui::SameLine();
   ImGui::AlignTextToFramePadding();
   ImGui::TextDisabled(
      "%zu repositories  ·  stores %s  ·  LFS %s",
      repositories.size(),
      Formatting::formatSize(store_bytes).c_str(),
      Formatting::formatSize(lfs_bytes).c_str()
   );

   const auto gc_label = UiStyle::withIcon(UiStyle::Icon::repair, std::format("git gc all ({})", all_idle.size()).c_str());
   const auto lfs_label = UiStyle::withIcon(UiStyle::Icon::remove, std::format("LFS prune all ({})", idle_with_lfs.size()).c_str());
   ImGui::SameLine();
   UiWidgets::alignRight(
      UiWidgets::buttonWidth(gc_label.c_str()) + UiWidgets::buttonWidth(lfs_label.c_str()) + ImGui::GetStyle().ItemSpacing.x
   );
   ImGui::BeginDisabled(all_idle.empty());
   if (ImGui::Button(gc_label.c_str()))
   {
      requests._garbage_collection = all_idle;
   }
   ImGui::EndDisabled();
   UiWidgets::tooltip("Packs objects and drops unreachable ones older than two weeks, in every repository. Nothing reachable is lost.");

   ImGui::SameLine();
   ImGui::BeginDisabled(idle_with_lfs.empty());
   if (ImGui::Button(lfs_label.c_str()))
   {
      requests._lfs_prune = idle_with_lfs;
   }
   ImGui::EndDisabled();
   UiWidgets::tooltip("Drops local LFS files that no recent or unpushed commit needs. They download again on checkout.");
}

std::vector<size_t> RepositoriesPanel::sortedVisibleRows(const std::vector<Repository>& repositories) const
{
   std::vector<size_t> rows;
   for (auto index = 0u; index < repositories.size(); ++index)
   {
      if (UiWidgets::matchesFilter(PathUtils::toUtf8(repositories[index]._path), _filter))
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
   const auto size = [&](size_t index) -> uint64_t
   {
      const auto& repository = repositories[index];
      return (spec.ColumnIndex == ColumnLfs) ? repository._lfs_size_bytes.value_or(0) : repository._store_size_bytes.value_or(0);
   };

   std::ranges::stable_sort(
      rows,
      [&](size_t a, size_t b)
      {
         const auto ascending = (spec.SortDirection == ImGuiSortDirection_Ascending);
         if (spec.ColumnIndex == ColumnPath)
         {
            return ascending ? (repositories[a]._path < repositories[b]._path) : (repositories[b]._path < repositories[a]._path);
         }
         return ascending ? (size(a) < size(b)) : (size(a) > size(b));
      }
   );
   return rows;
}

void RepositoriesPanel::drawTable(Inventory& inventory, Requests& requests)
{
   const auto& repositories = inventory.repositories();
   if (repositories.empty())
   {
      UiWidgets::emptyState(
         (inventory.phase() == Inventory::Phase::Scanning) ? "Scanning drives..." : "No repositories found",
         "Repositories appear once the scan finds them."
      );
      return;
   }

   const auto flags = ImGuiTableFlags_Sortable | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY |
                      ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_Hideable;
   if (!ImGui::BeginTable("repositories", ColumnCount, flags))
   {
      return;
   }

   ImGui::TableSetupScrollFreeze(0, 1);
   ImGui::TableSetupColumn("Repository", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_NoHide, 2.0f);
   ImGui::TableSetupColumn(
      "Store", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_PreferSortDescending
   );
   ImGui::TableSetupColumn("LFS", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_PreferSortDescending);
   ImGui::TableSetupColumn("Worktrees", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoSort);
   ImGui::TableSetupColumn("Last action", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_NoSort, 1.0f);
   ImGui::TableSetupColumn("##actions", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_NoHide);
   ImGui::TableHeadersRow();

   const auto worktree_counts = countWorktreesPerRepository(inventory.worktrees());
   for (const auto index : sortedVisibleRows(repositories))
   {
      const auto& repository = repositories[index];
      const auto path = PathUtils::toUtf8(repository._path);
      ImGui::PushID(path.c_str());
      ImGui::TableNextRow();

      ImGui::TableSetColumnIndex(ColumnPath);
      ImGui::AlignTextToFramePadding();
      ImGui::Selectable(path.c_str(), false, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap);
      if (ImGui::BeginPopupContextItem("repository_menu"))
      {
         if (ImGui::MenuItem(UiStyle::withIcon(UiStyle::Icon::open_folder, "Open folder").c_str()))
         {
            ShellActions::openInFileManager(repository._path);
         }

         if (ImGui::MenuItem(UiStyle::withIcon(UiStyle::Icon::copy, "Copy path").c_str()))
         {
            ImGui::SetClipboardText(path.c_str());
         }
         ImGui::EndPopup();
      }

      ImGui::TableSetColumnIndex(ColumnStore);
      ImGui::AlignTextToFramePadding();
      UiWidgets::rightAlignedText(sizeText(repository._store_size_bytes));

      ImGui::TableSetColumnIndex(ColumnLfs);
      ImGui::AlignTextToFramePadding();
      UiWidgets::rightAlignedText(sizeText(repository._lfs_size_bytes));

      ImGui::TableSetColumnIndex(ColumnWorktrees);
      ImGui::AlignTextToFramePadding();
      const auto count = worktree_counts.find(PathUtils::toComparableKey(repository._path));
      UiWidgets::rightAlignedText(std::to_string((count != worktree_counts.end()) ? count->second : 0));

      ImGui::TableSetColumnIndex(ColumnResult);
      ImGui::AlignTextToFramePadding();
      if (repository._busy)
      {
         UiWidgets::spinner(UiStyle::accent_color);
         ImGui::SameLine();
         ImGui::TextDisabled("working...");
      }
      else if (repository._last_failed)
      {
         ImGui::TextColored(UiStyle::error_color, "%s", repository._last_result.c_str());
      }
      else
      {
         ImGui::TextDisabled("%s", repository._last_result.c_str());
      }

      ImGui::TableSetColumnIndex(ColumnActions);
      ImGui::BeginDisabled(repository._busy);
      if (ImGui::Button(repositoryActionName(RepositoryAction::CollectGarbage)))
      {
         requests._garbage_collection = {repository._path};
      }

      ImGui::SameLine();
      ImGui::BeginDisabled(repository._lfs_size_bytes.value_or(0) == 0);
      if (ImGui::Button(repositoryActionName(RepositoryAction::PruneLfs)))
      {
         requests._lfs_prune = {repository._path};
      }
      ImGui::EndDisabled();
      ImGui::EndDisabled();

      ImGui::PopID();
   }

   ImGui::EndTable();
}
