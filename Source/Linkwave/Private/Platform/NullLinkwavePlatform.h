#pragma once

#include "CoreMinimal.h"
#include "ILinkwavePlatform.h"

/** No-op backend used on platforms without a native implementation, so the plugin still compiles and loads everywhere. */
class FNullLinkwavePlatform : public ILinkwavePlatform
{
public:
	virtual void Initialize(ILinkwaveEventSink* InSink) override { Sink = InSink; }
	virtual void Shutdown() override { Sink = nullptr; }

	virtual void RequestPermissions() override
	{
		if (Sink)
		{
			Sink->OnPermissionsResult_Impl(false);
		}
	}
	virtual bool HasRequiredPermissions() const override { return false; }

	virtual bool StartWifiScan() override { return false; }
	virtual void StopWifiScan() override {}
	virtual bool IsWifiSupported() const override { return false; }
	virtual bool IsWifiEnabled() const override { return false; }
	virtual void RequestSetWifiEnabled(bool bEnable) override {}

	virtual bool StartBleScan(const TArray<FString>& ServiceUUIDFilter) override { return false; }
	virtual void StopBleScan() override {}
	virtual bool IsBleSupported() const override { return false; }
	virtual bool IsBleEnabled() const override { return false; }
	virtual void RequestSetBluetoothEnabled(bool bEnable) override {}
	virtual void RequestConnectedBleDevices() override {}
	virtual void RequestPairedDevices() override {}

	virtual bool ConnectToBleDevice(const FString& DeviceId) override { return false; }
	virtual void DisconnectFromBleDevice(const FString& DeviceId) override {}

	virtual bool DiscoverBleServices(const FString& DeviceId) override { return false; }

	virtual bool ReadBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID) override { return false; }
	virtual bool WriteBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse) override { return false; }
	virtual bool SetBleCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication) override { return false; }

private:
	ILinkwaveEventSink* Sink = nullptr;
};
