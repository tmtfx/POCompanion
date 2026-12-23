#include "TranslatorCommentWindow.h"
#include "Constants.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <ScrollView.h>

static const uint32 kMsgDoSaveTranslatorComment = 'tcS2';


TranslatorCommentWindow::TranslatorCommentWindow(const BString& text, int32 entryIndex,
	BMessenger target)
	:
	BWindow(BRect(0, 0, 420, 260), "Translator comment", B_FLOATING_WINDOW,
		B_ASYNCHRONOUS_CONTROLS),
	fTarget(target),
	fEntryIndex(entryIndex)
{
	fTextView = new BTextView("comment");
	fTextView->SetText(text.String());
	fTextView->SetWordWrap(true);

	BButton* saveButton = new BButton("save", "Save", new BMessage(kMsgDoSaveTranslatorComment));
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
TranslatorCommentWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgDoSaveTranslatorComment) {
		BMessage save(kMsgSaveTranslatorComment);
		save.AddString("text", fTextView->Text());
		save.AddInt32("entryIndex", fEntryIndex);
		fTarget.SendMessage(&save);
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	BWindow::MessageReceived(message);
}
