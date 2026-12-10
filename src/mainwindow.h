#pragma once

#include <string>

#include "cachespanel.h"
#include "cleanupsettings.h"
#include "inventory.h"
#include "removaldialog.h"
#include "repositoriespanel.h"
#include "spacepanel.h"
#include "uilayout.h"
#include "worktreespanel.h"

/// \brief the single full-window view: header with totals, sidebar, the chosen view, the activity log and a status bar.
/// Every pane border can be dragged; the sizes live in the layout and are kept between runs.
class MainWindow
{
public:
   MainWindow(UiLayout& layout, CleanupSettings& settings);

   void draw();

private:
   struct Totals;

   Totals computeTotals();
   void handleZoomShortcuts();
   void drawHeader(const Totals& totals);
   void drawSidebar(const Totals& totals);
   void drawSidebarEntry(View view, const char* icon, const char* label, const std::string& badge);
   void drawCleanupRules();
   void drawContent();
   void drawLog();
   void drawStatusBar();
   void drawRemovalProgress(float width);

   Inventory _inventory;
   UiLayout& _layout;
   CleanupSettings& _settings;
   RemovalDialog _removal_dialog;  // declared before the panels that refer to it
   WorktreesPanel _worktrees_panel{_removal_dialog};
   SpacePanel _space_panel{_removal_dialog};
   RepositoriesPanel _repositories_panel;
   CachesPanel _caches_panel;
   size_t _shown_log_lines = 0;
};
