// ProjectUnchanged - Slate HUD

#include "UnchangedHud.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedLlm.h"
#include "ProjectUnchanged.h"
#include "UnchangedPlayerController.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	FLinearColor Srgb(uint8 R, uint8 G, uint8 B, uint8 A = 255)
	{
		return FLinearColor::FromSRGBColor(FColor(R, G, B, A));
	}

	// palette taken from the HTML play sample
	const FLinearColor InkPanel = Srgb(14, 20, 17, 225);
	const FLinearColor InkSolid = Srgb(10, 14, 12, 245);
	const FLinearColor Line = Srgb(200, 214, 168, 70);
	const FLinearColor Text = Srgb(230, 226, 211);
	const FLinearColor Dim = Srgb(150, 156, 140);
	const FLinearColor Accent = Srgb(200, 214, 168);
	const FLinearColor Paper = Srgb(216, 212, 192);
	const FLinearColor PaperInk = Srgb(34, 36, 30);

	/** Rose, crimson lily, white lily, cream bloom, red bud — the five flowers of the vessel design */
	const FLinearColor FlowerColors[] = {
		Srgb(170, 24, 36), Srgb(196, 34, 40), Srgb(240, 236, 224), Srgb(236, 214, 180), Srgb(130, 20, 34)
	};

	const TCHAR* StatusText(EUnchangedDeliveryStatus Status)
	{
		switch (Status)
		{
		case EUnchangedDeliveryStatus::Pending: return TEXT("미수령");
		case EUnchangedDeliveryStatus::Carrying: return TEXT("운반 중");
		case EUnchangedDeliveryStatus::Delivered: return TEXT("배송 완료");
		}
		return TEXT("?");
	}

	FString RoomOf(const UUnchangedDeliverySubsystem* Delivery, const FUnchangedDelivery& D)
	{
		const FUnchangedDoorDefinition* Door = Delivery->FindDoor(D.DoorId);
		const FUnchangedFloorDefinition* Floor = Delivery->FindFloor(D.FloorId);
		return FString::Printf(TEXT("%d층 · %s호"), Floor ? Floor->FloorNumber : 0, Door ? *Door->RoomLabel : TEXT("?"));
	}
}

