// ProjectUnchanged - session state and authoritative delivery judgement

#include "UnchangedDeliverySubsystem.h"
#include "UnchangedFloorRules.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "ProjectUnchanged.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	// TEMP: light rhythm and reply length for the slice, tune in playtests
	constexpr float LightCycleSeconds = 11.0f;
	constexpr float LightOnSeconds = 5.0f;
	constexpr float ReplySeconds = 5.0f;
}

void UUnchangedDeliverySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Content = UnchangedDemoContent::Make();
	Deliveries = Content.Deliveries;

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
	return Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.DoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
	});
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
	// residents take it in overnight
	return Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.DoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Delivered && D.Day == CurrentDay;
	});
}

bool UUnchangedDeliverySubsystem::IsRecordCaptured(FName EvidenceId) const
{
	return CapturedEvidence.ContainsByPredicate([&](const FUnchangedEvidence& E) { return E.EvidenceId == EvidenceId; });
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

FUnchangedReviewResult UUnchangedDeliverySubsystem::ReviewHypothesis(const FString& PlayerId, const FUnchangedHypothesis& Hypothesis) const
{
	TArray<FUnchangedObservation> Own = Observations.FilterByPredicate([&](const FUnchangedObservation& O) { return O.PlayerId == PlayerId; });
	return UnchangedReview::Review(Hypothesis, Own, Content.Doors);
}

const FUnchangedNotebookEntry& UUnchangedDeliverySubsystem::WriteHypothesis(const FString& PlayerId, const FUnchangedHypothesis& Hypothesis)
{
	FUnchangedNotebookEntry& Entry = Notebook.AddDefaulted_GetRef();
	Entry.PlayerId = PlayerId;
	Entry.Number = GetNotebook(PlayerId).Num();
	Entry.Hypothesis = Hypothesis;
	Entry.Result = ReviewHypothesis(PlayerId, Hypothesis);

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

TArray<FUnchangedNotebookEntry> UUnchangedDeliverySubsystem::GetNotebook(const FString& PlayerId) const
{
	return Notebook.FilterByPredicate([&](const FUnchangedNotebookEntry& E) { return E.PlayerId == PlayerId; });
}

FUnchangedObservation& UUnchangedDeliverySubsystem::AddObservation(const FString& PlayerId, EUnchangedAction Action, FName FloorId, FName DoorId)
{
	FUnchangedObservation& Obs = Observations.AddDefaulted_GetRef();
	Obs.EventId = NextEventId++;
	Obs.FloorId = FloorId;
	Obs.DoorId = DoorId;
	Obs.PlayerId = PlayerId;
	Obs.Action = Action;
	Obs.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return Obs;
}

void UUnchangedDeliverySubsystem::Say(const FString& PlayerId, EUnchangedSpeaker Speaker, const FText& Message) const
{
	UE_LOG(LogProjectUnchanged, Log, TEXT("[%s] %s"), *PlayerId, *Message.ToString());
	OnMessage.Broadcast(PlayerId, Speaker, Message);
}

void UUnchangedDeliverySubsystem::PickupCargo(const FString& PlayerId)
{
	if (!CanAct())
	{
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
			Picked.Add(FString::Printf(TEXT("%s → %s호"), *D.CargoId.ToString(), Door ? *Door->RoomLabel : TEXT("?")));

			FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::PickupCargo, TEXT("F1"), NAME_None);
			Obs.Conditions.Add(TEXT("cargo"), D.CargoId.ToString());
			Obs.Outcome = EUnchangedOutcome::Nothing;
		}
	}

	if (Picked.IsEmpty())
	{
		Say(PlayerId, EUnchangedSpeaker::Company, LOCTEXT("NoCargo", "수령할 화물이 없습니다."));
		return;
	}

	Say(PlayerId, EUnchangedSpeaker::Company, FText::Format(LOCTEXT("Picked", "화물 수령: {0}"), FText::FromString(FString::Join(Picked, TEXT(", ")))));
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
	}
}

