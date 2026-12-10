#include "uiwidgets.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numbers>

#include "imgui_internal.h"
#include "uistyle.h"

namespace
{
constexpr auto splitter_thickness_in_font_sizes = 0.4f;
constexpr auto spinner_segments = 24;
constexpr auto spinner_arc_share = 0.7f;  // part of the circle the arc covers
constexpr auto spinner_turns_per_second = 1.2f;
constexpr auto status_dot_share = 0.5f;  // dot diameter in parts of the line height
constexpr auto filter_buffer_size = 256;

ImVec4 brighten(const ImVec4& color, float amount)
{
   return {std::min(1.0f, color.x + amount), std::min(1.0f, color.y + amount), std::min(1.0f, color.z + amount), color.w};
}
}  // namespace

namespace UiWidgets
{

float splitterThickness()
{
   return ImGui::GetFontSize() * splitter_thickness_in_font_sizes;
}

float splitter(const char* id, SplitterDirection direction, float length)
{
   const auto thickness = splitterThickness();
   const auto vertical = (direction == SplitterDirection::Vertical);
   const auto size = vertical ? ImVec2{thickness, length} : ImVec2{length, thickness};

   const auto position = ImGui::GetCursorScreenPos();
   ImGui::InvisibleButton(id, size);
   const auto hovered = ImGui::IsItemHovered();
   const auto active = ImGui::IsItemActive();
   if (hovered || active)
   {
      ImGui::SetMouseCursor(vertical ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
   }

   const auto color = ImGui::GetColorU32(active ? ImGuiCol_SeparatorActive : (hovered ? ImGuiCol_SeparatorHovered : ImGuiCol_Separator));
   const auto line_width = (hovered || active) ? 2.0f : 1.0f;
   auto& draw_list = *ImGui::GetWindowDrawList();
   if (vertical)
   {
      const auto x = position.x + thickness * 0.5f;
      draw_list.AddLine(ImVec2{x, position.y}, ImVec2{x, position.y + length}, color, line_width);
   }
   else
   {
      const auto y = position.y + thickness * 0.5f;
      draw_list.AddLine(ImVec2{position.x, y}, ImVec2{position.x + length, y}, color, line_width);
   }

   if (!active)
   {
      return 0.0f;
   }

   const auto delta = ImGui::GetIO().MouseDelta;
   return vertical ? delta.x : delta.y;
}

void spinner(const ImVec4& color)
{
   const auto line_height = ImGui::GetTextLineHeight();
   const auto radius = line_height * 0.35f;
   const auto position = ImGui::GetCursorScreenPos();
   const auto center = ImVec2{position.x + line_height * 0.5f, position.y + line_height * 0.5f};
   ImGui::Dummy(ImVec2{line_height, line_height});

   const auto full_turn = 2.0f * std::numbers::pi_v<float>;
   const auto start = static_cast<float>(ImGui::GetTime()) * spinner_turns_per_second * full_turn;
   auto& draw_list = *ImGui::GetWindowDrawList();
   draw_list.PathClear();
   for (auto segment = 0; segment <= spinner_segments; ++segment)
   {
      const auto angle = start + full_turn * spinner_arc_share * static_cast<float>(segment) / spinner_segments;
      draw_list.PathLineTo(ImVec2{center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius});
   }
   draw_list.PathStroke(ImGui::GetColorU32(color), 0, line_height * 0.12f);
}

void statusDot(const ImVec4& color)
{
   const auto line_height = ImGui::GetTextLineHeight();
   // text on this line may have been moved down to sit centered next to buttons; the dot follows it
   const auto text_offset = ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset;
   const auto position = ImGui::GetCursorScreenPos();
   ImGui::Dummy(ImVec2{line_height * 0.6f, line_height});
   ImGui::GetWindowDrawList()->AddCircleFilled(
      ImVec2{position.x + line_height * 0.3f, position.y + text_offset + line_height * 0.5f},
      line_height * status_dot_share * 0.5f,
      ImGui::GetColorU32(color)
   );
}

bool coloredButton(const char* label, const ImVec4& color, const ImVec2& size)
{
   ImGui::PushStyleColor(ImGuiCol_Button, color);
   ImGui::PushStyleColor(ImGuiCol_ButtonHovered, brighten(color, 0.08f));
   ImGui::PushStyleColor(ImGuiCol_ButtonActive, brighten(color, 0.14f));
   const auto pressed = ImGui::Button(label, size);
   ImGui::PopStyleColor(3);
   return pressed;
}

void heading(const char* text)
{
   ImGui::PushFont(UiStyle::headingFont());
   ImGui::TextUnformatted(text);
   ImGui::PopFont();
}

void emptyState(const char* title, const char* hint)
{
   const auto available = ImGui::GetContentRegionAvail();
   const auto origin = ImGui::GetCursorPos();
   ImGui::PushFont(UiStyle::headingFont());
   const auto title_size = ImGui::CalcTextSize(title);
   ImGui::PopFont();
   const auto hint_size = ImGui::CalcTextSize(hint);
   const auto block_height = title_size.y + ImGui::GetStyle().ItemSpacing.y + hint_size.y;

   ImGui::SetCursorPos(ImVec2{origin.x + (available.x - title_size.x) * 0.5f, origin.y + (available.y - block_height) * 0.4f});
   heading(title);
   ImGui::SetCursorPosX(origin.x + (available.x - hint_size.x) * 0.5f);
   ImGui::TextDisabled("%s", hint);
}

void statCard(const char* caption, const std::string& value, const ImVec4& accent, float width)
{
   const auto& style = ImGui::GetStyle();
   const auto height = ImGui::GetTextLineHeight() + ImGui::GetFontSize() * 1.3f + style.FramePadding.y * 3.0f;
   const auto position = ImGui::GetCursorScreenPos();
   auto& draw_list = *ImGui::GetWindowDrawList();
   draw_list.AddRectFilled(
      position, ImVec2{position.x + width, position.y + height}, ImGui::GetColorU32(UiStyle::card_color), style.FrameRounding
   );
   draw_list.AddRectFilled(
      position,
      ImVec2{position.x + style.FrameRounding * 0.6f, position.y + height},
      ImGui::GetColorU32(accent),
      style.FrameRounding,
      ImDrawFlags_RoundCornersLeft
   );

   const auto text_x = position.x + style.FramePadding.x * 1.6f;
   draw_list.AddText(ImVec2{text_x, position.y + style.FramePadding.y}, ImGui::GetColorU32(ImGuiCol_TextDisabled), caption);
   draw_list.AddText(
      UiStyle::headingFont(),
      UiStyle::headingFont()->FontSize,
      ImVec2{text_x, position.y + style.FramePadding.y * 1.5f + ImGui::GetTextLineHeight()},
      ImGui::GetColorU32(ImGuiCol_Text),
      value.c_str()
   );
   ImGui::Dummy(ImVec2{width, height});
}

void alignRight(float item_width)
{
   const auto right_edge = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
   ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), right_edge - item_width));
}

float buttonWidth(const char* label)
{
   return ImGui::CalcTextSize(label, nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
}

bool searchBox(const char* id, const char* hint, std::string& text, float width)
{
   char buffer[filter_buffer_size] = {};
   text.copy(buffer, sizeof(buffer) - 1);
   const auto full_hint = UiStyle::withIcon(UiStyle::Icon::search, hint);
   ImGui::SetNextItemWidth(width);
   if (!ImGui::InputTextWithHint(id, full_hint.c_str(), buffer, sizeof(buffer)))
   {
      return false;
   }

   text = buffer;
   return true;
}

void rightAlignedText(const std::string& text)
{
   alignRight(ImGui::CalcTextSize(text.c_str()).x);
   ImGui::TextUnformatted(text.c_str());
}

bool matchesFilter(const std::string& text, const std::string& filter)
{
   const auto lower = [](char a, char b)
   { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); };
   return filter.empty() || !std::ranges::search(text, filter, lower).empty();
}

void tooltip(const char* text)
{
   if (ImGui::BeginItemTooltip())
   {
      ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
      ImGui::TextUnformatted(text);
      ImGui::PopTextWrapPos();
      ImGui::EndTooltip();
   }
}

}  // namespace UiWidgets
