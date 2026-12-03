// ProjectUnchanged - the worker's own footsteps as a sign (Docs/기획/확정_정리.md). On floor 3 they come to sound
// of dry grass, and nothing is set down until the worker has stepped into a stairwell and back. On floor 4 they stop
// sounding at all, and the worker goes no further until they are back. Both only on the days that floor is worked: on
// the way through to a floor above, the corridor is only a corridor

#include "UnchangedDeliverySubsystem.h"
#include "UnchangedFloorRules.h"
#include "UnchangedRuleIds.h"
#include "ProjectUnchanged.h"
#include "UnchangedFloor10.h"
#include "UnchangedMaze.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	const FName Floor3Id(TEXT("F3"));
	const FName Floor4Id(TEXT("F4"));
	// the villa tells the steps this often
	constexpr float TellSeconds = 0.1f;
	// below this the worker is standing, and makes no step to hear
	constexpr float WalkingSpeed = 40.0f;

	// floor 3: the grass comes after this much of the corridor has been walked, once or twice a day (which, the day
	// decides, the same again if the day is begun over). Twice a day, each after 25 to 45 m, sent the worker to the
	// stairs after nearly every box (12-02)
	constexpr float GrassWalkMin = 6000.0f;
	constexpr float GrassWalkMax = 9000.0f;

	// Floor 4: the same for the silence. From where it began, this much further on costs a flower; this far back the way
	// the worker came, kept for this long, brings the sound back, and then the stretch can be walked
	constexpr float SilentWalkMin = 3000.0f;
	constexpr float SilentWalkMax = 5000.0f;
	constexpr int32 SilentPerDay = 2;
	constexpr float SilentOnCm = 300.0f;
	constexpr float SilentBackCm = 150.0f;
	constexpr float SilentBackSeconds = 3.0f;
	// It only begins after this much walked in one straight line. Whoever has just turned a corner, or walked off from
	// a door at the end of a corridor, has a wall a metre behind them and could not step back at all (a run
	// stood there with no way to bring its steps back). After a straight stretch the way back is the
	// stretch itself
	constexpr float SilentStraightCm = 350.0f;
}

void UUnchangedDeliverySubsystem::ResetSteps()
{
	F3Grass.Reset();
	F3GrassWalked.Reset();
	F3GrassAt.Reset();
	F3GrassToday.Reset();
	F4Silent.Reset();
	F4SilentWalked.Reset();
	F4SilentAt.Reset();
	F4SilentToday.Reset();
	F4Straight.Reset();
}

