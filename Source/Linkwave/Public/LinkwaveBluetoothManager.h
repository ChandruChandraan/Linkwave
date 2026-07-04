#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LinkwaveTypes.h"
#include "LinkwaveCore.h" // for the shared FOn* delegate types and the internal hub
#include "LinkwaveBluetoothManager.generated.h"

/**
 * Blueprint-facing Bluetooth LE manager. Exposes only Bluetooth: enabled/supported checks, scan control,
 * the device list, connect/GATT operations, and BLE events. Obtain via
 * ULinkwaveBluetoothLibrary::GetBluetoothManager() (Blueprint: "Get Bluetooth Manager"). Forwards to the shared hub.
 */
UCLASS(BlueprintType, meta = (DisplayName = "Bluetooth Manager"))
class LINKWAVE_API ULinkwaveBluetoothManager : public UObject
{
	GENERATED_BODY()

public:
	static ULinkwaveBluetoothManager* Get();
	static void TearDown();

	// True if the machine has Bluetooth LE hardware/adapter at all.
	UFUNCTION(BlueprintPure, Category = "Bluetooth")
	bool IsSupported() const;

	// True if Bluetooth is supported AND the radio is currently switched ON. Check this before scanning.
	UFUNCTION(BlueprintPure, Category = "Bluetooth", meta = (DisplayName = "Is Enabled (On)"))
	bool IsEnabled() const;

	// True while a BLE scan is in progress.
	UFUNCTION(BlueprintPure, Category = "Bluetooth")
	bool IsScanning() const;

	// Ask the OS to turn Bluetooth on or off. Windows: changes it directly. Android: shows the system
	// prompt / settings (silent change isn't allowed). Listen to OnEnabledChanged.
	UFUNCTION(BlueprintCallable, Category = "Bluetooth", meta = (DisplayName = "Set Enabled (On/Off)"))
	void SetEnabled(bool bEnable);

	// Requests the OS runtime permissions needed to scan/connect (Android). No-op where not required.
	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	void RequestPermissions();

	UFUNCTION(BlueprintPure, Category = "Bluetooth")
	bool HasRequiredPermissions() const;

	// Clears the device list and begins a scan. If ServiceUUIDs is non-empty, only devices advertising at
	// least one of those services are reported (use canonical 128-bit UUIDs — see Linkwave BLE Utils).
	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	bool StartScan(const TArray<FString>& ServiceUUIDs);

	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	void StopScan();

	UFUNCTION(BlueprintPure, Category = "Bluetooth")
	const TArray<FLinkwaveBleDevice>& GetLastScanResults() const;

	// Asynchronously fetch devices already connected at the OS level, with their proper names.
	// Bind OnConnectedDevicesRetrieved for the result.
	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	void RequestConnectedDevices();

	// Asynchronously fetch ALL paired devices (classic + BLE) — the OS "Your devices" list — each with
	// name, type and connected state. Bind OnPairedDevicesRetrieved. Use this for audio devices etc.
	// that don't show up in a BLE scan. (Android needs Bluetooth permission granted first.)
	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	void RequestPairedDevices();

	// True if Linkwave currently has a connection to this device.
	UFUNCTION(BlueprintPure, Category = "Bluetooth")
	bool IsConnected(const FString& DeviceId) const;

	// True if the given service UUID was found on the device by the last DiscoverServices call.
	UFUNCTION(BlueprintPure, Category = "Bluetooth")
	bool IsServiceAvailable(const FString& DeviceId, const FString& ServiceUUID) const;

	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	bool Connect(const FString& DeviceId);

	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	void Disconnect(const FString& DeviceId);

	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	bool DiscoverServices(const FString& DeviceId);

	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	bool ReadCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID);

	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	bool WriteCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse = true);

	// bIndication: subscribe as an Indication (acknowledged) instead of a Notification.
	UFUNCTION(BlueprintCallable, Category = "Bluetooth")
	bool SetCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication = false);

	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnBleDeviceFound OnDeviceFound;

	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnBleScanComplete OnScanComplete;

	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnBleConnectionStateChanged OnConnectionStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnBleServicesDiscovered OnServicesDiscovered;

	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnBleCharacteristicRead OnCharacteristicRead;

	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnBleCharacteristicWritten OnCharacteristicWritten;

	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnBleCharacteristicNotified OnCharacteristicNotified;

	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnPermissionsResult OnPermissionsResult;

	// Fires when Bluetooth turns on or off (after SetEnabled, or when toggled in the OS).
	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnRadioEnabledChanged OnEnabledChanged;

	// Result of RequestConnectedDevices(): the OS-level connected devices, with proper names.
	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnConnectedDevicesRetrieved OnConnectedDevicesRetrieved;

	// Result of RequestPairedDevices(): every paired device with name, type and connected state.
	UPROPERTY(BlueprintAssignable, Category = "Bluetooth")
	FOnConnectedDevicesRetrieved OnPairedDevicesRetrieved;

private:
	UFUNCTION() void HandleDeviceFound(const FLinkwaveBleDevice& Device);
	UFUNCTION() void HandleEnabledChanged(bool bEnabled);
	UFUNCTION() void HandleConnectedDevicesRetrieved(const TArray<FLinkwaveBleDevice>& Devices);
	UFUNCTION() void HandlePairedDevicesRetrieved(const TArray<FLinkwaveBleDevice>& Devices);
	UFUNCTION() void HandleScanComplete();
	UFUNCTION() void HandleConnectionStateChanged(const FString& DeviceId, ELinkwaveBleConnectionState NewState);
	UFUNCTION() void HandleServicesDiscovered(const FString& DeviceId, const TArray<FLinkwaveBleCharacteristic>& Characteristics);
	UFUNCTION() void HandleCharacteristicRead(const FString& DeviceId, const FString& CharacteristicUUID, const TArray<uint8>& Data, ELinkwaveBleResult Result);
	UFUNCTION() void HandleCharacteristicWritten(const FString& DeviceId, const FString& CharacteristicUUID, ELinkwaveBleResult Result);
	UFUNCTION() void HandleCharacteristicNotified(const FString& DeviceId, const FString& CharacteristicUUID, const TArray<uint8>& Data);
	UFUNCTION() void HandlePermissionsResult(bool bGranted);

	UPROPERTY()
	TObjectPtr<ULinkwaveCore> Hub = nullptr;

	// Per-device set of service UUIDs found by the last DiscoverServices (powers IsServiceAvailable).
	TMap<FString, TSet<FString>> DiscoveredServicesByDevice;

	static ULinkwaveBluetoothManager* Singleton;
};
