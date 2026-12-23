#ifndef POCOMPANION_APP_H
#define POCOMPANION_APP_H

#include <Application.h>
#include <String.h>
#include <vector>

class MainWindow;

class App : public BApplication {
public:
	App();

	virtual void ReadyToRun();
	virtual void RefsReceived(BMessage* message);
	virtual void ArgvReceived(int32 argc, char** argv);
	virtual void AboutRequested();

private:
	void _Open(const BString& path);

	MainWindow* fWindow;
	std::vector<BString> fPendingPaths;
};

#endif // POCOMPANION_APP_H