void SUnchangedHud::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	Draft.Claim = EUnchangedClaim::ConditionLeadsTo;

	PanelBrush = FSlateRoundedBoxBrush(InkPanel, 4.0f, Line, 1.0f);
	ChipBrush = FSlateRoundedBoxBrush(InkPanel, 3.0f, Line, 1.0f);
	ActiveChipBrush = FSlateRoundedBoxBrush(Accent, 3.0f, Accent, 1.0f);
	PaperBrush = FSlateRoundedBoxBrush(Paper, 2.0f);
	SolidBrush = FSlateRoundedBoxBrush(InkSolid, 6.0f, Line, 1.0f);
	StrikeLineBrush = FSlateColorBrush(PaperInk);
	HoverChipBrush = FSlateRoundedBoxBrush(Srgb(40, 52, 44, 235), 3.0f, Accent, 1.0f);
	BadgeBrush = FSlateRoundedBoxBrush(Srgb(190, 40, 40), 8.0f);
	FrameBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 2.0f, FLinearColor(1, 1, 1, 0.55f), 1.5f);
	FocusBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 2.0f, Accent, 2.5f);

	const FSlateFontInfo LabelFont = FCoreStyle::GetDefaultFontStyle("Regular", 10);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 12);
	const FSlateFontInfo BodyFont = FCoreStyle::GetDefaultFontStyle("Regular", 15);
	const FSlateFontInfo StrongFont = FCoreStyle::GetDefaultFontStyle("Bold", 15);
	const FSlateFontInfo ObjectiveFont = FCoreStyle::GetDefaultFontStyle("Bold", 22);
	const FSlateFontInfo EndingFont = FCoreStyle::GetDefaultFontStyle("Regular", 28);

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)

		// objective, top left
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(30.0f, 26.0f)
		[
			SNew(SVerticalBox)
			// the viewfinder takes this corner while the camera is up
			.Visibility_Lambda([this]()
			{
				return GetCameraVisibility() == EVisibility::Collapsed ? GetPlayVisibility() : EVisibility::Collapsed;
			})
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(LabelFont).ColorAndOpacity(Dim).ShadowOffset(FVector2D(1, 1))
				.Text(this, &SUnchangedHud::GetLocationText)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 6.0f)
			[
				SNew(STextBlock).Font(ObjectiveFont).ColorAndOpacity(Text).ShadowOffset(FVector2D(1, 1))
				.Text(this, &SUnchangedHud::GetObjectiveText)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
			[
				SNew(SBorder)
				.BorderImage(&ChipBrush)
				.Padding(FMargin(10.0f, 4.0f))
				[
					SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Text)
					.Text(this, &SUnchangedHud::GetNextStepText)
				]
			]
		]

		// flowers, top right
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(30.0f, 26.0f)
		[
			SNew(SVerticalBox)
			.Visibility(this, &SUnchangedHud::GetPlayVisibility)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
			[
				SNew(STextBlock).Font(LabelFont).ColorAndOpacity(Dim).ShadowOffset(FVector2D(1, 1))
				.Text(this, &SUnchangedHud::GetFlowerCountText)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, 2.0f, 0.0f, 0.0f)
			[
				MakeFlowers()
			]
		]

		// always-visible shortcuts, bottom right
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(30.0f, 26.0f)
		[
			SNew(SHorizontalBox)
			.Visibility(this, &SUnchangedHud::GetCornerVisibility)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
			[
				MakeCornerButton(LOCTEXT("CornerCamera", "카메라"), LOCTEXT("CornerCameraKey", "C"), false,
					[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->SetCameraRaised(!PC->IsCameraRaised()); } })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 10.0f, 0.0f)
			[
				MakeCornerButton(LOCTEXT("CornerTablet", "태블릿"), LOCTEXT("CornerTabletKey", "Tab"), true,
					[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->SetTabletOpen(!PC->IsTabletOpen()); } })
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeCornerButton(LOCTEXT("CornerMenu", "메뉴"), LOCTEXT("CornerMenuKey", "Esc"), false,
					[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->SetMenuOpen(!PC->IsMenuOpen()); } })
			]
		]

		// crosshair + target card
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			.Visibility(this, &SUnchangedHud::GetPlayVisibility)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Font(BodyFont).ColorAndOpacity(FLinearColor(1, 1, 1, 0.75f))
				.ShadowOffset(FVector2D(1, 1))
				.Text(FText::FromString(TEXT("·")))
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 60.0f, 0.0f, 0.0f)
			[
				SNew(SBorder)
				.Visibility(this, &SUnchangedHud::GetTargetVisibility)
				.BorderImage(&PanelBrush)
				.Padding(FMargin(16.0f, 8.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text)
						.Text(this, &SUnchangedHud::GetTargetNameText)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 3.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Accent)
						.Text(this, &SUnchangedHud::GetTargetActionText)
					]
				]
			]
		]

		// subtitle, bottom center
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, 0.0f, 70.0f)
		[
			SNew(SBox)
			.MinDesiredWidth(560.0f)
			.MaxDesiredWidth(720.0f)
			.Visibility(this, &SUnchangedHud::GetSubtitleVisibility)
			[
				SNew(SBorder)
				.BorderImage(&PanelBrush)
				.Padding(FMargin(22.0f, 10.0f, 22.0f, 14.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Font(LabelFont).ColorAndOpacity(Dim)
						.Text(this, &SUnchangedHud::GetSpeakerText)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Text)
						.Justification(ETextJustify::Center)
						.AutoWrapText(true)
						.Text(this, &SUnchangedHud::GetSubtitleText)
					]
				]
			]
		]

		// explorer camera viewfinder
		+ SOverlay::Slot()
		.Padding(FMargin(90.0f, 70.0f))
		[
			SNew(SBorder)
			.Visibility(this, &SUnchangedHud::GetCameraVisibility)
			.BorderImage(&FrameBrush)
			.Padding(18.0f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
				[
					SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Srgb(220, 60, 60)).ShadowOffset(FVector2D(1, 1))
					.Text(LOCTEXT("CamRec", "● REC"))
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top)
				[
					SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Text).ShadowOffset(FVector2D(1, 1))
					.Justification(ETextJustify::Right)
					.Text(this, &SUnchangedHud::GetCameraInfoText)
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(SBox).WidthOverride(120.0f).HeightOverride(90.0f)
						[
							SNew(SBorder).BorderImage_Lambda([this]() { return GetFocusText().IsEmpty() ? &FrameBrush : &FocusBrush; })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 10.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Accent).ShadowOffset(FVector2D(1, 1))
						.Text(this, &SUnchangedHud::GetFocusText)
					]
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom)
				[
					SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Text).ShadowOffset(FVector2D(1, 1))
					.Text(LOCTEXT("CamHint", "좌클릭 촬영  ·  C 카메라 내리기"))
				]
			]
		]

		// shutter flash
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([this]() { return FSlateColor(FLinearColor(1, 1, 1, GetFlashAlpha())); })
		]

		// document reader: reading only, saving needs a photo
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(640.0f)
			.Visibility(this, &SUnchangedHud::GetDocumentVisibility)
			[
				SNew(SBorder)
				.BorderImage(&SolidBrush)
				.Padding(22.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim).AutoWrapText(true)
							.Text(this, &SUnchangedHud::GetDocumentTitleText)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							MakeClickable(LOCTEXT("DocClose", "E 닫기"),
								[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->CloseDocument(); } })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f)
					[
						SNew(SBorder)
						.BorderImage(&PaperBrush)
						.Padding(FMargin(24.0f, 20.0f))
						[
							SNew(STextBlock).Font(BodyFont).ColorAndOpacity(PaperInk).AutoWrapText(true)
							.Text(this, &SUnchangedHud::GetDocumentBodyText)
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Accent)
						.Text(this, &SUnchangedHud::GetDocumentFooterText)
					]
				]
			]
		]

		// full tablet
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(900.0f)
			.HeightOverride(560.0f)
			.Visibility(this, &SUnchangedHud::GetTabletVisibility)
			[
				SNew(SBorder)
				.BorderImage(&SolidBrush)
				.Padding(24.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text)
							.Text(this, &SUnchangedHud::GetTabletTitleText)
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							MakeClickable(LOCTEXT("TabletClose", "Tab 닫기"),
								[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->SetTabletOpen(false); } })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 16.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
						[ MakeTabletTab(ETabletPage::Tasks, LOCTEXT("PageTasks", "1  업무")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
						[ MakeTabletTab(ETabletPage::Records, LOCTEXT("PageRecords", "2  촬영 기록")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
						[ MakeTabletTab(ETabletPage::Notebook, LOCTEXT("PageNotebook", "3  수첩")) ]
						+ SHorizontalBox::Slot().AutoWidth()
						[ MakeTabletTab(ETabletPage::Controls, LOCTEXT("PageControls", "4  조작")) ]
					]
					+ SVerticalBox::Slot().FillHeight(1.0f)
					[
						SNew(SBorder)
						.BorderImage(&PaperBrush)
						.Padding(FMargin(24.0f, 20.0f))
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							[
								SNew(SScrollBox)
								.Visibility(this, &SUnchangedHud::GetPageTextVisibility)
								+ SScrollBox::Slot()
								[
									SNew(STextBlock).Font(BodyFont).ColorAndOpacity(PaperInk)
									.AutoWrapText(true)
									.Text(this, &SUnchangedHud::GetTabletPageText)
								]
							]
							+ SOverlay::Slot()
							[
								MakeNotebook()
							]
						]
					]
				]
			]
		]

		// menu
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(360.0f)
			.Visibility(this, &SUnchangedHud::GetMenuVisibility)
			[
				SNew(SBorder)
				.BorderImage(&SolidBrush)
				.Padding(24.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
					[
						SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text).Text(LOCTEXT("MenuTitle", "근무 메뉴"))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						MakeMenuButton(LOCTEXT("MenuResume", "계속하기"),
							[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->SetMenuOpen(false); } })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						MakeMenuButton(LOCTEXT("MenuControls", "조작 안내"),
							[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->OpenControlsFromMenu(); } })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						MakeMenuButton(LOCTEXT("MenuRestart", "처음부터 다시"),
							[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->RestartFromMenu(); } })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeMenuButton(LOCTEXT("MenuQuit", "게임 종료"),
							[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->QuitFromMenu(); } })
					]
				]
			]
		]

		// black-out between days
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				const AUnchangedPlayerController* PC = Controller.Get();
				return PC && PC->IsDayFading() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([this]()
			{
				const AUnchangedPlayerController* PC = Controller.Get();
				return FLinearColor(0.0f, 0.0f, 0.0f, PC ? PC->GetDayFadeAlpha() : 0.0f);
			})
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(EndingFont).Justification(ETextJustify::Center)
				.ColorAndOpacity_Lambda([this]()
				{
					const AUnchangedPlayerController* PC = Controller.Get();
					return FSlateColor(Text.CopyWithNewOpacity(PC ? PC->GetDayFadeAlpha() : 0.0f));
				})
				.Text_Lambda([this]()
				{
					const AUnchangedPlayerController* PC = Controller.Get();
					return PC ? PC->GetDayFadeText() : FText::GetEmpty();
				})
			]
		]

		// ending
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.Visibility(this, &SUnchangedHud::GetEndingVisibility)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor::Black)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(EndingFont).ColorAndOpacity(Text)
				.Text(LOCTEXT("Epilogue", "그 뒤로 그 빌라에 들어가서 나온 사람은 없다."))
			]
		]
	];
}

