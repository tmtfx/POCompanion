#ifndef POCOMPANION_TRANSLATORCOMMENTWINDOW_H
#define POCOMPANION_TRANSLATORCOMMENTWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <String.h>
#include <TextView.h>
#include <SupportDefs.h>

class TranslatorCommentWindow : public BWindow {
public:
	TranslatorCommentWindow(const BString& text, int32 entryIndex, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	BMessenger fTarget;
	BTextView* fTextView;
	int32 fEntryIndex;
};

#endif // POCOMPANION_TRANSLATORCOMMENTWINDOW_H
