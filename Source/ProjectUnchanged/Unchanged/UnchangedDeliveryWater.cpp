// ProjectUnchanged - the delivery subsystem's flooded floors: the water's level, ripples under doors, sills, drifting boxes

#include "UnchangedDeliverySubsystem.h"
#include "UnchangedFloorRules.h"
#include "UnchangedRuleIds.h"
#include "ProjectUnchanged.h"

#define LOCTEXT_NAMESPACE "Unchanged"

namespace
{
	// TEMP: ripples for 8s of every 19, offset per door so two doors rarely start together
	constexpr double RippleCycleSeconds = 19.0;
	constexpr double RippleOnSeconds = 8.0;
}

bool UUnchangedDeliverySubsystem::IsFloorFlooded(FName FloorId) const
{
	const FUnchangedFloorDefinition* Floor = FindFloor(FloorId);
	return Floor && Floor->bFlooded;
}

float UUnchangedDeliverySubsystem::GetWaterHeight(FName FloorId) const
{
	if (!IsFloorFlooded(FloorId))
	{
		return 0.0f;
	}
	const float* Height = WaterCm.Find(FloorId);
	return Height ? *Height : GetWaterLow(FloorId);
}

float UUnchangedDeliverySubsystem::GetWaterLow(FName FloorId) const
{
	const FUnchangedFloorDefinition* Floor = FindFloor(FloorId);
	return Floor && Floor->WaterLowCm > 0.0f ? Floor->WaterLowCm : Content.WaterLowCm;
}

float UUnchangedDeliverySubsystem::GetWaterHigh(FName FloorId) const
{
	const FUnchangedFloorDefinition* Floor = FindFloor(FloorId);
	return Floor && Floor->WaterHighCm > 0.0f ? Floor->WaterHighCm : Content.WaterHighCm;
}

bool UUnchangedDeliverySubsystem::HasShelf(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	const FUnchangedFloorDefinition* Floor = Door ? FindFloor(Door->FloorId) : nullptr;
	return Floor && Floor->bShelves;
}

void UUnchangedDeliverySubsystem::SetWaterHigh(FName FloorId, bool bHigh, bool bAtOnce)
{
	if (!IsFloorFlooded(FloorId))
	{
		return;
	}
	if (bAtOnce)
	{
		WaterCm.Add(FloorId, bHigh ? GetWaterHigh(FloorId) : GetWaterLow(FloorId));
	}
	if (bHigh == IsWaterHigh(FloorId))
	{
		return;
	}
	if (bHigh)
	{
		HighWaterFloors.Add(FloorId);
	}
	else
	{
		HighWaterFloors.Remove(FloorId);
	}
	OnReaction.Broadcast(FString(), EUnchangedReaction::WaterTurned, FloorId);
}

void UUnchangedDeliverySubsystem::SetDoorRippling(FName DoorId, bool bRippling)
{
	if (bRippling == IsDoorRippling(DoorId))
	{
		return;
	}
	if (bRippling)
	{
		RipplingDoors.Add(DoorId);
		// water lapping at the door, heard by anyone close
		OnReaction.Broadcast(FString(), EUnchangedReaction::RippleStarted, DoorId);
	}
	else
	{
		RipplingDoors.Remove(DoorId);
		OnReaction.Broadcast(FString(), EUnchangedReaction::RippleStopped, DoorId);
	}
}

float UUnchangedDeliverySubsystem::GetSillHeight(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || !IsFloorFlooded(Door->FloorId) || Door->bOffPlan)
	{
		return 0.0f;
	}
	return Door->bLowSill ? Content.LowSillCm : Content.SillCm;
}

bool UUnchangedDeliverySubsystem::IsSillUnder(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	const float Sill = GetSillHeight(DoorId);
	// only once the water plainly covers it: what the player sees must never be drier than what the rule sees
	return Door && Sill > 0.0f && GetWaterHeight(Door->FloorId) >= Sill + Content.SillUnderMarginCm;
}

bool UUnchangedDeliverySubsystem::HasStand(FName DoorId) const
{
	return GetSillHeight(DoorId) > 0.0f && !HasShelf(DoorId);
}

