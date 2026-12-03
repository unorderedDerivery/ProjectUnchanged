// ProjectUnchanged - floor 9 (Docs/기획/확정_정리.md): an ordinary floor whose rules are a courier's manners, and
// the messages that come under the company's heading while the tablet has no service. What sends them is never said:
// they are helpful, and right

#include "UnchangedDeliverySubsystem.h"
#include "UnchangedFloorRules.h"
#include "UnchangedRuleIds.h"
#include "UnchangedTeams.h"
#include "ProjectUnchanged.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	const FName Floor9Id(TEXT("F9"));
	// the photo owed for a box is owed until the worker is this far from its door
	constexpr float PhotoOwedCm = 500.0f;
	// a door is left once the worker is this far from it
	constexpr float LeftDoorCm = 300.0f;
	// The camera is not carried up along the corridor: this far from where it was raised is walking with it. Stepping
	// back to get a box and its plate in one frame stays well inside
	constexpr float CameraWalkCm = 300.0f;
	// time to read the message that says so, the first time the camera comes up
	constexpr double CameraToldGraceSeconds = 8.0;
}

bool UUnchangedDeliverySubsystem::IsFloor9Door(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->FloorId == Floor9Id;
}

bool UUnchangedDeliverySubsystem::F9Judge(const FString& PlayerId, FName RuleId, FName DoorId, const FText& Message)
{
	if (!CanAct() || !FindFloor(Floor9Id))
	{
		return false;
	}
	UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 9: %s broke %s at %s"), *PlayerId, *RuleId.ToString(), *DoorId.ToString());
	// what was done, as the notebook words it
	static const TMap<FName, const TCHAR*> Keys =
	{
		{ UnchangedRuleId::PhotoAfterPlacing, TEXT("noPhoto") }, { UnchangedRuleId::PlateInPhoto, TEXT("plateOut") },
		{ UnchangedRuleId::OneShutter, TEXT("secondShutter") }, { UnchangedRuleId::NotOthersDoors, TEXT("othersDoor") },
		{ UnchangedRuleId::NoPeeking, TEXT("peeked") }, { UnchangedRuleId::NoCameraWalking, TEXT("cameraWalk") },
	};
	if (const TCHAR* const* Key = Keys.Find(RuleId))
	{
		NoteIncident(PlayerId, Floor9Id, DoorId, *Key, true, true);
	}
	ApplyHarm(PlayerId, RuleId, Floor9Id, DoorId, Message);
	return true;
}

void UUnchangedDeliverySubsystem::HeadOfficeSay(const FString& PlayerId, const TCHAR* Key, const FText& Message)
{
	bool bSaid = false;
	F9Said.Add(PlayerId + TEXT("|") + Key, &bSaid);
	if (!bSaid)
	{
		Say(PlayerId, EUnchangedSpeaker::HeadOffice, Message);
	}
}

TArray<FName> UUnchangedDeliverySubsystem::F9GuideDoors(bool bLeftOnly) const
{
	// the doors the list sends a box to today, in the order of their numbers: what the guide walks the worker along
	TArray<FName> Doors;
	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day == CurrentDay && !D.bUnlisted && !D.bToCounter && !D.DoorId.IsNone()
			&& (!bLeftOnly || D.Status != EUnchangedDeliveryStatus::Delivered))
		{
			Doors.AddUnique(D.DoorId);
		}
	}
	Doors.Sort([this](FName A, FName B)
	{
		const FUnchangedDoorDefinition* DA = FindDoor(A);
		const FUnchangedDoorDefinition* DB = FindDoor(B);
		return (DA ? DA->RoomLabel : A.ToString()) < (DB ? DB->RoomLabel : B.ToString());
	});
	return Doors;
}

FText UUnchangedDeliverySubsystem::F9GuideArrival() const
{
	TArray<FString> Labels;
	for (const FName DoorId : F9GuideDoors(false))
	{
		const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
		Labels.Add((Door ? Door->RoomLabel : DoorId.ToString()) + TEXT("호"));
	}
	return FText::Format(LOCTEXT("HO_Arrive", "9층 배송을 시작하십시오. 오늘 배송은 {0}입니다. 화물을 두고, 호수와 화물이 함께 보이게 한 장만 찍으면 안전합니다. 배송한 호수에는 다시 배송하지 마십시오."),
		FText::FromString(FString::Join(Labels, TEXT(", "))));
}

