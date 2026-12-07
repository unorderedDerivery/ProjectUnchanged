// ProjectUnchanged - Slate HUD

#include "UnchangedHud.h"
#include "UnchangedWaybill.h"
#include "FieldAgentAppearanceComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "UnchangedSave.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/IConsoleManager.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedDemoContent.h"
#include "UnchangedFloorMap.h"
#include "UnchangedFont.h"
#include "UnchangedCameraStatic.h"
#include "UnchangedLlm.h"
#include "UnchangedSettings.h"
#include "ProjectUnchanged.h"
#include "UnchangedPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericWindow.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"
#include "UnrealEngine.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Misc/Paths.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "Unchanged"

/** The lines of a memo pad, under the writing: one every Pitch from First down, across the whole width */
class SUnchangedRuledLines : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SUnchangedRuledLines) : _Pitch(24.0f), _First(20.0f), _Color(FLinearColor::Gray) {}
		SLATE_ARGUMENT(float, Pitch)
		SLATE_ARGUMENT(float, First)
		SLATE_ARGUMENT(FLinearColor, Color)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		Pitch = FMath::Max(4.0f, InArgs._Pitch);
		First = InArgs._First;
		Color = InArgs._Color;
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D::ZeroVector;
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		const FVector2f Size = AllottedGeometry.GetLocalSize();
		// two units thick: the sheet hangs at a slant, and a line one unit thick breaks up into dashes there
		for (float Y = First; Y < Size.Y - 1.0f; Y += Pitch)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(FVector2f(Size.X, 2.0f), FSlateLayoutTransform(FVector2f(0.0f, Y))),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color * InWidgetStyle.GetColorAndOpacityTint());
		}
		return LayerId;
	}

private:
	float Pitch = 24.0f;
	float First = 20.0f;
	FLinearColor Color;
};

namespace
{
	FLinearColor Srgb(uint8 R, uint8 G, uint8 B, uint8 A = 255)
	{
		return FLinearColor::FromSRGBColor(FColor(R, G, B, A));
	}

	// palette of the pad mock-up
	const FLinearColor Screen = Srgb(13, 16, 15);
	const FLinearColor Bezel = Srgb(8, 9, 9);
	const FLinearColor BezelEdge = Srgb(58, 63, 61);
	const FLinearColor Side = Srgb(24, 28, 27);
	const FLinearColor ListColumn = Srgb(16, 19, 18);
	const FLinearColor Card = Srgb(26, 31, 29);
	const FLinearColor Card2 = Srgb(36, 42, 40);
	const FLinearColor Sep = Srgb(44, 51, 48);
	const FLinearColor Text = Srgb(236, 234, 226);
	const FLinearColor Dim = Srgb(141, 150, 144);
	const FLinearColor Faint = Srgb(93, 102, 97);
	const FLinearColor Tint = Srgb(111, 199, 176);
	const FLinearColor TintInk = Srgb(6, 36, 29);
	const FLinearColor Red = Srgb(210, 70, 60);
	const FLinearColor Amber = Srgb(217, 164, 65);
	const FLinearColor Green = Srgb(47, 138, 116);
	const FLinearColor Grey = Srgb(143, 154, 143);
	const FLinearColor Paper = Srgb(240, 234, 216);
	const FLinearColor PaperInk = Srgb(39, 37, 30);
	const FLinearColor PaperDim = Srgb(92, 87, 67);
	const FLinearColor PaperChip = Srgb(226, 218, 194);
	const FLinearColor PaperLine = Srgb(207, 198, 168);
	// the printed rules of a memo pad: a grey with some blue in it, fainter than the writing
	const FLinearColor PaperRule = Srgb(178, 188, 198);

	/** In the reader a hand-written record's lines are this far apart, as a multiple of the letters' height */
	constexpr float RuledLineHeight = 1.7f;
	const FLinearColor RedPencil = Srgb(150, 38, 30);
	const FLinearColor PenInk = Srgb(29, 49, 88);

	// the cards of the closed HUD, which lie over the 3D view
	const FLinearColor Glass = Srgb(34, 40, 38, 204);
	const FLinearColor GlassThin = Srgb(34, 40, 38, 165);
	const FLinearColor GlassEdge = FLinearColor(1.0f, 1.0f, 1.0f, 0.12f);

	/** Rose, crimson lily, white lily, cream bloom, red bud — the five flowers of the vessel design */
	const FLinearColor FlowerColors[] = {
		Srgb(229, 140, 144), Srgb(214, 101, 112), Srgb(243, 233, 210), Srgb(230, 201, 156), Srgb(214, 145, 153)
	};

	// the mock-up draws the pad 900 wide on a 1280 screen; Slate lays the HUD out on a 1920 one
	constexpr float PadScale = 1.5f;

	constexpr float Px(float MockPx)
	{
		return MockPx * PadScale;
	}

	/** A font given in the mock-up's pixels: points are 72 to the layout's 96 */
	FSlateFontInfo PadFont(const FName Typeface, float MockPx)
	{
		return UnchangedFont::Get(Typeface, FMath::RoundToFloat(MockPx * PadScale * 0.75f));
	}

	const FSlateBrush* WhiteBrush()
	{
		return FCoreStyle::Get().GetBrush("WhiteBrush");
	}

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
		if (D.bLabelErased)
		{
			return FString::Printf(TEXT("%d층 · %s 화물"), Floor ? Floor->FloorNumber : 0, *D.LabelNote);
		}
		// floor 10: the waybill's number, and the one written over it in pen
		if (const FUnchangedDoorDefinition* Pen = D.CorrectedDoorId.IsNone() ? nullptr : Delivery->FindDoor(D.CorrectedDoorId))
		{
			return FString::Printf(TEXT("%d층 · %s호 (볼펜으로 %s호)"), Floor ? Floor->FloorNumber : 0, Door ? *Door->RoomLabel : TEXT("?"), *Pen->RoomLabel);
		}
		return FString::Printf(TEXT("%d층 · %s호"), Floor ? Floor->FloorNumber : 0, Door ? *Door->RoomLabel : TEXT("?"));
	}

	const TCHAR* MediumName(const FUnchangedEvidence& E)
	{
		return E.Medium == EUnchangedEvidenceMedium::HandNote ? TEXT("탐사 기록")
			: E.Medium == EUnchangedEvidenceMedium::TornPage ? TEXT("찢긴 종이")
			: E.Medium == EUnchangedEvidenceMedium::CompanyManual ? TEXT("회사 안내")
			: E.Medium == EUnchangedEvidenceMedium::Ledger ? TEXT("관리실 대장")
			: E.Medium == EUnchangedEvidenceMedium::FloorMap ? TEXT("대피 안내도") : TEXT("게시문");
	}
}

const FSlateBrush* SUnchangedHud::Box(const FLinearColor& Fill, const FVector4& Radii, const FLinearColor& Outline, float OutlineWidth) const
{
	const FString Key = FString::Printf(TEXT("%s|%s|%s|%.2f"), *Fill.ToString(), *Radii.ToString(), *Outline.ToString(), OutlineWidth);
	if (const TSharedPtr<FSlateBrush>* Known = BoxBrushes.Find(Key))
	{
		return Known->Get();
	}
	const TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateRoundedBoxBrush>(Fill, Radii, Outline, OutlineWidth);
	BoxBrushes.Add(Key, Brush);
	return Brush.Get();
}

const FSlateBrush* SUnchangedHud::Pill(const FLinearColor& Fill) const
{
	const FString Key = FString::Printf(TEXT("pill|%s"), *Fill.ToString());
	if (const TSharedPtr<FSlateBrush>* Known = BoxBrushes.Find(Key))
	{
		return Known->Get();
	}
	// no radius given: the ends are rounded to half the height, whatever the height turns out to be
	const TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateRoundedBoxBrush>(Fill);
	BoxBrushes.Add(Key, Brush);
	return Brush.Get();
}

void SUnchangedHud::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	Draft.Claim = EUnchangedClaim::ConditionLeadsTo;

	// text lines are skipped for a brush with no resource, so a colour brush draws nothing; the line takes the text colour
	StrikeLineBrush = *FCoreStyle::Get().GetBrush("GenericWhiteBox");
	WrongLineStyle = FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>("NormalText");
	WrongLineStyle.SetUnderlineBrush(StrikeLineBrush);
	FrameBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 2.0f, FLinearColor(1, 1, 1, 0.55f), 1.5f);
	FocusBrush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 2.0f, Tint, 2.5f);

	// the notebook's text box sits inside a rounded card, so it draws no box of its own
	ComposeStyle = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
	ComposeStyle.SetBackgroundImageNormal(FSlateNoResource());
	ComposeStyle.SetBackgroundImageHovered(FSlateNoResource());
	ComposeStyle.SetBackgroundImageFocused(FSlateNoResource());
	ComposeStyle.SetBackgroundImageReadOnly(FSlateNoResource());
	ComposeStyle.SetForegroundColor(Text);
	ComposeStyle.SetFocusedForegroundColor(Text);
	ComposeStyle.SetPadding(FMargin(Px(8.0f), Px(6.0f)));
	ComposeStyle.TextStyle.SetColorAndOpacity(Text);

	const FSlateFontInfo LabelFont = UnchangedFont::Get("Regular", 11);
	const FSlateFontInfo SmallFont = UnchangedFont::Get("Regular", 12);
	const FSlateFontInfo BodyFont = UnchangedFont::Get("Regular", 15);
	const FSlateFontInfo StrongFont = UnchangedFont::Get("Bold", 15);
	const FSlateFontInfo EndingFont = UnchangedFont::Get("Regular", 28);

	const FSlateBrush* WindowBrush = Box(Srgb(16, 20, 18, 245), 20.0f, GlassEdge, 1.0f);

	// a memo pad's rules in the reader: a line of writing and the room under it, and the rule right under the letters
	const float BodyHeight = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->GetMaxCharacterHeight(BodyFont);
	const float RuledPitch = BodyHeight * RuledLineHeight;
	const float RuledFirst = BodyHeight + 3.0f;

	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)

		// objective, top left
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(26.0f, 24.0f)
		[
			SNew(SBox)
			.MaxDesiredWidth(590.0f)
			// the viewfinder takes this corner while the camera is up
			.Visibility_Lambda([this]()
			{
				return GetCameraVisibility() == EVisibility::Collapsed ? GetPlayVisibility() : EVisibility::Collapsed;
			})
			[
				SNew(SBorder)
				.BorderImage(Box(GlassThin, 20.0f))
				.Padding(FMargin(18.0f, 10.0f, 20.0f, 12.0f))
				[
					// where, which day and how many boxes are in hand. What to do today and which room each box goes to are
					// the tablet's (the list and the waybills), so the job is read off the waybill, not off the screen
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(LabelFont).ColorAndOpacity(Dim)
						.Text(this, &SUnchangedHud::GetLocationText)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text)
						.Visibility_Lambda([this]() { return GetCarryingText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
						.Text(this, &SUnchangedHud::GetCarryingText)
					]
					// the tutorial (days 1 and 2): what to do now in bold, and how it is done under it. From day 3 the
					// delivery is the player's own to work out, and these lines are gone
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
					[
						SNew(SVerticalBox)
						.Visibility_Lambda([this]() { return GetTrainingStep().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Srgb(164, 212, 196))
							.Text(LOCTEXT("TrainingHead", "지금 할 일"))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock).Font(UnchangedFont::Get("Bold", 18)).ColorAndOpacity(Text).AutoWrapText(true)
							.Text(this, &SUnchangedHud::GetTrainingStep)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Srgb(201, 205, 200)).AutoWrapText(true)
							.Visibility_Lambda([this]() { return GetTrainingHow().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
							.Text(this, &SUnchangedHud::GetTrainingHow)
						]
					]
				]
			]
		]

		// the five flowers, top right
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(26.0f, 24.0f)
		[
			SNew(SBorder).BorderImage(Box(Srgb(40, 40, 36, 192), 5.0f)).Padding(FMargin(8.0f, 5.0f))
			.Visibility_Lambda([this]()
			{
				const auto* PC = Controller.Get();
				return PC && !PC->IsTabletOpen() && !PC->IsDocumentOpen() && !PC->IsMenuOpen()
					? GetPlayVisibility() : EVisibility::Collapsed;
			})
			[ MakeFlowers(22.0f) ]
		]

		// always-visible shortcuts, bottom right
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(26.0f, 24.0f)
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

		// crosshair: stays on the centre whether or not something is being looked at. Not in a bot's run, whose stills and
		// clips are for looking at the floor, not for aiming
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(6.0f)
			.HeightOverride(6.0f)
			.Visibility_Lambda([this]()
			{
				static const bool bBot = FCString::Strifind(FCommandLine::Get(), TEXT("UnchangedAutoPlay=")) != nullptr;
				return bBot ? EVisibility::Collapsed : GetPlayVisibility();
			})
			[
				SNew(SImage).Image(Box(FLinearColor(1.0f, 1.0f, 1.0f, 0.75f), 3.0f))
			]
		]

		// target card, a little under the crosshair
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(0.0f, 172.0f, 0.0f, 0.0f)
		[
			SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				return GetPlayVisibility() == EVisibility::Collapsed ? EVisibility::Collapsed : GetTargetVisibility();
			})
			.BorderImage(Box(Glass, 18.0f, GlassEdge, 1.0f))
			.Padding(FMargin(20.0f, 10.0f, 20.0f, 12.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text)
					.Text(this, &SUnchangedHud::GetTargetNameText)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 3.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Srgb(201, 205, 200))
					.Text(this, &SUnchangedHud::GetTargetActionText)
				]
			]
		]

		// the camera's picture noise, under the viewfinder's own marks
		+ SOverlay::Slot()
		[
			SNew(SBox)
			.Visibility(this, &SUnchangedHud::GetCameraVisibility)
			[
				SNew(SUnchangedCameraStatic).Controller(Controller)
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
						SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Tint).ShadowOffset(FVector2D(1, 1))
						.Text(this, &SUnchangedHud::GetFocusText)
					]
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom)
				[
					SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Text).ShadowOffset(FVector2D(1, 1))
					.Text_Lambda([this]()
					{
						const AUnchangedPlayerController* PC = Controller.Get();
						const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
						const FName Owed = PC && Delivery ? Delivery->GetFloor9PhotoOwed(UUnchangedDeliverySubsystem::GetPlayerId(PC)) : NAME_None;
						const AUnchangedDeliveryDoor* Door = PC ? Cast<AUnchangedDeliveryDoor>(PC->GetPhotoSubject()) : nullptr;
						return !Owed.IsNone() && (!Door || Door->DoorId != Owed)
							? LOCTEXT("CamDeliveryHint", "상자와 호수판을 화면 안에 담으세요  ·  C 카메라 내리기")
							: LOCTEXT("CamHint", "좌클릭 촬영  ·  C 카메라 내리기");
					})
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

		// Document reader: reading only, saving needs a photo. A record is read as what it is, a sheet of paper, the same
		// sheet the title is, but hung straight: a note or a notice has its pin, a torn page has none. What the screen
		// has to say about it (where
		// it was found, how to put it away) is under the sheet, not on it
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(640.0f)
			.Visibility(this, &SUnchangedHud::GetDocumentVisibility)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					// square to the screen: a record is there to be read, and a slant only made that harder
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SBorder)
						.BorderImage(Box(Paper, 2.0f))
						.Padding(FMargin(40.0f, 46.0f, 40.0f, 36.0f))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SUnchangedFloorMap)
								.Visibility_Lambda([this]() { return GetOpenMapFloor() > 0 ? EVisibility::Visible : EVisibility::Collapsed; })
								.FloorNumber_Lambda([this]() { return GetOpenMapFloor(); })
							]
							+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 10.0f)
							[
								SNew(SImage)
								.Visibility_Lambda([this]()
								{
									const AUnchangedPlayerController* PC = Controller.Get();
									return PC && GetEvidenceBrush(PC->GetOpenDocumentId()) ? EVisibility::Visible : EVisibility::Collapsed;
								})
								.Image_Lambda([this]() -> const FSlateBrush*
								{
									const AUnchangedPlayerController* PC = Controller.Get();
									const FSlateBrush* Brush = PC ? GetEvidenceBrush(PC->GetOpenDocumentId()) : nullptr;
									return Brush ? Brush : FCoreStyle::Get().GetBrush("NoBrush");
								})
							]
							// What a team wrote by hand is on the ruled paper of a memo pad: every line of writing sits on a
							// rule, and the rules run on under the last line to the foot of the sheet. What the office
							// printed, and the company's own papers, are on plain paper
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SOverlay)
								+ SOverlay::Slot()
								.Padding(-24.0f, 0.0f)
								[
									SNew(SUnchangedRuledLines)
									.Pitch(RuledPitch)
									.First(RuledFirst)
									.Color(PaperRule)
									.Visibility_Lambda([this]() { return IsDocumentRuled() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
								]
								+ SOverlay::Slot()
								.Padding(TAttribute<FMargin>::CreateLambda([this, RuledPitch]() { return FMargin(0.0f, 0.0f, 0.0f, IsDocumentRuled() ? RuledPitch : 0.0f); }))
								[
									SNew(STextBlock).Font(BodyFont).ColorAndOpacity(PaperInk).AutoWrapText(true)
									.LineHeightPercentage_Lambda([this]() { return IsDocumentRuled() ? RuledLineHeight : 1.0f; })
									.Text(this, &SUnchangedHud::GetDocumentBodyText)
								]
							]
						]
					]
					// the pin it hangs by
					+ SOverlay::Slot()
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Top)
					.Padding(0.0f, 14.0f, 0.0f, 0.0f)
					[
						SNew(SBox)
						.WidthOverride(16.0f)
						.HeightOverride(16.0f)
						.Visibility_Lambda([this]() { return IsDocumentPinned() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						[
							SNew(SBorder).BorderImage(Box(RedPencil, 8.0f))
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 18.0f, 0.0f, 0.0f)
				[
					SNew(SBorder)
					.BorderImage(Box(Glass, 12.0f, GlassEdge, 1.0f))
					.Padding(FMargin(16.0f, 10.0f))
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
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Tint)
							.Text(this, &SUnchangedHud::GetDocumentFooterText)
							.Visibility_Lambda([this]() { return GetDocumentFooterText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
						]
					]
				]
			]
		]

		// full tablet: a pad held up to the screen
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride_Lambda([this]()
			{
				const FVector2D Size = GetCachedGeometry().GetLocalSize();
				return IsEvidenceFullscreen() && Size.X > 32.0f ? float(Size.X - 32.0f) : Px(900.0f);
			})
			.HeightOverride_Lambda([this]()
			{
				const FVector2D Size = GetCachedGeometry().GetLocalSize();
				return IsEvidenceFullscreen() && Size.Y > 32.0f ? float(Size.Y - 32.0f) : Px(660.0f);
			})
			.Visibility(this, &SUnchangedHud::GetTabletVisibility)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBorder)
					.BorderImage_Lambda([this]() { return IsEvidenceFullscreen() ? Box(Screen, 0.0f) : Box(Bezel, Px(40.0f), BezelEdge, 2.0f); })
					.Padding_Lambda([this]() { return FMargin(IsEvidenceFullscreen() ? 0.0f : Px(15.0f)); })
					[
						SNew(SBorder)
						.BorderImage(Box(Screen, Px(26.0f)))
						.Padding(0.0f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight()
								[
									SNew(SBox).Visibility_Lambda([this]() { return IsEvidenceFullscreen() ? EVisibility::Collapsed : EVisibility::Visible; })
									[ MakeStatusBar() ]
								]
								+ SVerticalBox::Slot().FillHeight(1.0f)
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().AutoWidth()
									[
										SNew(SBox).Visibility_Lambda([this]() { return IsEvidenceFullscreen() ? EVisibility::Collapsed : EVisibility::Visible; })
										[ MakeSidebar() ]
									]
									+ SHorizontalBox::Slot().AutoWidth()
									[
										SNew(SBox).WidthOverride(1.0f)
										.Visibility_Lambda([this]() { return IsEvidenceFullscreen() ? EVisibility::Collapsed : EVisibility::Visible; })
										[
											SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 0.06f))
										]
									]
									+ SHorizontalBox::Slot().FillWidth(1.0f)
									[
										SNew(SOverlay)
										+ SOverlay::Slot()
										[
											MakeTasksPage()
										]
										+ SOverlay::Slot()
										[
											MakeMessagesPage()
										]
										+ SOverlay::Slot()
										[
											MakeNotebook()
										]
										+ SOverlay::Slot()
										[
											MakeEvidencePage()
										]
										+ SOverlay::Slot()
										[
											MakeEvidenceMapViewer()
										]
										+ SOverlay::Slot()
										[
											MakeRulebookPage()
										]
										+ SOverlay::Slot()
										[
											MakeControlsPage()
										]
									]
								]
							]
							// the bar a pad shows along the bottom edge
							+ SOverlay::Slot()
							.HAlign(HAlign_Center)
							.VAlign(VAlign_Bottom)
							.Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
							[
								SNew(SBox)
								.WidthOverride(Px(170.0f))
								.HeightOverride(Px(4.0f))
								.Visibility(EVisibility::HitTestInvisible)
								[
									SNew(SImage).Image(Pill(Text.CopyWithNewOpacity(0.42f)))
								]
							]
						]
					]
				]
				// front camera, in the bezel
				+ SOverlay::Slot()
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Top)
				.Padding(0.0f, Px(4.0f), 0.0f, 0.0f)
				[
					SNew(SBox)
					.WidthOverride(Px(6.0f))
					.HeightOverride(Px(6.0f))
					.Visibility(EVisibility::HitTestInvisible)
					[
						SNew(SImage).Image(Pill(Srgb(34, 44, 52)))
					]
				]
			]
		]

		// messages are drawn over the tablet: it fills most of the screen now, and what the game says while it is open
		// (a line was kept, a sentence could not be read) would otherwise be hidden behind it
		// a message comes down from the top like a notification, and stays there whatever is felt meanwhile at the foot
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(0.0f, 22.0f, 0.0f, 0.0f)
		[
			SNew(SBox)
			.WidthOverride(640.0f)
			.Visibility(this, &SUnchangedHud::GetBannerVisibility)
			[
				SNew(SBorder)
				.BorderImage(Box(Glass, 26.0f, GlassEdge, 1.0f))
				.Padding(FMargin(16.0f, 13.0f, 18.0f, 14.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 13.0f, 0.0f)
					[
						SNew(SBox)
						.WidthOverride(40.0f)
						.HeightOverride(40.0f)
						[
							SNew(SBorder)
							.BorderImage(Box(Srgb(63, 152, 131), 11.0f))
							.Padding(0.0f)
							.HAlign(HAlign_Center)
							.VAlign(VAlign_Center)
							[
								SNew(STextBlock).Font(StrongFont).ColorAndOpacity(FLinearColor::White)
								.Text_Lambda([this]() { return FText::FromString(GetSpeakerText().ToString().Left(1)); })
							]
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text)
							.Text(this, &SUnchangedHud::GetSpeakerText)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
						[
							SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Srgb(201, 205, 200))
							.AutoWrapText(true)
							.Text(this, &SUnchangedHud::GetSubtitleText)
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(12.0f, 2.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock).Font(LabelFont).ColorAndOpacity(Dim)
						.Text(LOCTEXT("BannerNow", "지금"))
					]
				]
			]
		]

		// What the player did and what it left on them was sent by nobody, so it carries no sender and no "now". It
		// keeps the place such lines always had: the wide box at the foot of the screen, the same width whether the line
		// is three words or three sentences, with room around the words
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(TAttribute<FMargin>::CreateLambda([this]()
		{
			return FMargin(0.0f, 0.0f, 0.0f, GetCameraVisibility() == EVisibility::Collapsed ? 70.0f : 130.0f);
		}))
		[
			SNew(SBox)
			.MinDesiredWidth(560.0f)
			.MaxDesiredWidth(720.0f)
			.Visibility(this, &SUnchangedHud::GetFeltVisibility)
			[
				SNew(SBorder)
				.BorderImage(Box(Glass, 20.0f, GlassEdge, 1.0f))
				.Padding(FMargin(28.0f, 16.0f, 28.0f, 18.0f))
				[
					SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Text)
					.Justification(ETextJustify::Center)
					.AutoWrapText(true)
					.Text(this, &SUnchangedHud::GetFeltText)
				]
			]
		]

		// title: the building behind it, dimmed and stopped. It takes every click that is not on a button
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.Visibility_Lambda([this]()
			{
				const AUnchangedPlayerController* PC = Controller.Get();
				return PC && PC->IsTitleOpen() ? EVisibility::Visible : EVisibility::Collapsed;
			})
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f))
		]

		// The title is one sheet pinned up, as the office pins its notices on every floor: the choices are its numbered
		// lines, and its last line is the one every board in the building ends on. Nothing on it says what the building is
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			MakeTitleSheet()
		]

		// the build's number, in a corner of the title
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(0.0f, 0.0f, 28.0f, 22.0f)
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Regular", 11)).ColorAndOpacity(Faint)
			.Visibility_Lambda([this]()
			{
				const AUnchangedPlayerController* PC = Controller.Get();
				return PC && PC->IsTitleOpen() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.Text_Lambda([]()
			{
				FString Number;
				if (GConfig)
				{
					GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Number, GGameIni);
				}
				return FText::FromString(Number.IsEmpty() ? Number : TEXT("v") + Number);
			})
		]

		// a question, in the place of the title or the menu while it is asked
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(420.0f)
			.Visibility(this, &SUnchangedHud::GetAskVisibility)
			[
				SNew(SBorder)
				.BorderImage(WindowBrush)
				.Padding(24.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 18.0f)
					[
						SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Text).AutoWrapText(true)
						.Text(this, &SUnchangedHud::GetAskText)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						SNew(SBox)
						.Visibility_Lambda([this]() { return Ask == EAsk::NewRun ? EVisibility::Visible : EVisibility::Collapsed; })
						[
							MakeMenuButton(LOCTEXT("AskDelete", "지운다"), [this]() { AnswerAsk(true); })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						SNew(SBox)
						.Visibility_Lambda([this]() { return Ask == EAsk::NewRun ? EVisibility::Collapsed : EVisibility::Visible; })
						[
							MakeMenuButton(LOCTEXT("AskLeave", "나간다"), [this]() { AnswerAsk(true); })
						]
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeMenuButton(LOCTEXT("AskNo", "그만둔다"), [this]() { AnswerAsk(false); })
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
				.BorderImage(WindowBrush)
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
						// here and not on the tablet: the menu is a step out of the game, and a hint should feel like one
						MakeMenuButton(LOCTEXT("MenuHints", "힌트"), [this]() { OpenHints(); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						MakeMenuButton(LOCTEXT("MenuControls", "조작 안내"),
							[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->OpenControlsFromMenu(); } })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						// sound, brightness, the mouse, the window, captions (once a button of their own here) and the notebook's model
						MakeMenuButton(LOCTEXT("MenuSettings", "설정"), [this]() { OpenSettings(); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
					[
						// The first day again is the title's "새로 하기", not a button here: with a save, one slip
						// here would cost every day
						MakeMenuButton(LOCTEXT("MenuToTitle", "타이틀로"), [this]() { LeaveRun(EAsk::ToTitle); })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeMenuButton(LOCTEXT("MenuQuit", "게임 종료"), [this]() { LeaveRun(EAsk::Quit); })
					]
				]
			]
		]

		// hint window, in the menu's place while it is up
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(620.0f)
			.Visibility(this, &SUnchangedHud::GetHintVisibility)
			[
				SNew(SBorder)
				.BorderImage(WindowBrush)
				.Padding(24.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
					[
						SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text)
						.Text_Lambda([this]()
						{
							const AUnchangedPlayerController* PC = Controller.Get();
							const int32 Number = PC ? PC->GetCurrentFloorNumber() : 1;
							return Number == 1 ? LOCTEXT("HintTitleLobby", "힌트  ·  1층·엘리베이터·계단") : FText::Format(LOCTEXT("HintTitle", "힌트  ·  {0}층"), Number);
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SAssignNew(HintBody, SVerticalBox)
					]
				]
			]
		]

		// settings screen, in the menu's place while it is up
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(700.0f)
			.Visibility(this, &SUnchangedHud::GetSettingsVisibility)
			[
				SNew(SBorder)
				.BorderImage(WindowBrush)
				.Padding(24.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
					[
						SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text).Text(LOCTEXT("SettingsTitle", "설정"))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SAssignNew(SettingsBody, SVerticalBox)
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
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(EndingFont).ColorAndOpacity(Text)
					.Justification(ETextJustify::Center)
					// The player walked out, and is filed with the sentence every team before was filed with; then the next
					// cargo has a sender. Nothing says what either line means
					.Text_Lambda([this]()
					{
						// day 14's door-open button: filed as complete, with two who came back. Who the second was is not said
						const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
						// the last day's ledger: the team's line struck before the front door. The record ends at the team
						// before, and the pickup has no team to go to
						if (Delivery && !Delivery->HasLeftTogether() && Delivery->IsLedgerLineStruck(0))
						{
							return FText::Format(LOCTEXT("EpilogueStruckMine", "회사 기록: 마지막 기록  탐사 {0}조  ·  귀환 처리함\n회수 의뢰: 받는 조 없음  ·  종료"), FText::AsNumber(UnchangedTeams::PlayerTeam - 1));
						}
						return Delivery && Delivery->HasLeftTogether()
							? FText::Format(LOCTEXT("EpilogueTogether", "회사 기록: 탐사 {0}조  ·  회수 완료  ·  귀환 대원 2\n배정 화물 없음"), FText::AsNumber(UnchangedTeams::PlayerTeam))
							// one who got to floor 10 is told one more thing about the sheet by its board, and only that
							: Delivery && Delivery->GetCurrentDay() >= 16
							? FText::Format(LOCTEXT("EpilogueFiledTen", "회사 기록: 탐사 {0}조  ·  귀환 처리함\n배정 화물 1건  ·  보내는 이: 탐사 {0}조\n10층 배포본: 발송 내역 없음"), FText::AsNumber(UnchangedTeams::PlayerTeam))
							: FText::Format(LOCTEXT("EpilogueFiled", "회사 기록: 탐사 {0}조  ·  귀환 처리함\n배정 화물 1건  ·  보내는 이: 탐사 {0}조"), FText::AsNumber(UnchangedTeams::PlayerTeam));
					})
				]
				// what was taken from the hint window, as a count and nothing more: no score, no grade
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 56.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Dim)
					.Justification(ETextJustify::Center)
					.Text(this, &SUnchangedHud::GetEndingHintText)
				]
			]
		]
	];
}

