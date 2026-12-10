#include "removaldialog.h"

#include <algorithm>
#include <format>

#include "formatting.h"
#include "imgui.h"
#include "pathutils.h"
#include "uistyle.h"
#include "uiwidgets.h"

namespace
{
// sizes in font heights
constexpr auto confirmation_width = 52.0f;
constexpr auto confirmation_list_lines = 12.0f;

constexpr auto dialog_title = "Remove worktrees";
}  // namespace

void RemovalDialog::request(std::vector<std::filesystem::path> paths)
{
   _pending_removal = std::move(paths);
   _accepts_losing_work = false;
   _open_confirmation = true;
}

void RemovalDialog::draw(Inventory& inventory)
{
   std::vector<std::filesystem::path> confirmed_removals;
   {
      auto guard = inventory.lock();
      drawModal(inventory, confirmed_removals);
   }

   // removal takes the inventory lock itself
   if (!confirmed_removals.empty())
   {
      inventory.removeWorktrees(confirmed_removals);
   }
}

void RemovalDialog::drawModal(Inventory& inventory, std::vector<std::filesystem::path>& confirmed_removals)
{
   if (_open_confirmation)
   {
      ImGui::OpenPopup(dialog_title);
      _open_confirmation = false;
   }

   const auto font = ImGui::GetFontSize();
   ImGui::SetNextWindowSize(ImVec2{font * confirmation_width, 0.0f}, ImGuiCond_Appearing);
   ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2{0.5f, 0.5f});
   ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{font * 1.2f, font * 1.0f});
   const auto open = ImGui::BeginPopupModal(dialog_title, nullptr, ImGuiWindowFlags_NoTitleBar);
   ImGui::PopStyleVar();
   if (!open)
   {
      return;
   }

   const auto& worktrees = inventory.worktrees();
   std::vector<const Worktree*> targets;
   uint64_t total_bytes = 0;
   auto losing_work = 0;
   for (const auto& path : _pending_removal)
   {
      if (const auto* worktree = findWorktree(worktrees, path); (worktree != nullptr) && !worktree->_busy)
      {
         targets.push_back(worktree);
         total_bytes += worktree->_size_bytes.value_or(0);
         losing_work += isSafeToRemove(*worktree) ? 0 : 1;
      }
   }

   UiWidgets::heading(std::format("Remove {} {}?", targets.size(), (targets.size() == 1) ? "worktree" : "worktrees").c_str());
   ImGui::TextDisabled("This frees about %s. Deleted folders do not go to the recycle bin.", Formatting::formatSize(total_bytes).c_str());
   ImGui::Spacing();

   const auto list_height = std::min(
      ImGui::GetFrameHeightWithSpacing() * (static_cast<float>(targets.size()) + 1.0f),
      ImGui::GetTextLineHeightWithSpacing() * confirmation_list_lines
   );
   const auto table_flags =
      ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_SizingStretchProp;
   if (ImGui::BeginTable("targets", 2, table_flags, ImVec2{0.0f, list_height}))
   {
      ImGui::TableSetupScrollFreeze(0, 1);
      ImGui::TableSetupColumn("Folder", ImGuiTableColumnFlags_WidthStretch, 2.0f);
      ImGui::TableSetupColumn("What is lost", ImGuiTableColumnFlags_WidthStretch, 1.2f);
      ImGui::TableHeadersRow();
      for (const auto* worktree : targets)
      {
         const auto safe = isSafeToRemove(*worktree);
         ImGui::TableNextRow();
         ImGui::TableNextColumn();
         UiWidgets::statusDot(safe ? UiStyle::safe_color : UiStyle::unsafe_color);
         ImGui::SameLine();
         ImGui::TextUnformatted(PathUtils::toUtf8(worktree->_path).c_str());
         ImGui::SetItemTooltip("%s", PathUtils::toUtf8(worktree->_path).c_str());
         ImGui::TableNextColumn();
         if (!safe)
         {
            ImGui::TextColored(UiStyle::unsafe_color, "%s", describeState(*worktree).c_str());
         }
         else if (worktree->_unstaged_files > 0)
         {
            ImGui::TextDisabled("%s", Formatting::formatCount(worktree->_unstaged_files, "unstaged file", "unstaged files").c_str());
         }
         else
         {
            ImGui::TextDisabled("nothing");
         }
      }
      ImGui::EndTable();
   }

   ImGui::Spacing();
   ImGui::PushTextWrapPos(0.0f);
   ImGui::TextDisabled(
      "Claude and Codex branches are deleted too when all their commits also exist on another branch or a remote. Branches with commits "
      "found only there are kept."
   );
   ImGui::PopTextWrapPos();

   if (losing_work > 0)
   {
      ImGui::Spacing();
      ImGui::PushStyleColor(ImGuiCol_Text, UiStyle::unsafe_color);
      ImGui::TextUnformatted(
         UiStyle::withIcon(UiStyle::Icon::warning, std::format("{} of these hold work that exists nowhere else.", losing_work).c_str())
            .c_str()
      );
      ImGui::PopStyleColor();
      ImGui::Checkbox("I understand that this work will be lost", &_accepts_losing_work);
   }

   ImGui::Spacing();
   const auto remove_label = std::format("Remove {}", targets.size());
   const auto buttons_width =
      UiWidgets::buttonWidth("Cancel") + UiWidgets::buttonWidth(remove_label.c_str()) + ImGui::GetStyle().ItemSpacing.x;
   UiWidgets::alignRight(buttons_width);
   if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape))
   {
      _pending_removal.clear();
      ImGui::CloseCurrentPopup();
   }

   ImGui::SameLine();
   ImGui::BeginDisabled(targets.empty() || ((losing_work > 0) && !_accepts_losing_work));
   if (UiWidgets::coloredButton(remove_label.c_str(), UiStyle::danger_button_color))
   {
      for (const auto* worktree : targets)
      {
         confirmed_removals.push_back(worktree->_path);
      }
      _pending_removal.clear();
      ImGui::CloseCurrentPopup();
   }
   ImGui::EndDisabled();

   ImGui::EndPopup();
}
