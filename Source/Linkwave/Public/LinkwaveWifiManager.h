#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LinkwaveTypes.h"
#include "LinkwaveCore.h" // for the shared FOn* delegate types and the internal hub
#include "LinkwaveWifiManager.generated.h"

/**
 * Blueprint-facing WiFi manager. Exposes only WiFi: enabled/supported checks, scan control, the network
 * list, and WiFi events. Obtain via ULinkwaveWifiLibrary::GetWifiManager() (Blueprint: "Get WiFi Manager").
 * Forwards to the shared hub.
 */
UCLASS(BlueprintType, meta = (DisplayName = "WiFi Manager"))
class LINKWAVE_API ULinkwaveWifiManager : public UObject
{
	GENERATED_BODY()

public:
	static ULinkwaveWifiManager* Get();
	static void TearDown();

	// True if the machine has WiFi hardware/adapter at all.
	UFUNCTION(BlueprintPure, Category = "WiFi")
	bool IsSupported() const;

	// True if WiFi is supported AND the radio is currently switched ON. Check this before scanning.
	UFUNCTION(BlueprintPure, Category = "WiFi", meta = (DisplayName = "Is Enabled (On)"))
	bool IsEnabled() const;

	// True while a WiFi scan is in progress.
	UFUNCTION(BlueprintPure, Category = "WiFi")
	bool IsScanning() const;

	// Ask the OS to turn WiFi on or off. Windows: changes it directly. Android: opens the system Wi-Fi
	// panel for the user (silent change isn't allowed on modern Android). Listen to OnEnabledChanged.
	UFUNCTION(BlueprintCallable, Category = "WiFi", meta = (DisplayName = "Set Enabled (On/Off)"))
	void SetEnabled(bool bEnable);

	// Requests the OS runtime permissions needed to scan (Android). No-op (granted) where not required.
	UFUNCTION(BlueprintCallable, Category = "WiFi")
	void RequestPermissions();

	UFUNCTION(BlueprintPure, Category = "WiFi")
	bool HasRequiredPermissions() const;

	// Clears the network list and begins a scan. Bind OnNetworkFound / OnScanComplete for results.
	UFUNCTION(BlueprintCallable, Category = "WiFi")
	bool StartScan();

	UFUNCTION(BlueprintCallable, Category = "WiFi")
	void StopScan();

	UFUNCTION(BlueprintPure, Category = "WiFi")
	const TArray<FLinkwaveWifiNetwork>& GetLastScanResults() const;

	UPROPERTY(BlueprintAssignable, Category = "WiFi")
	FOnWifiNetworkFound OnNetworkFound;

	UPROPERTY(BlueprintAssignable, Category = "WiFi")
	FOnWifiScanComplete OnScanComplete;

	UPROPERTY(BlueprintAssignable, Category = "WiFi")
	FOnPermissionsResult OnPermissionsResult;

	// Fires when WiFi turns on or off (after SetEnabled, or when toggled in the OS).
	UPROPERTY(BlueprintAssignable, Category = "WiFi")
	FOnRadioEnabledChanged OnEnabledChanged;

private:
	UFUNCTION() void HandleNetworkFound(const FLinkwaveWifiNetwork& Network);
	UFUNCTION() void HandleScanComplete();
	UFUNCTION() void HandlePermissionsResult(bool bGranted);
	UFUNCTION() void HandleEnabledChanged(bool bEnabled);

	UPROPERTY()
	TObjectPtr<ULinkwaveCore> Hub = nullptr;

	static ULinkwaveWifiManager* Singleton;
};
