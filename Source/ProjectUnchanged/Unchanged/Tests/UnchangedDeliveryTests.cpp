// ProjectUnchanged - delivery flow tests. Run: Automation RunTests ProjectUnchanged

#include "Misc/AutomationTest.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedFloorRules.h"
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
			// company paperwork has its own test; the rule tests go straight to the doors
			if (UUnchangedDeliverySubsystem* D = Delivery())
			{
				D->SetProcedureChecks(false);
			}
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
	const FName Door205 = TEXT("F2_205");
	const FName Door206 = TEXT("F2_206");
	const FName Door207 = TEXT("F2_207");
	const FName Door208 = TEXT("F2_208");
	const FName Door209 = TEXT("F2_209");
	const FName Door301 = TEXT("F3_301");
	const FName Door302 = TEXT("F3_302");
	const FName Door303 = TEXT("F3_303");
	const FName Door304 = TEXT("F3_304");
	const FName Door305 = TEXT("F3_305");
	const FName Door306 = TEXT("F3_306");
	const FName Door307 = TEXT("F3_307");
	const FName Door308 = TEXT("F3_308");
	const FName Door309 = TEXT("F3_309");
	const FName Door401 = TEXT("F4_401");
	const FName Door402 = TEXT("F4_402");
	const FName Door403 = TEXT("F4_403");
	const FName Door404 = TEXT("F4_404");
	const FName Door405 = TEXT("F4_405");
	const FName Door406 = TEXT("F4_406");
	const FName Door407 = TEXT("F4_407");
	const FName Door408 = TEXT("F4_408");
	const FName Door409 = TEXT("F4_409");
	const FName DoorOffPlan = TEXT("F4_X");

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
		// two knocks light up a door that lights; the world never ticks here, so waiting for it to go out is done by hand
		D->SetDoorLit(Door, false);
		D->DeliverToDoor(P1, Door);
	}

	void FinishDay1(UUnchangedDeliverySubsystem* D)
	{
		D->PickupCargo(P1);
		DeliverCorrectly(D, Door203);
		DeliverCorrectly(D, Door201);
		DeliverCorrectly(D, Door205);
		DeliverCorrectly(D, Door206);
		D->TryExit(P1);
	}

	void FinishDay2(UUnchangedDeliverySubsystem* D)
	{
		D->PickupCargo(P1);
		DeliverCorrectly(D, Door202);
		DeliverCorrectly(D, Door204);
		DeliverCorrectly(D, Door207);
		DeliverCorrectly(D, Door208);
		DeliverCorrectly(D, Door209);
		D->CaptureRecord(P1, TEXT("EV-2-N1"));
		D->CaptureRecord(P1, TEXT("EV-2-N2"));
		D->TryExit(P1);
	}

	void FinishDays3And4(UUnchangedDeliverySubsystem* D)
	{
		D->PickupCargo(P1);
		for (const FName Door : { Door303, Door301, Door305, Door307 })
		{
			D->DeliverToDoor(P1, Door);
		}
		D->TryExit(P1);
		D->PickupCargo(P1);
		for (const FName Door : { Door302, Door304, Door306, Door308, Door309 })
		{
			D->DeliverToDoor(P1, Door);
		}
		D->TryExit(P1);
	}

	void FinishToDay5(UUnchangedDeliverySubsystem* D)
	{
		FinishDay1(D);
		FinishDay2(D);
		FinishDays3And4(D);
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
	// floors 2 to 6, as the clear bot walks them: the book comes after day 10
	D->SetLastDay(10);

	TestEqual(TEXT("starts with five flowers"), D->GetFlowers(), 5);
	// the company's guide only; the office's notices on the walls have to be photographed
	const int32 StartRecords = 1;
	TestEqual(TEXT("company papers are in the tablet at start"), D->GetCapturedEvidence().Num(), StartRecords);
	TestEqual(TEXT("starts in day 1"), D->GetCurrentDay(), 1);

	// can't deliver without cargo
	KnockTimes(D, Door203, 2);
	D->DeliverToDoor(P1, Door203);
	TestEqual(TEXT("no cargo: no harm"), D->GetFlowers(), 5);

	D->PickupCargo(P1);
	TestEqual(TEXT("only day 1 cargo is handed out"), D->CountCarried(P1), 4);

	D->PickupCargo(P1);
	TestEqual(TEXT("duplicate pickup is a no-op"), D->CountCarried(P1), 4);

	// reading alone never saves; only a photo does
	D->ReadNotice(P1, D->ResolveBoard(TEXT("F2_BOARD")));
	TestFalse(TEXT("reading does not save"), D->IsRecordCaptured(TEXT("EV-2-01")));
	D->CaptureRecord(P1, D->ResolveBoard(TEXT("F2_BOARD")));
	D->CaptureRecord(P1, D->ResolveBoard(TEXT("F2_BOARD")));
	TestEqual(TEXT("each shutter counts as a photo"), D->GetPhotoCount(), 2);
	TestTrue(TEXT("first posting captured"), D->IsRecordCaptured(TEXT("EV-2-01")));
	TestEqual(TEXT("notice captured once"), D->GetCapturedEvidence().Num(), StartRecords + 1);

	// violation: no knock
	D->DeliverToDoor(P1, Door203);
	TestEqual(TEXT("violation costs a flower"), D->GetFlowers(), 4);
	TestTrue(TEXT("cargo still carried after violation"), D->IsCarryingFor(P1, Door203));

	DeliverCorrectly(D, Door203);
	DeliverCorrectly(D, Door201);
	DeliverCorrectly(D, Door205);
	DeliverCorrectly(D, Door206);

	// the day only ends at the front door; no second pickup on the same day
	TestTrue(TEXT("day 1 work done"), D->GetStage() == EUnchangedStage::DayDone);
	TestEqual(TEXT("still day 1 until leaving"), D->GetCurrentDay(), 1);
	TestFalse(TEXT("no more cargo today"), D->HasPendingCargo());
	TestEqual(TEXT("board unchanged until the next day"), D->ResolveBoard(TEXT("F2_BOARD")), FName(TEXT("EV-2-01")));
	TestTrue(TEXT("no book yet"), D->GetBookState() == EUnchangedBookState::Absent);

	D->TryExit(P1);
	TestEqual(TEXT("leaving starts day 2"), D->GetCurrentDay(), 2);
	TestTrue(TEXT("working again"), D->GetStage() == EUnchangedStage::Working);
	TestEqual(TEXT("a new day brings every flower back"), D->GetFlowers(), UUnchangedDeliverySubsystem::MaxFlowers);

	D->TryExit(P1);
	TestTrue(TEXT("cannot exit with work left"), D->GetStage() == EUnchangedStage::Working);
	TestEqual(TEXT("leaving early does not skip a day"), D->GetCurrentDay(), 2);

	// floor 2's board is the same on its second day: nothing touches a board before floor 3
	TestEqual(TEXT("the board has not changed"), D->ResolveBoard(TEXT("F2_BOARD")), FName(TEXT("EV-2-01")));
	D->CaptureRecord(P1, D->ResolveBoard(TEXT("F2_BOARD")));
	TestTrue(TEXT("the posting stays captured"), D->IsRecordCaptured(TEXT("EV-2-01")));

	D->PickupCargo(P1);
	TestEqual(TEXT("day 2 cargo handed out"), D->CountCarried(P1), 5);

	DeliverCorrectly(D, Door202);
	DeliverCorrectly(D, Door204);
	DeliverCorrectly(D, Door207);
	DeliverCorrectly(D, Door208);
	DeliverCorrectly(D, Door209);
	TestTrue(TEXT("deliveries finish day 2 even with records left"), D->GetStage() == EUnchangedStage::DayDone);

	int32 Found = 0, Total = 0;
	D->GetRecoveryProgress(Found, Total);
	TestEqual(TEXT("three explorer records to recover"), Total, 3);
	TestEqual(TEXT("none recovered yet"), Found, 0);

	D->ReadNotice(P1, TEXT("EV-2-N1"));
	D->ReadNotice(P1, TEXT("EV-2-N2"));
	D->GetRecoveryProgress(Found, Total);
	TestEqual(TEXT("reading notes does not recover them"), Found, 0);

	D->CaptureRecord(P1, TEXT("EV-2-N1"));
	TestTrue(TEXT("still one record missing"), D->GetBookState() == EUnchangedBookState::Absent);
	D->CaptureRecord(P1, TEXT("EV-2-N2"));

	TestTrue(TEXT("day 2 work done"), D->GetStage() == EUnchangedStage::DayDone);
	TestTrue(TEXT("no book before the last day"), D->GetBookState() == EUnchangedBookState::Absent);
	D->TryExit(P1);

	TestEqual(TEXT("day 3 goes to floor 3"), D->GetTodayFloorNumber(), 3);
	TestEqual(TEXT("floor 3 starts with the real rules"), D->ResolveBoard(TEXT("F3_BOARD")), FName(TEXT("EV-3-01")));
	D->PickupCargo(P1);
	D->DeliverToDoor(P1, Door303);
	D->DeliverToDoor(P1, Door301);
	D->DeliverToDoor(P1, Door305);
	D->DeliverToDoor(P1, Door307);
	TestTrue(TEXT("floor 3 takes cargo without a knock"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);

	TestEqual(TEXT("day 4 shows the damaged board"), D->ResolveBoard(TEXT("F3_BOARD")), FName(TEXT("EV-3-02")));
	D->PickupCargo(P1);
	D->DeliverToDoor(P1, Door302);
	D->DeliverToDoor(P1, Door304);
	D->DeliverToDoor(P1, Door306);
	D->DeliverToDoor(P1, Door308);
	D->DeliverToDoor(P1, Door309);
	TestTrue(TEXT("day 4 work done"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);

	TestEqual(TEXT("day 5 goes to floor 4"), D->GetTodayFloorNumber(), 4);
	D->PickupCargo(P1);

	// 401 stands one shoe short today: cargo left there harms until the other shoe is brought back
	TestTrue(TEXT("401 has one shoe on day 5"), D->IsOneShoe(Door401));
	TestTrue(TEXT("its other shoe lies on the floor"), D->IsStrayShoeOut(Door401));
	const int32 FlowersBeforeShoe = D->GetFlowers();
	D->DeliverToDoor(P1, Door401);
	TestEqual(TEXT("one shoe costs a flower"), D->GetFlowers(), FlowersBeforeShoe - 1);
	TestTrue(TEXT("and the cargo stays in hand"), D->IsCarryingFor(P1, Door401));
	TestFalse(TEXT("no shoe to set down yet"), D->ReturnShoe(P1, Door401));
	D->TakeStrayShoe(P1, Door401);
	TestFalse(TEXT("a carried shoe is not on the floor"), D->IsStrayShoeOut(Door401));
	TestFalse(TEXT("it belongs to one door only"), D->ReturnShoe(P1, Door403));
	TestTrue(TEXT("set down beside the other"), D->ReturnShoe(P1, Door401));
	TestFalse(TEXT("401 has its pair again"), D->IsOneShoe(Door401));
	for (const FName Door : { Door401, Door403, Door405, Door406, Door408 })
	{
		D->DeliverToDoor(P1, Door);
	}
	TestTrue(TEXT("day 5 work done"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);

	D->PickupCargo(P1);
	// day 6 hands out a box whose label has no room number; it goes back to the counter, once floor 4 has been seen
	TestFalse(TEXT("the counter does not single it out at once"), D->HasErasedCargo(P1));
	D->NoteMovement(P1, 4, 0.0f);
	D->NoteMovement(P1, 1, 0.0f);
	TestTrue(TEXT("a box with no number came with the rest"), D->HasErasedCargo(P1));
	D->ReturnCargo(P1);
	TestTrue(TEXT("402 has one shoe on day 6"), D->IsOneShoe(Door402));
	TestFalse(TEXT("401's pair is whole on day 6"), D->IsOneShoe(Door401));
	D->TakeStrayShoe(P1, Door402);
	D->ReturnShoe(P1, Door402);
	for (const FName Door : { Door402, Door404, Door407, Door409, Door401 })
	{
		D->DeliverToDoor(P1, Door);
	}
	TestTrue(TEXT("day 6 work done"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);

	// floor 5: with the water low and still, every sill takes its cargo
	TestEqual(TEXT("day 7 goes to floor 5"), D->GetTodayFloorNumber(), 5);
	D->PickupCargo(P1);
	D->ClearSillBoxes(TEXT("F5"));
	// the water shows a box on 501's sill: its cargo goes back to the counter
	TestFalse(TEXT("501's cargo is not taken back before floor 5 is seen"), D->HasErasedCargo(P1));
	// the box is only known on floor 5: up there once, then back down to the counter
	D->NoteMovement(P1, 5, 0.0f);
	D->NoteMovement(P1, 1, 0.0f);
	D->ReturnCargo(P1);
	for (const TCHAR* Door : { TEXT("F5_502"), TEXT("F5_503"), TEXT("F5_505"), TEXT("F5_509") })
	{
		D->DeliverToDoor(P1, Door);
	}
	TestTrue(TEXT("day 7 work done"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);

	D->PickupCargo(P1);
	D->ClearSillBoxes(TEXT("F5"));
	// 505 and 507 have changed places today: the wall plates and the plan still say otherwise, the water does not.
	// 507's cargo goes to the door whose plate on the wall reads 505
	TestEqual(TEXT("the water under 505's plate shows 507 on day 8"), D->GetMirrorLabel(TEXT("F5_505")), FString(TEXT("507")));
	// and on 508's today
	// the box is only known on floor 5: up there once, then back down to the counter
	D->NoteMovement(P1, 5, 0.0f);
	D->NoteMovement(P1, 1, 0.0f);
	D->ReturnCargo(P1);
	TestFalse(TEXT("508's cargo handed in stands at no door"), D->IsCargoAtDoor(TEXT("F5_508")));
	for (const TCHAR* Door : { TEXT("F5_504"), TEXT("F5_506"), TEXT("F5_505"), TEXT("F5_502") })
	{
		D->DeliverToDoor(P1, Door);
	}
	TestTrue(TEXT("day 8 work done"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);

	// floor 6: every shelf takes its cargo; the box with its label on the side goes back to the counter
	TestEqual(TEXT("day 9 goes to floor 6"), D->GetTodayFloorNumber(), 6);
	D->PickupCargo(P1);
	TestFalse(TEXT("no flower on 604's shelf on day 9"), D->HasShelfFlower(TEXT("F6_604")));
	for (const TCHAR* Door : { TEXT("F6_601"), TEXT("F6_603"), TEXT("F6_605"), TEXT("F6_607"), TEXT("F6_609") })
	{
		D->DeliverToDoor(P1, Door);
	}
	TestTrue(TEXT("day 9 work done"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);

	D->PickupCargo(P1);
	D->NoteMovement(P1, 6, 0.0f);
	D->NoteMovement(P1, 1, 0.0f);
	D->ReturnCargo(P1);
	// day 10: a flower lies on 604's shelf. The cargo goes beside it and the flower is left where it lies
	TestTrue(TEXT("a flower lies on 604's shelf on day 10"), D->HasShelfFlower(TEXT("F6_604")));
	for (const TCHAR* Door : { TEXT("F6_602"), TEXT("F6_604"), TEXT("F6_606"), TEXT("F6_608") })
	{
		D->DeliverToDoor(P1, Door);
	}
	TestTrue(TEXT("setting cargo down beside it does not take it"), D->HasShelfFlower(TEXT("F6_604")));

	TestTrue(TEXT("all work done"), D->GetStage() == EUnchangedStage::AllDelivered);
	TestTrue(TEXT("book appears after the last day"), D->GetBookState() == EUnchangedBookState::Placed);

	D->TryExit(P1);
	TestTrue(TEXT("cannot exit without the book"), D->GetStage() == EUnchangedStage::AllDelivered);

	D->CollectBook(P1);
	D->TryExit(P1);
	TestTrue(TEXT("exit after collecting the book"), D->GetStage() == EUnchangedStage::Exited);
	TestEqual(TEXT("no harm on the last day"), D->GetFlowers(), UUnchangedDeliverySubsystem::MaxFlowers);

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
	KnockTimes(D, Door202, 2);
	TestTrue(TEXT("two knocks light the door at once"), D->IsDoorLit(Door202));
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
		TestTrue(TEXT("line breaks kept"), Note->RawText.Contains(TEXT("\n사례 3. 응답이 그친 뒤")));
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
	DeliverCorrectly(D, Door205);
	DeliverCorrectly(D, Door206);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedFloor3Test, "ProjectUnchanged.Delivery.Floor3NoKnock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedFloor3Test::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	FinishDay1(D);
	FinishDay2(D);
	TestEqual(TEXT("day 3 reached"), D->GetCurrentDay(), 3);
	TestEqual(TEXT("no flower lost getting here"), D->GetFlowers(), 5);

	D->PickupCargo(P1);
	D->KnockDoor(P1, Door301);
	TestEqual(TEXT("the knock itself costs a flower"), D->GetFlowers(), 4);
	TestTrue(TEXT("cargo still in hand"), D->IsCarryingFor(P1, Door301));

	D->DeliverToDoor(P1, Door301);
	TestFalse(TEXT("the hit did not leave a knock behind"), D->IsCarryingFor(P1, Door301));
	TestEqual(TEXT("placing without a knock is safe"), D->GetFlowers(), 4);

	FUnchangedHypothesis Knocking;
	Knocking.FloorId = TEXT("F3");
	Knocking.Claim = EUnchangedClaim::ConditionLeadsTo;
	Knocking.KnockCount = 1;
	Knocking.Predicted = EUnchangedOutcome::Delivered;
	TestTrue(TEXT("the notebook remembers the knock"), D->ReviewHypothesis(P1, Knocking).Verdict == EUnchangedReviewVerdict::Contradicted);

	Knocking.FloorId = TEXT("F2");
	TestFalse(TEXT("floor 2 is judged on its own memories"), D->ReviewHypothesis(P1, Knocking).Verdict == EUnchangedReviewVerdict::Contradicted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedNotesFromDay2Test, "ProjectUnchanged.Delivery.NotesFromDay2",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedNotesFromDay2Test::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	const FName Note = TEXT("EV-2-N1");

	TestFalse(TEXT("no explorer note on day 1"), D->IsRecordAvailable(Note));
	TestTrue(TEXT("the posted rules are there on day 1"), D->IsRecordAvailable(TEXT("EV-2-01")));

	const int32 PhotosBefore = D->GetPhotoCount();
	D->CaptureRecord(P1, Note);
	TestFalse(TEXT("a day 1 capture saves nothing"), D->IsRecordCaptured(Note));
	TestEqual(TEXT("and uses no photo"), D->GetPhotoCount(), PhotosBefore);

	FinishDay1(D);
	TestEqual(TEXT("day 2 started"), D->GetCurrentDay(), 2);
	TestTrue(TEXT("note is there on day 2"), D->IsRecordAvailable(Note));

	D->CaptureRecord(P1, Note);
	TestTrue(TEXT("and can be captured"), D->IsRecordCaptured(Note));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedThirdKnockTest, "ProjectUnchanged.Delivery.ThirdKnock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedThirdKnockTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	const int32 Before = D->GetFlowers();
	KnockTimes(D, Door203, 2);
	TestEqual(TEXT("two knocks are what the board asks for"), D->GetFlowers(), Before);
	D->KnockDoor(P1, Door203);
	TestEqual(TEXT("the third knock costs a flower at once"), D->GetFlowers(), Before - 1);

	D->SetDoorProbing(Door208, true);
	D->KnockDoor(P1, Door208);
	TestEqual(TEXT("knocking back at a door that knocks first costs a flower"), D->GetFlowers(), Before - 2);

	D->SetDoorProbing(Door208, false);
	KnockTimes(D, Door208, 2);
	TestEqual(TEXT("once it stops, knocking is safe"), D->GetFlowers(), Before - 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedLitDoorFloor3Test, "ProjectUnchanged.Delivery.LitDoorFloor3",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedLitDoorFloor3Test::RunTest(const FString& Parameters)
{
	const FUnchangedContent Content = UnchangedDemoContent::Make();
	const FUnchangedFloorDefinition* Floor3 = Content.Floors.FindByPredicate([](const FUnchangedFloorDefinition& F) { return F.FloorNumber == 3; });
	if (!TestNotNull(TEXT("floor 3 exists"), Floor3))
	{
		return false;
	}

	FUnchangedDoorContext Dark;
	TestFalse(TEXT("a dark door takes cargo"), UnchangedRules::EvaluateDelivery(*Floor3, Dark).bViolated);

	FUnchangedDoorContext Lit;
	Lit.bDoorLit = true;
	const FUnchangedRuleVerdict Verdict = UnchangedRules::EvaluateDelivery(*Floor3, Lit);
	TestTrue(TEXT("a lit door doesn't"), Verdict.bViolated);
	TestEqual(TEXT("it is floor 3's rule"), Verdict.ViolatedRuleId, FName(TEXT("R3_NOT_WHILE_LIT")));

	// floors 3 and 4's pages are a puzzle: nothing readable may say what belongs to what. Floors 7 and 8 have one 11조
	// memo torn in two, signed, which is not this puzzle
	int32 Torn = 0;
	for (const FUnchangedEvidence& E : Content.Evidence)
	{
		if (E.Medium == EUnchangedEvidenceMedium::TornPage && (E.AppliesToFloor == FName(TEXT("F3")) || E.AppliesToFloor == FName(TEXT("F4"))))
		{
			++Torn;
			TArray<FString> Lines;
			E.RawText.ParseIntoArrayLines(Lines);
			TestTrue(TEXT("a torn page keeps no rule lines of its own"), UUnchangedDeliverySubsystem::ReadRuleLine(E, Lines, 0).IsEmpty());
			TestEqual(TEXT("a torn page has no author"), E.ClaimedAuthor, FString(TEXT("불명")));
		}
	}
	TestEqual(TEXT("seven torn pages on floor 3, five on floor 4"), Torn, 12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedFloorMapTest, "ProjectUnchanged.Content.FloorMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedFloorMapTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	const FName Map = D->ResolveBoard(TEXT("F2_MAP"));
	const FUnchangedEvidence* Record = D->FindEvidence(Map);
	if (!TestNotNull(TEXT("floor 2 has a plan on day 1"), Record))
	{
		return false;
	}
	TestTrue(TEXT("it is a map, not text"), Record->Medium == EUnchangedEvidenceMedium::FloorMap);

	D->CaptureRecord(P1, Map);
	TestTrue(TEXT("a photo keeps it in the tablet"), D->IsRecordCaptured(Map));
	TestNotEqual(TEXT("floor 3 has its own plan"), D->ResolveBoard(TEXT("F3_MAP")), Map);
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

	// a door spares the hand it has just hurt for a while
	D->SetDoorHarmCooldown(6.0f);
	D->DeliverToDoor(P1, Door203);
	D->DeliverToDoor(P1, Door203);
	TestEqual(TEXT("the same door at once costs one flower, not two"), D->GetFlowers(), 4);
	TestTrue(TEXT("cargo still in hand"), D->IsCarryingFor(P1, Door203));
	TestWorld.World->TimeSeconds += 7.0;
	D->DeliverToDoor(P1, Door203);
	TestEqual(TEXT("later it costs again"), D->GetFlowers(), 3);
	D->SetDoorHarmCooldown(0.0f);

	for (int32 i = 0; i < 3; ++i)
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedElevatorRulesTest, "ProjectUnchanged.Delivery.ElevatorRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedElevatorRulesTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	// day 1 goes to floor 2
	TestTrue(TEXT("today's floor is allowed"), D->PressElevatorButton(P1, 1, 2));
	TestTrue(TEXT("the floor the car is at is allowed"), D->PressElevatorButton(P1, 1, 1));
	TestEqual(TEXT("no harm yet"), D->GetFlowers(), 5);
	TestEqual(TEXT("one chime before the double chime days"), D->ArriveByElevator(2), 1);

	TestTrue(TEXT("buttons never harm"), D->PressElevatorButton(P1, 1, 3));
	D->PickupCargo(P1);
	TestTrue(TEXT("the lobby is always open"), D->PressElevatorButton(P1, 2, 1));
	TestEqual(TEXT("no harm from buttons"), D->GetFlowers(), 5);
	DeliverCorrectly(D, Door203);
	DeliverCorrectly(D, Door201);
	DeliverCorrectly(D, Door205);
	DeliverCorrectly(D, Door206);
	TestTrue(TEXT("day done"), D->GetStage() == EUnchangedStage::DayDone);
	TestTrue(TEXT("home is allowed once the work is done"), D->PressElevatorButton(P1, 2, 1));
	TestEqual(TEXT("no harm going home"), D->GetFlowers(), 5);
	D->TryExit(P1);
	FinishDay2(D);
	TestEqual(TEXT("day 3"), D->GetCurrentDay(), 3);

	// The revised schedule keeps the double chime for the first arrival on day 11, floor 7 only.
	TestEqual(TEXT("day 3 has no double chime"), D->ArriveByElevator(3), 1);
	TestEqual(TEXT("a later arrival on day 3 also rings once"), D->ArriveByElevator(3), 1);
	D->DebugSkipToDay(P1, 11);
	TestEqual(TEXT("day 11 reached"), D->GetCurrentDay(), 11);
	TestEqual(TEXT("the lobby rings once"), D->ArriveByElevator(1), 1);
	TestEqual(TEXT("another floor rings once"), D->ArriveByElevator(8), 1);
	TestEqual(TEXT("day 11 first arrival at floor 7 rings twice"), D->ArriveByElevator(7), 2);
	TestEqual(TEXT("remaining aboard and retrying rings once"), D->ArriveByElevator(7), 1);
	TestEqual(TEXT("later arrivals ring once"), D->ArriveByElevator(7), 1);
	D->StepOutOfElevator(P1, 7, 1);
	TestEqual(TEXT("stepping out after one chime is safe"), D->GetFlowers(), 5);
	D->StepOutOfElevator(P1, 7, 2);
	TestEqual(TEXT("stepping out after two chimes harms"), D->GetFlowers(), 4);
	D->DebugSkipToDay(P1, 12);
	TestEqual(TEXT("day 12 reached"), D->GetCurrentDay(), 12);
	TestEqual(TEXT("floor 7 rings once on day 12"), D->ArriveByElevator(7), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedProcedureTest, "ProjectUnchanged.Delivery.Procedure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedProcedureTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}
	D->SetProcedureChecks(true);

	D->PickupCargo(P1);
	TestFalse(TEXT("no cargo before the ledger is photographed"), D->IsCarryingFor(P1, Door203));

	D->CaptureRecord(P1, UUnchangedDeliverySubsystem::LedgerId);
	D->PickupCargo(P1);
	TestTrue(TEXT("the ledger photo lets the cargo out"), D->IsCarryingFor(P1, Door203));

	KnockTimes(D, Door203, 2);
	D->DeliverToDoor(P1, Door203);
	TestTrue(TEXT("no delivery before the board is photographed"), D->IsCarryingFor(P1, Door203));
	TestEqual(TEXT("a refused delivery costs nothing"), D->GetFlowers(), 5);

	D->PhotographBoard(P1, TEXT("F2_BOARD"));
	D->DeliverToDoor(P1, Door203);
	TestTrue(TEXT("the plan is still missing"), D->IsCarryingFor(P1, Door203));

	D->PhotographBoard(P1, TEXT("F2_MAP"));
	D->DeliverToDoor(P1, Door203);
	TestFalse(TEXT("the knocks before the refusal still count"), D->IsCarryingFor(P1, Door203));
	TestEqual(TEXT("and nothing went wrong"), D->GetFlowers(), 5);

	DeliverCorrectly(D, Door201);
	DeliverCorrectly(D, Door205);
	DeliverCorrectly(D, Door206);
	D->TryExit(P1);
	TestEqual(TEXT("day 2"), D->GetCurrentDay(), 2);

	D->PickupCargo(P1);
	TestTrue(TEXT("the ledger is checked once"), D->IsCarryingFor(P1, Door203) || D->IsCarryingFor(P1, Door202));
	DeliverCorrectly(D, Door207);
	TestTrue(TEXT("yesterday's board photo is not today's"), D->IsCarryingFor(P1, Door207));
	D->PhotographBoard(P1, TEXT("F2_BOARD"));
	D->DeliverToDoor(P1, Door207);
	TestFalse(TEXT("today's board photo is enough, the plan was photographed before"), D->IsCarryingFor(P1, Door207));
	TestEqual(TEXT("the knocks before the refusal still counted"), D->GetFlowers(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedNotesTakenTest, "ProjectUnchanged.Delivery.NotesTakenAlong",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedNotesTakenTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	FinishDay1(D);
	D->CaptureRecord(P1, TEXT("EV-2-N1"));
	TestTrue(TEXT("a note is taken off the wall the moment it is photographed"), D->IsRecordTakenAway(TEXT("EV-2-N1")));
	D->CaptureRecord(P1, D->ResolveBoard(TEXT("F2_BOARD")));

	D->PickupCargo(P1);
	DeliverCorrectly(D, Door202);
	DeliverCorrectly(D, Door204);
	DeliverCorrectly(D, Door207);
	DeliverCorrectly(D, Door208);
	DeliverCorrectly(D, Door209);
	D->TryExit(P1);
	TestEqual(TEXT("day 3"), D->GetCurrentDay(), 3);

	TestTrue(TEXT("and is still gone the day after"), D->IsRecordTakenAway(TEXT("EV-2-N1")));
	TestFalse(TEXT("one left behind is still there"), D->IsRecordTakenAway(TEXT("EV-2-N2")));
	TestFalse(TEXT("boards are never taken"), D->IsRecordTakenAway(TEXT("EV-2-01")));
	TestTrue(TEXT("the tablet keeps the photo"), D->IsRecordCaptured(TEXT("EV-2-N1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedLampsTest, "ProjectUnchanged.Delivery.Floor4Lamps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedLampsTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}
	const FName F4(TEXT("F4"));
	const int32 Count = D->GetLampCount();

	// the lamps of a floor only count down while someone is on it; other floors have none to count
	D->NoteMovement(P1, 2, 0.0f);
	D->TickLamps(0.0);
	TestEqual(TEXT("floor 2 doesn't count lamps"), D->GetLampsLit(TEXT("F2")), -1);
	TestEqual(TEXT("nobody on floor 4 yet"), D->GetLampsLit(F4), -1);

	double Now = 100.0;
	D->NoteMovement(P1, 4, 0.0f);
	D->TickLamps(Now);
	TestEqual(TEXT("every lamp is on at first"), D->GetLampsLit(F4), Count);
	D->TickLamps(Now + 29.0);
	TestEqual(TEXT("still on just before the first one goes"), D->GetLampsLit(F4), Count);
	D->TickLamps(Now + 30.0);
	TestEqual(TEXT("one out"), D->GetLampsLit(F4), Count - 1);
	TestEqual(TEXT("standing under them costs nothing"), D->GetFlowers(), 5);

	// out to the stairwell and back: on again, one fewer, and every pair of shoes has turned to the corridor
	TestFalse(TEXT("403's shoes point in"), D->IsShoesOut(Door403));
	D->NoteMovement(P1, 0, 0.0f);
	D->TickLamps(Now + 31.0);
	TestEqual(TEXT("left: nobody counts"), D->GetLampsLit(F4), -1);
	Now += 40.0;
	D->NoteMovement(P1, 4, 0.0f);
	D->TickLamps(Now);
	TestEqual(TEXT("back: one lamp fewer than the first time"), D->GetLampsLit(F4), Count - 1);
	TestTrue(TEXT("the shoes turned while nobody was there"), D->IsShoesOut(Door403));

	// stay until the last one: nothing until then, then a flower after a moment and another every while
	for (int32 i = 1; i < Count - 1; ++i)
	{
		D->TickLamps(Now + 30.0 * i);
	}
	TestEqual(TEXT("one lamp left"), D->GetLampsLit(F4), 1);
	TestEqual(TEXT("no harm while a lamp is on"), D->GetFlowers(), 5);
	Now += 30.0 * (Count - 1);
	D->TickLamps(Now);
	TestEqual(TEXT("all out"), D->GetLampsLit(F4), 0);
	TestEqual(TEXT("there is a moment to get out"), D->GetFlowers(), 5);
	D->TickLamps(Now + 8.0);
	TestEqual(TEXT("then it costs a flower"), D->GetFlowers(), 4);
	D->TickLamps(Now + 12.0);
	TestEqual(TEXT("not every tick"), D->GetFlowers(), 4);
	D->TickLamps(Now + 18.0);
	TestEqual(TEXT("but again after a while"), D->GetFlowers(), 3);

	D->NoteMovement(P1, 0, 0.0f);
	D->TickLamps(Now + 19.0);
	D->TickLamps(Now + 60.0);
	TestEqual(TEXT("out of the corridor it stops"), D->GetFlowers(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedRetryDayTest, "ProjectUnchanged.Delivery.RetryDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedRetryDayTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	// a hit on day 1 is forgotten by morning
	D->PickupCargo(P1);
	D->DeliverToDoor(P1, Door203);
	TestEqual(TEXT("one flower lost"), D->GetFlowers(), 4);
	DeliverCorrectly(D, Door203);
	DeliverCorrectly(D, Door201);
	DeliverCorrectly(D, Door205);
	DeliverCorrectly(D, Door206);
	D->TryExit(P1);
	TestEqual(TEXT("day 2"), D->GetCurrentDay(), 2);
	TestEqual(TEXT("a new day brings every flower back"), D->GetFlowers(), UUnchangedDeliverySubsystem::MaxFlowers);

	// day 2: one delivery done, a photo taken, then every flower lost
	D->PickupCargo(P1);
	DeliverCorrectly(D, Door207);
	D->CaptureRecord(P1, TEXT("EV-2-N1"));
	const int32 Logged = D->GetObservations().Num();
	D->RetryDay(P1);
	TestEqual(TEXT("no retry while still working"), D->CountCarried(P1), 4);
	for (int32 i = 0; i < UUnchangedDeliverySubsystem::MaxFlowers; ++i)
	{
		D->DeliverToDoor(P1, Door202);
	}
	TestTrue(TEXT("the last flower ends the day"), D->GetStage() == EUnchangedStage::Failed);

	const auto Delivered = [D](FName Door)
	{
		return D->GetDeliveries().ContainsByPredicate([Door](const FUnchangedDelivery& X) { return X.DoorId == Door && X.Status == EUnchangedDeliveryStatus::Delivered; });
	};
	D->RetryDay(P1);
	TestEqual(TEXT("still day 2"), D->GetCurrentDay(), 2);
	TestTrue(TEXT("working again"), D->GetStage() == EUnchangedStage::Working);
	TestEqual(TEXT("every flower back"), D->GetFlowers(), UUnchangedDeliverySubsystem::MaxFlowers);
	TestEqual(TEXT("the day's cargo is back at the counter"), D->CountCarried(P1), 0);
	TestFalse(TEXT("the morning's delivery is undone too"), Delivered(Door207));
	TestTrue(TEXT("the photo stays in the tablet"), D->IsRecordCaptured(TEXT("EV-2-N1")));
	TestTrue(TEXT("what happened stays in the log"), D->GetObservations().Num() > Logged);
	TestTrue(TEXT("yesterday stays delivered"), Delivered(Door203));

	D->PickupCargo(P1);
	TestEqual(TEXT("all of day 2's cargo is handed out again"), D->CountCarried(P1), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedFloor3MoreRulesTest, "ProjectUnchanged.Delivery.Floor3MoreRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedFloor3MoreRulesTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	// floor 2 has mats and blackouts too, but none of floor 3's rules
	D->StepOnMat(P1, Door205);
	D->SetFloorDark(TEXT("F2"), true, 2.0);
	D->NoteMovement(P1, 2, 300.0f);
	TestEqual(TEXT("floor 2 doesn't care"), D->GetFlowers(), 5);
	D->SetFloorDark(TEXT("F2"), false);

	FinishDay1(D);
	FinishDay2(D);
	TestEqual(TEXT("day 3"), D->GetCurrentDay(), 3);
	TestTrue(TEXT("301's mat is wet on day 3"), D->IsMatWet(Door301));
	TestTrue(TEXT("304's mat is wet from the first visit too: the floor is the same floor on both days"), D->IsMatWet(Door304));

	D->StepOnMat(P1, Door305);
	TestEqual(TEXT("a dry mat is just a mat"), D->GetFlowers(), 5);
	D->StepOnMat(P1, Door301);
	TestEqual(TEXT("a wet mat costs a flower"), D->GetFlowers(), 4);
	D->StepOnMat(P1, Door301);
	TestEqual(TEXT("not again while still standing there"), D->GetFlowers(), 4);

	D->PickupCargo(P1);
	D->SetDoorReading(Door305, true);
	D->DeliverToDoor(P1, Door305);
	TestTrue(TEXT("placing while pages turn is refused by a hand"), D->IsCarryingFor(P1, Door305));
	TestEqual(TEXT("and costs a flower"), D->GetFlowers(), 3);
	D->SetDoorReading(Door305, false);
	D->DeliverToDoor(P1, Door305);
	TestFalse(TEXT("once it stops it is safe"), D->IsCarryingFor(P1, Door305));

	D->NoteMovement(P1, 3, 300.0f);
	TestEqual(TEXT("walking in the light is fine"), D->GetFlowers(), 3);
	D->SetFloorDark(TEXT("F3"), true);
	D->NoteMovement(P1, 3, 300.0f);
	TestEqual(TEXT("there is a moment to stop"), D->GetFlowers(), 3);
	D->SetFloorDark(TEXT("F3"), false);
	// someone who just arrived gets the same moment to stop; this test world's clock doesn't run, so move it on by hand
	TestWorld.World->TimeSeconds += 5.0;
	D->SetFloorDark(TEXT("F3"), true, 1.0);
	D->NoteMovement(P1, 3, 10.0f);
	TestEqual(TEXT("standing still in the dark is safe"), D->GetFlowers(), 3);
	D->NoteMovement(P1, 3, 300.0f);
	TestEqual(TEXT("moving in the dark costs a flower"), D->GetFlowers(), 2);
	D->NoteMovement(P1, 3, 300.0f);
	TestEqual(TEXT("once per blackout"), D->GetFlowers(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedFloor4Test, "ProjectUnchanged.Delivery.Floor4",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedFloor4Test::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	FinishToDay5(D);
	TestEqual(TEXT("day 5 goes to floor 4"), D->GetTodayFloorNumber(), 4);
	TestTrue(TEXT("the elevator is out from day 3"), D->IsElevatorOutOfService());
	TestFalse(TEXT("its buttons do nothing"), D->PressElevatorButton(P1, 1, 4));
	TestEqual(TEXT("and cost nothing"), D->GetFlowers(), 5);
	TestEqual(TEXT("the door off the plan wears its own number"), D->GetDoorLabel(DoorOffPlan), FString(TEXT("410")));

	D->NoteDoorProximity(P1, DoorOffPlan, true);
	TestEqual(TEXT("walking past the door the plan doesn't have costs nothing"), D->GetFlowers(), 5);
	D->NoteDoorProximity(P1, DoorOffPlan, false);
	D->InvestigateDoor(P1, DoorOffPlan);
	TestEqual(TEXT("putting a hand to it does"), D->GetFlowers(), 4);
	D->InvestigateDoor(P1, Door404);
	TestEqual(TEXT("real doors are safe to look over"), D->GetFlowers(), 4);

	D->PickupCargo(P1);
	D->SetShoesOut(Door403, true);
	D->DeliverToDoor(P1, Door403);
	TestTrue(TEXT("shoes pointing out refuse the cargo"), D->IsCarryingFor(P1, Door403));
	TestEqual(TEXT("with a flower"), D->GetFlowers(), 3);
	D->SetShoesOut(Door403, false);
	D->KnockDoor(P1, Door403);
	TestEqual(TEXT("knocking on floor 4 does nothing"), D->GetFlowers(), 3);
	D->DeliverToDoor(P1, Door403);
	TestFalse(TEXT("shoes pointing in let it through"), D->IsCarryingFor(P1, Door403));

	// 401 is a shoe short on the first visit: the other one is brought back first
	D->TakeStrayShoe(P1, Door401);
	D->ReturnShoe(P1, Door401);
	for (const FName Door : { Door401, Door405, Door406, Door408 })
	{
		D->DeliverToDoor(P1, Door);
	}
	TestTrue(TEXT("day 5 done"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);

	// day 6: the board loses its second rule and the extra door takes 404's number
	TestEqual(TEXT("the board is wiped"), D->ResolveBoard(TEXT("F4_BOARD")), FName(TEXT("EV-4-02")));
	TestEqual(TEXT("the door off the plan now says 404"), D->GetDoorLabel(DoorOffPlan), FString(TEXT("404")));
	D->PickupCargo(P1);
	D->NoteMovement(P1, 4, 0.0f);
	D->NoteMovement(P1, 1, 0.0f);
	D->ReturnCargo(P1);
	TestFalse(TEXT("the box with no number is handed in"), D->HasErasedCargo(P1));
	TestTrue(TEXT("it offers to take 404's cargo"), D->IsCarryingFor(P1, DoorOffPlan));
	D->DeliverToDoor(P1, DoorOffPlan);
	TestTrue(TEXT("the cargo doesn't go"), D->IsCarryingFor(P1, Door404));
	TestEqual(TEXT("and it costs a flower of the day's five"), D->GetFlowers(), 4);
	D->DeliverToDoor(P1, Door404);
	TestFalse(TEXT("the real 404 takes it"), D->IsCarryingFor(P1, Door404));

	D->TakeStrayShoe(P1, Door402);
	D->ReturnShoe(P1, Door402);
	for (const FName Door : { Door402, Door407, Door409, Door401 })
	{
		D->DeliverToDoor(P1, Door);
	}
	TestTrue(TEXT("day 6 is done"), D->GetStage() == EUnchangedStage::DayDone);
	return true;
}

namespace
{
	/** A note that hangs in the building today and has not been photographed */
	FName FindLooseNote(const UUnchangedDeliverySubsystem* D)
	{
		for (const FUnchangedEvidence& E : UnchangedDemoContent::Make().Evidence)
		{
			if (E.Medium == EUnchangedEvidenceMedium::HandNote && D->IsRecordAvailable(E.EvidenceId) && !D->IsRecordCaptured(E.EvidenceId))
			{
				return E.EvidenceId;
			}
		}
		return NAME_None;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedSaveRoundTripTest, "ProjectUnchanged.Save.RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedSaveRoundTripTest::RunTest(const FString& Parameters)
{
	// no file anywhere in this: a bundle out of one subsystem, through bytes, into another
	TArray<uint8> Bytes;
	FName Note;
	FName Hint;
	int32 Records = 0;
	int32 Logged = 0;
	int32 HintStep = 0;
	{
		FTestWorld TestWorld;
		UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
		if (!TestNotNull(TEXT("subsystem exists in game world"), D))
		{
			return false;
		}
		D->DebugSkipToDay(P1, 3);
		Note = FindLooseNote(D);
		TestFalse(TEXT("a note hangs somewhere on the third day"), Note.IsNone());
		D->CaptureRecord(P1, Note);

		FUnchangedHypothesis Line;
		Line.Text = TEXT("두 번 두드리면 무사하다");
		Line.FloorId = TEXT("F2");
		D->WriteHypothesis(P1, Line);
		D->SetRuleKept(P1, TEXT("F2"), TEXT("화물은 문 앞에 둔다"), TEXT("게시판"), true);
		D->SetEvidenceOrder(P1, TEXT("F2"), { TEXT("b"), TEXT("a") });
		Hint = UnchangedHints::GetAll()[0].Id;
		D->RevealHint(P1, Hint);
		HintStep = D->GetHintStep(P1, Hint);

		Records = D->GetCapturedEvidence().Num();
		Logged = D->GetObservations().Num();
		TestTrue(TEXT("the bundle goes to bytes"), UnchangedSave::ToBytes(D->MakeSave(P1), Bytes));
	}

	FUnchangedSaveData Loaded;
	if (!TestTrue(TEXT("and comes back from them"), UnchangedSave::FromBytes(Bytes, Loaded)))
	{
		return false;
	}
	TestEqual(TEXT("with the layout's number"), Loaded.Version, UnchangedSave::Version);

	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	// loaded by a player the level calls something else: the records are theirs all the same
	const FString Other = TEXT("P7");
	if (!TestTrue(TEXT("the bundle is put on"), D->ApplySave(Loaded, Other)))
	{
		return false;
	}
	TestEqual(TEXT("the third day"), D->GetCurrentDay(), 3);
	TestEqual(TEXT("at work"), D->GetStage(), EUnchangedStage::Working);
	TestEqual(TEXT("with every flower"), D->GetFlowers(), UUnchangedDeliverySubsystem::MaxFlowers);
	TestEqual(TEXT("every photograph"), D->GetCapturedEvidence().Num(), Records);
	TestEqual(TEXT("the whole log"), D->GetObservations().Num(), Logged);
	TestTrue(TEXT("the note is in the tablet"), D->IsRecordCaptured(Note));
	TestTrue(TEXT("and not back on its wall"), D->IsRecordTakenAway(Note));
	TestEqual(TEXT("the notebook's line"), D->GetNotebook(Other).Num(), 1);
	TestEqual(TEXT("the rulebook's line"), D->GetKeptRules(Other).Num(), 1);
	TestEqual(TEXT("the order the records were put in"), D->GetEvidenceOrder(Other, TEXT("F2")).Num(), 2);
	TestEqual(TEXT("the hint as far as it was opened"), D->GetHintStep(Other, Hint), HintStep);
	TestEqual(TEXT("nothing under the old name"), D->GetNotebook(P1).Num(), 0);
	for (const FUnchangedDelivery& Cargo : D->GetDeliveries())
	{
		if (Cargo.Day < 3)
		{
			TestEqual(TEXT("cargo of the days before is done"), Cargo.Status, EUnchangedDeliveryStatus::Delivered);
		}
		else if (Cargo.Day == 3)
		{
			TestEqual(TEXT("today's is at the counter"), Cargo.Status, EUnchangedDeliveryStatus::Pending);
		}
	}

	// the log goes on numbering where it stopped
	const int32 Before = D->GetObservations().Last().EventId;
	D->PickupCargo(Other);
	TestTrue(TEXT("a new line of the log has a new number"), D->GetObservations().Last().EventId > Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedSaveMidDayTest, "ProjectUnchanged.Save.MidDay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedSaveMidDayTest::RunTest(const FString& Parameters)
{
	FUnchangedSaveData Saved;
	FName Note;
	{
		FTestWorld TestWorld;
		UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
		D->DebugSkipToDay(P1, 2);
		Note = FindLooseNote(D);
		D->CaptureRecord(P1, Note);
		// the day's round walked, and the game left before going home
		D->DebugFinishDay(P1);
		TestEqual(TEXT("the day is done"), D->GetStage(), EUnchangedStage::DayDone);
		Saved = D->MakeSave(P1);
	}

	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestTrue(TEXT("the bundle is put on"), D->ApplySave(Saved, P1)))
	{
		return false;
	}
	TestEqual(TEXT("the same day"), D->GetCurrentDay(), 2);
	TestEqual(TEXT("from its morning"), D->GetStage(), EUnchangedStage::Working);
	TestTrue(TEXT("its cargo back at the counter"), D->HasPendingCargo());
	TestTrue(TEXT("what was photographed that day is kept"), D->IsRecordCaptured(Note));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedSaveRefusedTest, "ProjectUnchanged.Save.OldVersion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedSaveRefusedTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	D->DebugSkipToDay(P1, 2);
	const FUnchangedSaveData Good = D->MakeSave(P1);

	// a bundle that is refused changes nothing
	AddExpectedError(TEXT("Save: not put on"), EAutomationExpectedErrorFlags::Contains, 0);
	FUnchangedSaveData Newer = Good;
	Newer.Version = UnchangedSave::Version + 1;
	Newer.Day = 1;
	TestFalse(TEXT("a newer layout is not put on"), D->ApplySave(Newer, P1));

	FUnchangedSaveData Over = Good;
	Over.bFinished = true;
	Over.Day = 1;
	TestFalse(TEXT("nor a run that is over"), D->ApplySave(Over, P1));

	FUnchangedSaveData Late = Good;
	Late.Day = D->GetLastDay() + 1;
	TestFalse(TEXT("nor a day this build does not have"), D->ApplySave(Late, P1));
	TestEqual(TEXT("the day is still the one it was"), D->GetCurrentDay(), 2);

	FUnchangedSaveData Out;
	TestFalse(TEXT("no bytes are no bundle"), UnchangedSave::FromBytes(TArray<uint8>(), Out));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedGreenLampRuleTest, "ProjectUnchanged.Delivery.Floor78GreenLamp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedGreenLampRuleTest::RunTest(const FString& Parameters)
{
	const FUnchangedContent Content = UnchangedDemoContent::Make();
	for (const int32 Number : { 7, 8 })
	{
		const FUnchangedFloorDefinition* Floor = Content.Floors.FindByPredicate([Number](const FUnchangedFloorDefinition& F) { return F.FloorNumber == Number; });
		if (!TestNotNull(TEXT("the floor of alleys exists"), Floor))
		{
			return false;
		}

		// the green lamp is judged on walking past it, in the alleys (AUnchangedVilla::TickMazeGreen), not on setting
		// cargo down: a plain door of these floors takes cargo
		FUnchangedDoorContext Plain;
		TestFalse(TEXT("cargo set down at a door is no breach"), UnchangedRules::EvaluateDelivery(*Floor, Plain).bViolated);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedFloor5Test, "ProjectUnchanged.Delivery.Floor5",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedFloor5Test::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}
	const FName F5(TEXT("F5"));
	const FName Door502(TEXT("F5_502"));
	const FName Door503(TEXT("F5_503"));
	const FName Door501(TEXT("F5_501"));
	const FName Door509(TEXT("F5_509"));
	const FName BoxA(TEXT("F5_BOX_A"));
	const FName BoxB(TEXT("F5_BOX_B"));

	TestTrue(TEXT("floor 5 stands in water"), D->IsFloorFlooded(F5));
	TestFalse(TEXT("floor 4 doesn't"), D->IsFloorFlooded(TEXT("F4")));
	TestTrue(TEXT("dry floors have no sills"), D->GetSillHeight(Door403) == 0.0f);
	TestTrue(TEXT("503's sill is lower than 501's"), D->GetSillHeight(Door503) < D->GetSillHeight(Door501));
	TestFalse(TEXT("no box adrift before day 7"), D->IsFloatingBoxThere(BoxA));

	FinishToDay5(D);
	for (int32 Day = 5; Day <= 6; ++Day)
	{
		D->PickupCargo(P1);
		D->NoteMovement(P1, 4, 0.0f);
		D->NoteMovement(P1, 1, 0.0f);
		D->ReturnCargo(P1);
		for (const FUnchangedDelivery& Delivery : TArray<FUnchangedDelivery>(D->GetDeliveries()))
		{
			if (Delivery.Day == Day)
			{
				// floor 4's door that is a shoe short gets its pair back first
				D->TakeStrayShoe(P1, Delivery.DoorId);
				D->ReturnShoe(P1, Delivery.DoorId);
				D->DeliverToDoor(P1, Delivery.DoorId);
			}
		}
		D->TryExit(P1);
	}
	TestEqual(TEXT("day 7"), D->GetCurrentDay(), 7);
	TestEqual(TEXT("day 7 goes to floor 5"), D->GetTodayFloorNumber(), 5);
	TestEqual(TEXT("every flower is back"), D->GetFlowers(), 5);
	D->PickupCargo(P1);
	D->ClearSillBoxes(F5);
	// the water shows a box on 501's sill: its cargo goes back to the counter
	// the box is only known on floor 5: up there once, then back down to the counter
	D->NoteMovement(P1, 5, 0.0f);
	D->NoteMovement(P1, 1, 0.0f);
	D->ReturnCargo(P1);
	TestFalse(TEXT("501's cargo is back at the counter"), D->IsCarryingFor(P1, Door501));

	// ripples from under the door: not now
	D->SetDoorRippling(Door502, true);
	D->DeliverToDoor(P1, Door502);
	TestTrue(TEXT("ripples: the cargo doesn't go"), D->IsCarryingFor(P1, Door502));
	TestEqual(TEXT("and it costs a flower"), D->GetFlowers(), 4);
	D->SetDoorRippling(Door502, false);
	D->DeliverToDoor(P1, Door502);
	TestFalse(TEXT("still water takes it"), D->IsCarryingFor(P1, Door502));

	// a low sill is under while the water is high; an ordinary one never is
	D->SetWaterHigh(F5, true, true);
	TestTrue(TEXT("503's sill is under"), D->IsSillUnder(Door503));
	TestFalse(TEXT("501's is not"), D->IsSillUnder(Door501));
	D->DeliverToDoor(P1, Door509);
	TestFalse(TEXT("a dry sill takes cargo at high water"), D->IsCarryingFor(P1, Door509));
	D->DeliverToDoor(P1, Door503);
	TestTrue(TEXT("a sill under water doesn't"), D->IsCarryingFor(P1, Door503));
	TestEqual(TEXT("and it costs a flower too"), D->GetFlowers(), 3);

	// the surface comes down slowly: the sill is only dry once the water has passed it
	D->TickWater(0.0);
	D->SetWaterHigh(F5, false);
	D->TickWater(1.0);
	TestTrue(TEXT("still under a second after it starts to fall"), D->IsSillUnder(Door503));
	D->TickWater(10.0);
	TestFalse(TEXT("dry once the water is low"), D->IsSillUnder(Door503));
	D->SetWaterHigh(F5, false, true);
	D->DeliverToDoor(P1, Door503);
	TestFalse(TEXT("then it takes the cargo"), D->IsCarryingFor(P1, Door503));

	// the box adrift on the bar
	TestTrue(TEXT("one box adrift on day 7"), D->IsFloatingBoxThere(BoxA));
	TestFalse(TEXT("the second only from day 8"), D->IsFloatingBoxThere(BoxB));
	D->TakeFloatingBox(P1, BoxA);
	TestEqual(TEXT("pulling it out costs a flower"), D->GetFlowers(), 2);
	TestFalse(TEXT("and it is gone for the day"), D->IsFloatingBoxThere(BoxA));
	D->TakeFloatingBox(P1, BoxA);
	TestEqual(TEXT("there is nothing to pull out twice"), D->GetFlowers(), 2);

	D->DeliverToDoor(P1, TEXT("F5_505"));
	TestTrue(TEXT("day 7 done"), D->GetStage() == EUnchangedStage::DayDone);
	D->TryExit(P1);
	TestTrue(TEXT("the box is back in the morning"), D->IsFloatingBoxThere(BoxA));
	TestTrue(TEXT("and there is a second one"), D->IsFloatingBoxThere(BoxB));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedStairsTest, "ProjectUnchanged.Delivery.Stairs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedStairsTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	// before day 5 the stairs are only stairs
	D->NoteStairs(P1, 1, 1, true, false);
	D->NoteStairs(P1, 1, 4, true, true);
	D->NoteStairs(P1, 0, 4, false, false);
	TestEqual(TEXT("nothing follows before the elevator stops"), D->GetFlowers(), 5);

	FinishToDay5(D);

	// the central stairs from the lobby: two floors is fine, a third goes wrong
	D->NoteStairs(P1, 1, 1, true, false);
	TestTrue(TEXT("footsteps follow on a flight"), D->IsFollowed(P1));
	D->NoteStairs(P1, 1, 3, false, false);
	TestEqual(TEXT("two floors up is fine"), D->GetFlowers(), 5);
	D->NoteStairs(P1, 1, 4, false, false);
	TestEqual(TEXT("the third floor in one stairwell costs a flower"), D->GetFlowers(), 4);
	D->NoteStairs(P1, 0, 4, false, false);
	TestFalse(TEXT("leaving the stairwell leaves the footsteps"), D->IsFollowed(P1));

	// stepping out on floor 3 and back into the same stairwell is still one climb
	D->NoteStairs(P1, 1, 1, true, false);
	D->NoteStairs(P1, 1, 3, false, false);
	D->NoteStairs(P1, 0, 3, false, false);
	D->NoteStairs(P1, 1, 3, true, false);
	D->NoteStairs(P1, 1, 4, false, false);
	TestEqual(TEXT("the same stairwell keeps counting"), D->GetFlowers(), 3);

	// changing to the other stairwell on floor 3 starts a new climb
	D->NoteStairs(P1, 0, 4, false, false);
	D->NoteStairs(P1, 1, 1, true, false);
	D->NoteStairs(P1, 1, 3, false, false);
	D->NoteStairs(P1, 0, 3, false, false);
	D->NoteStairs(P1, 2, 3, true, false);
	D->NoteStairs(P1, 2, 4, false, false);
	TestEqual(TEXT("the other stairwell is safe"), D->GetFlowers(), 3);

	// looking back at the follower
	D->NoteStairs(P1, 2, 3, true, true);
	TestEqual(TEXT("looking back costs a flower"), D->GetFlowers(), 2);
	D->NoteStairs(P1, 2, 3, true, true);
	TestEqual(TEXT("once per stairwell"), D->GetFlowers(), 2);
	D->NoteStairs(P1, 0, 4, false, false);

	// a climb counts from the lowest point since the last way down
	D->NoteStairs(P1, 0, 4, false, false);
	D->NoteStairs(P1, 1, 1, true, false);
	D->NoteStairs(P1, 1, 3, false, false);
	D->NoteStairs(P1, 1, 2, false, false);
	D->NoteStairs(P1, 1, 4, false, false);
	TestEqual(TEXT("down one and up two is not three"), D->GetFlowers(), 2);
	D->NoteStairs(P1, 0, 4, false, false);

	// going down three floors at once is fine
	D->NoteStairs(P1, 1, 4, true, false);
	D->NoteStairs(P1, 1, 1, false, false);
	TestEqual(TEXT("down is never too far"), D->GetFlowers(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedDoubleChimeRetryTest, "ProjectUnchanged.Delivery.DoubleChimeRetry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedDoubleChimeRetryTest::RunTest(const FString& Parameters)
{
	FTestWorld TestWorld;
	UUnchangedDeliverySubsystem* D = TestWorld.Delivery();
	if (!TestNotNull(TEXT("subsystem exists in game world"), D))
	{
		return false;
	}

	// A retry and a loaded morning both reset day 11's first-arrival event.
	D->DebugSkipToDay(P1, 11);
	TestEqual(TEXT("day 11 reached"), D->GetCurrentDay(), 11);
	TestEqual(TEXT("first arrival rings twice"), D->ArriveByElevator(7), 2);
	TestEqual(TEXT("second arrival rings once"), D->ArriveByElevator(7), 1);
	const auto Morning = D->MakeSave(P1);
	TestNotEqual(TEXT("a save is the morning: today's ring is not in it"), Morning.DoubleChimeDay, 11);
	TestTrue(TEXT("the morning save loads"), D->ApplySave(Morning, P1));
	TestEqual(TEXT("loaded morning: first arrival rings twice again"), D->ArriveByElevator(7), 2);
	TestEqual(TEXT("loaded morning: next arrival rings once"), D->ArriveByElevator(7), 1);

	// A fatal step after the double chime restarts the whole day, including its first arrival.
	D->DebugSetFlowers(1);
	D->StepOutOfElevator(P1, 7, 2);
	TestTrue(TEXT("the last flower ends the day"), D->GetStage() == EUnchangedStage::Failed);
	D->RetryDay(P1);
	TestEqual(TEXT("still day 11"), D->GetCurrentDay(), 11);
	TestEqual(TEXT("retried day: first arrival rings twice again"), D->ArriveByElevator(7), 2);
	TestEqual(TEXT("retried day: next arrival rings once"), D->ArriveByElevator(7), 1);
	return true;
}

#endif
