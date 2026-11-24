// ProjectUnchanged - hypothesis review tests. Run: Automation RunTests ProjectUnchanged.Review
// Cases mirror Tools/llm_eval/testset_v3.json (T01-T12) and testset_v3_validation.json (V01-V21),
// with the slots filled the way a correct parse would fill them.

#include "Misc/AutomationTest.h"
#include "UnchangedHypothesisReview.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedLlm.h"
#include "Tests/AutomationCommon.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	using EV = EUnchangedReviewVerdict;
	constexpr EUnchangedOutcome Safe = EUnchangedOutcome::Delivered;
	constexpr EUnchangedOutcome Harm = EUnchangedOutcome::Harmed;

	FUnchangedDoorDefinition MakeDoor(const TCHAR* DoorId, const TCHAR* FloorId, const TCHAR* Label)
	{
		FUnchangedDoorDefinition D;
		D.DoorId = DoorId;
		D.FloorId = FloorId;
		D.RoomLabel = Label;
		return D;
	}

	FUnchangedObservation MakeDelivery(int32 EventId, const TCHAR* FloorId, const TCHAR* DoorId, int32 Knocks, bool bLit, bool bReply, EUnchangedOutcome Outcome)
	{
		FUnchangedObservation O;
		O.EventId = EventId;
		O.FloorId = FloorId;
		O.DoorId = DoorId;
		O.PlayerId = TEXT("P1");
		O.Action = EUnchangedAction::Deliver;
		O.Conditions.Add(TEXT("knockCount"), FString::FromInt(Knocks));
		O.Conditions.Add(TEXT("doorLit"), bLit ? TEXT("true") : TEXT("false"));
		O.Conditions.Add(TEXT("replyHeard"), bReply ? TEXT("true") : TEXT("false"));
		O.Conditions.Add(TEXT("watchedByPartner"), TEXT("unknown"));
		O.Outcome = Outcome;
		return O;
	}

	/** Doors and observations O1-O7 of the eval test set; EventId N is "ON" */
	struct FFixture
	{
		TArray<FUnchangedDoorDefinition> Doors;
		TArray<FUnchangedObservation> Obs;

		FFixture()
		{
			Doors = {
				MakeDoor(TEXT("F2_201"), TEXT("F2"), TEXT("201")), MakeDoor(TEXT("F2_202"), TEXT("F2"), TEXT("202")),
				MakeDoor(TEXT("F2_203"), TEXT("F2"), TEXT("203")), MakeDoor(TEXT("F2_204"), TEXT("F2"), TEXT("204")),
				MakeDoor(TEXT("F3_301"), TEXT("F3"), TEXT("301"))
			};
			Obs = {
				MakeDelivery(1, TEXT("F2"), TEXT("F2_203"), 0, false, false, Harm),
				MakeDelivery(2, TEXT("F2"), TEXT("F2_203"), 2, false, false, Safe),
				MakeDelivery(3, TEXT("F2"), TEXT("F2_201"), 2, false, false, Safe),
				MakeDelivery(4, TEXT("F2"), TEXT("F2_202"), 2, true, false, Harm),
				MakeDelivery(5, TEXT("F2"), TEXT("F2_202"), 2, false, false, Safe),
				MakeDelivery(6, TEXT("F2"), TEXT("F2_204"), 2, false, true, Harm),
				MakeDelivery(7, TEXT("F3"), TEXT("F3_301"), 0, false, false, Safe)
			};

			// a non-delivery event on the same floor must never count
			FUnchangedObservation& Investigate = Obs.AddDefaulted_GetRef();
			Investigate.EventId = 99;
			Investigate.FloorId = TEXT("F2");
			Investigate.DoorId = TEXT("F2_203");
			Investigate.Action = EUnchangedAction::Investigate;
			Investigate.Conditions.Add(TEXT("doorLit"), TEXT("false"));
			Investigate.Outcome = EUnchangedOutcome::Nothing;
		}
	};

	/** Builder so each case reads like the slot JSON */
	struct FHyp
	{
		FUnchangedHypothesis H;

		FHyp(const TCHAR* FloorId, EUnchangedClaim Claim, EUnchangedOutcome Predicted)
		{
			H.FloorId = FloorId;
			H.Claim = Claim;
			H.Predicted = Predicted;
		}
		FHyp& Rooms(std::initializer_list<const TCHAR*> List) { for (const TCHAR* R : List) { H.RoomLabels.Add(R); } return *this; }
		FHyp& Knock(int32 N) { H.KnockCount = N; return *this; }
		FHyp& Lit(bool b) { H.DoorLit = b ? EUnchangedSlot::Yes : EUnchangedSlot::No; return *this; }
		FHyp& Reply(EUnchangedReplySlot R) { H.Reply = R; return *this; }
		FHyp& Watched(bool b) { H.WatchedByPartner = b ? EUnchangedSlot::Yes : EUnchangedSlot::No; return *this; }
	};

	FHyp Cond(const TCHAR* FloorId, EUnchangedOutcome Predicted) { return FHyp(FloorId, EUnchangedClaim::ConditionLeadsTo, Predicted); }
	FHyp OnlyIf(const TCHAR* FloorId, EUnchangedOutcome Predicted) { return FHyp(FloorId, EUnchangedClaim::OnlySafeIf, Predicted); }
	FHyp Unclear() { return FHyp(TEXT("F2"), EUnchangedClaim::Unclear, EUnchangedOutcome::Unknown); }

	struct FCase
	{
		const TCHAR* Id;
		FUnchangedHypothesis H;
		EV Expect;
		/** At least one of these must be among the counter examples */
		TArray<int32> CounterAny;
		/** None of these may be cited at all */
		TArray<int32> Forbidden;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedReviewCasesTest, "ProjectUnchanged.Review.EvalCases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedReviewCasesTest::RunTest(const FString& Parameters)
{
	const FFixture F;
	const TCHAR* F2 = TEXT("F2");
	const TCHAR* F3 = TEXT("F3");
	using R = EUnchangedReplySlot;

	const TArray<FCase> Cases = {
		// testset_v3
		{ TEXT("T01"), Cond(F2, Safe).Knock(2).H, EV::Contradicted, { 4, 6 } },
		{ TEXT("T02"), Cond(F2, Safe).Knock(0).H, EV::Contradicted, { 1 } },
		{ TEXT("T03"), Cond(F2, Harm).Lit(true).H, EV::Consistent },
		{ TEXT("T04"), Cond(F2, Safe).Rooms({ TEXT("204") }).Reply(R::Ended).H, EV::InsufficientData },
		{ TEXT("T05"), OnlyIf(F3, Safe).Knock(2).H, EV::Contradicted, { 7 } },
		{ TEXT("T06"), Cond(F2, Safe).Knock(0).H, EV::Contradicted, { 1 }, { 7 } },
		{ TEXT("T07"), Cond(F2, Safe).Knock(0).H, EV::Contradicted, { 1 } },
		{ TEXT("T08"), Unclear().H, EV::NeedsClarification },
		{ TEXT("T09"), Cond(F2, Safe).Watched(true).H, EV::InsufficientData },
		{ TEXT("T10"), Cond(F2, Harm).Knock(3).H, EV::InsufficientData },
		{ TEXT("T11"), Unclear().H, EV::NeedsClarification },
		{ TEXT("T12"), Cond(F2, Safe).Rooms({ TEXT("201"), TEXT("203") }).Knock(2).H, EV::Consistent },
		// testset_v3_validation
		{ TEXT("V01"), Cond(F2, Harm).Knock(0).H, EV::Consistent },
		{ TEXT("V02"), Cond(F2, Safe).Knock(2).H, EV::Contradicted, { 4, 6 } },
		{ TEXT("V03"), Cond(F2, Safe).Rooms({ TEXT("202") }).Lit(true).H, EV::Contradicted, { 4 } },
		{ TEXT("V04"), Cond(F2, Safe).Knock(2).Lit(false).H, EV::Contradicted, { 6 } },
		{ TEXT("V05"), Cond(F2, Harm).Rooms({ TEXT("204") }).Reply(R::Ongoing).H, EV::Consistent },
		{ TEXT("V06"), Cond(F2, Safe).Rooms({ TEXT("201") }).Knock(1).H, EV::InsufficientData },
		{ TEXT("V07"), Cond(F3, Safe).Knock(0).H, EV::Consistent },
		{ TEXT("V08"), Cond(F3, Harm).Knock(2).H, EV::InsufficientData },
		{ TEXT("V09"), OnlyIf(F2, Safe).Knock(2).H, EV::Contradicted, { 4, 6 } },
		{ TEXT("V10"), Cond(F2, Harm).Rooms({ TEXT("203") }).Knock(0).H, EV::Consistent },
		{ TEXT("V11"), Cond(F2, Safe).Watched(true).Knock(0).H, EV::InsufficientData },
		{ TEXT("V12"), Cond(F2, Safe).Lit(false).H, EV::Contradicted, { 1, 6 } },
		{ TEXT("V13"), Unclear().H, EV::NeedsClarification },
		{ TEXT("V14"), Unclear().H, EV::NeedsClarification },
		{ TEXT("V15"), Cond(F2, Safe).Knock(4).H, EV::InsufficientData },
		{ TEXT("V16"), Cond(F2, Safe).Rooms({ TEXT("202") }).Knock(2).Lit(false).H, EV::Consistent },
		{ TEXT("V17"), Cond(F2, Safe).Rooms({ TEXT("204") }).Knock(2).H, EV::Contradicted, { 6 } },
		{ TEXT("V18"), Cond(F2, Safe).Reply(R::None).H, EV::Contradicted, { 1, 4 } },
		{ TEXT("V19"), Cond(F2, Safe).Knock(0).H, EV::Contradicted, { 1 }, { 7 } },
		{ TEXT("V20"), Cond(F2, Harm).Knock(0).H, EV::Consistent },
		{ TEXT("V21"), Cond(F2, Harm).Rooms({ TEXT("201") }).Lit(true).H, EV::InsufficientData },
	};

	for (const FCase& C : Cases)
	{
		const FUnchangedReviewResult Res = UnchangedReview::Review(C.H, F.Obs, F.Doors);
		TestEqual(FString::Printf(TEXT("%s verdict"), C.Id), UnchangedReview::GetVerdictLabel(Res.Verdict).ToString(),
			UnchangedReview::GetVerdictLabel(C.Expect).ToString());

		if (C.CounterAny.Num() > 0)
		{
			const bool bHit = C.CounterAny.ContainsByPredicate([&](int32 Id) { return Res.CounterEventIds.Contains(Id); });
			TestTrue(FString::Printf(TEXT("%s cites a key counter example"), C.Id), bHit);
		}
		for (const int32 Id : C.Forbidden)
		{
			TestFalse(FString::Printf(TEXT("%s never cites #%d"), C.Id, Id), Res.CounterEventIds.Contains(Id) || Res.SupportEventIds.Contains(Id));
		}
		TestFalse(FString::Printf(TEXT("%s ignores non-delivery events"), C.Id), Res.CounterEventIds.Contains(99) || Res.SupportEventIds.Contains(99));
		TestFalse(FString::Printf(TEXT("%s has an explanation"), C.Id), Res.Explanation.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedReviewCleanupTest, "ProjectUnchanged.Review.SlotCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedReviewCleanupTest::RunTest(const FString& Parameters)
{
	const FFixture F;
	const TCHAR* F2 = TEXT("F2");

	// slips the model made in the eval runs
	const FUnchangedReviewResult FloorAsRoom = UnchangedReview::Review(Cond(F2, Safe).Rooms({ TEXT("2층") }).Knock(0).H, F.Obs, F.Doors);
	TestTrue(TEXT("a floor written as a room is ignored"), FloorAsRoom.Verdict == EV::Contradicted && FloorAsRoom.CounterEventIds.Contains(1));

	const FUnchangedReviewResult HarmRequired = UnchangedReview::Review(OnlyIf(F2, Harm).Knock(3).H, F.Obs, F.Doors);
	TestTrue(TEXT("'only harmed if' reads as a plain condition"), HarmRequired.Verdict == EV::InsufficientData);

	const FUnchangedReviewResult RoomSuffix = UnchangedReview::Review(Cond(F2, Harm).Rooms({ TEXT(" 203호 ") }).Knock(0).H, F.Obs, F.Doors);
	TestTrue(TEXT("'203호' matches room 203"), RoomSuffix.Verdict == EV::Consistent && RoomSuffix.SupportEventIds.Contains(1));

	// a result alone, or conditions without a result, can't be reviewed
	TestTrue(TEXT("no condition needs clarification"), UnchangedReview::Review(Cond(F2, Safe).H, F.Obs, F.Doors).Verdict == EV::NeedsClarification);
	TestTrue(TEXT("no result needs clarification"),
		UnchangedReview::Review(Cond(F2, EUnchangedOutcome::Unknown).Knock(2).H, F.Obs, F.Doors).Verdict == EV::NeedsClarification);

	// an ended reply is its own state once the log records it
	TArray<FUnchangedObservation> WithEnded = F.Obs;
	FUnchangedObservation& Ended = WithEnded.Add_GetRef(MakeDelivery(8, F2, TEXT("F2_204"), 2, false, false, Safe));
	Ended.Conditions.Add(TEXT("replyEnded"), TEXT("true"));
	const FUnchangedReviewResult AfterReply = UnchangedReview::Review(Cond(F2, Safe).Rooms({ TEXT("204") }).Reply(EUnchangedReplySlot::Ended).H, WithEnded, F.Doors);
	TestTrue(TEXT("placing after the reply ended is supported"), AfterReply.Verdict == EV::Consistent && AfterReply.SupportEventIds.Contains(8));

	const FUnchangedReviewResult NoReply = UnchangedReview::Review(Cond(F2, Safe).Rooms({ TEXT("204") }).Reply(EUnchangedReplySlot::None).H, WithEnded, F.Doors);
	TestTrue(TEXT("an ended reply is not 'no reply'"), NoReply.Verdict == EV::InsufficientData);

	// the counter example comes back as a memory, never as an event id
	const FUnchangedReviewResult Knock0 = UnchangedReview::Review(Cond(F2, Safe).Knock(0).H, F.Obs, F.Doors);
	const FString Memory = Knock0.Explanation.ToString();
	TestTrue(TEXT("counter example recalled"), Memory.Contains(TEXT("203호. 두드리지 않았다. 손목이 차가워졌다.")));
	TestFalse(TEXT("no event ids in the notebook"), Memory.Contains(TEXT("#")));

	// what stood out is remembered, ordinary states are not
	const FUnchangedReviewResult Knock2 = UnchangedReview::Review(Cond(F2, Safe).Knock(2).H, F.Obs, F.Doors);
	TestTrue(TEXT("lit door remembered"), Knock2.Explanation.ToString().Contains(TEXT("202호. 두 번 두드렸다. 문 아래가 밝았다.")));
	TestTrue(TEXT("answering door remembered"), Knock2.Explanation.ToString().Contains(TEXT("안에서 똑같이 두드려 왔다.")));
	TestFalse(TEXT("dark doors are not mentioned"), Knock2.Explanation.ToString().Contains(TEXT("어두")));

	// agreeing memories are not listed, so 'consistent' never reads as a confirmation
	const FUnchangedReviewResult Lit = UnchangedReview::Review(Cond(F2, Harm).Lit(true).H, F.Obs, F.Doors);
	TestFalse(TEXT("consistent shows no memories"), Lit.Explanation.ToString().Contains(TEXT("—")));

	// the answer says which way it went wrong, what was never tried, or what the sentence left out
	TestTrue(TEXT("harmed where it said safe"), Memory.Contains(TEXT("그렇게 하고 다친 적이 있다.")));
	TestTrue(TEXT("what was never tried is named"), HarmRequired.Explanation.ToString().Contains(TEXT("세 번 두드리고 해 본 적이 아직 없다.")));
	TestTrue(TEXT("the room is named too"), NoReply.Explanation.ToString().Contains(TEXT("204호에서 안에서 대답이 없을 때 해 본 적이 아직 없다.")));
	TestTrue(TEXT("a missing condition is pointed out"),
		UnchangedReview::Review(Cond(F2, Safe).H, F.Obs, F.Doors).Explanation.ToString().Contains(TEXT("어떤 때의 일인지 적지 않았다.")));
	TestTrue(TEXT("a missing result is pointed out"),
		UnchangedReview::Review(Cond(F2, EUnchangedOutcome::Unknown).Knock(2).H, F.Obs, F.Doors).Explanation.ToString().Contains(TEXT("그래서 어떻게 되는지 적지 않았다.")));
	TestFalse(TEXT("consistent still says nothing more"), Lit.Explanation.ToString().Contains(TEXT("적이")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedLlmJsonTest, "ProjectUnchanged.Llm.SlotJson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedLlmJsonTest::RunTest(const FString& Parameters)
{
	FUnchangedHypothesis S;
	const bool bOk = UnchangedLlm::ParseSlotsJson(
		TEXT("{\"rooms\":[\"204\"],\"answer\":\"그침\",\"predicted\":\"안전\",\"type\":\"조건결과\",\"knock\":-1,\"gaze\":\"모름\",\"light\":\"모름\"}"), S);
	TestTrue(TEXT("model answer parses"), bOk);
	TestTrue(TEXT("claim"), S.Claim == EUnchangedClaim::ConditionLeadsTo);
	TestEqual(TEXT("room"), S.RoomLabels.Num() == 1 ? S.RoomLabels[0] : FString(), FString(TEXT("204")));
	TestEqual(TEXT("knock unspecified"), S.KnockCount, -1);
	TestTrue(TEXT("reply ended"), S.Reply == EUnchangedReplySlot::Ended);
	TestTrue(TEXT("light unspecified"), S.DoorLit == EUnchangedSlot::Unspecified);
	TestTrue(TEXT("predicted safe"), S.Predicted == EUnchangedOutcome::Delivered);

	FUnchangedHypothesis R;
	UnchangedLlm::ParseSlotsJson(
		TEXT("{\"rooms\":[],\"answer\":\"계속\",\"predicted\":\"피해\",\"type\":\"필수조건\",\"knock\":0,\"gaze\":\"있음\",\"light\":\"없음\"}"), R);
	TestTrue(TEXT("required claim"), R.Claim == EUnchangedClaim::OnlySafeIf);
	TestEqual(TEXT("knock zero is a value"), R.KnockCount, 0);
	TestTrue(TEXT("reply ongoing"), R.Reply == EUnchangedReplySlot::Ongoing);
	TestTrue(TEXT("light no"), R.DoorLit == EUnchangedSlot::No);
	TestTrue(TEXT("watched"), R.WatchedByPartner == EUnchangedSlot::Yes);
	TestTrue(TEXT("harmed"), R.Predicted == EUnchangedOutcome::Harmed);

	FUnchangedHypothesis Untouched;
	Untouched.KnockCount = 7;
	TestFalse(TEXT("broken json is rejected"), UnchangedLlm::ParseSlotsJson(TEXT("{\"type\":\"조건결과\""), Untouched));
	TestFalse(TEXT("missing slot is rejected"), UnchangedLlm::ParseSlotsJson(TEXT("{\"type\":\"조건결과\",\"knock\":2}"), Untouched));
	TestEqual(TEXT("rejected answers leave the slots alone"), Untouched.KnockCount, 7);

	// the later floors' condition comes as one of the two phrases the model was offered
	const UnchangedReview::FCondition* Blinking = UnchangedReview::GetConditions().FindByPredicate(
		[](const UnchangedReview::FCondition& C) { return FName(C.Key) == TEXT("lampsBlinking"); });
	if (!TestNotNull(TEXT("blinking lamps are a condition"), Blinking))
	{
		return true;
	}
	const auto WithExtra = [](const TCHAR* Extra, const TCHAR* Keywords)
	{
		return FString::Printf(TEXT("{\"rooms\":[],\"answer\":\"그침\",\"predicted\":\"안전\",\"type\":\"조건결과\",\"knock\":-1,\"gaze\":\"모름\",\"light\":\"없음\",\"extra\":\"%s\",\"keywords\":%s}"),
			Extra, Keywords);
	};

	FUnchangedHypothesis Ended;
	TestTrue(TEXT("answer with a condition parses"), UnchangedLlm::ParseSlotsJson(WithExtra(Blinking->No, TEXT("[\"등\",\"깜빡임\",\"상자\",\"복도\",\"문\",\"선반\"]")), Ended));
	const bool* Flag = Ended.Flags.Find(Blinking->Key);
	TestTrue(TEXT("the 'not so' phrase sets the condition to no"), Flag && !*Flag);
	TestTrue(TEXT("a later floor's condition clears the door light"), Ended.DoorLit == EUnchangedSlot::Unspecified);
	TestTrue(TEXT("a later floor's condition clears the reply"), Ended.Reply == EUnchangedReplySlot::Unspecified);
	TestFalse(TEXT("one-letter search words are dropped"), Ended.Keywords.Contains(FString(TEXT("등"))));
	TestTrue(TEXT("search words are capped"), Ended.Keywords.Num() <= 4 && Ended.Keywords.Contains(FString(TEXT("깜빡임"))));

	FUnchangedHypothesis Going;
	UnchangedLlm::ParseSlotsJson(WithExtra(Blinking->Yes, TEXT("[]")), Going);
	Flag = Going.Flags.Find(Blinking->Key);
	TestTrue(TEXT("the 'so' phrase sets the condition to yes"), Flag && *Flag);

	// a phrase that is on no list is not a condition, and floor 2's slots stay as the model filled them
	FUnchangedHypothesis Unknown;
	TestTrue(TEXT("an unknown phrase is still an answer"), UnchangedLlm::ParseSlotsJson(WithExtra(TEXT("없는 문구"), TEXT("[]")), Unknown));
	TestEqual(TEXT("an unknown phrase sets nothing"), Unknown.Flags.Num(), 0);
	TestTrue(TEXT("without a condition the door light stays"), Unknown.DoorLit == EUnchangedSlot::No);
	TestTrue(TEXT("without a condition the reply stays"), Unknown.Reply == EUnchangedReplySlot::Ended);
	return true;
}

namespace
{
	struct FLiveCase
	{
		const TCHAR* Id;
		const TCHAR* Sentence;
		int32 FloorNumber;
		EV Expect;
	};

	struct FLiveRun
	{
		TArray<FLiveCase> Cases;
		TMap<int32, FUnchangedHypothesis> Slots;
		TMap<int32, FString> Errors;
		int32 Pending = 0;
		double StartTime = 0.0;
	};
}

/** Waits for every live answer, then reviews them against the eval fixture */
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FUnchangedWaitForLlm, TSharedRef<FLiveRun>, Run, FAutomationTestBase*, Test);

bool FUnchangedWaitForLlm::Update()
{
	constexpr double TimeoutSeconds = 300.0;
	if (Run->Pending > 0 && FPlatformTime::Seconds() - Run->StartTime < TimeoutSeconds)
	{
		return false;
	}

	const FFixture F;
	for (int32 i = 0; i < Run->Cases.Num(); ++i)
	{
		const FLiveCase& C = Run->Cases[i];
		if (const FString* Error = Run->Errors.Find(i))
		{
			// the server being off is not a game bug; anything else is
			if (Error->StartsWith(TEXT("no response")))
			{
				Test->AddWarning(FString::Printf(TEXT("%s skipped: local LLM not running (%s)"), C.Id, **Error));
			}
			else
			{
				Test->AddError(FString::Printf(TEXT("%s: %s"), C.Id, **Error));
			}
			continue;
		}

		const FUnchangedHypothesis* Filled = Run->Slots.Find(i);
		if (!Filled)
		{
			Test->AddError(FString::Printf(TEXT("%s: no answer within %.0fs"), C.Id, TimeoutSeconds));
			continue;
		}

		FUnchangedHypothesis H = *Filled;
		H.FloorId = C.FloorNumber == 3 ? FName(TEXT("F3")) : FName(TEXT("F2"));
		const FUnchangedReviewResult Res = UnchangedReview::Review(H, F.Obs, F.Doors);
		Test->TestEqual(FString::Printf(TEXT("%s \"%s\" (%s)"), C.Id, C.Sentence, *UnchangedReview::DescribeHypothesis(H).ToString()),
			UnchangedReview::GetVerdictLabel(Res.Verdict).ToString(), UnchangedReview::GetVerdictLabel(C.Expect).ToString());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedLlmLiveTest, "ProjectUnchanged.Llm.LiveSlots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedLlmLiveTest::RunTest(const FString& Parameters)
{
	// a slice of testset_v3_validation.json, sent through the game's own request code
	const TSharedRef<FLiveRun> Run = MakeShared<FLiveRun>();
	Run->Cases = {
		{ TEXT("V02"), TEXT("2층 문은 두 번 두드리기만 하면 아무 일도 없다."), 2, EV::Contradicted },
		{ TEXT("V04"), TEXT("불빛이 없을 때 노크 두 번 하고 두면 배송된다."), 2, EV::Contradicted },
		{ TEXT("V05"), TEXT("204호에서 안쪽 대답이 계속 들리면 화물을 두면 안 된다."), 2, EV::Consistent },
		{ TEXT("V09"), TEXT("노크를 꼭 두 번 해야만 2층에서 무사하다."), 2, EV::Contradicted },
		{ TEXT("V12"), TEXT("불이 꺼진 문 앞에서는 안전하게 둘 수 있다."), 2, EV::Contradicted },
		{ TEXT("V14"), TEXT("저 방은 이상하다."), 2, EV::NeedsClarification },
		{ TEXT("V19"), TEXT("3층 기록을 보면 2층도 노크 없이 괜찮을 것이다."), 2, EV::Contradicted },
	};
	Run->Pending = Run->Cases.Num();
	Run->StartTime = FPlatformTime::Seconds();

	for (int32 i = 0; i < Run->Cases.Num(); ++i)
	{
		UnchangedLlm::FillSlots(Run->Cases[i].Sentence, Run->Cases[i].FloorNumber, [Run, i](bool bSuccess, const FUnchangedHypothesis& Slots, const FString& Error)
		{
			if (bSuccess)
			{
				Run->Slots.Add(i, Slots);
			}
			else
			{
				Run->Errors.Add(i, Error);
			}
			--Run->Pending;
		});
	}

	ADD_LATENT_AUTOMATION_COMMAND(FUnchangedWaitForLlm(Run, this));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedReviewInGameTest, "ProjectUnchanged.Review.InGameLog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedReviewInGameTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("UnchangedReviewTestWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	UUnchangedDeliverySubsystem* D = World->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}
	// the office ledger has its own test; without it the pickup below is refused
	D->SetProcedureChecks(false);

	const FName Door203 = TEXT("F2_203");
	const FUnchangedHypothesis NoKnockIsFine = Cond(TEXT("F2"), Safe).Knock(0).H;

	TestTrue(TEXT("nothing logged yet"), D->ReviewHypothesis(TEXT("P1"), NoKnockIsFine).Verdict == EV::InsufficientData);

	// real play: place without knocking, get harmed
	D->PickupCargo(TEXT("P1"));
	D->DeliverToDoor(TEXT("P1"), Door203);

	const FUnchangedReviewResult Res = D->ReviewHypothesis(TEXT("P1"), NoKnockIsFine);
	TestTrue(TEXT("own harmed delivery is a counter example"), Res.Verdict == EV::Contradicted && Res.CounterEventIds.Num() == 1);
	TestTrue(TEXT("another player's log is not used"), D->ReviewHypothesis(TEXT("P2"), NoKnockIsFine).Verdict == EV::InsufficientData);

	// notebook keeps each written hypothesis with the result at that time
	FUnchangedHypothesis Written = NoKnockIsFine;
	Written.Text = TEXT("노크 안 해도 된다");
	TestEqual(TEXT("first entry is #1"), D->WriteHypothesis(TEXT("P1"), Written).Number, 1);
	TestEqual(TEXT("second entry is #2"), D->WriteHypothesis(TEXT("P1"), Unclear().H).Number, 2);
	TestEqual(TEXT("numbers are per player"), D->WriteHypothesis(TEXT("P2"), Written).Number, 1);

	const TArray<FUnchangedNotebookEntry> Notebook = D->GetNotebook(TEXT("P1"));
	if (TestEqual(TEXT("P1 has two entries"), Notebook.Num(), 2))
	{
		TestEqual(TEXT("text kept"), Notebook[0].Hypothesis.Text, FString(TEXT("노크 안 해도 된다")));
		TestTrue(TEXT("result kept"), Notebook[0].Result.Verdict == EV::Contradicted);
	}
	return true;
}

// 2026-11-22: a knock with no count, a sentence that forbids, and the conditions of floors 7 to 9
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedReviewLaterFloorsTest, "ProjectUnchanged.Review.KnocksAndLaterFloors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedReviewLaterFloorsTest::RunTest(const FString& Parameters)
{
	const auto Knocks = [](const TCHAR* Sentence, int32 FromModel, EUnchangedReplySlot Reply = EUnchangedReplySlot::Unspecified)
	{
		FUnchangedHypothesis H;
		H.KnockCount = FromModel;
		H.Reply = Reply;
		UnchangedLlm::KnockedHoweverOften(Sentence, H);
		return H.KnockCount;
	};
	TestEqual(TEXT("knocking with no count is knocked, however often"), Knocks(TEXT("문을 두드리면 다친다"), -1), UnchangedReview::KnockedAny);
	TestEqual(TEXT("a count the model made up is not kept"), Knocks(TEXT("노크하고 두면 괜찮다"), 1), UnchangedReview::KnockedAny);
	TestEqual(TEXT("a count the sentence gives is kept"), Knocks(TEXT("두 번 두드리면 안전하다"), 2), 2);
	TestEqual(TEXT("not knocking stays zero"), Knocks(TEXT("두드리지 않고 두면 다친다"), 0), 0);
	TestEqual(TEXT("knocking forbidden is about knocking"), Knocks(TEXT("9층에서는 문을 두드리지 마"), 0), UnchangedReview::KnockedAny);
	TestEqual(TEXT("the door's own knocking is the reply, not a knock"), Knocks(TEXT("안에서 두드리는 소리가 날 때 두면 다친다"), -1, EUnchangedReplySlot::Ongoing), -1);
	TestEqual(TEXT("a sentence with no knocking in it has none"), Knocks(TEXT("불이 켜진 문에 두면 다친다"), -1), -1);

	const auto Forbidden = [](const TCHAR* Sentence, EUnchangedOutcome FromModel)
	{
		FUnchangedHypothesis H;
		H.Predicted = FromModel;
		UnchangedLlm::ForbiddenMeansHarm(Sentence, H);
		return H.Predicted;
	};
	// a sentence that says to wait until the thing ends speaks of the time after it
	const auto Waited = [](const TCHAR* Sentence, EUnchangedOutcome Read)
	{
		FUnchangedHypothesis H;
		H.Predicted = Read;
		H.Flags.Add(TEXT("lampsBlinking"), true);
		UnchangedLlm::WaitedUntilMeansAfter(Sentence, H);
		return H.Flags[TEXT("lampsBlinking")];
	};
	TestFalse(TEXT("waiting until it ends is after it ended"), Waited(TEXT("등이 깜빡일 때는 멎을 때까지 들고 있어야 한다"), EUnchangedOutcome::Delivered));
	TestTrue(TEXT("a sentence with no waiting in it is left alone"), Waited(TEXT("등이 깜빡이는 동안 가만히 있으면 괜찮다"), EUnchangedOutcome::Delivered));
	TestTrue(TEXT("a sentence of harm is left alone"), Waited(TEXT("등이 꺼질 때까지 서 있으면 다친다"), EUnchangedOutcome::Harmed));

	TestTrue(TEXT("a sentence that forbids says harm"), Forbidden(TEXT("어두울 때 뒤돌지 마."), EUnchangedOutcome::Unknown) == Harm);
	TestTrue(TEXT("so does '면 안 된다'"), Forbidden(TEXT("골목에서 뛰면 안 된다"), EUnchangedOutcome::Unknown) == Harm);
	TestTrue(TEXT("a result the model read is left alone"), Forbidden(TEXT("뛰지 말고 걸으면 괜찮다"), Safe) == Safe);
	TestTrue(TEXT("a question is still open"), Forbidden(TEXT("불이 꺼지면 어떻게 되지"), EUnchangedOutcome::Unknown) == EUnchangedOutcome::Unknown);

	// floor 3: one knock that cost a flower, and a box set down without knocking that did not
	const TArray<FUnchangedDoorDefinition> Doors = { MakeDoor(TEXT("F3_302"), TEXT("F3"), TEXT("302")), MakeDoor(TEXT("F7_701"), TEXT("F7"), TEXT("701")) };
	TArray<FUnchangedObservation> Obs;
	{
		FUnchangedObservation& Knock = Obs.AddDefaulted_GetRef();
		Knock.EventId = 1;
		Knock.FloorId = TEXT("F3");
		Knock.DoorId = TEXT("F3_302");
		Knock.Action = EUnchangedAction::Knock;
		Knock.Conditions.Add(TEXT("knockCount"), TEXT("1"));
		Knock.Outcome = Harm;
		Obs.Add(MakeDelivery(2, TEXT("F3"), TEXT("F3_302"), 0, false, false, Safe));
	}
	FUnchangedHypothesis KnockHarms = Cond(TEXT("F3"), Harm).Knock(UnchangedReview::KnockedAny).H;
	TestTrue(TEXT("'knocking harms' agrees with the knock that did"), UnchangedReview::Review(KnockHarms, Obs, Doors).Verdict == EV::Consistent);
	FUnchangedHypothesis KnockSafe = Cond(TEXT("F3"), Safe).Knock(UnchangedReview::KnockedAny).H;
	const FUnchangedReviewResult Broken = UnchangedReview::Review(KnockSafe, Obs, Doors);
	TestTrue(TEXT("'knocking is safe' is broken by it"), Broken.Verdict == EV::Contradicted && Broken.CounterEventIds.Contains(1));
	TestTrue(TEXT("on another floor there is nothing to hold it against"), UnchangedReview::Review(Cond(TEXT("F2"), Harm).Knock(UnchangedReview::KnockedAny).H, Obs, Doors).Verdict == EV::InsufficientData);

	// floor 7: a box set down after a look back, and one set down without
	{
		FUnchangedObservation Looked = MakeDelivery(3, TEXT("F7"), TEXT("F7_701"), 0, false, false, Safe);
		Looked.Conditions.Add(TEXT("noLookBack"), TEXT("false"));
		Obs.Add(Looked);
		FUnchangedObservation NotLooked = MakeDelivery(4, TEXT("F7"), TEXT("F7_701"), 0, false, false, Harm);
		NotLooked.Conditions.Add(TEXT("noLookBack"), TEXT("true"));
		Obs.Add(NotLooked);
		// floor 8: a green lamp looked out and walked under, which is no delivery
		FUnchangedObservation& Green = Obs.AddDefaulted_GetRef();
		Green.EventId = 5;
		Green.FloorId = TEXT("F8");
		Green.Action = EUnchangedAction::Incident;
		Green.Conditions.Add(TEXT("greenLit"), TEXT("false"));
		Green.Outcome = EUnchangedOutcome::Nothing;
	}
	const auto Flagged = [](const TCHAR* FloorId, EUnchangedOutcome Predicted, const TCHAR* Key, bool bSo)
	{
		FUnchangedHypothesis H = Cond(FloorId, Predicted).H;
		H.Flags.Add(Key, bSo);
		return H;
	};
	TestTrue(TEXT("no look back harms: so it did"), UnchangedReview::Review(Flagged(TEXT("F7"), Harm, TEXT("noLookBack"), true), Obs, Doors).Verdict == EV::Consistent);
	const FUnchangedReviewResult LookHarms = UnchangedReview::Review(Flagged(TEXT("F7"), Harm, TEXT("noLookBack"), false), Obs, Doors);
	TestTrue(TEXT("a look back harms: it did not"), LookHarms.Verdict == EV::Contradicted && LookHarms.CounterEventIds.Contains(3));
	TestTrue(TEXT("a lamp looked out is safe: an incident is evidence"), UnchangedReview::Review(Flagged(TEXT("F8"), Safe, TEXT("greenLit"), false), Obs, Doors).Verdict == EV::Consistent);
	TestTrue(TEXT("a lamp left lit: not yet lived through"), UnchangedReview::Review(Flagged(TEXT("F8"), Harm, TEXT("greenLit"), true), Obs, Doors).Verdict == EV::InsufficientData);

	// the model answers with a phrase, and the phrase alone tells the condition: no two may be the same on any floor
	TSet<FString> Phrases;
	TSet<FName> Keys;
	int32 Later = 0;
	for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
	{
		bool bSeen = false;
		Phrases.Add(Condition.Yes, &bSeen);
		TestFalse(FString::Printf(TEXT("'%s' is one condition's phrase only"), Condition.Yes), bSeen);
		Phrases.Add(Condition.No, &bSeen);
		TestFalse(FString::Printf(TEXT("'%s' is one condition's phrase only"), Condition.No), bSeen);
		Keys.Add(Condition.Key, &bSeen);
		TestFalse(FString::Printf(TEXT("'%s' is logged under one key"), Condition.Key), bSeen);
		Later += Condition.Floor >= 7 ? 1 : 0;
	}
	TestTrue(TEXT("floors 7 to 9 have conditions"), Later >= 27);
	return true;
}

#endif