// --- the pad's frame -----------------------------------------------------------

TSharedRef<SWidget> SUnchangedHud::MakeStatusBar()
{
	const FSlateFontInfo ClockFont = PadFont("Bold", 12.5f);
	const FSlateFontInfo PlaceFont = PadFont("Regular", 12.5f);
	const FSlateFontInfo SmallFont = PadFont("Regular", 11.5f);

	// the battery is drawn from boxes: an outline, what is left in it, and the nub at the end
	const float CellWidth = Px(19.0f);
	const TSharedRef<SWidget> Battery = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(CellWidth + Px(4.0f))
			.HeightOverride(Px(12.0f))
			[
				SNew(SBorder)
				.BorderImage(Box(FLinearColor::Transparent, Px(3.5f), Dim, 1.5f))
				.Padding(Px(2.0f))
				.HAlign(HAlign_Left)
				[
					SNew(SBox)
					.WidthOverride_Lambda([this, CellWidth]() { return FOptionalSize(CellWidth * GetBatteryFraction()); })
					[
						SNew(SImage).Image(Box(Text, Px(2.0f)))
					]
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(1.0f), 0.0f, 0.0f, 0.0f)
		[
			SNew(SBox)
			.WidthOverride(Px(2.0f))
			.HeightOverride(Px(4.5f))
			[
				SNew(SImage).Image(Pill(Dim))
			]
		];

	return SNew(SBox)
		.HeightOverride(Px(28.0f))
		.Visibility(EVisibility::HitTestInvisible)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(22.0f), Px(3.0f), 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(ClockFont).ColorAndOpacity(Text)
				.Text(this, &SUnchangedHud::GetStatusClockText)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(8.0f), Px(3.0f), 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(PlaceFont).ColorAndOpacity(Dim)
				.Text(this, &SUnchangedHud::GetStatusPlaceText)
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(SSpacer)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, Px(3.0f), Px(10.0f), 0.0f)
			[
				SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim)
				.Text_Lambda([this]()
				{
					const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
					const AUnchangedPlayerController* PC = Controller.Get();
					return Delivery && PC && Delivery->IsOffline(UUnchangedDeliverySubsystem::GetPlayerId(PC))
						? LOCTEXT("StatusNoService", "서비스 없음") : LOCTEXT("StatusService", "업무망");
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, Px(3.0f), Px(6.0f), 0.0f)
			[
				SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Text)
				.Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(GetBatteryFraction() * 100.0f))); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, Px(3.0f), Px(22.0f), 0.0f)
			[
				Battery
			]
		];
}

FText SUnchangedHud::GetStatusClockText() const
{
	// the viewfinder's clock, so a photo's time and the pad's agree
	const AUnchangedPlayerController* PC = Controller.Get();
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	const int32 Seconds = World ? FMath::FloorToInt32(World->GetTimeSeconds()) : 0;
	return FText::FromString(FString::Printf(TEXT("%02d:%02d:%02d"), Seconds / 3600, (Seconds / 60) % 60, Seconds % 60));
}

FText SUnchangedHud::GetStatusPlaceText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	return FText::FromString(FString::Printf(TEXT("%d일차 · %d층"), Delivery ? Delivery->GetCurrentDay() : 1, PC ? PC->GetCurrentFloorNumber() : 1));
}

float SUnchangedHud::GetBatteryFraction() const
{
	// decoration only: a little lower each day, never while a day is being played, so it does not read as a timer
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const int32 Day = Delivery ? Delivery->GetCurrentDay() : 1;
	return FMath::Clamp(0.97f - 0.03f * static_cast<float>(Day - 1), 0.2f, 1.0f);
}

TSharedRef<SWidget> SUnchangedHud::MakeKeyCap(const FText& Key)
{
	return SNew(SBorder)
		.BorderImage(Box(FLinearColor::Transparent, Px(5.0f), Sep, 1.0f))
		.Padding(FMargin(Px(5.0f), 0.0f))
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock).Font(PadFont("Bold", 10.5f)).ColorAndOpacity(Faint).Text(Key)
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeSidebar()
{
	const TWeakObjectPtr<AUnchangedPlayerController> WeakPC = Controller;

	// folded, the menu is as wide as its icons: records read side by side take the room
	const auto WhenUnfolded = [this](EVisibility Folded)
	{
		return TAttribute<EVisibility>::CreateLambda([this, Folded]() { return IsMenuFolded() ? Folded : EVisibility::Visible; });
	};

	return SNew(SBox)
		.WidthOverride_Lambda([this]() { return FOptionalSize(Px(IsMenuFolded() ? 76.0f : 190.0f)); })
		[
			SNew(SBorder)
			// only the corner that meets the screen's own is rounded
			.BorderImage(Box(Side, FVector4(0.0f, 0.0f, 0.0f, Px(26.0f)), FLinearColor::Transparent, 0.0f))
			.Padding(FMargin(Px(10.0f), Px(8.0f), Px(10.0f), Px(18.0f)))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(Px(9.0f), Px(6.0f), Px(9.0f), Px(12.0f))
				[
					// hidden rather than gone, so the tabs under it stay where they were
					SNew(STextBlock).Font(PadFont("Bold", 21.0f)).ColorAndOpacity(Text)
					.Visibility(WhenUnfolded(EVisibility::Hidden))
					.Text(LOCTEXT("PadTitle", "현장 태블릿"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(2.0f))
				[
					MakeTabletTab(ETabletPage::Tasks, LOCTEXT("PageTasksName", "업무"), LOCTEXT("PageTasksKey", "1"), LOCTEXT("PageTasksGlyph", "업"), Srgb(63, 152, 131), FLinearColor::White)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(2.0f))
				[
					MakeTabletTab(ETabletPage::Messages, LOCTEXT("PageMessagesName", "메시지"), LOCTEXT("PageMessagesKey", "2"), LOCTEXT("PageMessagesGlyph", "메"), Srgb(74, 113, 131), FLinearColor::White)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(2.0f))
				[
					MakeTabletTab(ETabletPage::Records, LOCTEXT("PageRecordsName", "증거"), LOCTEXT("PageRecordsKey", "3"), LOCTEXT("PageRecordsGlyph", "증"), Srgb(205, 154, 61), FLinearColor::White)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(2.0f))
				[
					MakeTabletTab(ETabletPage::Notebook, LOCTEXT("PageNotebookName", "추론"), LOCTEXT("PageNotebookKey", "4"), LOCTEXT("PageNotebookGlyph", "추"), Srgb(218, 193, 101), Srgb(58, 49, 16))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(2.0f))
				[
					MakeTabletTab(ETabletPage::Rulebook, LOCTEXT("PageRulebookName", "규칙집"), LOCTEXT("PageRulebookKey", "5"), LOCTEXT("PageRulebookGlyph", "규"), Srgb(192, 78, 69), FLinearColor::White)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeTabletTab(ETabletPage::Controls, LOCTEXT("PageControlsName", "조작"), LOCTEXT("PageControlsKey", "6"), LOCTEXT("PageControlsGlyph", "조"), Srgb(114, 122, 119), FLinearColor::White)
				]
				+ SVerticalBox::Slot().FillHeight(1.0f)
				[
					SNew(SSpacer)
				]
				// the flowers stay in sight on every page, except while the menu is folded
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(Box(FLinearColor(1.0f, 1.0f, 1.0f, 0.05f), Px(14.0f)))
					.Padding(FMargin(Px(12.0f), Px(10.0f)))
					.Visibility(WhenUnfolded(EVisibility::Collapsed))
					[
						// The actual flowers are the life display; no second counter or caption.
						SNew(SBox).HeightOverride_Lambda([this](){return FOptionalSize(Px(166));})
						[SNew(SImage).Image_Lambda([this](){return GetFlowerPreviewBrush();})]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(Px(4.0f), Px(10.0f), Px(4.0f), 0.0f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
					.Padding(0.0f)
					.Cursor(EMouseCursor::Hand)
					.OnMouseButtonDown_Lambda([WeakPC](const FGeometry&, const FPointerEvent&)
					{
						if (AUnchangedPlayerController* PC = WeakPC.Get())
						{
							PC->SetTabletOpen(false);
						}
						return FReply::Handled();
					})
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Font(PadFont("Regular", 12.0f)).ColorAndOpacity(Dim)
							.Visibility(WhenUnfolded(EVisibility::Collapsed))
							.Text(LOCTEXT("PadClose", "태블릿 닫기"))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							MakeKeyCap(LOCTEXT("PadCloseKey", "Tab"))
						]
					]
				]
			]
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeFlowers(float Size)
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);

	static const FSlateDynamicImageBrush Bloom(FName(FPaths::ProjectContentDir() / TEXT("Unchanged/HudIcons/FlowerLive.png")), FVector2D(22.0f));
	static const FSlateDynamicImageBrush Calyx(FName(FPaths::ProjectContentDir() / TEXT("Unchanged/HudIcons/FlowerSpent.png")), FVector2D(22.0f));
	for (int32 i = 0; i < UUnchangedDeliverySubsystem::MaxFlowers; ++i)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(i ? 2.0f : 0.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(SBox).WidthOverride(Size).HeightOverride(Size)
			[
				SNew(SImage)
				.Image_Lambda([this, i]()
				{
					const auto* D = GetDelivery();
					return D && i < D->GetFlowers() ? &Bloom : &Calyx;
				})
				.ColorAndOpacity_Lambda([this, i]()
				{
					const auto* D = GetDelivery();
					return FSlateColor(D && i < D->GetFlowers() ? FlowerColors[i] : Srgb(164, 166, 158));
				})
			]
		];
	}
	return Row;
}

TSharedRef<SWidget> SUnchangedHud::MakeTabletTab(ETabletPage Page, const FText& Name, const FText& Key, const FText& Glyph, const FLinearColor& IconColor, const FLinearColor& GlyphColor)
{
	auto IsActive = [this, Page]()
	{
		const AUnchangedPlayerController* PC = Controller.Get();
		return PC && PC->GetTabletPage() == Page;
	};
	const FSlateBrush* On = Box(Tint.CopyWithNewOpacity(0.2f), Px(10.0f));
	const FSlateBrush* Off = Box(FLinearColor::Transparent, Px(10.0f));

	return SNew(SBorder)
		.BorderImage_Lambda([IsActive, On, Off]() { return IsActive() ? On : Off; })
		.Padding(FMargin(Px(9.0f), Px(7.0f)))
		.Cursor(EMouseCursor::Hand)
		.OnMouseButtonDown_Lambda([this, Page](const FGeometry&, const FPointerEvent&)
		{
			if (AUnchangedPlayerController* PC = Controller.Get())
			{
				PC->ShowPage(Page);
			}
			return FReply::Handled();
		})
		[
			SNew(SHorizontalBox)
			// a coloured square with one letter stands in for the icon until there is art
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(Px(26.0f))
				.HeightOverride(Px(26.0f))
				[
					SNew(SBorder)
					.BorderImage(Box(IconColor, Px(7.0f)))
					.Padding(0.0f)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock).Font(PadFont("Bold", 12.0f)).ColorAndOpacity(GlyphColor).Text(Glyph)
					]
				]
			]
			// the name and the key go when the menu is folded; the square is enough to find the page by
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(Px(10.0f), 0.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock)
				.Font(PadFont("Regular", 15.0f))
				.ColorAndOpacity_Lambda([IsActive]() { return FSlateColor(IsActive() ? Tint : Text); })
				.Visibility_Lambda([this]() { return IsMenuFolded() ? EVisibility::Collapsed : EVisibility::Visible; })
				.Text_Lambda([this, Page, Name]()
				{
					const auto* PC = Controller.Get();
					if (Page == ETabletPage::Messages && PC && PC->GetUnreadCount() > 0)
						return FText::Format(LOCTEXT("MessageMenuUnread", "{0}  {1}"), Name, FText::AsNumber(PC->GetUnreadCount()));
					return Name;
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox)
				.Visibility_Lambda([this]() { return IsMenuFolded() ? EVisibility::Collapsed : EVisibility::Visible; })
				[
					MakeKeyCap(Key)
				]
			]
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeClickable(const FText& Label, TFunction<void()> OnClick, EPillTone Tone)
{
	const FLinearColor Fill = Tone == EPillTone::Paper ? PaperChip : Tone == EPillTone::Tint ? Tint : Card2;
	const FLinearColor Ink = Tone == EPillTone::Paper ? PaperDim : Tone == EPillTone::Tint ? TintInk : Text;

	return SNew(SBorder)
		.BorderImage(Pill(Fill))
		.Padding(FMargin(12.0f, 4.0f))
		.Cursor(EMouseCursor::Hand)
		.OnMouseButtonDown_Lambda([OnClick](const FGeometry&, const FPointerEvent&)
		{
			OnClick();
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Bold", 12)).ColorAndOpacity(Ink).Text(Label)
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeTitleLine(int32 Order, const FText& Label, TFunction<void()> OnClick, TAttribute<FText> Under)
{
	// One line of the sheet: its number, what it does, and under that, where there is something to say, a smaller line.
	// Each is a line of its own and never wraps: the sheet is cut wide enough for the longest of them
	TSharedRef<SBorder> Line = SNew(SBorder)
		.Padding(FMargin(10.0f, 10.0f, 10.0f, 9.0f))
		.OnMouseButtonDown_Lambda([OnClick](const FGeometry&, const FPointerEvent&)
		{
			OnClick();
			return FReply::Handled();
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox)
					.WidthOverride(32.0f)
					[
						SNew(STextBlock).Font(UnchangedFont::Get("Bold", 17)).ColorAndOpacity(PaperInk)
						.Text_Lambda([this, Order]()
						{
							// "이어 하기" is the first line when it is there, and the others count on from it
							const AUnchangedPlayerController* PC = Controller.Get();
							const bool bContinue = PC && PC->GetTitleSave().Found == UnchangedSave::EFound::Ready;
							return FText::FromString(FString::Printf(TEXT("%d."), Order == 0 ? 1 : Order + (bContinue ? 1 : 0)));
						})
					]
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(STextBlock).Font(UnchangedFont::Get("Bold", 17)).ColorAndOpacity(PaperInk).Text(Label)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(32.0f, 5.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(UnchangedFont::Get("Regular", 13)).ColorAndOpacity(PaperDim)
				.Text(Under)
				.Visibility_Lambda([Under]() { return Under.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			]
		];

	// the line under the pointer is a shade darker, like a finger laid on it
	const FSlateBrush* Rest = FCoreStyle::Get().GetBrush("NoBrush");
	const FSlateBrush* Hover = Box(PaperChip, 3.0f);
	TWeakPtr<SBorder> Weak = Line;
	Line->SetBorderImage(TAttribute<const FSlateBrush*>::CreateLambda([Weak, Rest, Hover]()
	{
		const TSharedPtr<SBorder> Pinned = Weak.Pin();
		return Pinned.IsValid() && Pinned->IsHovered() ? Hover : Rest;
	}));
	return Line;
}

// how far the title's sheet hangs off straight, in degrees: 0 is square to the screen, with clean rules and edges
static TAutoConsoleVariable<float> CVarTitleTilt(TEXT("Unchanged.TitleTilt"), -0.7f, TEXT("Degrees the title's sheet is turned; 0 = straight"));

TSharedRef<SWidget> SUnchangedHud::MakeTitleSheet()
{
	const auto Rule = []()
	{
		// two units thick: the sheet hangs at a slant, and a line one unit thick breaks up into dashes there
		return SNew(SBox)
			.HeightOverride(2.0f)
			[
				SNew(SBorder).BorderImage(WhiteBrush()).BorderBackgroundColor(PaperLine)
			];
	};
	const auto HasContinue = [this]()
	{
		const AUnchangedPlayerController* PC = Controller.Get();
		return PC && PC->GetTitleSave().Found == UnchangedSave::EFound::Ready;
	};

	return SNew(SBox)
		.WidthOverride(480.0f)
		.Visibility(this, &SUnchangedHud::GetTitleVisibility)
		// hung by hand: not quite straight
		.RenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([]()
		{
			static const IConsoleVariable* Tilt = IConsoleManager::Get().FindConsoleVariable(TEXT("Unchanged.TitleTilt"));
			return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Tilt ? Tilt->GetFloat() : -0.7f))));
		}))
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SBorder)
				.BorderImage(Box(Paper, 2.0f))
				.Padding(FMargin(38.0f, 46.0f, 38.0f, 36.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(10.0f, 0.0f, 0.0f, 16.0f)
					[
						SNew(STextBlock).Font(UnchangedFont::Get("Bold", 15)).ColorAndOpacity(PaperInk)
						.Text(LOCTEXT("TitleHead", "[근무 안내]"))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Rule()
					]

					// not there at all without a day to go on from: never greyed out. The day stands under it, on a line of its own
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SVerticalBox)
						.Visibility_Lambda([HasContinue]() { return HasContinue() ? EVisibility::Visible : EVisibility::Collapsed; })
						+ SVerticalBox::Slot().AutoHeight()
						[
							MakeTitleLine(0, LOCTEXT("TitleContinue", "이어 하기"),
								[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->ContinueFromTitle(); } },
								TAttribute<FText>::CreateLambda([this]()
								{
									const AUnchangedPlayerController* PC = Controller.Get();
									return FText::Format(LOCTEXT("TitleDay", "탐사 {0}조  ·  {1}일차"), FText::AsNumber(UnchangedTeams::PlayerTeam), FText::AsNumber(PC ? PC->GetTitleSave().Day : 1));
								}))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							Rule()
						]
					]

					// a run carried out to its end is filed with the sentence every team before it was filed with; a file
					// that cannot be read is said to be so. Neither can be pressed
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SVerticalBox)
						.Visibility_Lambda([this]()
						{
							const AUnchangedPlayerController* PC = Controller.Get();
							const UnchangedSave::EFound Found = PC ? PC->GetTitleSave().Found : UnchangedSave::EFound::None;
							return Found == UnchangedSave::EFound::Finished || Found == UnchangedSave::EFound::Unreadable ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
						})
						+ SVerticalBox::Slot().AutoHeight().Padding(10.0f, 12.0f, 10.0f, 11.0f)
						[
							SNew(STextBlock).Font(UnchangedFont::Get("Regular", 14)).ColorAndOpacity(PaperDim)
							.Text_Lambda([this]()
							{
								const AUnchangedPlayerController* PC = Controller.Get();
								return PC && PC->GetTitleSave().Found == UnchangedSave::EFound::Unreadable
									? LOCTEXT("TitleUnreadable", "근무 기록을 읽을 수 없습니다.")
									: FText::Format(LOCTEXT("TitleFiled", "탐사 {0}조  ·  귀환 처리함"), FText::AsNumber(UnchangedTeams::PlayerTeam));
							})
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							Rule()
						]
					]

					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeTitleLine(1, LOCTEXT("TitleNew", "새로 하기"), [this]()
						{
							AUnchangedPlayerController* PC = Controller.Get();
							if (!PC)
							{
								return;
							}
							// asked only when there is a file that goes with it
							const UnchangedSave::EFound Found = PC->GetTitleSave().Found;
							if (Found == UnchangedSave::EFound::None || Found == UnchangedSave::EFound::Unreadable)
							{
								PC->NewRunFromTitle();
							}
							else
							{
								Ask = EAsk::NewRun;
							}
						}, FText::GetEmpty())
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Rule()
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeTitleLine(2, LOCTEXT("TitleSettings", "설정"), [this]() { OpenSettings(); }, FText::GetEmpty())
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Rule()
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeTitleLine(3, LOCTEXT("TitleQuit", "끝내기"),
							[this]() { if (AUnchangedPlayerController* PC = Controller.Get()) { PC->QuitFromMenu(); } }, FText::GetEmpty())
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Rule()
					]

					// the line every board in the building ends on
					+ SVerticalBox::Slot().AutoHeight().Padding(10.0f, 28.0f, 0.0f, 0.0f)
					[
						SNew(STextBlock).Font(UnchangedFont::Get("Bold", 17)).ColorAndOpacity(PaperInk)
						.Text(LOCTEXT("TitleName", "수칙은 변경되지 않았습니다."))
					]
				]
			]
			// the pin it hangs by
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Top)
			.Padding(0.0f, 14.0f, 0.0f, 0.0f)
			[
				SNew(SBox)
				.WidthOverride(16.0f)
				.HeightOverride(16.0f)
				[
					SNew(SBorder).BorderImage(Box(RedPencil, 8.0f))
				]
			]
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
			SNew(STextBlock).Font(UnchangedFont::Get("Regular", 15)).Text(Label)
			.ColorAndOpacity(Text)
		];

	// highlight on hover like a mobile list button
	const FSlateBrush* Rest = Box(Card, 12.0f);
	const FSlateBrush* Hover = Box(Card2, 12.0f, Tint, 1.0f);
	TWeakPtr<SBorder> Weak = Button;
	Button->SetBorderImage(TAttribute<const FSlateBrush*>::CreateLambda([Weak, Rest, Hover]()
	{
		const TSharedPtr<SBorder> Pinned = Weak.Pin();
		return Pinned.IsValid() && Pinned->IsHovered() ? Hover : Rest;
	}));
	return Button;
}

TSharedRef<SWidget> SUnchangedHud::MakeCornerButton(const FText& Label, const FText& Key, bool bShowUnread, TFunction<void()> OnClick)
{
	const FSlateFontInfo LabelFont = UnchangedFont::Get("Regular", 13);
	const FSlateFontInfo KeyFont = UnchangedFont::Get("Bold", 11);
	const FSlateFontInfo BadgeFont = UnchangedFont::Get("Bold", 10);

	return SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(Pill(GlassThin))
			.Padding(FMargin(9.0f, 8.0f, 16.0f, 8.0f))
			.OnMouseButtonDown_Lambda([OnClick](const FGeometry&, const FPointerEvent&)
			{
				OnClick();
				return FReply::Handled();
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(Box(FLinearColor(1.0f, 1.0f, 1.0f, 0.14f), 6.0f))
					.Padding(FMargin(7.0f, 1.0f))
					[
						SNew(STextBlock).Font(KeyFont).ColorAndOpacity(FLinearColor::White).Text(Key)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock).Font(LabelFont).ColorAndOpacity(Text).Text(Label)
				]
			]
		]
		// unread badge
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(0.0f, -7.0f, -5.0f, 0.0f)
		[
			SNew(SBorder)
			.Visibility_Lambda([this, bShowUnread]()
			{
				const AUnchangedPlayerController* PC = Controller.Get();
				return bShowUnread && PC && PC->GetUnreadCount() > 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.BorderImage(Pill(Red))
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
		];
}

const UUnchangedDeliverySubsystem* SUnchangedHud::GetDelivery() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
}

// --- pieces the pages are built from ---------------------------------------------

