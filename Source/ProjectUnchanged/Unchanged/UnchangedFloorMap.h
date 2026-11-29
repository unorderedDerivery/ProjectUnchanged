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
		: _FloorNumber(2)
		{}
		SLATE_ATTRIBUTE(int32, FloorNumber)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	/** The floor's drawn directory print and a brush for it, or null where the floor has none */
	const FSlateBrush* PrintFor(int32 Floor) const;

	TAttribute<int32> FloorNumber;
	mutable TMap<int32, TStrongObjectPtr<UTexture2D>> Prints;
	mutable TMap<int32, FSlateBrush> PrintBrushes;
};
