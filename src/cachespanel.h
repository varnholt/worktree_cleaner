#pragma once

#include "inventory.h"

/// \brief tool caches (uv, pip, npm, pre-commit) with their size and the commands that shrink them.
class CachesPanel
{
public:
   void draw(Inventory& inventory);
};
