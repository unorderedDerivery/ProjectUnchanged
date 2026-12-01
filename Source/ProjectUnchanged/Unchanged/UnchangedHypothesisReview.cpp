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
		if (H.KnockCount == UnchangedReview::KnockedAny ? Facts.KnockCount < 1 : H.KnockCount >= 0 && Facts.KnockCount != H.KnockCount)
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

	/** Every other condition the hypothesis names was logged for this event and was as it says */
	bool MeetsFlags(const FUnchangedObservation& Obs, const FUnchangedHypothesis& H)
	{
		for (const TPair<FName, bool>& Flag : H.Flags)
		{
			if (ReadFlag(Obs, *Flag.Key.ToString()) != (Flag.Value ? EUnchangedSlot::Yes : EUnchangedSlot::No))
			{
				return false;
			}
		}
		return true;
	}

	/** The event says something about every condition the hypothesis names */
	bool LogsFlags(const FUnchangedObservation& Obs, const FUnchangedHypothesis& H)
	{
		for (const TPair<FName, bool>& Flag : H.Flags)
		{
			if (ReadFlag(Obs, *Flag.Key.ToString()) == EUnchangedSlot::Unspecified)
			{
				return false;
			}
		}
		return H.Flags.Num() > 0;
	}

	bool HasCondition(const FUnchangedHypothesis& H)
	{
		return H.KnockCount >= 0 || H.KnockCount == UnchangedReview::KnockedAny || H.DoorLit != EUnchangedSlot::Unspecified || H.Reply != EUnchangedReplySlot::Unspecified
			|| H.WatchedByPartner != EUnchangedSlot::Unspecified || H.Flags.Num() > 0;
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

	/** The hypothesis's conditions as the start of a sentence: "204호에서 세 번 두드리고 문 아래가 밝을 때" */
	FString SayConditions(const FUnchangedHypothesis& H)
	{
		TArray<FString> Parts;
		const TArray<FString> Rooms = UnchangedReview::CleanRoomLabels(H.RoomLabels);
		if (Rooms.Num() > 0)
		{
			Parts.Add(FString::Join(Rooms, TEXT("호, ")) + TEXT("호에서"));
		}
		switch (H.KnockCount)
		{
		case -1: break;
		case UnchangedReview::KnockedAny: Parts.Add(TEXT("문을 두드리고")); break;
		case 0: Parts.Add(TEXT("두드리지 않고")); break;
		case 1: Parts.Add(TEXT("한 번 두드리고")); break;
		case 2: Parts.Add(TEXT("두 번 두드리고")); break;
		case 3: Parts.Add(TEXT("세 번 두드리고")); break;
		default: Parts.Add(FString::Printf(TEXT("%d번 두드리고"), H.KnockCount)); break;
		}
		if (H.DoorLit != EUnchangedSlot::Unspecified)
		{
			Parts.Add(H.DoorLit == EUnchangedSlot::Yes ? TEXT("문 아래가 밝을 때") : TEXT("문 아래가 어두울 때"));
		}
		switch (H.Reply)
		{
		case EUnchangedReplySlot::None: Parts.Add(TEXT("안에서 대답이 없을 때")); break;
		case EUnchangedReplySlot::Ongoing: Parts.Add(TEXT("안에서 두드려 오는 중에")); break;
		case EUnchangedReplySlot::Ended: Parts.Add(TEXT("안쪽 소리가 그친 뒤에")); break;
		default: break;
		}
		if (H.WatchedByPartner != EUnchangedSlot::Unspecified)
		{
			Parts.Add(H.WatchedByPartner == EUnchangedSlot::Yes ? TEXT("동료가 보는 앞에서") : TEXT("동료가 안 볼 때"));
		}
		for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
		{
			if (const bool* Flag = H.Flags.Find(Condition.Key))
			{
				// the labels are written as states, not clauses, so they are quoted rather than bent into the sentence
				Parts.Add(FString::Printf(TEXT("'%s'인 때에"), *Flag ? Condition.Yes : Condition.No));
			}
		}
		return FString::Join(Parts, TEXT(" "));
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
	TConstArrayView<FCondition> GetConditions()
	{
		// keys are the ones the delivery subsystem writes into FUnchangedObservation::Conditions
		static const FCondition Conditions[] =
		{
			{ TEXT("readingHeard"), TEXT("종이소리"), TEXT("문 안에서 종이 넘기는 소리가 남"), TEXT("종이 넘기는 소리가 그침"), TEXT("안에서 종이 넘기는 소리가 났다."), 3, 0 },
			{ TEXT("matWet"), TEXT("젖은매트"), TEXT("매트가 젖어 있음"), TEXT("매트가 말라 있음"), TEXT("젖은 매트를 밟았다."), 3, 0 },
			{ TEXT("lightsOut"), TEXT("정전"), TEXT("복도 불이 나감(정전)"), TEXT("복도 불이 켜져 있음"), TEXT("복도 불이 나가 있었다."), 3, 0 },
			{ TEXT("grassSteps"), TEXT("풀소리"), TEXT("내 발밑에서 풀 밟는 소리가 남"), TEXT("풀 밟는 소리가 그침(비상계단에 다녀옴)"), TEXT("발밑에서 풀 밟는 소리가 나고 있었다."), 3, 0 },
			{ TEXT("shoesOut"), TEXT("신발바깥"), TEXT("신발이 바깥(복도) 쪽으로 돌아가 있음"), TEXT("신발이 문 쪽 그대로 놓여 있음"), TEXT("신발 코가 복도 쪽이었다."), 4, 0 },
			{ TEXT("onPlan"), TEXT("안내도에있음"), TEXT("안내도에 있는 문"), TEXT("안내도에 없는 문"), TEXT(""), 4, 6 },
			{ TEXT("oneShoe"), TEXT("신발한짝"), TEXT("문 앞 신발이 한 짝뿐"), TEXT("문 앞 신발이 두 짝 다 있음"), TEXT("문 앞에 신발이 한 짝뿐이었다."), 4, 0 },
			{ TEXT("lampsBlinking"), TEXT("등깜빡임"), TEXT("등이 깜빡이는 중"), TEXT("등의 깜빡임이 멎음"), TEXT("등이 깜빡이고 있었다."), 4, 0 },
			{ TEXT("silentSteps"), TEXT("발소리없음"), TEXT("걷는데 내 발소리가 나지 않음"), TEXT("내 발소리가 남"), TEXT("걷는데 내 발소리가 나지 않았다."), 4, 0 },
			{ TEXT("labelErased"), TEXT("송장이상"), TEXT("송장이 이상한 화물(호수가 지워졌거나 옆면에 붙음)"), TEXT("송장이 멀쩡한 화물"), TEXT("송장이 이상한 화물이었다."), 4, 6 },
			{ TEXT("ripples"), TEXT("물결"), TEXT("문 아래에서 물결이 일어 번져 나옴"), TEXT("문 아래 물결이 멎음"), TEXT("문 아래에서 물결이 나오고 있었다."), 5, 0 },
			{ TEXT("sillUnder"), TEXT("받침잠김"), TEXT("받침이 물에 잠김"), TEXT("받침이 물 밖에 있음"), TEXT("받침이 물에 잠겨 있었다."), 5, 0 },
			{ TEXT("boxOnSill"), TEXT("먼저놓인상자"), TEXT("받침에 다른 상자가 이미 있음"), TEXT("받침에 다른 상자가 없음"), TEXT("받침에 상자가 먼저 놓여 있었다."), 5, 0 },
			{ TEXT("swell"), TEXT("밀려오는물"), TEXT("솟은 물이 지나갈 때 복도에 서 있음"), TEXT("솟은 물이 지나갈 때 복도 끝 막다른 곳에 들어가 있음"), TEXT("솟은 물이 몸을 치고 지나갔다."), 5, 0 },
			{ TEXT("plateMismatch"), TEXT("문패다름"), TEXT("벽과 물의 문패가 다름"), TEXT("벽과 물의 문패가 같음"), TEXT("벽의 문패와 물에 비친 문패가 달랐다."), 5, 0 },
			{ TEXT("sillLine"), TEXT("받침선"), TEXT("노란 선이 있는 받침"), TEXT("선이 없는 받침"), TEXT(""), 5, 0 },
			{ TEXT("pickedFromWater"), TEXT("물에서주움"), TEXT("물에 떠 있는 것을 주움"), TEXT("물에 떠 있는 것을 그대로 두고 지나감"), TEXT("물에 떠 있는 것을 주웠다."), 5, 0 },
			{ TEXT("lowShelf"), TEXT("낮은선반"), TEXT("낮은 선반에 올림(무릎 높이, 물에 닿는 선반)"), TEXT("가슴 높이의 높은 선반에 올림"), TEXT("낮은 선반에 올렸다."), 6, 0 },
			{ TEXT("placedInWater"), TEXT("물에내려놓음"), TEXT("선반 없이 화물을 바닥의 물에 바로 내려놓음"), TEXT("화물을 바닥의 물에 내려놓지 않음"), TEXT("화물을 물에 내려놓았다."), 6, 0 },
			{ TEXT("reflectionAway"), TEXT("비친모습떠남"), TEXT("물에 비친 내 모습이 발밑을 떠나 다른 곳에 있음"), TEXT("물에 비친 내 모습이 발밑에 그대로 있음"), TEXT("물에 비친 내 모습이 발밑에 없었다."), 6, 0 },
			{ TEXT("waterOverLine"), TEXT("빨간줄넘음"), TEXT("물이 빨간 줄을 넘음"), TEXT("물이 빨간 줄 아래에 있음"), TEXT("물이 빨간 줄을 넘어 있었다."), 6, 0 },
			{ TEXT("tookShelfFlower"), TEXT("선반꽃집음"), TEXT("선반 위의 꽃을 집음"), TEXT("선반 위의 꽃을 그대로 둠"), TEXT("선반 위의 꽃을 집었다."), 6, 0 },
			// Floors 7 to 9. The first of each pair is what the floor's rule warns of, so that a memory of it says
			// what went wrong; the second is the same moment done the other way, put in other words than a plain "not"
			{ TEXT("followerIgnored"), TEXT("뒤발소리무시"), TEXT("발소리가 따라오는데 그냥 걸어감"), TEXT("발소리가 따라오면 멈춰서 돌아봄"), TEXT("따라오는 발소리에 돌아보지 않았다."), 7, 8 },
			{ TEXT("greenLit"), TEXT("초록불켜진채"), TEXT("초록 불이 켜진 채로 그 밑을 지나감"), TEXT("초록 불을 바라봐 끈 뒤에 지나감"), TEXT("초록 불을 끄지 않고 그 밑을 지나갔다."), 7, 8 },
			{ TEXT("nailedPhoto"), TEXT("못박힌종이촬영"), TEXT("못으로 박힌 종이를 촬영함"), TEXT("못으로 박힌 종이를 읽기만 함"), TEXT("못으로 박힌 종이를 찍었다."), 7, 8 },
			{ TEXT("backOverPrints"), TEXT("발자국되밟음"), TEXT("발자국이 찍힌 길로 되돌아감"), TEXT("발자국을 피해 다른 길로 돌아감"), TEXT("발자국이 찍힌 길로 되돌아갔다."), 7, 8 },
			{ TEXT("noLookBack"), TEXT("돌아보지않고둠"), TEXT("뒤를 돌아보지 않고 화물을 내려놓음"), TEXT("화물을 내려놓기 전에 뒤를 돌아봄"), TEXT("뒤를 돌아보지 않고 내려놓았다."), 7, 0 },
			{ TEXT("printsAtDoor"), TEXT("문앞발자국"), TEXT("문 앞에 발자국이 먼저 와 있음"), TEXT("문 앞에 발자국이 없음"), TEXT("문 앞에 발자국이 먼저 와 있었다."), 7, 0 },
			{ TEXT("twoRows"), TEXT("발자국두줄"), TEXT("발자국이 두 줄인데 한 번만 돌아보고 걸음"), TEXT("발자국이 두 줄일 때 한 번 더 돌아봄"), TEXT("발자국이 두 줄인데 다시 돌아보지 않았다."), 7, 0 },
			{ TEXT("printedStair"), TEXT("발자국계단"), TEXT("발자국이 찍힌 계단으로 오름"), TEXT("발자국이 없는 다른 계단으로 오름"), TEXT("발자국이 올라간 계단으로 올랐다."), 7, 0 },
			{ TEXT("darkCell"), TEXT("어두운칸돌아봄"), TEXT("어두울 때(등이 꺼진 칸에서) 뒤를 돌아봄"), TEXT("밝을 때(등이 켜진 칸에서) 뒤를 돌아봄"), TEXT("어두운 칸에서 돌아봤다."), 7, 0 },
			{ TEXT("offMap"), TEXT("지도없는길"), TEXT("지도에 없는 지름길로 들어섬"), TEXT("지도에 있는 길로만 다님"), TEXT("지도에 없는 길로 들어섰다."), 7, 0 },
			{ TEXT("bridgeEmpty"), TEXT("빈손다리"), TEXT("빈손으로 다리를 건넘"), TEXT("화물을 든 채 다리를 건넘"), TEXT("빈손으로 다리를 건넜다."), 8, 0 },
			{ TEXT("sameSender"), TEXT("같은발신인연속"), TEXT("보내는 이가 같은 화물을 이어서 둠"), TEXT("보내는 이가 다른 화물을 사이에 끼워 둠"), TEXT("앞에 둔 화물과 보내는 이가 같았다."), 8, 0 },
			{ TEXT("bellNotLast"), TEXT("벨집먼저"), TEXT("벨이 울린 집부터 먼저 배송함"), TEXT("벨이 울린 집에 그날 맨 나중에 둠"), TEXT("벨이 울린 집에 먼저 두었다."), 8, 0 },
			{ TEXT("downWayUp"), TEXT("올라온계단내려감"), TEXT("올라온 계단으로 다시 내려감"), TEXT("올라온 계단과 다른 계단으로 내려감"), TEXT("올라온 계단으로 내려갔다."), 8, 0 },
			{ TEXT("blinkingGreen"), TEXT("깜빡초록불봄"), TEXT("깜빡이는 초록 불을 바라보고 서 있음"), TEXT("깜빡이는 초록 불을 피해 돌아감"), TEXT("깜빡이는 초록 불을 바라봤다."), 8, 0 },
			{ TEXT("running"), TEXT("골목뜀"), TEXT("골목에서 뜀"), TEXT("골목을 걸어서 감"), TEXT("골목에서 뛰었다."), 8, 0 },
			{ TEXT("noPhoto"), TEXT("사진안찍고떠남"), TEXT("화물을 두고 사진을 찍지 않은 채 떠남"), TEXT("화물을 둔 뒤 그 문을 사진으로 찍음"), TEXT("사진을 찍지 않고 상자 곁을 떠났다."), 9, 0 },
			{ TEXT("plateOut"), TEXT("호수없는사진"), TEXT("배송 사진에 호수가 빠짐"), TEXT("상자와 호수가 한 장에 나오게 찍음"), TEXT("사진에 호수가 나오지 않았다."), 9, 0 },
			{ TEXT("secondShutter"), TEXT("같은문두번찍음"), TEXT("같은 문 앞에서 사진을 두 번 찍음(셔터를 두 번 누름)"), TEXT("한 문에 사진을 한 장만 찍음"), TEXT("같은 문 앞에서 한 번 더 찍었다."), 9, 0 },
			{ TEXT("othersDoor"), TEXT("배송없는문촬영"), TEXT("배송이 없는 집의 문을 찍음"), TEXT("배송이 있는 집의 문만 찍음"), TEXT("배송이 없는 집 문을 찍었다."), 9, 0 },
			{ TEXT("waybillUnread"), TEXT("송장안읽음"), TEXT("송장을 확인하지 않고 둠"), TEXT("송장을 확인한 뒤에 둠"), TEXT("송장을 확인하지 않고 두었다."), 9, 0 },
			{ TEXT("requestIgnored"), TEXT("요청무시"), TEXT("관리실에 맡기라는 상자를 문 앞에 둠(송장의 요청을 무시함)"), TEXT("송장의 요청대로 상자를 관리실로 가져감"), TEXT("송장의 요청과 다르게 문 앞에 두었다."), 9, 0 },
			{ TEXT("stackWrong"), TEXT("쌓는순서틀림"), TEXT("쌓는 순서가 틀림(무거운 것이 위, 또는 깨지는 것이 아래)"), TEXT("쌓는 순서가 맞음(무거운 것이 아래, 깨지는 것이 맨 위)"), TEXT("쌓는 순서가 틀렸다."), 9, 0 },
			{ TEXT("secondVisit"), TEXT("두번방문"), TEXT("같은 집에 두 번 찾아감"), TEXT("한 집의 화물을 한 번에 다 둠"), TEXT("같은 집에 두 번 찾아갔다."), 9, 0 },
			{ TEXT("peeked"), TEXT("문살핌"), TEXT("문을 가까이 들여다보거나 조사함"), TEXT("문을 살피지 않고 지나감"), TEXT("문을 가까이 들여다봤다."), 9, 0 },
			{ TEXT("cameraWalk"), TEXT("카메라들고걸음"), TEXT("카메라를 든 채 복도를 걸음"), TEXT("카메라를 내리고 걸음"), TEXT("카메라를 든 채 복도를 걸었다."), 9, 0 },
			{ TEXT("unlisted"), TEXT("목록없는상자"), TEXT("목록에 없는 상자를 든 채 층을 떠남(가지고 내려감)"), TEXT("목록에 없는 상자도 문 앞에 둠"), TEXT("목록에 없는 상자를 든 채 층을 떠났다."), 9, 0 },
			{ TEXT("carShut"), TEXT("엘리베이터닫힘"), TEXT("엘리베이터 문이 닫혀 있을 때(엘리베이터가 떠나 있을 때) 둠"), TEXT("엘리베이터 문이 열려 있을 때 둠"), TEXT("엘리베이터 문이 닫혀 있었다."), 10, 0 },
			{ TEXT("darkUnlit"), TEXT("어두운문안비춤"), TEXT("어두운 문 앞에 작업등으로 비추지 않고 둠"), TEXT("어두운 문을 작업등으로 비춘 뒤에 둠"), TEXT("어두운 문을 작업등으로 비추지 않았다."), 10, 0 },
			{ TEXT("cablelessLamp"), TEXT("전선빠진등"), TEXT("전선이 빠졌는데 켜진 작업등을 잡음"), TEXT("전선이 꽂힌 작업등만 돌림"), TEXT("전선이 빠진 작업등을 잡았다."), 10, 0 },
			{ TEXT("lightTaken"), TEXT("빛거둠"), TEXT("상자를 둔 문을 비추던 작업등을 돌림(빛을 거둠)"), TEXT("상자를 둔 문의 작업등은 그대로 둠"), TEXT("상자를 비추던 작업등을 돌렸다."), 10, 0 },
			{ TEXT("tenthLit"), TEXT("열째문비춤"), TEXT("이 층에 없는 호수의 문(열째 문, 1010호)을 작업등으로 비춘 채 떠남"), TEXT("열째 문(1010호)은 비추지 않고 이 층의 문만 비춤"), TEXT("열째 문을 비춘 채 등에서 떠났다."), 10, 0 },
			{ TEXT("noShadow"), TEXT("내그림자없음"), TEXT("작업등 빛 속에서 내 그림자가 지지 않는 자리에 둠"), TEXT("작업등 빛 속에 내 그림자가 지는 자리에 둠"), TEXT("빛 속에 내 그림자가 없었다."), 10, 0 },
			{ TEXT("boardTwice"), TEXT("게시판두번"), TEXT("같은 날 게시판을 두 번 읽음"), TEXT("게시판은 하루에 한 번만 읽음"), TEXT("그날 게시판을 다시 읽었다."), 10, 0 },
			{ TEXT("twoShadows"), TEXT("그림자둘"), TEXT("벽에 그림자가 둘 지는 작업등으로 비추고 둠"), TEXT("그림자가 하나만 지는 다른 작업등으로 바꿔 비추고 둠"), TEXT("벽에 그림자가 둘 졌다."), 10, 0 },
			{ TEXT("twoLamps"), TEXT("등두대"), TEXT("한 문을 작업등 두 대로 함께 비추고 둠(등 두 대)"), TEXT("한 문을 작업등 한 대로만 비추고 둠"), TEXT("작업등 두 대가 그 문을 비추고 있었다."), 10, 0 },
			{ TEXT("pennedDoor"), TEXT("고친호수"), TEXT("볼펜으로 고친 호수의 문에 둠"), TEXT("송장에 인쇄된 호수의 문에 둠"), TEXT("볼펜으로 고친 호수의 문에 두었다."), 10, 0 },
			{ TEXT("ownBox"), TEXT("내것같은상자"), TEXT("내가 보낸 것 같은 상자(보내는 이가 내 조)를 문이나 카운터에 둠"), TEXT("내가 보낸 것 같은 상자를 들고 현관으로 나감"), TEXT("내 조가 보낸 상자를 내려놓았다."), 10, 0 },
		};
		return Conditions;
	}

	bool Contradicts(const FUnchangedHypothesis& A, const FUnchangedHypothesis& B)
	{
		const auto Known = [](const FUnchangedHypothesis& H) { return H.Predicted == EUnchangedOutcome::Delivered || H.Predicted == EUnchangedOutcome::Harmed; };
		if (A.FloorId != B.FloorId || !Known(A) || !Known(B) || A.Predicted == B.Predicted || !HasCondition(A))
		{
			return false;
		}
		TArray<FString> RoomsA = CleanRoomLabels(A.RoomLabels);
		TArray<FString> RoomsB = CleanRoomLabels(B.RoomLabels);
		RoomsA.Sort();
		RoomsB.Sort();
		return RoomsA == RoomsB && A.KnockCount == B.KnockCount && A.DoorLit == B.DoorLit && A.Reply == B.Reply
			&& A.WatchedByPartner == B.WatchedByPartner && A.Flags.OrderIndependentCompareEqual(B.Flags);
	}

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

	FText GetVerdictLabel(EUnchangedReviewVerdict Verdict)
	{
		// 기획 §6: 반례 있음 / 현재 기록과 모순 없음 (정답 인증 아님) / 자료 부족 / 해석 확인 필요
		switch (Verdict)
		{
		case EUnchangedReviewVerdict::Contradicted: return LOCTEXT("VerdictContradicted", "맞지 않는다.");
		case EUnchangedReviewVerdict::Consistent: return LOCTEXT("VerdictConsistent", "아직 어긋난 기억은 없다.");
		case EUnchangedReviewVerdict::InsufficientData: return LOCTEXT("VerdictInsufficient", "근거가 부족하다.");
		default: return LOCTEXT("VerdictClarify", "무엇을 적으려 했는지 분명하지 않다.");
		}
	}

	FText DescribeAsMemory(const FUnchangedObservation& Observation, TConstArrayView<FUnchangedDoorDefinition> Doors, bool bWithOutcome)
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
		for (const FCondition& Condition : GetConditions())
		{
			if (Condition.Memory[0] != 0 && ReadFlag(Observation, Condition.Key) == EUnchangedSlot::Yes)
			{
				Parts.Add(FText::FromString(Condition.Memory));
			}
		}
		if (!bWithOutcome)
		{
			return JoinSentences(Parts, TEXT(" "));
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
		else if (H.KnockCount == KnockedAny)
		{
			Parts.Add(LOCTEXT("SumKnockAny", "노크함"));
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
		for (const FCondition& Condition : GetConditions())
		{
			if (const bool* Flag = H.Flags.Find(Condition.Key))
			{
				Parts.Add(FText::FromString(*Flag ? Condition.Yes : Condition.No));
			}
		}

		const FText Conditions = JoinSentences(Parts, TEXT(" · "));
		const FText Result = H.Predicted == EUnchangedOutcome::Delivered ? LOCTEXT("ResultDelivered", "배송됨")
			: H.Predicted == EUnchangedOutcome::Harmed ? LOCTEXT("ResultHarmed", "피해")
			: LOCTEXT("SumResultUnknown", "?");
		const FText Arrow = H.Claim == EUnchangedClaim::OnlySafeIf ? LOCTEXT("SumOnlyIf", "이어야만 →") : LOCTEXT("SumLeadsTo", "→");
		return FText::Format(LOCTEXT("SumLine", "{0} {1} {2}"), Conditions.IsEmpty() ? LOCTEXT("SumNoCondition", "조건 없음") : Conditions, Arrow, Result);
	}

	FUnchangedReviewResult Review(const FUnchangedHypothesis& Hypothesis, TConstArrayView<FUnchangedObservation> Observations,
		TConstArrayView<FUnchangedDoorDefinition> Doors)
	{
		FUnchangedReviewResult Result;

		const bool bKnownResult = Hypothesis.Predicted == EUnchangedOutcome::Delivered || Hypothesis.Predicted == EUnchangedOutcome::Harmed;
		if (Hypothesis.Claim == EUnchangedClaim::Unclear || !bKnownResult || !HasCondition(Hypothesis))
		{
			Result.Verdict = EUnchangedReviewVerdict::NeedsClarification;
			FString Recall = GetVerdictLabel(Result.Verdict).ToString();

			// what is missing from the sentence, so the next one can be written differently
			const bool bNoCondition = !HasCondition(Hypothesis);
			Recall += bNoCondition && !bKnownResult ? TEXT(" 어떤 때의 일인지도, 그래서 어떻게 되는지도 적지 않았다.")
				: bNoCondition ? TEXT(" 어떤 때의 일인지 적지 않았다.")
				: !bKnownResult ? TEXT(" 그래서 어떻게 되는지 적지 않았다.")
				: TEXT("");

			// nothing to judge, but a condition was named: the times it was so come back, whatever came of them
			if (HasCondition(Hypothesis))
			{
				int32 Lines = 0;
				for (int32 i = Observations.Num() - 1; i >= 0 && Lines < MaxMemoryLines; --i)
				{
					const FUnchangedObservation& Obs = Observations[i];
					if (Obs.FloorId != Hypothesis.FloorId || !MeetsFlags(Obs, Hypothesis) || (Hypothesis.Flags.IsEmpty() && Obs.Action != EUnchangedAction::Deliver))
					{
						continue;
					}
					if (!MeetsConditions(ReadFacts(Obs, Doors), Hypothesis))
					{
						continue;
					}
					Recall += (Lines++ == 0 ? TEXT("\n그런 일이 있었던 때:\n— ") : TEXT("\n— ")) + DescribeAsMemory(Obs, Doors).ToString();
				}
			}
			Result.Explanation = FText::FromString(Recall);
			return Result;
		}

		// "only safe if" only makes sense for a safe result; "must do X to be harmed" reads as a plain condition
		const bool bOnlySafeIf = Hypothesis.Claim == EUnchangedClaim::OnlySafeIf && Hypothesis.Predicted == EUnchangedOutcome::Delivered;
		const TArray<FString> Rooms = CleanRoomLabels(Hypothesis.RoomLabels);

		TArray<const FUnchangedObservation*> Counter;
		TArray<const FUnchangedObservation*> Support;
		for (const FUnchangedObservation& Obs : Observations)
		{
			// delivery attempts, and knocks that were answered with harm, on the same floor; other floors are never evidence
			// and, for a hypothesis about one of the later floors' conditions, anything that happened while that condition was logged:
			// a photo in the dark or a box pulled from the water is no delivery, but it is what the hypothesis is about
			const bool bFlagEvent = LogsFlags(Obs, Hypothesis);
			const bool bAttempt = Obs.Action == EUnchangedAction::Deliver || (Obs.Action == EUnchangedAction::Knock && Obs.Outcome == EUnchangedOutcome::Harmed) || bFlagEvent;
			if (!bAttempt || Obs.FloorId != Hypothesis.FloorId)
			{
				continue;
			}
			if (Obs.Outcome != EUnchangedOutcome::Delivered && Obs.Outcome != EUnchangedOutcome::Harmed && !(bFlagEvent && Obs.Outcome == EUnchangedOutcome::Nothing))
			{
				continue;
			}
			// a hypothesis that names a later-floor condition is only about events that logged it
			if (Hypothesis.Flags.Num() > 0 && !bFlagEvent)
			{
				continue;
			}

			const FObservedFacts Facts = ReadFacts(Obs, Doors);
			if (Rooms.Num() > 0 && !Rooms.Contains(Facts.Room))
			{
				continue;
			}

			const bool bSafe = Obs.Outcome != EUnchangedOutcome::Harmed;
			const bool bPredictedSafe = Hypothesis.Predicted == EUnchangedOutcome::Delivered;
			// what never happens at a door (a photo, a box from the water) has no knock count to compare
			const bool bDoorFacts = Obs.Action == EUnchangedAction::Deliver || Obs.Action == EUnchangedAction::Knock;
			if ((bDoorFacts ? MeetsConditions(Facts, Hypothesis) : Hypothesis.KnockCount == -1) && MeetsFlags(Obs, Hypothesis))
			{
				(bSafe == bPredictedSafe ? Support : Counter).Add(&Obs);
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
		const FString Said = SayConditions(Hypothesis);
		if (Result.Verdict == EUnchangedReviewVerdict::Contradicted)
		{
			// which way it went wrong: harmed where it said safe, safe where it said harm, or safe without the thing it called necessary
			const bool bMet = (Counter[0]->Action == EUnchangedAction::Deliver || Counter[0]->Action == EUnchangedAction::Knock
				? MeetsConditions(ReadFacts(*Counter[0], Doors), Hypothesis) : true) && MeetsFlags(*Counter[0], Hypothesis);
			Out += !bMet ? TEXT(" 그러지 않고도 아무 일 없던 적이 있다.")
				: Hypothesis.Predicted == EUnchangedOutcome::Delivered ? TEXT(" 그렇게 하고 다친 적이 있다.")
				: TEXT(" 그렇게 하고도 아무 일 없던 적이 있다.");
		}
		else if (Result.Verdict == EUnchangedReviewVerdict::InsufficientData && !Said.IsEmpty())
		{
			// what has not been tried yet, in the sentence's own terms
			Out += FString::Printf(TEXT(" %s 해 본 적이 아직 없다."), *Said);
		}
		for (int32 i = 0; i < Counter.Num() && i < MaxMemoryLines; ++i)
		{
			Out += TEXT("\n— ") + DescribeAsMemory(*Counter[i], Doors).ToString();
		}
		Result.Explanation = FText::FromString(Out);
		return Result;
	}
}

#undef LOCTEXT_NAMESPACE