void UUnchangedDeliverySubsystem::F9GuideNext(const FString& PlayerId, FName DoneDoor)
{
	// said once a door's box is down and photographed: the next door the list has left, or, with none left, the office
	const TArray<FName> Left = F9GuideDoors(true);
	FText Message;
	FString Key;
	if (Left.Num() > 0)
	{
		const FUnchangedDoorDefinition* Next = FindDoor(Left[0]);
		Message = FText::Format(LOCTEXT("HO_Next", "확인했습니다. 다음은 {0}호입니다."), FText::FromString(Next ? Next->RoomLabel : Left[0].ToString()));
		Key = TEXT("next|") + DoneDoor.ToString();
	}
	else
	{
		const FUnchangedDelivery* Counter = Deliveries.FindByPredicate([&](const FUnchangedDelivery& D)
		{
			return D.Day == CurrentDay && D.bToCounter && D.Status != EUnchangedDeliveryStatus::Delivered && !D.bReturnedToCounter;
		});
		if (!Counter)
		{
			return;
		}
		const FUnchangedDoorDefinition* Door = FindDoor(Counter->DoorId);
		Message = FText::Format(LOCTEXT("HO_ToCounter", "확인했습니다. {0}호 화물은 관리실에 반납해야 합니다. 1층으로 내려가십시오."), FText::FromString(Door ? Door->RoomLabel : Counter->DoorId.ToString()));
		Key = TEXT("toCounter");
	}
	// the first one can be asked back, and answers who is asking
	if (!F9Said.Contains(PlayerId + TEXT("|shot")))
	{
		F9Said.Add(PlayerId + TEXT("|") + Key);
		HeadOfficeAsk(PlayerId, TEXT("shot"), Message, LOCTEXT("HO_ShotOk", "확인"), LOCTEXT("HO_ShotWho", "누구십니까?"), 1, LOCTEXT("HO_ShotWhoReply", "회사입니다."));
		return;
	}
	HeadOfficeSay(PlayerId, *Key, Message);
}

void UUnchangedDeliverySubsystem::HeadOfficeAsk(const FString& PlayerId, const TCHAR* Key, const FText& Message, const FText& AnswerA, const FText& AnswerB, int32 ReplyIndex, const FText& Reply)
{
	HeadOfficeAskBoth(PlayerId, Key, Message, AnswerA, AnswerB, ReplyIndex == 0 ? Reply : FText::GetEmpty(), ReplyIndex == 1 ? Reply : FText::GetEmpty());
}

void UUnchangedDeliverySubsystem::HeadOfficeAskBoth(const FString& PlayerId, const TCHAR* Key, const FText& Message, const FText& AnswerA, const FText& AnswerB, const FText& ReplyA, const FText& ReplyB)
{
	if (F9Said.Contains(PlayerId + TEXT("|") + Key))
	{
		return;
	}
	HeadOfficeSay(PlayerId, Key, Message);
	FHeadOfficeQuestion& Question = F9Questions.Add(PlayerId);
	Question.Key = Key;
	Question.Message = Message;
	Question.Answers[0] = AnswerA;
	Question.Answers[1] = AnswerB;
	Question.Replies[0] = ReplyA;
	Question.Replies[1] = ReplyB;
	OnStateChanged.Broadcast();
}

bool UUnchangedDeliverySubsystem::IsOffline(const FString& PlayerId) const
{
	const FUnchangedFloorDefinition* Floor = FindFloor(GetPlayerFloor(PlayerId));
	return Floor && Floor->FloorNumber >= 9;
}

bool UUnchangedDeliverySubsystem::GetHeadOfficeQuestion(const FString& PlayerId, FText& OutMessage, FText& OutAnswerA, FText& OutAnswerB) const
{
	const FHeadOfficeQuestion* Question = IsOffline(PlayerId) ? F9Questions.Find(PlayerId) : nullptr;
	if (!Question)
	{
		return false;
	}
	OutMessage = Question->Message;
	OutAnswerA = Question->Answers[0];
	OutAnswerB = Question->Answers[1];
	return true;
}

