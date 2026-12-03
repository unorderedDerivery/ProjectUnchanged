// ProjectUnchanged - floor 10 (Docs/기획/확정_정리.md): the floor that copies the worker. Past where the finish stops
// the doors are dark and only the work lamps light them; what each lamp is on a given day is in UnchangedFloor10.h.
// Every rule here is judged on something done (a box set down, a lamp turned, a board opened), never on what is known

#include "UnchangedDeliverySubsystem.h"
#include "UnchangedFloor10.h"
#include "UnchangedWorkLamp.h"
#include "UnchangedInteractables.h"
#include "UnchangedRuleIds.h"
#include "ProjectUnchanged.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	const FName Floor10Id(TEXT("F10"));
	const FName Floor10Board(TEXT("F10_BOARD"));
	// the board as it reads the second time in a day: the same lines, and one under them
	const FName Floor10BoardAgain(TEXT("EV-10-01X"));
}

bool UUnchangedDeliverySubsystem::IsFloor10Door(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->FloorId == Floor10Id;
}

namespace
{
	int32 DoorNumberOf(const FUnchangedDoorDefinition* Door)
	{
		return Door ? FCString::Atoi(*Door->RoomLabel) - 1000 : 0;
	}
}

bool UUnchangedDeliverySubsystem::F10Judge(const FString& PlayerId, FName RuleId, FName DoorId, const FText& Message)
{
	if (!CanAct())
	{
		return false;
	}
	UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 10: %s broke %s at %s"), *PlayerId, *RuleId.ToString(), *DoorId.ToString());
	// what was done, as the notebook words it (UnchangedReview::GetConditions)
	static const TMap<FName, const TCHAR*> Keys =
	{
		{ UnchangedRuleId::CarDoorsOpen, TEXT("carShut") }, { UnchangedRuleId::DarkDoorLit, TEXT("darkUnlit") },
		{ UnchangedRuleId::NoCableLamp, TEXT("cablelessLamp") }, { UnchangedRuleId::KeepTheLight, TEXT("lightTaken") },
		{ UnchangedRuleId::NotTheTenth, TEXT("tenthLit") }, { UnchangedRuleId::OwnShadow, TEXT("noShadow") }, { UnchangedRuleId::Flicker, TEXT("flicker") },
		{ UnchangedRuleId::BoardOnce, TEXT("boardTwice") },
		{ UnchangedRuleId::OneLamp, TEXT("twoLamps") }, { UnchangedRuleId::PrintedNumber, TEXT("pennedDoor") },
		{ UnchangedRuleId::OwnBox, TEXT("ownBox") },
	};
	if (const TCHAR* const* Key = Keys.Find(RuleId))
	{
		NoteIncident(PlayerId, Floor10Id, DoorId, *Key, true, true);
	}
	ApplyHarm(PlayerId, RuleId, Floor10Id, DoorId, Message);
	OnStateChanged.Broadcast();
	return true;
}

TArray<AUnchangedWorkLamp*> UUnchangedDeliverySubsystem::F10LampsOn(int32 Door) const
{
	TArray<AUnchangedWorkLamp*> Out;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AUnchangedWorkLamp> It(World); It; ++It)
		{
			if (It->IsActiveLamp() && It->GetAimDoor() == Door)
			{
				Out.Add(*It);
			}
		}
	}
	return Out;
}

bool UUnchangedDeliverySubsystem::IsF10CarOpen() const
{
	// judged by the car's day out itself, not by how far its leaves have got: a car slow to open again after it was
	// away, or one still closing, is not what the board means by shut
	return !F10CarAway();
}

