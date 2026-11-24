// ProjectUnchanged - the evacuation plan drawn on a floor's wall and in the tablet

#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

/** Floor 2 uses the approved wall print; other floors draw their live building plan. */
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

	TAttribute<int32> FloorNumber;
	TStrongObjectPtr<UTexture2D> FloorTwoTexture;
	FSlateBrush FloorTwoBrush;
};
