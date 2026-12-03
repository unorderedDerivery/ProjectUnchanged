// ProjectUnchanged - session state and authoritative delivery judgement

#include "UnchangedDeliverySubsystem.h"
#include "UnchangedFloorRules.h"
#include "UnchangedRuleIds.h"
#include "UnchangedTeams.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UnchangedFloor10.h"
#include "ProjectUnchanged.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	// TEMP: light rhythm and reply length for the slice, tune in playtests
	constexpr float LightCycleSeconds = 11.0f;
	constexpr float LightOnSeconds = 5.0f;
	constexpr float ReplySeconds = 5.0f;
	constexpr float ProbeCycleSeconds = 13.0f;
	constexpr float ProbeOnSeconds = 5.0f;
	constexpr float ReadCycleSeconds = 14.0f;
	constexpr float ReadOnSeconds = 6.0f;

	// TEMP: blackout rhythm on floors with the darkness rule, the same on both of a floor's days: the building does not go
	// by the calendar. The second visit is harder for where its cargo goes and for what was done overnight
	// The lights go out at no fixed beat: the wait before each blackout is drawn anew between these two.
	// On a clock the player learned to cross the corridor between two of them; now any stretch of it may go dark.
	// The average is what the fixed cycle was (55 s)
	constexpr float BlackoutWaitMin = 22.0f;
	constexpr float BlackoutWaitMax = 80.0f;
	// the floor's first day: the first blackout waits until the board has been read and a round begun (12-02)
	constexpr float FirstDayBlackoutMin = 90.0f;
	constexpr float FirstDayBlackoutMax = 120.0f;
	constexpr float BlackoutSeconds = 4.0f;
	constexpr float BlackoutWarningSeconds = 1.2f;

	/** Time to stop after the lights go out before moving counts */
	// time to stop: a worker mid-stride when the lights go cannot be still at once (0.6 s caught them walking, 12-02)
	constexpr float BlackoutGraceSeconds = 1.5f;
	constexpr float StillSpeed = 40.0f;
	constexpr float MatHarmCooldownSeconds = 3.0f;
	constexpr float DoorHarmCooldownSeconds = 1.5f;

	/** What a record is called in messages; a torn page's id would give away what it belongs to */
	FText RecordName(const FUnchangedEvidence& Record)
	{
		return Record.Medium == EUnchangedEvidenceMedium::TornPage ? LOCTEXT("TornPageRecord", "찢긴 종이") : FText::FromName(Record.EvidenceId);
	}
}

const FName UUnchangedDeliverySubsystem::LedgerId(TEXT("EV-L-02"));

#if !UE_BUILD_SHIPPING
// test helpers for playing a later day without replaying the ones before it; never in a shipped build
static UUnchangedDeliverySubsystem* DebugDelivery(UWorld* World, FString& OutPlayer)
{
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	OutPlayer = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	return World ? World->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
}

static FAutoConsoleCommandWithWorldAndArgs GUnchangedFlowersCommand(
	TEXT("Unchanged.Flowers"), TEXT("Unchanged.Flowers [n]: sets the flowers left (default: full)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		FString Player;
		if (UUnchangedDeliverySubsystem* Delivery = DebugDelivery(World, Player))
		{
			Delivery->DebugSetFlowers(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : UUnchangedDeliverySubsystem::MaxFlowers);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GUnchangedDayCommand(
	TEXT("Unchanged.Day"), TEXT("Unchanged.Day <n>: finishes every day before n as if delivered and starts day n in the lobby"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		FString Player;
		if (UUnchangedDeliverySubsystem* Delivery = DebugDelivery(World, Player); Delivery && Args.Num() > 0)
		{
			Delivery->DebugSkipToDay(Player, FCString::Atoi(*Args[0]));
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GUnchangedFinishDayCommand(
	TEXT("Unchanged.FinishDay"), TEXT("Unchanged.FinishDay: today's cargo counts as delivered; on the last day the book appears"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		FString Player;
		if (UUnchangedDeliverySubsystem* Delivery = DebugDelivery(World, Player))
		{
			Delivery->DebugFinishDay(Player);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GUnchangedLampsCommand(
	TEXT("Unchanged.Lamps"), TEXT("Unchanged.Lamps <seconds>: seconds between one corridor lamp going out and the next on floors that count them (default 30)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		FString Player;
		if (UUnchangedDeliverySubsystem* Delivery = DebugDelivery(World, Player); Delivery && Args.Num() > 0)
		{
			Delivery->DebugSetLampSeconds(FCString::Atof(*Args[0]));
		}
	}));
#endif

void UUnchangedDeliverySubsystem::DebugSetLampSeconds(float Seconds)
{
	Content.LampSeconds = FMath::Max(1.0f, Seconds);
	UE_LOG(LogProjectUnchanged, Log, TEXT("Debug: a lamp goes out every %.0f s"), Content.LampSeconds);
}

void UUnchangedDeliverySubsystem::DebugSetFlowers(int32 Count)
{
	Flowers = FMath::Clamp(Count, 1, MaxFlowers);
	if (Stage == EUnchangedStage::Failed)
	{
		Stage = EUnchangedStage::Working;
		// the last flower may have gone after the day's last door: the day is done again, not stuck at work
		FString Player;
		for (const FUnchangedDelivery& D : Deliveries)
		{
			if (D.Day == CurrentDay && !D.AssignedPlayer.IsEmpty())
			{
				Player = D.AssignedPlayer;
				break;
			}
		}
		RefreshStage(Player);
	}
	UE_LOG(LogProjectUnchanged, Log, TEXT("Debug: flowers set to %d"), Flowers);
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::DebugFinishDay(const FString& PlayerId)
{
	for (FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day == CurrentDay && D.Status != EUnchangedDeliveryStatus::Delivered)
		{
			D.Status = EUnchangedDeliveryStatus::Delivered;
			D.AssignedPlayer = PlayerId;
		}
	}
	RefreshStage(PlayerId);
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::DebugSkipToDay(const FString& PlayerId, int32 Day)
{
	Day = FMath::Clamp(Day, 1, Content.LastDay);
	if (FindEvidence(LedgerId) && !IsRecordCaptured(LedgerId))
	{
		CaptureRecord(PlayerId, LedgerId);
	}
	if (Stage == EUnchangedStage::Failed)
	{
		Stage = EUnchangedStage::Working;
		Flowers = MaxFlowers;
	}
	while (CurrentDay < Day)
	{
		for (FUnchangedDelivery& D : Deliveries)
		{
			if (D.Day <= CurrentDay && D.Status != EUnchangedDeliveryStatus::Delivered)
			{
				D.Status = EUnchangedDeliveryStatus::Delivered;
				D.AssignedPlayer = PlayerId;
			}
		}
		Stage = EUnchangedStage::DayDone;
		StartNextDay(PlayerId);
	}
	UE_LOG(LogProjectUnchanged, Log, TEXT("Debug: now day %d"), CurrentDay);
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Content = UnchangedDemoContent::Make();
	Deliveries = Content.Deliveries;
	DayStartDeliveries = Deliveries;

	for (const FName EvidenceId : Content.StartingEvidenceIds)
	{
		if (const FUnchangedEvidence* Found = FindEvidence(EvidenceId))
		{
			FUnchangedEvidence& Captured = CapturedEvidence.Add_GetRef(*Found);
			Captured.CapturedAt = 0.0;
		}
	}
}

void UUnchangedDeliverySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	DoorHarmCooldown = DoorHarmCooldownSeconds;
	InWorld.GetTimerManager().SetTimer(LightTimer, FTimerDelegate::CreateUObject(this, &UUnchangedDeliverySubsystem::TickDoorLights), 0.25f, true);
}

void UUnchangedDeliverySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LightTimer);
		for (TPair<FName, FTimerHandle>& Pair : ReplyTimers)
		{
			World->GetTimerManager().ClearTimer(Pair.Value);
		}
	}
	Super::Deinitialize();
}

bool UUnchangedDeliverySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

FString UUnchangedDeliverySubsystem::GetPlayerId(const AController* Controller)
{
	if (Controller && Controller->PlayerState)
	{
		return FString::Printf(TEXT("P%d"), Controller->PlayerState->GetPlayerId());
	}
	return TEXT("P?");
}

const FUnchangedDoorDefinition* UUnchangedDeliverySubsystem::FindDoor(FName DoorId) const
{
	return Content.Doors.FindByPredicate([&](const FUnchangedDoorDefinition& D) { return D.DoorId == DoorId; });
}

const FUnchangedFloorDefinition* UUnchangedDeliverySubsystem::FindFloor(FName FloorId) const
{
	return Content.Floors.FindByPredicate([&](const FUnchangedFloorDefinition& F) { return F.FloorId == FloorId; });
}

const FUnchangedEvidence* UUnchangedDeliverySubsystem::FindEvidence(FName EvidenceId) const
{
	return Content.Evidence.FindByPredicate([&](const FUnchangedEvidence& E) { return E.EvidenceId == EvidenceId; });
}

bool UUnchangedDeliverySubsystem::IsCarryingFor(const FString& PlayerId, FName DoorId) const
{
	const FName CargoDoor = ResolveCargoDoor(DoorId);
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		// a box with no number on it can be put down at any door of its floor; nothing says it shouldn't be
		const bool bForDoor = D.bLabelErased ? Door && Door->FloorId == D.FloorId : D.DoorId == CargoDoor;
		return bForDoor && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
	}) || (HasSwappedPlate(DoorId) && Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		// the flat behind this door today is the one the cargo's label names: it belongs here, whatever the wall says
		const FUnchangedDoorDefinition* Named = FindDoor(D.DoorId);
		return Named && Door && Named->FloorId == Door->FloorId && Named->RoomLabel == Door->TrueLabel
			&& D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
	}));
}

int32 UUnchangedDeliverySubsystem::CountCarried(const FString& PlayerId) const
{
	int32 Count = 0;
	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId)
		{
			++Count;
		}
	}
	return Count;
}

bool UUnchangedDeliverySubsystem::HasPendingCargo() const
{
	return Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.Status == EUnchangedDeliveryStatus::Pending && D.Day <= CurrentDay;
	});
}

bool UUnchangedDeliverySubsystem::IsCargoAtDoor(FName DoorId) const
{
	// gone by the next morning. Nobody lives here, and nobody says where it went
	// where two flats have changed places, the box stands at the door it was really set down at
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	const bool bSwapped = HasSwappedPlate(DoorId);
	return Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		const FUnchangedDoorDefinition* Named = bSwapped ? FindDoor(D.DoorId) : nullptr;
		const bool bHere = bSwapped ? Named && Named->FloorId == Door->FloorId && Named->RoomLabel == Door->TrueLabel : D.DoorId == DoorId;
		return bHere && D.Status == EUnchangedDeliveryStatus::Delivered && !D.bReturnedToCounter && D.Day == CurrentDay;
	});
}

bool UUnchangedDeliverySubsystem::IsRecordCaptured(FName EvidenceId) const
{
	return CapturedEvidence.ContainsByPredicate([&](const FUnchangedEvidence& E) { return E.EvidenceId == EvidenceId; });
}

bool UUnchangedDeliverySubsystem::IsRecordAvailable(FName EvidenceId) const
{
	return !Content.RecoveryTasks.ContainsByPredicate([&](const FUnchangedRecoveryTask& Task)
	{
		return Task.Day > CurrentDay && Task.EvidenceIds.Contains(EvidenceId);
	});
}

TArray<FName> UUnchangedDeliverySubsystem::GetMissingRecords() const
{
	TArray<FName> Missing;
	for (const FUnchangedRecoveryTask& Task : Content.RecoveryTasks)
	{
		if (Task.Day != CurrentDay)
		{
			continue;
		}
		for (const FName EvidenceId : Task.EvidenceIds)
		{
			if (!IsRecordCaptured(EvidenceId))
			{
				Missing.Add(EvidenceId);
			}
		}
	}
	return Missing;
}

void UUnchangedDeliverySubsystem::GetRecoveryProgress(int32& OutFound, int32& OutTotal) const
{
	OutFound = 0;
	OutTotal = 0;
	for (const FUnchangedRecoveryTask& Task : Content.RecoveryTasks)
	{
		if (Task.Day == CurrentDay)
		{
			OutTotal += Task.EvidenceIds.Num();
		}
	}
	OutFound = OutTotal - GetMissingRecords().Num();
}

bool UUnchangedDeliverySubsystem::IsRecordTakenAway(FName EvidenceId) const
{
	// Notes go with the player the moment they are photographed; the office's own papers and the boards stay. What is
	// still on a wall is what has not been found yet: with a dozen sheets on a floor, the one left out could not be told
	// from the eleven already taken while those stayed up until the evening
	if (Content.StaysOnWall.Contains(EvidenceId))
	{
		return false;
	}
	return CapturedEvidence.ContainsByPredicate([&](const FUnchangedEvidence& E)
	{
		return E.EvidenceId == EvidenceId && E.CapturedDay > 0
			&& (E.Medium == EUnchangedEvidenceMedium::HandNote || E.Medium == EUnchangedEvidenceMedium::TornPage);
	});
}

FName UUnchangedDeliverySubsystem::GetFloorIdByNumber(int32 FloorNumber) const
{
	const FUnchangedFloorDefinition* Floor = Content.Floors.FindByPredicate([&](const FUnchangedFloorDefinition& F) { return F.FloorNumber == FloorNumber; });
	return Floor ? Floor->FloorId : NAME_None;
}

bool UUnchangedDeliverySubsystem::HasMat(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->bHasMat;
}

bool UUnchangedDeliverySubsystem::IsMirroredBoxDoor(FName DoorId) const
{
	return Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D) { return D.bMirroredBox && D.DoorId == DoorId && D.Day == CurrentDay; });
}

bool UUnchangedDeliverySubsystem::IsMatWet(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->bHasMat && Door->WetFromDay > 0 && CurrentDay >= Door->WetFromDay;
}

bool UUnchangedDeliverySubsystem::HasShoes(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->bHasShoes;
}

bool UUnchangedDeliverySubsystem::IsOneShoe(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->bHasShoes && Door->OneShoeOnDay > 0 && Door->OneShoeOnDay == CurrentDay && !ShoesReturned.Contains(DoorId);
}

bool UUnchangedDeliverySubsystem::IsStrayShoeOut(FName DoorId) const
{
	if (!IsOneShoe(DoorId))
	{
		return false;
	}
	for (const TPair<FString, FName>& Pair : CarriedShoes)
	{
		if (Pair.Value == DoorId)
		{
			return false;
		}
	}
	return true;
}

void UUnchangedDeliverySubsystem::TakeStrayShoe(const FString& PlayerId, FName DoorId)
{
	if (!CanAct() || !IsStrayShoeOut(DoorId) || CarriedShoes.Contains(PlayerId))
	{
		return;
	}
	CarriedShoes.Add(PlayerId, DoorId);
	if (const FUnchangedDoorDefinition* Door = FindDoor(DoorId))
	{
		NoteSign(PlayerId, Door->FloorId, TEXT("oneShoe"));
	}
	Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("TookShoe", "신발 한 짝을 주웠다. 짝이 없다."));
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::CargoPicked, NAME_None);
	OnStateChanged.Broadcast();
}

bool UUnchangedDeliverySubsystem::ReturnShoe(const FString& PlayerId, FName DoorId)
{
	if (!CanAct() || CarriedShoes.FindRef(PlayerId) != DoorId || !IsOneShoe(DoorId))
	{
		return false;
	}
	CarriedShoes.Remove(PlayerId);
	ShoesReturned.Add(DoorId);
	Say(PlayerId, EUnchangedSpeaker::Field, FText::Format(LOCTEXT("ReturnedShoe", "주운 신발을 {0}호 앞에 남은 한 짝 옆에 맞춰 놓았다. 한 켤레가 됐다."), FText::FromString(GetDoorLabel(DoorId))));
	OnReaction.Broadcast(FString(), EUnchangedReaction::ShoesTurned, DoorId);
	OnStateChanged.Broadcast();
	return true;
}

bool UUnchangedDeliverySubsystem::IsDoorOffPlan(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->bOffPlan;
}

FName UUnchangedDeliverySubsystem::ResolveCargoDoor(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && !Door->MimicsDoorId.IsNone() && Door->MimicFromDay > 0 && CurrentDay >= Door->MimicFromDay ? Door->MimicsDoorId : DoorId;
}

FString UUnchangedDeliverySubsystem::GetDoorLabel(FName DoorId) const
{
	if (IsPlateBlank(DoorId))
	{
		return FString();
	}
	const FUnchangedDoorDefinition* Door = FindDoor(ResolveCargoDoor(DoorId));
	return Door ? Door->RoomLabel : FString();
}

FString UUnchangedDeliverySubsystem::GetMirrorLabel(FName DoorId) const
{
	return HasSwappedPlate(DoorId) ? FindDoor(DoorId)->TrueLabel : GetDoorLabel(DoorId);
}

bool UUnchangedDeliverySubsystem::IsFollowed(const FString& PlayerId) const
{
	const FStairSession* Session = StairSessions.Find(PlayerId);
	return Session && Session->bFollowed;
}

bool UUnchangedDeliverySubsystem::HasCheckedBoards(int32 FloorNumber, TArray<FString>* OutMissing) const
{
	const FName Board(*FString::Printf(TEXT("F%d_BOARD"), FloorNumber));
	const FName Map(*FString::Printf(TEXT("F%d_MAP"), FloorNumber));

	// the board is photographed again every day; the plan never changes
	const bool bBoard = ResolveBoard(Board).IsNone() || BoardPhotos.Contains(FString::Printf(TEXT("%s|%d"), *Board.ToString(), CurrentDay));
	const FName MapRecord = ResolveBoard(Map);
	const bool bMap = MapRecord.IsNone() || IsRecordCaptured(MapRecord);

	if (OutMissing)
	{
		if (!bBoard)
		{
			OutMissing->Add(TEXT("게시판"));
		}
		if (!bMap)
		{
			OutMissing->Add(TEXT("대피 안내도"));
		}
	}
	return bBoard && bMap;
}

FUnchangedReviewResult UUnchangedDeliverySubsystem::ReviewHypothesis(const FString& PlayerId, const FUnchangedHypothesis& Hypothesis) const
{
	TArray<FUnchangedObservation> Own = Observations.FilterByPredicate([&](const FUnchangedObservation& O) { return O.PlayerId == PlayerId; });
	return UnchangedReview::Review(Hypothesis, Own, Content.Doors);
}

