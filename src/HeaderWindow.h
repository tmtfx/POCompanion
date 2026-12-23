#ifndef POCOMPANION_HEADERWINDOW_H
#define POCOMPANION_HEADERWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <String.h>
#include <TextView.h>

class HeaderWindow : public BWindow {
public:
	HeaderWindow(const BString& text, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	BMessenger fTarget;
	BTextView* fTextView;
};

#endif // POCOMPANION_HEADERWINDOW_H
