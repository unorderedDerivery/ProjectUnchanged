// ProjectUnchanged - delivery flow tests. Run: Automation RunTests ProjectUnchanged

#include "Misc/AutomationTest.h"
#include "UnchangedDeliverySubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** Game world that owns a delivery subsystem for the duration of a test. It never ticks, so door states are set by hand. */
	struct FTestWorld
	{
		UWorld* World = nullptr;

		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("UnchangedTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
		}

		~FTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		UUnchangedDeliverySubsystem* Delivery() const { return World->GetSubsystem<UUnchangedDeliverySubsystem>(); }
	};

	const FString P1 = TEXT("P1");
	const FName Door201 = TEXT("F2_201");
	const FName Door202 = TEXT("F2_202");
	const FName Door203 = TEXT("F2_203");
	const FName Door204 = TEXT("F2_204");

	void KnockTimes(UUnchangedDeliverySubsystem* D, FName Door, int32 Times)
	{
		for (int32 i = 0; i < Times; ++i)
		{
			D->KnockDoor(P1, Door);
		}
	}

	void DeliverCorrectly(UUnchangedDeliverySubsystem* D, FName Door)
	{
		KnockTimes(D, Door, 2);
		D->EndReply(Door);
		D->DeliverToDoor(P1, Door);
	}

	void FinishDay1(UUnchangedDeliverySubsystem* D)
	{
		D->PickupCargo(P1);
		DeliverCorrectly(D, Door203);
		DeliverCorrectly(D, Door201);
		D->TryExit(P1);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedFullFlowTest, "ProjectUnchanged.Delivery.FullFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedFullFlowTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	TestEqual(TEXT("starts with five flowers"), D->GetFlowers(), 5);
	TestEqual(TEXT("company manual is in the tablet at start"), D->GetCapturedEvidence().Num(), 1);
	TestEqual(TEXT("starts in day 1"), D->GetCurrentDay(), 1);

	// can't deliver without cargo
	KnockTimes(D, Door203, 2);
	D->DeliverToDoor(P1, Door203);
	TestEqual(TEXT("no cargo: no harm"), D->GetFlowers(), 5);

	D->PickupCargo(P1);
	TestEqual(TEXT("only day 1 cargo is handed out"), D->CountCarried(P1), 2);

	D->PickupCargo(P1);
	TestEqual(TEXT("duplicate pickup is a no-op"), D->CountCarried(P1), 2);

	// reading alone never saves; only a photo does
	D->ReadNotice(P1, D->ResolveBoard(TEXT("F2_BOARD")));
	TestFalse(TEXT("reading does not save"), D->IsRecordCaptured(TEXT("EV-2-01")));
	D->CaptureRecord(P1, D->ResolveBoard(TEXT("F2_BOARD")));
	D->CaptureRecord(P1, D->ResolveBoard(TEXT("F2_BOARD")));
	TestEqual(TEXT("each shutter counts as a photo"), D->GetPhotoCount(), 2);
	TestTrue(TEXT("first posting captured"), D->IsRecordCaptured(TEXT("EV-2-01")));
	TestFalse(TEXT("revision not posted yet"), D->IsRecordCaptured(TEXT("EV-2-02")));
	TestEqual(TEXT("notice captured once"), D->GetCapturedEvidence().Num(), 2);

	// violation: no knock
	D->DeliverToDoor(P1, Door203);
	TestEqual(TEXT("violation costs a flower"), D->GetFlowers(), 4);
	TestTrue(TEXT("cargo still carried after violation"), D->IsCarryingFor(P1, Door203));

	DeliverCorrectly(D, Door203);
	DeliverCorrectly(D, Door201);

	// the day only ends at the front door; no second pickup on the same day
	TestTrue(TEXT("day 1 work done"), D->GetStage() == EUnchangedStage::DayDone);
	TestEqual(TEXT("still day 1 until leaving"), D->GetCurrentDay(), 1);
	TestFalse(TEXT("no more cargo today"), D->HasPendingCargo());
	TestEqual(TEXT("board unchanged until the next day"), D->ResolveBoard(TEXT("F2_BOARD")), FName(TEXT("EV-2-01")));
	TestTrue(TEXT("no book yet"), D->GetBookState() == EUnchangedBookState::Absent);

	D->TryExit(P1);
	TestEqual(TEXT("leaving starts day 2"), D->GetCurrentDay(), 2);
	TestTrue(TEXT("working again"), D->GetStage() == EUnchangedStage::Working);
	TestEqual(TEXT("flowers carry over"), D->GetFlowers(), 4);

	D->TryExit(P1);
	TestTrue(TEXT("cannot exit with work left"), D->GetStage() == EUnchangedStage::Working);
	TestEqual(TEXT("leaving early does not skip a day"), D->GetCurrentDay(), 2);

	// board now shows the revision with the added rule
	TestEqual(TEXT("board now shows the revision"), D->ResolveBoard(TEXT("F2_BOARD")), FName(TEXT("EV-2-02")));
	D->CaptureRecord(P1, D->ResolveBoard(TEXT("F2_BOARD")));
	TestTrue(TEXT("revised posting captured"), D->IsRecordCaptured(TEXT("EV-2-02")));
	TestTrue(TEXT("old posting kept as it was captured"), D->IsRecordCaptured(TEXT("EV-2-01")));

	D->PickupCargo(P1);
	TestEqual(TEXT("day 2 cargo handed out"), D->CountCarried(P1), 2);

	DeliverCorrectly(D, Door202);
	DeliverCorrectly(D, Door204);
	TestTrue(TEXT("deliveries alone don't finish day 2"), D->GetStage() == EUnchangedStage::Working);

	int32 Found = 0, Total = 0;
	D->GetRecoveryProgress(Found, Total);
	TestEqual(TEXT("two explorer records to recover"), Total, 2);
	TestEqual(TEXT("none recovered yet"), Found, 0);

	D->ReadNotice(P1, TEXT("EV-2-N1"));
	D->ReadNotice(P1, TEXT("EV-2-N2"));
	D->GetRecoveryProgress(Found, Total);
	TestEqual(TEXT("reading notes does not recover them"), Found, 0);

	D->CaptureRecord(P1, TEXT("EV-2-N1"));
	TestTrue(TEXT("still one record missing"), D->GetBookState() == EUnchangedBookState::Absent);
	D->CaptureRecord(P1, TEXT("EV-2-N2"));

	TestTrue(TEXT("all work done"), D->GetStage() == EUnchangedStage::AllDelivered);
	TestTrue(TEXT("book appears after the last day"), D->GetBookState() == EUnchangedBookState::Placed);

	D->TryExit(P1);
	TestTrue(TEXT("cannot exit without the book"), D->GetStage() == EUnchangedStage::AllDelivered);

	D->CollectBook(P1);
	D->TryExit(P1);
	TestTrue(TEXT("exit after collecting the book"), D->GetStage() == EUnchangedStage::Exited);
	TestEqual(TEXT("flowers kept"), D->GetFlowers(), 4);

	for (const FUnchangedObservation& O : D->GetObservations())
	{
		if (O.Action == EUnchangedAction::Deliver)
		{
			TestTrue(TEXT("deliver observation has knockCount"), O.Conditions.Contains(TEXT("knockCount")));
			TestEqual(TEXT("unobserved partner state stays unknown"), O.Conditions.FindRef(TEXT("watchedByPartner")), FString(TEXT("unknown")));
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedDay2RulesTest, "ProjectUnchanged.Delivery.Day2Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedDay2RulesTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	// day 1: 204 never answers
	D->KnockDoor(P1, Door204);
	D->KnockDoor(P1, Door204);
	TestFalse(TEXT("no reply in day 1"), D->IsReplyActive(Door204));
	D->LeaveFloor(P1, TEXT("F2"));

	FinishDay1(D);
	D->PickupCargo(P1);

	// light rule (added to the rulebook)
	D->SetDoorLit(Door202, true);
	KnockTimes(D, Door202, 2);
	D->DeliverToDoor(P1, Door202);
	TestEqual(TEXT("placing while lit is harmed"), D->GetFlowers(), 4);
	TestTrue(TEXT("cargo kept"), D->IsCarryingFor(P1, Door202));

	KnockTimes(D, Door202, 2);
	D->SetDoorLit(Door202, false);
	D->DeliverToDoor(P1, Door202);
	TestFalse(TEXT("waiting for dark works"), D->IsCarryingFor(P1, Door202));
	TestEqual(TEXT("no extra harm"), D->GetFlowers(), 4);

	// reply rule (only in explorer notes)
	KnockTimes(D, Door204, 2);
	TestTrue(TEXT("204 answers in day 2"), D->IsReplyActive(Door204));
	D->DeliverToDoor(P1, Door204);
	TestEqual(TEXT("placing during the reply is harmed"), D->GetFlowers(), 3);

	KnockTimes(D, Door204, 2);
	D->EndReply(Door204);
	D->DeliverToDoor(P1, Door204);
	TestFalse(TEXT("waiting for the reply to end works"), D->IsCarryingFor(P1, Door204));

	// observation keeps what the player perceived
	const FUnchangedObservation* Harmed = D->GetObservations().FindByPredicate([](const FUnchangedObservation& O)
	{
		return O.Action == EUnchangedAction::Deliver && O.DoorId == Door204 && O.Outcome == EUnchangedOutcome::Harmed;
	});
	if (TestNotNull(TEXT("harmed delivery logged"), Harmed))
	{
		TestEqual(TEXT("reply was heard"), Harmed->Conditions.FindRef(TEXT("replyHeard")), FString(TEXT("true")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedEvidenceTableTest, "ProjectUnchanged.Content.EvidenceTable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedEvidenceTableTest::RunTest(const FString& Parameters)
{
	const FUnchangedContent Content = UnchangedDemoContent::Make();
	TestTrue(TEXT("document records come from the table"), Content.Evidence.Num() >= 5);

	auto Has = [&](FName Id) { return Content.Evidence.ContainsByPredicate([&](const FUnchangedEvidence& E) { return E.EvidenceId == Id; }); };
	for (const FName Id : Content.StartingEvidenceIds)
	{
		TestTrue(FString::Printf(TEXT("starting record %s exists"), *Id.ToString()), Has(Id));
	}
	for (const FUnchangedBoardPosting& P : Content.BoardPostings)
	{
		TestTrue(FString::Printf(TEXT("posted record %s exists"), *P.EvidenceId.ToString()), Has(P.EvidenceId));
	}
	for (const FUnchangedRecoveryTask& T : Content.RecoveryTasks)
	{
		for (const FName Id : T.EvidenceIds)
		{
			TestTrue(FString::Printf(TEXT("recovery record %s exists"), *Id.ToString()), Has(Id));
		}
	}

	// raw text keeps its line breaks through the table
	const FUnchangedEvidence* Note = Content.Evidence.FindByPredicate([](const FUnchangedEvidence& E) { return E.EvidenceId == TEXT("EV-2-N1"); });
	if (TestNotNull(TEXT("explorer note loaded"), Note))
	{
		TestTrue(TEXT("line breaks kept"), Note->RawText.Contains(TEXT("\n대답이 그칠 때까지")));
		TestEqual(TEXT("floor kept"), Note->AppliesToFloor, FName(TEXT("F2")));
		TestTrue(TEXT("medium kept"), Note->Medium == EUnchangedEvidenceMedium::HandNote);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedReplyEndedLogTest, "ProjectUnchanged.Delivery.ReplyEndedLog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedReplyEndedLogTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	// copy, so later deliveries can't invalidate it
	auto LastDelivery = [D]() -> FUnchangedObservation
	{
		const int32 Index = D->GetObservations().FindLastByPredicate([](const FUnchangedObservation& O) { return O.Action == EUnchangedAction::Deliver; });
		return Index == INDEX_NONE ? FUnchangedObservation() : D->GetObservations()[Index];
	};

	FinishDay1(D);
	for (const FUnchangedObservation& O : D->GetObservations())
	{
		if (O.Action == EUnchangedAction::Deliver)
		{
			TestEqual(TEXT("doors that never answer log no ended reply"), O.Conditions.FindRef(TEXT("replyEnded")), FString(TEXT("false")));
		}
	}
	D->PickupCargo(P1);

	// the reply stopped, but leaving the floor ends that knock sequence
	KnockTimes(D, Door204, 2);
	D->EndReply(Door204);
	D->LeaveFloor(P1, TEXT("F2"));
	D->DeliverToDoor(P1, Door204);
	TestEqual(TEXT("ended reply is forgotten after leaving the floor"), LastDelivery().Conditions.FindRef(TEXT("replyEnded")), FString(TEXT("false")));

	// placed while the reply was still going
	KnockTimes(D, Door204, 2);
	D->DeliverToDoor(P1, Door204);
	TestEqual(TEXT("during reply: heard"), LastDelivery().Conditions.FindRef(TEXT("replyHeard")), FString(TEXT("true")));
	TestEqual(TEXT("during reply: not ended"), LastDelivery().Conditions.FindRef(TEXT("replyEnded")), FString(TEXT("false")));

	// that reply is still going; it stops during the next knock sequence and the player waits for it
	KnockTimes(D, Door204, 2);
	D->EndReply(Door204);
	D->DeliverToDoor(P1, Door204);
	const FUnchangedObservation Waited = LastDelivery();
	TestTrue(TEXT("waiting for the reply to end delivers"), Waited.Outcome == EUnchangedOutcome::Delivered);
	TestEqual(TEXT("after reply: not heard"), Waited.Conditions.FindRef(TEXT("replyHeard")), FString(TEXT("false")));
	TestEqual(TEXT("after reply: ended"), Waited.Conditions.FindRef(TEXT("replyEnded")), FString(TEXT("true")));
	TestEqual(TEXT("two harms, no more"), D->GetFlowers(), 3);

	// the review now tells "waited for the reply" apart from "no reply at all"
	FUnchangedHypothesis AfterReply;
	AfterReply.FloorId = TEXT("F2");
	AfterReply.Claim = EUnchangedClaim::ConditionLeadsTo;
	AfterReply.RoomLabels = { TEXT("204") };
	AfterReply.Reply = EUnchangedReplySlot::Ended;
	AfterReply.Predicted = EUnchangedOutcome::Delivered;
	const FUnchangedReviewResult Res = D->ReviewHypothesis(P1, AfterReply);
	TestTrue(TEXT("'safe after the reply ends' is supported"), Res.Verdict == EUnchangedReviewVerdict::Consistent && Res.SupportEventIds.Contains(Waited.EventId));

	FUnchangedHypothesis NoReply = AfterReply;
	NoReply.RoomLabels.Reset();
	NoReply.Reply = EUnchangedReplySlot::None;
	TestFalse(TEXT("waiting for the reply is not counted as 'no reply'"), D->ReviewHypothesis(P1, NoReply).SupportEventIds.Contains(Waited.EventId));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedDayChangeTest, "ProjectUnchanged.Delivery.DayChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedDayChangeTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	int32 DaysStarted = 0;
	D->OnDayStarted.AddLambda([&](const FString&, int32 NewDay) { DaysStarted = NewDay; });

	D->PickupCargo(P1);
	DeliverCorrectly(D, Door203);
	DeliverCorrectly(D, Door201);
	D->CaptureRecord(P1, TEXT("EV-2-01"));

	FUnchangedHypothesis Knock;
	Knock.FloorId = TEXT("F2");
	Knock.Claim = EUnchangedClaim::ConditionLeadsTo;
	Knock.KnockCount = 2;
	Knock.Predicted = EUnchangedOutcome::Delivered;
	D->WriteHypothesis(P1, Knock);

	TestTrue(TEXT("cargo left at 203 today"), D->IsCargoAtDoor(Door203));

	// a knock left hanging on day 1
	D->KnockDoor(P1, Door204);
	TestEqual(TEXT("no day started before leaving"), DaysStarted, 0);

	D->TryExit(P1);
	TestEqual(TEXT("day start is announced"), DaysStarted, 2);
	TestFalse(TEXT("yesterday's cargo is gone"), D->IsCargoAtDoor(Door203));
	TestTrue(TEXT("photos kept"), D->IsRecordCaptured(TEXT("EV-2-01")));
	TestEqual(TEXT("notebook kept"), D->GetNotebook(P1).Num(), 1);

	const bool bEndDayLogged = D->GetObservations().ContainsByPredicate([](const FUnchangedObservation& O) { return O.Action == EUnchangedAction::EndDay; });
	TestTrue(TEXT("leaving is logged"), bEndDayLogged);

	// the day-1 knock does not count toward today's two
	D->PickupCargo(P1);
	D->KnockDoor(P1, Door204);
	TestFalse(TEXT("yesterday's knock is forgotten"), D->IsReplyActive(Door204));
	D->KnockDoor(P1, Door204);
	TestTrue(TEXT("two knocks today get the reply"), D->IsReplyActive(Door204));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedNotebookStrikeTest, "ProjectUnchanged.Notebook.Strike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedNotebookStrikeTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	FUnchangedHypothesis H;
	H.FloorId = TEXT("F2");
	H.Claim = EUnchangedClaim::ConditionLeadsTo;
	H.KnockCount = 1;
	H.Predicted = EUnchangedOutcome::Delivered;
	D->WriteHypothesis(P1, H);
	D->WriteHypothesis(P1, H);

	TestFalse(TEXT("the game never strikes on its own"), D->GetNotebook(P1)[0].bStruckOut);

	D->SetNotebookStruck(P1, 1, true);
	D->SetNotebookStruck(P1, 1, true);
	TestTrue(TEXT("struck"), D->GetNotebook(P1)[0].bStruckOut);
	TestEqual(TEXT("striking twice is one edit"), D->GetNotebook(P1)[0].StrikeEdits, 1);
	TestFalse(TEXT("other entry untouched"), D->GetNotebook(P1)[1].bStruckOut);

	D->SetNotebookStruck(P1, 1, false);
	TestFalse(TEXT("line taken back"), D->GetNotebook(P1)[0].bStruckOut);
	TestEqual(TEXT("the erasure is remembered"), D->GetNotebook(P1)[0].StrikeEdits, 2);
	TestEqual(TEXT("nothing is ever removed"), D->GetNotebook(P1).Num(), 2);

	D->SetNotebookStruck(TEXT("P2"), 2, true);
	TestFalse(TEXT("another player can't strike my page"), D->GetNotebook(P1)[1].bStruckOut);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedKnockResetTest, "ProjectUnchanged.Delivery.KnockResetOnFloorChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedKnockResetTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	D->PickupCargo(P1);

	// knock twice, ride down and back up, knock twice again: still exactly two
	KnockTimes(D, Door203, 2);
	D->LeaveFloor(P1, TEXT("F2"));
	KnockTimes(D, Door203, 2);
	D->DeliverToDoor(P1, Door203);
	TestFalse(TEXT("knocks before leaving the floor are forgotten"), D->IsCarryingFor(P1, Door203));
	TestEqual(TEXT("no harm"), D->GetFlowers(), 5);

	// leaving a different floor keeps the knocks
	KnockTimes(D, Door201, 1);
	D->LeaveFloor(P1, TEXT("F1"));
	KnockTimes(D, Door201, 1);
	D->DeliverToDoor(P1, Door201);
	TestFalse(TEXT("other floor does not reset"), D->IsCarryingFor(P1, Door201));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedFlowerLossTest, "ProjectUnchanged.Delivery.FlowerLoss",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedFlowerLossTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	D->PickupCargo(P1);
	for (int32 i = 0; i < 5; ++i)
	{
		D->DeliverToDoor(P1, Door203);
	}

	TestEqual(TEXT("no flowers left"), D->GetFlowers(), 0);
	TestTrue(TEXT("stage failed"), D->GetStage() == EUnchangedStage::Failed);

	// no further actions once failed
	KnockTimes(D, Door203, 2);
	D->DeliverToDoor(P1, Door203);
	TestTrue(TEXT("cargo not delivered after failure"), D->IsCarryingFor(P1, Door203));
	return true;
}

#endif
