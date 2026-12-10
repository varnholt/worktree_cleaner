#pragma once

#include <string>

#include "imgui.h"

/// \brief small drawing helpers the panels share, built on plain Dear ImGui.
namespace UiWidgets
{

enum class SplitterDirection
{
   Vertical,    ///< a vertical bar between two panes side by side; dragging moves it left and right
   Horizontal,  ///< a horizontal bar between two stacked panes; dragging moves it up and down
};

/// \brief draws a draggable divider at the cursor and returns how far it was dragged this frame, in pixels.
/// The caller applies the distance to the pane size it owns; the divider keeps no state.
float splitter(const char* id, SplitterDirection direction, float length);

/// \brief the thickness of a divider drawn by splitter().
float splitterThickness();

/// \brief draws a small spinning arc on the current line, for work that is still running.
void spinner(const ImVec4& color);

/// \brief draws a filled dot on the current line, like a status light.
void statusDot(const ImVec4& color);

/// \brief a button filled with the given color, for the primary or destructive action of a view.
bool coloredButton(const char* label, const ImVec4& color, const ImVec2& size = ImVec2{0.0f, 0.0f});

/// \brief text in the larger heading font.
void heading(const char* text);

/// \brief a centered hint for a pane that has nothing to show yet.
void emptyState(const char* title, const char* hint);

/// \brief a compact card showing a value and its caption, as in a dashboard header.
void statCard(const char* caption, const std::string& value, const ImVec4& accent, float width);

/// \brief moves the cursor so the next item of the given width ends at the right edge of the line.
void alignRight(float item_width);

/// \brief the width a button with this label takes.
float buttonWidth(const char* label);

/// \brief a text input for filtering a list, with a hint and a search icon.
bool searchBox(const char* id, const char* hint, std::string& text, float width);

/// \brief text that ends at the right edge of the current column, for numbers.
void rightAlignedText(const std::string& text);

/// \brief reports whether the text contains the filter, ignoring case; an empty filter matches everything.
bool matchesFilter(const std::string& text, const std::string& filter);

/// \brief shows a tooltip with the text when the previous item is hovered.
void tooltip(const char* text);

}  // namespace UiWidgets
