package com.linkwave;

import android.app.Activity;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothClass;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattDescriptor;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanFilter;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.pm.PackageManager;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.ParcelUuid;
import android.provider.Settings;
import android.util.Log;
import android.util.SparseArray;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.UUID;

/**
 * Bridges Android BLE (BluetoothLeScanner/BluetoothGatt) and WiFi (WifiManager) APIs
 * to the native Linkwave plugin via JNI. All public methods are called
 * from native code on an arbitrary thread; results are posted back via the
 * nativeOn* callbacks, which the native side hops to the game thread.
 */
public class LinkwaveHelper
{
	private static final String TAG = "Linkwave";

	private static Activity GameActivity;
	private static BluetoothLeScanner BleScanner;
	private static WifiManager WifiMgr;
	private static final HashMap<String, BluetoothGatt> ConnectedGatts = new HashMap<String, BluetoothGatt>();
	private static BroadcastReceiver WifiScanReceiver;
	private static BroadcastReceiver WifiStateReceiver;
	private static BroadcastReceiver BluetoothStateReceiver;

	public static void Init(Activity InActivity)
	{
		GameActivity = InActivity;
		BluetoothManager BtManager = (BluetoothManager) InActivity.getSystemService(Context.BLUETOOTH_SERVICE);
		if (BtManager != null && BtManager.getAdapter() != null)
		{
			BleScanner = BtManager.getAdapter().getBluetoothLeScanner();
		}
		WifiMgr = (WifiManager) InActivity.getApplicationContext().getSystemService(Context.WIFI_SERVICE);
	}

	// ---------------- Permissions ----------------

	private static final int PERMISSION_REQUEST_CODE = 0x57494642; // "WIFB"

	private static String[] GetRequiredPermissions()
	{
		List<String> Perms = new ArrayList<String>();
		Perms.add(android.Manifest.permission.ACCESS_FINE_LOCATION);
		Perms.add(android.Manifest.permission.ACCESS_WIFI_STATE);
		Perms.add(android.Manifest.permission.CHANGE_WIFI_STATE);

		if (Build.VERSION.SDK_INT >= 31) // Build.VERSION_CODES.S
		{
			Perms.add("android.permission.BLUETOOTH_SCAN");
			Perms.add("android.permission.BLUETOOTH_CONNECT");
		}
		else
		{
			Perms.add(android.Manifest.permission.BLUETOOTH);
			Perms.add(android.Manifest.permission.BLUETOOTH_ADMIN);
		}

		return Perms.toArray(new String[0]);
	}

	public static boolean HasRequiredPermissions()
	{
		if (GameActivity == null)
		{
			return false;
		}
		for (String Perm : GetRequiredPermissions())
		{
			if (GameActivity.checkSelfPermission(Perm) != PackageManager.PERMISSION_GRANTED)
			{
				return false;
			}
		}
		return true;
	}

	public static void RequestRuntimePermissions()
	{
		if (GameActivity == null)
		{
			return;
		}
		if (HasRequiredPermissions())
		{
			nativeOnPermissionsResult(true);
			return;
		}
		GameActivity.requestPermissions(GetRequiredPermissions(), PERMISSION_REQUEST_CODE);
	}

	// Called from the engine's GameActivity.onRequestPermissionsResult via UPL injection.
	public static void OnRequestPermissionsResult(int RequestCode, String[] Permissions, int[] GrantResults)
	{
		if (RequestCode != PERMISSION_REQUEST_CODE)
		{
			return;
		}
		boolean bAllGranted = true;
		for (int Result : GrantResults)
		{
			if (Result != PackageManager.PERMISSION_GRANTED)
			{
				bAllGranted = false;
				break;
			}
		}
		nativeOnPermissionsResult(bAllGranted);
	}

	// ---------------- WiFi ----------------

	public static boolean IsWifiSupported()
	{
		return WifiMgr != null;
	}

	public static boolean IsWifiEnabled()
	{
		return WifiMgr != null && WifiMgr.isWifiEnabled();
	}

