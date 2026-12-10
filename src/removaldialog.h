#pragma once

#include <filesystem>
#include <vector>

#include "inventory.h"

/// \brief asks before worktrees are removed and lists what each would lose; shared by every view that can remove.
/// Work that exists nowhere else has to be acknowledged before the Remove button is enabled.
class RemovalDialog
{
public:
   /// \brief opens the dialog for these worktrees on the next frame.
   void request(std::vector<std::filesystem::path> paths);

   /// \brief draws the dialog while it is open and starts the removal once confirmed. Takes the inventory lock itself.
   void draw(Inventory& inventory);

private:
   void drawModal(Inventory& inventory, std::vector<std::filesystem::path>& confirmed_removals);

   std::vector<std::filesystem::path> _pending_removal;  ///< what the open dialog asks about
   bool _open_confirmation = false;
   bool _accepts_losing_work = false;
};
