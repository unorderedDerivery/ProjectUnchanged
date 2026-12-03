// ProjectUnchanged - the delivery subsystem's later floor rules: photos in the dark, lamps over doors, labels and plates with their numbers gone

#include "UnchangedDeliverySubsystem.h"
#include "UnchangedFloorRules.h"
#include "UnchangedRuleIds.h"
#include "ProjectUnchanged.h"

#define LOCTEXT_NAMESPACE "Unchanged"

void UUnchangedDeliverySubsystem::NotePhotoTaken(const FString& PlayerId)
{
	const FName FloorId = GetPlayerFloor(PlayerId);
	const FUnchangedFloorDefinition* Floor = FindFloor(FloorId);
	if (!Floor || !CanAct() || !IsFloorDark(FloorId) || !UnchangedRules::EvaluatePhotoInDark(*Floor).bViolated)
	{
		return;
	}

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Photograph, FloorId, NAME_None);
	Obs.Conditions.Add(TEXT("lightsOut"), TEXT("true"));
	Obs.Outcome = EUnchangedOutcome::Harmed;

	UE_LOG(LogProjectUnchanged, Log, TEXT("A photo on %s in the dark violated %s"), *FloorId.ToString(), *UnchangedRuleId::StillInDark.ToString());
	ApplyHarm(PlayerId, UnchangedRuleId::StillInDark, FloorId, NAME_None, LOCTEXT("HarmedPhotoInDark", "셔터 소리가 복도 끝까지 울렸다. 어둠 속에서 발소리가 곧장 이쪽으로 왔고, 카메라를 든 손등이 세게 맞았다.\n꽃 한 송이가 시들었다."));
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::NoteDocumentClosed(const FString& PlayerId, FName EvidenceId)
{
	if (const FString* Note = Content.AfterReadNotes.Find(EvidenceId); Note && IsRecordAvailable(EvidenceId) && !IsRecordTakenAway(EvidenceId))
	{
		Say(PlayerId, EUnchangedSpeaker::Field, FText::FromString(*Note));
	}
}

bool UUnchangedDeliverySubsystem::IsReturnableAtCounter(const FUnchangedDelivery& D) const
{
	// Cargo that goes to no door (a label with no room number, one whose boxes are swapped, one asking to be left at the
	// office, floor 5's box that only the water shows) is taken back at the counter only once its floor has been stepped
	// onto today. Before that the counter takes it for ordinary cargo and offers nothing: the prompt changing the moment
	// the round was handed out said which box was wrong, and a second press of E sent it back unread and done
	return (D.bLabelErased || D.bToCounter || D.bMirroredBox) && FloorEnteredAt.Contains(D.FloorId);
}

bool UUnchangedDeliverySubsystem::HasErasedCargo(const FString& PlayerId) const
{
	return Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		// floor 10: one's own box brought back down is offered at the counter (and refused there)
		return (IsReturnableAtCounter(D) || (D.bOwnBox && F10Visited.Contains(PlayerId)))
			&& D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
	});
}

void UUnchangedDeliverySubsystem::ReturnCargo(const FString& PlayerId)
{
	if (!CanAct())
	{
		return;
	}

	// floor 10, company sheet 14: what seems to be one's own is not handed in either. It stays in hand
	if (F10Visited.Contains(PlayerId) && Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.bOwnBox && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
	}))
	{
		F10Judge(PlayerId, UnchangedRuleId::OwnBox, NAME_None, LOCTEXT("HarmedOwnBoxCounter",
			"보내는 이 칸에 내 조가 적힌 상자를 카운터에 올렸다. 카운터 안쪽에서 아무도 받지 않았다. 상자는 다시 내 손에 있었다. 손목이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다."));
	}

	for (FUnchangedDelivery& D : Deliveries)
	{
		if (!IsReturnableAtCounter(D) || D.Status != EUnchangedDeliveryStatus::Carrying || D.AssignedPlayer != PlayerId)
		{
			continue;
		}
		// handed in rather than left at a door: the day's work counts it as done, and its door stays empty
		D.Status = EUnchangedDeliveryStatus::Delivered;
		D.bReturnedToCounter = true;
		++D.Revision;

		FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::ReturnCargo, TEXT("F1"), NAME_None);
		Obs.Conditions.Add(TEXT("cargo"), D.CargoId.ToString());
		Obs.Conditions.Add(D.bToCounter ? TEXT("request") : D.bMirroredBox ? TEXT("mirroredBox") : TEXT("labelErased"), TEXT("true"));
		// the box its waybill sent to the office: on its own floor's page, the request kept
		if (D.bToCounter)
		{
			NoteIncident(PlayerId, D.FloorId, NAME_None, TEXT("requestIgnored"), false, false);
		}
		Obs.Outcome = EUnchangedOutcome::Nothing;

		Say(PlayerId, EUnchangedSpeaker::Field, D.bToCounter
			? FText::Format(LOCTEXT("ReturnedRequest", "관리실에 맡겨 달라는 {0} 화물을 카운터에 맡겼다."), FText::FromName(D.CargoId))
			: D.bMirroredBox
			? FText::Format(LOCTEXT("ReturnedMirrored", "{0} 화물을 카운터에 되돌려 놓았다."), FText::FromName(D.CargoId))
			: FText::Format(LOCTEXT("ReturnedCargo", "{0} {1} 화물을 카운터에 되돌려 놓았다."), FText::FromString(D.LabelNote), FText::FromName(D.CargoId)));
	}
	RefreshStage(PlayerId);
	OnStateChanged.Broadcast();
}

