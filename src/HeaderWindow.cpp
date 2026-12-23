#include "HeaderWindow.h"
#include "Constants.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <ScrollView.h>

static const uint32 kMsgDoSaveHeader = 'phS2';


HeaderWindow::HeaderWindow(const BString& text, BMessenger target)
	:
	BWindow(BRect(0, 0, 520, 400), "PO header", B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS),
	fTarget(target)
{
	fTextView = new BTextView("header");
	fTextView->SetText(text.String());
	fTextView->SetWordWrap(true);

	BButton* saveButton = new BButton("save", "Save", new BMessage(kMsgDoSaveHeader));
	saveButton->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(new BScrollView("scroll", fTextView, 0, false, true))
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_SPACING, B_USE_SMALL_SPACING, B_USE_WINDOW_SPACING,
				B_USE_WINDOW_SPACING)
			.AddGlue()
			.Add(saveButton)
		.End();

	CenterOnScreen();
}


void
HeaderWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgDoSaveHeader) {
		BMessage save(kMsgSaveHeader);
		save.AddString("text", fTextView->Text());
		fTarget.SendMessage(&save);
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	BWindow::MessageReceived(message);
}
