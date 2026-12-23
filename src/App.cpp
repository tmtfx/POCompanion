#include "App.h"
#include "Constants.h"
#include "MainWindow.h"
#include "AboutWindow.h"

#include <Entry.h>
#include <Path.h>


App::App()
	:
	BApplication(kAppSignature),
	fWindow(NULL)
{
}


void
App::ReadyToRun()
{
	fWindow = new MainWindow();
	fWindow->Show();

	std::vector<BString> pending = fPendingPaths;
	fPendingPaths.clear();
	for (size_t i = 0; i < pending.size(); i++)
		_Open(pending[i]);
}


void
App::_Open(const BString& path)
{
	if (fWindow != NULL) {
		// ReadyToRun()/RefsReceived()/ArgvReceived() run on the BApplication's
		// thread, not the window's looper thread, so touching MainWindow's
		// views requires an explicit lock (BWindow::Lock() is safe to call
		// from any thread).
		if (fWindow->Lock()) {
			fWindow->OpenFile(path.String());
			fWindow->Unlock();
		}
	} else {
		fPendingPaths.push_back(path);
	}
}


void
App::RefsReceived(BMessage* message)
{
	entry_ref ref;
	int32 i = 0;
	while (message->FindRef("refs", i, &ref) == B_OK) {
		BPath path(&ref);
		_Open(BString(path.Path()));
		i++;
	}
}


void
App::ArgvReceived(int32 argc, char** argv)
{
	for (int32 i = 1; i < argc; i++)
		_Open(BString(argv[i]));
}


void
App::AboutRequested()
{
	(new AboutWindow())->Show();
}
