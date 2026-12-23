#include "SpellcheckSettingsWindow.h"
#include "Constants.h"
#include "SpellChecker.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>

static const uint32 kMsgDoSaveSpellcheckSettings = 'sspS';


SpellcheckSettingsWindow::SpellcheckSettingsWindow(const Config& config, BMessenger target)
	:
	BWindow(BRect(0, 0, 380, 160), "Spellcheck settings", B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target)
{
	fEnabledBox = new BCheckBox("enabled", "Check spelling in translations", NULL);
	fEnabledBox->SetValue(config.SpellCheckingEnabled() ? B_CONTROL_ON : B_CONTROL_OFF);

	BPopUpMenu* popup = new BPopUpMenu("dictionary");
	std::vector<BString> dictionaries = SpellChecker::AvailableDictionaries();
	BString current = config.SpellDictionary();
	for (size_t i = 0; i < dictionaries.size(); i++) {
		BMenuItem* item = new BMenuItem(dictionaries[i].String(), NULL);
		popup->AddItem(item);
		if (dictionaries[i] == current)
			item->SetMarked(true);
	}
	if (dictionaries.empty())
		popup->AddItem(new BMenuItem("(no dictionaries found)", NULL));

	fDictionaryField = new BMenuField("dictionaryfield", "Dictionary:", popup);

	BStringView* hint = new BStringView("hint",
		"Dictionaries come from Haiku's hunspell package (/boot/system/data/hunspell).");

	BButton* saveButton = new BButton("save", "Save", new BMessage(kMsgDoSaveSpellcheckSettings));
	saveButton->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(fEnabledBox)
		.Add(fDictionaryField)
		.Add(hint)
		.AddGlue()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(saveButton)
		.End();

	CenterOnScreen();
}


void
SpellcheckSettingsWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgDoSaveSpellcheckSettings) {
		BMessage save(kMsgSaveSpellcheckSettings);
		save.AddBool("enabled", fEnabledBox->Value() == B_CONTROL_ON);

		BMenuItem* marked = fDictionaryField->Menu()->FindMarked();
		save.AddString("dictionary", marked != NULL ? marked->Label() : "");

		fTarget.SendMessage(&save);
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	BWindow::MessageReceived(message);
}
