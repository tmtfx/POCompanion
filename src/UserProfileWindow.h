#ifndef POCOMPANION_USERPROFILEWINDOW_H
#define POCOMPANION_USERPROFILEWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <TextControl.h>

#include "Config.h"

class UserProfileWindow : public BWindow {
public:
	UserProfileWindow(const Config& config, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	BMessenger fTarget;
	BTextControl* fNameControl;
	BTextControl* fMailControl;
	BTextControl* fTeamControl;
	BTextControl* fTeamMailControl;
	BTextControl* fLangsControl;
};

#endif // POCOMPANION_USERPROFILEWINDOW_H
