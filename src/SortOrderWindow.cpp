#include "SortOrderWindow.h"
#include "Constants.h"

#include <Font.h>
#include <Menu.h>
#include <MenuItem.h>
#include <Message.h>
#include <String.h>


static const float kMenuWidth = 170.0f;
static const float kArrowZoneWidth = 36.0f;	// both arrow buttons combined
static const float kRowHeight = 22.0f;


static const char*
StateLabel(POEntryState state)
{
	switch (state) {
		case kStateUntranslated: return "Untranslated";
		case kStateFuzzy: return "Fuzzy";
		case kStateTranslated: return "Translated";
		case kStateObsolete: return "Obsolete";
	}
	return "";
}


// A plain BMenuItem positioned into a narrow BRect (via B_ITEMS_IN_MATRIX)
// draws its label with BMenuItem's usual content margin, which assumes a
// normal-width item and reserves room on the left for a mark/icon - in a
// ~24px-wide item that pushes the glyph fully outside the visible rect.
// Drawing it ourselves, centered in Frame(), sidesteps that assumption.
class ArrowMenuItem : public BMenuItem {
public:
	ArrowMenuItem(const char* label, BMessage* message)
		: BMenuItem(label, message) {}

protected:
	virtual void DrawContent()
	{
		BMenu* menu = Menu();
		if (menu == NULL)
			return;

		BRect frame = Frame();
		BFont font;
		menu->GetFont(&font);
		font_height fh;
		font.GetHeight(&fh);

		float textWidth = font.StringWidth(Label());
		float x = frame.left + (frame.Width() - textWidth) / 2;
		float y = frame.top + (frame.Height() - (fh.ascent + fh.descent)) / 2 + fh.ascent;
		menu->DrawString(Label(), BPoint(x, y));
	}
};


BMenu*
BuildDisabledSortMenu()
{
	BMenu* menu = new BMenu("Sort");
	BMenuItem* item = new BMenuItem("Click Sort to enable sorting", NULL);
	item->SetEnabled(false);
	menu->AddItem(item);
	return menu;
}


BMenu*
BuildEnabledSortMenu(const std::vector<POEntryState>& visibleStatesInOrder, BMessenger target)
{
	size_t count = visibleStatesInOrder.size();
	BMenu* menu = new BMenu("Sort", kMenuWidth, kRowHeight * (count > 0 ? count : 1));

	float arrowButtonWidth = kArrowZoneWidth / 2;

	for (size_t i = 0; i < count; i++) {
		POEntryState state = visibleStatesInOrder[i];
		float top = i * kRowHeight;
		float bottom = top + kRowHeight;
		float arrowsLeft = kMenuWidth - kArrowZoneWidth;

		BString label;
		label << (int32)(i + 1) << ". " << StateLabel(state);
		BRect labelRect(0, top, arrowsLeft, bottom);
		menu->AddItem(new BMenuItem(label.String(), NULL), labelRect);

		// Both arrows sit side by side, spanning the row's full height, so
		// each one lines up unambiguously with this row's label - not
		// stacked in cramped half-row slices.
		BMessage* upMessage = new BMessage(kMsgSortMove);
		upMessage->AddInt32("state", (int32)state);
		upMessage->AddInt32("direction", -1);
		BRect upRect(arrowsLeft, top, arrowsLeft + arrowButtonWidth, bottom);
		ArrowMenuItem* upItem = new ArrowMenuItem("\xE2\x96\xB2", upMessage); // U+25B2 ▲
		if (i == 0)
			upItem->SetEnabled(false);
		menu->AddItem(upItem, upRect);

		BMessage* downMessage = new BMessage(kMsgSortMove);
		downMessage->AddInt32("state", (int32)state);
		downMessage->AddInt32("direction", 1);
		BRect downRect(arrowsLeft + arrowButtonWidth, top, kMenuWidth, bottom);
		ArrowMenuItem* downItem = new ArrowMenuItem("\xE2\x96\xBC", downMessage); // U+25BC ▼
		if (i + 1 == count)
			downItem->SetEnabled(false);
		menu->AddItem(downItem, downRect);
	}

	menu->SetTargetForItems(target);
	return menu;
}