const FUnchangedNotebookEntry& UUnchangedDeliverySubsystem::WriteHypothesis(const FString& PlayerId, const FUnchangedHypothesis& Hypothesis)
{
	FUnchangedNotebookEntry& Entry = Notebook.AddDefaulted_GetRef();
	Entry.PlayerId = PlayerId;
	// deleted lines leave gaps, so the count can't number the next one
	for (const FUnchangedNotebookEntry& Written : GetNotebook(PlayerId))
	{
		Entry.Number = FMath::Max(Entry.Number, Written.Number + 1);
	}
	Entry.Hypothesis = Hypothesis;
	// floor 9: what is written in the notebook is noticed, once a day
	if (GetPlayerFloor(PlayerId) == FName(TEXT("F9")) && CanAct())
	{
		HeadOfficeSay(PlayerId, TEXT("notebook"), LOCTEXT("HO_Notebook", "수첩 기록은 회수 대상이 아닙니다. 앞 조의 수첩은 회수되지 않았습니다."));
	}
	Entry.Result = ReviewHypothesis(PlayerId, Hypothesis);
	if (!RecogniseHidden(PlayerId, Entry))
	{
		CompareWithNotebook(PlayerId, Entry);
		FindRelatedRecords(Entry);
	}

	UE_LOG(LogProjectUnchanged, Log, TEXT("[%s] notebook #%d \"%s\" (%s) -> %s"), *PlayerId, Entry.Number, *Hypothesis.Text,
		*UnchangedReview::DescribeHypothesis(Hypothesis).ToString(), *UnchangedReview::GetVerdictLabel(Entry.Result.Verdict).ToString());

	OnStateChanged.Broadcast();
	return Entry;
}

void UUnchangedDeliverySubsystem::SetNotebookStruck(const FString& PlayerId, int32 Number, bool bStruck)
{
	FUnchangedNotebookEntry* Entry = Notebook.FindByPredicate([&](const FUnchangedNotebookEntry& E) { return E.PlayerId == PlayerId && E.Number == Number; });
	if (!Entry || Entry->bStruckOut == bStruck)
	{
		return;
	}

	Entry->bStruckOut = bStruck;
	++Entry->StrikeEdits;

	UE_LOG(LogProjectUnchanged, Log, TEXT("[%s] notebook #%d %s"), *PlayerId, Number, bStruck ? TEXT("struck out") : TEXT("line taken back"));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::DeleteNotebookEntry(const FString& PlayerId, int32 Number)
{
	const FUnchangedNotebookEntry* Entry = Notebook.FindByPredicate([&](const FUnchangedNotebookEntry& E) { return E.PlayerId == PlayerId && E.Number == Number; });
	if (Entry)
	{
		// a line that no longer exists can't stay in the rulebook either
		const FString Title = Entry->Hypothesis.Text.IsEmpty() ? UnchangedReview::DescribeHypothesis(Entry->Hypothesis).ToString() : Entry->Hypothesis.Text;
		SetRuleKept(PlayerId, Entry->Hypothesis.FloorId, Title, FString(), false);
		Notebook.RemoveAll([&](const FUnchangedNotebookEntry& E) { return E.PlayerId == PlayerId && E.Number == Number; });
		UE_LOG(LogProjectUnchanged, Log, TEXT("[%s] notebook #%d deleted"), *PlayerId, Number);
		OnStateChanged.Broadcast();
	}
}

FName UUnchangedDeliverySubsystem::GetBoardPlace(FName EvidenceId) const
{
	for (const FUnchangedBoardPosting& Posting : Content.BoardPostings)
	{
		if (Posting.EvidenceId != EvidenceId)
		{
			continue;
		}
		// "F6_BOARD2" and "MIRROR6_BOARD" stand at "F6_BOARD"
		FString Place = Posting.BoardId.ToString();
		if (Place.StartsWith(TEXT("MIRROR")))
		{
			Place = TEXT("F") + Place.RightChop(6);
		}
		while (Place.Len() > 0 && FChar::IsDigit(Place[Place.Len() - 1]))
		{
			Place.LeftChopInline(1);
		}
		return FName(*Place);
	}
	return NAME_None;
}

FString UUnchangedDeliverySubsystem::ReadRuleLine(const FUnchangedEvidence& Record, const TArray<FString>& Lines, int32 Index)
{
	const FString Line = Lines[Index].TrimStartAndEnd();
	if (Record.Medium == EUnchangedEvidenceMedium::HandNote)
	{
		// the first line of a note is its signature
		return Index == 0 ? FString() : Line;
	}
	if (Record.Medium != EUnchangedEvidenceMedium::PostedNotice)
	{
		return FString();
	}

	// a notice's rules are its numbered lines; the rulebook has its own order, so the number goes
	int32 Dot = INDEX_NONE;
	if (Line.IsEmpty() || !FChar::IsDigit(Line[0]) || !Line.FindChar(TEXT('.'), Dot))
	{
		return FString();
	}
	return Line.RightChop(Dot + 1).TrimStart();
}

TArray<FUnchangedKeptRule> UUnchangedDeliverySubsystem::GetKeptRules(const FString& PlayerId) const
{
	return KeptRules.FilterByPredicate([&](const FUnchangedKeptRule& Rule) { return Rule.PlayerId == PlayerId; });
}

bool UUnchangedDeliverySubsystem::IsRuleKept(const FString& PlayerId, FName FloorId, const FString& Text) const
{
	return KeptRules.ContainsByPredicate([&](const FUnchangedKeptRule& Rule) { return Rule.PlayerId == PlayerId && Rule.FloorId == FloorId && Rule.Text == Text; });
}

void UUnchangedDeliverySubsystem::SetRuleKept(const FString& PlayerId, FName FloorId, const FString& Text, const FString& Source, bool bKeep)
{
	if (bKeep == IsRuleKept(PlayerId, FloorId, Text))
	{
		return;
	}

	if (bKeep)
	{
		KeptRules.Add({ PlayerId, FloorId, Text, Source });
	}
	else
	{
		KeptRules.RemoveAll([&](const FUnchangedKeptRule& Rule) { return Rule.PlayerId == PlayerId && Rule.FloorId == FloorId && Rule.Text == Text; });
	}
	++RulebookEdits;
	OnStateChanged.Broadcast();
}

TArray<FString> UUnchangedDeliverySubsystem::GetEvidenceOrder(const FString& PlayerId, FName FloorId) const
{
	const TArray<FString>* Keys = EvidenceOrders.Find(PlayerId + TEXT("|") + FloorId.ToString());
	return Keys ? *Keys : TArray<FString>();
}

void UUnchangedDeliverySubsystem::SetEvidenceOrder(const FString& PlayerId, FName FloorId, const TArray<FString>& Keys)
{
	EvidenceOrders.Add(PlayerId + TEXT("|") + FloorId.ToString(), Keys);
	++OrderEdits;
}

TArray<FUnchangedNotebookEntry> UUnchangedDeliverySubsystem::GetNotebook(const FString& PlayerId) const
{
	return Notebook.FilterByPredicate([&](const FUnchangedNotebookEntry& E) { return E.PlayerId == PlayerId; });
}

FUnchangedObservation& UUnchangedDeliverySubsystem::AddObservation(const FString& PlayerId, EUnchangedAction Action, FName FloorId, FName DoorId)
{
	FUnchangedObservation& Obs = Observations.AddDefaulted_GetRef();
	Obs.Day = CurrentDay;
	Obs.EventId = NextEventId++;
	Obs.FloorId = FloorId;
	Obs.DoorId = DoorId;
	Obs.PlayerId = PlayerId;
	Obs.Action = Action;
	Obs.Timestamp = GetRecordClock();
	return Obs;
}

void UUnchangedDeliverySubsystem::NoteIncident(const FString& PlayerId, FName FloorId, FName DoorId, const TCHAR* ConditionKey, bool bSo, bool bHarmed)
{
	if (FloorId.IsNone())
	{
		return;
	}
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Incident, FloorId, DoorId);
	Obs.Conditions.Add(ConditionKey, bSo ? TEXT("true") : TEXT("false"));
	Obs.Outcome = bHarmed ? EUnchangedOutcome::Harmed : EUnchangedOutcome::Nothing;
	UE_LOG(LogProjectUnchanged, Log, TEXT("[%s] remembered on %s: %s is %s, %s"), *PlayerId, *FloorId.ToString(), ConditionKey,
		bSo ? TEXT("so") : TEXT("not so"), bHarmed ? TEXT("harmed") : TEXT("unharmed"));
}

FName UUnchangedDeliverySubsystem::IncidentFloor(const FString& PlayerId, const TCHAR* ConditionKey) const
{
	const FName Here = GetPlayerFloor(PlayerId);
	const FUnchangedFloorDefinition* Floor = FindFloor(Here);
	for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
	{
		if (FCString::Strcmp(Condition.Key, ConditionKey) == 0)
		{
			return Floor && Condition.IsOnFloor(Floor->FloorNumber) ? Here : GetFloorIdByNumber(Condition.Floor);
		}
	}
	return Here;
}

void UUnchangedDeliverySubsystem::MazeNote(const FString& PlayerId, const TCHAR* ConditionKey, bool bSo)
{
	if (CanAct())
	{
		NoteIncident(PlayerId, IncidentFloor(PlayerId, ConditionKey), NAME_None, ConditionKey, bSo, false);
	}
}

void UUnchangedDeliverySubsystem::Say(const FString& PlayerId, EUnchangedSpeaker Speaker, const FText& Message) const
{
	UE_LOG(LogProjectUnchanged, Log, TEXT("[%s] %s"), *PlayerId, *Message.ToString());
	OnMessage.Broadcast(PlayerId, Speaker, Message);
}

TArray<FName> UUnchangedDeliverySubsystem::GetListedHints(const FString& PlayerId, int32 FloorNumber) const
{
	TArray<FName> Listed;

	// the last step of "어디서 막혔는지 모르겠다" was opened on this floor: everything that is there today is named
	const bool bAllOfFloor = GetHintStep(PlayerId, UnchangedHints::LostId(FloorNumber)) >= UnchangedHints::StepCount;

	// the floor's own places first, then the elevator's and the stairs', which are kept with floor 1 and listed everywhere:
	// whoever lost a flower on the stairs opens the window on the floor they came out at
	for (const bool bBuilding : { false, true })
	{
		for (const FUnchangedHint& Hint : UnchangedHints::GetAll())
		{
			if (bBuilding ? Hint.FloorNumber != 1 || FloorNumber == 1 : Hint.FloorNumber != FloorNumber)
			{
				continue;
			}
			const FName HintFloor = GetFloorIdByNumber(Hint.FloorNumber);
			const bool bThereToday = CurrentDay >= Hint.FromDay;

			// a hint once opened stays in the list whatever else changes
			bool bListed = GetHintStep(PlayerId, Hint.Id) > 0;

			// a rule that has already hurt: its name tells the player nothing they have not been through
			bListed = bListed || RuleHarms.ContainsByPredicate([&](const FRuleHarm& Harm)
			{
				return Harm.PlayerId == PlayerId && Harm.FloorId == HintFloor && Harm.Day >= Hint.FromDay && Hint.RuleIds.Contains(Harm.RuleId);
			});

			// met without being hurt: only what was seen comes up, so a rule the player knows nothing of does not leak
			bListed = bListed || (bThereToday && Hint.Signs.ContainsByPredicate([&](const FUnchangedHintSign& Sign)
			{
				return HasMetSign(PlayerId, HintFloor, Hint.FloorNumber == 1, Sign, Hint.FromDay);
			}));

			// a puzzle in a record that has been read or photographed; whoever has not found the record does not see it
			bListed = bListed || (bThereToday && Hint.EvidenceIds.ContainsByPredicate([&](const FName EvidenceId)
			{
				return IsRecordCaptured(EvidenceId) || ReadKeys.Contains(PlayerId + TEXT("|") + EvidenceId.ToString());
			}));

			bListed = bListed || (bAllOfFloor && bThereToday && !bBuilding);

			if (bListed)
			{
				Listed.Add(Hint.Id);
			}
		}
	}
	return Listed;
}

void UUnchangedDeliverySubsystem::NoteSign(const FString& PlayerId, FName FloorId, FName Sign)
{
	if (!FloorId.IsNone())
	{
		SignsMet.Add(PlayerId + TEXT("|") + FloorId.ToString() + TEXT("|") + Sign.ToString(), CurrentDay);
	}
}

void UUnchangedDeliverySubsystem::NoteSignOnFloor(FName FloorId, FName Sign)
{
	for (const TPair<FString, FName>& Pair : PlayerFloors)
	{
		if (Pair.Value == FloorId)
		{
			NoteSign(Pair.Key, FloorId, Sign);
		}
	}
}

void UUnchangedDeliverySubsystem::NoteDoorSigns(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door)
	{
		return;
	}
	const auto From = [this](int32 Day) { return Day > 0 && CurrentDay >= Day; };
	const auto Note = [&](bool bThere, const TCHAR* Sign)
	{
		if (bThere)
		{
			NoteSign(PlayerId, Door->FloorId, Sign);
		}
	};

	Note(IsDoorLit(DoorId), TEXT("doorLit"));
	Note(From(Door->ProbesFromDay), TEXT("probing"));
	Note(From(Door->RepliesFromDay), TEXT("reply"));
	Note(From(Door->ReadsFromDay), TEXT("reads"));
	Note(IsMatWet(DoorId), TEXT("matWet"));
	Note(Door->bOffPlan, TEXT("offPlan"));
	// one of two doors that wear the same number today
	Note(Content.Doors.ContainsByPredicate([&](const FUnchangedDoorDefinition& Other)
	{
		return From(Other.MimicFromDay) && (Other.DoorId == DoorId ? !Other.MimicsDoorId.IsNone() : Other.MimicsDoorId == DoorId);
	}), TEXT("twin"));
	Note(Door->bHasShoes && From(Door->ShoesTurnFromDay), TEXT("shoesTurn"));
	Note(IsOneShoe(DoorId), TEXT("oneShoe"));
	Note(IsPlateBlank(DoorId), TEXT("blankPlate"));
	Note(From(Door->RipplesFromDay), TEXT("rippleDoor"));
	Note(IsSillUnder(DoorId), TEXT("sillUnder"));
	Note(IsSillTaken(DoorId), TEXT("boxOnSill"));
	Note(HasSwappedPlate(DoorId), TEXT("plateMismatch"));
	Note(HasFakeSill(DoorId), TEXT("fakeSill"));
	Note(HasShelf(DoorId), TEXT("shelf"));
	Note(HasShelfFlower(DoorId), TEXT("shelfFlower"));
}

bool UUnchangedDeliverySubsystem::HasMetSign(const FString& PlayerId, FName FloorId, bool bAnyFloor, const FUnchangedHintSign& Sign, int32 FromDay) const
{
	if (Sign.Value.IsEmpty())
	{
		const FString Tail = TEXT("|") + FloorId.ToString() + TEXT("|") + Sign.Key.ToString();
		for (const FString& Who : { PlayerId, FString() })
		{
			if (const int32* Day = SignsMet.Find(Who + Tail); Day && *Day >= FromDay)
			{
				return true;
			}
		}
	}

	// the same thing as the observation log has it: what was so at a delivery, or what the player was hurt by
	const FString Wanted = Sign.Value.IsEmpty() ? FString(TEXT("true")) : Sign.Value;
	return Observations.ContainsByPredicate([&](const FUnchangedObservation& Obs)
	{
		if (Obs.PlayerId != PlayerId || Obs.Day < FromDay || (!bAnyFloor && Obs.FloorId != FloorId))
		{
			return false;
		}
		const FString* Value = Obs.Conditions.Find(Sign.Key);
		return Value && (Wanted == TEXT("*") || *Value == Wanted);
	});
}

TArray<FName> UUnchangedDeliverySubsystem::GetUnphotographedRecords(int32 FloorNumber, int32* OutInWorld) const
{
	// What hangs in the building today: whatever each board shows, and the teams' sheets from the day they turn up.
	// A board's earlier posting is gone from the wall, and the company's own papers were never on one
	TArray<FName> InWorld;
	for (const FUnchangedBoardPosting& Posting : Content.BoardPostings)
	{
		if (ResolveBoard(Posting.BoardId) == Posting.EvidenceId)
		{
			InWorld.AddUnique(Posting.EvidenceId);
		}
	}
	for (const FUnchangedRecoveryTask& Task : Content.RecoveryTasks)
	{
		if (Task.Day <= CurrentDay)
		{
			for (const FName EvidenceId : Task.EvidenceIds)
			{
				InWorld.AddUnique(EvidenceId);
			}
		}
	}

	const FName FloorId = GetFloorIdByNumber(FloorNumber);
	TArray<FName> Missing;
	int32 Count = 0;
	for (const FName EvidenceId : InWorld)
	{
		const FUnchangedEvidence* Record = FindEvidence(EvidenceId);
		if (!Record || Record->AppliesToFloor != FloorId)
		{
			continue;
		}
		++Count;
		if (!IsRecordCaptured(EvidenceId))
		{
			Missing.Add(EvidenceId);
		}
	}
	if (OutInWorld)
	{
		*OutInWorld = Count;
	}
	return Missing;
}

