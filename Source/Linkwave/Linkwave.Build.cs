using UnrealBuildTool;
using System.IO;

public class Linkwave : ModuleRules
{
	public Linkwave(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bEnableExceptions = true;

		PublicIncludePaths.AddRange(new string[] { });
		PrivateIncludePaths.AddRange(new string[] { });

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Projects"
		});

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			// C++/WinRT for Bluetooth LE (Windows.Devices.Bluetooth) and WlanAPI for WiFi scanning.
			bUseUnity = false;
			PublicSystemLibraries.Add("windowsapp.lib");
			PublicSystemLibraries.Add("wlanapi.lib");
			PublicSystemLibraries.Add("ole32.lib"); // CoIncrementMTAUsage / CoDecrementMTAUsage

			// The cppwinrt headers (winrt/*.h) live in a Windows SDK subfolder that isn't on UBT's
			// default include path, so it has to be added explicitly.
			string WindowsSdkDir = Target.WindowsPlatform.WindowsSdkDir;
			string WindowsSdkVersion = Target.WindowsPlatform.WindowsSdkVersion;
			if (!string.IsNullOrEmpty(WindowsSdkDir) && !string.IsNullOrEmpty(WindowsSdkVersion))
			{
				PublicSystemIncludePaths.Add(Path.Combine(WindowsSdkDir, "Include", WindowsSdkVersion, "cppwinrt"));
			}
		}

		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			PrivateDependencyModuleNames.Add("Launch");

			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "..", "..", "Linkwave_UPL_Android.xml"));
		}
	}
}
