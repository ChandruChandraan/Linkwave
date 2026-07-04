#include "LinkwaveCore.h"
#include "UObject/Package.h"

ULinkwaveCore* ULinkwaveCore::Singleton = nullptr;

ULinkwaveCore* ULinkwaveCore::Get()
{
	if (!Singleton)
	{
		Singleton = NewObject<ULinkwaveCore>(GetTransientPackage(), ULinkwaveCore::StaticClass(), TEXT("LinkwaveCore"));
		Singleton->AddToRoot();
		Singleton->Backend = CreatePlatformLinkwaveBackend();
		Singleton->Backend->Initialize(Singleton);
	}
	return Singleton;
}

void ULinkwaveCore::TearDown()
{
	if (Singleton)
	{
		if (Singleton->Backend)
		{
			Singleton->Backend->Shutdown();
			Singleton->Backend.Reset();
		}
		Singleton->RemoveFromRoot();
		Singleton = nullptr;
	}
}

void ULinkwaveCore::RequestPermissions()
{
	if (Backend)
	{
		Backend->RequestPermissions();
	}
}

bool ULinkwaveCore::HasRequiredPermissions() const
{
	return Backend && Backend->HasRequiredPermissions();
}

bool ULinkwaveCore::StartWifiScan()
{
	LastWifiResults.Reset();
	bWifiScanning = Backend && Backend->StartWifiScan();
	return bWifiScanning;
}

void ULinkwaveCore::StopWifiScan()
{
	bWifiScanning = false;
	if (Backend)
	{
		Backend->StopWifiScan();
	}
}

bool ULinkwaveCore::IsWifiSupported() const
{
	return Backend && Backend->IsWifiSupported();
}

bool ULinkwaveCore::IsWifiEnabled() const
{
	return Backend && Backend->IsWifiEnabled();
}

void ULinkwaveCore::RequestSetWifiEnabled(bool bEnable)
{
	if (Backend)
	{
		Backend->RequestSetWifiEnabled(bEnable);
	}
}

bool ULinkwaveCore::StartBleScan(const TArray<FString>& ServiceUUIDFilter)
{
	LastBleResults.Reset();
	bBleScanning = Backend && Backend->StartBleScan(ServiceUUIDFilter);
	return bBleScanning;
}

void ULinkwaveCore::StopBleScan()
{
	bBleScanning = false;
	if (Backend)
	{
		Backend->StopBleScan();
	}
}

bool ULinkwaveCore::IsBleSupported() const
{
	return Backend && Backend->IsBleSupported();
}

void ULinkwaveCore::RequestSetBluetoothEnabled(bool bEnable)
{
	if (Backend)
	{
		Backend->RequestSetBluetoothEnabled(bEnable);
	}
}

void ULinkwaveCore::RequestConnectedBleDevices()
{
	if (Backend)
	{
		Backend->RequestConnectedBleDevices();
	}
}

void ULinkwaveCore::RequestPairedDevices()
{
	if (Backend)
	{
		Backend->RequestPairedDevices();
	}
}

bool ULinkwaveCore::IsBleEnabled() const
{
	return Backend && Backend->IsBleEnabled();
}

bool ULinkwaveCore::ConnectToBleDevice(const FString& DeviceId)
{
	return Backend && Backend->ConnectToBleDevice(DeviceId);
}

void ULinkwaveCore::DisconnectFromBleDevice(const FString& DeviceId)
{
	if (Backend)
	{
		Backend->DisconnectFromBleDevice(DeviceId);
	}
}

bool ULinkwaveCore::DiscoverBleServices(const FString& DeviceId)
{
	return Backend && Backend->DiscoverBleServices(DeviceId);
}

bool ULinkwaveCore::ReadBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID)
{
	return Backend && Backend->ReadBleCharacteristic(DeviceId, ServiceUUID, CharacteristicUUID);
}

bool ULinkwaveCore::WriteBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse)
{
	return Backend && Backend->WriteBleCharacteristic(DeviceId, ServiceUUID, CharacteristicUUID, Data, bWithResponse);
}

bool ULinkwaveCore::SetBleCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication)
{
	return Backend && Backend->SetBleCharacteristicNotify(DeviceId, ServiceUUID, CharacteristicUUID, bEnable, bIndication);
}
