#include "Shell/GameNotice.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** The widest the text runs before it wraps, in Slate's units: a comfortable line on any display. */
	constexpr float NoticeWidth = 1100.0f;
	/** A phone's screen is small and its pixels fine: everything is drawn larger there. */
	constexpr float NoticeScale = PLATFORM_ANDROID || PLATFORM_IOS ? 1.6f : 1.0f;
}

FGameNotice MakeGameNotice(const FText& Text, bool bOverPicture, TArray<FNoticeButton> Buttons)
{
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 16);
	const auto Lines = [&Font](const FText& Shown)
	{
		return SNew(STextBlock).Text(Shown).Font(Font).ColorAndOpacity(FLinearColor::White).AutoWrapText(true);
	};
	const TSharedRef<STextBlock> Above = Lines(Text);
	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Above];
	TSharedPtr<STextBlock> Below;
	TArray<TSharedRef<SWidget>> Pressed;
	if (!Buttons.IsEmpty())
	{
		Below = Lines(FText::GetEmpty());
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (FNoticeButton& Button : Buttons)
		{
			const TSharedRef<SWidget> Shown = SNew(SButton)
				.ContentPadding(FMargin(28.0f, 14.0f))
				.OnClicked_Lambda([Action = MoveTemp(Button.Pressed)]()
				{
					Action();
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text(Button.Label).Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
				];
			Row->AddSlot().AutoWidth().Padding(FMargin(0.0f, 0.0f, 24.0f, 0.0f))[Shown];
			Pressed.Add(Shown);
		}
		Column->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(FMargin(0.0f, 28.0f, 0.0f, 20.0f))[Row];
		Column->AddSlot().AutoHeight()[Below.ToSharedRef()];
	}
	const TSharedRef<SBorder> Widget = SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, bOverPicture ? 0.85f : 1.0f))
		.Padding(FMargin(48.0f, 40.0f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SDPIScaler)
			.DPIScale(NoticeScale)
			[
				SNew(SBox)
				.MaxDesiredWidth(NoticeWidth)
				[
					// A long list of files not used scrolls rather than run off the screen.
					SNew(SScrollBox) + SScrollBox::Slot()[Column]
				]
			]
		];
	return {Widget, Above, Below, Pressed};
}
