#pragma once

#include <string>

#include "cleanupsettings.h"
#include "inventory.h"
#include "removaldialog.h"
#include "uilayout.h"

/// \brief where the disk space goes: a list of repositories and caches by size above a treemap of the same.
/// Hovering an entry in one highlights it in the other; clicking a worktree in the treemap ticks it for removal.
class SpacePanel
{
public:
   explicit SpacePanel(RemovalDialog& removal_dialog);

   void draw(Inventory& inventory, const CleanupSettings& settings, UiLayout& layout);

private:
   void drawSelectionBar(Inventory& inventory, const CleanupSettings& settings);

   RemovalDialog& _removal_dialog;
   std::string _highlighted_group;  ///< the group hovered last frame, in the list or the treemap
};