TSharedRef<SWidget> SUnchangedHud::MakePageHeader(const FText& Title, TAttribute<FText> Subtitle)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Font(PadFont("Bold", 27.0f)).ColorAndOpacity(Text).Text(Title)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, Px(2.0f), 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(PadFont("Regular", 12.5f)).ColorAndOpacity(Dim)
			.Visibility_Lambda([Subtitle]() { return Subtitle.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
			.Text(Subtitle)
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeGroupLabel(const FText& Label)
{
	return SNew(SBox)
		.Padding(FMargin(Px(14.0f), Px(8.0f), Px(14.0f), Px(5.0f)))
		[
			SNew(STextBlock).Font(PadFont("Bold", 11.5f)).ColorAndOpacity(Dim).Text(Label)
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeGroup(const TSharedRef<SWidget>& Content)
{
	return SNew(SBorder)
		.BorderImage(Box(Card, Px(14.0f)))
		.Padding(0.0f)
		[
			Content
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeCheck(bool bDone)
{
	const float Size = Px(18.0f);
	TSharedRef<SOverlay> Mark = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(bDone ? Pill(Tint) : Box(FLinearColor::Transparent, Size * 0.5f, Faint, 1.5f))
		];
	if (bDone)
	{
		// a filled ring with a dark centre reads as ticked without a tick glyph the font may not have
		Mark->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(Size * 0.36f).HeightOverride(Size * 0.36f)
			[
				SNew(SImage).Image(Pill(TintInk))
			]
		];
	}
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
		[
			Mark
		];
}

TSharedRef<SWidget> SUnchangedHud::MakePill(const FString& Label, EPillTone Tone)
{
	const FLinearColor Fill = Tone == EPillTone::Ok ? Tint.CopyWithNewOpacity(0.16f)
		: Tone == EPillTone::Hold ? Amber.CopyWithNewOpacity(0.16f)
		: Tone == EPillTone::Paper ? PaperChip : Card2;
	const FLinearColor Ink = Tone == EPillTone::Ok ? Tint : Tone == EPillTone::Hold ? Amber : Tone == EPillTone::Paper ? PaperDim : Dim;

	return SNew(SBorder)
		.BorderImage(Pill(Fill))
		.Padding(FMargin(Px(9.0f), Px(2.0f)))
		[
			SNew(STextBlock).Font(PadFont("Bold", 11.0f)).ColorAndOpacity(Ink).Text(FText::FromString(Label))
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeCell(bool bSeparator, bool bDone, const FString& Title, const FString& Small, const FString& Badge, EPillTone Tone)
{
	TSharedRef<SVerticalBox> Words = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Font(PadFont(Small.IsEmpty() ? "Regular" : "Bold", 14.0f)).ColorAndOpacity(Text).AutoWrapText(true)
			.Text(FText::FromString(Title))
		];
	if (!Small.IsEmpty())
	{
		Words->AddSlot().AutoHeight().Padding(0.0f, Px(1.0f), 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(PadFont("Regular", 12.0f)).ColorAndOpacity(Dim).AutoWrapText(true)
			.Text(FText::FromString(Small))
		];
	}

	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, Px(12.0f), 0.0f)
		[
			MakeCheck(bDone)
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			Words
		];
	if (!Badge.IsEmpty())
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(Px(10.0f), 0.0f, 0.0f, 0.0f)
		[
			MakePill(Badge, Tone)
		];
	}

	// the line between two cells starts where the words do, not at the card's edge
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(Px(44.0f), 0.0f, 0.0f, 0.0f)
		[
			SNew(SBox)
			.HeightOverride(1.0f)
			.Visibility(bSeparator ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
			[
				SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(Sep)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(Px(14.0f), Px(9.0f))
		[
			Row
		];
}

// --- tasks ---------------------------------------------------------------------

TSharedRef<SWidget> SUnchangedHud::MakeTasksPage()
{
	return SNew(SBox)
		.Visibility_Lambda([this]()
		{
			const AUnchangedPlayerController* PC = Controller.Get();
			return PC && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Tasks ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.Padding(FMargin(Px(22.0f), Px(12.0f), Px(22.0f), Px(22.0f)))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
			[
				MakePageHeader(LOCTEXT("PageTasksName", "업무"), TAttribute<FText>::CreateLambda([this]()
				{
					const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
					if (!Delivery)
					{
						return FText::GetEmpty();
					}
					// floors 7 and 8 are worked on the same day
					TArray<int32> Floors;
					for (const FUnchangedDelivery& D : Delivery->GetDeliveries())
					{
						if (const FUnchangedFloorDefinition* Floor = D.Day == Delivery->GetCurrentDay() ? Delivery->FindFloor(D.FloorId) : nullptr)
						{
							Floors.AddUnique(Floor->FloorNumber);
						}
					}
					Floors.Sort();
					FString Names;
					for (const int32 Floor : Floors)
					{
						Names += (Names.IsEmpty() ? TEXT("") : TEXT("·")) + FString::FromInt(Floor);
					}
					return FText::FromString(FString::Printf(TEXT("%d일차 · 오늘 배송 층 %s층"), Delivery->GetCurrentDay(), Names.IsEmpty() ? TEXT("1") : *Names));
				}))
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SAssignNew(TasksScroll, SScrollBox)
				+ SScrollBox::Slot()
				[
					SAssignNew(TasksList, SVerticalBox)
				]
			]
		];
}

void SUnchangedHud::RebuildTasksList()
{
	TasksList->ClearChildren();

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return;
	}
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	const bool bOffline = Delivery->IsOffline(PlayerId);
	TSharedPtr<SWidget> CargoLabel;

	// the day's work in order; the company's checks first, so the tutorial needs no board text
	{
		int32 Done = 0, Total = 0;
		for (const FUnchangedDelivery& D : Delivery->GetDeliveries())
		{
			if (UnchangedWaybill::IsOnTablet(D, Delivery->GetCurrentDay(), PlayerId))
			{
				++Total;
				Done += D.Status == EUnchangedDeliveryStatus::Delivered ? 1 : 0;
			}
		}

		const TSharedRef<SVerticalBox> Steps = SNew(SVerticalBox);
		int32 StepCount = 0;
		const auto Step = [&](bool bDone, const FString& What, const FString& Count = FString())
		{
			Steps->AddSlot().AutoHeight()
			[
				MakeCell(StepCount++ > 0, bDone, What, FString(), Count, EPillTone::Neutral)
			];
		};
		if (Delivery->FindEvidence(UUnchangedDeliverySubsystem::LedgerId) && Delivery->GetCurrentDay() == 1)
		{
			Step(Delivery->IsRecordCaptured(UUnchangedDeliverySubsystem::LedgerId), TEXT("1층 관리실 세대 대장 촬영"));
		}
		Step(!Delivery->HasPendingCargo(), TEXT("1층 카운터에서 화물 수령"));
		for (const int32 Floor : Delivery->GetTodayFloorNumbers())
		{
			if (Delivery->RequiresBoardPhotos(Floor))
			{
				Step(Delivery->HasCheckedBoards(Floor), FString::Printf(TEXT("%d층 게시판·대피 안내도 촬영"), Floor));
			}
		}
		// the records before the cargo: what the floor asks is written in them, and whoever has read them all is not caught out
		if (Delivery->IsFirstPairedFloorShift())
		{
			const bool bBothBoards = Delivery->IsRecordCaptured(Delivery->ResolveBoard(TEXT("F7_BOARD"))) && Delivery->IsRecordCaptured(Delivery->ResolveBoard(TEXT("F8_BOARD")));
			Step(bBothBoards, TEXT("7층과 8층 게시판 수칙 촬영"));
		}
		else
		{
			int32 Found = 0, Records = 0;
			Delivery->GetRecoveryProgress(Found, Records);
			if (Records > 0)
			{
				Step(Found == Records, FString::Printf(TEXT("%s층 탐사 기록부터 회수"), *Delivery->GetTodayFloorsLabel()), FString::Printf(TEXT("%d / %d"), Found, Records));
			}
		}
		Step(Total > 0 && Done == Total, FString::Printf(TEXT("%s층 배송"), *Delivery->GetTodayFloorsLabel()), Total ? FString::Printf(TEXT("%d / %d"), Done, Total) : FString());
		Step(false, Delivery->GetCurrentDay() == Delivery->GetLastDay() ? TEXT("1층의 회수품을 지참하여 현관으로 귀환") : TEXT("1층 현관으로 퇴근"));

		TasksList->AddSlot().AutoHeight()
		[
			MakeGroupLabel(LOCTEXT("TasksToday", "오늘 할 일"))
		];
		TasksList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
		[
			MakeGroup(Steps)
		];
	}

	// every parcel the counter has handed over since the first day, the one the list did not have too: what the
	// ledger's own line counts from day 15 (the other line counts as it counted on floor 9, the list only)
	if (const int32 Received = Delivery->GetReceivedTotal(false); Received > 0)
	{
		TasksList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
		[
			MakeGroup(MakeCell(false, false, TEXT("지금까지 받은 화물"), FString(), FString::Printf(TEXT("%d건"), Received), EPillTone::Neutral))
		];
	}


	// Only the listed parcels issued to this player today.
	{
		const TSharedRef<SVerticalBox> Cargo = SNew(SVerticalBox);
		int32 CargoCount = 0;
		for (const FUnchangedDelivery& D : Delivery->GetDeliveries())
		{
			// the unlisted box from floor 9 never appears here
			if (!UnchangedWaybill::IsOnTablet(D, Delivery->GetCurrentDay(), PlayerId))
			{
				continue;
			}
			const TSharedRef<SWidget> Row =
				MakeCell(CargoCount++ > 0, D.Status == EUnchangedDeliveryStatus::Delivered,
					RoomOf(Delivery, D),
					// the waybill's sender: a blank on a building nobody lives in, until floor 7. With no service, the
					// photo of a box set down has not gone anywhere
					FString::Printf(TEXT("화물 번호 %s · %s · 보내는 이: %s%s%s%s%s"), *D.CargoId.ToString(), *D.CargoDescription, D.Sender.IsEmpty() ? TEXT("(기재 없음)") : *D.Sender,
						D.bHeavy ? TEXT(" · 무거움") : TEXT(""), D.bFragile ? TEXT(" · 취급 주의") : TEXT(""),
						D.bToCounter ? TEXT(" · 요청 사항: 부재 시 관리실에 맡겨 주세요") : TEXT(""),
						D.Status == EUnchangedDeliveryStatus::Delivered && bOffline && D.FloorId == FName(TEXT("F9")) ? TEXT(" · 배송 사진 전송 대기") : TEXT("")),
					StatusText(D.Status),
					D.Status == EUnchangedDeliveryStatus::Delivered ? EPillTone::Ok : D.Status == EUnchangedDeliveryStatus::Carrying ? EPillTone::Hold : EPillTone::Neutral);
			Cargo->AddSlot().AutoHeight()
			[
				Row
			];
		}
		if (CargoCount > 0)
		{
			CargoLabel = MakeGroupLabel(LOCTEXT("TasksCargo", "오늘 송장"));
			TasksList->AddSlot().AutoHeight()
			[
				CargoLabel.ToSharedRef()
			];
			TasksList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
			[
				MakeGroup(Cargo)
			];
		}
	}

	// floors 7 and 8: the stair inside that floor 8 was last come up to by (8층: 올라온 계단으로는 내려가지 않는다)
	if (const int32 Stair = Delivery->GetCameUpStair(); Stair != INDEX_NONE)
	{
		static const TCHAR* const StairNames[] = { TEXT("북서쪽"), TEXT("남서쪽"), TEXT("북동쪽"), TEXT("남동쪽") };
		TasksList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
		[
			MakeGroup(MakeCell(false, false, TEXT("올라온 안쪽 계단"), FString(), Stair >= 0 && Stair < 4 ? StairNames[Stair] : TEXT("?"), EPillTone::Neutral))
		];
	}

	int32 Found = 0, Total = 0;
	Delivery->GetRecoveryProgress(Found, Total);
	if (Total > 0)
	{
		TasksList->AddSlot().AutoHeight().Padding(0.0f, Px(6.0f), 0.0f, Px(6.0f))
		[
			MakeGroup(MakeCell(false, Found >= Total, TEXT("탐사 기록 회수"), FString(), FString::Printf(TEXT("%d / %d"), Found, Total), EPillTone::Neutral))
		];
	}

	if (bFocusWaybill && TasksScroll.IsValid())
	{
		if (CargoLabel.IsValid())
			TasksScroll->ScrollDescendantIntoView(CargoLabel, false, EDescendantScrollDestination::TopOrLeft);
		else
			TasksScroll->ScrollToStart();
	}
	bFocusWaybill = false;
}

TSharedRef<SWidget> SUnchangedHud::MakeMessagesPage()
{
	// laid out like the phone's own messages app: the one contact at the top, the thread on black, and a line to type in
	// at the bottom (shown, never typed in: only the quick replies answer)
	return SNew(SBox)
		.Visibility_Lambda([this]()
		{
			const auto* PC = Controller.Get();
			return PC && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Messages ? EVisibility::Visible : EVisibility::Collapsed;
		})
		[
			SNew(SBorder)
			.BorderImage(Box(Srgb(0, 0, 0), Px(14.0f)))
			.Padding(0.0f)
			[
				SNew(SVerticalBox)
				// the contact
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(Box(Srgb(22, 22, 24), FVector4(Px(14.0f), Px(14.0f), 0.0f, 0.0f), FLinearColor::Transparent, 0.0f))
					.Padding(FMargin(Px(12.0f), Px(10.0f), Px(12.0f), Px(9.0f)))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SBox).WidthOverride(Px(40.0f)).HeightOverride(Px(40.0f))
							[
								SNew(SBorder)
								.BorderImage(Box(Srgb(128, 134, 145), Px(20.0f)))
								.HAlign(HAlign_Center).VAlign(VAlign_Center)
								[
									SNew(STextBlock).Font(PadFont("Bold", 16.0f)).ColorAndOpacity(FLinearColor::White)
									.Text(LOCTEXT("ThreadAvatar", "회"))
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, Px(4.0f), 0.0f, 0.0f)
						[
							SNew(STextBlock).Font(PadFont("Regular", 12.0f)).ColorAndOpacity(Srgb(235, 235, 240))
							.Text(LOCTEXT("ThreadContact", "회사 ›"))
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, Px(1.0f), 0.0f, 0.0f)
						[
							SNew(STextBlock).Font(PadFont("Regular", 10.0f)).ColorAndOpacity(Srgb(142, 142, 147))
							.Text_Lambda([this]()
							{
								const auto* Delivery = GetDelivery();
								const auto* PC = Controller.Get();
								return Delivery && PC && Delivery->IsOffline(UUnchangedDeliverySubsystem::GetPlayerId(PC))
									? LOCTEXT("ThreadNoService", "서비스 없음") : LOCTEXT("ThreadService", "업무망");
							})
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(1.0f)
					[
						SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(Srgb(44, 44, 46))
					]
				]
				// the thread
				+ SVerticalBox::Slot().FillHeight(1.0f).Padding(FMargin(Px(12.0f), 0.0f))
				[
					SAssignNew(MessagesScroll, SScrollBox)
					.OnUserScrolled_Lambda([this](float Offset)
					{
						bFollowMessages = Offset + 2.0f >= MessagesScroll->GetScrollOffsetOfEnd();
					})
					+ SScrollBox::Slot()
					[ SAssignNew(MessagesList, SVerticalBox) ]
				]
				// quick replies, then the line to type in
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(Px(12.0f), 0.0f))
				[ SAssignNew(ReplyOptions, SVerticalBox) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(Px(10.0f), Px(6.0f), Px(10.0f), Px(10.0f)))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, Px(8.0f), 0.0f)
					[
						SNew(SBox).WidthOverride(Px(30.0f)).HeightOverride(Px(30.0f))
						[
							SNew(SBorder)
							.BorderImage(Box(Srgb(44, 44, 46), Px(15.0f)))
							.HAlign(HAlign_Center).VAlign(VAlign_Center)
							[
								SNew(STextBlock).Font(PadFont("Regular", 17.0f)).ColorAndOpacity(Srgb(142, 142, 147)).Text(FText::FromString(TEXT("+")))
							]
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SBorder)
						.BorderImage(Box(FLinearColor::Transparent, Px(17.0f), Srgb(58, 58, 60), 1.0f))
						.Padding(FMargin(Px(14.0f), Px(7.0f)))
						[
							SNew(STextBlock).Font(PadFont("Regular", 13.0f)).ColorAndOpacity(Srgb(99, 99, 102))
							.Text(LOCTEXT("ThreadInput", "문자 메시지"))
						]
					]
				]
			]
		];
}

void SUnchangedHud::RebuildMessagesList()
{
	MessagesList->ClearChildren();
	ReplyOptions->ClearChildren();
	const auto* Delivery = GetDelivery();
	const auto* PC = Controller.Get();
	if (!Delivery || !PC) return;
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	const bool bOffline = Delivery->IsOffline(PlayerId);
	const TSharedRef<SVerticalBox> Thread = SNew(SVerticalBox);
	{
		// the phone's colours: grey for what came in, blue for what was sent
		const FLinearColor InFill = Srgb(38, 38, 41);
		const FLinearColor OutFill = Srgb(10, 132, 255);
		const float BubbleWidth = Px(402.0f);
		const auto IsIncoming = [](EUnchangedSpeaker Who) { return Who == EUnchangedSpeaker::Company || Who == EUnchangedSpeaker::HeadOffice; };

		const int32 Count = PC->GetConversationCount();
		double LastTime = -1.0e9;
		bool bHadAny = false;
		bool bLastIn = false;
		for (int32 i = 0; i < Count; ++i)
		{
			EUnchangedSpeaker Speaker;
			FText Said;
			double Time;
			PC->GetConversationAt(i, Speaker, Said, Time);
			const bool bIn = IsIncoming(Speaker);

			// the next one, to know whether this bubble ends its run (only the last of a run has the tail)
			bool bEndsRun = true;
			if (i + 1 < Count)
			{
				EUnchangedSpeaker NextWho;
				FText NextSaid;
				double NextTime;
				PC->GetConversationAt(i + 1, NextWho, NextSaid, NextTime);
				bEndsRun = IsIncoming(NextWho) != bIn || NextTime - Time >= 60.0;
			}

			// the time, centred, when a minute has gone by
			const bool bNewMinute = Time - LastTime >= 60.0;
			if (bNewMinute)
			{
				const int32 Seconds = FMath::FloorToInt32(Time);
				Thread->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, Px(bHadAny ? 22.0f : 12.0f), 0.0f, Px(10.0f))
				[
					SNew(STextBlock).Font(PadFont("Regular", 10.5f)).ColorAndOpacity(Srgb(142, 142, 147))
					.Text(FText::Format(LOCTEXT("ThreadTime", "오늘 {0}"), FText::FromString(FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60))))
				];
			}
			// close together within a run, a little apart where the other side starts
			const float Above = bNewMinute || !bHadAny ? 0.0f : (bIn == bLastIn ? Px(7.0f) : Px(18.0f));
			LastTime = Time;
			bLastIn = bIn;
			bHadAny = true;

			const float Round = Px(17.0f);
			const float Tail = bEndsRun ? Px(4.0f) : Round;
			const FVector4 Corners = bIn ? FVector4(Round, Round, Round, Tail) : FVector4(Round, Round, Tail, Round);
			const bool bUnsent = Speaker == EUnchangedSpeaker::ReplyUnsent && !bOffline;

			const TSharedRef<SWidget> Bubble = SNew(SBox).MaxDesiredWidth(BubbleWidth)
				[
					SNew(SBorder)
					.BorderImage(Box(bIn ? InFill : OutFill, Corners, FLinearColor::Transparent, 0.0f))
					.Padding(FMargin(Px(14.0f), Px(10.0f)))
					[
						SNew(STextBlock).Font(PadFont("Regular", 14.5f)).ColorAndOpacity(FLinearColor::White)
							.LineHeightPercentage(1.25f).ApplyLineHeightToBottomLine(false).AutoWrapText(true).Text(Said)
					]
				];
			Thread->AddSlot().AutoHeight().HAlign(bIn ? HAlign_Left : HAlign_Right).Padding(bIn ? 0.0f : Px(60.0f), Above, bIn ? Px(60.0f) : 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Bubble
				]
				// a reply that did not go: the red mark beside it
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(6.0f), 0.0f, 0.0f, 0.0f)
				[
					SNew(SBox).WidthOverride(Px(18.0f)).HeightOverride(Px(18.0f))
					.Visibility(bUnsent ? EVisibility::Visible : EVisibility::Collapsed)
					[
						SNew(SBorder).BorderImage(Box(Red, Px(9.0f))).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.0f)
						[
							SNew(STextBlock).Font(PadFont("Bold", 11.0f)).ColorAndOpacity(FLinearColor::White).Text(FText::FromString(TEXT("!")))
						]
					]
				]
			];
			if (Speaker == EUnchangedSpeaker::ReplyUnsent)
			{
				Thread->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, Px(2.0f), Px(bUnsent ? 26.0f : 4.0f), Px(2.0f))
				[
					// on floor 9 it only looks slow, and stays so while the reply comes; back where there is service it
					// shows what it was
					SNew(STextBlock).Font(PadFont("Regular", 10.5f)).ColorAndOpacity(bOffline ? Srgb(142, 142, 147) : Red)
					.Text(bOffline ? LOCTEXT("ThreadSending", "전송 중…") : LOCTEXT("ThreadUnsent", "전송되지 않음"))
				];
			}
			else if (Speaker == EUnchangedSpeaker::Reply && i == Count - 1)
			{
				Thread->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, Px(2.0f), Px(4.0f), Px(2.0f))
				[
					SNew(STextBlock).Font(PadFont("Regular", 10.5f)).ColorAndOpacity(Srgb(142, 142, 147)).Text(LOCTEXT("ThreadDelivered", "전송됨"))
				];
			}
		}
		Thread->AddSlot().AutoHeight()[ SNew(SBox).HeightOverride(Px(10.0f)) ];
	}

	// floor 9: the two answers as quick replies under the last message
	FText Asked, AnswerA, AnswerB;
	if (Delivery->GetHeadOfficeQuestion(PlayerId, Asked, AnswerA, AnswerB))
	{
		const TWeakObjectPtr<const UUnchangedDeliverySubsystem> WeakDelivery(Delivery);
		const auto QuickReply = [&](const FText& Label, int32 Index) -> TSharedRef<SWidget>
		{
			return SNew(SBorder)
				.BorderImage(Box(FLinearColor::Transparent, Px(16.0f), Srgb(10, 132, 255), 1.5f))
				.Padding(FMargin(Px(14.0f), Px(6.0f)))
				.Cursor(EMouseCursor::Hand)
				.OnMouseButtonDown_Lambda([WeakDelivery, PlayerId, Index, Asked](const FGeometry&, const FPointerEvent& Event)
				{
					FText Current, A, B;
					if (Event.GetEffectingButton() == EKeys::LeftMouseButton && WeakDelivery.IsValid()
						&& WeakDelivery->GetHeadOfficeQuestion(PlayerId, Current, A, B) && Current.EqualTo(Asked))
					{
						const_cast<UUnchangedDeliverySubsystem*>(WeakDelivery.Get())->AnswerHeadOffice(PlayerId, Index);
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Font(PadFont("Regular", 14.0f)).ColorAndOpacity(Srgb(10, 132, 255)).Text(Label)
				];
		};
		ReplyOptions->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, Px(8.0f), 0.0f, Px(2.0f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, Px(8.0f), 0.0f)
			[
				QuickReply(AnswerA, 0)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				QuickReply(AnswerB, 1)
			]
		];
	}

	MessagesList->AddSlot().AutoHeight()
	[
		Thread
	];

}

// --- notebook ----------------------------------------------------------------

TSharedPtr<SWidget> SUnchangedHud::GetFocusedTextEntry() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	if (PC && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Records && EvidenceSearchBox.IsValid()
		&& (EvidenceSearchBox->HasKeyboardFocus() || EvidenceSearchBox->HasFocusedDescendants()))
	{
		return EvidenceSearchBox;
	}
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

TSharedRef<SWidget> SUnchangedHud::MakeControlsPage()
{
	// two columns in a grid: the font is proportional, so padding the names with spaces never lined the keys up
	struct FRow { const TCHAR* Name; const TCHAR* Key; };
	static const FRow Rows[] =
	{
		{ TEXT("이동"), TEXT("WASD") },
		{ TEXT("시점"), TEXT("마우스") },
		{ TEXT("달리기"), TEXT("Shift") },
		{ nullptr, nullptr },
		{ TEXT("확인 · 사용"), TEXT("E") },
		{ TEXT("노크"), TEXT("R") },
		{ TEXT("화물 두기 · 수령"), TEXT("F   (카운터에서는 수령)") },
		{ TEXT("송장 확인"), TEXT("G   (오늘 받은 송장 목록 열기 · 닫기)") },
		{ nullptr, nullptr },
		{ TEXT("카메라"), TEXT("C   (든 동안 좌클릭으로 촬영)") },
		{ nullptr, TEXT("문서와 메모는 읽기만 해서는 남지 않습니다. 촬영한 것만 태블릿에 저장됩니다.") },
		{ nullptr, nullptr },
		{ TEXT("태블릿"), TEXT("Tab") },
		{ TEXT("페이지"), TEXT("1 업무 · 2 메시지 · 3 증거 · 4 추론 · 5 규칙집 · 6 조작") },
		{ TEXT("증거 화면 확대 · 복귀"), TEXT("V   (증거 페이지)") },
		{ TEXT("증거"), TEXT("찍은 기록과 겪은 사례를 층별로 본다.") },
		{ TEXT("추론"), TEXT("규칙을 적고 판정을 받는다. 적기는 Enter로 마친다.") },
		{ TEXT("규칙집"), TEXT("증거와 추론에서 맞다고 본 것을 담으면 층별로 모인다.") },
		{ TEXT("메뉴"), TEXT("Esc  (에디터 실행 중에는 M)") },
	};

	const FSlateFontInfo NameFont = PadFont("Bold", 13.5f);
	const FSlateFontInfo KeyFont = PadFont("Regular", 13.5f);
	const TSharedRef<SGridPanel> Grid = SNew(SGridPanel).FillColumn(1, 1.0f);
	int32 GridRow = 0;
	for (const FRow& Row : Rows)
	{
		if (!Row.Name && !Row.Key)
		{
			Grid->AddSlot(0, GridRow++)[ SNew(SBox).HeightOverride(14.0f) ];
			continue;
		}
		if (Row.Name)
		{
			Grid->AddSlot(0, GridRow).Padding(0.0f, 0.0f, 28.0f, 5.0f)
			[
				SNew(STextBlock).Font(NameFont).ColorAndOpacity(Text).Text(FText::FromString(Row.Name))
			];
		}
		Grid->AddSlot(1, GridRow++).Padding(0.0f, 0.0f, 0.0f, 5.0f)
		[
			SNew(STextBlock).Font(KeyFont).ColorAndOpacity(Srgb(201, 205, 200)).AutoWrapText(true).Text(FText::FromString(Row.Key))
		];
	}

	return SNew(SBox)
		.Visibility_Lambda([this]()
		{
			const AUnchangedPlayerController* PC = Controller.Get();
			return PC && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Controls ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.Padding(FMargin(Px(22.0f), Px(12.0f), Px(22.0f), Px(22.0f)))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(10.0f))
			[
				MakePageHeader(LOCTEXT("PageControlsName", "조작"))
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					MakeGroup(SNew(SBox)
						.Padding(FMargin(Px(16.0f), Px(14.0f)))
						[
							Grid
						])
				]
			]
		];
}

