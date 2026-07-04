#include "AndroidLinkwavePlatform.h"

#if PLATFORM_ANDROID

#include "Async/Async.h"
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#include "Android/AndroidJavaEnv.h"

ILinkwaveEventSink* FAndroidLinkwavePlatform::ActiveSink = nullptr;

namespace
{
	jclass GHelperClass = nullptr;

	jclass GetHelperClass(JNIEnv* Env)
	{
		if (!GHelperClass)
		{
			jclass LocalClass = FAndroidApplication::FindJavaClass("com/linkwave/LinkwaveHelper");
			if (LocalClass)
			{
				GHelperClass = static_cast<jclass>(Env->NewGlobalRef(LocalClass));
				Env->DeleteLocalRef(LocalClass);
			}
		}
		return GHelperClass;
	}

	jmethodID GetStaticMethod(JNIEnv* Env, const char* Name, const char* Signature)
	{
		jclass Cls = GetHelperClass(Env);
		return Cls ? Env->GetStaticMethodID(Cls, Name, Signature) : nullptr;
	}

	jbyteArray ToJByteArray(JNIEnv* Env, const TArray<uint8>& Data)
	{
		jbyteArray Arr = Env->NewByteArray(Data.Num());
		if (Data.Num() > 0)
		{
			Env->SetByteArrayRegion(Arr, 0, Data.Num(), reinterpret_cast<const jbyte*>(Data.GetData()));
		}
		return Arr;
	}

	TArray<uint8> FromJByteArray(JNIEnv* Env, jbyteArray Arr)
	{
		TArray<uint8> Out;
		if (Arr)
		{
			jsize Len = Env->GetArrayLength(Arr);
			Out.SetNumUninitialized(Len);
			if (Len > 0)
			{
				Env->GetByteArrayRegion(Arr, 0, Len, reinterpret_cast<jbyte*>(Out.GetData()));
			}
		}
		return Out;
	}
}

void FAndroidLinkwavePlatform::Initialize(ILinkwaveEventSink* InSink)
{
	ActiveSink = InSink;

	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "Init", "(Landroid/app/Activity;)V"))
		{
			Env->CallStaticVoidMethod(GetHelperClass(Env), Method, FAndroidApplication::GetGameActivityThis());
		}
	}
}

void FAndroidLinkwavePlatform::Shutdown()
{
	StopBleScan();
	ActiveSink = nullptr;
}

void FAndroidLinkwavePlatform::RequestPermissions()
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "RequestRuntimePermissions", "()V"))
		{
			Env->CallStaticVoidMethod(GetHelperClass(Env), Method);
		}
	}
}

bool FAndroidLinkwavePlatform::HasRequiredPermissions() const
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "HasRequiredPermissions", "()Z"))
		{
			return Env->CallStaticBooleanMethod(GetHelperClass(Env), Method);
		}
	}
	return false;
}

bool FAndroidLinkwavePlatform::IsWifiSupported() const
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "IsWifiSupported", "()Z"))
		{
			return Env->CallStaticBooleanMethod(GetHelperClass(Env), Method);
		}
	}
	return false;
}

bool FAndroidLinkwavePlatform::IsWifiEnabled() const
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "IsWifiEnabled", "()Z"))
		{
			return Env->CallStaticBooleanMethod(GetHelperClass(Env), Method);
		}
	}
	return false;
}

void FAndroidLinkwavePlatform::RequestSetWifiEnabled(bool bEnable)
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "RequestSetWifiEnabled", "(Z)V"))
		{
			Env->CallStaticVoidMethod(GetHelperClass(Env), Method, (jboolean)bEnable);
		}
	}
}

bool FAndroidLinkwavePlatform::StartWifiScan()
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "StartWifiScan", "()Z"))
		{
			return Env->CallStaticBooleanMethod(GetHelperClass(Env), Method);
		}
	}
	return false;
}

void FAndroidLinkwavePlatform::StopWifiScan()
{
	// Android's WifiManager scan is fire-and-forget; results arrive via broadcast regardless.
}

bool FAndroidLinkwavePlatform::IsBleSupported() const
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "IsBleSupported", "()Z"))
		{
			return Env->CallStaticBooleanMethod(GetHelperClass(Env), Method);
		}
	}
	return false;
}

bool FAndroidLinkwavePlatform::IsBleEnabled() const
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "IsBleEnabled", "()Z"))
		{
			return Env->CallStaticBooleanMethod(GetHelperClass(Env), Method);
		}
	}
	return false;
}