FString UUnchangedDeliverySubsystem::GetLostHintText(int32 FloorNumber, int32 StepIndex) const
{
	// Not one of the written hints and not a model's sentence either: the three steps are counted off the floor as it
	// stands when the window is looked at, so they are never out of date and never say more than where to look
	int32 InWorld = 0;
	const TArray<FName> Missing = GetUnphotographedRecords(FloorNumber, &InWorld);

	if (StepIndex == 0)
	{
		return InWorld == 0 ? FString(TEXT("이 층에는 찍을 기록이 붙어 있지 않다."))
			: Missing.IsEmpty() ? FString(TEXT("이 층에 붙은 기록은 전부 찍었다."))
			: FString::Printf(TEXT("이 층에서 아직 찍지 않은 기록이 %d장 있다."), Missing.Num());
	}

	if (StepIndex == 1)
	{
		if (Missing.IsEmpty())
		{
			return TEXT("찍지 않은 기록이 남아 있는 자리가 없다.");
		}
		// where, and nothing of what it says
		TArray<FString> Places;
		for (const FName EvidenceId : Missing)
		{
			if (const FUnchangedEvidence* Record = FindEvidence(EvidenceId); Record && !Record->FoundAt.IsEmpty())
			{
				Places.AddUnique(Record->FoundAt);
			}
		}
		FString Out = TEXT("아직 찍지 않은 기록이 있는 자리:");
		for (const FString& Place : Places)
		{
			Out += TEXT("\n— ") + Place;
		}
		return Out;
	}

	// the names only: each is still opened a step at a time from the list
	TArray<FString> Names;
	for (const FUnchangedHint& Hint : UnchangedHints::GetAll())
	{
		if (Hint.FloorNumber == FloorNumber && CurrentDay >= Hint.FromDay)
		{
			Names.Add(UnchangedHints::ShownName(Hint));
		}
	}
	if (Names.IsEmpty())
	{
		return TEXT("오늘 이 층에는 목록에 올릴 막힌 곳이 없다.");
	}
	FString Out = TEXT("오늘 이 층의 막힌 곳을 전부 목록에 올렸다. 목록으로 돌아가 하나씩 고른다.");
	for (const FString& Name : Names)
	{
		Out += TEXT("\n— ") + Name;
	}
	return Out;
}

int32 UUnchangedDeliverySubsystem::GetHintStep(const FString& PlayerId, FName HintId) const
{
	const FUnchangedHintProgress* Seen = HintsSeen.FindByPredicate([&](const FUnchangedHintProgress& P) { return P.PlayerId == PlayerId && P.HintId == HintId; });
	return Seen ? Seen->Step : 0;
}

int32 UUnchangedDeliverySubsystem::RevealHint(const FString& PlayerId, FName HintId)
{
	// one of the forty, or a floor's "어디서 막혔는지 모르겠다"
	if (!UnchangedHints::Find(HintId) && !UnchangedHints::IsLost(HintId))
	{
		return 0;
	}

	FUnchangedHintProgress* Seen = HintsSeen.FindByPredicate([&](const FUnchangedHintProgress& P) { return P.PlayerId == PlayerId && P.HintId == HintId; });
	if (!Seen)
	{
		Seen = &HintsSeen.AddDefaulted_GetRef();
		Seen->PlayerId = PlayerId;
		Seen->HintId = HintId;
	}
	if (Seen->Step >= UnchangedHints::StepCount)
	{
		return Seen->Step;
	}

	++Seen->Step;
	++HintReveals;
	UE_LOG(LogProjectUnchanged, Log, TEXT("[%s] hint %s opened to step %d"), *PlayerId, *HintId.ToString(), Seen->Step);
	OnStateChanged.Broadcast();
	return Seen->Step;
}

TArray<FUnchangedHintProgress> UUnchangedDeliverySubsystem::GetHintsSeen(const FString& PlayerId) const
{
	return HintsSeen.FilterByPredicate([&](const FUnchangedHintProgress& P) { return P.PlayerId == PlayerId; });
}

void UUnchangedDeliverySubsystem::ApplyHarm(const FString& PlayerId, FName RuleId, FName FloorId, FName DoorId, const FText& Message)
{
	// a door that has just hurt someone does not do it again at once: the same mistake repeated in a hurry costs one flower, not several
	if (!DoorId.IsNone() && DoorHarmCooldown > 0.0f)
	{
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		const FString Key = PlayerId + TEXT("|") + DoorId.ToString();
		if (const double* Last = DoorHarmedAt.Find(Key); Last && Now - *Last < DoorHarmCooldown)
		{
			Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("HarmSpared", "방금 다친 손이 아직 저리다. 이번에는 문 쪽에서 아무것도 나오지 않았다."));
			return;
		}
		DoorHarmedAt.Add(Key, Now);
	}

	// remembered for the hint window, which only lists what has already hurt. The elevator's and the stairs' rules are
	// the building's: they are kept with floor 1, where their notices hang
	if (!RuleId.IsNone())
	{
		const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
		const FName HarmFloor = Content.BuildingRuleIds.Contains(RuleId) ? GetFloorIdByNumber(1)
			: !FloorId.IsNone() ? FloorId
			: Door ? Door->FloorId : GetPlayerFloor(PlayerId);
		if (!RuleHarms.ContainsByPredicate([&](const FRuleHarm& H) { return H.PlayerId == PlayerId && H.RuleId == RuleId && H.FloorId == HarmFloor && H.Day == CurrentDay; }))
		{
			FRuleHarm& Harm = RuleHarms.AddDefaulted_GetRef();
			Harm.PlayerId = PlayerId;
			Harm.RuleId = RuleId;
			Harm.FloorId = HarmFloor;
			Harm.Day = CurrentDay;
		}
	}

	Flowers = FMath::Max(0, Flowers - 1);
	Say(PlayerId, EUnchangedSpeaker::Field, Message);

	if (Flowers == 0)
	{
		Stage = EUnchangedStage::Failed;
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("Failed", "마지막 꽃이 졌다."));
	}
	OnReaction.Broadcast(PlayerId, Flowers == 0 ? EUnchangedReaction::Failed : EUnchangedReaction::Harmed, DoorId);
}

int32 UUnchangedDeliverySubsystem::GetTodayFloorNumber() const
{
	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day == CurrentDay)
		{
			const FUnchangedFloorDefinition* Floor = FindFloor(D.FloorId);
			return Floor ? Floor->FloorNumber : 1;
		}
	}
	return 1;
}

TArray<int32> UUnchangedDeliverySubsystem::GetTodayFloorNumbers() const
{
	TArray<int32> Floors;
	for (const FUnchangedDelivery& D : Deliveries)
	{
		const FUnchangedFloorDefinition* Floor = D.Day == CurrentDay ? FindFloor(D.FloorId) : nullptr;
		if (Floor)
		{
			Floors.AddUnique(Floor->FloorNumber);
		}
	}
	Floors.Sort();
	if (Floors.IsEmpty())
	{
		Floors.Add(1);
	}
	return Floors;
}

FString UUnchangedDeliverySubsystem::GetTodayFloorsLabel() const
{
	return FString::JoinBy(GetTodayFloorNumbers(), TEXT("·"), [](int32 Floor) { return FString::FromInt(Floor); });
}

void UUnchangedDeliverySubsystem::PickupCargo(const FString& PlayerId)
{
	if (!CanAct())
	{
		return;
	}

	// the company wants proof the worker saw who lives here before anything is handed out
	if (bProcedureChecks && FindEvidence(LedgerId) && !IsRecordCaptured(LedgerId))
	{
		Say(PlayerId, EUnchangedSpeaker::Company, LOCTEXT("NeedLedger", "세대 대장 확인 기록이 없습니다. 관리실에서 세대 대장을 촬영한 뒤 화물을 수령하십시오."));
		return;
	}

	TArray<FString> Picked;
	for (FUnchangedDelivery& D : Deliveries)
	{
		if (D.Status == EUnchangedDeliveryStatus::Pending && D.Day <= CurrentDay)
		{
			D.Status = EUnchangedDeliveryStatus::Carrying;
			D.AssignedPlayer = PlayerId;
			++D.Revision;

			const FUnchangedDoorDefinition* Door = FindDoor(D.DoorId);
			if (D.bUnlisted)
			{
				continue;
			}
			Picked.Add(D.bLabelErased ? D.LabelNote + TEXT(" 화물")
				: FString::Printf(TEXT("%s호"), Door ? *Door->RoomLabel : TEXT("?")));

			FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::PickupCargo, TEXT("F1"), NAME_None);
			Obs.Conditions.Add(TEXT("cargo"), D.CargoId.ToString());
			Obs.Outcome = EUnchangedOutcome::Nothing;

			// a box whose label or whose door's plate has no number is met the moment it is in hand; kept with the floor it is for
			if (D.bLabelErased)
			{
				NoteSign(PlayerId, D.FloorId, TEXT("labelErased"));
			}
			else if (IsPlateBlank(D.DoorId))
			{
				NoteSign(PlayerId, D.FloorId, TEXT("blankPlate"));
			}
		}
	}

	// the ledger's counts go up with what the counter hands over
	RefreshLedgerText();

	if (Picked.IsEmpty())
	{
		Say(PlayerId, EUnchangedSpeaker::Company, LOCTEXT("NoCargo", "수령할 화물이 없습니다."));
		return;
	}

	// the company tells what the next step needs, at the moment it is needed, rather than on the board
	FString Text = FString::Printf(TEXT("화물 수령: %s"), *FString::Join(Picked, TEXT(", ")));
	if (CurrentDay == 1)
	{
		Text += TEXT("\n배송 전에 그 층 게시판과 대피 안내도를 촬영하십시오.");
	}
	if (Content.DoubleChimeFromDay > 0 && CurrentDay == Content.DoubleChimeFromDay)
	{
		Text += TEXT("\n엘리베이터 안 안내문을 확인하십시오.");
	}
	if (Content.StairsFromDay > 0 && CurrentDay == Content.StairsFromDay)
	{
		Text += TEXT("\n엘리베이터 점검 중입니다. 계단 입구의 계단 이용 안내를 확인하십시오.");
	}
	// what the counter handed over, counted: the tablet's list has one fewer on floor 9's second day
	const int32 Handed = Picked.Num() + Deliveries.FilterByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.bUnlisted && D.Day == CurrentDay && D.AssignedPlayer == PlayerId && D.Status == EUnchangedDeliveryStatus::Carrying;
	}).Num();
	if (Handed > Picked.Num())
	{
		Text += FString::Printf(TEXT("\n수령한 상자: %d개"), Handed);
	}
	Say(PlayerId, EUnchangedSpeaker::Company, FText::FromString(Text));
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::CargoPicked, NAME_None);
	OnStateChanged.Broadcast();
}

FName UUnchangedDeliverySubsystem::ResolveBoard(FName BoardId) const
{
	const FUnchangedBoardPosting* Current = nullptr;
	for (const FUnchangedBoardPosting& Posting : Content.BoardPostings)
	{
		if (Posting.BoardId == BoardId && Posting.FromDay <= CurrentDay && (!Current || Posting.FromDay > Current->FromDay))
		{
			Current = &Posting;
		}
	}
	return Current ? Current->EvidenceId : NAME_None;
}

void UUnchangedDeliverySubsystem::ReadNotice(const FString& PlayerId, FName EvidenceId)
{
	const FUnchangedEvidence* Source = FindEvidence(EvidenceId);
	if (!Source)
	{
		return;
	}

	bool bAlreadyRead = false;
	ReadKeys.Add(PlayerId + TEXT("|") + EvidenceId.ToString(), &bAlreadyRead);
	if (!bAlreadyRead)
	{
		FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::ReadNotice, Source->AppliesToFloor, NAME_None);
		Obs.Conditions.Add(TEXT("evidence"), EvidenceId.ToString());
		Obs.Outcome = EUnchangedOutcome::Nothing;
		// floors 7 and 8: a nailed paper read and left is the other way of what photographing one is
		if (Content.NailedRecords.Contains(EvidenceId) && IsRecordAvailable(EvidenceId))
		{
			NoteIncident(PlayerId, Source->AppliesToFloor, NAME_None, TEXT("nailedPhoto"), false, false);
		}
	}
}

void UUnchangedDeliverySubsystem::RecordPhoto(const FString& PlayerId, FName FloorId, const FString& Subject)
{
	++PhotoCount;

	// floor 9: the photo owed for a box just set down, taken without the door in it: the room number is not in it
	if (const FName Owed = F9PhotoOwed.FindRef(PlayerId); !Owed.IsNone() && CanAct())
	{
		F9PhotoOwed.Remove(PlayerId);
		F9ShotDoors.Add(PlayerId + TEXT("|") + Owed.ToString());
		if (F9Judge(PlayerId, UnchangedRuleId::PlateInPhoto, Owed, LOCTEXT("HarmedPlateInPhoto", "사진에 상자와 호수판을 함께 담지 못했다. 셔터 소리가 복도 끝에서 한 번 더 났다. 눈 안쪽이 시큰했다가 풀렸다.\n꽃 한 송이가 시들었다.")))
		{
			OnStateChanged.Broadcast();
			return;
		}
	}

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Photograph, FloorId, NAME_None);
	Obs.Conditions.Add(TEXT("subject"), Subject);
	Obs.Outcome = EUnchangedOutcome::Nothing;

	Say(PlayerId, EUnchangedSpeaker::Tablet, FText::Format(LOCTEXT("PhotoNothing", "찰칵. 사진 {0}장째. 눈에 띄는 것은 찍히지 않았다."), PhotoCount));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::PhotographDoor(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door)
	{
		return;
	}

	++PhotoCount;
	NoteDoorSigns(PlayerId, DoorId);

	// floor 9: no photo of a door with nothing for it today, and one shutter at a door
	if (IsFloor9Door(DoorId) && CanAct())
	{
		const FString Key = PlayerId + TEXT("|") + DoorId.ToString();
		const bool bForToday = Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D) { return D.Day == CurrentDay && D.DoorId == DoorId; });
		const bool bAgain = F9ShotDoors.Contains(Key);
		F9ShotDoors.Add(Key);
		if (F9PhotoOwed.FindRef(PlayerId) == DoorId)
		{
			F9PhotoOwed.Remove(PlayerId);
		}
		if (!bForToday && F9Judge(PlayerId, UnchangedRuleId::NotOthersDoors, DoorId, LOCTEXT("HarmedNotOthersDoors", "배송이 없는 집 문을 찍었다. 사진 속 문은 한 뼘쯤 열려 있었다. 눈앞의 문은 닫혀 있다. 오른눈이 흐려졌다가 돌아왔다.\n꽃 한 송이가 시들었다.")))
		{
			OnStateChanged.Broadcast();
			return;
		}
		if (bAgain && F9Judge(PlayerId, UnchangedRuleId::OneShutter, DoorId, LOCTEXT("HarmedOneShutter", "같은 문 앞에서 한 번 더 찍었다. 셔터가 내려가는 순간 오른손 검지가 펴지지 않았다. 한참 뒤에 풀렸다.\n꽃 한 송이가 시들었다.")))
		{
			OnStateChanged.Broadcast();
			return;
		}
		if (bForToday && IsCargoAtDoor(DoorId))
		{
			F9GuideNext(PlayerId, DoorId);
		}
	}

	const bool bLit = IsDoorLit(DoorId);
	const bool bCargo = IsCargoAtDoor(DoorId);

	// a photo only proves what is visible; sounds and the rules themselves are not in it
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Photograph, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("subject"), TEXT("door"));
	Obs.Conditions.Add(TEXT("doorLit"), bLit ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("cargoAtDoor"), bCargo ? TEXT("true") : TEXT("false"));
	// floor 9: a photo that got this far broke none of the floor's manners about photos. With a box at the door it is
	// the delivery photo: taken, the number in it, the one shutter, at a door that had cargo coming
	if (IsFloor9Door(DoorId) && bCargo && CanAct())
	{
		for (const TCHAR* Key : { TEXT("noPhoto"), TEXT("plateOut"), TEXT("secondShutter"), TEXT("othersDoor") })
		{
			Obs.Conditions.Add(Key, TEXT("false"));
		}
	}
	Obs.Outcome = EUnchangedOutcome::Nothing;

	const FString Shown = GetDoorLabel(DoorId);
	Say(PlayerId, EUnchangedSpeaker::Tablet, FText::FromString(FString::Printf(TEXT("찰칵. %s 문 사진 저장. 문 아래 불빛: %s%s"),
		Shown.IsEmpty() ? TEXT("문패가 빈") : *(Shown + TEXT("호")), bLit ? TEXT("있음") : TEXT("없음"), bCargo ? TEXT(" · 문 앞 화물 있음") : TEXT(""))));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::CaptureRecord(const FString& PlayerId, FName EvidenceId)
{
	const FUnchangedEvidence* Source = FindEvidence(EvidenceId);
	if (!Source || !IsRecordAvailable(EvidenceId))
	{
		return;
	}

	// floors 7 and 8: a paper nailed to the wall is not photographed. The shutter goes; nothing is kept
	if (Content.NailedRecords.Contains(EvidenceId) && CanAct())
	{
		++PhotoCount;
		UE_LOG(LogProjectUnchanged, Log, TEXT("%s photographed the nailed %s"), *PlayerId, *EvidenceId.ToString());
		NoteIncident(PlayerId, Source->AppliesToFloor, NAME_None, TEXT("nailedPhoto"), true, true);
		ApplyHarm(PlayerId, UnchangedRuleId::NotNailed, Source->AppliesToFloor, NAME_None,
			LOCTEXT("HarmedNailed", "못으로 박힌 종이를 찍었다. 셔터가 내려가는 순간 못 머리가 손끝 쪽으로 한 번 돌았다. 손끝이 저렸다가 풀렸다. 사진에는 빈 벽만 찍혀 있다.\n꽃 한 송이가 시들었다."));
		OnStateChanged.Broadcast();
		return;
	}

	++PhotoCount;
	if (IsRecordCaptured(EvidenceId))
	{
		Say(PlayerId, EUnchangedSpeaker::Tablet, FText::Format(LOCTEXT("PhotoAgain", "찰칵. 같은 기록은 이미 태블릿에 있다. ({0})"), RecordName(*Source)));
		OnStateChanged.Broadcast();
		return;
	}

	// what the player keeps is their choice; forged or not, it is stored verbatim
	FUnchangedEvidence& Captured = CapturedEvidence.Add_GetRef(*Source);
	Captured.CapturedAt = GetRecordClock();
	Captured.CapturedDay = CurrentDay;

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::CaptureRecord, Source->AppliesToFloor, NAME_None);
	Obs.Conditions.Add(TEXT("evidence"), EvidenceId.ToString());
	Obs.Outcome = EUnchangedOutcome::Nothing;

	const bool bTakesAlong = Source->Medium == EUnchangedEvidenceMedium::HandNote || Source->Medium == EUnchangedEvidenceMedium::TornPage;
	Say(PlayerId, EUnchangedSpeaker::Tablet, bTakesAlong
		? FText::Format(LOCTEXT("CapturedNote", "찰칵. 촬영본을 태블릿에 저장했습니다. ({0}) 원본을 회수했습니다."), RecordName(*Source))
		: FText::Format(LOCTEXT("Captured", "찰칵. 촬영본을 태블릿에 저장했습니다. ({0})"), RecordName(*Source)));

	RefreshStage(PlayerId);
	OnStateChanged.Broadcast();
}