TArray<FName> SUnchangedHud::GetNotebookFloors() const
{
	// floors with doors are the ones a hypothesis can be about; the lobby holds the elevator's and the stairs' notices
	TArray<FName> Floors;
	if (const UUnchangedDeliverySubsystem* Delivery = GetDelivery())
	{
		Floors.Add(TEXT("F1"));
		for (const FUnchangedDoorDefinition& Door : Delivery->GetDoors())
		{
			// only the floors this run has cargo for: floors 7 and 8 have doors already, and no days until they are played
			if (!Floors.Contains(Door.FloorId)
				&& Delivery->GetDeliveries().ContainsByPredicate([&Door](const FUnchangedDelivery& D) { return D.FloorId == Door.FloorId; }))
			{
				Floors.Add(Door.FloorId);
			}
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

void SUnchangedHud::FollowCurrentFloor()
{
	const FName Before = GetDraftFloor();
	DraftFloor = NAME_None;
	if (GetDraftFloor() != Before)
	{
		Draft.RoomLabels.Reset();
	}
}

TSharedRef<SWidget> SUnchangedHud::MakeSlotChip(const FText& Name, TFunction<FText()> Value, TFunction<void()> OnCycle)
{
	const FSlateFontInfo NameFont = UnchangedFont::Get("Regular", 12);
	const FSlateFontInfo ValueFont = UnchangedFont::Get("Bold", 12);

	return SNew(SBorder)
		.BorderImage(Box(Card2, Px(8.0f)))
		.Padding(FMargin(10.0f, 5.0f))
		.Cursor(EMouseCursor::Hand)
		.OnMouseButtonDown_Lambda([this, OnCycle](const FGeometry&, const FPointerEvent&)
		{
			OnCycle();
			// so Enter still writes after a click on a chip
			FocusHypothesisBox();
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

TSharedRef<SWidget> SUnchangedHud::MakeFloorChips()
{
	// the segments wrap onto a second line where the column is too narrow for every floor
	const FSlateBrush* On = Box(Srgb(58, 66, 63), Px(7.0f));
	const FSlateBrush* Off = Box(FLinearColor(1.0f, 1.0f, 1.0f, 0.06f), Px(7.0f));

	TSharedRef<SWrapBox> FloorRow = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(Px(3.0f), Px(3.0f)));
	for (const FName FloorId : GetNotebookFloors())
	{
		const FUnchangedFloorDefinition* Floor = GetDelivery() ? GetDelivery()->FindFloor(FloorId) : nullptr;
		const FText Label = Floor && Floor->FloorNumber == 1 ? LOCTEXT("FloorChipLobby", "1층·엘리베이터·계단") : FText::Format(LOCTEXT("FloorChip", "{0}층"), Floor ? Floor->FloorNumber : 0);
		auto IsActive = [this, FloorId]() { return GetDraftFloor() == FloorId; };

		FloorRow->AddSlot()
		[
			SNew(SBorder)
			.BorderImage_Lambda([IsActive, On, Off]() { return IsActive() ? On : Off; })
			.Padding(FMargin(Px(9.0f), Px(3.0f)))
			.Cursor(EMouseCursor::Hand)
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
				SNew(STextBlock).Font(PadFont("Regular", 12.5f))
				.ColorAndOpacity_Lambda([IsActive]() { return FSlateColor(IsActive() ? Text : Dim); })
				.Text(Label)
			]
		];
	}
	return FloorRow;
}

TSharedRef<SWidget> SUnchangedHud::MakeNotebook()
{
	const FSlateFontInfo BodyFont = PadFont("Regular", 14.0f);
	const FText None = LOCTEXT("SlotNone", "—");

	auto SlotValue = [None](EUnchangedSlot Slot, const FText& Yes, const FText& No)
	{
		return Slot == EUnchangedSlot::Yes ? Yes : Slot == EUnchangedSlot::No ? No : None;
	};
	auto NextSlot = [](EUnchangedSlot Slot)
	{
		return Slot == EUnchangedSlot::Unspecified ? EUnchangedSlot::Yes : Slot == EUnchangedSlot::Yes ? EUnchangedSlot::No : EUnchangedSlot::Unspecified;
	};

	return SNew(SBox)
		.Visibility(this, &SUnchangedHud::GetNotebookVisibility)
		.Padding(FMargin(Px(22.0f), Px(12.0f), Px(22.0f), Px(22.0f)))
		[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(8.0f))
		[
			MakePageHeader(LOCTEXT("PageNotebookName", "추론"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(8.0f))
		[
			MakeFloorChips()
		]
		// the next sentence is typed at the top, and what was written last lies right under it
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBorder)
			.BorderImage(Box(Card, Px(13.0f), Sep, 1.0f))
			.Padding(FMargin(Px(6.0f), Px(2.0f), Px(12.0f), Px(2.0f)))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SAssignNew(HypothesisBox, SEditableTextBox)
					.Style(&ComposeStyle)
					.Font(BodyFont)
					.ForegroundColor(Text)
					.FocusedForegroundColor(Text)
					.HintText(LOCTEXT("NotebookHint", "알아낸 것 같은 것을 적는다"))
					.ClearKeyboardFocusOnCommit(true)
					.OnTextCommitted(this, &SUnchangedHud::OnHypothesisCommitted)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(8.0f), 0.0f, 0.0f, 0.0f)
				[
					MakeKeyCap(LOCTEXT("NotebookEnterKey", "Enter"))
				]
			]
		]
		// nothing here until there is something to say: reading, or a failed read and its slots
		+ SVerticalBox::Slot().AutoHeight().Padding(Px(4.0f), Px(7.0f), 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Bold", 13)).ColorAndOpacity(Text).AutoWrapText(true)
			.Visibility_Lambda([this]()
			{
				const UUnchangedDeliverySubsystem* Hidden = GetDelivery();
				return !LlmStatus.IsEmpty() || GetManualSlotsVisibility() == EVisibility::Visible || (Hidden && !Hidden->GetFixedLetters().IsEmpty())
					? EVisibility::Visible : EVisibility::Collapsed;
			})
			.Text_Lambda([this]()
			{
				const UUnchangedDeliverySubsystem* Hidden = GetDelivery();
				const FString Letters = Hidden ? Hidden->GetFixedLetters() : FString();
				const FText Base = IsReadSlow() ? LOCTEXT("LlmSlow", "태블릿이 문장을 읽는 데 오래 걸린다. 기다리거나, 칸을 직접 고르고 '적는다'.")
					: !LlmStatus.IsEmpty() ? LlmStatus
					: GetManualSlotsVisibility() == EVisibility::Visible ? LOCTEXT("NotebookSlotHint", "칸을 누를 때마다 바뀐다.  — 은 따지지 않는다는 뜻.  Enter나 '적는다'로 남긴다.")
					: FText::GetEmpty();
				if (Letters.IsEmpty())
				{
					return Base;
				}
				const FText Fixed = FText::Format(LOCTEXT("NotebookFixedLetters", "고친 글자   {0}"), FText::FromString(Letters));
				return Base.IsEmpty() ? Fixed : FText::Format(LOCTEXT("NotebookHintAndLetters", "{0}\n{1}"), Base, Fixed);
			})
		]
		// manual slots: used when the local LLM is off or could not read the sentence
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			.Visibility(this, &SUnchangedHud::GetManualSlotsVisibility)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
			[
				MakeSlotChip(LOCTEXT("SlotRoom", "호실"),
					[this, None]() { return Draft.RoomLabels.Num() > 0 ? FText::FromString(FString::Join(Draft.RoomLabels, TEXT("호·")) + TEXT("호")) : None; },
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
				// one condition from the later floors: each press moves on to the next, said as so and then as not so
				MakeSlotChip(LOCTEXT("SlotExtra", "그 밖의 조건"),
					[this, None]()
					{
						for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
						{
							if (const bool* Flag = Draft.Flags.Find(Condition.Key))
							{
								return FText::FromString(*Flag ? Condition.Yes : Condition.No);
							}
						}
						return None;
					},
					[this]()
					{
						// only what the chosen floor has
						TArray<UnchangedReview::FCondition> All;
						const UUnchangedDeliverySubsystem* FloorSource = GetDelivery();
						const FUnchangedFloorDefinition* DraftFloor = FloorSource ? FloorSource->FindFloor(GetDraftFloor()) : nullptr;
						for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
						{
							if (DraftFloor && Condition.IsOnFloor(DraftFloor->FloorNumber))
							{
								All.Add(Condition);
							}
						}
						int32 Step = -1;
						for (int32 i = 0; i < All.Num(); ++i)
						{
							if (const bool* Flag = Draft.Flags.Find(All[i].Key))
							{
								Step = i * 2 + (*Flag ? 0 : 1);
							}
						}
						Draft.Flags.Reset();
						if (++Step < All.Num() * 2)
						{
							Draft.Flags.Add(All[Step / 2].Key, Step % 2 == 0);
						}
					})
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
					[this, None]()
					{
						return Draft.Claim == EUnchangedClaim::OnlySafeIf ? LOCTEXT("SlotClaimOnly", "~해야만")
							: Draft.Claim == EUnchangedClaim::ConditionLeadsTo ? LOCTEXT("SlotClaimIf", "~하면") : None;
					},
					[this]()
					{
						Draft.Claim = Draft.Claim == EUnchangedClaim::ConditionLeadsTo ? EUnchangedClaim::OnlySafeIf : EUnchangedClaim::ConditionLeadsTo;
					})
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeClickable(LOCTEXT("NotebookWrite", "적는다"), [this]()
				{
					OnHypothesisCommitted(HypothesisBox.IsValid() ? HypothesisBox->GetText() : FText::GetEmpty(), ETextCommit::OnEnter);
				}, EPillTone::Tint)
			]
		]
		// written entries, newest first
		+ SVerticalBox::Slot().FillHeight(1.0f).Padding(0.0f, Px(10.0f), 0.0f, 0.0f)
		[
			SAssignNew(NotebookScroll, SScrollBox)
			+ SScrollBox::Slot()
			[
				SAssignNew(NotebookList, SVerticalBox)
			]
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

	// the hint window is part of the menu and goes when the menu does, however the menu was shut
	if (HintView != EHintView::Closed && !PC->IsMenuOpen())
	{
		ShowHintView(EHintView::Closed);
	}
	if (bHintsDirty)
	{
		bHintsDirty = false;
		RebuildHints();
	}

	// the settings screen goes with the menu too. A window change nobody said yes to does not outlive it, and its ten
	// seconds are real ones: the menu has the game's clock stopped
	if (SettingsView == ESettingsView::Confirm && (!PC->IsMenuOrTitleOpen() || FPlatformTime::Seconds() >= ConfirmDeadline))
	{
		RevertWindow();
	}
	if (SettingsView != ESettingsView::Closed && !PC->IsMenuOrTitleOpen())
	{
		ShowSettingsView(ESettingsView::Closed);
	}
	// a question goes with the window it was asked in
	if (Ask != EAsk::None && !PC->IsMenuOrTitleOpen())
	{
		Ask = EAsk::None;
	}
	if (bSettingsDirty)
	{
		bSettingsDirty = false;
		RebuildSettings();
	}

	// the tasks page is cells now, not one text: it is rebuilt when what the text would have said changes
	if (TasksList.IsValid() && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Tasks)
	{
		const uint32 Tasks = HashCombine(GetTypeHash(GetTabletPageText().ToString()),
			GetTypeHash(Delivery->IsOffline(UUnchangedDeliverySubsystem::GetPlayerId(PC))));
		if (bFocusWaybill || Tasks != TasksSignature)
		{
			TasksSignature = Tasks;
			RebuildTasksList();
		}
	}

	if (MessagesList.IsValid() && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Messages)
	{
		FText Asked, A, B;
		const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
		Delivery->GetHeadOfficeQuestion(PlayerId, Asked, A, B);
		uint32 State = HashCombine(PC->GetConversationRevision(), GetTypeHash(Asked.ToString()));
		State = HashCombine(State, GetTypeHash(Delivery->IsOffline(PlayerId)));
		if (State != MessagesSignature)
		{
			MessagesSignature = State;
			RebuildMessagesList();
		}
		// Wrapped bubbles acquire their final height after layout.
		if (bFollowMessages && MessagesScroll->GetScrollOffset() + 1.0f < MessagesScroll->GetScrollOffsetOfEnd())
			MessagesScroll->ScrollToEnd();
	}
	else
	{
		bFollowMessages = true;
	}

	// every add or strike changes either the count or an entry's edit count
	const TArray<FUnchangedNotebookEntry> Entries = Delivery->GetNotebook(UUnchangedDeliverySubsystem::GetPlayerId(PC));
	uint32 Signature = GetTypeHash(Entries.Num());
	Signature = HashCombine(Signature, GetTypeHash(GetDraftFloor()));
	Signature = HashCombine(Signature, GetTypeHash(Delivery->GetCapturedEvidence().Num()));
	Signature = HashCombine(Signature, GetTypeHash(Delivery->GetObservations().Num()));
	Signature = HashCombine(Signature, GetTypeHash(Delivery->GetRulebookEdits()));
	Signature = HashCombine(Signature, GetTypeHash(Delivery->GetHintReveals()));
	Signature = HashCombine(Signature, GetTypeHash(PC->GetCurrentFloorNumber()));
	for (const FUnchangedNotebookEntry& E : Entries)
	{
		Signature = HashCombine(Signature, HashCombine(GetTypeHash(E.Number), GetTypeHash(E.StrikeEdits)));
	}

	// a frame after the rebuild: the new entry has no size until it has been laid out
	if (bScrollNotebookToNew && NotebookScroll.IsValid())
	{
		NotebookScroll->ScrollToStart();
		bScrollNotebookToNew = false;
	}

	// a held row is let go if the button came up somewhere the row never heard of, or the page went away under it
	if (!DragKey.IsEmpty() && (!PC->IsTabletOpen() || PC->GetTabletPage() != ETabletPage::Records
		|| !FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton)))
	{
		LetGoOfRow();
	}

	if (MapViewerFloor && (!PC->IsTabletOpen() || PC->GetTabletPage() != ETabletPage::Records)) CloseEvidenceMap();

	if (bDragging && EvidenceIndexScroll.IsValid())
	{
		const FGeometry& View = EvidenceIndexScroll->GetCachedGeometry();
		const FVector2D Cursor = FSlateApplication::Get().GetCursorPos();
		const double LocalY = View.AbsoluteToLocal(Cursor).Y;
		const double Edge = Px(26.0f);
		const double Height = View.GetLocalSize().Y;
		const double Speed = FMath::Clamp((LocalY - Height + Edge) / Edge, 0.0, 1.0)
			- FMath::Clamp((Edge - LocalY) / Edge, 0.0, 1.0);
		if (Speed != 0.0)
		{
			EvidenceIndexScroll->SetScrollOffset(FMath::Clamp(EvidenceIndexScroll->GetScrollOffset() + float(Speed * 340.0 * InDeltaTime),
				0.0f, EvidenceIndexScroll->GetScrollOffsetOfEnd()));
			DropIndex = FindDropIndex(Cursor.Y);
		}
	}

	// the lists wait while a row is held: rebuilding would take the row out of the hand
	if (Signature != NotebookSignature && DragKey.IsEmpty())
	{
		NotebookSignature = Signature;
		RebuildNotebookList();
		RebuildEvidenceList();
		RebuildRulebookList();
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

	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	const FName FloorId = GetDraftFloor();
	TArray<FUnchangedNotebookEntry> Entries = Delivery->GetNotebook(PlayerId);
	Entries.RemoveAll([FloorId](const FUnchangedNotebookEntry& E) { return E.Hypothesis.FloorId != FloorId; });

	// What came from the hint window is marked as that, a line to each stuck place of this floor. The lines have no
	// button: unlike what the player wrote, they cannot be struck or taken off the page
	const FUnchangedFloorDefinition* Floor = Delivery->FindFloor(FloorId);
	for (const FUnchangedHintProgress& Seen : Delivery->GetHintsSeen(PlayerId))
	{
		// the line about not knowing where leaves its own trace on the page of the floor it was opened on, and never reads "답을 봄"
		const FUnchangedHint* Hint = UnchangedHints::Find(Seen.HintId);
		const int32 LostFloor = UnchangedHints::LostFloor(Seen.HintId);
		if (!Floor || (Hint ? Hint->FloorNumber : LostFloor) != Floor->FloorNumber)
		{
			continue;
		}
		const FText Name = FText::FromString(UnchangedHints::TraceName(Seen.HintId));
		const FText Line = Seen.Step >= UnchangedHints::StepCount && Hint
			? FText::Format(LOCTEXT("NotebookHintAnswer", "답을 봄 · {0}"), Name)
			: FText::Format(LOCTEXT("NotebookHintSeen", "힌트로 앎 · {0} ({1}/{2})"), Name, Seen.Step, UnchangedHints::StepCount);
		NotebookList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
		[
			SNew(SBorder)
			.BorderImage(Box(Card, Px(10.0f), Sep, 1.0f))
			.Padding(FMargin(Px(12.0f), Px(6.0f)))
			[
				SNew(STextBlock).Font(PadFont("Regular", 13.0f)).ColorAndOpacity(Amber).AutoWrapText(true).Text(Line)
			]
		];
	}

	if (Entries.Num() == 0)
	{
		NotebookList->AddSlot().AutoHeight().Padding(Px(4.0f), 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(PadFont("Regular", 14.0f)).ColorAndOpacity(Dim).Text(LOCTEXT("NotebookEmpty", "아직 적은 것이 없다."))
		];
		ShownEntries = 0;
		return;
	}

	for (int32 i = Entries.Num() - 1; i >= 0; --i)
	{
		NotebookList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(8.0f))
		[
			MakeNotebookEntry(Entries[i])
		];
	}

	// a new answer lands in view; opening an old entry leaves the scroll where it is
	if (Entries.Num() > ShownEntries)
	{
		bScrollNotebookToNew = true;
	}
	ShownEntries = Entries.Num();
}

TSharedRef<SWidget> SUnchangedHud::MakeKeepRow(FName FloorId, const FString& Shown, const FString& Rule, const FString& Source, const FText& ButtonLabel, int32 FontSize, bool bOnPaper, bool bShowSource)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* Player = Controller.Get();
	const bool bKept = Delivery && Player && Delivery->IsRuleKept(UUnchangedDeliverySubsystem::GetPlayerId(Player), FloorId, Rule);
	const TWeakObjectPtr<AUnchangedPlayerController> WeakPC = Controller;
	const FLinearColor Ink = bOnPaper ? PaperInk : Text;

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Regular", FontSize)).ColorAndOpacity(Ink).AutoWrapText(true)
			.LineHeightPercentage(bOnPaper && IsEvidenceFullscreen() ? 1.35f : 1.0f)
			.Text(FText::FromString(Shown))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Regular", 11)).ColorAndOpacity(bOnPaper ? PaperInk.CopyWithNewOpacity(0.6f) : Dim)
			.Visibility(bShowSource ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
			.Text(FText::FromString(Source))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 0.0f, 0.0f)
		[
			MakeClickable(ButtonLabel, [WeakPC, FloorId, Rule, Source, bKept]()
			{
				if (AUnchangedPlayerController* PC = WeakPC.Get())
				{
					PC->SetRuleKept(FloorId, Rule, Source, !bKept);
				}
			}, bOnPaper ? EPillTone::Paper : EPillTone::Neutral)
		];
}

// --- evidence: floors and records on the left, the chosen one on the right ---------
// A record's row is dragged up or down to put the floor's records in order, and its mark at the right sets it to be
// read together with others: side by side to compare, or one under the other to read torn pieces as one sheet.

void SUnchangedHud::OpenEvidenceMap(int32 Floor)
{
	if (!MapViewer || Floor <= 0) return;
	MapViewerFloor = Floor;
	MapViewer->ResetView();
}

bool SUnchangedHud::CloseEvidenceMap()
{
	if (MapViewerFloor == 0) return false;
	MapViewerFloor = 0;
	return true;
}

TSharedRef<SWidget> SUnchangedHud::MakeEvidenceMapViewer()
{
	return SNew(SBorder)
		.Visibility_Lambda([this]() { return MapViewerFloor > 0 ? EVisibility::Visible : EVisibility::Collapsed; })
		.BorderImage(Box(Screen, 0.0f)).Padding(Px(12.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, Px(8.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(PadFont("Bold", 16)).ColorAndOpacity(Text)
					.Text_Lambda([this]() { return MapViewerFloor == 7 ? LOCTEXT("MapViewerSeven", "7층 13조 약도") : FText::Format(LOCTEXT("MapViewerFloor", "{0}층 안내도"), MapViewerFloor); })
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[ MakeClickable(LOCTEXT("MapMinus", "−"), [this]() { MapViewer->ChangeZoom(-1); }) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(7), 0)
				[
					SNew(STextBlock).Font(PadFont("Regular", 13)).ColorAndOpacity(Text)
					.Text_Lambda([this]() { return FText::AsPercent(MapViewer.IsValid() ? MapViewer->GetZoom() : 1.0f); })
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[ MakeClickable(LOCTEXT("MapPlus", "+"), [this]() { MapViewer->ChangeZoom(1); }) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(6), 0)
				[ MakeClickable(LOCTEXT("MapFit", "전체 보기"), [this]() { MapViewer->ResetView(); }) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[ MakeClickable(LOCTEXT("MapClose", "닫기"), [this]() { CloseEvidenceMap(); }) ]
			]
			+ SVerticalBox::Slot().FillHeight(1)
			[
				SNew(SBorder).BorderImage(Box(Paper, 0)).Padding(0)
				[
					SAssignNew(MapViewer, SUnchangedFloorMap).Interactive(true).FloorNumber_Lambda([this]() { return MapViewerFloor; })
					.ToolTipText(LOCTEXT("MapPan", "휠로 확대 · 축소, 드래그로 이동"))
					.Cursor(EMouseCursor::GrabHand)
				]
			]
		];
}

void SUnchangedHud::ToggleEvidenceFullscreen()
{
	bEvidenceFullscreen = !bEvidenceFullscreen;
	NotebookSignature = 0;
}

bool SUnchangedHud::IsEvidenceFullscreen() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return bEvidenceFullscreen && PC && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Records;
}

TSharedRef<SWidget> SUnchangedHud::MakeEvidencePage()
{
	return SNew(SHorizontalBox)
		.Visibility_Lambda([this]()
		{
			const AUnchangedPlayerController* PC = Controller.Get();
			return PC && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Records && MapViewerFloor == 0 ? EVisibility::Visible : EVisibility::Collapsed;
		})
		+ SHorizontalBox::Slot().AutoWidth()
		[
			// wide enough for a record's name beside its picture and its read-together mark
			SNew(SBox)
			.WidthOverride_Lambda([this]() { return Px(IsMenuFolded() ? 255.0f : 300.0f); })
			[
				SNew(SBorder)
				.BorderImage(Box(ListColumn, 0.0f))
				.Padding(FMargin(Px(10.0f), Px(12.0f), Px(6.0f), Px(18.0f)))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(Px(8.0f), 0.0f, Px(8.0f), Px(8.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Font(PadFont("Bold", 20.0f)).ColorAndOpacity(Text).Text(LOCTEXT("PageRecordsName", "증거"))
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SBorder).BorderImage(Pill(Card2)).Padding(FMargin(Px(7.0f), Px(4.0f))).Cursor(EMouseCursor::Hand)
							.OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent&)
							{
								bEvidenceOverview = !bEvidenceOverview;
								if (bEvidenceOverview) TogetherKeys.Remove(GetDraftFloor());
								NotebookSignature = 0;
								return FReply::Handled();
							})
							[
								SNew(STextBlock).Font(PadFont("Bold", 11.0f)).ColorAndOpacity(Text)
								.Text_Lambda([this]() { return bEvidenceOverview ? LOCTEXT("EvidenceSingleMode", "선택 보기") : LOCTEXT("EvidenceOverviewMode", "모아 보기"); })
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(Px(2.0f), 0.0f, Px(4.0f), Px(8.0f))
					[
						SNew(SBorder).BorderImage(Box(Srgb(37, 104, 87), Px(8.0f), Tint, 1.5f))
						.Padding(FMargin(Px(12.0f), Px(11.0f))).Cursor(EMouseCursor::Hand)
						.OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent& Event)
						{
							if (Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
							ToggleEvidenceFullscreen();
							return FReply::Handled();
						})
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
							[
								SNew(STextBlock).Font(PadFont("Bold", 14.0f)).ColorAndOpacity(Text)
								.Text_Lambda([this]() { return IsEvidenceFullscreen() ? LOCTEXT("EvidenceScreenRestore", "원래 크기") : LOCTEXT("EvidenceScreenExpand", "증거 화면 확대"); })
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(8.0f), 0, 0, 0)
							[
								SNew(SBorder).BorderImage(Box(Srgb(20, 56, 47), Px(4.0f), Tint, 1.0f)).Padding(FMargin(Px(7.0f), Px(3.0f)))
								[ SNew(STextBlock).Font(PadFont("Bold", 13.0f)).ColorAndOpacity(Text).Text(LOCTEXT("EvidenceFullscreenKey", "V")) ]
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(Px(2.0f), 0.0f, Px(4.0f), Px(8.0f))
					[
						MakeFloorChips()
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(Px(2.0f), 0.0f, Px(4.0f), Px(8.0f))
					[
						SNew(SBorder).BorderImage(Box(Card, Px(8.0f), Sep, 1.0f)).Padding(FMargin(Px(8.0f), Px(4.0f)))
						[
							SAssignNew(EvidenceSearchBox, SEditableTextBox)
							.Style(&ComposeStyle).Font(PadFont("Regular", 12.0f)).ForegroundColor(Text).FocusedForegroundColor(Text)
							.HintText(LOCTEXT("EvidenceSearchHint", "위치·작성자·내용 검색"))
							.OnTextChanged_Lambda([this](const FText& Value)
							{
								EvidenceSearch = Value.ToString().TrimStartAndEnd();
								// Searching brings the matching captured sheets into view, while keeping comparison choices.
								bEvidenceOverview = true;
								NotebookSignature = 0;
							})
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(Px(4.0f), 0.0f, Px(4.0f), Px(6.0f))
					[
						SNew(STextBlock).Font(PadFont("Regular", 11.0f)).ColorAndOpacity(Dim).AutoWrapText(true)
						.Text(LOCTEXT("EvidenceNoMatches", "이 층에 일치하는 기록이 없습니다."))
						.Visibility_Lambda([this]()
						{
							if (EvidenceSearch.IsEmpty()) return EVisibility::Collapsed;
							for (const FString& Item : EvidenceSearchItems)
								if (Item.Contains(EvidenceSearch, ESearchCase::IgnoreCase)) return EVisibility::Collapsed;
							return EVisibility::Visible;
						})
					]
					+ SVerticalBox::Slot().FillHeight(1.0f)
					[
						SAssignNew(EvidenceIndexScroll, SScrollBox)
						+ SScrollBox::Slot()
						[
							SAssignNew(EvidenceIndex, SVerticalBox)
						]
					]
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(1.0f)
			[
				SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 0.06f))
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f)
		[
			SNew(SBox)
			.Padding(FMargin(Px(16.0f), Px(14.0f), Px(10.0f), Px(22.0f)))
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SAssignNew(EvidenceList, SVerticalBox)
				]
			]
		];
}

bool SUnchangedHud::IsMenuFolded() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->GetTabletPage() == ETabletPage::Records && (MapViewerFloor > 0 || (bTogetherSideBySide && TogetherShown == 2));
}

void SUnchangedHud::ToggleTogether(const FString& Key)
{
	bEvidenceOverview = false;
	TArray<FString>& Chosen = TogetherKeys.FindOrAdd(GetDraftFloor());
	if (Chosen.Remove(Key) == 0)
	{
		Chosen.Add(Key);
		// with only one set so far the sheet still shows a single record: let it be this one
		SelectedEvidence = Key;
	}
	bEvidenceOverview = Chosen.Num() < 2;
	NotebookSignature = 0;
}

namespace
{
	/** Where a laid-out widget is on the desktop, for a pointer to be sent there */
	bool WidgetBox(const TWeakPtr<SWidget>& Weak, FVector2D& OutCentre, FVector2D* OutSize)
	{
		const TSharedPtr<SWidget> Widget = Weak.Pin();
		if (!Widget.IsValid())
		{
			return false;
		}
		const FGeometry& Geometry = Widget->GetTickSpaceGeometry();
		const FVector2D Local = Geometry.GetLocalSize();
		if (Local.X < 1.0f || Local.Y < 1.0f)
		{
			return false;
		}
		OutCentre = Geometry.LocalToAbsolute(Local * 0.5f);
		if (OutSize)
		{
			*OutSize = Geometry.LocalToAbsolute(Local) - Geometry.LocalToAbsolute(FVector2D::ZeroVector);
		}
		return true;
	}
}

int32 SUnchangedHud::FindListedRecord(const FString& EvidenceId) const
{
	return OrderKeys.IndexOfByKey(TEXT("id:") + EvidenceId);
}

bool SUnchangedHud::GetListedRecordBox(int32 Row, bool bButton, FVector2D& OutCentre, FVector2D* OutSize) const
{
	const TArray<TWeakPtr<SWidget>>& From = bButton ? OrderTogether : OrderRows;
	return From.IsValidIndex(Row) && WidgetBox(From[Row], OutCentre, OutSize);
}

void SUnchangedHud::ShowListedRecord(int32 Row)
{
	const TSharedPtr<SWidget> Holder = OrderBoxes.IsValidIndex(Row) ? OrderBoxes[Row].Pin() : nullptr;
	if (EvidenceIndexScroll.IsValid() && Holder.IsValid())
	{
		EvidenceIndexScroll->ScrollDescendantIntoView(Holder, false, EDescendantScrollDestination::Center);
	}
}

bool SUnchangedHud::GetTogetherModeSpot(int32 Which, FVector2D& OutCentre) const
{
	return Which >= 0 && Which < 2 && WidgetBox(TogetherModeButtons[Which], OutCentre, nullptr);
}

int32 SUnchangedHud::FindDropIndex(double ScreenY) const
{
	int32 LastVisible = INDEX_NONE;
	for (int32 Index = 0; Index < OrderBoxes.Num(); ++Index)
	{
		const TSharedPtr<SWidget> Row = OrderBoxes[Index].Pin();
		if (!Row || !Row->GetVisibility().IsVisible()) continue;
		const FGeometry& Geometry = Row->GetCachedGeometry();
		if (ScreenY < Geometry.GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)).Y) return Index;
		LastVisible = Index;
	}
	return LastVisible == INDEX_NONE ? INDEX_NONE : LastVisible + 1;
}

int32 SUnchangedHud::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bDragging || DragTitle.IsEmpty() || !FSlateApplication::IsInitialized())
	{
		return Layer;
	}

	// What is being moved is seen to move: a see-through copy of the row goes with the cursor, as a file does when it is
	// dragged. Without it only a line showed where the row would land, and nothing seemed to have been picked up
	const FSlateFontInfo Font = PadFont("Bold", 12.5f);
	const FVector2D Words = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(DragTitle, Font);
	const FVector2D Pad(Px(12.0f), Px(9.0f));
	const FVector2D Size = Words + Pad * 2.0;
	const FVector2D At = AllottedGeometry.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos()) + FVector2D(Px(10.0f), Px(6.0f));
	FSlateDrawElement::MakeBox(OutDrawElements, ++Layer, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(At)),
		Box(Card, Px(11.0f), Tint.CopyWithNewOpacity(0.7f), 1.0f), ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, 0.8f));
	FSlateDrawElement::MakeText(OutDrawElements, ++Layer, AllottedGeometry.ToPaintGeometry(Words, FSlateLayoutTransform(At + Pad)),
		DragTitle, Font, ESlateDrawEffect::None, Text.CopyWithNewOpacity(0.85f));
	return Layer;
}

