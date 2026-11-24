// ProjectUnchanged - game mode for the villa slice

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "UnchangedGameMode.generated.h"

class AUnchangedVilla;

/**
 *  Uses the horror template character and spawns the villa if the level doesn't contain one.
 */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AUnchangedGameMode();

	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }

protected:

	AUnchangedVilla* EnsureVilla();

	UPROPERTY()
	TObjectPtr<AUnchangedVilla> Villa;
};
