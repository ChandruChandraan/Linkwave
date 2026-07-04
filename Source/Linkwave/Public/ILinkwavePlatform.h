#pragma once

#include "CoreMinimal.h"
#include "LinkwaveTypes.h"

/**
 * Callbacks the platform backend uses to report events back to ULinkwaveCore.
 * The manager implements this and passes itself in; backends must call these on the game thread.
 */
class ILinkwaveEventSink
{
public:
	virtual ~ILinkwaveEventSink() = default;

	virtual void OnWifiNetworkFound_Impl(const FLinkwaveWifiNetwork& Network) = 0;
	virtual void OnWifiScanComplete_Impl() = 0;

	virtual void OnBleDeviceFound_Impl(const FLinkwaveBleDevice& Device) = 0;
	virtual void OnBleScanComplete_Impl() = 0;

	virtual void OnBleConnectionStateChanged_Impl(const FString& DeviceId, ELinkwaveBleConnectionState NewState) = 0;
	virtual void OnBleServicesDiscovered_Impl(const FString& DeviceId, const TArray<FLinkwaveBleCharacteristic>& Characteristics) = 0;
	virtual void OnBleCharacteristicRead_Impl(const FString& DeviceId, const FString& CharacteristicUUID, const TArray<uint8>& Data, ELinkwaveBleResult Result) = 0;
	virtual void OnBleCharacteristicWritten_Impl(const FString& DeviceId, const FString& CharacteristicUUID, ELinkwaveBleResult Result) = 0;
	virtual void OnBleCharacteristicNotified_Impl(const FString& DeviceId, const FString& CharacteristicUUID, const TArray<uint8>& Data) = 0;

	// Result of a RequestPermissions() call. Always Success/granted on platforms that don't need runtime prompts (e.g. Windows).
	virtual void OnPermissionsResult_Impl(bool bGranted) = 0;

	// Fired when the WiFi / Bluetooth radio is observed turning on or off (e.g. after RequestSetEnabled,
	// or when the user toggles it in the OS). Reports the new enabled state.
	virtual void OnWifiEnabledChanged_Impl(bool bEnabled) = 0;
	virtual void OnBleEnabledChanged_Impl(bool bEnabled) = 0;

	// Result of RequestConnectedBleDevices(): the devices currently connected at the OS level, with names.
	virtual void OnConnectedBleDevicesRetrieved_Impl(const TArray<FLinkwaveBleDevice>& Devices) = 0;

	// Result of RequestPairedDevices(): every paired/bonded device (classic + BLE) like the system
	// "Your devices" list — each with name, type, and current connected state.
	virtual void OnPairedDevicesRetrieved_Impl(const TArray<FLinkwaveBleDevice>& Devices) = 0;
};

/**
 * Per-platform backend that implements WiFi scanning and Bluetooth LE access.
 * One instance is created by ULinkwaveCore for the running platform.
 */
class ILinkwavePlatform
{
public:
	virtual ~ILinkwavePlatform() = default;

	virtual void Initialize(ILinkwaveEventSink* InSink) = 0;
	virtual void Shutdown() = 0;

	// Requests OS-level runtime permissions needed for scanning (no-op where not required, e.g. Windows).
	// Result is reported asynchronously via OnPermissionsResult_Impl.
	virtual void RequestPermissions() = 0;
	virtual bool HasRequiredPermissions() const = 0;

	// WiFi
	virtual bool StartWifiScan() = 0;
	virtual void StopWifiScan() = 0;
	virtual bool IsWifiSupported() const = 0; // hardware/adapter present
	virtual bool IsWifiEnabled() const = 0;   // radio currently turned ON
	// Turn the WiFi radio on/off. Windows: programmatic, no prompt. Android (modern): shows the OS Wi-Fi
	// panel for the user to toggle (silent change is not permitted). Result arrives via OnWifiEnabledChanged_Impl.
	virtual void RequestSetWifiEnabled(bool bEnable) = 0;

	// Bluetooth LE
	// ServiceUUIDFilter: if non-empty, only devices advertising at least one of these service UUIDs are reported.
	virtual bool StartBleScan(const TArray<FString>& ServiceUUIDFilter) = 0;
	virtual void StopBleScan() = 0;
	virtual bool IsBleSupported() const = 0; // hardware/adapter present
	virtual bool IsBleEnabled() const = 0;   // radio currently turned ON
	// Turn the Bluetooth radio on/off. Windows: programmatic, no prompt. Android (modern): shows the system
	// prompt / settings. Result arrives via OnBleEnabledChanged_Impl.
	virtual void RequestSetBluetoothEnabled(bool bEnable) = 0;

	// Asynchronously enumerate devices already connected at the OS level (with their proper names).
	// Result arrives via OnConnectedBleDevicesRetrieved_Impl.
	virtual void RequestConnectedBleDevices() = 0;

	// Asynchronously enumerate all paired/bonded devices (classic + BLE) with name, type and connected
	// state — like the OS "Your devices" list. Result arrives via OnPairedDevicesRetrieved_Impl.
	virtual void RequestPairedDevices() = 0;

	virtual bool ConnectToBleDevice(const FString& DeviceId) = 0;
	virtual void DisconnectFromBleDevice(const FString& DeviceId) = 0;

	virtual bool DiscoverBleServices(const FString& DeviceId) = 0;

	virtual bool ReadBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID) = 0;
	virtual bool WriteBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse) = 0;
	// bIndication: subscribe as an Indication (CCCD 0x0002) instead of a Notification (0x0001).
	virtual bool SetBleCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication) = 0;
};

/** Creates the backend appropriate for the current platform (Windows, Android, or a Null stub). */
TUniquePtr<ILinkwavePlatform> CreatePlatformLinkwaveBackend();
