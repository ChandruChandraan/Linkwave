#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LinkwaveTypes.h"
#include "ILinkwavePlatform.h"
#include "LinkwaveCore.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWifiNetworkFound, const FLinkwaveWifiNetwork&, Network);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWifiScanComplete);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBleDeviceFound, const FLinkwaveBleDevice&, Device);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBleScanComplete);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBleConnectionStateChanged, const FString&, DeviceId, ELinkwaveBleConnectionState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBleServicesDiscovered, const FString&, DeviceId, const TArray<FLinkwaveBleCharacteristic>&, Characteristics);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnBleCharacteristicRead, const FString&, DeviceId, const FString&, CharacteristicUUID, const TArray<uint8>&, Data, ELinkwaveBleResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnBleCharacteristicWritten, const FString&, DeviceId, const FString&, CharacteristicUUID, ELinkwaveBleResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnBleCharacteristicNotified, const FString&, DeviceId, const FString&, CharacteristicUUID, const TArray<uint8>&, Data);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPermissionsResult, bool, bGranted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRadioEnabledChanged, bool, bEnabled);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnConnectedDevicesRetrieved, const TArray<FLinkwaveBleDevice>&, Devices);

/**
 * INTERNAL hub. Owns the single platform backend and implements the event sink, then fans events out to
 * the two Blueprint-facing facades (ULinkwaveWifiManager / ULinkwaveBluetoothManager). Not exposed to Blueprint directly;
 * designers use the two facades, which forward to this hub. The delegates below are bound by the facades
 * (via AddDynamic) so they can re-broadcast topic-specific events.
 */
UCLASS()
class LINKWAVE_API ULinkwaveCore : public UObject, public ILinkwaveEventSink
{
	GENERATED_BODY()

public:
	static ULinkwaveCore* Get();
	static void TearDown();

	// Shared (Android runtime permissions cover both WiFi location and Bluetooth nearby-devices).
	void RequestPermissions();
	bool HasRequiredPermissions() const;

	// WiFi
	bool StartWifiScan();
	void StopWifiScan();
	bool IsWifiSupported() const;
	bool IsWifiEnabled() const;
	bool IsWifiScanning() const { return bWifiScanning; }
	void RequestSetWifiEnabled(bool bEnable);
	const TArray<FLinkwaveWifiNetwork>& GetLastWifiScanResults() const { return LastWifiResults; }

	// Bluetooth LE
	bool StartBleScan(const TArray<FString>& ServiceUUIDFilter);
	void StopBleScan();
	bool IsBleSupported() const;
	bool IsBleEnabled() const;
	bool IsBleScanning() const { return bBleScanning; }
	void RequestSetBluetoothEnabled(bool bEnable);
	void RequestConnectedBleDevices();
	void RequestPairedDevices();
	bool IsBleDeviceConnected(const FString& DeviceId) const { return ConnectedDeviceIds.Contains(DeviceId); }
	const TArray<FLinkwaveBleDevice>& GetLastBleScanResults() const { return LastBleResults; }

	bool ConnectToBleDevice(const FString& DeviceId);
	void DisconnectFromBleDevice(const FString& DeviceId);
	bool DiscoverBleServices(const FString& DeviceId);
	bool ReadBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID);
	bool WriteBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse = true);
	bool SetBleCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication = false);

	// Internal relays the facades subscribe to. UPROPERTY so the bound facade UObjects are tracked.
	UPROPERTY()
	FOnWifiNetworkFound OnWifiNetworkFound;

	UPROPERTY()
	FOnWifiScanComplete OnWifiScanComplete;

	UPROPERTY()
	FOnBleDeviceFound OnBleDeviceFound;

	UPROPERTY()
	FOnBleScanComplete OnBleScanComplete;

	UPROPERTY()
	FOnBleConnectionStateChanged OnBleConnectionStateChanged;

	UPROPERTY()
	FOnBleServicesDiscovered OnBleServicesDiscovered;

	UPROPERTY()
	FOnBleCharacteristicRead OnBleCharacteristicRead;

	UPROPERTY()
	FOnBleCharacteristicWritten OnBleCharacteristicWritten;

	UPROPERTY()
	FOnBleCharacteristicNotified OnBleCharacteristicNotified;

	UPROPERTY()
	FOnPermissionsResult OnPermissionsResult;

	UPROPERTY()
	FOnRadioEnabledChanged OnWifiEnabledChanged;

	UPROPERTY()
	FOnRadioEnabledChanged OnBleEnabledChanged;

	UPROPERTY()
	FOnConnectedDevicesRetrieved OnConnectedDevicesRetrieved;

	UPROPERTY()
	FOnConnectedDevicesRetrieved OnPairedDevicesRetrieved;

