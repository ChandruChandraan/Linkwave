#include "LinkwaveBluetoothManager.h"

ULinkwaveBluetoothManager* ULinkwaveBluetoothManager::Singleton = nullptr;

ULinkwaveBluetoothManager* ULinkwaveBluetoothManager::Get()
{
	if (!Singleton)
	{
		Singleton = NewObject<ULinkwaveBluetoothManager>(GetTransientPackage(), ULinkwaveBluetoothManager::StaticClass(), TEXT("BluetoothManager"));
		Singleton->AddToRoot();
		Singleton->Hub = ULinkwaveCore::Get();

		ULinkwaveCore* Hub = Singleton->Hub;
		Hub->OnBleDeviceFound.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleDeviceFound);
		Hub->OnBleScanComplete.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleScanComplete);
		Hub->OnBleConnectionStateChanged.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleConnectionStateChanged);
		Hub->OnBleServicesDiscovered.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleServicesDiscovered);
		Hub->OnBleCharacteristicRead.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleCharacteristicRead);
		Hub->OnBleCharacteristicWritten.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleCharacteristicWritten);
		Hub->OnBleCharacteristicNotified.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleCharacteristicNotified);
		Hub->OnPermissionsResult.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandlePermissionsResult);
		Hub->OnBleEnabledChanged.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleEnabledChanged);
		Hub->OnConnectedDevicesRetrieved.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandleConnectedDevicesRetrieved);
		Hub->OnPairedDevicesRetrieved.AddDynamic(Singleton, &ULinkwaveBluetoothManager::HandlePairedDevicesRetrieved);
	}
	return Singleton;
}

void ULinkwaveBluetoothManager::TearDown()
{
	if (Singleton)
	{
		if (ULinkwaveCore* Hub = Singleton->Hub)
		{
			Hub->OnBleDeviceFound.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleDeviceFound);
			Hub->OnBleScanComplete.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleScanComplete);
			Hub->OnBleConnectionStateChanged.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleConnectionStateChanged);
			Hub->OnBleServicesDiscovered.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleServicesDiscovered);
			Hub->OnBleCharacteristicRead.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleCharacteristicRead);
			Hub->OnBleCharacteristicWritten.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleCharacteristicWritten);
			Hub->OnBleCharacteristicNotified.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleCharacteristicNotified);
			Hub->OnPermissionsResult.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandlePermissionsResult);
			Hub->OnBleEnabledChanged.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleEnabledChanged);
			Hub->OnConnectedDevicesRetrieved.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandleConnectedDevicesRetrieved);
			Hub->OnPairedDevicesRetrieved.RemoveDynamic(Singleton, &ULinkwaveBluetoothManager::HandlePairedDevicesRetrieved);
		}
		Singleton->RemoveFromRoot();
		Singleton = nullptr;
	}
}

bool ULinkwaveBluetoothManager::IsSupported() const
{
	return Hub && Hub->IsBleSupported();
}

bool ULinkwaveBluetoothManager::IsEnabled() const
{
	return Hub && Hub->IsBleEnabled();
}

bool ULinkwaveBluetoothManager::IsScanning() const
{
	return Hub && Hub->IsBleScanning();
}

void ULinkwaveBluetoothManager::SetEnabled(bool bEnable)
{
	if (Hub)
	{
		Hub->RequestSetBluetoothEnabled(bEnable);
	}
}

void ULinkwaveBluetoothManager::RequestConnectedDevices()
{
	if (Hub)
	{
		Hub->RequestConnectedBleDevices();
	}
}

void ULinkwaveBluetoothManager::RequestPairedDevices()
{
	if (Hub)
	{
		Hub->RequestPairedDevices();
	}
}

bool ULinkwaveBluetoothManager::IsConnected(const FString& DeviceId) const
{
	return Hub && Hub->IsBleDeviceConnected(DeviceId);
}

bool ULinkwaveBluetoothManager::IsServiceAvailable(const FString& DeviceId, const FString& ServiceUUID) const
{
	const TSet<FString>* Services = DiscoveredServicesByDevice.Find(DeviceId);
	return Services && Services->Contains(ServiceUUID.ToLower());
}

void ULinkwaveBluetoothManager::RequestPermissions()
{
	if (Hub)
	{
		Hub->RequestPermissions();
	}
}

bool ULinkwaveBluetoothManager::HasRequiredPermissions() const
{
	return Hub && Hub->HasRequiredPermissions();
}

