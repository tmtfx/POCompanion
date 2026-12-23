#ifndef POCOMPANION_SPELLCHECKSETTINGSWINDOW_H
#define POCOMPANION_SPELLCHECKSETTINGSWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <CheckBox.h>
#include <MenuField.h>

#include "Config.h"

class SpellcheckSettingsWindow : public BWindow {
public:
	SpellcheckSettingsWindow(const Config& config, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	BMessenger fTarget;
	BCheckBox* fEnabledBox;
	BMenuField* fDictionaryField;
};

#endif // POCOMPANION_SPELLCHECKSETTINGSWINDOW_H
