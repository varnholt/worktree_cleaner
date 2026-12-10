#include "uilayout.h"

#include <algorithm>
#include <charconv>
#include <optional>
#include <string_view>

#include "imgui.h"
#include "imgui_internal.h"

namespace
{
constexpr auto settings_type_name = "Layout";
constexpr auto settings_entry_name = "Main";
constexpr auto view_count = 4;

struct SettingsTargets
{
   UiLayout* _layout = nullptr;
   CleanupSettings* _cleanup_settings = nullptr;
};

SettingsTargets targets;

void* openEntry(ImGuiContext*, ImGuiSettingsHandler*, const char*)
{
   return &targets;
}

template <typename Number>
std::optional<Number> parseNumber(std::string_view text)
{
   Number value{};
   const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
   if ((error != std::errc{}) || (end != text.data() + text.size()))
   {
      return std::nullopt;
   }
   return value;
}

void readLine(ImGuiContext*, ImGuiSettingsHandler*, void*, const char* line)
{
   const auto text = std::string_view{line};
   const auto separator = text.find('=');
   if (separator == std::string_view::npos)
   {
      return;
   }

   const auto key = text.substr(0, separator);
   const auto value = text.substr(separator + 1);
   auto& layout = *targets._layout;
   auto& cleanup = *targets._cleanup_settings;
   const auto number = parseNumber<float>(value);
   const auto integer = parseNumber<int32_t>(value);

   if ((key == "Zoom") && number.has_value())
   {
      layout._zoom = std::clamp(*number, UiLayout::minimum_zoom, UiLayout::maximum_zoom);
   }
   else if ((key == "SidebarWidth") && number.has_value())
   {
      layout._sidebar_width = *number;
   }
   else if ((key == "DetailsWidth") && number.has_value())
   {
      layout._details_width = *number;
   }
   else if ((key == "LogHeight") && number.has_value())
   {
      layout._log_height = *number;
   }
   else if ((key == "SpaceListHeight") && number.has_value())
   {
      layout._space_list_height = *number;
   }
   else if ((key == "LogVisible") && integer.has_value())
   {
      layout._log_visible = (*integer != 0);
   }
   else if ((key == "View") && integer.has_value())
   {
      layout._view = static_cast<View>(std::clamp(*integer, 0, view_count - 1));
   }
   else if ((key == "InactiveDays") && integer.has_value())
   {
      cleanup._inactive_days = std::max(1, *integer);
   }
   else if ((key == "IncludeOtherWorktrees") && integer.has_value())
   {
      cleanup._include_other_worktrees = (*integer != 0);
   }
}

void writeAll(ImGuiContext*, ImGuiSettingsHandler* handler, ImGuiTextBuffer* buffer)
{
   const auto& layout = *targets._layout;
   const auto& cleanup = *targets._cleanup_settings;
   buffer->appendf("[%s][%s]\n", handler->TypeName, settings_entry_name);
   buffer->appendf("Zoom=%.2f\n", layout._zoom);
   buffer->appendf("SidebarWidth=%.2f\n", layout._sidebar_width);
   buffer->appendf("DetailsWidth=%.2f\n", layout._details_width);
   buffer->appendf("LogHeight=%.2f\n", layout._log_height);
   buffer->appendf("SpaceListHeight=%.2f\n", layout._space_list_height);
   buffer->appendf("LogVisible=%d\n", layout._log_visible ? 1 : 0);
   buffer->appendf("View=%d\n", static_cast<int>(layout._view));
   buffer->appendf("InactiveDays=%d\n", cleanup._inactive_days);
   buffer->appendf("IncludeOtherWorktrees=%d\n", cleanup._include_other_worktrees ? 1 : 0);
   buffer->append("\n");
}
}  // namespace

void registerLayoutSettings(UiLayout& layout, CleanupSettings& cleanup_settings)
{
   targets = {&layout, &cleanup_settings};

   ImGuiSettingsHandler handler;
   handler.TypeName = settings_type_name;
   handler.TypeHash = ImHashStr(settings_type_name);
   handler.ReadOpenFn = openEntry;
   handler.ReadLineFn = readLine;
   handler.WriteAllFn = writeAll;
   ImGui::AddSettingsHandler(&handler);
}
