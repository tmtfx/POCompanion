#ifndef POCOMPANION_ENTRYLISTVIEW_H
#define POCOMPANION_ENTRYLISTVIEW_H

#include <ListItem.h>
#include <ListView.h>

#include "POEntry.h"

// One row of the main entry list: text is the (possibly truncated) msgid,
// colored by translation state, with a small triangle marker for entries
// that have a plural form - mirrors HaiPO's MsgStrItem coloring.
class EntryItem : public BStringItem {
public:
	EntryItem(const char* text, int32 entryIndex, POEntryState state, bool hasPlural);

	virtual void DrawItem(BView* owner, BRect frame, bool complete = false);

	int32 EntryIndex() const { return fEntryIndex; }
	void SetState(POEntryState state) { fState = state; }
	POEntryState State() const { return fState; }
	bool HasPlural() const { return fHasPlural; }

private:
	int32 fEntryIndex;
	POEntryState fState;
	bool fHasPlural;
};


class EntryListView : public BListView {
public:
	EntryListView(const char* name);
};

#endif // POCOMPANION_ENTRYLISTVIEW_H
