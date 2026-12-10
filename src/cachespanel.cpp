#include "cachespanel.h"

#include <format>

#include "formatting.h"
#include "imgui.h"
#include "pathutils.h"
#include "shellactions.h"
#include "uistyle.h"
#include "uiwidgets.h"

namespace
{
struct CacheRequest
{
   std::filesystem::path _cache_path;
   size_t _action_index = 0;
};

/// \brief one cache as a card: name, size, folder, the last result and a button per action.
void drawCacheCard(const CacheLocation& cache, CacheRequest& request)
{
   const auto& style = ImGui::GetStyle();
   ImGui::PushID(PathUtils::toUtf8(cache._path).c_str());
   ImGui::PushStyleColor(ImGuiCol_ChildBg, UiStyle::card_color);
   ImGui::BeginChild("card", ImVec2{0.0f, 0.0f}, ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
   ImGui::PopStyleColor();

   UiWidgets::statusDot(UiStyle::cache_color);
   ImGui::SameLine();
   UiWidgets::heading(cache._name.c_str());
   ImGui::SameLine();
   const auto size = cache._size_bytes.has_value() ? Formatting::formatSize(*cache._size_bytes) : std::string{"measuring..."};
   ImGui::PushFont(UiStyle::headingFont());
   UiWidgets::alignRight(ImGui::CalcTextSize(size.c_str()).x);
   ImGui::TextUnformatted(size.c_str());
   ImGui::PopFont();

   ImGui::TextDisabled("%s", PathUtils::toUtf8(cache._path).c_str());
   ImGui::SameLine();
   if (ImGui::SmallButton(UiStyle::iconOr(UiStyle::Icon::open_folder, "open")))
   {
      ShellActions::openInFileManager(cache._path);
   }
   UiWidgets::tooltip("Open the folder");

   ImGui::Dummy(ImVec2{0.0f, style.ItemSpacing.y * 0.5f});
   ImGui::BeginDisabled(cache._busy);
   for (auto action_index = 0u; action_index < cache._actions.size(); ++action_index)
   {
      const auto& action = cache._actions[action_index];
      if (action_index > 0)
      {
         ImGui::SameLine();
      }

      if (ImGui::Button(action._label.c_str()))
      {
         request = {cache._path, action_index};
      }
      UiWidgets::tooltip(action._description.c_str());
   }
   ImGui::EndDisabled();

   ImGui::SameLine(0.0f, ImGui::GetFontSize());
   ImGui::AlignTextToFramePadding();
   if (cache._busy)
   {
      UiWidgets::spinner(UiStyle::accent_color);
      ImGui::SameLine();
      ImGui::TextDisabled("working...");
   }
   else if (cache._last_failed)
   {
      ImGui::TextColored(UiStyle::error_color, "%s", cache._last_result.c_str());
   }
   else
   {
      ImGui::TextDisabled("%s", cache._last_result.c_str());
   }

   ImGui::EndChild();
   ImGui::PopID();
}
}  // namespace

void CachesPanel::draw(Inventory& inventory)
{
   CacheRequest request;
   {
      auto guard = inventory.lock();
      const auto& caches = inventory.caches();
      uint64_t total = 0;
      for (const auto& cache : caches)
      {
         total += cache._size_bytes.value_or(0);
      }

      UiWidgets::heading(std::format("Caches  ·  {}", Formatting::formatSize(total)).c_str());
      ImGui::TextDisabled("Download caches of package tools. Clearing them is safe: the tools download again what they need.");
      ImGui::Spacing();

      if (caches.empty())
      {
         UiWidgets::emptyState("No caches found", "uv, pip, npm and pre-commit caches appear here when the tools are installed.");
         return;
      }

      ImGui::BeginChild("cards");
      for (const auto& cache : caches)
      {
         drawCacheCard(cache, request);
         ImGui::Spacing();
      }
      ImGui::EndChild();
   }

   // the action takes the inventory lock itself
   if (!request._cache_path.empty())
   {
      inventory.runCacheAction(request._cache_path, request._action_index);
   }
}
