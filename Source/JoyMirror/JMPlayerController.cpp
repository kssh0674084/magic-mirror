#include "JMPlayerController.h"
#include "JoyMirror.h"
#include "JMConfig.h"
#include "JMPawn.h"
#include "JMMirrorWidget.h"
#include "JMCameraSource.h"
#include "JMStreamClient.h"
#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Texture2D.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "MotionControllerComponent.h"
#include "Misc/Base64.h"
#include "Framework/Application/SlateApplication.h"
#if PLATFORM_ANDROID
#include "AndroidPermissionFunctionLibrary.h"
#endif

namespace
{
	const TCHAR* GFamilies[] = { TEXT("PICOUltra"), TEXT("PICO4"), TEXT("PICONeo3"), TEXT("PICOG3") };

	const TCHAR* CharNames[] = { TEXT("黑西装少年"), TEXT("古装白衣"), TEXT("动漫长发"), TEXT("红围巾萌娃") };
	const TCHAR* CharPrompts[] = {
		TEXT("将我替换为参考图片中的角色。"),
		TEXT("将我替换为参考图片中的角色。"),
		TEXT("将我替换为参考图片中的角色。"),
		TEXT("将我替换为参考图片中的角色。")
	};
	const TCHAR* CharRefFiles[] = {
		TEXT("char1.jpg"),
		TEXT("char2.jpg"),
		TEXT("char3.jpg"),
		TEXT("char4.jpg")
	};

	const TCHAR* StyleNames[] = { TEXT("像素风"), TEXT("动漫风") };
	const TCHAR* StylePrompts[] = {
		TEXT("将整个画面转换为像素风格，包括所有人物、背景和物体。"),
		TEXT("将整个画面转换为动漫风格，包括所有人物和背景。")
	};

	const TCHAR* KeypadKeys[] = {
		TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"), TEXT("0"),
		TEXT("q"), TEXT("w"), TEXT("e"), TEXT("r"), TEXT("t"), TEXT("y"), TEXT("u"), TEXT("i"), TEXT("o"), TEXT("p"),
		TEXT("a"), TEXT("s"), TEXT("d"), TEXT("f"), TEXT("g"), TEXT("h"), TEXT("j"), TEXT("k"), TEXT("l"), TEXT("-"),
		TEXT("z"), TEXT("x"), TEXT("c"), TEXT("v"), TEXT("b"), TEXT("n"), TEXT("m"), TEXT("."), TEXT("_"), TEXT("/"),
		TEXT("⌫"), TEXT("清空"), TEXT(":"), TEXT("取消"), TEXT("确定")
	};

	constexpr float PanelYawFlip = 0.0f;

	bool DecodeJpegToPixels(const TArray<uint8>& Jpeg, TArray<FColor>& OutPixels, int32& OutW, int32& OutH)
	{
		static TSharedPtr<IImageWrapper> Wrapper;
		if (!Wrapper.IsValid())
		{
			IImageWrapperModule& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
			Wrapper = Module.CreateImageWrapper(EImageFormat::JPEG);
		}
		if (!Wrapper.IsValid() || !Wrapper->SetCompressed(Jpeg.GetData(), Jpeg.Num()))
		{
			return false;
		}
		TArray64<uint8> Raw;
		if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, Raw))
		{
			return false;
		}
		OutW = Wrapper->GetWidth();
		OutH = Wrapper->GetHeight();
		const int64 Need = (int64)OutW * OutH * 4;
		if (Raw.Num() < Need || OutW <= 0 || OutH <= 0)
		{
			return false;
		}
		OutPixels.SetNumUninitialized(OutW * OutH);
		FMemory::Memcpy(OutPixels.GetData(), Raw.GetData(), Need);
		return true;
	}

	UTexture2D* CreateTextureFromPixels(const TArray<FColor>& Pixels, int32 W, int32 H)
	{
		UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!Tex)
		{
			return nullptr;
		}
		Tex->SRGB = true;
		Tex->Filter = TF_Bilinear;
		Tex->AddressX = TA_Clamp;
		Tex->AddressY = TA_Clamp;
		Tex->AddToRoot();
		Tex->UpdateResource();

		FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, W, H);
		uint8* Copy = new uint8[(int64)W * H * 4];
		FMemory::Memcpy(Copy, Pixels.GetData(), (int64)W * H * 4);
		Tex->UpdateTextureRegions(0, 1, Region, W * 4, 4, Copy,
		                          [Region](uint8* Data, const FUpdateTextureRegion2D*) { delete[] Data; delete Region; });
		return Tex;
	}

	FString PhotoDir()
	{
		return FPaths::ProjectSavedDir() / TEXT("Photos");
	}
}