FString UUnchangedDeliverySubsystem::DescribeStand(FName DoorId) const
{
	if (!HasStand(DoorId))
	{
		return FString();
	}
	FString Text = IsSillUnder(DoorId) ? TEXT("문 옆 받침이 물에 잠겨 있다. 노란 선이 물 아래에 있다.") : TEXT("문 옆 받침이 물 위로 나와 있다. 윗면에 노란 선이 있다.");
	if (IsSillTaken(DoorId))
	{
		Text += TEXT("\n받침에 상자가 하나 먼저 놓여 있다. 오늘 여기에 둔 화물은 없다.");
	}
	if (HasFakeSill(DoorId))
	{
		Text += TEXT("\n문 반대편 옆에 받침이 하나 더 있다. 그쪽이 더 높고, 윗면에 선이 없다.");
	}
	return Text;
}

bool UUnchangedDeliverySubsystem::IsSillTaken(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	if (!Door || Door->SillBoxOnDay != CurrentDay || GetSillHeight(DoorId) <= 0.0f)
	{
		return false;
	}
	const double* GoneAt = SillBoxGoneAt.Find(Door->FloorId);
	return !GoneAt || LastWaterTick < *GoneAt;
}

void UUnchangedDeliverySubsystem::SetSurging(FName FloorId, bool bSurging)
{
	if (bSurging == IsSurging(FloorId) || !IsFloorFlooded(FloorId))
	{
		return;
	}
	if (bSurging)
	{
		SurgingFloors.Add(FloorId);
		SurgeUntil.Add(FloorId, FMath::Max(LastWaterTick, 0.0) + Content.SurgeSeconds);
		SurgeHit.Reset();
		NoteSignOnFloor(FloorId, TEXT("swell"));
	}
	else
	{
		SurgingFloors.Remove(FloorId);
		// whoever was on the floor and out of its way has seen that it passes them by
		for (const TPair<FString, FName>& Pair : PlayerFloors)
		{
			if (Pair.Value == FloorId && !SurgeHit.Contains(Pair.Key))
			{
				FUnchangedObservation& Obs = AddObservation(Pair.Key, EUnchangedAction::StayAfterLamps, FloorId, NAME_None);
				Obs.Conditions.Add(TEXT("swell"), TEXT("false"));
				Obs.Outcome = EUnchangedOutcome::Nothing;
			}
		}
	}
	for (const TPair<FString, FName>& Pair : PlayerFloors)
	{
		if (Pair.Value == FloorId)
		{
			Say(Pair.Key, EUnchangedSpeaker::Field, bSurging
				? LOCTEXT("SurgeStarted", "한가운데에 솟았던 물이 무너지며 사방으로 쏟아져 나온다.")
				: LOCTEXT("SurgeEnded", "솟았던 물이 지나갔다. 수면이 다시 잔잔하다."));
		}
	}
	OnReaction.Broadcast(FString(), bSurging ? EUnchangedReaction::SurgeStarted : EUnchangedReaction::SurgeEnded, FloorId);
}

float UUnchangedDeliverySubsystem::GetSurgeProgress(FName FloorId) const
{
	if (!IsSurging(FloorId))
	{
		return 0.0f;
	}
	return FMath::Clamp(1.0f - (float)(SurgeUntil.FindRef(FloorId) - LastWaterTick) / FMath::Max(0.1f, Content.SurgeSeconds), 0.0f, 1.0f);
}

void UUnchangedDeliverySubsystem::HitBySurge(const FString& PlayerId, FName FloorId)
{
	if (!IsSurging(FloorId) || SurgeHit.Contains(PlayerId) || !CanAct())
	{
		return;
	}
	SurgeHit.Add(PlayerId);

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::StayAfterLamps, FloorId, NAME_None);
	Obs.Conditions.Add(TEXT("swell"), TEXT("true"));
	Obs.Outcome = EUnchangedOutcome::Harmed;
	UE_LOG(LogProjectUnchanged, Log, TEXT("Standing in the swell's way on %s violated R5_NOT_DURING_SURGE"), *FloorId.ToString());
	ApplyHarm(PlayerId, UnchangedRuleId::NotDuringSurge, FloorId, NAME_None, LOCTEXT("HarmedSurgeHit", "솟은 물이 무릎을 치고 지나갔다. 발목이 조였고, 물이 가는 쪽으로 한 걸음 끌려갔다가 풀렸다.\n꽃 한 송이가 시들었다."));
	OnStateChanged.Broadcast();
}

