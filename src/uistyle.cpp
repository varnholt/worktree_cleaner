#include "uistyle.h"

#include <filesystem>

namespace
{
constexpr auto base_font_size = 16.0f;
constexpr auto heading_font_factor = 1.3f;
constexpr auto icon_font_factor = 0.9f;       // the icon glyphs fill their box more than letters do
constexpr auto icon_baseline_offset = 0.18f;  // MDL2 glyphs sit high on the Segoe UI baseline, in parts of the font size
constexpr auto regular_font_path = "C:\\Windows\\Fonts\\segoeui.ttf";
constexpr auto heading_font_path = "C:\\Windows\\Fonts\\seguisb.ttf";
constexpr auto icon_font_path = "C:\\Windows\\Fonts\\segmdl2.ttf";
constexpr ImWchar icon_glyph_ranges[] = {0xE700, 0xEDFF, 0};

ImFont* heading_font = nullptr;
bool icons_loaded = false;

ImFont* addFont(const char* path, float size)
{
   if (!std::filesystem::exists(path))
   {
      return nullptr;
   }

   return ImGui::GetIO().Fonts->AddFontFromFileTTF(path, size);
}

bool mergeIcons(float size)
{
   if (!std::filesystem::exists(icon_font_path))
   {
      return false;
   }

   ImFontConfig config;
   config.MergeMode = true;
   config.PixelSnapH = true;
   config.GlyphOffset.y = size * icon_baseline_offset;
   return ImGui::GetIO().Fonts->AddFontFromFileTTF(icon_font_path, size * icon_font_factor, &config, icon_glyph_ranges) != nullptr;
}

void loadFonts(float scale)
{
   auto& io = ImGui::GetIO();
   io.Fonts->Clear();

   const auto size = base_font_size * scale;
   if (addFont(regular_font_path, size) == nullptr)
   {
      io.Fonts->AddFontDefault();
      icons_loaded = false;
   }
   else
   {
      icons_loaded = mergeIcons(size);
   }

   const auto heading_size = size * heading_font_factor;
   heading_font = addFont(heading_font_path, heading_size);
   if ((heading_font != nullptr) && icons_loaded)
   {
      mergeIcons(heading_size);
   }
}

void applyColors(ImGuiStyle& style)
{
   ImGui::StyleColorsDark(&style);
   auto* colors = style.Colors;
   const auto border = ImVec4{0.20f, 0.21f, 0.24f, 1.0f};
   colors[ImGuiCol_Text] = ImVec4{0.90f, 0.91f, 0.93f, 1.0f};
   colors[ImGuiCol_TextDisabled] = UiStyle::muted_text_color;
   colors[ImGuiCol_WindowBg] = UiStyle::window_color;
   colors[ImGuiCol_ChildBg] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
   colors[ImGuiCol_PopupBg] = ImVec4{0.13f, 0.14f, 0.16f, 0.98f};
   colors[ImGuiCol_Border] = border;
   colors[ImGuiCol_FrameBg] = ImVec4{0.16f, 0.17f, 0.19f, 1.0f};
   colors[ImGuiCol_FrameBgHovered] = ImVec4{0.20f, 0.21f, 0.24f, 1.0f};
   colors[ImGuiCol_FrameBgActive] = ImVec4{0.23f, 0.25f, 0.29f, 1.0f};
   colors[ImGuiCol_Button] = ImVec4{0.19f, 0.20f, 0.23f, 1.0f};
   colors[ImGuiCol_ButtonHovered] = ImVec4{0.25f, 0.27f, 0.31f, 1.0f};
   colors[ImGuiCol_ButtonActive] = ImVec4{0.29f, 0.31f, 0.36f, 1.0f};
   colors[ImGuiCol_Header] = ImVec4{0.20f, 0.29f, 0.45f, 0.75f};
   colors[ImGuiCol_HeaderHovered] = ImVec4{0.22f, 0.32f, 0.50f, 0.55f};
   colors[ImGuiCol_HeaderActive] = ImVec4{0.24f, 0.36f, 0.56f, 0.90f};
   colors[ImGuiCol_CheckMark] = ImVec4{0.45f, 0.68f, 1.0f, 1.0f};
   colors[ImGuiCol_SliderGrab] = UiStyle::accent_color;
   colors[ImGuiCol_SliderGrabActive] = ImVec4{0.40f, 0.62f, 1.0f, 1.0f};
   colors[ImGuiCol_Separator] = border;
   colors[ImGuiCol_SeparatorHovered] = UiStyle::accent_color;
   colors[ImGuiCol_SeparatorActive] = UiStyle::accent_color;
   colors[ImGuiCol_TableHeaderBg] = ImVec4{0.14f, 0.15f, 0.17f, 1.0f};
   colors[ImGuiCol_TableBorderStrong] = border;
   colors[ImGuiCol_TableBorderLight] = ImVec4{0.16f, 0.17f, 0.19f, 1.0f};
   colors[ImGuiCol_TableRowBg] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
   colors[ImGuiCol_TableRowBgAlt] = ImVec4{1.0f, 1.0f, 1.0f, 0.022f};
   colors[ImGuiCol_PlotHistogram] = UiStyle::accent_color;
   colors[ImGuiCol_ModalWindowDimBg] = ImVec4{0.0f, 0.0f, 0.0f, 0.55f};
   colors[ImGuiCol_ScrollbarBg] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
   colors[ImGuiCol_NavHighlight] = UiStyle::accent_color;
}

void applySizes(ImGuiStyle& style, float scale)
{
   style.WindowPadding = ImVec2{12.0f, 10.0f};
   style.FramePadding = ImVec2{9.0f, 5.0f};
   style.CellPadding = ImVec2{8.0f, 5.0f};
   style.ItemSpacing = ImVec2{8.0f, 7.0f};
   style.ItemInnerSpacing = ImVec2{6.0f, 5.0f};
   style.ScrollbarSize = 12.0f;
   style.GrabMinSize = 10.0f;
   style.WindowRounding = 8.0f;
   style.ChildRounding = 6.0f;
   style.FrameRounding = 5.0f;
   style.PopupRounding = 6.0f;
   style.ScrollbarRounding = 6.0f;
   style.GrabRounding = 5.0f;
   style.TabRounding = 5.0f;
   style.WindowBorderSize = 0.0f;
   style.ChildBorderSize = 1.0f;
   style.PopupBorderSize = 1.0f;
   style.FrameBorderSize = 0.0f;
   style.SeparatorTextBorderSize = 1.0f;
   style.ScaleAllSizes(scale);
}
}  // namespace

