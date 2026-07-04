#include "LinkwaveWifiManager.h"

ULinkwaveWifiManager* ULinkwaveWifiManager::Singleton = nullptr;

ULinkwaveWifiManager* ULinkwaveWifiManager::Get()
{
	if (!Singleton)
	{
		Singleton = NewObject<ULinkwaveWifiManager>(GetTransientPackage(), ULinkwaveWifiManager::StaticClass(), TEXT("WifiManager"));
		Singleton->AddToRoot();
		Singleton->Hub = ULinkwaveCore::Get();
		Singleton->Hub->OnWifiNetworkFound.AddDynamic(Singleton, &ULinkwaveWifiManager::HandleNetworkFound);
		Singleton->Hub->OnWifiScanComplete.AddDynamic(Singleton, &ULinkwaveWifiManager::HandleScanComplete);
		Singleton->Hub->OnPermissionsResult.AddDynamic(Singleton, &ULinkwaveWifiManager::HandlePermissionsResult);
		Singleton->Hub->OnWifiEnabledChanged.AddDynamic(Singleton, &ULinkwaveWifiManager::HandleEnabledChanged);
	}
	return Singleton;
}

void ULinkwaveWifiManager::TearDown()
{
	if (Singleton)
	{
		if (Singleton->Hub)
		{
			Singleton->Hub->OnWifiNetworkFound.RemoveDynamic(Singleton, &ULinkwaveWifiManager::HandleNetworkFound);
			Singleton->Hub->OnWifiScanComplete.RemoveDynamic(Singleton, &ULinkwaveWifiManager::HandleScanComplete);
			Singleton->Hub->OnPermissionsResult.RemoveDynamic(Singleton, &ULinkwaveWifiManager::HandlePermissionsResult);
			Singleton->Hub->OnWifiEnabledChanged.RemoveDynamic(Singleton, &ULinkwaveWifiManager::HandleEnabledChanged);
		}
		Singleton->RemoveFromRoot();
		Singleton = nullptr;
	}
}

bool ULinkwaveWifiManager::IsSupported() const
{
	return Hub && Hub->IsWifiSupported();
}

bool ULinkwaveWifiManager::IsEnabled() const
{
	return Hub && Hub->IsWifiEnabled();
}

bool ULinkwaveWifiManager::IsScanning() const
{
	return Hub && Hub->IsWifiScanning();
}

void ULinkwaveWifiManager::SetEnabled(bool bEnable)
{
	if (Hub)
	{
		Hub->RequestSetWifiEnabled(bEnable);
	}
}

void ULinkwaveWifiManager::RequestPermissions()
{
	if (Hub)
	{
		Hub->RequestPermissions();
	}
}

bool ULinkwaveWifiManager::HasRequiredPermissions() const
{
	return Hub && Hub->HasRequiredPermissions();
}

bool ULinkwaveWifiManager::StartScan()
{
	return Hub && Hub->StartWifiScan();
}

void ULinkwaveWifiManager::StopScan()
{
	if (Hub)
	{
		Hub->StopWifiScan();
	}
}

const TArray<FLinkwaveWifiNetwork>& ULinkwaveWifiManager::GetLastScanResults() const
{
	static const TArray<FLinkwaveWifiNetwork> Empty;
	return Hub ? Hub->GetLastWifiScanResults() : Empty;
}

void ULinkwaveWifiManager::HandleNetworkFound(const FLinkwaveWifiNetwork& Network)
{
	OnNetworkFound.Broadcast(Network);
}

void ULinkwaveWifiManager::HandleScanComplete()
{
	OnScanComplete.Broadcast();
}

void ULinkwaveWifiManager::HandlePermissionsResult(bool bGranted)
{
	OnPermissionsResult.Broadcast(bGranted);
}

void ULinkwaveWifiManager::HandleEnabledChanged(bool bEnabled)
{
	OnEnabledChanged.Broadcast(bEnabled);
}