	// Ask the OS to turn Wi-Fi on or off. Android 10+ can't silently change it, so we open the system
	// Wi-Fi panel for the user; older versions toggle directly. The state-change receiver reports the result.
	public static void RequestSetWifiEnabled(boolean bEnable)
	{
		if (GameActivity == null)
		{
			return;
		}

		RegisterWifiStateReceiver();

		if (WifiMgr != null && WifiMgr.isWifiEnabled() == bEnable)
		{
			nativeOnWifiEnabledChanged(bEnable);
			return;
		}

		if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) // Android 10+: must let the user toggle
		{
			Intent panel = new Intent(Settings.Panel.ACTION_WIFI);
			panel.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
			GameActivity.startActivity(panel);
		}
		else if (WifiMgr != null)
		{
			WifiMgr.setWifiEnabled(bEnable); // deprecated but works pre-Android 10
		}
	}

	private static void RegisterWifiStateReceiver()
	{
		if (WifiStateReceiver != null || GameActivity == null)
		{
			return;
		}
		WifiStateReceiver = new BroadcastReceiver()
		{
			@Override
			public void onReceive(Context Ctx, Intent In)
			{
				int State = In.getIntExtra(WifiManager.EXTRA_WIFI_STATE, WifiManager.WIFI_STATE_UNKNOWN);
				if (State == WifiManager.WIFI_STATE_ENABLED) nativeOnWifiEnabledChanged(true);
				else if (State == WifiManager.WIFI_STATE_DISABLED) nativeOnWifiEnabledChanged(false);
			}
		};
		GameActivity.getApplicationContext().registerReceiver(WifiStateReceiver, new IntentFilter(WifiManager.WIFI_STATE_CHANGED_ACTION));
	}

	public static boolean StartWifiScan()
	{
		if (WifiMgr == null)
		{
			return false;
		}

		if (WifiScanReceiver == null)
		{
			WifiScanReceiver = new BroadcastReceiver()
			{
				@Override
				public void onReceive(Context Ctx, Intent Intent)
				{
					boolean bSuccess = Intent.getBooleanExtra(WifiManager.EXTRA_RESULTS_UPDATED, false);
					ReportWifiResults();
				}
			};
			GameActivity.getApplicationContext().registerReceiver(WifiScanReceiver, new IntentFilter(WifiManager.SCAN_RESULTS_AVAILABLE_ACTION));
		}

		return WifiMgr.startScan();
	}

	private static void ReportWifiResults()
	{
		try
		{
			List<android.net.wifi.ScanResult> Results = WifiMgr.getScanResults();
			for (android.net.wifi.ScanResult Result : Results)
			{
				int SignalPercent = WifiManager.calculateSignalLevel(Result.level, 100);
				String Security = GetSecurity(Result);
				nativeOnWifiNetworkFound(Result.SSID, Result.BSSID, SignalPercent, Security, Result.frequency);
			}
		}
		catch (SecurityException e)
		{
			Log.w(TAG, "Missing location permission for WiFi scan results", e);
		}
		nativeOnWifiScanComplete();
	}

	private static String GetSecurity(android.net.wifi.ScanResult Result)
	{
		String Caps = Result.capabilities;
		if (Caps == null || Caps.isEmpty() || Caps.contains("[ESS]") && !Caps.contains("WPA") && !Caps.contains("WEP"))
		{
			return "Open";
		}
		if (Caps.contains("WPA3")) return "WPA3";
		if (Caps.contains("WPA2")) return "WPA2";
		if (Caps.contains("WPA")) return "WPA";
		if (Caps.contains("WEP")) return "WEP";
		return "Unknown";
	}

	// ---------------- Bluetooth LE ----------------

	public static boolean IsBleSupported()
	{
		return BleScanner != null;
	}

	public static boolean IsBleEnabled()
	{
		if (GameActivity == null)
		{
			return false;
		}
		BluetoothManager BtManager = (BluetoothManager) GameActivity.getSystemService(Context.BLUETOOTH_SERVICE);
		return BtManager != null && BtManager.getAdapter() != null && BtManager.getAdapter().isEnabled();
	}

	// Ask the OS to turn Bluetooth on or off. Modern Android can't silently change it: enabling shows the
	// ACTION_REQUEST_ENABLE prompt; disabling is best-effort (works < Android 13) else opens Bluetooth settings.
	public static void RequestSetBluetoothEnabled(boolean bEnable)
	{
		if (GameActivity == null)
		{
			return;
		}

		BluetoothManager BtManager = (BluetoothManager) GameActivity.getSystemService(Context.BLUETOOTH_SERVICE);
		BluetoothAdapter Adapter = (BtManager != null) ? BtManager.getAdapter() : null;
		if (Adapter == null)
		{
			nativeOnBleEnabledChanged(false); // no Bluetooth hardware
			return;
		}

		RegisterBluetoothStateReceiver();

		if (Adapter.isEnabled() == bEnable)
		{
			nativeOnBleEnabledChanged(bEnable);
			return;
		}

		try
		{
			if (bEnable)
			{
				// System "Allow this app to turn on Bluetooth?" dialog (needs BLUETOOTH_CONNECT on Android 12+).
				Intent enable = new Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE);
				enable.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
				GameActivity.startActivity(enable);
			}
			else if (!Adapter.disable()) // deprecated/no-op on Android 13+: fall back to settings
			{
				Intent settings = new Intent(Settings.ACTION_BLUETOOTH_SETTINGS);
				settings.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
				GameActivity.startActivity(settings);
			}
		}
		catch (SecurityException e)
		{
			Log.w(TAG, "Missing BLUETOOTH_CONNECT to change Bluetooth state", e);
		}
	}

	private static void RegisterBluetoothStateReceiver()
	{
		if (BluetoothStateReceiver != null || GameActivity == null)
		{
			return;
		}
		BluetoothStateReceiver = new BroadcastReceiver()
		{
			@Override
			public void onReceive(Context Ctx, Intent In)
			{
				int State = In.getIntExtra(BluetoothAdapter.EXTRA_STATE, BluetoothAdapter.ERROR);
				if (State == BluetoothAdapter.STATE_ON) nativeOnBleEnabledChanged(true);
				else if (State == BluetoothAdapter.STATE_OFF) nativeOnBleEnabledChanged(false);
			}
		};
		GameActivity.getApplicationContext().registerReceiver(BluetoothStateReceiver, new IntentFilter(BluetoothAdapter.ACTION_STATE_CHANGED));
	}

	private static final ScanCallback BleScanCallback = new ScanCallback()
	{
		@Override
		public void onScanResult(int CallbackType, ScanResult Result)
		{
			BluetoothDevice Device = Result.getDevice();
			String Name = Device.getName();

			int MfgId = -1;
			byte[] MfgData = null;
			if (Result.getScanRecord() != null)
			{
				SparseArray<byte[]> Msd = Result.getScanRecord().getManufacturerSpecificData();
				if (Msd != null && Msd.size() > 0)
				{
					MfgId = Msd.keyAt(0);
					MfgData = Msd.valueAt(0);
				}
			}

			nativeOnBleDeviceFound(Device.getAddress(), Name == null ? "" : Name, Result.getRssi(), MfgId, MfgData);
		}
	};

	// serviceUuids: if non-empty, only devices advertising at least one of those services are reported.
	public static boolean StartBleScan(String[] serviceUuids)
	{
		if (BleScanner == null)
		{
			return false;
		}

		if (serviceUuids != null && serviceUuids.length > 0)
		{
			ArrayList<ScanFilter> Filters = new ArrayList<ScanFilter>();
			for (String U : serviceUuids)
			{
				try
				{
					Filters.add(new ScanFilter.Builder().setServiceUuid(ParcelUuid.fromString(U)).build());
				}
				catch (Exception e)
				{
					Log.w(TAG, "Ignoring invalid service UUID filter: " + U, e);
				}
			}
			ScanSettings Settings = new ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build();
			BleScanner.startScan(Filters, Settings, BleScanCallback);
		}
		else
		{
			BleScanner.startScan(BleScanCallback);
		}
		return true;
	}

	// Enumerate devices already connected at the OS level (proper names), reported via nativeOnConnectedDevicesRetrieved.
	public static void GetConnectedDevices()
	{
		if (GameActivity == null)
		{
			nativeOnConnectedDevicesRetrieved(new String[0], new String[0]);
			return;
		}
		BluetoothManager BtManager = (BluetoothManager) GameActivity.getSystemService(Context.BLUETOOTH_SERVICE);
		List<BluetoothDevice> Devices = (BtManager != null) ? BtManager.getConnectedDevices(BluetoothProfile.GATT) : null;
		if (Devices == null)
		{
			nativeOnConnectedDevicesRetrieved(new String[0], new String[0]);
			return;
		}

		int N = Devices.size();
		String[] Ids = new String[N];
		String[] Names = new String[N];
		for (int i = 0; i < N; i++)
		{
			BluetoothDevice D = Devices.get(i);
			Ids[i] = D.getAddress();
			String Nm = D.getName();
			Names[i] = (Nm == null) ? "" : Nm;
		}
		nativeOnConnectedDevicesRetrieved(Ids, Names);
	}

	// Enumerate ALL paired/bonded devices (classic + BLE) — the "Your devices" list — with name, type
	// and current connected state. Reported via nativeOnPairedDevicesRetrieved.
	public static void GetPairedDevices()
	{
		String[] Empty = new String[0];
		if (GameActivity == null)
		{
			nativeOnPairedDevicesRetrieved(Empty, Empty, new int[0], new boolean[0]);
			return;
		}
		BluetoothManager BtManager = (BluetoothManager) GameActivity.getSystemService(Context.BLUETOOTH_SERVICE);
		BluetoothAdapter Adapter = (BtManager != null) ? BtManager.getAdapter() : null;

		java.util.Set<BluetoothDevice> Bonded = null;
		try
		{
			if (Adapter != null) Bonded = Adapter.getBondedDevices();
		}
		catch (SecurityException e)
		{
			Log.w(TAG, "Missing BLUETOOTH_CONNECT to list paired devices", e);
		}
		if (Bonded == null)
		{
			nativeOnPairedDevicesRetrieved(Empty, Empty, new int[0], new boolean[0]);
			return;
		}

		int N = Bonded.size();
		String[] Ids = new String[N];
		String[] Names = new String[N];
		int[] Types = new int[N];
		boolean[] Connected = new boolean[N];
		int i = 0;
		for (BluetoothDevice D : Bonded)
		{
			Ids[i] = D.getAddress();
			String Nm = D.getName();
			Names[i] = (Nm == null) ? "" : Nm;
			Types[i] = MapBtClassToType(D);
			Connected[i] = IsClassicConnected(D);
			i++;
		}
		nativeOnPairedDevicesRetrieved(Ids, Names, Types, Connected);
	}

	// Maps the Bluetooth major class to ELinkwaveBleDeviceType ordinals (see LinkwaveTypes.h).
	private static int MapBtClassToType(BluetoothDevice D)
	{
		BluetoothClass Cls = D.getBluetoothClass();
		if (Cls == null)
		{
			return 0; // Unknown
		}
		switch (Cls.getMajorDeviceClass())
		{
			case BluetoothClass.Device.Major.COMPUTER:     return 1;
			case BluetoothClass.Device.Major.PHONE:        return 2;
			case BluetoothClass.Device.Major.AUDIO_VIDEO:  return 3;
			case BluetoothClass.Device.Major.PERIPHERAL:   return 4;
			case BluetoothClass.Device.Major.WEARABLE:     return 5;
			case BluetoothClass.Device.Major.HEALTH:       return 6;
			case BluetoothClass.Device.Major.IMAGING:      return 7;
			case BluetoothClass.Device.Major.NETWORKING:   return 8;
			case BluetoothClass.Device.Major.TOY:          return 9;
			default:                                       return 0;
		}
	}

	// There is no clean public API for "is this classic device connected", so we use the hidden
	// BluetoothDevice.isConnected() via reflection. Best-effort: returns false if unavailable.
	private static boolean IsClassicConnected(BluetoothDevice D)
	{
		try
		{
			return (Boolean) D.getClass().getMethod("isConnected").invoke(D);
		}
		catch (Exception e)
		{
			return false;
		}
	}

	public static void StopBleScan()
	{
		if (BleScanner != null)
		{
			BleScanner.stopScan(BleScanCallback);
		}
		nativeOnBleScanComplete();
	}

	public static boolean ConnectToBleDevice(String DeviceId)
	{
		BluetoothManager BtManager = (BluetoothManager) GameActivity.getSystemService(Context.BLUETOOTH_SERVICE);
		if (BtManager == null || BtManager.getAdapter() == null)
		{
			return false;
		}

		BluetoothDevice Device = BtManager.getAdapter().getRemoteDevice(DeviceId);
		if (Device == null)
		{
			return false;
		}

		nativeOnBleConnectionStateChanged(DeviceId, 1); // Connecting
		BluetoothGatt Gatt = Device.connectGatt(GameActivity, false, new GattCallback(DeviceId));
		if (Gatt != null)
		{
			ConnectedGatts.put(DeviceId, Gatt);
			return true;
		}
		return false;
	}

	public static void DisconnectFromBleDevice(String DeviceId)
	{
		BluetoothGatt Gatt = ConnectedGatts.get(DeviceId);
		if (Gatt != null)
		{
			Gatt.disconnect();
			Gatt.close();
			ConnectedGatts.remove(DeviceId);
		}
		nativeOnBleConnectionStateChanged(DeviceId, 0); // Disconnected
	}

	public static boolean DiscoverBleServices(String DeviceId)
	{
		BluetoothGatt Gatt = ConnectedGatts.get(DeviceId);
		if (Gatt == null)
		{
			return false;
		}
		return Gatt.discoverServices();
	}

	public static boolean ReadBleCharacteristic(String DeviceId, String ServiceUUID, String CharacteristicUUID)
	{
		BluetoothGattCharacteristic Characteristic = FindCharacteristic(DeviceId, ServiceUUID, CharacteristicUUID);
		BluetoothGatt Gatt = ConnectedGatts.get(DeviceId);
		if (Characteristic == null || Gatt == null)
		{
			return false;
		}
		return Gatt.readCharacteristic(Characteristic);
	}

	public static boolean WriteBleCharacteristic(String DeviceId, String ServiceUUID, String CharacteristicUUID, byte[] Data, boolean bWithResponse)
	{
		BluetoothGattCharacteristic Characteristic = FindCharacteristic(DeviceId, ServiceUUID, CharacteristicUUID);
		BluetoothGatt Gatt = ConnectedGatts.get(DeviceId);
		if (Characteristic == null || Gatt == null)
		{
			return false;
		}
		Characteristic.setWriteType(bWithResponse ? BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT : BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE);
		Characteristic.setValue(Data);
		return Gatt.writeCharacteristic(Characteristic);
	}

	public static boolean SetBleCharacteristicNotify(String DeviceId, String ServiceUUID, String CharacteristicUUID, boolean bEnable, boolean bIndication)
	{
		BluetoothGattCharacteristic Characteristic = FindCharacteristic(DeviceId, ServiceUUID, CharacteristicUUID);
		BluetoothGatt Gatt = ConnectedGatts.get(DeviceId);
		if (Characteristic == null || Gatt == null)
		{
			return false;
		}

		Gatt.setCharacteristicNotification(Characteristic, bEnable);

		BluetoothGattDescriptor Descriptor = Characteristic.getDescriptor(UUID.fromString("00002902-0000-1000-8000-00805f9b34fb"));
		if (Descriptor != null)
		{
			byte[] EnableValue = bIndication
				? BluetoothGattDescriptor.ENABLE_INDICATION_VALUE
				: BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE;
			Descriptor.setValue(bEnable ? EnableValue : BluetoothGattDescriptor.DISABLE_NOTIFICATION_VALUE);
			Gatt.writeDescriptor(Descriptor);
		}
		return true;
	}

	private static BluetoothGattCharacteristic FindCharacteristic(String DeviceId, String ServiceUUID, String CharacteristicUUID)
	{
		BluetoothGatt Gatt = ConnectedGatts.get(DeviceId);
		if (Gatt == null)
		{
			return null;
		}
		BluetoothGattService Service = Gatt.getService(UUID.fromString(ServiceUUID));
		if (Service == null)
		{
			return null;
		}
		return Service.getCharacteristic(UUID.fromString(CharacteristicUUID));
	}

	private static class GattCallback extends BluetoothGattCallback
	{
		private final String DeviceId;

		GattCallback(String InDeviceId)
		{
			DeviceId = InDeviceId;
		}

		@Override
		public void onConnectionStateChange(BluetoothGatt Gatt, int Status, int NewState)
		{
			int MappedState = (NewState == BluetoothProfile.STATE_CONNECTED) ? 2 : 0;
			nativeOnBleConnectionStateChanged(DeviceId, MappedState);
		}

		@Override
		public void onServicesDiscovered(BluetoothGatt Gatt, int Status)
		{
			List<BluetoothGattService> Services = Gatt.getServices();
			int Count = 0;
			for (BluetoothGattService Service : Services)
			{
				Count += Service.getCharacteristics().size();
			}

			String[] ServiceUUIDs = new String[Count];
			String[] CharUUIDs = new String[Count];
			boolean[] CanRead = new boolean[Count];
			boolean[] CanWrite = new boolean[Count];
			boolean[] CanNotify = new boolean[Count];

			int Index = 0;
			for (BluetoothGattService Service : Services)
			{
				for (BluetoothGattCharacteristic Characteristic : Service.getCharacteristics())
				{
					ServiceUUIDs[Index] = Service.getUuid().toString();
					CharUUIDs[Index] = Characteristic.getUuid().toString();
					int Props = Characteristic.getProperties();
					CanRead[Index] = (Props & BluetoothGattCharacteristic.PROPERTY_READ) != 0;
					CanWrite[Index] = (Props & (BluetoothGattCharacteristic.PROPERTY_WRITE | BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE)) != 0;
					CanNotify[Index] = (Props & BluetoothGattCharacteristic.PROPERTY_NOTIFY) != 0;
					Index++;
				}
			}

			nativeOnBleServicesDiscovered(DeviceId, ServiceUUIDs, CharUUIDs, CanRead, CanWrite, CanNotify);
		}

		@Override
		public void onCharacteristicRead(BluetoothGatt Gatt, BluetoothGattCharacteristic Characteristic, int Status)
		{
			boolean bSuccess = Status == BluetoothGatt.GATT_SUCCESS;
			nativeOnBleCharacteristicRead(DeviceId, Characteristic.getUuid().toString(), Characteristic.getValue(), bSuccess);
		}

		@Override
		public void onCharacteristicWrite(BluetoothGatt Gatt, BluetoothGattCharacteristic Characteristic, int Status)
		{
			boolean bSuccess = Status == BluetoothGatt.GATT_SUCCESS;
			nativeOnBleCharacteristicWritten(DeviceId, Characteristic.getUuid().toString(), bSuccess);
		}

		@Override
		public void onCharacteristicChanged(BluetoothGatt Gatt, BluetoothGattCharacteristic Characteristic)
		{
			nativeOnBleCharacteristicNotified(DeviceId, Characteristic.getUuid().toString(), Characteristic.getValue());
		}
	}

	// ---------------- Native callbacks (implemented in AndroidLinkwavePlatform.cpp) ----------------

	private static native void nativeOnPermissionsResult(boolean bGranted);

	private static native void nativeOnWifiNetworkFound(String SSID, String BSSID, int SignalPercent, String Security, int FrequencyMHz);
	private static native void nativeOnWifiScanComplete();
	private static native void nativeOnWifiEnabledChanged(boolean bEnabled);
	private static native void nativeOnBleEnabledChanged(boolean bEnabled);

	private static native void nativeOnBleDeviceFound(String DeviceId, String DeviceName, int Rssi, int ManufacturerId, byte[] ManufacturerData);
	private static native void nativeOnConnectedDevicesRetrieved(String[] DeviceIds, String[] DeviceNames);
	private static native void nativeOnPairedDevicesRetrieved(String[] DeviceIds, String[] DeviceNames, int[] Types, boolean[] Connected);
	private static native void nativeOnBleScanComplete();

	private static native void nativeOnBleConnectionStateChanged(String DeviceId, int NewState);
	private static native void nativeOnBleServicesDiscovered(String DeviceId, String[] ServiceUUIDs, String[] CharUUIDs, boolean[] CanRead, boolean[] CanWrite, boolean[] CanNotify);
	private static native void nativeOnBleCharacteristicRead(String DeviceId, String CharacteristicUUID, byte[] Data, boolean bSuccess);
	private static native void nativeOnBleCharacteristicWritten(String DeviceId, String CharacteristicUUID, boolean bSuccess);
	private static native void nativeOnBleCharacteristicNotified(String DeviceId, String CharacteristicUUID, byte[] Data);
}
