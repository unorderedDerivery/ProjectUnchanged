// ProjectUnchanged - the explorer camera's picture noise

#include "UnchangedCameraStatic.h"
#include "UnchangedPlayerController.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	// how long the static lasts after the shutter, and after the camera comes up
	constexpr float ShutterBurstSeconds = 0.55f;
	constexpr float RaiseBurstSeconds = 0.3f;
}

void SUnchangedCameraStatic::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	SetVisibility(EVisibility::HitTestInvisible);
	SetCanTick(false);
}

float SUnchangedCameraStatic::GetBurst(const AUnchangedPlayerController* PC)
{
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	if (!World || !PC->IsCameraRaised())
	{
		return 0.0f;
	}
	const double Now = World->GetTimeSeconds();
	const float Shutter = 1.0f - (float)(Now - PC->GetLastShutterTime()) / ShutterBurstSeconds;
	const float Raise = 0.6f * (1.0f - (float)(Now - PC->GetCameraRaisedTime()) / RaiseBurstSeconds);
	return FMath::Clamp(FMath::Max(Shutter, Raise), 0.0f, 1.0f);
}

int32 SUnchangedCameraStatic::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const AUnchangedPlayerController* PC = Controller.Get();
	const UWorld* World = PC ? PC->GetWorld() : nullptr;
	if (!World || !PC->IsCameraRaised())
	{
		return LayerId;
	}

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const double Now = World->GetTimeSeconds();
	const float Burst = GetBurst(PC);

	const auto Bar = [&](float X, float Y, float W, float H, const FLinearColor& Color)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(FVector2D(W, H), FSlateLayoutTransform(FVector2D(X, Y))), White, ESlateDrawEffect::None, Color);
	};

	// scan lines: always there while the camera is up, drifting slowly so they don't read as part of the wall
	const float Drift = FMath::Fmod((float)Now * 9.0f, 4.0f);
	for (float Y = Drift; Y < Size.Y; Y += 4.0f)
	{
		Bar(0.0f, Y, Size.X, 1.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.13f));
	}

	// a pale band rolling down the picture, the way a tape head leaves one
	const float Roll = FMath::Fmod((float)Now * 0.17f, 1.0f) * (Size.Y + 120.0f) - 120.0f;
	Bar(0.0f, Roll, Size.X, 70.0f, FLinearColor(1.0f, 1.0f, 1.0f, 0.03f));
	Bar(0.0f, Roll + 70.0f, Size.X, 2.0f, FLinearColor(1.0f, 1.0f, 1.0f, 0.07f));

	// the picture changes 24 times a second, not every frame, so it stutters like a recording
	FRandomStream Random(FMath::FloorToInt32((float)Now * 24.0f) * 7919 + 13);

	// now and then a few stray lines even when nothing was pressed
	const int32 Stray = Random.FRand() < 0.35f ? Random.RandRange(1, 4) : 0;
	for (int32 i = 0; i < Stray; ++i)
	{
		const float W = Size.X * Random.FRandRange(0.08f, 0.5f);
		Bar(Random.FRandRange(0.0f, Size.X - W), Random.FRandRange(0.0f, Size.Y), W, 1.0f, FLinearColor(1.0f, 1.0f, 1.0f, Random.FRandRange(0.05f, 0.14f)));
	}

	if (Burst > 0.0f)
	{
		// torn bands: a few thick strips, light or dark, across the whole width
		const int32 Bands = FMath::CeilToInt32(4.0f * Burst);
		for (int32 i = 0; i < Bands; ++i)
		{
			const float H = Random.FRandRange(14.0f, 70.0f);
			const float Shade = Random.FRand() < 0.5f ? 1.0f : 0.0f;
			Bar(0.0f, Random.FRandRange(0.0f, Size.Y - H), Size.X, H, FLinearColor(Shade, Shade, Shade, Random.FRandRange(0.12f, 0.34f) * Burst));
		}

		// static: many short thin lines
		const int32 Lines = FMath::CeilToInt32(140.0f * Burst);
		for (int32 i = 0; i < Lines; ++i)
		{
			const float W = Size.X * Random.FRandRange(0.02f, 0.45f);
			const float Shade = Random.FRand() < 0.7f ? 1.0f : 0.0f;
			Bar(Random.FRandRange(-40.0f, Size.X - W * 0.5f), Random.FRandRange(0.0f, Size.Y), W, Random.FRandRange(1.0f, 4.0f),
				FLinearColor(Shade, Shade, Shade, Random.FRandRange(0.15f, 0.6f) * Burst));
		}

		// blocks that didn't make it onto the tape, tinted the way a bad signal splits its colours
		const int32 Blocks = FMath::CeilToInt32(26.0f * Burst);
		for (int32 i = 0; i < Blocks; ++i)
		{
			const FLinearColor Tint = Random.FRand() < 0.5f ? FLinearColor(0.2f, 1.0f, 0.9f) : FLinearColor(1.0f, 0.15f, 0.35f);
			Bar(Random.FRandRange(0.0f, Size.X), Random.FRandRange(0.0f, Size.Y), Random.FRandRange(20.0f, 160.0f), Random.FRandRange(3.0f, 12.0f),
				FLinearColor(Tint.R, Tint.G, Tint.B, Random.FRandRange(0.1f, 0.3f) * Burst));
		}
	}

	return LayerId;
}
