#pragma once

// Single production version source for native resources and signed packaging.
// GitHub release tags must be vMAJOR.MINOR.PATCH.
#define CYIMG_VERSION_MAJOR 1
#define CYIMG_VERSION_MINOR 12
#define CYIMG_VERSION_PATCH 0

// Only the dedicated next-version integration-test target defines this.
#if defined(CYIMG_UPDATE_TEST_BUILD) && defined(CYIMG_INTEGRATION_TEST_PATCH)
#undef CYIMG_VERSION_PATCH
#define CYIMG_VERSION_PATCH CYIMG_INTEGRATION_TEST_PATCH
#endif

#define CYIMG_STR2(x) #x
#define CYIMG_STR(x) CYIMG_STR2(x)
#define CYIMG_VERSION_STR CYIMG_STR(CYIMG_VERSION_MAJOR) "." CYIMG_STR(CYIMG_VERSION_MINOR) "." CYIMG_STR(CYIMG_VERSION_PATCH)
#ifndef RC_INVOKED
#define CYIMG_WSTR2(x) L##x
#define CYIMG_WSTR(x) CYIMG_WSTR2(x)
#define CYIMG_VERSION_WSTR CYIMG_WSTR(CYIMG_VERSION_STR)

#endif