bool UUnchangedDeliverySubsystem::HasBoardChanged(FName BoardId) const
{
	const FUnchangedBoardPosting* Today = nullptr;
	for (const FUnchangedBoardPosting& Posting : Content.BoardPostings)
	{
		if (Posting.BoardId == BoardId && Posting.FromDay <= CurrentDay && (!Today || Posting.FromDay > Today->FromDay))
		{
			Today = &Posting;
		}
	}
	return Today && Today->FromDay == CurrentDay && Content.BoardPostings.ContainsByPredicate([&](const FUnchangedBoardPosting& Posting)
	{
		return Posting.BoardId == BoardId && Posting.FromDay < Today->FromDay;
	});
}

void UUnchangedDeliverySubsystem::PhotographBoard(const FString& PlayerId, FName BoardId)
{
	const FName Record = ResolveBoard(BoardId);
	if (Record.IsNone())
	{
		return;
	}
	const bool bNew = !IsRecordCaptured(Record);
	BoardPhotos.Add(FString::Printf(TEXT("%s|%d"), *BoardId.ToString(), CurrentDay));
	CaptureRecord(PlayerId, Record);

	// floors 7 and 8: with the first board photographed up there the company sends its list of who handed in what.
	// It is in the tablet, so nothing on the walls can have written it
	const FName List(TEXT("EV-78-L1"));
	if ((BoardId == FName(TEXT("F7_BOARD")) || BoardId == FName(TEXT("F8_BOARD"))) && !IsRecordCaptured(List))
	{
		// the list, and the part of the movement log the company has from the teams that went up
		for (const FName Sent : { List, FName(TEXT("EV-78-L2")) })
		{
			if (const FUnchangedEvidence* Source = FindEvidence(Sent))
			{
				FUnchangedEvidence& Copy = CapturedEvidence.Add_GetRef(*Source);
				Copy.CapturedAt = GetRecordClock();
				Copy.CapturedDay = CurrentDay;
			}
		}
		Say(PlayerId, EUnchangedSpeaker::Company, LOCTEXT("ListSent", "7·8층 보고 접수 목록과 통행 기록 일부를 보냅니다. 태블릿의 기록에 있습니다."));
	}

	// the end of the tutorial: on floor 3 the worker is told that the two photos differ, once. After that, comparing is theirs to do
	const FString BoardName = BoardId.ToString();
	int32 BoardFloor = 0;
	LexFromString(BoardFloor, *BoardName.Mid(1, BoardName.Find(TEXT("_")) - 1));
	if (bNew && RequiresBoardPhotos(BoardFloor) && HasBoardChanged(BoardId))
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("BoardDiffers", "어제 찍은 게시판과 글자가 다르다. 태블릿의 증거에 어제 것과 오늘 것이 둘 다 있다."));
	}
}

void UUnchangedDeliverySubsystem::InvestigateDoor(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || !CanAct())
	{
		return;
	}
	NoteDoorSigns(PlayerId, DoorId);

	// floor 9: whoever looks a door over is looking into someone's home
	if (IsFloor9Door(DoorId) && F9Judge(PlayerId, UnchangedRuleId::NoPeeking, DoorId, LOCTEXT("HarmedNoPeeking", "문에 얼굴을 가까이 댔다. 안에서도 문에 귀를 대는 소리가 났다. 왼쪽 귀가 먹먹해졌다.\n꽃 한 송이가 시들었다.")))
	{
		OnStateChanged.Broadcast();
		return;
	}

	// the door the plan doesn't have is not to be touched, and looking it over means leaning on it
	const FUnchangedFloorDefinition* DoorFloor = FindFloor(Door->FloorId);
	if (DoorFloor && UnchangedRules::EvaluateOffPlanDoor(*DoorFloor, Door->bOffPlan).bViolated)
	{
		FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::ApproachDoor, Door->FloorId, DoorId);
		Obs.Conditions.Add(TEXT("onPlan"), TEXT("false"));
		Obs.Outcome = EUnchangedOutcome::Harmed;

		UE_LOG(LogProjectUnchanged, Log, TEXT("Investigating %s violated R4_NOT_ON_MAP"), *DoorId.ToString());
		ApplyHarm(PlayerId, UnchangedRuleId::NotOnMap, Door->FloorId, DoorId, LOCTEXT("HarmedInvestigateOffPlan", "문패를 들여다보려고 문에 손을 짚었다. 짚은 손이 한동안 떨어지지 않았다. 떼고 보니 소매 끝이 문틈에 물려 있었고, 문패가 조금 더 이쪽으로 기울어 있었다.\n꽃 한 송이가 시들었다."));
		OnStateChanged.Broadcast();
		return;
	}

	FString Text = IsPlateBlank(DoorId)
		? FString::Printf(TEXT("문패의 숫자가 긁혀 지워져 있다. %s"), *Door->InvestigateText)
		: FString::Printf(TEXT("%s호. %s"), *GetDoorLabel(DoorId), *Door->InvestigateText);
	if (IsOneShoe(DoorId))
	{
		Text += TEXT("\n문 앞에 신발이 한 짝뿐이다.");
	}
	if (IsDoorLit(DoorId))
	{
		Text += TEXT("\n문 아래 틈으로 불빛이 새어 나온다.");
	}
	if (IsReplyActive(DoorId))
	{
		Text += TEXT("\n안쪽에서 아직 두드리는 소리가 난다.");
	}
	if (IsDoorReading(DoorId))
	{
		Text += TEXT("\n안쪽에서 종이 넘기는 소리가 난다.");
	}
	if (IsDoorRippling(DoorId))
	{
		Text += TEXT("\n문 아래에서 물결이 번져 나온다.");
	}
	if (GetSillHeight(DoorId) > 0.0f)
	{
		// a floor with shelves has its stands under water for good, and its doors say what is odd about their shelves themselves
		if (HasStand(DoorId))
		{
			Text += TEXT("\n") + DescribeStand(DoorId);
		}
		// the number the water really shows under the plate: the flat that is behind this door today, not the plate's own
		Text += FString::Printf(TEXT("\n물에 비친 문패: %s"), *GetMirrorLabel(DoorId));
	}
	if (HasSecondLine(Door->FloorId))
	{
		Text += TEXT("\n벽에 빨간 줄이 둘이다. 아래 줄만 물에 비친다.");
	}
	if (IsReflectionAway(Door->FloorId))
	{
		Text += TEXT("\n물에 비친 내 모습이 발밑에 없다. 두 걸음 앞에 서 있다.");
	}
	if (IsMatWet(DoorId) && !Door->InvestigateText.Contains(TEXT("젖어")))
	{
		Text += TEXT("\n문 앞 매트가 젖어 있다.");
	}
	if (HasShoes(DoorId))
	{
		Text += IsShoesOut(DoorId) ? TEXT("\n문 앞 신발의 코가 복도 쪽을 향해 있다.") : TEXT("\n문 앞 신발의 코가 문 쪽을 향해 있다.");
	}
	const FName CargoDoor = ResolveCargoDoor(DoorId);

	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.bLabelErased)
		{
			continue;
		}
		if (D.DoorId == CargoDoor && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId)
		{
			Text += FString::Printf(TEXT("\n이 호실로 가는 화물: %s (화물 번호 %s)"), *D.CargoDescription, *D.CargoId.ToString());
		}
		else if (D.DoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Delivered && !D.bReturnedToCounter && D.Day == CurrentDay)
		{
			Text += FString::Printf(TEXT("\n문 앞에 화물이 놓여 있다. (화물 번호 %s)"), *D.CargoId.ToString());
		}
	}

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Investigate, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("doorLit"), IsDoorLit(DoorId) ? TEXT("true") : TEXT("false"));
	Obs.Outcome = EUnchangedOutcome::Nothing;

	Say(PlayerId, EUnchangedSpeaker::Field, FText::FromString(Text));
}

void UUnchangedDeliverySubsystem::KnockDoor(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || !CanAct())
	{
		return;
	}
	NoteDoorSigns(PlayerId, DoorId);

	// where cargo goes on shelves nobody knocks; the same hand sets the box down into the water instead
	if (HasShelf(DoorId))
	{
		PlaceInWater(PlayerId, DoorId);
		return;
	}

	const int32 Count = ++KnockCounts.FindOrAdd(DoorId);
	Say(PlayerId, EUnchangedSpeaker::Field, FText::Format(LOCTEXT("Knock", "똑. (노크 {0}회)"), Count));
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::Knock, DoorId);

	const FUnchangedFloorDefinition* Floor = FindFloor(Door->FloorId);
	FUnchangedRuleVerdict Verdict = Floor ? UnchangedRules::EvaluateOffPlanDoor(*Floor, Door->bOffPlan) : FUnchangedRuleVerdict();
	if (Verdict.bViolated)
	{
		// a hand already pulled back doesn't come again at once
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		const FString Key = TEXT("knock|") + PlayerId + TEXT("|") + DoorId.ToString();
		if (const double* Last = MatHarmedAt.Find(Key); Last && Now - *Last < MatHarmCooldownSeconds)
		{
			KnockCounts.Remove(DoorId);
			return;
		}
		MatHarmedAt.Add(Key, Now);
	}
	if (!Verdict.bViolated && Floor)
	{
		Verdict = UnchangedRules::EvaluateKnock(*Floor, Count, IsDoorProbing(DoorId));
	}
	if (Verdict.bViolated)
	{
		KnockCounts.Remove(DoorId);

		// only what the player could perceive goes into the log, never the rule that was broken
		FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Knock, Door->FloorId, DoorId);
		Obs.Conditions.Add(TEXT("knockCount"), FString::FromInt(Count));
		Obs.Conditions.Add(TEXT("doorLit"), IsDoorLit(DoorId) ? TEXT("true") : TEXT("false"));
		Obs.Conditions.Add(TEXT("replyHeard"), IsDoorProbing(DoorId) ? TEXT("true") : TEXT("false"));
		Obs.Conditions.Add(TEXT("replyEnded"), TEXT("false"));
		Obs.Conditions.Add(TEXT("watchedByPartner"), TEXT("unknown"));
		Obs.Outcome = EUnchangedOutcome::Harmed;

		UE_LOG(LogProjectUnchanged, Log, TEXT("Knock on %s violated %s"), *DoorId.ToString(), *Verdict.ViolatedRuleId.ToString());
		// floor 2's two knocking rules each show what their report says happened
		ApplyHarm(PlayerId, Verdict.ViolatedRuleId, Door->FloorId, DoorId, Door->bOffPlan
			? LOCTEXT("HarmedKnockOffPlan", "두드린 자리가 문이 아니었다. 손이 손목까지 벽 속으로 빨려 들어갔다가 뱉어졌다.\n꽃 한 송이가 시들었다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::DontAnswerProbe
			? LOCTEXT("HarmedProbe", "안쪽의 두드림에 이어 두드렸다. 두드리던 소리가 멎더니, 문 바로 너머 내 손이 있는 높이에서 다시 났다. 두드린 손의 손목이 차가워졌다가 풀렸다.\n꽃 한 송이가 시들었다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::NoThirdKnock
			? LOCTEXT("HarmedThirdKnock", "세 번째로 두드렸다. 안쪽에서 문고리가 천천히 돌아가는 소리가 났다. 문은 열리지 않았다. 두드린 손의 손목이 차가워졌다가 풀렸다.\n꽃 한 송이가 시들었다.")
			: LOCTEXT("HarmedKnock", "두드리자마자 두드린 손의 손목이 차가워졌다가 풀렸다. 문에는 닿은 자국이 둘 남아 있었다.\n꽃 한 송이가 시들었다."));
		OnStateChanged.Broadcast();
		return;
	}

	// a door that lights up answers the second knock with its light, at once
	if (Count == 2 && Door->LitFromDay > 0 && CurrentDay >= Door->LitFromDay && !IsDoorLit(DoorId))
	{
		LitUntil.Add(DoorId, (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) + LightOnSeconds);
		SetDoorLit(DoorId, true);
		NoteSign(PlayerId, Door->FloorId, TEXT("doorLit"));
		Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("LitByKnock", "문 아래 틈으로 불빛이 새어 나오기 시작했다."));
	}

	const bool bAnswers = Door->RepliesFromDay > 0 && CurrentDay >= Door->RepliesFromDay;
	if (bAnswers && Count == 2 && !IsReplyActive(DoorId))
	{
		ReplyingDoors.Add(DoorId);
		ReplyListeners.Add(DoorId, PlayerId);
		Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("ReplyStart", "안쪽에서 똑, 똑. 같은 박자로 돌아온다."));
		OnReaction.Broadcast(PlayerId, EUnchangedReaction::ReplyStarted, DoorId);

		if (UWorld* World = GetWorld())
		{
			FTimerHandle& Handle = ReplyTimers.FindOrAdd(DoorId);
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &UUnchangedDeliverySubsystem::EndReply, DoorId), ReplySeconds, false);
		}
	}
}

void UUnchangedDeliverySubsystem::EndReply(FName DoorId)
{
	if (!ReplyingDoors.Remove(DoorId))
	{
		return;
	}

	EndedReplyDoors.Add(DoorId);

	FString Listener;
	ReplyListeners.RemoveAndCopyValue(DoorId, Listener);
	Say(Listener, EUnchangedSpeaker::Heard, LOCTEXT("ReplyEnd", "두드리는 소리가 그쳤다."));
	OnReaction.Broadcast(Listener, EUnchangedReaction::ReplyEnded, DoorId);
}

void UUnchangedDeliverySubsystem::SetDoorLit(FName DoorId, bool bLit)
{
	if (bLit)
	{
		LitDoors.Add(DoorId);
	}
	else
	{
		LitDoors.Remove(DoorId);
	}
}

void UUnchangedDeliverySubsystem::TickDoorLights()
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	for (int32 i = 0; i < Content.Doors.Num(); ++i)
	{
		const FUnchangedDoorDefinition& Door = Content.Doors[i];
		const bool bActive = Door.LitFromDay > 0 && CurrentDay >= Door.LitFromDay;

		// fixed rhythm, offset per door so several lit doors don't blink together
		const double Phase = FMath::Fmod(Now + i * 3.7, (double)LightCycleSeconds);
		SetDoorLit(Door.DoorId, bActive && (Phase < LightOnSeconds || Now < LitUntil.FindRef(Door.DoorId)));

		const bool bProbes = Door.ProbesFromDay > 0 && CurrentDay >= Door.ProbesFromDay;
		SetDoorProbing(Door.DoorId, bProbes && FMath::Fmod(Now, (double)ProbeCycleSeconds) < ProbeOnSeconds);
	}

	TickReading(Now);
	TickBlackouts(Now);
	TickShoes(Now);
	TickLamps(Now);
	TickWater(Now);
}

int32 UUnchangedDeliverySubsystem::GetLampsLit(FName FloorId) const
{
	const FLampFloor* Lamps = LampFloors.Find(FloorId);
	return Lamps && Lamps->bOccupied ? Lamps->Lit : -1;
}

void UUnchangedDeliverySubsystem::TickLamps(double Now)
{
	const double Delta = LastLampTick < 0.0 ? 0.0 : Now - LastLampTick;
	LastLampTick = Now;

	for (const FUnchangedFloorDefinition& Floor : Content.Floors)
	{
		if (!UnchangedRules::EvaluateStayAfterLamps(Floor).bViolated)
		{
			continue;
		}
		const FName FloorId = Floor.FloorId;

		const TArray<FString> Here = GetPlayersOn(FloorId);

		FLampFloor& Lamps = LampFloors.FindOrAdd(FloorId);
		if (Here.Num() > 0 && !Lamps.bOccupied)
		{
			Lamps.bOccupied = true;
			Lamps.Lit = FMath::Max(Content.MinLamps, Content.LampCount - Lamps.Visits);
			Lamps.StartLit = Lamps.Lit;
			Lamps.NextOut = Now + Content.LampSeconds;
			LampBlinkUntil.Add(FloorId, Now + Content.LampBlinkDelay + Lamps.Lit * Content.LampBlinkPeriod);
			NoteSignOnFloor(FloorId, TEXT("lampsBlinking"));

			if (Lamps.Visits > 0)
			{
				// nobody saw the corridor while it was empty: every pair of shoes now points out of its door
				ShoesForcedUntil.Add(FloorId, Now + 15.0);
				for (const FUnchangedDoorDefinition& Door : Content.Doors)
				{
					if (Door.FloorId == FloorId && Door.bHasShoes)
					{
						ShoesOutDoors.Add(Door.DoorId);
					}
				}
				const bool bFewer = Content.LampCount - Lamps.Visits >= Content.MinLamps;
				for (const FString& PlayerId : Here)
				{
					Say(PlayerId, EUnchangedSpeaker::Field, bFewer
						? LOCTEXT("FloorReenteredFewer", "복도에 다시 들어섰다. 켜진 등이 아까보다 하나 적다.\n문 앞 신발이 전부 복도 쪽을 향해 있다.")
						: LOCTEXT("FloorReentered", "복도에 다시 들어섰다.\n문 앞 신발이 전부 복도 쪽을 향해 있다."));
				}
				OnReaction.Broadcast(FString(), EUnchangedReaction::FloorReentered, FloorId);
				OnStateChanged.Broadcast();
			}
		}
		else if (Here.Num() == 0 && Lamps.bOccupied)
		{
			Lamps.bOccupied = false;
			++Lamps.Visits;
			OnReaction.Broadcast(FString(), EUnchangedReaction::LampsRelit, FloorId);
		}

		if (Here.Num() == 0)
		{
			continue;
		}
		if (!CanAct())
		{
			// the clock waits out a day's end or a fade
			Lamps.NextOut += Delta;
			Lamps.NextHarm += Delta;
			continue;
		}

		if (Lamps.Lit > 0)
		{
			if (Now < Lamps.NextOut)
			{
				continue;
			}
			--Lamps.Lit;
			Lamps.NextOut = Now + Content.LampSeconds;
			LampBlinkUntil.Add(FloorId, Now + Content.LampBlinkDelay + Lamps.Lit * Content.LampBlinkPeriod);
			OnReaction.Broadcast(FString(), Lamps.Lit == 0 ? EUnchangedReaction::LampsAllOut : EUnchangedReaction::LampOut, FloorId);
			// whoever stands in the corridor has seen a lamp go, and the rest blink after it
			NoteSignOnFloor(FloorId, TEXT("lampOut"));
			NoteSignOnFloor(FloorId, TEXT("lampsBlinking"));

			FText Note;
			if (Lamps.Lit == 0)
			{
				Lamps.NextHarm = Now + Content.DarkGraceSeconds;
				Note = LOCTEXT("LampsAllOut", "마지막 등이 꺼졌다. 복도 끝에서 문 열리는 소리가 난다.");
			}
			else if (Lamps.Lit == 1)
			{
				Note = LOCTEXT("LampsOneLeft", "켜진 등이 하나 남았다.");
			}
			if (!Note.IsEmpty())
			{
				for (const FString& PlayerId : Here)
				{
					Say(PlayerId, EUnchangedSpeaker::Field, Note);
				}
			}
			OnStateChanged.Broadcast();
		}
		else if (Now >= Lamps.NextHarm)
		{
			Lamps.NextHarm = Now + Content.DarkHarmSeconds;
			for (const FString& PlayerId : Here)
			{
				FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::StayAfterLamps, FloorId, NAME_None);
				Obs.Conditions.Add(TEXT("lampsOut"), TEXT("true"));
				Obs.Outcome = EUnchangedOutcome::Harmed;
				UE_LOG(LogProjectUnchanged, Log, TEXT("Staying on %s after its lamps went out violated R4_LEAVE_BEFORE_DARK"), *FloorId.ToString());
				ApplyHarm(PlayerId, UnchangedRuleId::LeaveBeforeDark, FloorId, NAME_None, LOCTEXT("HarmedLamps", "문 열리는 소리가 바로 옆까지 왔다. 어깨가 한 번 눌렸다가 가벼워졌다.\n꽃 한 송이가 시들었다."));
			}
			OnStateChanged.Broadcast();
		}
	}
}

