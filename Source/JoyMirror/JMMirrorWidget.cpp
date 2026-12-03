#include "JMMirrorWidget.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

TSharedRef<SWidget> UJMMirrorWidget::RebuildWidget()
{
	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 26);
	const FSlateFontInfo BodyFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 21);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 17);

	ChipStyle.SetNormal(ChipBrush);
	ChipStyle.SetHovered(ChipHoverBrush);
	ChipStyle.SetPressed(ChipSelBrush);
	ChipStyle.SetDisabled(ChipBrush);

	ChipSelStyle.SetNormal(ChipSelBrush);
	ChipSelStyle.SetHovered(ChipSelBrush);
	ChipSelStyle.SetPressed(ChipSelBrush);
	ChipSelStyle.SetDisabled(ChipSelBrush);

	ItemStyle.SetNormal(ChipBrush);
	ItemStyle.SetHovered(ChipHoverBrush);
	ItemStyle.SetPressed(ChipSelBrush);
	ItemStyle.SetDisabled(ChipBrush);

	VideoStyle.SetNormal(InvisibleBrush);
	VideoStyle.SetHovered(InvisibleBrush);
	VideoStyle.SetPressed(InvisibleBrush);
	VideoStyle.SetDisabled(InvisibleBrush);

	return SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(&PanelBrush)
			.Padding(0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(&BarBrush)
					.Padding(FMargin(16, 10))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Video Stream")))
							.Font(TitleFont)
							.ColorAndOpacity(FLinearColor(0.45f, 0.86f, 1.0f, 1.0f))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.HAlign(HAlign_Right)
						.VAlign(VAlign_Center)
						[
							SAssignNew(StatusText, STextBlock)
							.Font(SmallFont)
							.ColorAndOpacity(FLinearColor(0.75f, 0.8f, 0.9f, 1.0f))
							.Text(FText::FromString(TEXT("● 未连接")))
						]
					]
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					.HAlign(HAlign_Fill)
					.VAlign(VAlign_Fill)
					[
						SNew(SButton)
						.ButtonStyle(&VideoStyle)
						.ContentPadding(FMargin(0))
						.OnClicked_Lambda([this]()
						{
							OnVideoClicked.Broadcast();
							return FReply::Handled();
						})
						[
							SAssignNew(VideoImage, SImage)
							.Image(&VideoBrush)
						]
					]
					+ SOverlay::Slot()
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SAssignNew(HintText, STextBlock)
						.Font(BodyFont)
						.ColorAndOpacity(FLinearColor(0.65f, 0.7f, 0.85f, 0.9f))
						.Text(FText::FromString(TEXT("等待画面…")))
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(&BarBrush)
					.Padding(FMargin(10, 8))
					[
						SAssignNew(ChipBox, SHorizontalBox)
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(&BarBrush)
					.Padding(FMargin(10, 5))
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("解锁高级功能，请联系管理员 · 公司：七号智算")))
						.Font(SmallFont)
						.Justification(ETextJustify::Center)
						.ColorAndOpacity(FLinearColor(0.55f, 0.62f, 0.75f, 1.0f))
					]
				]
			]
		]
		+ SOverlay::Slot()
		.Padding(FMargin(54, 60, 54, 64))
		[
			SAssignNew(PageOverlay, SBorder)
			.BorderImage(&PageBrush)
			.Padding(FMargin(28, 20))
			.Visibility(EVisibility::Collapsed)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(FMargin(0, 0, 0, 12))
				[
					SAssignNew(PageTitle, STextBlock)
					.Font(TitleFont)
					.ColorAndOpacity(FLinearColor(1.0f, 0.85f, 0.3f, 1.0f))
					.Text(FText::GetEmpty())
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				[
					SAssignNew(PageList, SVerticalBox)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(FMargin(0, 10, 0, 0))
				[
					SAssignNew(PageFooter, STextBlock)
					.Font(SmallFont)
					.ColorAndOpacity(FLinearColor(0.6f, 0.66f, 0.78f, 1.0f))
					.Text(FText::GetEmpty())
				]
			]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0, 20, 0, 0))
		[
			SAssignNew(ToastBorder, SBorder)
			.BorderImage(&ToastBrush)
			.Padding(FMargin(18, 10))
			.Visibility(EVisibility::Collapsed)
			[
				SAssignNew(ToastText, STextBlock)
				.Font(BodyFont)
				.ColorAndOpacity(FLinearColor(1.0f, 0.95f, 0.7f, 1.0f))
				.Text(FText::GetEmpty())
			]
		];
}

