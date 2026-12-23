#include "FindReplaceWindow.h"
#include "Constants.h"

#include <Button.h>
#include <LayoutBuilder.h>

static const uint32 kMsgDoFind = 'frF2';
static const uint32 kMsgDoReplace = 'frR2';
static const uint32 kMsgFindReply = 'fnrs';


FindReplaceWindow::FindReplaceWindow(bool allowReplace, BMessenger target)
	:
	BWindow(BRect(0, 0, 380, allowReplace ? 170 : 130),
		allowReplace ? "Find/Replace in translation" : "Find in source", B_FLOATING_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target),
	fAllowReplace(allowReplace),
	fReplaceControl(NULL)
{
	fQueryControl = new BTextControl("query", "Find:", "", new BMessage(kMsgDoFind));
	fQueryControl->SetDivider(60);

	fCaseSensitiveBox = new BCheckBox("casesensitive", "Case-sensitive", NULL);

	fStatusView = new BStringView("status", "");

	BButton* findButton = new BButton("find", "Find next", new BMessage(kMsgDoFind));
	findButton->MakeDefault(true);

	BLayoutBuilder::Group<> layout(this, B_VERTICAL, B_USE_SMALL_SPACING);
	layout.SetInsets(B_USE_WINDOW_SPACING);
	layout.Add(fQueryControl);

	if (allowReplace) {
		fReplaceControl = new BTextControl("replace", "Replace with:", "", NULL);
		fReplaceControl->SetDivider(60);
		layout.Add(fReplaceControl);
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
	msg.AddString("query", fQueryControl->Text());
	if (fReplaceControl != NULL)
		msg.AddString("replacement", fReplaceControl->Text());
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