AJMPlayerController::AJMPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AJMPlayerController::BeginPlay()
{
	Super::BeginPlay();

	Chips = { TEXT("人物替换"), TEXT("风格切换"), TEXT("相册"), TEXT("设置") };

	JMPawn = Cast<AJMPawn>(GetPawn());
	if (JMPawn)
	{
		CameraSource = JMPawn->FindComponentByClass<UJMCameraSource>();
		if (UWidgetComponent* WC = JMPawn->GetPanelComponent())
		{
			Panel = Cast<UJMMirrorWidget>(WC->GetWidget());
			if (!Panel)
			{
				WC->InitWidget();
				Panel = Cast<UJMMirrorWidget>(WC->GetWidget());
			}
		}
	}
	bDesktopMode = JMPawn ? !JMPawn->IsXR() : true;
#if PLATFORM_ANDROID
	UAndroidPermissionCallbackProxy* CameraPerm = UAndroidPermissionFunctionLibrary::AcquirePermissions(
		TArray<FString>{ TEXT("android.permission.CAMERA") });
	UE_LOG(LogJoyMirror, Log, TEXT("requested camera permission: %s"), CameraPerm ? TEXT("ok") : TEXT("null"));
#endif
	bShowMouseCursor = bDesktopMode;
	if (bDesktopMode)
	{
		SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}

	if (!Panel && !bDesktopMode)
	{
		UE_LOG(LogJoyMirror, Error, TEXT("Mirror panel widget missing"));
	}

	if (bDesktopMode)
	{
		ScreenPanel = CreateWidget<UJMMirrorWidget>(this, UJMMirrorWidget::StaticClass());
		if (ScreenPanel)
		{
			ScreenPanel->AddToViewport(20);
			ScreenPanel->SetVisibility(ESlateVisibility::Visible);
			ScreenPanel->SetAnchorsInViewport(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
			ScreenPanel->SetAlignmentInViewport(FVector2D(0.0f, 0.0f));
			ScreenPanel->SetPositionInViewport(FVector2D(24.0f, 24.0f), false);
			ScreenPanel->SetDesiredSizeInViewport(FVector2D(900.0f, 640.0f));
		}
		if (JMPawn && JMPawn->GetPanelComponent())
		{
			JMPawn->GetPanelComponent()->SetVisibility(false, true);
		}
	}
	BindUI(Panel);
	BindUI(ScreenPanel);

	Stream = NewObject<UJMStreamClient>(this);
	Stream->OnFrame.AddUObject(this, &AJMPlayerController::OnFrameReceived);
	Stream->OnStatus.AddUObject(this, &AJMPlayerController::OnStreamStatus);
	Stream->OnState.AddUObject(this, &AJMPlayerController::OnStreamState);

	if (CameraSource)
	{
		CameraSource->OnJpeg.AddUObject(Stream, &UJMStreamClient::SendFrame);
		const UJMConfig& Cfg = UJMConfig::Get();
		CameraSource->SetStreamFps(24);
		CameraSource->SetJpegQuality(Cfg.Quality);
		CameraSource->SetTargetSize(Cfg.Width, Cfg.Height);
	}

	ScanPhotos();

	if (Panel || ScreenPanel)
	{
		UI_Chips();
		UI_Status(TEXT("● 连接中…"), FLinearColor(0.95f, 0.8f, 0.3f, 1.0f));
		UI_Hint(TEXT("正在连接 Video Stream…"));
	}

	ConnectStream();
	ApplyCurrentMode();

	UE_LOG(LogJoyMirror, Log, TEXT("controller ready: panel=%d camera=%d"), Panel ? 1 : 0, CameraSource ? 1 : 0);
}

void AJMPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Stream)
	{
		Stream->Disconnect();
	}
	if (VideoTexture)
	{
		VideoTexture->RemoveFromRoot();
		VideoTexture->ConditionalBeginDestroy();
		VideoTexture = nullptr;
	}
	if (PhotoPreviewTexture)
	{
		PhotoPreviewTexture->RemoveFromRoot();
		PhotoPreviewTexture->ConditionalBeginDestroy();
		PhotoPreviewTexture = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AJMPlayerController::ConnectStream()
{
	if (!Stream)
	{
		return;
	}
	const UJMConfig& Cfg = UJMConfig::Get();
	Stream->Connect(Cfg.Host, Cfg.Port, Cfg.Path);
	NextConnectAttempt = GetWorld()->GetTimeSeconds() + 4.0;
}

void AJMPlayerController::ApplyCurrentMode()
{
	if (ChipIndex == 0)
	{
		const int32 Index = FMath::Clamp(CharacterIndex, 0, 3);
		StartSession(CharPrompts[Index], GetCharRefDataUrl(Index));
	}
	else if (ChipIndex == 1)
	{
		StartSession(StylePrompts[FMath::Clamp(StyleIndex, 0, 1)], FString());
	}
}

void AJMPlayerController::StartSession(const FString& Prompt, const FString& RefDataUrl)
{
	if (!Stream)
	{
		return;
	}
	UJMConfig& Cfg = UJMConfig::Get();
	if (CameraSource)
	{
		CameraSource->SetTargetSize(Cfg.Width, Cfg.Height);
		CameraSource->SetJpegQuality(Cfg.Quality);
	}
	Stream->StartSession(Prompt, RefDataUrl, Cfg.Width, Cfg.Height, Cfg.Quality, Cfg.Steps,
	                     Cfg.MaxTemporalIds, 24);
	ShowToast(TEXT("正在切换…"));
}

void AJMPlayerController::OnStreamStatus(const FString& Text)
{
	if (Panel || ScreenPanel)
	{
		UI_Status(FString::Printf(TEXT("● %s"), *Text), FLinearColor(0.95f, 0.82f, 0.35f, 1.0f));
	}
}

void AJMPlayerController::OnStreamState(bool bInConnected, bool bInLive)
{
	bConnected = bInConnected;
	bLive = bInLive;
	if (!Panel && !ScreenPanel)
	{
		return;
	}
	if (bLive)
	{
		UI_Status(TEXT("● 就绪"), FLinearColor(0.45f, 1.0f, 0.62f, 1.0f));
	}
	else if (bConnected)
	{
		UI_Status(TEXT("● 已连接 · 启动中"), FLinearColor(1.0f, 0.85f, 0.3f, 1.0f));
	}
	else
	{
		UI_Status(TEXT("● 未连接"), FLinearColor(1.0f, 0.42f, 0.42f, 1.0f));
	}
}

void AJMPlayerController::OnFrameReceived(const TArray<uint8>& Jpeg)
{
	LastJpeg = Jpeg;
	UpdateVideoTexture(Jpeg);
}

void AJMPlayerController::UpdateVideoTexture(const TArray<uint8>& Jpeg)
{
	static TArray<FColor> Pixels;
	int32 W = 0;
	int32 H = 0;
	if (!DecodeJpegToPixels(Jpeg, Pixels, W, H))
	{
		return;
	}

	if (!VideoTexture || VideoTexture->GetSizeX() != W || VideoTexture->GetSizeY() != H)
	{
		if (VideoTexture)
		{
			VideoTexture->RemoveFromRoot();
			VideoTexture->ConditionalBeginDestroy();
			VideoTexture = nullptr;
		}
		VideoTexture = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!VideoTexture)
		{
			return;
		}
		VideoTexture->SRGB = true;
		VideoTexture->Filter = TF_Bilinear;
		VideoTexture->AddressX = TA_Clamp;
		VideoTexture->AddressY = TA_Clamp;
		VideoTexture->AddToRoot();
		VideoTexture->UpdateResource();
		if (Panel && Page != EJMPage::PhotoPreview)
		{
			UI_Video(VideoTexture, W, H);
		}
	}

	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, W, H);
	uint8* Copy = new uint8[(int64)W * H * 4];
	FMemory::Memcpy(Copy, Pixels.GetData(), (int64)W * H * 4);
	VideoTexture->UpdateTextureRegions(0, 1, Region, W * 4, 4, Copy,
	                                   [Region](uint8* Data, const FUpdateTextureRegion2D*) { delete[] Data; delete Region; });
}

