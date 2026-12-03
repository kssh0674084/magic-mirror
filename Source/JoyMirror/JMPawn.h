#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "JMPawn.generated.h"

class UCameraComponent;
class UMotionControllerComponent;
class UWidgetComponent;
class UJMMirrorWidget;
class UJMCameraSource;

/**
 * VR pawn: HMD camera + left/right motion controllers + the left-hand mirror panel.
 * Without an HMD the controllers sit at fixed offsets so the layout can be previewed.
 */
UCLASS()
class JOYMIRROR_API AJMPawn : public APawn
{
	GENERATED_BODY()

public:
	AJMPawn();

	virtual void BeginPlay() override;

	UCameraComponent* GetCamera() const { return Camera; }
	UMotionControllerComponent* GetLeftController() const { return LeftController; }
	UMotionControllerComponent* GetRightController() const { return RightController; }
	UWidgetComponent* GetPanelComponent() const { return PanelComponent; }
	UJMMirrorWidget* GetPanelWidget() const { return PanelWidget; }

	bool IsXR() const { return bXR; }

private:
	UPROPERTY()
	UCameraComponent* Camera = nullptr;

	UPROPERTY()
	UMotionControllerComponent* LeftController = nullptr;

	UPROPERTY()
	UMotionControllerComponent* RightController = nullptr;

	UPROPERTY()
	UWidgetComponent* PanelComponent = nullptr;

	UPROPERTY()
	UJMCameraSource* CameraSource = nullptr;

	UPROPERTY()
	UJMMirrorWidget* PanelWidget = nullptr;

	bool bXR = false;
};