void SUnchangedHud::DropDraggedRow()
{
	AUnchangedPlayerController* PC = Controller.Get();

	// the gap above the row and the one below it are where it already is
	if (!PC || !OrderKeys.IsValidIndex(DragFrom) || DropIndex == INDEX_NONE || DropIndex == DragFrom || DropIndex == DragFrom + 1)
	{
		return;
	}

	TArray<FString> Keys = OrderKeys;
	const FString Moved = Keys[DragFrom];
	Keys.RemoveAt(DragFrom);
	Keys.Insert(Moved, FMath::Clamp(DropIndex > DragFrom ? DropIndex - 1 : DropIndex, 0, Keys.Num()));
	PC->SetEvidenceOrder(GetDraftFloor(), Keys);
}

void SUnchangedHud::LetGoOfRow()
{
	// The row took the mouse when it was pressed. When the drag ends by anything but the button coming up over the row
	// (the tablet closes, another page is shown), the row is gone and would keep the mouse: give it back here
	if (!DragKey.IsEmpty() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().ReleaseAllPointerCapture();
	}
	DragKey.Reset();
	DragTitle.Reset();
	bDragging = false;
	DragFrom = INDEX_NONE;
	DropIndex = INDEX_NONE;
}

void SUnchangedHud::RebuildEvidenceList()
{
	EvidenceIndex->ClearChildren();
	EvidenceList->ClearChildren();

	// the rows are made again, so nothing is held any more
	LetGoOfRow();
	OrderKeys.Reset();
	OrderBoxes.Reset();
	OrderRows.Reset();
	OrderTogether.Reset();
	TogetherShown = 0;

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return;
	}

	const FName FloorId = GetDraftFloor();
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	const FText Keep = LOCTEXT("EvidenceKeep", "담기");
	const FText Kept = LOCTEXT("EvidenceKept", "담김");

	// how wide a plan or a picture may be on the sheet, and on each of two sheets set side by side with the menu folded
	const float SheetWidth = IsEvidenceFullscreen() ? 850.0f : 590.0f;
	const float PairWidth = IsEvidenceFullscreen() ? 500.0f : 356.0f;

	const auto AddPlainTo = [this](SVerticalBox& Into, const FString& Plain, int32 FontSize, float Bottom)
	{
		Into.AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, IsEvidenceFullscreen() ? Bottom * 1.5f : Bottom)
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Regular", IsEvidenceFullscreen() ? FMath::RoundToInt(FontSize * 1.25f) : FontSize)).ColorAndOpacity(PaperInk).AutoWrapText(true)
			.LineHeightPercentage(IsEvidenceFullscreen() ? 1.35f : 1.0f).Text(FText::FromString(Plain))
		];
	};
	// bKeepBlankLines: photos set side by side keep their empty lines, so the same line sits at the same height in each
	// bHeader: off for pieces stacked to be read as one sheet, which keep one small line saying which piece this is
	const auto AddRecordTo = [&](SVerticalBox& Into, const FUnchangedEvidence& E, bool bKeepBlankLines, float Width, bool bHeader)
	{
		const auto AddSmallTo = [](SVerticalBox& To, const FString& Plain, float Bottom)
		{
			To.AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Bottom)
			[
				SNew(STextBlock).Font(UnchangedFont::Get("Regular", 11)).ColorAndOpacity(PaperInk.CopyWithNewOpacity(0.55f)).AutoWrapText(true).Text(FText::FromString(Plain))
			];
		};
		if (bHeader)
		{
			// Where it hung, large; under it one small line with who signed it, the time it claims and when it was
			// photographed. A head of three lines in the body's own size, with the record's number in front and the
			// sheet itself beginning on the fourth, would leave the eye to find where the memo starts
			Into.AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 3.0f)
			[
				SNew(STextBlock).Font(UnchangedFont::Get("Bold", 15)).ColorAndOpacity(PaperInk).AutoWrapText(true)
				.Text(FText::FromString(E.Medium == EUnchangedEvidenceMedium::TornPage ? FString::Printf(TEXT("찢긴 종이 · %s"), *E.FoundAt) : E.FoundAt))
			];

			// when the player photographed it, on the viewfinder's clock. The time the paper claims for itself stands beside it:
			// a forged notice can lie about that one, and two photos of one board on different days differ only in the other.
			// A torn page shows nothing that could tell the player what it belongs to
			const int32 Seconds = FMath::Max(0, FMath::FloorToInt32(E.CapturedAt));
			TArray<FString> Small;
			if (E.Medium != EUnchangedEvidenceMedium::TornPage)
			{
				Small.Add(E.ClaimedAuthor);
				if (!E.ClaimedTime.IsEmpty() && E.ClaimedTime != TEXT("unknown"))
				{
					Small.Add(TEXT("적힌 시각 ") + E.ClaimedTime);
				}
			}
			Small.Add(E.CapturedDay > 0
				? FString::Printf(TEXT("촬영 %d일차 %02d:%02d:%02d"), E.CapturedDay, Seconds / 3600, (Seconds / 60) % 60, Seconds % 60)
				: FString(TEXT("출근할 때 받음")));
			AddSmallTo(Into, FString::Join(Small, TEXT("  ·  ")), 8.0f);

			Into.AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				SNew(SBox).HeightOverride(1.0f)
				[
					SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(PaperInk.CopyWithNewOpacity(0.22f))
				]
			];
		}
		else
		{
			AddPlainTo(Into, E.Medium == EUnchangedEvidenceMedium::TornPage
				? FString::Printf(TEXT("[찢긴 종이]  %s"), *E.FoundAt)
				: FString::Printf(TEXT("[%s]  %s  ·  작성자 표기: %s"), MediumName(E), *E.FoundAt, *E.ClaimedAuthor), 10, 2.0f);
		}

		const bool bThirteenMap = E.EvidenceId == FName(TEXT("EV-7-MAP"));
		if (E.Medium == EUnchangedEvidenceMedium::FloorMap || bThirteenMap)
		{
			// The 13-team sketch is a photograph, but uses the same zoomable viewer as a directory.
			// the plan draws itself to whatever room it is given
			const FUnchangedFloorDefinition* Floor = Delivery->FindFloor(E.AppliesToFloor);
			const int32 FloorNumber = Floor ? Floor->FloorNumber : 0;
			Into.AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 0, 0, Px(4))
			[
				MakeClickable(LOCTEXT("MapExpand", "지도 확대"), [this, FloorNumber]() { OpenEvidenceMap(FloorNumber); }, EPillTone::Paper)
			];
			Into.AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 0.0f, 0.0f, 6.0f)
			[
				SNew(SBox).WidthOverride(Width).HeightOverride(bThirteenMap ? Width : Width * 400.0f / 620.0f)
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBrush")).Padding(0)
					.Cursor(EMouseCursor::Hand)
					.OnMouseButtonDown_Lambda([this, FloorNumber](const FGeometry&, const FPointerEvent& Event)
					{
						if (Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
						OpenEvidenceMap(FloorNumber);
						return FReply::Handled();
					})
					[ SNew(SUnchangedFloorMap).FloorNumber(FloorNumber) ]
				]
			];
		}

		if (const FSlateBrush* Picture = bThirteenMap ? nullptr : GetEvidenceBrush(E.EvidenceId))
		{
			const FVector2f Size = Picture->GetImageSize();
			const float Shown = FMath::Min(Width, Size.X);
			Into.AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, 0.0f, 0.0f, 6.0f)
			[
				SNew(SBox).WidthOverride(Shown).HeightOverride(Shown * Size.Y / FMath::Max(1.0f, Size.X))
				[
					SNew(SImage).Image(Picture)
				]
			];
		}

		// What a team wrote by hand is on the ruled paper of a memo pad, as it is in the reader: every line of writing
		// sits on a rule, a line that runs over onto a second one sits on two, and one empty rule follows the last.
		// The rules run nearly to the sheet's edges. What was printed stays on plain paper
		const bool bRuled = E.Medium == EUnchangedEvidenceMedium::HandNote || E.Medium == EUnchangedEvidenceMedium::TornPage;
		const int32 RecordFontSize = IsEvidenceFullscreen() ? 20 : 16;
		const FSlateFontInfo LineFont = UnchangedFont::Get("Regular", RecordFontSize);
		const float LineHeight = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->GetMaxCharacterHeight(LineFont);
		const float Pitch = LineHeight * RuledLineHeight;
		const float Past = -Px(9.0f);

		// line breaks are kept exactly as captured
		TArray<FString> Lines;
		E.RawText.ParseIntoArrayLines(Lines, !bKeepBlankLines);
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			const FString Rule = UUnchangedDeliverySubsystem::ReadRuleLine(E, Lines, i);
			if (bRuled && Rule.IsEmpty())
			{
				Into.AddSlot().AutoHeight()
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					.Padding(Past, 0.0f)
					[
						SNew(SUnchangedRuledLines).Pitch(Pitch).First(LineHeight + 3.0f).Color(PaperRule)
					]
					+ SOverlay::Slot()
					[
						SNew(STextBlock).Font(LineFont).ColorAndOpacity(PaperInk).AutoWrapText(true)
						.LineHeightPercentage(RuledLineHeight)
						// an empty line of the record is an empty rule of the pad
						.Text(FText::FromString(Lines[i].IsEmpty() ? FString(TEXT(" ")) : Lines[i]))
					]
				];
				continue;
			}
			if (Rule.IsEmpty())
			{
				AddPlainTo(Into, Lines[i], 16, 7.0f);
				continue;
			}
			Into.AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, bRuled ? 0.0f : (IsEvidenceFullscreen() ? 10.5f : 7.0f))
			[
				MakeKeepRow(FloorId, Lines[i], Rule, E.ClaimedAuthor, Delivery->IsRuleKept(PlayerId, FloorId, Rule) ? Kept : Keep, RecordFontSize, true, false)
			];
			if (bRuled)
			{
				// a line with its "담기" beside it is as tall as its button: the rule goes under the row
				Into.AddSlot().AutoHeight().Padding(Past, 3.0f, Past, 6.0f)
				[
					SNew(SBox).HeightOverride(2.0f)
					[
						SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(PaperRule)
					]
				];
			}
		}
		if (bRuled)
		{
			Into.AddSlot().AutoHeight().Padding(Past, 0.0f, Past, 8.0f)
			[
				SNew(SBox).HeightOverride(Pitch)
				[
					SNew(SUnchangedRuledLines).Pitch(Pitch).First(LineHeight + 3.0f).Color(PaperRule)
				]
			];
		}

		// under the sheet, small: what the company has on file for whoever signed it, and the record's number. A torn page names nobody
		if (bHeader)
		{
			const FString Filed = E.Medium == EUnchangedEvidenceMedium::TornPage ? FString() : UnchangedTeams::CompanyRecord(E.ClaimedAuthor);
			AddSmallTo(Into, Filed.IsEmpty() ? E.EvidenceId.ToString() : FString::Printf(TEXT("%s  ·  %s"), *Filed, *E.EvidenceId.ToString()), 0.0f);
		}
	};
	const auto MakePaper = [this](const TSharedRef<SWidget>& Content) -> TSharedRef<SWidget>
	{
		return SNew(SBorder)
			// a sheet of paper, not a card: its corners are barely rounded
			.BorderImage(Box(Paper, Px(2.0f)))
			.Padding(FMargin(Px(13.0f), Px(12.0f)))
			[
				Content
			];
	};

	// --- what the list on the left holds ---

	// Thumb: 0 a sheet of paper, 1 a picture, 2 the player's own cases. A row with no key is a heading.
	// OrderKey is what the row's place in the list is kept under. A board keeps the same one when a second photo of it
	// turns its row from a single record into a pair, so the row stays where the player put it
	struct FIndexRow { FString Key; FString OrderKey; FString Title; FString Small; FString Preview; FString SearchText; int32 Thumb = 0; };
	const auto RecordRow = [&](const FUnchangedEvidence& E)
	{
		FIndexRow Row;
		Row.Key = TEXT("id:") + E.EvidenceId.ToString();
		Row.OrderKey = Row.Key;
		Row.Title = E.FoundAt;
		Row.Small = E.Medium == EUnchangedEvidenceMedium::TornPage
			? FString::Printf(TEXT("%s · %s"), *E.FoundAt, MediumName(E))
			: FString::Printf(TEXT("%s · %s"), *E.FoundAt, *E.ClaimedAuthor);
		// Show actual captured text rather than an invented title or a solution to the clue.
		TArray<FString> Lines;
		E.RawText.ParseIntoArrayLines(Lines, true);
		for (FString Line : Lines)
		{
			Line.TrimStartAndEndInline();
			if (Line.IsEmpty() || Line.StartsWith(TEXT("현장 보고")) || Line.StartsWith(TEXT("위치:"))) continue;
			if (!Row.Preview.IsEmpty()) Row.Preview += TEXT("  ·  ");
			Row.Preview += Line;
			if (Row.Preview.Len() >= 65) break;
		}
		// The words on the note identify it; location remains visible underneath. No inferred rule labels.
		if (!Row.Preview.IsEmpty())
		{
			Row.Title = Row.Preview.Len() > 52 ? Row.Preview.Left(52) + TEXT("…") : Row.Preview;
			Row.Preview.Empty();
		}
		if (E.Medium == EUnchangedEvidenceMedium::FloorMap) Row.Title = FString(MediumName(E)) + TEXT(" · ") + E.FoundAt;
		Row.SearchText = E.FoundAt + TEXT(" ") + E.ClaimedAuthor + TEXT(" ") + E.RawText;
		Row.Thumb = GetEvidenceBrush(E.EvidenceId) ? 1 : 0;
		return Row;
	};

	// the floor's own records: notices first. Photos of one board taken on different days are one row, and open next to
	// each other, oldest on the left, so they are compared by looking across rather than by scrolling up and down
	TArray<FIndexRow> Rows;
	TMap<FString, const FUnchangedObservation*> Cases;
	TArray<FString> Places;
	TMap<FString, TArray<const FUnchangedEvidence*>> ByPlace;
	for (const FUnchangedEvidence& E : Delivery->GetCapturedEvidence())
	{
		if (E.AppliesToFloor == FloorId && E.Medium == EUnchangedEvidenceMedium::PostedNotice)
		{
			// by the board it hung on, not by how the record describes the spot: the same board scratched up the next day
			// is described differently, and it is exactly the pair that has to be read together
			const FName Board = Delivery->GetBoardPlace(E.EvidenceId);
			const FString Place = Board.IsNone() ? E.FoundAt : Board.ToString();
			Places.AddUnique(Place);
			ByPlace.FindOrAdd(Place).Add(&E);
		}
	}
	for (const FString& Place : Places)
	{
		TArray<const FUnchangedEvidence*>& Photos = ByPlace[Place];
		Photos.StableSort([](const FUnchangedEvidence& A, const FUnchangedEvidence& B) { return A.CapturedDay < B.CapturedDay; });

		FIndexRow Row = RecordRow(*Photos[0]);
		if (Photos.Num() >= 2)
		{
			Row.Key = TEXT("place:") + Place;
			Row.Small = FString::Printf(TEXT("%s · 같은 자리 사진 %d장"), *Photos[0]->FoundAt, Photos.Num());
			Row.Thumb = 0;
			for (int32 i = 1; i < Photos.Num(); ++i) Row.SearchText += TEXT(" ") + Photos[i]->RawText;
		}
		Row.OrderKey = TEXT("place:") + Place;
		Rows.Add(Row);
	}
	for (const FUnchangedEvidence& E : Delivery->GetCapturedEvidence())
	{
		if (E.AppliesToFloor == FloorId && E.Medium != EUnchangedEvidenceMedium::PostedNotice)
		{
			Rows.Add(RecordRow(E));
		}
	}

	// what the player went through comes last, all together under its own heading, wherever the records were dragged
	TArray<FIndexRow> CaseRows;
	for (const FUnchangedObservation& Case : Delivery->GetObservations())
	{
		if (Case.PlayerId != PlayerId || Case.FloorId != FloorId
			|| (Case.Outcome != EUnchangedOutcome::Delivered && Case.Outcome != EUnchangedOutcome::Harmed)) continue;
		FIndexRow Row;
		Row.Key = FString::Printf(TEXT("case:%d"), Case.EventId);
		Row.OrderKey = Row.Key;
		Row.Title = UnchangedReview::DescribeAsMemory(Case, Delivery->GetDoors()).ToString();
		Row.Small = FString::Printf(TEXT("겪은 사례 · %d일차"), Case.Day);
		Row.SearchText = Row.Small + TEXT(" ") + Row.Title;
		Row.Thumb = 2;
		Cases.Add(Row.Key, &Case);
		CaseRows.Add(MoveTemp(Row));
	}
	for (const FUnchangedEvidence& E : Delivery->GetCapturedEvidence())
	{
		if (!E.AppliesToFloor.IsNone()) continue;
		FIndexRow Row = RecordRow(E);
		Row.Small = FString(MediumName(E)) + TEXT(" · ") + Row.Small;
		Row.SearchText = Row.Small + TEXT(" ") + Row.SearchText;
		Rows.Add(MoveTemp(Row));
	}

	// then the way the player dragged them. A record taken since is not in that order and stays at the end
	const TArray<FString> Saved = Delivery->GetEvidenceOrder(PlayerId, FloorId);
	if (Saved.Num() > 0)
	{
		Rows.StableSort([&Saved](const FIndexRow& A, const FIndexRow& B)
		{
			const int32 PlaceA = Saved.IndexOfByKey(A.OrderKey);
			const int32 PlaceB = Saved.IndexOfByKey(B.OrderKey);
			return (PlaceA == INDEX_NONE ? MAX_int32 : PlaceA) < (PlaceB == INDEX_NONE ? MAX_int32 : PlaceB);
		});
	}
	const int32 FirstCaseRow = CaseRows.Num() > 0 ? Rows.Num() : INDEX_NONE;
	Rows.Append(MoveTemp(CaseRows));
	for (const FIndexRow& Row : Rows)
	{
		OrderKeys.Add(Row.OrderKey);
	}

	EvidenceSearchItems.Reset();
	for (const FIndexRow& Row : Rows)
	{
		EvidenceSearchItems.Add(Row.SearchText);
	}

	// the choice falls back to the first record when the floor changes or the chosen one is gone
	FString First;
	bool bChosenShown = false;
	for (const FIndexRow& Row : Rows)
	{
		if (!Row.Key.IsEmpty())
		{
			First = First.IsEmpty() ? Row.Key : First;
			bChosenShown |= Row.Key == SelectedEvidence;
		}
	}
	if (!bChosenShown)
	{
		SelectedEvidence = First;
	}

	// what is set to be read together, in the order of the list. A row that is gone leaves the set
	TArray<FString> Together;
	{
		TArray<FString>& Chosen = TogetherKeys.FindOrAdd(FloorId);
		for (const FIndexRow& Row : Rows)
		{
			if (!Row.Key.IsEmpty() && Chosen.Contains(Row.Key))
			{
				Together.Add(Row.Key);
			}
		}
		Chosen = Together;
	}

	// the line that shows where a dragged row would land. Gap counts the floor's records: 0 is above the first
	const auto MakeDropLine = [this](int32 Gap) -> TSharedRef<SWidget>
	{
		return SNew(SBox)
			.HeightOverride(Px(3.0f))
			.Padding(FMargin(Px(6.0f), Px(0.5f)))
			.Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SImage).Image(WhiteBrush())
				.ColorAndOpacity_Lambda([this, Gap]() { return FSlateColor(bDragging && DropIndex == Gap ? Tint : FLinearColor::Transparent); })
			];
	};

	for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
	{
		const FIndexRow& Row = Rows[RowIndex];
		// a small sheet stands for a record; a dark one for a picture or for what the player went through
		TSharedRef<SWidget> Thumb = SNullWidget::NullWidget;
		if (Row.Thumb == 0)
		{
			const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
			for (int32 i = 0; i < 4; ++i)
			{
				Lines->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(3.5f))
				[
					SNew(SBox).HeightOverride(Px(1.5f))
					[
						SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(PaperLine)
					]
				];
			}
			Thumb = SNew(SBorder).BorderImage(Box(Paper, Px(4.0f))).Padding(FMargin(Px(5.0f), Px(7.0f), Px(5.0f), 0.0f))
				[
					Lines
				];
		}
		else
		{
			Thumb = SNew(SImage).Image(Box(Row.Thumb == 1 ? Srgb(48, 60, 54) : Card2, Px(4.0f)));
		}

		const bool bChosen = Row.Key == SelectedEvidence;
		const FString Key = Row.Key;
		TSharedRef<SVerticalBox> Words = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(PadFont("Bold", 12.5f)).ColorAndOpacity(Text).AutoWrapText(true).Text(FText::FromString(Row.Title)).HighlightText_Lambda([this]() { return FText::FromString(EvidenceSearch); })
			];
		if (!Row.Small.IsEmpty())
		{
			Words->AddSlot().AutoHeight().Padding(0.0f, Px(1.0f), 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(PadFont("Regular", 11.0f)).ColorAndOpacity(Dim).AutoWrapText(true).Text(FText::FromString(Row.Small))
			];
		}
		if (!Row.Preview.IsEmpty())
		{
			Words->AddSlot().AutoHeight().Padding(0.0f, Px(4.0f), 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(PadFont("Regular", 11.5f)).ColorAndOpacity(Text.CopyWithNewOpacity(0.82f)).AutoWrapText(true)
				.Text(FText::FromString(Row.Preview))
			];
		}
		const FString SearchText = Row.SearchText.IsEmpty() ? Row.Title + TEXT(" ") + Row.Small : Row.SearchText;

		const TSharedRef<SHorizontalBox> Body = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, Px(9.0f), 0.0f)
			[
				SNew(SBox).WidthOverride(Px(28.0f)).HeightOverride(Px(35.0f))
				[
					Thumb
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				Words
			];

		// "비교": read this record beside the others that have theirs lit. A word, not a mark: the two small sheets that
		// stood here were not taken for a button. With one picked so far, that one says a second is wanted
		TSharedPtr<SWidget> TogetherButton;
		{
			const bool bTogether = Together.Contains(Key);
			TogetherButton = SNew(SBorder)
				.BorderImage(Pill(bTogether ? Tint : Card2))
				.Padding(FMargin(Px(9.0f), Px(4.0f)))
				.Cursor(EMouseCursor::Hand)
				.ToolTipText(LOCTEXT("EvidenceTogether", "비교"))
				.OnMouseButtonDown_Lambda([this, Key](const FGeometry&, const FPointerEvent&)
				{
					ToggleTogether(Key);
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Font(PadFont("Bold", 11.0f)).ColorAndOpacity(bTogether ? TintInk : Text).Text(LOCTEXT("EvidenceTogetherShort", "비교"))
				];
			Words->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, Px(5.0f), 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, Px(6.0f), 0.0f)
				[
					SNew(STextBlock).Font(PadFont("Bold", 10.5f)).ColorAndOpacity(Tint)
					.Visibility(bTogether && Together.Num() == 1 ? EVisibility::Visible : EVisibility::Collapsed)
					.Text(LOCTEXT("EvidencePickSecond", "한 장 더 선택"))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					TogetherButton.ToSharedRef()
				]
			];
		}

		const FSlateBrush* Rest = Box(bChosen ? Tint.CopyWithNewOpacity(0.18f) : FLinearColor::Transparent, Px(11.0f));
		// one of the floor's records: pressed and let go it is chosen, pressed and carried it moves up or down the list.
		// The row holds the mouse from the press, so it hears where the cursor went and where the button came up
		const FSlateBrush* Lifted = Box(Tint.CopyWithNewOpacity(0.1f), Px(11.0f), Tint.CopyWithNewOpacity(0.7f), 1.0f);
		const TSharedRef<TWeakPtr<SWidget>> Self = MakeShared<TWeakPtr<SWidget>>();
		const TSharedRef<SBorder> RowBorder = SNew(SBorder)
			.BorderImage_Lambda([this, Key, Lifted, Rest]() { return bDragging && DragKey == Key ? Lifted : Rest; })
			.ColorAndOpacity_Lambda([this, Key]() { return FLinearColor(1.0f, 1.0f, 1.0f, bDragging && DragKey == Key ? 0.35f : 1.0f); })
			.Padding(Px(7.0f))
			.Cursor(EMouseCursor::Hand)
			.OnMouseButtonDown_Lambda([this, Key, RowIndex, Self, Title = Row.Title](const FGeometry&, const FPointerEvent& Event)
			{
				if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
				{
					return FReply::Unhandled();
				}
				DragKey = Key;
				DragTitle = Title;
				DragFrom = RowIndex;
				DragStart = Event.GetScreenSpacePosition();
				bDragging = false;
				DropIndex = INDEX_NONE;

				const TSharedPtr<SWidget> Held = Self->Pin();
				return Held.IsValid() ? FReply::Handled().CaptureMouse(Held.ToSharedRef()) : FReply::Handled();
			})
			.OnMouseMove_Lambda([this, Key, RowIndex](const FGeometry& Geometry, const FPointerEvent& Event)
			{
				if (DragKey != Key || DragFrom != RowIndex || !Event.IsMouseButtonDown(EKeys::LeftMouseButton))
				{
					return FReply::Unhandled();
				}
				const FVector2D At = Event.GetScreenSpacePosition();
				if (!bDragging && FVector2D::Distance(At, DragStart) > FSlateApplication::Get().GetDragTriggerDistance())
				{
					bDragging = true;
				}
				if (bDragging)
				{
					DropIndex = FindDropIndex(At.Y);
				}
				return FReply::Handled();
			})
			.OnMouseButtonUp_Lambda([this, Key, RowIndex](const FGeometry&, const FPointerEvent& Event)
			{
				if (Event.GetEffectingButton() != EKeys::LeftMouseButton || DragKey != Key || DragFrom != RowIndex)
				{
					return FReply::Unhandled();
				}
				if (bDragging)
				{
					DropDraggedRow();
				}
				else if (Event.IsControlDown() || Event.IsShiftDown())
				{
					ToggleTogether(Key);
				}
				else
				{
					bEvidenceOverview = false;
					SelectedEvidence = Key;
					TogetherKeys.Remove(GetDraftFloor());
				}
				LetGoOfRow();
				NotebookSignature = 0;
				return FReply::Handled().ReleaseMouseCapture();
			})
			[
				Body
			];
		*Self = RowBorder;

		const TSharedRef<SVerticalBox> Holder = SNew(SVerticalBox)
			.Visibility_Lambda([this, SearchText]() { return EvidenceSearch.IsEmpty() || SearchText.Contains(EvidenceSearch, ESearchCase::IgnoreCase) ? EVisibility::Visible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, Px(10.0f), 0.0f, Px(2.0f))
			[
				SNew(SBox).Visibility(RowIndex == FirstCaseRow ? EVisibility::Visible : EVisibility::Collapsed)
				[
					MakeGroupLabel(LOCTEXT("EvidenceCasesGroup", "겪은 사례"))
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeDropLine(RowIndex)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				RowBorder
			];
		OrderBoxes.Add(Holder);
		OrderRows.Add(RowBorder);
		OrderTogether.Add(TogetherButton);
		EvidenceIndex->AddSlot().AutoHeight()
		[
			Holder
		];
		if (RowIndex == Rows.Num() - 1)
		{
			EvidenceIndex->AddSlot().AutoHeight()
			[
				MakeDropLine(Rows.Num())
			];
		}
	}

	EvidenceList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(10.0f))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Font(PadFont("Bold", 14.0f)).ColorAndOpacity(Text)
			.Text_Lambda([this]()
			{
				int32 Count = 0;
				for (const FString& Item : EvidenceSearchItems)
					if (EvidenceSearch.IsEmpty() || Item.Contains(EvidenceSearch, ESearchCase::IgnoreCase)) ++Count;
				return FText::Format(EvidenceSearch.IsEmpty() ? LOCTEXT("EvidenceRecordCount", "보관한 기록 {0}개")
					: LOCTEXT("EvidenceResultCount", "검색 결과 {0}개"), FText::AsNumber(Count));
			})
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).Visibility_Lambda([this]() { return EvidenceSearch.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
			[
				MakeClickable(LOCTEXT("EvidenceClearSearch", "검색 지우기"), [this]()
				{
					EvidenceSearchBox->SetText(FText::GetEmpty());
					NotebookSignature = 0;
				})
			]
		]
	];

	// Photos of the same board expand to their original sheets. A case keeps its
	// observation and its notebook action wherever the player places it.
	struct FSheet
	{
		const FUnchangedEvidence* Record;
		const FUnchangedObservation* Case;
	};
	const auto AppendSheets = [&](const FString& Key, TArray<FSheet>& Sheets)
	{
		if (const FUnchangedObservation* const* Case = Cases.Find(Key))
		{
			Sheets.Add({nullptr, *Case});
		}
		else if (Key.StartsWith(TEXT("place:")))
		{
			if (const auto* Photos = ByPlace.Find(Key.RightChop(6)))
				for (const FUnchangedEvidence* Photo : *Photos) Sheets.Add({Photo, nullptr});
		}
		else if (Key.StartsWith(TEXT("id:")))
		{
			for (const FUnchangedEvidence& E : Delivery->GetCapturedEvidence())
				if (E.EvidenceId == FName(*Key.RightChop(3))) { Sheets.Add({&E, nullptr}); break; }
		}
	};
	const auto AddSheet = [&](SVerticalBox& Into, const FSheet& Entry, bool bKeepBlanks, float Width, bool bHeader)
	{
		if (Entry.Record)
		{
			AddRecordTo(Into, *Entry.Record, bKeepBlanks, Width, bHeader);
			return;
		}
		const auto& Case = *Entry.Case;
		const FString Memory = UnchangedReview::DescribeAsMemory(Case, Delivery->GetDoors()).ToString();
		AddPlainTo(Into, FString::Printf(TEXT("겪은 사례 · %d일차"), Case.Day), 15, 5.0f);
		AddPlainTo(Into, FString::Printf(TEXT("현장 보고 · 탐사 %02d조"), UnchangedTeams::PlayerTeam), 11, 8.0f);
		Into.AddSlot().AutoHeight()
		[
			MakeKeepRow(FloorId, Memory, Memory, TEXT("겪은 일"), Delivery->IsRuleKept(PlayerId, FloorId, Memory) ? Kept : Keep, 14, true)
		];
	};

	// All captured records on this floor, in the same order as the list. The player can read and search without opening each one.
	if (bEvidenceOverview)
	{
		EvidenceList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(8.0f))
		[
			SNew(STextBlock).Font(PadFont("Bold", 12.5f)).ColorAndOpacity(Dim).AutoWrapText(true)
			.Text(LOCTEXT("EvidenceOverviewHelp", "두 기록의 ‘비교’를 누르면\n나란히 읽을 수 있습니다."))
		];
		for (const FIndexRow& Row : Rows)
		{
			TArray<FSheet> Records;
			AppendSheets(Row.Key, Records);
			for (const FSheet& Record : Records)
			{
				// Floor plans and company papers are searchable sheets too.
				const TSharedRef<SVerticalBox> Sheet = SNew(SVerticalBox);
				Sheet->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, Px(6.0f), 0.0f)
					[
						SNew(STextBlock).Font(PadFont("Bold", 10.5f)).ColorAndOpacity(Tint)
						.Visibility(Together.Num() == 1 && Together.Contains(Row.Key) ? EVisibility::Visible : EVisibility::Collapsed)
						.Text(LOCTEXT("EvidencePickSecond", "한 장 더 선택"))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						MakeClickable(LOCTEXT("EvidenceTogetherShort", "비교"),
							[this, Key = Row.Key]() { ToggleTogether(Key); }, Together.Contains(Row.Key) ? EPillTone::Tint : EPillTone::Neutral)
					]
				];
				AddSheet(*Sheet, Record, false, 400.0f, true);
				const FString SearchText = Row.SearchText;
				EvidenceList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(10.0f))
				[
					SNew(SBox)
					.Visibility_Lambda([this, SearchText]() { return EvidenceSearch.IsEmpty() || SearchText.Contains(EvidenceSearch, ESearchCase::IgnoreCase) ? EVisibility::Visible : EVisibility::Collapsed; })
					[
						MakePaper(Sheet)
					]
				];
			}
		}
		return;
	}

	// --- the records set to be read together ---

	TArray<FSheet> Shown;
	if (Together.Num() >= 2)
	{
		for (const FString& Key : Together) AppendSheets(Key, Shown);
	}
	if (Shown.Num() >= 2)
	{
		TogetherShown = Shown.Num();
		// side by side is two sheets and no more; a third goes on under the others, and which two go side by side again
		// is the player's to choose (by taking the rest off)
		const bool bPair = Shown.Num() == 2;
		const bool bSideBySide = bPair && bTogetherSideBySide;
		const auto KeepMode = [this](int32 Which, TSharedRef<SWidget> Button) { TogetherModeButtons[Which] = Button; return Button; };

		EvidenceList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(8.0f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(PadFont("Bold", 12.5f)).ColorAndOpacity(Dim)
				.Text(FText::Format(LOCTEXT("EvidenceTogetherCount", "비교 {0}장"), Shown.Num()))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(4.0f), 0.0f, 0.0f, 0.0f)
			[
				SNew(SBox).Visibility(bPair ? EVisibility::Visible : EVisibility::Collapsed)
				[
					KeepMode(0, MakeClickable(LOCTEXT("EvidenceSideBySide", "나란히"), [this]()
					{
						bTogetherSideBySide = true;
						NotebookSignature = 0;
					}, bSideBySide ? EPillTone::Tint : EPillTone::Neutral))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(4.0f), 0.0f, 0.0f, 0.0f)
			[
				KeepMode(1, MakeClickable(LOCTEXT("EvidenceStacked", "위아래"), [this]()
				{
					bTogetherSideBySide = false;
					NotebookSignature = 0;
				}, bSideBySide ? EPillTone::Neutral : EPillTone::Tint))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Px(10.0f), 0.0f, 0.0f, 0.0f)
			[
				MakeClickable(LOCTEXT("EvidenceTogetherOff", "모두 끄기"), [this, FloorId]()
				{
					TogetherKeys.Remove(FloorId);
					NotebookSignature = 0;
				})
			]
		];

		if (!bPair)
		{
			EvidenceList->AddSlot().AutoHeight().Padding(Px(2.0f), 0.0f, 0.0f, Px(8.0f))
			[
				SNew(STextBlock).Font(PadFont("Regular", 11.5f)).ColorAndOpacity(Dim).AutoWrapText(true)
				.Text(LOCTEXT("EvidencePairHint", "나란히는 두 장까지다. [비교]를 두 장만 남기면 나란히 놓인다."))
			];
		}
		if (!bSideBySide)
		{
			// one under the other on one sheet, in the order of the list: torn pieces put back together
			const TSharedRef<SVerticalBox> Sheet = SNew(SVerticalBox);
			for (int32 i = 0; i < Shown.Num(); ++i)
			{
				if (i > 0)
				{
					Sheet->AddSlot().AutoHeight().Padding(0.0f, Px(1.0f), 0.0f, Px(4.0f))
					[
						SNew(SBox).HeightOverride(1.0f)
						[
							SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(PaperLine)
						]
					];
				}
				AddSheet(*Sheet, Shown[i], false, SheetWidth, false);
			}
			EvidenceList->AddSlot().AutoHeight()
			[
				MakePaper(Sheet)
			];
			return;
		}

		// side by side: the two, each on its own sheet, sharing the width
		const bool bShareWidth = true;
		const TSharedRef<SHorizontalBox> Sheets = SNew(SHorizontalBox);
		for (int32 i = 0; i < Shown.Num(); ++i)
		{
			const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
			AddSheet(*Column, Shown[i], true, PairWidth, true);
			const FMargin Gap(i == 0 ? 0.0f : Px(8.0f), 0.0f, 0.0f, 0.0f);
			if (bShareWidth)
			{
				Sheets->AddSlot().FillWidth(1.0f).VAlign(VAlign_Top).Padding(Gap)
				[
					MakePaper(Column)
				];
			}
			else
			{
				Sheets->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(Gap)
				[
					SNew(SBox).WidthOverride(PairWidth + Px(26.0f))
					[
						MakePaper(Column)
					]
				];
			}
		}
		if (bShareWidth)
		{
			EvidenceList->AddSlot().AutoHeight()
			[
				Sheets
			];
		}
		else
		{
			EvidenceList->AddSlot().AutoHeight()
			[
				SNew(SScrollBox).Orientation(Orient_Horizontal)
				+ SScrollBox::Slot()
				[
					Sheets
				]
			];
		}
		return;
	}

	// how to get two on the table, said once above the single sheet
	if (OrderKeys.Num() >= 2)
	{
		EvidenceList->AddSlot().AutoHeight().Padding(Px(2.0f), 0.0f, 0.0f, Px(8.0f))
		[
			SNew(STextBlock).Font(PadFont("Regular", 11.5f)).ColorAndOpacity(Dim).AutoWrapText(true)
			.Text(LOCTEXT("EvidenceTogetherHint", "목록에서 [비교]를 두 장 고르면 나란히 놓고 볼 수 있다. 줄을 끌면 순서가 바뀐다."))
		];
	}

	// --- the chosen one, on a sheet of paper ---

	const TSharedRef<SVerticalBox> Sheet = SNew(SVerticalBox);
	EvidenceList->AddSlot().AutoHeight()
	[
		MakePaper(Sheet)
	];

	if (const FUnchangedObservation* const* Case = Cases.Find(SelectedEvidence))
	{
		AddSheet(*Sheet, {nullptr, *Case}, false, SheetWidth, true);
		return;
	}

	if (SelectedEvidence.StartsWith(TEXT("place:")))
	{
		const TArray<const FUnchangedEvidence*>* Photos = ByPlace.Find(SelectedEvidence.RightChop(6));
		if (!Photos)
		{
			return;
		}
		AddPlainTo(*Sheet, FString::Printf(TEXT("같은 자리에서 찍은 사진 %d장  ·  %s"), Photos->Num(), *(*Photos)[0]->FoundAt), 11, 4.0f);

		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		const float ColumnWidth = Photos->Num() == 2 ? 258.0f : 300.0f;
		for (const FUnchangedEvidence* Photo : *Photos)
		{
			const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
			AddRecordTo(*Column, *Photo, true, ColumnWidth, true);
			Row->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 14.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(ColumnWidth)
				[
					Column
				]
			];
		}
		Sheet->AddSlot().AutoHeight()
		[
			SNew(SScrollBox).Orientation(Orient_Horizontal)
			+ SScrollBox::Slot()
			[
				Row
			]
		];
		return;
	}

	for (const FUnchangedEvidence& E : Delivery->GetCapturedEvidence())
	{
		if (TEXT("id:") + E.EvidenceId.ToString() == SelectedEvidence)
		{
			AddRecordTo(*Sheet, E, false, SheetWidth, true);
			return;
		}
	}
}

