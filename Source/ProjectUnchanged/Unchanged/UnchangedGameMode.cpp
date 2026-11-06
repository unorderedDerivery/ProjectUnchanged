// ProjectUnchanged - game mode for the villa slice

#include "UnchangedGameMode.h"
#include "UnchangedPlayerController.h"
#include "UnchangedVilla.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "UObject/ConstructorHelpers.h"

AUnchangedGameMode::AUnchangedGameMode()
{
	static ConstructorHelpers::FClassFinder<APawn> PawnClass(TEXT("/Game/Variant_Horror/Blueprints/BP_HorrorCharacter"));
	if (PawnClass.Succeeded())
	{
		DefaultPawnClass = PawnClass.Class;
	}

	PlayerControllerClass = AUnchangedPlayerController::StaticClass();
}

AUnchangedVilla* AUnchangedGameMode::EnsureVilla()
{
	if (Villa)
	{
		return Villa;
	}

	for (TActorIterator<AUnchangedVilla> It(GetWorld()); It; ++It)
	{
		Villa = *It;
		break;
	}

	if (!Villa)
	{
		Villa = GetWorld()->SpawnActor<AUnchangedVilla>(FVector::ZeroVector, FRotator::ZeroRotator);
	}

	// the player is spawned before BeginPlay, so the geometry must exist now
	Villa->Build();
	return Villa;
}

AActor* AUnchangedGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (AUnchangedVilla* Found = EnsureVilla())
	{
		if (APlayerStart* Start = Found->GetLobbyStart())
		{
			return Start;
		}
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}
