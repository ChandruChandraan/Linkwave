#include "WindowsLinkwavePlatform.h"

#if PLATFORM_WINDOWS

#include "Async/Async.h"
#include "Containers/Map.h"
#include "HAL/CriticalSection.h"
#include "HAL/ThreadSafeBool.h"

// --- C++/WinRT coroutine-header shim ---------------------------------------------------------------
// The Windows 10.0.19041.0 SDK's <winrt/base.h> (line 30) UNCONDITIONALLY #includes
// <experimental/coroutine>, whose MSVC implementation hard-#errors under /std:c++20 because it refuses
// to coexist with standard C++20 coroutines (__cpp_impl_coroutine). Newer SDKs (22621+) guard that
// include, but a redistributable plugin can't assume which SDK UBT selects. So we satisfy winrt
// ourselves: include the standard <coroutine>, provide the two std::experimental names winrt needs
// (a specializable coroutine_traits — base.h partially specializes it — and coroutine_handle) as
// thin std:: forwarders, then pre-define the experimental header's include guard so its erroring body
// is skipped. We only ever block on async ops via .get() and never co_await winrt types, so the
// std-vs-experimental namespace split never matters in practice.
#include <coroutine>
#ifndef _EXPERIMENTAL_COROUTINE_
#define _EXPERIMENTAL_COROUTINE_
namespace std { namespace experimental {
	template <typename R, typename... Args>
	struct coroutine_traits : std::coroutine_traits<R, Args...> {};

	template <typename Promise = void>
	using coroutine_handle = std::coroutine_handle<Promise>;

	using suspend_never = std::suspend_never;
	using suspend_always = std::suspend_always;
} }
#endif

#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <wlanapi.h>
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Bluetooth.Advertisement.h>
#include <winrt/Windows.Devices.Bluetooth.GenericAttributeProfile.h>
#include <winrt/Windows.Devices.Radios.h>
#include <winrt/Windows.Devices.Enumeration.h>
#include <winrt/Windows.Storage.Streams.h>
THIRD_PARTY_INCLUDES_END
#include "Windows/HideWindowsPlatformTypes.h"

#pragma comment(lib, "wlanapi.lib")

using namespace winrt::Windows::Devices::Bluetooth;
using namespace winrt::Windows::Devices::Bluetooth::Advertisement;
using namespace winrt::Windows::Devices::Bluetooth::GenericAttributeProfile;
using namespace winrt::Windows::Devices::Radios;
using namespace winrt::Windows::Devices::Enumeration;
using namespace winrt::Windows::Storage::Streams;

// CoIncrementMTAUsage / CoDecrementMTAUsage (ole32, Windows 8+) hold a process-wide MTA alive so WinRT
// objects stay valid across worker-thread calls. Their <combaseapi.h> declarations are gated behind
// NTDDI_WIN8, and UE compiles with a lower _WIN32_WINNT, so the SDK doesn't declare them here (cppwinrt
// declares its own WinRT ABI, which is why it compiled). Declare the two stable exports ourselves; the C
// linkage binds to the real ole32 functions (linked via ole32.lib in the Build.cs).
struct CO_MTA_USAGE_COOKIE__;
using CO_MTA_USAGE_COOKIE = CO_MTA_USAGE_COOKIE__*;
extern "C" HRESULT WINAPI CoIncrementMTAUsage(CO_MTA_USAGE_COOKIE* pCookie);
extern "C" HRESULT WINAPI CoDecrementMTAUsage(CO_MTA_USAGE_COOKIE Cookie);

namespace
{
	ELinkwaveBleResult ToOperationResult(GattCommunicationStatus Status)
	{
		switch (Status)
		{
		case GattCommunicationStatus::Success: return ELinkwaveBleResult::Success;
		case GattCommunicationStatus::AccessDenied: return ELinkwaveBleResult::PermissionDenied;
		case GattCommunicationStatus::Unreachable: return ELinkwaveBleResult::Failed;
		default: return ELinkwaveBleResult::Failed;
		}
	}

	TArray<uint8> BufferToBytes(const IBuffer& Buffer)
	{
		TArray<uint8> Out;
		const int32 Len = static_cast<int32>(Buffer.Length());
		Out.SetNumUninitialized(Len);
		if (Len > 0)
		{
			auto Reader = DataReader::FromBuffer(Buffer);
			Reader.ReadBytes(winrt::array_view<uint8_t>(Out.GetData(), Out.GetData() + Len));
		}
		return Out;
	}

	IBuffer BytesToBuffer(const TArray<uint8>& Data)
	{
		DataWriter Writer;
		if (Data.Num() > 0)
		{
			Writer.WriteBytes(winrt::array_view<const uint8_t>(Data.GetData(), Data.GetData() + Data.Num()));
		}
		return Writer.DetachBuffer();
	}

	// Formats a winrt::guid as lowercase 8-4-4-4-12 without braces, matching Android's
	// java.util.UUID.toString() so UUID strings are consistent across platforms. Avoids depending on
	// the to_hstring(guid) overload (which formats with uppercase + braces and varies by SDK).
	FString GuidToString(const winrt::guid& Guid)
	{
		return FString::Printf(TEXT("%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x"),
			Guid.Data1, Guid.Data2, Guid.Data3,
			Guid.Data4[0], Guid.Data4[1], Guid.Data4[2], Guid.Data4[3],
			Guid.Data4[4], Guid.Data4[5], Guid.Data4[6], Guid.Data4[7]);
	}

