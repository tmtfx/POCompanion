#ifndef POCOMPANION_FINDREPLACEWINDOW_H
#define POCOMPANION_FINDREPLACEWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <TextView.h>
#include <CheckBox.h>
#include <StringView.h>

class FindReplaceWindow : public BWindow {
public:
	FindReplaceWindow(bool allowReplace, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	void _SendFind(uint32 what);

	BMessenger fTarget;
	bool fAllowReplace;
	BTextView* fQueryView;
	BTextView* fReplaceView;
	BCheckBox* fCaseSensitiveBox;
	BStringView* fStatusView;
};

#endif // POCOMPANION_FINDREPLACEWINDOW_H
