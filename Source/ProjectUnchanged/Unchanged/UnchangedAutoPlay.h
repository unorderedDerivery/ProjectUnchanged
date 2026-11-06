// ProjectUnchanged - scripted run through the real input path, for packaged smoke tests and the play clip

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UnchangedInteractables.h"
#include "UnchangedTypes.h"
#include "UnchangedAutoPlay.generated.h"

class AUnchangedPlayerController;

/**
 *  Only exists with -UnchangedAutoPlay=clear|fail on the command line.
 *  Walks, looks and presses through the same controller calls a player uses, then logs AUTOPLAY PASS or FAIL and quits.
 *  -UnchangedRecord also writes the game's audio to Saved/BouncedWavFiles/clip.wav.
 */
UCLASS()
class PROJECTUNCHANGED_API UUnchangedAutoPlay : public UActorComponent
{
	GENERATED_BODY()

public:

	UUnchangedAutoPlay();

	static bool IsRequested();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;

	enum class EStep : uint8 { Goto, Look, Press, Camera, Shutter, Wait, WaitReplyEnd, WaitDark, Check };

	struct FStep
	{
		EStep Type = EStep::Wait;
		FVector Target = FVector::ZeroVector;
		EUnchangedInput Input = EUnchangedInput::Primary;
		float Seconds = 0.0f;
		FName DoorId;
		EUnchangedStage Stage = EUnchangedStage::Working;
	};

	void Goto(float X, float Y);
	void Look(float X, float Y, float Z);
	void Press(EUnchangedInput Input, float After = 0.7f);
	void Wait(float Seconds);
	void Photo();
	void TakeElevator();
	void Deliver(float X, float Y, float Z);
	void BuildClear();
	void BuildFail();

	bool RunStep(const FStep& Step, float DeltaTime);
	void Finish(bool bPass, const FString& Why);
	void Quit();

	AUnchangedPlayerController* GetPlayer() const;

	TArray<FStep> Steps;
	int32 Index = 0;
	float StepTime = 0.0f;
	bool bSawLit = false;
	bool bDone = false;
	bool bRecording = false;
	bool bExpectRestart = false;
	FTimerHandle QuitTimer;
};
