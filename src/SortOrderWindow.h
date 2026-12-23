#ifndef POCOMPANION_SORTORDERWINDOW_H
#define POCOMPANION_SORTORDERWINDOW_H

#include <Messenger.h>

#include <vector>

#include "POEntry.h"

class BMenu;

// Builds the two static submenus swapped onto the View menu's "Sort" item
// depending on whether it's flagged on (see MainWindow::_RebuildSortMenu()).
//
// Both are plain BMenu/BMenuItem - no custom content view. An earlier
// attempt hosted a real, drag-reorderable BListView directly inside a
// BMenu submenu; it never worked reliably because BMenu's own click/hover
// tracking loop doesn't know about arbitrary child BViews, so it couldn't
// size the popup from the view's content and attributed every click
// inside the submenu to the parent "Sort" item regardless of what the
// child view did with it.
//
// Reordering here is two small real BMenuItems per row (up/down arrows),
// manually positioned next to each state's label using BMenu's
// B_ITEMS_IN_MATRIX layout (BMenu::AddItem(BMenuItem*, BRect)) - still
// 100% native menu items, so sizing/hit-testing/highlighting all work
// through the normal, fully-supported mechanism.
BMenu* BuildDisabledSortMenu();
BMenu* BuildEnabledSortMenu(const std::vector<POEntryState>& visibleStatesInOrder,
	BMessenger target);

#endif // POCOMPANION_SORTORDERWINDOW_H