	// Parse canonical 8-4-4-4-12 UUID (braces/case ignored) into a winrt::guid. Returns false if malformed.
	bool TryParseGuid(const FString& InUuid, winrt::guid& OutGuid)
	{
		FString S = InUuid;
		S.ReplaceInline(TEXT("{"), TEXT(""));
		S.ReplaceInline(TEXT("}"), TEXT(""));
		S.TrimStartAndEndInline();
		if (S.Len() != 36 || S[8] != TEXT('-') || S[13] != TEXT('-') || S[18] != TEXT('-') || S[23] != TEXT('-'))
		{
			return false;
		}
		GUID G{};
		G.Data1 = (uint32)FCString::Strtoui64(*S.Mid(0, 8), nullptr, 16);
		G.Data2 = (uint16)FCString::Strtoui64(*S.Mid(9, 4), nullptr, 16);
		G.Data3 = (uint16)FCString::Strtoui64(*S.Mid(14, 4), nullptr, 16);
		const uint64 D4Hi = FCString::Strtoui64(*S.Mid(19, 4), nullptr, 16);  // 2 bytes
		const uint64 D4Lo = FCString::Strtoui64(*S.Mid(24, 12), nullptr, 16); // 6 bytes
		G.Data4[0] = (uint8)((D4Hi >> 8) & 0xFF);
		G.Data4[1] = (uint8)(D4Hi & 0xFF);
		G.Data4[2] = (uint8)((D4Lo >> 40) & 0xFF);
		G.Data4[3] = (uint8)((D4Lo >> 32) & 0xFF);
		G.Data4[4] = (uint8)((D4Lo >> 24) & 0xFF);
		G.Data4[5] = (uint8)((D4Lo >> 16) & 0xFF);
		G.Data4[6] = (uint8)((D4Lo >> 8) & 0xFF);
		G.Data4[7] = (uint8)(D4Lo & 0xFF);
		OutGuid = winrt::guid(G);
		return true;
	}

	// RAII COM/WinRT apartment init for a worker thread. UE's task-graph threads are not COM-initialized,
	// so any WinRT activation or blocking .get() on them would throw CO_E_NOTINITIALIZED. Construct one
	// at the top of every background lambda that touches WinRT. If the thread already has a (different)
	// apartment, init throws RPC_E_CHANGED_MODE — that's fine, COM is usable, we just won't uninit it.
	struct FScopedWinRTThread
	{
		bool bInitialized = false;

		FScopedWinRTThread()
		{
			try
			{
				winrt::init_apartment(winrt::apartment_type::multi_threaded);
				bInitialized = true;
			}
			catch (winrt::hresult_error const&)
			{
				bInitialized = false;
			}
		}

		~FScopedWinRTThread()
		{
			if (bInitialized)
			{
				winrt::uninit_apartment();
			}
		}
	};
}

struct FWindowsLinkwavePlatform::FImpl
{
	ILinkwaveEventSink* Sink = nullptr;
	CO_MTA_USAGE_COOKIE MTAUsageCookie = nullptr;

	// --- BLE ---
	BluetoothLEAdvertisementWatcher Watcher{ nullptr };
	winrt::event_token WatcherReceivedToken;
	winrt::event_token WatcherStoppedToken;

	FCriticalSection DevicesLock;
	TMap<FString, BluetoothLEDevice> ConnectedDevices;
	TMap<FString, winrt::event_token> ConnectionStatusTokens;
	TMap<FString, TMap<FString, GattCharacteristic>> CharacteristicsByDevice; // DeviceId -> CharUUID -> characteristic
	TMap<FString, winrt::event_token> NotifyTokens; // "DeviceId|CharUUID" -> token

	// Cached Bluetooth radio on/off state. The Radios WinRT API is async-only and must not be blocked on
	// the STA game thread, so we query it off-thread and keep it fresh via the radio's StateChanged event.
	FThreadSafeBool bBluetoothRadioOn = false;
	Radio BluetoothRadio{ nullptr };
	winrt::event_token BluetoothRadioToken{};

	// WiFi radio handle, captured the same way, so RequestSetWifiEnabled() can switch it and we can
	// report OnWifiEnabledChanged. (IsWifiEnabled itself uses the synchronous WlanAPI query.)
	Radio WifiRadio{ nullptr };
	winrt::event_token WifiRadioToken{};

	// --- WiFi ---
	HANDLE WlanHandle = nullptr;
	DWORD WlanNegotiatedVersion = 0;
	winrt::event_token WlanNotifyHandle{};
	bool bWlanRegistered = false;
	FThreadSafeBool bWifiScanning = false;

	~FImpl()
	{
		if (WlanHandle)
		{
			WlanCloseHandle(WlanHandle, nullptr);
			WlanHandle = nullptr;
		}
	}
};

