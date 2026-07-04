#include "LinkwaveWifiLibrary.h"
#include "LinkwaveWifiManager.h"

ULinkwaveWifiManager* ULinkwaveWifiLibrary::GetWifiManager()
{
	return ULinkwaveWifiManager::Get();
}
