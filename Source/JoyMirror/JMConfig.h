#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "JMConfig.generated.h"

/** Persistent app settings (Saved/JoyMirror.ini, editable via adb pull/push). */
UCLASS()
class JOYMIRROR_API UJMConfig : public UObject
{
	GENERATED_BODY()

public:
	static UJMConfig& Get();
	static FString IniPath();

	void Load();
	void Save() const;

	UPROPERTY()
	FString Host = TEXT("10.0.1.116");

	UPROPERTY()
	int32 Port = 8080;

	UPROPERTY()
	int32 Width = 840;

	UPROPERTY()
	int32 Height = 480;

	UPROPERTY()
	int32 Quality = 80;

	UPROPERTY()
	int32 Steps = 2;

	UPROPERTY()
	int32 MaxTemporalIds = 8;

	UPROPERTY()
	FString Path = TEXT("/ws");

	UPROPERTY()
	FString Preset = TEXT("116");
};
