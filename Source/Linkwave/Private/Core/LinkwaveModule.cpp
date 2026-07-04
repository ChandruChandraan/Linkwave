#include "LinkwaveModule.h"
#include "LinkwaveCore.h"
#include "LinkwaveWifiManager.h"
#include "LinkwaveBluetoothManager.h"

#define LOCTEXT_NAMESPACE "FLinkwaveModule"

void FLinkwaveModule::StartupModule()
{
}

void FLinkwaveModule::ShutdownModule()
{
	// Tear down the facades first (they unbind from the hub's delegates), then the hub.
	ULinkwaveWifiManager::TearDown();
	ULinkwaveBluetoothManager::TearDown();
	ULinkwaveCore::TearDown();
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FLinkwaveModule, Linkwave)