void UUnchangedDeliverySubsystem::TickShoes(double Now)
{
	// TEMP: out for 9s of every 21; they only turn while nobody is looking
	for (int32 i = 0; i < Content.Doors.Num(); ++i)
	{
		const FUnchangedDoorDefinition& Door = Content.Doors[i];
		if (!Door.bHasShoes)
		{
			continue;
		}
		const bool bTurns = Door.ShoesTurnFromDay > 0 && CurrentDay >= Door.ShoesTurnFromDay;
		const double* Forced = ShoesForcedUntil.Find(Door.FloorId);
		const bool bWantOut = (bTurns && FMath::Fmod(Now + i * 4.1, 21.0) < 9.0) || (Forced && Now < *Forced);
		if (bWantOut != IsShoesOut(Door.DoorId) && !WatchedShoes.Contains(Door.DoorId))
		{
			SetShoesOut(Door.DoorId, bWantOut);
		}
	}
}

void UUnchangedDeliverySubsystem::SetShoesOut(FName DoorId, bool bOut)
{
	if (bOut == IsShoesOut(DoorId))
	{
		return;
	}
	if (bOut)
	{
		ShoesOutDoors.Add(DoorId);
	}
	else
	{
		ShoesOutDoors.Remove(DoorId);
	}
	// a faint scrape near the door, heard by anyone close
	OnReaction.Broadcast(FString(), EUnchangedReaction::ShoesTurned, DoorId);
}

void UUnchangedDeliverySubsystem::SetShoesWatched(FName DoorId, bool bWatched)
{
	if (bWatched)
	{
		WatchedShoes.Add(DoorId);
	}
	else
	{
		WatchedShoes.Remove(DoorId);
	}
}

void UUnchangedDeliverySubsystem::NoteDoorProximity(const FString& PlayerId, FName DoorId, bool bNear)
{
	const FString Key = PlayerId + TEXT("|") + DoorId.ToString();
	if (!bNear)
	{
		NearDoors.Remove(Key);
		return;
	}
	if (NearDoors.Contains(Key))
	{
		return;
	}
	NearDoors.Add(Key);
	NoteDoorSigns(PlayerId, DoorId);
	// walking past costs nothing, on any floor: the corridors are too narrow to keep clear of a door.
	// the door the plan doesn't have harms whoever puts a hand to it: investigating, knocking, or leaving cargo
}

void UUnchangedDeliverySubsystem::StopFollower(const FString& PlayerId, FStairSession& Session)
{
	if (Session.bFollowed)
	{
		Session.bFollowed = false;
		OnReaction.Broadcast(PlayerId, EUnchangedReaction::FollowerStopped, NAME_None);
	}
}

void UUnchangedDeliverySubsystem::NoteStairs(const FString& PlayerId, int32 Well, int32 Level, bool bOnFlight, bool bLookingBack)
{
	FStairSession& Session = StairSessions.FindOrAdd(PlayerId);

	if (Well == 0)
	{
		if (Session.Well != 0)
		{
			Session.LastWell = Session.Well;
			Session.LastExitLevel = Session.Level;
			Session.Well = 0;
			StopFollower(PlayerId, Session);
		}
		return;
	}

	if (Session.Well != Well)
	{
		// stepping out and back into the same stairwell is still the same climb; only the other stairwell starts a new one
		if (Well != Session.LastWell || Level != Session.LastExitLevel)
		{
			Session.ChainStart = Level;
			Session.bClimbHarmed = false;
		}
		Session.bLookHarmed = false;
		Session.Well = Well;
	}
	// going down ends a climb; the next one counts from the lowest point
	if (Level < Session.Level)
	{
		Session.ChainStart = Level;
		Session.bClimbHarmed = false;
	}
	Session.Level = Level;

	if (!AreStairsAwake() || !CanAct())
	{
		StopFollower(PlayerId, Session);
		return;
	}

	if (bOnFlight && !Session.bFollowed)
	{
		Session.bFollowed = true;
		OnReaction.Broadcast(PlayerId, EUnchangedReaction::FollowerStarted, NAME_None);
		// on a flight of stairs that are awake, with footsteps behind: the building's signs are kept with floor 1
		NoteSign(PlayerId, GetFloorIdByNumber(1), TEXT("stairsAwake"));
		NoteSign(PlayerId, GetFloorIdByNumber(1), TEXT("footstepsBehind"));
	}

	const int32 Climbed = Session.bClimbHarmed ? 0 : Level - Session.ChainStart;
	const bool bLooked = Session.bFollowed && bOnFlight && bLookingBack && !Session.bLookHarmed;
	const FUnchangedRuleVerdict Verdict = UnchangedRules::EvaluateStairs(Content.BuildingRuleIds, Climbed, bLooked);
	if (!Verdict.bViolated)
	{
		return;
	}

	const bool bClimb = Verdict.ViolatedRuleId == UnchangedRuleId::ThreeFloors;
	(bClimb ? Session.bClimbHarmed : Session.bLookHarmed) = true;

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Stairs, GetFloorIdByNumber(Level), NAME_None);
	Obs.Conditions.Add(TEXT("floorsClimbed"), FString::FromInt(Level - Session.ChainStart));
	Obs.Conditions.Add(TEXT("lookedBack"), bLooked ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("footstepsBehind"), Session.bFollowed ? TEXT("true") : TEXT("false"));
	Obs.Outcome = EUnchangedOutcome::Harmed;

	UE_LOG(LogProjectUnchanged, Log, TEXT("Stairs violated %s"), *Verdict.ViolatedRuleId.ToString());
	ApplyHarm(PlayerId, Verdict.ViolatedRuleId, NAME_None, NAME_None, bClimb
		? LOCTEXT("HarmedThreeFloors", "계단이 한 층 더 이어졌다. 층 표시가 없는 계단참을 몇 번 지나고 나서야 원래 층이었다.\n꽃 한 송이가 시들었다.")
		: LOCTEXT("HarmedLookBack", "돌아보자 바로 아래 계단참의 불이 꺼져 있었다. 방금 지나온 곳이었다. 난간을 잡은 손이 한동안 떨어지지 않았다.\n꽃 한 송이가 시들었다."));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::MazeFollowerHeard(const FString& PlayerId)
{
	Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("MazeFollowerHeard", "뒤에서 발소리가 난다."));
}

void UUnchangedDeliverySubsystem::MazeFollowerSeen(const FString& PlayerId, int32 StepsBehind)
{
	MazeDaysLookedBack.Add(CurrentDay);
	MazeNote(PlayerId, TEXT("followerIgnored"), false);
	Say(PlayerId, EUnchangedSpeaker::Field, FText::Format(LOCTEXT("MazeFollowerSeen", "돌아보니 아무도 없다. 바닥의 발자국이 {0}걸음 뒤에서 끊겨 있다."), StepsBehind));
}

void UUnchangedDeliverySubsystem::MazeFollowerCaught(const FString& PlayerId)
{
	if (!CanAct())
	{
		return;
	}
	UE_LOG(LogProjectUnchanged, Log, TEXT("Footsteps reached %s on floors 7-8: not looked back at"), *PlayerId);
	NoteIncident(PlayerId, IncidentFloor(PlayerId, TEXT("followerIgnored")), NAME_None, TEXT("followerIgnored"), true, true);
	ApplyHarm(PlayerId, NAME_None, NAME_None, NAME_None, LOCTEXT("HarmedMazeFollower", "뒤에서 걸음이 멎었다. 어깨가 한 번 무거워졌다가 가벼워졌다.\n꽃 한 송이가 시들었다."));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::MazeHarm(const FString& PlayerId, FName RuleId, const FText& Message)
{
	if (!CanAct())
	{
		return;
	}
	UE_LOG(LogProjectUnchanged, Log, TEXT("%s broke %s on floors 7-8"), *PlayerId, *RuleId.ToString());
	// what was done, as the notebook words it
	static const TMap<FName, const TCHAR*> Keys =
	{
		{ UnchangedRuleId::NotBackOverPrints, TEXT("backOverPrints") }, { UnchangedRuleId::TwoRows, TEXT("twoRows") },
		{ UnchangedRuleId::PrintedStair, TEXT("printedStair") }, { UnchangedRuleId::DarkCell, TEXT("darkCell") },
		{ UnchangedRuleId::OffTheMap, TEXT("offMap") }, { UnchangedRuleId::BridgeCarrying, TEXT("bridgeEmpty") },
		{ UnchangedRuleId::NotDownTheWayUp, TEXT("downWayUp") }, { UnchangedRuleId::BlinkingGreen, TEXT("blinkingGreen") },
		{ UnchangedRuleId::NoLookDown, TEXT("lookDown") },
	};
	if (const TCHAR* const* Key = Keys.Find(RuleId))
	{
		NoteIncident(PlayerId, IncidentFloor(PlayerId, *Key), NAME_None, *Key, true, true);
	}
	ApplyHarm(PlayerId, RuleId, GetPlayerFloor(PlayerId), NAME_None, Message);
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::NoteLookedBack(const FString& PlayerId)
{
	if (const UWorld* World = GetWorld())
	{
		LookedBackAt.Add(PlayerId, World->GetTimeSeconds());
	}
}

bool UUnchangedDeliverySubsystem::HasPrintsAtDoor(FName DoorId) const
{
	return !ClearedDoorPrints.Contains(DoorId) && Content.DoorPrints.ContainsByPredicate([this, DoorId](const TPair<int32, FName>& P) { return P.Key == CurrentDay && P.Value == DoorId; });
}

TArray<FName> UUnchangedDeliverySubsystem::GetDoorsWithPrints() const
{
	TArray<FName> Doors;
	for (const TPair<int32, FName>& P : Content.DoorPrints)
	{
		if (P.Key == CurrentDay && !ClearedDoorPrints.Contains(P.Value) && !IsCargoAtDoor(P.Value))
		{
			Doors.Add(P.Value);
		}
	}
	return Doors;
}

TArray<FName> UUnchangedDeliverySubsystem::GetUnrungBellDoors() const
{
	TArray<FName> Doors;
	for (const TPair<int32, FName>& P : Content.BellDoors)
	{
		if (P.Key == CurrentDay && !RungBells.Contains(P.Value))
		{
			Doors.Add(P.Value);
		}
	}
	return Doors;
}

void UUnchangedDeliverySubsystem::RingBell(const FString& PlayerId, FName DoorId)
{
	if (RungBells.Contains(DoorId) || !CanAct())
	{
		return;
	}
	RungBells.Add(DoorId);
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::BellRang, DoorId);
	Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("BellRang", "누르지 않았는데 문 안에서 벨이 울린다."));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::WriteYesterdayNote()
{
	// Every line but the last is what happened; the last tells to do the opposite of what the board says. It is signed by a
	// team that never came up here (Docs/기획/확정_정리.md, 어제의 나를 적은 메모). It hangs from day 12
	const int32 NoteDay = 12;
	FUnchangedEvidence* Note = Content.Evidence.FindByPredicate([](const FUnchangedEvidence& E) { return E.EvidenceId == FName(TEXT("EV-8-M1")); });
	if (!Note || CurrentDay != NoteDay)
	{
		return;
	}
	const int32 Yesterday = CurrentDay - 1;
	TArray<FString> Rooms = MazeDayRooms.FindRef(Yesterday);
	if (Rooms.Num() < 3)
	{
		// a loaded game has no log of yesterday: the day's cargo is what anyone delivered
		Rooms.Reset();
		for (const FUnchangedDelivery& D : Content.Deliveries)
		{
			const FString Door = D.DoorId.ToString();
			if (D.Day == Yesterday && (Door.StartsWith(TEXT("F7_")) || Door.StartsWith(TEXT("F8_"))))
			{
				Rooms.Add(Door.RightChop(3));
			}
		}
	}
	if (Rooms.Num() < 3)
	{
		return;
	}
	FString Text = FString::Printf(TEXT("현장 보고 · 탐사 08조 · %d일차\n\n%s호. 문 앞에 둠. → 이상 없음.\n"), Yesterday, *Rooms[0]);
	Text += MazeDaysGreenOut.Contains(Yesterday)
		? FString::Printf(TEXT("%s호 가는 길. 초록 불을 보고 서 있다가 꺼진 뒤 지나감. → 이상 없음.\n"), *Rooms[1])
		: FString::Printf(TEXT("%s호. 문 앞에 둠. → 이상 없음.\n"), *Rooms[1]);
	Text += MazeDaysLookedBack.Contains(Yesterday)
		? FString::Printf(TEXT("%s호 가는 길. 발소리에 돌아봄. → 이상 없음.\n"), *Rooms[2])
		: FString::Printf(TEXT("%s호. 문 앞에 둠. → 이상 없음.\n"), *Rooms[2]);
	Text += TEXT("비고: 오늘은 불을 끄지 말고 지나갈 것. 끄고 간 조는 일찍 내려갔음.");
	Note->RawText = Text;
}

void UUnchangedDeliverySubsystem::MazeGreenLit(const FString& PlayerId)
{
	UE_LOG(LogProjectUnchanged, Log, TEXT("A green lamp came on ahead of %s on floors 7-8"), *PlayerId);
}

void UUnchangedDeliverySubsystem::MazeGreenOut(const FString& PlayerId)
{
	UE_LOG(LogProjectUnchanged, Log, TEXT("%s put a green lamp out on floors 7-8"), *PlayerId);
	MazeDaysGreenOut.Add(CurrentDay);
	MazeNote(PlayerId, TEXT("greenLit"), false);
	Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("MazeGreenOut", "초록 불이 꺼졌다. 등은 다른 등과 같은 빛으로 돌아와 있다."));
}

void UUnchangedDeliverySubsystem::MazeGreenPassed(const FString& PlayerId)
{
	if (!CanAct())
	{
		return;
	}
	UE_LOG(LogProjectUnchanged, Log, TEXT("%s walked on past a lit green lamp on floors 7-8"), *PlayerId);
	NoteIncident(PlayerId, IncidentFloor(PlayerId, TEXT("greenLit")), NAME_None, TEXT("greenLit"), true, true);
	ApplyHarm(PlayerId, NAME_None, NAME_None, NAME_None, LOCTEXT("HarmedMazeGreen", "등 밑을 지나 몇 걸음 갔을 때 등 뒤의 초록 빛이 한 번 짙어졌다. 목덜미에 벽의 칠 같은 것이 번졌다가 말라 떨어졌다.\n꽃 한 송이가 시들었다."));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::TickReading(double Now)
{
	for (int32 i = 0; i < Content.Doors.Num(); ++i)
	{
		const FUnchangedDoorDefinition& Door = Content.Doors[i];
		const bool bActive = Door.ReadsFromDay > 0 && CurrentDay >= Door.ReadsFromDay;
		const double Phase = FMath::Fmod(Now + i * 5.3, (double)ReadCycleSeconds);
		SetDoorReading(Door.DoorId, bActive && Phase < ReadOnSeconds);
	}
}

void UUnchangedDeliverySubsystem::SetDoorReading(FName DoorId, bool bReading)
{
	if (bReading == ReadingDoors.Contains(DoorId))
	{
		return;
	}

	if (bReading)
	{
		ReadingDoors.Add(DoorId);
		// heard by anyone near the door
		OnReaction.Broadcast(FString(), EUnchangedReaction::ReadingStarted, DoorId);
	}
	else
	{
		ReadingDoors.Remove(DoorId);
	}
}

void UUnchangedDeliverySubsystem::TickBlackouts(double Now)
{
	for (const FUnchangedFloorDefinition& Floor : Content.Floors)
	{
		const FName FloorId = Floor.FloorId;
		const double* Entered = FloorEnteredAt.Find(FloorId);
		const bool bRule = Floor.RuleIds.Contains(UnchangedRuleId::StillInDark);
		if (!bRule || !Entered || (Stage != EUnchangedStage::Working && Stage != EUnchangedStage::DayDone))
		{
			DarkeningFloors.Remove(FloorId);
			SetFloorDark(FloorId, false);
			NextBlackoutAt.Remove(FloorId);
			continue;
		}

		// the first blackout comes a while after arriving, never the moment the doors open; each one after it, a while after the last
		const auto DrawWait = [this]()
		{
			return FMath::FRandRange(BlackoutWaitMin, BlackoutWaitMax);
		};
		double& Next = NextBlackoutAt.FindOrAdd(FloorId, -1.0);
		if (Next < 0.0)
		{
			// on the floor's first day of work the first one comes late; after it, and on its other days, as ever
			const bool bFirstDay = !Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D) { return D.FloorId == FloorId && D.Day < CurrentDay; });
			Next = FMath::Max(Now, *Entered) + (bFirstDay ? FMath::FRandRange(FirstDayBlackoutMin, FirstDayBlackoutMax) : DrawWait());
		}
		if (Now >= Next + BlackoutSeconds)
		{
			Next = Now + DrawWait();
		}
		const bool bDark = Now >= Next;
		const bool bWarning = !bDark && Now >= Next - BlackoutWarningSeconds;

		if (bWarning)
		{
			DarkeningFloors.Add(FloorId);
		}
		else
		{
			DarkeningFloors.Remove(FloorId);
		}
		SetFloorDark(FloorId, bDark);
	}
}