bool UUnchangedDeliverySubsystem::F10CarAway() const
{
	if (F10SteppedOutAt < 0.0 || CurrentDay < 15 || !GetWorld())
	{
		return false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	return F10AwayAt >= 0.0 && Now >= F10AwayAt && Now < F10AwayAt + UnchangedFloor10::CarAwayFor;
}

void UUnchangedDeliverySubsystem::F10HoldCar()
{
	if (F10AwayAt < 0.0 || !GetWorld())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (F10CarAway())
	{
		// away and called: it comes back, and that was its day out
		F10AwayAt = Now - UnchangedFloor10::CarAwayFor;
	}
	else if (Now < F10AwayAt)
	{
		F10AwayAt = FMath::Max(F10AwayAt, Now + UnchangedFloor10::CarHeldAfterCall);
	}
}

bool UUnchangedDeliverySubsystem::F10BeforePlacing(const FString& PlayerId, FName DoorId, const FUnchangedDelivery& Box)
{
	const int32 N = DoorNumberOf(FindDoor(DoorId));
	// company sheet 14: what seems to be one's own goes down at no door
	if (Box.bOwnBox)
	{
		return F10Judge(PlayerId, UnchangedRuleId::OwnBox, DoorId, LOCTEXT("HarmedOwnBoxDoor",
			"보내는 이 칸에 내 조가 적힌 상자를 문 앞에 내려놓았다. 상자가 바닥에 닿기 전에 무거워졌다. 허리가 접혔다가 펴졌다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	// board 4: nothing goes down while the car's doors are shut
	if (!IsF10CarOpen())
	{
		return F10Judge(PlayerId, UnchangedRuleId::CarDoorsOpen, DoorId, LOCTEXT("HarmedCarShut",
			"엘리베이터 문이 닫혀 있는 동안 상자를 내려놓았다. 복도 끝에서 칸이 이 층에 서는 소리가 났다. 문은 열리지 않았다. 손목이 차가워졌다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	const TArray<AUnchangedWorkLamp*> Lamps = F10LampsOn(N);
	// company sheet 12: one lamp to a door
	if (Lamps.Num() >= 2)
	{
		return F10Judge(PlayerId, UnchangedRuleId::OneLamp, DoorId, LOCTEXT("HarmedTwoLamps",
			"등 두 대가 비추는 문 앞에 상자를 내려놓았다. 벽에 그림자가 둘 졌고, 어느 쪽이 내 것인지 알 수 없었다. 손이 한 박자 늦게 따라왔다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	if (!UnchangedFloor10::IsDarkDoor(N, CurrentDay))
	{
		return false;
	}
	// board 5: a dark door is lit by a work lamp first
	if (Lamps.IsEmpty())
	{
		return F10Judge(PlayerId, UnchangedRuleId::DarkDoorLit, DoorId, LOCTEXT("HarmedDarkDoor",
			"어두운 문 앞에 상자를 내려놓았다. 어둠 속에서 상자를 받아 가는 손이 먼저 닿았다. 손등이 차가워졌다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	// board 9: in this light the worker has no shadow
	if (Lamps[0]->GetNoShadowDoor() == N)
	{
		return F10Judge(PlayerId, UnchangedRuleId::OwnShadow, DoorId, LOCTEXT("HarmedNoShadow",
			"내 그림자가 없는 자리에서 상자를 내려놓았다. 상자의 그림자 옆 벽이 사람 하나만큼 어두워졌다가 밝아졌다. 발목이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	// company sheet 11: this light keeps breaking off
	if (Lamps[0]->GetFlickerDoor() == N)
	{
		return F10Judge(PlayerId, UnchangedRuleId::Flicker, DoorId, LOCTEXT("HarmedFlicker",
			"깜빡이는 빛으로 상자를 내려놓았다. 빛이 끊긴 사이에 상자를 받는 손이 닿았고, 빛이 돌아왔을 때는 없었다. 손목이 차가워졌다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	return false;
}

void UUnchangedDeliverySubsystem::F10NoteSafePlacing(FUnchangedObservation& Obs, FName DoorId, const FUnchangedDelivery& Box) const
{
	// a box that went down on floor 10 broke none of the rules F10BeforePlacing judges: what could be seen there, said as not so
	const int32 N = DoorNumberOf(FindDoor(DoorId));
	const TArray<AUnchangedWorkLamp*> Lamps = F10LampsOn(N);
	Obs.Conditions.Add(TEXT("carShut"), TEXT("false"));
	if (Lamps.Num() == 1)
	{
		Obs.Conditions.Add(TEXT("twoLamps"), TEXT("false"));
	}
	if (UnchangedFloor10::IsDarkDoor(N, CurrentDay))
	{
		Obs.Conditions.Add(TEXT("darkUnlit"), TEXT("false"));
		Obs.Conditions.Add(TEXT("noShadow"), TEXT("false"));
		Obs.Conditions.Add(TEXT("flicker"), TEXT("false"));
	}
	if (!Box.CorrectedDoorId.IsNone())
	{
		Obs.Conditions.Add(TEXT("pennedDoor"), TEXT("false"));
	}
}

void UUnchangedDeliverySubsystem::F10AfterPlacing(FName DoorId)
{
	// board 7: the lamp whose light the box went down in stays on it
	const TArray<AUnchangedWorkLamp*> Lamps = F10LampsOn(DoorNumberOf(FindDoor(DoorId)));
	if (Lamps.Num() == 1)
	{
		F10LitBoxes.Add(DoorId, Lamps[0]);
	}
}

bool UUnchangedDeliverySubsystem::F10AtPennedDoor(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDelivery* Penned = Deliveries.FindByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.CorrectedDoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
	});
	if (!Penned)
	{
		return false;
	}
	// company sheet 13: the printed number is the one to go by
	return F10Judge(PlayerId, UnchangedRuleId::PrintedNumber, DoorId, FText::Format(LOCTEXT("HarmedPenned",
		"{0} 상자를 볼펜으로 고친 호수의 문 앞에 내려놓았다. 문 안쪽에서 볼펜으로 무언가를 긋는 소리가 났다. 손가락이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."), FText::FromName(Penned->CargoId)));
}

bool UUnchangedDeliverySubsystem::F10TurnLamp(const FString& PlayerId, AUnchangedWorkLamp* Lamp)
{
	if (!Lamp || !CanAct())
	{
		return false;
	}
	// board 6: the lamp with its cable lying loose is not touched
	if (Lamp->IsFake())
	{
		F10Judge(PlayerId, UnchangedRuleId::NoCableLamp, NAME_None, LOCTEXT("HarmedNoCable",
			"전선이 빠진 작업등의 손잡이를 잡았다. 머리가 먼저 내 쪽으로 돌아왔다. 빛이 눈을 덮었다가 걷혔다.\n꽃 한 송이가 시들었다."));
		return false;
	}
	// board 7: turned off a box set down in its light
	for (auto It = F10LitBoxes.CreateIterator(); It; ++It)
	{
		if (It.Value().Get() == Lamp)
		{
			const FName Door = It.Key();
			It.RemoveCurrent();
			F10Judge(PlayerId, UnchangedRuleId::KeepTheLight, Door, LOCTEXT("HarmedKeepLight",
				"상자를 비추던 등을 돌렸다. 빛이 비킨 자리에서 상자가 끌려가는 소리가 났다. 손끝이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다."));
			break;
		}
	}
	return true;
}

void UUnchangedDeliverySubsystem::F10LeftOnTenth(const FString& PlayerId, AUnchangedWorkLamp* Lamp)
{
	// board 8: the tenth door's number is not one this floor has
	F10Judge(PlayerId, UnchangedRuleId::NotTheTenth, TEXT("F10_1010"), LOCTEXT("HarmedTenthLit",
		"열째 문을 비춘 채 등에서 손을 뗐다. 빛 속에서 문이 안쪽으로 한 뼘 밀렸다. 무릎이 꺾였다가 펴졌다.\n꽃 한 송이가 시들었다."));
}

FName UUnchangedDeliverySubsystem::OpenBoard(const FString& PlayerId, FName BoardId)
{
	const FName Record = ResolveBoard(BoardId);
	if (BoardId != Floor10Board || Record.IsNone())
	{
		return Record;
	}
	// board 10: read once a day. The second time it is longer by a line, and that costs a flower
	bool bAlready = false;
	F10BoardRead.Add(PlayerId, &bAlready);
	if (!bAlready)
	{
		return Record;
	}
	F10Judge(PlayerId, UnchangedRuleId::BoardOnce, NAME_None, LOCTEXT("HarmedBoardTwice",
		"게시판을 다시 읽었다. 끝에 없던 줄이 하나 붙어 있었다. 눈 안쪽이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다."));
	return FindEvidence(Floor10BoardAgain) ? Floor10BoardAgain : Record;
}

#undef LOCTEXT_NAMESPACE
