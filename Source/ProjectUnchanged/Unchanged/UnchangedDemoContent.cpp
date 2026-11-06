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
		});
	}

	/** Postings, recovery tasks and starting records still live in code; catch ids that are not in the table */
	static void WarnMissingEvidence(const FUnchangedContent& Content)
	{
		TArray<FName> Referenced = Content.StartingEvidenceIds;
		for (const FUnchangedBoardPosting& P : Content.BoardPostings)
		{
			Referenced.Add(P.EvidenceId);
		}
		for (const FUnchangedRecoveryTask& T : Content.RecoveryTasks)
		{
			Referenced.Append(T.EvidenceIds);
		}

		for (const FName Id : Referenced)
		{
			if (!Content.Evidence.ContainsByPredicate([&](const FUnchangedEvidence& E) { return E.EvidenceId == Id; }))
			{
				UE_LOG(LogProjectUnchanged, Warning, TEXT("Evidence %s is used by the demo content but has no row in %s"), *Id.ToString(), EvidenceTablePath);
			}
		}
	}

	static FUnchangedBoardPosting Posting(const TCHAR* BoardId, int32 FromDay, const TCHAR* EvidenceId)
	{
		FUnchangedBoardPosting Def;
		Def.BoardId = BoardId;
		Def.FromDay = FromDay;
		Def.EvidenceId = EvidenceId;
		return Def;
	}

	FUnchangedContent Make()
	{
		FUnchangedContent Content;
		Content.LastDay = 2;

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
			Floor2.RuleIds = { TEXT("R2_KNOCK_TWICE"), TEXT("R2_NOT_WHILE_LIT"), TEXT("R2_WAIT_FOR_REPLY") };
			Content.Floors.Add(Floor2);
		}

		Content.Doors.Add(Door(TEXT("F2_201"), TEXT("F2"), TEXT("201"), TEXT("문 아래 틈으로 TV 소리가 희미하게 새어 나온다.")));

		FUnchangedDoorDefinition& Door202 = Content.Doors.Add_GetRef(Door(TEXT("F2_202"), TEXT("F2"), TEXT("202"), TEXT("초인종 위에 테이프가 여러 겹 붙어 있다.")));
		Door202.LitFromDay = 2;

		Content.Doors.Add(Door(TEXT("F2_203"), TEXT("F2"), TEXT("203"), TEXT("문 앞에 신발 한 켤레가 가지런히 놓여 있다. 안쪽은 조용하다.")));

		FUnchangedDoorDefinition& Door204 = Content.Doors.Add_GetRef(Door(TEXT("F2_204"), TEXT("F2"), TEXT("204"), TEXT("문패가 비어 있다. 손잡이에 먼지가 쌓여 있다.")));
		Door204.RepliesFromDay = 2;

		Content.Deliveries.Add(Delivery(TEXT("D-001"), 1, TEXT("F2"), TEXT("F2_203"), TEXT("C-201"), TEXT("작은 상자. 가볍다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-002"), 1, TEXT("F2"), TEXT("F2_201"), TEXT("C-202"), TEXT("서류 봉투. 수신인 칸이 비어 있다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-003"), 2, TEXT("F2"), TEXT("F2_202"), TEXT("C-203"), TEXT("테이프로 여러 번 감은 상자. 안에서 무언가 구른다.")));
		Content.Deliveries.Add(Delivery(TEXT("D-004"), 2, TEXT("F2"), TEXT("F2_204"), TEXT("C-204"), TEXT("수신인이 '204호 거주자'로만 적힌 소포.")));

		// --- records: text lives in DT_UnchangedEvidence, placement stays here ---

		LoadEvidence(Content);
		Content.StartingEvidenceIds.Add(TEXT("EV-L-01"));

		Content.BoardPostings.Add(Posting(TEXT("F1_BOARD"), 1, TEXT("EV-L-01")));
		Content.BoardPostings.Add(Posting(TEXT("F2_BOARD"), 1, TEXT("EV-2-01")));
		Content.BoardPostings.Add(Posting(TEXT("F2_BOARD"), 2, TEXT("EV-2-02")));

		{
			FUnchangedRecoveryTask Recovery;
			Recovery.Day = 2;
			Recovery.EvidenceIds = { TEXT("EV-2-N1"), TEXT("EV-2-N2") };
			Content.RecoveryTasks.Add(Recovery);
		}

		WarnMissingEvidence(Content);
		return Content;
	}
}
