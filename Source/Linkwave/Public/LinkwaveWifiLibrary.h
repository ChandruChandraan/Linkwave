#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LinkwaveWifiLibrary.generated.h"

class ULinkwaveWifiManager;

/** Blueprint entry point for WiFi. Fetches the persistent WiFi Manager. */
UCLASS(meta = (DisplayName = "WiFi Library"))
class LINKWAVE_API ULinkwaveWifiLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Linkwave|WiFi", meta = (DisplayName = "Get WiFi Manager"))
	static ULinkwaveWifiManager* GetWifiManager();
};
