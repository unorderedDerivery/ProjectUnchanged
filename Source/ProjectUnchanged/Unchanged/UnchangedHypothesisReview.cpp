// ProjectUnchanged - player hypothesis review

#include "UnchangedHypothesisReview.h"

#define LOCTEXT_NAMESPACE "UnchangedReview"

namespace
{
	/** Counter examples recalled in the notebook; the rest stay in CounterEventIds */
	constexpr int32 MaxMemoryLines = 2;

	/** What one delivery observation says, with unknown kept as unknown */
	struct FObservedFacts
	{
		FString Room;
		int32 KnockCount = -1;
		EUnchangedSlot DoorLit = EUnchangedSlot::Unspecified;
		EUnchangedReplySlot Reply = EUnchangedReplySlot::Unspecified;
		EUnchangedSlot WatchedByPartner = EUnchangedSlot::Unspecified;
	};

	const FUnchangedDoorDefinition* FindDoor(TConstArrayView<FUnchangedDoorDefinition> Doors, FName DoorId)
	{
		return Doors.FindByPredicate([&](const FUnchangedDoorDefinition& D) { return D.DoorId == DoorId; });
	}

	EUnchangedSlot ReadFlag(const FUnchangedObservation& Obs, const TCHAR* Key)
	{
		const FString* Value = Obs.Conditions.Find(Key);
		if (!Value)
		{
			return EUnchangedSlot::Unspecified;
		}
		if (*Value == TEXT("true"))
		{
			return EUnchangedSlot::Yes;
		}
		if (*Value == TEXT("false"))
		{
			return EUnchangedSlot::No;
		}
		return EUnchangedSlot::Unspecified;
	}

	FObservedFacts ReadFacts(const FUnchangedObservation& Obs, TConstArrayView<FUnchangedDoorDefinition> Doors)
	{
		FObservedFacts Facts;
		if (const FUnchangedDoorDefinition* Door = FindDoor(Doors, Obs.DoorId))
		{
			Facts.Room = Door->RoomLabel;
		}
		if (const FString* Knocks = Obs.Conditions.Find(TEXT("knockCount")))
		{
			Facts.KnockCount = FCString::Atoi(**Knocks);
		}
		Facts.DoorLit = ReadFlag(Obs, TEXT("doorLit"));
		Facts.WatchedByPartner = ReadFlag(Obs, TEXT("watchedByPartner"));

		const EUnchangedSlot Heard = ReadFlag(Obs, TEXT("replyHeard"));
		if (ReadFlag(Obs, TEXT("replyEnded")) == EUnchangedSlot::Yes)
		{
			Facts.Reply = EUnchangedReplySlot::Ended;
		}
		else if (Heard == EUnchangedSlot::Yes)
		{
			Facts.Reply = EUnchangedReplySlot::Ongoing;
		}
		else if (Heard == EUnchangedSlot::No)
		{
			Facts.Reply = EUnchangedReplySlot::None;
		}
		return Facts;
	}

	/** Every slot the hypothesis mentions must be known in the observation and equal */
	bool MeetsConditions(const FObservedFacts& Facts, const FUnchangedHypothesis& H)
	{
		if (H.KnockCount >= 0 && Facts.KnockCount != H.KnockCount)
		{
			return false;
		}
		if (H.DoorLit != EUnchangedSlot::Unspecified && Facts.DoorLit != H.DoorLit)
		{
			return false;
		}
		if (H.Reply != EUnchangedReplySlot::Unspecified && Facts.Reply != H.Reply)
		{
			return false;
		}
		if (H.WatchedByPartner != EUnchangedSlot::Unspecified && Facts.WatchedByPartner != H.WatchedByPartner)
		{
			return false;
		}
		return true;
	}

	bool HasCondition(const FUnchangedHypothesis& H)
	{
		return H.KnockCount >= 0 || H.DoorLit != EUnchangedSlot::Unspecified || H.Reply != EUnchangedReplySlot::Unspecified
			|| H.WatchedByPartner != EUnchangedSlot::Unspecified;
	}

	/** "203호" -> "203"; floors put in the room slot by mistake ("2층") are dropped */
	TArray<FString> CleanRoomLabels(const TArray<FString>& Labels)
	{
		TArray<FString> Clean;
		for (FString Label : Labels)
		{
			Label.TrimStartAndEndInline();
			if (Label.EndsWith(TEXT("층")))
			{
				continue;
			}
			Label.RemoveFromEnd(TEXT("호"));
			Label.TrimEndInline();
			if (!Label.IsEmpty())
			{
				Clean.AddUnique(Label);
			}
		}
		return Clean;
	}

	FText SlotText(EUnchangedSlot Slot, const FText& Yes, const FText& No)
	{
		switch (Slot)
		{
		case EUnchangedSlot::Yes: return Yes;
		case EUnchangedSlot::No: return No;
		default: return LOCTEXT("Unknown", "확인되지 않음");
		}
	}