void UUnchangedDeliverySubsystem::RecordPhoto(const FString& PlayerId, FName FloorId, const FString& Subject)
{
	++PhotoCount;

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

	const bool bLit = IsDoorLit(DoorId);
	const bool bCargo = IsCargoAtDoor(DoorId);

	// a photo only proves what is visible; sounds and the rules themselves are not in it
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Photograph, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("subject"), TEXT("door"));
	Obs.Conditions.Add(TEXT("doorLit"), bLit ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("cargoAtDoor"), bCargo ? TEXT("true") : TEXT("false"));
	Obs.Outcome = EUnchangedOutcome::Nothing;

	Say(PlayerId, EUnchangedSpeaker::Tablet, FText::FromString(FString::Printf(TEXT("찰칵. %s호 문 사진 저장. 문 아래 불빛: %s%s"),
		*Door->RoomLabel, bLit ? TEXT("있음") : TEXT("없음"), bCargo ? TEXT(" · 문 앞 화물 있음") : TEXT(""))));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::CaptureRecord(const FString& PlayerId, FName EvidenceId)
{
	const FUnchangedEvidence* Source = FindEvidence(EvidenceId);
	if (!Source)
	{
		return;
	}

	++PhotoCount;
	if (IsRecordCaptured(EvidenceId))
	{
		Say(PlayerId, EUnchangedSpeaker::Tablet, FText::Format(LOCTEXT("PhotoAgain", "찰칵. 같은 기록은 이미 태블릿에 있다. ({0})"), FText::FromName(EvidenceId)));
		OnStateChanged.Broadcast();
		return;
	}

	// what the player keeps is their choice; forged or not, it is stored verbatim
	FUnchangedEvidence& Captured = CapturedEvidence.Add_GetRef(*Source);
	Captured.CapturedAt = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::CaptureRecord, Source->AppliesToFloor, NAME_None);
	Obs.Conditions.Add(TEXT("evidence"), EvidenceId.ToString());
	Obs.Outcome = EUnchangedOutcome::Nothing;

	Say(PlayerId, EUnchangedSpeaker::Tablet, FText::Format(LOCTEXT("Captured", "찰칵. 촬영본을 태블릿에 저장했습니다. ({0})"), FText::FromName(EvidenceId)));

	RefreshStage(PlayerId);
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::InvestigateDoor(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || !CanAct())
	{
		return;
	}

	FString Text = FString::Printf(TEXT("%s호. %s"), *Door->RoomLabel, *Door->InvestigateText);
	if (IsDoorLit(DoorId))
	{
		Text += TEXT("\n문 아래 틈으로 불빛이 새어 나온다.");
	}
	if (IsReplyActive(DoorId))
	{
		Text += TEXT("\n안쪽에서 아직 두드리는 소리가 난다.");
	}

	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.DoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId)
		{
			Text += FString::Printf(TEXT("\n이 호실로 가는 화물: %s (%s)"), *D.CargoId.ToString(), *D.CargoDescription);
		}
		else if (D.DoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Delivered && D.Day == CurrentDay)
		{
			Text += FString::Printf(TEXT("\n문 앞에 %s 화물이 놓여 있다."), *D.CargoId.ToString());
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

	const int32 Count = ++KnockCounts.FindOrAdd(DoorId);
	Say(PlayerId, EUnchangedSpeaker::Field, FText::Format(LOCTEXT("Knock", "똑. (노크 {0}회)"), Count));
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::Knock, DoorId);

	const bool bAnswers = Door->RepliesFromDay > 0 && CurrentDay >= Door->RepliesFromDay;
	if (bAnswers && Count == 2 && !IsReplyActive(DoorId))
	{
		ReplyingDoors.Add(DoorId);
		ReplyListeners.Add(DoorId, PlayerId);
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("ReplyStart", "안쪽에서 똑, 똑. 같은 박자로 돌아온다."));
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
	Say(Listener, EUnchangedSpeaker::Field, LOCTEXT("ReplyEnd", "두드리는 소리가 그쳤다."));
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
		SetDoorLit(Door.DoorId, bActive && Phase < LightOnSeconds);
	}
}

void UUnchangedDeliverySubsystem::LeaveFloor(const FString& PlayerId, FName FloorId)
{
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::Elevator, NAME_None);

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