TSharedRef<SWidget> SUnchangedHud::MakeFlowers()
{
	const FSlateFontInfo FlowerFont = FCoreStyle::GetDefaultFontStyle("Bold", 22);
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);

	for (int32 i = 0; i < UUnchangedDeliverySubsystem::MaxFlowers; ++i)
	{
		Row->AddSlot().AutoWidth().Padding(4.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Font(FlowerFont)
			.ShadowOffset(FVector2D(1, 1))
			.Text_Lambda([this, i]()
			{
				const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
				return FText::FromString(Delivery && i < Delivery->GetFlowers() ? TEXT("●") : TEXT("○"));
			})
			.ColorAndOpacity_Lambda([this, i]()
			{
				const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
				return FSlateColor(Delivery && i < Delivery->GetFlowers() ? FlowerColors[i] : Dim);
			})
		];
	}
	return Row;
}

TSharedRef<SWidget> SUnchangedHud::MakeTabletTab(ETabletPage Page, const FText& Label)
{
	auto IsActive = [this, Page]()
	{
		const AUnchangedPlayerController* PC = Controller.Get();
		return PC && PC->GetTabletPage() == Page;
	};

	return SNew(SBorder)
		.BorderImage_Lambda([this, IsActive]() { return IsActive() ? &ActiveChipBrush : &ChipBrush; })
		.Padding(FMargin(14.0f, 7.0f))
		.OnMouseButtonDown_Lambda([this, Page](const FGeometry&, const FPointerEvent&)
		{
			if (AUnchangedPlayerController* PC = Controller.Get())
			{
				PC->ShowPage(Page);
			}
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
			.ColorAndOpacity_Lambda([IsActive]() { return FSlateColor(IsActive() ? PaperInk : Text); })
			.Text(Label)
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeClickable(const FText& Label, TFunction<void()> OnClick)
{
	return SNew(SBorder)
		.BorderImage_Lambda([this]() { return &ChipBrush; })
		.Padding(FMargin(10.0f, 4.0f))
		.OnMouseButtonDown_Lambda([OnClick](const FGeometry&, const FPointerEvent&)
		{
			OnClick();
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).ColorAndOpacity(Text).Text(Label)
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeMenuButton(const FText& Label, TFunction<void()> OnClick)
{
	TSharedRef<SBorder> Button = SNew(SBorder)
		.Padding(FMargin(16.0f, 10.0f))
		.OnMouseButtonDown_Lambda([OnClick](const FGeometry&, const FPointerEvent&)
		{
			OnClick();
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).Text(Label)
			.ColorAndOpacity(Text)
		];

	// highlight on hover like a mobile list button
	TWeakPtr<SBorder> Weak = Button;
	Button->SetBorderImage(TAttribute<const FSlateBrush*>::CreateLambda([this, Weak]()
	{
		const TSharedPtr<SBorder> Pinned = Weak.Pin();
		return Pinned.IsValid() && Pinned->IsHovered() ? &HoverChipBrush : &ChipBrush;
	}));
	return Button;
}

TSharedRef<SWidget> SUnchangedHud::MakeCornerButton(const FText& Label, const FText& Key, bool bShowUnread, TFunction<void()> OnClick)
{
	const FSlateFontInfo LabelFont = FCoreStyle::GetDefaultFontStyle("Bold", 13);
	const FSlateFontInfo KeyFont = FCoreStyle::GetDefaultFontStyle("Regular", 10);
	const FSlateFontInfo BadgeFont = FCoreStyle::GetDefaultFontStyle("Bold", 10);

	return SNew(SBox)
		.WidthOverride(76.0f)
		.HeightOverride(64.0f)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SBorder)
				.BorderImage(&PanelBrush)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.OnMouseButtonDown_Lambda([OnClick](const FGeometry&, const FPointerEvent&)
				{
					OnClick();
					return FReply::Handled();
				})
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Font(LabelFont).ColorAndOpacity(Text).Text(Label)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 3.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock).Font(KeyFont).ColorAndOpacity(Dim).Text(Key)
					]
				]
			]
			// unread badge
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Top)
			.Padding(0.0f, -7.0f, -7.0f, 0.0f)
			[
				SNew(SBorder)
				.Visibility_Lambda([this, bShowUnread]()
				{
					const AUnchangedPlayerController* PC = Controller.Get();
					return bShowUnread && PC && PC->GetUnreadCount() > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
				})
				.BorderImage(&BadgeBrush)
				.Padding(FMargin(6.0f, 1.0f))
				[
					SNew(STextBlock).Font(BadgeFont).ColorAndOpacity(FLinearColor::White)
					.Text_Lambda([this]()
					{
						const AUnchangedPlayerController* PC = Controller.Get();
						const int32 Count = PC ? PC->GetUnreadCount() : 0;
						return FText::FromString(Count > 9 ? TEXT("9+") : FString::FromInt(Count));
					})
				]
			]
		];
}

