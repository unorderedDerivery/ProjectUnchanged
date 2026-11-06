// ProjectUnchanged - scripted run through the real input path, for packaged smoke tests and the play clip

#include "UnchangedAutoPlay.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedPlayerController.h"
#include "ProjectUnchanged.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace
{
	constexpr float StepTimeoutSeconds = 40.0f;
	constexpr float Floor2 = 2000.0f;

	// a level restart builds a new controller and a new run; this tells the fail run it already died once
	bool GFailRunRestarted = false;

	FString GetMode()
	{
		FString Mode;
		FParse::Value(FCommandLine::Get(), TEXT("UnchangedAutoPlay="), Mode);
		return Mode;
	}
}

UUnchangedAutoPlay::UUnchangedAutoPlay()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool UUnchangedAutoPlay::IsRequested()
{
	return !GetMode().IsEmpty();
}

AUnchangedPlayerController* UUnchangedAutoPlay::GetPlayer() const
{
	return Cast<AUnchangedPlayerController>(GetOwner());
}

void UUnchangedAutoPlay::Goto(float X, float Y)
{
	FStep Step;
	Step.Type = EStep::Goto;
	Step.Target = FVector(X, Y, 0.0f);
	Steps.Add(Step);
}

void UUnchangedAutoPlay::Look(float X, float Y, float Z)
{
	FStep Step;
	Step.Type = EStep::Look;
	Step.Target = FVector(X, Y, Z);
	Steps.Add(Step);
}

void UUnchangedAutoPlay::Press(EUnchangedInput Input, float After)
{
	FStep Step;
	Step.Type = EStep::Press;
	Step.Input = Input;
	Steps.Add(Step);
	Wait(After);
}

void UUnchangedAutoPlay::Wait(float Seconds)
{
	FStep Step;
	Step.Type = EStep::Wait;
	Step.Seconds = Seconds;
	Steps.Add(Step);
}

void UUnchangedAutoPlay::Photo()
{
	FStep Raise;
	Raise.Type = EStep::Camera;
	Steps.Add(Raise);
	Wait(0.7f);

	FStep Shutter;
	Shutter.Type = EStep::Shutter;
	Steps.Add(Shutter);
	Wait(1.0f);

	Steps.Add(Raise);
	Wait(0.3f);
}

void UUnchangedAutoPlay::TakeElevator()
{
	Goto(220.0f, 0.0f);
}

void UUnchangedAutoPlay::Deliver(float X, float Y, float Z)
{
	Goto(X, Y > 0.0f ? 30.0f : -30.0f);
	Look(X, Y, Z);
	Press(EUnchangedInput::Knock);
	Press(EUnchangedInput::Knock);
}

