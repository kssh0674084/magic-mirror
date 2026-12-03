#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PICO_CameraTypes.h"
#include "PICO_CameraFunctionLibrary.h"
#include "JMCameraSource.generated.h"

/**
 * Produces 840x480 JPEG frames for the uplink.
 * On PICO it reads the passthrough color camera via XR_PICO_camera_image.
 * Elsewhere (editor / desktop preview) it renders a synthetic test pattern.
 */
UCLASS(ClassGroup = (JoyMirror), meta = (BlueprintSpawnableComponent))
class JOYMIRROR_API UJMCameraSource : public UActorComponent
{
	GENERATED_BODY()

public:
	UJMCameraSource();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	DECLARE_MULTICAST_DELEGATE_OneParam(FJMOnJpeg, const TArray<uint8>&);
	FJMOnJpeg OnJpeg;

	void SetStreamFps(int32 Fps) { StreamFps = FMath::Clamp(Fps, 1, 30); }
	void SetTargetSize(int32 W, int32 H);
	void SetJpegQuality(int32 Q) { JpegQuality = FMath::Clamp(Q, 20, 98); }
	bool IsUsingPicoCamera() const { return bPicoMode; }
	FString GetSourceName() const { return bPicoMode ? TEXT("PICO 透视相机") : TEXT("测试图案"); }

	UFUNCTION()
	void OnCameraDeviceReady();

	UFUNCTION()
	void OnCameraSessionReady();

private:
	void StartPico();
	void TickPico();
	void ProduceFromImageData(const uint8* Data, int32 SrcW, int32 SrcH, int32 Stride, int32 BytesPerPixel);
	void ProduceTestPattern();
	void LoadTestFrames();
	bool EncodeJpeg(const TArray<FColor>& Pixels, int32 W, int32 H, TArray<uint8>& Out);

	// PICO camera state
	bool bPicoMode = false;
	bool bDeviceRequested = false;
	bool bDeviceFinished = false;
	bool bDeviceOk = false;
	bool bSessionRequested = false;
	bool bSessionFinished = false;
	bool bSessionOk = false;
	bool bCaptureBegun = false;
	int64 CameraId = -1;
	FPICOCameraDeviceHandle CamDevice;
	FPICOCameraCaptureSessionHandle CamSession;
	FIntPoint CamResolution = FIntPoint(1280, 960);
	FTimespan LastCaptureTime;

	// frame production
	int32 TargetW = 840;
	int32 TargetH = 480;
	int32 StreamFps = 24;
	int32 JpegQuality = 80;
	double LastProduceTime = 0.0;
	TArray<FColor> Pixels;
	TArray<TArray<uint8>> TestFrames;
	int32 TestFrameIndex = 0;
	uint64 PatternFrame = 0;
	int32 PicoRetries = 0;
	double NextPicoRetryTime = 0.0;
};
