#include "DataFile.h"
#include "Constants.h"

#include <FindDirectory.h>
#include <Path.h>
#include <Entry.h>

#include <climits>
#include <unistd.h>

static BString sArgv0;


void
SetAppArgv0(const char* argv0)
{
	sArgv0 = argv0;
}


static bool
Try(const BString& candidate, BString& out)
{
	BEntry entry(candidate.String());
	if (entry.Exists()) {
		out = candidate;
		return true;
	}
	return false;
}


BString
FindAppDataFile(const char* name)
{
	BString result;
	BPath path;

	if (find_directory(B_SYSTEM_DATA_DIRECTORY, &path) == B_OK) {
		BString candidate(path.Path());
		candidate << "/" << kAppName << "/" << name;
		if (Try(candidate, result))
			return result;
	}

	if (find_directory(B_USER_NONPACKAGED_DATA_DIRECTORY, &path) == B_OK) {
		BString candidate(path.Path());
		candidate << "/" << kAppName << "/" << name;
		if (Try(candidate, result))
			return result;
	}

	char cwd[PATH_MAX];
	if (getcwd(cwd, sizeof(cwd)) != NULL) {
		BString candidate(cwd);
		candidate << "/data/" << name;
		if (Try(candidate, result))
			return result;
	}

	if (!sArgv0.IsEmpty()) {
		int32 slash = sArgv0.FindLast('/');
		if (slash >= 0) {
			BString candidate(sArgv0.String(), slash);
			candidate << "/data/" << name;
			if (Try(candidate, result))
				return result;
		}
	}

	return BString();
}
