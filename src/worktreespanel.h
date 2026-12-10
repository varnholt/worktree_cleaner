#pragma once

#include <chrono>
#include <filesystem>
#include <string>
#include <vector>

#include "cleanupsettings.h"
#include "inventory.h"
#include "uilayout.h"

/// \brief the list of all worktrees, the details of the one clicked, bulk selection of old, safe ones and removal after confirmation.
class WorktreesPanel
{
public:
   void draw(Inventory& inventory, const CleanupSettings& settings, UiLayout& layout);

private:
   void drawToolbar(Inventory& inventory, const CleanupSettings& settings, std::chrono::system_clock::time_point now);
   void drawTable(Inventory& inventory, const CleanupSettings& settings, std::chrono::system_clock::time_point now);
   void drawRow(Worktree& worktree, const CleanupSettings& settings, std::chrono::system_clock::time_point now);
   void drawDetails(Inventory& inventory, const CleanupSettings& settings, std::chrono::system_clock::time_point now);
   void drawConfirmation(Inventory& inventory, std::vector<std::filesystem::path>& confirmed_removals);
   std::vector<size_t> sortedVisibleRows(const std::vector<Worktree>& worktrees, const CleanupSettings& settings) const;
   void requestRemoval(std::vector<std::filesystem::path> paths);

   std::string _filter;
   std::filesystem::path _focused_path;                  ///< the row whose details are shown
   std::vector<std::filesystem::path> _pending_removal;  ///< what the open confirmation asks about
   bool _open_confirmation = false;
   bool _accepts_losing_work = false;
};
