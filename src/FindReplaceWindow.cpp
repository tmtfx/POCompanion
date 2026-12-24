#include "FindReplaceWindow.h"
#include "Constants.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <ScrollView.h>
#include <StringView.h>

static const uint32 kMsgDoFind = 'frF2';
static const uint32 kMsgDoReplace = 'frR2';
static const uint32 kMsgFindReply = 'fnrs';


FindReplaceWindow::FindReplaceWindow(bool allowReplace, BMessenger target)
	:
	BWindow(BRect(0, 0, 380, allowReplace ? 300 : 210),
		allowReplace ? "Find/Replace in translation" : "Find in source", B_FLOATING_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target),
	fAllowReplace(allowReplace),
	fReplaceView(NULL)
{
	// Plain BTextView rather than BTextControl - a query/replacement can
	// legitimately contain a newline (PO msgid/msgstr text often does),
	// which a single-line BTextControl can't hold or search for at all.
	fQueryView = new BTextView("query");
	fQueryView->SetWordWrap(true);

	fCaseSensitiveBox = new BCheckBox("casesensitive", "Case-sensitive", NULL);

	fStatusView = new BStringView("status", "");

	BButton* findButton = new BButton("find", "Find next", new BMessage(kMsgDoFind));
	findButton->MakeDefault(true);

	BLayoutBuilder::Group<> layout(this, B_VERTICAL, B_USE_SMALL_SPACING);
	layout.SetInsets(B_USE_WINDOW_SPACING);
	layout.Add(new BStringView("querylabel", "Find:"));
	layout.Add(new BScrollView("queryscroll", fQueryView, 0, false, true), 1);

	if (allowReplace) {
		fReplaceView = new BTextView("replace");
		fReplaceView->SetWordWrap(true);
		layout.Add(new BStringView("replacelabel", "Replace with:"));
		layout.Add(new BScrollView("replacescroll", fReplaceView, 0, false, true), 1);
	}

	layout.Add(fCaseSensitiveBox);
	layout.Add(fStatusView);

	BLayoutBuilder::Group<> buttons(B_HORIZONTAL, B_USE_SMALL_SPACING);
	buttons.AddGlue();
	if (allowReplace)
		buttons.Add(new BButton("replace", "Replace && find next", new BMessage(kMsgDoReplace)));
	buttons.Add(findButton);
	layout.Add(buttons.View());

	CenterOnScreen();
}


void
FindReplaceWindow::_SendFind(uint32 what)
{
	BMessage msg(what);
	msg.AddString("query", fQueryView->Text());
	if (fReplaceView != NULL)
		msg.AddString("replacement", fReplaceView->Text());
	msg.AddBool("caseSensitive", fCaseSensitiveBox->Value() == B_CONTROL_ON);
	msg.AddBool("searchSource", !fAllowReplace);
	msg.AddMessenger("replyTo", BMessenger(this));
	fTarget.SendMessage(&msg);
}


void
FindReplaceWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgDoFind:
			_SendFind(kMsgFindNext);
			break;

		case kMsgDoReplace:
			_SendFind(kMsgReplace);
			break;

		case kMsgFindReply:
		{
			bool found = false;
			message->FindBool("found", &found);
			fStatusView->SetText(found ? "Found." : "Not found.");
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}
