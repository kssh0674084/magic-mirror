#include "JMCameraSource.h"
#include "JoyMirror.h"
#include "PICO_CameraFunctionLibrary.h"
#include "Engine/LatentActionManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

UJMCameraSource::UJMCameraSource()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UJMCameraSource::BeginPlay()
{
	Super::BeginPlay();

	NextPicoRetryTime = 0.0;
	LoadTestFrames();
	if (UPICOCameraFunctionLibrary::IsCameraImageSupported())
	{
		bPicoMode = true;
		StartPico();
	}
	else
	{
		UE_LOG(LogJoyMirror, Log, TEXT("XRCameraImage not available, using test pattern"));
	}
}

void UJMCameraSource::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bCaptureBegun && CamSession.IsValid())
	{
		UPICOCameraFunctionLibrary::EndCameraCapture(CamSession);
	}
	if (CamSession.IsValid())
	{
		UPICOCameraFunctionLibrary::DestroyCaptureSession(CamSession);
	}
	if (CamDevice.IsValid())
	{
		UPICOCameraFunctionLibrary::DestroyCameraDevice(CamDevice);
	}
	Super::EndPlay(EndPlayReason);
}

void UJMCameraSource::SetTargetSize(int32 W, int32 H)
{
	TargetW = FMath::Clamp(W / 24 * 24, 240, 1920);
	TargetH = FMath::Clamp(H / 24 * 24, 240, 1080);
}

void UJMCameraSource::StartPico()
{
	TArray<int64> Ids;
	FPICOCameraPropertyFilter Filter;
	Filter.bFilterByCameraType = true;
	Filter.CameraType = EPICOCameraType::PassthroughColor;

	if (!UPICOCameraFunctionLibrary::EnumerateAvailableCameras(Filter, Ids) || Ids.Num() == 0)
	{
		FPICOCameraPropertyFilter Any;
		if (!UPICOCameraFunctionLibrary::EnumerateAvailableCameras(Any, Ids) || Ids.Num() == 0)
		{
			UE_LOG(LogJoyMirror, Warning, TEXT("No PICO cameras found"));
			return;
		}
	}

	CameraId = Ids[0];
	FPICOCameraSupportedResolutions Supported;
	if (UPICOCameraFunctionLibrary::GetSupportedResolutions(CameraId, Supported) && Supported.Resolutions.Num() > 0)
	{
		CamResolution = Supported.Resolutions[0];
		for (const FIntPoint& R : Supported.Resolutions)
		{
			if (R.X >= 960 && R.Y >= 720 && (int64)R.X * R.Y > (int64)CamResolution.X * CamResolution.Y)
			{
				CamResolution = R;
			}
		}
	}

	UE_LOG(LogJoyMirror, Log, TEXT("PICO camera %lld selected, resolution %dx%d"),
	       CameraId, CamResolution.X, CamResolution.Y);

	bDeviceRequested = true;
	FLatentActionInfo Info;
	Info.CallbackTarget = this;
	Info.ExecutionFunction = GET_FUNCTION_NAME_CHECKED(UJMCameraSource, OnCameraDeviceReady);
	Info.Linkage = 0;
	Info.UUID = GetUniqueID() * 8 + 1;
	UPICOCameraFunctionLibrary::CreateCameraDeviceAsync(this, CameraId, Info, bDeviceOk, CamDevice);
}

void UJMCameraSource::OnCameraDeviceReady()
{
	bDeviceFinished = true;
	UE_LOG(LogJoyMirror, Log, TEXT("PICO camera device ready=%d handle=%lld"),
	       bDeviceOk ? 1 : 0, CamDevice.Handle);
}

void UJMCameraSource::OnCameraSessionReady()
{
	bSessionFinished = true;
	UE_LOG(LogJoyMirror, Log, TEXT("PICO capture session ready=%d handle=%lld"),
	       bSessionOk ? 1 : 0, CamSession.Handle);
}

void UJMCameraSource::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const double Now = FPlatformTime::Seconds();

	if (!bPicoMode)
	{
		// On device the extension may only appear a few seconds after session start.
		if (PicoRetries < 30 && Now >= NextPicoRetryTime)
		{
			NextPicoRetryTime = Now + 2.0;
			++PicoRetries;
			if (UPICOCameraFunctionLibrary::IsCameraImageSupported())
			{
				bPicoMode = true;
				StartPico();
			}
		}
	}

	if (bPicoMode)
	{
		TickPico();
	}
	else
	{
		if (Now - LastProduceTime < 1.0 / StreamFps)
		{
			return;
		}
		LastProduceTime = Now;
		if (TestFrames.Num() > 0)
		{
			OnJpeg.Broadcast(TestFrames[TestFrameIndex]);
			TestFrameIndex = (TestFrameIndex + 1) % TestFrames.Num();
		}
		else
		{
			ProduceTestPattern();
		}
	}
}

