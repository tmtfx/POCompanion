#ifndef POCOMPANION_SETTINGSWINDOW_H
#define POCOMPANION_SETTINGSWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <CheckBox.h>

#include "Config.h"

class SettingsWindow : public BWindow {
public:
	SettingsWindow(const Config& config, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	BMessenger fTarget;
	BCheckBox* fMimeCheckBox;
	BCheckBox* fCheckLangBox;
	BCheckBox* fCompileMoBox;
};

#endif // POCOMPANION_SETTINGSWINDOW_H
