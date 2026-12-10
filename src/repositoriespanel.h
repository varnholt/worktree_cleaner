#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "inventory.h"

/// \brief the repositories found on disk with the size of their stores, and housekeeping for them (git gc, git lfs prune).
class RepositoriesPanel
{
public:
   void draw(Inventory& inventory);

private:
   struct Requests
   {
      std::vector<std::filesystem::path> _garbage_collection;
      std::vector<std::filesystem::path> _lfs_prune;
   };

   void drawToolbar(Inventory& inventory, Requests& requests);
   void drawTable(Inventory& inventory, Requests& requests);
   std::vector<size_t> sortedVisibleRows(const std::vector<Repository>& repositories) const;

   std::string _filter;
};
