#include "POMetadataWindow.h"
#include "Constants.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <ScrollView.h>

static const uint32 kMsgDoSaveMetadata = 'pmS2';


POMetadataWindow::POMetadataWindow(const std::vector<std::pair<BString, BString> >& metadata,
	BMessenger target)
	:
	BWindow(BRect(0, 0, 520, 420), "PO properties", B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target)
{
	BView* form = new BView("form", 0);
	BLayoutBuilder::Group<> group(form, B_VERTICAL, B_USE_SMALL_SPACING);
	group.SetInsets(B_USE_WINDOW_SPACING);

	for (size_t i = 0; i < metadata.size(); i++) {
		fKeys.push_back(metadata[i].first);
		BTextControl* control = new BTextControl(metadata[i].first.String(),
			metadata[i].first.String(), metadata[i].second.String(), NULL);
		control->SetDivider(160);
		fControls.push_back(control);
		group.Add(control);
	}

	BButton* saveButton = new BButton("save", "Save", new BMessage(kMsgDoSaveMetadata));
	saveButton->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(new BScrollView("scroll", form, 0, false, true))
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_SPACING, B_USE_SMALL_SPACING, B_USE_WINDOW_SPACING,
				B_USE_WINDOW_SPACING)
			.AddGlue()
			.Add(saveButton)
		.End();

	CenterOnScreen();
}


void
POMetadataWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgDoSaveMetadata) {
		BMessage save(kMsgSaveMetadata);
		for (size_t i = 0; i < fControls.size(); i++) {
			save.AddString("key", fKeys[i]);
			save.AddString("value", fControls[i]->Text());
		}
		fTarget.SendMessage(&save);
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	BWindow::MessageReceived(message);
}