void AJMPlayerController::SavePhoto()
{
	if (LastJpeg.Num() < 128)
	{
		ShowToast(TEXT("还没有可保存的画面"));
		return;
	}
	const FString Dir = PhotoDir();
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString Name = FString::Printf(TEXT("VS_%s.jpg"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	const FString Path = Dir / Name;
	if (FFileHelper::SaveArrayToFile(LastJpeg, *Path))
	{
		Photos.Insert(Path, 0);
		ShowToast(TEXT("已保存照片"));
		if (Page == EJMPage::Gallery)
		{
			RefreshPage();
		}
	}
	else
	{
		ShowToast(TEXT("照片保存失败"));
	}
}

void AJMPlayerController::ScanPhotos()
{
	Photos.Reset();
	const FString Dir = PhotoDir();
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.jpg")), true, false);
	Files.Sort([](const FString& A, const FString& B) { return A > B; });
	for (const FString& File : Files)
	{
		Photos.Add(Dir / File);
	}
}

void AJMPlayerController::RefreshChips()
{
	if (Panel || ScreenPanel)
	{
		UI_Chips();
	}
}

FString AJMPlayerController::SettingsTitle() const
{
	const UJMConfig& Cfg = UJMConfig::Get();
	return FString::Printf(TEXT("设置 · %s:%d"), *Cfg.Host, Cfg.Port);
}

void AJMPlayerController::RefreshPage()
{
	if (!Panel && !ScreenPanel)
	{
		return;
	}
	if (Page == EJMPage::None || Page == EJMPage::PhotoPreview)
	{
		UI_HidePage();
		return;
	}

	TArray<FString> Items;
	FString Title;
	FString Footer;
	int32 Columns = 1;

	switch (Page)
	{
	case EJMPage::Character:
		Title = TEXT("人物替换 · 选择角色");
		for (const TCHAR* Name : CharNames)
		{
			Items.Add(Name);
		}
		Items.Add(TEXT("返回"));
		Footer = TEXT("摇杆选择 · 扳机确认");
		break;
	case EJMPage::Style:
		Title = TEXT("风格切换");
		for (const TCHAR* Name : StyleNames)
		{
			Items.Add(Name);
		}
		Items.Add(TEXT("返回"));
		Footer = TEXT("摇杆选择 · 扳机确认");
		break;
	case EJMPage::Gallery:
		Title = FString::Printf(TEXT("相册 · %d 张"), Photos.Num());
		for (const FString& Path : Photos)
		{
			Items.Add(FPaths::GetBaseFilename(Path));
		}
		Items.Add(TEXT("返回"));
		Footer = Photos.Num() ? TEXT("扳机预览 · 左键返回") : TEXT("还没有照片，按右扳机拍摄");
		break;
	case EJMPage::Settings:
	{
		const UJMConfig& Cfg = UJMConfig::Get();
		Title = SettingsTitle();
		Items.Add(TEXT("服务器 · 116 (10.0.1.116:8080)"));
		Items.Add(TEXT("服务器 · A40 (10.0.100.9:18080)"));
		Items.Add(TEXT("自定义 API 地址…"));
		Items.Add(FString::Printf(TEXT("分辨率：%d×%d"), Cfg.Width, Cfg.Height));
		Items.Add(FString::Printf(TEXT("画质：%d"), Cfg.Quality));
		Items.Add(TEXT("重新连接并重启会话"));
		Items.Add(TEXT("返回"));
		Footer = TEXT("扳机切换 · 左键返回");
		break;
	}
	case EJMPage::Keypad:
		Title = TEXT("输入 API 地址");
		for (const TCHAR* Key : KeypadKeys)
		{
			Items.Add(Key);
		}
		Columns = 10;
		Footer = FString::Printf(TEXT("当前：%s\n例：10.0.1.116:8080 或 ws://10.0.1.116:8080/ws"), *KeypadText);
		break;
	default:
		break;
	}

	PageItems = Items;
	PageColumns = Columns;
	PageIndex = FMath::Clamp(PageIndex, 0, FMath::Max(0, Items.Num() - 1));
	UI_Page(Title, Items, PageIndex, Footer, Columns);
}

void AJMPlayerController::OpenPage(EJMPage NewPage)
{
	Page = NewPage;
	switch (NewPage)
	{
	case EJMPage::Character: PageIndex = CharacterIndex; break;
	case EJMPage::Style: PageIndex = StyleIndex; break;
	case EJMPage::Gallery: PageIndex = 0; break;
	case EJMPage::Settings: PageIndex = 0; break;
	case EJMPage::Keypad:
	{
		PageIndex = 0;
		const UJMConfig& Cfg = UJMConfig::Get();
		KeypadText = Cfg.Path.IsEmpty() || Cfg.Path == TEXT("/ws")
			? FString::Printf(TEXT("%s:%d"), *Cfg.Host, Cfg.Port)
			: FString::Printf(TEXT("%s:%d%s"), *Cfg.Host, Cfg.Port, *Cfg.Path);
		break;
	}
	case EJMPage::PhotoPreview:
		UI_HidePage();
		return;
	default:
		break;
	}
	RefreshPage();
}

void AJMPlayerController::ClosePage()
{
	Page = EJMPage::None;
	if (Panel || ScreenPanel)
	{
		UI_HidePage();
		UI_Chips();
		if (VideoTexture)
		{
			UI_Video(VideoTexture, VideoTexture->GetSizeX(), VideoTexture->GetSizeY());
		}
	}
	if (PhotoPreviewTexture)
	{
		PhotoPreviewTexture->RemoveFromRoot();
		PhotoPreviewTexture->ConditionalBeginDestroy();
		PhotoPreviewTexture = nullptr;
	}
	OnStreamState(bConnected, bLive);
}

void AJMPlayerController::MoveSelection(int32 DeltaX, int32 DeltaY)
{
	if (Page == EJMPage::None)
	{
		if (DeltaX != 0)
		{
			ChipIndex = FMath::Clamp(ChipIndex + DeltaX, 0, Chips.Num() - 1);
			RefreshChips();
		}
		return;
	}
	if (Page == EJMPage::PhotoPreview || PageItems.Num() == 0)
	{
		return;
	}

	const int32 Columns = FMath::Max(1, PageColumns);
	if (Columns == 1)
	{
		const int32 Step = (DeltaY != 0) ? DeltaY : DeltaX;
		PageIndex = FMath::Clamp(PageIndex + Step, 0, PageItems.Num() - 1);
	}
	else
	{
		int32 Col = PageIndex % Columns;
		int32 Row = PageIndex / Columns;
		Col = FMath::Clamp(Col + DeltaX, 0, Columns - 1);
		Row = FMath::Max(0, Row + DeltaY);
		int32 NewIndex = Row * Columns + Col;
		if (NewIndex >= PageItems.Num())
		{
			NewIndex = PageItems.Num() - 1;
		}
		PageIndex = NewIndex;
	}
	RefreshPage();
}

void AJMPlayerController::ConfirmSelection()
{
	switch (Page)
	{
	case EJMPage::None:
		if (ChipIndex == 0) OpenPage(EJMPage::Character);
		else if (ChipIndex == 1) OpenPage(EJMPage::Style);
		else if (ChipIndex == 2) OpenPage(EJMPage::Gallery);
		else if (ChipIndex == 3) OpenPage(EJMPage::Settings);
		break;

	case EJMPage::Character:
		if (PageIndex < 4)
		{
			CharacterIndex = PageIndex;
			StartSession(CharPrompts[CharacterIndex], GetCharRefDataUrl(CharacterIndex));
			ClosePage();
			ChipIndex = 0;
			RefreshChips();
			ShowToast(FString::Printf(TEXT("已切换：%s"), CharNames[CharacterIndex]));
		}
		else
		{
			ClosePage();
		}
		break;

	case EJMPage::Style:
		if (PageIndex < 2)
		{
			StyleIndex = PageIndex;
			StartSession(StylePrompts[StyleIndex], FString());
			ClosePage();
			ChipIndex = 1;
			RefreshChips();
			ShowToast(FString::Printf(TEXT("已切换：%s"), StyleNames[StyleIndex]));
		}
		else
		{
			ClosePage();
		}
		break;

	case EJMPage::Gallery:
		if (PageIndex < Photos.Num())
		{
			PreviewPhoto(PageIndex);
		}
		else
		{
			ClosePage();
		}
		break;

	case EJMPage::Settings:
	{
		UJMConfig& Cfg = UJMConfig::Get();
		if (PageIndex == 0 || PageIndex == 1)
		{
			Cfg.Host = (PageIndex == 0) ? TEXT("10.0.1.116") : TEXT("10.0.100.9");
			Cfg.Port = (PageIndex == 0) ? 8080 : 18080;
			Cfg.Preset = (PageIndex == 0) ? TEXT("116") : TEXT("A40");
			Cfg.Save();
			ConnectStream();
			ApplyCurrentMode();
			RefreshPage();
			ShowToast(TEXT("已切换服务器"));
		}
		else if (PageIndex == 2)
		{
			OpenPage(EJMPage::Keypad);
		}
		else if (PageIndex == 3)
		{
			if (Cfg.Width == 840)
			{
				Cfg.Width = 960;
				Cfg.Height = 528;
			}
			else
			{
				Cfg.Width = 840;
				Cfg.Height = 480;
			}
			Cfg.Save();
			ApplyCurrentMode();
			RefreshPage();
		}
		else if (PageIndex == 4)
		{
			Cfg.Quality = (Cfg.Quality < 70) ? 80 : (Cfg.Quality < 90 ? 92 : 60);
			Cfg.Save();
			ApplyCurrentMode();
			RefreshPage();
		}
		else if (PageIndex == 5)
		{
			ConnectStream();
			ApplyCurrentMode();
			ShowToast(TEXT("重新连接中…"));
		}
		else
		{
			ClosePage();
		}
		break;
	}

	case EJMPage::Keypad:
	{
		const FString Key = PageItems.IsValidIndex(PageIndex) ? PageItems[PageIndex] : FString();
		if (Key == TEXT("⌫"))
		{
			if (!KeypadText.IsEmpty())
			{
				KeypadText = KeypadText.LeftChop(1);
			}
			RefreshPage();
		}
		else if (Key == TEXT("清空"))
		{
			KeypadText.Empty();
			RefreshPage();
		}
		else if (Key == TEXT("取消") || Key == TEXT("返回"))
		{
			OpenPage(EJMPage::Settings);
		}
		else if (Key == TEXT("确定"))
		{
			FString Url = KeypadText.TrimStartAndEnd();
			FString Rest = Url;
			FString SchemePart;
			FString AfterScheme;
			if (Url.Split(TEXT("://"), &SchemePart, &AfterScheme))
			{
				Rest = AfterScheme;
			}

			FString PathPart = TEXT("/ws");
			const int32 SlashIdx = Rest.Find(TEXT("/"), ESearchCase::CaseSensitive);
			if (SlashIdx != INDEX_NONE)
			{
				PathPart = Rest.Mid(SlashIdx);
				Rest = Rest.Left(SlashIdx);
			}

			FString HostPart = Rest;
			int32 PortPart = 8080;
			const int32 ColonIdx = Rest.Find(TEXT(":"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
			if (ColonIdx != INDEX_NONE)
			{
				const FString PortText = Rest.Mid(ColonIdx + 1);
				if (!PortText.IsEmpty() && PortText.IsNumeric())
				{
					PortPart = FMath::Clamp(FCString::Atoi(*PortText), 1, 65535);
					HostPart = Rest.Left(ColonIdx);
				}
			}

			if (HostPart.IsEmpty() || HostPart.Contains(TEXT(" ")))
			{
				ShowToast(TEXT("API 地址不能为空"));
				return;
			}
			if (!PathPart.StartsWith(TEXT("/")))
			{
				PathPart = TEXT("/") + PathPart;
			}

			UJMConfig& Cfg = UJMConfig::Get();
			Cfg.Host = HostPart;
			Cfg.Port = PortPart;
			Cfg.Path = PathPart;
			Cfg.Preset = TEXT("custom");
			Cfg.Save();
			ConnectStream();
			ApplyCurrentMode();
			OpenPage(EJMPage::Settings);
			ShowToast(TEXT("已连接自定义服务器"));
		}
		else
		{
			KeypadText += Key;
			RefreshPage();
		}
		break;
	}

	case EJMPage::PhotoPreview:
		ClosePage();
		break;

	default:
		break;
	}
}

FString AJMPlayerController::GetCharRefDataUrl(int32 Index)
{
	if (Index < 0 || Index >= 4)
	{
		return FString();
	}
	if (CharRefDataUrls.Num() < 4)
	{
		CharRefDataUrls.SetNum(4);
	}
	if (!CharRefDataUrls[Index].IsEmpty())
	{
		return CharRefDataUrls[Index];
	}

	const FString Path = FPaths::ProjectContentDir() / TEXT("Refs") / CharRefFiles[Index];
	TArray<uint8> Data;
	if (!FFileHelper::LoadFileToArray(Data, *Path))
	{
		UE_LOG(LogJoyMirror, Warning, TEXT("failed to load character ref %s"), *Path);
		return FString();
	}
	const FString Url = FString::Printf(TEXT("data:image/jpeg;base64,%s"), *FBase64::Encode(Data));
	CharRefDataUrls[Index] = Url;
	return Url;
}

void AJMPlayerController::PreviewPhoto(int32 Index)
{
	if (!Photos.IsValidIndex(Index) || !Panel)
	{
		return;
	}
	TArray<uint8> Data;
	if (!FFileHelper::LoadFileToArray(Data, *Photos[Index]))
	{
		ShowToast(TEXT("读取照片失败"));
		return;
	}
	TArray<FColor> Pixels;
	int32 W = 0;
	int32 H = 0;
	if (!DecodeJpegToPixels(Data, Pixels, W, H))
	{
		ShowToast(TEXT("照片解码失败"));
		return;
	}
	if (PhotoPreviewTexture)
	{
		PhotoPreviewTexture->RemoveFromRoot();
		PhotoPreviewTexture->ConditionalBeginDestroy();
		PhotoPreviewTexture = nullptr;
	}
	PhotoPreviewTexture = CreateTextureFromPixels(Pixels, W, H);
	if (!PhotoPreviewTexture)
	{
		return;
	}
	Page = EJMPage::PhotoPreview;
	UI_HidePage();
	UI_Video(PhotoPreviewTexture, W, H);
	UI_Status(TEXT("● 照片预览"), FLinearColor(1.0f, 0.85f, 0.3f, 1.0f));
	ShowToast(TEXT("扳机 / 左键 返回"));
}

void AJMPlayerController::ShowToast(const FString& Text)
{
	if (Panel || ScreenPanel)
	{
		UI_Toast(Text);
		ToastUntil = GetWorld()->GetTimeSeconds() + 2.5;
	}
}

void AJMPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	PollInput(DeltaTime);
	UpdatePanelTransform(DeltaTime);

	const double Now = GetWorld()->GetTimeSeconds();
	if (ToastUntil > 0.0 && Now > ToastUntil)
	{
		ToastUntil = 0.0;
		UI_HideToast();
	}

	if (bUserWantsStream && Stream && !Stream->IsConnected() && !Stream->IsConnecting() && Now > NextConnectAttempt)
	{
		ConnectStream();
	}
}

void AJMPlayerController::PollInput(float DeltaTime)
{
	FVector2D LeftStick;
	FVector2D RightStick;
	PollLeftStick(LeftStick);
	PollRightStick(RightStick);

	NavCooldown -= DeltaTime;
	if (NavCooldown <= 0.0 && (FMath::Abs(LeftStick.X) > 0.55f || FMath::Abs(LeftStick.Y) > 0.55f))
	{
		const int32 DX = (LeftStick.X > 0.55f) ? 1 : (LeftStick.X < -0.55f ? -1 : 0);
		const int32 DY = (LeftStick.Y > 0.55f) ? -1 : (LeftStick.Y < -0.55f ? 1 : 0);
		MoveSelection(DX, DY);
		NavCooldown = 0.22;
	}

	if (LeftTriggerPressed())
	{
		ConfirmSelection();
	}
	if (bDesktopMode && WasInputKeyJustPressed(EKeys::Tab))
	{
		Toggle3DPreview();
	}

	if (LeftMenuPressed())
	{
		if (Page == EJMPage::Keypad)
		{
			OpenPage(EJMPage::Settings);
		}
		else
		{
			ClosePage();
		}
	}

	PanelScale = FMath::Clamp(PanelScale + RightStick.Y * DeltaTime * 0.22f, 0.05f, 0.22f);
	PanelDistance = FMath::Clamp(PanelDistance + RightStick.X * DeltaTime * 45.0f, 0.0f, 70.0f);

	if (RightTriggerPressed())
	{
		if (Page == EJMPage::PhotoPreview)
		{
			ClosePage();
		}
		else
		{
			SavePhoto();
		}
	}
}

void AJMPlayerController::PollLeftStick(FVector2D& OutStick) const
{
	OutStick = FVector2D::ZeroVector;
	for (const TCHAR* Family : GFamilies)
	{
		const float X = GetInputAnalogKeyState(FKey(*FString::Printf(TEXT("%s_Left_Thumbstick_X"), Family)));
		const float Y = GetInputAnalogKeyState(FKey(*FString::Printf(TEXT("%s_Left_Thumbstick_Y"), Family)));
		if (FMath::Abs(X) + FMath::Abs(Y) > 0.02f)
		{
			OutStick = FVector2D(X, Y);
			break;
		}
	}
	if (OutStick.IsNearlyZero())
	{
		float X = 0.0f;
		float Y = 0.0f;
		if (IsInputKeyDown(EKeys::Right)) X += 1.0f;
		if (IsInputKeyDown(EKeys::Left)) X -= 1.0f;
		if (IsInputKeyDown(EKeys::Up)) Y += 1.0f;
		if (IsInputKeyDown(EKeys::Down)) Y -= 1.0f;
		OutStick = FVector2D(X, Y);
	}
}

void AJMPlayerController::PollRightStick(FVector2D& OutStick) const
{
	OutStick = FVector2D::ZeroVector;
	for (const TCHAR* Family : GFamilies)
	{
		const float X = GetInputAnalogKeyState(FKey(*FString::Printf(TEXT("%s_Right_Thumbstick_X"), Family)));
		const float Y = GetInputAnalogKeyState(FKey(*FString::Printf(TEXT("%s_Right_Thumbstick_Y"), Family)));
		if (FMath::Abs(X) + FMath::Abs(Y) > 0.02f)
		{
			OutStick = FVector2D(X, Y);
			break;
		}
	}
	if (OutStick.IsNearlyZero())
	{
		float X = 0.0f;
		float Y = 0.0f;
		if (IsInputKeyDown(EKeys::D)) X += 1.0f;
		if (IsInputKeyDown(EKeys::A)) X -= 1.0f;
		if (IsInputKeyDown(EKeys::W)) Y += 1.0f;
		if (IsInputKeyDown(EKeys::S)) Y -= 1.0f;
		OutStick = FVector2D(X, Y);
	}
}

bool AJMPlayerController::LeftTriggerPressed()
{
	for (const TCHAR* Family : GFamilies)
	{
		if (WasInputKeyJustPressed(FKey(*FString::Printf(TEXT("%s_Left_Trigger_Click"), Family))))
		{
			return true;
		}
	}

	float MaxAxis = 0.0f;
	for (const TCHAR* Family : GFamilies)
	{
		MaxAxis = FMath::Max(MaxAxis, GetInputAnalogKeyState(
			FKey(*FString::Printf(TEXT("%s_Left_Trigger_Axis"), Family))));
	}
	const bool bEdge = MaxAxis > 0.65f && LastLeftTriggerAxis <= 0.65f;
	LastLeftTriggerAxis = MaxAxis;
	if (bEdge)
	{
		return true;
	}
	return WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::SpaceBar);
}

bool AJMPlayerController::RightTriggerPressed()
{
	for (const TCHAR* Family : GFamilies)
	{
		if (WasInputKeyJustPressed(FKey(*FString::Printf(TEXT("%s_Right_Trigger_Click"), Family))))
		{
			return true;
		}
	}

	float MaxAxis = 0.0f;
	for (const TCHAR* Family : GFamilies)
	{
		MaxAxis = FMath::Max(MaxAxis, GetInputAnalogKeyState(
			FKey(*FString::Printf(TEXT("%s_Right_Trigger_Axis"), Family))));
	}
	const bool bEdge = MaxAxis > 0.65f && LastRightTriggerAxis <= 0.65f;
	LastRightTriggerAxis = MaxAxis;
	if (bEdge)
	{
		return true;
	}
	return WasInputKeyJustPressed(EKeys::F);
}

bool AJMPlayerController::LeftMenuPressed() const
{
	for (const TCHAR* Family : GFamilies)
	{
		if (WasInputKeyJustPressed(FKey(*FString::Printf(TEXT("%s_Left_Menu_Click"), Family))))
		{
			return true;
		}
		if (WasInputKeyJustPressed(FKey(*FString::Printf(TEXT("%s_Right_Menu_Click"), Family))))
		{
			return true;
		}
	}
	return WasInputKeyJustPressed(EKeys::M);
}

void AJMPlayerController::UpdatePanelTransform(float DeltaTime)
{
	if (!JMPawn)
	{
		return;
	}
	UWidgetComponent* WC = JMPawn->GetPanelComponent();
	UMotionControllerComponent* LC = JMPawn->GetLeftController();
	if (!WC || !LC)
	{
		return;
	}

	FVector CamLoc = FVector::ZeroVector;
	FRotator CamRot = FRotator::ZeroRotator;
	if (PlayerCameraManager)
	{
		CamLoc = PlayerCameraManager->GetCameraLocation();
		CamRot = PlayerCameraManager->GetCameraRotation();
	}
	else if (JMPawn->GetCamera())
	{
		CamLoc = JMPawn->GetCamera()->GetComponentLocation();
		CamRot = JMPawn->GetCamera()->GetComponentRotation();
	}

	FVector Target;
	if (JMPawn->IsXR() && !LC->IsTracked())
	{
		// Controller untracked (emulator / controller asleep): keep the panel in front of the HMD.
		Target = CamLoc + CamRot.RotateVector(FVector(55.0f + PanelDistance, 0.0f, -12.0f));
	}
	else
	{
		const FVector LeftLoc = LC->GetComponentLocation();
		const FRotator LeftRot = LC->GetComponentRotation();
		Target = LeftLoc + LeftRot.RotateVector(FVector(4.0f, 0.0f, 18.0f)) + LeftRot.Vector() * PanelDistance;
	}

	FRotator Face = (CamLoc - Target).Rotation();
	Face.Yaw += PanelYawFlip;

	static double LastPanelDbg = 0.0;
	const double DbgNow = GetWorld()->GetTimeSeconds();
	if (DbgNow - LastPanelDbg > 2.0)
	{
		LastPanelDbg = DbgNow;
		UE_LOG(LogJoyMirror, Log,
		       TEXT("panel dbg cam=(%.1f,%.1f,%.1f) camrot=(%.1f,%.1f,%.1f) tracked=%d target=(%.1f,%.1f,%.1f) scale=%.3f"),
		       CamLoc.X, CamLoc.Y, CamLoc.Z, CamRot.Pitch, CamRot.Yaw, CamRot.Roll,
		       LC->IsTracked() ? 1 : 0, Target.X, Target.Y, Target.Z, PanelScale);
	}

	if (!bPanelInitialized)
	{
		PanelTargetLoc = Target;
		PanelTargetRot = Face;
		bPanelInitialized = true;
	}
	PanelTargetLoc = FMath::VInterpTo(PanelTargetLoc, Target, DeltaTime, 12.0f);
	PanelTargetRot = FMath::RInterpTo(PanelTargetRot, Face, DeltaTime, 12.0f);

	WC->SetWorldLocationAndRotation(PanelTargetLoc, PanelTargetRot);
	WC->SetWorldScale3D(FVector(PanelScale));
}

void AJMPlayerController::BindUI(UJMMirrorWidget* Widget)
{
	if (!Widget)
	{
		return;
	}
	Widget->OnChipClicked.AddUObject(this, &AJMPlayerController::HandleChipClicked);
	Widget->OnPageItemClicked.AddUObject(this, &AJMPlayerController::HandlePageItemClicked);
	Widget->OnVideoClicked.AddUObject(this, &AJMPlayerController::HandleVideoClicked);
}

void AJMPlayerController::HandleChipClicked(int32 Index)
{
	UE_LOG(LogJoyMirror, Verbose, TEXT("chip clicked %d"), Index);
	if (!Chips.IsValidIndex(Index))
	{
		return;
	}
	ChipIndex = Index;
	UI_Chips();
	if (Index == 0) OpenPage(EJMPage::Character);
	else if (Index == 1) OpenPage(EJMPage::Style);
	else if (Index == 2) OpenPage(EJMPage::Gallery);
	else OpenPage(EJMPage::Settings);
}

void AJMPlayerController::HandlePageItemClicked(int32 Index)
{
	UE_LOG(LogJoyMirror, Verbose, TEXT("page item clicked %d"), Index);
	if (!PageItems.IsValidIndex(Index))
	{
		return;
	}
	PageIndex = Index;
	ConfirmSelection();
}

void AJMPlayerController::HandleVideoClicked()
{
	if (Page != EJMPage::None)
	{
		ClosePage();
	}
}

void AJMPlayerController::Toggle3DPreview()
{
	bShow3DPreview = !bShow3DPreview;
	if (JMPawn && JMPawn->GetPanelComponent())
	{
		JMPawn->GetPanelComponent()->SetVisibility(bShow3DPreview, true);
	}
	if (ScreenPanel)
	{
		ScreenPanel->SetVisibility(bShow3DPreview ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	ShowToast(bShow3DPreview ? TEXT("3D 悬浮面板预览（Tab 返回）") : TEXT("2D 鼠标操作模式（Tab 看 3D）"));
}

void AJMPlayerController::UI_Status(const FString& Text, const FLinearColor& Color)
{
	if (Panel) { Panel->SetStatus(Text, Color); }
	if (ScreenPanel) { ScreenPanel->SetStatus(Text, Color); }
}

void AJMPlayerController::UI_Video(UTexture2D* Tex, int32 W, int32 H)
{
	if (Panel) { Panel->SetVideoTexture(Tex, W, H); }
	if (ScreenPanel) { ScreenPanel->SetVideoTexture(Tex, W, H); }
}

void AJMPlayerController::UI_Chips()
{
	if (Panel) { Panel->SetChips(Chips, ChipIndex); }
	if (ScreenPanel) { ScreenPanel->SetChips(Chips, ChipIndex); }
}

void AJMPlayerController::UI_Page(const FString& Title, const TArray<FString>& Items, int32 Selected,
                                  const FString& Footer, int32 Columns)
{
	if (Panel) { Panel->ShowPage(Title, Items, Selected, Footer, Columns); }
	if (ScreenPanel) { ScreenPanel->ShowPage(Title, Items, Selected, Footer, Columns); }
}

void AJMPlayerController::UI_HidePage()
{
	if (Panel) { Panel->HidePage(); }
	if (ScreenPanel) { ScreenPanel->HidePage(); }
}

void AJMPlayerController::UI_Toast(const FString& Text)
{
	if (Panel) { Panel->ShowToast(Text); }
	if (ScreenPanel) { ScreenPanel->ShowToast(Text); }
}

void AJMPlayerController::UI_HideToast()
{
	if (Panel) { Panel->HideToast(); }
	if (ScreenPanel) { ScreenPanel->HideToast(); }
}

void AJMPlayerController::UI_Hint(const FString& Text)
{
	if (Panel) { Panel->SetHint(Text); }
	if (ScreenPanel) { ScreenPanel->SetHint(Text); }
}