void UJMMirrorWidget::SetVideoTexture(UTexture2D* Texture, int32 W, int32 H)
{
	VideoBrush.SetResourceObject(Texture);
	VideoSize = FVector2D(W, H);
	VideoBrush.ImageSize = VideoSize;

	if (VideoImage.IsValid())
	{
		VideoImage->SetImage(&VideoBrush);
		VideoImage->Invalidate(EInvalidateWidgetReason::Paint);
	}
	if (HintText.IsValid() && Texture)
	{
		HintText->SetVisibility(EVisibility::Collapsed);
	}
}

void UJMMirrorWidget::SetStatus(const FString& Text, const FLinearColor& Color)
{
	if (StatusText.IsValid())
	{
		StatusText->SetText(FText::FromString(Text));
		StatusText->SetColorAndOpacity(FSlateColor(Color));
	}
}

void UJMMirrorWidget::SetHint(const FString& Text)
{
	if (HintText.IsValid())
	{
		HintText->SetText(FText::FromString(Text));
		HintText->SetVisibility(Text.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
	}
}

void UJMMirrorWidget::SetChips(const TArray<FString>& Labels, int32 Selected)
{
	if (!ChipBox.IsValid())
	{
		return;
	}
	ChipBox->ClearChildren();

	const FSlateFontInfo ChipFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 20);
	for (int32 i = 0; i < Labels.Num(); ++i)
	{
		const bool bSel = (i == Selected);
		ChipBox->AddSlot()
		.FillWidth(1.0f)
		.HAlign(HAlign_Fill)
		.Padding(FMargin(5, 0))
		[
			SNew(SButton)
			.ButtonStyle(bSel ? &ChipSelStyle : &ChipStyle)
			.ContentPadding(FMargin(8, 7))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked_Lambda([this, i]()
			{
				OnChipClicked.Broadcast(i);
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(FText::FromString(Labels[i]))
				.Font(ChipFont)
				.Justification(ETextJustify::Center)
				.ColorAndOpacity(bSel ? FSlateColor(FLinearColor(0.06f, 0.06f, 0.1f, 1.0f))
				                      : FSlateColor(FLinearColor(0.85f, 0.88f, 0.96f, 1.0f)))
			]
		];
	}
}

void UJMMirrorWidget::ShowPage(const FString& Title, const TArray<FString>& Items, int32 Selected,
                               const FString& Footer, int32 Columns)
{
	if (!PageOverlay.IsValid() || !PageList.IsValid())
	{
		return;
	}

	const FSlateFontInfo ItemFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 22);
	const FSlateColor SelColor(FLinearColor(1.0f, 0.84f, 0.25f, 1.0f));
	const FSlateColor NormalColor(FLinearColor(0.82f, 0.86f, 0.94f, 1.0f));

	PageTitle->SetText(FText::FromString(Title));
	PageFooter->SetText(FText::FromString(Footer));
	PageList->ClearChildren();

	auto MakeItem = [&](int32 Index) -> TSharedRef<SWidget>
	{
		const bool bSel = (Index == Selected);
		FString Label = (bSel && Columns <= 1) ? FString::Printf(TEXT("▶ %s"), *Items[Index]) : Items[Index];
		return SNew(SButton)
			.ButtonStyle(bSel ? &ChipSelStyle : &ItemStyle)
			.ContentPadding(FMargin(12, 6))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked_Lambda([this, Index]()
			{
				OnPageItemClicked.Broadcast(Index);
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(ItemFont)
				.Justification(ETextJustify::Center)
				.ColorAndOpacity(bSel ? SelColor : NormalColor)
			];
	};

	if (Columns <= 1)
	{
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			PageList->AddSlot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(FMargin(0, 6))
			[ MakeItem(i) ];
		}
	}
	else
	{
		TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(6, 8));
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			Grid->AddSlot(i % Columns, i / Columns)
			.HAlign(HAlign_Fill)
			[ MakeItem(i) ];
		}
		PageList->AddSlot().AutoHeight()[ Grid ];
	}

	PageOverlay->SetVisibility(EVisibility::Visible);
}

void UJMMirrorWidget::HidePage()
{
	if (PageOverlay.IsValid())
	{
		PageOverlay->SetVisibility(EVisibility::Collapsed);
	}
}

void UJMMirrorWidget::ShowToast(const FString& Text)
{
	if (ToastText.IsValid() && ToastBorder.IsValid())
	{
		ToastText->SetText(FText::FromString(Text));
		ToastBorder->SetVisibility(EVisibility::HitTestInvisible);
	}
}

void UJMMirrorWidget::HideToast()
{
	if (ToastBorder.IsValid())
	{
		ToastBorder->SetVisibility(EVisibility::Collapsed);
	}
}