FWindowsLinkwavePlatform::FWindowsLinkwavePlatform()
	: Impl(MakeUnique<FImpl>())
{
}

FWindowsLinkwavePlatform::~FWindowsLinkwavePlatform() = default;

void FWindowsLinkwavePlatform::Initialize(ILinkwaveEventSink* InSink)
{
	Impl->Sink = InSink;

	// UE's game thread is already COM-initialized by the engine (typically STA), so we must NOT call
	// winrt::init_apartment on it (that throws RPC_E_CHANGED_MODE). Instead, hold a process-wide MTA
	// alive for the plugin's lifetime. This lets our background worker threads make WinRT calls (and
	// keeps BluetoothLEDevice/GATT objects valid across calls) without disturbing the engine's apartment.
	CoIncrementMTAUsage(&Impl->MTAUsageCookie);

	DWORD Negotiated = 0;
	if (WlanOpenHandle(2, nullptr, &Negotiated, &Impl->WlanHandle) == ERROR_SUCCESS)
	{
		Impl->WlanNegotiatedVersion = Negotiated;
	}

	// Capture the Bluetooth and WiFi radios (off the STA game thread) and subscribe to their state changes,
	// so IsBleEnabled() stays fresh and OnWifiEnabledChanged/OnBleEnabledChanged fire when a radio toggles
	// (including after RequestSetWifiEnabled/RequestSetBluetoothEnabled), which call SetStateAsync on these.
	FImpl* RawImpl = Impl.Get();
	ILinkwaveEventSink* Sink = Impl->Sink;
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [RawImpl, Sink]()
	{
		FScopedWinRTThread WinRTThread;
		try
		{
			auto Radios = Radio::GetRadiosAsync().get();
			for (Radio const& R : Radios)
			{
				const RadioKind Kind = R.Kind();
				if (Kind == RadioKind::Bluetooth && !RawImpl->BluetoothRadio)
				{
					RawImpl->bBluetoothRadioOn = (R.State() == RadioState::On);
					RawImpl->BluetoothRadio = R;
					RawImpl->BluetoothRadioToken = R.StateChanged([RawImpl, Sink](Radio const& Changed, winrt::Windows::Foundation::IInspectable const&)
					{
						const bool bOn = (Changed.State() == RadioState::On);
						RawImpl->bBluetoothRadioOn = bOn;
						if (Sink)
						{
							AsyncTask(ENamedThreads::GameThread, [Sink, bOn]() { Sink->OnBleEnabledChanged_Impl(bOn); });
						}
					});
				}
				else if (Kind == RadioKind::WiFi && !RawImpl->WifiRadio)
				{
					RawImpl->WifiRadio = R;
					RawImpl->WifiRadioToken = R.StateChanged([Sink](Radio const& Changed, winrt::Windows::Foundation::IInspectable const&)
					{
						const bool bOn = (Changed.State() == RadioState::On);
						if (Sink)
						{
							AsyncTask(ENamedThreads::GameThread, [Sink, bOn]() { Sink->OnWifiEnabledChanged_Impl(bOn); });
						}
					});
				}
			}
		}
		catch (...)
		{
		}
	});
}

void FWindowsLinkwavePlatform::Shutdown()
{
	StopBleScan();
	StopWifiScan();

	{
		FScopeLock Lock(&Impl->DevicesLock);
		for (auto& Pair : Impl->ConnectedDevices)
		{
			Pair.Value.Close();
		}
		Impl->ConnectedDevices.Empty();
		Impl->CharacteristicsByDevice.Empty();
	}

	if (Impl->BluetoothRadio)
	{
		try { Impl->BluetoothRadio.StateChanged(Impl->BluetoothRadioToken); } catch (...) {}
		Impl->BluetoothRadio = nullptr;
	}

	if (Impl->WifiRadio)
	{
		try { Impl->WifiRadio.StateChanged(Impl->WifiRadioToken); } catch (...) {}
		Impl->WifiRadio = nullptr;
	}

	if (Impl->WlanHandle)
	{
		WlanCloseHandle(Impl->WlanHandle, nullptr);
		Impl->WlanHandle = nullptr;
	}

	if (Impl->MTAUsageCookie)
	{
		CoDecrementMTAUsage(Impl->MTAUsageCookie);
		Impl->MTAUsageCookie = nullptr;
	}
}

void FWindowsLinkwavePlatform::RequestPermissions()
{
	// Windows handles Bluetooth/WiFi consent via its own OS-level pairing & location-privacy dialogs;
	// there is no app-requestable runtime permission to gate on here.
	if (Impl->Sink)
	{
		Impl->Sink->OnPermissionsResult_Impl(true);
	}
}

bool FWindowsLinkwavePlatform::HasRequiredPermissions() const
{
	return true;
}

// ---------------- WiFi ----------------

bool FWindowsLinkwavePlatform::IsWifiSupported() const
{
	return Impl->WlanHandle != nullptr;
}