void UUnchangedDeliverySubsystem::DeliverToDoor(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || !CanAct())
	{
		return;
	}

	// any placing attempt ends the current knock sequence, even one without cargo
	FUnchangedDoorContext Context;
	Context.KnockCount = KnockCounts.FindRef(DoorId);
	Context.bDoorLit = IsDoorLit(DoorId);
	Context.bReplyActive = IsReplyActive(DoorId);

	// the player heard the reply stop and nothing is answering now; the rules never see this, only the log does
	const bool bReplyEnded = EndedReplyDoors.Contains(DoorId) && !Context.bReplyActive;
	KnockCounts.Remove(DoorId);
	EndedReplyDoors.Remove(DoorId);

	FUnchangedDelivery* Delivery = Deliveries.FindByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.DoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
	});

	if (!Delivery)
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("NoCargoForDoor", "이 호실로 가는 화물을 가지고 있지 않습니다."));
		return;
	}

	const FUnchangedFloorDefinition* Floor = FindFloor(Door->FloorId);
	const FUnchangedRuleVerdict Verdict = Floor ? UnchangedRules::EvaluateDelivery(*Floor, Context) : FUnchangedRuleVerdict();

	// only what the player could perceive goes into the log, never the rule that was broken
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Deliver, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("cargo"), Delivery->CargoId.ToString());
	Obs.Conditions.Add(TEXT("knockCount"), FString::FromInt(Context.KnockCount));
	Obs.Conditions.Add(TEXT("doorLit"), Context.bDoorLit ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("replyHeard"), Context.bReplyActive ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("replyEnded"), bReplyEnded ? TEXT("true") : TEXT("false"));
	Obs.Conditions.Add(TEXT("watchedByPartner"), TEXT("unknown"));

	if (Verdict.bViolated)
	{
		Obs.Outcome = EUnchangedOutcome::Harmed;
		Flowers = FMath::Max(0, Flowers - 1);

		UE_LOG(LogProjectUnchanged, Log, TEXT("Delivery %s violated %s"), *Delivery->DeliveryId.ToString(), *Verdict.ViolatedRuleId.ToString());
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("Harmed", "문틈에서 차가운 손이 손목을 움켜쥐었다가 놓았다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));

		if (Flowers == 0)
		{
			Stage = EUnchangedStage::Failed;
			Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("Failed", "마지막 꽃이 졌다."));
		}
		OnReaction.Broadcast(PlayerId, Flowers == 0 ? EUnchangedReaction::Failed : EUnchangedReaction::Harmed, DoorId);
	}
	else
	{
		Obs.Outcome = EUnchangedOutcome::Delivered;
		Delivery->Status = EUnchangedDeliveryStatus::Delivered;
		++Delivery->Revision;

		Say(PlayerId, EUnchangedSpeaker::Field, FText::Format(LOCTEXT("Delivered", "{0}호 문 앞에 {1} 화물을 두었다. 안쪽에서 아무 소리도 나지 않는다."), FText::FromString(Door->RoomLabel), FText::FromName(Delivery->CargoId)));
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
		return D.Day == CurrentDay && D.Status != EUnchangedDeliveryStatus::Delivered;
	});

	if (!bDeliveriesDone || !GetMissingRecords().IsEmpty())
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

	// the book only exists after the last day is finished
	Stage = EUnchangedStage::AllDelivered;
	BookState = EUnchangedBookState::Placed;
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::BookAppeared, NAME_None);
}

void UUnchangedDeliverySubsystem::StartNextDay(const FString& PlayerId)
{
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::EndDay, TEXT("F1"), NAME_None);
	Obs.Conditions.Add(TEXT("day"), FString::FromInt(CurrentDay));
	Obs.Outcome = EUnchangedOutcome::Nothing;

	++CurrentDay;
	Stage = EUnchangedStage::Working;

	// nobody stood at a door overnight: every knock sequence and reply is over
	KnockCounts.Reset();
	EndedReplyDoors.Reset();
	ReplyingDoors.Reset();
	ReplyListeners.Reset();
	LitDoors.Reset();
	if (UWorld* World = GetWorld())
	{
		for (TPair<FName, FTimerHandle>& Pair : ReplyTimers)
		{
			World->GetTimerManager().ClearTimer(Pair.Value);
		}
	}
	ReplyTimers.Reset();

	int32 Found = 0, Total = 0;
	GetRecoveryProgress(Found, Total);

	FString Text = FString::Printf(TEXT("%d일차 업무가 배정되었습니다. 1층 카운터에서 화물을 수령하십시오."), CurrentDay);
	if (Total > 0)
	{
		Text += FString::Printf(TEXT("\n2층에 남은 탐사 기록 %d건을 회수하십시오."), Total);
	}
	Text += TEXT("\n2층 게시판이 다시 게시되었습니다.");
	Say(PlayerId, EUnchangedSpeaker::Company, FText::FromString(Text));
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::DayStarted, NAME_None);

	OnDayStarted.Broadcast(PlayerId, CurrentDay);
	OnStateChanged.Broadcast();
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
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::BookCollected, NAME_None);
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::TryExit(const FString& PlayerId)
{
	if (!CanAct())
	{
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

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Exit, TEXT("F1"), NAME_None);
	Obs.Outcome = EUnchangedOutcome::Nothing;

	Stage = EUnchangedStage::Exited;
	OnReaction.Broadcast(PlayerId, EUnchangedReaction::Exited, NAME_None);
	OnStateChanged.Broadcast();
}

#undef LOCTEXT_NAMESPACE
