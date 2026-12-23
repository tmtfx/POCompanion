#include "App.h"
#include "DataFile.h"


int
main(int argc, char** argv)
{
	if (argc > 0)
		SetAppArgv0(argv[0]);

	App app;
	app.Run();
	return 0;
}