const UUnchangedDeliverySubsystem* SUnchangedHud::GetDelivery() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
}

// --- notebook ----------------------------------------------------------------

TSharedPtr<SWidget> SUnchangedHud::GetFocusedTextEntry() const
{
	if (!HypothesisBox.IsValid() || GetNotebookVisibility() != EVisibility::Visible)
	{
		return nullptr;
	}
	if (HypothesisBox->HasKeyboardFocus() || HypothesisBox->HasFocusedDescendants())
	{
		return HypothesisBox;
	}
	return nullptr;
}

EVisibility SUnchangedHud::GetNotebookVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Notebook ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetPageTextVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->GetTabletPage() == ETabletPage::Notebook ? EVisibility::Collapsed : EVisibility::Visible;
}

TArray<FName> SUnchangedHud::GetNotebookFloors() const
{
	// floors with doors are the ones a hypothesis can be about
	TArray<FName> Floors;
	if (const UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		for (const FUnchangedDoorDefinition& Door : Delivery->GetDoors())
		{
			Floors.AddUnique(Door.FloorId);
		}
	}
	return Floors;
}

FName SUnchangedHud::GetDraftFloor() const
{
	const TArray<FName> Floors = GetNotebookFloors();
	if (Floors.Contains(DraftFloor))
	{
		return DraftFloor;
	}

	// default to the floor the player stands on
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (Delivery && PC)
	{
		for (const FName FloorId : Floors)
		{
			const FUnchangedFloorDefinition* Floor = Delivery->FindFloor(FloorId);
			if (Floor && Floor->FloorNumber == PC->GetCurrentFloorNumber())
			{
				return FloorId;
			}
		}
	}
	return Floors.Num() > 0 ? Floors[0] : NAME_None;
}