void UJMCameraSource::TickPico()
{
	if (!bDeviceFinished)
	{
		return;
	}
	if (!bDeviceOk)
	{
		bPicoMode = false;
		return;
	}

	if (!bSessionRequested)
	{
		bSessionRequested = true;
		FPICOCameraCaptureConfig Config;
		Config.Resolution = CamResolution;
		Config.ImageFormat = EPICOCameraImageFormat::RGBA_8888;
		Config.TransferType = EPICOCameraDataTransferType::RawBuffer;
		Config.CameraModel = EPICOCameraModel::Pinhole;
		Config.FPS = EPICOCameraImageFPS::FPS_30;

		FLatentActionInfo Info;
		Info.CallbackTarget = this;
		Info.ExecutionFunction = GET_FUNCTION_NAME_CHECKED(UJMCameraSource, OnCameraSessionReady);
		Info.Linkage = 0;
		Info.UUID = GetUniqueID() * 8 + 2;
		UPICOCameraFunctionLibrary::CreateCaptureSessionAsync(this, CamDevice, Config, Info, bSessionOk, CamSession);
		return;
	}
	if (!bSessionFinished)
	{
		return;
	}
	if (!bSessionOk)
	{
		bPicoMode = false;
		return;
	}

	if (!bCaptureBegun)
	{
		bCaptureBegun = UPICOCameraFunctionLibrary::BeginCameraCapture(CamSession);
		UE_LOG(LogJoyMirror, Log, TEXT("PICO camera capture begin=%d"), bCaptureBegun ? 1 : 0);
		return;
	}

	const double Now = FPlatformTime::Seconds();
	if (Now - LastProduceTime < 1.0 / StreamFps)
	{
		return;
	}
	LastProduceTime = Now;

	FPICOCameraImageData Img;
	if (UPICOCameraFunctionLibrary::AcquireCameraImage(CamSession, LastCaptureTime, Img) &&
	    Img.Width > 1 && Img.Height > 1 && Img.Buffer.Num() >= Img.Width * Img.Height)
	{
		LastCaptureTime = Img.CaptureTime;
		const int32 Bpp = Img.BytesPerPixel > 0 ? Img.BytesPerPixel : 4;
		const int32 Stride = Img.Stride > 0 ? Img.Stride : Img.Width * Bpp;
		ProduceFromImageData(Img.Buffer.GetData(), Img.Width, Img.Height, Stride, Bpp);
	}
}

void UJMCameraSource::ProduceFromImageData(const uint8* Data, int32 SrcW, int32 SrcH, int32 Stride, int32 BytesPerPixel)
{
	const float SrcAspect = (float)SrcW / (float)SrcH;
	const float DstAspect = (float)TargetW / (float)TargetH;

	int32 CropW = SrcW;
	int32 CropH = SrcH;
	if (SrcAspect > DstAspect)
	{
		CropW = FMath::RoundToInt((float)SrcH * DstAspect);
	}
	else
	{
		CropH = FMath::RoundToInt((float)SrcW / DstAspect);
	}
	CropW = FMath::Clamp(CropW, 2, SrcW);
	CropH = FMath::Clamp(CropH, 2, SrcH);

	const int32 X0 = (SrcW - CropW) / 2;
	const int32 Y0 = (SrcH - CropH) / 2;

	Pixels.SetNumUninitialized(TargetW * TargetH);
	for (int32 y = 0; y < TargetH; ++y)
	{
		const int32 Sy0 = Y0 + (int32)((int64)y * CropH / TargetH);
		int32 Sy1 = Y0 + (int32)((int64)(y + 1) * CropH / TargetH);
		Sy1 = FMath::Clamp(Sy1, Sy0 + 1, Y0 + CropH);

		const uint8* Row0 = Data + (int64)Sy0 * Stride;
		const uint8* Row1 = Data + (int64)(Sy1 - 1) * Stride;
		FColor* Dst = Pixels.GetData() + (int64)y * TargetW;

		for (int32 x = 0; x < TargetW; ++x)
		{
			const int32 Sx0 = X0 + (int32)((int64)x * CropW / TargetW);
			int32 Sx1 = X0 + (int32)((int64)(x + 1) * CropW / TargetW);
			Sx1 = FMath::Clamp(Sx1, Sx0 + 1, X0 + CropW);

			const uint8* P00 = Row0 + (int64)Sx0 * BytesPerPixel;
			const uint8* P10 = Row0 + (int64)(Sx1 - 1) * BytesPerPixel;
			const uint8* P01 = Row1 + (int64)Sx0 * BytesPerPixel;
			const uint8* P11 = Row1 + (int64)(Sx1 - 1) * BytesPerPixel;

			const int32 R = (P00[0] + P10[0] + P01[0] + P11[0]) >> 2;
			const int32 G = (P00[1] + P10[1] + P01[1] + P11[1]) >> 2;
			const int32 B = (P00[2] + P10[2] + P01[2] + P11[2]) >> 2;
			Dst[x] = FColor((uint8)R, (uint8)G, (uint8)B, 255);
		}
	}

	TArray<uint8> Jpeg;
	if (EncodeJpeg(Pixels, TargetW, TargetH, Jpeg))
	{
		OnJpeg.Broadcast(Jpeg);
	}
	else
	{
		UE_LOG(LogJoyMirror, Warning, TEXT("camera JPEG encode failed"));
	}
}

