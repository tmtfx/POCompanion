#ifndef POCOMPANION_ABOUTWINDOW_H
#define POCOMPANION_ABOUTWINDOW_H

#include <Window.h>

class AboutWindow : public BWindow {
public:
	AboutWindow();

	virtual void MessageReceived(BMessage* message);
};

#endif // POCOMPANION_ABOUTWINDOW_H