float UUnchangedDeliverySubsystem::GetSurgeGather(FName FloorId) const
{
	const double* Next = NextSurgeAt.Find(FloorId);
	if (!Next || !GatheringFloors.Contains(FloorId) || IsSurging(FloorId))
	{
		return 0.0f;
	}
	return FMath::Clamp(1.0f - (float)(*Next - LastWaterTick) / FMath::Max(0.1f, Content.SurgeGatherSeconds), 0.0f, 1.0f);
}

bool UUnchangedDeliverySubsystem::HasSwappedPlate(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->TrueLabelFromDay > 0 && CurrentDay >= Door->TrueLabelFromDay && !Door->TrueLabel.IsEmpty();
}

bool UUnchangedDeliverySubsystem::HasFakeSill(FName DoorId) const
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	return Door && Door->FakeSillFromDay > 0 && CurrentDay >= Door->FakeSillFromDay;
}

void UUnchangedDeliverySubsystem::PlaceOnFakeSill(const FString& PlayerId, FName DoorId)
{
	const FUnchangedDoorDefinition* Door = FindDoor(DoorId);
	const FUnchangedFloorDefinition* Floor = Door ? FindFloor(Door->FloorId) : nullptr;
	if (!Floor || !HasFakeSill(DoorId) || !CanAct())
	{
		return;
	}
	NoteDoorSigns(PlayerId, DoorId);
	const FUnchangedDelivery* Delivery = Deliveries.FindByPredicate([&](const FUnchangedDelivery& D)
	{
		return D.DoorId == DoorId && D.Status == EUnchangedDeliveryStatus::Carrying && D.AssignedPlayer == PlayerId;
	});
	if (!Delivery)
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("NoCargoForSill", "이 호실로 가는 화물을 가지고 있지 않습니다."));
		return;
	}

	FUnchangedDoorContext Context;
	Context.bUnmarkedSill = true;
	const FUnchangedRuleVerdict Verdict = UnchangedRules::EvaluateDelivery(*Floor, Context);

	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::Deliver, Door->FloorId, DoorId);
	Obs.Conditions.Add(TEXT("cargo"), Delivery->CargoId.ToString());
	Obs.Conditions.Add(HasShelf(DoorId) ? TEXT("lowShelf") : TEXT("sillLine"), HasShelf(DoorId) ? TEXT("true") : TEXT("false"));
	Obs.Outcome = Verdict.bViolated ? EUnchangedOutcome::Harmed : EUnchangedOutcome::Nothing;

	if (Verdict.bViolated)
	{
		UE_LOG(LogProjectUnchanged, Log, TEXT("Delivery %s on the unmarked sill violated %s"), *Delivery->DeliveryId.ToString(), *Verdict.ViolatedRuleId.ToString());
		ApplyHarm(PlayerId, Verdict.ViolatedRuleId, Door->FloorId, DoorId, Verdict.ViolatedRuleId == UnchangedRuleId::RealShelf
			? LOCTEXT("HarmedFakeShelf", "낮은 선반에 상자를 올렸다. 선반이 벽에서 떨어져 상자째 물에 잠겼다. 건지려던 팔을 물속의 것이 팔꿈치까지 훑고 놓았다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다.")
			: LOCTEXT("HarmedFakeSill", "선이 없는 받침에 상자를 올렸다. 받침이 상자째 물속으로 꺼졌다가 도로 솟았다. 상자를 붙든 손이 손목까지 함께 끌려 내려갔다가 풀렸다.\n꽃 한 송이가 시들었다. 화물은 아직 손에 있다."));
	}
	else
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("FakeSillNothing", "상자를 올려 보았다. 받침이 기울어 상자가 도로 손으로 미끄러졌다."));
	}
	OnStateChanged.Broadcast();
}

