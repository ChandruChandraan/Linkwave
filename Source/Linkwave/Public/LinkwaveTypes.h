#pragma once

#include "CoreMinimal.h"
#include "LinkwaveTypes.generated.h"

UENUM(BlueprintType)
enum class ELinkwaveWifiSecurity : uint8
{
	Open,
	WEP,
	WPA,
	WPA2,
	WPA3,
	Unknown
};

UENUM(BlueprintType)
enum class ELinkwaveBleConnectionState : uint8
{
	Disconnected,
	Connecting,
	Connected,
	Disconnecting
};

UENUM(BlueprintType)
enum class ELinkwaveBleResult : uint8
{
	Success,
	Failed,
	NotSupported,
	PermissionDenied,
	Timeout
};

// Coarse device category (from the Bluetooth Class of Device) so you can pick an icon per device.
UENUM(BlueprintType)
enum class ELinkwaveBleDeviceType : uint8
{
	Unknown,
	Computer,
	Phone,
	AudioVideo,  // headset, headphones, earbuds, speaker
	Peripheral,  // mouse, keyboard, joystick
	Wearable,
	Health,
	Imaging,     // printer, camera, scanner
	Networking,
	Toy
};

USTRUCT(BlueprintType)
struct LINKWAVE_API FLinkwaveWifiNetwork
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "WiFi")
	FString SSID;

	UPROPERTY(BlueprintReadOnly, Category = "WiFi")
	FString BSSID;

	// 0..100
	UPROPERTY(BlueprintReadOnly, Category = "WiFi")
	int32 SignalStrengthPercent = 0;

	UPROPERTY(BlueprintReadOnly, Category = "WiFi")
	ELinkwaveWifiSecurity Security = ELinkwaveWifiSecurity::Unknown;

	UPROPERTY(BlueprintReadOnly, Category = "WiFi")
	int32 FrequencyMHz = 0;
};

USTRUCT(BlueprintType)
struct LINKWAVE_API FLinkwaveBleDevice
{
	GENERATED_BODY()

	// Platform-native device identifier: MAC string on Android, AQS/BluetoothLEDevice Id on Windows.
	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	FString DeviceId;

	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	FString DeviceName;

	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	int32 SignalStrengthRSSI = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	bool bIsConnectable = true;

	// True if the device is currently connected (set on connected/paired-device enumeration, or once
	// Linkwave has an active connection to it).
	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	bool bIsConnected = false;

	// True if the device is paired/bonded with the OS (shows in the system "Your devices" list).
	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	bool bIsPaired = false;

	// Coarse category (Audio/Phone/Computer/...), handy for choosing a per-device icon.
	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	ELinkwaveBleDeviceType DeviceType = ELinkwaveBleDeviceType::Unknown;

	// Bluetooth SIG company identifier from the advertisement's manufacturer-specific data (-1 if none).
	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	int32 ManufacturerId = -1;

	// Raw manufacturer-specific advertisement payload (useful for beacons). Empty if none.
	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	TArray<uint8> ManufacturerData;
};

USTRUCT(BlueprintType)
struct LINKWAVE_API FLinkwaveBleCharacteristic
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	FString ServiceUUID;

	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	FString CharacteristicUUID;

	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	bool bCanRead = false;

	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	bool bCanWrite = false;

	UPROPERTY(BlueprintReadOnly, Category = "Bluetooth")
	bool bCanNotify = false;
};
