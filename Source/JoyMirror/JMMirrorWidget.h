#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "JMMirrorWidget.generated.h"

class SImage;
class STextBlock;
class SHorizontalBox;
class SVerticalBox;
class SBorder;

DECLARE_MULTICAST_DELEGATE_OneParam(FJMOnWidgetIndex, int32);
DECLARE_MULTICAST_DELEGATE(FJMOnWidgetVoid);

/**
 * World-space left-hand panel: status bar, streamed video, mode chips,
 * modal page (menu / gallery / settings / keypad) and a transient toast.
 */
UCLASS()
class JOYMIRROR_API UJMMirrorWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	void SetVideoTexture(UTexture2D* Texture, int32 W, int32 H);
	void SetStatus(const FString& Text, const FLinearColor& Color);
	void SetHint(const FString& Text);
	void SetChips(const TArray<FString>& Labels, int32 Selected);
	void ShowPage(const FString& Title, const TArray<FString>& Items, int32 Selected, const FString& Footer, int32 Columns = 1);
	void HidePage();
	void ShowToast(const FString& Text);
	void HideToast();

	FJMOnWidgetIndex OnChipClicked;
	FJMOnWidgetIndex OnPageItemClicked;
	FJMOnWidgetVoid OnVideoClicked;

	FVector2D VideoSize = FVector2D(840, 480);

private:
	FSlateBrush VideoBrush;
	FSlateColorBrush PanelBrush = FSlateColorBrush(FLinearColor(0.03f, 0.04f, 0.07f, 0.96f));
	FSlateColorBrush BarBrush = FSlateColorBrush(FLinearColor(0.08f, 0.09f, 0.14f, 0.98f));
	FSlateColorBrush PageBrush = FSlateColorBrush(FLinearColor(0.05f, 0.06f, 0.11f, 0.98f));
	FSlateColorBrush ChipBrush = FSlateColorBrush(FLinearColor(0.14f, 0.16f, 0.22f, 1.0f));
	FSlateColorBrush ChipHoverBrush = FSlateColorBrush(FLinearColor(0.22f, 0.25f, 0.34f, 1.0f));
	FSlateColorBrush ChipSelBrush = FSlateColorBrush(FLinearColor(1.0f, 0.76f, 0.16f, 0.96f));
	FSlateColorBrush ToastBrush = FSlateColorBrush(FLinearColor(0.05f, 0.08f, 0.14f, 0.92f));
	FSlateColorBrush InvisibleBrush = FSlateColorBrush(FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));

	FButtonStyle ChipStyle;
	FButtonStyle ChipSelStyle;
	FButtonStyle ItemStyle;
	FButtonStyle VideoStyle;

	TSharedPtr<SImage> VideoImage;
	TSharedPtr<STextBlock> StatusText;
	TSharedPtr<STextBlock> HintText;
	TSharedPtr<SHorizontalBox> ChipBox;
	TSharedPtr<SBorder> PageOverlay;
	TSharedPtr<STextBlock> PageTitle;
	TSharedPtr<SVerticalBox> PageList;
	TSharedPtr<STextBlock> PageFooter;
	TSharedPtr<SBorder> ToastBorder;
	TSharedPtr<STextBlock> ToastText;
};
