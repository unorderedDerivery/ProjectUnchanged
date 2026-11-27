// ProjectUnchanged - asset making that only the editor does, called from Python (Tools/fx)

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UnchangedEditorTools.generated.h"

UCLASS()
class PROJECTUNCHANGED_API UUnchangedEditorTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Makes (or remakes) a Niagara system at PackagePath, e.g. /Game/Unchanged/FX/NS_FloorDust, holding one copy of
	 *  the emitter at EmitterPath, its sprites drawn with SpriteMaterialPath when one is given, compiles it and saves
	 *  it. False, with the reason in the log, if it could not */
	UFUNCTION(BlueprintCallable, Category="Unchanged|Editor")
	static bool MakeSystemFromEmitter(const FString& PackagePath, const FString& EmitterPath, const FString& SpriteMaterialPath);
};
