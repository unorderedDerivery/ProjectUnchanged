// ProjectUnchanged - demo content for the vertical slice

#include "UnchangedDemoContent.h"
#include "Engine/DataTable.h"
#include "ProjectUnchanged.h"

namespace UnchangedDemoContent
{
	static FUnchangedDoorDefinition Door(const TCHAR* DoorId, const TCHAR* FloorId, const TCHAR* Label, const TCHAR* Text)
	{
		FUnchangedDoorDefinition Def;
		Def.DoorId = DoorId;
		Def.FloorId = FloorId;
		Def.RoomLabel = Label;
		Def.InvestigateText = Text;
		return Def;
	}

	static FUnchangedDelivery Delivery(const TCHAR* DeliveryId, int32 Day, const TCHAR* FloorId, const TCHAR* DoorId, const TCHAR* CargoId, const TCHAR* Description)
	{
		FUnchangedDelivery Def;
		Def.DeliveryId = DeliveryId;
		Def.Day = Day;
		Def.FloorId = FloorId;
		Def.DoorId = DoorId;
		Def.CargoId = CargoId;
		Def.CargoDescription = Description;
		return Def;
	}

	/** Document records live in a DataTable so they can be edited in the editor; DesignNote stays behind */
	static void LoadEvidence(FUnchangedContent& Content)
	{
		const UDataTable* Table = LoadObject<UDataTable>(nullptr, EvidenceTablePath);
		if (!Table)
		{
			UE_LOG(LogProjectUnchanged, Error, TEXT("Evidence table %s is missing; no document records loaded"), EvidenceTablePath);
			return;
		}

		Table->ForeachRow<FUnchangedEvidenceRow>(TEXT("UnchangedDemoContent"), [&](const FName& Key, const FUnchangedEvidenceRow& Row)
		{
			FUnchangedEvidence& Def = Content.Evidence.AddDefaulted_GetRef();
			Def.EvidenceId = Key;
			Def.FoundAt = Row.FoundAt;
			Def.AppliesToFloor = Row.AppliesToFloor;
			Def.Medium = Row.Medium;
			Def.ClaimedAuthor = Row.ClaimedAuthor;
			Def.ClaimedTime = Row.ClaimedTime;
			Def.RawText = Row.RawText;

			if (Row.RecoveryDay > 0)
			{
				FUnchangedRecoveryTask* Task = Content.RecoveryTasks.FindByPredicate([&](const FUnchangedRecoveryTask& T) { return T.Day == Row.RecoveryDay; });
				if (!Task)
				{
					Task = &Content.RecoveryTasks.AddDefaulted_GetRef();
					Task->Day = Row.RecoveryDay;
				}
				Task->EvidenceIds.Add(Key);
			}
		});
	}

	/** Postings and starting records still live in code; catch ids that are not in the table */
	static void WarnMissingEvidence(const FUnchangedContent& Content)
	{
		TArray<FName> Referenced = Content.StartingEvidenceIds;
		for (const FUnchangedBoardPosting& P : Content.BoardPostings)
		{
			Referenced.Add(P.EvidenceId);
		}

		for (const FName Id : Referenced)
		{
			if (!Content.Evidence.ContainsByPredicate([&](const FUnchangedEvidence& E) { return E.EvidenceId == Id; }))
			{
				UE_LOG(LogProjectUnchanged, Warning, TEXT("Evidence %s is used by the demo content but has no row in %s"), *Id.ToString(), EvidenceTablePath);
			}
		}
	}

	static FUnchangedBoardPosting Posting(const TCHAR* BoardId, int32 FromDay, const TCHAR* EvidenceId, bool bAnnounced = true)
	{
		FUnchangedBoardPosting Def;
		Def.BoardId = BoardId;
		Def.FromDay = FromDay;
		Def.EvidenceId = EvidenceId;
		Def.bAnnounced = bAnnounced;
		return Def;
	}

