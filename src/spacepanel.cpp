#include "spacepanel.h"

#include <algorithm>
#include <format>
#include <map>

#include "formatting.h"
#include "imgui.h"
#include "pathutils.h"
#include "shellactions.h"
#include "treemap.h"
#include "uistyle.h"
#include "uiwidgets.h"

namespace
{
constexpr auto group_padding = 2.0f;
constexpr auto minimum_label_width = 40.0f;
constexpr auto cushion_highlight = 0.25f;   // how much lighter the top left corner is than the item color
constexpr auto cushion_shadow = 0.35f;      // how much darker the bottom right corner is
constexpr auto minimum_list_height = 5.0f;  // font heights
constexpr auto minimum_treemap_height = 8.0f;

constexpr ImU32 group_background = IM_COL32(26, 27, 31, 255);
constexpr ImU32 group_border = IM_COL32(70, 72, 80, 255);
constexpr ImU32 item_border = IM_COL32(0, 0, 0, 150);
constexpr ImU32 item_label = IM_COL32(10, 10, 12, 230);
constexpr ImU32 group_label = IM_COL32(220, 222, 228, 255);
constexpr ImVec4 selection_strip_color{0.16f, 0.24f, 0.40f, 1.0f};
constexpr ImU32 checkbox_background = IM_COL32(20, 22, 26, 170);
constexpr ImU32 checkbox_border = IM_COL32(255, 255, 255, 200);

enum ListColumn
{
   ListColumnName,
   ListColumnSize,
   ListColumnShare,
   ListColumnWorktrees,
   ListColumnCandidates,
   ListColumnCount,
};

struct TreemapItem
{
   std::string _label;
   std::string _detail;
   uint64_t _size_bytes = 0;
   ImVec4 _color;
   Worktree* _worktree = nullptr;  ///< set for worktree items, which toggle their selection on click
};

struct TreemapGroup
{
   std::string _label;
   std::filesystem::path _folder;  ///< repository or cache folder to open; empty for mixed groups
   uint64_t _size_bytes = 0;
   uint64_t _candidate_bytes = 0;
   int32_t _worktree_count = 0;
   std::vector<TreemapItem> _items;
};

struct SpaceTotals
{
   uint64_t _worktree_bytes = 0;
   uint64_t _candidate_bytes = 0;
   uint64_t _store_bytes = 0;
   uint64_t _lfs_bytes = 0;
   uint64_t _cache_bytes = 0;

