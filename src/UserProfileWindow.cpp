#include "UserProfileWindow.h"
#include "Constants.h"

#include <Button.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <StringView.h>

static const uint32 kMsgDoSaveProfile = 'upS2';


UserProfileWindow::UserProfileWindow(const Config& config, BMessenger target)
	:
	BWindow(BRect(0, 0, 420, 240), "Translator profile", B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target)
{
	fNameControl = new BTextControl("name", "Full name:", config.TranslatorName().String(), NULL);
	fMailControl = new BTextControl("mail", "E-mail:", config.TranslatorMail().String(), NULL);
	fTeamControl = new BTextControl("team", "Language team:", config.TranslatorTeam().String(),
		NULL);
	fTeamMailControl = new BTextControl("ltmail", "Team e-mail:",
		config.TranslatorTeamMail().String(), NULL);
	fLangsControl = new BTextControl("langs", "Accepted language codes (comma-separated):",
		config.AcceptedLanguages().String(), NULL);

	fNameControl->SetDivider(220);
	fMailControl->SetDivider(220);
	fTeamControl->SetDivider(220);
	fTeamMailControl->SetDivider(220);
	fLangsControl->SetDivider(220);

	BStringView* intro = new BStringView("intro",
		"This information is written to the Last-Translator and Language-Team "
		"fields when you save a PO file.");
	intro->SetFont(be_plain_font);

	BButton* saveButton = new BButton("save", "Save", new BMessage(kMsgDoSaveProfile));
	saveButton->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(intro)
		.Add(fNameControl)
		.Add(fMailControl)
		.Add(fTeamControl)
		.Add(fTeamMailControl)
		.Add(fLangsControl)
		.AddGlue()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(saveButton)
		.End();

	CenterOnScreen();
}


void
UserProfileWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgDoSaveProfile) {
		BMessage save(kMsgSaveProfile);
		save.AddString("name", fNameControl->Text());
		save.AddString("mail", fMailControl->Text());
		save.AddString("team", fTeamControl->Text());
		save.AddString("ltmail", fTeamMailControl->Text());
		save.AddString("langs", fLangsControl->Text());
		fTarget.SendMessage(&save);
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	BWindow::MessageReceived(message);
}