TSharedRef<SWidget> SUnchangedHud::MakeSlotChip(const FText& Name, TFunction<FText()> Value, TFunction<void()> OnCycle)
{
	const FSlateFontInfo NameFont = FCoreStyle::GetDefaultFontStyle("Regular", 12);
	const FSlateFontInfo ValueFont = FCoreStyle::GetDefaultFontStyle("Bold", 12);

	return SNew(SBorder)
		.BorderImage(&ChipBrush)
		.Padding(FMargin(10.0f, 5.0f))
		.OnMouseButtonDown_Lambda([OnCycle](const FGeometry&, const FPointerEvent&)
		{
			OnCycle();
			return FReply::Handled();
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock).Font(NameFont).ColorAndOpacity(Dim).Text(Name)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(6.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(ValueFont).ColorAndOpacity(Text).Text_Lambda(MoveTemp(Value))
			]
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeNotebook()
{
	const FSlateFontInfo BodyFont = FCoreStyle::GetDefaultFontStyle("Regular", 15);
	const FSlateFontInfo StrongFont = FCoreStyle::GetDefaultFontStyle("Bold", 15);
	const FText None = LOCTEXT("SlotNone", "—");

	auto SlotValue = [None](EUnchangedSlot Slot, const FText& Yes, const FText& No)
	{
		return Slot == EUnchangedSlot::Yes ? Yes : Slot == EUnchangedSlot::No ? No : None;
	};
	auto NextSlot = [](EUnchangedSlot Slot)
	{
		return Slot == EUnchangedSlot::Unspecified ? EUnchangedSlot::Yes : Slot == EUnchangedSlot::Yes ? EUnchangedSlot::No : EUnchangedSlot::Unspecified;
	};

	TSharedRef<SHorizontalBox> FloorRow = SNew(SHorizontalBox);
	for (const FName FloorId : GetNotebookFloors())
	{
		const FUnchangedFloorDefinition* Floor = GetDelivery() ? GetDelivery()->FindFloor(FloorId) : nullptr;
		const FText Label = FText::Format(LOCTEXT("FloorChip", "{0}층"), Floor ? Floor->FloorNumber : 0);
		auto IsActive = [this, FloorId]() { return GetDraftFloor() == FloorId; };

		FloorRow->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
		[
			SNew(SBorder)
			.BorderImage_Lambda([this, IsActive]() { return IsActive() ? &ActiveChipBrush : &ChipBrush; })
			.Padding(FMargin(12.0f, 5.0f))
			.OnMouseButtonDown_Lambda([this, FloorId](const FGeometry&, const FPointerEvent&)
			{
				if (DraftFloor != FloorId)
				{
					DraftFloor = FloorId;
					Draft.RoomLabels.Reset();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
				.ColorAndOpacity_Lambda([IsActive]() { return FSlateColor(IsActive() ? PaperInk : Text); })
				.Text(Label)
			]
		];
	}

	return SNew(SScrollBox)
		.Visibility(this, &SUnchangedHud::GetNotebookVisibility)
		+ SScrollBox::Slot()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(StrongFont).ColorAndOpacity(PaperInk).Text(LOCTEXT("NotebookNew", "새로 적기"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f)
			[
				FloorRow
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SAssignNew(HypothesisBox, SEditableTextBox)
				.Font(BodyFont)
				.HintText(LOCTEXT("NotebookHint", "알아낸 것 같은 것을 적는다"))
				.ClearKeyboardFocusOnCommit(true)
				.OnTextCommitted(this, &SUnchangedHud::OnHypothesisCommitted)
			]
			// right under the box so the player sees something happen after Enter
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).ColorAndOpacity(PaperInk).AutoWrapText(true)
				.Text_Lambda([this]()
				{
					if (!LlmStatus.IsEmpty())
					{
						return LlmStatus;
					}
					return GetManualSlotsVisibility() == EVisibility::Visible
						? LOCTEXT("NotebookSlotHint", "칸을 누를 때마다 바뀐다.  — 은 따지지 않는다는 뜻.  Enter나 '적는다'로 남긴다.")
						: LOCTEXT("NotebookEnterHint", "적고 Enter.");
				})
			]
			// manual slots: used when the local LLM is off or could not read the sentence
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				.Visibility(this, &SUnchangedHud::GetManualSlotsVisibility)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
				[
					MakeSlotChip(LOCTEXT("SlotRoom", "호실"),
						[this, None]() { return Draft.RoomLabels.Num() > 0 ? FText::FromString(Draft.RoomLabels[0] + TEXT("호")) : None; },
						[this]()
						{
							TArray<FString> Rooms;
							if (const UUnchangedDeliverySubsystem* Delivery = GetDelivery())
							{
								for (const FUnchangedDoorDefinition& Door : Delivery->GetDoors())
								{
									if (Door.FloorId == GetDraftFloor())
									{
										Rooms.Add(Door.RoomLabel);
									}
								}
							}
							const int32 Index = Draft.RoomLabels.Num() > 0 ? Rooms.IndexOfByKey(Draft.RoomLabels[0]) : INDEX_NONE;
							Draft.RoomLabels.Reset();
							if (Rooms.IsValidIndex(Index + 1))
							{
								Draft.RoomLabels.Add(Rooms[Index + 1]);
							}
						})
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
				[
					MakeSlotChip(LOCTEXT("SlotKnock", "노크"),
						[this, None]() { return Draft.KnockCount >= 0 ? FText::Format(LOCTEXT("SlotKnockN", "{0}회"), Draft.KnockCount) : None; },
						[this]() { Draft.KnockCount = Draft.KnockCount >= 4 ? -1 : Draft.KnockCount + 1; })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
				[
					MakeSlotChip(LOCTEXT("SlotLight", "불빛"),
						[this, SlotValue]() { return SlotValue(Draft.DoorLit, LOCTEXT("SlotLightYes", "있음"), LOCTEXT("SlotLightNo", "없음")); },
						[this, NextSlot]() { Draft.DoorLit = NextSlot(Draft.DoorLit); })
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					MakeSlotChip(LOCTEXT("SlotReply", "대답"),
						[this, None]()
						{
							switch (Draft.Reply)
							{
							case EUnchangedReplySlot::None: return LOCTEXT("SlotReplyNone", "없음");
							case EUnchangedReplySlot::Ongoing: return LOCTEXT("SlotReplyOngoing", "들리는 중");
							case EUnchangedReplySlot::Ended: return LOCTEXT("SlotReplyEnded", "그친 뒤");
							default: return None;
							}
						},
						[this]() { Draft.Reply = static_cast<EUnchangedReplySlot>((static_cast<uint8>(Draft.Reply) + 1) % 4); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				.Visibility(this, &SUnchangedHud::GetManualSlotsVisibility)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
				[
					MakeSlotChip(LOCTEXT("SlotWatched", "동료 시선"),
						[this, SlotValue]() { return SlotValue(Draft.WatchedByPartner, LOCTEXT("SlotWatchedYes", "봄"), LOCTEXT("SlotWatchedNo", "안 봄")); },
						[this, NextSlot]() { Draft.WatchedByPartner = NextSlot(Draft.WatchedByPartner); })
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
				[
					MakeSlotChip(LOCTEXT("SlotResult", "결과"),
						[this, None]()
						{
							return Draft.Predicted == EUnchangedOutcome::Delivered ? LOCTEXT("SlotResultSafe", "배송됨")
								: Draft.Predicted == EUnchangedOutcome::Harmed ? LOCTEXT("SlotResultHarm", "피해") : None;
						},
						[this]()
						{
							Draft.Predicted = Draft.Predicted == EUnchangedOutcome::Delivered ? EUnchangedOutcome::Harmed
								: Draft.Predicted == EUnchangedOutcome::Harmed ? EUnchangedOutcome::Unknown : EUnchangedOutcome::Delivered;
						})
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					MakeSlotChip(LOCTEXT("SlotClaim", "형태"),
						[this]()
						{
							return Draft.Claim == EUnchangedClaim::OnlySafeIf ? LOCTEXT("SlotClaimOnly", "~해야만") : LOCTEXT("SlotClaimIf", "~하면");
						},
						[this]()
						{
							Draft.Claim = Draft.Claim == EUnchangedClaim::OnlySafeIf ? EUnchangedClaim::ConditionLeadsTo : EUnchangedClaim::OnlySafeIf;
						})
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					MakeClickable(LOCTEXT("NotebookWrite", "적는다"), [this]() { WriteDraft(); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 22.0f, 0.0f, 8.0f)
			[
				SNew(STextBlock).Font(StrongFont).ColorAndOpacity(PaperInk).Text(LOCTEXT("NotebookList", "수첩"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 11)).ColorAndOpacity(PaperInk.CopyWithNewOpacity(0.6f))
				.Text(LOCTEXT("NotebookStrikeHint", "아닌 것 같으면 그 줄을 눌러 긋는다. 다시 누르면 지운다. 지운 자국은 남는다."))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SAssignNew(NotebookList, SVerticalBox)
			]
		];
}

void SUnchangedHud::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC || !NotebookList.IsValid())
	{
		return;
	}

	// every add or strike changes either the count or an entry's edit count
	const TArray<FUnchangedNotebookEntry> Entries = Delivery->GetNotebook(UUnchangedDeliverySubsystem::GetPlayerId(PC));
	uint32 Signature = GetTypeHash(Entries.Num());
	for (const FUnchangedNotebookEntry& E : Entries)
	{
		Signature = HashCombine(Signature, HashCombine(GetTypeHash(E.Number), GetTypeHash(E.StrikeEdits)));
	}

	if (Signature != NotebookSignature)
	{
		NotebookSignature = Signature;
		RebuildNotebookList();
	}
}

void SUnchangedHud::RebuildNotebookList()
{
	NotebookList->ClearChildren();

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return;
	}

	const TArray<FUnchangedNotebookEntry> Entries = Delivery->GetNotebook(UUnchangedDeliverySubsystem::GetPlayerId(PC));
	if (Entries.Num() == 0)
	{
		NotebookList->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)).ColorAndOpacity(PaperInk).Text(LOCTEXT("NotebookEmpty", "아직 적은 것이 없다."))
		];
		return;
	}

	// newest on top, like flipping to the last written page
	for (int32 i = Entries.Num() - 1; i >= 0; --i)
	{
		NotebookList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
		[
			MakeNotebookEntry(Entries[i])
		];
	}
}

TSharedRef<SWidget> SUnchangedHud::MakeNotebookEntry(const FUnchangedNotebookEntry& E)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const FUnchangedFloorDefinition* Floor = Delivery ? Delivery->FindFloor(E.Hypothesis.FloorId) : nullptr;
	const FString Summary = UnchangedReview::DescribeHypothesis(E.Hypothesis).ToString();
	const FString Title = E.Hypothesis.Text.IsEmpty() ? Summary : E.Hypothesis.Text;

	// handwriting doesn't sit straight: each entry leans and starts a little differently, always the same way for the same entry
	const uint32 Seed = GetTypeHash(E.Number * 7919);
	const float Lean = ((int32)(Seed % 13) - 6) * 0.12f;
	const float Indent = (float)(Seed % 5) * 3.0f;

	// a crossed-out entry fades; red pencil is used for the verdict scribble
	const FLinearColor Ink = E.bStruckOut ? PaperInk.CopyWithNewOpacity(0.5f) : PaperInk;
	const FLinearColor RedPencil = Srgb(150, 38, 30);

	const int32 Number = E.Number;
	const bool bStruck = E.bStruckOut;
	const TWeakObjectPtr<AUnchangedPlayerController> WeakPC = Controller;

	TSharedRef<SHorizontalBox> TitleRow = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).ColorAndOpacity(Ink).AutoWrapText(true)
			.StrikeBrush(bStruck ? &StrikeLineBrush : nullptr)
			.Text(FText::FromString(FString::Printf(TEXT("#%d  %s"), E.Number, *Title)))
		];

	if (bStruck)
	{
		TitleRow->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 18)).ColorAndOpacity(RedPencil)
			.RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(-8.0f))))
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			.Text(LOCTEXT("NotebookNo", "아니다"))
		];
	}

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			TitleRow
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(22.0f, 2.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).ColorAndOpacity(Ink.CopyWithNewOpacity(Ink.A * 0.75f)).AutoWrapText(true)
			.StrikeBrush(bStruck ? &StrikeLineBrush : nullptr)
			.Text(FText::FromString(FString::Printf(TEXT("%d층 · %s"), Floor ? Floor->FloorNumber : 0, *Summary)))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(22.0f, 2.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(Ink).AutoWrapText(true)
			.Text(E.Result.Explanation)
		];

	// a line that was drawn and then taken back still leaves its mark
	if (!bStruck && E.StrikeEdits > 0)
	{
		Body->AddSlot().AutoHeight().Padding(22.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Italic", 11)).ColorAndOpacity(PaperInk.CopyWithNewOpacity(0.45f))
			.Text(E.StrikeEdits > 2 ? LOCTEXT("NotebookErasedMany", "긋고 지운 자국이 여러 겹이다.") : LOCTEXT("NotebookErased", "그었던 줄을 지운 자국이 남아 있다."))
		];
	}
	else if (bStruck && E.StrikeEdits > 1)
	{
		Body->AddSlot().AutoHeight().Padding(22.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Italic", 11)).ColorAndOpacity(PaperInk.CopyWithNewOpacity(0.45f))
			.Text(LOCTEXT("NotebookRestruck", "지웠다가 다시 그었다."))
		];
	}

	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
		.Padding(FMargin(Indent, 0.0f, 0.0f, 0.0f))
		.RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Lean))))
		.RenderTransformPivot(FVector2D(0.0f, 0.5f))
		.Cursor(EMouseCursor::Hand)
		.OnMouseButtonDown_Lambda([WeakPC, Number, bStruck](const FGeometry&, const FPointerEvent&)
		{
			if (AUnchangedPlayerController* PC = WeakPC.Get())
			{
				PC->SetNotebookStruck(Number, !bStruck);
			}
			return FReply::Handled();
		})
		[
			Body
		];
}

