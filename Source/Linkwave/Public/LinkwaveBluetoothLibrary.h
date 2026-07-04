#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LinkwaveBluetoothLibrary.generated.h"

class ULinkwaveBluetoothManager;

/** Blueprint entry point for Bluetooth. Fetches the persistent Bluetooth Manager. */
UCLASS(meta = (DisplayName = "Bluetooth Library"))
class LINKWAVE_API ULinkwaveBluetoothLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Linkwave|Bluetooth", meta = (DisplayName = "Get Bluetooth Manager"))
	static ULinkwaveBluetoothManager* GetBluetoothManager();
};