void UUnchangedDeliverySubsystem::SetFloorDark(FName FloorId, bool bDark, double OutForSeconds)
{
	if (bDark == DarkFloors.Contains(FloorId))
	{
		return;
	}

	const TArray<FString> Here = GetPlayersOn(FloorId);

	if (bDark)
	{
		DarkFloors.Add(FloorId);
		DarkSince.Add(FloorId, (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0) - OutForSeconds);
		CaughtInDark.Reset();
		for (const FString& PlayerId : Here)
		{
			NoteSign(PlayerId, FloorId, TEXT("lightsOut"));
			Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("LightsOut", "복도 불이 나갔다."));
		}
		OnReaction.Broadcast(FString(), EUnchangedReaction::LightsOut, FloorId);
	}
	else
	{
		DarkFloors.Remove(FloorId);
		for (const FString& PlayerId : Here)
		{
			Say(PlayerId, EUnchangedSpeaker::Heard, LOCTEXT("LightsBack", "불이 다시 들어왔다."));
		}
		OnReaction.Broadcast(FString(), EUnchangedReaction::LightsBack, FloorId);
	}
}

void UUnchangedDeliverySubsystem::SetInTransit(const FString& PlayerId, bool bInTransit)
{
	if (bInTransit)
	{
		PlayersInTransit.Add(PlayerId);
		PlayerFloors.Remove(PlayerId);
		PlayerArrivedAt.Remove(PlayerId);
	}
	else
	{
		PlayersInTransit.Remove(PlayerId);
	}
}

void UUnchangedDeliverySubsystem::NoteMovement(const FString& PlayerId, int32 FloorNumber, float Speed)
{
	const FName FloorId = PlayersInTransit.Contains(PlayerId) ? FName() : GetFloorIdByNumber(FloorNumber);
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (FloorId.IsNone())
	{
		PlayerFloors.Remove(PlayerId);
		PlayerArrivedAt.Remove(PlayerId);
		return;
	}

	if (PlayerFloors.FindRef(PlayerId) != FloorId)
	{
		PlayerArrivedAt.Add(PlayerId, Now);

		// Walked onto the floor: what cannot be missed there counts as met. The water of a rising floor, a second line
		// on every wall, and whatever is adrift in the corridor today
		NoteSign(PlayerId, FloorId, TEXT("entered"));
		for (const FUnchangedDriftingBox& Box : Content.FloatingBoxes)
		{
			if (Box.FloorId == FloorId && IsFloatingBoxThere(Box.BoxId))
			{
				NoteSign(PlayerId, FloorId, Box.bPaper ? TEXT("floatingPaper") : TEXT("floatingBox"));
			}
		}
	}
	const bool bNewFloor = PlayerFloors.FindRef(PlayerId) != FloorId;
	PlayerFloors.Add(PlayerId, FloorId);
	// the last day is called done only back in the lobby (RefreshStage)
	if (bNewFloor && FloorId == FName(TEXT("F1")) && CurrentDay >= Content.LastDay && Stage == EUnchangedStage::Working)
	{
		RefreshStage(PlayerId);
		// the book and the rest of the lobby read the state when it changes: said here, not only on a box set down
		if (Stage != EUnchangedStage::Working)
		{
			OnStateChanged.Broadcast();
		}
	}
	if (!FloorEnteredAt.Contains(FloorId))
	{
		FloorEnteredAt.Add(FloorId, Now);

		// floor 3's second day: the worker notices before the company's photo is taken, and is not told what it means
		const FName Board(*FString::Printf(TEXT("F%d_BOARD"), FloorNumber));
		if (RequiresBoardPhotos(FloorNumber) && HasBoardChanged(Board) && CanAct())
		{
			Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("BoardLooksChanged", "게시판이 어제 본 것과 달라 보인다. 찍어서 어제 사진과 견주어 본다."));
		}

		// floor 3, the first floor whose notes are scattered: on stepping onto it on a day of work there, with notes still
		// to find, the company says to find them first
		int32 Found = 0, Total = 0;
		GetRecoveryProgress(Found, Total);
		if (FloorNumber == 3 && GetTodayFloorNumber() == 3 && Found < Total && CanAct())
		{
			Say(PlayerId, EUnchangedSpeaker::Company, LOCTEXT("Floor3NotesFirst", "3층 도착을 확인했습니다. 배송에 앞서 복도에 남은 탐사 기록부터 모두 찾아 촬영하십시오."));
		}

		// floor 5: the rule that sends a box back to the counter is only in the water under the board, and the first door
		// with that box is on the first day's round. Until the reflection is photographed the company says to watch the
		// water, and nothing of the board or the stands: the water is the whole of floors 5 and 6, and finding it is the player's (12-02, the developer: the flowers were gone before the record was had)
		const FName MirrorRecord = ResolveBoard(FName(*FString::Printf(TEXT("MIRROR%d_BOARD"), FloorNumber)));
		if (FloorNumber == 5 && GetTodayFloorNumber() == 5 && !MirrorRecord.IsNone() && !IsRecordCaptured(MirrorRecord) && CanAct())
		{
			Say(PlayerId, EUnchangedSpeaker::Company, LOCTEXT("Floor5MirrorFirst", "5층 도착을 확인했습니다. 이 층은 물이 고여 있습니다. 수면에 비친 모습도 주의 깊게 확인하십시오."));
		}
	}

	const double CaughtFrom = FMath::Max(DarkSince.FindRef(FloorId), PlayerArrivedAt.FindRef(PlayerId));
	if (!CanAct() || !IsFloorDark(FloorId) || Speed < StillSpeed || Now - CaughtFrom < BlackoutGraceSeconds)
	{
		return;
	}

	const FString Key = PlayerId + TEXT("|") + FloorId.ToString();
	const FUnchangedFloorDefinition* Floor = FindFloor(FloorId);
	if (CaughtInDark.Contains(Key) || !Floor)
	{
		return;
	}

	const FUnchangedRuleVerdict Verdict = UnchangedRules::EvaluateMoveInDark(*Floor);
	if (!Verdict.bViolated)
	{
		return;
	}
	CaughtInDark.Add(Key);

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::MoveInDark, FloorId, NAME_None);
	Obs.Conditions.Add(TEXT("lightsOut"), TEXT("true"));
	Obs.Outcome = EUnchangedOutcome::Harmed;

	UE_LOG(LogProjectUnchanged, Log, TEXT("Moving in the dark on %s violated %s"), *FloorId.ToString(), *Verdict.ViolatedRuleId.ToString());
	ApplyHarm(PlayerId, Verdict.ViolatedRuleId, FloorId, NAME_None, LOCTEXT("HarmedDark", "어둠 속에서 발소리 하나가 바로 뒤에 붙었다. 내가 멈춘 뒤에도 한 걸음이 더 났고, 목덜미가 차가워졌다.\n꽃 한 송이가 시들었다."));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::StepOnMat(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || !Door->bHasMat || !CanAct())
	{
		return;
	}

	const bool bWet = IsMatWet(DoorId);
	const FUnchangedFloorDefinition* Floor = FindFloor(Door->FloorId);
	const FUnchangedRuleVerdict Verdict = Floor ? UnchangedRules::EvaluateStepOnMat(*Floor, bWet) : FUnchangedRuleVerdict();
	if (!Verdict.bViolated)
	{
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const FString Key = PlayerId + TEXT("|") + DoorId.ToString();
	if (const double* Last = MatHarmedAt.Find(Key); Last && Now - *Last < MatHarmCooldownSeconds)
	{
		return;
	}
	MatHarmedAt.Add(Key, Now);

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::StepOnMat, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("matWet"), TEXT("true"));
	Obs.Outcome = EUnchangedOutcome::Harmed;

	UE_LOG(LogProjectUnchanged, Log, TEXT("Stepping on the mat of %s violated %s"), *DoorId.ToString(), *Verdict.ViolatedRuleId.ToString());
	ApplyHarm(PlayerId, UnchangedRuleId::WetMat, Door->FloorId, DoorId, LOCTEXT("HarmedMat", "젖은 매트를 밟자 발등이 눌렸다. 발을 뗀 자리 옆에, 내 것이 아닌 자국이 하나 더 젖어 있었다.\n꽃 한 송이가 시들었다."));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::SetDoorProbing(FName DoorId, bool bProbing)
{
	if (bProbing == ProbingDoors.Contains(DoorId))
	{
		return;
	}

	if (!bProbing)
	{
		ProbingDoors.Remove(DoorId);
		// one reply voice is shared; a door that is answering the player keeps it
		if (ReplyingDoors.IsEmpty())
		{
			OnReaction.Broadcast(FString(), EUnchangedReaction::ReplyEnded, DoorId);
		}
		return;
	}

	// never talks over a real answer, so a silent probe can't catch the player out
	if (ReplyingDoors.IsEmpty())
	{
		ProbingDoors.Add(DoorId);
		if (const FUnchangedDoorDefinition* Door = FindDoor(DoorId))
		{
			NoteSignOnFloor(Door->FloorId, TEXT("probing"));
		}
		OnReaction.Broadcast(FString(), EUnchangedReaction::ReplyStarted, DoorId);
	}
}

void UUnchangedDeliverySubsystem::LeaveFloor(const FString& PlayerId, FName FloorId)
{
	for (auto It = KnockCounts.CreateIterator(); It; ++It)
	{
		const FUnchangedDoorDefinition* Door = FindDoor(It.Key());
		if (Door && Door->FloorId == FloorId)
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = EndedReplyDoors.CreateIterator(); It; ++It)
	{
		const FUnchangedDoorDefinition* Door = FindDoor(*It);
		if (Door && Door->FloorId == FloorId)
		{
			It.RemoveCurrent();
		}
	}
}

void UUnchangedDeliverySubsystem::InspectSealedElevator(const FString& PlayerId)
{
	Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("ElevatorSealed", "문이 닫혀 있고 테이프가 둘러져 있다. 점검 중이라 사용할 수 없다."));
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::ElevatorOut, NAME_None);
}

bool UUnchangedDeliverySubsystem::PressElevatorButton(const FString& PlayerId, int32 CarFloor, int32 ButtonFloor)
{
	if (IsElevatorOutOfService())
	{
		// not a rule: the car simply doesn't run any more
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("ElevatorOut", "패널에 '점검 중'이 떠 있다. 어느 버튼도 눌리지 않는다."));
		OnReaction.Broadcast(PlayerId, EUnchangedReaction::ElevatorOut, NAME_None);
		return false;
	}
	if (!RodeDownWith.IsEmpty())
	{
		// after the door-open button on day 14 the car is not the player's to send any more
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("ElevatorDead", "버튼이 눌리지 않는다."));
		return false;
	}
	if (!CanAct())
	{
		return true;
	}

	// the press is kept as something the player did; the panel only goes to the lobby and today's floor, and no button harms
	const FName FloorId(*FString::Printf(TEXT("F%d"), CarFloor));
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::ElevatorButton, FloorId, NAME_None);
	Obs.Conditions.Add(TEXT("button"), FString::FromInt(ButtonFloor));
	Obs.Conditions.Add(TEXT("carFloor"), FString::FromInt(CarFloor));
	Obs.Outcome = EUnchangedOutcome::Nothing;
	return true;
}

int32 UUnchangedDeliverySubsystem::ArriveByElevator(int32 Floor)
{
	// floor 9: the offline tablet greets whoever the car brings up. Nobody is named: whoever rode it hears it
	if (Floor == 9 && Stage == EUnchangedStage::Working)
	{
		for (const FUnchangedDelivery& D : Deliveries)
		{
			if (D.Day != CurrentDay || D.AssignedPlayer.IsEmpty())
			{
				continue;
			}
			const FString& Rider = D.AssignedPlayer;
			HeadOfficeSay(Rider, TEXT("arrive"), F9GuideArrival());
			if (CurrentDay == 14)
			{
				// the morning's briefing downstairs said yesterday's questions were never received
				HeadOfficeAskBoth(Rider, TEXT("field"), LOCTEXT("HO_Field", "1층 안내는 전일 마감 기준입니다. 현장에서는 이 안내가 우선합니다."),
					LOCTEXT("HO_FieldOk", "확인"), LOCTEXT("HO_FieldNo", "문의 내역이 없다고 합니다"), FText::GetEmpty(), LOCTEXT("HO_FieldReply", "문의하신 내용은 처리되었습니다."));
			}
			break;
		}
	}

	// Day 14, down in the lobby after the door-open button: the real company files it, and the ledger in the office no
	// longer has the team. There were two lines to strike
	if (Floor == 1 && !RodeDownWith.IsEmpty() && !bRideFiled)
	{
		bRideFiled = true;
		Say(RodeDownWith, EUnchangedSpeaker::Company, FText::Format(LOCTEXT("RideFiled", "탐사 {0}조 회수 완료 처리됨. 귀환 대원 2."), FText::AsNumber(UnchangedTeams::PlayerTeam)));
		if (FUnchangedEvidence* Ledger = Content.Evidence.FindByPredicate([](const FUnchangedEvidence& E) { return E.EvidenceId == LedgerId; }))
		{
			const FString Line = FString::Printf(TEXT("탐사 %d조"), UnchangedTeams::PlayerTeam);
			const FString Struck = TEXT("■■ ■■■\n■■ ■■■");
			Ledger->RawText = Ledger->RawText.Contains(Line) ? Ledger->RawText.Replace(*Line, *Struck) : Ledger->RawText + TEXT("\n\n배송 담당\n") + Struck;
		}
		OnStateChanged.Broadcast();
	}

	// on a few days only, on the first arrival at the day's floor
	const bool bAtDayFloor = Content.DoubleChimeDays.Contains(CurrentDay) && DoubleChimeDay != CurrentDay
		&& Stage == EUnchangedStage::Working && Floor != 1 && Floor == GetTodayFloorNumber();
	if (bAtDayFloor && ChimeArrivalDay != CurrentDay)
	{
		ChimeArrivalDay = CurrentDay;
		ChimeArrivals = 0;
	}
	const bool bDouble = bAtDayFloor && ChimeArrivals++ == 0 && FMath::FRand() < Content.DoubleChimeChance;
	if (bAtDayFloor)
	{
		UE_LOG(LogProjectUnchanged, Log, TEXT("Elevator: day %d, arrival %d at floor %d rang %s"), CurrentDay, ChimeArrivals, Floor, bDouble ? TEXT("twice") : TEXT("once"));
	}
	if (bDouble)
	{
		DoubleChimeDay = CurrentDay;
		// nobody is named when a car arrives: whoever is in the building heard it ring twice
		NoteSign(FString(), GetFloorIdByNumber(1), TEXT("doubleChime"));
		return 2;
	}
	return 1;
}

