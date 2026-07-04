#include "LinkwaveBluetoothLibrary.h"
#include "LinkwaveBluetoothManager.h"

ULinkwaveBluetoothManager* ULinkwaveBluetoothLibrary::GetBluetoothManager()
{
	return ULinkwaveBluetoothManager::Get();
}