bool FWindowsLinkwavePlatform::IsWifiEnabled() const
{
	if (!Impl->WlanHandle)
	{
		return false;
	}

	PWLAN_INTERFACE_INFO_LIST InterfaceList = nullptr;
	if (WlanEnumInterfaces(Impl->WlanHandle, nullptr, &InterfaceList) != ERROR_SUCCESS || !InterfaceList)
	{
		return false;
	}

	bool bEnabled = false;
	for (DWORD i = 0; i < InterfaceList->dwNumberOfItems && !bEnabled; ++i)
	{
		const WLAN_INTERFACE_INFO& Iface = InterfaceList->InterfaceInfo[i];

		PWLAN_RADIO_STATE RadioStateData = nullptr;
		DWORD DataSize = 0;
		const DWORD QueryResult = WlanQueryInterface(Impl->WlanHandle, &Iface.InterfaceGuid, wlan_intf_opcode_radio_state,
			nullptr, &DataSize, reinterpret_cast<PVOID*>(&RadioStateData), nullptr);

		if (QueryResult == ERROR_SUCCESS && RadioStateData)
		{
			for (DWORD p = 0; p < RadioStateData->dwNumberOfPhys; ++p)
			{
				const WLAN_PHY_RADIO_STATE& Phy = RadioStateData->PhyRadioState[p];
				if (Phy.dot11SoftwareRadioState == dot11_radio_state_on && Phy.dot11HardwareRadioState == dot11_radio_state_on)
				{
					bEnabled = true;
					break;
				}
			}
			WlanFreeMemory(RadioStateData);
		}
		else
		{
			// Radio-state query unavailable: fall back to the interface being anything other than "not ready".
			bEnabled = (Iface.isState != wlan_interface_state_not_ready);
		}
	}

	WlanFreeMemory(InterfaceList);
	return bEnabled;
}

// Turns a radio on or off (off the STA game thread). Uses the already-captured radio if available,
// otherwise re-enumerates to find one of the requested kind. The radio's StateChanged handler reports it.
static void SetRadioState(Radio PreferredRadio, RadioKind Kind, bool bEnable)
{
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [PreferredRadio, Kind, bEnable]()
	{
		FScopedWinRTThread WinRTThread;
		try
		{
			Radio::RequestAccessAsync().get();
			Radio Target = PreferredRadio;
			if (!Target)
			{
				for (Radio const& R : Radio::GetRadiosAsync().get())
				{
					if (R.Kind() == Kind) { Target = R; break; }
				}
			}
			if (Target)
			{
				Target.SetStateAsync(bEnable ? RadioState::On : RadioState::Off).get();
			}
		}
		catch (...)
		{
		}
	});
}

void FWindowsLinkwavePlatform::RequestSetWifiEnabled(bool bEnable)
{
	SetRadioState(Impl->WifiRadio, RadioKind::WiFi, bEnable);
}

bool FWindowsLinkwavePlatform::StartWifiScan()
{
	if (!Impl->WlanHandle)
	{
		return false;
	}

	PWLAN_INTERFACE_INFO_LIST InterfaceList = nullptr;
	if (WlanEnumInterfaces(Impl->WlanHandle, nullptr, &InterfaceList) != ERROR_SUCCESS || !InterfaceList)
	{
		return false;
	}

	if (InterfaceList->dwNumberOfItems == 0)
	{
		WlanFreeMemory(InterfaceList);
		return false;
	}

	GUID InterfaceGuid = InterfaceList->InterfaceInfo[0].InterfaceGuid;
	WlanFreeMemory(InterfaceList);

	Impl->bWifiScanning = true;

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [this, InterfaceGuid]()
	{
		WlanScan(Impl->WlanHandle, &InterfaceGuid, nullptr, nullptr, nullptr);

		// Poll for results instead of relying on notifications, to keep this self-contained.
		FPlatformProcess::Sleep(2.5f);

		PWLAN_AVAILABLE_NETWORK_LIST NetworkList = nullptr;
		TArray<FLinkwaveWifiNetwork> Results;
		if (WlanGetAvailableNetworkList(Impl->WlanHandle, &InterfaceGuid, 0, nullptr, &NetworkList) == ERROR_SUCCESS && NetworkList)
		{
			for (DWORD i = 0; i < NetworkList->dwNumberOfItems; ++i)
			{
				const WLAN_AVAILABLE_NETWORK& Net = NetworkList->Network[i];

				// dot11Ssid.ucSSID is a fixed 32-byte buffer; only the first uSSIDLength bytes are meaningful,
				// so it must be copied and null-terminated rather than treated as a C string in place.
				ANSICHAR SsidBuffer[DOT11_SSID_MAX_LENGTH + 1] = {};
				const uint32 SsidLen = FMath::Min<uint32>(Net.dot11Ssid.uSSIDLength, DOT11_SSID_MAX_LENGTH);
				FMemory::Memcpy(SsidBuffer, Net.dot11Ssid.ucSSID, SsidLen);
				SsidBuffer[SsidLen] = '\0';

				FLinkwaveWifiNetwork Info;
				Info.SSID = FString(UTF8_TO_TCHAR(SsidBuffer));
				Info.SignalStrengthPercent = static_cast<int32>(Net.wlanSignalQuality);

				switch (Net.dot11DefaultAuthAlgorithm)
				{
				case DOT11_AUTH_ALGO_80211_OPEN: Info.Security = ELinkwaveWifiSecurity::Open; break;
				case DOT11_AUTH_ALGO_WPA:
				case DOT11_AUTH_ALGO_WPA_PSK: Info.Security = ELinkwaveWifiSecurity::WPA; break;
				case DOT11_AUTH_ALGO_RSNA:
				case DOT11_AUTH_ALGO_RSNA_PSK: Info.Security = ELinkwaveWifiSecurity::WPA2; break;
				default: Info.Security = Net.bSecurityEnabled ? ELinkwaveWifiSecurity::WPA2 : ELinkwaveWifiSecurity::Open; break;
				}

				Results.Add(Info);
			}
			WlanFreeMemory(NetworkList);
		}

		AsyncTask(ENamedThreads::GameThread, [this, Results]()
		{
			if (!Impl->Sink)
			{
				return;
			}
			for (const FLinkwaveWifiNetwork& Net : Results)
			{
				Impl->Sink->OnWifiNetworkFound_Impl(Net);
			}
			Impl->Sink->OnWifiScanComplete_Impl();
			Impl->bWifiScanning = false;
		});
	});

	return true;
}