EVisibility SUnchangedHud::GetManualSlotsVisibility() const
{
	return !UnchangedLlm::IsEnabled() || bLlmFailed ? EVisibility::Visible : EVisibility::Collapsed;
}

void SUnchangedHud::WriteDraft()
{
	const FString Sentence = HypothesisBox.IsValid() ? HypothesisBox->GetText().ToString().TrimStartAndEnd() : FString();
	WriteEntry(Sentence, GetDraftFloor(), Draft);
	FSlateApplication::Get().ClearKeyboardFocus(EFocusCause::Cleared);
}

void SUnchangedHud::WriteEntry(const FString& Sentence, FName FloorId, const FUnchangedHypothesis& Slots)
{
	AUnchangedPlayerController* PC = Controller.Get();
	if (!PC)
	{
		return;
	}

	FUnchangedHypothesis Hypothesis = Slots;
	Hypothesis.FloorId = FloorId;
	Hypothesis.Text = Sentence;
	PC->WriteHypothesis(Hypothesis);

	// fresh page for the next one; the floor stays
	Draft = FUnchangedHypothesis();
	Draft.Claim = EUnchangedClaim::ConditionLeadsTo;
	LlmStatus = FText::GetEmpty();
	bLlmFailed = false;
	++LlmRequestId;

	// keep anything the player started typing while the tablet was reading
	if (HypothesisBox.IsValid() && HypothesisBox->GetText().ToString().TrimStartAndEnd() == Sentence)
	{
		HypothesisBox->SetText(FText::GetEmpty());
	}
}

void SUnchangedHud::OnHypothesisCommitted(const FText& InText, ETextCommit::Type CommitType)
{
	if (CommitType != ETextCommit::OnEnter)
	{
		return;
	}

	const FString Sentence = InText.ToString().TrimStartAndEnd();
	if (GetManualSlotsVisibility() == EVisibility::Visible)
	{
		// picking by hand: Enter writes what the chips say
		WriteDraft();
	}
	else if (!Sentence.IsEmpty())
	{
		RequestSlotsFromLlm(Sentence);
	}
}