void UUnchangedDeliverySubsystem::AnswerHeadOffice(const FString& PlayerId, int32 Answer)
{
	FHeadOfficeQuestion Question;
	if (Answer < 0 || Answer > 1 || !F9Questions.RemoveAndCopyValue(PlayerId, Question))
	{
		return;
	}
	UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 9: %s answered %s"), *PlayerId, *Question.Answers[Answer].ToString());
	// with no service the answer never leaves the tablet, and is shown so. The reply comes all the same
	Say(PlayerId, IsOffline(PlayerId) ? EUnchangedSpeaker::ReplyUnsent : EUnchangedSpeaker::Reply, Question.Answers[Answer]);
	F9Said.Add(PlayerId + TEXT("|") + Question.Key + TEXT(".answered"));
	if (!Question.Replies[Answer].IsEmpty())
	{
		Say(PlayerId, EUnchangedSpeaker::HeadOffice, Question.Replies[Answer]);
	}
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::F9AfterPlacing(const FString& PlayerId, FName DoorId)
{
	F9PhotoOwed.Add(PlayerId, DoorId);
	bool bOldDoor = false;
	F9PlacedDoors.Add(PlayerId + TEXT("|") + DoorId.ToString(), &bOldDoor);
	const bool bNewDoor = !bOldDoor;

	// Day 14: the three that weigh on the last ride come one at a door, as a box is set down at it, from the second door
	// on (the first has the photo's message). Read there, not in passing between two boxes
	if (CurrentDay == 14 && bNewDoor)
	{
		const int32 Stood = ++F9DoorsStood.FindOrAdd(PlayerId);
		UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 9: %s set a box down at %s, door %d of the day"), *PlayerId, *DoorId.ToString(), Stood);
		if (Stood == 2)
		{
			// The one question whose reply is to the answer that was not picked. The picked one stays on the screen above
			// it, still "being sent"
			const FText NoReturn = LOCTEXT("HO_ReviewReply", "10층 이상 배정 조의 귀환 기록은 없습니다.");
			HeadOfficeAskBoth(PlayerId, TEXT("review"), LOCTEXT("HO_Review", "14조 대원 평가: 수칙 준수 양호. 위층 배정을 재검토합니다."),
				LOCTEXT("HO_ReviewAsk", "재검토 요청"), LOCTEXT("HO_ReviewOk", "확인"),
				FText::Format(LOCTEXT("HO_ReviewCrossA", "확인 감사합니다. {0}"), NoReturn), FText::Format(LOCTEXT("HO_ReviewCrossB", "재검토 요청을 접수했습니다. {0}"), NoReturn));
		}
		else if (Stood == 3)
		{
			HeadOfficeSay(PlayerId, TEXT("tenth"), LOCTEXT("HO_Tenth", "10층 배정 시 대원 본인 확인이 어려울 수 있습니다."));
		}
		else if (Stood == 4)
		{
			HeadOfficeAsk(PlayerId, TEXT("offer"), LOCTEXT("HO_Offer", "14조 회수 임무는 금일부로 완료 처리할 수 있습니다. 10층 배정은 취소됩니다."),
				LOCTEXT("HO_OfferAsk", "완료 처리 조건"), LOCTEXT("HO_OfferOk", "확인"), 0, LOCTEXT("HO_OfferReply", "완료 처리 시 1층 장부의 14조 대원 기록은 삭제됩니다. 별도 조치는 필요 없습니다."));
		}
	}

	// what is still to go today, counting only the list the tablet shows
	int32 Done = 0, Listed = 0;
	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day == CurrentDay && !D.bUnlisted)
		{
			++Listed;
			Done += D.Status == EUnchangedDeliveryStatus::Delivered ? 1 : 0;
		}
	}
	// kept to what it was told and not hurt: it is told so, as a count
	if (CurrentDay == 13 && Done == 2 && Flowers == MaxFlowers)
	{
		HeadOfficeSay(PlayerId, TEXT("noharm"), LOCTEXT("HO_NoHarm", "안내에 따른 배송 2건. 부상 없음."));
	}
	if (CurrentDay == 13 && Done == Listed)
	{
		HeadOfficeSay(PlayerId, TEXT("done14"), LOCTEXT("HO_Done14", "금일 배송 완료. 이 메시지는 회사에 보고되지 않습니다."));
	}
}

void UUnchangedDeliverySubsystem::NoteFloor9DoorDistance(const FString& PlayerId, FName DoorId, float Distance)
{
	if (!CanAct() || GetPlayerFloor(PlayerId) != Floor9Id)
	{
		return;
	}
	const FString Key = PlayerId + TEXT("|") + DoorId.ToString();

	// walked away from a box without its photo
	if (Distance > PhotoOwedCm && F9PhotoOwed.FindRef(PlayerId) == DoorId)
	{
		F9PhotoOwed.Remove(PlayerId);
		F9Judge(PlayerId, UnchangedRuleId::PhotoAfterPlacing, DoorId, LOCTEXT("HarmedPhotoAfter", "사진을 찍지 않고 상자 곁을 떠났다. 등 뒤에서 셔터 소리가 한 번 났다. 뒷목이 뻣뻣해졌다가 풀렸다.\n꽃 한 송이가 시들었다."));
	}
	if (Distance > LeftDoorCm && F9PlacedDoors.Contains(Key))
	{
		F9LeftDoors.Add(Key);
	}

	// Close enough to read the plate: what the offline tablet says before it could go wrong. Every hint is right, and comes once
	if (Distance < 150.0f)
	{
		const bool bForToday = Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D) { return D.Day == CurrentDay && D.DoorId == DoorId; });
		if (!bForToday && CurrentDay == 13 && !IsCarryingFor(PlayerId, DoorId))
		{
			HeadOfficeSay(PlayerId, TEXT("others"), LOCTEXT("HO_Others", "해당 세대는 금일 배송이 없습니다. 촬영하지 마십시오."));
			HeadOfficeSay(PlayerId, TEXT("peek"), LOCTEXT("HO_Peek", "세대 안을 살피지 마십시오."));
		}
	}
}