bool UUnchangedDeliverySubsystem::HasDoorLamp(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->LampOutAt > 0;
}

bool UUnchangedDeliverySubsystem::IsDoorLampOut(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || Door->LampOutAt <= 0)
	{
		return false;
	}
	// nobody on the floor, nobody counting: every lamp is on again for whoever comes next
	const FLampFloor* Lamps = LampFloors.Find(Door->FloorId);
	if (!Lamps || !Lamps->bOccupied)
	{
		return false;
	}
	return Lamps->Lit == 0 || Lamps->StartLit - Lamps->Lit >= Door->LampOutAt;
}

bool UUnchangedDeliverySubsystem::AreLampsBlinking(FName FloorId) const
{
	const double* Until = LampBlinkUntil.Find(FloorId);
	const FLampFloor* Lamps = LampFloors.Find(FloorId);
	return Until && Lamps && Lamps->bOccupied && Lamps->Lit > 0 && LastLampTick < *Until;
}

bool UUnchangedDeliverySubsystem::IsPlateBlank(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && ((Door->BlankPlateFromDay > 0 && CurrentDay >= Door->BlankPlateFromDay)
		|| (Door->PlateFromDay > 0 && CurrentDay < Door->PlateFromDay));
}

void UUnchangedDeliverySubsystem::PlaceInWater(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	const FUnchangedFloorDefinition* Floor = Door ? FindFloor(Door->FloorId) : nullptr;
	if (!Floor || !CanAct())
	{
		return;
	}
	NoteDoorSigns(PlayerId, DoorId);
	if (!IsCarryingFor(PlayerId, DoorId))
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("NoCargoForWater", "이 호실로 가는 화물을 가지고 있지 않습니다."));
		return;
	}

	const FUnchangedRuleVerdict Verdict = UnchangedRules::EvaluatePlaceInWater(*Floor);
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Deliver, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("placedInWater"), TEXT("true"));
	Obs.Outcome = Verdict.bViolated ? EUnchangedOutcome::Harmed : EUnchangedOutcome::Nothing;

	if (Verdict.bViolated)
	{
		UE_LOG(LogProjectUnchanged, Log, TEXT("Setting cargo into the water at %s violated %s"), *DoorId.ToString(), *Verdict.ViolatedRuleId.ToString());
		ApplyHarm(PlayerId, Verdict.ViolatedRuleId, Door->FloorId, DoorId, LOCTEXT("HarmedWetCargo", "상자를 문 앞 물에 내려놓았다. 상자가 뜨지 않고 곧장 끌려 내려갔다. 놓지 못한 손이 손목까지 물에 잠겼고, 쥔 손가락이 하나씩 펴졌다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	else
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("WetCargoNothing", "상자를 물에 내려놓으려다 도로 들었다."));
	}
	OnStateChanged.Broadcast();
}

bool UUnchangedDeliverySubsystem::HasShelfFlower(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->ShelfFlowerFromDay > 0 && CurrentDay >= Door->ShelfFlowerFromDay && HasShelf(DoorId) && !TakenShelfFlowers.Contains(DoorId);
}