bool UUnchangedDeliverySubsystem::IsFloatingBoxThere(FName BoxId) const
{
	const FUnchangedDriftingBox* Box = Content.FloatingBoxes.FindByPredicate([BoxId](const FUnchangedDriftingBox& B) { return B.BoxId == BoxId; });
	return Box && Box->FromDay > 0 && CurrentDay >= Box->FromDay && !TakenBoxes.Contains(BoxId);
}

void UUnchangedDeliverySubsystem::TakeFloatingBox(const FString& PlayerId, FName BoxId)
{
	const FUnchangedDriftingBox* Box = Content.FloatingBoxes.FindByPredicate([BoxId](const FUnchangedDriftingBox& B) { return B.BoxId == BoxId; });
	const FUnchangedFloorDefinition* Floor = Box ? FindFloor(Box->FloorId) : nullptr;
	if (!Floor || !IsFloatingBoxThere(BoxId) || !CanAct())
	{
		return;
	}

	// whatever happens, the box is not left floating where it was
	TakenBoxes.Add(BoxId);

	if (Box->bPaper)
	{
		const FUnchangedRuleVerdict PaperVerdict = UnchangedRules::EvaluateTakeFloatingPaper(*Floor);
		FUnchangedObservation& PaperObs = AddObservation(PlayerId, EUnchangedAction::TakeFloatingBox, Floor->FloorId, NAME_None);
		PaperObs.Conditions.Add(TEXT("paper"), BoxId.ToString());
		PaperObs.Conditions.Add(TEXT("pickedFromWater"), TEXT("true"));
		PaperObs.Outcome = PaperVerdict.bViolated ? EUnchangedOutcome::Harmed : EUnchangedOutcome::Nothing;
		if (PaperVerdict.bViolated)
		{
			UE_LOG(LogProjectUnchanged, Log, TEXT("Taking %s out of the water violated %s"), *BoxId.ToString(), *PaperVerdict.ViolatedRuleId.ToString());
			ApplyHarm(PlayerId, PaperVerdict.ViolatedRuleId, Floor->FloorId, NAME_None, LOCTEXT("HarmedFloatingPaper", "물에 뜬 종이를 집어 들었다. 종이가 손가락에 감겨 떨어지지 않았다. 종이를 쥔 손이 물 쪽으로 당겨졌다가 풀렸다.\n꽃 한 송이가 시들었다. 종이에는 우리 글씨를 닮은 줄이 그어져 있었고, 읽을 수 있는 글자는 없었다."));
		}
		else
		{
			Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("TookFloatingPaper", "종이를 건졌다. 젖어서 읽을 수 없다."));
		}
		OnStateChanged.Broadcast();
		return;
	}

	const FUnchangedRuleVerdict Verdict = UnchangedRules::EvaluateTakeFloatingBox(*Floor);
	FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::TakeFloatingBox, Floor->FloorId, NAME_None);
	Obs.Conditions.Add(TEXT("box"), BoxId.ToString());
	Obs.Conditions.Add(TEXT("pickedFromWater"), TEXT("true"));
	Obs.Outcome = Verdict.bViolated ? EUnchangedOutcome::Harmed : EUnchangedOutcome::Nothing;

	if (Verdict.bViolated)
	{
		UE_LOG(LogProjectUnchanged, Log, TEXT("Taking %s out of the water violated %s"), *BoxId.ToString(), *Verdict.ViolatedRuleId.ToString());
		ApplyHarm(PlayerId, Verdict.ViolatedRuleId, Floor->FloorId, NAME_None, LOCTEXT("HarmedFloatingBox", "상자를 건져 올리자 물속에서 손 하나가 상자 밑을 쥔 채 따라 올라왔다. 손은 손목을 한 번 쥐었다가 상자와 함께 가라앉았다.\n꽃 한 송이가 시들었다. 송장에는 아무것도 적혀 있지 않았다."));
	}
	else
	{
		Say(PlayerId, EUnchangedSpeaker::Field, LOCTEXT("TookFloatingBox", "상자를 건졌다. 비어 있다."));
	}
	OnStateChanged.Broadcast();
}