TSharedRef<SWidget> SUnchangedHud::MakeRulebookPage()
{
	return SNew(SBox)
		.Visibility_Lambda([this]()
		{
			const AUnchangedPlayerController* PC = Controller.Get();
			return PC && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Rulebook ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.Padding(FMargin(Px(22.0f), Px(12.0f), Px(22.0f), Px(22.0f)))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
			[
				MakePageHeader(LOCTEXT("PageRulebookName", "규칙집"))
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SAssignNew(RulebookList, SVerticalBox)
				]
			]
		];
}

void SUnchangedHud::RebuildRulebookList()
{
	RulebookList->ClearChildren();

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return;
	}

	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	const TArray<FUnchangedKeptRule> Rules = Delivery->GetKeptRules(PlayerId);
	if (Rules.Num() == 0)
	{
		RulebookList->AddSlot().AutoHeight().Padding(Px(4.0f), Px(6.0f), 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(PadFont("Regular", 14.0f)).ColorAndOpacity(Dim).AutoWrapText(true)
			.Text(LOCTEXT("RulebookEmpty", "비어 있다. 증거와 추론에서 맞다고 본 것을 담으면 여기에 층별로 모인다."))
		];
		return;
	}

	// the floor underfoot comes first, so the page answers what applies here without scrolling
	TArray<FName> Floors = GetNotebookFloors();
	Floors.StableSort([Delivery, PC](const FName& A, const FName& B)
	{
		const FUnchangedFloorDefinition* FloorA = Delivery->FindFloor(A);
		return FloorA && FloorA->FloorNumber == PC->GetCurrentFloorNumber();
	});

	const FText Remove = LOCTEXT("RulebookRemove", "빼기");
	for (const FName FloorId : Floors)
	{
		const FUnchangedFloorDefinition* Floor = Delivery->FindFloor(FloorId);
		const int32 Number = Floor ? Floor->FloorNumber : 0;

		// one card to a floor, a line between its rules
		const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
		int32 LineCount = 0;
		for (const FUnchangedKeptRule& Rule : Rules)
		{
			if (Rule.FloorId != FloorId)
			{
				continue;
			}
			if (LineCount++ > 0)
			{
				Lines->AddSlot().AutoHeight().Padding(Px(14.0f), 0.0f, 0.0f, 0.0f)
				[
					SNew(SBox).HeightOverride(1.0f)
					[
						SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(Sep)
					]
				];
			}
			Lines->AddSlot().AutoHeight().Padding(Px(14.0f), Px(9.0f))
			[
				MakeKeepRow(FloorId, Rule.Text, Rule.Text, Rule.Source, Remove, 15, false)
			];
		}
		if (LineCount == 0)
		{
			continue;
		}

		const FString Name = Number == 1 ? FString(TEXT("1층·엘리베이터·계단")) : FString::Printf(TEXT("%d층"), Number);
		const FString Heading = Number == PC->GetCurrentFloorNumber() ? Name + TEXT("  ·  지금 있는 층") : Name;
		RulebookList->AddSlot().AutoHeight()
		[
			MakeGroupLabel(FText::FromString(Heading))
		];
		RulebookList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, Px(6.0f))
		[
			MakeGroup(Lines)
		];
	}
}

TSharedRef<SWidget> SUnchangedHud::MakeTextAction(const FText& Label, TFunction<void()> OnClick)
{
	return SNew(SBorder)
		.BorderImage(Pill(PaperChip))
		.Padding(FMargin(Px(8.0f), Px(1.0f)))
		.Cursor(EMouseCursor::Hand)
		.OnMouseButtonDown_Lambda([OnClick](const FGeometry&, const FPointerEvent&)
		{
			OnClick();
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Bold", 11)).ColorAndOpacity(PaperDim).Text(Label)
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeNotebookEntry(const FUnchangedNotebookEntry& E)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const FString Summary = UnchangedReview::DescribeHypothesis(E.Hypothesis).ToString();
	const FString Title = E.Hypothesis.Text.IsEmpty() ? Summary : E.Hypothesis.Text;

	const int32 Number = E.Number;
	const bool bStruck = E.bStruckOut;
	const bool bWrong = E.Result.Verdict == EUnchangedReviewVerdict::Contradicted;
	const FName FloorId = E.Hypothesis.FloorId;
	const bool bKept = Delivery && Delivery->IsRuleKept(E.PlayerId, FloorId, Title);
	const TWeakObjectPtr<AUnchangedPlayerController> WeakPC = Controller;

	// the verdict is read off the card's edge and its tag before the sentence under it
	const FLinearColor Strip = bWrong ? Red : E.Result.Verdict == EUnchangedReviewVerdict::Consistent ? Green : Grey;
	const FText VerdictTag = bWrong ? LOCTEXT("VerdictWrong", "맞지 않음")
		: E.Result.Verdict == EUnchangedReviewVerdict::Consistent ? LOCTEXT("VerdictConsistent", "어긋남 없음")
		: E.Result.Verdict == EUnchangedReviewVerdict::InsufficientData ? LOCTEXT("VerdictInsufficient", "근거 부족")
		: FText::GetEmpty();

	// the first line of the explanation is the answer; the rest are the memories behind it
	const FString Explanation = E.Result.Explanation.ToString();
	FString Answer = Explanation;
	FString Memories;
	Explanation.Split(TEXT("\n"), &Answer, &Memories);

	TSharedRef<SHorizontalBox> SentenceRow = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
			.Padding(0.0f)
			.Cursor(EMouseCursor::Hand)
			.OnMouseButtonDown_Lambda([this, Number](const FGeometry&, const FPointerEvent&)
			{
				if (OpenEntries.Remove(Number) == 0)
				{
					OpenEntries.Add(Number);
				}
				NotebookSignature = 0;
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Font(UnchangedFont::Get("Bold", 17)).AutoWrapText(true)
				.ColorAndOpacity(bStruck ? RedPencil.CopyWithNewOpacity(0.75f) : PenInk)
				.StrikeBrush(bStruck ? &StrikeLineBrush : nullptr)
				.Text(FText::FromString(Title))
			]
		];

	if (bStruck)
	{
		SentenceRow->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Bold", 18)).ColorAndOpacity(RedPencil)
			.RenderTransform(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(-8.0f))))
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			.Text(LOCTEXT("NotebookNo", "아니다"))
		];
	}

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SentenceRow
		];

	if (OpenEntries.Contains(Number))
	{
		Body->AddSlot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Regular", 12)).ColorAndOpacity(PaperInk.CopyWithNewOpacity(0.65f)).AutoWrapText(true)
			.Text(FText::Format(LOCTEXT("NotebookRead", "태블릿이 읽은 것: {0}"), FText::FromString(Summary)))
		];
	}

	TSharedRef<SHorizontalBox> AnswerRow = SNew(SHorizontalBox);
	if (!VerdictTag.IsEmpty())
	{
		AnswerRow->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 8.0f, 0.0f)
		[
			SNew(SBorder)
			.BorderImage(Box(Strip, Px(5.0f)))
			.Padding(FMargin(Px(6.0f), Px(1.0f)))
			[
				SNew(STextBlock).Font(UnchangedFont::Get("Bold", 11)).ColorAndOpacity(FLinearColor::White).Text(VerdictTag)
			]
		];
	}
	AnswerRow->AddSlot().FillWidth(1.0f).VAlign(VAlign_Center)
	[
		SNew(STextBlock).Font(UnchangedFont::Get("Bold", 14)).ColorAndOpacity(bWrong ? RedPencil : PaperInk).AutoWrapText(true)
		.Text(FText::FromString(Answer))
	];
	Body->AddSlot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
	[
		AnswerRow
	];

	if (!Memories.IsEmpty())
	{
		// what the tablet remembered lies under a line of its own
		Body->AddSlot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 4.0f)
		[
			SNew(SBox).HeightOverride(1.0f)
			[
				SNew(SImage).Image(WhiteBrush()).ColorAndOpacity(PaperLine)
			]
		];
		Body->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Regular", 13)).ColorAndOpacity(PaperDim).AutoWrapText(true)
			.Text(FText::FromString(Memories))
		];
	}

	// a line that was drawn and then taken back still leaves its mark
	if (E.StrikeEdits > (bStruck ? 1 : 0))
	{
		const FText Mark = bStruck ? LOCTEXT("NotebookRestruck", "지웠다가 다시 그었다.")
			: E.StrikeEdits > 2 ? LOCTEXT("NotebookErasedMany", "긋고 지운 자국이 여러 겹이다.")
			: LOCTEXT("NotebookErased", "그었던 줄을 지운 자국이 남아 있다.");
		Body->AddSlot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(UnchangedFont::Get("Italic", 11)).ColorAndOpacity(PaperInk.CopyWithNewOpacity(0.45f)).Text(Mark)
		];
	}

	TSharedRef<SHorizontalBox> Actions = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f)
		[
			SNew(SSpacer)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
		[
			MakeTextAction(bKept ? LOCTEXT("NotebookKept", "규칙집에 담김") : LOCTEXT("NotebookKeep", "규칙집에 담기"), [WeakPC, FloorId, Title, bKept]()
			{
				if (AUnchangedPlayerController* PC = WeakPC.Get())
				{
					PC->SetRuleKept(FloorId, Title, TEXT("추론"), !bKept);
				}
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
		[
			MakeTextAction(bStruck ? LOCTEXT("NotebookUnstrike", "줄 지우기") : LOCTEXT("NotebookStrike", "줄 긋기"), [WeakPC, Number, bStruck]()
			{
				if (AUnchangedPlayerController* PC = WeakPC.Get())
				{
					PC->SetNotebookStruck(Number, !bStruck);
				}
			})
		];

	if (OpenEntries.Contains(Number))
	{
		Actions->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
		[
			MakeTextAction(LOCTEXT("NotebookRewrite", "다시 적기"), [this, Title]()
			{
				if (HypothesisBox.IsValid())
				{
					HypothesisBox->SetText(FText::FromString(Title));
					FocusHypothesisBox();
				}
			})
		];
	}

	Actions->AddSlot().AutoWidth()
	[
		MakeTextAction(LOCTEXT("NotebookDelete", "지우기"), [WeakPC, Number]()
		{
			if (AUnchangedPlayerController* PC = WeakPC.Get())
			{
				PC->DeleteNotebookEntry(Number);
			}
		})
	];

	Body->AddSlot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)
	[
		Actions
	];

	// the coloured card shows as a band down the left edge of the paper laid over it
	return SNew(SBorder)
		.BorderImage(Box(Strip, Px(13.0f)))
		.Padding(FMargin(Px(5.0f), 0.0f, 0.0f, 0.0f))
		[
			SNew(SBorder)
			.BorderImage(Box(Paper, FVector4(0.0f, Px(13.0f), Px(13.0f), 0.0f), FLinearColor::Transparent, 0.0f))
			.Padding(FMargin(Px(11.0f), Px(10.0f), Px(12.0f), Px(9.0f)))
			[
				Body
			]
		];
}

EVisibility SUnchangedHud::GetManualSlotsVisibility() const
{
	return !UnchangedLlm::IsEnabled() || DraftRead == EDraftRead::Failed || IsReadSlow() ? EVisibility::Visible : EVisibility::Collapsed;
}

bool SUnchangedHud::IsReadSlow() const
{
	// a warm model answers in about three seconds and a cold one in about ten (Docs/측정/로컬LLM_평가_진행상태.md 5-7, 5-9)
	constexpr double SlowReadSeconds = 12.0;
	return DraftRead == EDraftRead::Reading && FPlatformTime::Seconds() - ReadStartSeconds > SlowReadSeconds;
}

void SUnchangedHud::FocusHypothesisBox()
{
	if (HypothesisBox.IsValid() && GetNotebookVisibility() == EVisibility::Visible)
	{
		FSlateApplication::Get().SetKeyboardFocus(HypothesisBox, EFocusCause::SetDirectly);
	}
}

void SUnchangedHud::ResetDraft()
{
	Draft = FUnchangedHypothesis();
	Draft.Claim = EUnchangedClaim::ConditionLeadsTo;
	LlmStatus = FText::GetEmpty();
	DraftRead = EDraftRead::None;
	ReadSentence.Reset();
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

	ResetDraft();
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
	if (DraftRead == EDraftRead::Reading && Sentence == ReadSentence && !IsReadSlow())
	{
		return;
	}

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

void SUnchangedHud::SetNotebookDraft(const FString& Sentence, bool bEnter)
{
	if (HypothesisBox.IsValid())
	{
		HypothesisBox->SetText(FText::FromString(Sentence));
	}
	if (bEnter)
	{
		OnHypothesisCommitted(FText::FromString(Sentence), ETextCommit::OnEnter);
	}
}

void SUnchangedHud::ShowHowEntriesWereRead(int32 Count)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return;
	}
	const TArray<FUnchangedNotebookEntry> Entries = Delivery->GetNotebook(UUnchangedDeliverySubsystem::GetPlayerId(PC));
	for (int32 i = FMath::Max(0, Entries.Num() - Count); i < Entries.Num(); ++i)
	{
		OpenEntries.Add(Entries[i].Number);
	}
	NotebookSignature = 0;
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
	ResetDraft();
	DraftRead = EDraftRead::Reading;
	ReadSentence = Sentence;
	ReadStartSeconds = FPlatformTime::Seconds();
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
			Hud->DraftRead = EDraftRead::Failed;
			Hud->LlmStatus = LOCTEXT("LlmFailed", "태블릿이 문장을 읽지 못했다. 칸을 직접 고르고 '적는다'.");
			return;
		}

		// judged straight away: stopping here to ask for corrections read as the game refusing to answer.
		// the entry's summary line shows how the tablet read it
		Hud->WriteEntry(Sentence, FloorId, Slots);
		Hud->FocusHypothesisBox();
	});
}

