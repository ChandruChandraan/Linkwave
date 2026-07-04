#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LinkwaveBleUtils.generated.h"

/**
 * Blueprint helpers for working with Bluetooth UUIDs. Linkwave reports characteristic/service UUIDs in
 * canonical lowercase 8-4-4-4-12 form on every platform; these utilities let you expand the short
 * Bluetooth SIG UUIDs (e.g. "0x180F") to that same form and validate user-entered UUIDs.
 */
UCLASS()
class LINKWAVE_API ULinkwaveBleUtils : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// True if Uuid is a valid 128-bit canonical UUID (8-4-4-4-12 hex, case-insensitive, braces allowed).
	UFUNCTION(BlueprintPure, Category = "Linkwave|BLE Utils")
	static bool IsUuidValid(const FString& Uuid);

	// Expand a 16- or 32-bit Bluetooth SIG short UUID ("1818", "0x1818", "0000180F") to the full 128-bit
	// form using the SIG base UUID. Returns lowercase 8-4-4-4-12. Returns empty string on invalid input.
	UFUNCTION(BlueprintPure, Category = "Linkwave|BLE Utils", meta = (DisplayName = "Hex To UUID"))
	static FString HexToUuid(const FString& ShortHex);

	UFUNCTION(BlueprintPure, Category = "Linkwave|BLE Utils", meta = (DisplayName = "Hex To UUIDs"))
	static TArray<FString> HexToUuids(const TArray<FString>& ShortHexes);

	// Normalize any UUID or short-UUID to lowercase canonical 128-bit form (strips braces, expands short
	// forms). Matches the format Linkwave returns from scans, so string comparisons are reliable.
	UFUNCTION(BlueprintPure, Category = "Linkwave|BLE Utils", meta = (DisplayName = "Normalize UUID"))
	static FString NormalizeUuid(const FString& Uuid);
};