void UUnchangedDeliverySubsystem::TakeShelfFlower(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	const FUnchangedFloorDefinition* Floor = Door ? FindFloor(Door->FloorId) : nullptr;
	if (!Floor || !HasShelfFlower(DoorId) || !CanAct())
	{
		return;
	}

	// whatever comes of it, the shelf is bare for the rest of the day
	TakenShelfFlowers.Add(DoorId);

	const FUnchangedRuleVerdict Verdict = UnchangedRules::EvaluateTakeShelfFlower(*Floor);
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::TakeShelfFlower, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("tookShelfFlower"), TEXT("true"));
	Obs.Outcome = Verdict.bViolated ? EUnchangedOutcome::Harmed : EUnchangedOutcome::Nothing;

	if (Verdict.bViolated)
	{
		// not the door's doing, so the door's own pause between two harms does not hold it back: the flower is gone either way
		UE_LOG(LogProjectUnchanged, Log, TEXT("Taking the flower off the shelf of %s violated %s"), *DoorId.ToString(), *Verdict.ViolatedRuleId.ToString());
		ApplyHarm(PlayerId, Verdict.ViolatedRuleId, Door->FloorId, NAME_None, LOCTEXT("HarmedShelfFlower", "선반 위의 꽃을 집었다. 줄기가 젖어 있지 않았다. 쥔 손이 금세 비었고, 지니고 있던 꽃 한 송이가 시들어 있었다."));
	}
	else
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("ShelfFlowerNothing", "선반 위의 꽃을 집었다. 쥔 손이 금세 비었다."));
	}
	OnStateChanged.Broadcast();
}

bool UUnchangedDeliverySubsystem::HasSecondLine(FName FloorId) const
{
	const FUnchangedFloorDefinition* Floor = FindFloor(FloorId);
	return Floor && Floor->SecondLineFromDay > 0 && CurrentDay >= Floor->SecondLineFromDay;
}

void UUnchangedDeliverySubsystem::SetReflectionAway(FName FloorId, bool bAway)
{
	if (bAway == IsReflectionAway(FloorId))
	{
		return;
	}
	if (bAway)
	{
		ReflectionAwayFloors.Add(FloorId);
		ReflectionBackAt.Add(FloorId, FMath::Max(LastWaterTick, 0.0) + Content.ReflectionAwaySeconds);
		NoteSignOnFloor(FloorId, TEXT("reflectionAway"));
		// heard as well as seen: one step on the water as it goes, and nothing when it comes back
		OnReaction.Broadcast(FString(), EUnchangedReaction::ReflectionStepped, FloorId);
		for (const TPair<FString, FName>& Pair : PlayerFloors)
		{
			if (Pair.Value == FloorId)
			{
				Say(Pair.Key, EUnchangedSpeaker::Heard, LOCTEXT("ReflectionStepped", "발밑의 물에서 한 걸음 소리가 났다."));
			}
		}
	}
	else
	{
		ReflectionAwayFloors.Remove(FloorId);
	}
	OnStateChanged.Broadcast();
}

FString UUnchangedDeliverySubsystem::GetFixedLetters() const
{
	FString Letters;
	bool bAny = false;
	for (const FUnchangedHiddenText& Hidden : Content.HiddenTexts)
	{
		if (Hidden.Wrong.IsEmpty())
		{
			continue;
		}
		const bool bFound = FoundHidden.Contains(Hidden.Id);
		bAny |= bFound;
		Letters += FString::Printf(TEXT("%s%d층 %s"), Letters.IsEmpty() ? TEXT("") : TEXT("  ·  "), Hidden.FloorNumber, bFound ? *Hidden.Answer : TEXT("□"));
	}
	return bAny ? Letters : FString();
}