void FAndroidLinkwavePlatform::RequestSetBluetoothEnabled(bool bEnable)
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "RequestSetBluetoothEnabled", "(Z)V"))
		{
			Env->CallStaticVoidMethod(GetHelperClass(Env), Method, (jboolean)bEnable);
		}
	}
}

void FAndroidLinkwavePlatform::RequestConnectedBleDevices()
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "GetConnectedDevices", "()V"))
		{
			Env->CallStaticVoidMethod(GetHelperClass(Env), Method);
		}
	}
}

void FAndroidLinkwavePlatform::RequestPairedDevices()
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "GetPairedDevices", "()V"))
		{
			Env->CallStaticVoidMethod(GetHelperClass(Env), Method);
		}
	}
}

bool FAndroidLinkwavePlatform::StartBleScan(const TArray<FString>& ServiceUUIDFilter)
{
	JNIEnv* Env = FAndroidApplication::GetJavaEnv();
	if (!Env)
	{
		return false;
	}
	jmethodID Method = GetStaticMethod(Env, "StartBleScan", "([Ljava/lang/String;)Z");
	if (!Method)
	{
		return false;
	}

	jclass StringClass = Env->FindClass("java/lang/String");
	jobjectArray JFilter = Env->NewObjectArray(ServiceUUIDFilter.Num(), StringClass, nullptr);
	for (int32 i = 0; i < ServiceUUIDFilter.Num(); ++i)
	{
		jstring JUuid = Env->NewStringUTF(TCHAR_TO_UTF8(*ServiceUUIDFilter[i]));
		Env->SetObjectArrayElement(JFilter, i, JUuid);
		Env->DeleteLocalRef(JUuid);
	}

	const bool bResult = Env->CallStaticBooleanMethod(GetHelperClass(Env), Method, JFilter);
	Env->DeleteLocalRef(JFilter);
	Env->DeleteLocalRef(StringClass);
	return bResult;
}

void FAndroidLinkwavePlatform::StopBleScan()
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "StopBleScan", "()V"))
		{
			Env->CallStaticVoidMethod(GetHelperClass(Env), Method);
		}
	}
}

bool FAndroidLinkwavePlatform::ConnectToBleDevice(const FString& DeviceId)
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "ConnectToBleDevice", "(Ljava/lang/String;)Z"))
		{
			jstring JDeviceId = Env->NewStringUTF(TCHAR_TO_UTF8(*DeviceId));
			bool bResult = Env->CallStaticBooleanMethod(GetHelperClass(Env), Method, JDeviceId);
			Env->DeleteLocalRef(JDeviceId);
			return bResult;
		}
	}
	return false;
}

void FAndroidLinkwavePlatform::DisconnectFromBleDevice(const FString& DeviceId)
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "DisconnectFromBleDevice", "(Ljava/lang/String;)V"))
		{
			jstring JDeviceId = Env->NewStringUTF(TCHAR_TO_UTF8(*DeviceId));
			Env->CallStaticVoidMethod(GetHelperClass(Env), Method, JDeviceId);
			Env->DeleteLocalRef(JDeviceId);
		}
	}
}

bool FAndroidLinkwavePlatform::DiscoverBleServices(const FString& DeviceId)
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "DiscoverBleServices", "(Ljava/lang/String;)Z"))
		{
			jstring JDeviceId = Env->NewStringUTF(TCHAR_TO_UTF8(*DeviceId));
			bool bResult = Env->CallStaticBooleanMethod(GetHelperClass(Env), Method, JDeviceId);
			Env->DeleteLocalRef(JDeviceId);
			return bResult;
		}
	}
	return false;
}

bool FAndroidLinkwavePlatform::ReadBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID)
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "ReadBleCharacteristic", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Z"))
		{
			jstring JDeviceId = Env->NewStringUTF(TCHAR_TO_UTF8(*DeviceId));
			jstring JServiceUUID = Env->NewStringUTF(TCHAR_TO_UTF8(*ServiceUUID));
			jstring JCharUUID = Env->NewStringUTF(TCHAR_TO_UTF8(*CharacteristicUUID));
			bool bResult = Env->CallStaticBooleanMethod(GetHelperClass(Env), Method, JDeviceId, JServiceUUID, JCharUUID);
			Env->DeleteLocalRef(JDeviceId);
			Env->DeleteLocalRef(JServiceUUID);
			Env->DeleteLocalRef(JCharUUID);
			return bResult;
		}
	}
	return false;
}