	FText ReplyText(EUnchangedReplySlot Reply)
	{
		switch (Reply)
		{
		case EUnchangedReplySlot::None: return LOCTEXT("ReplyNone", "대답 없음");
		case EUnchangedReplySlot::Ongoing: return LOCTEXT("ReplyOngoing", "대답이 들리는 중");
		case EUnchangedReplySlot::Ended: return LOCTEXT("ReplyEnded", "대답이 그친 뒤");
		default: return LOCTEXT("ReplyUnknown", "대답 확인되지 않음");
		}
	}

	FText KnockMemory(int32 Count)
	{
		switch (Count)
		{
		case 0: return LOCTEXT("MemKnock0", "두드리지 않았다.");
		case 1: return LOCTEXT("MemKnock1", "한 번 두드렸다.");
		case 2: return LOCTEXT("MemKnock2", "두 번 두드렸다.");
		case 3: return LOCTEXT("MemKnock3", "세 번 두드렸다.");
		default: return FText::Format(LOCTEXT("MemKnockN", "{0}번 두드렸다."), Count);
		}
	}

	FText JoinSentences(const TArray<FText>& Parts, const TCHAR* Separator)
	{
		FString Out;
		for (const FText& Part : Parts)
		{
			if (!Part.IsEmpty())
			{
				Out += Out.IsEmpty() ? Part.ToString() : Separator + Part.ToString();
			}
		}
		return FText::FromString(Out);
	}
}

namespace UnchangedReview
{
	FText GetVerdictLabel(EUnchangedReviewVerdict Verdict)
	{
		// 기획 §6: 반례 있음 / 현재 기록과 모순 없음 (정답 인증 아님) / 자료 부족 / 해석 확인 필요
		switch (Verdict)
		{
		case EUnchangedReviewVerdict::Contradicted: return LOCTEXT("VerdictContradicted", "맞지 않는다.");
		case EUnchangedReviewVerdict::Consistent: return LOCTEXT("VerdictConsistent", "아직 어긋난 기억은 없다.");
		case EUnchangedReviewVerdict::InsufficientData: return LOCTEXT("VerdictInsufficient", "그렇게 해 본 적이 없다.");
		default: return LOCTEXT("VerdictClarify", "무엇을 적으려 했는지 분명하지 않다.");
		}
	}

	FText DescribeAsMemory(const FUnchangedObservation& Observation, TConstArrayView<FUnchangedDoorDefinition> Doors)
	{
		const FObservedFacts Facts = ReadFacts(Observation, Doors);

		// ordinary states (dark door, silence) are left out; a memory keeps what stood out
		TArray<FText> Parts;
		if (!Facts.Room.IsEmpty())
		{
			Parts.Add(FText::Format(LOCTEXT("MemRoom", "{0}호."), FText::FromString(Facts.Room)));
		}
		if (Facts.KnockCount >= 0)
		{
			Parts.Add(KnockMemory(Facts.KnockCount));
		}
		if (Facts.DoorLit == EUnchangedSlot::Yes)
		{
			Parts.Add(LOCTEXT("MemLit", "문 아래가 밝았다."));
		}
		if (Facts.Reply == EUnchangedReplySlot::Ongoing)
		{
			Parts.Add(LOCTEXT("MemReplyOngoing", "안에서 똑같이 두드려 왔다."));
		}
		else if (Facts.Reply == EUnchangedReplySlot::Ended)
		{
			Parts.Add(LOCTEXT("MemReplyEnded", "안쪽 소리가 그친 뒤였다."));
		}
		if (Observation.Outcome == EUnchangedOutcome::Harmed)
		{
			Parts.Add(LOCTEXT("MemHarmed", "손목이 차가워졌다."));
		}
		else if (Observation.Outcome == EUnchangedOutcome::Delivered)
		{
			Parts.Add(LOCTEXT("MemDelivered", "아무 일도 없었다."));
		}
		return JoinSentences(Parts, TEXT(" "));
	}

	FText DescribeHypothesis(const FUnchangedHypothesis& H)
	{
		TArray<FText> Parts;
		for (const FString& Room : H.RoomLabels)
		{
			Parts.Add(FText::Format(LOCTEXT("SumRoom", "{0}호"), FText::FromString(Room)));
		}
		if (H.KnockCount >= 0)
		{
			Parts.Add(FText::Format(LOCTEXT("SumKnock", "노크 {0}회"), H.KnockCount));
		}
		if (H.DoorLit != EUnchangedSlot::Unspecified)
		{
			Parts.Add(SlotText(H.DoorLit, LOCTEXT("LightYes", "불빛 있음"), LOCTEXT("LightNo", "불빛 없음")));
		}
		if (H.Reply != EUnchangedReplySlot::Unspecified)
		{
			Parts.Add(ReplyText(H.Reply));
		}
		if (H.WatchedByPartner != EUnchangedSlot::Unspecified)
		{
			Parts.Add(SlotText(H.WatchedByPartner, LOCTEXT("SumWatched", "동료가 봄"), LOCTEXT("SumNotWatched", "동료가 안 봄")));
		}

		const FText Conditions = JoinSentences(Parts, TEXT(" · "));
		const FText Result = H.Predicted == EUnchangedOutcome::Delivered ? LOCTEXT("ResultDelivered", "배송됨")
			: H.Predicted == EUnchangedOutcome::Harmed ? LOCTEXT("ResultHarmed", "피해")
			: LOCTEXT("SumResultUnknown", "?");
		const FText Arrow = H.Claim == EUnchangedClaim::OnlySafeIf ? LOCTEXT("SumOnlyIf", "이어야만 →") : LOCTEXT("SumLeadsTo", "→");
		return FText::Format(LOCTEXT("SumLine", "{0} {1} {2}"), Conditions.IsEmpty() ? LOCTEXT("SumNoCondition", "조건 없음") : Conditions, Arrow, Result);
	}

