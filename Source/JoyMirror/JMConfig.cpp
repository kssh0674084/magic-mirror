#include "JMConfig.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"

namespace
{
	UJMConfig* GConfigInstance = nullptr;
}

UJMConfig& UJMConfig::Get()
{
	if (!GConfigInstance)
	{
		GConfigInstance = NewObject<UJMConfig>();
		GConfigInstance->AddToRoot();
		GConfigInstance->Load();
	}
	return *GConfigInstance;
}

FString UJMConfig::IniPath()
{
	return FPaths::ProjectSavedDir() / TEXT("JoyMirror.ini");
}

void UJMConfig::Load()
{
	const FString Ini = IniPath();
	GConfig->GetString(TEXT("API"), TEXT("Host"), Host, Ini);
	GConfig->GetInt(TEXT("API"), TEXT("Port"), Port, Ini);
	GConfig->GetInt(TEXT("API"), TEXT("Width"), Width, Ini);
	GConfig->GetInt(TEXT("API"), TEXT("Height"), Height, Ini);
	GConfig->GetInt(TEXT("API"), TEXT("Quality"), Quality, Ini);
	GConfig->GetInt(TEXT("API"), TEXT("Steps"), Steps, Ini);
	GConfig->GetInt(TEXT("API"), TEXT("MaxTemporalIds"), MaxTemporalIds, Ini);
	GConfig->GetString(TEXT("API"), TEXT("Path"), Path, Ini);
	GConfig->GetString(TEXT("API"), TEXT("Preset"), Preset, Ini);

	Width = FMath::Clamp(Width / 24 * 24, 240, 1920);
	Height = FMath::Clamp(Height / 24 * 24, 240, 1080);
	Quality = FMath::Clamp(Quality, 30, 98);
	Steps = FMath::Clamp(Steps, 1, 8);
	MaxTemporalIds = FMath::Clamp(MaxTemporalIds, 1, 16);
}

void UJMConfig::Save() const
{
	const FString Ini = IniPath();
	GConfig->SetString(TEXT("API"), TEXT("Host"), *Host, Ini);
	GConfig->SetInt(TEXT("API"), TEXT("Port"), Port, Ini);
	GConfig->SetInt(TEXT("API"), TEXT("Width"), Width, Ini);
	GConfig->SetInt(TEXT("API"), TEXT("Height"), Height, Ini);
	GConfig->SetInt(TEXT("API"), TEXT("Quality"), Quality, Ini);
	GConfig->SetInt(TEXT("API"), TEXT("Steps"), Steps, Ini);
	GConfig->SetInt(TEXT("API"), TEXT("MaxTemporalIds"), MaxTemporalIds, Ini);
	GConfig->SetString(TEXT("API"), TEXT("Path"), *Path, Ini);
	GConfig->SetString(TEXT("API"), TEXT("Preset"), *Preset, Ini);
	GConfig->Flush(false, Ini);
}
