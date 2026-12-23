#ifndef POCOMPANION_POMETADATAWINDOW_H
#define POCOMPANION_POMETADATAWINDOW_H

#include <Window.h>
#include <Messenger.h>
#include <String.h>
#include <TextControl.h>

#include <utility>
#include <vector>

class POMetadataWindow : public BWindow {
public:
	POMetadataWindow(const std::vector<std::pair<BString, BString> >& metadata,
		BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	BMessenger fTarget;
	std::vector<BString> fKeys;
	std::vector<BTextControl*> fControls;
};

#endif // POCOMPANION_POMETADATAWINDOW_H
