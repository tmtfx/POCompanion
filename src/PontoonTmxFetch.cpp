#include "PontoonTmxFetch.h"

#include <Entry.h>
#include <Node.h>

#include <cstdio>


static BString
ShellSingleQuote(const BString& s)
{
	BString out(s);
	out.ReplaceAll("'", "'\\''");
	return out;
}


status_t
FetchPontoonTmx(const BString& locale, const BString& destPath, BString& outError)
{
	if (locale.IsEmpty()) {
		outError = "No locale specified.";
		return B_BAD_VALUE;
	}

	BString url("https://pontoon.mozilla.org/translation-memory/");
	url << locale << ".all-projects.tmx";

	BString cmd("curl -s --max-time 60 -o '");
	cmd << ShellSingleQuote(destPath) << "' -w '%{http_code}' '" << ShellSingleQuote(url) << "'";

	FILE* p = popen(cmd.String(), "r");
	BString statusCode;
	if (p != NULL) {
		char buf[64];
		size_t r;
		while ((r = fread(buf, 1, sizeof(buf), p)) > 0)
			statusCode.Append(buf, r);
		pclose(p);
	}

	BEntry entry(destPath.String());
	off_t size = 0;
	if (entry.InitCheck() != B_OK || !entry.Exists()) {
		outError = "Download failed (no file written).";
		return B_ERROR;
	}
	entry.GetSize(&size);

	if (statusCode != "200" || size == 0) {
		entry.Remove();
		outError = "Could not download Pontoon's translation memory for locale \"";
		outError << locale << "\" (HTTP " << statusCode << "). Check the locale code matches "
			"one Pontoon actually publishes.";
		return B_ERROR;
	}

	return B_OK;
}