namespace
{
	/** The tutorial steps (days 1 and 2, floor 2), in the order they come */
	enum class ETraining : uint8 { None, Ledger, Pickup, GoUp, Boards, Deliver, GoHome };

	ETraining CurrentTraining(const UUnchangedDeliverySubsystem* D, const AUnchangedPlayerController* PC)
	{
		if (!D || !PC)
		{
			return ETraining::None;
		}
		// From day 3 only the boards are told: a floor whose board has to be photographed before its cargo is taken
		// (day 4's scratched board on floor 3, and so on). The rest of the round is the player's own
		if (D->GetCurrentDay() > 2)
		{
			const int32 Here = PC->GetCurrentFloorNumber();
			return D->GetStage() == EUnchangedStage::Working && D->CountCarried(UUnchangedDeliverySubsystem::GetPlayerId(PC)) > 0
				&& D->GetTodayFloorNumbers().Contains(Here) && D->RequiresBoardPhotos(Here) && !D->HasCheckedBoards(Here, nullptr)
				? ETraining::Boards : ETraining::None;
		}
		if (!D->RequiresBoardPhotos(2))
		{
			return ETraining::None;
		}
		if (D->GetStage() == EUnchangedStage::DayDone)
		{
			return ETraining::GoHome;
		}
		if (D->GetCurrentDay() == 1 && D->FindEvidence(UUnchangedDeliverySubsystem::LedgerId) && !D->IsRecordCaptured(UUnchangedDeliverySubsystem::LedgerId))
		{
			return ETraining::Ledger;
		}
		if (D->CountCarried(UUnchangedDeliverySubsystem::GetPlayerId(PC)) == 0)
		{
			return D->HasPendingCargo() ? ETraining::Pickup : ETraining::None;
		}
		if (PC->GetCurrentFloorNumber() != 2)
		{
			return ETraining::GoUp;
		}
		return D->HasCheckedBoards(2, nullptr) ? ETraining::Deliver : ETraining::Boards;
	}
}

FText SUnchangedHud::GetTrainingStep() const
{
	const auto* D = GetDelivery();
	const auto* PC = Controller.Get();
	switch (CurrentTraining(D, PC))
	{
	case ETraining::Ledger: return LOCTEXT("TrainingLedger", "1층 관리실의 세대 대장 촬영");
	case ETraining::Pickup: return LOCTEXT("TrainingPickup", "1층 카운터에서 화물 수령");
	case ETraining::GoUp: return LOCTEXT("TrainingGoUp", "엘리베이터를 타고 2층으로");
	case ETraining::Boards:
	{
		const int32 Here = PC->GetCurrentFloorNumber();
		TArray<FString> Missing;
		D->HasCheckedBoards(Here, &Missing);
		return FText::Format(LOCTEXT("TrainingBoardPhoto", "{0}층 {1} 촬영"), FText::AsNumber(Here), FText::FromString(FString::Join(Missing, TEXT(" · "))));
	}
	case ETraining::Deliver:
	{
		TArray<FString> Rooms;
		const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
		for (const FUnchangedDelivery& Item : D->GetDeliveries())
		{
			if (Item.Status == EUnchangedDeliveryStatus::Carrying && Item.AssignedPlayer == PlayerId)
			{
				Rooms.Add(RoomOf(D, Item));
			}
		}
		return FText::Format(LOCTEXT("TrainingDeliver", "{0} 배송"), FText::FromString(FString::Join(Rooms, TEXT(", "))));
	}
	case ETraining::GoHome: return LOCTEXT("TrainingGoHome", "1층 현관으로 퇴근");
	default: return FText::GetEmpty();
	}
}

FText SUnchangedHud::GetTrainingHow() const
{
	const auto* PC = Controller.Get();
	const bool bRaised = PC && PC->IsCameraRaised();
	switch (CurrentTraining(GetDelivery(), PC))
	{
	case ETraining::Ledger:
	case ETraining::Boards:
		return bRaised
			? LOCTEXT("TrainingHowShutter", "화면 가운데에 두고 좌클릭으로 찍습니다. 찍은 글은 태블릿(Tab) 증거에 남습니다.")
			: LOCTEXT("TrainingHowCamera", "C로 카메라를 들고, 화면 가운데에 두고 좌클릭으로 찍습니다.");
	case ETraining::Pickup: return LOCTEXT("TrainingHowPickup", "카운터 위 상자를 바라보고 E. 받은 화물의 송장은 G로 봅니다.");
	case ETraining::GoUp: return LOCTEXT("TrainingHowGoUp", "엘리베이터 앞 호출 버튼을 E로 누르고, 안에서 버튼 패널을 E로 누릅니다.");
	case ETraining::Deliver: return LOCTEXT("TrainingHowDeliver", "문 앞에서 게시판 수칙대로. R로 노크하고, F로 화물을 문 앞에 둡니다.");
	case ETraining::GoHome: return LOCTEXT("TrainingHowGoHome", "엘리베이터로 1층에 내려가 현관문을 E로 엽니다.");
	default: return FText::GetEmpty();
	}
}

FText SUnchangedHud::GetLocationText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return FText::FromString(FString::Printf(TEXT("FIELD OFFICE  /  %d일차  /  현재 위치 %d층"), GetDelivery() ? GetDelivery()->GetCurrentDay() : 1, PC ? PC->GetCurrentFloorNumber() : 1));
}

FText SUnchangedHud::GetCarryingText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	const int32 Carried = Delivery && PC ? Delivery->CountCarried(UUnchangedDeliverySubsystem::GetPlayerId(PC)) : 0;
	return Carried > 0 ? FText::Format(LOCTEXT("Carrying", "화물 {0}건 운반 중  ·  G 키: 송장 보기 (태블릿)"), FText::AsNumber(Carried)) : FText::GetEmpty();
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
	return PC && PC->GetLatestMessage(false, Speaker, Message) ? FText::FromString(GetSpeakerLabel(Speaker)) : FText::GetEmpty();
}

FText SUnchangedHud::GetSubtitleText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	EUnchangedSpeaker Speaker;
	FText Message;
	return PC && PC->GetLatestMessage(false, Speaker, Message) ? Message : FText::GetEmpty();
}

FText SUnchangedHud::GetFeltText() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	EUnchangedSpeaker Speaker;
	FText Message;
	return PC && PC->GetLatestMessage(true, Speaker, Message) ? Message : FText::GetEmpty();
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
		const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
		Out += FString::Printf(TEXT("%d일차 업무\n\n"), Delivery->GetCurrentDay());

		// the day's work in order; the company's checks first, so the tutorial needs no board text
		{
			int32 Done = 0, Total = 0;
			for (const FUnchangedDelivery& D : Delivery->GetDeliveries())
			{
				if (UnchangedWaybill::IsOnTablet(D, Delivery->GetCurrentDay(), PlayerId))
				{
					++Total;
					Done += D.Status == EUnchangedDeliveryStatus::Delivered ? 1 : 0;
				}
			}
			const auto Step = [&Out](bool bDone, const FString& What)
			{
				Out += FString::Printf(TEXT("%s  %s\n"), bDone ? TEXT("[완료]") : TEXT("[    ]"), *What);
			};
			Out += TEXT("오늘 할 일\n");
			if (Delivery->FindEvidence(UUnchangedDeliverySubsystem::LedgerId) && Delivery->GetCurrentDay() == 1)
			{
				Step(Delivery->IsRecordCaptured(UUnchangedDeliverySubsystem::LedgerId), TEXT("1층 관리실 세대 대장 촬영"));
			}
			Step(!Delivery->HasPendingCargo(), TEXT("1층 카운터에서 화물 수령"));
			for (const int32 Floor : Delivery->GetTodayFloorNumbers())
			{
				if (Delivery->RequiresBoardPhotos(Floor))
				{
					Step(Delivery->HasCheckedBoards(Floor), FString::Printf(TEXT("%d층 게시판·대피 안내도 촬영"), Floor));
				}
			}
			if (Delivery->IsFirstPairedFloorShift())
			{
				const bool bBothBoards = Delivery->IsRecordCaptured(Delivery->ResolveBoard(TEXT("F7_BOARD"))) && Delivery->IsRecordCaptured(Delivery->ResolveBoard(TEXT("F8_BOARD")));
				Step(bBothBoards, TEXT("7층과 8층 게시판 수칙 촬영"));
			}
			else
			{
				int32 Found = 0, Records = 0;
				Delivery->GetRecoveryProgress(Found, Records);
				if (Records > 0)
				{
					Step(Found == Records, FString::Printf(TEXT("%s층 탐사 기록부터 회수  %d / %d"), *Delivery->GetTodayFloorsLabel(), Found, Records));
				}
			}
			Step(Total > 0 && Done == Total, FString::Printf(TEXT("%s층 배송"), *Delivery->GetTodayFloorsLabel()) + (Total ? FString::Printf(TEXT("  %d / %d"), Done, Total) : FString()));
			Step(false, Delivery->GetCurrentDay() == Delivery->GetLastDay() ? TEXT("1층의 회수품을 지참하여 현관으로 귀환") : TEXT("1층 현관으로 퇴근"));
			Out += TEXT("\n");
		}

		// Only the listed parcels issued to this player today.
		for (const FUnchangedDelivery& D : Delivery->GetDeliveries())
		{
			if (!UnchangedWaybill::IsOnTablet(D, Delivery->GetCurrentDay(), PlayerId))
			{
				continue;
			}
			Out += FString::Printf(TEXT("%s   %s\n      화물 번호 %s · %s%s%s%s\n\n"), *RoomOf(Delivery, D), StatusText(D.Status),
				*D.CargoId.ToString(), *D.CargoDescription, D.bHeavy ? TEXT(" · 무거움") : TEXT(""),
				D.bFragile ? TEXT(" · 취급 주의") : TEXT(""), D.bToCounter ? TEXT(" · 요청 사항: 부재 시 관리실에 맡겨 주세요") : TEXT(""));
		}

		if (const int32 Received = Delivery->GetReceivedTotal(false); Received > 0)
		{
			Out += FString::Printf(TEXT("지금까지 받은 화물   %d건\n\n"), Received);
		}

		int32 Found = 0, Total = 0;
		Delivery->GetRecoveryProgress(Found, Total);
		if (Total > 0)
		{
			Out += FString::Printf(TEXT("탐사 기록 회수   %d / %d\n\n"), Found, Total);
		}

		break;
	}

	case ETabletPage::Messages:
	case ETabletPage::Records:
	case ETabletPage::Notebook:
	case ETabletPage::Rulebook:
	case ETabletPage::Controls:
		// these pages are widgets of their own
		break;

	}

	return FText::FromString(Out);
}

EVisibility SUnchangedHud::GetTargetVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	// nor under the menu and the hint window, which are drawn over the middle of the screen where it sits
	if (PC && (PC->IsCameraRaised() || PC->IsMenuOpen() || PC->IsDocumentOpen() || PC->IsTabletOpen()))
	{
		return EVisibility::Collapsed;
	}
	return GetTargetNameText().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible;
}

EVisibility SUnchangedHud::GetSubtitleVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	EUnchangedSpeaker Speaker;
	FText Message;
	return GetPlayVisibility() == EVisibility::HitTestInvisible && PC && PC->GetLatestMessage(false, Speaker, Message) && !Message.IsEmpty()
		? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetFeltVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	EUnchangedSpeaker Speaker;
	FText Message;
	if (GetPlayVisibility() != EVisibility::HitTestInvisible || !PC || !PC->GetLatestMessage(true, Speaker, Message) || Message.IsEmpty())
		return EVisibility::Collapsed;
	if (Speaker == EUnchangedSpeaker::Field && PC->IsTabletOpen() && PC->GetTabletPage() == ETabletPage::Messages)
		return EVisibility::Collapsed;
	return EVisibility::HitTestInvisible;
}

EVisibility SUnchangedHud::GetBannerVisibility() const
{
	return GetSubtitleVisibility();
}

EVisibility SUnchangedHud::GetTabletVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsTabletScreenReady() && GetPlayVisibility() == EVisibility::HitTestInvisible ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetMenuVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsMenuOpen() && HintView == EHintView::Closed && SettingsView == ESettingsView::Closed && Ask == EAsk::None ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

// --- the title, and the questions asked before something is lost ------------------

EVisibility SUnchangedHud::GetTitleVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsTitleOpen() && SettingsView == ESettingsView::Closed && Ask == EAsk::None ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

EVisibility SUnchangedHud::GetAskVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsMenuOrTitleOpen() && Ask != EAsk::None ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

FText SUnchangedHud::GetAskText() const
{
	return Ask == EAsk::NewRun ? LOCTEXT("AskNewRun", "지금까지의 근무 기록이 지워집니다.")
		: LOCTEXT("AskLeaveDay", "오늘 배송은 아침 상태로 돌아갑니다. 찍은 기록과 수첩은 남습니다.");
}

void SUnchangedHud::AnswerAsk(bool bYes)
{
	const EAsk Asked = Ask;
	Ask = EAsk::None;
	AUnchangedPlayerController* PC = Controller.Get();
	if (!bYes || !PC)
	{
		return;
	}
	switch (Asked)
	{
	case EAsk::NewRun:
		PC->NewRunFromTitle();
		break;
	case EAsk::ToTitle:
		PC->ReturnToTitle();
		break;
	case EAsk::Quit:
		PC->QuitFromMenu();
		break;
	default:
		break;
	}
}

void SUnchangedHud::LeaveRun(EAsk How)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	// Nothing of today is lost when the run is over, or when this run keeps no save at all (a bot's, or one started
	// past the title): no question then
	if (!UnchangedSave::IsKept() || (Delivery && Delivery->GetStage() == EUnchangedStage::Exited))
	{
		Ask = How;
		AnswerAsk(true);
		return;
	}
	Ask = How;
}

bool SUnchangedHud::StepBackFromAsk()
{
	if (Ask == EAsk::None)
	{
		return false;
	}
	Ask = EAsk::None;
	return true;
}

void SUnchangedHud::DriveTitle(int32 Action)
{
	AUnchangedPlayerController* PC = Controller.Get();
	if (!PC)
	{
		return;
	}
	switch (Action)
	{
	case 0:
		PC->ContinueFromTitle();
		break;
	case 1:
		Ask = EAsk::NewRun;
		AnswerAsk(true);
		break;
	default:
		Ask = EAsk::ToTitle;
		AnswerAsk(true);
		break;
	}
}

// --- the hint window -------------------------------------------------------------

EVisibility SUnchangedHud::GetHintVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsMenuOpen() && HintView != EHintView::Closed ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

void SUnchangedHud::ShowHintView(EHintView View, FName HintId)
{
	HintView = View;
	HintChosen = HintId;
	bHintsDirty = true;
}

void SUnchangedHud::OpenHints()
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return;
	}

	// Looking again at what was already opened asks nothing: once a place of this list has been opened, the window comes
	// up on the list, and every place not opened yet asks its own warning when it is chosen. With nothing opened here the
	// warning stands at the door. (Asking whenever anything in the list is new would ask every time, re-reading
	// included: the list always ends in a line that may never be opened)
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	TArray<FName> Rows = Delivery->GetListedHints(PlayerId, PC->GetCurrentFloorNumber());
	Rows.Add(UnchangedHints::LostId(PC->GetCurrentFloorNumber()));
	const bool bOpenedBefore = Rows.ContainsByPredicate([&](const FName HintId) { return Delivery->GetHintStep(PlayerId, HintId) > 0; });
	bHintWarned = false;
	ShowHintView(bOpenedBefore ? EHintView::List : EHintView::Warning);
}

void SUnchangedHud::ChooseHint(FName HintId)
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return;
	}

	if (Delivery->GetHintStep(UUnchangedDeliverySubsystem::GetPlayerId(PC), HintId) > 0)
	{
		// opened before: as far as it was read, and no warning
		ShowHintView(EHintView::Steps, HintId);
	}
	else if (bHintWarned)
	{
		// the warning at the door of the list covers the first new place opened after it
		bHintWarned = false;
		PC->RevealHint(HintId);
		ShowHintView(EHintView::Steps, HintId);
	}
	else
	{
		// every other first opening is asked about again
		ShowHintView(EHintView::Warning, HintId);
	}
}

void SUnchangedHud::AcceptHintWarning()
{
	if (HintView != EHintView::Warning)
	{
		return;
	}
	if (HintChosen.IsNone())
	{
		bHintWarned = true;
		ShowHintView(EHintView::List);
	}
	else if (AUnchangedPlayerController* PC = Controller.Get())
	{
		PC->RevealHint(HintChosen);
		ShowHintView(EHintView::Steps, HintChosen);
	}
}

void SUnchangedHud::ConfirmHintDefault()
{
	// the warning's default is to go back: to the list when a place was waiting behind it, to the menu otherwise
	if (HintView == EHintView::Warning)
	{
		ShowHintView(HintChosen.IsNone() ? EHintView::Closed : EHintView::List);
	}
}

bool SUnchangedHud::StepBackFromHints()
{
	switch (HintView)
	{
	case EHintView::Warning:
		ConfirmHintDefault();
		return true;
	case EHintView::Steps:
		ShowHintView(EHintView::List);
		return true;
	case EHintView::List:
		ShowHintView(EHintView::Closed);
		return true;
	default:
		return false;
	}
}

void SUnchangedHud::DriveHints(int32 Action, FName HintId)
{
	switch (Action)
	{
	case 0:
		OpenHints();
		break;
	case 1:
		AcceptHintWarning();
		break;
	case 2:
		ChooseHint(HintId);
		break;
	case 3:
		if (AUnchangedPlayerController* PC = Controller.Get(); PC && HintView == EHintView::Steps)
		{
			PC->RevealHint(HintChosen);
			bHintsDirty = true;
		}
		break;
	default:
		StepBackFromHints();
		break;
	}
}

void SUnchangedHud::RebuildHints()
{
	if (!HintBody.IsValid())
	{
		return;
	}
	HintBody->ClearChildren();

	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC || HintView == EHintView::Closed)
	{
		return;
	}

	const FSlateFontInfo SmallFont = UnchangedFont::Get("Regular", 12);
	const FSlateFontInfo BodyFont = UnchangedFont::Get("Regular", 15);
	const FSlateFontInfo StrongFont = UnchangedFont::Get("Bold", 17);
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);

	if (HintView == EHintView::Warning)
	{
		HintBody->AddSlot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 20.0f)
		[
			SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Text).AutoWrapText(true)
			.Text(LOCTEXT("HintWarning", "힌트로 안 것은 내가 알아낸 것으로 남지 않는다."))
		];
		HintBody->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 8.0f, 0.0f)
			[
				MakeMenuButton(LOCTEXT("HintBack", "돌아간다"), [this]() { ConfirmHintDefault(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				// never the default: seeing a hint takes a press meant for it
				MakeMenuButton(LOCTEXT("HintGoOn", "그래도 본다"), [this]() { AcceptHintWarning(); })
			]
		];
		HintBody->AddSlot().AutoHeight().Padding(4.0f, 10.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim)
			.Text(LOCTEXT("HintBackKeys", "Enter · Esc   돌아간다"))
		];
		return;
	}

	if (HintView == EHintView::List)
	{
		// The stuck places the player has met here, then the building's, and under them, always, the line for whoever does
		// not know which of these it is, or whether it is any of them
		const int32 FloorNumber = PC->GetCurrentFloorNumber();
		TArray<FName> Rows = Delivery->GetListedHints(PlayerId, FloorNumber);
		if (Rows.Num() == 0)
		{
			// not a hint, and not counted as one
			HintBody->AddSlot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 14.0f)
			[
				SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Dim).AutoWrapText(true)
				.Text(LOCTEXT("HintNothingYet", "이 층에서 아직 겪은 일이 없다. 게시판과 벽의 보고부터 찍는다."))
			];
		}
		else
		{
			HintBody->AddSlot().AutoHeight().Padding(4.0f, 0.0f, 0.0f, 8.0f)
			[
				SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim).Text(LOCTEXT("HintPick", "막힌 곳을 고른다"))
			];
		}
		Rows.Add(UnchangedHints::LostId(FloorNumber));

		// the last line stands under the scrolling list, not in it: on a floor with many places it was scrolled out of sight
		const TSharedRef<SVerticalBox> Places = SNew(SVerticalBox);
		const TSharedRef<SVerticalBox> LostLine = SNew(SVerticalBox);
		for (const FName HintId : Rows)
		{
			const bool bLost = UnchangedHints::IsLost(HintId);
			const FText Name = FText::FromString(UnchangedHints::ShownName(HintId));
			// a place opened before says how far, so it can be told from the ones that still ask. The last line has no answer to have seen
			const int32 Step = Delivery->GetHintStep(PlayerId, HintId);
			const FText Label = Step >= UnchangedHints::StepCount && !bLost ? FText::Format(LOCTEXT("HintPlaceAnswer", "{0}   · 답을 봄"), Name)
				: Step > 0 ? FText::Format(LOCTEXT("HintPlaceSeen", "{0}   ({1}/{2})"), Name, Step, UnchangedHints::StepCount)
				: Name;
			(bLost ? LostLine : Places)->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
			[
				MakeMenuButton(Label, [this, HintId]() { ChooseHint(HintId); })
			];
		}
		HintBody->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 10.0f)
		[
			SNew(SBox)
			.MaxDesiredHeight(460.0f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					Places
				]
			]
		];
		HintBody->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
		[
			LostLine
		];
		HintBody->AddSlot().AutoHeight()
		[
			MakeMenuButton(LOCTEXT("HintBackToMenu", "돌아간다"), [this]() { ShowHintView(EHintView::Closed); })
		];
		return;
	}

	// One stuck place, as far as it has been opened. The forty have their sentences written; the line about not knowing
	// where has its three counted off the floor as it stands now, by the subsystem
	const FUnchangedHint* Hint = UnchangedHints::Find(HintChosen);
	const int32 LostFloor = UnchangedHints::LostFloor(HintChosen);
	if (!Hint && LostFloor == 0)
	{
		return;
	}
	const int32 Step = FMath::Clamp(Delivery->GetHintStep(PlayerId, HintChosen), 0, UnchangedHints::StepCount);
	const FText StepNames[UnchangedHints::StepCount] =
	{
		LOCTEXT("HintStepWhere", "1/3  ·  어디를 볼지"), LOCTEXT("HintStepWhat", "2/3  ·  무엇을 볼지"), LOCTEXT("HintStepAnswer", "3/3  ·  답")
	};
	const FText LostStepNames[UnchangedHints::StepCount] =
	{
		LOCTEXT("HintLostStepCount", "1/3  ·  남은 기록"), LOCTEXT("HintLostStepWhere", "2/3  ·  기록이 있는 자리"), LOCTEXT("HintLostStepAll", "3/3  ·  이 층의 막힌 곳")
	};

	HintBody->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
	[
		SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text).AutoWrapText(true).Text(FText::FromString(UnchangedHints::ShownName(HintChosen)))
	];
	for (int32 i = 0; i < Step; ++i)
	{
		HintBody->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
		[
			SNew(STextBlock).Font(SmallFont).ColorAndOpacity(i == UnchangedHints::StepCount - 1 ? Amber : Dim).Text(Hint ? StepNames[i] : LostStepNames[i])
		];
		HintBody->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
		[
			SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Text).AutoWrapText(true)
			.Text(FText::FromString(Hint ? Hint->Steps[i] : Delivery->GetLostHintText(LostFloor, i)))
		];
	}
	if (Step < UnchangedHints::StepCount)
	{
		// the last press says what it is: it does not read like the one before it
		const FName HintId = HintChosen;
		const FText Last = Hint ? LOCTEXT("HintSeeAnswer", "답을 본다") : LOCTEXT("HintLostSeeAll", "전부 목록에 올린다");
		HintBody->AddSlot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 8.0f)
		[
			MakeMenuButton(Step == UnchangedHints::StepCount - 1 ? Last : LOCTEXT("HintSeeMore", "더 본다"), [this, HintId]()
			{
				if (AUnchangedPlayerController* Player = Controller.Get())
				{
					Player->RevealHint(HintId);
					ShowHintView(EHintView::Steps, HintId);
				}
			})
		];
	}
	HintBody->AddSlot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
	[
		MakeMenuButton(LOCTEXT("HintBackToList", "목록으로"), [this]() { ShowHintView(EHintView::List); })
	];
}

// --- the settings screen ---------------------------------------------------------

namespace
{
	/** The game's window as it stands. What the engine has saved may differ: -windowed and -ResX on the command line win over it */
	void GetWindowNow(int32& OutMode, FIntPoint& OutSize)
	{
		OutMode = EWindowMode::WindowedFullscreen;
		OutSize = FIntPoint::ZeroValue;
		if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
		{
			OutMode = GEngine->GameViewport->Viewport->GetWindowMode();
			OutSize = GEngine->GameViewport->Viewport->GetSizeXY();
		}
	}

	FIntPoint GetDesktopSize()
	{
		const UGameUserSettings* Saved = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		return Saved ? Saved->GetDesktopResolution() : FIntPoint::ZeroValue;
	}

	// The engine multiplies a window's size by the monitor's Windows scaling (at 150%, 1280x768 opened as 1920x1152 and
	// ran off the screen). The list shows real pixels, so a window's size is divided back before the engine gets it.
	// Fullscreen sizes are the monitor's own modes and are left alone
	FIntPoint ToEngineSize(const FIntPoint& Pixels, int32 Mode)
	{
		if (Mode != EWindowMode::Windowed)
		{
			return Pixels;
		}
		float Scale = 1.0f;
		if (GEngine && GEngine->GameViewport)
		{
			if (const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow())
			{
				Scale = Window->GetDPIScaleFactor();
			}
		}
		if (Scale <= 1.0f)
		{
			return Pixels;
		}
		return FIntPoint(FMath::RoundToInt32(Pixels.X / Scale), FMath::RoundToInt32(Pixels.Y / Scale));
	}
}

EVisibility SUnchangedHud::GetSettingsVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsMenuOrTitleOpen() && SettingsView != ESettingsView::Closed ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

void SUnchangedHud::ShowSettingsView(ESettingsView View)
{
	// values take effect as they are moved; the file is written once, on the way out
	if (View == ESettingsView::Closed && SettingsView != ESettingsView::Closed)
	{
		UnchangedSettings::Save();
	}
	SettingsView = View;
	bSettingsDirty = true;
}

void SUnchangedHud::OpenSettings()
{
	GetWindowNow(PendingWindowMode, PendingResolution);
	SettingsNote = FText::GetEmpty();

	// only what this monitor can show, and nothing so small the tablet could not be read on it
	Resolutions.Reset();
	const FIntPoint Desktop = GetDesktopSize();
	TArray<FIntPoint> Supported;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
	for (const FIntPoint& Size : Supported)
	{
		if (Size.X >= 1280 && Size.Y >= 720 && (Desktop.X <= 0 || (Size.X <= Desktop.X && Size.Y <= Desktop.Y)))
		{
			Resolutions.AddUnique(Size);
		}
	}
	if (Desktop.X > 0)
	{
		Resolutions.AddUnique(Desktop);
	}
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });

	// which of the notebook's models this PC has is the local server's to say; the rows are dim until it has
	ModelList = EModelList::Asking;
	InstalledModels.Reset();
	const TWeakPtr<SUnchangedHud> WeakThis = StaticCastSharedRef<SUnchangedHud>(AsShared());
	UnchangedLlm::ListInstalledModels([WeakThis](bool bReachable, const TArray<FString>& Names)
	{
		if (const TSharedPtr<SUnchangedHud> Hud = WeakThis.Pin())
		{
			Hud->ModelList = bReachable ? EModelList::Listed : EModelList::Unreachable;
			Hud->InstalledModels = Names;
			Hud->bSettingsDirty = true;
		}
	});

	ShowSettingsView(ESettingsView::Main);
}

