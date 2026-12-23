#ifndef POCOMPANION_DATAFILE_H
#define POCOMPANION_DATAFILE_H

#include <String.h>

// Call once from main() with argv[0] so FindAppDataFile() can fall back to
// a "data/" directory next to the executable when not running installed.
void SetAppArgv0(const char* argv0);

// Looks for data/<name> in, in order: the system data dir, the user
// non-packaged data dir, ./data (cwd), and finally a "data" dir next to the
// executable (argv[0]) - mirrors HaiPO's lookfdata() search order. Returns
// an empty BString if not found anywhere.
BString FindAppDataFile(const char* name);

#endif // POCOMPANION_DATAFILE_H