	FUnchangedContent Make()
	{
		FUnchangedContent Content;
		// A run goes up to floor 10: floors 7 and 8 (days 11 to 13), floor 9 (days 14 and 15), floor 10 (days 16 and 17),
		// and day 17 ends it. -UnchangedLastDay stops it earlier
		Content.LastDay = 17;
		// the clear bot's route is the first ten days (floors 2 to 6, Tools/Build-Package.ps1 runs it on every build);
		// floors 7 to 9 have bots of their own
		if (FString Bot; FParse::Value(FCommandLine::Get(), TEXT("UnchangedAutoPlay="), Bot) && Bot == TEXT("clear"))
		{
			Content.LastDay = 10;
		}
		if (int32 Asked = 0; FParse::Value(FCommandLine::Get(), TEXT("UnchangedLastDay="), Asked))
		{
			Content.LastDay = FMath::Clamp(Asked, 10, 17);
		}

		// the elevator stops on day 5; from then on the stairs have their own rules
		Content.StairsFromDay = 5;
		// "계단에서 너무 오래있는다": floors 9 and 10 are reached by the elevator again
		Content.ElevatorBackFromDay = 14;

		{
			FUnchangedFloorDefinition Lobby;
			Lobby.FloorId = TEXT("F1");
			Lobby.FloorNumber = 1;
			Lobby.SceneId = TEXT("Lobby");
			Content.Floors.Add(Lobby);

			// every real rule of the floor exists from the start; day 2 only creates the situations
			FUnchangedFloorDefinition Floor2;
			Floor2.FloorId = TEXT("F2");
			Floor2.FloorNumber = 2;
			Floor2.SceneId = TEXT("Corridor");
			Floor2.RuleIds = { UnchangedRuleId::KnockTwice, UnchangedRuleId::NoThirdKnock, UnchangedRuleId::DontAnswerProbe, UnchangedRuleId::NotWhileLit, UnchangedRuleId::WaitForReply };
			Content.Floors.Add(Floor2);

			FUnchangedFloorDefinition Floor3;
			Floor3.FloorId = TEXT("F3");
			Floor3.FloorNumber = 3;
			Floor3.SceneId = TEXT("Corridor");
			// floor 3's thing is learning to read and write: it watches doors, reads behind them, stands on mats and hunts by sound in the dark
			Floor3.RuleIds = { UnchangedRuleId::NoKnock, UnchangedRuleId::NoCargoWhileLit, UnchangedRuleId::NotWhileReading, UnchangedRuleId::WetMat, UnchangedRuleId::StillInDark, UnchangedRuleId::NotOnGrass };
			Content.Floors.Add(Floor3);

			// floor 4 still erases, and the floor itself is off: a door the plan doesn't have, shoes that turn unseen
			FUnchangedFloorDefinition Floor4;
			Floor4.FloorId = TEXT("F4");
			Floor4.FloorNumber = 4;
			Floor4.SceneId = TEXT("Corridor");
			Floor4.RuleIds = { UnchangedRuleId::NotOnMap, UnchangedRuleId::ErasedLabel, UnchangedRuleId::ShoesOut, UnchangedRuleId::OneShoe, UnchangedRuleId::NotWhileBlinking, UnchangedRuleId::LeaveBeforeDark, UnchangedRuleId::SilentSteps };
			Content.Floors.Add(Floor4);

			// floor 5 stands ankle-deep in water that came from nowhere. Nothing here is about where to walk:
			// the water shows what is behind a door, wets what is put in it, and carries a box nobody sent
			FUnchangedFloorDefinition Floor5;
			Floor5.FloorId = TEXT("F5");
			Floor5.FloorNumber = 5;
			Floor5.SceneId = TEXT("Corridor");
			Floor5.RuleIds = { UnchangedRuleId::MirrorPlate, UnchangedRuleId::MarkedSill, UnchangedRuleId::NotDuringSurge, UnchangedRuleId::SillTaken, UnchangedRuleId::NotWhileRippling, UnchangedRuleId::DrySill, UnchangedRuleId::NoFloatingBox, UnchangedRuleId::NoFloatingPaper, UnchangedRuleId::MirroredBox };
			Floor5.bFlooded = true;
			Content.Floors.Add(Floor5);

			// floor 6: the water is to the shin and climbs while anyone is there. What lives here copies everything it finds
			// and puts it in the wrong place: a second board, a second shelf, a second door, a flower on a shelf
			FUnchangedFloorDefinition Floor6;
			Floor6.FloorId = TEXT("F6");
			Floor6.FloorNumber = 6;
			Floor6.SceneId = TEXT("Corridor");
			Floor6.RuleIds = { UnchangedRuleId::NotOnMap, UnchangedRuleId::ErasedLabel, UnchangedRuleId::ReflectionHome, UnchangedRuleId::RealShelf, UnchangedRuleId::NoWetCargo, UnchangedRuleId::ShelfFlower, UnchangedRuleId::LeaveAtLine };
			Floor6.bFlooded = true;
			Floor6.WaterLowCm = 26.0f;
			Floor6.WaterHighCm = 60.0f;
			Floor6.WaterRiseSeconds = 100.0f;
			Floor6.bShelves = true;
			Floor6.bReflectionStrays = true;
			Content.Floors.Add(Floor6);

			// the two floors of alleys, worked together: every day has cargo for both
			for (const int32 Number : { 7, 8 })
			{
				FUnchangedFloorDefinition Alleys;
				Alleys.FloorId = FName(*FString::Printf(TEXT("F%d"), Number));
				Alleys.FloorNumber = Number;
				Alleys.SceneId = TEXT("Corridor");
				// Judged on setting cargo down: floor 7's look back first, and its doors that prints have come to first. The
				// rest of these floors' rules are judged on walking (AUnchangedVilla::TickMaze, TickMazeGreen)
				if (Number == 7)
				{
					Alleys.RuleIds = { UnchangedRuleId::LookBeforePlacing, UnchangedRuleId::PrintsAtDoor };
				}
				else
				{
					Alleys.RuleIds = { UnchangedRuleId::BellLast, UnchangedRuleId::SenderApart };
				}
				Content.Floors.Add(Alleys);
			}
			// one door a day on floor 7 has prints come up to it before the player; the last day's is one of its last
			Content.DoorPrints.Add({ 11, TEXT("F7_703") });
			Content.DoorPrints.Add({ 12, TEXT("F7_705") });
			Content.DoorPrints.Add({ 13, TEXT("F7_708") });
			// floor 8's bells ring from the day its board has the fourth line: one door, then two
			// its papers on floors 7 and 8 are the nailed ones: read, never photographed (공통 게시문 4번)
			// EV-8-C2 (12조 대원 1 by the bridge) is its too, but taped up like a real one: the deepest of them shows nothing
			// on its face, and only the movement log (EV-78-L2) gives it away
			Content.NailedRecords = { TEXT("EV-7-C1"), TEXT("EV-7-C2"), TEXT("EV-8-C1"), TEXT("EV-8-M1") };
			Content.BellDoors.Add({ 12, TEXT("F8_803") });
			Content.BellDoors.Add({ 13, TEXT("F8_805") });
			Content.BellDoors.Add({ 13, TEXT("F8_809") });

			// floor 9: the plan of floor 2 again, an ordinary floor after the alleys. Its rules are a courier's manners
			// (Docs/기획/확정_정리.md). Knocking and the waybill's marks are judged on setting down; the photos, the
			// door looked over and the camera carried down the corridor where they happen (UnchangedDeliveryFloor9.cpp)
			FUnchangedFloorDefinition Floor9;
			Floor9.FloorId = TEXT("F9");
			Floor9.FloorNumber = 9;
			Floor9.SceneId = TEXT("Corridor");
			Floor9.RuleIds = { UnchangedRuleId::NoKnock, UnchangedRuleId::ReadWaybill, UnchangedRuleId::RequestNote, UnchangedRuleId::StackOrder, UnchangedRuleId::OneVisit };
			Content.Floors.Add(Floor9);

			// Floor 10: one corridor straight out of the one elevator, finished as far as some door and bare concrete
			// beyond, lit past that by work lamps (Docs/기획/확정_정리.md). Its rules are all judged in
			// UnchangedDeliveryFloor10.cpp, not through RuleIds
			FUnchangedFloorDefinition Floor10;
			Floor10.FloorId = TEXT("F10");
			Floor10.FloorNumber = 10;
			Floor10.SceneId = TEXT("Corridor");
			Content.Floors.Add(Floor10);
		}

		Content.Doors.Add(Door(TEXT("F2_201"), TEXT("F2"), TEXT("201"), TEXT("문 아래 틈으로 TV 소리가 희미하게 새어 나온다.")));

		FUnchangedDoorDefinition& Door202 = Content.Doors.Add_GetRef(Door(TEXT("F2_202"), TEXT("F2"), TEXT("202"), TEXT("초인종 위에 테이프가 여러 겹 붙어 있다.")));
		// Floor 2 is where the game is learned, and it is the exception to "a floor is the same floor on both of its days"
		// (Docs/기획/확정_정리.md): day 1 has nothing but knocking twice, and the light, the reply, the knock from
		// inside and the three notes about them come on day 2
		Door202.LitFromDay = 2;

		// Keep floor 2 free of shoes; the shoe clue belongs to floor 4.
		Content.Doors.Add(Door(TEXT("F2_203"), TEXT("F2"), TEXT("203"), TEXT("문 앞은 비어 있다. 안쪽은 조용하다.")));

		FUnchangedDoorDefinition& Door204 = Content.Doors.Add_GetRef(Door(TEXT("F2_204"), TEXT("F2"), TEXT("204"), TEXT("문패가 비어 있다. 손잡이에 먼지가 쌓여 있다.")));
		Door204.RepliesFromDay = 2;

		FUnchangedDoorDefinition& Door205 = Content.Doors.Add_GetRef(Door(TEXT("F2_205"), TEXT("F2"), TEXT("205"), TEXT("현관 매트가 반듯하게 놓여 있다.")));
		Door205.bHasMat = true;
		Content.Doors.Add(Door(TEXT("F2_206"), TEXT("F2"), TEXT("206"), TEXT("문패를 떼어 낸 자리만 남아 있다.")));
		Content.Doors.Add(Door(TEXT("F2_207"), TEXT("F2"), TEXT("207"), TEXT("우유 투입구가 닫혀 있다.")));
		FUnchangedDoorDefinition& Door208 = Content.Doors.Add_GetRef(Door(TEXT("F2_208"), TEXT("F2"), TEXT("208"), TEXT("문 옆에 우산 하나가 세워져 있다.")));
		Door208.ProbesFromDay = 2;

		Content.Doors.Add(Door(TEXT("F2_209"), TEXT("F2"), TEXT("209"), TEXT("초인종 불이 꺼져 있다.")));

		// The floor is the same floor on both of its days: every mat that is wet and every door with pages turning behind it
		// is so from the first visit. What differs is where the day's cargo goes. Day 3's goes to doors with one thing to
		// mind (301's mat, 303's light); 302 and 304 are heard in passing, with the report about them already on the wall.
		// Day 4's goes to those, where two things meet (304: the pages and a wet mat)
		FUnchangedDoorDefinition& Door301 = Content.Doors.Add_GetRef(Door(TEXT("F3_301"), TEXT("F3"), TEXT("301"), TEXT("문 앞 매트가 젖어 있다. 비는 오지 않았다.")));
		Door301.bHasMat = true;
		Door301.WetFromDay = 3;
		FUnchangedDoorDefinition& Door302 = Content.Doors.Add_GetRef(Door(TEXT("F3_302"), TEXT("F3"), TEXT("302"), TEXT("우편함 입구가 테이프로 막혀 있다.")));
		Door302.bHasMat = true;
		Door302.ReadsFromDay = 3;
		FUnchangedDoorDefinition& Door303 = Content.Doors.Add_GetRef(Door(TEXT("F3_303"), TEXT("F3"), TEXT("303"), TEXT("문에 노크 자국 같은 패임이 여러 개 있다.")));
		Door303.LitFromDay = 3;

		FUnchangedDoorDefinition& Door304 = Content.Doors.Add_GetRef(Door(TEXT("F3_304"), TEXT("F3"), TEXT("304"), TEXT("손잡이가 안쪽부터 닳아 있다.")));
		Door304.bHasMat = true;
		Door304.WetFromDay = 3;
		Door304.ReadsFromDay = 3;
		FUnchangedDoorDefinition& Door305 = Content.Doors.Add_GetRef(Door(TEXT("F3_305"), TEXT("F3"), TEXT("305"), TEXT("현관 매트가 비뚤어져 있다.")));
		Door305.bHasMat = true;
		FUnchangedDoorDefinition& Door306 = Content.Doors.Add_GetRef(Door(TEXT("F3_306"), TEXT("F3"), TEXT("306"), TEXT("문패의 이름이 긁혀 나가 있다.")));
		Door306.LitFromDay = 3;

		FUnchangedDoorDefinition& Door307 = Content.Doors.Add_GetRef(Door(TEXT("F3_307"), TEXT("F3"), TEXT("307"), TEXT("문 앞에 전단지가 쌓여 있다.")));
		Door307.bHasMat = true;
		FUnchangedDoorDefinition& Door308 = Content.Doors.Add_GetRef(Door(TEXT("F3_308"), TEXT("F3"), TEXT("308"), TEXT("문 아래 틈이 안쪽에서 막혀 있다.")));
		FUnchangedDoorDefinition& Door309 = Content.Doors.Add_GetRef(Door(TEXT("F3_309"), TEXT("F3"), TEXT("309"), TEXT("손잡이가 차갑다.")));
		Door309.bHasMat = true;
		Door309.WetFromDay = 3;

		// floor 4: one door too many, and shoes that turn when nobody looks.
		// shoes stand at six doors; 403, 405, 407 and 409 turn from the first visit (day 5), 401 from the second, 402 never
		const auto Shoes = [](FUnchangedDoorDefinition& Def, int32 TurnFromDay)
		{
			Def.bHasShoes = true;
			Def.ShoesTurnFromDay = TurnFromDay;
		};
		Shoes(Content.Doors.Add_GetRef(Door(TEXT("F4_401"), TEXT("F4"), TEXT("401"), TEXT("초인종 버튼이 눌린 채 들어가 있다."))), 6);
		// 402's shoes never turn; they are there to be one short on the second day
		Shoes(Content.Doors.Add_GetRef(Door(TEXT("F4_402"), TEXT("F4"), TEXT("402"), TEXT("우편함에 같은 전단지가 꽂혀 있다. 날짜가 내일이다."))), 0);
		Shoes(Content.Doors.Add_GetRef(Door(TEXT("F4_403"), TEXT("F4"), TEXT("403"), TEXT("손잡이에 먼지가 없다."))), 5);
		Content.Doors.Add(Door(TEXT("F4_404"), TEXT("F4"), TEXT("404"), TEXT("초인종이 떼어져 있다.")));
		Shoes(Content.Doors.Add_GetRef(Door(TEXT("F4_405"), TEXT("F4"), TEXT("405"), TEXT("현관 매트를 걷어 낸 자국이 있다."))), 5);
		Content.Doors.Add(Door(TEXT("F4_406"), TEXT("F4"), TEXT("406"), TEXT("손잡이에 비닐이 씌워져 있다.")));
		Shoes(Content.Doors.Add_GetRef(Door(TEXT("F4_407"), TEXT("F4"), TEXT("407"), TEXT("문 아래 틈이 넓다."))), 5);
		Content.Doors.Add(Door(TEXT("F4_408"), TEXT("F4"), TEXT("408"), TEXT("문패의 4가 다른 숫자 위에 덧칠되어 있다.")));
		Shoes(Content.Doors.Add_GetRef(Door(TEXT("F4_409"), TEXT("F4"), TEXT("409"), TEXT("문에 손자국이 안쪽에서 찍힌 것처럼 거꾸로 나 있다."))), 5);

		// on the bar, where no floor has flats; from day 6 it wears 404's number and takes its cargo
		FUnchangedDoorDefinition& OffPlan = Content.Doors.Add_GetRef(Door(TEXT("F4_X"), TEXT("F4"), TEXT("410"), TEXT("페인트 냄새가 난다. 문패가 다른 집보다 한 뼘쯤 낮게 붙어 있다.")));
		OffPlan.bOffPlan = true;
		OffPlan.MimicsDoorId = TEXT("F4_404");
		OffPlan.MimicFromDay = 6;
		// it keeps its light whatever the others do: the one thing on this floor that is never taken away
		OffPlan.LampOutAt = 99;

		// every door on floor 4 has a lamp over it, and they go out from the far ends inward like the corridor's own.
		// They are only what the corridor's countdown looks like at a door: no rule hangs on them.
		// the door the plan doesn't have keeps its light: it is the one thing here that is never taken away
		{
			const struct { const TCHAR* DoorId; int32 OutAt; } DoorLamps[] =
			{
				{ TEXT("F4_405"), 2 }, { TEXT("F4_404"), 3 }, { TEXT("F4_401"), 4 }, { TEXT("F4_408"), 5 }, { TEXT("F4_403"), 5 },
				{ TEXT("F4_406"), 6 }, { TEXT("F4_409"), 6 }, { TEXT("F4_402"), 7 }, { TEXT("F4_407"), 7 },
			};
			for (FUnchangedDoorDefinition& Def : Content.Doors)
			{
				for (const auto& Lamp : DoorLamps)
				{
					if (Def.DoorId == Lamp.DoorId)
					{
						Def.LampOutAt = Lamp.OutAt;
					}
				}
				// 406's number is scratched off its plate from the first visit; the plan still has the door
				if (Def.DoorId == TEXT("F4_406"))
				{
					Def.BlankPlateFromDay = 5;
				}
				// One shoe of a pair is gone, from a door whose shoes don't turn that day. 401's was gone before anyone came;
				// 402's is taken in the night between the two visits, which is what the thing on this floor does: one of what
				// belongs together. The other shoe lies on the bar (UnchangedVilla.cpp)
				if (Def.DoorId == TEXT("F4_401"))
				{
					Def.OneShoeOnDay = 5;
				}
				if (Def.DoorId == TEXT("F4_402"))
				{
					Def.OneShoeOnDay = 6;
				}
			}
		}

		// floor 5: ripples come from under 502, 504, 506 and 508 from the first visit (the cargo goes to 504, 506 and 508 on the second);
		// 503 and 507 have low sills, and on the second visit 506 turns out to have one too
		const auto Water = [](FUnchangedDoorDefinition& Def, int32 RipplesFromDay, bool bLowSill)
		{
			Def.RipplesFromDay = RipplesFromDay;
			Def.bLowSill = bLowSill;
		};
		Content.Doors.Add(Door(TEXT("F5_501"), TEXT("F5"), TEXT("501"), TEXT("문 아래쪽 한 뼘이 물때로 검다.")));
		Water(Content.Doors.Add_GetRef(Door(TEXT("F5_502"), TEXT("F5"), TEXT("502"), TEXT("문 아래 틈이 물에 잠겨 있다. 틈 안쪽이 더 어둡다."))), 7, false);
		Water(Content.Doors.Add_GetRef(Door(TEXT("F5_503"), TEXT("F5"), TEXT("503"), TEXT("문 옆 받침이 다른 집보다 낮다. 물이 윗면 바로 아래에서 찰랑거린다."))), 0, true);
		Water(Content.Doors.Add_GetRef(Door(TEXT("F5_504"), TEXT("F5"), TEXT("504"), TEXT("손잡이에 물방울이 맺혀 있다. 천장은 말라 있다."))), 7, false);
		Content.Doors.Add(Door(TEXT("F5_505"), TEXT("F5"), TEXT("505"), TEXT("우편함 안에 물이 고여 있다.")));
		Water(Content.Doors.Add_GetRef(Door(TEXT("F5_506"), TEXT("F5"), TEXT("506"), TEXT("문 옆 받침에 젖은 손바닥 자국이 하나 있다. 손가락이 복도 쪽을 향한다."))), 7, true);
		Water(Content.Doors.Add_GetRef(Door(TEXT("F5_507"), TEXT("F5"), TEXT("507"), TEXT("문 옆 받침이 낮다. 문패에 물이 튄 자국이 말라붙어 있다."))), 0, true);
		Water(Content.Doors.Add_GetRef(Door(TEXT("F5_508"), TEXT("F5"), TEXT("508"), TEXT("문 앞 물이 다른 곳보다 차갑다."))), 7, false);
		Content.Doors.Add(Door(TEXT("F5_509"), TEXT("F5"), TEXT("509"), TEXT("문패가 물 쪽으로 기울어 있다.")));

		// floor 6: nine doors and a tenth that has 605's number, with its plate beside the door rather than over it.
		// 603 and 608 have a second, lower shelf from the first visit: what was copied here was copied before anyone came
		Content.Doors.Add(Door(TEXT("F6_601"), TEXT("F6"), TEXT("601"), TEXT("문 아래 절반이 물에 잠겨 있다.")));
		Content.Doors.Add(Door(TEXT("F6_602"), TEXT("F6"), TEXT("602"), TEXT("손잡이 아래까지 물때가 올라와 있다.")));
		Content.Doors.Add_GetRef(Door(TEXT("F6_603"), TEXT("F6"), TEXT("603"), TEXT("문 옆에 선반이 둘이다. 하나는 가슴 높이에, 하나는 물에 닿을 만큼 낮게 달려 있다."))).FakeSillFromDay = 9;
		// On the second day a flower lies at one end of 604's shelf: the worker's own, copied, and put where no flower goes.
		// 604 has one shelf and takes cargo that day, so the flower lies beside where the box is to go
		Content.Doors.Add_GetRef(Door(TEXT("F6_604"), TEXT("F6"), TEXT("604"), TEXT("우편함이 물 아래에 있다."))).ShelfFlowerFromDay = 10;
		Content.Doors.Add(Door(TEXT("F6_605"), TEXT("F6"), TEXT("605"), TEXT("문패가 문 위 가운데에 붙어 있다.")));
		Content.Doors.Add(Door(TEXT("F6_606"), TEXT("F6"), TEXT("606"), TEXT("선반 위에 마른 먼지가 쌓여 있다.")));
		Content.Doors.Add(Door(TEXT("F6_607"), TEXT("F6"), TEXT("607"), TEXT("문틈에서 물이 드나드는 소리가 난다.")));
		Content.Doors.Add_GetRef(Door(TEXT("F6_608"), TEXT("F6"), TEXT("608"), TEXT("문 옆에 선반이 둘이다. 하나는 가슴 높이에, 하나는 물에 닿을 만큼 낮게 달려 있다."))).FakeSillFromDay = 9;
		// floors 7 and 8: nine doors each, all hung when the building was finished, all with dust on the sill
		Content.Doors.Add(Door(TEXT("F7_701"), TEXT("F7"), TEXT("701"), TEXT("문턱의 먼지가 굳어 있다.")));
		Content.Doors.Add(Door(TEXT("F7_702"), TEXT("F7"), TEXT("702"), TEXT("문턱에 먼지가 고르게 앉아 있다.")));
		Content.Doors.Add(Door(TEXT("F7_703"), TEXT("F7"), TEXT("703"), TEXT("손잡이에 먼지가 앉아 있다. 문턱도 그렇다.")));
		Content.Doors.Add(Door(TEXT("F7_704"), TEXT("F7"), TEXT("704"), TEXT("문턱의 먼지에 발자국이 없다.")));
		Content.Doors.Add(Door(TEXT("F7_705"), TEXT("F7"), TEXT("705"), TEXT("문 아래 틈이 먼지로 메워져 있다.")));
		Content.Doors.Add(Door(TEXT("F7_706"), TEXT("F7"), TEXT("706"), TEXT("문턱에 먼지가 앉아 있다. 칠이 군데군데 일어났다.")));
		Content.Doors.Add(Door(TEXT("F7_707"), TEXT("F7"), TEXT("707"), TEXT("우유 투입구가 먼지로 막혀 있다.")));
		Content.Doors.Add(Door(TEXT("F7_708"), TEXT("F7"), TEXT("708"), TEXT("문턱에 먼지가 앉아 있다. 초인종 자리에 구멍만 있다.")));
		Content.Doors.Add(Door(TEXT("F7_709"), TEXT("F7"), TEXT("709"), TEXT("문패 위에도 먼지가 앉아 있다.")));
		Content.Doors.Add(Door(TEXT("F8_801"), TEXT("F8"), TEXT("801"), TEXT("문턱에 먼지가 고르게 앉아 있다.")));
		Content.Doors.Add(Door(TEXT("F8_802"), TEXT("F8"), TEXT("802"), TEXT("손잡이에 먼지가 앉아 있다. 문턱도 그렇다.")));
		Content.Doors.Add(Door(TEXT("F8_803"), TEXT("F8"), TEXT("803"), TEXT("문턱의 먼지에 발자국이 없다.")));
		Content.Doors.Add(Door(TEXT("F8_804"), TEXT("F8"), TEXT("804"), TEXT("문 아래 틈이 먼지로 메워져 있다.")));
		Content.Doors.Add(Door(TEXT("F8_805"), TEXT("F8"), TEXT("805"), TEXT("문턱에 먼지가 앉아 있다. 칠이 군데군데 일어났다.")));
		Content.Doors.Add(Door(TEXT("F8_806"), TEXT("F8"), TEXT("806"), TEXT("우유 투입구가 먼지로 막혀 있다.")));
		Content.Doors.Add(Door(TEXT("F8_807"), TEXT("F8"), TEXT("807"), TEXT("문턱에 먼지가 앉아 있다. 초인종 자리에 구멍만 있다.")));
		Content.Doors.Add(Door(TEXT("F8_808"), TEXT("F8"), TEXT("808"), TEXT("문패 위에도 먼지가 앉아 있다.")));
		Content.Doors.Add(Door(TEXT("F8_809"), TEXT("F8"), TEXT("809"), TEXT("문턱의 먼지가 굳어 있다.")));
		Content.Doors.Add(Door(TEXT("F6_609"), TEXT("F6"), TEXT("609"), TEXT("초인종이 물 아래에서 희미하게 빛난다.")));
		// floor 9: nothing is wrong with any door. That is what is wrong with floor 9
		Content.Doors.Add(Door(TEXT("F9_901"), TEXT("F9"), TEXT("901"), TEXT("문패가 반듯하다. 손잡이가 닦여 있다.")));
		Content.Doors.Add(Door(TEXT("F9_902"), TEXT("F9"), TEXT("902"), TEXT("현관 앞이 깨끗하다.")));
		Content.Doors.Add(Door(TEXT("F9_903"), TEXT("F9"), TEXT("903"), TEXT("우유 투입구가 닫혀 있다. 먼지가 없다.")));
		Content.Doors.Add(Door(TEXT("F9_904"), TEXT("F9"), TEXT("904"), TEXT("초인종 불이 꺼져 있다.")));
		Content.Doors.Add(Door(TEXT("F9_905"), TEXT("F9"), TEXT("905"), TEXT("문패가 반듯하다.")));
		Content.Doors.Add(Door(TEXT("F9_906"), TEXT("F9"), TEXT("906"), TEXT("손잡이가 닦여 있다.")));
		Content.Doors.Add(Door(TEXT("F9_907"), TEXT("F9"), TEXT("907"), TEXT("문 아래 틈이 고르다.")));
		Content.Doors.Add(Door(TEXT("F9_908"), TEXT("F9"), TEXT("908"), TEXT("현관 앞이 깨끗하다. 신발 자국도 없다.")));
		Content.Doors.Add(Door(TEXT("F9_909"), TEXT("F9"), TEXT("909"), TEXT("문패가 반듯하다. 손잡이가 닦여 있다.")));
		// floor 10: nine doors hung and finished, in a corridor that is not
		Content.Doors.Add(Door(TEXT("F10_1001"), TEXT("F10"), TEXT("1001"), TEXT("문짝에 푸른 보호 필름이 그대로 붙어 있다.")));
		Content.Doors.Add(Door(TEXT("F10_1002"), TEXT("F10"), TEXT("1002"), TEXT("손잡이에 비닐이 씌워져 있다.")));
		Content.Doors.Add(Door(TEXT("F10_1003"), TEXT("F10"), TEXT("1003"), TEXT("문틀 모서리에 흰 보호대가 남아 있다.")));
		Content.Doors.Add(Door(TEXT("F10_1004"), TEXT("F10"), TEXT("1004"), TEXT("문짝에 푸른 보호 필름이 그대로 붙어 있다.")));
		Content.Doors.Add(Door(TEXT("F10_1005"), TEXT("F10"), TEXT("1005"), TEXT("손잡이에 비닐이 씌워져 있다.")));
		Content.Doors.Add(Door(TEXT("F10_1006"), TEXT("F10"), TEXT("1006"), TEXT("문만 새것이다. 문틀 둘레의 벽은 맨 콘크리트다.")));
		Content.Doors.Add(Door(TEXT("F10_1007"), TEXT("F10"), TEXT("1007"), TEXT("문 아래 틈으로 콘크리트 가루가 밀려 나와 있다.")));
		Content.Doors.Add(Door(TEXT("F10_1008"), TEXT("F10"), TEXT("1008"), TEXT("문만 새것이다. 문틀 둘레의 벽은 맨 콘크리트다.")));
		Content.Doors.Add(Door(TEXT("F10_1009"), TEXT("F10"), TEXT("1009"), TEXT("호수판의 나사가 아직 반쯤만 조여져 있다.")));
		// the tenth door past 1009, which the board and the plan do not count: its plate is blank until the last day
		Content.Doors.Add_GetRef(Door(TEXT("F10_1010"), TEXT("F10"), TEXT("1010"), TEXT("문만 새것이다. 문틀 둘레의 벽은 맨 콘크리트다."))).PlateFromDay = 17;
		{
			FUnchangedDoorDefinition& Copy = Content.Doors.Add_GetRef(Door(TEXT("F6_X"), TEXT("F6"), TEXT("605"), TEXT("문패가 문 옆 벽에 붙어 있다.")));
			Copy.bOffPlan = true;
			Copy.MimicsDoorId = TEXT("F6_605");
			Copy.MimicFromDay = 9;
		}

		// Day 7 one, day 8 two: each looks like cargo that slipped out of somebody's hands.
		// The first is there from the first visit: the stair notice and the board's copied line are passed before it
		const auto Floating = [&Content](const TCHAR* BoxId, int32 FromDay)
		{
			FUnchangedDriftingBox& Box = Content.FloatingBoxes.AddDefaulted_GetRef();
			Box.BoxId = BoxId;
			Box.FloorId = TEXT("F5");
			Box.FromDay = FromDay;
		};
		Floating(TEXT("F5_BOX_A"), 7);
		Floating(TEXT("F5_BOX_B"), 8);
		// Sheets of paper on the water, from the second visit only: on the first, 09조's slip about one (EV-5-N6) is read
		// with nothing afloat. Every real record here hangs on a wall
		for (const TCHAR* PaperId : { TEXT("F5_PAPER_A"), TEXT("F5_PAPER_B"), TEXT("F5_PAPER_C"), TEXT("F5_PAPER_D"), TEXT("F5_PAPER_E"), TEXT("F5_PAPER_F"), TEXT("F5_PAPER_G") })
		{
			Floating(PaperId, 8);
			Content.FloatingBoxes.Last().bPaper = true;
		}

		// what floor 5's thing copies. A box on a sill before anyone delivered (505 on the first visit, 504 on the second);
		// on the second visit 505 and 507 have changed places behind plates that still say what they said, and 506 has
		// a second stand with no line on it
		for (FUnchangedDoorDefinition& Def : Content.Doors)
		{
			if (Def.DoorId == TEXT("F5_505"))
			{
				Def.SillBoxOnDay = 7;
				Def.TrueLabel = TEXT("507");
				Def.TrueLabelFromDay = 8;
			}
			else if (Def.DoorId == TEXT("F5_504"))
			{
				Def.SillBoxOnDay = 8;
			}
			else if (Def.DoorId == TEXT("F5_507"))
			{
				Def.TrueLabel = TEXT("505");
				Def.TrueLabelFromDay = 8;
			}
			else if (Def.DoorId == TEXT("F5_506"))
			{
				// The copied stand goes where it is most likely to be used: 506's own stand is a low one, under whenever the
				// water is high, and its door lets ripples out as well, so the taller dry stand beside it looks like the
				// sensible place. (Not at 502, whose own stand never goes under: nobody would have a reason to pick the copy)
				Def.FakeSillFromDay = 8;
			}
		}

		Content.Deliveries.Add(Delivery(TEXT("D-001"), 1, TEXT("F2"), TEXT("F2_203"), TEXT("C-201"), TEXT("작은 상자. 가볍다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-002"), 1, TEXT("F2"), TEXT("F2_201"), TEXT("C-202"), TEXT("서류 봉투. 수신인 칸이 비어 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-009"), 1, TEXT("F2"), TEXT("F2_205"), TEXT("C-205"), TEXT("우체국 소형 상자. 평범하다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-010"), 1, TEXT("F2"), TEXT("F2_206"), TEXT("C-206"), TEXT("종이 가방. 입구가 스테이플러로 막혀 있다.")));
		// day 2 mixes the two doors that matter with ordinary ones, so the player has to tell them apart
		Content.Deliveries.Add(Delivery(TEXT("D-003"), 2, TEXT("F2"), TEXT("F2_202"), TEXT("C-203"), TEXT("테이프로 여러 번 감은 상자. 안에서 무언가 구른다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-004"), 2, TEXT("F2"), TEXT("F2_204"), TEXT("C-204"), TEXT("수신인이 '204호 거주자'로만 적힌 소포.")));
		Content.Deliveries.Add(Delivery(TEXT("D-011"), 2, TEXT("F2"), TEXT("F2_207"), TEXT("C-207"), TEXT("우유 상자. 비어 있는 것처럼 가볍다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-012"), 2, TEXT("F2"), TEXT("F2_208"), TEXT("C-208"), TEXT("비닐에 싸인 우산 한 자루.")));
		Content.Deliveries.Add(Delivery(TEXT("D-013"), 2, TEXT("F2"), TEXT("F2_209"), TEXT("C-209"), TEXT("전구 상자. 보낸 사람이 관리실로 적혀 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-005"), 3, TEXT("F3"), TEXT("F3_303"), TEXT("C-301"), TEXT("젖은 종이 상자. 무겁다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-006"), 3, TEXT("F3"), TEXT("F3_301"), TEXT("C-302"), TEXT("끈으로 묶은 신문 뭉치.")));
		Content.Deliveries.Add(Delivery(TEXT("D-014"), 3, TEXT("F3"), TEXT("F3_305"), TEXT("C-305"), TEXT("모서리가 눌린 상자.")));
		Content.Deliveries.Add(Delivery(TEXT("D-015"), 3, TEXT("F3"), TEXT("F3_307"), TEXT("C-307"), TEXT("전단지 묶음. 받는 곳만 적혀 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-007"), 4, TEXT("F3"), TEXT("F3_302"), TEXT("C-303"), TEXT("작은 상자. 흔들면 소리가 없다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-008"), 4, TEXT("F3"), TEXT("F3_304"), TEXT("C-304"), TEXT("보낸 사람 칸이 긁혀 있는 봉투.")));
		Content.Deliveries.Add(Delivery(TEXT("D-016"), 4, TEXT("F3"), TEXT("F3_306"), TEXT("C-306"), TEXT("이름 칸이 지워진 택배 상자.")));
		Content.Deliveries.Add(Delivery(TEXT("D-017"), 4, TEXT("F3"), TEXT("F3_308"), TEXT("C-308"), TEXT("문풍지 한 묶음.")));
		Content.Deliveries.Add(Delivery(TEXT("D-018"), 4, TEXT("F3"), TEXT("F3_309"), TEXT("C-309"), TEXT("차갑게 식은 보온병 상자.")));
		// days 5 and 6: floor 4, reached only by the stairs
		Content.Deliveries.Add(Delivery(TEXT("D-019"), 5, TEXT("F4"), TEXT("F4_401"), TEXT("C-401"), TEXT("작은 상자. 받는 곳에 401이라고만 적혀 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-020"), 5, TEXT("F4"), TEXT("F4_403"), TEXT("C-403"), TEXT("신발 상자. 안이 비어 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-021"), 5, TEXT("F4"), TEXT("F4_405"), TEXT("C-405"), TEXT("끈이 풀린 운동화 한 켤레가 비닐에 들어 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-022"), 5, TEXT("F4"), TEXT("F4_406"), TEXT("C-406"), TEXT("두꺼운 봉투. 보낸 곳이 이 건물 관리실이다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-023"), 5, TEXT("F4"), TEXT("F4_408"), TEXT("C-408"), TEXT("페인트 한 통.")));
		Content.Deliveries.Add(Delivery(TEXT("D-024"), 6, TEXT("F4"), TEXT("F4_402"), TEXT("C-402"), TEXT("전단지 한 묶음. 날짜가 내일이다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-025"), 6, TEXT("F4"), TEXT("F4_404"), TEXT("C-404"), TEXT("문패만 한 크기의 납작한 상자.")));
		Content.Deliveries.Add(Delivery(TEXT("D-026"), 6, TEXT("F4"), TEXT("F4_407"), TEXT("C-407"), TEXT("구둣주걱 한 개.")));
		Content.Deliveries.Add(Delivery(TEXT("D-027"), 6, TEXT("F4"), TEXT("F4_409"), TEXT("C-409"), TEXT("신발 깔창 두 켤레.")));
		Content.Deliveries.Add(Delivery(TEXT("D-028"), 6, TEXT("F4"), TEXT("F4_401"), TEXT("C-410"), TEXT("어제와 같은 크기의 작은 상자.")));
		// the room number is gone from its label: it is left at no door and carried back down to the counter
		Content.Deliveries.Add_GetRef(Delivery(TEXT("D-039"), 6, TEXT("F4"), TEXT("None"), TEXT("C-411"), TEXT("송장에서 호수 자리만 긁혀 나간 상자."))).bLabelErased = true;

		// days 7 and 8: floor 5, where the water is. Day 7 has one door of each kind among plain ones;
		// day 8 has 506, which ripples and has a low sill, so both have to be right at once
		Content.Deliveries.Add(Delivery(TEXT("D-029"), 7, TEXT("F5"), TEXT("F5_501"), TEXT("C-501"), TEXT("비닐로 두 번 싼 상자.")));
		Content.Deliveries.Add(Delivery(TEXT("D-030"), 7, TEXT("F5"), TEXT("F5_502"), TEXT("C-502"), TEXT("수건 한 묶음. 보낸 곳이 이 건물 관리실이다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-031"), 7, TEXT("F5"), TEXT("F5_503"), TEXT("C-503"), TEXT("종이 상자. '물기 주의'라고 적혀 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-032"), 7, TEXT("F5"), TEXT("F5_505"), TEXT("C-505"), TEXT("장화 한 켤레. 받는 사람 칸이 비어 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-033"), 7, TEXT("F5"), TEXT("F5_509"), TEXT("C-509"), TEXT("제습제 한 상자.")));
		// floor 5: one door a day whose stand the water shows taken; its cargo goes back to the counter (EV-5-02 line 4)
		for (FUnchangedDelivery& D : Content.Deliveries)
		{
			if (D.DeliveryId == FName(TEXT("D-029")))
			{
				D.bMirroredBox = true;
			}
		}
		Content.Deliveries.Add(Delivery(TEXT("D-034"), 8, TEXT("F5"), TEXT("F5_504"), TEXT("C-504"), TEXT("마른 걸레 한 묶음.")));
		Content.Deliveries.Add(Delivery(TEXT("D-035"), 8, TEXT("F5"), TEXT("F5_506"), TEXT("C-506"), TEXT("종이 상자. 밑이 이미 젖어 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-036"), 8, TEXT("F5"), TEXT("F5_507"), TEXT("C-507"), TEXT("봉투. 주소가 물에 번져 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-037"), 8, TEXT("F5"), TEXT("F5_508"), TEXT("C-508"), TEXT("양동이 하나.")));
		Content.Deliveries.Last().bMirroredBox = true;
		Content.Deliveries.Add(Delivery(TEXT("D-038"), 8, TEXT("F5"), TEXT("F5_502"), TEXT("C-510"), TEXT("어제와 같은 수건 묶음.")));

		// days 9 and 10: floor 6. Day 9 has 605, which now exists twice, and 603 with its two shelves;
		// day 10 adds a box whose label is stuck on its side, a copy of someone's cargo that belongs at no door
		Content.Deliveries.Add(Delivery(TEXT("D-040"), 9, TEXT("F6"), TEXT("F6_601"), TEXT("C-601"), TEXT("비닐에 싼 종이 상자.")));
		Content.Deliveries.Add(Delivery(TEXT("D-041"), 9, TEXT("F6"), TEXT("F6_603"), TEXT("C-603"), TEXT("선반 받침 두 개.")));
		Content.Deliveries.Add(Delivery(TEXT("D-042"), 9, TEXT("F6"), TEXT("F6_605"), TEXT("C-605"), TEXT("문패만 한 크기의 납작한 상자.")));
		Content.Deliveries.Add(Delivery(TEXT("D-043"), 9, TEXT("F6"), TEXT("F6_607"), TEXT("C-607"), TEXT("고무장화 한 켤레.")));
		Content.Deliveries.Add(Delivery(TEXT("D-044"), 9, TEXT("F6"), TEXT("F6_609"), TEXT("C-609"), TEXT("방수 봉투. 안이 비어 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-045"), 10, TEXT("F6"), TEXT("F6_602"), TEXT("C-602"), TEXT("젖지 않게 테이프를 감은 상자.")));
		Content.Deliveries.Add(Delivery(TEXT("D-046"), 10, TEXT("F6"), TEXT("F6_604"), TEXT("C-604"), TEXT("우편물 한 묶음.")));
		Content.Deliveries.Add(Delivery(TEXT("D-047"), 10, TEXT("F6"), TEXT("F6_606"), TEXT("C-606"), TEXT("마른 걸레 한 묶음.")));
		Content.Deliveries.Add(Delivery(TEXT("D-048"), 10, TEXT("F6"), TEXT("F6_608"), TEXT("C-608"), TEXT("선반 받침 두 개. 어제 것과 같다.")));
		{
			// The copy of C-606: every word of its waybill is there, in the wrong boxes. The room number went in as the
			// sender, so it is read off the screen and the tablet, with no look at the box itself
			FUnchangedDelivery& Copied = Content.Deliveries.Add_GetRef(Delivery(TEXT("D-049"), 10, TEXT("F6"), TEXT("None"), TEXT("C-610"), TEXT("C-606과 똑같은 상자. 송장의 보내는 이 칸에 호수가 적혀 있고, 받는 곳 칸에 사람 이름이 적혀 있다.")));
			Copied.bLabelErased = true;
			Copied.LabelNote = TEXT("송장 칸이 뒤바뀐");
			Copied.Sender = TEXT("606호");
		}

		// Days 11 to 13: three doors on floor 7 and three on floor 8 each day. From here the waybills name a sender,
		// and the names are the leaders of teams that did not come back (10조 and below). Every day two of the six share a
		// sender, one of them for floor 8 (floor 8's rule: not two from one sender in a row), the last day twice
		{
			const auto Sent = [&Content](FUnchangedDelivery Def, int32 Team)
			{
				Def.Sender = UnchangedTeams::LeaderOf(Team);
				Content.Deliveries.Add(Def);
			};
			Sent(Delivery(TEXT("D-050"), 11, TEXT("F7"), TEXT("F7_701"), TEXT("C-701"), TEXT("테이프를 여러 겹 감았다. 테이프 안쪽에 머리카락이 몇 가닥 같이 감겨 있다.")), 1);
			Sent(Delivery(TEXT("D-051"), 11, TEXT("F7"), TEXT("F7_703"), TEXT("C-703"), TEXT("가볍다. 흔들면 안에서 종이 넘기는 소리가 나다가, 듣고 있는 걸 안 것처럼 멎는다.")), 2);
			Sent(Delivery(TEXT("D-052"), 11, TEXT("F7"), TEXT("F7_706"), TEXT("C-706"), TEXT("납작한 상자. 모서리가 안에서 밀어낸 것처럼 바깥으로 불룩하다. 식은 도시락 냄새가 난다.")), 3);
			Sent(Delivery(TEXT("D-053"), 11, TEXT("F8"), TEXT("F8_802"), TEXT("C-802"), TEXT("비닐에 싼 상자. 비닐 안쪽에 김이 서려 있다. 상자가 미지근하다.")), 2);
			Sent(Delivery(TEXT("D-054"), 11, TEXT("F8"), TEXT("F8_804"), TEXT("C-804"), TEXT("한 손에 들리는 작은 상자. 바닥이 손바닥만큼 축축하다. 손을 떼도 손자국이 그대로 남는다.")), 4);
			Sent(Delivery(TEXT("D-055"), 11, TEXT("F8"), TEXT("F8_807"), TEXT("C-807"), TEXT("길쭉한 상자. 한쪽이 무겁다. 들고 걸으면 무거운 쪽이 반 박자 늦게 따라온다.")), 5);
			Sent(Delivery(TEXT("D-056"), 12, TEXT("F7"), TEXT("F7_702"), TEXT("C-702"), TEXT("옆구리 틈으로 운동화 끈 한 가닥이 비어져 나와 있다. 매듭이 지어진 채다.")), 6);
			Sent(Delivery(TEXT("D-057"), 12, TEXT("F7"), TEXT("F7_705"), TEXT("C-705"), TEXT("상자 밑이 젖어 있다. 귀를 대면 안에서 물이 아주 작게 출렁인다.")), 7);
			Sent(Delivery(TEXT("D-058"), 12, TEXT("F7"), TEXT("F7_709"), TEXT("C-709"), TEXT("흔들면 안에서 무언가 한 짝이 구른다. 나머지 한 짝을 찾는 것처럼 한쪽 벽에만 부딪힌다.")), 8);
			Sent(Delivery(TEXT("D-059"), 12, TEXT("F8"), TEXT("F8_801"), TEXT("C-801"), TEXT("운동화 끈 한 가닥이 비어져 나와 있다. 702호 상자의 끈과 매듭이 같다. 끈 끝이 닳아 있다.")), 6);
			Sent(Delivery(TEXT("D-060"), 12, TEXT("F8"), TEXT("F8_803"), TEXT("C-803"), TEXT("한쪽만 물에 불어 부풀었다. 위로 떠 있던 쪽은 바싹 말라 있다.")), 9);
			Sent(Delivery(TEXT("D-061"), 12, TEXT("F8"), TEXT("F8_806"), TEXT("C-806"), TEXT("송장 서식이 6층 것과 같다. 보내는 이 칸의 글씨가 안쪽에서 번진 것처럼 젖어 있다.")), 10);
			Sent(Delivery(TEXT("D-062"), 13, TEXT("F7"), TEXT("F7_704"), TEXT("C-704"), TEXT("11일차 701호 상자와 같은 감은 법이다. 테이프 사이 머리카락이 그때보다 길다.")), 1);
			Sent(Delivery(TEXT("D-063"), 13, TEXT("F7"), TEXT("F7_707"), TEXT("C-707"), TEXT("축축하고 차다. 들 때마다 안에서 물을 한 모금씩 토해 낸다.")), 9);
			Sent(Delivery(TEXT("D-064"), 13, TEXT("F7"), TEXT("F7_708"), TEXT("C-708"), TEXT("길쭉한 상자. 무거운 쪽이 이제 들고 있는 손 쪽으로 기울어 온다.")), 5);
			Sent(Delivery(TEXT("D-065"), 13, TEXT("F8"), TEXT("F8_805"), TEXT("C-805"), TEXT("밑이 젖어 있다. 내려놓을 자리를 찾는 것처럼 손 안에서 한 번 미끄러진다.")), 9);
			Sent(Delivery(TEXT("D-066"), 13, TEXT("F8"), TEXT("F8_808"), TEXT("C-808"), TEXT("길쭉한 상자. 귀를 대면 안에서 숨을 참는 것처럼 조용하다.")), 5);
			Sent(Delivery(TEXT("D-067"), 13, TEXT("F8"), TEXT("F8_809"), TEXT("C-809"), TEXT("6층 송장 서식이다. 보내는 이 칸에 609라고 쓰다 만 자국이 있다.")), 10);
		}
		// Days 14 and 15: floor 9. Ordinary boxes, ordinary waybills. Two go to one door each day (heavy under, fragile
		// on top, both at once); one each day asks to be left at the office; day 15 hands out one box more than the list
		{
			const auto Mark = [&Content](FUnchangedDelivery Def, bool bHeavy, bool bFragile, bool bToCounter = false, bool bUnlisted = false)
			{
				Def.bHeavy = bHeavy;
				Def.bFragile = bFragile;
				Def.bToCounter = bToCounter;
				Def.bUnlisted = bUnlisted;
				Content.Deliveries.Add(Def);
			};
			Mark(Delivery(TEXT("D-068"), 14, TEXT("F9"), TEXT("F9_902"), TEXT("C-902"), TEXT("편지 봉투 묶음. 고무줄로 묶었다.")), false, false);
			Mark(Delivery(TEXT("D-069"), 14, TEXT("F9"), TEXT("F9_904"), TEXT("C-904"), TEXT("생수 묶음.")), true, false);
			Mark(Delivery(TEXT("D-070"), 14, TEXT("F9"), TEXT("F9_904"), TEXT("C-914"), TEXT("유리컵 세트.")), false, true);
			Mark(Delivery(TEXT("D-071"), 14, TEXT("F9"), TEXT("F9_906"), TEXT("C-906"), TEXT("얇은 상자. 가볍다.")), false, false);
			Mark(Delivery(TEXT("D-072"), 14, TEXT("F9"), TEXT("F9_908"), TEXT("C-908"), TEXT("책 두 권 크기의 상자.")), false, false, true);
			Mark(Delivery(TEXT("D-073"), 15, TEXT("F9"), TEXT("F9_901"), TEXT("C-901"), TEXT("수건 세트.")), false, false);
			Mark(Delivery(TEXT("D-074"), 15, TEXT("F9"), TEXT("F9_903"), TEXT("C-903"), TEXT("쌀 한 포대.")), true, false);
			Mark(Delivery(TEXT("D-075"), 15, TEXT("F9"), TEXT("F9_903"), TEXT("C-913"), TEXT("반찬 통 묶음.")), false, false);
			Mark(Delivery(TEXT("D-076"), 15, TEXT("F9"), TEXT("F9_905"), TEXT("C-905"), TEXT("액자 하나.")), false, true);
			Mark(Delivery(TEXT("D-077"), 15, TEXT("F9"), TEXT("F9_907"), TEXT("C-907"), TEXT("서류 봉투.")), false, false, true);
			Mark(Delivery(TEXT("D-078"), 15, TEXT("F9"), TEXT("F9_909"), TEXT("C-909"), TEXT("전구 상자.")), false, false);
			// the one nobody counted. Its waybill is in order: 906, which had a box yesterday
			Mark(Delivery(TEXT("D-079"), 15, TEXT("F9"), TEXT("F9_906"), TEXT("C-916"), TEXT("얇은 상자. 어제 906호 상자와 크기가 같다.")), false, false, false, true);
		}
		// Days 16 and 17: floor 10. One box to a door; each day's doors lie on both sides of where the finish stops that
		// day (after 1005, then after 1003), so some are lit by the ceiling and the rest by a work lamp. Day 17's 1005
		// has its number corrected in pen to 1007 (the printed one is right), and one box more is the worker's own
		Content.Deliveries.Add(Delivery(TEXT("D-080"), 16, TEXT("F10"), TEXT("F10_1002"), TEXT("C-1002"), TEXT("새 상자. 테이프가 한 줄이다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-081"), 16, TEXT("F10"), TEXT("F10_1004"), TEXT("C-1004"), TEXT("새 상자. 모서리가 하나도 눌리지 않았다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-082"), 16, TEXT("F10"), TEXT("F10_1007"), TEXT("C-1007"), TEXT("새 상자. 가볍다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-083"), 16, TEXT("F10"), TEXT("F10_1009"), TEXT("C-1009"), TEXT("새 상자. 송장이 반듯하게 붙어 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-084"), 17, TEXT("F10"), TEXT("F10_1001"), TEXT("C-1001"), TEXT("새 상자. 테이프가 한 줄이다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-085"), 17, TEXT("F10"), TEXT("F10_1003"), TEXT("C-1003"), TEXT("새 상자. 가볍다.")));
		Content.Deliveries.Add_GetRef(Delivery(TEXT("D-086"), 17, TEXT("F10"), TEXT("F10_1005"), TEXT("C-1005"), TEXT("새 상자. 송장의 받는 곳에 볼펜 자국이 있다."))).CorrectedDoorId = TEXT("F10_1007");
		Content.Deliveries.Add(Delivery(TEXT("D-087"), 17, TEXT("F10"), TEXT("F10_1006"), TEXT("C-1006"), TEXT("새 상자. 모서리가 하나도 눌리지 않았다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-088"), 17, TEXT("F10"), TEXT("F10_1008"), TEXT("C-1008"), TEXT("새 상자. 송장이 반듯하게 붙어 있다.")));
		{
			FUnchangedDelivery& Own = Content.Deliveries.Add_GetRef(Delivery(TEXT("D-089"), 17, TEXT("F10"), TEXT("F10_1010"), TEXT("C-1010"), TEXT("새 상자. 들어 보면 생각보다 무겁다.")));
			Own.Sender = TEXT("탐사 14조");
			Own.bOwnBox = true;
		}

		// days past the last one played do not exist
		Content.Deliveries.RemoveAll([&Content](const FUnchangedDelivery& D) { return D.Day > Content.LastDay; });

		// --- records: text lives in DT_UnchangedEvidence, placement stays here ---

		LoadEvidence(Content);
		// the company's guide is the only record nobody had to photograph. It repeats the elevator's and the stairs' rules,
		// so nobody rides or climbs before they could have read them; the office's own notices on the walls come in by camera
		Content.StartingEvidenceIds.Add(TEXT("EV-L-01"));

		// the lobby board is the building's: the office's notice to residents. The company's guide is only in the tablet
		Content.BoardPostings.Add(Posting(TEXT("F1_BOARD"), 1, TEXT("EV-L-05")));
		// inside every car, where the chime is heard
		Content.BoardPostings.Add(Posting(TEXT("EV_NOTICE"), 1, TEXT("EV-L-04"), false));
		// beside the lobby's stair door
		Content.BoardPostings.Add(Posting(TEXT("STAIR_NOTICE"), 1, TEXT("EV-L-06"), false));
		// floor 2's board never changes: a board that differs from yesterday's photo is always something's doing, from floor 3 on
		Content.BoardPostings.Add(Posting(TEXT("F2_BOARD"), 1, TEXT("EV-2-01")));
		Content.BoardPostings.Add(Posting(TEXT("F3_BOARD"), 3, TEXT("EV-3-01")));
		Content.BoardPostings.Add(Posting(TEXT("F3_BOARD"), 4, TEXT("EV-3-02"), false));
		Content.BoardPostings.Add(Posting(TEXT("F2_MAP"), 1, TEXT("EV-2-MAP"), false));
		Content.BoardPostings.Add(Posting(TEXT("F3_MAP"), 1, TEXT("EV-3-MAP"), false));
		Content.BoardPostings.Add(Posting(TEXT("F4_MAP"), 1, TEXT("EV-4-MAP"), false));
		// the second rule is gone from the first visit, without a trace: numbers 1, 3, 4. What it said is only in 06조's note
		Content.BoardPostings.Add(Posting(TEXT("F4_BOARD"), 5, TEXT("EV-4-02")));
		Content.BoardPostings.Add(Posting(TEXT("F5_MAP"), 1, TEXT("EV-5-MAP"), false));
		Content.BoardPostings.Add(Posting(TEXT("F5_BOARD"), 7, TEXT("EV-5-01")));
		// the same board as the water under it shows it: the office's own three lines and its closing line
		Content.BoardPostings.Add(Posting(TEXT("MIRROR5_BOARD"), 1, TEXT("EV-5-02"), false));
		// an ordinary notice to residents in both stairwells; floor 5's board has a copy of its one line
		// up from the first day floor 5 is worked: before that the landing's wall is bare, so the line the floor's board
		// copied from it cannot be read on the way to floor 4
		Content.BoardPostings.Add(Posting(TEXT("STAIR5_NOTICE"), 7, TEXT("EV-L-07"), false));
		// floor 6 has two boards side by side at the same height; only the office's own shows in the water
		Content.BoardPostings.Add(Posting(TEXT("F6_MAP"), 1, TEXT("EV-6-MAP"), false));
		Content.BoardPostings.Add(Posting(TEXT("F6_BOARD"), 9, TEXT("EV-6-01")));
		Content.BoardPostings.Add(Posting(TEXT("F6_BOARD2"), 9, TEXT("EV-6-02"), false));
		Content.BoardPostings.Add(Posting(TEXT("MIRROR6_BOARD"), 1, TEXT("EV-6-01"), false));
		// floors 7 and 8: the common notice on both, and each floor's own board beside it. Floor 7's has its false fourth line
		// from the first day; floor 8's true fourth line is there from the second
		Content.BoardPostings.Add(Posting(TEXT("F7_COMMON"), 11, TEXT("EV-78-01"), false));
		Content.BoardPostings.Add(Posting(TEXT("F8_COMMON"), 11, TEXT("EV-78-01"), false));
		Content.BoardPostings.Add(Posting(TEXT("F7_BOARD"), 11, TEXT("EV-7-01")));
		Content.BoardPostings.Add(Posting(TEXT("F8_BOARD"), 11, TEXT("EV-8-01")));
		Content.BoardPostings.Add(Posting(TEXT("F8_BOARD"), 12, TEXT("EV-8-02")));
		Content.BoardPostings.Add(Posting(TEXT("F9_BOARD"), 14, TEXT("EV-9-01")));
		Content.BoardPostings.Add(Posting(TEXT("F9_MAP"), 1, TEXT("EV-9-MAP"), false));
		Content.BoardPostings.Add(Posting(TEXT("F10_BOARD"), 16, TEXT("EV-10-01")));
		// the company's sheet beside the board: torn under its ninth line on day 16, whole on day 17 with the five lines the
		// player worked out that day already printed
		Content.BoardPostings.Add(Posting(TEXT("F10_PAPER"), 16, TEXT("EV-10-02"), false));
		Content.BoardPostings.Add(Posting(TEXT("F10_PAPER"), 17, TEXT("EV-10-03"), false));
		// the office's notice for the stairs, on the lobby board the day the elevator stops
		Content.BoardPostings.Add(Posting(TEXT("F1_BOARD"), 5, TEXT("EV-L-03")));

		Content.AfterReadNotes.Add(TEXT("EV-3-N5"), TEXT("보고 아래에 붙은 사진이 없다."));
		Content.AfterReadNotes.Add(TEXT("EV-5-N5"), TEXT("세 줄 가운데 돌아오지 않은 것은 한 줄이다."));
		Content.AfterReadNotes.Add(TEXT("EV-5-N6"), TEXT("사례 1 뒤에 적힌 것이 없다."));
		Content.AfterReadNotes.Add(TEXT("EV-5-N8"), TEXT("한 장에만 동그라미가 있다."));
		Content.AfterReadNotes.Add(TEXT("EV-5-C1"), TEXT("같은 줄만 적힌 종이가 벽에 열두 장 붙어 있다."));
		Content.AfterReadNotes.Add(TEXT("EV-8-N7"), TEXT("잉크가 두 가지다. 몇 글자만 붉다."));
		Content.AfterReadNotes.Add(TEXT("EV-8-N7G"), TEXT("초록 빛에서는 붉은 글자만 남는다."));
		// one photograph is all twelve; they stay where they hang, or the whole wall would empty at one press of the shutter
		Content.StaysOnWall.Add(TEXT("EV-5-C1"));
		Content.EvidenceImages.Add(TEXT("EV-5-N8"), TEXT("/Game/Unchanged/Art/Floor05/Textures/T_EV5N8_Photos_V3.T_EV5N8_Photos_V3"));
		// 13조's sketch of floor 7: a stand-in drawing from the real plan (Tools/map/make_13jo_map.py) until Astra's
		Content.EvidenceImages.Add(TEXT("EV-7-MAP"), TEXT("/Game/Unchanged/Data/Photos/T_EV7_Map13.T_EV7_Map13"));
		// floor 6's notes hang in pairs that say opposite things; the water under them tells which is whose
		for (const TCHAR* Real : { TEXT("EV-6-N1"), TEXT("EV-6-N2"), TEXT("EV-6-N3"), TEXT("EV-6-N4"), TEXT("EV-6-N7"), TEXT("EV-6-N9") })
		{
			Content.AfterReadNotes.Add(Real, TEXT("이 종이는 발밑의 물에 비친다."));
		}
		for (const TCHAR* Copy : { TEXT("EV-6-N2B"), TEXT("EV-6-N3B"), TEXT("EV-6-N4B"), TEXT("EV-6-C1"), TEXT("EV-6-C2") })
		{
			Content.AfterReadNotes.Add(Copy, TEXT("이 종이는 물에 비치지 않는다."));
		}

		// hidden words, then the one syllable per floor that is written wrong: 장 부 네 줄, and 지 우 고 on floors 7 to 9 (L7 to L9)
		{
			const auto Hidden = [&Content](const TCHAR* Id, int32 Floor, const TCHAR* EvidenceId, const TCHAR* Answer, const TCHAR* Wrong = TEXT(""))
			{
				FUnchangedHiddenText& Def = Content.HiddenTexts.AddDefaulted_GetRef();
				Def.Id = Id;
				Def.FloorNumber = Floor;
				Def.EvidenceId = EvidenceId;
				Def.Answer = Answer;
				Def.Wrong = Wrong;
			};
			Hidden(TEXT("H5_BOX"), 5, TEXT("EV-5-N1"), TEXT("뜬상자건지지마"));
			Hidden(TEXT("H6_MIRROR"), 6, TEXT("EV-6-N1"), TEXT("비친쪽이진짜"));
			Hidden(TEXT("H5_TWICE"), 5, TEXT("EV-5-N11"), TEXT("비친받침상자가있으면돌려줄"));
			Hidden(TEXT("L3"), 3, TEXT("EV-3-N5"), TEXT("장"), TEXT("쟝"));
			Hidden(TEXT("L4"), 4, TEXT("EV-4-T5"), TEXT("부"), TEXT("보"));
			Hidden(TEXT("L5"), 5, TEXT("EV-5-N1"), TEXT("네"), TEXT("녜"));
			Hidden(TEXT("L6"), 6, TEXT("EV-6-N2"), TEXT("줄"), TEXT("쥴"));
			// floor 7: 13조's letter, its paragraphs' first letters read from the end; and every third word of their second sheet
			Hidden(TEXT("H7_LAST"), 7, TEXT("EV-7-N8"), TEXT("넷째줄은거짓말"));
			Hidden(TEXT("H7_THIRD"), 7, TEXT("EV-7-N10"), TEXT("못박힌종이찍지마라"));
			Hidden(TEXT("L7"), 7, TEXT("EV-7-N8"), TEXT("지"), TEXT("쥐"));
			Hidden(TEXT("L8"), 8, TEXT("EV-8-N8"), TEXT("우"), TEXT("으"));
			Hidden(TEXT("L9"), 9, TEXT("EV-9-N2"), TEXT("고"), TEXT("거"));
			Hidden(TEXT("L10"), 10, TEXT("EV-10-N0"), TEXT("가"), TEXT("거"));
			// floor 10: 13조's report sheets, each read its own way, and day 17's letters
			Hidden(TEXT("H10_FOLD"), 10, TEXT("EV-10-N1"), TEXT("벽에그림자가둘이면그등말고다른등으로비추고둔다"));
			Hidden(TEXT("H10_INSERTED"), 10, TEXT("EV-10-N2"), TEXT("한문에등은하나만"));
			Hidden(TEXT("H10_THIRD"), 10, TEXT("EV-10-L1"), TEXT("이번엔미리안쪽으로다녀라"));
			Hidden(TEXT("H10_FIRST"), 10, TEXT("EV-10-L1"), TEXT("이미안다"));
			// floor 8: 11조's letter, read in the green lamp's light
			Hidden(TEXT("H8_GREEN"), 8, TEXT("EV-8-N7G"), TEXT("여덟층넷째는참"));
			// floor 7's chalk letters are on the walls, not in a record: the floor's board stands for "has walked floor 7".
			// Reading them is the player's to work out; this only owns up to it when it is written down
			Hidden(TEXT("H7_LEFT"), 7, TEXT("EV-7-01"), TEXT("어두울때뒤돌지마"));
		}

		Content.AfterReadNotes.Add(TEXT("EV-6-N5"), TEXT("이 종이는 발밑의 물에 비친다."));
		Content.AfterReadNotes.Add(TEXT("EV-6-N5B"), TEXT("이 종이는 물에 비치지 않는다."));
		Content.AfterReadNotes.Add(TEXT("EV-6-N6"), TEXT("이 종이는 발밑의 물에 비친다."));
		Content.AfterReadNotes.Add(TEXT("EV-6-N6B"), TEXT("이 종이는 물에 비치지 않는다."));

		// What the company had before the player was sent: every rule the player worked out, already in one list that was
		// never handed down. It reaches the tablet with the book, and nothing says what the two dates on it mean together
		{
			FUnchangedEvidence& Summary = Content.Evidence.AddDefaulted_GetRef();
			Summary.EvidenceId = UnchangedTeams::SummaryId;
			Summary.FoundAt = TEXT("회사 내부 문서");
			Summary.AppliesToFloor = TEXT("F1");
			Summary.Medium = EUnchangedEvidenceMedium::CompanyManual;
			Summary.ClaimedAuthor = TEXT("회사");
			Summary.ClaimedTime = TEXT("탐사 14조 배정 전");
			Summary.RawText = TEXT("현장 수칙 정리본\n취합 대상: 탐사 01조 ~ 13조\n취합 완료: 탐사 14조 배정 전\n배포: 하지 않음\n회수 담당: 탐사 14조\n\n[이동]  확인: 탐사 14조 · 매일\n1. 엘리베이터 도착음이 두 번 울리면 내리지 않는다.\n2. 한 계단으로 세 층 이상 오르지 않는다.\n3. 계단에서 뒤를 돌아보지 않는다.\n\n[2층]  확인: 탐사 14조 · 1·2일차\n1. 두기 전에 문을 두 번 두드린다. 대답을 들은 뒤에는 다시 두드리지 않는다.\n2. 화물은 문 앞에 둔다. 문을 열지 않는다.\n3. 문 아래로 불빛이 새는 동안에는 두지 않는다.\n4. 안에서 먼저 두드리면 대답하지 않는다. 그칠 때까지 문에 손대지 않는다.\n5. 안에서 대답하는 동안에는 내려놓지 않는다.\n\n[3층]  확인: 탐사 14조 · 3·4일차\n1. 문을 두드리지 않는다.\n2. 복도 불이 꺼지면 켜질 때까지 움직이지 않는다. 사진도 찍지 않는다.\n3. 불 켜진 문 앞에 두지 않는다.\n4. 젖은 매트를 밟지 않는다.\n5. 종이 넘기는 소리가 그친 뒤에 둔다.\n6. 발밑에서 풀 밟는 소리가 나는 동안에는 두지 않는다. 비상계단에 다녀온 뒤에 둔다.\n\n[4층]  확인: 탐사 14조 · 5·6일차\n1. 안내도에 없는 문에 손대지 않는다.\n2. 마지막 등이 꺼지기 전에 계단실로 나간다.\n3. 신발 코가 복도 쪽이면 두지 않는다.\n4. 등이 깜빡이는 동안에는 내려놓지 않는다.\n5. 호수가 지워진 화물은 카운터에 되돌린다.\n6. 신발이 한 짝뿐인 집에는 나머지 한 짝을 맞춰 놓은 뒤에 둔다.\n7. 걷는데 내 발소리가 나지 않으면 더 나아가지 않는다. 소리가 돌아올 때까지 물러난다.\n\n[5층]  확인: 탐사 14조 · 7·8일차\n1. 화물은 문 옆 받침 위에 둔다. 노란 선이 없는 받침에는 두지 않는다.\n2. 문 아래에서 물결이 번져 나오는 동안에는 두지 않는다.\n3. 받침이 물에 잠겨 있거나 이미 상자가 놓여 있으면 두지 않는다.\n4. 물에 뜬 상자와 종이는 건지지 않는다.\n5. 벽의 문패와 물에 비친 문패가 다르면 비친 쪽을 따른다.\n6. 물이 가운데로 모여들면, 물이 지나가는 길에 서 있지 않는다.\n7. 물에 비친 받침에 상자가 있으면 그 문에 두지 않고 카운터에 되돌린다.\n\n[6층]  확인: 탐사 14조 · 9·10일차\n1. 화물은 문 옆 선반 위에 둔다. 물에 내려놓지 않는다.\n2. 물이 벽의 빨간 줄을 넘으면 계단참으로 올라간다.\n3. 같은 것이 둘이면 물에 비치는 쪽이 진짜다.\n4. 같은 호수의 문이 둘이면 문패가 문 위 가운데에 붙은 쪽에 둔다.\n5. 물에 비친 내 모습이 발밑에 없는 동안에는 선반에 올리지 않는다.\n6. 송장의 보내는 이와 받는 곳이 뒤바뀐 화물은 카운터에 되돌린다.\n7. 선반이 둘인 문에서는 가슴 높이 선반에 둔다.\n8. 선반 위에 내가 지닌 것과 같은 것이 놓여 있으면 집지 않는다.");
			// floors 7 to 10 are in the list only when the run reaches them (-UnchangedLastDay); otherwise it would name days nobody worked
			if (Content.LastDay >= 13)
			{
				Summary.RawText += TEXT("\n\n[7층]  확인: 탐사 14조 · 11~13일차\n1. 발소리가 따라오면 돌아본다. 안쪽 계단에서도.\n2. 초록 불은 끄고 지나간다.\n3. 내려놓기 전에 뒤를 한 번 돌아본다.\n4. 새 발자국이 찍힌 길로는 되돌아가지 않는다.\n5. 못으로 박힌 종이는 찍지 않는다.\n6. 돌아봤을 때 발자국이 두 줄이면 한 번 더 돌아본다.\n7. 발자국이 올라간 안쪽 계단으로는 그날 오르지 않는다.\n8. 문 앞에 발자국이 먼저 와 있는 집에는 두지 않는다.\n9. 등이 꺼진 칸에서는 돌아보지 않는다.\n10. 13조의 지도에 없는 길로 들어서지 않는다.");
				Summary.RawText += TEXT("\n\n[8층]  확인: 탐사 14조 · 11~13일차\n1. 발소리가 따라오면 돌아본다. 안쪽 계단에서도.\n2. 초록 불은 끄고 지나간다. 빈손일 때는 꺼지지 않는다.\n3. 다리 위에서는 아래를 내려다보지 않는다.\n4. 다리는 화물을 든 채로만 건넌다.\n5. 누르지 않았는데 벨이 울린 집에는 다른 화물을 든 채로 두지 않는다.\n6. 새 발자국이 찍힌 길로는 되돌아가지 않는다.\n7. 못으로 박힌 종이는 찍지 않는다.\n8. 보내는 이가 같은 화물 둘은 이어서 두지 않는다.\n9. 올라온 안쪽 계단으로는 내려가지 않는다.\n10. 깜빡이는 초록 불은 바라보지 않는다.\n11. 골목을 뛰지 않는다.");
			}
			if (Content.LastDay >= 15)
			{
				Summary.RawText += TEXT("\n\n[9층]  확인: 탐사 14조 · 14·15일차\n1. 문을 두드리지 않는다.\n2. 배송 사진은 상자를 둔 뒤, 그 집 호수가 같이 나오게, 한 번만 찍는다.\n3. 배송하지 않는 집의 문은 찍지 않는다.\n4. 송장의 받는 곳을 확인하고 둔다.\n5. 목록에 없는 상자도 송장의 집에 둔다.\n6. 송장의 요청 사항대로 둔다.\n7. 무거운 상자는 아래에, 취급 주의는 맨 위에 쌓는다.\n8. 다녀간 집 문 앞에 다시 가지 않는다.\n9. 남의 집 문을 조사하지 않는다.\n10. 카메라를 든 채 복도를 걷지 않는다.");
			}
			if (Content.LastDay >= 17)
			{
				Summary.RawText += TEXT("\n\n[10층]  확인: 탐사 14조 · 16·17일차\n1. 엘리베이터 문이 닫혀 있는 동안 두지 않는다.\n2. 어두운 문 앞에는 작업등으로 비춘 뒤에 둔다.\n3. 전선이 꽂혀 있지 않은데 켜진 작업등에는 손대지 않는다.\n4. 화물을 둔 문을 비추던 작업등은 돌리지 않는다.\n5. 1010호 문은 작업등으로 비추지 않는다.\n6. 작업등 빛 속에 내 그림자가 없는 자리에는 두지 않는다.\n7. 게시판은 하루에 한 번만 읽는다.\n8. 벽에 그림자가 둘 지는 작업등으로는 비추고 두지 않는다.\n9. 한 문을 작업등 두 대로 비춘 채 두지 않는다.\n10. 송장의 호수가 볼펜으로 고쳐져 있으면 인쇄된 호수에 둔다.\n11. 내가 보낸 것 같은 화물은 어디에도 두지 않고 들고 현관으로 나간다.");
			}
			Summary.RawText += TEXT("\n\n확인 종료. 탐사 14조 귀환 처리 예정.");
		}

		// the lobby board on the last day: the office's first notice again, over the place the book is left
		Content.BoardPostings.Add(Posting(TEXT("F1_BOARD"), Content.LastDay, TEXT("EV-L-05")));

		WarnMissingEvidence(Content);
		return Content;
	}
}