void FWindowsLinkwavePlatform::StopWifiScan()
{
	Impl->bWifiScanning = false;
}

// ---------------- Bluetooth LE ----------------

bool FWindowsLinkwavePlatform::IsBleSupported() const
{
	return true;
}

bool FWindowsLinkwavePlatform::IsBleEnabled() const
{
	// Cached from the async Radios query in Initialize and kept fresh by the StateChanged handler.
	return Impl->bBluetoothRadioOn;
}

void FWindowsLinkwavePlatform::RequestSetBluetoothEnabled(bool bEnable)
{
	SetRadioState(Impl->BluetoothRadio, RadioKind::Bluetooth, bEnable);
}

void FWindowsLinkwavePlatform::RequestConnectedBleDevices()
{
	ILinkwaveEventSink* Sink = Impl->Sink;
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [Sink]()
	{
		FScopedWinRTThread WinRTThread;
		TArray<FLinkwaveBleDevice> Results;
		try
		{
			// Enumerate BLE devices the OS currently reports as connected; DeviceInformation carries the
			// proper friendly name. Resolve each to its Bluetooth address for a DeviceId consistent with scans.
			const winrt::hstring Selector = BluetoothLEDevice::GetDeviceSelectorFromConnectionStatus(BluetoothConnectionStatus::Connected);
			DeviceInformationCollection Infos = DeviceInformation::FindAllAsync(Selector).get();
			for (DeviceInformation const& Info : Infos)
			{
				try
				{
					BluetoothLEDevice Device = BluetoothLEDevice::FromIdAsync(Info.Id()).get();
					if (!Device)
					{
						continue;
					}
					FLinkwaveBleDevice Entry;
					Entry.DeviceId = FString::Printf(TEXT("%012llX"), Device.BluetoothAddress());
					Entry.DeviceName = Info.Name().c_str();
					Entry.bIsConnected = true;
					Entry.bIsConnectable = true;
					Results.Add(Entry);
					Device.Close();
				}
				catch (...)
				{
				}
			}
		}
		catch (...)
		{
		}

		if (Sink)
		{
			AsyncTask(ENamedThreads::GameThread, [Sink, Results]()
			{
				Sink->OnConnectedBleDevicesRetrieved_Impl(Results);
			});
		}
	});
}

void FWindowsLinkwavePlatform::RequestPairedDevices()
{
	ILinkwaveEventSink* Sink = Impl->Sink;
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [Sink]()
	{
		FScopedWinRTThread WinRTThread;
		TArray<FLinkwaveBleDevice> Results;
		try
		{
			// AQS: all PAIRED association endpoints over Bluetooth classic ({e0cbf06c...}) or LE ({bb7bb05e...}).
			const winrt::hstring Selector =
				L"(System.Devices.Aep.ProtocolId:=\"{e0cbf06c-cd8b-4647-bb8a-263b43f0f974}\""
				L" OR System.Devices.Aep.ProtocolId:=\"{bb7bb05e-5972-42b5-94fc-76eaa7084d49}\")"
				L" AND System.Devices.Aep.IsPaired:=System.StructuredQueryType.Boolean#True";
			auto Requested = winrt::single_threaded_vector<winrt::hstring>(
				{ L"System.Devices.Aep.IsConnected", L"System.Devices.Aep.DeviceAddress" });

			DeviceInformationCollection Infos = DeviceInformation::FindAllAsync(Selector, Requested, DeviceInformationKind::AssociationEndpoint).get();
			for (DeviceInformation const& Info : Infos)
			{
				FLinkwaveBleDevice Entry;
				Entry.DeviceName = Info.Name().c_str();
				Entry.bIsPaired = true;

				auto Props = Info.Properties();
				if (Props.HasKey(L"System.Devices.Aep.IsConnected"))
				{
					Entry.bIsConnected = winrt::unbox_value_or<bool>(Props.Lookup(L"System.Devices.Aep.IsConnected"), false);
				}
				if (Props.HasKey(L"System.Devices.Aep.DeviceAddress"))
				{
					FString Addr = winrt::unbox_value_or<winrt::hstring>(Props.Lookup(L"System.Devices.Aep.DeviceAddress"), L"").c_str();
					Addr.ReplaceInline(TEXT(":"), TEXT(""));
					Entry.DeviceId = Addr.ToUpper();
				}
				Results.Add(Entry);
			}
		}
		catch (...)
		{
		}

		if (Sink)
		{
			AsyncTask(ENamedThreads::GameThread, [Sink, Results]()
			{
				Sink->OnPairedDevicesRetrieved_Impl(Results);
			});
		}
	});
}