void UJMCameraSource::ProduceTestPattern()
{
	++PatternFrame;

	Pixels.SetNumUninitialized(TargetW * TargetH);
	const float T = (float)FPlatformTime::Seconds();

	static const FColor Bars[8] = {
		FColor(235, 235, 235, 255), FColor(235, 235, 16, 255), FColor(16, 235, 235, 255), FColor(16, 235, 16, 255),
		FColor(235, 16, 235, 255), FColor(235, 16, 16, 255), FColor(16, 16, 235, 255), FColor(24, 24, 24, 255)
	};

	const float Cx = TargetW * (0.5f + 0.30f * FMath::Sin(T * 0.9f));
	const float Cy = TargetH * (0.5f + 0.30f * FMath::Cos(T * 0.7f));
	const int32 ScanX = (int32)FMath::Fmod(T * 240.0f, (float)TargetW);
	const float CircleR2 = 62.0f * 62.0f;

	for (int32 y = 0; y < TargetH; ++y)
	{
		FColor* Dst = Pixels.GetData() + (int64)y * TargetW;
		const float Shade = 0.55f + 0.45f * (1.0f - (float)y / (float)TargetH);
		const float Dy = (float)y - Cy;
		for (int32 x = 0; x < TargetW; ++x)
		{
			FColor C = Bars[(x * 8) / TargetW];
			const float Dx = (float)x - Cx;
			if (Dx * Dx + Dy * Dy < CircleR2)
			{
				C = FColor(255, 255, 255, 255);
			}
			if (FMath::Abs(x - ScanX) < 3)
			{
				C = FColor(255, 40, 40, 255);
			}
			Dst[x] = FColor((uint8)(C.R * Shade), (uint8)(C.G * Shade), (uint8)(C.B * Shade), 255);
		}
	}

	TArray<uint8> Jpeg;
	if (EncodeJpeg(Pixels, TargetW, TargetH, Jpeg))
	{
		OnJpeg.Broadcast(Jpeg);
		static int32 PatternLogCounter = 0;
		if ((++PatternLogCounter % 120) == 1)
		{
			UE_LOG(LogJoyMirror, Log, TEXT("test pattern frame %d (%d bytes)"), PatternLogCounter, Jpeg.Num());
		}
	}
	else
	{
		UE_LOG(LogJoyMirror, Warning, TEXT("test pattern JPEG encode failed"));
	}
}

bool UJMCameraSource::EncodeJpeg(const TArray<FColor>& InPixels, int32 W, int32 H, TArray<uint8>& Out)
{
	static TSharedPtr<IImageWrapper> Wrapper;
	if (!Wrapper.IsValid())
	{
		IImageWrapperModule& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		Wrapper = Module.CreateImageWrapper(EImageFormat::JPEG);
	}
	if (!Wrapper.IsValid())
	{
		return false;
	}

	if (!Wrapper->SetRaw(InPixels.GetData(), (int64)InPixels.Num() * sizeof(FColor), W, H, ERGBFormat::BGRA, 8))
	{
		return false;
	}
	const TArray64<uint8> Compressed = Wrapper->GetCompressed(JpegQuality);
	if (Compressed.Num() <= 0)
	{
		return false;
	}

	Out.SetNumUninitialized(Compressed.Num());
	FMemory::Memcpy(Out.GetData(), Compressed.GetData(), Compressed.Num());
	return true;
}

void UJMCameraSource::LoadTestFrames()
{
	TestFrames.Reset();
	const FString Dir = FPaths::ProjectContentDir() / TEXT("TestFrames");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.jpg")), true, false);
	Files.Sort();
	for (const FString& File : Files)
	{
		TArray<uint8> Data;
		if (FFileHelper::LoadFileToArray(Data, *(Dir / File)))
		{
			TestFrames.Add(MoveTemp(Data));
		}
	}
	UE_LOG(LogJoyMirror, Log, TEXT("loaded %d test frames from %s"), TestFrames.Num(), *Dir);
}
