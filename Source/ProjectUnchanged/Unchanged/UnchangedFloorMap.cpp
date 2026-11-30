// ProjectUnchanged - the evacuation plan drawn on a floor's wall and in the tablet

#include "UnchangedFloorMap.h"
#include "UnchangedFont.h"
#include "UnchangedVilla.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor Corridor = FLinearColor::FromSRGBColor(FColor(62, 66, 58));
	const FLinearColor Stairs = FLinearColor::FromSRGBColor(FColor(52, 110, 74));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(34, 36, 30));
	const FLinearColor Here = FLinearColor::FromSRGBColor(FColor(170, 40, 30));

	constexpr float Margin = 34.0f;
}

void SUnchangedFloorMap::Construct(const FArguments& InArgs)
{
	FloorNumber = InArgs._FloorNumber;
}

const FSlateBrush* SUnchangedFloorMap::PrintFor(int32 Floor) const
{
	if (const FSlateBrush* Known = PrintBrushes.Find(Floor))
	{
		return Known->GetResourceObject() ? Known : nullptr;
	}
	// the same images the plan boards on the walls carry (Tools/art/FloorNN)
	const TCHAR* Path = Floor == 2 ? TEXT("/Game/Unchanged/Art/Floor02/Textures/T_F2_DirectoryApproved")
		: Floor == 3 ? TEXT("/Game/Unchanged/Art/Floor03/Textures/T_F3_Directory")
		: Floor == 4 ? TEXT("/Game/Unchanged/Art/Floor04/Textures/T_F4_Directory")
		: Floor == 5 ? TEXT("/Game/Unchanged/Art/Floor05/Textures/T_F5_Directory")
		: Floor == 6 ? TEXT("/Game/Unchanged/Art/Floor06/Textures/T_F6_Directory")
		: Floor == 9 ? TEXT("/Game/Unchanged/Art/Floor09/Textures/T_F9_Directory")
		: nullptr;
	UTexture2D* Texture = Path ? LoadObject<UTexture2D>(nullptr, Path) : nullptr;
	FSlateBrush& Brush = PrintBrushes.Add(Floor);
	if (Texture)
	{
		Prints.Add(Floor).Reset(Texture);
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
		Brush.DrawAs = ESlateBrushDrawType::Image;
		return &Brush;
	}
	return nullptr;
}

FVector2D SUnchangedFloorMap::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	if (const FSlateBrush* Print = PrintFor(FloorNumber.Get()))
		return FVector2D(620.0f, 620.0f * Print->ImageSize.Y / Print->ImageSize.X);
	return FVector2D(620.0f, 400.0f);
}

int32 SUnchangedFloorMap::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	if (const FSlateBrush* Print = PrintFor(FloorNumber.Get()))
	{
		const FVector2D Available = AllottedGeometry.GetLocalSize();
		const FVector2D ImageSize(Print->ImageSize);
		const float Fit = FMath::Min(Available.X / ImageSize.X, Available.Y / ImageSize.Y);
		const FVector2D Size = ImageSize * Fit;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(
			FVector2f(Size), FSlateLayoutTransform(FVector2f((Available - Size) * 0.5f))),
			Print, ESlateDrawEffect::None, FLinearColor::White);
		return LayerId + 1;
	}
	const FUnchangedFloorMap Plan = AUnchangedVilla::GetFloorMap(FloorNumber.Get());

	FBox2D Bounds(ForceInit);
	for (const FBox2D& Rect : Plan.Corridors)
	{
		Bounds += Rect;
	}
	for (const FBox2D& Rect : Plan.Stairs)
	{
		Bounds += Rect;
	}

	// north is up, the same way the wings are numbered
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FVector2D Span = Bounds.GetSize();
	const float Scale = FMath::Min((Size.X - Margin * 2.0f) / Span.X, (Size.Y - Margin * 2.0f) / Span.Y);
	const FVector2D Origin = (Size - Span * Scale) * 0.5f;
	const auto ToLocal = [&](const FVector2D& World)
	{
		return FVector2f(Origin.X + (World.X - Bounds.Min.X) * Scale, Origin.Y + (Bounds.Max.Y - World.Y) * Scale);
	};

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const auto Fill = [&](const FBox2D& Rect, const FLinearColor& Color, int32 Layer)
	{
		const FVector2f TopLeft = ToLocal(FVector2D(Rect.Min.X, Rect.Max.Y));
		const FVector2f BottomRight = ToLocal(FVector2D(Rect.Max.X, Rect.Min.Y));
		FSlateDrawElement::MakeBox(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(BottomRight - TopLeft, FSlateLayoutTransform(TopLeft)), White, ESlateDrawEffect::None, Color);
	};

	const FSlateFontInfo Font = UnchangedFont::Get("Regular", 11);
	const FSlateFontInfo Bold = UnchangedFont::Get("Bold", 12);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const auto Write = [&](const FString& Text, const FVector2f& Center, const FSlateFontInfo& Info, const FLinearColor& Color)
	{
		const FVector2f Extent = FVector2f(Measure->Measure(Text, Info));
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 3, AllottedGeometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Center - Extent * 0.5f)),
			Text, Info, ESlateDrawEffect::None, Color);
	};

	for (const FBox2D& Rect : Plan.Corridors)
	{
		Fill(Rect, Corridor, LayerId + 1);
	}
	for (const FBox2D& Rect : Plan.Stairs)
	{
		Fill(Rect, Stairs, LayerId + 2);
		Write(TEXT("계단"), ToLocal(Rect.GetCenter()), Font, FLinearColor::White);
	}

	Write(TEXT("EV"), ToLocal(Plan.Elevators) + FVector2f(0.0f, 14.0f), Bold, Ink);

	// a room's number sits outside the corridor, on the far side of its door
	const int32 Floor = FloorNumber.Get();
	for (const FUnchangedFloorMapRoom& Room : Plan.Rooms)
	{
		const FVector2D Facing = FVector2D(FRotator(0.0f, Room.Yaw, 0.0f).Vector());
		const FVector2f Door = ToLocal(Room.Location);
		const FVector2f Away(-Facing.X, Facing.Y);
		Write(FString::Printf(TEXT("%d%02d"), Floor, Room.Room), Door + Away * 19.0f, Font, Ink);
	}

	const FVector2f Dot = ToLocal(Plan.Posted);
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 3, AllottedGeometry.ToPaintGeometry(FVector2f(10.0f, 10.0f), FSlateLayoutTransform(Dot - FVector2f(5.0f, 5.0f))),
		White, ESlateDrawEffect::None, Here);
	// to the left of the dot: above it are the stairs
	Write(TEXT("현위치"), Dot - FVector2f(34.0f, 16.0f), Bold, Here);

	return LayerId + 3;
}