bool FWindowsLinkwavePlatform::StartBleScan(const TArray<FString>& ServiceUUIDFilter)
{
	try
	{
		if (Impl->Watcher)
		{
			try { Impl->Watcher.Stop(); } catch (...) {}
		}

		Impl->Watcher = BluetoothLEAdvertisementWatcher();
		Impl->Watcher.ScanningMode(BluetoothLEScanningMode::Active);

		// Restrict to advertisements containing at least one of the requested service UUIDs (if any).
		for (const FString& Uuid : ServiceUUIDFilter)
		{
			winrt::guid G;
			if (TryParseGuid(Uuid, G))
			{
				Impl->Watcher.AdvertisementFilter().Advertisement().ServiceUuids().Append(G);
			}
		}

		Impl->WatcherReceivedToken = Impl->Watcher.Received([this](BluetoothLEAdvertisementWatcher const&, BluetoothLEAdvertisementReceivedEventArgs const& Args)
		{
			FLinkwaveBleDevice Info;
			Info.DeviceId = FString::Printf(TEXT("%012llX"), Args.BluetoothAddress());
			Info.DeviceName = Args.Advertisement().LocalName().c_str();
			Info.SignalStrengthRSSI = Args.RawSignalStrengthInDBm();
			Info.bIsConnectable = true;

			// First manufacturer-specific section (company id + raw bytes), useful for beacons.
			auto MfgData = Args.Advertisement().ManufacturerData();
			if (MfgData.Size() > 0)
			{
				auto First = MfgData.GetAt(0);
				Info.ManufacturerId = First.CompanyId();
				Info.ManufacturerData = BufferToBytes(First.Data());
			}

			ILinkwaveEventSink* Sink = Impl->Sink;
			AsyncTask(ENamedThreads::GameThread, [Sink, Info]()
			{
				if (Sink)
				{
					Sink->OnBleDeviceFound_Impl(Info);
				}
			});
		});

		Impl->WatcherStoppedToken = Impl->Watcher.Stopped([this](BluetoothLEAdvertisementWatcher const&, BluetoothLEAdvertisementWatcherStoppedEventArgs const&)
		{
			ILinkwaveEventSink* Sink = Impl->Sink;
			AsyncTask(ENamedThreads::GameThread, [Sink]()
			{
				if (Sink)
				{
					Sink->OnBleScanComplete_Impl();
				}
			});
		});

		Impl->Watcher.Start();
		return true;
	}
	catch (...)
	{
		return false;
	}
}

void FWindowsLinkwavePlatform::StopBleScan()
{
	if (Impl->Watcher)
	{
		try { Impl->Watcher.Stop(); } catch (...) {}
	}
}

bool FWindowsLinkwavePlatform::ConnectToBleDevice(const FString& DeviceId)
{
	uint64_t Address = FCString::Strtoui64(*DeviceId, nullptr, 16);

	ILinkwaveEventSink* Sink = Impl->Sink;
	FImpl* RawImpl = Impl.Get();
	FString DeviceIdCopy = DeviceId;

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [RawImpl, Sink, Address, DeviceIdCopy]()
	{
		FScopedWinRTThread WinRTThread;

		if (Sink)
		{
			AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy]() { Sink->OnBleConnectionStateChanged_Impl(DeviceIdCopy, ELinkwaveBleConnectionState::Connecting); });
		}

		try
		{
			BluetoothLEDevice Device = BluetoothLEDevice::FromBluetoothAddressAsync(Address).get();
			if (!Device)
			{
				if (Sink)
				{
					AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy]() { Sink->OnBleConnectionStateChanged_Impl(DeviceIdCopy, ELinkwaveBleConnectionState::Disconnected); });
				}
				return;
			}

			winrt::event_token Token = Device.ConnectionStatusChanged([RawImpl, Sink, DeviceIdCopy](BluetoothLEDevice const& Dev, winrt::Windows::Foundation::IInspectable const&)
			{
				const bool bConnected = Dev.ConnectionStatus() == BluetoothConnectionStatus::Connected;
				if (Sink)
				{
					AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy, bConnected]()
					{
						Sink->OnBleConnectionStateChanged_Impl(DeviceIdCopy, bConnected ? ELinkwaveBleConnectionState::Connected : ELinkwaveBleConnectionState::Disconnected);
					});
				}
			});

			{
				FScopeLock Lock(&RawImpl->DevicesLock);
				RawImpl->ConnectedDevices.Add(DeviceIdCopy, Device);
				RawImpl->ConnectionStatusTokens.Add(DeviceIdCopy, Token);
			}

			if (Sink)
			{
				AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy]() { Sink->OnBleConnectionStateChanged_Impl(DeviceIdCopy, ELinkwaveBleConnectionState::Connected); });
			}
		}
		catch (...)
		{
			if (Sink)
			{
				AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy]() { Sink->OnBleConnectionStateChanged_Impl(DeviceIdCopy, ELinkwaveBleConnectionState::Disconnected); });
			}
		}
	});

	return true;
}

