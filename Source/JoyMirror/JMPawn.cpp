#include "JMPawn.h"
#include "JoyMirror.h"
#include "JMCameraSource.h"
#include "JMMirrorWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "MotionControllerComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AJMPawn::AJMPawn()
{
	PrimaryActorTick.bCanEverTick = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;
	Camera->bLockToHmd = true;

	LeftController = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("LeftController"));
	LeftController->SetupAttachment(RootComponent);
	LeftController->SetTrackingMotionSource(FName(TEXT("Left")));

	RightController = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("RightController"));
	RightController->SetupAttachment(RootComponent);
	RightController->SetTrackingMotionSource(FName(TEXT("Right")));

	PanelComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("LeftPanel"));
	PanelComponent->SetupAttachment(LeftController);
	PanelComponent->SetWidgetSpace(EWidgetSpace::World);
	PanelComponent->SetWidgetClass(UJMMirrorWidget::StaticClass());
	PanelComponent->SetDrawSize(FVector2D(900.0f, 640.0f));
	PanelComponent->SetPivot(FVector2D(0.5f, 0.5f));
	PanelComponent->SetRelativeScale3D(FVector(0.10f));
	PanelComponent->SetTwoSided(true);
	PanelComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PanelComponent->SetGenerateOverlapEvents(false);
	PanelComponent->SetBlendMode(EWidgetBlendMode::Transparent);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WidgetMat(
		TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent"));
	if (WidgetMat.Succeeded())
	{
		PanelComponent->SetMaterial(0, WidgetMat.Object);
	}

	CameraSource = CreateDefaultSubobject<UJMCameraSource>(TEXT("CameraSource"));
}

void AJMPawn::BeginPlay()
{
	Super::BeginPlay();

	bXR = UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
	UE_LOG(LogJoyMirror, Log, TEXT("Pawn begin play, XR=%d"), bXR ? 1 : 0);

	if (!bXR)
	{
		Camera->SetRelativeLocation(FVector(0.0f, 0.0f, 170.0f));
		LeftController->SetRelativeLocation(FVector(34.0f, -14.0f, -18.0f));
		LeftController->SetRelativeRotation(FRotator(-8.0f, 6.0f, 0.0f));
		RightController->SetRelativeLocation(FVector(30.0f, 24.0f, -22.0f));
		RightController->SetRelativeRotation(FRotator(-10.0f, -12.0f, 0.0f));
	}
	else
	{
		Camera->SetRelativeLocation(FVector::ZeroVector);
	}
}
