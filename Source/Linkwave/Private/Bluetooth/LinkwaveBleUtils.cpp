#include "LinkwaveBleUtils.h"

namespace
{
	bool IsHexChar(TCHAR C)
	{
		return (C >= TEXT('0') && C <= TEXT('9'))
			|| (C >= TEXT('a') && C <= TEXT('f'))
			|| (C >= TEXT('A') && C <= TEXT('F'));
	}

	// Trim whitespace and strip the optional surrounding braces some platforms use ({...}).
	FString CleanUuid(const FString& In)
	{
		FString S = In.TrimStartAndEnd();
		S.ReplaceInline(TEXT("{"), TEXT(""));
		S.ReplaceInline(TEXT("}"), TEXT(""));
		return S;
	}
}

bool ULinkwaveBleUtils::IsUuidValid(const FString& Uuid)
{
	const FString S = CleanUuid(Uuid);
	if (S.Len() != 36)
	{
		return false;
	}
	for (int32 i = 0; i < S.Len(); ++i)
	{
		const TCHAR C = S[i];
		if (i == 8 || i == 13 || i == 18 || i == 23)
		{
			if (C != TEXT('-'))
			{
				return false;
			}
		}
		else if (!IsHexChar(C))
		{
			return false;
		}
	}
	return true;
}

FString ULinkwaveBleUtils::HexToUuid(const FString& ShortHex)
{
	FString H = CleanUuid(ShortHex);
	if (H.StartsWith(TEXT("0x")) || H.StartsWith(TEXT("0X")))
	{
		H = H.RightChop(2);
	}

	// Already a full 128-bit UUID — just canonicalize the case.
	if (IsUuidValid(H))
	{
		return H.ToLower();
	}

	// Otherwise it must be a 16- or 32-bit short value (1..8 hex digits).
	if (H.IsEmpty() || H.Len() > 8)
	{
		return FString();
	}
	for (const TCHAR C : H)
	{
		if (!IsHexChar(C))
		{
			return FString();
		}
	}

	while (H.Len() < 8)
	{
		H = TEXT("0") + H; // left-pad into the 32-bit slot of the SIG base UUID
	}
	return FString::Printf(TEXT("%s-0000-1000-8000-00805f9b34fb"), *H.ToLower());
}

TArray<FString> ULinkwaveBleUtils::HexToUuids(const TArray<FString>& ShortHexes)
{
	TArray<FString> Out;
	Out.Reserve(ShortHexes.Num());
	for (const FString& S : ShortHexes)
	{
		Out.Add(HexToUuid(S));
	}
	return Out;
}

FString ULinkwaveBleUtils::NormalizeUuid(const FString& Uuid)
{
	const FString S = CleanUuid(Uuid);
	if (IsUuidValid(S))
	{
		return S.ToLower();
	}
	return HexToUuid(S); // try short-form expansion (empty if genuinely invalid)
}