bool FAndroidLinkwavePlatform::WriteBleCharacteristic(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, const TArray<uint8>& Data, bool bWithResponse)
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "WriteBleCharacteristic", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;[BZ)Z"))
		{
			jstring JDeviceId = Env->NewStringUTF(TCHAR_TO_UTF8(*DeviceId));
			jstring JServiceUUID = Env->NewStringUTF(TCHAR_TO_UTF8(*ServiceUUID));
			jstring JCharUUID = Env->NewStringUTF(TCHAR_TO_UTF8(*CharacteristicUUID));
			jbyteArray JData = ToJByteArray(Env, Data);
			bool bResult = Env->CallStaticBooleanMethod(GetHelperClass(Env), Method, JDeviceId, JServiceUUID, JCharUUID, JData, (jboolean)bWithResponse);
			Env->DeleteLocalRef(JDeviceId);
			Env->DeleteLocalRef(JServiceUUID);
			Env->DeleteLocalRef(JCharUUID);
			Env->DeleteLocalRef(JData);
			return bResult;
		}
	}
	return false;
}

bool FAndroidLinkwavePlatform::SetBleCharacteristicNotify(const FString& DeviceId, const FString& ServiceUUID, const FString& CharacteristicUUID, bool bEnable, bool bIndication)
{
	if (JNIEnv* Env = FAndroidApplication::GetJavaEnv())
	{
		if (jmethodID Method = GetStaticMethod(Env, "SetBleCharacteristicNotify", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;ZZ)Z"))
		{
			jstring JDeviceId = Env->NewStringUTF(TCHAR_TO_UTF8(*DeviceId));
			jstring JServiceUUID = Env->NewStringUTF(TCHAR_TO_UTF8(*ServiceUUID));
			jstring JCharUUID = Env->NewStringUTF(TCHAR_TO_UTF8(*CharacteristicUUID));
			bool bResult = Env->CallStaticBooleanMethod(GetHelperClass(Env), Method, JDeviceId, JServiceUUID, JCharUUID, (jboolean)bEnable, (jboolean)bIndication);
			Env->DeleteLocalRef(JDeviceId);
			Env->DeleteLocalRef(JServiceUUID);
			Env->DeleteLocalRef(JCharUUID);
			return bResult;
		}
	}
	return false;
}

// ---------------- JNI callbacks invoked from Java (LinkwaveHelper.nativeOn*) ----------------

extern "C"
{
	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnPermissionsResult(JNIEnv*, jclass, jboolean bGranted)
	{
		bool bOk = bGranted != 0;
		AsyncTask(ENamedThreads::GameThread, [bOk]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnPermissionsResult_Impl(bOk);
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnWifiNetworkFound(JNIEnv* Env, jclass, jstring JSsid, jstring JBssid, jint SignalPercent, jstring JSecurity, jint FrequencyMHz)
	{
		FString Ssid = FJavaHelper::FStringFromParam(Env, JSsid);
		FString Bssid = FJavaHelper::FStringFromParam(Env, JBssid);
		FString Security = FJavaHelper::FStringFromParam(Env, JSecurity);
		int32 Signal = SignalPercent;
		int32 Freq = FrequencyMHz;

		AsyncTask(ENamedThreads::GameThread, [Ssid, Bssid, Security, Signal, Freq]()
		{
			ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink();
			if (!Sink)
			{
				return;
			}

			FLinkwaveWifiNetwork Info;
			Info.SSID = Ssid;
			Info.BSSID = Bssid;
			Info.SignalStrengthPercent = Signal;
			Info.FrequencyMHz = Freq;

			if (Security == TEXT("Open")) Info.Security = ELinkwaveWifiSecurity::Open;
			else if (Security == TEXT("WEP")) Info.Security = ELinkwaveWifiSecurity::WEP;
			else if (Security == TEXT("WPA")) Info.Security = ELinkwaveWifiSecurity::WPA;
			else if (Security == TEXT("WPA2")) Info.Security = ELinkwaveWifiSecurity::WPA2;
			else if (Security == TEXT("WPA3")) Info.Security = ELinkwaveWifiSecurity::WPA3;
			else Info.Security = ELinkwaveWifiSecurity::Unknown;

			Sink->OnWifiNetworkFound_Impl(Info);
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnWifiScanComplete(JNIEnv*, jclass)
	{
		AsyncTask(ENamedThreads::GameThread, []()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnWifiScanComplete_Impl();
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnWifiEnabledChanged(JNIEnv*, jclass, jboolean bEnabled)
	{
		const bool bOn = bEnabled != 0;
		AsyncTask(ENamedThreads::GameThread, [bOn]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnWifiEnabledChanged_Impl(bOn);
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnBleEnabledChanged(JNIEnv*, jclass, jboolean bEnabled)
	{
		const bool bOn = bEnabled != 0;
		AsyncTask(ENamedThreads::GameThread, [bOn]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnBleEnabledChanged_Impl(bOn);
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnBleDeviceFound(JNIEnv* Env, jclass, jstring JDeviceId, jstring JDeviceName, jint Rssi, jint ManufacturerId, jbyteArray JManufacturerData)
	{
		FString DeviceId = FJavaHelper::FStringFromParam(Env, JDeviceId);
		FString DeviceName = FJavaHelper::FStringFromParam(Env, JDeviceName);
		int32 RssiVal = Rssi;
		int32 MfgId = ManufacturerId;
		TArray<uint8> MfgData = FromJByteArray(Env, JManufacturerData);

		AsyncTask(ENamedThreads::GameThread, [DeviceId, DeviceName, RssiVal, MfgId, MfgData]()
		{
			ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink();
			if (!Sink)
			{
				return;
			}
			FLinkwaveBleDevice Info;
			Info.DeviceId = DeviceId;
			Info.DeviceName = DeviceName;
			Info.SignalStrengthRSSI = RssiVal;
			Info.bIsConnectable = true;
			Info.ManufacturerId = MfgId;
			Info.ManufacturerData = MfgData;
			Sink->OnBleDeviceFound_Impl(Info);
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnConnectedDevicesRetrieved(JNIEnv* Env, jclass, jobjectArray JIds, jobjectArray JNames)
	{
		TArray<FLinkwaveBleDevice> Devices;
		const jsize Count = Env->GetArrayLength(JIds);
		for (jsize i = 0; i < Count; ++i)
		{
			jstring JId = (jstring)Env->GetObjectArrayElement(JIds, i);
			jstring JName = (jstring)Env->GetObjectArrayElement(JNames, i);

			FLinkwaveBleDevice Info;
			Info.DeviceId = FJavaHelper::FStringFromParam(Env, JId);
			Info.DeviceName = FJavaHelper::FStringFromParam(Env, JName);
			Info.bIsConnected = true;
			Info.bIsConnectable = true;
			Devices.Add(Info);

			Env->DeleteLocalRef(JId);
			Env->DeleteLocalRef(JName);
		}

		AsyncTask(ENamedThreads::GameThread, [Devices]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnConnectedBleDevicesRetrieved_Impl(Devices);
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnPairedDevicesRetrieved(JNIEnv* Env, jclass, jobjectArray JIds, jobjectArray JNames, jintArray JTypes, jbooleanArray JConnected)
	{
		TArray<FLinkwaveBleDevice> Devices;
		const jsize Count = Env->GetArrayLength(JIds);

		jint* Types = Env->GetIntArrayElements(JTypes, nullptr);
		jboolean* Connected = Env->GetBooleanArrayElements(JConnected, nullptr);

		for (jsize i = 0; i < Count; ++i)
		{
			jstring JId = (jstring)Env->GetObjectArrayElement(JIds, i);
			jstring JName = (jstring)Env->GetObjectArrayElement(JNames, i);

			FLinkwaveBleDevice Info;
			Info.DeviceId = FJavaHelper::FStringFromParam(Env, JId);
			Info.DeviceName = FJavaHelper::FStringFromParam(Env, JName);
			Info.bIsPaired = true;
			Info.bIsConnectable = true;
			Info.bIsConnected = Connected[i] != 0;
			Info.DeviceType = static_cast<ELinkwaveBleDeviceType>(Types[i]);
			Devices.Add(Info);

			Env->DeleteLocalRef(JId);
			Env->DeleteLocalRef(JName);
		}

		Env->ReleaseIntArrayElements(JTypes, Types, JNI_ABORT);
		Env->ReleaseBooleanArrayElements(JConnected, Connected, JNI_ABORT);

		AsyncTask(ENamedThreads::GameThread, [Devices]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnPairedDevicesRetrieved_Impl(Devices);
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnBleScanComplete(JNIEnv*, jclass)
	{
		AsyncTask(ENamedThreads::GameThread, []()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnBleScanComplete_Impl();
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnBleConnectionStateChanged(JNIEnv* Env, jclass, jstring JDeviceId, jint NewState)
	{
		FString DeviceId = FJavaHelper::FStringFromParam(Env, JDeviceId);
		int32 State = NewState;

		AsyncTask(ENamedThreads::GameThread, [DeviceId, State]()
		{
			ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink();
			if (!Sink)
			{
				return;
			}
			ELinkwaveBleConnectionState Mapped = ELinkwaveBleConnectionState::Disconnected;
			switch (State)
			{
			case 1: Mapped = ELinkwaveBleConnectionState::Connecting; break;
			case 2: Mapped = ELinkwaveBleConnectionState::Connected; break;
			default: Mapped = ELinkwaveBleConnectionState::Disconnected; break;
			}
			Sink->OnBleConnectionStateChanged_Impl(DeviceId, Mapped);
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnBleServicesDiscovered(JNIEnv* Env, jclass, jstring JDeviceId, jobjectArray JServiceUUIDs, jobjectArray JCharUUIDs, jbooleanArray JCanRead, jbooleanArray JCanWrite, jbooleanArray JCanNotify)
	{
		FString DeviceId = FJavaHelper::FStringFromParam(Env, JDeviceId);

		TArray<FLinkwaveBleCharacteristic> Characteristics;
		jsize Count = Env->GetArrayLength(JServiceUUIDs);

		jboolean* ReadFlags = Env->GetBooleanArrayElements(JCanRead, nullptr);
		jboolean* WriteFlags = Env->GetBooleanArrayElements(JCanWrite, nullptr);
		jboolean* NotifyFlags = Env->GetBooleanArrayElements(JCanNotify, nullptr);

		for (jsize i = 0; i < Count; ++i)
		{
			jstring JService = (jstring)Env->GetObjectArrayElement(JServiceUUIDs, i);
			jstring JChar = (jstring)Env->GetObjectArrayElement(JCharUUIDs, i);

			FLinkwaveBleCharacteristic Info;
			Info.ServiceUUID = FJavaHelper::FStringFromParam(Env, JService);
			Info.CharacteristicUUID = FJavaHelper::FStringFromParam(Env, JChar);
			Info.bCanRead = ReadFlags[i] != 0;
			Info.bCanWrite = WriteFlags[i] != 0;
			Info.bCanNotify = NotifyFlags[i] != 0;
			Characteristics.Add(Info);

			Env->DeleteLocalRef(JService);
			Env->DeleteLocalRef(JChar);
		}

		Env->ReleaseBooleanArrayElements(JCanRead, ReadFlags, JNI_ABORT);
		Env->ReleaseBooleanArrayElements(JCanWrite, WriteFlags, JNI_ABORT);
		Env->ReleaseBooleanArrayElements(JCanNotify, NotifyFlags, JNI_ABORT);

		AsyncTask(ENamedThreads::GameThread, [DeviceId, Characteristics]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnBleServicesDiscovered_Impl(DeviceId, Characteristics);
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnBleCharacteristicRead(JNIEnv* Env, jclass, jstring JDeviceId, jstring JCharUUID, jbyteArray JData, jboolean bSuccess)
	{
		FString DeviceId = FJavaHelper::FStringFromParam(Env, JDeviceId);
		FString CharUUID = FJavaHelper::FStringFromParam(Env, JCharUUID);
		TArray<uint8> Data = FromJByteArray(Env, JData);
		bool bOk = bSuccess != 0;

		AsyncTask(ENamedThreads::GameThread, [DeviceId, CharUUID, Data, bOk]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnBleCharacteristicRead_Impl(DeviceId, CharUUID, Data, bOk ? ELinkwaveBleResult::Success : ELinkwaveBleResult::Failed);
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnBleCharacteristicWritten(JNIEnv* Env, jclass, jstring JDeviceId, jstring JCharUUID, jboolean bSuccess)
	{
		FString DeviceId = FJavaHelper::FStringFromParam(Env, JDeviceId);
		FString CharUUID = FJavaHelper::FStringFromParam(Env, JCharUUID);
		bool bOk = bSuccess != 0;

		AsyncTask(ENamedThreads::GameThread, [DeviceId, CharUUID, bOk]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnBleCharacteristicWritten_Impl(DeviceId, CharUUID, bOk ? ELinkwaveBleResult::Success : ELinkwaveBleResult::Failed);
			}
		});
	}

	JNIEXPORT void JNICALL Java_com_linkwave_LinkwaveHelper_nativeOnBleCharacteristicNotified(JNIEnv* Env, jclass, jstring JDeviceId, jstring JCharUUID, jbyteArray JData)
	{
		FString DeviceId = FJavaHelper::FStringFromParam(Env, JDeviceId);
		FString CharUUID = FJavaHelper::FStringFromParam(Env, JCharUUID);
		TArray<uint8> Data = FromJByteArray(Env, JData);

		AsyncTask(ENamedThreads::GameThread, [DeviceId, CharUUID, Data]()
		{
			if (ILinkwaveEventSink* Sink = FAndroidLinkwavePlatform::GetActiveSink())
			{
				Sink->OnBleCharacteristicNotified_Impl(DeviceId, CharUUID, Data);
			}
		});
	}
}

#endif // PLATFORM_ANDROID