   uint64_t all() const
   {
      return _worktree_bytes + _store_bytes + _cache_bytes;
   }
};

ImVec4 scaleColor(const ImVec4& color, float factor)
{
   return {std::min(1.0f, color.x * factor), std::min(1.0f, color.y * factor), std::min(1.0f, color.z * factor), color.w};
}

std::vector<TreemapGroup> collectGroups(Inventory& inventory, const CleanupSettings& settings, SpaceTotals& totals)
{
   const auto now = std::chrono::system_clock::now();
   std::map<std::wstring, TreemapGroup> groups_by_repository;
   const auto groupFor = [&groups_by_repository](const std::filesystem::path& repository_path) -> TreemapGroup&
   {
      auto& group = groups_by_repository[PathUtils::toComparableKey(repository_path)];
      if (group._label.empty())
      {
         group._label = repository_path.empty() ? std::string{"orphaned folders"} : PathUtils::toUtf8(repository_path);
         group._folder = repository_path;
      }
      return group;
   };

   for (auto& repository : inventory.repositories())
   {
      const auto size = repository._store_size_bytes.value_or(0);
      totals._store_bytes += size;
      totals._lfs_bytes += repository._lfs_size_bytes.value_or(0);
      if (size > 0)
      {
         groupFor(repository._path)._items.push_back({".git", "repository store", size, UiStyle::repository_store_color, nullptr});
      }
   }

   for (auto& worktree : inventory.worktrees())
   {
      const auto size = worktree._size_bytes.value_or(0);
      if (!settings.isShown(worktree) || (size == 0))
      {
         continue;
      }

      const auto candidate = settings.isCleanupCandidate(worktree, now);
      totals._worktree_bytes += size;
      totals._candidate_bytes += candidate ? size : 0;
      auto& group = groupFor(worktree._repository_path);
      ++group._worktree_count;
      group._candidate_bytes += candidate ? size : 0;
      group._items.push_back(
         {PathUtils::toUtf8(worktree._path.filename()),
          describeState(worktree),
          size,
          UiStyle::worktreeColor(worktree, candidate),
          &worktree}
      );
   }

   TreemapGroup caches{"caches"};
   for (const auto& cache : inventory.caches())
   {
      const auto size = cache._size_bytes.value_or(0);
      totals._cache_bytes += size;
      if (size > 0)
      {
         caches._items.push_back({cache._name, PathUtils::toUtf8(cache._path), size, UiStyle::cache_color, nullptr});
      }
   }

   std::vector<TreemapGroup> groups;
   for (auto& [key, group] : groups_by_repository)
   {
      groups.push_back(std::move(group));
   }
   groups.push_back(std::move(caches));

   for (auto& group : groups)
   {
      std::ranges::sort(group._items, std::greater{}, &TreemapItem::_size_bytes);
      for (const auto& item : group._items)
      {
         group._size_bytes += item._size_bytes;
      }
   }

   std::erase_if(groups, [](const TreemapGroup& group) { return group._size_bytes == 0; });
   std::ranges::sort(groups, std::greater{}, &TreemapGroup::_size_bytes);
   return groups;
}

void drawLegendEntry(const ImVec4& color, const std::string& text)
{
   UiWidgets::statusDot(color);
   ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
   ImGui::TextUnformatted(text.c_str());
   ImGui::SameLine(0.0f, ImGui::GetFontSize() * 1.5f);
}

void drawLegend(const SpaceTotals& totals)
{
   drawLegendEntry(
      UiStyle::cleanup_candidate_color, std::format("Old and safe worktrees {}", Formatting::formatSize(totals._candidate_bytes))
   );
   drawLegendEntry(UiStyle::safe_color, "Safe, used recently");
   drawLegendEntry(UiStyle::unsafe_color, "Holds work");
   drawLegendEntry(
      UiStyle::repository_store_color,
      std::format("Repository stores {} (LFS {})", Formatting::formatSize(totals._store_bytes), Formatting::formatSize(totals._lfs_bytes))
   );
   drawLegendEntry(UiStyle::cache_color, std::format("Caches {}", Formatting::formatSize(totals._cache_bytes)));
   ImGui::NewLine();
}

void selectCandidates(const CleanupSettings& settings, const TreemapGroup& group)
{
   const auto now = std::chrono::system_clock::now();
   for (const auto& item : group._items)
   {
      if (item._worktree != nullptr)
      {
         item._worktree->_selected = item._worktree->_selected || settings.isCleanupCandidate(*item._worktree, now);
      }
   }
}

ImVec2 toMin(const TreemapRectangle& rectangle)
{
   return {rectangle._x, rectangle._y};
}

ImVec2 toMax(const TreemapRectangle& rectangle)
{
   return {rectangle._x + rectangle._width, rectangle._y + rectangle._height};
}

bool contains(const TreemapRectangle& rectangle, const ImVec2& point)
{
   return (point.x >= rectangle._x) && (point.y >= rectangle._y) && (point.x < rectangle._x + rectangle._width) &&
          (point.y < rectangle._y + rectangle._height);
}

/// \brief draws a checkbox like ImGui's at the position and returns the width it takes, spacing included.
float drawCheckbox(ImDrawList& draw_list, const ImVec2& position, bool checked)
{
   const auto size = ImGui::GetTextLineHeight();
   const auto max = ImVec2{position.x + size, position.y + size};
   const auto rounding = ImGui::GetStyle().FrameRounding * 0.6f;
   draw_list.AddRectFilled(position, max, checked ? ImGui::GetColorU32(UiStyle::accent_color) : checkbox_background, rounding);
   draw_list.AddRect(position, max, checkbox_border, rounding);
   if (checked)
   {
      const ImVec2 tick[] = {
         ImVec2{position.x + size * 0.22f, position.y + size * 0.52f},
         ImVec2{position.x + size * 0.42f, position.y + size * 0.72f},
         ImVec2{position.x + size * 0.78f, position.y + size * 0.30f},
      };
      draw_list.AddPolyline(tick, 3, IM_COL32_WHITE, ImDrawFlags_None, size * 0.14f);
   }

   return size + ImGui::GetStyle().ItemInnerSpacing.x;
}

void drawItem(ImDrawList& draw_list, const TreemapItem& item, const TreemapRectangle& rectangle, bool hovered)
{
   const auto min = toMin(rectangle);
   const auto max = toMax(rectangle);
   const auto light = ImGui::GetColorU32(scaleColor(item._color, 1.0f + cushion_highlight));
   const auto mid = ImGui::GetColorU32(item._color);
   const auto dark = ImGui::GetColorU32(scaleColor(item._color, 1.0f - cushion_shadow));
   draw_list.AddRectFilledMultiColor(min, max, light, mid, dark, mid);

   const auto selected = (item._worktree != nullptr) && item._worktree->_selected;
   if (selected || hovered)
   {
      constexpr auto highlight_thickness = 2.0f;
      draw_list.AddRect(min, max, IM_COL32_WHITE, 0.0f, 0, highlight_thickness);
   }
   else
   {
      draw_list.AddRect(min, max, item_border);
   }

   const auto line_height = ImGui::GetTextLineHeight();
   if ((rectangle._width <= minimum_label_width) || (rectangle._height <= line_height))
   {
      return;
   }

   auto label_x = min.x + group_padding * 2.0f;
   if (item._worktree != nullptr)
   {
      label_x += drawCheckbox(draw_list, ImVec2{label_x, min.y + group_padding}, selected);
   }

   draw_list.PushClipRect(min, max, true);
   draw_list.AddText(ImVec2{label_x, min.y + group_padding}, item_label, item._label.c_str());
   draw_list.PopClipRect();
}

void drawItemTooltip(const TreemapGroup& group, const TreemapItem& item)
{
   ImGui::BeginTooltip();
   ImGui::TextUnformatted(item._label.c_str());
   ImGui::TextDisabled("%s", group._label.c_str());
   ImGui::Text("%s, %s", Formatting::formatSize(item._size_bytes).c_str(), item._detail.c_str());
   if (item._worktree != nullptr)
   {
      ImGui::TextDisabled("Click to %s it for removal", item._worktree->_selected ? "untick" : "tick");
   }
   ImGui::EndTooltip();
}
}  // namespace