namespace UiStyle
{

void applyScale(float scale)
{
   loadFonts(scale);

   ImGuiStyle style;
   applyColors(style);
   applySizes(style, scale);
   ImGui::GetStyle() = style;
}

ImFont* headingFont()
{
   return (heading_font != nullptr) ? heading_font : ImGui::GetFont();
}

std::string withIcon(const char* icon, const char* label)
{
   if (!icons_loaded)
   {
      return label;
   }

   return std::string{icon} + "  " + label;
}

const char* iconOr(const char* icon, const char* fallback)
{
   return icons_loaded ? icon : fallback;
}

ImVec4 worktreeColor(const Worktree& worktree, bool is_cleanup_candidate)
{
   if (worktree._busy || !worktree._inspected)
   {
      return pending_color;
   }

   if (!worktree._removal_error.empty())
   {
      return error_color;
   }

   if (is_cleanup_candidate)
   {
      return cleanup_candidate_color;
   }

   return isSafeToRemove(worktree) ? safe_color : unsafe_color;
}

const char* worktreeVerdict(const Worktree& worktree, bool is_cleanup_candidate)
{
   if (worktree._busy)
   {
      return "Being removed";
   }

   if (!worktree._inspected)
   {
      return "Not checked yet";
   }

   if (!worktree._removal_error.empty())
   {
      return "Removal failed";
   }

   if (is_cleanup_candidate)
   {
      return "Old and safe to remove";
   }

   return isSafeToRemove(worktree) ? "Safe to remove, but used recently" : "Holds work that exists nowhere else";
}

}  // namespace UiStyle
