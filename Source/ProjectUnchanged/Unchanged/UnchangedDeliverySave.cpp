// ProjectUnchanged - the delivery subsystem's side of saving: a bundle out, a bundle in (Docs/기획/세이브와_타이틀_설계.html)

#include "UnchangedDeliverySubsystem.h"
#include "ProjectUnchanged.h"
#include "Engine/World.h"

double UUnchangedDeliverySubsystem::GetRecordClock() const
{
	return ClockOffset + (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

FUnchangedSaveData UUnchangedDeliverySubsystem::MakeSave(const FString& PlayerId) const
{
	FUnchangedSaveData Data;
	Data.Version = UnchangedSave::Version;
	Data.Day = CurrentDay;
	// No ending is the end of the run: whichever was taken, the save stays the morning of that day (on day 15, before the
	// last ride's choice), and "이어 하기" goes back to it to take the other. A save from an older build may still say finished
	Data.bFinished = false;
	Data.LastDay = Content.LastDay;

	// The morning, not this moment: the cargo and the book as the day began. Whatever was done with them since is the
	// day's own and goes with the day, as it does when the last flower falls
	for (const FUnchangedDelivery& D : DayStartDeliveries)
	{
		if (D.Status == EUnchangedDeliveryStatus::Delivered)
		{
			Data.DeliveredIds.Add(D.DeliveryId);
		}
	}
	Data.BookState = DayStartBookState;
	Data.BookHolder = DayStartBookHolder;

	Data.Captured = CapturedEvidence;
	Data.BoardPhotos = BoardPhotos.Array();
	Data.Observations = Observations;
	Data.NextEventId = NextEventId;
	Data.Notebook = Notebook;
	Data.FoundHidden = FoundHidden.Array();
	for (const FUnchangedKeptRule& Rule : KeptRules)
	{
		FUnchangedSavedRule& Saved = Data.KeptRules.AddDefaulted_GetRef();
		Saved.PlayerId = Rule.PlayerId;
		Saved.FloorId = Rule.FloorId;
		Saved.Text = Rule.Text;
		Saved.Source = Rule.Source;
	}
	for (const TPair<FString, TArray<FString>>& Pair : EvidenceOrders)
	{
		FUnchangedSavedOrder& Saved = Data.EvidenceOrders.AddDefaulted_GetRef();
		Saved.Key = Pair.Key;
		Saved.Keys = Pair.Value;
	}
	for (const FUnchangedHintProgress& Hint : HintsSeen)
	{
		FUnchangedSavedHint& Saved = Data.HintsSeen.AddDefaulted_GetRef();
		Saved.PlayerId = Hint.PlayerId;
		Saved.HintId = Hint.HintId;
		Saved.Step = Hint.Step;
	}
	for (const FRuleHarm& Harm : RuleHarms)
	{
		FUnchangedSavedHarm& Saved = Data.RuleHarms.AddDefaulted_GetRef();
		Saved.PlayerId = Harm.PlayerId;
		Saved.RuleId = Harm.RuleId;
		Saved.FloorId = Harm.FloorId;
		Saved.Day = Harm.Day;
	}
	Data.SignsMet = SignsMet;
	Data.ReadKeys = ReadKeys.Array();
	Data.PhotoCount = PhotoCount;
	// a save is the morning: a ring heard today is not in it yet
	Data.DoubleChimeDay = DoubleChimeDay == CurrentDay ? 0 : DoubleChimeDay;
	Data.Clock = GetRecordClock();
	Data.PlayerId = PlayerId;
	return Data;
}

bool UUnchangedDeliverySubsystem::ApplySave(const FUnchangedSaveData& Data, const FString& PlayerId)
{
	if (Data.Version != UnchangedSave::Version || Data.bFinished || Data.Day < 1 || Data.Day > Content.LastDay)
	{
		UE_LOG(LogProjectUnchanged, Warning, TEXT("Save: not put on (layout %d, day %d of %d%s)"), Data.Version, Data.Day, Content.LastDay, Data.bFinished ? TEXT(", finished") : TEXT(""));
		return false;
	}

	// Whoever wrote the records is whoever loads them. Names are "P" and a number the level picks; keys begin with one
	const FString& Old = Data.PlayerId;
	const auto Who = [&Old, &PlayerId](const FString& Name) { return !Old.IsEmpty() && Name == Old ? PlayerId : Name; };
	const auto Keyed = [&Old, &PlayerId](const FString& Key)
	{
		return !Old.IsEmpty() && Key.StartsWith(Old + TEXT("|"), ESearchCase::CaseSensitive) ? PlayerId + Key.Mid(Old.Len()) : Key;
	};

	// nothing of a day in progress is left standing: this is a morning
	ResetDayState();
	PlayerFloors.Reset();
	PlayersInTransit.Reset();
	PlayerArrivedAt.Reset();

	// The cargo comes from the game as it is now, and the file only says which of it is done. Cargo the file has never
	// heard of is done if its day is past; ids only the file knows are dropped
	Deliveries = Content.Deliveries;
	for (FUnchangedDelivery& D : Deliveries)
	{
		if (D.Day < Data.Day || Data.DeliveredIds.Contains(D.DeliveryId))
		{
			D.Status = EUnchangedDeliveryStatus::Delivered;
			D.AssignedPlayer = PlayerId;
			++D.Revision;
		}
	}
	DayStartDeliveries = Deliveries;

	CurrentDay = Data.Day;
	WriteYesterdayNote();
	Stage = EUnchangedStage::Working;
	Flowers = MaxFlowers;
	BookState = Data.BookState;
	BookHolder = Who(Data.BookHolder);
	DayStartBookState = BookState;
	DayStartBookHolder = BookHolder;

	CapturedEvidence = Data.Captured;
	BoardPhotos = TSet<FString>(Data.BoardPhotos);
	Observations = Data.Observations;
	NextEventId = FMath::Max(1, Data.NextEventId);
	for (FUnchangedObservation& Obs : Observations)
	{
		Obs.PlayerId = Who(Obs.PlayerId);
		NextEventId = FMath::Max(NextEventId, Obs.EventId + 1);
	}
	Notebook = Data.Notebook;
	for (FUnchangedNotebookEntry& Entry : Notebook)
	{
		Entry.PlayerId = Who(Entry.PlayerId);
	}
	FoundHidden = TSet<FName>(Data.FoundHidden);

	KeptRules.Reset();
	for (const FUnchangedSavedRule& Saved : Data.KeptRules)
	{
		FUnchangedKeptRule& Rule = KeptRules.AddDefaulted_GetRef();
		Rule.PlayerId = Who(Saved.PlayerId);
		Rule.FloorId = Saved.FloorId;
		Rule.Text = Saved.Text;
		Rule.Source = Saved.Source;
	}
	EvidenceOrders.Reset();
	for (const FUnchangedSavedOrder& Saved : Data.EvidenceOrders)
	{
		EvidenceOrders.Add(Keyed(Saved.Key), Saved.Keys);
	}
	HintsSeen.Reset();
	for (const FUnchangedSavedHint& Saved : Data.HintsSeen)
	{
		FUnchangedHintProgress& Hint = HintsSeen.AddDefaulted_GetRef();
		Hint.PlayerId = Who(Saved.PlayerId);
		Hint.HintId = Saved.HintId;
		Hint.Step = FMath::Clamp(Saved.Step, 0, UnchangedHints::StepCount);
	}
	RuleHarms.Reset();
	for (const FUnchangedSavedHarm& Saved : Data.RuleHarms)
	{
		FRuleHarm& Harm = RuleHarms.AddDefaulted_GetRef();
		Harm.PlayerId = Who(Saved.PlayerId);
		Harm.RuleId = Saved.RuleId;
		Harm.FloorId = Saved.FloorId;
		Harm.Day = Saved.Day;
	}
	SignsMet.Reset();
	for (const TPair<FString, int32>& Pair : Data.SignsMet)
	{
		SignsMet.Add(Keyed(Pair.Key), Pair.Value);
	}
	ReadKeys.Reset();
	for (const FString& Key : Data.ReadKeys)
	{
		ReadKeys.Add(Keyed(Key));
	}
	PhotoCount = Data.PhotoCount;
	DoubleChimeDay = Data.DoubleChimeDay;

	// the clock that stamps photographs and the log goes on from where the file left it
	ClockOffset = Data.Clock - (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);

	// the tablet's pages redraw when these move
	++RulebookEdits;
	++HintReveals;
	++OrderEdits;

	UE_LOG(LogProjectUnchanged, Log, TEXT("Save: day %d put on, %d records, %d notebook lines"), CurrentDay, CapturedEvidence.Num(), Notebook.Num());
	AnnounceDay(PlayerId, MakeDayBriefing());
	return true;
}

uint32 UUnchangedDeliverySubsystem::GetSaveStamp() const
{
	int32 Strikes = 0;
	for (const FUnchangedNotebookEntry& Entry : Notebook)
	{
		Strikes += Entry.StrikeEdits + Entry.Number;
	}
	int32 Signs = 0;
	for (const TPair<FString, int32>& Pair : SignsMet)
	{
		Signs += Pair.Value;
	}
	uint32 Stamp = 0;
	for (const int32 Part : { CurrentDay, Stage == EUnchangedStage::Exited ? 1 : 0, CapturedEvidence.Num(), BoardPhotos.Num(), Observations.Num(),
		Notebook.Num(), Strikes, FoundHidden.Num(), RulebookEdits, OrderEdits, HintReveals, RuleHarms.Num(), SignsMet.Num(), Signs, ReadKeys.Num(),
		PhotoCount, DoubleChimeDay })
	{
		Stamp = HashCombine(Stamp, GetTypeHash(Part));
	}
	return Stamp;
}
