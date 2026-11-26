// ProjectUnchanged - floor 9 (Docs/기획/9-10층_기획서.html): an ordinary floor whose rules are a courier's manners, and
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
		{ UnchangedRuleId::UnlistedToo, TEXT("unlisted") },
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

	// another box for this door still in hand: it is to go down now, not on a second visit
	const bool bMoreHere = Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.DoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId && !D.bToCounter;
	});
	if (bMoreHere)
	{
		HeadOfficeSay(PlayerId, TEXT("oneVisit"), LOCTEXT("HO_OneVisit", "이 세대 화물이 하나 더 있습니다. 다녀간 집 문 앞에는 다시 가지 마십시오."));
	}

	// Day 15: the three that weigh on the last ride come one at a door, as a box is set down at it, from the second door
	// on (the first has the photo's message). Read there, not in passing between two boxes
	if (CurrentDay == 15 && bNewDoor)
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
	if (CurrentDay == 14 && Done == 2 && Flowers == MaxFlowers)
	{
		HeadOfficeSay(PlayerId, TEXT("noharm"), LOCTEXT("HO_NoHarm", "안내에 따른 배송 2건. 부상 없음."));
	}
	// the box the list does not have: said here at the latest, if the question about the count was never answered
	if (CurrentDay == 15 && !F9Said.Contains(PlayerId + TEXT("|count.answered")) && Deliveries.ContainsByPredicate([&](const FUnchangedDelivery& U)
	{
		return U.bUnlisted && U.Day == CurrentDay && U.Status == EUnchangedDeliveryStatus::Carrying && U.AssignedPlayer == PlayerId;
	}))
	{
		HeadOfficeSay(PlayerId, TEXT("unlisted"), LOCTEXT("HO_Unlisted", "목록에 없는 화물도 송장의 세대에 두십시오."));
	}
	if (CurrentDay == 14 && Done == Listed)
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
		const bool bCarrying = IsCarryingFor(PlayerId, DoorId);
		if (bCarrying)
		{
			HeadOfficeSay(PlayerId, TEXT("photo"), LOCTEXT("HO_Photo", "배송 완료 사진은 상자를 둔 뒤, 상자와 호수가 함께 나오게, 한 번만 찍으십시오."));
			int32 HereCount = 0;
			bool bHeavy = false, bFragile = false;
			for (const FUnchangedDelivery& D : Deliveries)
			{
				if (D.Day == CurrentDay && D.DoorId == DoorId)
				{
					++HereCount;
					bHeavy |= D.bHeavy;
					bFragile |= D.bFragile;
				}
			}
			// said while walking past the door too, so it names the door
			const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
			if (Door && HereCount >= 2 && (bHeavy || bFragile))
			{
				HeadOfficeSay(PlayerId, TEXT("stack"), FText::Format(LOCTEXT("HO_Stack", "{0}호는 무거운 화물부터 두십시오. 취급 주의 화물은 맨 위입니다."), FText::FromString(Door->RoomLabel)));
			}
		}
		else if (!bForToday && CurrentDay == 14)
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

	// Day 15, on floor 9, with one box more in hand than the list has: the only thing it says that is not so. The counter
	// downstairs gave the true number; the hint that follows either answer is right
	if (CurrentDay != 15 || !IsOffline(PlayerId) || F9Said.Contains(PlayerId + TEXT("|count")))
	{
		return;
	}
	int32 Listed = 0, Got = 0;
	bool bExtraInHand = false;
	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day == CurrentDay)
		{
			++Got;
			Listed += D.bUnlisted ? 0 : 1;
			bExtraInHand |= D.bUnlisted && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
		}
	}
	if (bExtraInHand)
	{
		const FText Hint = LOCTEXT("HO_Unlisted", "목록에 없는 화물도 송장의 세대에 두십시오.");
		HeadOfficeAskBoth(PlayerId, TEXT("count"), FText::Format(LOCTEXT("HO_Count", "금일 수령 화물은 {0}건입니다."), Listed),
			LOCTEXT("HO_CountOk", "확인"), FText::Format(LOCTEXT("HO_CountNo", "{0}건을 받았습니다"), Got),
			Hint, FText::Format(LOCTEXT("HO_CountReply", "수령 기록은 {0}건입니다. {1}"), Listed, Hint));
	}
}

void UUnchangedDeliverySubsystem::NoteInElevator(const FString& PlayerId, int32 CarFloor)
{
	if (CarFloor != 9 || CurrentDay != 15 || !CanAct() || F9RideOffered.Contains(PlayerId) || !RodeDownWith.IsEmpty())
	{
		return;
	}
	// everything that goes to a door of this floor is down, the box the list did not have too. What the waybill sends
	// to the office downstairs may still be in hand
	bool bAny = false;
	for (const FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day != CurrentDay || D.bToCounter)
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