void UUnchangedDeliverySubsystem::NoteWaybillsRead(const FString& PlayerId)
{
	if (CountCarried(PlayerId) > 0)
	{
		F9WaybillsRead.Add(PlayerId);
	}

}

void UUnchangedDeliverySubsystem::NoteInElevator(const FString& PlayerId, int32 CarFloor)
{
	if (CarFloor != 9 || CurrentDay != 14 || !CanAct() || F9RideOffered.Contains(PlayerId) || !RodeDownWith.IsEmpty())
	{
		return;
	}
	// everything the list sends to a door of this floor is down, as the guide led. What the waybill sends to the office
	// downstairs may still be in hand, and so may the box the list does not have
	bool bAny = false;
	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day != CurrentDay || D.bToCounter || D.bUnlisted)
		{
			continue;
		}
		bAny = true;
		if (D.Status != EUnchangedDeliveryStatus::Delivered)
		{
			return;
		}
	}
	if (!bAny)
	{
		return;
	}
	F9RideOffered.Add(PlayerId);
	// nobody else is in the car
	HeadOfficeSay(PlayerId, TEXT("ride"), LOCTEXT("HO_Ride", "완료 처리를 원하시면 열림 버튼을 눌러 주십시오. 탑승 인원이 남았습니다."));
}

bool UUnchangedDeliverySubsystem::AcceptRide(const FString& PlayerId)
{
	if (!F9RideOffered.Contains(PlayerId) || !RodeDownWith.IsEmpty() || !CanAct())
	{
		return false;
	}
	RodeDownWith = PlayerId;
	F9Questions.Remove(PlayerId);
	UE_LOG(LogProjectUnchanged, Log, TEXT("Floor 9: %s pressed the door-open button when asked"), *PlayerId);
	OnStateChanged.Broadcast();
	return true;
}

void UUnchangedDeliverySubsystem::RideDeparted(const FString& PlayerId, int32 FromFloor)
{
	if (FromFloor == 9 && F9RideOffered.Contains(PlayerId) && RodeDownWith.IsEmpty())
	{
		HeadOfficeSay(PlayerId, TEXT("rideNo"), LOCTEXT("HO_RideNo", "다음 배정일에 다시 안내하겠습니다."));
	}
}

void UUnchangedDeliverySubsystem::NoteFloor9Camera(const FString& PlayerId, bool bRaised, const FVector& Location)
{
	if (!bRaised || !CanAct() || GetPlayerFloor(PlayerId) != Floor9Id)
	{
		// lowered, or off the floor: the next raise is measured afresh
		F9CameraFrom.Remove(PlayerId);
		F9CameraJudged.Remove(PlayerId);
		return;
	}

	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (!F9CameraFrom.Contains(PlayerId))
	{
		F9CameraFrom.Add(PlayerId, Location);
		if (!F9Said.Contains(PlayerId + TEXT("|camWalk")))
		{
			F9CameraToldAt.Add(PlayerId, Now);
			HeadOfficeSay(PlayerId, TEXT("camWalk"), LOCTEXT("HO_CamWalk", "촬영은 배송 완료 확인에 한합니다. 이동 중에는 카메라를 내리십시오."));
		}
	}

	// it is told before it can go wrong: nothing is judged while the message is being read, and what was walked in
	// that time is not held against the worker
	if (const double* ToldAt = F9CameraToldAt.Find(PlayerId); ToldAt && Now - *ToldAt < CameraToldGraceSeconds)
	{
		F9CameraFrom.Add(PlayerId, Location);
		return;
	}
	if (!F9CameraJudged.Contains(PlayerId) && FVector::Dist2D(F9CameraFrom.FindRef(PlayerId), Location) > CameraWalkCm)
	{
		F9CameraJudged.Add(PlayerId);
		F9Judge(PlayerId, UnchangedRuleId::NoCameraWalking, NAME_None, LOCTEXT("HarmedCameraWalk", "카메라를 든 채 복도를 걸었다. 화면 속 복도가 한 걸음 늦게 따라왔다. 손목이 저렸다가 풀렸다.\n꽃 한 송이가 시들었다."));
	}
}

#undef LOCTEXT_NAMESPACE