	FText DescribeObservation(const FUnchangedObservation& Observation, TConstArrayView<FUnchangedDoorDefinition> Doors)
	{
		const FObservedFacts Facts = ReadFacts(Observation, Doors);
		const FText Knock = Facts.KnockCount >= 0
			? FText::Format(LOCTEXT("KnockN", "노크 {0}회"), Facts.KnockCount)
			: LOCTEXT("KnockUnknown", "노크 확인되지 않음");
		const FText Light = SlotText(Facts.DoorLit, LOCTEXT("LightYes", "불빛 있음"), LOCTEXT("LightNo", "불빛 없음"));
		const FText Result = Observation.Outcome == EUnchangedOutcome::Harmed ? LOCTEXT("ResultHarmed", "피해")
			: Observation.Outcome == EUnchangedOutcome::Delivered ? LOCTEXT("ResultDelivered", "배송됨")
			: LOCTEXT("ResultUnknown", "결과 확인되지 않음");

		return FText::Format(LOCTEXT("ObservationLine", "사건 #{0}: {1}호, {2}, {3}, {4} → {5}"),
			Observation.EventId, FText::FromString(Facts.Room), Knock, Light, ReplyText(Facts.Reply), Result);
	}

	FUnchangedReviewResult Review(const FUnchangedHypothesis& Hypothesis, TConstArrayView<FUnchangedObservation> Observations,
		TConstArrayView<FUnchangedDoorDefinition> Doors)
	{
		FUnchangedReviewResult Result;

		const bool bKnownResult = Hypothesis.Predicted == EUnchangedOutcome::Delivered || Hypothesis.Predicted == EUnchangedOutcome::Harmed;
		if (Hypothesis.Claim == EUnchangedClaim::Unclear || !bKnownResult || !HasCondition(Hypothesis))
		{
			Result.Verdict = EUnchangedReviewVerdict::NeedsClarification;
			Result.Explanation = GetVerdictLabel(Result.Verdict);
			return Result;
		}

		// "only safe if" only makes sense for a safe result; "must do X to be harmed" reads as a plain condition
		const bool bOnlySafeIf = Hypothesis.Claim == EUnchangedClaim::OnlySafeIf && Hypothesis.Predicted == EUnchangedOutcome::Delivered;
		const TArray<FString> Rooms = CleanRoomLabels(Hypothesis.RoomLabels);

		TArray<const FUnchangedObservation*> Counter;
		TArray<const FUnchangedObservation*> Support;
		for (const FUnchangedObservation& Obs : Observations)
		{
			// only delivery attempts with a known result on the same floor count; other floors are never evidence
			if (Obs.Action != EUnchangedAction::Deliver || Obs.FloorId != Hypothesis.FloorId)
			{
				continue;
			}
			if (Obs.Outcome != EUnchangedOutcome::Delivered && Obs.Outcome != EUnchangedOutcome::Harmed)
			{
				continue;
			}

			const FObservedFacts Facts = ReadFacts(Obs, Doors);
			if (Rooms.Num() > 0 && !Rooms.Contains(Facts.Room))
			{
				continue;
			}

			if (MeetsConditions(Facts, Hypothesis))
			{
				(Obs.Outcome == Hypothesis.Predicted ? Support : Counter).Add(&Obs);
			}
			else if (bOnlySafeIf)
			{
				// skipping the condition and still being safe breaks "only safe if"
				(Obs.Outcome == EUnchangedOutcome::Delivered ? Counter : Support).Add(&Obs);
			}
		}

		for (const FUnchangedObservation* Obs : Counter)
		{
			Result.CounterEventIds.Add(Obs->EventId);
		}
		for (const FUnchangedObservation* Obs : Support)
		{
			Result.SupportEventIds.Add(Obs->EventId);
		}

		Result.Verdict = Counter.Num() > 0 ? EUnchangedReviewVerdict::Contradicted
			: Support.Num() > 0 ? EUnchangedReviewVerdict::Consistent
			: EUnchangedReviewVerdict::InsufficientData;

		// only counter examples are recalled; agreeing memories would read like a confirmation
		FString Out = GetVerdictLabel(Result.Verdict).ToString();
		for (int32 i = 0; i < Counter.Num() && i < MaxMemoryLines; ++i)
		{
			Out += TEXT("\n— ") + DescribeAsMemory(*Counter[i], Doors).ToString();
		}
		Result.Explanation = FText::FromString(Out);
		return Result;
	}
}

#undef LOCTEXT_NAMESPACE