void UUnchangedAutoPlay::BuildClear()
{
	const FName Door202(TEXT("F2_202"));
	const FName Door204(TEXT("F2_204"));

	auto Check = [this](EUnchangedStage Stage)
	{
		FStep Step;
		Step.Type = EStep::Check;
		Step.Stage = Stage;
		Steps.Add(Step);
	};

	// --- day 1 ---
	Wait(1.5f);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	TakeElevator();
	Look(0.0f, 0.0f, 110.0f);
	Press(EUnchangedInput::Primary, 1.2f);

	Goto(350.0f, 30.0f);
	Look(350.0f, 198.0f, Floor2 + 160.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();

	// no knock on purpose: this is what a hit looks like
	Goto(1300.0f, 30.0f);
	Look(1300.0f, 198.0f, Floor2 + 105.0f);
	Press(EUnchangedInput::Place, 3.0f);

	Press(EUnchangedInput::Knock);
	Press(EUnchangedInput::Knock);
	Press(EUnchangedInput::Place, 1.5f);

	Deliver(700.0f, 198.0f, Floor2 + 105.0f);
	Press(EUnchangedInput::Place, 2.0f);
	Check(EUnchangedStage::DayDone);

	TakeElevator();
	Look(0.0f, 0.0f, Floor2 + 110.0f);
	Press(EUnchangedInput::Primary, 1.2f);

	Goto(1200.0f, 0.0f);
	Look(1398.0f, 0.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- day 2 ---
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	TakeElevator();
	Look(0.0f, 0.0f, 110.0f);
	Press(EUnchangedInput::Primary, 1.2f);

	Goto(350.0f, 30.0f);
	Look(350.0f, 198.0f, Floor2 + 160.0f);
	Photo();

	Goto(860.0f, -30.0f);
	Look(860.0f, -198.0f, Floor2 + 140.0f);
	Photo();

	Goto(1800.0f, 60.0f);
	Look(1998.0f, 60.0f, Floor2 + 140.0f);
	Photo();

	// 204 answers the knock; the cargo waits until the sound stops
	Deliver(1300.0f, -198.0f, Floor2 + 105.0f);
	{
		FStep Step;
		Step.Type = EStep::WaitReplyEnd;
		Step.DoorId = Door204;
		Steps.Add(Step);
	}
	Wait(0.6f);
	Press(EUnchangedInput::Place, 1.5f);

	// 202 only takes cargo while its light is off
	Goto(700.0f, -30.0f);
	Look(700.0f, -198.0f, Floor2 + 105.0f);
	{
		FStep Step;
		Step.Type = EStep::WaitDark;
		Step.DoorId = Door202;
		Steps.Add(Step);
	}
	Press(EUnchangedInput::Knock, 0.5f);
	Press(EUnchangedInput::Knock, 0.5f);
	Press(EUnchangedInput::Place, 3.5f);
	Check(EUnchangedStage::AllDelivered);

	TakeElevator();
	Look(0.0f, 0.0f, Floor2 + 110.0f);
	Press(EUnchangedInput::Primary, 1.2f);

	Goto(1000.0f, -260.0f);
	Look(1100.0f, -380.0f, 78.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	Goto(1200.0f, 0.0f);
	Look(1398.0f, 0.0f, 110.0f);
	Press(EUnchangedInput::Primary, 6.0f);
	Check(EUnchangedStage::Exited);
}

void UUnchangedAutoPlay::BuildFail()
{
	if (GFailRunRestarted)
	{
		// made it back through RestartLevel to a playable first day
		Wait(1.0f);
		return;
	}
	GFailRunRestarted = true;

	Wait(1.0f);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary);
	TakeElevator();
	Look(0.0f, 0.0f, 110.0f);
	Press(EUnchangedInput::Primary);
	Goto(1300.0f, 30.0f);
	Look(1300.0f, 198.0f, Floor2 + 105.0f);
	for (int32 i = 0; i < UUnchangedDeliverySubsystem::MaxFlowers; ++i)
	{
		Press(EUnchangedInput::Place, 1.2f);
	}
	// the restart must come before this runs out, or the fail route reports FAIL
	Wait(20.0f);
	bExpectRestart = true;
}

void UUnchangedAutoPlay::BeginPlay()
{
	Super::BeginPlay();

	GetMode() == TEXT("fail") ? BuildFail() : BuildClear();

	// the recording window loses focus to nothing, but a stray click must not mute the game
	FApp::SetUnfocusedVolumeMultiplier(1.0f);

	if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedRecord")))
	{
		bRecording = true;
		UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 600.0f);
		// Tools/Record-Clip.ps1 lines the video up against this
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY RECORD START %lld"), FDateTime::UtcNow().ToUnixTimestamp() * 1000 + FDateTime::UtcNow().GetMillisecond());
	}

	UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY start, %d steps"), Steps.Num());
}

bool UUnchangedAutoPlay::RunStep(const FStep& Step, float DeltaTime)
{
	AUnchangedPlayerController* PC = GetPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Pawn || !Delivery)
	{
		return false;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

	switch (Step.Type)
	{
	case EStep::Goto:
	{
		const FVector Here = Pawn->GetActorLocation();
		const FVector ToTarget = FVector(Step.Target.X, Step.Target.Y, Here.Z) - Here;
		if (ToTarget.Size2D() < 25.0f)
		{
			return true;
		}
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), ToTarget.Rotation(), DeltaTime, 6.0f));
		Pawn->AddMovementInput(ToTarget.GetSafeNormal2D(), 1.0f);
		return false;
	}

	case EStep::Look:
	{
		const FRotator Wanted = (Step.Target - ViewLocation).Rotation();
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Wanted, DeltaTime, 7.0f));
		return (Wanted - PC->GetControlRotation()).GetNormalized().Euler().GetAbsMax() < 1.0f;
	}

	case EStep::Press:
		if (Step.Input == EUnchangedInput::Primary)
		{
			PC->OnPrimary();
		}
		else
		{
			PC->Interact(Step.Input);
		}
		return true;

	case EStep::Camera:
		PC->OnToggleCamera();
		return true;

	case EStep::Shutter:
		PC->OnShutter();
		return true;

	case EStep::Wait:
		return StepTime >= Step.Seconds;

	case EStep::WaitReplyEnd:
		return StepTime > 0.5f && !Delivery->IsReplyActive(Step.DoorId);

	case EStep::WaitDark:
		// right after it goes out, so the whole dark stretch is left for knocking
		bSawLit |= Delivery->IsDoorLit(Step.DoorId);
		return bSawLit && !Delivery->IsDoorLit(Step.DoorId);

	case EStep::Check:
		if (Delivery->GetStage() != Step.Stage)
		{
			Finish(false, FString::Printf(TEXT("step %d: stage is %d, expected %d"), Index, (int32)Delivery->GetStage(), (int32)Step.Stage));
		}
		return true;
	}
	return true;
}

void UUnchangedAutoPlay::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bDone)
	{
		return;
	}

	if (!Steps.IsValidIndex(Index))
	{
		const bool bFailRun = GetMode() == TEXT("fail");
		Finish(!bExpectRestart, bExpectRestart ? TEXT("no restart after the last flower") : bFailRun ? TEXT("failed run restarted") : TEXT("clear run reached the ending"));
		return;
	}

	StepTime += DeltaTime;
	if (RunStep(Steps[Index], DeltaTime))
	{
		UE_LOG(LogProjectUnchanged, Log, TEXT("AUTOPLAY step %d/%d done"), Index + 1, Steps.Num());
		++Index;
		StepTime = 0.0f;
	}
	else if (StepTime > StepTimeoutSeconds)
	{
		Finish(false, FString::Printf(TEXT("step %d timed out"), Index));
	}
}

void UUnchangedAutoPlay::Finish(bool bPass, const FString& Why)
{
	bDone = true;
	UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY %s: %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Why);

	float Delay = 0.1f;
	if (bRecording)
	{
		UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("clip"), FString());
		Delay = 3.0f;
	}
	GetWorld()->GetTimerManager().SetTimer(QuitTimer, this, &UUnchangedAutoPlay::Quit, Delay, false);
}

void UUnchangedAutoPlay::Quit()
{
	if (AUnchangedPlayerController* PC = GetPlayer())
	{
		PC->ConsoleCommand(TEXT("quit"));
	}
}
