#include "SettingsWindow.h"
#include "Constants.h"

#include <Button.h>
#include <LayoutBuilder.h>

static const uint32 kMsgDoSaveGeneralSettings = 'sgS2';


SettingsWindow::SettingsWindow(const Config& config, BMessenger target)
	:
	BWindow(BRect(0, 0, 360, 180), "General settings", B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target)
{
	fMimeCheckBox = new BCheckBox("mimecheck", "Check file's MIME type on open", NULL);
	fMimeCheckBox->SetValue(config.MimeCheckEnabled() ? B_CONTROL_ON : B_CONTROL_OFF);

	fCheckLangBox = new BCheckBox("checklang", "Warn if PO language isn't in my accepted list",
		NULL);
	fCheckLangBox->SetValue(config.CheckLangEnabled() ? B_CONTROL_ON : B_CONTROL_OFF);

	fCompileMoBox = new BCheckBox("compilemo", "Compile .mo file on every save", NULL);
	fCompileMoBox->SetValue(config.CompileMoOnSave() ? B_CONTROL_ON : B_CONTROL_OFF);

	BButton* saveButton = new BButton("save", "Save", new BMessage(kMsgDoSaveGeneralSettings));
	saveButton->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fMimeCheckBox)
		.Add(fCheckLangBox)
		.Add(fCompileMoBox)
		.AddGlue()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(saveButton)
		.End();

	CenterOnScreen();
}


void
SettingsWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgDoSaveGeneralSettings) {
		BMessage save(kMsgSaveGeneralSettings);
		save.AddBool("mimecheck", fMimeCheckBox->Value() == B_CONTROL_ON);
		save.AddBool("checklang", fCheckLangBox->Value() == B_CONTROL_ON);
		save.AddBool("compilemo", fCompileMoBox->Value() == B_CONTROL_ON);
		fTarget.SendMessage(&save);
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	BWindow::MessageReceived(message);
}