void SUnchangedHud::ApplyWindow()
{
	if (SettingsView != ESettingsView::Main)
	{
		return;
	}

	// a borderless window is always the monitor's own size
	const FIntPoint Desktop = GetDesktopSize();
	if (PendingWindowMode == EWindowMode::WindowedFullscreen && Desktop.X > 0)
	{
		PendingResolution = Desktop;
	}
	if (PendingResolution.X <= 0 || PendingResolution.Y <= 0)
	{
		return;
	}

	// The window changes now, the engine's saved settings only on a yes: a mode this monitor cannot show leaves
	// nothing to press, so ten seconds without an answer put the window back as it was
	GetWindowNow(PreviousWindowMode, PreviousResolution);
	const FIntPoint Request = ToEngineSize(PendingResolution, PendingWindowMode);
	FSystemResolution::RequestResolutionChange(Request.X, Request.Y, EWindowMode::ConvertIntToWindowMode(PendingWindowMode));
	ConfirmDeadline = FPlatformTime::Seconds() + 10.0;
	SettingsNote = FText::GetEmpty();
	ShowSettingsView(ESettingsView::Confirm);
}

void SUnchangedHud::KeepWindow()
{
	if (SettingsView != ESettingsView::Confirm)
	{
		return;
	}

	// the engine keeps these two itself (GameUserSettings.ini) and makes the next game's window from them
	if (UGameUserSettings* Saved = GEngine && UnchangedSettings::IsKept() ? GEngine->GetGameUserSettings() : nullptr)
	{
		Saved->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(PendingWindowMode));
		Saved->SetScreenResolution(ToEngineSize(PendingResolution, PendingWindowMode));
		Saved->ConfirmVideoMode();
		Saved->SaveSettings();
	}
	ShowSettingsView(ESettingsView::Main);
}

void SUnchangedHud::RevertWindow()
{
	if (SettingsView != ESettingsView::Confirm)
	{
		return;
	}

	if (PreviousResolution.X > 0 && PreviousResolution.Y > 0)
	{
		const FIntPoint Back = ToEngineSize(PreviousResolution, PreviousWindowMode);
		FSystemResolution::RequestResolutionChange(Back.X, Back.Y, EWindowMode::ConvertIntToWindowMode(PreviousWindowMode));
	}
	PendingWindowMode = PreviousWindowMode;
	PendingResolution = PreviousResolution;
	SettingsNote = LOCTEXT("SettingsReverted", "전 값으로 되돌렸습니다.");
	ShowSettingsView(ESettingsView::Main);
}

bool SUnchangedHud::StepBackFromSettings()
{
	switch (SettingsView)
	{
	case ESettingsView::Confirm:
		RevertWindow();
		return true;
	case ESettingsView::Main:
		ShowSettingsView(ESettingsView::Closed);
		return true;
	default:
		return false;
	}
}

void SUnchangedHud::DriveSettings(int32 Action, int32 Value)
{
	switch (Action)
	{
	case 0:
		OpenSettings();
		break;
	case 1:
		UnchangedSettings::SetVolume(Value);
		break;
	case 2:
		UnchangedSettings::SetBrightness(Value);
		break;
	case 3:
		UnchangedSettings::SetSensitivity(Value);
		break;
	case 4:
		PendingWindowMode = FMath::Clamp(Value, 0, 2);
		break;
	case 5:
		// pressed whether or not the window would change, so the question can be seen in a run that is already a window
		ApplyWindow();
		break;
	case 7:
		UnchangedSettings::ResetToDefaults();
		break;
	default:
		StepBackFromSettings();
		break;
	}
	bSettingsDirty = true;
}

TSharedRef<SWidget> SUnchangedHud::MakeSettingChoice(const FText& Label, bool bChosen, bool bEnabled, TFunction<void()> OnClick)
{
	// chosen but out of reach (the resolution under a borderless window): shown as what it is, without the colour of a button
	const FSlateBrush* Fill = bChosen && bEnabled ? Box(Tint, 10.0f) : bChosen ? Box(Card2, 10.0f, Faint, 1.0f) : Box(Card2, 10.0f);
	const FLinearColor Ink = bChosen && bEnabled ? TintInk : bChosen ? Dim : bEnabled ? Text : Faint;

	return SNew(SBorder)
		.BorderImage(Fill)
		.Padding(FMargin(14.0f, 6.0f))
		.Cursor(bEnabled ? EMouseCursor::Hand : EMouseCursor::Default)
		.OnMouseButtonDown_Lambda([OnClick, bEnabled](const FGeometry&, const FPointerEvent&)
		{
			if (bEnabled)
			{
				OnClick();
			}
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Font(UnchangedFont::Get(bChosen ? "Bold" : "Regular", 13)).ColorAndOpacity(Ink).Text(Label)
		];
}

TSharedRef<SWidget> SUnchangedHud::MakeSettingSteps(int32 Count, int32 Current, TFunction<void(int32)> OnPick)
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Step = 1; Step <= Count; ++Step)
	{
		Row->AddSlot().FillWidth(1.0f).Padding(0.0f, 0.0f, Step < Count ? 4.0f : 0.0f, 0.0f)
		[
			SNew(SBorder)
			.BorderImage(Box(Step <= Current ? Tint : Card2, 5.0f))
			.Padding(0.0f)
			.Cursor(EMouseCursor::Hand)
			.OnMouseButtonDown_Lambda([OnPick, Step](const FGeometry&, const FPointerEvent&)
			{
				OnPick(Step);
				return FReply::Handled();
			})
			[
				SNew(SBox).HeightOverride(20.0f)
			]
		];
	}
	return Row;
}

TSharedRef<SWidget> SUnchangedHud::MakeVolumeBar()
{
	// pressed or dragged along: the bar's own width is 0 to 100, with a little past each end so both can be reached
	const auto SetFromPointer = [](const FGeometry& Geometry, const FPointerEvent& Event)
	{
		const float Width = FMath::Max(1.0f, Geometry.GetLocalSize().X);
		const float Along = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()).X / Width;
		UnchangedSettings::SetVolume(FMath::RoundToInt32(FMath::Clamp((Along - 0.02f) / 0.96f, 0.0f, 1.0f) * 100.0f));
	};
	const auto Filled = []() { return FMath::Max(0.0001f, UnchangedSettings::Get().Volume / 100.0f); };
	const auto Empty = []() { return FMath::Max(0.0001f, 1.0f - UnchangedSettings::Get().Volume / 100.0f); };

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
		[
			MakeSettingChoice(LOCTEXT("SettingsLess", "-"), false, true, []() { UnchangedSettings::SetVolume(UnchangedSettings::Get().Volume - 5); })
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(Box(Card2, 5.0f))
			.Padding(0.0f)
			.Cursor(EMouseCursor::Hand)
			.OnMouseButtonDown_Lambda([SetFromPointer](const FGeometry& Geometry, const FPointerEvent& Event)
			{
				SetFromPointer(Geometry, Event);
				return FReply::Handled();
			})
			.OnMouseMove_Lambda([SetFromPointer](const FGeometry& Geometry, const FPointerEvent& Event)
			{
				if (Event.IsMouseButtonDown(EKeys::LeftMouseButton))
				{
					SetFromPointer(Geometry, Event);
				}
				return FReply::Handled();
			})
			[
				SNew(SBox).HeightOverride(20.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda(Filled))
					[
						SNew(SBorder).BorderImage(Box(Tint, 5.0f)).Padding(0.0f).Visibility(EVisibility::HitTestInvisible)
					]
					+ SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda(Empty))
					[
						SNew(SSpacer)
					]
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
		[
			MakeSettingChoice(LOCTEXT("SettingsMore", "+"), false, true, []() { UnchangedSettings::SetVolume(UnchangedSettings::Get().Volume + 5); })
		];
}

void SUnchangedHud::RebuildSettings()
{
	if (!SettingsBody.IsValid())
	{
		return;
	}
	SettingsBody->ClearChildren();
	if (SettingsView == ESettingsView::Closed)
	{
		return;
	}

	const FSlateFontInfo SmallFont = UnchangedFont::Get("Regular", 12);
	const FSlateFontInfo BodyFont = UnchangedFont::Get("Regular", 15);
	const FSlateFontInfo StrongFont = UnchangedFont::Get("Bold", 17);

	if (SettingsView == ESettingsView::Confirm)
	{
		SettingsBody->AddSlot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 8.0f)
		[
			SNew(STextBlock).Font(StrongFont).ColorAndOpacity(Text).Text(LOCTEXT("SettingsKeepAsk", "이대로 둘까요?"))
		];
		SettingsBody->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 20.0f)
		[
			SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Dim)
			.Text_Lambda([this]()
			{
				const int32 Left = FMath::Max(0, FMath::CeilToInt32(ConfirmDeadline - FPlatformTime::Seconds()));
				return FText::Format(LOCTEXT("SettingsKeepCount", "답이 없으면 {0}초 뒤 전 값으로 돌아갑니다."), Left);
			})
		];
		SettingsBody->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 8.0f, 0.0f)
			[
				MakeMenuButton(LOCTEXT("SettingsRevert", "되돌린다"), [this]() { RevertWindow(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				MakeMenuButton(LOCTEXT("SettingsKeep", "이대로 둔다"), [this]() { KeepWindow(); })
			]
		];
		SettingsBody->AddSlot().AutoHeight().Padding(4.0f, 10.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim).Text(LOCTEXT("SettingsRevertKeys", "Esc   되돌린다"))
		];
		return;
	}

	const UnchangedSettings::FValues& Values = UnchangedSettings::Get();

	// a name on the left, the control in the middle, the value as a number on the right
	const auto Row = [&](const FText& Label, const TSharedRef<SWidget>& Content, const TAttribute<FText>& Value, bool bTall)
	{
		SettingsBody->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(bTall ? VAlign_Top : VAlign_Center).Padding(0.0f, bTall ? 5.0f : 0.0f, 0.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(150.0f)
				[
					SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Text).Text(Label)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				Content
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(58.0f).HAlign(HAlign_Right)
				.Visibility(Value.IsSet() ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
				[
					SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim).Text(Value)
				]
			]
		];
	};
	const auto Choices = [](std::initializer_list<TSharedRef<SWidget>> Pills)
	{
		TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		for (const TSharedRef<SWidget>& Pill : Pills)
		{
			Line->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)[Pill];
		}
		return Line;
	};

	// sound: one bar for everything. A knock or a footstep is a sign of a rule, and a bar of its own could turn it off
	Row(LOCTEXT("SettingsVolume", "소리 크기"), MakeVolumeBar(),
		TAttribute<FText>::CreateLambda([]() { return FText::AsNumber(UnchangedSettings::Get().Volume); }), false);

	Row(LOCTEXT("SettingsBrightness", "밝기"),
		MakeSettingSteps(UnchangedSettings::BrightnessSteps, Values.Brightness, [this](int32 Step) { UnchangedSettings::SetBrightness(Step); bSettingsDirty = true; }),
		FText::Format(LOCTEXT("SettingsStepOf", "{0} / {1}"), Values.Brightness, UnchangedSettings::BrightnessSteps), false);

	Row(LOCTEXT("SettingsMouse", "마우스 감도"),
		MakeSettingSteps(UnchangedSettings::SensitivitySteps, Values.Sensitivity, [this](int32 Step) { UnchangedSettings::SetSensitivity(Step); bSettingsDirty = true; }),
		FText::Format(LOCTEXT("SettingsStepOf", "{0} / {1}"), Values.Sensitivity, UnchangedSettings::SensitivitySteps), false);

	// the window: picked here, changed only by "적용"
	const bool bBorderless = PendingWindowMode == EWindowMode::WindowedFullscreen;
	const FIntPoint Desktop = GetDesktopSize();
	const auto PickMode = [this](int32 Mode)
	{
		PendingWindowMode = Mode;
		SettingsNote = FText::GetEmpty();
		bSettingsDirty = true;
	};
	Row(LOCTEXT("SettingsWindow", "창 모드"), Choices({
			MakeSettingChoice(LOCTEXT("SettingsFullscreen", "전체 화면"), PendingWindowMode == EWindowMode::Fullscreen, true, [PickMode]() { PickMode(EWindowMode::Fullscreen); }),
			MakeSettingChoice(LOCTEXT("SettingsBorderless", "테두리 없는 창"), bBorderless, true, [PickMode]() { PickMode(EWindowMode::WindowedFullscreen); }),
			MakeSettingChoice(LOCTEXT("SettingsWindowed", "창"), PendingWindowMode == EWindowMode::Windowed, true, [PickMode]() { PickMode(EWindowMode::Windowed); }) }),
		TAttribute<FText>(), false);

	TSharedRef<SWrapBox> Sizes = SNew(SWrapBox).UseAllottedSize(true);
	for (const FIntPoint& Size : Resolutions)
	{
		// a borderless window is the monitor's size whatever is picked, so the list is dim and shows that one
		const bool bChosen = bBorderless ? Size == Desktop : Size == PendingResolution;
		Sizes->AddSlot().Padding(0.0f, 0.0f, 6.0f, 6.0f)
		[
			MakeSettingChoice(FText::Format(LOCTEXT("SettingsSize", "{0} × {1}"), FText::AsNumber(Size.X, &FNumberFormattingOptions::DefaultNoGrouping()), FText::AsNumber(Size.Y, &FNumberFormattingOptions::DefaultNoGrouping())),
				bChosen, !bBorderless, [this, Size]()
				{
					PendingResolution = Size;
					SettingsNote = FText::GetEmpty();
					bSettingsDirty = true;
				})
		];
	}

	// lit only while what is picked is not what the window is; asked live, the window takes a frame to change
	const auto IsWindowChanged = [this]()
	{
		int32 Mode = 0;
		FIntPoint Size;
		GetWindowNow(Mode, Size);
		return PendingWindowMode != Mode || (PendingWindowMode != EWindowMode::WindowedFullscreen && PendingResolution != Size);
	};
	const FSlateBrush* ApplyLit = Box(Tint, 10.0f);
	const FSlateBrush* ApplyDim = Box(Card2, 10.0f);
	Row(LOCTEXT("SettingsResolution", "해상도"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			Sizes
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim)
			.Visibility(bBorderless ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
			.Text(LOCTEXT("SettingsBorderlessFixed", "테두리 없는 창은 모니터 해상도로 고정됩니다."))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage_Lambda([IsWindowChanged, ApplyLit, ApplyDim]() { return IsWindowChanged() ? ApplyLit : ApplyDim; })
				.Padding(FMargin(18.0f, 6.0f))
				.OnMouseButtonDown_Lambda([this, IsWindowChanged](const FGeometry&, const FPointerEvent&)
				{
					if (IsWindowChanged())
					{
						ApplyWindow();
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Font(UnchangedFont::Get("Bold", 13))
					.ColorAndOpacity_Lambda([IsWindowChanged]() { return FSlateColor(IsWindowChanged() ? TintInk : Faint); })
					.Text(LOCTEXT("SettingsApply", "적용"))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(12.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim)
				.Text(SettingsNote.IsEmpty() ? LOCTEXT("SettingsApplyNote", "창 모드와 해상도는 적용을 눌러야 바뀝니다.") : SettingsNote)
			]
		],
		TAttribute<FText>(), true);

	// for whoever plays without sound: what is only heard or seen is written out again
	Row(LOCTEXT("SettingsCaptions", "소리 자막"), Choices({
			MakeSettingChoice(LOCTEXT("SettingsOn", "켬"), Values.bCaptions, true, [this]() { UnchangedSettings::SetCaptions(true); bSettingsDirty = true; }),
			MakeSettingChoice(LOCTEXT("SettingsOff", "끔"), !Values.bCaptions, true, [this]() { UnchangedSettings::SetCaptions(false); bSettingsDirty = true; }) }),
		TAttribute<FText>(), false);

	// The notebook's model: only the ones measured on the same sentences, and of those only what this PC has. A row
	// says what the model is for, not what it is called; one that is not here is dim and says how to get it
	TSharedRef<SVerticalBox> Models = SNew(SVerticalBox);
	if (ModelList == EModelList::Unreachable)
	{
		Models->AddSlot().AutoHeight().Padding(0.0f, 5.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock).Font(BodyFont).ColorAndOpacity(Dim).AutoWrapText(true)
			.Text(LOCTEXT("SettingsNoReader", "읽기 도우미를 찾을 수 없습니다. 칸을 직접 고릅니다."))
		];
	}
	else
	{
		for (const UnchangedSettings::FModelChoice& Choice : UnchangedSettings::GetModels())
		{
			const FString Name = Choice.Name;
			const bool bListed = ModelList == EModelList::Listed;
			const bool bHere = bListed && InstalledModels.Contains(Name);
			const bool bChosen = Values.Model == Name;

			TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SNew(STextBlock).Font(BodyFont).ColorAndOpacity(bHere ? Text : Faint).Text(Choice.Label)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Tint)
						.Visibility(bChosen ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
						.Text(LOCTEXT("SettingsModelInUse", "사용 중"))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock).Font(SmallFont).ColorAndOpacity(bHere ? Dim : Faint)
					.Text(!bListed ? FText::Format(LOCTEXT("SettingsModelAsking", "{0}   ·   이 PC에 있는지 확인하는 중"), FText::FromString(Name))
						: bHere ? FText::FromString(Name)
						: FText::Format(LOCTEXT("SettingsModelMissing", "{0}   ·   이 PC에 없음"), FText::FromString(Name)))
				];
			if (bListed && !bHere)
			{
				Lines->AddSlot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock).Font(SmallFont).ColorAndOpacity(Dim)
					.Text(FText::Format(LOCTEXT("SettingsModelFile", "게임 폴더의 LlmServer/models에 {0} 파일이 있어야 합니다"), FText::FromString(Name)))
				];
			}

			Models->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 6.0f)
			[
				SNew(SBorder)
				.BorderImage(Box(Card, 12.0f, bChosen ? Tint : FLinearColor::Transparent, bChosen ? 1.0f : 0.0f))
				.Padding(FMargin(14.0f, 8.0f))
				.Cursor(bHere && !bChosen ? EMouseCursor::Hand : EMouseCursor::Default)
				.OnMouseButtonDown_Lambda([this, Name, bHere](const FGeometry&, const FPointerEvent&)
				{
					// loaded at once; the next sentence is read by it
					if (bHere)
					{
						UnchangedSettings::SetModel(Name);
						bSettingsDirty = true;
					}
					return FReply::Handled();
				})
				[
					Lines
				]
			];
		}
	}
	Row(LOCTEXT("SettingsModel", "수첩 읽기 모델"), Models, TAttribute<FText>(), true);

	SettingsBody->AddSlot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
	[
		MakeMenuButton(LOCTEXT("SettingsBack", "돌아가기"), [this]() { ShowSettingsView(ESettingsView::Closed); })
	];
}

FText SUnchangedHud::GetEndingHintText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if (!Delivery || !PC)
	{
		return FText::GetEmpty();
	}

	int32 Places = 0;
	int32 Steps = 0;
	int32 Answers = 0;
	for (const FUnchangedHintProgress& Seen : Delivery->GetHintsSeen(UUnchangedDeliverySubsystem::GetPlayerId(PC)))
	{
		// "어디서 막혔는지 모르겠다" counts as a place and by its steps, floor by floor; it has no answer to have seen
		++Places;
		Steps += Seen.Step;
		Answers += Seen.Step >= UnchangedHints::StepCount && !UnchangedHints::IsLost(Seen.HintId) ? 1 : 0;
	}
	return Places == 0 ? LOCTEXT("EndingNoHints", "힌트를 보지 않음")
		: FText::Format(LOCTEXT("EndingHints", "힌트를 본 곳 {0}  ·  연 단계 {1}  ·  답까지 본 곳 {2}"), Places, Steps, Answers);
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
	// nothing of the game is on screen under the title
	const AUnchangedPlayerController* PC = Controller.Get();
	if (PC && PC->IsTitleOpen())
	{
		return EVisibility::Collapsed;
	}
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

bool SUnchangedHud::IsDocumentPinned() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	const FUnchangedEvidence* Record = Delivery && PC ? Delivery->FindEvidence(PC->GetOpenDocumentId()) : nullptr;
	// what somebody put up on a wall: a team's note, a notice on a board. A torn page lies where it fell
	return Record && (Record->Medium == EUnchangedEvidenceMedium::HandNote || Record->Medium == EUnchangedEvidenceMedium::PostedNotice);
}

bool SUnchangedHud::IsDocumentRuled() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	const FUnchangedEvidence* Record = Delivery && PC ? Delivery->FindEvidence(PC->GetOpenDocumentId()) : nullptr;
	// written by hand: a team's note, or a page torn out of one
	return Record && (Record->Medium == EUnchangedEvidenceMedium::HandNote || Record->Medium == EUnchangedEvidenceMedium::TornPage);
}

EVisibility SUnchangedHud::GetDocumentVisibility() const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	return PC && PC->IsDocumentOpen() && GetPlayVisibility() == EVisibility::HitTestInvisible ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

int32 SUnchangedHud::GetOpenMapFloor() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	const FUnchangedEvidence* E = Delivery && PC ? Delivery->FindEvidence(PC->GetOpenDocumentId()) : nullptr;
	const FUnchangedFloorDefinition* Floor = E && E->Medium == EUnchangedEvidenceMedium::FloorMap ? Delivery->FindFloor(E->AppliesToFloor) : nullptr;
	return Floor ? Floor->FloorNumber : 0;
}

FText SUnchangedHud::GetDocumentTitleText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if(PC && PC->IsWaybillOpen())if(const auto* W=UnchangedWaybill::Find(Delivery,PC->GetOpenWaybillId())){return FText::FromString(TEXT("화물 번호  ")+W->CargoId.ToString());}
	const FUnchangedEvidence* E = Delivery && PC ? Delivery->FindEvidence(PC->GetOpenDocumentId()) : nullptr;
	if (E && E->Medium == EUnchangedEvidenceMedium::TornPage)
	{
		return FText::FromString(FString::Printf(TEXT("찢긴 종이  ·  %s"), *E->FoundAt));
	}
	if (!E)
	{
		return FText::GetEmpty();
	}
	// a paper with no time on it is stored as "unknown": the title leaves the time out instead of printing that word
	return E->ClaimedTime.IsEmpty() || E->ClaimedTime == TEXT("unknown")
		? FText::FromString(FString::Printf(TEXT("%s  ·  작성자 표기: %s"), *E->FoundAt, *E->ClaimedAuthor))
		: FText::FromString(FString::Printf(TEXT("%s  ·  작성자 표기: %s  ·  %s"), *E->FoundAt, *E->ClaimedAuthor, *E->ClaimedTime));
}

const FSlateBrush* SUnchangedHud::GetEvidenceBrush(FName EvidenceId) const
{
	if (const TSharedPtr<FSlateBrush>* Known = EvidenceBrushes.Find(EvidenceId))
	{
		return Known->Get();
	}
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const FString Path = Delivery ? Delivery->GetEvidenceImage(EvidenceId) : FString();
	UTexture2D* Texture = Path.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Path);
	TSharedPtr<FSlateBrush> Brush;
	if (Texture)
	{
		// the brush keeps a raw pointer, so the few small pictures stay loaded for the session
		Texture->AddToRoot();
#if WITH_EDITOR
		// run from the editor's files the texture may still be building; until it is done it has no size and draws as a checkerboard
		Texture->BlockOnAnyAsyncBuild();
#endif
		Brush = MakeShared<FSlateBrush>();
		Brush->SetResourceObject(Texture);
		const float Width = 760.0f;
		Brush->ImageSize = FVector2D(Width, Width * Texture->GetSizeY() / FMath::Max(1, Texture->GetSizeX()));
	}
	EvidenceBrushes.Add(EvidenceId, Brush);
	return Brush.Get();
}

FText SUnchangedHud::GetDocumentBodyText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if(PC && PC->IsWaybillOpen())if(const auto* W=UnchangedWaybill::Find(Delivery,PC->GetOpenWaybillId())){return UnchangedWaybill::Body(Delivery,*W);}
	const FUnchangedEvidence* E = Delivery && PC ? Delivery->FindEvidence(PC->GetOpenDocumentId()) : nullptr;
	return E ? FText::FromString(E->RawText) : FText::GetEmpty();
}

FText SUnchangedHud::GetDocumentFooterText() const
{
	const UUnchangedDeliverySubsystem* Delivery = GetDelivery();
	const AUnchangedPlayerController* PC = Controller.Get();
	if(PC && PC->IsWaybillOpen())if(const auto* W=UnchangedWaybill::Find(Delivery,PC->GetOpenWaybillId())){return FText::FromString(TEXT("상자 상태: ")+W->CargoDescription+TEXT("\nE 닫기"));}
	if (Delivery && PC && Delivery->IsRecordCaptured(PC->GetOpenDocumentId()))
	{
		return LOCTEXT("DocSaved", "촬영본이 태블릿에 있습니다.");
	}
	return LOCTEXT("DocNotSaved", "읽기만 했습니다. 남기려면 닫고 C로 카메라를 들어 촬영하세요.");
}

#undef LOCTEXT_NAMESPACE

#if WITH_EDITOR
static FAutoConsoleCommandWithWorldAndArgs GUnchangedEvidenceUXPreview(
	TEXT("Unchanged.EvidenceUXPreview"), TEXT("PIE with -UnchangedSkipTitle only: populate captured notes for a floor, e.g. F2, then show evidence. Never saves."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World || World->WorldType != EWorldType::PIE || !FParse::Param(FCommandLine::Get(), TEXT("UnchangedSkipTitle"))) return;
		auto* PC = Cast<AUnchangedPlayerController>(World->GetFirstPlayerController());
		auto* Delivery = World->GetSubsystem<UUnchangedDeliverySubsystem>();
		if (!PC || !Delivery || !PC->GetHud()) return;
		const FName Floor = Args.Num() ? FName(*Args[0]) : FName(TEXT("F2"));
		const FString Player = UUnchangedDeliverySubsystem::GetPlayerId(PC);
		for (const FUnchangedEvidence& E : UnchangedDemoContent::Make().Evidence)
			if (E.AppliesToFloor == Floor) Delivery->CaptureRecord(Player, E.EvidenceId);
		PC->SetTabletOpen(true);
		PC->ShowPage(AUnchangedPlayerController::ETabletPage::Records);
		PC->GetHud()->SetShownFloor(Floor);
	}));
#endif

const FSlateBrush* SUnchangedHud::GetFlowerPreviewBrush()
{
 auto* PC=Controller.Get();
 auto* Gear=PC&&PC->GetPawn()?PC->GetPawn()->FindComponentByClass<UFieldAgentAppearanceComponent>():nullptr;
 auto* Texture=Gear?Gear->GetFlowerPreview():nullptr;
 if(!Texture)return FCoreStyle::Get().GetBrush("NoBrush");
 FlowerPreviewBrush.SetResourceObject(Texture);FlowerPreviewBrush.ImageSize=FVector2D(384,448);
 return &FlowerPreviewBrush;
}