void FWindowsLinkwavePlatform::DisconnectFromBleDevice(const FString& DeviceId)
{
	FScopeLock Lock(&Impl->DevicesLock);
	if (BluetoothLEDevice* Device = Impl->ConnectedDevices.Find(DeviceId))
	{
		try
		{
			if (winrt::event_token* Token = Impl->ConnectionStatusTokens.Find(DeviceId))
			{
				Device->ConnectionStatusChanged(*Token);
			}
			Device->Close();
		}
		catch (...)
		{
		}
		Impl->ConnectedDevices.Remove(DeviceId);
		Impl->ConnectionStatusTokens.Remove(DeviceId);
		Impl->CharacteristicsByDevice.Remove(DeviceId);
	}

	if (Impl->Sink)
	{
		ILinkwaveEventSink* Sink = Impl->Sink;
		AsyncTask(ENamedThreads::GameThread, [Sink, DeviceId]() { Sink->OnBleConnectionStateChanged_Impl(DeviceId, ELinkwaveBleConnectionState::Disconnected); });
	}
}

bool FWindowsLinkwavePlatform::DiscoverBleServices(const FString& DeviceId)
{
	BluetoothLEDevice Device{ nullptr };
	{
		FScopeLock Lock(&Impl->DevicesLock);
		if (BluetoothLEDevice* Found = Impl->ConnectedDevices.Find(DeviceId))
		{
			Device = *Found;
		}
	}
	if (!Device)
	{
		return false;
	}

	ILinkwaveEventSink* Sink = Impl->Sink;
	FImpl* RawImpl = Impl.Get();
	FString DeviceIdCopy = DeviceId;

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [RawImpl, Sink, Device, DeviceIdCopy]()
	{
		FScopedWinRTThread WinRTThread;

		TArray<FLinkwaveBleCharacteristic> Results;
		TMap<FString, GattCharacteristic> FoundChars;

		try
		{
			GattDeviceServicesResult ServicesResult = Device.GetGattServicesAsync(BluetoothCacheMode::Uncached).get();
			if (ServicesResult.Status() == GattCommunicationStatus::Success)
			{
				for (GattDeviceService Service : ServicesResult.Services())
				{
					GattCharacteristicsResult CharsResult = Service.GetCharacteristicsAsync(BluetoothCacheMode::Uncached).get();
					if (CharsResult.Status() != GattCommunicationStatus::Success)
					{
						continue;
					}

					FString ServiceUUID = GuidToString(Service.Uuid());

					for (GattCharacteristic Characteristic : CharsResult.Characteristics())
					{
						FLinkwaveBleCharacteristic Info;
						Info.ServiceUUID = ServiceUUID;
						Info.CharacteristicUUID = GuidToString(Characteristic.Uuid());

						GattCharacteristicProperties Props = Characteristic.CharacteristicProperties();
						Info.bCanRead = (Props & GattCharacteristicProperties::Read) == GattCharacteristicProperties::Read;
						Info.bCanWrite = ((Props & GattCharacteristicProperties::Write) == GattCharacteristicProperties::Write)
							|| ((Props & GattCharacteristicProperties::WriteWithoutResponse) == GattCharacteristicProperties::WriteWithoutResponse);
						Info.bCanNotify = (Props & GattCharacteristicProperties::Notify) == GattCharacteristicProperties::Notify;

						Results.Add(Info);
						FoundChars.Add(Info.CharacteristicUUID, Characteristic);
					}
				}
			}
		}
		catch (...)
		{
		}

		{
			FScopeLock Lock(&RawImpl->DevicesLock);
			RawImpl->CharacteristicsByDevice.Add(DeviceIdCopy, FoundChars);
		}

		if (Sink)
		{
			AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy, Results]()
			{
				Sink->OnBleServicesDiscovered_Impl(DeviceIdCopy, Results);
			});
		}
	});

	return true;
}

static GattCharacteristic* FindCharacteristic(FWindowsLinkwavePlatform::FImpl& Impl, const FString& DeviceId, const FString& CharacteristicUUID)
{
	if (TMap<FString, GattCharacteristic>* Map = Impl.CharacteristicsByDevice.Find(DeviceId))
	{
		return Map->Find(CharacteristicUUID);
	}
	return nullptr;
}

