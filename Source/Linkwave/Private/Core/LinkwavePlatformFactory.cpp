#include "ILinkwavePlatform.h"
#include "Platform/NullLinkwavePlatform.h"

#if PLATFORM_WINDOWS
#include "Platform/WindowsLinkwavePlatform.h"
#elif PLATFORM_ANDROID
#include "Platform/AndroidLinkwavePlatform.h"
#endif

TUniquePtr<ILinkwavePlatform> CreatePlatformLinkwaveBackend()
{
#if PLATFORM_WINDOWS
	return MakeUnique<FWindowsLinkwavePlatform>();
#elif PLATFORM_ANDROID
	return MakeUnique<FAndroidLinkwavePlatform>();
#else
	return MakeUnique<FNullLinkwavePlatform>();
#endif
}