void UUnchangedDeliverySubsystem::StepOutOfElevator(const FString& PlayerId, int32 Floor, int32 Chimes)
{
	if (!CanAct())
	{
		return;
	}

	const FName FloorId(*FString::Printf(TEXT("F%d"), Floor));
	// floor 10: the car's day out counts from the first step onto the floor
	if (Floor == 10 && GetWorld())
	{
		F10Visited.Add(PlayerId);
		if (F10SteppedOutAt < 0.0)
		{
			F10SteppedOutAt = GetWorld()->GetTimeSeconds();
			F10AwayAt = F10SteppedOutAt + UnchangedFloor10::CarAwayAfter;
		}
		else
		{
			// come up again later in the day: like a call
			F10HoldCar();
		}
	}
	const FUnchangedRuleVerdict Verdict = UnchangedRules::EvaluateElevatorExit(Content.BuildingRuleIds, Chimes);

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::LeaveElevator, FloorId, NAME_None);
	Obs.Conditions.Add(TEXT("chimes"), FString::FromInt(Chimes));
	Obs.Outcome = Verdict.bViolated ? EUnchangedOutcome::Harmed : EUnchangedOutcome::Nothing;

	if (!Verdict.bViolated)
	{
		return;
	}

	UE_LOG(LogProjectUnchanged, Log, TEXT("Stepping out at floor %d violated %s"), Floor, *Verdict.ViolatedRuleId.ToString());
	ApplyHarm(PlayerId, Verdict.ViolatedRuleId, NAME_None, NAME_None, LOCTEXT("HarmedChime", "내리는 순간 발밑이 한 뼘쯤 꺼졌다가 돌아왔다. 문이 열린 곳은 아직 도착하지 않은 층이었다.\n꽃 한 송이가 시들었다."));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::DeliverToDoor(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || !CanAct())
	{
		return;
	}

	NoteDoorSigns(PlayerId, DoorId);

	// refused before anything happens at the door, so the knocks so far still count
	if (const FUnchangedFloorDefinition* CheckFloor = FindFloor(Door->FloorId); bProcedureChecks && CheckFloor && IsCarryingFor(PlayerId, DoorId))
	{
		TArray<FString> Missing;
		if (RequiresBoardPhotos(CheckFloor->FloorNumber) && !HasCheckedBoards(CheckFloor->FloorNumber, &Missing))
		{
			Say(PlayerId, EUnchangedSpeaker::Company, FText::FromString(FString::Printf(
				TEXT("오늘 %d층 %s 촬영 기록이 없습니다. 수칙을 확인한 기록이 없는 배송은 접수되지 않습니다."), CheckFloor->FloorNumber, *FString::Join(Missing, TEXT("과 ")))));
			return;
		}
	}

	// any placing attempt ends the current knock sequence, even one without cargo
	FUnchangedDoorContext Context;
	Context.KnockCount = KnockCounts.FindRef(DoorId);
	Context.bDoorLit = IsDoorLit(DoorId);
	Context.bReplyActive = IsReplyActive(DoorId);
	Context.bReading = IsDoorReading(DoorId);
	Context.bOffPlan = Door->bOffPlan;
	Context.bShoesOut = IsShoesOut(DoorId);
	Context.bRippling = IsDoorRippling(DoorId);
	Context.bSillUnder = IsSillUnder(DoorId);
	Context.bOneShoe = IsOneShoe(DoorId);
	Context.bLampsBlinking = AreLampsBlinking(Door->FloorId);
	Context.bSillTaken = IsSillTaken(DoorId);
	Context.bReflectionAway = IsReflectionAway(Door->FloorId);
	Context.bNoLookBack = GetWorld() && GetWorld()->GetTimeSeconds() - LookedBackAt.FindRef(PlayerId) > Content.LookBackSeconds;
	Context.bPrintsAtDoor = HasPrintsAtDoor(DoorId);
	const FName CargoDoor = ResolveCargoDoor(DoorId);

	// the player heard the reply stop and nothing is answering now; the rules never see this, only the log does
	const bool bReplyEnded = EndedReplyDoors.Contains(DoorId) && !Context.bReplyActive;
	KnockCounts.Remove(DoorId);
	EndedReplyDoors.Remove(DoorId);

	// Two flats have changed places: the cargo that belongs here is the one with the number the water shows.
	// It is looked for first, so someone carrying both sets the right one down
	FUnchangedDelivery* Delivery = nullptr;
	const bool bSwapped = HasSwappedPlate(DoorId);
	if (bSwapped)
	{
		Delivery = Deliveries.FindByPredicate([&](const FUnchangedDelivery& D)
		{
			const FUnchangedDoorDefinition* Named = FindDoor(D.DoorId);
			return Named && Named->FloorId == Door->FloorId && Named->RoomLabel == Door->TrueLabel
				&& D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
		});
	}
	if (!Delivery)
	{
		Delivery = Deliveries.FindByPredicate([&](const FUnchangedDelivery& D)
		{
			return D.DoorId == CargoDoor && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
		});
		// the cargo in hand has the number on the wall, which is also where this number has always been:
		// the player went by the plate, the plan or habit, and none of them is true here today
		Context.bWrongPlate = bSwapped && Delivery != nullptr;
	}
	Context.bMirroredBox = Delivery && Delivery->bMirroredBox;

	// nothing labelled for this door: what is left to put down is the box with no number, if there is one
	if (!Delivery)
	{
		Delivery = Deliveries.FindByPredicate([&](const FUnchangedDelivery& D)
		{
			return D.bLabelErased && D.FloorId == Door->FloorId && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
		});
		Context.bLabelErased = Delivery != nullptr;
	}

	// floor 10: the door a waybill's number was corrected to in pen
	if (!Delivery && IsFloor10Door(DoorId) && F10AtPennedDoor(PlayerId, DoorId))
	{
		return;
	}

	if (!Delivery)
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("NoCargoForDoor", "이 호실로 가는 화물을 가지고 있지 않습니다."));
		return;
	}

	// floor 10's lamps, its car and the box of one's own, before anything goes down
	if (IsFloor10Door(DoorId) && F10BeforePlacing(PlayerId, DoorId, *Delivery))
	{
		return;
	}

	// floor 8: what is still to go today, and whose name was on the last box set down
	Context.bBellNotLast = RungBells.Contains(DoorId) && Deliveries.ContainsByPredicate([this, DoorId](const FUnchangedDelivery& D)
	{
		return D.Day == CurrentDay && D.Status != EUnchangedDeliveryStatus::Delivered && !D.DoorId.IsNone() && D.DoorId != DoorId && !RungBells.Contains(D.DoorId);
	});
	Context.bSameSenderAsLast = !Delivery->Sender.IsEmpty() && LastPlacedSender.FindRef(PlayerId) == Delivery->Sender;
	// floor 9: the waybills read, the waybill's request, what is already set down here today, and whether this is a second visit
	if (IsFloor9Door(DoorId))
	{
		Context.bWaybillUnread = !F9WaybillsRead.Contains(PlayerId);
		Context.bToCounter = Delivery->bToCounter;
		Context.bSecondVisit = F9LeftDoors.Contains(PlayerId + TEXT("|") + DoorId.ToString());
	}

	Context.bOnGrass = IsOnGrass(PlayerId) && Door->FloorId == FName(TEXT("F3"));

	const FUnchangedFloorDefinition* Floor = FindFloor(Door->FloorId);
	const FUnchangedRuleVerdict Verdict = Floor ? UnchangedRules::EvaluateDelivery(*Floor, Context) : FUnchangedRuleVerdict();

	// only what the player could perceive goes into the log, never the rule that was broken
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Deliver, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("cargo"), Delivery->CargoId.ToString());
	Obs.Conditions.Add(TEXT("knockCount"), FString::FromInt(Context.KnockCount));
	Obs.Conditions.Add(TEXT("doorLit"), Context.bDoorLit ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("replyHeard"), Context.bReplyActive ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("replyEnded"), bReplyEnded ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("readingHeard"), Context.bReading ? TEXT("true") : TEXT("false"));
	if (HasShoes(DoorId))
	{
		Obs.Conditions.Add(TEXT("shoesOut"), Context.bShoesOut ? TEXT("true") : TEXT("false"));
	}
	if (Floor && Floor->RuleIds.Contains(UnchangedRuleId::NotOnGrass))
	{
		Obs.Conditions.Add(TEXT("grassSteps"), Context.bOnGrass ? TEXT("true") : TEXT("false"));
	}
	if (IsFloorFlooded(Door->FloorId))
	{
		Obs.Conditions.Add(TEXT("ripples"), Context.bRippling ? TEXT("true") : TEXT("false"));
		Obs.Conditions.Add(TEXT("sillUnder"), Context.bSillUnder ? TEXT("true") : TEXT("false"));
		Obs.Conditions.Add(TEXT("boxOnSill"), Context.bSillTaken ? TEXT("true") : TEXT("false"));
		Obs.Conditions.Add(TEXT("plateMismatch"), HasSwappedPlate(DoorId) ? TEXT("true") : TEXT("false"));
		if (Floor && Floor->bReflectionStrays)
		{
			Obs.Conditions.Add(TEXT("reflectionAway"), Context.bReflectionAway ? TEXT("true") : TEXT("false"));
		}
		if (HasShelf(DoorId))
		{
			Obs.Conditions.Add(TEXT("lowShelf"), TEXT("false"));
			Obs.Conditions.Add(TEXT("placedInWater"), TEXT("false"));
		}
		else if (GetSillHeight(DoorId) > 0.0f)
		{
			Obs.Conditions.Add(TEXT("sillLine"), TEXT("true"));
		}
		if (Context.bWrongPlate)
		{
			Obs.Conditions.Add(TEXT("wallPlate"), Door->RoomLabel);
			Obs.Conditions.Add(TEXT("mirroredPlate"), Door->TrueLabel);
		}
	}
	if (HasDoorLamp(DoorId))
	{
		Obs.Conditions.Add(TEXT("lampsBlinking"), Context.bLampsBlinking ? TEXT("true") : TEXT("false"));
	}
	if (Floor && Floor->RuleIds.Contains(UnchangedRuleId::OneShoe) && HasShoes(DoorId))
	{
		Obs.Conditions.Add(TEXT("oneShoe"), Context.bOneShoe ? TEXT("true") : TEXT("false"));
	}
	Obs.Conditions.Add(TEXT("labelErased"), Context.bLabelErased ? TEXT("true") : TEXT("false"));
	if (Floor && Floor->RuleIds.Contains(UnchangedRuleId::LookBeforePlacing))
	{
		Obs.Conditions.Add(TEXT("noLookBack"), Context.bNoLookBack ? TEXT("true") : TEXT("false"));
	}
	if (Floor && Floor->RuleIds.Contains(UnchangedRuleId::PrintsAtDoor))
	{
		Obs.Conditions.Add(TEXT("printsAtDoor"), Context.bPrintsAtDoor ? TEXT("true") : TEXT("false"));
	}
	// floor 8: a sender only when the box before had one; the bell only at a door whose bell rang
	if (Floor && Floor->RuleIds.Contains(UnchangedRuleId::SenderApart) && !Delivery->Sender.IsEmpty() && !LastPlacedSender.FindRef(PlayerId).IsEmpty())
	{
		Obs.Conditions.Add(TEXT("sameSender"), Context.bSameSenderAsLast ? TEXT("true") : TEXT("false"));
	}
	if (Floor && Floor->RuleIds.Contains(UnchangedRuleId::BellLast) && RungBells.Contains(DoorId))
	{
		Obs.Conditions.Add(TEXT("bellNotLast"), Context.bBellNotLast ? TEXT("true") : TEXT("false"));
	}
	if (IsFloor10Door(DoorId))
	{
		F10NoteSafePlacing(Obs, DoorId, *Delivery);
	}
	if (IsFloor9Door(DoorId))
	{
		Obs.Conditions.Add(TEXT("waybillUnread"), Context.bWaybillUnread ? TEXT("true") : TEXT("false"));
		if (Context.bToCounter)
		{
			Obs.Conditions.Add(TEXT("requestIgnored"), TEXT("true"));
		}
		// a second box for a door: on top of the first in the same visit, or brought back for
		if (Context.bSecondVisit || Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D) { return &D != Delivery && D.Day == CurrentDay && D.DoorId == CargoDoor && D.Status == EUnchangedDeliveryStatus::Delivered && !D.bReturnedToCounter; }))
		{
			Obs.Conditions.Add(TEXT("secondVisit"), Context.bSecondVisit ? TEXT("true") : TEXT("false"));
		}
	}
	if (Floor && Floor->RuleIds.Contains(UnchangedRuleId::NotOnMap))
	{
		Obs.Conditions.Add(TEXT("onPlan"), Door->bOffPlan ? TEXT("false") : TEXT("true"));
	}
	Obs.Conditions.Add(TEXT("watchedByPartner"), TEXT("unknown"));

	if (Verdict.bViolated)
	{
		Obs.Outcome = EUnchangedOutcome::Harmed;

		UE_LOG(LogProjectUnchanged, Log, TEXT("Delivery %s violated %s"), *Delivery->DeliveryId.ToString(), *Verdict.ViolatedRuleId.ToString());
		ApplyHarm(PlayerId, Verdict.ViolatedRuleId, Door->FloorId, DoorId, Verdict.ViolatedRuleId == UnchangedRuleId::NotWhileRippling
			? LOCTEXT("HarmedRipples", "상자를 받침에 올리는 순간 문 아래 물이 크게 한 번 출렁였다. 물속의 발목이 조였다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::DrySill
			? LOCTEXT("HarmedSill", "상자 밑이 물에 닿자 상자가 손에서 당겨졌다. 놓지 않자 물이 손목까지 올라왔다가 내려갔다. 복도의 물은 그대로였다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::ReflectionHome
			? LOCTEXT("HarmedReflection", "상자를 선반에 올렸다. 두 걸음 앞 물에 비친 내가 같은 상자를 내려놓고 있었다. 그쪽이 손을 떼지 않자 이쪽 손도 떨어지지 않았고, 손목이 물 쪽으로 꺾였다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::LookBeforePlacing
			? LOCTEXT("HarmedLookBefore", "상자를 내려놓는 동안 등 뒤의 바닥이 한 번 삐걱였다. 일어서 보니 등에 먼지 묻은 손자국이 하나 있다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::PrintsAtDoor
			? LOCTEXT("HarmedPrintsAtDoor", "문 앞의 발자국 위에 상자를 내려놓았다. 상자 밑에서 발자국이 하나 더 찍혔다. 발목이 한 번 저렸다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::BellLast
			? LOCTEXT("HarmedBellLast", "벨이 울린 문 앞에 상자를 내려놓았다. 벨이 한 번 더 길게 울렸고, 상자를 쥔 손이 문 쪽으로 당겨졌다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::SenderApart
			? LOCTEXT("HarmedSenderApart", "같은 이름이 적힌 상자를 이어서 내려놓았다. 송장의 이름이 한 번 번졌다가 돌아왔다. 손목이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::ReadWaybill
			? LOCTEXT("HarmedReadWaybill", "송장을 보지 않고 상자를 내려놓았다. 문 안쪽에서 종이 넘기는 소리가 한 번 났다. 손끝이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::RequestNote
			? LOCTEXT("HarmedRequestNote", "관리실에 맡겨 달라는 상자를 문 앞에 내려놓았다. 아무도 없는 집 안에서 현관 쪽으로 걸어오는 소리가 났다가 멎었다. 무릎이 꺾였다가 펴졌다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::OneVisit
			? LOCTEXT("HarmedOneVisit", "다녀간 집 앞에 다시 와서 상자를 내려놓았다. 문 안쪽에서 아까와 같은 자리로 발소리가 다가왔다. 발목이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::MirrorPlate
			? LOCTEXT("HarmedMirrorPlate", "벽의 문패를 보고 상자를 받침에 올렸다. 송장이 저절로 한 번 뒤집혔고, 상자를 쥔 손목이 비틀렸다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::SillTaken
			? LOCTEXT("HarmedSillTaken", "먼저 놓인 상자 옆에 상자를 올렸다. 먼저 있던 상자가 저절로 이쪽으로 밀려왔고, 그 밑에 깔린 손등이 눌렸다가 빠졌다. 상자는 들어 보니 비어 있는 무게였다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::MirroredBox
			? LOCTEXT("HarmedMirroredBox", "받침에 상자를 올렸다. 상자가 무언가에 부딪힌 듯 받침 위에서 한 뼘 밀려났다. 발밑 물에 비친 받침 위에는 상자가 하나 놓여 있었다. 상자를 쥔 손목이 물 쪽으로 꺾였다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::ErasedLabel
			? FText::Format(LOCTEXT("HarmedErasedLabel", "{0} 상자를 문 앞에 내려놓았다. 문이 한 뼘쯤 열렸다. 상자는 그 자리에 있는데 손목이 문 안쪽으로 당겨졌다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."), FText::FromString(Delivery->LabelNote))
			: Verdict.ViolatedRuleId == UnchangedRuleId::OneShoe
			? LOCTEXT("HarmedOneShoe", "신발이 한 짝뿐인 문 앞에 상자를 내려놓았다. 발목이 조였다가 풀렸다. 남은 한 짝이 문 쪽으로 반 뼘 끌려가 있었다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::NotWhileBlinking
			? LOCTEXT("HarmedBlinking", "등이 깜빡이는 사이에 상자를 내려놓았다. 손이 떨어지지 않았다. 불이 꺼질 때마다 상자를 쥔 손이 조금씩 더 무거워졌다. 깜빡임이 멎고서야 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::NotOnMap
			? LOCTEXT("HarmedOffPlan", "상자를 내려놓자 문이 있던 자리가 벽처럼 단단해졌다. 상자를 쥔 손이 반쯤 벽 속에 묻혀 있다가 빠져나왔다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::ShoesOut
			? LOCTEXT("HarmedShoes", "화물을 내려놓는 순간 문이 안쪽에서 덜컥거렸다. 발등이 한 번 눌렸고, 복도의 등이 가까운 것부터 하나씩 흔들렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::NotOnGrass
			? LOCTEXT("HarmedOnGrass", "풀 밟는 소리가 나는 채로 상자를 내려놓았다. 상자가 바닥에 닿는 소리가 나지 않았다. 발목까지 무언가가 감겼다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::NotWhileReading
			? LOCTEXT("HarmedReading", "상자를 내려놓는 순간 송장이 문틈 쪽으로 구겨지며 끌려갔다. 상자를 쥔 손가락까지 함께 당겨졌다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			// floor 2: what each report says happens, seen
			: Verdict.ViolatedRuleId == UnchangedRuleId::NotWhileLit
			? LOCTEXT("HarmedLit2", "불빛이 새는 문 앞에 상자를 내려놓았다. 상자를 놓는 손을 따라 문틈의 불빛이 한 뼘 올라왔다. 손등이 뜨거워졌다가 식었다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::WaitForReply
			? LOCTEXT("HarmedReply", "안에서 두 번 돌려주는 소리가 나는 동안 상자를 내려놓았다. 소리가 멎은 뒤 두 번이 더 들렸다. 이번에는 등 뒤, 복도 쪽이었다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: Verdict.ViolatedRuleId == UnchangedRuleId::KnockTwice
			? LOCTEXT("HarmedNoKnock2", "두드리지 않고 상자를 내려놓았다. 안쪽에서 대신 두 번 두드리는 소리가 났다. 손목이 차가워졌다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: LOCTEXT("Harmed", "손목이 차가워졌다가 풀렸다. 소매 끝이 젖어 있었다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	else
	{
		Obs.Outcome = EUnchangedOutcome::Delivered;
		Delivery->Status = EUnchangedDeliveryStatus::Delivered;
		LastPlacedSender.Add(PlayerId, Delivery->Sender);
		if (IsFloor9Door(DoorId))
		{
			F9AfterPlacing(PlayerId, DoorId);
		}
		if (IsFloor10Door(DoorId))
		{
			F10AfterPlacing(DoorId);
		}
		if (Door->FloorId == FName(TEXT("F7")) || Door->FloorId == FName(TEXT("F8")))
		{
			MazeDayRooms.FindOrAdd(CurrentDay).Add(GetDoorLabel(DoorId));
		}
		++Delivery->Revision;

		// The box went on the shelf beside a flower that was left lying: remembered as "not taken, and nothing happened".
		// Only a delivery that went through says so; one that was hurt for another reason says nothing about the flower
		if (HasShelfFlower(DoorId))
		{
			Obs.Conditions.Add(TEXT("tookShelfFlower"), TEXT("false"));
		}

		Say(PlayerId, EUnchangedSpeaker::Field, HasShelf(DoorId)
			? FText::Format(LOCTEXT("DeliveredShelf", "{0}호 문 옆 선반에 {1} 화물을 올렸다."), FText::FromString(GetDoorLabel(DoorId)), FText::FromName(Delivery->CargoId))
			: IsPlateBlank(DoorId)
			? FText::Format(LOCTEXT("DeliveredBlank", "문패가 빈 문 앞에 {0} 화물을 두었다."), FText::FromName(Delivery->CargoId))
			: FText::Format(LOCTEXT("Delivered", "{0}호 문 앞에 {1} 화물을 두었다."), FText::FromString(GetMirrorLabel(DoorId)), FText::FromName(Delivery->CargoId)));
		OnReaction.Broadcast(PlayerId, EUnchangedReaction::Delivered, DoorId);
		RefreshStage(PlayerId);
	}

	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::RefreshStage(const FString& PlayerId)
{
	if (Stage != EUnchangedStage::Working)
	{
		return;
	}

	const bool bDeliveriesDone = !Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		// floor 10's box of one's own is carried out of the front door: the day does not wait on it
		return D.Day == CurrentDay && D.Status != EUnchangedDeliveryStatus::Delivered && !D.bOwnBox;
	});

	// records are for the player's own use: a day can end with some left behind
	if (!bDeliveriesDone)
	{
		return;
	}

	// no more cargo today; the day ends when the player walks out of the front door
	if (CurrentDay < Content.LastDay)
	{
		Stage = EUnchangedStage::DayDone;
		Say(PlayerId, EUnchangedSpeaker::Company, FText::Format(LOCTEXT("DayDone", "{0}일차 업무를 마쳤습니다. 1층 현관으로 퇴근하십시오."), CurrentDay));
		return;
	}

	// The last day is called done only once the worker is back down in the lobby: up on floor 10 the box of one's own is
	// still to be made up one's mind about, and a "done" there would make it up for them
	if (GetPlayerFloor(PlayerId) != FName(TEXT("F1")))
	{
		return;
	}
	// the book only exists after the last day is finished. The company says the day is done as on every other day, and
	// what is to be carried out: the building's own sign (the lights, the sound) does not say where to go
	Stage = EUnchangedStage::AllDelivered;
	BookState = EUnchangedBookState::Placed;
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::BookAppeared, NAME_None);
	Say(PlayerId, EUnchangedSpeaker::Company, FText::Format(LOCTEXT("LastDayDone", "{0}일차 업무를 마쳤습니다. 1층의 회수품을 지참하여 현관으로 귀환하십시오."), CurrentDay));
}

void UUnchangedDeliverySubsystem::StartNextDay(const FString& PlayerId)
{
	// Every evening what was photographed and what was worked out goes up to the company. Nothing ever comes back for it
	{
		int32 Records = 0;
		for (const FUnchangedEvidence& E : CapturedEvidence)
		{
			Records += E.CapturedDay == CurrentDay ? 1 : 0;
		}
		const int32 Kept = GetKeptRules(PlayerId).Num();
		if (Records + Kept > 0)
		{
			Say(PlayerId, EUnchangedSpeaker::Tablet, FText::Format(LOCTEXT("SentUp", "오늘 찍은 기록 {0}건과 규칙집에 담은 {1}건을 회사로 전송했습니다."), Records, Kept));
		}
	}

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::EndDay, TEXT("F1"), NAME_None);
	Obs.Conditions.Add(TEXT("day"), FString::FromInt(CurrentDay));
	Obs.Outcome = EUnchangedOutcome::Nothing;

	++CurrentDay;
	Stage = EUnchangedStage::Working;
	// a night off brings every flower back
	Flowers = MaxFlowers;
	ResetDayState();
	WriteYesterdayNote();
	DayStartDeliveries = Deliveries;
	DayStartBookState = BookState;
	DayStartBookHolder = BookHolder;

	AnnounceDay(PlayerId, MakeDayBriefing());
}

bool UUnchangedDeliverySubsystem::IsFirstPairedFloorShift() const
{
	return CurrentDay == 11 && !ResolveBoard(TEXT("F7_BOARD")).IsNone() && !ResolveBoard(TEXT("F8_BOARD")).IsNone();
}

FString UUnchangedDeliverySubsystem::MakeDayBriefing() const
{
	int32 Found = 0, Total = 0;
	GetRecoveryProgress(Found, Total);

	FString Text = FString::Printf(TEXT("%d일차 업무가 배정되었습니다. 1층 카운터에서 화물을 수령하십시오."), CurrentDay);
	const bool bFirstPairedShift = IsFirstPairedFloorShift();
	if (bFirstPairedShift)
	{
		Text += TEXT("\n배송 전 7층과 8층 게시판의 수칙을 비교하십시오. G로 오늘 송장을 열어 보내는 이를 확인하십시오.");
	}
	else if (Total > 0)
	{
		Text += FString::Printf(TEXT("\n%s층에 탐사 기록 %d건이 남아 있습니다. 배송에 앞서 기록부터 회수하십시오."), *GetTodayFloorsLabel(), Total);
	}

	for (const FUnchangedBoardPosting& Posting : Content.BoardPostings)
	{
		if (Posting.FromDay != CurrentDay || !Posting.bAnnounced ||
			(bFirstPairedShift && (Posting.BoardId == TEXT("F7_BOARD") || Posting.BoardId == TEXT("F8_BOARD"))))
		{
			continue;
		}
		const bool bReposted = Content.BoardPostings.ContainsByPredicate([&](const FUnchangedBoardPosting& P)
		{
			return P.BoardId == Posting.BoardId && P.FromDay < Posting.FromDay;
		});
		// the board's own floor, read from its id (F4_BOARD); the lobby board can change on a day spent upstairs
		const FString BoardName = Posting.BoardId.ToString();
		int32 BoardFloor = GetTodayFloorNumber();
		LexFromString(BoardFloor, *BoardName.Mid(1, BoardName.Find(TEXT("_")) - 1));
		Text += bReposted
			? FString::Printf(TEXT("\n%d층 게시판이 다시 게시되었습니다."), BoardFloor)
			: FString::Printf(TEXT("\n%d층 게시판의 수칙을 확인하십시오."), BoardFloor);
	}
	if (Content.StairsFromDay > 0 && CurrentDay == Content.StairsFromDay)
	{
		Text += TEXT("\n엘리베이터가 점검 중입니다. 오늘부터 계단을 이용하십시오.");
	}
	if (Content.ElevatorBackFromDay > 0 && CurrentDay == Content.ElevatorBackFromDay)
	{
		Text += TEXT("\n엘리베이터 운행을 재개합니다. 7층 외에는 정차하지 않습니다. 계단 이용 시 이동 시 유의 사항을 지키십시오.");
	}
	// floor 9's first day: every floor is said to be open again, yet the car still goes only to the lobby and today's floor
	// (any other button lights and goes out)
	if (CurrentDay == 13 && FindFloor(TEXT("F9")))
	{
		Text += TEXT("\n엘리베이터 점검이 모두 끝났습니다. 이제 전 층 이용이 가능합니다.");
	}
	// from the lobby, where the tablet has service: nothing sent from floor 9 ever reached the company
	if (CurrentDay == 14 && FindFloor(TEXT("F9")))
	{
		Text += TEXT("\n13일차 문의 내역 없음.");
	}
	return Text;
}

void UUnchangedDeliverySubsystem::RetryDay(const FString& PlayerId)
{
	if (Stage != EUnchangedStage::Failed)
	{
		return;
	}

	// the day's cargo goes back to the counter as it was in the morning; photos, the log and the notebook stay with the worker
	for (int32 i = 0; i < Deliveries.Num() && i < DayStartDeliveries.Num(); ++i)
	{
		if (Deliveries[i].Status != DayStartDeliveries[i].Status)
		{
			const int32 Revision = Deliveries[i].Revision;
			Deliveries[i] = DayStartDeliveries[i];
			Deliveries[i].Revision = Revision + 1;
		}
	}
	BookState = DayStartBookState;
	BookHolder = DayStartBookHolder;
	Flowers = MaxFlowers;
	Stage = EUnchangedStage::Working;
	ResetDayState();
	// what floors 7 and 8 remember of the failed attempt goes with it: tomorrow's note on what was done today (EV-8-M1)
	// is written from the attempt that is finished, not from both
	MazeDayRooms.Remove(CurrentDay);
	MazeDaysGreenOut.Remove(CurrentDay);
	MazeDaysLookedBack.Remove(CurrentDay);

	UE_LOG(LogProjectUnchanged, Log, TEXT("Day %d retried after the last flower"), CurrentDay);
	AnnounceDay(PlayerId, FString::Printf(TEXT("%d일차 업무를 처음부터 다시 배정합니다. 1층 카운터에서 화물을 수령하십시오."), CurrentDay));
}

void UUnchangedDeliverySubsystem::AnnounceDay(const FString& PlayerId, const FString& Text)
{
	Say(PlayerId, EUnchangedSpeaker::Company, FText::FromString(Text));
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::DayStarted, NAME_None);

	OnDayStarted.Broadcast(PlayerId, CurrentDay);
	OnStateChanged.Broadcast();
}

TArray<FString> UUnchangedDeliverySubsystem::GetPlayersOn(FName FloorId) const
{
	TArray<FString> Here;
	for (const TPair<FString, FName>& Pair : PlayerFloors)
	{
		if (Pair.Value == FloorId)
		{
			Here.Add(Pair.Key);
		}
	}
	return Here;
}

void UUnchangedDeliverySubsystem::ResetDayState()
{
	// the elevator's double ring belongs to the day as it is played: a day started over, or taken up again from its
	// morning, rings the way a fresh day does
	ChimeArrivalDay = 0;
	ChimeArrivals = 0;
	if (DoubleChimeDay == CurrentDay)
	{
		DoubleChimeDay = 0;
	}
	// floor 10: the lamps stand where the morning has them again
	++F10Serial;
	F10SteppedOutAt = -1.0;
	F10AwayAt = -1.0;
	F10BoardRead.Reset();
	F10Visited.Reset();
	F10LitBoxes.Reset();
	F9WaybillsRead.Reset();
	F9PhotoOwed.Reset();
	F9ShotDoors.Reset();
	F9PlacedDoors.Reset();
	F9LeftDoors.Reset();
	F9Said.Reset();
	F9Questions.Reset();
	F9RideOffered.Reset();
	RodeDownWith.Reset();
	bRideFiled = false;
	// the ledger as the morning has it: a day started over brings back what was struck
	bLedgerStruck = false;
	RefreshLedgerText();
	F9CameraFrom.Reset();
	F9CameraJudged.Reset();
	F9CameraToldAt.Reset();
	F9DoorsStood.Reset();
	// nobody stood at a door overnight: every knock sequence and reply is over
	KnockCounts.Reset();
	EndedReplyDoors.Reset();
	ReplyingDoors.Reset();
	ProbingDoors.Reset();
	ReplyListeners.Reset();
	LitDoors.Reset();
	ReadingDoors.Reset();
	LitUntil.Reset();
	DarkeningFloors.Reset();
	ShoesOutDoors.Reset();
	NearDoors.Reset();
	for (TPair<FString, FStairSession>& Pair : StairSessions)
	{
		StopFollower(Pair.Key, Pair.Value);
	}
	StairSessions.Reset();
	ResetSteps();
	CaughtInDark.Reset();
	FloorEnteredAt.Reset();
	NextBlackoutAt.Reset();
	MatHarmedAt.Reset();
	DoorHarmedAt.Reset();
	for (const FName FloorId : DarkFloors.Array())
	{
		SetFloorDark(FloorId, false);
	}
	if (UWorld* World = GetWorld())
	{
		for (TPair<FName, FTimerHandle>& Pair : ReplyTimers)
		{
			World->GetTimerManager().ClearTimer(Pair.Value);
		}
	}
	ReplyTimers.Reset();

	// every floor's lamps are on again in the morning
	for (const TPair<FName, FLampFloor>& Pair : LampFloors)
	{
		OnReaction.Broadcast(FString(), EUnchangedReaction::LampsRelit, Pair.Key);
	}
	ShoesReturned.Reset();
	CarriedShoes.Reset();
	LampFloors.Reset();
	LampBlinkUntil.Reset();
	ShoesForcedUntil.Reset();
	LastLampTick = -1.0;

	// the water is low again and every drifting box is back
	RipplingDoors.Reset();
	SillBoxGoneAt.Reset();
	SillBoxHeard.Reset();
	RiseSince.Reset();
	OverLineHarmAt.Reset();
	ReflectionAwayFloors.Reset();
	ClearedDoorPrints.Reset();
	LookedBackAt.Reset();
	RungBells.Reset();
	LastPlacedSender.Reset();
	CameUpStair = INDEX_NONE;
	NextReflectionAt.Reset();
	ReflectionBackAt.Reset();
	SurgingFloors.Reset();
	GatheringFloors.Reset();
	SurgeHit.Reset();
	NextSurgeAt.Reset();
	SurgeUntil.Reset();
	HighWaterFloors.Reset();
	WaterCm.Reset();
	LastWaterTick = -1.0;
	TakenBoxes.Reset();
	TakenShelfFlowers.Reset();
}

void UUnchangedDeliverySubsystem::CollectBook(const FString& PlayerId)
{
	if (BookState != EUnchangedBookState::Placed || !CanAct())
	{
		return;
	}

	BookState = EUnchangedBookState::Collected;
	BookHolder = PlayerId;

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::CollectBook, TEXT("F1"), NAME_None);
	Obs.Outcome = EUnchangedOutcome::Nothing;

	Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("Book", "표지에 아무것도 적혀 있지 않은 책이다. 회수품으로 챙겼다."));

	// with the book in hand the company's own list arrives: everything the days were spent finding out, dated before them
	if (const FUnchangedEvidence* Summary = FindEvidence(UnchangedTeams::SummaryId); Summary && !IsRecordCaptured(UnchangedTeams::SummaryId))
	{
		FUnchangedEvidence& Received = CapturedEvidence.Add_GetRef(*Summary);
		Received.CapturedAt = GetRecordClock();
		Received.CapturedDay = CurrentDay;
		Say(PlayerId, EUnchangedSpeaker::Tablet, LOCTEXT("SummaryReceived", "회사 문서 1건을 수신했습니다. (현장 수칙 정리본) 증거의 1층 칸에 있습니다."));
	}
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::BookCollected, NAME_None);
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::TryExit(const FString& PlayerId)
{
	if (!CanAct())
	{
		return;
	}

	// day 14, after the door-open button: the work is "complete" whatever is left of it, and this is the way out
	if (!RodeDownWith.IsEmpty())
	{
		FUnchangedObservation& Left = AddObservation(PlayerId, EUnchangedAction::Exit, TEXT("F1"), NAME_None);
		Left.Outcome = EUnchangedOutcome::Nothing;
		Stage = EUnchangedStage::Exited;
		OnReaction.Broadcast(PlayerId, EUnchangedReaction::Exited, NAME_None);
		OnStateChanged.Broadcast();
		return;
	}

	if (Stage == EUnchangedStage::DayDone)
	{
		StartNextDay(PlayerId);
		return;
	}

	if (Stage != EUnchangedStage::AllDelivered)
	{
		Say(PlayerId, EUnchangedSpeaker::Company, LOCTEXT("NotDone", "아직 오늘 업무가 남아 있습니다."));
		return;
	}

	if (BookState != EUnchangedBookState::Collected)
	{
		Say(PlayerId, EUnchangedSpeaker::Company, LOCTEXT("NoBook", "1층의 회수품을 지참하지 않았습니다."));
		return;
	}

	// floor 10, day 16: the box that seems to be one's own goes out of the door with whoever carries it
	for (FUnchangedDelivery& D : Deliveries)
	{
		if (D.bOwnBox && D.Day == CurrentDay && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId)
		{
			D.Status = EUnchangedDeliveryStatus::Delivered;
			++D.Revision;
			UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 10: %s carried %s out of the front door"), *PlayerId, *D.CargoId.ToString());
			NoteIncident(PlayerId, TEXT("F10"), D.DoorId, TEXT("ownBox"), false, false);
		}
	}

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Exit, TEXT("F1"), NAME_None);
	Obs.Outcome = EUnchangedOutcome::Nothing;

	Stage = EUnchangedStage::Exited;
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::Exited, NAME_None);
	OnStateChanged.Broadcast();
}

#undef LOCTEXT_NAMESPACE

int32 UUnchangedDeliverySubsystem::GetReceivedTotal(bool bListedOnly) const
{
	int32 Count = 0;
	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day < CurrentDay || (D.Day == CurrentDay && D.Status != EUnchangedDeliveryStatus::Pending))
		{
			Count += bListedOnly && D.bUnlisted ? 0 : 1;
		}
	}
	return Count;
}

FString UUnchangedDeliverySubsystem::GetLedgerLineText(int32 Line) const
{
	// struck with the same marks the day-14 ride strikes the team with, and the office's own manager line has
	if (IsLedgerLineStruck(Line))
	{
		return TEXT("■■ ■■■    ■■ ■■ ■■");
	}
	return FString::Printf(TEXT("탐사 %d조    수령 확인 %d건"), UnchangedTeams::PlayerTeam, GetReceivedTotal(false));
}

void UUnchangedDeliverySubsystem::RefreshLedgerText()
{
	FUnchangedEvidence* Ledger = Content.Evidence.FindByPredicate([](const FUnchangedEvidence& E) { return E.EvidenceId == LedgerId; });
	if (!Ledger)
	{
		return;
	}
	if (LedgerOriginalText.IsEmpty())
	{
		LedgerOriginalText = Ledger->RawText;
	}
	if (!AreLedgerTwinsShown())
	{
		// before day 15 the page is the data's; only a day's start puts it back (the day-14 ride strikes it later)
		if (Stage != EUnchangedStage::Working || !RodeDownWith.IsEmpty())
		{
			return;
		}
		Ledger->RawText = LedgerOriginalText;
		return;
	}
	const FString Block = FString::Printf(TEXT("배송 담당\n탐사 %d조"), UnchangedTeams::PlayerTeam);
	const FString Twins = FString::Printf(TEXT("배송 담당\n%s"), *GetLedgerLineText(0));
	Ledger->RawText = LedgerOriginalText.Contains(Block) ? LedgerOriginalText.Replace(*Block, *Twins) : LedgerOriginalText + TEXT("\n\n") + Twins;
}

void UUnchangedDeliverySubsystem::StrikeLedgerLine(const FString& PlayerId, int32 Line)
{
	if (!CanStrikeLedger() || Line != 0 || bLedgerStruck)
	{
		return;
	}
	// nothing brings a struck line back: struck, the run is filed differently at the front door
	bLedgerStruck = true;
	UE_LOG(LogProjectUnchanged, Log, TEXT("Ledger: %s struck the team's line on day %d"), *PlayerId, CurrentDay);
	RefreshLedgerText();
	OnStateChanged.Broadcast();
}