bool FWindowsLinkwavePlatform::ReadBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID)
{
	GattCharacteristic Characteristic{ nullptr };
	{
		FScopeLock Lock(&Impl->DevicesLock);
		if (GattCharacteristic* Found = FindCharacteristic(*Impl, DeviceId, CharacteristicUUID))
		{
			Characteristic = *Found;
		}
	}
	if (!Characteristic)
	{
		return false;
	}

	ILinkwaveEventSink* Sink = Impl->Sink;
	FString DeviceIdCopy = DeviceId;
	FString CharCopy = CharacteristicUUID;

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [Sink, Characteristic, DeviceIdCopy, CharCopy]()
	{
		FScopedWinRTThread WinRTThread;

		TArray<uint8> Data;
		ELinkwaveBleResult Result = ELinkwaveBleResult::Failed;
		try
		{
			GattReadResult ReadResult = Characteristic.ReadValueAsync(BluetoothCacheMode::Uncached).get();
			Result = ToOperationResult(ReadResult.Status());
			if (Result == ELinkwaveBleResult::Success)
			{
				Data = BufferToBytes(ReadResult.Value());
			}
		}
		catch (...)
		{
			Result = ELinkwaveBleResult::Failed;
		}

		if (Sink)
		{
			AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy, CharCopy, Data, Result]()
			{
				Sink->OnBleCharacteristicRead_Impl(DeviceIdCopy, CharCopy, Data, Result);
			});
		}
	});

	return true;
}

bool FWindowsLinkwavePlatform::WriteBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse)
{
	GattCharacteristic Characteristic{ nullptr };
	{
		FScopeLock Lock(&Impl->DevicesLock);
		if (GattCharacteristic* Found = FindCharacteristic(*Impl, DeviceId, CharacteristicUUID))
		{
			Characteristic = *Found;
		}
	}
	if (!Characteristic)
	{
		return false;
	}

	ILinkwaveEventSink* Sink = Impl->Sink;
	FString DeviceIdCopy = DeviceId;
	FString CharCopy = CharacteristicUUID;
	TArray<uint8> DataCopy = Data;

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [Sink, Characteristic, DeviceIdCopy, CharCopy, DataCopy, bWithResponse]()
	{
		FScopedWinRTThread WinRTThread;

		ELinkwaveBleResult Result = ELinkwaveBleResult::Failed;
		try
		{
			GattWriteOption WriteOption = bWithResponse ? GattWriteOption::WriteWithResponse : GattWriteOption::WriteWithoutResponse;
			GattCommunicationStatus Status = Characteristic.WriteValueAsync(BytesToBuffer(DataCopy), WriteOption).get();
			Result = ToOperationResult(Status);
		}
		catch (...)
		{
			Result = ELinkwaveBleResult::Failed;
		}

		if (Sink)
		{
			AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy, CharCopy, Result]()
			{
				Sink->OnBleCharacteristicWritten_Impl(DeviceIdCopy, CharCopy, Result);
			});
		}
	});

	return true;
}

bool FWindowsLinkwavePlatform::SetBleCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication)
{
	GattCharacteristic Characteristic{ nullptr };
	{
		FScopeLock Lock(&Impl->DevicesLock);
		if (GattCharacteristic* Found = FindCharacteristic(*Impl, DeviceId, CharacteristicUUID))
		{
			Characteristic = *Found;
		}
	}
	if (!Characteristic)
	{
		return false;
	}

	ILinkwaveEventSink* Sink = Impl->Sink;
	FImpl* RawImpl = Impl.Get();
	FString DeviceIdCopy = DeviceId;
	FString CharCopy = CharacteristicUUID;
	FString TokenKey = DeviceIdCopy + TEXT("|") + CharCopy;

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [RawImpl, Sink, Characteristic, DeviceIdCopy, CharCopy, TokenKey, bEnable, bIndication]()
	{
		FScopedWinRTThread WinRTThread;

		try
		{
			if (bEnable)
			{
				winrt::event_token Token = Characteristic.ValueChanged([Sink, DeviceIdCopy, CharCopy](GattCharacteristic const&, GattValueChangedEventArgs const& Args)
				{
					TArray<uint8> Data = BufferToBytes(Args.CharacteristicValue());
					if (Sink)
					{
						AsyncTask(ENamedThreads::GameThread, [Sink, DeviceIdCopy, CharCopy, Data]()
						{
							Sink->OnBleCharacteristicNotified_Impl(DeviceIdCopy, CharCopy, Data);
						});
					}
				});

				FScopeLock Lock(&RawImpl->DevicesLock);
				RawImpl->NotifyTokens.Add(TokenKey, Token);

				const GattClientCharacteristicConfigurationDescriptorValue CccdValue = bIndication
					? GattClientCharacteristicConfigurationDescriptorValue::Indicate
					: GattClientCharacteristicConfigurationDescriptorValue::Notify;
				Characteristic.WriteClientCharacteristicConfigurationDescriptorAsync(CccdValue).get();
			}
			else
			{
				FScopeLock Lock(&RawImpl->DevicesLock);
				if (winrt::event_token* Token = RawImpl->NotifyTokens.Find(TokenKey))
				{
					Characteristic.ValueChanged(*Token);
					RawImpl->NotifyTokens.Remove(TokenKey);
				}
				Characteristic.WriteClientCharacteristicConfigurationDescriptorAsync(GattClientCharacteristicConfigurationDescriptorValue::None).get();
			}
		}
		catch (...)
		{
		}
	});

	return true;
}

#endif // PLATFORM_WINDOWS