void SUnchangedHud::RequestSlotsFromLlm(const FString& Sentence)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const FName FloorId = GetDraftFloor();
	const FUnchangedFloorDefinition* Floor = Delivery ? Delivery->FindFloor(FloorId) : nullptr;
	if (!Floor)
	{
		return;
	}

	const int32 RequestId = ++LlmRequestId;
	LlmStatus = LOCTEXT("LlmReading", "태블릿이 문장을 읽고 있다…");

	// the HUD can be gone by the time the answer arrives (level restart)
	const TWeakPtr<SUnchangedHud> WeakThis = StaticCastSharedRef<SUnchangedHud>(AsShared());
	UnchangedLlm::FillSlots(Sentence, Floor->FloorNumber,
		[WeakThis, RequestId, Sentence, FloorId](bool bSuccess, const FUnchangedHypothesis& Slots, const FString& Error)
	{
		const TSharedPtr<SUnchangedHud> Hud = WeakThis.Pin();
		if (!Hud.IsValid() || Hud->LlmRequestId != RequestId)
		{
			return;
		}

		if (!bSuccess)
		{
			// the sentence stays in the box; the player picks the slots and writes it by hand
			UE_LOG(LogProjectUnchanged, Warning, TEXT("Notebook slot filling failed: %s"), *Error);
			Hud->bLlmFailed = true;
			Hud->LlmStatus = LOCTEXT("LlmFailed", "태블릿이 문장을 읽지 못했다. 칸을 직접 고르고 '적는다'.");
			return;
		}

		// written straight away; the entry's summary line shows how the tablet read it
		Hud->WriteEntry(Sentence, FloorId, Slots);
	});
}

FText SUnchangedHud::GetLocationText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return FText::FromString(FString::Printf(TEXT("FIELD OFFICE  /  %d일차  /  현재 위치 %d층"), GetDelivery() ? GetDelivery()->GetCurrentDay() : 1, PC ? PC->GetCurrentFloorNumber() : 1));
}

FText SUnchangedHud::GetObjectiveText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return FText::GetEmpty();
	}

	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	for (const FUnchangedDelivery& D : Delivery->GetDeliveries())
	{
		if (D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId)
		{
			return FText::FromString(RoomOf(Delivery, D) + TEXT(" 배송"));
		}
	}

	switch (Delivery->GetBookState())
	{
	case EUnchangedBookState::Placed: return LOCTEXT("ObjBook", "1층 · 회수품");
	case EUnchangedBookState::Collected: return LOCTEXT("ObjReturn", "1층 · 귀환");
	default: break;
	}

	if (Delivery->GetStage() == EUnchangedStage::DayDone)
	{
		return LOCTEXT("ObjLeave", "1층 · 퇴근");
	}
	if (Delivery->HasPendingCargo())
	{
		return LOCTEXT("ObjPickup", "1층 · 화물 수령");
	}
	if (!Delivery->GetMissingRecords().IsEmpty())
	{
		return LOCTEXT("ObjRecords", "2층 · 탐사 기록 회수");
	}
	return LOCTEXT("ObjWait", "업무 확인");
}

FText SUnchangedHud::GetNextStepText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return FText::GetEmpty();
	}

	switch (Delivery->GetBookState())
	{
	case EUnchangedBookState::Placed: return LOCTEXT("NextBook", "1층의 회수품을 지참하여 귀환");
	case EUnchangedBookState::Collected: return LOCTEXT("NextExit", "출구로 나가기");
	default: break;
	}

	if (Delivery->GetStage() == EUnchangedStage::DayDone)
	{
		return LOCTEXT("NextLeave", "오늘 업무 끝 · 현관으로 나가기");
	}

	TArray<FString> Parts;

	const int32 Carried = Delivery->CountCarried(UUnchangedDeliverySubsystem::GetPlayerId(PC));
	if (Carried > 0)
	{
		Parts.Add(FString::Printf(TEXT("화물 %d건 운반 중"), Carried));
	}
	else if (Delivery->HasPendingCargo())
	{
		Parts.Add(TEXT("관리실 카운터에서 화물 수령"));
	}

	int32 Found = 0, Total = 0;
	Delivery->GetRecoveryProgress(Found, Total);
	if (Total > 0)
	{
		Parts.Add(FString::Printf(TEXT("탐사 기록 %d/%d"), Found, Total));
	}

	return FText::FromString(FString::Join(Parts, TEXT("  ·  ")));
}

FText SUnchangedHud::GetFlowerCountText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return FText::FromString(FString::Printf(TEXT("생명 보존  /  %02d"), Delivery ? Delivery->GetFlowers() : 0));
}

FText SUnchangedHud::GetTargetNameText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	const AUnchangedInteractable* Focused = PC ? PC->GetFocused() : nullptr;
	return Focused ? Focused->GetDisplayName() : FText::GetEmpty();
}

FText SUnchangedHud::GetTargetActionText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	const AUnchangedInteractable* Focused = PC ? PC->GetFocused() : nullptr;
	return Focused ? Focused->GetPrompt(PC) : FText::GetEmpty();
}

FText SUnchangedHud::GetSpeakerText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	EUnchangedSpeaker Speaker;
	FText Message;
	return PC && PC->GetLatestMessage(Speaker, Message) ? FText::FromString(GetSpeakerLabel(Speaker)) : FText::GetEmpty();
}

FText SUnchangedHud::GetSubtitleText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	EUnchangedSpeaker Speaker;
	FText Message;
	return PC && PC->GetLatestMessage(Speaker, Message) ? Message : FText::GetEmpty();
}

FText SUnchangedHud::GetTabletTitleText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	switch (PC ? PC->GetTabletPage() : ETabletPage::Tasks)
	{
	case ETabletPage::Records: return LOCTEXT("TitleRecords", "태블릿 / 촬영 기록");
	case ETabletPage::Notebook: return LOCTEXT("TitleNotebook", "태블릿 / 수첩");
	case ETabletPage::Controls: return LOCTEXT("TitleControls", "태블릿 / 조작");
	default: return LOCTEXT("TitleTasks", "태블릿 / 업무");
	}
}