SpacePanel::SpacePanel(RemovalDialog& removal_dialog) : _removal_dialog(removal_dialog)
{
}

void SpacePanel::drawSelectionBar(Inventory& inventory, const CleanupSettings& settings)
{
   std::vector<std::filesystem::path> selected;
   uint64_t selected_bytes = 0;
   for (const auto& worktree : inventory.worktrees())
   {
      if (worktree._selected && settings.isShown(worktree))
      {
         selected.push_back(worktree._path);
         selected_bytes += worktree._size_bytes.value_or(0);
      }
   }

   ImGui::AlignTextToFramePadding();
   if (selected.empty())
   {
      ImGui::TextDisabled("Tick worktree boxes in the map to remove them. Right-click a list entry to tick its old and safe worktrees.");
      ImGui::SameLine();
      ImGui::Dummy(ImVec2{0.0f, ImGui::GetFrameHeight()});
      return;
   }

   // a tinted strip, so the next step stands out from the legend above it
   const auto& style = ImGui::GetStyle();
   const auto strip_height = ImGui::GetFrameHeight() + style.WindowPadding.y;
   ImGui::PushStyleColor(ImGuiCol_ChildBg, selection_strip_color);
   ImGui::BeginChild("selection", ImVec2{0.0f, strip_height}, ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
   ImGui::PopStyleColor();
   ImGui::SetCursorPosY((strip_height - ImGui::GetFrameHeight()) * 0.5f);
   ImGui::AlignTextToFramePadding();
   ImGui::Text(
      "%s ticked  ·  %s will be freed",
      Formatting::formatCount(static_cast<int32_t>(selected.size()), "worktree", "worktrees").c_str(),
      Formatting::formatSize(selected_bytes).c_str()
   );

   const auto delete_label = UiStyle::withIcon(
      UiStyle::Icon::remove,
      std::format(
         "Delete {} ({})...",
         Formatting::formatCount(static_cast<int32_t>(selected.size()), "folder", "folders"),
         Formatting::formatSize(selected_bytes)
      )
         .c_str()
   );
   const auto untick_label = UiStyle::withIcon(UiStyle::Icon::select_none, "Untick all");
   ImGui::SameLine();
   UiWidgets::alignRight(UiWidgets::buttonWidth(delete_label.c_str()) + UiWidgets::buttonWidth(untick_label.c_str()) + style.ItemSpacing.x);
   if (ImGui::Button(untick_label.c_str()))
   {
      for (auto& worktree : inventory.worktrees())
      {
         worktree._selected = false;
      }
   }

   ImGui::SameLine();
   if (UiWidgets::coloredButton(delete_label.c_str(), UiStyle::danger_button_color))
   {
      _removal_dialog.request(selected);
   }
   UiWidgets::tooltip("Asks first and lists what each worktree would lose, then deletes the folders.");
   ImGui::EndChild();
}

void SpacePanel::draw(Inventory& inventory, const CleanupSettings& settings, UiLayout& layout)
{
   auto guard = inventory.lock();
   SpaceTotals totals;
   auto groups = collectGroups(inventory, settings, totals);

   UiWidgets::heading(std::format("Disk space  ·  {}", Formatting::formatSize(totals.all())).c_str());
   ImGui::TextDisabled("Worktrees, repository stores and caches, grouped by repository. Larger boxes take more space.");
   ImGui::Spacing();
   drawLegend(totals);
   drawSelectionBar(inventory, settings);
   ImGui::Spacing();

   if (groups.empty())
   {
      UiWidgets::emptyState("Nothing measured yet", "Sizes appear while folders are measured.");
      return;
   }

   const auto font = ImGui::GetFontSize();
   const auto available = ImGui::GetContentRegionAvail();
   const auto splitter = UiWidgets::splitterThickness();
   const auto maximum_list = std::max(font * minimum_list_height, available.y - font * minimum_treemap_height - splitter);
   const auto list_height = std::clamp(layout._space_list_height * font, font * minimum_list_height, maximum_list);
   std::string hovered_group;

   const auto flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_BordersOuterH |
                      ImGuiTableFlags_Resizable | ImGuiTableFlags_Hideable;
   if (ImGui::BeginTable("groups", ListColumnCount, flags, ImVec2{0.0f, list_height}))
   {
      ImGui::TableSetupScrollFreeze(0, 1);
      ImGui::TableSetupColumn("Repository or cache", ImGuiTableColumnFlags_WidthStretch, 3.0f);
      ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableSetupColumn("Share", ImGuiTableColumnFlags_WidthStretch, 1.0f);
      ImGui::TableSetupColumn("Worktrees", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableSetupColumn("Old and safe", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableHeadersRow();

      for (const auto& group : groups)
      {
         ImGui::PushID(group._label.c_str());
         ImGui::TableNextRow();
         ImGui::TableSetColumnIndex(ListColumnName);
         ImGui::Selectable(group._label.c_str(), group._label == _highlighted_group, ImGuiSelectableFlags_SpanAllColumns);
         if (ImGui::IsItemHovered())
         {
            hovered_group = group._label;
         }

         if (ImGui::BeginPopupContextItem("group_menu"))
         {
            if (ImGui::MenuItem(
                   UiStyle::withIcon(UiStyle::Icon::check, "Select old and safe worktrees here").c_str(),
                   nullptr,
                   false,
                   group._candidate_bytes > 0
                ))
            {
               selectCandidates(settings, group);
            }

            if (ImGui::MenuItem(
                   UiStyle::withIcon(UiStyle::Icon::open_folder, "Open folder").c_str(), nullptr, false, !group._folder.empty()
                ))
            {
               ShellActions::openInFileManager(group._folder);
            }
            ImGui::EndPopup();
         }

         ImGui::TableSetColumnIndex(ListColumnSize);
         const auto size_text = Formatting::formatSize(group._size_bytes);
         UiWidgets::alignRight(ImGui::CalcTextSize(size_text.c_str()).x);
         ImGui::TextUnformatted(size_text.c_str());

         ImGui::TableSetColumnIndex(ListColumnShare);
         const auto share =
            static_cast<float>(static_cast<double>(group._size_bytes) / static_cast<double>(std::max<uint64_t>(totals.all(), 1)));
         // without vertical padding the bar is as tall as the text, so every row keeps the same height
         ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ImGui::GetStyle().FramePadding.x, 0.0f});
         ImGui::ProgressBar(share, ImVec2{-FLT_MIN, ImGui::GetTextLineHeight()}, std::format("{:.1f} %", share * 100.0f).c_str());
         ImGui::PopStyleVar();

         ImGui::TableSetColumnIndex(ListColumnWorktrees);
         ImGui::Text("%d", group._worktree_count);

         ImGui::TableSetColumnIndex(ListColumnCandidates);
         if (group._candidate_bytes > 0)
         {
            ImGui::TextColored(UiStyle::cleanup_candidate_color, "%s", Formatting::formatSize(group._candidate_bytes).c_str());
         }
         else
         {
            ImGui::TextDisabled("-");
         }
         ImGui::PopID();
      }
      ImGui::EndTable();
   }

   if (const auto dragged = UiWidgets::splitter("##space_splitter", UiWidgets::SplitterDirection::Horizontal, available.x); dragged != 0.0f)
   {
      layout._space_list_height = (list_height + dragged) / font;
   }

   const auto origin = ImGui::GetCursorScreenPos();
   const auto treemap_size = ImGui::GetContentRegionAvail();
   if ((treemap_size.x <= 0.0f) || (treemap_size.y <= 0.0f))
   {
      _highlighted_group = hovered_group;
      return;
   }

   ImGui::InvisibleButton("treemap", treemap_size);
   const auto canvas_hovered = ImGui::IsItemHovered();
   const auto clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
   const auto mouse = ImGui::GetMousePos();
   auto& draw_list = *ImGui::GetWindowDrawList();

   std::vector<double> group_weights;
   for (const auto& group : groups)
   {
      group_weights.push_back(static_cast<double>(group._size_bytes));
   }

   const auto group_rectangles = layoutTreemap(group_weights, {origin.x, origin.y, treemap_size.x, treemap_size.y});
   const auto header_height = ImGui::GetTextLineHeight();
   for (auto group_index = 0u; group_index < groups.size(); ++group_index)
   {
      const auto& group = groups[group_index];
      const auto& outer = group_rectangles[group_index];
      draw_list.AddRectFilled(toMin(outer), toMax(outer), group_background);
      if (canvas_hovered && contains(outer, mouse))
      {
         hovered_group = group._label;
      }

      auto inner = TreemapRectangle{
         outer._x + group_padding, outer._y + group_padding, outer._width - 2 * group_padding, outer._height - 2 * group_padding
      };
      if ((outer._height > header_height * 3) && (outer._width > minimum_label_width))
      {
         const auto header = std::format("{}  {}", group._label, Formatting::formatSize(group._size_bytes));
         draw_list.PushClipRect(toMin(outer), toMax(outer), true);
         draw_list.AddText(ImVec2{inner._x + group_padding, inner._y}, group_label, header.c_str());
         draw_list.PopClipRect();
         inner._y += header_height;
         inner._height -= header_height;
      }

      std::vector<double> item_weights;
      for (const auto& item : group._items)
      {
         item_weights.push_back(static_cast<double>(item._size_bytes));
      }

      const auto item_rectangles = layoutTreemap(item_weights, inner);
      for (auto item_index = 0u; item_index < group._items.size(); ++item_index)
      {
         const auto& item = group._items[item_index];
         const auto& rectangle = item_rectangles[item_index];
         const auto hovered = canvas_hovered && contains(rectangle, mouse);
         drawItem(draw_list, item, rectangle, hovered);

         if (!hovered)
         {
            continue;
         }

         drawItemTooltip(group, item);
         if (clicked && (item._worktree != nullptr) && !item._worktree->_busy)
         {
            item._worktree->_selected = !item._worktree->_selected;
         }
      }

      const auto highlighted = (group._label == _highlighted_group);
      constexpr auto highlight_thickness = 2.0f;
      draw_list.AddRect(
         toMin(outer),
         toMax(outer),
         highlighted ? ImGui::GetColorU32(UiStyle::accent_color) : group_border,
         0.0f,
         0,
         highlighted ? highlight_thickness : 1.0f
      );
   }

   _highlighted_group = hovered_group;
}
