#pragma once

#include "CoreMinimal.h"
#include "ILinkwavePlatform.h"

#if PLATFORM_ANDROID

class FAndroidLinkwavePlatform : public ILinkwavePlatform
{
public:
	virtual void Initialize(ILinkwaveEventSink* InSink) override;
	virtual void Shutdown() override;

	virtual void RequestPermissions() override;
	virtual bool HasRequiredPermissions() const override;

	virtual bool StartWifiScan() override;
	virtual void StopWifiScan() override;
	virtual bool IsWifiSupported() const override;
	virtual bool IsWifiEnabled() const override;
	virtual void RequestSetWifiEnabled(bool bEnable) override;

	virtual bool StartBleScan(const TArray<FString>& ServiceUUIDFilter) override;
	virtual void StopBleScan() override;
	virtual bool IsBleSupported() const override;
	virtual bool IsBleEnabled() const override;
	virtual void RequestSetBluetoothEnabled(bool bEnable) override;
	virtual void RequestConnectedBleDevices() override;
	virtual void RequestPairedDevices() override;

	virtual bool ConnectToBleDevice(const FString& DeviceId) override;
	virtual void DisconnectFromBleDevice(const FString& DeviceId) override;

	virtual bool DiscoverBleServices(const FString& DeviceId) override;

	virtual bool ReadBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID) override;
	virtual bool WriteBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse) override;
	virtual bool SetBleCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication) override;

	static ILinkwaveEventSink* GetActiveSink() { return ActiveSink; }

private:
	static ILinkwaveEventSink* ActiveSink;
};

#endif // PLATFORM_ANDROID