bool UUnchangedDeliverySubsystem::RecogniseHidden(const FString& PlayerId, FUnchangedNotebookEntry& Entry)
{
	// only letters count: spaces, arrows and punctuation are how people write, not what they write
	FString Written;
	for (const TCHAR Ch : Entry.Hypothesis.Text)
	{
		if (FChar::IsAlnum(Ch) || Ch >= 0xAC00)
		{
			Written.AppendChar(Ch);
		}
	}

	for (const FUnchangedHiddenText& Hidden : Content.HiddenTexts)
	{
		const bool bWord = Hidden.Wrong.IsEmpty();
		// a syllable is either written alone, or as the wrong one and the right one together ("쟝 → 장")
		const bool bMatch = bWord ? Written.Contains(Hidden.Answer)
			: Written == Hidden.Answer || (Written.Contains(Hidden.Wrong) && Written.Contains(Hidden.Answer));
		if (!bMatch || !IsRecordCaptured(Hidden.EvidenceId))
		{
			continue;
		}

		const bool bNew = !FoundHidden.Contains(Hidden.Id);
		FoundHidden.Add(Hidden.Id);
		Entry.Result.Verdict = EUnchangedReviewVerdict::Consistent;
		Entry.Result.CounterEventIds.Reset();
		Entry.Result.Explanation = bWord
			? FText::Format(LOCTEXT("HiddenWord", "앞 조가 숨긴 글이다. {0}층 기록에서 찾았다."), Hidden.FloorNumber)
			: FText::Format(LOCTEXT("HiddenLetter", "{0}층 기록의 틀린 글자 '{1}'을 '{2}'로 고쳤다."), Hidden.FloorNumber, FText::FromString(Hidden.Wrong), FText::FromString(Hidden.Answer));
		if (bNew)
		{
			Say(PlayerId, EUnchangedSpeaker::Tablet, bWord
				? LOCTEXT("HiddenWordFound", "수첩에 적은 말이 기록에 숨어 있던 글과 같다. 앞 조가 숨긴 글로 표시했다.")
				: FText::Format(LOCTEXT("HiddenLetterFound", "고친 글자를 적어 두었다. {0}"), FText::FromString(GetFixedLetters())));
			UE_LOG(LogProjectUnchanged, Log, TEXT("[%s] found hidden text %s"), *PlayerId, *Hidden.Id.ToString());
		}
		return true;
	}
	return false;
}

void UUnchangedDeliverySubsystem::CompareWithNotebook(const FString& PlayerId, FUnchangedNotebookEntry& Entry) const
{
	TArray<FString> Numbers;
	for (const FUnchangedNotebookEntry& Earlier : Notebook)
	{
		if (Earlier.PlayerId == PlayerId && Earlier.Number != Entry.Number && !Earlier.bStruckOut && UnchangedReview::Contradicts(Entry.Hypothesis, Earlier.Hypothesis))
		{
			Numbers.Add(FString::FromInt(Earlier.Number));
		}
	}
	if (Numbers.Num() > 0)
	{
		Entry.Result.Explanation = FText::FromString(Entry.Result.Explanation.ToString()
			+ FString::Printf(TEXT("\n%s번에 적은 것과 반대다. 같은 조건에 결과만 다르다."), *FString::Join(Numbers, TEXT(", "))));
	}
}

void UUnchangedDeliverySubsystem::FindRelatedRecords(FUnchangedNotebookEntry& Entry) const
{
	// the model's words when it gave any; otherwise the sentence's own longer words, and only when nothing could be judged
	TArray<FString> Words = Entry.Hypothesis.Keywords;
	const bool bFromModel = Words.Num() > 0;
	if (!bFromModel)
	{
		if (Entry.Result.Verdict != EUnchangedReviewVerdict::NeedsClarification)
		{
			return;
		}
		Entry.Hypothesis.Text.ParseIntoArrayWS(Words);
	}

	TArray<TPair<int32, const FUnchangedEvidence*>> Hits;
	for (const FUnchangedEvidence& Record : CapturedEvidence)
	{
		int32 Count = 0;
		for (FString Word : Words)
		{
			// two syllables of a word are enough to find it with whatever ending it carries
			Word = Word.TrimStartAndEnd().Left(bFromModel ? 8 : 2);
			if (Word.Len() >= 2 && Record.RawText.Contains(Word))
			{
				++Count;
			}
		}
		if (Count >= (bFromModel ? 1 : 2))
		{
			Hits.Emplace(Count, &Record);
		}
	}
	if (Hits.IsEmpty())
	{
		return;
	}
	Hits.StableSort([](const TPair<int32, const FUnchangedEvidence*>& A, const TPair<int32, const FUnchangedEvidence*>& B) { return A.Key > B.Key; });

	FString Out = Entry.Result.Explanation.ToString() + TEXT("\n찍어 둔 기록 가운데 이 말이 나오는 것:");
	for (int32 i = 0; i < Hits.Num() && i < 3; ++i)
	{
		Out += TEXT("\n— ") + Hits[i].Value->FoundAt;
	}
	Entry.Result.Explanation = FText::FromString(Out);
}

#undef LOCTEXT_NAMESPACE
