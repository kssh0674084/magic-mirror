#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "JMPlayerController.generated.h"

class AJMPawn;
class UJMCameraSource;
class UJMMirrorWidget;
class UJMStreamClient;
class UTexture2D;

UENUM()
enum class EJMPage : uint8
{
	None,
	Character,
	Style,
	Gallery,
	Settings,
	Keypad,
	PhotoPreview
};

/**
 * Glue: uplink camera -> websocket, downlink JPEG -> texture,
 * left controller panel + menu state machine, right controller zoom/photo.
 */
UCLASS()
class JOYMIRROR_API AJMPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AJMPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	// streaming
	void ConnectStream();
	void ApplyCurrentMode();
	void StartSession(const FString& Prompt, const FString& RefDataUrl);
	FString GetCharRefDataUrl(int32 Index);
	void OnFrameReceived(const TArray<uint8>& Jpeg);
	void UpdateVideoTexture(const TArray<uint8>& Jpeg);
	void OnStreamStatus(const FString& Text);
	void OnStreamState(bool bConnected, bool bLive);
	void SavePhoto();
	void ScanPhotos();
	void PreviewPhoto(int32 Index);

	// panel / menu
	void BindUI(UJMMirrorWidget* Widget);
	void HandleChipClicked(int32 Index);
	void HandlePageItemClicked(int32 Index);
	void HandleVideoClicked();
	void Toggle3DPreview();
	void UI_Status(const FString& Text, const FLinearColor& Color);
	void UI_Video(UTexture2D* Tex, int32 W, int32 H);
	void UI_Chips();
	void UI_Page(const FString& Title, const TArray<FString>& Items, int32 Selected, const FString& Footer, int32 Columns);
	void UI_HidePage();
	void UI_Toast(const FString& Text);
	void UI_HideToast();
	void UI_Hint(const FString& Text);
	void RefreshChips();
	void RefreshPage();
	void OpenPage(EJMPage NewPage);
	void ClosePage();
	void ConfirmSelection();
	void MoveSelection(int32 DeltaX, int32 DeltaY);
	void ShowToast(const FString& Text);
	void UpdatePanelTransform(float DeltaTime);

	// input
	void PollInput(float DeltaTime);
	void PollLeftStick(FVector2D& OutStick) const;
	void PollRightStick(FVector2D& OutStick) const;
	bool LeftTriggerPressed();
	bool LeftMenuPressed() const;
	bool RightTriggerPressed();

	// helpers
	FString CurrentPrompt() const;
	FString CurrentRefId() const { return FString(); }
	FString SettingsTitle() const;

	UPROPERTY()
	UJMStreamClient* Stream = nullptr;

	UPROPERTY()
	UJMCameraSource* CameraSource = nullptr;

	UPROPERTY()
	UJMMirrorWidget* Panel = nullptr;

	UPROPERTY()
	UJMMirrorWidget* ScreenPanel = nullptr;

	UPROPERTY()
	UTexture2D* VideoTexture = nullptr;

	UPROPERTY()
	UTexture2D* PhotoPreviewTexture = nullptr;

	UPROPERTY()
	AJMPawn* JMPawn = nullptr;

	// menu state
	EJMPage Page = EJMPage::None;
	int32 ChipIndex = 1;       // 风格切换
	int32 PageIndex = 1;       // 当前页内的光标
	int32 CharacterIndex = 0;
	int32 StyleIndex = 1;      // 动漫风
	TArray<FString> PageItems;
	int32 PageColumns = 1;
	TArray<FString> CharRefDataUrls;
	TArray<FString> Chips;
	FString KeypadText;

	// stream / status
	TArray<uint8> LastJpeg;
	bool bConnected = false;
	bool bLive = false;
	bool bUserWantsStream = true;
	double NextConnectAttempt = 0.0;
	double ToastUntil = 0.0;

	// photos
	TArray<FString> Photos;

	// panel transform
	FVector PanelTargetLoc = FVector::ZeroVector;
	FRotator PanelTargetRot = FRotator::ZeroRotator;
	float PanelScale = 0.075f;
	float PanelDistance = 28.0f;
	bool bPanelInitialized = false;

	// input edges
	double NavCooldown = 0.0;
	float LastLeftTriggerAxis = 0.0f;
	float LastRightTriggerAxis = 0.0f;

	bool bDesktopMode = false;
	bool bShow3DPreview = false;
};
