#pragma once

#include <string>

#include "cleanupsettings.h"
#include "inventory.h"
#include "uilayout.h"

/// \brief where the disk space goes: a list of repositories and caches by size above a treemap of the same.
/// Hovering an entry in one highlights it in the other; clicking a worktree in the treemap toggles its selection for removal.
class SpacePanel
{
public:
   void draw(Inventory& inventory, const CleanupSettings& settings, UiLayout& layout);

private:
   std::string _highlighted_group;  ///< the group hovered last frame, in the list or the treemap
};