FText SUnchangedHud::GetTabletPageText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return FText::GetEmpty();
	}

	FString Out;
	switch (PC->GetTabletPage())
	{
	case ETabletPage::Tasks:
	{
		Out += FString::Printf(TEXT("%d일차 업무\n\n"), Delivery->GetCurrentDay());

		// only today's list; later days stay hidden and earlier days are done
		for (const FUnchangedDelivery& D : Delivery->GetDeliveries())
		{
			if (D.Day != Delivery->GetCurrentDay())
			{
				continue;
			}
			Out += FString::Printf(TEXT("%s   %s → %s   %s\n      %s\n\n"), *D.DeliveryId.ToString(), *D.CargoId.ToString(),
				*RoomOf(Delivery, D), StatusText(D.Status), *D.CargoDescription);
		}

		int32 Found = 0, Total = 0;
		Delivery->GetRecoveryProgress(Found, Total);
		if (Total > 0)
		{
			Out += FString::Printf(TEXT("탐사 기록 회수   %d / %d\n\n"), Found, Total);
		}

		Out += TEXT("알림 기록\n\n") + PC->GetMessageLog(60).ToString();
		break;
	}

	case ETabletPage::Records:
		for (const FUnchangedEvidence& E : Delivery->GetCapturedEvidence())
		{
			const TCHAR* Medium = E.Medium == EUnchangedEvidenceMedium::HandNote ? TEXT("탐사 기록")
				: E.Medium == EUnchangedEvidenceMedium::CompanyManual ? TEXT("회사 안내") : TEXT("게시문");
			Out += FString::Printf(TEXT("<%s>  [%s]  %s  ·  작성자 표기: %s  ·  %s\n\n"), *E.EvidenceId.ToString(), Medium,
				*E.FoundAt, *E.ClaimedAuthor, *E.ClaimedTime);
			// line breaks are kept exactly as captured
			Out += E.RawText + TEXT("\n\n────────────\n\n");
		}
		break;

	case ETabletPage::Notebook:
		// drawn by MakeNotebook
		break;

	case ETabletPage::Controls:
		Out = TEXT("이동          WASD\n")
			TEXT("시점          마우스\n")
			TEXT("시점 전환     V   (1인칭 → 뒤쪽 3인칭 → 정면 확인)\n")
			TEXT("달리기        Shift\n")
			TEXT("점프          Space\n\n")
			TEXT("확인 · 사용   E\n")
			TEXT("노크          R\n")
			TEXT("화물 두기     F\n\n")
			TEXT("카메라        C   (든 동안 좌클릭으로 촬영)\n")
			TEXT("문서와 메모는 읽기만 해서는 남지 않습니다. 촬영한 것만 태블릿에 저장됩니다.\n\n")
			TEXT("태블릿        Tab\n")
			TEXT("페이지        1  업무 · 2  촬영 기록 · 3  수첩 · 4  조작\n")
			TEXT("수첩          적는 칸을 누르면 글을 쓴다. Enter 또는 Esc로 마친다.\n")
			TEXT("메뉴          Esc  (에디터 실행 중에는 M)");
		break;
	}

	return FText::FromString(Out);
}

EVisibility SUnchangedHud::GetTargetVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	if (PC && PC->IsCameraRaised())
	{
		return EVisibility::Collapsed;
	}
	return GetTargetNameText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
}

EVisibility SUnchangedHud::GetSubtitleVisibility() const
{
	return GetPlayVisibility() == EVisibility::HitTestInvisible && !GetSubtitleText().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetTabletVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsTabletOpen() && GetPlayVisibility() == EVisibility::HitTestInvisible ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetMenuVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsMenuOpen() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetCornerVisibility() const
{
	// stays clickable so the cursor can reach it while a window is open
	return GetPlayVisibility() == EVisibility::HitTestInvisible ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetEndingVisibility() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	return Delivery && Delivery->GetStage() == EUnchangedStage::Exited ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetPlayVisibility() const
{
	return GetEndingVisibility() == EVisibility::Collapsed ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

FText SUnchangedHud::GetCameraInfoText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	const int32 Seconds = World ? FMath::FloorToInt32(World->GetTimeSeconds()) : 0;
	return FText::FromString(FString::Printf(TEXT("%02d:%02d:%02d\n사진 %d장"), Seconds / 3600, (Seconds / 60) % 60, Seconds % 60, Delivery ? Delivery->GetPhotoCount() : 0));
}

FText SUnchangedHud::GetFocusText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	const AUnchangedInteractable* Subject = PC ? PC->GetPhotoSubject() : nullptr;
	return Subject ? FText::Format(LOCTEXT("Focus", "초점 · {0}"), Subject->GetDisplayName()) : FText::GetEmpty();
}

float SUnchangedHud::GetFlashAlpha() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	if (!World)
	{
		return 0.0f;
	}
	const float Since = World->GetTimeSeconds() - PC->GetLastShutterTime();
	return FMath::Clamp(0.7f - Since * 3.0f, 0.0f, 0.7f);
}

EVisibility SUnchangedHud::GetCameraVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsCameraRaised() && GetPlayVisibility() == EVisibility::HitTestInvisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetDocumentVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsDocumentOpen() && GetPlayVisibility() == EVisibility::HitTestInvisible ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

FText SUnchangedHud::GetDocumentTitleText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	const FUnchangedEvidence* E = Delivery && PC ? Delivery->FindEvidence(PC->GetOpenDocumentId()) : nullptr;
	return E ? FText::FromString(FString::Printf(TEXT("%s  ·  작성자 표기: %s  ·  %s"), *E->FoundAt, *E->ClaimedAuthor, *E->ClaimedTime)) : FText::GetEmpty();
}

FText SUnchangedHud::GetDocumentBodyText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	const FUnchangedEvidence* E = Delivery && PC ? Delivery->FindEvidence(PC->GetOpenDocumentId()) : nullptr;
	return E ? FText::FromString(E->RawText) : FText::GetEmpty();
}

FText SUnchangedHud::GetDocumentFooterText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (Delivery && PC && Delivery->IsRecordCaptured(PC->GetOpenDocumentId()))
	{
		return LOCTEXT("DocSaved", "촬영본이 태블릿에 있습니다.");
	}
	return LOCTEXT("DocNotSaved", "읽기만 했습니다. 남기려면 닫고 C로 카메라를 들어 촬영하세요.");
}

#undef LOCTEXT_NAMESPACE