private:
	// ILinkwaveEventSink (always invoked on the game thread by the backend).
	virtual void OnWifiNetworkFound_Impl(const FLinkwaveWifiNetwork& Network) override final { LastWifiResults.Add(Network); OnWifiNetworkFound.Broadcast(Network); }
	virtual void OnWifiScanComplete_Impl() override final { bWifiScanning = false; OnWifiScanComplete.Broadcast(); }
	virtual void OnBleDeviceFound_Impl(const FLinkwaveBleDevice& Device) override final
	{
		// Dedup by DeviceId: BLE devices re-advertise constantly. Refresh an existing entry's RSSI/name,
		// and only broadcast OnBleDeviceFound the first time a device is seen so the event stays a clean
		// "new device discovered" signal for building a list.
		if (FLinkwaveBleDevice* Existing = LastBleResults.FindByPredicate([&Device](const FLinkwaveBleDevice& D) { return D.DeviceId == Device.DeviceId; }))
		{
			Existing->SignalStrengthRSSI = Device.SignalStrengthRSSI;
			if (!Device.DeviceName.IsEmpty())
			{
				Existing->DeviceName = Device.DeviceName;
			}
			return;
		}
		LastBleResults.Add(Device);
		OnBleDeviceFound.Broadcast(Device);
	}
	virtual void OnBleScanComplete_Impl() override final { bBleScanning = false; OnBleScanComplete.Broadcast(); }
	virtual void OnBleConnectionStateChanged_Impl(const FString& DeviceId, ELinkwaveBleConnectionState NewState) override final
	{
		if (NewState == ELinkwaveBleConnectionState::Connected) { ConnectedDeviceIds.Add(DeviceId); }
		else if (NewState == ELinkwaveBleConnectionState::Disconnected) { ConnectedDeviceIds.Remove(DeviceId); }
		OnBleConnectionStateChanged.Broadcast(DeviceId, NewState);
	}
	virtual void OnBleServicesDiscovered_Impl(const FString& DeviceId, const TArray<FLinkwaveBleCharacteristic>& Characteristics) override final { OnBleServicesDiscovered.Broadcast(DeviceId, Characteristics); }
	virtual void OnBleCharacteristicRead_Impl(const FString& DeviceId, const FString& CharacteristicUUID, const TArray<uint8>& Data, ELinkwaveBleResult Result) override final { OnBleCharacteristicRead.Broadcast(DeviceId, CharacteristicUUID, Data, Result); }
	virtual void OnBleCharacteristicWritten_Impl(const FString& DeviceId, const FString& CharacteristicUUID, ELinkwaveBleResult Result) override final { OnBleCharacteristicWritten.Broadcast(DeviceId, CharacteristicUUID, Result); }
	virtual void OnBleCharacteristicNotified_Impl(const FString& DeviceId, const FString& CharacteristicUUID, const TArray<uint8>& Data) override final { OnBleCharacteristicNotified.Broadcast(DeviceId, CharacteristicUUID, Data); }
	virtual void OnPermissionsResult_Impl(bool bGranted) override final { OnPermissionsResult.Broadcast(bGranted); }
	virtual void OnWifiEnabledChanged_Impl(bool bEnabled) override final { OnWifiEnabledChanged.Broadcast(bEnabled); }
	virtual void OnBleEnabledChanged_Impl(bool bEnabled) override final { OnBleEnabledChanged.Broadcast(bEnabled); }
	virtual void OnConnectedBleDevicesRetrieved_Impl(const TArray<FLinkwaveBleDevice>& Devices) override final
	{
		for (const FLinkwaveBleDevice& D : Devices) { ConnectedDeviceIds.Add(D.DeviceId); }
		OnConnectedDevicesRetrieved.Broadcast(Devices);
	}
	virtual void OnPairedDevicesRetrieved_Impl(const TArray<FLinkwaveBleDevice>& Devices) override final
	{
		OnPairedDevicesRetrieved.Broadcast(Devices);
	}

	TUniquePtr<ILinkwavePlatform> Backend;
	TArray<FLinkwaveWifiNetwork> LastWifiResults;
	TArray<FLinkwaveBleDevice> LastBleResults;
	TSet<FString> ConnectedDeviceIds; // device IDs currently connected (from connection events / enumeration)
	bool bWifiScanning = false;
	bool bBleScanning = false;

	static ULinkwaveCore* Singleton;
};
