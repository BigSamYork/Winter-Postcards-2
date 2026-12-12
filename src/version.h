#pragma once
// The one place the version lives in code: the players' help, the /c box and the .exe version resource
// (src/player.rc) all read it. tools/build.ps1 checks that it matches the VERSION file.
// Plain #defines only, so the resource compiler can include it.
#define WP_VERSION "2.0.0-r1"
#define WP_FILEVERSION 2,0,0,1