void UUnchangedDeliverySubsystem::NoteSteps(const FString& PlayerId, int32 FloorNumber, const FVector& Location, const FVector& Velocity, bool bInStairwell)
{
	// what the steps sound of is kept up even while nothing else is (a fade, a day's end)
	StepSpots.Add(PlayerId, Location);
	StepFloors.Add(PlayerId, FloorNumber);
	if (bInStairwell) StepInStairwell.Add(PlayerId); else StepInStairwell.Remove(PlayerId);

	if (!CanAct())
	{
		return;
	}

	// a stairwell belongs to no floor: whoever has stood in one comes back onto the corridor that is really there
	if (bInStairwell)
	{
		if (F3Grass.Remove(PlayerId) > 0)
		{
			Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("GrassGone", "풀 밟는 소리가 그쳤다. 발소리가 계단에 울린다."));
			OnStateChanged.Broadcast();
		}
		F4Silent.Remove(PlayerId);
		return;
	}

	const FName FloorId = PlayersInTransit.Contains(PlayerId) ? FName() : GetFloorIdByNumber(FloorNumber);
	const FUnchangedFloorDefinition* Floor = FindFloor(FloorId);
	const bool bWorkedToday = Floor && FloorNumber == GetTodayFloorNumber();
	const float Speed = Velocity.Size2D();
	const float Walked = Speed > WalkingSpeed ? Speed * TellSeconds : 0.0f;

	if (FloorId == Floor3Id && bWorkedToday && Floor->RuleIds.Contains(UnchangedRuleId::NotOnGrass) && !F3Grass.Contains(PlayerId) && !IsFloorDark(FloorId))
	{
		float& At = F3GrassAt.FindOrAdd(PlayerId);
		if (At <= 0.0f)
		{
			At = FMath::FRandRange(GrassWalkMin, GrassWalkMax);
		}
		float& Sum = F3GrassWalked.FindOrAdd(PlayerId);
		Sum += Walked;
		int32& Today = F3GrassToday.FindOrAdd(PlayerId);
		const int32 GrassPerDay = 1 + int32(HashCombine(GetTypeHash(PlayerId), GetTypeHash(CurrentDay)) % 2u);
		if (Today < GrassPerDay && Sum >= At)
		{
			++Today;
			Sum = 0.0f;
			At = 0.0f;
			F3Grass.Add(PlayerId);
			NoteSign(PlayerId, FloorId, TEXT("grassSteps"));
			Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("GrassHeard", "발밑에서 풀 밟는 소리가 난다."));
			UE_LOG(LogProjectUnchanged, Log, TEXT("%s's steps sound of grass on floor 3 (%d of %d today)"), *PlayerId, Today, GrassPerDay);
			OnStateChanged.Broadcast();
		}
	}

	if (FloorId != Floor4Id || !bWorkedToday || !Floor->RuleIds.Contains(UnchangedRuleId::SilentSteps))
	{
		// off the floor is as good as having stepped back
		F4Silent.Remove(PlayerId);
		return;
	}

	FSilentSteps* Silent = F4Silent.Find(PlayerId);
	if (!Silent)
	{
		float& At = F4SilentAt.FindOrAdd(PlayerId);
		if (At <= 0.0f)
		{
			At = FMath::FRandRange(SilentWalkMin, SilentWalkMax);
		}
		float& Sum = F4SilentWalked.FindOrAdd(PlayerId);
		Sum += Walked;
		int32& Today = F4SilentToday.FindOrAdd(PlayerId);
		FStraightRun& Run = F4Straight.FindOrAdd(PlayerId);
		const FVector Dir = Velocity.GetSafeNormal2D();
		Run.Cm = Walked > 0.0f && FVector::DotProduct(Dir, Run.Dir) > 0.95f ? Run.Cm + Walked : Walked;
		Run.Dir = Dir;
		// it starts in mid-stride, so that "further on" has a direction, and with room behind to step back into
		if (Today < SilentPerDay && Sum >= At && Walked > 0.0f && Run.Cm >= SilentStraightCm)
		{
			Run.Cm = 0.0f;
			++Today;
			Sum = 0.0f;
			At = 0.0f;
			FSilentSteps Started;
			Started.Origin = Location;
			Started.Ahead = Velocity.GetSafeNormal2D();
			F4Silent.Add(PlayerId, Started);
			NoteSign(PlayerId, FloorId, TEXT("silentSteps"));
			Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("StepsGone", "걷고 있는데 내 발소리가 나지 않는다."));
			UE_LOG(LogProjectUnchanged, Log, TEXT("%s's steps went silent on floor 4 (%d of %d today)"), *PlayerId, Today, SilentPerDay);
			OnStateChanged.Broadcast();
		}
		return;
	}

	const float Along = FVector::DotProduct(Location - Silent->Origin, Silent->Ahead);
	if (Along > SilentOnCm)
	{
		F4Silent.Remove(PlayerId);
		FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::WalkOnSilent, FloorId, NAME_None);
		Obs.Conditions.Add(TEXT("silentSteps"), TEXT("true"));
		Obs.Outcome = EUnchangedOutcome::Harmed;
		UE_LOG(LogProjectUnchanged, Log, TEXT("%s walked on without the sound of their steps on floor 4"), *PlayerId);
		ApplyHarm(PlayerId, UnchangedRuleId::SilentSteps, FloorId, NAME_None, LOCTEXT("HarmedSilentSteps", "발소리 없이 걸었다. 세 걸음째에 발이 바닥에 닿지 않았다. 디딘 발목이 꺾였다가 돌아왔다.\n꽃 한 송이가 시들었다."));
		OnStateChanged.Broadcast();
		return;
	}

	// Back is wherever they came from, not only straight behind: the silence may start a stride after a corner, where
	// straight behind is a wall a metre off. Standing well away from where it began, and no further on, is back
	if (Along <= 0.0f && FVector::Dist2D(Location, Silent->Origin) > SilentBackCm)
	{
		Silent->BackSeconds += TellSeconds;
		if (Silent->BackSeconds >= SilentBackSeconds)
		{
			F4Silent.Remove(PlayerId);
			Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("StepsBack", "발소리가 돌아왔다."));
			OnStateChanged.Broadcast();
		}
	}
	else
	{
		Silent->BackSeconds = 0.0f;
	}
}

#undef LOCTEXT_NAMESPACE

FName UUnchangedDeliverySubsystem::GetStepSurface(const FString& PlayerId) const
{
	if (StepInStairwell.Contains(PlayerId))
	{
		return TEXT("Stair");
	}
	if (IsOnGrass(PlayerId))
	{
		return TEXT("Grass");
	}
	const int32 Floor = StepFloors.FindRef(PlayerId);
	if (UnchangedMaze::IsFloor(Floor))
	{
		return TEXT("Concrete");
	}
	if (Floor == 10)
	{
		// the finish ends half a door short of the first door past it; the elevator end is always finished
		const float Edge = UnchangedFloor10::FirstDoorY - UnchangedFloor10::DoorPitch * 0.5f + UnchangedFloor10::DoorPitch * UnchangedFloor10::FinishedDoors(CurrentDay);
		const FVector* Spot = StepSpots.Find(PlayerId);
		return Spot && Spot->Y > Edge ? FName(TEXT("Concrete")) : FName(TEXT("Sheet"));
	}
	return TEXT("Terrazzo");
}