bool ULinkwaveBluetoothManager::StartScan(const TArray<FString>& ServiceUUIDs)
{
	return Hub && Hub->StartBleScan(ServiceUUIDs);
}

void ULinkwaveBluetoothManager::StopScan()
{
	if (Hub)
	{
		Hub->StopBleScan();
	}
}

const TArray<FLinkwaveBleDevice>& ULinkwaveBluetoothManager::GetLastScanResults() const
{
	static const TArray<FLinkwaveBleDevice> Empty;
	return Hub ? Hub->GetLastBleScanResults() : Empty;
}

bool ULinkwaveBluetoothManager::Connect(const FString& DeviceId)
{
	return Hub && Hub->ConnectToBleDevice(DeviceId);
}

void ULinkwaveBluetoothManager::Disconnect(const FString& DeviceId)
{
	if (Hub)
	{
		Hub->DisconnectFromBleDevice(DeviceId);
	}
}

bool ULinkwaveBluetoothManager::DiscoverServices(const FString& DeviceId)
{
	return Hub && Hub->DiscoverBleServices(DeviceId);
}

bool ULinkwaveBluetoothManager::ReadCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID)
{
	return Hub && Hub->ReadBleCharacteristic(DeviceId, ServiceUUID, CharacteristicUUID);
}

bool ULinkwaveBluetoothManager::WriteCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse)
{
	return Hub && Hub->WriteBleCharacteristic(DeviceId, ServiceUUID, CharacteristicUUID, Data, bWithResponse);
}

bool ULinkwaveBluetoothManager::SetCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication)
{
	return Hub && Hub->SetBleCharacteristicNotify(DeviceId, ServiceUUID, CharacteristicUUID, bEnable, bIndication);
}

void ULinkwaveBluetoothManager::HandleDeviceFound(const FLinkwaveBleDevice& Device)
{
	OnDeviceFound.Broadcast(Device);
}

void ULinkwaveBluetoothManager::HandleScanComplete()
{
	OnScanComplete.Broadcast();
}

void ULinkwaveBluetoothManager::HandleConnectionStateChanged(const FString& DeviceId, ELinkwaveBleConnectionState NewState)
{
	OnConnectionStateChanged.Broadcast(DeviceId, NewState);
}

void ULinkwaveBluetoothManager::HandleServicesDiscovered(const FString& DeviceId, const TArray<FLinkwaveBleCharacteristic>& Characteristics)
{
	// Cache the set of service UUIDs so IsServiceAvailable can answer without another platform round-trip.
	TSet<FString>& Services = DiscoveredServicesByDevice.FindOrAdd(DeviceId);
	Services.Reset();
	for (const FLinkwaveBleCharacteristic& C : Characteristics)
	{
		Services.Add(C.ServiceUUID.ToLower());
	}
	OnServicesDiscovered.Broadcast(DeviceId, Characteristics);
}

void ULinkwaveBluetoothManager::HandleConnectedDevicesRetrieved(const TArray<FLinkwaveBleDevice>& Devices)
{
	OnConnectedDevicesRetrieved.Broadcast(Devices);
}

void ULinkwaveBluetoothManager::HandlePairedDevicesRetrieved(const TArray<FLinkwaveBleDevice>& Devices)
{
	OnPairedDevicesRetrieved.Broadcast(Devices);
}

void ULinkwaveBluetoothManager::HandleCharacteristicRead(const FString& DeviceId, const FString& CharacteristicUUID, const TArray<uint8>& Data, ELinkwaveBleResult Result)
{
	OnCharacteristicRead.Broadcast(DeviceId, CharacteristicUUID, Data, Result);
}

void ULinkwaveBluetoothManager::HandleCharacteristicWritten(const FString& DeviceId, const FString& CharacteristicUUID, ELinkwaveBleResult Result)
{
	OnCharacteristicWritten.Broadcast(DeviceId, CharacteristicUUID, Result);
}

void ULinkwaveBluetoothManager::HandleCharacteristicNotified(const FString& DeviceId, const FString& CharacteristicUUID, const TArray<uint8>& Data)
{
	OnCharacteristicNotified.Broadcast(DeviceId, CharacteristicUUID, Data);
}

void ULinkwaveBluetoothManager::HandlePermissionsResult(bool bGranted)
{
	OnPermissionsResult.Broadcast(bGranted);
}

void ULinkwaveBluetoothManager::HandleEnabledChanged(bool bEnabled)
{
	OnEnabledChanged.Broadcast(bEnabled);
}
