// ProjectUnchanged - the evacuation plan drawn on a floor's wall and in the tablet

#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

/** Floors 2 to 6 use their drawn wall print (the plan board's image); other floors draw their live building plan. */
class SUnchangedFloorMap : public SLeafWidget
{
public:

	SLATE_BEGIN_ARGS(SUnchangedFloorMap)
		: _FloorNumber(2), _Interactive(false)
		{}
		SLATE_ATTRIBUTE(int32, FloorNumber)
		SLATE_ARGUMENT(bool, Interactive)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void ResetView();
	void ChangeZoom(float Steps);
	float GetZoom() const { return Zoom; }
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	/** The floor's drawn directory print and a brush for it, or null where the floor has none */
	const FSlateBrush* PrintFor(int32 Floor) const;

	void ZoomAt(float Steps, FVector2D Anchor, FVector2D Size);
	FVector2D BoundedPan(FVector2D Offset, FVector2D Size) const;

	bool bInteractive = false;
	float Zoom = 1.0f;
	FVector2D Pan = FVector2D::ZeroVector;
	TAttribute<int32> FloorNumber;
	mutable TMap<int32, TStrongObjectPtr<UTexture2D>> Prints;
	mutable TMap<int32, FSlateBrush> PrintBrushes;
};
