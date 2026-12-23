#include "EntryListView.h"

#include <Font.h>
#include <GraphicsDefs.h>
#include <InterfaceDefs.h>
#include <View.h>
#include <Window.h>


EntryItem::EntryItem(const char* text, int32 entryIndex, POEntryState state, bool hasPlural)
	:
	BStringItem(text),
	fEntryIndex(entryIndex),
	fState(state),
	fHasPlural(hasPlural)
{
}


void
EntryItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	static const rgb_color kUntranslatedColor = {40, 70, 170, 255};
	static const rgb_color kTranslatedColor = {20, 20, 20, 255};
	static const rgb_color kFuzzyColor = {150, 70, 70, 255};
	static const rgb_color kObsoleteColor = {120, 110, 40, 255};

	rgb_color textColor;
	switch (fState) {
		case kStateUntranslated:
			textColor = kUntranslatedColor;
			break;
		case kStateFuzzy:
			textColor = kFuzzyColor;
			break;
		case kStateObsolete:
			textColor = kObsoleteColor;
			break;
		case kStateTranslated:
		default:
			textColor = kTranslatedColor;
			break;
	}

	rgb_color bg = IsSelected()
		? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR)
		: owner->ViewColor();

	owner->SetHighColor(bg);
	owner->FillRect(frame);
	owner->SetLowColor(bg);
	owner->SetHighColor(textColor);

	BFont font;
	owner->GetFont(&font);
	font_height fh;
	font.GetHeight(&fh);
	float baseline = frame.top + ((frame.Height() - (fh.ascent + fh.descent)) / 2) + fh.ascent;

	float rightMargin = fHasPlural ? 16.0f : 6.0f;
	float maxWidth = frame.Width() - 8 - rightMargin;

	BString label(Text());
	font.TruncateString(&label, B_TRUNCATE_END, maxWidth);
	owner->DrawString(label.String(), BPoint(frame.left + 4, baseline));

	if (fHasPlural) {
		owner->SetHighColor(textColor);
		BPoint tip(frame.right - 6, frame.top + frame.Height() / 2);
		BPoint top(frame.right - 12, frame.top + 4);
		BPoint bottom(frame.right - 12, frame.bottom - 4);
		owner->FillTriangle(tip, top, bottom);
	}
}


EntryListView::EntryListView(const char* name)
	:
	BListView(name, B_SINGLE_SELECTION_LIST, B_WILL_DRAW | B_FRAME_EVENTS | B_NAVIGABLE)
{
}