void UUnchangedDeliverySubsystem::TickWater(double Now)
{
	const float Delta = LastWaterTick < 0.0 ? 0.0f : (float)(Now - LastWaterTick);
	LastWaterTick = Now;

	for (const FUnchangedFloorDefinition& Floor : Content.Floors)
	{
		if (Floor.bFlooded)
		{
			bool bSomeoneHere = false;
			for (const TPair<FString, FName>& Pair : PlayerFloors)
			{
				bSomeoneHere |= Pair.Value == Floor.FloorId;
			}

			const float Low = GetWaterLow(Floor.FloorId);
			const float High = GetWaterHigh(Floor.FloorId);
			float& Height = WaterCm.FindOrAdd(Floor.FloorId, Low);
			if (Floor.WaterRiseSeconds > 0.0f)
			{
				// a rising floor: the water climbs to the line while anyone is there, and has drained by the time they come back
				if (!bSomeoneHere)
				{
					RiseSince.Remove(Floor.FloorId);
					OverLineHarmAt.Remove(Floor.FloorId);
					Height = Low;
				}
				else if (CanAct())
				{
					const double Since = RiseSince.FindOrAdd(Floor.FloorId, Now);
					const float T = (float)((Now - Since) / Floor.WaterRiseSeconds);
					Height = FMath::Lerp(Low, High, FMath::Clamp(T, 0.0f, 1.0f)) + (T > 1.0f ? FMath::Min((T - 1.0f) * 20.0f, 4.0f) : 0.0f);

					if (T >= 1.0f && Floor.RuleIds.Contains(UnchangedRuleId::LeaveAtLine))
					{
						double* HarmAt = OverLineHarmAt.Find(Floor.FloorId);
						if (!HarmAt)
						{
							OverLineHarmAt.Add(Floor.FloorId, Now + Content.OverLineGraceSeconds);
							NoteSignOnFloor(Floor.FloorId, TEXT("waterOverLine"));
							for (const TPair<FString, FName>& Pair : PlayerFloors)
							{
								if (Pair.Value == Floor.FloorId)
								{
									Say(Pair.Key, EUnchangedSpeaker::Field, LOCTEXT("OverLine", "물이 벽의 빨간 줄을 넘었다. 물결이 없는데 수면이 한쪽으로 쏠린다."));
								}
							}
							OnReaction.Broadcast(FString(), EUnchangedReaction::WaterTurned, Floor.FloorId);
						}
						else if (Now >= *HarmAt)
						{
							*HarmAt = Now + Content.OverLineHarmSeconds;
							TArray<FString> Here;
							for (const TPair<FString, FName>& Pair : PlayerFloors)
							{
								if (Pair.Value == Floor.FloorId)
								{
									Here.Add(Pair.Key);
								}
							}
							for (const FString& PlayerId : Here)
							{
								FUnchangedObservation& Obs = AddObservation(PlayerId, EUnchangedAction::StayAfterLamps, Floor.FloorId, NAME_None);
								Obs.Conditions.Add(TEXT("waterOverLine"), TEXT("true"));
								Obs.Outcome = EUnchangedOutcome::Harmed;
								UE_LOG(LogProjectUnchanged, Log, TEXT("Staying on %s with the water over its line violated R6_LEAVE_AT_LINE"), *Floor.FloorId.ToString());
								ApplyHarm(PlayerId, UnchangedRuleId::LeaveAtLine, Floor.FloorId, NAME_None, LOCTEXT("HarmedOverLine", "빨간 줄 위로 올라온 물속에서 허벅지가 조였다가 풀렸다.\n꽃 한 송이가 시들었다."));
							}
							OnStateChanged.Broadcast();
						}
					}
				}
			}
			else
			{
				// the surface moves slowly toward its mark, and the sills go under or come out as it passes them
				Height = FMath::FInterpConstantTo(Height, IsWaterHigh(Floor.FloorId) ? High : Low, Delta, Content.WaterCmPerSecond);

				// low first, so a floor just walked onto has its low sills dry for a while
				const double Phase = FMath::Fmod(Now, (double)(Content.WaterLowSeconds + Content.WaterHighSeconds));
				SetWaterHigh(Floor.FloorId, Phase >= Content.WaterLowSeconds);
			}

			// the reflection walks a few steps off and comes back, only while someone is there to miss it
			if (Floor.bReflectionStrays)
			{
				if (IsReflectionAway(Floor.FloorId))
				{
					if (!bSomeoneHere || Now >= ReflectionBackAt.FindRef(Floor.FloorId))
					{
						SetReflectionAway(Floor.FloorId, false);
					}
				}
				else if (bSomeoneHere && CanAct())
				{
					double& Next = NextReflectionAt.FindOrAdd(Floor.FloorId, Now + Content.ReflectionFirstSeconds);
					if (Now >= Next)
					{
						Next = Now + Content.ReflectionEverySeconds;
						SetReflectionAway(Floor.FloorId, true);
					}
				}
			}

			// a box found on a sill stays a while after the floor is first walked onto, then it is gone
			if (bSomeoneHere && !SillBoxGoneAt.Contains(Floor.FloorId))
			{
				SillBoxGoneAt.Add(Floor.FloorId, Now + Content.SillBoxSeconds);
			}
			// like the shoes: nothing to watch, only a sound at the door and the sill is bare afterwards
			if (const double* GoneAt = SillBoxGoneAt.Find(Floor.FloorId); GoneAt && Now >= *GoneAt && *GoneAt > 0.0 && !SillBoxHeard.Contains(Floor.FloorId))
			{
				SillBoxHeard.Add(Floor.FloorId);
				for (const FUnchangedDoorDefinition& Door : Content.Doors)
				{
					if (Door.FloorId == Floor.FloorId && Door.SillBoxOnDay == CurrentDay && GetSillHeight(Door.DoorId) > 0.0f)
					{
						OnReaction.Broadcast(FString(), EUnchangedReaction::SillBoxGone, Door.DoorId);
					}
				}
			}

			// the swell: now and then, only while someone is there to see it
			if (Floor.RuleIds.Contains(UnchangedRuleId::NotDuringSurge))
			{
				if (IsSurging(Floor.FloorId))
				{
					if (Now >= SurgeUntil.FindRef(Floor.FloorId))
					{
						SetSurging(Floor.FloorId, false);
					}
				}
				else if (bSomeoneHere && CanAct())
				{
					double& Next = NextSurgeAt.FindOrAdd(Floor.FloorId, Now + Content.SurgeFirstSeconds);
					if (Now >= Next)
					{
						Next = Now + Content.SurgeEverySeconds;
						GatheringFloors.Remove(Floor.FloorId);
						SetSurging(Floor.FloorId, true);
					}
					else if (Now >= Next - Content.SurgeGatherSeconds && !GatheringFloors.Contains(Floor.FloorId))
					{
						// the warning: the water runs back to the end the swell will come from, seen and heard, and nothing is taken yet
						GatheringFloors.Add(Floor.FloorId);
						NoteSignOnFloor(Floor.FloorId, TEXT("swell"));
						for (const TPair<FString, FName>& Pair : PlayerFloors)
						{
							if (Pair.Value == Floor.FloorId)
							{
								Say(Pair.Key, EUnchangedSpeaker::Field, LOCTEXT("SurgeGathering", "발밑의 물이 가운데 복도 한가운데로 모여든다. 수면이 낮아진다."));
							}
						}
						OnReaction.Broadcast(FString(), EUnchangedReaction::SurgeGathering, Floor.FloorId);
					}
				}
				else if (!bSomeoneHere && GatheringFloors.Remove(Floor.FloorId) > 0)
				{
					// nobody saw it gather: it gathers again from the start once someone is back
					if (double* Next = NextSurgeAt.Find(Floor.FloorId))
					{
						*Next = FMath::Max(*Next, Now + Content.SurgeGatherSeconds + 2.0);
					}
				}
			}
		}
	}

	for (int32 i = 0; i < Content.Doors.Num(); ++i)
	{
		const FUnchangedDoorDefinition& Door = Content.Doors[i];
		const bool bRipples = Door.RipplesFromDay > 0 && CurrentDay >= Door.RipplesFromDay;
		SetDoorRippling(Door.DoorId, bRipples && FMath::Fmod(Now + i * 5.3, RippleCycleSeconds) < RippleOnSeconds);
	}
}

#undef LOCTEXT_NAMESPACE
