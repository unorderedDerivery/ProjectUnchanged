// ProjectUnchanged - procedural greybox of the villa (lobby + floor 2 corridor)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UnchangedVilla.generated.h"

class UMaterialInterface;
class UPointLightComponent;
class APlayerStart;

/**
 *  Builds the first vertical slice in code so any empty level can host it.
 *  Floors are stacked far apart in Z and connected only through elevators.
 */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedVilla : public AActor
{
	GENERATED_BODY()

public:

	AUnchangedVilla();

	/** Spawns geometry, lights and interactables. Safe to call more than once. */
	void Build();

	APlayerStart* GetLobbyStart() const { return LobbyStart; }

	/** Lights stutter for a while, then settle at EndScale of their normal brightness */
	void FlickerLights(float Seconds, float EndScale);

protected:

	virtual void BeginPlay() override;

	/** Height of floor 2 above the lobby */
	UPROPERTY(EditAnywhere, Category="Villa", meta=(Units="cm"))
	float Floor2Z = 2000.0f;

	UPROPERTY(EditAnywhere, Category="Villa")
	TObjectPtr<UMaterialInterface> WallMaterial;

	UPROPERTY(EditAnywhere, Category="Villa")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY()
	TObjectPtr<APlayerStart> LobbyStart;

	/** Fixed exposure: the template's auto exposure brightened the corridor back up */
	UPROPERTY(EditAnywhere, Category="Villa")
	float ExposureBias = 0.8f;

	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lights;

	TArray<float> LightIntensities;
	FTimerHandle FlickerTimer;
	float LightScale = 1.0f;
	float FlickerEndScale = 1.0f;
	double FlickerEndTime = 0.0;

	bool bBuilt = false;

	void TickFlicker();
	void ApplyLightScale(float Scale);
	void AddPostProcess();

	/** Adds an axis-aligned box given its center and full size in cm, relative to the villa */
	void AddBox(const FVector& Center, const FVector& Size, UMaterialInterface* Material);

	/** Floor, ceiling and four walls of an axis-aligned room */
	void AddRoom(const FVector& Min, const FVector& Max, float Thickness);

	void AddLight(const FVector& Location, float Intensity, const FLinearColor& Color);

	template<class T>
	T* SpawnPart(const FVector& Location, float Yaw)
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return GetWorld()->SpawnActor<T>(GetActorTransform().TransformPosition(Location), FRotator(0.0f, Yaw, 0.0f) + GetActorRotation(), Params);
	}
};
