// ProjectUnchanged - scripted run through the real input path, for packaged smoke tests and the play clip

#include "UnchangedAutoPlay.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "Misc/Paths.h"
#include "Algo/Reverse.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedHud.h"
#include "UnchangedMaze.h"
#include "UnchangedPlayerController.h"
#include "UnchangedVilla.h"
#include "ProjectUnchanged.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "Widgets/SWindow.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "UnchangedWorkLamp.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace
{
	constexpr float StepTimeoutSeconds = 40.0f;
	// what is walked on, on each floor: the building's own numbers (floors 5 and 6 lie below their storeys)
	constexpr float Floor2 = AUnchangedVilla::DeckZ(2);
	constexpr float Floor3 = AUnchangedVilla::DeckZ(3);
	constexpr float Floor4 = AUnchangedVilla::DeckZ(4);
	constexpr float Floor5 = AUnchangedVilla::DeckZ(5);
	constexpr float Floor6 = AUnchangedVilla::DeckZ(6);
	constexpr float Floor7 = AUnchangedVilla::DeckZ(7);
	constexpr float Floor8 = AUnchangedVilla::DeckZ(8);
	constexpr float Floor9 = AUnchangedVilla::DeckZ(9);

	FString GetMode()
	{
		FString Mode;
		FParse::Value(FCommandLine::Get(), TEXT("UnchangedAutoPlay="), Mode);
		return Mode;
	}

	// The clear run and the records it walks past: how near one has to be for the run to stop for it (the camera itself
	// reaches further), and how many of a day it reads where they hang before leaving the rest for the tablet
	constexpr float RecordReach = 400.0f;
	// how squarely a sheet on a wall has to face the run: the cosine between the wall's normal and the line to the eye
	constexpr float RecordFacing = 0.42f;
	constexpr int32 RecordsReadPerDay = 2;

	// the clear run: every day of the game, two on each floor from 2 to 6, two on floors 7 and 8 together, two on 9 and
	// two on 10, and the book carried out on the last of them. Floors 7 and 8 are one stop of the run, named 7 (8 is
	// taken to mean the same days)
	constexpr int32 ClearFirstFloor = 2;
	constexpr int32 ClearLastFloor = 10;
	constexpr int32 ClearLastDay = 16;
	constexpr int32 ClearFloors[] = { 2, 3, 4, 5, 6, 7, 9, 10 };
	constexpr int32 ClearFloorOfDay(int32 Day) { return Day <= 10 ? ClearFirstFloor + (Day - 1) / 2 : Day <= 12 ? 7 : Day <= 14 ? 9 : 10; }

	/** The floors the clear run walks: all of them, or the ones in -UnchangedClearFloors=3,6 ("none": no floor, only the
	 *  way home; "all": every floor). The package build passes the floors a push touched (Tools/ci/Select-Floors.ps1).
	 *  False when the list names something that is not a floor of the run */
	bool GetClearFloors(TSet<int32>& OutFloors)
	{
		OutFloors.Reset();
		for (const int32 Floor : ClearFloors)
		{
			OutFloors.Add(Floor);
		}

		FString Asked;
		// the list has commas in it, which the parser stops at unless told not to
		if (!FParse::Value(FCommandLine::Get(), TEXT("UnchangedClearFloors="), Asked, false) || Asked == TEXT("all"))
		{
			return true;
		}

#if UE_BUILD_SHIPPING
		// a day is skipped with Unchanged.Day, which a shipped build does not have: everything is walked
		return true;
#else
		OutFloors.Reset();
		if (Asked == TEXT("none"))
		{
			return true;
		}

		TArray<FString> Parts;
		Asked.ParseIntoArray(Parts, TEXT(","));
		for (const FString& Part : Parts)
		{
			const int32 Floor = FCString::Atoi(*Part);
			if (Part != FString::FromInt(Floor) || Floor < ClearFirstFloor || Floor > ClearLastFloor)
			{
				return false;
			}
			OutFloors.Add(Floor == 8 ? 7 : Floor);
		}
		return Parts.Num() > 0;
#endif
	}
}

UUnchangedAutoPlay::UUnchangedAutoPlay()
{
	PrimaryComponentTick.bCanEverTick = true;
	// the run opens the menu too, and has to be able to close it
	PrimaryComponentTick.bTickEvenWhenPaused = true;
}

bool UUnchangedAutoPlay::IsRequested()
{
	return !GetMode().IsEmpty();
}

AUnchangedPlayerController* UUnchangedAutoPlay::GetPlayer() const
{
	return Cast<AUnchangedPlayerController>(GetOwner());
}

void UUnchangedAutoPlay::Teleport(const FVector& At, float After)
{
	FStep Step;
	Step.Type = EStep::Teleport;
	Step.Target = At;
	Steps.Add(Step);
	if (After > 0.0f)
	{
		Wait(After);
	}
}

void UUnchangedAutoPlay::StandOn(float X, float Y, float Deck, float After)
{
	// the capsule's middle stands about 92 above the deck it is on
	Teleport(FVector(X, Y, Deck + 92.0f), After);
}

void UUnchangedAutoPlay::ShotStep(const FString& Name, int32 Floor, FName Record, float After)
{
	// a still saved as Saved/Shots/<Name>.png; Floor other than 0 keeps the HUD in it, Record opens that record first
	FStep Step;
	Step.Type = EStep::Shot;
	Step.Sentence = Name;
	Step.Floor = Floor;
	Step.DoorId = Record;
	Steps.Add(Step);
	if (After > 0.0f)
	{
		Wait(After);
	}
}

void UUnchangedAutoPlay::TapKey(const TCHAR* Key)
{
	// a real key, down and up, through the player's own input
	FStep Step;
	Step.Type = EStep::Key;
	Step.Sentence = Key;
	Step.Floor = 1;
	Steps.Add(Step);
	Wait(0.15f);
	Step.Floor = 0;
	Steps.Add(Step);
	Wait(0.6f);
}

void UUnchangedAutoPlay::Console(const FString& Command)
{
	FStep Step;
	Step.Type = EStep::Console;
	Step.Sentence = Command;
	Steps.Add(Step);
}

void UUnchangedAutoPlay::DescendCentralFlight()
{
	// the central flight of one storey down, from the walkway to the door side of the level below
	Goto(AUnchangedVilla::StairLane(false, false), 470.0f);
	Goto(AUnchangedVilla::StairLane(false, false), 1215.0f);
	Goto(AUnchangedVilla::StairLane(false, true), 1215.0f);
	Goto(AUnchangedVilla::StairLane(false, true), 470.0f);
	Wait(0.3f);
}

void UUnchangedAutoPlay::ClimbCentralFlight()
{
	// the central flight of one storey, from the door side up to the next level's walkway
	Goto(AUnchangedVilla::StairLane(false, true), 470.0f);
	Goto(AUnchangedVilla::StairLane(false, true), 1215.0f);
	Goto(AUnchangedVilla::StairLane(false, false), 1215.0f);
	Goto(AUnchangedVilla::StairLane(false, false), 470.0f);
	Wait(0.3f);
}

void UUnchangedAutoPlay::Goto(float X, float Y)
{
	FStep Step;
	Step.Type = EStep::Goto;
	Step.Target = FVector(X, Y, 0.0f);
	Steps.Add(Step);
}

void UUnchangedAutoPlay::Look(float X, float Y, float Z)
{
	FStep Step;
	Step.Type = EStep::Look;
	Step.Target = FVector(X, Y, Z);
	Steps.Add(Step);
}

void UUnchangedAutoPlay::LookClose(float X, float Y, float Z)
{
	FStep Step;
	Step.Type = EStep::Look;
	Step.Target = FVector(X, Y, Z);
	// the tolerance in degrees; a plain Look stops within one
	Step.Seconds = 0.12f;
	Steps.Add(Step);
}

void UUnchangedAutoPlay::Press(EUnchangedInput Input, float After)
{
	FStep Step;
	Step.Type = EStep::Press;
	Step.Input = Input;
	Steps.Add(Step);
	Wait(After);
}

void UUnchangedAutoPlay::Wait(float Seconds)
{
	FStep Step;
	Step.Type = EStep::Wait;
	Step.Seconds = Seconds;
	Steps.Add(Step);
}

void UUnchangedAutoPlay::Photo()
{
	FStep Raise;
	Raise.Type = EStep::Camera;
	Steps.Add(Raise);
	Wait(0.7f);

	FStep Shutter;
	Shutter.Type = EStep::Shutter;
	Steps.Add(Shutter);
	Wait(1.0f);

	Steps.Add(Raise);
	Wait(0.3f);
}

void UUnchangedAutoPlay::PhotoLedger()
{
	// the office door is in the middle of its north wall
	Goto(1155.0f, -60.0f);
	Goto(1155.0f, -330.0f);
	Look(1250.0f, -430.0f, 77.0f);
	// read first, as the company's first message asks: photographed unread, the ledger opens by itself
	Press(EUnchangedInput::Primary, 2.5f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();
	Goto(1155.0f, -60.0f);
}

void UUnchangedAutoPlay::CheckBoards(float FloorZ, bool bPlan)
{
	WalkTo(ESpot::Board);
	Look(1000.0f, 98.0f, FloorZ + 160.0f);
	Photo();
	if (bPlan)
	{
		Goto(1300.0f, 0.0f);
		Look(1300.0f, 98.0f, FloorZ + 160.0f);
		Photo();
	}
}

void UUnchangedAutoPlay::WaitForPages(const TCHAR* DoorId)
{
	FStep Step;
	Step.Type = EStep::WaitPages;
	Step.DoorId = DoorId;
	Steps.Add(Step);
}

void UUnchangedAutoPlay::TakeElevator(int32 ToFloor)
{
	if (ToFloor > 1)
	{
		// the lobby car stands against the west wall with its doors on the lobby
		Goto(320.0f, 0.0f);
		Goto(100.0f, 0.0f);
	}
	else
	{
		WalkTo(ESpot::Cabin);
	}

	FStep Step;
	Step.Type = EStep::PressFloor;
	Step.Floor = ToFloor;
	Steps.Add(Step);
	Wait(0.3f);

	Step.Type = EStep::WaitElevator;
	Steps.Add(Step);
	Wait(0.3f);

	if (ToFloor == 1)
	{
		// straight out through the lobby car's doors before heading anywhere
		Goto(320.0f, 0.0f);
	}

	// upstairs it arrives in the west car, where the floor routes start
	Spot = ESpot::Cabin;
}

namespace
{
	const FVector2D Bar(1400.0f, 0.0f);
}

void UUnchangedAutoPlay::WalkTo(ESpot To)
{
	// the way from the bar to each place; corners need their own points
	const auto PathFromBar = [](ESpot Place) -> TArray<FVector2D>
	{
		switch (Place)
		{
		case ESpot::Cabin:     return { { 1400.0f, -300.0f }, { 1400.0f, -600.0f } };
		case ESpot::Board:     return { { 1000.0f, 0.0f } };
		case ESpot::West:      return { { 170.0f, 0.0f } };
		case ESpot::NorthEnd:  return { { 100.0f, 0.0f }, { 100.0f, 1430.0f } };
		case ESpot::NorthTip:  return { { 100.0f, 0.0f }, { 100.0f, 1500.0f }, { 630.0f, 1500.0f } };
		case ESpot::SouthTip:  return { { 100.0f, 0.0f }, { 100.0f, -1500.0f }, { 630.0f, -1500.0f } };
		case ESpot::SouthEnd:  return { { 100.0f, 0.0f }, { 100.0f, -1430.0f } };
		case ESpot::EastWing:  return { { 3100.0f, 0.0f }, { 3100.0f, -1000.0f } };
		case ESpot::EastNorthEnd: return { { 3100.0f, 0.0f }, { 3100.0f, 1430.0f } };
		case ESpot::EastSouthEnd: return { { 3100.0f, 0.0f }, { 3100.0f, -1430.0f } };
		case ESpot::EastNorthTip: return { { 3100.0f, 0.0f }, { 3100.0f, 1500.0f }, { 2570.0f, 1500.0f } };
		case ESpot::EastSouthTip: return { { 3100.0f, 0.0f }, { 3100.0f, -1500.0f }, { 2570.0f, -1500.0f } };
		}
		return {};
	};

	TArray<FVector2D> Back = PathFromBar(Spot);
	Back.Pop();
	Algo::Reverse(Back);
	for (const FVector2D& Point : Back)
	{
		Goto(Point.X, Point.Y);
	}
	Goto(Bar.X, Bar.Y);
	for (const FVector2D& Point : PathFromBar(To))
	{
		Goto(Point.X, Point.Y);
	}
	Spot = To;
}

void UUnchangedAutoPlay::Deliver(ESpot Where, float X, float Y, float Z)
{
	WalkTo(Where);
	Look(X, Y, Z);
	Press(EUnchangedInput::Knock);
	Press(EUnchangedInput::Knock);
}

void UUnchangedAutoPlay::BuildClear()
{
	TSet<int32> Floors;
	if (!GetClearFloors(Floors))
	{
		Finish(false, FString::Printf(TEXT("-UnchangedClearFloors takes floors %d to %d with commas between them, 'all' or 'none'"), ClearFirstFloor, ClearLastFloor));
		return;
	}
	{
		TArray<FString> Walked, Skipped;
		for (const int32 Floor : ClearFloors)
		{
			(Floors.Contains(Floor) ? Walked : Skipped).Add(FString::FromInt(Floor));
		}
		ClearNote = FString::Printf(TEXT("walked floors %s; skipped %s"),
			Walked.Num() > 0 ? *FString::Join(Walked, TEXT(",")) : TEXT("none"), Skipped.Num() > 0 ? *FString::Join(Skipped, TEXT(",")) : TEXT("none"));
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY clear run: %s"), *ClearNote);
	}

	// The whole route is laid out first, every day of it, and the days of floors nobody asked for are taken out at the
	// end: a day that is walked is walked step for step as in the full run. Where each day's steps begin, and after the
	// last of them where the way out with the book begins
	int32 DayStart[ClearLastDay + 2] = {};
	const auto StartDay = [&](int32 Day) { DayStart[Day] = Steps.Num(); };

	const FName Door202(TEXT("F2_202"));
	const FName Door204(TEXT("F2_204"));

	auto Check = [this](EUnchangedStage Stage)
	{
		FStep Step;
		Step.Type = EStep::Check;
		Step.Stage = Stage;
		Steps.Add(Step);
	};

	// floor 3 takes cargo the moment a lit door goes dark
	const auto WaitForDark = [this](const TCHAR* DoorId)
	{
		FStep Step;
		Step.Type = EStep::WaitDark;
		Step.DoorId = DoorId;
		Steps.Add(Step);
	};

	// doors with nothing special about them: floor 2 takes two knocks, floor 3 none
	const auto DeliverPlain = [this](ESpot Where, float X, float Y, float Z, int32 Knocks)
	{
		WalkTo(Where);
		Look(X, Y, Z);
		for (int32 i = 0; i < Knocks; ++i)
		{
			Press(EUnchangedInput::Knock);
		}
		Press(EUnchangedInput::Place, 1.5f);
	};

	// --- day 1 ---
	StartDay(1);
	Wait(1.5f);
	PhotoLedger();
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	TakeElevator(2);

	WalkTo(ESpot::Board);
	Look(1000.0f, 98.0f, Floor2 + 160.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();

	// the evacuation plan next to it
	Goto(1300.0f, 0.0f);
	Look(1300.0f, 98.0f, Floor2 + 160.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();

	// The tablet in use, for whoever watches the run; the route itself never needs it. Day 1: every page once
	{
		using ETabletPage = AUnchangedPlayerController::ETabletPage;
		OpenTablet(ETabletPage::Tasks, 3.0f);
		ShowTabletPage(ETabletPage::Records, 0.3f);
		ShowTabletFloor(TEXT("F2"), 3.0f);
		ShowTabletPage(ETabletPage::Notebook, 2.0f);
		ShowTabletPage(ETabletPage::Rulebook, 2.0f);
		ShowTabletPage(ETabletPage::Controls, 2.0f);
		CloseTablet(0.6f);
	}

	// no knock on purpose: this is what a hit looks like
	WalkTo(ESpot::West);
	Look(2.0f, 0.0f, Floor2 + 105.0f);
	Press(EUnchangedInput::Place, 3.0f);

	Press(EUnchangedInput::Knock);
	Press(EUnchangedInput::Knock);
	Press(EUnchangedInput::Place, 1.5f);

	DeliverPlain(ESpot::NorthEnd, 100.0f, 1598.0f, Floor2 + 105.0f, 2);
	DeliverPlain(ESpot::SouthEnd, 100.0f, -1598.0f, Floor2 + 105.0f, 2);
	DeliverPlain(ESpot::EastNorthEnd, 3100.0f, 1598.0f, Floor2 + 105.0f, 2);
	Wait(0.5f);
	Check(EUnchangedStage::DayDone);

	TakeElevator(1);

	// the day's records read, and what was made of them written down, before the day is left
	Review(2, TEXT("두 번 두드리면 안전하다."), TEXT("노크를 안 해도 화물을 둘 수 있다."), false);
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- day 2 ---
	StartDay(2);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	TakeElevator(2);

	WalkTo(ESpot::Board);
	Look(1000.0f, 98.0f, Floor2 + 160.0f);
	Photo();

	// each door's note hangs beside it
	WalkTo(ESpot::SouthTip);
	Look(650.0f, -1598.0f, Floor2 + 140.0f);
	Photo();

	// 204 answers the knock; the cargo waits until the sound stops
	Look(798.0f, -1500.0f, Floor2 + 105.0f);
	Press(EUnchangedInput::Knock, 0.5f);
	Press(EUnchangedInput::Knock, 0.5f);
	{
		FStep Step;
		Step.Type = EStep::WaitReplyEnd;
		Step.DoorId = Door204;
		Steps.Add(Step);
	}
	Wait(0.6f);
	Press(EUnchangedInput::Place, 1.5f);

	// 202 only takes cargo while its light is off
	WalkTo(ESpot::NorthTip);
	Look(650.0f, 1598.0f, Floor2 + 140.0f);
	Photo();
	Look(798.0f, 1500.0f, Floor2 + 105.0f);
	{
		// out of a lit stretch first, so the two knocks land on a dark door; they light it, then it goes out again
		FStep Step;
		Step.Type = EStep::WaitDark;
		Step.DoorId = Door202;
		Steps.Add(Step);
		Press(EUnchangedInput::Knock, 0.5f);
		Press(EUnchangedInput::Knock, 0.5f);
		Steps.Add(Step);
	}
	Press(EUnchangedInput::Place, 2.0f);

	DeliverPlain(ESpot::EastNorthTip, 2402.0f, 1500.0f, Floor2 + 105.0f, 2);

	// 208 knocks first; the note beside it warns not to answer
	WalkTo(ESpot::EastSouthTip);
	Look(2550.0f, -1598.0f, Floor2 + 140.0f);
	Photo();
	Look(2402.0f, -1500.0f, Floor2 + 105.0f);
	{
		FStep Step;
		Step.Type = EStep::WaitQuiet;
		Step.DoorId = TEXT("F2_208");
		Steps.Add(Step);
	}
	Press(EUnchangedInput::Knock, 0.5f);
	Press(EUnchangedInput::Knock, 0.5f);
	Press(EUnchangedInput::Place, 1.5f);

	DeliverPlain(ESpot::EastSouthEnd, 3100.0f, -1598.0f, Floor2 + 105.0f, 2);
	Wait(0.5f);
	Check(EUnchangedStage::DayDone);

	// day 2: two of the notes side by side, then one under the other, set by their "together" buttons
	{
		using ETabletPage = AUnchangedPlayerController::ETabletPage;
		OpenTablet(ETabletPage::Records, 0.3f);
		ShowTabletFloor(TEXT("F2"), 2.0f);
		ClickUi(TEXT("together"), TEXT("EV-2-N1"), 0, 1.0f);
		ClickUi(TEXT("together"), TEXT("EV-2-N2"), 0, 4.0f);
		ClickUi(TEXT("mode"), nullptr, 1, 3.5f);
		ClickUi(TEXT("mode"), nullptr, 0, 0.5f);
		CloseTablet(0.6f);
	}

	TakeElevator(1);

	// the day's records read, and what was made of them written down, before the day is left
	Review(2, TEXT("불이 꺼져 있을 때 두면 안전하다."), TEXT("문 안에서 소리가 나는 동안 두면 다친다."), false);
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	const auto DescendCentral = [this]()
	{
		Goto(AUnchangedVilla::StairLane(false, false), 470.0f);
		Goto(AUnchangedVilla::StairLane(false, false), 1215.0f);
		Goto(AUnchangedVilla::StairLane(false, true), 1215.0f);
		Goto(AUnchangedVilla::StairLane(false, true), 470.0f);
		Wait(0.3f);
	};
	// up the central stairs to floor 3, across its corridor, then EastFlights storeys up the east stairs
	const auto UpByStairs = [&](int32 EastFlights)
	{
		// the doors open by hand; the run opens them all at once, as the stairs route does
		FStep Open;
		Open.Type = EStep::OpenStairs;
		Steps.Add(Open);

		Goto(1300.0f, 250.0f);
		Goto(1700.0f, 250.0f);
		Goto(1700.0f, 445.0f);
		ClimbCentralFlight();
		ClimbCentralFlight();

		// two floors in one stairwell is the most; floor 3's corridor to the east stairs, standing still if its lights go
		Goto(1700.0f, 445.0f);
		Goto(1600.0f, 0.0f);
		Goto(3245.0f, 0.0f);
		for (int32 i = 0; i < EastFlights; ++i)
		{
			Goto(3245.0f, AUnchangedVilla::StairLane(true, true));
			Goto(4015.0f, AUnchangedVilla::StairLane(true, true));
			Goto(4015.0f, AUnchangedVilla::StairLane(true, false));
			Goto(3245.0f, AUnchangedVilla::StairLane(true, false));
		}
		Goto(3245.0f, 0.0f);
		Goto(3100.0f, 0.0f);
		Spot = ESpot::Board;
	};
	const auto UpToFloor4 = [&]() { UpByStairs(1); };
	const auto UpToFloor5 = [&]() { UpByStairs(2); };
	const auto DownByStairs = [&](int32 Storeys)
	{
		Goto(1600.0f, 0.0f);
		Goto(1700.0f, 445.0f);
		for (int32 i = 0; i < Storeys; ++i)
		{
			DescendCentral();
		}
		Goto(1700.0f, 445.0f);
		Goto(1700.0f, 250.0f);
		Goto(1300.0f, 250.0f);
	};
	const auto DownToLobby = [&]() { DownByStairs(3); };
	// floor 3 by the stairs: the elevator stops after floor 2. Two central flights, out into floor 3's hall by the cars
	const auto UpToFloor3 = [&]()
	{
		FStep Open;
		Open.Type = EStep::OpenStairs;
		Steps.Add(Open);
		Goto(1300.0f, 250.0f);
		Goto(1700.0f, 250.0f);
		Goto(1700.0f, 445.0f);
		ClimbCentralFlight();
		ClimbCentralFlight();
		Goto(1700.0f, 445.0f);
		Goto(1600.0f, 0.0f);
		Goto(1400.0f, -420.0f);
		Spot = ESpot::Cabin;
	};

	// --- day 3: floor 3, nothing is knocked ---
	StartDay(3);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	UpToFloor3();

	// the torn page with the rule lies right outside the elevator: read it, then keep it
	Goto(1400.0f, -420.0f);
	Look(1470.0f, -320.0f, Floor3 + 1.0f);
	Press(EUnchangedInput::Primary, 1.0f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();

	WalkTo(ESpot::Board);
	Look(1000.0f, 98.0f, Floor3 + 160.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();
	Look(850.0f, 98.0f, Floor3 + 140.0f);
	Photo();
	Goto(1300.0f, 0.0f);
	Look(1300.0f, 98.0f, Floor3 + 160.0f);
	Photo();
	Spot = ESpot::Board;

	// 303 lights up and goes dark; the piece lying in front of it is the other half of the rule
	WalkTo(ESpot::West);
	Look(70.0f, 30.0f, Floor3 + 1.0f);
	Photo();
	Look(2.0f, 0.0f, Floor3 + 105.0f);
	WaitForDark(TEXT("F3_303"));
	Press(EUnchangedInput::Place, 1.5f);

	DeliverPlain(ESpot::NorthEnd, 100.0f, 1598.0f, Floor3 + 105.0f, 0);
	DeliverPlain(ESpot::SouthEnd, 100.0f, -1598.0f, Floor3 + 105.0f, 0);
	DeliverPlain(ESpot::EastNorthTip, 2402.0f, 1500.0f, Floor3 + 105.0f, 0);
	Wait(0.5f);
	Check(EUnchangedStage::DayDone);

	// day 3: the two torn pieces dragged next to each other in the list and read as one sheet
	{
		using ETabletPage = AUnchangedPlayerController::ETabletPage;
		OpenTablet(ETabletPage::Records, 0.3f);
		ShowTabletFloor(TEXT("F3"), 2.0f);
		DragRecord(TEXT("EV-3-T4"), TEXT("EV-3-T1"), 2.0f);
		ClickUi(TEXT("together"), TEXT("EV-3-T1"), 0, 1.0f);
		ClickUi(TEXT("together"), TEXT("EV-3-T4"), 0, 1.0f);
		ClickUi(TEXT("mode"), nullptr, 1, 4.5f);
		CloseTablet(0.6f);
	}

	WalkTo(ESpot::Cabin);
	DownByStairs(2);

	// the day's records read, and what was made of them written down, before the day is left
	Review(3, TEXT("문 아래 불이 꺼진 뒤에 두면 안전하다."), TEXT("젖은 매트를 밟으면 다친다."), false, TEXT("문 아래 불이 꺼져 있을 때 두면 다친다."));
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- day 4: the board is damaged; one knock shows what that costs ---
	StartDay(4);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	UpToFloor3();

	WalkTo(ESpot::Board);
	Look(1000.0f, 98.0f, Floor3 + 160.0f);
	Press(EUnchangedInput::Primary, 3.5f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();

	WalkTo(ESpot::NorthTip);
	Look(798.0f, 1500.0f, Floor3 + 105.0f);
	Press(EUnchangedInput::Knock, 3.0f);
	WaitForPages(TEXT("F3_302"));
	Press(EUnchangedInput::Place, 1.5f);

	WalkTo(ESpot::SouthTip);
	Look(798.0f, -1500.0f, Floor3 + 105.0f);
	WaitForPages(TEXT("F3_304"));
	Press(EUnchangedInput::Place, 1.5f);

	WalkTo(ESpot::EastNorthEnd);
	Look(3060.0f, 1530.0f, Floor3 + 1.0f);
	Photo();
	Look(3100.0f, 1598.0f, Floor3 + 105.0f);
	WaitForDark(TEXT("F3_306"));
	Press(EUnchangedInput::Place, 1.5f);

	DeliverPlain(ESpot::EastSouthTip, 2402.0f, -1500.0f, Floor3 + 105.0f, 0);
	DeliverPlain(ESpot::EastSouthEnd, 3100.0f, -1598.0f, Floor3 + 105.0f, 0);
	Wait(1.0f);
	Check(EUnchangedStage::DayDone);

	WalkTo(ESpot::Cabin);
	DownByStairs(2);

	// the day's records read, and what was made of them written down, before the day is left
	Review(3, TEXT("종이 소리가 그친 뒤에 두면 안전하다."), TEXT("문을 두드리면 다친다."), false);
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- days 5 and 6: floor 4 is reached by changing stairwells on floor 3 ---

	// along the far side of the bar past the door the plan doesn't have
	const auto ToWestWing = [this]()
	{
		Goto(1400.0f, 0.0f);
		Goto(1000.0f, -60.0f);
		Goto(150.0f, -60.0f);
	};
	const auto ToEastWing = [this]()
	{
		Goto(150.0f, -60.0f);
		Goto(1000.0f, -60.0f);
		Goto(1400.0f, 0.0f);
		// floor 4's lamps go out one by one: a step into the central stairwell and back lights them again, one fewer
		Goto(1600.0f, 0.0f);
		Goto(1700.0f, 470.0f);
		Wait(0.8f);
		Goto(1600.0f, 0.0f);
		Goto(3100.0f, 0.0f);
	};
	// shoes pointing out only turn back while unwatched: look away until they do, then place while watching
	const auto PlaceAtShoes = [this](const TCHAR* DoorId, float X, float Y)
	{
		Look(X, Y, Floor4 + 105.0f);
		FStep Step;
		Step.Type = EStep::WaitShoesIn;
		Step.DoorId = DoorId;
		Steps.Add(Step);
		Look(X, Y, Floor4 + 105.0f);
		Press(EUnchangedInput::Place, 1.5f);
	};

	// --- day 5 ---
	StartDay(5);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	UpToFloor4();
	CheckBoards(Floor4, true);
	PeekRecords(4);

	// 401 has one shoe today; the other lies on the bar, on the way west
	Goto(1400.0f, 0.0f);
	Goto(1000.0f, -60.0f);
	Goto(770.0f, -30.0f);
	Look(700.0f, -62.0f, Floor4 + 3.0f);
	Press(EUnchangedInput::Primary, 0.8f);

	ToWestWing();
	Goto(170.0f, 0.0f);
	PlaceAtShoes(TEXT("F4_403"), 2.0f, 0.0f);
	Goto(100.0f, 1430.0f);
	Look(100.0f, 1598.0f, Floor4 + 105.0f);
	Press(EUnchangedInput::Primary, 0.8f);
	PlaceAtShoes(TEXT("F4_401"), 100.0f, 1598.0f);
	Goto(100.0f, 0.0f);
	Goto(100.0f, -1430.0f);
	PlaceAtShoes(TEXT("F4_405"), 100.0f, -1598.0f);
	Goto(100.0f, -60.0f);

	ToEastWing();
	// after the stairwell every pair of shoes points out for a while, so every door waits for its pair
	Goto(3100.0f, 1430.0f);
	PlaceAtShoes(TEXT("F4_406"), 3100.0f, 1598.0f);
	Goto(3100.0f, -1500.0f);
	Goto(2570.0f, -1500.0f);
	PlaceAtShoes(TEXT("F4_408"), 2402.0f, -1500.0f);
	Wait(1.0f);
	Check(EUnchangedStage::DayDone);

	Goto(3100.0f, -1500.0f);
	Goto(3100.0f, 0.0f);
	DownToLobby();
	// the day's records read, and what was made of them written down, before the day is left
	Review(4, TEXT("신발이 문 쪽을 보고 있으면 둬도 된다."), TEXT("안내도에 없는 문에 화물을 두면 다친다."), true, TEXT("신발이 문 쪽을 보고 있으면 다친다."));
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- day 6: the board has lost its second rule and the extra door says 404 ---
	StartDay(6);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	UpToFloor4();
	CheckBoards(Floor4, false);
	PeekRecords(4);

	// 402 has one shoe today; the other lies further east on the bar
	Goto(1400.0f, 0.0f);
	Goto(1830.0f, -30.0f);
	Look(1900.0f, -62.0f, Floor4 + 3.0f);
	Press(EUnchangedInput::Primary, 0.8f);

	ToWestWing();
	Goto(100.0f, 0.0f);
	Goto(100.0f, 1430.0f);
	PlaceAtShoes(TEXT("F4_401"), 100.0f, 1598.0f);
	Goto(100.0f, 1500.0f);
	Goto(630.0f, 1500.0f);
	Look(798.0f, 1500.0f, Floor4 + 105.0f);
	Press(EUnchangedInput::Primary, 0.8f);
	PlaceAtShoes(TEXT("F4_402"), 798.0f, 1500.0f);
	Goto(100.0f, 1500.0f);
	Goto(100.0f, -1500.0f);
	Goto(630.0f, -1500.0f);
	PlaceAtShoes(TEXT("F4_404"), 798.0f, -1500.0f);
	Goto(100.0f, -1500.0f);
	Goto(100.0f, -60.0f);

	ToEastWing();
	Goto(3100.0f, 1500.0f);
	Goto(2570.0f, 1500.0f);
	PlaceAtShoes(TEXT("F4_407"), 2402.0f, 1500.0f);
	Goto(3100.0f, 1500.0f);
	Goto(3100.0f, -1430.0f);
	PlaceAtShoes(TEXT("F4_409"), 3100.0f, -1598.0f);
	Wait(1.0f);

	// the sixth box has no room number left on its label: it goes to no door and back to the counter, and only then is the day done
	Goto(3100.0f, 0.0f);
	DownToLobby();
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	Check(EUnchangedStage::DayDone);
	// the day's records read, and what was made of them written down, before the day is left
	Review(4, TEXT("신발이 두 짝 다 있는 문에는 둬도 괜찮다."), TEXT("문 앞 신발이 한 짝뿐인 집에 두면 다친다."), false);
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- days 7 and 8: floor 5 stands in water; nothing there is about where to walk ---

	// The cargo goes on the stand beside the door once no ripples come from under the door and the stand is out of the water.
	// X, Y is the door; the stand is 21 out from the wall and 78 along it on the hinge side (AUnchangedVilla's door spots)
	const auto PlaceOnSill = [this](const TCHAR* DoorId, float X, float Y)
	{
		static const float DoorYaw[10] = { 0.0f, -90.0f, 180.0f, 0.0f, 180.0f, 90.0f, -90.0f, 0.0f, 0.0f, 90.0f };
		const int32 Room = FCString::Atoi(DoorId + FCString::Strlen(DoorId) - 1);
		const FVector Stand = FVector(X, Y, 0.0f) + FRotator(0.0f, DoorYaw[FMath::Clamp(Room, 0, 9)], 0.0f).RotateVector(FVector(21.0f, 78.0f, 0.0f));
		Look(Stand.X, Stand.Y, Floor5 + 8.0f);
		FStep Step;
		Step.Type = EStep::WaitDoorSafe;
		Step.DoorId = DoorId;
		Steps.Add(Step);
		Press(EUnchangedInput::Place, 1.5f);
	};

	// --- day 7: one door that ripples, one with a low sill, and a box adrift on the bar that stays where it is ---
	StartDay(7);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	UpToFloor5();
	CheckBoards(Floor5, true);
	PeekRecords(5);

	Goto(170.0f, 0.0f);
	PlaceOnSill(TEXT("F5_503"), 2.0f, 0.0f);
	Goto(100.0f, 0.0f);
	// 501's stand shows a box in the water today (EV-5-02 line 4): its cargo is not set down, it goes back to the counter
	Goto(100.0f, 1500.0f);
	Goto(630.0f, 1500.0f);
	PlaceOnSill(TEXT("F5_502"), 798.0f, 1500.0f);
	Goto(100.0f, 1500.0f);
	Goto(100.0f, -1430.0f);
	PlaceOnSill(TEXT("F5_505"), 100.0f, -1598.0f);
	Goto(100.0f, 0.0f);
	Goto(3100.0f, 0.0f);
	Goto(3100.0f, -1430.0f);
	PlaceOnSill(TEXT("F5_509"), 3100.0f, -1598.0f);
	Wait(1.0f);

	Goto(3100.0f, 0.0f);
	DownByStairs(4);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	Check(EUnchangedStage::DayDone);
	// the day's records read, and what was made of them written down, before the day is left
	Review(5, TEXT("받침이 물 밖으로 나와 있을 때 두면 괜찮다."), TEXT("문 아래에서 물결이 나올 때 두면 다친다."), true, TEXT("받침이 물 밖으로 나와 있을 때 두면 다친다."));
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- day 8: more doors ripple, and 506 both ripples and has a low sill ---
	StartDay(8);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	UpToFloor5();
	CheckBoards(Floor5, false);
	PeekRecords(5);

	Goto(100.0f, 0.0f);
	Goto(100.0f, 1500.0f);
	Goto(630.0f, 1500.0f);
	PlaceOnSill(TEXT("F5_502"), 798.0f, 1500.0f);
	Goto(100.0f, 1500.0f);
	Goto(100.0f, -1500.0f);
	Goto(630.0f, -1500.0f);
	PlaceOnSill(TEXT("F5_504"), 798.0f, -1500.0f);
	Goto(100.0f, -1500.0f);
	// 507's cargo: 505 and 507 have changed places today, and the water under the plate that says 505 shows 507
	Goto(100.0f, -1430.0f);
	PlaceOnSill(TEXT("F5_505"), 100.0f, -1598.0f);
	Goto(100.0f, 0.0f);
	Goto(3100.0f, 0.0f);
	Goto(3100.0f, 1430.0f);
	PlaceOnSill(TEXT("F5_506"), 3100.0f, 1598.0f);
	// 508's stand shows a box in the water today: its cargo goes back to the counter
	Wait(2.0f);

	Goto(3100.0f, 1500.0f);
	Goto(3100.0f, 0.0f);
	DownByStairs(4);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	Check(EUnchangedStage::DayDone);
	// the day's records read, and what was made of them written down, before the day is left
	Review(5, TEXT("물결이 멎은 뒤에 두면 안전하다."), TEXT("뜬 상자 건지지 마."), false);
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- days 9 and 10: floor 6, where the water climbs to the red line while anyone stands in it ---

	// two storeys by the central stairs, two by the east, then floor 5's corridor back to the central stairs for the last one
	const auto UpToFloor6 = [&]()
	{
		UpByStairs(2);
		Goto(1600.0f, 0.0f);
		Goto(1700.0f, 445.0f);
		ClimbCentralFlight();
		Goto(1700.0f, 445.0f);
		Goto(1600.0f, 0.0f);
		Spot = ESpot::Board;
	};
	// a step into the stairwell drains the floor, so each wing starts with the water low
	const auto DrainFloor6 = [this]()
	{
		Goto(1600.0f, 0.0f);
		Goto(1700.0f, 470.0f);
		Wait(0.8f);
		Goto(1600.0f, 0.0f);
	};
	// on the shelf at chest height; the press itself waits for the reflection to be back underfoot
	const auto PlaceOnShelf = [this](float X, float Y)
	{
		Look(X, Y, Floor6 + 105.0f);
		Press(EUnchangedInput::Place, 1.5f);
	};

	// --- day 9: 603 has a second shelf hung too low, and a tenth door on the bar says 605 ---
	StartDay(9);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	UpToFloor6();
	CheckBoards(Floor6, true);
	PeekRecords(6);
	DrainFloor6();

	Goto(170.0f, 0.0f);
	PlaceOnShelf(2.0f, 0.0f);
	Goto(100.0f, 0.0f);
	Goto(100.0f, 1430.0f);
	PlaceOnShelf(100.0f, 1598.0f);
	Goto(100.0f, -1430.0f);
	PlaceOnShelf(100.0f, -1598.0f);
	Goto(100.0f, 0.0f);
	DrainFloor6();

	Goto(3100.0f, 0.0f);
	Goto(3100.0f, 1500.0f);
	Goto(2570.0f, 1500.0f);
	PlaceOnShelf(2402.0f, 1500.0f);
	Goto(3100.0f, 1500.0f);
	Goto(3100.0f, -1430.0f);
	PlaceOnShelf(3100.0f, -1598.0f);
	Wait(1.0f);
	Check(EUnchangedStage::DayDone);

	Goto(3100.0f, 0.0f);
	DownByStairs(5);
	// the day's records read, and what was made of them written down, before the day is left
	Review(6, TEXT("높은 선반에 올리면 안전하다."), TEXT("물에 비친 내 모습이 발밑에 없을 때 올리면 다친다."), true, TEXT("높은 선반에 올리면 다친다."));
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 5.5f);

	// --- day 10: a second red line, a flower on 604's shelf, 608's second shelf, and a box with its label on the side ---
	// The flower is left where it lies, by the rule: PlaceOnShelf aims at the middle of the door and presses F, and the
	// flower is only ever taken by E aimed at the flower itself, at the far end of the shelf
	StartDay(10);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	UpToFloor6();
	CheckBoards(Floor6, false);
	PeekRecords(6);
	DrainFloor6();

	Goto(100.0f, 0.0f);
	Goto(100.0f, 1500.0f);
	Goto(630.0f, 1500.0f);
	PlaceOnShelf(798.0f, 1500.0f);
	Goto(100.0f, 1500.0f);
	Goto(100.0f, -1500.0f);
	Goto(630.0f, -1500.0f);
	PlaceOnShelf(798.0f, -1500.0f);
	Goto(100.0f, -1500.0f);
	Goto(100.0f, 0.0f);
	DrainFloor6();

	Goto(3100.0f, 0.0f);
	Goto(3100.0f, 1430.0f);
	PlaceOnShelf(3100.0f, 1598.0f);
	Goto(3100.0f, 1500.0f);
	Goto(3100.0f, -1500.0f);
	Goto(2570.0f, -1500.0f);
	PlaceOnShelf(2402.0f, -1500.0f);
	Wait(1.0f);

	// the box with its label on the side goes to no door and back to the counter
	Goto(3100.0f, -1500.0f);
	Goto(3100.0f, 0.0f);
	DownByStairs(5);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 2.0f);
	Check(EUnchangedStage::DayDone);
	// the day's records read, and what was made of them written down, before the day is left
	Review(6, TEXT("비친 모습이 발밑으로 돌아온 뒤에 올리면 괜찮다."), TEXT("비친 쪽이 진짜."), false);
	const auto FrontDoor = [this]()
	{
		Goto(300.0f, -300.0f);
		Look(300.0f, -498.0f, 110.0f);
		Press(EUnchangedInput::Primary, 5.5f);
	};
	FrontDoor();

	// --- days 11 and 12: floors 7 and 8, up the stairs two storeys to a stairwell and down again by the central one ---
	for (int32 Day = 11; Day <= 12; ++Day)
	{
		StartDay(Day);
		AddAlleysDay(Day, true, true);
		FrontDoor();
	}

	// --- days 13 and 14: floor 9, by the elevator again ---
	for (int32 Day = 13; Day <= 14; ++Day)
	{
		StartDay(Day);
		AddFloor9Day(Day);
		FrontDoor();
	}

	// --- days 15 and 16: floor 10. Day 15 ends at the front door by itself; day 16 leaves the book and the door to the
	// way out below ---
	StartDay(15);
	AddFloor10Day(15, true);
	StartDay(16);
	AddFloor10Day(16, true);

	// --- the way out: the book from under the lobby board, then the front door ---
	StartDay(ClearLastDay + 1);
	Goto(300.0f, 330.0f);
	Look(300.0f, 462.0f, 6.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 6.0f);
	Check(EUnchangedStage::Exited);

	// --- only the floors asked for ---
	if (Floors.Num() == UE_ARRAY_COUNT(ClearFloors))
	{
		return;
	}

	// The days in between are finished by Unchanged.Day, the command the other check runs jump with: their cargo counts
	// as delivered and the next day asked for starts in the lobby, at the place every day starts from. Nothing in the
	// game's own judgement knows about the run; a day that is walked is judged as it always is
	const TArray<FStep> Route = MoveTemp(Steps);
	Steps.Reset();
	// the day the game is on when the route gets here
	int32 Today = 1;
	const auto SkipTo = [&](int32 Day)
	{
		if (Today >= Day)
		{
			return;
		}
		if (Steps.IsEmpty())
		{
			Wait(1.5f);
		}
		Console(FString::Printf(TEXT("Unchanged.Day %d"), Day));
		// the black screen between days, as after walking out of the front door
		Wait(5.5f);
		Today = Day;
	};

	for (int32 Day = 1; Day <= ClearLastDay; ++Day)
	{
		if (!Floors.Contains(ClearFloorOfDay(Day)))
		{
			continue;
		}
		SkipTo(Day);
		for (int32 i = DayStart[Day]; i < DayStart[Day + 1]; ++i)
		{
			Steps.Add(Route[i]);
		}
		// every day but the last ends at the front door, which starts the next
		Today = Day + 1;
	}

	// The ending is always reached. With the last day's floor left out, that day's round counts as walked
	// (Unchanged.FinishDay, as in BuildEndingQa) and only the book and the front door are left
	if (!Floors.Contains(ClearFloorOfDay(ClearLastDay)))
	{
		SkipTo(ClearLastDay);
		Console(TEXT("Unchanged.FinishDay"));
		Wait(2.0f);
		Check(EUnchangedStage::AllDelivered);
		Goto(300.0f, 250.0f);
	}
	for (int32 i = DayStart[ClearLastDay + 1]; i < Route.Num(); ++i)
	{
		Steps.Add(Route[i]);
	}
}

void UUnchangedAutoPlay::BuildFail()
{
	Wait(1.0f);
	PhotoLedger();
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary);
	TakeElevator(2);
	CheckBoards(Floor2, true);
	WalkTo(ESpot::West);
	Look(2.0f, 0.0f, Floor2 + 105.0f);
	for (int32 i = 0; i < UUnchangedDeliverySubsystem::MaxFlowers; ++i)
	{
		// a door spares the hand it has just hurt for a second and a half
		Press(EUnchangedInput::Place, 2.0f);
	}
	// the same day comes back with every flower, and its cargo is at the counter again
	FStep Retried;
	Retried.Type = EStep::WaitRetried;
	Steps.Add(Retried);
	Wait(1.0f);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	FStep Carrying;
	Carrying.Type = EStep::CheckCarrying;
	Steps.Add(Carrying);
}

void UUnchangedAutoPlay::Write(const TCHAR* Sentence)
{
	FStep Step;
	Step.Type = EStep::Write;
	Step.Sentence = Sentence;
	Steps.Add(Step);
	Step.Type = EStep::WaitWritten;
	Steps.Add(Step);
	// the verdict is in the notebook now; long enough to read on screen
	Wait(7.0f);
}

void UUnchangedAutoPlay::BuildNotebook()
{
	Wait(1.0f);
	PhotoLedger();
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary);
	TakeElevator(2);
	CheckBoards(Floor2, true);

	// one hit and one safe delivery, so the notebook has something to remember
	WalkTo(ESpot::West);
	Look(2.0f, 0.0f, Floor2 + 105.0f);
	Press(EUnchangedInput::Place, 2.0f);
	Press(EUnchangedInput::Knock);
	Press(EUnchangedInput::Knock);
	Press(EUnchangedInput::Place, 1.5f);

	FStep Open;
	Open.Type = EStep::OpenNotebook;
	Steps.Add(Open);
	Wait(1.0f);

	Write(TEXT("노크를 안 해도 화물을 둘 수 있다."));
	Write(TEXT("두 번 두드리면 안전하다."));
	Write(TEXT("불이 켜져 있어도 괜찮다."));
}

void UUnchangedAutoPlay::CycleView(float After)
{
	FStep Step;
	Step.Type = EStep::CycleView;
	Steps.Add(Step);
	Wait(After);
}

void UUnchangedAutoPlay::BuildModel()
{
	// the view order is first person -> rear -> front; only first person reaches interactables
	Wait(0.5f);
	CycleView(2.0f);
	Goto(700.0f, 230.0f);
	Wait(1.5f);
	CycleView(5.0f);
	CycleView(0.3f);
	PhotoLedger();
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary);
	TakeElevator(2);

	CycleView(0.5f);
	WalkTo(ESpot::Board);
	CycleView(0.5f);
	WalkTo(ESpot::West);
	Wait(3.0f);
}

void UUnchangedAutoPlay::BuildMap()
{
	// reads the floor 2 plan and photographs it; the game's own screenshots are for checking how it looks
	const auto Shot = [this]()
	{
		FStep Step;
		Step.Type = EStep::Screenshot;
		Steps.Add(Step);
		Wait(0.5f);
	};

	Wait(1.0f);
	PhotoLedger();
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary);
	TakeElevator(2);

	WalkTo(ESpot::Board);
	Goto(1300.0f, 0.0f);
	Look(1300.0f, 98.0f, Floor2 + 160.0f);
	Wait(0.3f);
	Shot();
	Press(EUnchangedInput::Primary, 1.0f);
	Shot();
	Press(EUnchangedInput::Primary, 0.5f);
	Photo();
	Shot();

	FStep Open;
	Open.Type = EStep::OpenNotebook;
	Steps.Add(Open);
	Wait(0.5f);

	FStep Page;
	Page.Type = EStep::ShowPage;
	Page.Page = AUnchangedPlayerController::ETabletPage::Records;
	Steps.Add(Page);
	Wait(1.0f);
	Shot();
}

void UUnchangedAutoPlay::BuildPages()
{
	// every tablet page once, with the UI in the picture: for checking the font, line breaks and the layout of each page
	Wait(1.0f);
	PhotoLedger();

	FStep Open;
	Open.Type = EStep::OpenNotebook;
	Steps.Add(Open);
	Wait(0.5f);

	using ETabletPage = AUnchangedPlayerController::ETabletPage;
	for (const ETabletPage Shown : { ETabletPage::Tasks, ETabletPage::Records, ETabletPage::Notebook, ETabletPage::Rulebook, ETabletPage::Controls })
	{
		FStep Page;
		Page.Type = EStep::ShowPage;
		Page.Page = Shown;
		Steps.Add(Page);
		Wait(1.0f);

		FStep Shot;
		Shot.Type = EStep::Screenshot;
		Steps.Add(Shot);
		Wait(1.0f);
	}
}

void UUnchangedAutoPlay::BuildKeys()
{
	// Real key events through the player's input, not the handlers called directly as every other run does:
	// this is the run that notices a key that stopped reaching its Input Action.
	const auto Tap = [this](const TCHAR* Key, const TCHAR* What, int32 Expected)
	{
		FStep Step;
		Step.Type = EStep::Key;
		Step.Sentence = Key;
		Step.Floor = 1;
		Steps.Add(Step);
		Wait(0.15f);
		Step.Floor = 0;
		Steps.Add(Step);
		Wait(0.3f);

		Step.Type = EStep::CheckUi;
		Step.Source = What;
		Step.Floor = Expected;
		Steps.Add(Step);
	};

	Wait(1.5f);
	Tap(TEXT("Tab"), TEXT("tablet"), 1);
	Tap(TEXT("Five"), TEXT("page"), (int32)AUnchangedPlayerController::ETabletPage::Controls);
	Tap(TEXT("Two"), TEXT("page"), (int32)AUnchangedPlayerController::ETabletPage::Records);
	Tap(TEXT("Three"), TEXT("page"), (int32)AUnchangedPlayerController::ETabletPage::Notebook);
	Tap(TEXT("Four"), TEXT("page"), (int32)AUnchangedPlayerController::ETabletPage::Rulebook);
	Tap(TEXT("One"), TEXT("page"), (int32)AUnchangedPlayerController::ETabletPage::Tasks);
	Tap(TEXT("Tab"), TEXT("tablet"), 0);
	Tap(TEXT("C"), TEXT("camera"), 1);
	Tap(TEXT("C"), TEXT("camera"), 0);
	Tap(TEXT("Escape"), TEXT("menu"), 1);
	Tap(TEXT("M"), TEXT("menu"), 0);
}

void UUnchangedAutoPlay::BuildTour()
{
	// the walk for the dev-log short: the first day only, so nothing past the tutorial floor is shown
	const auto ShowPage = [this](AUnchangedPlayerController::ETabletPage Page, float After)
	{
		FStep Step;
		Step.Type = EStep::ShowPage;
		Step.Page = Page;
		Steps.Add(Step);
		Wait(After);
	};
	const auto Keep = [this](const TCHAR* Rule, const TCHAR* Source)
	{
		FStep Step;
		Step.Type = EStep::KeepRule;
		Step.DoorId = TEXT("F2");
		Step.Sentence = Rule;
		Step.Source = Source;
		Steps.Add(Step);
		Wait(0.8f);
	};

	Wait(1.0f);
	PhotoLedger();
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);

	// the stairs stay locked until floor 2's work is over
	Goto(1300.0f, 250.0f);
	Look(1410.0f, 250.0f, 110.0f);
	Press(EUnchangedInput::Primary, 2.5f);

	Goto(1000.0f, 0.0f);
	TakeElevator(2);

	WalkTo(ESpot::Board);
	Look(1000.0f, 98.0f, Floor2 + 160.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();
	Goto(1300.0f, 0.0f);
	Look(1300.0f, 98.0f, Floor2 + 160.0f);
	Photo();

	Deliver(ESpot::West, 2.0f, 0.0f, Floor2 + 105.0f);
	Press(EUnchangedInput::Place, 1.5f);

	Deliver(ESpot::NorthEnd, 100.0f, 1598.0f, Floor2 + 105.0f);
	Press(EUnchangedInput::Place, 2.0f);

	WalkTo(ESpot::EastWing);
	Goto(3100.0f, 0.0f);
	Look(3200.0f, 30.0f, Floor2 + 110.0f);
	Press(EUnchangedInput::Primary, 2.5f);

	FStep Open;
	Open.Type = EStep::OpenNotebook;
	Steps.Add(Open);
	Wait(1.0f);
	Write(TEXT("두 번 두드리면 안전하다."));

	ShowPage(AUnchangedPlayerController::ETabletPage::Records, 2.5f);
	Keep(TEXT("화물을 두기 전에 문을 두 번 두드리십시오."), TEXT("관리실"));
	Keep(TEXT("화물은 문 앞에 두십시오. 문을 열지 마십시오."), TEXT("관리실"));
	ShowPage(AUnchangedPlayerController::ETabletPage::Rulebook, 4.0f);
}

void UUnchangedAutoPlay::BuildTourPages()
{
	// day 3, when floor 3's pages first lie about; looked at from a step away and never picked up, so no rule reaches the screen
	const auto Glance = [this](float X, float Y, float Seconds)
	{
		Look(X, Y, Floor3 + 1.0f);
		Wait(Seconds);
	};

	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 3");
	Steps.Add(Day);
	Wait(1.5f);

	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	TakeElevator(3);

	// the first one lies right outside the car
	Goto(1400.0f, -560.0f);
	Glance(1470.0f, -320.0f, 3.0f);

	// one on the bar near the east wing
	Goto(1400.0f, 0.0f);
	Goto(2900.0f, 0.0f);
	Glance(3120.0f, -40.0f, 3.0f);

	// one in front of 303 at the west end
	Goto(1400.0f, 0.0f);
	Goto(300.0f, 0.0f);
	Glance(70.0f, 30.0f, 3.0f);

	Look(100.0f, 0.0f, Floor3 + 140.0f);
	Wait(2.0f);
}

void UUnchangedAutoPlay::BuildTourFloor4()
{
	// day 5, up the stairs the way the clear run goes, then only the east corridor: away from the bar's extra door and the west wing
	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 5");
	Steps.Add(Day);
	Wait(1.5f);

	FStep Open;
	Open.Type = EStep::OpenStairs;
	Steps.Add(Open);

	Goto(1300.0f, 250.0f);
	Goto(1700.0f, 250.0f);
	Goto(1700.0f, 445.0f);
	ClimbCentralFlight();
	ClimbCentralFlight();
	Goto(1700.0f, 445.0f);
	Goto(1600.0f, 0.0f);
	Goto(3245.0f, 0.0f);
	Goto(3245.0f, AUnchangedVilla::StairLane(true, true));
	Goto(4015.0f, AUnchangedVilla::StairLane(true, true));
	Goto(4015.0f, AUnchangedVilla::StairLane(true, false));
	Goto(3245.0f, AUnchangedVilla::StairLane(true, false));
	Goto(3245.0f, 0.0f);
	Goto(3100.0f, 0.0f);

	// floor 4
	Look(3100.0f, 1598.0f, Floor4 + 150.0f);
	Wait(1.5f);
	Goto(3100.0f, 1200.0f);
	Wait(2.0f);
	Look(3100.0f, -1598.0f, Floor4 + 150.0f);
	Goto(3100.0f, 0.0f);
	Goto(3100.0f, -900.0f);
	Wait(2.0f);
}

void UUnchangedAutoPlay::BuildMirrorQa(bool bDeep, bool bWave)
{
	// not a route through the game: the water and what it shows, one thing after another, for a recording.
	// Each floor is its own clip (qamirror: floor 5 on its second day, qamirror6: floor 6 on its second day)
	const float Deck5 = Floor5;
	const float Deck6 = Floor6;

	if (bWave)
	{
		// Only the swell, seen from behind the walker and a little to one side, so the walker is not in front of it.
		// The first is stood in: the water runs back 25 s after the floor is stepped onto, the crest sets off 5 s later
		// from the west end and reaches the middle of the bar 6 s after that
		Console(TEXT("Unchanged.Day 7"));
		Wait(4.0f);
		// (the water gathers to the middle of the bar and the swell spreads from it both ways: stood in nine metres west of the middle)
		StandOn(700.0f, 40.0f, Deck5);
		Look(1600.0f, -60.0f, Deck5 + 50.0f);
		Wait(0.5f);
		CycleView(20.0f);
		Wait(20.0f);
		// The second is seen rising, from the elevator hall beside the middle of the bar (the ring reaches it too), and then
		// stepped out of: into the dead end at the north-west tip, looking back at the wing it comes down
		CycleView(0.3f);
		CycleView(0.3f);
		StandOn(1420.0f, -360.0f, Deck5);
		Look(1640.0f, 0.0f, Deck5 + 60.0f);
		Wait(0.5f);
		CycleView(20.0f);
		Wait(22.5f);
		CycleView(0.3f);
		CycleView(0.3f);
		StandOn(520.0f, 1500.0f, Deck5);
		Look(100.0f, 1480.0f, Deck5 + 60.0f);
		Wait(0.5f);
		CycleView(20.0f);
		Wait(20.0f);
		return;
	}

	if (!bDeep)
	{
		Console(TEXT("Unchanged.Day 8"));
		Wait(4.0f);

		// the walker in the water, in first person and from behind, standing and wading
		StandOn(1900.0f, 0.0f, Deck5);
		Look(1760.0f, 0.0f, Deck5);
		Wait(2.0f);
		CycleView(3.0f);
		Goto(1500.0f, 0.0f);
		Wait(1.5f);
		// from in front, looking down on the walker and the water at their feet
		Look(1100.0f, 0.0f, Deck5 + 330.0f);
		CycleView(4.0f);
		CycleView(0.3f);

		// the board on the wall, then the same board in the water under it: standing still, the water offers it to be read
		StandOn(1000.0f, -60.0f, Deck5);
		Look(1000.0f, 98.0f, Deck5 + 160.0f);
		Wait(2.5f);
		Look(1000.0f, 30.0f, Deck5 + 8.0f);
		Wait(4.5f);

		// The swell: the first sets off half a minute after the floor is stepped onto, and the water runs back for five
		// seconds before it. Seen down the length of the bar from in it, and it is not stepped out of
		Look(1600.0f, 0.0f, Deck5 + 40.0f);
		Wait(18.0f);

		// water coming out from under a door
		StandOn(560.0f, 1500.0f, Deck5);
		Look(798.0f, 1500.0f, Deck5 + 10.0f);
		Wait(13.0f);

		// two flats have changed places: the plate on the wall, then the number the water shows under it
		// from far enough back that the plate's place in the water is in front of the feet, not under the door
		StandOn(100.0f, -1230.0f, Deck5);
		Look(100.0f, -1598.0f, Deck5 + 180.0f);
		Wait(3.0f);
		Look(100.0f, -1400.0f, Deck5 + 8.0f);
		Wait(5.0f);

		// the second swell, from out of its way: the elevator hall, looking up the bar
		StandOn(1420.0f, -300.0f, Deck5);
		Look(1640.0f, 0.0f, Deck5 + 40.0f);
		Wait(22.0f);
		return;
	}

	Console(TEXT("Unchanged.Day 10"));
	Wait(4.0f);

	// a pair of sheets side by side: both on the wall, one of them in the water
	StandOn(2330.0f, -40.0f, Deck6);
	Look(2330.0f, 98.0f, Deck6 + 140.0f);
	Wait(2.5f);
	Look(2330.0f, 40.0f, Deck6 + 40.0f);
	Wait(4.5f);

	// the two boards: only the office's own is in the water
	StandOn(890.0f, -50.0f, Deck6);
	Look(890.0f, 98.0f, Deck6 + 160.0f);
	Wait(2.5f);
	Look(890.0f, 30.0f, Deck6 + 40.0f);
	Wait(4.5f);

	// The reflection leaves its place 35 s after the floor is stepped onto and is back 8 s later, then again every 45 s.
	// First from in front, a little above; the front view turns the walker's own look over, so looking up puts the camera above
	StandOn(2000.0f, 0.0f, Deck6);
	Look(2600.0f, 0.0f, Deck6 + 330.0f);
	Wait(0.5f);
	CycleView(0.3f);
	CycleView(27.0f);
	// then in first person, looking down at the water ahead of the feet
	CycleView(0.5f);
	Look(2200.0f, 0.0f, Deck6);
	// no single step may take longer than the bot's patience
	Wait(24.0f);
	Wait(24.0f);
}

void UUnchangedAutoPlay::BuildFlowerQa()
{
	// Floor 6 on its second day: the flower on 604's shelf from down the corridor and from beside it, the water under
	// it, what the door and the flower each offer, taking it, and the two sheets by the stairs that tell of it.
	// Stills in Saved/Shots/flower_*.png

	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 10");
	Steps.Add(Day);
	Wait(4.0f);

	StandOn(480.0f, -1530.0f, Floor6);
	Look(790.0f, -1545.0f, Floor6 + 105.0f);
	Wait(2.0f);
	ShotStep(TEXT("flower_1_from_corridor"), 1, NAME_None, 1.2f);

	StandOn(700.0f, -1560.0f, Floor6);
	Look(782.0f, -1596.5f, Floor6 + 109.5f);
	Wait(1.5f);
	ShotStep(TEXT("flower_2_aimed_at_flower"), 1, NAME_None, 1.2f);
	Look(798.0f, -1500.0f, Floor6 + 110.0f);
	Wait(1.0f);
	ShotStep(TEXT("flower_3_aimed_at_door"), 1, NAME_None, 1.2f);
	// the water under the shelf: the shelf is in it and the flower is not
	StandOn(640.0f, -1560.0f, Floor6);
	Look(770.0f, -1585.0f, Floor6 + 5.0f);
	Wait(4.0f);
	ShotStep(TEXT("flower_4_water_under_shelf"), 1, NAME_None, 1.2f);

	StandOn(700.0f, -1560.0f, Floor6);
	Look(782.0f, -1596.5f, Floor6 + 109.5f);
	Wait(1.5f);
	Press(EUnchangedInput::Primary, 2.5f);
	ShotStep(TEXT("flower_5_taken"), 1, NAME_None, 1.2f);

	// (taken twice: the still asked for in the tick a sheet is first opened catches it before its lines are wrapped,
	// one line short; the second, a moment later, is the one that is kept)
	ShotStep(TEXT("flower_6_memo_real"), 1, TEXT("EV-6-N5"), 1.2f);
	ShotStep(TEXT("flower_6_memo_real"), 1, TEXT("EV-6-N5"), 1.2f);
	ShotStep(TEXT("flower_7_memo_copy"), 1, TEXT("EV-6-N5B"), 1.2f);

	// four reports whose harm is told in the worker's own body, read as the player reads them
	ShotStep(TEXT("report_1_EV-4-N4"), 1, TEXT("EV-4-N4"), 1.2f);
	ShotStep(TEXT("report_2_EV-5-N2"), 1, TEXT("EV-5-N2"), 1.2f);
	ShotStep(TEXT("report_3_EV-5-C4"), 1, TEXT("EV-5-C4"), 1.2f);
	ShotStep(TEXT("report_4_EV-6-C1"), 1, TEXT("EV-6-C1"), 1.2f);
}

void UUnchangedAutoPlay::BuildFloor1LookQa()
{
	// The lobby as it is: the first sight on day 1, the room both ways, the front door, the boards, the mailboxes and
	// the lift, the cargo counter, the office and the ledger on its desk, the stair notice, the book table and the far
	// corners; then the lobby on day 3 with the stairs open and on day 5 with the taped car. Stills in Saved/Shots/f1_*.png
	const auto At = [this](const TCHAR* Name, float X, float Y, float LookX, float LookY, float LookZ, FName Record = NAME_None)
	{
		StandOn(X, Y, 0.0f);
		Look(LookX, LookY, LookZ);
		Wait(1.5f);
		ShotStep(Name, 1, Record, 1.2f);
		if (!Record.IsNone())
		{
			Press(EUnchangedInput::Primary, 0.8f);
		}
	};

	// the first second, before the tablet comes up by itself, then the tablet as it comes up, then put away for good
	Wait(1.0f);
	ShotStep(TEXT("f1_00_first_second"), 1, NAME_None, 2.5f);
	ShotStep(TEXT("f1_01_first_morning_tablet"), 1, NAME_None, 0.5f);
	CloseTablet(1.0f);

	At(TEXT("f1_02_lobby_to_east"), 80.0f, -380.0f, 1400.0f, 300.0f, 120.0f);
	At(TEXT("f1_03_lobby_to_west"), 1300.0f, 380.0f, 0.0f, -300.0f, 120.0f);
	At(TEXT("f1_04_front_door"), 300.0f, 50.0f, 300.0f, -498.0f, 110.0f);
	At(TEXT("f1_05_board_wall"), 300.0f, 150.0f, 300.0f, 498.0f, 150.0f);
	At(TEXT("f1_06_board_near"), 300.0f, 330.0f, 300.0f, 498.0f, 160.0f);
	At(TEXT("f1_07_recovered_book_spot"), 300.0f, 330.0f, 300.0f, 462.0f, 3.0f);
	At(TEXT("f1_08_mail_and_lift"), 450.0f, 250.0f, 0.0f, 200.0f, 120.0f);
	At(TEXT("f1_09_lift_door"), 420.0f, 0.0f, 100.0f, 0.0f, 110.0f);
	At(TEXT("f1_10_cargo_counter"), 700.0f, 200.0f, 700.0f, 420.0f, 60.0f);
	At(TEXT("f1_11_book_table"), 600.0f, -280.0f, 600.0f, -450.0f, 75.0f);
	At(TEXT("f1_12_office_door"), 1155.0f, 60.0f, 1155.0f, -180.0f, 120.0f);
	At(TEXT("f1_13_office_inside"), 1155.0f, -230.0f, 1350.0f, -470.0f, 70.0f);
	At(TEXT("f1_14_office_back"), 1340.0f, -440.0f, 960.0f, -250.0f, 110.0f);
	At(TEXT("f1_15_ledger"), 1155.0f, -330.0f, 1250.0f, -430.0f, 77.0f);
	// photographed before it was ever opened: the camera comes down and the ledger opens by itself
	{
		FStep Camera;
		Camera.Type = EStep::Camera;
		Steps.Add(Camera);
		Wait(0.7f);
		FStep Shutter;
		Shutter.Type = EStep::Shutter;
		Steps.Add(Shutter);
		Wait(1.0f);
		ShotStep(TEXT("f1_15b_ledger_opened_by_photo"), 1, NAME_None, 0.5f);
		Press(EUnchangedInput::Primary, 0.8f);
	}
	At(TEXT("f1_16_ledger_read"), 1155.0f, -330.0f, 1250.0f, -430.0f, 77.0f, UUnchangedDeliverySubsystem::LedgerId);
	At(TEXT("f1_17_stair_door_notice"), 1100.0f, 150.0f, 1398.0f, 160.0f, 140.0f);
	At(TEXT("f1_18_stair_notice_near"), 1230.0f, 120.0f, 1398.0f, 120.0f, 150.0f);
	At(TEXT("f1_19_corner_sw"), 700.0f, 100.0f, 0.0f, -500.0f, 30.0f);
	At(TEXT("f1_20_corner_ne"), 500.0f, -100.0f, 1400.0f, 500.0f, 30.0f);
	At(TEXT("f1_21_ceiling"), 700.0f, 0.0f, 900.0f, 0.0f, 235.0f);

	// day 3: the stair door open, and the stairwell from the lobby
	Console(TEXT("Unchanged.Day 3"));
	Wait(4.0f);
	At(TEXT("f1_22_day3_lobby"), 400.0f, -150.0f, 1400.0f, 250.0f, 120.0f);
	At(TEXT("f1_23_day3_stair_door"), 1150.0f, 250.0f, 1400.0f, 250.0f, 110.0f);
	At(TEXT("f1_24_day3_board"), 300.0f, 330.0f, 300.0f, 498.0f, 160.0f);

	// day 5: the taped car
	Console(TEXT("Unchanged.Day 5"));
	Wait(4.0f);
	At(TEXT("f1_25_day5_lift_taped"), 420.0f, 0.0f, 100.0f, 0.0f, 110.0f);
	At(TEXT("f1_26_day5_board"), 300.0f, 330.0f, 300.0f, 498.0f, 160.0f);
}

void UUnchangedAutoPlay::BuildBuiltLookQa()
{
	// The top of the stairs and floor 10 as built: the taped-off flight up from floor 7's central landing and from floor
	// 8's east landing, then floor 10's corridor on day 15 and day 16 from the car, at the tenth door and at the end wall.
	// Needs -UnchangedLastDay=16. Stills in Saved/Shots/built_*.png
	const float Floor10 = AUnchangedVilla::DeckZ(10);
	const auto At = [this](const FString& Name, float Deck, float X, float Y, float LookX, float LookY, float LookZ)
	{
		StandOn(X, Y, Deck);
		Look(LookX, LookY, Deck + LookZ);
		Wait(2.0f);
		ShotStep(Name, 1, NAME_None, 1.2f);
	};
	const auto Day = [this](int32 N)
	{
		Console(*FString::Printf(TEXT("Unchanged.Day %d"), N));
		Wait(5.0f);
	};

	Wait(1.6f);
	CloseTablet(0.5f);

	// the air of each floor on one of its days: dust on 3 and 4, mist on the water of 5 and 6
	Day(3);
	At(TEXT("built_air_f3"), Floor3, 1500.0f, -60.0f, 3200.0f, -60.0f, 150.0f);
	Day(5);
	At(TEXT("built_air_f4"), Floor4, 1500.0f, -60.0f, 3200.0f, -60.0f, 150.0f);
	Day(7);
	At(TEXT("built_air_f5"), Floor5, 1500.0f, -60.0f, 3200.0f, -60.0f, 60.0f);
	Day(9);
	At(TEXT("built_air_f6"), Floor6, 1500.0f, -60.0f, 3200.0f, -60.0f, 60.0f);

	Day(12);
	At(TEXT("built_f7_central_barricade"),Floor7, 1622.0f, 470.0f, 1622.0f, 1150.0f, 150.0f);
	At(TEXT("built_f7_central_barricade_side"), Floor7, 1850.0f, 470.0f, 1622.0f, 760.0f, 90.0f);
	At(TEXT("built_f7_central_barricade_near"), Floor7, 1640.0f, 650.0f, 1622.0f, 900.0f, 60.0f);
	At(TEXT("built_f8_east_barricade"), Floor8, 3290.0f, -77.0f, 3900.0f, -77.0f, 150.0f);
	At(TEXT("built_f8_east_barricade_side"), Floor8, 3290.0f, 150.0f, 3540.0f, -77.0f, 90.0f);

	for (const int32 N : { 16, 17 })
	{
		Day(N);
		const FString D = FString::Printf(TEXT("built_f10_d%d"), N);
		At(D + TEXT("_corridor"), Floor10, 1400.0f, -420.0f, 1400.0f, 1700.0f, 150.0f);
		At(D + TEXT("_board"), Floor10, 1360.0f, -330.0f, 1498.0f, -330.0f, 150.0f);
		At(D + TEXT("_middle"), Floor10, 1400.0f, 250.0f, 1400.0f, 1700.0f, 140.0f);
		At(D + TEXT("_tenth_door"), Floor10, 1360.0f, 1250.0f, 1495.0f, 1600.0f, 150.0f);
		At(D + TEXT("_end"), Floor10, 1400.0f, 1050.0f, 1400.0f, 1700.0f, 120.0f);
		At(D + TEXT("_back"), Floor10, 1400.0f, 1600.0f, 1400.0f, -700.0f, 150.0f);
	}
}

void UUnchangedAutoPlay::BuildDustQa()
{
	// A walk for comparing the dust in the air (-UnchangedDustLook=1..6), on floor 3, the floor whose finish is done:
	// day 3, from the elevator hall east along the bar, a look up at a lamp, round into the east wing and down it,
	// then back toward the bar. Needs -UnchangedLastDay=16
	const auto Day = [this](int32 N)
	{
		Console(*FString::Printf(TEXT("Unchanged.Day %d"), N));
		Wait(5.0f);
	};
	Wait(1.6f);
	CloseTablet(0.5f);

	Day(3);
	StandOn(1500.0f, -60.0f, Floor3);
	Look(3200.0f, -60.0f, Floor3 + 150.0f);
	Wait(2.5f);
	Goto(2300.0f, -60.0f);
	Look(2500.0f, -40.0f, Floor3 + 230.0f);
	Wait(3.0f);
	Look(3200.0f, -60.0f, Floor3 + 150.0f);
	Goto(3100.0f, -60.0f);
	Look(3100.0f, 1500.0f, Floor3 + 150.0f);
	Wait(1.5f);
	Goto(3100.0f, 1000.0f);
	Wait(2.0f);
	Look(3100.0f, -1500.0f, Floor3 + 150.0f);
	Wait(1.5f);
	Goto(3100.0f, 0.0f);
	Look(0.0f, -60.0f, Floor3 + 150.0f);
	Wait(3.0f);
}

void UUnchangedAutoPlay::BuildStairDoorQa()
{
	// The fire doors on the stair landings, front on and from the side, on floors 3, 4, 6 and 10. Needs
	// -UnchangedLastDay=16. Stills in Saved/Shots/doors_*.png
	const auto At = [this](const FString& Name, float Deck, float X, float Y, float LookX, float LookY, float LookZ)
	{
		StandOn(X, Y, Deck);
		Look(LookX, LookY, Deck + LookZ);
		Wait(2.0f);
		ShotStep(Name, 1, NAME_None, 1.2f);
	};
	const auto Day = [this](int32 N)
	{
		Console(*FString::Printf(TEXT("Unchanged.Day %d"), N));
		Wait(5.0f);
	};
	Wait(1.6f);
	CloseTablet(0.5f);

	const struct { int32 Day; int32 Floor; float Deck; } Floors[] = { { 3, 3, Floor3 }, { 5, 4, Floor4 }, { 9, 6, Floor6 } };
	for (const auto& F : Floors)
	{
		Day(F.Day);
		const FString N = FString::Printf(TEXT("doors_f%d"), F.Floor);
		At(N + TEXT("_central"), F.Deck, 1700.0f, 110.0f, 1700.0f, 400.0f, 120.0f);
		At(N + TEXT("_central_side"), F.Deck, 1520.0f, 200.0f, 1720.0f, 400.0f, 110.0f);
		At(N + TEXT("_east"), F.Deck, 2900.0f, 0.0f, 3200.0f, 0.0f, 120.0f);
		At(N + TEXT("_east_side"), F.Deck, 3000.0f, -60.0f, 3200.0f, 20.0f, 110.0f);
	}
	Day(15);
	const float Floor10 = AUnchangedVilla::DeckZ(10);
	At(TEXT("doors_f10_end"), Floor10, 1400.0f, 1450.0f, 1455.0f, 1700.0f, 120.0f);
}

void UUnchangedAutoPlay::BuildExitSignsQa()
{
	// Every exit sign the building put up, from two and a half metres in front of its door and a little to the side, so
	// a sign over the door and one beside it both come into the picture. Needs -UnchangedLastDay=16 for floors 7 to 10.
	// Stills in Saved/Shots/exit_f<deck>_<n>.png
	Wait(1.6f);
	CloseTablet(0.5f);
	int32 Count = 0;
	for (TActorIterator<AUnchangedVilla> It(GetWorld()); It; ++It)
	{
		for (const FTransform& Sign : It->ExitSignSpots)
		{
			const FVector Door = Sign.GetLocation();
			const FVector Out = Sign.GetRotation().GetForwardVector();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Out);
			// the alleys of floors 7 and 8 are narrow: closer there
			const bool bAlley = FMath::IsNearlyEqual(Door.Z, AUnchangedVilla::DeckZ(7), 50.0f) || FMath::IsNearlyEqual(Door.Z, AUnchangedVilla::DeckZ(8), 50.0f);
			const FVector Stand = Door + Out * (bAlley ? 140.0f : 250.0f) + Side * (bAlley ? 0.0f : 40.0f);
			StandOn(Stand.X, Stand.Y, Door.Z);
			Look(Door.X, Door.Y, Door.Z + 190.0f);
			Wait(1.5f);
			ShotStep(FString::Printf(TEXT("exit_%05d_%02d"), FMath::RoundToInt32(Door.Z), Count++), 0, NAME_None, 1.0f);
		}
	}
	UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY exits: %d signs"), Count);
}

void UUnchangedAutoPlay::BuildFloors4To9LookQa()
{
	// Floors 4 to 9 as they stand, each on its days: the bar both ways from the elevator hall, the two wings end to end,
	// the board and the plan, a door at the end of a wing; floors 7 and 8 along their alleys, and floor 9 the same as the
	// plain floors. Needs -UnchangedLastDay=14. Stills in Saved/Shots/f4_* .. f9_*
	const auto At = [this](const FString& Name, float Deck, float X, float Y, float LookX, float LookY, float LookZ)
	{
		StandOn(X, Y, Deck);
		Look(LookX, LookY, Deck + LookZ);
		Wait(2.0f);
		ShotStep(Name, 1, NAME_None, 1.2f);
	};
	const auto Plain = [&](const FString& F, float Deck, bool bWhole)
	{
		At(F + TEXT("_bar_west"), Deck, 1500.0f, -60.0f, 0.0f, -60.0f, 150.0f);
		At(F + TEXT("_bar_east"), Deck, 1500.0f, -60.0f, 3200.0f, -60.0f, 150.0f);
		At(F + TEXT("_board"), Deck, 1000.0f, -60.0f, 1000.0f, 98.0f, 160.0f);
		if (!bWhole)
		{
			return;
		}
		At(F + TEXT("_plan"), Deck, 1300.0f, -60.0f, 1300.0f, 98.0f, 160.0f);
		At(F + TEXT("_west_wing"), Deck, 100.0f, -1350.0f, 100.0f, 1500.0f, 150.0f);
		At(F + TEXT("_east_wing"), Deck, 3100.0f, 1350.0f, 3100.0f, -1500.0f, 150.0f);
		At(F + TEXT("_door_sw"), Deck, 560.0f, -1500.0f, 798.0f, -1500.0f, 80.0f);
		At(F + TEXT("_door_ne"), Deck, 2640.0f, 1500.0f, 2402.0f, 1500.0f, 80.0f);
	};
	const auto Day = [this](int32 N)
	{
		Console(*FString::Printf(TEXT("Unchanged.Day %d"), N));
		Wait(5.0f);
	};

	Wait(1.6f);
	CloseTablet(0.5f);

	// Floor 6's water shows only one of each thing that is twice: a door's wall and the water under it, from in front.
	// Both sides are tried, since a door spot's yaw is not said to face the corridor
	const auto WaterUnder = [&](const FString& Name, int32 Room)
	{
		FVector2D Door;
		float Yaw = 0.0f;
		if (!AUnchangedVilla::GetDoorSpot(Room, Door, Yaw))
		{
			return;
		}
		const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw)));
		for (const float Side : { 1.0f, -1.0f })
		{
			// only the side that is inside the building: the other one is the flat behind the door
			const FVector2D Stand = Door + Dir * (300.0f * Side);
			if (Stand.X < 30.0f || Stand.X > 3170.0f || FMath::Abs(Stand.Y) > 1570.0f)
			{
				continue;
			}
			// a low look at the water a metre out from the wall, where the wall and what hangs on it are mirrored
			At(Name, Floor6, Stand.X, Stand.Y, Door.X + Dir.X * 100.0f * Side, Door.Y + Dir.Y * 100.0f * Side, 50.0f);
			At(Name + TEXT("_wall"), Floor6, Stand.X, Stand.Y, Door.X, Door.Y, 90.0f);
			break;
		}
	};
	// -UnchangedLookOnly=6: floor 6's water alone
	int32 Only = 0;
	FParse::Value(FCommandLine::Get(), TEXT("UnchangedLookOnly="), Only);
	if (Only == 5)
	{
		// floor 5 alone: its usual looks on both days and the mirrored box: 501's stand (door at 100, 1598) on
		// day 7, the stand and the water in front of it
		Day(7);
		Plain(TEXT("f5_d7"), Floor5, true);
		Console(TEXT("Unchanged.CheckNotes"));
		Wait(0.5f);
		// the records on the walls: the dozen sheets in the west wing, and one on the bar
		At(TEXT("f5_d7_notes_c1"), Floor5, 160.0f, -700.0f, 2.0f, -700.0f, 130.0f);
		At(TEXT("f5_d7_note_n1"), Floor5, 1160.0f, -40.0f, 1160.0f, 98.0f, 140.0f);
		At(TEXT("f5_d7_notes_side"), Floor5, 1450.0f, 60.0f, 900.0f, 98.0f, 140.0f);
		At(TEXT("f5_d7_notes_c1_side"), Floor5, 60.0f, -400.0f, 2.0f, -800.0f, 130.0f);
		// inside the two stairwells at floor 5's landing: the belt lantern there
		At(TEXT("f5_d7_stair_central"), Floor5, 1700.0f, 520.0f, 1700.0f, 1250.0f, 120.0f);
		At(TEXT("f5_d7_stair_east"), Floor5, 3350.0f, 0.0f, 4050.0f, 0.0f, 120.0f);
		At(TEXT("f5_d7_501_stand"), Floor5, 178.0f, 1200.0f, 178.0f, 1577.0f, 40.0f);
		At(TEXT("f5_d7_501_water"), Floor5, 178.0f, 1200.0f, 178.0f, 1470.0f, 0.0f);
		At(TEXT("f5_d7_502_water"), Floor5, 560.0f, 1500.0f, 720.0f, 1520.0f, 0.0f);
		// what the water's mirror camera itself sees, back at 501
		StandOn(178.0f, 1200.0f, Floor5);
		Look(178.0f, 1470.0f, Floor5);
		Wait(2.0f);
		Console(TEXT("Unchanged.MirrorDump f5_501_mirror"));
		Wait(1.0f);
		// and 509, whose stand has nothing in the water today, from the same distance
		StandOn(3022.0f, -1200.0f, Floor5);
		Look(3022.0f, -1470.0f, Floor5);
		Wait(2.0f);
		Console(TEXT("Unchanged.MirrorDump f5_509_mirror"));
		Wait(1.0f);
		Day(8);
		Plain(TEXT("f5_d8"), Floor5, false);
		Console(TEXT("Unchanged.CheckNotes"));
		Wait(0.5f);
		return;
	}
	if (Only == 57)
	{
		// the management office's notice on floor 5's landing in both stairwells (STAIR5_NOTICE, EV-L-07, from day 7)
		const float Landing = AUnchangedVilla::StoreyZ(5);
		const auto StairLaneUp = [](bool bEast) { return AUnchangedVilla::StairLane(bEast, true); };
		const float CentralX = AUnchangedVilla::StairLane(false, false) + 135.0f * 0.5f - 2.0f;
		Day(2);
		At(TEXT("f5_d2_stair_notice_absent"), Landing, CentralX - 110.0f, 570.0f, CentralX, 570.0f, 150.0f);
		At(TEXT("stairs_f2_central_up"), AUnchangedVilla::StoreyZ(2), 1700.0f, 520.0f, 1700.0f, 1250.0f, 120.0f);
		At(TEXT("stairs_f2_central_down"), AUnchangedVilla::StoreyZ(2), 1700.0f, 520.0f, AUnchangedVilla::StairLane(false, false), 1100.0f, -40.0f);
		Day(7);
		At(TEXT("f5_d7_stair_notice_central"), Landing, CentralX - 110.0f, 570.0f, CentralX, 570.0f, 150.0f);
		At(TEXT("f5_d7_stair_notice_central_far"), Landing, CentralX - 110.0f, 480.0f, CentralX, 570.0f, 140.0f);
		const float EastY = AUnchangedVilla::StairLane(true, false) + 135.0f * 0.5f - 2.0f;
		At(TEXT("f5_d7_stair_notice_east"), Landing, 3370.0f, EastY - 110.0f, 3370.0f, EastY, 150.0f);
		// the stairwells themselves: flights up and down, the rails, the nosings, the underside of the flight above
		At(TEXT("stairs_f5_central_up"), Floor5, 1700.0f, 520.0f, 1700.0f, 1250.0f, 120.0f);
		At(TEXT("stairs_f5_central_soffit"), Landing, StairLaneUp(false), 560.0f, StairLaneUp(false), 900.0f, 330.0f);
		At(TEXT("stairs_f5_east"), Floor5, 3350.0f, 0.0f, 4050.0f, 0.0f, 120.0f);
		At(TEXT("stairs_f5_rail_close"), Landing, AUnchangedVilla::StairLane(false, true), 600.0f, AUnchangedVilla::StairLane(false, true) - 60.0f, 760.0f, 120.0f);
		return;
	}
	if (Only == 9)
	{
		// floor 9 alone, in floor 2's finish: its usual looks on both days, the records, the plate, the walled-up stair
		// door, and the elevator hall the car opens onto
		Day(13);
		Plain(TEXT("f9_d14"), Floor9, true);
		Console(TEXT("Unchanged.CheckNotes"));
		Wait(0.5f);
		At(TEXT("f9_d14_note_n1"), Floor9, 650.0f, -1460.0f, 650.0f, -1598.0f, 140.0f);
		At(TEXT("f9_d14_note_n2"), Floor9, 1500.0f, 250.0f, 1500.0f, 388.0f, 140.0f);
		At(TEXT("f9_d14_note_n3"), Floor9, 650.0f, 1460.0f, 650.0f, 1598.0f, 140.0f);
		At(TEXT("f9_d14_plate"), Floor9, 1350.0f, -300.0f, 1201.0f, -300.0f, 150.0f);
		At(TEXT("f9_d14_stair_door"), Floor9, 1700.0f, 150.0f, 1700.0f, 400.0f, 120.0f);
		At(TEXT("f9_d14_lift_hall"), Floor9, 1600.0f, -150.0f, 1400.0f, -500.0f, 110.0f);
		At(TEXT("f9_d14_ceiling"), Floor9, 1500.0f, -60.0f, 300.0f, -60.0f, 230.0f);
		// the board and the plan read up close (the reading view), then the tablet with floor 9's records taken
		for (const TCHAR* What : { TEXT("board"), TEXT("plan") })
		{
			const float X = FCString::Strcmp(What, TEXT("board")) == 0 ? 1000.0f : 1300.0f;
			StandOn(X, -60.0f, Floor9);
			Look(X, 98.0f, Floor9 + 160.0f);
			Wait(1.5f);
			Press(EUnchangedInput::Primary, 1.5f);
			ShotStep(FString::Printf(TEXT("f9_d14_read_%s"), What), 1, NAME_None, 0.5f);
			TapKey(TEXT("Escape"));
			Wait(1.0f);
		}
		for (const TCHAR* Id : { TEXT("EV-9-01"), TEXT("EV-9-MAP"), TEXT("EV-9-N1"), TEXT("EV-9-N2") })
		{
			FStep Record;
			Record.Type = EStep::Capture;
			Record.DoorId = Id;
			Steps.Add(Record);
		}
		Wait(1.0f);
		{
			using ETabletPage = AUnchangedPlayerController::ETabletPage;
			OpenTablet(ETabletPage::Tasks, 2.5f);
			ShotStep(TEXT("f9_d14_tablet_tasks"), 1, NAME_None, 0.5f);
			ShowTabletPage(ETabletPage::Records, 0.5f);
			ShowTabletFloor(TEXT("F9"), 2.0f);
			ShotStep(TEXT("f9_d14_tablet_records"), 1, NAME_None, 0.5f);
			ShowTabletPage(ETabletPage::Notebook, 2.0f);
			ShotStep(TEXT("f9_d14_tablet_notebook"), 1, NAME_None, 0.5f);
			ShowTabletPage(ETabletPage::Rulebook, 2.0f);
			ShotStep(TEXT("f9_d14_tablet_rulebook"), 1, NAME_None, 0.5f);
			// last: opening a record puts its paper over everything after it
			ShowTabletPage(ETabletPage::Records, 1.0f);
			ShotStep(TEXT("f9_d14_tablet_record_n2"), 1, TEXT("EV-9-N2"), 0.5f);
			CloseTablet(1.0f);
		}
		Day(14);
		Plain(TEXT("f9_d15"), Floor9, false);
		return;
	}
	if (Only == 78)
	{
		// floors 7 and 8's finish: the boards and papers, the waybill's box in the wall, the three coloured fixtures, the
		// heap, floor 8's bricked door, the records before the bridge, the prints up a stair and the paper of day 12
		const auto Fixture = [&](const FString& Name, int32 Floor, FVector2D Light)
		{
			// the fixture hangs on the alley wall nearest its lamp (AUnchangedVilla::BuildMazeFloor): stand 1.4 m out from it
			float Best = TNumericLimits<float>::Max();
			FVector2D Face, Out;
			for (int32 Row = 0; Row < UnchangedMaze::Size; ++Row)
			{
				for (int32 X = 0; X < UnchangedMaze::Size; ++X)
				{
					if (!UnchangedMaze::IsWalkable(UnchangedMaze::At(Floor, X, Row)))
					{
						continue;
					}
					for (const FIntPoint D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, -1), FIntPoint(0, 1) })
					{
						if (X + D.X < 0 || X + D.X >= UnchangedMaze::Size || Row + D.Y < 0 || Row + D.Y >= UnchangedMaze::Size
							|| UnchangedMaze::At(Floor, X + D.X, Row + D.Y) != UnchangedMaze::ECell::Solid)
						{
							continue;
						}
						const FVector2D Spot((X + 0.5f) * 100.0f + D.X * 47.0f, (UnchangedMaze::CellYOf(Row) + 0.5f) * 100.0f - D.Y * 47.0f);
						// floor 7's walls with papers and boards near the yard are left to them (the same list as the villa's)
						static const FVector2D Reserved7[] = { {1203,50}, {1203,-150}, {1350,97}, {1403,150}, {1797,250}, {1797,150}, {1797,350}, {1997,50} };
						// nor the central stairwell (cells 14 to 19 by 4 to 12), as the villa leaves it
						const int32 NY = UnchangedMaze::CellYOf(Row + D.Y);
						bool bReserved = X + D.X >= 14 && X + D.X < 20 && NY >= 4 && NY < 13;
						for (const FVector2D& Note : Reserved7)
						{
							bReserved |= Floor == 7 && FVector2D::DistSquared(Spot, Note) < FMath::Square(80.0f);
						}
						if (!bReserved && FVector2D::DistSquared(Spot, Light) < Best)
						{
							Best = FVector2D::DistSquared(Spot, Light);
							Face = Spot;
							Out = FVector2D(-D.X, D.Y);
						}
					}
				}
			}
			const FVector2D Stand = Face + Out * 90.0f;
			At(Name, Floor == 7 ? Floor7 : Floor8, Stand.X, Stand.Y, Face.X, Face.Y, 170.0f);
		};

		Day(11);
		Console(TEXT("Unchanged.CheckNotes"));
		Wait(0.5f);
		At(TEXT("f7_d11_common"), Floor7, 1690.0f, 250.0f, 1798.0f, 250.0f, 150.0f);
		At(TEXT("f7_d11_common_wide"), Floor7, 1580.0f, 130.0f, 1798.0f, 290.0f, 150.0f);
		At(TEXT("f7_d11_board"), Floor7, 1300.0f, -40.0f, 1300.0f, 98.0f, 150.0f);
		At(TEXT("f7_d11_pile"), Floor7, 1650.0f, 150.0f, 1600.0f, -200.0f, 30.0f);
		At(TEXT("f7_d11_waybill"), Floor7, 450.0f, 520.0f, 450.0f, 402.0f, 140.0f);
		At(TEXT("f7_d11_note_n4"), Floor7, 250.0f, -85.0f, 250.0f, -2.0f, 140.0f);
		At(TEXT("f7_d11_note_n7"), Floor7, 1710.0f, 150.0f, 1798.0f, 150.0f, 140.0f);
		// the floor's number plate by the yard, and the alleys' tops: the lamp fittings, pipes and cables
		At(TEXT("f7_d11_plate"), Floor7, 1350.0f, -300.0f, 1201.0f, -300.0f, 150.0f);
		// a flat's door at the end of the long west alley (703), close
		At(TEXT("f7_d11_door_703"), Floor7, 190.0f, -50.0f, 0.0f, -50.0f, 110.0f);
		At(TEXT("f7_d11_tops_west"), Floor7, 1500.0f, -50.0f, 50.0f, -50.0f, 230.0f);
		At(TEXT("f7_d11_tops_north"), Floor7, 50.0f, -50.0f, 50.0f, 450.0f, 230.0f);
		At(TEXT("f7_d11_tops_col5"), Floor7, 550.0f, -50.0f, 550.0f, 600.0f, 200.0f);
		Fixture(TEXT("f7_d11_red"), 7, FVector2D(1600.0f, 0.0f));
		Fixture(TEXT("f7_d11_blue"), 7, FVector2D(950.0f, 650.0f));
		Fixture(TEXT("f7_d11_amber"), 7, FVector2D(2950.0f, -450.0f));
		At(TEXT("f8_d11_board"), Floor8, 3150.0f, 150.0f, 3052.0f, 150.0f, 150.0f);
		At(TEXT("f8_d11_common"), Floor8, 3050.0f, -50.0f, 3050.0f, -2.0f, 150.0f);
		// the alleys are a metre wide: the two boards again from along the alley, to see their size against the wall
		At(TEXT("f8_d11_board_along"), Floor8, 3150.0f, 360.0f, 3052.0f, 150.0f, 150.0f);
		At(TEXT("f8_d11_common_along"), Floor8, 2780.0f, -50.0f, 3050.0f, -2.0f, 150.0f);
		At(TEXT("f8_d11_bricked"), Floor8, 1700.0f, 230.0f, 1700.0f, 400.0f, 110.0f);
		At(TEXT("f8_d11_note_n8"), Floor8, 1290.0f, -250.0f, 1202.0f, -250.0f, 140.0f);
		At(TEXT("f8_d11_plate"), Floor8, 1290.0f, -300.0f, 1201.0f, -300.0f, 150.0f);
		At(TEXT("f8_d11_tops_alley"), Floor8, 1650.0f, 350.0f, 1150.0f, 350.0f, 230.0f);
		At(TEXT("f8_d11_tops_east"), Floor8, 3150.0f, 350.0f, 3150.0f, -300.0f, 200.0f);
		// the bridge's deck and rails, from its end and from on it
		At(TEXT("f8_d11_bridge_deck"), Floor8, 1650.0f, 0.0f, 1650.0f, -400.0f, 20.0f);
		At(TEXT("f8_d11_bridge_rail"), Floor8, 1650.0f, -250.0f, 1500.0f, -250.0f, 60.0f);
		Fixture(TEXT("f8_d11_red"), 8, FVector2D(1650.0f, -250.0f));
		Fixture(TEXT("f8_d11_blue"), 8, FVector2D(950.0f, 550.0f));
		Fixture(TEXT("f8_d11_amber"), 8, FVector2D(2650.0f, -950.0f));

		// day 12: the prints going up the stair of the day (AUnchangedVilla::LayStairPrints)
		Day(12);
		if (UnchangedMaze::InnerStairs().IsValidIndex(2))
		{
			const UnchangedMaze::FInnerStair& Stair = UnchangedMaze::InnerStairs()[2];
			const bool bNorth = Stair.LowRow > Stair.Row1;
			const float X = (Stair.X0 + Stair.X1 + 1) * 50.0f;
			const float Edge = bNorth ? UnchangedMaze::CellYOf(Stair.Row1) * 100.0f : (UnchangedMaze::CellYOf(Stair.Row0) + 1) * 100.0f;
			const float Up = bNorth ? 1.0f : -1.0f;
			At(TEXT("f7_d12_stair_prints"), Floor7, X, Edge - Up * 260.0f, X, Edge - Up * 60.0f, 0.0f);
		}

		// day 12: the paper written from what was done the day before, beside 11조's word
		Day(12);
		Console(TEXT("Unchanged.CheckNotes"));
		Wait(0.5f);
		At(TEXT("f8_d13_note_m1"), Floor8, 1290.0f, -150.0f, 1202.0f, -150.0f, 140.0f);
		At(TEXT("f8_d13_notes_m1_n8"), Floor8, 1290.0f, -200.0f, 1202.0f, -200.0f, 140.0f);
		return;
	}
	if (Only == 8)
	{
		// floor 8's bridge (rows 17 to 19, y -400 to -100): looked along, then down into the opening
		Day(11);
		At(TEXT("f8_d11_on_bridge"), Floor8, 1650.0f, -250.0f, 1650.0f, -600.0f, 140.0f);
		At(TEXT("f8_d11_on_bridge_down"), Floor8, 1650.0f, -250.0f, 1650.0f, -330.0f, -150.0f);
		Wait(1.5f);
		ShotStep(TEXT("f8_d11_on_bridge_down_after"), 1, NAME_None, 1.0f);
		return;
	}
	if (Only == 6)
	{
		// floor 6 alone: its usual looks on both days and the water under its doors and board
		Day(9);
		Plain(TEXT("f6_d9"), Floor6, true);
		Console(TEXT("Unchanged.CheckNotes"));
		Wait(0.5f);
		// the paired records on the walls: by 603, and by the plan
		At(TEXT("f6_d9_notes_n2"), Floor6, 160.0f, 230.0f, 2.0f, 230.0f, 140.0f);
		At(TEXT("f6_d9_notes_n4"), Floor6, 1190.0f, -40.0f, 1190.0f, 98.0f, 140.0f);
		At(TEXT("f6_d9_notes_side"), Floor6, 1500.0f, 60.0f, 900.0f, 98.0f, 140.0f);
		At(TEXT("f6_d9_notes_n2_side"), Floor6, 60.0f, 600.0f, 2.0f, 230.0f, 140.0f);
		// the sealed elevator, and the stair lobby by the exit where the well's edge met the doorway wall
		At(TEXT("f6_d9_lift"), Floor6, 1600.0f, -150.0f, 1400.0f, -500.0f, 110.0f);
		At(TEXT("f6_d9_stair_lobby"), Floor6, 1600.0f, 150.0f, 1800.0f, 400.0f, 120.0f);
		// the records on the stair door's wall, west of the door (N5 and N5B from day 10, N9)
		At(TEXT("f6_d9_lobby_notes"), Floor6, 1500.0f, 200.0f, 1500.0f, 388.0f, 140.0f);
		WaterUnder(TEXT("f6_d9_water_603"), 3);
		WaterUnder(TEXT("f6_d9_water_608"), 8);
		Day(10);
		WaterUnder(TEXT("f6_d10_water_607"), 7);
		At(TEXT("f6_d10_water_board"), Floor6, 900.0f, -60.0f, 900.0f, 30.0f, 50.0f);
		At(TEXT("f6_d10_water_605x"), Floor6, 2700.0f, 80.0f, 2700.0f, -20.0f, 50.0f);
		At(TEXT("f6_d10_605x_door"), Floor6, 2700.0f, 80.0f, 2700.0f, -98.0f, 110.0f);
		At(TEXT("f6_d10_lobby_notes"), Floor6, 1500.0f, 200.0f, 1500.0f, 388.0f, 140.0f);
		Plain(TEXT("f6_d10"), Floor6, false);
		Console(TEXT("Unchanged.CheckNotes"));
		Wait(0.5f);
		return;
	}
	if (Only == 21)
	{
		// -UnchangedLookOnly=21: the plan board read on floors 3 to 6 (the drawn print in the reading view), and the
		// lobby's shut car on a day the elevator is out
		Day(5);
		for (const int32 F : { 3, 4 })
		{
			StandOn(1300.0f, -60.0f, AUnchangedVilla::DeckZ(F));
			Look(1300.0f, 98.0f, AUnchangedVilla::DeckZ(F) + 160.0f);
			Wait(1.5f);
			Press(EUnchangedInput::Primary, 1.5f);
			ShotStep(FString::Printf(TEXT("map_read_f%d"), F), 1, NAME_None, 0.5f);
			TapKey(TEXT("Escape"));
			Wait(1.0f);
		}
		StandOn(700.0f, 0.0f, 0.0f);
		Look(150.0f, 0.0f, 120.0f);
		Wait(2.0f);
		ShotStep(TEXT("lift_lobby_d5"), 1, NAME_None, 1.0f);
		Day(9);
		for (const int32 F : { 5, 6 })
		{
			StandOn(1300.0f, -60.0f, AUnchangedVilla::DeckZ(F));
			Look(1300.0f, 98.0f, AUnchangedVilla::DeckZ(F) + 160.0f);
			Wait(1.5f);
			Press(EUnchangedInput::Primary, 1.5f);
			ShotStep(FString::Printf(TEXT("map_read_f%d"), F), 1, NAME_None, 0.5f);
			TapKey(TEXT("Escape"));
			Wait(1.0f);
		}
		return;
	}
	if (Only == 20)
	{
		// -UnchangedLookOnly=20: the shut elevator on each floor the day the cars are out, and days they run, where
		// nothing may be taped: floor 3 on day 3, floor 9 on day 13
		Day(3);
		At(TEXT("lift_open_f3_d3"), AUnchangedVilla::DeckZ(3), 1600.0f, -150.0f, 1400.0f, -500.0f, 110.0f);
		Day(7);
		for (const int32 F : { 2, 3, 4, 5, 6, 7, 8 })
		{
			At(FString::Printf(TEXT("lift_f%d"), F), AUnchangedVilla::DeckZ(F), 1600.0f, -150.0f, 1400.0f, -500.0f, 110.0f);
		}
		// floors 7 and 8 build their own halls round the cars: close in front of each car
		for (const int32 F : { 7, 8 })
		{
			At(FString::Printf(TEXT("lift_close_f%d_a"), F), AUnchangedVilla::DeckZ(F), 1400.0f, -380.0f, 1400.0f, -520.0f, 110.0f);
			At(FString::Printf(TEXT("lift_close_f%d_b"), F), AUnchangedVilla::DeckZ(F), 1800.0f, -380.0f, 1800.0f, -520.0f, 110.0f);
		}
		Day(13);
		At(TEXT("lift_open_f9_d14"), AUnchangedVilla::DeckZ(9), 1600.0f, -150.0f, 1400.0f, -500.0f, 110.0f);
		return;
	}
	if (Only == 4)
	{
		// floor 4 alone: the usual looks, its wayfinding (hydrant lamps, arrows), and the corridor again after lamps
		// have gone out
		Day(5);
		Plain(TEXT("f4_d5"), Floor4, true);
		At(TEXT("f4_d5_guide_west"), Floor4, 100.0f, 420.0f, 193.0f, 650.0f, 110.0f);
		At(TEXT("f4_d5_guide_cross"), Floor4, 420.0f, -70.0f, 360.0f, 93.0f, 100.0f);
		At(TEXT("f4_d5_guide_east"), Floor4, 2550.0f, -40.0f, 2750.0f, 93.0f, 100.0f);
		At(TEXT("f4_d5_door_410"), Floor4, 550.0f, -60.0f, 550.0f, 98.0f, 120.0f);
		Wait(35.0f);
		Wait(35.0f);
		At(TEXT("f4_d5_dim_bar"), Floor4, 300.0f, 0.0f, 3000.0f, 0.0f, 120.0f);
		At(TEXT("f4_d5_dim_west"), Floor4, 100.0f, -200.0f, 100.0f, 1400.0f, 120.0f);
		return;
	}

	Day(5);  Plain(TEXT("f4_d5"), Floor4, true);
	Day(6);  Plain(TEXT("f4_d6"), Floor4, false);
	Day(7);  Plain(TEXT("f5_d7"), Floor5, true);
	Day(8);  Plain(TEXT("f5_d8"), Floor5, false);
	Day(9);  Plain(TEXT("f6_d9"), Floor6, true);
	WaterUnder(TEXT("f6_d9_water_603"), 3);
	WaterUnder(TEXT("f6_d9_water_608"), 8);
	Day(10); Plain(TEXT("f6_d10"), Floor6, false);
	WaterUnder(TEXT("f6_d10_water_607"), 7);
	At(TEXT("f6_d10_water_board"), Floor6, 900.0f, -60.0f, 900.0f, 30.0f, 50.0f);
	At(TEXT("f6_d10_water_605x"), Floor6, 2700.0f, 80.0f, 2700.0f, -20.0f, 50.0f);
	At(TEXT("f6_d10_605x_door"), Floor6, 2700.0f, 80.0f, 2700.0f, -98.0f, 110.0f);

	// floors 7 and 8: the yard, the long alley west, the stairs between, floor 8's alley and the bridge
	Day(11);
	At(TEXT("f7_d11_yard"), Floor7, 1650.0f, -50.0f, 1650.0f, -250.0f, 150.0f);
	At(TEXT("f7_d11_yard_up"), Floor7, 1650.0f, -50.0f, 1650.0f, -250.0f, 330.0f);
	At(TEXT("f7_d11_alley_west"), Floor7, 1500.0f, -50.0f, 50.0f, -50.0f, 140.0f);
	At(TEXT("f7_d11_alley_north"), Floor7, 50.0f, -50.0f, 50.0f, 450.0f, 140.0f);
	At(TEXT("f7_d11_to_stairs"), Floor7, 400.0f, 450.0f, 400.0f, 1050.0f, 140.0f);
	At(TEXT("f8_d11_alley"), Floor8, 1650.0f, 350.0f, 1150.0f, 350.0f, 140.0f);
	At(TEXT("f8_d11_back"), Floor8, 1150.0f, 350.0f, 1650.0f, 350.0f, 140.0f);
	At(TEXT("f8_d11_bridge"), Floor8, 1650.0f, 350.0f, 1650.0f, -250.0f, 150.0f);
	At(TEXT("f8_d11_bridge_down"), Floor8, 1650.0f, 0.0f, 1650.0f, -250.0f, -200.0f);

	// floor 9 on its first day
	Day(13); Plain(TEXT("f9_d14"), Floor9, true);
}

void UUnchangedAutoPlay::BuildFloor2LookQa()
{
	// Floor 2 after its finish pass, on day 2: whether 202's light under the door still stands out in the brighter
	// corridor (rule 3), the memo beside it on the wall and as it reads, and the pair of shoes at 203.
	// Stills in Saved/Shots/f2_*.png

	// the first morning opens on the tablet's task list a second in: put away before the day is skipped, or it stays up
	Wait(1.6f);
	TapKey(TEXT("Tab"));
	Console(TEXT("Unchanged.Day 2"));
	Wait(4.0f);

	// up by the elevator as a day begins: the car arriving, the car's doors from the hall behind, the hall with both cars
	TakeElevator(2);
	Wait(1.0f);
	ShotStep(TEXT("f2_e1_car_arrived"), 1, NAME_None, 1.0f);
	Goto(1400.0f, -320.0f);
	Look(1400.0f, -560.0f, Floor2 + 120.0f);
	Wait(1.0f);
	ShotStep(TEXT("f2_e2_car_from_hall"), 1, NAME_None, 1.0f);
	Goto(1600.0f, -150.0f);
	Look(1600.0f, -560.0f, Floor2 + 140.0f);
	Wait(3.0f);
	ShotStep(TEXT("f2_e3_hall_both_cars"), 1, NAME_None, 1.0f);

	// the corridors as a whole: the bar from the elevator hall, and the west wing end to end
	StandOn(1500.0f, -60.0f, Floor2);
	Look(0.0f, -60.0f, Floor2 + 150.0f);
	Wait(2.0f);
	ShotStep(TEXT("f2_0a_bar"), 1, NAME_None, 1.2f);
	StandOn(100.0f, -1350.0f, Floor2);
	Look(100.0f, 1500.0f, Floor2 + 150.0f);
	Wait(2.0f);
	ShotStep(TEXT("f2_0b_west_wing"), 1, NAME_None, 1.2f);

	// 202 before the knock, from the turn of the corridor and from near
	StandOn(150.0f, 1500.0f, Floor2);
	Look(798.0f, 1500.0f, Floor2 + 60.0f);
	Wait(2.0f);
	ShotStep(TEXT("f2_1_202_unlit_far"), 1, NAME_None, 1.2f);
	StandOn(560.0f, 1500.0f, Floor2);
	Look(798.0f, 1500.0f, Floor2 + 40.0f);
	Wait(1.0f);
	ShotStep(TEXT("f2_2_202_unlit_near"), 1, NAME_None, 1.2f);

	// two knocks light it. The light also comes and goes on its own rhythm, and knocks while it is already on light
	// nothing new: wait for it to go out first
	Look(798.0f, 1500.0f, Floor2 + 120.0f);
	{
		FStep Dark;
		Dark.Type = EStep::WaitDark;
		Dark.DoorId = TEXT("F2_202");
		Steps.Add(Dark);
	}
	Wait(0.5f);
	Press(EUnchangedInput::Knock, 0.6f);
	Press(EUnchangedInput::Knock, 1.5f);
	Look(798.0f, 1500.0f, Floor2 + 40.0f);
	Wait(1.0f);
	ShotStep(TEXT("f2_3_202_lit_near"), 1, NAME_None, 1.2f);
	StandOn(150.0f, 1500.0f, Floor2);
	Look(798.0f, 1500.0f, Floor2 + 60.0f);
	Wait(1.5f);
	ShotStep(TEXT("f2_4_202_lit_far"), 1, NAME_None, 1.2f);

	// the memo beside 202 on the wall, then opened
	StandOn(650.0f, 1430.0f, Floor2);
	Look(650.0f, 1598.0f, Floor2 + 140.0f);
	Wait(1.5f);
	ShotStep(TEXT("f2_5_memo_wall"), 1, NAME_None, 1.2f);
	ShotStep(TEXT("f2_6_memo_read"), 1, TEXT("EV-2-N2"), 1.2f);
	ShotStep(TEXT("f2_6_memo_read"), 1, TEXT("EV-2-N2"), 1.2f);
	Press(EUnchangedInput::Primary, 0.8f);
	// the other two reports as they read (204's, with the third knock in it, and 208's)
	ShotStep(TEXT("f2_6b_memo_204_read"), 1, TEXT("EV-2-N1"), 1.2f);
	Press(EUnchangedInput::Primary, 0.8f);
	ShotStep(TEXT("f2_6c_memo_208_read"), 1, TEXT("EV-2-N3"), 1.2f);
	Press(EUnchangedInput::Primary, 0.8f);
	// a third knock at 203, and what it costs
	StandOn(150.0f, 0.0f, Floor2);
	Look(2.0f, 0.0f, Floor2 + 110.0f);
	Wait(1.0f);
	Press(EUnchangedInput::Knock, 0.6f);
	Press(EUnchangedInput::Knock, 0.6f);
	Press(EUnchangedInput::Knock, 1.0f);
	ShotStep(TEXT("f2_6d_third_knock"), 1, NAME_None, 1.2f);

	// 203's shoes from the wing and from above
	StandOn(160.0f, 120.0f, Floor2);
	Look(20.0f, -60.0f, Floor2 + 5.0f);
	Wait(1.5f);
	ShotStep(TEXT("f2_7_203_shoes"), 1, NAME_None, 1.2f);
	StandOn(150.0f, -68.0f, Floor2);
	Look(22.0f, -68.0f, Floor2 + 10.0f);
	Wait(1.0f);
	ShotStep(TEXT("f2_8_203_shoes_close"), 1, NAME_None, 1.2f);

	// the central stair door, unlocked from day 3: opened and shut again by hand, then shut with the worker standing in
	// its way, where it has to rest against them and only close once they step back
	Console(TEXT("Unchanged.Day 3"));
	Wait(4.0f);
	StandOn(1700.0f, 230.0f, Floor2);
	Look(1700.0f, 420.0f, Floor2 + 110.0f);
	Wait(1.0f);
	Press(EUnchangedInput::Primary, 1.5f);
	ShotStep(TEXT("f2_9a_door_opened"), 1, NAME_None, 1.2f);
	// the leaf stands open against the stairwell side, its hinge on the far jamb: aimed at, and pulled shut
	Look(1752.0f, 455.0f, Floor2 + 110.0f);
	Wait(0.5f);
	Press(EUnchangedInput::Primary, 2.0f);
	Look(1700.0f, 420.0f, Floor2 + 110.0f);
	Wait(0.5f);
	ShotStep(TEXT("f2_9b_door_shut_by_hand"), 1, NAME_None, 1.2f);
	// opened again and left: once its closer starts, the worker steps back into the doorway
	Press(EUnchangedInput::Primary, 1.5f);
	// (a step back costs half a second, and the closer starts 1.5 s after the doorway is left: in at the moment it starts)
	StandOn(1700.0f, 0.0f, Floor2);
	Wait(1.15f);
	Teleport(FVector(1700.0f, 400.0f, Floor2 + 92.0f));
	Wait(0.5f);
	Look(1700.0f, 600.0f, Floor2 + 110.0f);
	Wait(2.0f);
	// stepped straight back out, still facing the stairs: the leaf is where it stopped against the worker
	Teleport(FVector(1700.0f, 150.0f, Floor2 + 92.0f));
	ShotStep(TEXT("f2_9c_door_stopped_on_worker"), 1);
	Wait(0.3f);
	Wait(3.0f);
	ShotStep(TEXT("f2_9d_door_closed_after_stepping_back"), 1, NAME_None, 1.2f);
}

void UUnchangedAutoPlay::BuildFloor3LookQa()
{
	// Floor 3 after its finish pass, on day 3 and day 4: the dark corridors, the board and the records by it, the torn
	// pages on the floor, 303's light under the door, the mats at 304 and 309, then the damaged board and the swapped
	// plates of day 4. Stills in Saved/Shots/f3_*.png
	Wait(1.6f);
	TapKey(TEXT("Tab"));
	Console(TEXT("Unchanged.Day 3"));
	Wait(4.0f);

	TakeElevator(3);
	Wait(1.0f);
	ShotStep(TEXT("f3_01_car_arrived"), 1, NAME_None, 1.0f);
	// the hall with both cars, the same finished hall and leaves as floors 1 and 2
	Goto(1600.0f, -150.0f);
	Look(1600.0f, -560.0f, Floor3 + 140.0f);
	Wait(3.0f);
	ShotStep(TEXT("f3_01b_hall_both_cars"), 1, NAME_None, 1.0f);

	// the corridors as a whole: the bar from the elevator hall both ways, and the two wings end to end
	StandOn(1500.0f, -60.0f, Floor3);
	Look(0.0f, -60.0f, Floor3 + 150.0f);
	Wait(2.0f);
	ShotStep(TEXT("f3_02_bar_west"), 1, NAME_None, 1.2f);
	Look(3200.0f, -60.0f, Floor3 + 150.0f);
	Wait(1.0f);
	ShotStep(TEXT("f3_03_bar_east"), 1, NAME_None, 1.2f);
	StandOn(100.0f, -1350.0f, Floor3);
	Look(100.0f, 1500.0f, Floor3 + 150.0f);
	Wait(2.0f);
	ShotStep(TEXT("f3_04_west_wing"), 1, NAME_None, 1.2f);
	StandOn(3100.0f, 1350.0f, Floor3);
	Look(3100.0f, -1500.0f, Floor3 + 150.0f);
	Wait(2.0f);
	ShotStep(TEXT("f3_05_east_wing"), 1, NAME_None, 1.2f);

	// the torn page outside the elevator, on the floor and as it reads
	StandOn(1400.0f, -440.0f, Floor3);
	Look(1470.0f, -320.0f, Floor3 + 1.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_06_torn_t1"), 1, NAME_None, 1.2f);
	ShotStep(TEXT("f3_07_torn_t1_read"), 1, TEXT("EV-3-T1"), 1.2f);
	Press(EUnchangedInput::Primary, 0.8f);

	// the board wall: board, the report beside it, the missing photo's note and the plan
	// (from inside the bar: y -200 is past its south wall, and the run fell to floor 2 there)
	StandOn(650.0f, -70.0f, Floor3);
	Look(1150.0f, 98.0f, Floor3 + 140.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_08_board_wall"), 1, NAME_None, 1.2f);
	StandOn(1000.0f, -60.0f, Floor3);
	Look(1000.0f, 98.0f, Floor3 + 160.0f);
	Wait(1.0f);
	ShotStep(TEXT("f3_09_board_near"), 1, NAME_None, 1.2f);
	ShotStep(TEXT("f3_10_n1_read"), 1, TEXT("EV-3-N1"), 1.2f);
	Press(EUnchangedInput::Primary, 0.8f);
	StandOn(1300.0f, -60.0f, Floor3);
	Look(1300.0f, 98.0f, Floor3 + 160.0f);
	Wait(1.0f);
	ShotStep(TEXT("f3_11_map_near"), 1, NAME_None, 1.2f);

	// 303 at the west end of the bar, its light under the door, and the torn page lying before it
	StandOn(300.0f, 0.0f, Floor3);
	Look(2.0f, 0.0f, Floor3 + 60.0f);
	Wait(2.0f);
	{
		FStep Lit;
		Lit.Type = EStep::WaitLit;
		Lit.DoorId = TEXT("F3_303");
		Steps.Add(Lit);
	}
	ShotStep(TEXT("f3_12_303_door"), 1, NAME_None, 0.3f);
	{
		FStep Dark;
		Dark.Type = EStep::WaitDark;
		Dark.DoorId = TEXT("F3_303");
		Steps.Add(Dark);
	}
	Wait(0.5f);
	ShotStep(TEXT("f3_13_303_dark"), 1, NAME_None, 1.2f);

	// the mats at 304 and 309, from the wing
	StandOn(560.0f, -1500.0f, Floor3);
	Look(798.0f, -1500.0f, Floor3 + 30.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_14_304_mat"), 1, NAME_None, 1.2f);
	StandOn(3100.0f, -1300.0f, Floor3);
	Look(3100.0f, -1598.0f, Floor3 + 30.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_15_309_mat"), 1, NAME_None, 1.2f);
	// dry mats beside the wet ones, from the same distance: 302 in the west wing, 307 in the east
	StandOn(560.0f, 1500.0f, Floor3);
	Look(798.0f, 1500.0f, Floor3 + 30.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_15b_302_dry_mat"), 1, NAME_None, 1.2f);
	StandOn(2640.0f, 1500.0f, Floor3);
	Look(2402.0f, 1500.0f, Floor3 + 30.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_15c_307_dry_mat"), 1, NAME_None, 1.2f);

	// the scuffed wall by the report at the north end of the west wing
	StandOn(30.0f, 1050.0f, Floor3);
	Look(198.0f, 1050.0f, Floor3 + 130.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_16_west_note_wall"), 1, NAME_None, 1.2f);

	// day 4: the board scraped, and 307 and 308 with each other's plates
	Console(TEXT("Unchanged.Day 4"));
	Wait(4.0f);
	TakeElevator(3);
	Wait(1.0f);
	StandOn(1000.0f, -60.0f, Floor3);
	Look(1000.0f, 98.0f, Floor3 + 160.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_17_board_day4"), 1, NAME_None, 1.2f);
	StandOn(2640.0f, 1500.0f, Floor3);
	Look(2402.0f, 1500.0f, Floor3 + 150.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_18_307_plate"), 1, NAME_None, 1.2f);
	StandOn(2640.0f, -1500.0f, Floor3);
	Look(2402.0f, -1500.0f, Floor3 + 150.0f);
	Wait(1.5f);
	ShotStep(TEXT("f3_19_308_plate"), 1, NAME_None, 1.2f);
}

void UUnchangedAutoPlay::BuildSettingsQa()
{
	// The settings screen in the lobby on the first day: the menu with its button, the screen as it comes, three values
	// moved, the darkest step, the notebook's models once the local server has said which this PC has, the question
	// after "적용", and the screen the window comes back to when nobody answers.
	// A bot run neither reads nor writes the settings file (UnchangedSettings::IsKept), so the player's own are as they were.
	// Stills in Saved/Shots/settings_*.png
	const auto Settings = [this](int32 Action, int32 Value = 0)
	{
		FStep Step;
		Step.Type = EStep::Settings;
		Step.Floor = Action;
		Step.Seconds = Value;
		Steps.Add(Step);
		Wait(0.6f);
	};

	Wait(3.0f);
	TapKey(TEXT("Escape"));
	ShotStep(TEXT("settings_1_menu"), 1, NAME_None, 1.0f);

	Settings(0);
	ShotStep(TEXT("settings_2_default"), 1, NAME_None, 1.0f);

	Settings(1, 40);
	Settings(2, 5);
	Settings(3, 1);
	ShotStep(TEXT("settings_3_changed"), 1, NAME_None, 1.0f);

	Settings(2, 1);
	ShotStep(TEXT("settings_4_darkest"), 1, NAME_None, 1.0f);

	// back to the picture as it was made, so the list can be read; by now the server has answered or been given up on
	Settings(7);
	Wait(3.0f);
	ShotStep(TEXT("settings_5_models"), 1, NAME_None, 1.0f);

	// 2 is a plain window. The run is one already, so nothing moves; the question is asked all the same
	Settings(4, 2);
	Settings(5);
	ShotStep(TEXT("settings_6_keep_ask"), 1, NAME_None, 1.0f);

	// nobody answers: ten real seconds, and the screen is back with its line saying so
	Wait(11.0f);
	ShotStep(TEXT("settings_7_reverted"), 1, NAME_None, 1.0f);

	Settings(7);
	Settings(6);
	TapKey(TEXT("M"));
}

void UUnchangedAutoPlay::BuildShorts13()
{
	// The footage for shorts episode 13, held long enough to talk over: the hint window on floor 2 (the only floor whose
	// answers the shorts may show), the line it leaves in the notebook, the settings screen, and the flower on 604's
	// shelf, which is looked at and not taken. Every view logs "AUTOPLAY beat <name>" so the clip can be cut by the log.
	const auto Beat = [this](const TCHAR* Name, float Hold)
	{
		FStep Step;
		Step.Type = EStep::Console;
		Step.Sentence = FString::Printf(TEXT("Beat:%s"), Name);
		Steps.Add(Step);
		Wait(Hold);
	};
	const auto Hint = [this](int32 Action, const TCHAR* HintId = nullptr)
	{
		FStep Step;
		Step.Type = EStep::Hint;
		Step.Floor = Action;
		Step.DoorId = HintId ? FName(HintId) : FName();
		Steps.Add(Step);
		Wait(0.4f);
	};
	const auto Settings = [this](int32 Action, int32 Value = 0)
	{
		FStep Step;
		Step.Type = EStep::Settings;
		Step.Floor = Action;
		Step.Seconds = Value;
		Steps.Add(Step);
		Wait(0.4f);
	};

	Wait(3.0f);
	StandOn(1300.0f, 0.0f, Floor2, 0.6f);
	Look(300.0f, 0.0f, Floor2 + 150.0f);
	Wait(2.0f);

	// the hint window
	TapKey(TEXT("Escape"));
	Beat(TEXT("menu"), 4.0f);
	Hint(0);
	Beat(TEXT("warning"), 6.0f);
	Hint(1);
	Beat(TEXT("list"), 7.0f);
	Hint(2, TEXT("H2_LIT"));
	Beat(TEXT("step1"), 4.5f);
	Hint(3);
	Beat(TEXT("step2"), 4.5f);
	Hint(3);
	Beat(TEXT("step3"), 6.5f);
	Hint(4);
	Hint(2, TEXT("HX_LOST_F2"));
	Hint(1);
	Beat(TEXT("lost1"), 4.5f);
	Hint(3);
	Beat(TEXT("lost2"), 6.5f);
	Hint(4);
	Hint(4);
	TapKey(TEXT("M"));

	// what it leaves in the notebook
	OpenTablet(AUnchangedPlayerController::ETabletPage::Notebook, 1.0f);
	Beat(TEXT("notebook"), 7.0f);
	FStep Close;
	Close.Type = EStep::CloseTablet;
	Steps.Add(Close);
	Wait(0.8f);

	// the settings screen
	TapKey(TEXT("Escape"));
	Settings(0);
	Beat(TEXT("settings"), 6.0f);
	Settings(1, 70);
	Wait(0.7f);
	Settings(1, 40);
	Wait(0.7f);
	Settings(3, 8);
	Beat(TEXT("settings_moved"), 3.0f);
	Settings(2, 5);
	Wait(1.5f);
	Settings(2, 1);
	Wait(1.5f);
	Settings(2, 3);
	Beat(TEXT("settings_brightness"), 3.0f);
	Beat(TEXT("settings_models"), 6.0f);
	Settings(7);
	Settings(6);
	TapKey(TEXT("M"));

	// floor 6, the tenth day: the flower, from down the corridor and from beside it. It is not taken
	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 10");
	Steps.Add(Day);
	Wait(4.0f);
	StandOn(480.0f, -1530.0f, Floor6, 0.6f);
	Look(790.0f, -1545.0f, Floor6 + 105.0f);
	Beat(TEXT("flower_far"), 7.0f);
	Goto(660.0f, -1555.0f);
	Look(782.0f, -1596.5f, Floor6 + 109.5f);
	Beat(TEXT("flower_near"), 8.0f);
	Look(798.0f, -1500.0f, Floor6 + 110.0f);
	Beat(TEXT("flower_door"), 5.0f);
	Look(782.0f, -1596.5f, Floor6 + 109.5f);
	Beat(TEXT("flower_again"), 6.0f);
}

void UUnchangedAutoPlay::BuildHintQa()
{
	// The hint window, one view after another, on floor 6 on its second day: the menu, the warning, the list as it is on
	// arrival (what the floor shows on walking in, and the line for not knowing where one is stuck), then (after picking
	// the flower up off 604's shelf) the list with that in it, its three steps, and the line it leaves in the notebook.
	// At the end the line "어디서 막혔는지 모르겠다" a step at a time, and the whole list it opens.
	// Stills in Saved/Shots/hint_*.png
	const auto Hint = [this](int32 Action, const TCHAR* HintId = nullptr)
	{
		FStep Step;
		Step.Type = EStep::Hint;
		Step.Floor = Action;
		Step.DoorId = HintId ? FName(HintId) : FName();
		Steps.Add(Step);
		Wait(0.6f);
	};

	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 10");
	Steps.Add(Day);
	Wait(4.0f);

	// in 604's corner of the west wing, an arm's length from its shelf, aiming at the flower at the shelf's far end
	// (the door at 798, -1500 faces west; AUnchangedShelfFlower::ShelfOffset puts the flower at 782, -1596.5, on the shelf's top)
	Teleport(FVector(700.0f, -1560.0f, Floor6 + 92.0f));
	Wait(0.5f);
	Look(782.0f, -1596.5f, Floor6 + 109.5f);
	Wait(1.5f);

	// Before anything has been done on this floor. The list is not bare even then (the still's name says it is): walking in
	// is enough to meet the rising water and the second red line, and the last line is always there
	TapKey(TEXT("Escape"));
	ShotStep(TEXT("hint_1_menu"), 1, NAME_None, 1.0f);
	Hint(0);
	ShotStep(TEXT("hint_2_warning"), 1, NAME_None, 1.0f);
	Hint(1);
	ShotStep(TEXT("hint_3_list_empty"), 1, NAME_None, 1.0f);
	Hint(4);
	TapKey(TEXT("M"));

	// the flower off the shelf, which costs one of the walker's own, and the window again
	Press(EUnchangedInput::Primary, 2.5f);
	TapKey(TEXT("Escape"));
	Hint(0);
	Hint(1);
	ShotStep(TEXT("hint_4_list"), 1, NAME_None, 1.0f);
	Hint(2, TEXT("H6_FLOWER"));
	ShotStep(TEXT("hint_5_step1"), 1, NAME_None, 1.0f);
	Hint(3);
	ShotStep(TEXT("hint_6_step2"), 1, NAME_None, 1.0f);
	Hint(3);
	ShotStep(TEXT("hint_7_step3"), 1, NAME_None, 1.0f);
	Hint(4);
	ShotStep(TEXT("hint_8_list_after"), 1, NAME_None, 1.0f);
	Hint(4);
	TapKey(TEXT("M"));

	// Asking again and again. Every place not opened before asks its warning again; a place opened to its answer has
	// nothing more to give. (The bot opens places a walker would only see after being hurt at them: the window's own
	// list is what keeps those back, and the list keeps whatever was once opened)
	TapKey(TEXT("Escape"));
	Hint(0);
	ShotStep(TEXT("hint_10_reopen_no_warning"), 1, NAME_None, 1.0f);
	Hint(2, TEXT("H6_REFLECTION"));
	ShotStep(TEXT("hint_11_second_place_warns_again"), 1, NAME_None, 1.0f);
	Hint(1);
	ShotStep(TEXT("hint_12_second_step1"), 1, NAME_None, 1.0f);
	Hint(3);
	Hint(4);
	Hint(2, TEXT("H6_RISE"));
	Hint(1);
	Hint(3);
	Hint(3);
	ShotStep(TEXT("hint_13_long_answer"), 1, NAME_None, 1.0f);
	Hint(3);
	Hint(3);
	ShotStep(TEXT("hint_14_nothing_more"), 1, NAME_None, 1.0f);
	Hint(4);
	for (const TCHAR* More : { TEXT("H6_TWOSHELVES"), TEXT("H6_TWO605"), TEXT("H6_NOLABEL"), TEXT("H6_SHELF"), TEXT("H6_BOARDS"), TEXT("H6_TWINS") })
	{
		Hint(2, More);
		Hint(1);
		Hint(4);
	}
	ShotStep(TEXT("hint_15_list_full"), 1, NAME_None, 1.0f);
	Hint(4);
	TapKey(TEXT("M"));

	// what it all leaves in the notebook
	OpenTablet(AUnchangedPlayerController::ETabletPage::Notebook, 1.5f);
	ShotStep(TEXT("hint_16_notebook"), 1, NAME_None, 1.0f);
	FStep Close;
	Close.Type = EStep::CloseTablet;
	Steps.Add(Close);
	Wait(0.5f);

	// floor 5, whose longest answer is the one to see the window's height by, and floor 2
	Teleport(FVector(1500.0f, 0.0f, Floor5 + 92.0f));
	Wait(1.0f);
	TapKey(TEXT("Escape"));
	Hint(0);
	Hint(1);
	Hint(2, TEXT("H5_SURGE"));
	Hint(3);
	Hint(3);
	ShotStep(TEXT("hint_17_floor5_surge"), 1, NAME_None, 1.0f);
	Hint(4);
	Hint(4);
	TapKey(TEXT("M"));

	Teleport(FVector(1500.0f, 0.0f, Floor2 + 92.0f));
	Wait(1.0f);
	TapKey(TEXT("Escape"));
	Hint(0);
	Hint(1);
	ShotStep(TEXT("hint_18_floor2_empty"), 1, NAME_None, 1.0f);
	Hint(2, TEXT("H2_LIT"));
	Hint(3);
	Hint(3);
	ShotStep(TEXT("hint_19_floor2_lit"), 1, NAME_None, 1.0f);
	Hint(4);
	Hint(4);
	TapKey(TEXT("M"));

	// Back on floor 6 for the line at the foot of the list, "어디서 막혔는지 모르겠다": in the list, then a step at a time
	// (how many records are still on the walls, where they hang, everything named), then the whole list it leaves behind
	Teleport(FVector(700.0f, -1560.0f, Floor6 + 92.0f));
	Wait(1.0f);
	const FString Lost = UnchangedHints::LostId(6).ToString();
	TapKey(TEXT("Escape"));
	// places were opened here before, so the window comes up on its list; the line itself is new and asks like any new place
	Hint(0);
	ShotStep(TEXT("hint_20_lost_in_list"), 1, NAME_None, 1.0f);
	Hint(2, *Lost);
	Hint(1);
	ShotStep(TEXT("hint_21_lost_step1"), 1, NAME_None, 1.0f);
	Hint(3);
	ShotStep(TEXT("hint_22_lost_step2"), 1, NAME_None, 1.0f);
	Hint(3);
	ShotStep(TEXT("hint_23_lost_step3"), 1, NAME_None, 1.0f);
	Hint(4);
	ShotStep(TEXT("hint_24_list_all"), 1, NAME_None, 1.0f);
	Hint(4);
	TapKey(TEXT("M"));

	// and its own line in the notebook, floor by floor
	OpenTablet(AUnchangedPlayerController::ETabletPage::Notebook, 1.5f);
	ShotStep(TEXT("hint_25_notebook_lost"), 1, NAME_None, 1.0f);
	Steps.Add(Close);
	Wait(0.5f);
}

void UUnchangedAutoPlay::SendPointer(int32 Phase, const FVector2D& At)
{
	// through Slate's own doors, so the press is hit-tested and routed exactly as a mouse press is
	FSlateApplication& Slate = FSlateApplication::Get();
	TSet<FKey> Held;
	if (Phase == 1 || (Phase == 0 && bPointerHeld))
	{
		Held.Add(EKeys::LeftMouseButton);
	}
	const FPointerEvent Event(0, At, PointerLast, Held, Phase == 0 ? EKeys::Invalid : EKeys::LeftMouseButton, 0.0f, FModifierKeysState());
	PointerLast = At;
	if (Phase == 1)
	{
		const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
		Slate.ProcessMouseButtonDownEvent(Window.IsValid() ? Window->GetNativeWindow() : nullptr, Event);
	}
	else if (Phase == 2)
	{
		Slate.ProcessMouseButtonUpEvent(Event);
	}
	else
	{
		Slate.ProcessMouseMoveEvent(Event);
	}
}

void UUnchangedAutoPlay::ClickUi(const TCHAR* What, const TCHAR* RecordId, int32 Which, float After)
{
	FStep Step;
	Step.Type = EStep::ClickUi;
	Step.Source = What;
	Step.DoorId = RecordId ? FName(RecordId) : FName();
	Step.Floor = Which;
	Steps.Add(Step);
	Wait(After);
}

void UUnchangedAutoPlay::DragRecord(const TCHAR* RecordId, const TCHAR* BelowRecordId, float After)
{
	FStep Step;
	Step.Type = EStep::DragRecord;
	Step.DoorId = RecordId;
	Step.Sentence = BelowRecordId;
	Steps.Add(Step);
	Wait(After);
}

void UUnchangedAutoPlay::OpenTablet(AUnchangedPlayerController::ETabletPage Page, float After)
{
	FStep Open;
	Open.Type = EStep::OpenNotebook;
	Steps.Add(Open);
	ShowTabletPage(Page, After);
}

void UUnchangedAutoPlay::ShowTabletPage(AUnchangedPlayerController::ETabletPage Page, float After)
{
	FStep Step;
	Step.Type = EStep::ShowPage;
	Step.Page = Page;
	Steps.Add(Step);
	Wait(After);
}

void UUnchangedAutoPlay::ShowTabletFloor(const TCHAR* FloorId, float After)
{
	FStep Step;
	Step.Type = EStep::ShowFloor;
	Step.DoorId = FloorId;
	Steps.Add(Step);
	Wait(After);
}

void UUnchangedAutoPlay::CloseTablet(float After)
{
	FStep Step;
	Step.Type = EStep::CloseTablet;
	Steps.Add(Step);
	Wait(After);
}

void UUnchangedAutoPlay::PeekRecords(int32 FloorNumber)
{
	// which records the floor has given by now is not known here: the rows are pressed if they are there
	const FString FloorId = FString::Printf(TEXT("F%d"), FloorNumber);
	OpenTablet(AUnchangedPlayerController::ETabletPage::Records, 0.4f);
	ShowTabletFloor(*FloorId, 1.5f);
	for (int32 Row = 0; Row < 2; ++Row)
	{
		ClickUi(TEXT("row?"), nullptr, Row, 3.0f);
	}
	CloseTablet(0.6f);
}

void UUnchangedAutoPlay::Review(int32 FloorNumber, const TCHAR* First, const TCHAR* Second, bool bLayOut, const TCHAR* Wrong)
{
	using ETabletPage = AUnchangedPlayerController::ETabletPage;
	const FString FloorId = FString::Printf(TEXT("F%d"), FloorNumber);

	// the day's records, one after another, the way they are read once the round is done and nothing is waiting
	OpenTablet(ETabletPage::Tasks, 2.0f);
	ShowTabletPage(ETabletPage::Records, 0.4f);
	ShowTabletFloor(*FloorId, 1.5f);
	for (int32 Row = 0; Row < 4; ++Row)
	{
		ClickUi(TEXT("row?"), nullptr, Row, 3.5f);
	}
	if (bLayOut)
	{
		ClickUi(TEXT("together?"), nullptr, 0, 1.0f);
		ClickUi(TEXT("together?"), nullptr, 1, 3.5f);
		ClickUi(TEXT("mode?"), nullptr, 1, 3.0f);
		ClickUi(TEXT("mode?"), nullptr, 0, 1.0f);
	}

	// what was made of them: written down and judged at once, and the first kept as this floor's rule
	ShowTabletPage(ETabletPage::Notebook, 1.5f);
	Write(First);
	Write(Second);
	int32 Written = 2;
	if (Wrong)
	{
		// a guess the day's own deliveries say no to: the tablet says so, and the line is struck out
		Write(Wrong);
		++Written;
		FStep Strike;
		Strike.Type = EStep::StrikeLast;
		Steps.Add(Strike);
		Wait(2.5f);
	}
	// each sentence pressed open: under it, how the tablet read it
	FStep How;
	How.Type = EStep::HowRead;
	How.Floor = Written;
	Steps.Add(How);
	Wait(5.0f);
	FStep Keep;
	Keep.Type = EStep::KeepRule;
	Keep.DoorId = FName(*FloorId);
	Keep.Sentence = First;
	Keep.Source = TEXT("추론");
	Steps.Add(Keep);
	Wait(1.5f);
	ShowTabletPage(ETabletPage::Rulebook, 4.0f);
	CloseTablet(0.8f);
}

void UUnchangedAutoPlay::BuildEndingQa()
{
	// Not a route: the last day with its round already walked, for a look at how the game ends
	// the first day's instructions are read before anything is skipped
	Wait(5.0f);
	Console(TEXT("Unchanged.Day 99"));
	Wait(7.0f);
	Console(TEXT("Unchanged.FinishDay"));
	Wait(2.0f);

	// the office's notice, and under it the book
	Goto(300.0f, 250.0f);
	Look(300.0f, 498.0f, 160.0f);
	Wait(3.0f);
	Goto(300.0f, 330.0f);
	Look(300.0f, 462.0f, 6.0f);
	Wait(1.5f);
	Press(EUnchangedInput::Primary, 3.0f);

	using ETabletPage = AUnchangedPlayerController::ETabletPage;
	OpenTablet(ETabletPage::Records, 0.3f);
	ShowTabletFloor(TEXT("F1"), 2.0f);
	ClickUi(TEXT("row"), TEXT("EV-C-14"), 0, 7.0f);
	// the tasks page: the parcels received so far, the count the ledger's own line has
	ShowTabletPage(ETabletPage::Tasks, 1.5f);
	ShotStep(TEXT("end_tablet_tasks"), 1, NAME_None, 0.5f);
	CloseTablet(0.6f);

	// -UnchangedLedgerStrike=mine|its|both (needs -UnchangedLastDay=16): the office ledger's two team lines, looked at, and
	// the chosen ones struck by holding the real E key on them, as a player does
	FString Strike;
	FParse::Value(FCommandLine::Get(), TEXT("UnchangedLedgerStrike="), Strike);
	// into the office by its door, the gap at x 1100 to 1210 in its north wall
	Goto(1155.0f, -100.0f);
	Goto(1155.0f, -300.0f);
	Goto(1200.0f, -345.0f);
	// the two lines lie on the right-hand page at (1259, -427.4) and (1259, -424), 79.5 cm up (UnchangedVilla logs them)
	Look(1259.0f, -426.0f, 79.6f);
	Wait(1.5f);
	ShotStep(TEXT("end_ledger_lines"), 1, NAME_None, 1.0f);
	for (int32 Line = 0; Line < 2; ++Line)
	{
		if (Strike != TEXT("both") && Strike != (Line == 0 ? TEXT("mine") : TEXT("its")))
		{
			continue;
		}
		LookClose(1259.0f, Line == 0 ? -427.4f : -424.0f, 79.6f);
		Wait(1.0f);
		FStep Key;
		Key.Type = EStep::Key;
		Key.Sentence = TEXT("E");
		Key.Floor = 1;
		Steps.Add(Key);
		Wait(2.6f * Speed); // the strike counts real seconds (FPlatformTime), the bot's waits are game seconds
		Key.Floor = 0;
		Steps.Add(Key);
		Wait(1.0f);
	}
	if (!Strike.IsEmpty())
	{
		Look(1259.0f, -426.0f, 79.6f);
		Wait(1.0f);
		ShotStep(TEXT("end_ledger_struck"), 1, NAME_None, 1.0f);
	}

	// back out by the office door: straight to the front door runs into the office wall
	Goto(1155.0f, -300.0f);
	Goto(1155.0f, -100.0f);
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 9.0f);
	// the ending card, for the four ways the ledger can be left
	ShotStep(TEXT("end_card"), 1, NAME_None, 1.0f);
}

namespace
{
	/**
	 * Whether something stands between the middles of two neighbouring cells. The plan of cells does not know every wall:
	 * round floor 7's yard and stair lobby two open cells can have a thin wall between them, and a way found on the plan
	 * alone can walk the run into one. Asked only of ways found while the building stands (World given)
	 */
	bool WallBetween(const UWorld* World, FIntPoint A, FIntPoint B, float Z)
	{
		if (!World)
		{
			return false;
		}
		const auto Middle = [Z](FIntPoint Cell) { return FVector((Cell.X + 0.5f) * 100.0f, (UnchangedMaze::CellYOf(Cell.Y) + 0.5f) * 100.0f, Z); };
		FHitResult Hit;
		return World->LineTraceSingleByChannel(Hit, Middle(A), Middle(B), ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(UnchangedAlleyWall), false));
	}

	/** The shortest way through a floor of alleys, cell to cell; empty when there is none */
	TArray<FIntPoint> AlleyPath(int32 Floor, FIntPoint From, FIntPoint To, FIntPoint Avoid = FIntPoint(-100, -100),
		TFunctionRef<bool(FIntPoint)> Blocked = [](FIntPoint) { return false; }, const UWorld* World = nullptr, float Z = 0.0f)
	{
		const int32 Size = UnchangedMaze::Size;
		// Avoid: a cell not to come within one cell of (a blinking green lamp's). Blocked: cells not to step on at all
		const auto Open = [Floor, Avoid, &Blocked](FIntPoint Cell)
		{
			// the run keeps off floor 7's shortcut: it is on nobody's map
			return UnchangedMaze::IsWalkable(UnchangedMaze::At(Floor, Cell.X, Cell.Y)) && !UnchangedMaze::IsShortcut(Floor, Cell.X, Cell.Y)
				&& FMath::Abs(Cell.X - Avoid.X) + FMath::Abs(Cell.Y - Avoid.Y) > 1 && !Blocked(Cell);
		};
		TArray<int32> Came;
		Came.Init(-2, Size * Size);
		TArray<FIntPoint> Queue;
		Queue.Add(From);
		Came[From.Y * Size + From.X] = -1;
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			const FIntPoint Cell = Queue[Head];
			if (Cell == To)
			{
				break;
			}
			for (const FIntPoint Step : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
			{
				const FIntPoint Next = Cell + Step;
				if (Next.X < 0 || Next.X >= Size || Next.Y < 0 || Next.Y >= Size || Came[Next.Y * Size + Next.X] != -2 || !Open(Next)
					|| WallBetween(World, Cell, Next, Z))
				{
					continue;
				}
				Came[Next.Y * Size + Next.X] = Cell.Y * Size + Cell.X;
				Queue.Add(Next);
			}
		}
		TArray<FIntPoint> Path;
		if (Came[To.Y * Size + To.X] == -2)
		{
			return Path;
		}
		for (int32 At = To.Y * Size + To.X; At >= 0; At = Came[At])
		{
			Path.Insert(FIntPoint(At % Size, At / Size), 0);
		}
		return Path;
	}
}

namespace
{
	/**
	 * The shortest way that never stands on more than MaxRun printed cells one after another: the prints may be crossed
	 * and stepped along for a little (the rule is five steps, about three metres), not walked back over
	 */
	TArray<FIntPoint> AlleyPathAcrossPrints(int32 Floor, FIntPoint From, FIntPoint To, const TSet<FIntPoint>& Printed, int32 MaxRun,
		TFunctionRef<bool(FIntPoint)> Blocked, const UWorld* World, float Z)
	{
		const int32 Size = UnchangedMaze::Size;
		const int32 Runs = MaxRun + 1;
		const auto Slot = [Size, Runs](FIntPoint Cell, int32 Run) { return (Cell.Y * Size + Cell.X) * Runs + Run; };
		TArray<int32> Came;
		Came.Init(-2, Size * Size * Runs);
		TArray<TPair<FIntPoint, int32>> Queue;
		Queue.Emplace(From, 0);
		Came[Slot(From, 0)] = -1;
		int32 End = -1;
		for (int32 Head = 0; Head < Queue.Num() && End < 0; ++Head)
		{
			const FIntPoint Cell = Queue[Head].Key;
			const int32 Run = Queue[Head].Value;
			if (Cell == To)
			{
				End = Slot(Cell, Run);
				break;
			}
			for (const FIntPoint Step : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
			{
				const FIntPoint Next = Cell + Step;
				if (Next.X < 0 || Next.X >= Size || Next.Y < 0 || Next.Y >= Size
					|| !UnchangedMaze::IsWalkable(UnchangedMaze::At(Floor, Next.X, Next.Y)) || UnchangedMaze::IsShortcut(Floor, Next.X, Next.Y) || Blocked(Next)
					|| WallBetween(World, Cell, Next, Z))
				{
					continue;
				}
				const int32 NextRun = Printed.Contains(Next) ? Run + 1 : 0;
				if (NextRun > MaxRun || Came[Slot(Next, NextRun)] != -2)
				{
					continue;
				}
				Came[Slot(Next, NextRun)] = Slot(Cell, Run);
				Queue.Emplace(Next, NextRun);
			}
		}
		TArray<FIntPoint> Path;
		for (int32 At = End; At >= 0; At = Came[At])
		{
			const int32 CellIndex = At / Runs;
			Path.Insert(FIntPoint(CellIndex % Size, CellIndex / Size), 0);
		}
		return Path;
	}
}

bool UUnchangedAutoPlay::RerouteAlleyWalk(int32 Floor, const FVector& Here, TFunctionRef<bool(FIntPoint)> Blocked, const TCHAR* Why, const TSet<FIntPoint>* Printed)
{
	const auto CellAt = [](const FVector& P) { return FIntPoint(FMath::FloorToInt32(P.X / 100.0f), UnchangedMaze::RowOf(FMath::FloorToInt32(P.Y / 100.0f))); };
	// the walk in hand: every alley walk on this floor from the present one to where the run next stops to do something
	int32 Count = 0;
	while (Steps.IsValidIndex(Index + Count) && Steps[Index + Count].Type == EStep::Goto && Steps[Index + Count].Floor == Floor)
	{
		++Count;
	}
	if (Count == 0)
	{
		return false;
	}
	const FVector End = Steps[Index + Count - 1].Target;
	const FIntPoint From = CellAt(Here);
	const FIntPoint To = CellAt(End);
	// floor 8's bridge is not crossed with empty hands: no way round goes over it then (the cells are the route tool's)
	const AUnchangedPlayerController* PC = GetPlayer();
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	const bool bEmptyHanded = !PC || !Delivery || Delivery->CountCarried(UUnchangedDeliverySubsystem::GetPlayerId(PC)) == 0;
	const auto Shut = [&](FIntPoint Cell)
	{
		// where the run stands and where it is going are stood on whatever is there
		return (Floor == UnchangedMaze::LastFloor && bEmptyHanded && Cell.X == 16 && Cell.Y >= 16 && Cell.Y <= 20)
			|| (Cell != From && Cell != To && Blocked(Cell));
	};
	// round prints: they may be crossed, two cells of them at most one after another
	const TArray<FIntPoint> Way = Printed ? AlleyPathAcrossPrints(Floor, From, To, *Printed, 2, Shut, GetWorld(), Here.Z)
		: AlleyPath(Floor, From, To, FIntPoint(-100, -100), Shut, GetWorld(), Here.Z);
	if (Way.Num() < 2)
	{
		UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY %s: no other way from %d,%d to %d,%d"), Why, From.X, From.Y, To.X, To.Y);
		return false;
	}
	Detour.Reset();
	for (int32 i = 1; i < Way.Num(); ++i)
	{
		// only the corners, as every alley walk is laid out
		if (i == Way.Num() - 1 || Way[i] - Way[i - 1] != Way[i + 1] - Way[i])
		{
			Detour.Add(FVector((Way[i].X + 0.5f) * 100.0f, (UnchangedMaze::CellYOf(Way[i].Y) + 0.5f) * 100.0f, Here.Z));
		}
	}
	Detour.Last() = FVector(End.X, End.Y, Here.Z);
	DetourReplaces = Count;
	DetourFloor = Floor;
	UE_LOG(LogProjectUnchanged, Log, TEXT("AUTOPLAY %s: another way, %d cells"), Why, Way.Num() - 1);
	return true;
}

void UUnchangedAutoPlay::BuildAlleysQa()
{
	// Not a route through the game: day 11 alone, begun at floor 7's stair door. The six doors of the day in the order
	// the waybills list them, three on floor 7 and three on floor 8, with the north-west stairs between. The run needs
	// -UnchangedLastDay=12 (Tools/Record-Clip.ps1 passes it for this mode)
	// Which day: -UnchangedAlleysDay=11 or 12 (11 when not given). Each day's way is one Tools/map/floor78_route_check.py
	// finds that keeps every rule, with the doors that prints have come to looked at first and done after a far one
	int32 Day = 11;
	FParse::Value(FCommandLine::Get(), TEXT("UnchangedAlleysDay="), Day);
	Day = FMath::Clamp(Day, 11, 12);

	// -UnchangedAlleysWalk (day 11 only): nothing is jumped but the days before. Day 10 stands with its round walked, and
	// is left by the front door as every day is; the morning after has to be day 11, with floors 7 and 8 on its list
	const bool bWalk = Day == 11 && FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysWalk"));
	if (bWalk)
	{
		// the first day's instructions are read before anything is skipped
		Wait(5.0f);
		Console(TEXT("Unchanged.Day 10"));
		Wait(7.0f);
		Console(TEXT("Unchanged.FinishDay"));
		Wait(2.0f);
		{
			FStep Done;
			Done.Type = EStep::Check;
			Done.Stage = EUnchangedStage::DayDone;
			Steps.Add(Done);
		}
		OpenTablet(AUnchangedPlayerController::ETabletPage::Tasks, 3.0f);
		CloseTablet(0.6f);
		Goto(300.0f, -300.0f);
		Look(300.0f, -498.0f, 110.0f);
		Press(EUnchangedInput::Primary, 7.0f);
		{
			FStep Morning;
			Morning.Type = EStep::CheckDay;
			Morning.Floor = 11;
			Steps.Add(Morning);
		}
		OpenTablet(AUnchangedPlayerController::ETabletPage::Tasks, 4.0f);
		CloseTablet(0.6f);
	}
	else
	{
		Console(*FString::Printf(TEXT("Unchanged.Day %d"), Day));
		Wait(7.0f);
	}
	AddAlleysDay(Day, bWalk, false);
}

void UUnchangedAutoPlay::AddAlleysDay(int32 Day, bool bWalkUp, bool bWalkDown)
{
	const float Cell = 100.0f;
	const auto CellOf = [Cell](float X, float Y) { return FIntPoint(FMath::FloorToInt32(X / Cell), UnchangedMaze::RowOf(FMath::FloorToInt32(Y / Cell))); };
	const auto Middle = [Cell](FIntPoint At) { return FVector2D((At.X + 0.5f) * Cell, (UnchangedMaze::CellYOf(At.Y) + 0.5f) * Cell); };

	FIntPoint Here = CellOf(1700.0f, 250.0f);
	// the floor the run stands on: 7 from the stair door, changed by every stair between the two
	int32 OnFloor = UnchangedMaze::FirstFloor;
	FVector2D BackSpot = Middle(Here);
	const auto WalkTo = [&](int32 Floor, FIntPoint To)
	{
		const TArray<FIntPoint> Path = AlleyPath(Floor, Here, To);
		if (Path.Num() > 0)
		{
			BackSpot = Middle(Path[FMath::Max(0, Path.Num() - 4)]);
		}
		// only the corners: a straight run is one walk
		for (int32 i = 1; i < Path.Num(); ++i)
		{
			if (i == Path.Num() - 1 || Path[i] - Path[i - 1] != Path[i + 1] - Path[i])
			{
				const FVector2D Spot = Middle(Path[i]);
				Goto(Spot.X, Spot.Y);
				// marked as an alley walk of this floor: these are the walks another way can be found for (RerouteAlleyWalk)
				Steps.Last().Floor = Floor;
			}
		}
		if (Path.Num() == 0)
		{
			UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY no way on floor %d from %d,%d to %d,%d"), Floor, Here.X, Here.Y, To.X, To.Y);
		}
		Here = To;
	};

	const auto Deliver = [&](int32 Floor, int32 Room, float FloorZ, bool bPlace = true)
	{
		FVector2D Spot;
		float Yaw = 0.0f;
		if (!AUnchangedVilla::GetDoorSpot(Room, Spot, Yaw))
		{
			return;
		}
		// where the building put this door on this floor, and the alley cell in front of it
		const FVector2D Place = UnchangedMaze::PlaceDoor(Floor, Spot, Yaw);
		const FVector2D Out(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw)));
		const FVector2D Stand = Place + Out * 50.0f;
		WalkTo(Floor, CellOf(Stand.X, Stand.Y));
		if (!bPlace)
		{
			// only come up to the door and seen what is in front of it
			Wait(1.0f);
			return;
		}
		// the green lamps come on at random along the way: every walk stops for them (see EStep::Goto)
		// floor 7: a look back along the way come, just before setting the cargo down (7층 게시판 1번)
		if (Floor == 7)
		{
			// along the way actually come: the run may have reached the door by another way than the one laid out here
			// (round prints, round a lamp), and a look down the way planned was then no look back at all
			FStep Behind;
			Behind.Type = EStep::LookBehind;
			Behind.Target = FVector(BackSpot.X, BackSpot.Y, FloorZ + 100.0f);
			Steps.Add(Behind);
			Wait(0.4f);
		}
		Look(Place.X, Place.Y, FloorZ + 105.0f);
		Wait(0.8f);
		Press(EUnchangedInput::Place, 1.5f);
	};
	// one of the four stairs between the two floors, walked from one end to the other
	const auto TakeStairs = [&](int32 Which, bool bUp)
	{
		const UnchangedMaze::FInnerStair& Stair = UnchangedMaze::InnerStairs()[Which];
		const float X = (Stair.X0 + Stair.X1 + 1) * Cell * 0.5f;
		const int32 FromRow = bUp ? Stair.LowRow : Stair.HighRow;
		const int32 ToRow = bUp ? Stair.HighRow : Stair.LowRow;
		WalkTo(bUp ? UnchangedMaze::FirstFloor : UnchangedMaze::LastFloor, FIntPoint(Stair.X0, FromRow));
		Goto(X, (UnchangedMaze::CellYOf(FromRow) + 0.5f) * Cell);
		Goto(X, (UnchangedMaze::CellYOf(ToRow) + 0.5f) * Cell);
		Here = FIntPoint(Stair.X0, ToRow);
		OnFloor = bUp ? UnchangedMaze::LastFloor : UnchangedMaze::FirstFloor;
	};

	// the day's cargo from the counter
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	// What follows on these floors is left on: the run is given no leave from it, and keeps the rules it
	// meets as it walks (RunStep, EStep::Goto). -UnchangedAlleysQuiet puts the footsteps off.
	// -UnchangedAlleysFollower is for counting what a day throws at a walker: the notebook is left shut and the flowers
	// are put back before the last one goes; with -UnchangedAlleysBreak the run heeds neither the steps nor a green lamp
	const bool bFollower = FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysFollower"));
	if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysQuiet")))
	{
		Console(TEXT("Unchanged.MazeWalk 100000"));
	}

	if (bWalkUp)
	{
		// Up by the stairs, two floors to a stairwell as the lobby's notice says: the central one to floor 3, floor 3's
		// corridor to the east one and up to floor 5, floor 5's corridor back to the central one and up to floor 7
		FStep Open;
		Open.Type = EStep::OpenStairs;
		Steps.Add(Open);
		Goto(1300.0f, 250.0f);
		Goto(1700.0f, 250.0f);
		Goto(1700.0f, 445.0f);
		ClimbCentralFlight();
		ClimbCentralFlight();
		Goto(1700.0f, 445.0f);
		Goto(1600.0f, 0.0f);
		Goto(3245.0f, 0.0f);
		for (int32 i = 0; i < 2; ++i)
		{
			Goto(3245.0f, AUnchangedVilla::StairLane(true, true));
			Goto(4015.0f, AUnchangedVilla::StairLane(true, true));
			Goto(4015.0f, AUnchangedVilla::StairLane(true, false));
			Goto(3245.0f, AUnchangedVilla::StairLane(true, false));
		}
		Goto(3245.0f, 0.0f);
		Goto(1600.0f, 0.0f);
		Goto(1700.0f, 445.0f);
		ClimbCentralFlight();
		ClimbCentralFlight();
		Goto(1700.0f, 445.0f);
		Goto(1700.0f, 250.0f);
		// on floor 7's deck, through its stair door, where the other way of starting this run is set down
		FStep Arrived;
		Arrived.Type = EStep::CheckHeight;
		Arrived.Seconds = Floor7;
		Steps.Add(Arrived);
		Wait(1.0f);
	}
	else
	{
		Teleport(FVector(1700.0f, 250.0f, Floor7 + 92.0f));
		Wait(1.5f);
	}

	// The run keeps the floors' rules. Floor 7's board first, on the yard's north wall, as a walker who
	// wants the rules before the alleys would (the steps and the lamps do not wait for it)
	// Cell by cell, like every other walk on these floors. A straight line from the stair door grazes the corner the
	// nailed sheet hangs by: a run that had stopped there to read it walked into that wall and stayed
	// -UnchangedAlleysDiagonal walks that straight line again, to see what holds a walker there
	if (!FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysDiagonal")))
	{
		WalkTo(7, CellOf(1250.0f, 30.0f));
	}
	// -UnchangedAlleysNoBoard: the boards are walked up to and not photographed, to see that what follows on these floors
	// comes all the same
	const bool bNoBoard = FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysNoBoard"));
	Goto(1250.0f, 30.0f);
	Look(1250.0f, 98.0f, Floor7 + 140.0f);
	if (!bNoBoard)
	{
		Photo();
	}
	Here = CellOf(1250.0f, 30.0f);

	// up a stair, and floor 8's board on the wall facing its last step (one of the same board hangs at the top of each)
	bool bBoard8 = false;
	const auto Up = [&](int32 Which)
	{
		TakeStairs(Which, true);
		if (!bBoard8)
		{
			static const int32 BoardX[] = { 3, 3, 28, 27 };
			const UnchangedMaze::FInnerStair& Stair = UnchangedMaze::InnerStairs()[Which];
			const bool bNorth = Stair.HighRow < Stair.Row0;
			const float Y = (UnchangedMaze::CellYOf(Stair.HighRow) + 0.5f) * Cell + (bNorth ? 48.0f : -48.0f);
			Look((BoardX[Which] + 0.5f) * Cell, Y, Floor8 + 140.0f);
			if (!bNoBoard)
			{
				Photo();
			}
			bBoard8 = true;
		}
	};

	// the stairs are listed north-west, south-west, north-east, south-east. Every house of floor 7 is reached on floor 7
	if (Day == 11)
	{
		// prints at 703; 703 and 802 share a sender, so the floor-7 doors come first and 804 goes between
		Deliver(7, 3, Floor7, false);
		Deliver(7, 1, Floor7);
		Deliver(7, 3, Floor7);
		Deliver(7, 6, Floor7);
		Up(2);
		Deliver(8, 4, Floor8);
		Deliver(8, 2, Floor8);
		Deliver(8, 7, Floor8);
	}
	else
	{
		// prints at 708; 707/805 and 708/808 share senders; 805 and 809 ring
		Deliver(7, 8, Floor7, false);
		Deliver(7, 4, Floor7);
		Deliver(7, 7, Floor7);
		Deliver(7, 8, Floor7);
		Up(3);
		// A bell rings only when its door is come near, and a door that has rung waits for every door that has not.
		// 805 is come up to first and left (it rings), then 809 (it rings too: nothing is left that has not), 808, and
		// back to 805
		Deliver(8, 5, Floor8, false);
		// -UnchangedAlleysCorner: the steps are made to come 15 m after 805 is left, the newest prints then lying on the
		// ways to that door: the case in which the run walks up and down until steps have come again (RunStep, EStep::Goto)
		if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysCorner")))
		{
			WalkTo(8, FIntPoint(11, 27));
			Console(TEXT("Unchanged.MazeStepsNow"));
		}
		Deliver(8, 9, Floor8);
		Deliver(8, 8, Floor8);
		Deliver(8, 5, Floor8);
	}
	Wait(2.0f);

	if (bWalkDown)
	{
		// Down to the lobby: onto floor 7 by an inner stair that leads back to the yard, then the central stairs all the
		// way down. Going down has no count of storeys
		const FIntPoint StairDoor = CellOf(1700.0f, 250.0f);
		const TArrayView<const UnchangedMaze::FInnerStair> Inner = UnchangedMaze::InnerStairs();
		const auto Bottom = [&](int32 i) { return FIntPoint(Inner[i].X0, Inner[i].LowRow); };
		const auto Top = [&](int32 i) { return FIntPoint(Inner[i].X0, Inner[i].HighRow); };
		const auto Reach = [this](int32 Floor, FIntPoint From, FIntPoint To) { return From == To || AlleyPath(Floor, From, To).Num() > 0; };
		if (OnFloor == UnchangedMaze::LastFloor)
		{
			for (int32 i = 0; i < Inner.Num(); ++i)
			{
				if (Reach(UnchangedMaze::LastFloor, Here, Top(i)) && Reach(UnchangedMaze::FirstFloor, Bottom(i), StairDoor))
				{
					TakeStairs(i, false);
					break;
				}
			}
		}
		else if (!Reach(UnchangedMaze::FirstFloor, Here, StairDoor))
		{
			bool bFound = false;
			for (int32 Rise = 0; Rise < Inner.Num() && !bFound; ++Rise)
			{
				for (int32 Fall = 0; Fall < Inner.Num() && !bFound; ++Fall)
				{
					if (Rise != Fall && Reach(UnchangedMaze::FirstFloor, Here, Bottom(Rise)) && Reach(UnchangedMaze::LastFloor, Top(Rise), Top(Fall))
						&& Reach(UnchangedMaze::FirstFloor, Bottom(Fall), StairDoor))
					{
						TakeStairs(Rise, true);
						TakeStairs(Fall, false);
						bFound = true;
					}
				}
			}
		}
		WalkTo(UnchangedMaze::FirstFloor, StairDoor);
		FStep Open;
		Open.Type = EStep::OpenStairs;
		Steps.Add(Open);
		Goto(1700.0f, 250.0f);
		Goto(1700.0f, 445.0f);
		for (int32 i = 0; i < 6; ++i)
		{
			DescendCentralFlight();
		}
		Goto(1700.0f, 445.0f);
		Goto(1700.0f, 250.0f);
		Goto(1300.0f, 250.0f);
	}

	// the day's list: both floors in its heading, a sender on every line
	OpenTablet(AUnchangedPlayerController::ETabletPage::Tasks, 6.0f);
	CloseTablet(1.0f);

	if (bFollower)
	{
		// a count, not a showing: the notebook is left shut
		return;
	}

	// What was read on the two floors, and what was made of it. From floor 7 up the records are puzzles: the chalk letters
	// the board stands for, and 13조's letter read from its end, are written down as they were worked out
	Review(7, TEXT("어두울 때 뒤돌지 마."), TEXT("넷째 줄은 거짓말."), true, TEXT("화물을 두기 전에 뒤를 돌아보면 다친다."));
	if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysBreak")))
	{
		// the lamp was walked under while lit: the day has that to hold the sentences against
		Review(8, TEXT("초록 불이 켜진 채로 그 밑을 지나가면 다친다."), TEXT("같은 사람이 보낸 화물을 잇달아 두면 다친다."), false, TEXT("초록 불이 켜진 채로 그 밑을 지나가도 안전하다."));
	}
	else
	{
		Review(8, TEXT("초록 불을 보고 끈 뒤에 지나가면 안전하다."), TEXT("같은 사람이 보낸 화물을 잇달아 두면 다친다."), false);
	}
}

void UUnchangedAutoPlay::BuildFloor9Qa()
{
	// Not a route through the game: one of floor 9's two days (-UnchangedFloor9Day=13 or 14), kept by its manners. The
	// run needs -UnchangedLastDay=14 (Tools/Record-Clip.ps1 passes it for this mode)
	int32 Day = 13;
	FParse::Value(FCommandLine::Get(), TEXT("UnchangedFloor9Day="), Day);
	Day = FMath::Clamp(Day, 13, 14);

	// -UnchangedFloor9Walk (day 13 only): day 12 stands with its round walked and is left by the front door as every
	// day is; the morning after has to be day 13, with floor 9 on its list and the elevator running again
	if (Day == 13 && FParse::Param(FCommandLine::Get(), TEXT("UnchangedFloor9Walk")))
	{
		// the first day's instructions are read before anything is skipped
		Wait(5.0f);
		Console(TEXT("Unchanged.Day 12"));
		Wait(7.0f);
		Console(TEXT("Unchanged.FinishDay"));
		Wait(2.0f);
		FStep Done;
		Done.Type = EStep::Check;
		Done.Stage = EUnchangedStage::DayDone;
		Steps.Add(Done);
		OpenTablet(AUnchangedPlayerController::ETabletPage::Tasks, 3.0f);
		CloseTablet(0.6f);
		Goto(300.0f, -300.0f);
		Look(300.0f, -498.0f, 110.0f);
		Press(EUnchangedInput::Primary, 7.0f);
		FStep Morning;
		Morning.Type = EStep::CheckDay;
		Morning.Floor = 14;
		Steps.Add(Morning);
		OpenTablet(AUnchangedPlayerController::ETabletPage::Tasks, 4.0f);
		CloseTablet(0.6f);
	}
	else
	{
		Console(*FString::Printf(TEXT("Unchanged.Day %d"), Day));
		Wait(7.0f);
	}
	AddFloor9Day(Day);
}

void UUnchangedAutoPlay::AddFloor9Day(int32 Day)
{
	// each room's spot on the plan of floor 2, and the bot's way to it
	const auto SpotOf = [](int32 Room)
	{
		switch (Room)
		{
		case 1: return ESpot::NorthEnd;
		case 2: return ESpot::NorthTip;
		case 3: return ESpot::West;
		case 4: return ESpot::SouthTip;
		case 5: return ESpot::SouthEnd;
		case 6: return ESpot::EastNorthEnd;
		case 7: return ESpot::EastNorthTip;
		case 8: return ESpot::EastSouthTip;
		default: return ESpot::EastSouthEnd;
		}
	};
	// set down every box for the door at once, then one photo with the door and its number in it
	// -UnchangedFloor9Break: the first door's box is walked away from without its photo, to see what that costs
	const bool bBreak = FParse::Param(FCommandLine::Get(), TEXT("UnchangedFloor9Break"));
	const auto Deliver = [&](int32 Room, int32 Boxes, bool bPhoto = true)
	{
		FVector2D Door;
		float Yaw = 0.0f;
		if (!AUnchangedVilla::GetDoorSpot(Room, Door, Yaw))
		{
			return;
		}
		WalkTo(SpotOf(Room));
		Look(Door.X, Door.Y, Floor9 + 105.0f);
		Wait(0.5f);
		for (int32 i = 0; i < Boxes; ++i)
		{
			Press(EUnchangedInput::Place, 1.5f);
		}
		if (!bPhoto)
		{
			return;
		}
		// the door's middle: the number above and the box at its foot are both in the picture from there
		Look(Door.X, Door.Y, Floor9 + 105.0f);
		Wait(0.5f);
		Photo();
	};

	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	TakeElevator(9);

	// the board and the plan, as on any floor; then the list, which is the waybills
	WalkTo(ESpot::Board);
	Look(1000.0f, 98.0f, Floor9 + 160.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();
	Goto(1300.0f, 0.0f);
	Look(1300.0f, 98.0f, Floor9 + 160.0f);
	Photo();
	OpenTablet(AUnchangedPlayerController::ETabletPage::Tasks, 4.0f);
	CloseTablet(0.6f);
	PeekRecords(9);

	if (Day == 13)
	{
		// 908 asks for the office
		// -UnchangedFloor9Frames: before 902's photo, the viewfinder is held at five heights from where the box was set down
		// and again from close to the door, and each time the log says whether the photo would count (Unchanged.PhotoFramed)
		FVector2D Door;
		float DoorYaw = 0.0f;
		if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedFloor9Frames")) && AUnchangedVilla::GetDoorSpot(2, Door, DoorYaw))
		{
			Deliver(2, 1, false);
			const FVector2D Stand(630.0f, 1500.0f);
			FStep Camera;
			Camera.Type = EStep::Camera;
			for (const float Away : { 0.0f, 110.0f, 75.0f })
			{
				if (Away > 0.0f)
				{
					const FVector2D Near = Door + (Stand - Door).GetSafeNormal() * Away;
					Goto(Near.X, Near.Y);
				}
				Look(Door.X, Door.Y, Floor9 + 105.0f);
				Steps.Add(Camera);
				Wait(0.7f);
				for (const float Height : { 180.0f, 140.0f, 105.0f, 60.0f, 10.0f })
				{
					Look(Door.X, Door.Y, Floor9 + Height);
					Wait(0.5f);
					Console(*FString::Printf(TEXT("Unchanged.PhotoFramed %.0f"), Height));
				}
				Steps.Add(Camera);
				Wait(0.4f);
			}
			Goto(Stand.X, Stand.Y);
			Look(Door.X, Door.Y, Floor9 + 105.0f);
			Wait(0.5f);
			Photo();
		}
		else
		{
			Deliver(2, 1, !bBreak);
		}
		Deliver(3, 1);
		Deliver(4, 1);
		Deliver(6, 1);
	}
	else
	{
		// 907 asks for the office
		Deliver(1, 1);
		Deliver(3, 1);
		Deliver(4, 1);
		Deliver(5, 1);
		Deliver(9, 1);
	}

	if (Day == 14 && FParse::Param(FCommandLine::Get(), TEXT("UnchangedFloor9Ride")))
	{
		// in the car with its doors open long enough for the offer, then the door-open button it asks for
		WalkTo(ESpot::Cabin);
		Wait(3.0f);
		FStep Open;
		Open.Type = EStep::PressFloor;
		Open.Floor = 0;
		Steps.Add(Open);
		// the doors open on nobody, shut, and the car goes down by itself
		Wait(14.0f);
		Goto(320.0f, 0.0f);
		Goto(300.0f, -300.0f);
		Look(300.0f, -498.0f, 110.0f);
		Press(EUnchangedInput::Primary, 9.0f);
		return;
	}

	// down with the box the waybill says to leave at the office, and hand it in
	TakeElevator(1);
	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	OpenTablet(AUnchangedPlayerController::ETabletPage::Tasks, 4.0f);
	CloseTablet(1.0f);

	// the day's records and what was made of them, in the lobby as on every other day
	if (bBreak)
	{
		Review(9, TEXT("사진을 찍지 않고 상자 곁을 떠나면 다친다."), TEXT("송장을 확인하지 않고 두면 다친다."), true, TEXT("사진을 찍지 않고 상자 곁을 떠나도 안전하다."));
	}
	else
	{
		Review(9, TEXT("상자를 두고 나서 사진을 찍으면 안전하다."), TEXT("송장을 확인하지 않고 두면 다친다."), true, TEXT("송장을 먼저 확인하고 두면 다친다."));
	}
}

void UUnchangedAutoPlay::TurnLampTo(int32 LampDoor, int32 Side, int32 Door)
{
	// the lamp stands against the wall across from its door, to one side of it (UnchangedFloor10::LampFoot)
	const float Floor10 = AUnchangedVilla::DeckZ(10);
	UnchangedFloor10::FLampSpec Where;
	Where.Door = LampDoor;
	Where.Side = Side;
	const FVector2D Foot = UnchangedFloor10::LampFoot(Where);
	Goto(1400.0f, Foot.Y - Side * 40.0f);
	Look(Foot.X, Foot.Y, Floor10 + 110.0f);
	Wait(0.4f);
	FStep Turn;
	Turn.Type = EStep::TurnLamp;
	Turn.Floor = LampDoor;
	Turn.Target = FVector(Door, Side, 0.0f);
	Steps.Add(Turn);
	Wait(1.0f);
}

void UUnchangedAutoPlay::BuildFloor10Qa()
{
	// Not a route through the game: one of floor 10's two days (-UnchangedFloor10Day=15 or 16), kept by its rules. The
	// run needs -UnchangedLastDay=16
	int32 Day = 15;
	FParse::Value(FCommandLine::Get(), TEXT("UnchangedFloor10Day="), Day);
	Day = FMath::Clamp(Day, 15, 16);
	Console(*FString::Printf(TEXT("Unchanged.Day %d"), Day));
	Wait(7.0f);
	AddFloor10Day(Day, false);
}

void UUnchangedAutoPlay::AddFloor10Day(int32 Day, bool bClear)
{
	const bool bBreak = FParse::Param(FCommandLine::Get(), TEXT("UnchangedFloor10Break"));
	const float Floor10 = AUnchangedVilla::DeckZ(10);

	// stands in the corridor in front of door N and sets its box down (Press waits while the car is away)
	const auto Deliver = [&](int32 Door)
	{
		const FVector2D Spot = UnchangedFloor10::DoorSpot(Door);
		Goto(1400.0f, Spot.Y);
		Look(Spot.X, Spot.Y, Floor10 + 105.0f);
		Wait(0.6f);
		Press(EUnchangedInput::Place, 1.8f);
	};

	const auto DoorShot = [&](int32 Door, const TCHAR* Name)
	{
		// stills for checking the floor, not part of the day: the clear run walks past them
		if (bClear)
		{
			return;
		}
		const FVector2D At = UnchangedFloor10::DoorSpot(Door);
		Goto(UnchangedFloor10::IsWestDoor(Door) ? 1390.0f : 1410.0f, At.Y);
		Look(At.X, At.Y, Floor10 + 120.0f);
		Wait(1.2f);
		ShotStep(Name, 0, NAME_None, 0.5f);
		// and from behind (V once, then twice more back to first person)
		FStep View;
		View.Type = EStep::CycleView;
		Steps.Add(View);
		Wait(1.2f);
		ShotStep(FString(Name) + TEXT("_behind"), 0, NAME_None, 0.5f);
		Steps.Add(View);
		Wait(0.3f);
		Steps.Add(View);
		Wait(0.8f);
	};

	Goto(700.0f, 230.0f);
	Look(700.0f, 420.0f, 50.0f);
	Press(EUnchangedInput::Primary, 2.5f);
	OpenTablet(AUnchangedPlayerController::ETabletPage::Tasks, 3.0f);
	CloseTablet(0.6f);
	TakeElevator(10);
	Goto(1400.0f, -380.0f);
	Look(1400.0f, 1500.0f, Floor10 + 150.0f);
	Wait(1.0f);
	ShotStep(FString::Printf(TEXT("f10_%d_arrive"), Day), 0, NAME_None, 0.5f);

	// Optional visual check at roughly one metre: both the empty socket and
	// the same reel with its plug inserted, without changing their rule state.
	if (Day == 15 && FParse::Param(FCommandLine::Get(), TEXT("UnchangedShotReel")))
	{
		Goto(1400.0f, -200.0f);
		Look(1498.0f, -400.0f, Floor10 + 160.0f);
		Wait(1.0f);
		ShotStep(TEXT("f10_board_front"), 0, NAME_None, 0.5f);
		// the first pair as it is come up to from the elevator: where its cables go is seen from the walk there
		Goto(1380.0f, 560.0f);
		Look(1458.0f, 1000.0f, Floor10 + 40.0f);
		Wait(1.0f);
		ShotStep(TEXT("f10_approach_far"), 0, NAME_None, 0.5f);
		Goto(1370.0f, 800.0f);
		Look(1458.0f, 1000.0f, Floor10 + 20.0f);
		Wait(1.0f);
		ShotStep(TEXT("f10_approach_near"), 0, NAME_None, 0.5f);
		Goto(1350.0f, 950.0f);
		Look(1458.0f, 930.0f, Floor10 + 15.0f);
		Wait(1.0f);
		ShotStep(TEXT("f10_reel_unplugged"), 0, NAME_None, 0.5f);
		Goto(1350.0f, 1070.0f);
		Look(1458.0f, 1070.0f, Floor10 + 15.0f);
		Wait(1.0f);
		ShotStep(TEXT("f10_reel_plugged"), 0, NAME_None, 0.5f);
		Goto(1400.0f, -380.0f);
	}

	if (Day == 16 && FParse::Param(FCommandLine::Get(), TEXT("UnchangedShotReel")))
	{
		// Day 16's paired lamps are on the other wall. Check the socket still
		// faces the corridor and both cable states remain distinguishable.
		Goto(1412.0f, 870.0f);
		Look(1342.0f, 870.0f, Floor10 + 15.0f);
		Wait(1.0f);
		ShotStep(TEXT("f10_d17_reel_unplugged"), 0, NAME_None, 0.5f);
		Goto(1412.0f, 730.0f);
		Look(1342.0f, 730.0f, Floor10 + 15.0f);
		Wait(1.0f);
		ShotStep(TEXT("f10_d17_reel_plugged"), 0, NAME_None, 0.5f);
		Goto(1400.0f, -380.0f);
	}

	// the board, once, and its photo; the company's sheet beside it is photographed and not read
	Look(1498.0f, -400.0f, Floor10 + 160.0f);
	Wait(0.5f);
	Press(EUnchangedInput::Primary, 3.0f);
	Press(EUnchangedInput::Primary, 0.4f);
	Photo();
	Goto(1400.0f, -155.0f);
	Look(1498.0f, -155.0f, Floor10 + 160.0f);
	Wait(0.4f);
	Photo();

	// the break run: every one of the floor's rules broken on purpose, once each, the box always still in hand after
	// (day 15: board 4, 5, 6, 7, 10 and the sheet's 11; day 16: board 9 and the sheet's 12, 12, 13 and board 8). The
	// flowers are filled again halfway so that the day is walked to its end
	const auto Refill = [&]()
	{
		Console(TEXT("Unchanged.Flowers"));
		Wait(0.3f);
	};

	if (bBreak && Day == 15)
	{
		// board 10: the board read a second time
		Goto(1400.0f, -380.0f);
		Look(1498.0f, -400.0f, Floor10 + 160.0f);
		Wait(0.5f);
		Press(EUnchangedInput::Primary, 3.0f);
		Press(EUnchangedInput::Primary, 0.4f);
		// board 4: 1002's box set down while the car has gone with its doors shut, then again once it is back
		const FVector2D Two = UnchangedFloor10::DoorSpot(2);
		Goto(1400.0f, Two.Y);
		Look(Two.X, Two.Y, Floor10 + 105.0f);
		FStep Shut;
		Shut.Type = EStep::WaitCar;
		Shut.Floor = 1;
		Steps.Add(Shut);
		Wait(0.6f);
		Press(EUnchangedInput::Place, 1.8f);
		Steps[Steps.Num() - 2].Floor = 1;
	}

	if (Day == 15)
	{
		// 1002 and 1004 are under the ceiling's panels. 1007 and 1009 each from the lamp farther from the elevator
		Deliver(2);
		Deliver(4);
		if (bBreak)
		{
			// board 5: the dark door with no lamp on it
			Deliver(7);
			// board 6: 1007's lamp nearer the elevator, the one whose cable lies loose on the floor
			Goto(1400.0f, 1000.0f - 25.0f + 40.0f);
			Look(UnchangedFloor10::EastWall - 42.0f, 1000.0f - 25.0f, Floor10 + 110.0f);
			Wait(0.4f);
			Press(EUnchangedInput::Primary, 3.5f);
			Refill();
		}
		TurnLampTo(7, 1, 7);
		DoorShot(7, TEXT("f10_16_door7"));
		Deliver(7);
		if (bBreak)
		{
			// board 7: the light taken off the box set down in it, and put back
			TurnLampTo(7, 1, 0);
			TurnLampTo(7, 1, 7);
		}
		// the lamp nearer the elevator first, for a still of what it does, then back to the floor before anything goes down
		TurnLampTo(9, -1, 9);
		DoorShot(9, TEXT("f10_16_door9_twoshadows"));
		if (bBreak)
		{
			// the sheet's 11: set down in the light that puts a second shadow on the wall
			Deliver(9);
		}
		TurnLampTo(9, -1, 0);
		TurnLampTo(9, 1, 9);
		DoorShot(9, TEXT("f10_16_door9"));
		Deliver(9);
	}
	else
	{
		// 1001 and 1003 are under the panels. 1005 from its farther lamp, 1006 from its nearer one, 1008 from its farther
		// one; the box from 탐사 14조 stays in hand
		Deliver(1);
		Deliver(3);
		if (bBreak)
		{
			// the sheet's 13: 1005's box at 1007, the number written over it in pen
			Deliver(7);
		}
		TurnLampTo(5, -1, 5);
		DoorShot(5, TEXT("f10_17_door5_noshadow"));
		if (bBreak)
		{
			// board 9: set down where the worker has no shadow
			Deliver(5);
		}
		TurnLampTo(5, -1, 0);
		TurnLampTo(5, 1, 5);
		DoorShot(5, TEXT("f10_17_door5"));
		Deliver(5);
		TurnLampTo(6, -1, 6);
		Deliver(6);
		if (bBreak)
		{
			// the sheet's 12: both of 1008's lamps on its door; then the nearer one back to the floor
			TurnLampTo(8, -1, 8);
			TurnLampTo(8, 1, 8);
			Deliver(8);
			TurnLampTo(8, -1, 0);
			Refill();
		}
		TurnLampTo(8, 1, 8);
		Deliver(8);
		if (bBreak)
		{
			// the sheet's 14: the box from 탐사 14조 set down at the tenth door
			Deliver(10);
			// board 8: the farther lamp turned onto the tenth door and walked away from, then back to the floor
			TurnLampTo(8, 1, 10);
			Goto(1400.0f, 700.0f);
			Wait(1.0f);
			TurnLampTo(8, 1, 0);

			// the hint window on the floor, with every place it lists by now: the list, then two places to their answers
			const auto Hint = [this](int32 Action, const TCHAR* HintId = nullptr)
			{
				FStep Step;
				Step.Type = EStep::Hint;
				Step.Floor = Action;
				Step.DoorId = HintId ? FName(HintId) : FName();
				Steps.Add(Step);
				Wait(0.6f);
			};
			TapKey(TEXT("Escape"));
			Hint(0);
			Hint(1);
			ShotStep(TEXT("f10_hint_list"), 10, NAME_None, 1.0f);
			Hint(2, TEXT("H10_CAR"));
			ShotStep(TEXT("f10_hint_car_1"), 10, NAME_None, 1.0f);
			Hint(3);
			Hint(3);
			ShotStep(TEXT("f10_hint_car_3"), 10, NAME_None, 1.0f);
			Hint(4);
			Hint(2, TEXT("H10_NOSHADOW"));
			Hint(1);
			Hint(3);
			Hint(3);
			ShotStep(TEXT("f10_hint_noshadow_3"), 10, NAME_None, 1.0f);
			Hint(4);
			ShotStep(TEXT("f10_hint_list_after"), 10, NAME_None, 1.0f);
			Hint(4);
			TapKey(TEXT("M"));
			Wait(1.0f);
		}
	}

	// down to the lobby, as soon as the car is there with its doors open
	FStep Car;
	Car.Type = EStep::WaitCar;
	Steps.Add(Car);
	TakeElevator(1);

	// the break run: what was made of the day, written in the notebook in the lobby (and a guess the day says no to)
	if (bBreak && Day == 15)
	{
		Review(10, TEXT("어두운 문 앞에 작업등으로 비추지 않고 두면 다친다."), TEXT("같은 날 게시판을 두 번 읽으면 다친다."), false, TEXT("어두운 문을 작업등으로 비추지 않고 둬도 안전하다."));
	}
	else if (bBreak)
	{
		Review(10, TEXT("작업등 빛 속에 내 그림자가 없는 자리에 두면 다친다."), TEXT("한 문을 작업등 두 대로 비추고 두면 다친다."), false, TEXT("볼펜으로 고친 호수에 둬도 안전하다."));
	}

	if (Day == 15)
	{
		FStep Done;
		Done.Type = EStep::Check;
		Done.Stage = EUnchangedStage::DayDone;
		Steps.Add(Done);
		Goto(300.0f, -300.0f);
		Look(300.0f, -498.0f, 110.0f);
		Press(EUnchangedInput::Primary, 7.0f);
		FStep Morning;
		Morning.Type = EStep::CheckDay;
		Morning.Floor = 17;
		Steps.Add(Morning);
		return;
	}

	// the last day: the book under the office's board, then out of the front door with it and the box still in hand
	FStep All;
	All.Type = EStep::Check;
	All.Stage = EUnchangedStage::AllDelivered;
	Steps.Add(All);
	if (bClear)
	{
		// the clear run's own way out takes the book and the front door
		return;
	}
	Goto(300.0f, 380.0f);
	Look(300.0f, 462.0f, 5.0f);
	Wait(0.5f);
	Press(EUnchangedInput::Primary, 2.0f);
	Goto(300.0f, -300.0f);
	Look(300.0f, -498.0f, 110.0f);
	Press(EUnchangedInput::Primary, 6.0f);
	FStep Out;
	Out.Type = EStep::Check;
	Out.Stage = EUnchangedStage::Exited;
	Steps.Add(Out);
}

static FAutoConsoleCommandWithWorldAndArgs GUnchangedPhotoFramedCommand(
	TEXT("Unchanged.PhotoFramed"), TEXT("Unchanged.PhotoFramed [note]: logs whether floor 9's owed delivery photo would count as the view stands now"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const AUnchangedPlayerController* PC = World ? Cast<AUnchangedPlayerController>(World->GetFirstPlayerController()) : nullptr;
		const UUnchangedDeliverySubsystem* Delivery = World ? World->GetSubsystem<UUnchangedDeliverySubsystem>() : nullptr;
		if (!PC || !Delivery)
		{
			return;
		}
		const FName Owed = Delivery->GetFloor9PhotoOwed(UUnchangedDeliverySubsystem::GetPlayerId(PC));
		FVector Eye;
		FRotator View;
		PC->GetPlayerViewPoint(Eye, View);
		for (TActorIterator<AUnchangedDeliveryDoor> It(World); It; ++It)
		{
			if (It->DoorId == Owed)
			{
				UE_LOG(LogProjectUnchanged, Display, TEXT("PHOTO FRAMED %s aimed at %s: %s, eye %.0f cm from the door, pitch %.1f, fov %.0f, subject %s"),
					*Owed.ToString(), Args.Num() > 0 ? *Args[0] : TEXT("-"), It->IsDeliveryPhotoFramed(PC) ? TEXT("yes") : TEXT("no"),
					FVector::Dist2D(Eye, It->GetActorLocation()), View.Pitch, PC->PlayerCameraManager ? PC->PlayerCameraManager->GetFOVAngle() : 0.0f,
					PC->GetPhotoSubject() == *It ? TEXT("this door") : TEXT("not this door"));
				return;
			}
		}
		UE_LOG(LogProjectUnchanged, Display, TEXT("PHOTO FRAMED: no photo is owed"));
	}));

void UUnchangedAutoPlay::BuildReaderQa()
{
	const auto Read = [this](int32 Kind)
	{
		FStep Step;
		Step.Type = EStep::Read;
		Step.Floor = Kind;
		Steps.Add(Step);
		Wait(1.0f);
	};

	Wait(3.0f);
	const TCHAR* Names[] = { TEXT("note"), TEXT("notice"), TEXT("torn") };
	for (int32 Kind = 1; Kind <= 3; ++Kind)
	{
		Read(Kind);
		ShotStep(*FString::Printf(TEXT("reader_%d_%s"), Kind, Names[Kind - 1]), 1, NAME_None, 1.0f);
		Read(0);
	}

	// the same note on the tablet: the second day, when it hangs in the building, photographed and picked from the list
	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 2");
	Steps.Add(Day);
	Wait(7.0f);
	Read(4);
	OpenTablet(AUnchangedPlayerController::ETabletPage::Records, 1.0f);
	ShowTabletFloor(TEXT("F2"), 1.0f);
	ClickUi(TEXT(""), TEXT("EV-2-N1"), 0, 1.0f);
	ShotStep(TEXT("reader_4_tablet_note"), 1, NAME_None, 1.0f);
	CloseTablet(0.5f);
}

void UUnchangedAutoPlay::BuildSaveQa()
{
	// The level is opened twice, and each opening makes a bot of its own; which half this is, the bot's own save file
	// says (UnchangedBot.sav, never the player's). No file: a new run from the title, on to the second day, and out
	// through the menu's "타이틀로", which opens the level again. A file: the title offers the day, and it is picked up
	const auto Title = [this](int32 Action)
	{
		FStep Step;
		Step.Type = EStep::Title;
		Step.Floor = Action;
		Steps.Add(Step);
	};

	if (!UnchangedSave::Exists())
	{
		Wait(2.5f);
		ShotStep(TEXT("save_1_title_first"), 1, NAME_None, 1.0f);
		Title(1);
		// the first day's tablet opens by itself a second in
		Wait(2.5f);
		CloseTablet(1.0f);

		FStep Day;
		Day.Type = EStep::Console;
		Day.Sentence = TEXT("Unchanged.Day 2");
		Steps.Add(Day);
		Wait(7.0f);

		FStep Menu;
		Menu.Type = EStep::Key;
		Menu.Sentence = TEXT("Escape");
		Menu.Floor = 1;
		Steps.Add(Menu);
		Wait(0.15f);
		Menu.Floor = 0;
		Steps.Add(Menu);
		Wait(0.8f);
		ShotStep(TEXT("save_2_menu"), 1, NAME_None, 1.0f);

		// the level goes; whatever stood after this would never be reached
		Title(2);
		Wait(30.0f);
		return;
	}

	Wait(2.5f);
	ShotStep(TEXT("save_3_title_continue"), 1, NAME_None, 1.0f);
	// the same sheet hung straight, to set beside the tilted one
	FStep Straight;
	Straight.Type = EStep::Console;
	Straight.Sentence = TEXT("Unchanged.TitleTilt 0");
	Steps.Add(Straight);
	Wait(0.5f);
	ShotStep(TEXT("save_3b_title_straight"), 1, NAME_None, 1.0f);
	Straight.Sentence = TEXT("Unchanged.TitleTilt -0.7");
	Steps.Add(Straight);
	Wait(0.3f);
	Title(0);
	// the black-out of a morning, and the lobby after it
	Wait(6.5f);
	OpenTablet(AUnchangedPlayerController::ETabletPage::Records, 2.0f);
	ShotStep(TEXT("save_4_records_after"), 1, NAME_None, 1.0f);
	CloseTablet(1.0f);
	Title(9);
}

bool UUnchangedAutoPlay::TickFootsteps(float DeltaTime)
{
	static const bool bPlays = GetMode() == TEXT("clear") || GetMode() == TEXT("qaalleys");
	AUnchangedPlayerController* PC = GetPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!bPlays || !Pawn || !Delivery)
	{
		return false;
	}
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);
	const bool bSilent = Delivery->AreStepsSilent(PlayerId);
	// What a step into a stairwell and back puts right. Floor 3: grass underfoot. Floor 4: the lamps, when one is left.
	// Floor 6: the water, when it is well on its way to the red line. The route has its own visits to the stairwell
	// where they are known to be needed; this is for the time a floor's records take, which the route cannot know
	const FName FloorNow = Delivery->GetPlayerFloor(PlayerId);
	const FUnchangedFloorDefinition* FloorDef = FloorNow.IsNone() ? nullptr : Delivery->FindFloor(FloorNow);
	const int32 LampsLit = FloorNow.IsNone() ? -1 : Delivery->GetLampsLit(FloorNow);
	const bool bLampsLow = LampsLit >= 0 && LampsLit <= 1;
	bool bWaterHigh = false;
	if (FloorDef && FloorDef->WaterRiseSeconds > 0.0f && FloorDef->RuleIds.Contains(UnchangedRuleId::LeaveAtLine))
	{
		const float Low = Delivery->GetWaterLow(FloorNow);
		const float High = Delivery->GetWaterHigh(FloorNow);
		bWaterHigh = High > Low && (Delivery->GetWaterHeight(FloorNow) - Low) / (High - Low) > 0.62f;
	}
	const bool bGrass = Delivery->IsOnGrass(PlayerId) || bLampsLow || bWaterHigh;
	const FVector Here = Pawn->GetActorLocation();
	if (const FVector2D Moving(Pawn->GetVelocity()); Moving.Size() > 40.0f)
	{
		LastWalkDir = Moving.GetSafeNormal();
	}
	const auto WalkOn = [&](const FVector2D& To)
	{
		FStep Walk;
		Walk.Type = EStep::Goto;
		Walk.Target = FVector(To.X, To.Y, Here.Z);
		return RunStep(Walk, DeltaTime);
	};

	if (Footsteps == EFootsteps::None)
	{
		// a picture half taken is finished first
		if ((!bGrass && !bSilent) || (Steps.IsValidIndex(Index) && Steps[Index].Type == EStep::Shutter))
		{
			return false;
		}
		PutThingsAway();
		FootstepsWay.Reset();
		FootstepsWay.Add(FVector2D(Here));
		FootstepsView = PC->GetControlRotation();
		bFootstepsSilent = bSilent;
		if (bSilent)
		{
			// Three steps and more back, straight against the way it was walking when the sound went. The silence only
			// begins after a straight stretch, so that stretch is behind it
			FootstepsWay.Add(FVector2D(Here) - LastWalkDir * 260.0f);
		}
		else
		{
			// the H of the floor: out of a tip onto its wing, along the wing to the bar, along the bar to the stair lobby
			// north of its middle, and through the stair door onto the landing
			const bool bWest = Here.X < 1600.0f;
			const float WingX = bWest ? 100.0f : 3100.0f;
			// Along the bar it keeps to the side away from a door the plan does not have, as the route does: floor 4's
			// stands in the north wall, floor 6's in the south
			const int32 Number = PC->GetCurrentFloorNumber();
			const float BarY = Number == 4 ? -60.0f : Number == 6 ? 60.0f : 0.0f;
			if (Here.X <= 250.0f || Here.X >= 2950.0f || FMath::Abs(Here.Y) > 1300.0f)
			{
				if (FMath::Abs(Here.Y) > 1300.0f && Here.X > 250.0f && Here.X < 2950.0f)
				{
					FootstepsWay.Add(FVector2D(WingX, Here.Y >= 0.0f ? 1500.0f : -1500.0f));
				}
				FootstepsWay.Add(FVector2D(WingX, BarY));
			}
			else if (FMath::Abs(Here.Y) > 100.0f)
			{
				FootstepsWay.Add(FVector2D(Here.X, BarY));
			}
			if (BarY != 0.0f && FMath::Abs(Here.X - 1700.0f) > 350.0f)
			{
				FootstepsWay.Add(FVector2D(Here.X < 1700.0f ? 1400.0f : 2000.0f, BarY));
			}
			FootstepsWay.Add(FVector2D(1700.0f, 0.0f));
			FootstepsWay.Add(FVector2D(1700.0f, 330.0f));
			FootstepsWay.Add(FVector2D(1700.0f, 560.0f));
			for (TActorIterator<AUnchangedVilla> Villa(GetWorld()); Villa; ++Villa)
			{
				Villa->OpenStairDoors();
			}
		}
		FootstepsAt = 1;
		FootstepsTime = 0.0f;
		Footsteps = EFootsteps::Going;
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY footsteps: %s"), bSilent ? TEXT("gone, stepping back") : TEXT("grass, to the stairwell"));
		return true;
	}

	FootstepsTime += DeltaTime;
	if (FootstepsTime > 120.0f)
	{
		Finish(false, TEXT("could not put the sound of its own steps right"));
		return true;
	}
	if (Footsteps == EFootsteps::Going)
	{
		// The steps may come back before the last point of the way back is reached (or a wall may stand in front of
		// it): then there is nothing left to walk to
		if (bFootstepsSilent && !bSilent)
		{
			// the way back to where it left off is only as long as the part it walked
			FootstepsWay.SetNum(FMath::Max(FootstepsAt, 1));
			FootstepsAt = FootstepsWay.Num();
		}
		if (FootstepsAt < FootstepsWay.Num())
		{
			FootstepsAt += WalkOn(FootstepsWay[FootstepsAt]) ? 1 : 0;
			return true;
		}
		Footsteps = EFootsteps::Waiting;
		return true;
	}
	if (Footsteps == EFootsteps::Waiting)
	{
		if (!bGrass && !bSilent)
		{
			FootstepsAt = FootstepsWay.Num() - 2;
			Footsteps = EFootsteps::Returning;
		}
		return true;
	}
	if (FootstepsAt >= 0)
	{
		FootstepsAt -= WalkOn(FootstepsWay[FootstepsAt]) ? 1 : 0;
		return true;
	}
	// where it left off, looking the way it looked; a look that led up to a press is done again
	if (!TurnBackTo(FootstepsView, DeltaTime))
	{
		return true;
	}
	int32 Next = Index;
	while (Steps.IsValidIndex(Next) && IsWaitingStep(Steps[Next].Type))
	{
		++Next;
	}
	if (Steps.IsValidIndex(Next) && Steps[Next].Type == EStep::Press)
	{
		while (Index > 0 && (IsWaitingStep(Steps[Index - 1].Type) || Steps[Index - 1].Type == EStep::Look))
		{
			--Index;
		}
	}
	StepTime = 0.0f;
	Footsteps = EFootsteps::None;
	UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY footsteps: back where it left off"));
	return true;
}

bool UUnchangedAutoPlay::TurnBackTo(const FRotator& View, float DeltaTime)
{
	AUnchangedPlayerController* PC = GetPlayer();
	if (!PC)
	{
		return true;
	}
	const FRotator Now = PC->GetControlRotation();
	if ((View - Now).GetNormalized().Euler().GetAbsMax() < 1.5f)
	{
		return true;
	}
	PC->SetControlRotation(FMath::RInterpTo(Now, View, DeltaTime, 5.0f));
	return false;
}

void UUnchangedAutoPlay::PutThingsAway()
{
	AUnchangedPlayerController* PC = GetPlayer();
	if (!PC)
	{
		return;
	}
	if (PC->IsTabletOpen())
	{
		PC->SetTabletOpen(false);
	}
	if (PC->IsDocumentOpen())
	{
		PC->CloseDocument();
	}
	if (PC->IsCameraRaised())
	{
		PC->SetCameraRaised(false);
	}
	// a record it was in the middle of is looked at again when the walk comes back past it
	RecordPhase = ERecordPhase::None;
	RecordActor.Reset();
}

bool UUnchangedAutoPlay::TickRecords(float DeltaTime)
{
	// the runs that play a day through: the whole game, and the single days of floors 7 to 9
	static const bool bPlays = GetMode() == TEXT("clear") || GetMode() == TEXT("qaalleys") || GetMode() == TEXT("qafloor9");
	AUnchangedPlayerController* PC = GetPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!bPlays || !Pawn || !Delivery)
	{
		return false;
	}
	const FString PlayerId = UUnchangedDeliverySubsystem::GetPlayerId(PC);

	// what the record is in the tablet: a note's own number, or whatever a board has posted today
	const auto RecordOf = [Delivery](const AUnchangedInteractable* Actor) -> FName
	{
		if (const AUnchangedExplorerNote* Note = Cast<AUnchangedExplorerNote>(Actor))
		{
			return Note->IsA<AUnchangedLedger>() ? FName() : Note->EvidenceId;
		}
		if (const AUnchangedNoticeBoard* Board = Cast<AUnchangedNoticeBoard>(Actor))
		{
			return Delivery->ResolveBoard(Board->BoardId);
		}
		return FName();
	};

	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

	if (RecordPhase == ERecordPhase::None)
	{
		// Only on a walk between two places, in a corridor (a stairwell is no floor's, and nobody looks round on the
		// stairs), with both hands free of the tablet and the camera
		if (!Steps.IsValidIndex(Index) || Steps[Index].Type != EStep::Goto || Delivery->GetPlayerFloor(PlayerId).IsNone() || PC->GetCurrentFloorNumber() < 2
			|| PC->IsTabletOpen() || PC->IsMenuOpen() || PC->IsDocumentOpen() || PC->IsCameraRaised() || PC->IsDayFading()
			|| (Delivery->GetStage() != EUnchangedStage::Working && Delivery->GetStage() != EUnchangedStage::DayDone))
		{
			return false;
		}
		RecordScanIn -= DeltaTime;
		if (RecordScanIn > 0.0f)
		{
			return false;
		}
		RecordScanIn = 0.2f;
		// a run of one day passes floors it never worked: what hangs there was another day's to photograph
		static const bool bWholeGame = GetMode() == TEXT("clear");
		if (!bWholeGame && !Delivery->GetTodayFloorNumbers().Contains(PC->GetCurrentFloorNumber()))
		{
			return false;
		}
		// Not in the alleys of floors 7 and 8: there every walk is laid out round the prints and the lamps (RunStep,
		// EStep::Goto), and a turn aside for a sheet came back over the follower's prints (R78_NOT_BACK_OVER_PRINTS)
		if (UnchangedMaze::IsFloor(PC->GetCurrentFloorNumber()))
		{
			return false;
		}
		if (RecordsDay != Delivery->GetCurrentDay())
		{
			RecordsDay = Delivery->GetCurrentDay();
			RecordsReadToday = 0;
			RecordsTried.Reset();
		}

		AUnchangedInteractable* Best = nullptr;
		float BestDistance = RecordReach;
		for (TActorIterator<AUnchangedInteractable> It(GetWorld()); It; ++It)
		{
			AUnchangedInteractable* Actor = *It;
			if (RecordsTried.FindRef(Actor) >= 2 || !Actor->CanBePhotographed())
			{
				continue;
			}
			const FName Record = RecordOf(Actor);
			if (Record.IsNone() || Delivery->IsRecordCaptured(Record))
			{
				continue;
			}
			// -UnchangedAlleysNoBoard: no board is photographed, in passing either (the first run with the switch
			// photographed both of floor 7's this way, and showed nothing)
			static const bool bNoBoards = FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysNoBoard"));
			if (bNoBoards && Actor->IsA<AUnchangedNoticeBoard>())
			{
				continue;
			}
			// floor 10's board is read once a day (R10_BOARD_ONCE), by the day's own steps: never in passing
			if (const AUnchangedNoticeBoard* Board = Cast<AUnchangedNoticeBoard>(Actor); Board && Board->BoardId.ToString().StartsWith(TEXT("F10")))
			{
				continue;
			}
			const FVector Point = Actor->GetPhotoPoint();
			const float Distance = FVector::Dist(Point, ViewLocation);
			if (Distance >= BestDistance || FMath::Abs(Point.Z - ViewLocation.Z) > 220.0f)
			{
				continue;
			}
			// floors 7 and 8: what is nailed up is read and not photographed, so it has to be within arm's reach
			if (Delivery->IsNailed(Record) && Distance > 210.0f)
			{
				continue;
			}
			// A sheet on a wall is stopped for once the run is nearly in front of it. Seen edge-on from down the corridor
			// the sheet beside it is in the way of the lens a step later, and nobody reads a wall from there
			// (a piece lying on the floor is looked down on from anywhere)
			if (!Actor->IsA<AUnchangedTornPage>() && FVector::DotProduct(Actor->GetActorForwardVector(), (ViewLocation - Point).GetSafeNormal()) < RecordFacing)
			{
				continue;
			}
			// the same test the camera makes: nothing between the lens and the sheet
			FCollisionQueryParams Params(SCENE_QUERY_STAT(UnchangedBotRecord), false, Pawn);
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, Point, ECC_Visibility, Params) && Hit.GetActor() != Actor)
			{
				continue;
			}
			Best = Actor;
			BestDistance = Distance;
		}
		if (!Best)
		{
			return false;
		}
		RecordActor = Best;
		++RecordsTried.FindOrAdd(Best);
		RecordPhase = ERecordPhase::Turn;
		RecordTime = 0.0f;
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY record: %s, %.0f away"), *RecordOf(Best).ToString(), BestDistance);
		return true;
	}

	AUnchangedInteractable* Actor = RecordActor.Get();
	const auto Done = [this, PC]()
	{
		if (PC->IsDocumentOpen())
		{
			PC->CloseDocument();
		}
		if (PC->IsCameraRaised())
		{
			PC->SetCameraRaised(false);
		}
		RecordPhase = ERecordPhase::None;
		RecordActor.Reset();
		// the next one, if another hangs beside it, without a pause
		RecordScanIn = 0.0f;
		return true;
	};
	if (!Actor || !Actor->CanBePhotographed())
	{
		return Done();
	}
	RecordTime += DeltaTime;
	const FVector Point = Actor->GetPhotoPoint();
	if (RecordPhase == ERecordPhase::Aim || RecordPhase == ERecordPhase::Raise)
	{
		// the walk is still coming to a stop under the view: it stays on the sheet
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), (Point - ViewLocation).Rotation(), DeltaTime, 8.0f));
	}

	switch (RecordPhase)
	{
	case ERecordPhase::Turn:
	{
		const FRotator Wanted = (Point - ViewLocation).Rotation();
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Wanted, DeltaTime, 5.0f));
		if ((Wanted - PC->GetControlRotation()).GetNormalized().Euler().GetAbsMax() < 1.0f || RecordTime > 3.0f)
		{
			RecordPhase = ERecordPhase::Aim;
			RecordTime = 0.0f;
		}
		return true;
	}

	case ERecordPhase::Aim:
		// the walk has stopped and what is looked at has caught up with the view
		if (RecordTime < 0.35f)
		{
			return true;
		}
		// The first few of a day are read where they hang, when they are within arm's reach; the rest on the tablet.
		// A nailed one is always read here: the tablet will never have it
		bRecordNailed = Delivery->IsNailed(RecordOf(Actor));
		if ((bRecordNailed || RecordsReadToday < RecordsReadPerDay) && PC->GetFocused() == Actor)
		{
			const FUnchangedEvidence* Evidence = Delivery->FindEvidence(RecordOf(Actor));
			PC->OnPrimary();
			if (PC->IsDocumentOpen())
			{
				RecordsReadToday += bRecordNailed ? 0 : 1;
				RecordReadSeconds = FMath::Clamp(1.5f + (Evidence ? Evidence->RawText.Len() : 0) / 45.0f, 3.0f, 6.5f);
				RecordPhase = ERecordPhase::Read;
				RecordTime = 0.0f;
				return true;
			}
		}
		if (bRecordNailed)
		{
			// not near enough to read: left for the next time the walk comes past
			return Done();
		}
		PC->SetCameraRaised(true);
		RecordPhase = ERecordPhase::Raise;
		RecordTime = 0.0f;
		return true;

	case ERecordPhase::Read:
		if (RecordTime < RecordReadSeconds)
		{
			return true;
		}
		if (PC->IsDocumentOpen())
		{
			PC->CloseDocument();
			return true;
		}
		if (RecordTime < RecordReadSeconds + 0.4f)
		{
			return true;
		}
		if (bRecordNailed)
		{
			// read, and that is all that is done with it
			UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY record: %s is nailed up, read and left"), *RecordOf(Actor).ToString());
			RecordsTried.Add(Actor, 2);
			return Done();
		}
		PC->SetCameraRaised(true);
		RecordPhase = ERecordPhase::Raise;
		RecordTime = 0.0f;
		return true;

	case ERecordPhase::Raise:
		if (!PC->IsCameraRaised())
		{
			// something kept the camera down (a sheet still open, the day ending): leave it
			return Done();
		}
		if (RecordTime < 0.7f)
		{
			return true;
		}
		if (PC->GetPhotoSubject() == Actor)
		{
			PC->OnShutter();
			RecordPhase = ERecordPhase::Shoot;
			RecordTime = 0.0f;
			return true;
		}
		if (RecordTime > 1.6f)
		{
			UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY record: %s would not come into the frame"), *RecordOf(Actor).ToString());
			Done();
			// a few steps on before anything is looked for again: from there it may be seen
			RecordScanIn = 1.5f;
			return true;
		}
		return true;

	case ERecordPhase::Shoot:
		if (RecordTime < 0.9f)
		{
			return true;
		}
		return Done();

	default:
		return Done();
	}
}

bool UUnchangedAutoPlay::TickShelter(float DeltaTime)
{
	// the runs that play the game; the ones that only look at a floor stand where they were put
	static const bool bPlays = GetMode() == TEXT("clear") || GetMode() == TEXT("qashelter") || GetMode() == TEXT("qaalleys");
	AUnchangedPlayerController* PC = GetPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!bPlays || !Pawn || !Delivery)
	{
		return false;
	}
	// -UnchangedNoShelter: the run that shows what the swell costs whoever stays in its way
	static const bool bStands = FParse::Param(FCommandLine::Get(), TEXT("UnchangedNoShelter"));
	if (bStands)
	{
		return false;
	}
	// while it hides, the floor is the one it started hiding on
	const FName Floor = Shelter == EShelter::None ? Delivery->GetPlayerFloor(UUnchangedDeliverySubsystem::GetPlayerId(PC)) : ShelterFloor;
	const bool bComing = !Floor.IsNone() && (Delivery->GetSurgeGather(Floor) > 0.0f || Delivery->IsSurging(Floor));
	const FVector Here = Pawn->GetActorLocation();
	const auto WalkOn = [&](const FVector2D& To)
	{
		FStep Walk;
		Walk.Type = EStep::Goto;
		Walk.Target = FVector(To.X, To.Y, Here.Z);
		return RunStep(Walk, DeltaTime);
	};

	if (Shelter == EShelter::None)
	{
		// a picture half taken is finished first: the water gives five seconds
		if (!bComing || (Steps.IsValidIndex(Index) && Steps[Index].Type == EStep::Shutter))
		{
			return false;
		}
		PutThingsAway();
		ShelterWay.Reset();
		ShelterWay.Add(FVector2D(Here));
		ShelterView = PC->GetControlRotation();
		if (!AUnchangedVilla::IsOutOfSurge(FVector2D(Here)))
		{
			// the H of the floor: the bar along y 0, a wing at each end of it, and the dead ends running in from the wings' tips
			const bool bWest = Here.X < 1600.0f;
			const float WingX = bWest ? 100.0f : 3100.0f;
			const float End = Here.Y >= 0.0f ? 1500.0f : -1500.0f;
			if (Here.X > 250.0f && Here.X < 2950.0f)
			{
				// in the bar or a lobby off it: onto the bar's own line, then along it to the nearer wing
				if (FMath::Abs(Here.Y) > 60.0f)
				{
					ShelterWay.Add(FVector2D(Here.X, 0.0f));
				}
				ShelterWay.Add(FVector2D(WingX, 0.0f));
			}
			ShelterWay.Add(FVector2D(WingX, End));
			ShelterWay.Add(FVector2D(bWest ? 480.0f : 2720.0f, End));
		}
		++SwellsMet;
		ShelterAt = 1;
		ShelterTime = 0.0f;
		ShelterFloor = Floor;
		bShelterSawSwell = false;
		ShelterCalm = 0.0f;
		Shelter = EShelter::Going;
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY the water gathers: %s"), ShelterWay.Num() > 1 ? TEXT("to the dead end") : TEXT("staying where it is"));
		return true;
	}

	ShelterTime += DeltaTime;
	if (ShelterTime > 120.0f)
	{
		Finish(false, TEXT("could not get out of the water's way and back"));
		return true;
	}
	if (Shelter == EShelter::Going)
	{
		if (ShelterAt < ShelterWay.Num())
		{
			ShelterAt += WalkOn(ShelterWay[ShelterAt]) ? 1 : 0;
			return true;
		}
		Shelter = EShelter::Waiting;
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY shelter: waiting at %s"), *FVector2D(Here).ToString());
		return true;
	}
	bShelterSawSwell |= Delivery->IsSurging(Floor);
	ShelterCalm = bComing ? 0.0f : ShelterCalm + DeltaTime;
	if (Shelter == EShelter::Waiting)
	{
		// Not out of the dead end until the swell has been seen to come and the water has been still a moment after it.
		// A swell that never comes (the gathering stopped) is given up on after a while
		if (!bComing && ShelterCalm > 1.0f && (bShelterSawSwell || ShelterCalm > 8.0f))
		{
			// back the way it came
			UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY shelter: leaving, floor %s gather %.2f surging %d"), *Floor.ToString(), Floor.IsNone() ? -1.0f : Delivery->GetSurgeGather(Floor), Floor.IsNone() ? -1 : (Delivery->IsSurging(Floor) ? 1 : 0));
			ShelterAt = ShelterWay.Num() - 2;
			Shelter = EShelter::Returning;
		}
		return true;
	}

	// returning: another swell on the way back turns it round again
	if (bComing)
	{
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY shelter: turned round at %s"), *FVector2D(Here).ToString());
		ShelterAt = FMath::Clamp(ShelterAt + 1, 1, ShelterWay.Num());
		Shelter = EShelter::Going;
		return true;
	}
	if (ShelterAt >= 0)
	{
		ShelterAt -= WalkOn(ShelterWay[ShelterAt]) ? 1 : 0;
		return true;
	}
	// Where it left off, looking the way it looked. A look that led up to the step it was on is done again: the run
	// stands a hand's width from where it stood, and what it was about to press has to be in front of it
	if (!TurnBackTo(ShelterView, DeltaTime))
	{
		return true;
	}
	// (a wait for the door to be safe counts as a wait: otherwise the run comes back onto one, a hand's width from where
	// it had aimed at the stand, and sets the box down at the door instead)
	int32 Next = Index;
	while (Steps.IsValidIndex(Next) && IsWaitingStep(Steps[Next].Type))
	{
		++Next;
	}
	if (Steps.IsValidIndex(Next) && Steps[Next].Type == EStep::Press)
	{
		while (Index > 0 && (IsWaitingStep(Steps[Index - 1].Type) || Steps[Index - 1].Type == EStep::Look))
		{
			--Index;
			StepTime = 0.0f;
		}
	}
	// a wait goes on from where it was (started over, a long one would never end between two swells); anything else
	// gets its full time again
	if (Steps.IsValidIndex(Index) && Steps[Index].Type != EStep::Wait)
	{
		StepTime = 0.0f;
	}
	Shelter = EShelter::None;
	UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY the water has passed: back at step %d"), Index + 1);
	return true;
}

void UUnchangedAutoPlay::BuildShelterQa()
{
	// Not a route: the first day of floor 5, in the middle of its bar, which is as far from a dead end as the floor
	// gets. The run waits there for the water however long that takes (the floor's clock has been changed more than
	// once, and a run that waited a fixed time stopped meeting the swell). It has to reach a dead end from there, come
	// back, and still have every flower. -UnchangedNoShelter: it stands where it is and takes the swell, for seeing
	// what that costs
	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 7");
	Steps.Add(Day);
	Wait(7.0f);
	Teleport(FVector(100.0f, 700.0f, Floor5 + 92.0f));
	Wait(0.5f);
	Goto(100.0f, 0.0f);
	Goto(1600.0f, 0.0f);
	Look(300.0f, 0.0f, Floor5 + 30.0f);
	FStep Swell;
	Swell.Type = EStep::WaitSurge;
	Steps.Add(Swell);
	// what the screen says once the water is still again
	Wait(8.0f);
}

void UUnchangedAutoPlay::BuildStairsQa()
{
	// Not a route: the central stairs from the lobby to floor 3 and one floor back down, with a look from each landing.
	// At a door the way up and the way down are side by side; the stair turns round on the landing at the far end
	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 5");
	Steps.Add(Day);
	Wait(7.0f);
	FStep Open;
	Open.Type = EStep::OpenStairs;
	Steps.Add(Open);
	Goto(1300.0f, 250.0f);
	Goto(1700.0f, 250.0f);
	Goto(1700.0f, 445.0f);
	// the bottom of the well: the way up on one side, a closed wall where a way down would be
	Look(1700.0f, 900.0f, 110.0f);
	Wait(3.0f);
	for (int32 Storey = 0; Storey < 2; ++Storey)
	{
		const float Z = AUnchangedVilla::StoreyZ(Storey + 1);
		Goto(AUnchangedVilla::StairLane(false, true), 470.0f);
		Goto(AUnchangedVilla::StairLane(false, true), 1215.0f);
		Goto(1700.0f, 1215.0f);
		{ FStep Height; Height.Type = EStep::CheckHeight; Height.Seconds = Z + 170.0f; Steps.Add(Height); }
		// from the landing the stair turns round on: the flight just climbed and the one that goes on up
		Look(1700.0f, 800.0f, Z + 170.0f + 100.0f);
		Wait(2.5f);
		if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedStairShots"))) ShotStep(FString::Printf(TEXT("stairs_landing_%d"), Storey + 1), 1, NAME_None, 0.5f);
		Goto(AUnchangedVilla::StairLane(false, false), 1215.0f);
		Goto(AUnchangedVilla::StairLane(false, false), 470.0f);
		Goto(1700.0f, 470.0f);
		{ FStep Height; Height.Type = EStep::CheckHeight; Height.Seconds = Z + 340.0f; Steps.Add(Height); }
		// from the next floor's door: up and down, side by side
		Look(1700.0f, 900.0f, Z + 340.0f + 110.0f);
		Wait(3.5f);
		if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedStairShots"))) ShotStep(FString::Printf(TEXT("stairs_floor_%d"), Storey + 2), 1, NAME_None, 0.5f);
	}
	// and down one floor
	Goto(AUnchangedVilla::StairLane(false, false), 470.0f);
	Goto(AUnchangedVilla::StairLane(false, false), 1215.0f);
	Goto(AUnchangedVilla::StairLane(false, true), 1215.0f);
	Goto(AUnchangedVilla::StairLane(false, true), 470.0f);
	Goto(1700.0f, 470.0f);
	Look(1700.0f, 900.0f, AUnchangedVilla::StoreyZ(2) + 110.0f);
	Wait(2.0f);
	if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedStairEast")))
	{
		// The other well runs along X rather than Y. Check both heights there too.
		const float Base = AUnchangedVilla::StoreyZ(2);
		Teleport(FVector(3245.0f, 0.0f, Base + 92.0f));
		Wait(1.0f);
		Goto(3245.0f, AUnchangedVilla::StairLane(true, true));
		Goto(4015.0f, AUnchangedVilla::StairLane(true, true));
		{ FStep Height; Height.Type = EStep::CheckHeight; Height.Seconds = Base + 170.0f; Steps.Add(Height); }
		Look(3600.0f, 0.0f, Base + 270.0f);
		Wait(1.5f);
		if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedStairShots"))) ShotStep(TEXT("stairs_east_landing"), 1, NAME_None, 0.5f);
		Goto(4015.0f, AUnchangedVilla::StairLane(true, false));
		Goto(3245.0f, AUnchangedVilla::StairLane(true, false));
		{ FStep Height; Height.Type = EStep::CheckHeight; Height.Seconds = Base + 340.0f; Steps.Add(Height); }
	}
}

void UUnchangedAutoPlay::BuildSignQa()
{
	// Not a route: a look at each thing that hangs on a door. The exit signs were a metre beside the central stair doors
	// and, on the sunken floors, down in the doorway; floor 7's doors stood half behind corners
	// stands at one place on a floor's deck and looks at another, the heights given from the storey's own floor
	const auto See = [this](float Deck, float X, float Y, float Storey, float LookX, float LookY, float LookZ)
	{
		Teleport(FVector(X, Y, Deck + 92.0f));
		Wait(0.4f);
		Look(LookX, LookY, Storey + LookZ);
		Wait(2.6f);
	};

	Console(TEXT("Unchanged.Day 9"));
	Wait(7.0f);
	for (const int32 Floor : { 3, 5, 6 })
	{
		const float Storey = AUnchangedVilla::StoreyZ(Floor);
		const float Deck = AUnchangedVilla::DeckZ(Floor);
		// the central stair door from the stair lobby, then the east one from the corridor
		See(Deck, 1700.0f, 120.0f, Storey, 1700.0f, 400.0f, 190.0f);
		See(Deck, 2900.0f, 0.0f, Storey, 3200.0f, 0.0f, 190.0f);
	}

	Console(TEXT("Unchanged.Maze 7"));
	Wait(1.0f);
	See(Floor7, 1700.0f, 200.0f, Floor7, 1700.0f, 400.0f, 190.0f);
	// 703 from the long alley that runs up to it, 702 and 701 from the alley along the north wall
	See(Floor7, 350.0f, -50.0f, Floor7, 0.0f, -50.0f, 150.0f);
	See(Floor7, 450.0f, 1550.0f, Floor7, 800.0f, 1550.0f, 150.0f);
	See(Floor7, 50.0f, 1250.0f, Floor7, 50.0f, 1600.0f, 150.0f);
}

void UUnchangedAutoPlay::BuildMazeQa()
{
	// Not a route through the game: floors 7 and 8 as they stand, for a recording. In by the stair lobby of floor 7, along
	// what is left of the bar to 703, up the north-west stairs, and across floor 8 to the bridge. The footsteps come after
	// 35 m of walking, which is on floor 8; they are let come close, then looked back at

	Console(TEXT("Unchanged.Day 9"));
	Wait(4.0f);
	Console(TEXT("Unchanged.Maze 7"));
	Wait(1.0f);
	// so the footsteps start on the five straight metres in front of floor 8's bricked-up door
	Console(TEXT("Unchanged.MazeWalk 41"));

	// the yard: the heap, the taped elevators, floor 8's bridge overhead
	Look(1600.0f, -300.0f, Floor7 + 120.0f);
	Wait(2.0f);
	Goto(1650.0f, 250.0f);
	Goto(1650.0f, -50.0f);
	Look(1650.0f, -250.0f, Floor7 + 330.0f);
	Wait(2.0f);
	// the long way west, 703 at its end
	Goto(50.0f, -50.0f);
	Goto(50.0f, 450.0f);
	Goto(400.0f, 450.0f);
	// up the stairs between the two floors
	Goto(400.0f, 1050.0f);
	Goto(550.0f, 1050.0f);
	Goto(550.0f, 750.0f);
	Goto(850.0f, 750.0f);
	Goto(850.0f, 550.0f);
	Goto(1150.0f, 550.0f);
	Goto(1150.0f, 350.0f);
	Goto(1650.0f, 350.0f);

	// the footsteps have been coming since the last corner: stand until they are close, then look back along the alley
	FStep Close;
	Close.Type = EStep::WaitFollower;
	// turning takes half a second and the look a whole one, of the eight the steps take to arrive
	Close.Seconds = 5.3f;
	Steps.Add(Close);
	Look(1300.0f, 350.0f, Floor8);
	Wait(4.0f);

	// on to the middle: the bridge over the opening, floor 7's yard below
	Look(1650.0f, -250.0f, Floor8 + 150.0f);
	Wait(1.5f);
	Goto(1650.0f, -250.0f);
	Look(1420.0f, -250.0f, Floor7 + 20.0f);
	Wait(3.0f);
	Look(1650.0f, -1000.0f, Floor8 + 150.0f);
	Wait(2.0f);
}

void UUnchangedAutoPlay::BuildTabletQa()
{
	// The tablet as it looks now, for a recording and for checking it by hand's way in: the pages, then on the records page
	// a row chosen, a row dragged, two records set together by their buttons, and the two ways of laying them out.
	// Every press here is a real one sent through Slate. Floor 2's notes are used: they are the tutorial's
	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 2");
	Steps.Add(Day);
	// the card between two days has to be gone before the tablet will open
	Wait(7.0f);

	for (const TCHAR* Id : { TEXT("EV-2-N1"), TEXT("EV-2-N2"), TEXT("EV-2-N3") })
	{
		FStep Record;
		Record.Type = EStep::Capture;
		Record.DoorId = Id;
		Steps.Add(Record);
	}
	Wait(2.0f);

	using ETabletPage = AUnchangedPlayerController::ETabletPage;
	OpenTablet(ETabletPage::Tasks, 3.0f);
	ShowTabletPage(ETabletPage::Records, 0.3f);
	ShowTabletFloor(TEXT("F2"), 2.5f);

	ClickUi(TEXT("row"), TEXT("EV-2-N2"), 0, 2.0f);
	DragRecord(TEXT("EV-2-N3"), TEXT("EV-2-N1"), 2.5f);
	ClickUi(TEXT("together"), TEXT("EV-2-N1"), 0, 1.0f);
	ClickUi(TEXT("together"), TEXT("EV-2-N3"), 0, 4.0f);
	ClickUi(TEXT("mode"), nullptr, 1, 4.0f);
	ClickUi(TEXT("mode"), nullptr, 0, 2.5f);

	ShowTabletPage(ETabletPage::Notebook, 2.5f);
	ShowTabletPage(ETabletPage::Rulebook, 2.5f);
	ShowTabletPage(ETabletPage::Controls, 2.5f);
	CloseTablet(1.0f);
}

void UUnchangedAutoPlay::BuildSidesQa()
{
	// Not a route: the notebook only. One sentence a floor, each of a shape a single reading takes by the wrong side:
	// a thing still going on read as ended, a sentence that says to wait read as not having waited.
	// The log says what was read, and whether the two further questions changed it. Needs -UnchangedLastDay=12
	FStep Day;
	Day.Type = EStep::Console;
	Day.Sentence = TEXT("Unchanged.Day 11");
	Steps.Add(Day);
	Wait(7.0f);

	using ETabletPage = AUnchangedPlayerController::ETabletPage;
	OpenTablet(ETabletPage::Tasks, 1.5f);
	const struct { const TCHAR* Floor; const TCHAR* Sentence; } Lines[] =
	{
		{ TEXT("F3"), TEXT("문 안에서 종이 넘기는 소리가 날 때 두면 다친다.") },
		{ TEXT("F3"), TEXT("종이 소리가 그친 뒤에 두면 안전하다.") },
		{ TEXT("F4"), TEXT("등이 깜빡일 때는 멎을 때까지 들고 있어야 한다.") },
		{ TEXT("F5"), TEXT("문 아래에서 물결이 나올 때 두면 다친다.") },
		{ TEXT("F5"), TEXT("뜬 상자 건지지 마.") },
		{ TEXT("F6"), TEXT("비친 내 모습이 딴 데 가 있을 때 선반에 올리면 다친다.") },
		{ TEXT("F7"), TEXT("뒤에서 발소리가 따라오는데 그냥 걸으면 다친다.") },
		{ TEXT("F8"), TEXT("초록 불을 보고 끈 뒤에 지나가면 안전하다.") },
	};
	for (const auto& Line : Lines)
	{
		ShowTabletPage(ETabletPage::Records, 0.3f);
		ShowTabletFloor(Line.Floor, 0.5f);
		ShowTabletPage(ETabletPage::Notebook, 0.8f);
		Write(Line.Sentence);
		FStep How;
		How.Type = EStep::HowRead;
		How.Floor = 1;
		Steps.Add(How);
		Wait(3.0f);
	}
	CloseTablet(1.0f);
}

void UUnchangedAutoPlay::BuildQa(bool bWater)
{
	// not a route through the game: a walk to look at one floor's effects, for checking them on a recording
	Console(bWater ? TEXT("Unchanged.Day 7") : TEXT("Unchanged.Day 5"));
	// -UnchangedLampsReal: the lamps go at the game's own pace, one every half minute, for seeing how long the floor
	// really gives before the dark
	const bool bRealLamps = !bWater && FParse::Param(FCommandLine::Get(), TEXT("UnchangedLampsReal"));
	if (!bWater && !bRealLamps)
	{
		// a lamp every 3 s, so all ten are out half a minute after stepping onto the floor
		Console(TEXT("Unchanged.Lamps 3"));
	}
	Wait(1.5f);

	FStep Open;
	Open.Type = EStep::OpenStairs;
	Steps.Add(Open);
	Goto(1300.0f, 250.0f);
	Goto(1700.0f, 250.0f);
	Goto(1700.0f, 445.0f);
	for (int32 i = 0; i < 2; ++i)
	{
		Goto(AUnchangedVilla::StairLane(false, true), 470.0f);
		Goto(AUnchangedVilla::StairLane(false, true), 1215.0f);
		Goto(AUnchangedVilla::StairLane(false, false), 1215.0f);
		Goto(AUnchangedVilla::StairLane(false, false), 470.0f);
	}
	Goto(1700.0f, 445.0f);
	Goto(1600.0f, 0.0f);
	Goto(3245.0f, 0.0f);
	for (int32 i = 0; i < (bWater ? 2 : 1); ++i)
	{
		Goto(3245.0f, AUnchangedVilla::StairLane(true, true));
		Goto(4015.0f, AUnchangedVilla::StairLane(true, true));
		Goto(4015.0f, AUnchangedVilla::StairLane(true, false));
		Goto(3245.0f, AUnchangedVilla::StairLane(true, false));
	}
	Goto(3245.0f, 0.0f);
	Goto(3100.0f, 0.0f);

	if (bWater)
	{
		// the bar and the box adrift on it, a low sill, then a door that ripples through a whole cycle
		Look(1000.0f, 0.0f, Floor5 + 60.0f);
		Wait(2.0f);
		Goto(2350.0f, 0.0f);
		Look(2050.0f, -72.0f, Floor5 + 10.0f);
		Wait(3.0f);
		Goto(170.0f, 0.0f);
		Look(19.0f, 78.0f, Floor5 + 10.0f);
		Wait(6.0f);
		// from behind and from the front, to see what the water shows of whoever stands in it
		CycleView(4.0f);
		CycleView(4.0f);
		CycleView(0.5f);
		Goto(100.0f, 0.0f);
		Goto(100.0f, 1500.0f);
		Goto(560.0f, 1500.0f);
		Look(798.0f, 1500.0f, Floor5 + 10.0f);
		Wait(21.0f);
		Look(100.0f, 0.0f, Floor5 + 60.0f);
		Wait(4.0f);
		return;
	}

	// floor 4: watch the lamps go, stay into the dark, step out to the stairwell and come back to the shoes
	Goto(2600.0f, 0.0f);
	if (bRealLamps)
	{
		// Eight lamps, half a minute each, then the dark's eight seconds of grace and its first two blows ten seconds
		// apart: about four and a half minutes from stepping onto the floor. The run looks one way down the bar, then the other
		for (int32 i = 0; i < 9; ++i)
		{
			Look(i % 2 == 0 ? 1000.0f : 3100.0f, 0.0f, Floor4 + 120.0f);
			Wait(29.0f);
		}
	}
	else
	{
		Look(1000.0f, 0.0f, Floor4 + 120.0f);
		Wait(30.0f);
		Wait(14.0f);
	}
	Goto(3100.0f, 0.0f);
	Goto(3260.0f, 0.0f);
	Wait(1.5f);
	Goto(3100.0f, 0.0f);
	Goto(3100.0f, -1250.0f);
	Look(3100.0f, -1598.0f, Floor4 + 20.0f);
	Wait(5.0f);
}

void UUnchangedAutoPlay::BuildShots(const FString& Which)
{
	// stand at (X, Y) on a floor whose deck is at Deck, look at a point, and save what is seen
	const auto Shoot = [this](const TCHAR* Name, float Deck, float X, float Y, float LookX, float LookY, float LookZ, float Settle = 1.5f)
	{
		Teleport(FVector(X, Y, Deck + 92.0f));
		Wait(0.4f);
		Look(LookX, LookY, Deck + LookZ);
		Wait(Settle);
		ShotStep(Name, 0);
		Wait(0.6f);
	};

	if (Which == TEXT("shotswave"))
	{
		// floor 5's swell coming down the bar toward the camera, four moments of it, then the rings under 502
		const float Deck = Floor5;
		Console(TEXT("ShowFlag.HUD 0"));
		Console(TEXT("Unchanged.Day 7"));
		Wait(7.0f);
		Teleport(FVector(1700.0f, 0.0f, Deck + 92.0f));
		Wait(0.5f);
		Look(300.0f, 0.0f, Deck + 30.0f);
		// the first swell sets off 30 s after the floor is stepped onto
		Wait(29.3f);
		FStep Shot;
		Shot.Type = EStep::Shot;
		for (const TCHAR* Name : { TEXT("wave_1_far"), TEXT("wave_2_coming"), TEXT("wave_3_near"), TEXT("wave_4_passing") })
		{
			Shot.Sentence = Name;
			Steps.Add(Shot);
			Wait(0.75f);
		}
		Shoot(TEXT("wave_door_rings_502"), Deck, 560.0f, 1420.0f, 780.0f, 1500.0f, 6.0f, 3.0f);
		Shoot(TEXT("wave_door_rings_506"), Deck, 3020.0f, 1380.0f, 3100.0f, 1590.0f, 6.0f, 3.0f);
		// whoever stands in the water, as the water shows them: looking down in first person, then from behind and from the front
		Shoot(TEXT("wave_self_down"), Deck, 1500.0f, 0.0f, 1580.0f, 0.0f, 0.0f, 2.0f);
		Console(TEXT("Unchanged.MirrorDump mirror_fp_down"));
		// a side look along the water with the walker's own reflection in it: three strides off, from the wall
		Look(1700.0f, 0.0f, Deck - 40.0f);
		Wait(1.0f);
		for (const TCHAR* Name : { TEXT("wave_self_rear"), TEXT("wave_self_front") })
		{
			CycleView(2.5f);
			Shot.Sentence = Name;
			Steps.Add(Shot);
			Wait(0.6f);
		}
		CycleView(0.5f);
		// the rings a walker leaves: a few strides, then a look back at them
		Goto(1250.0f, 0.0f);
		Look(1400.0f, 0.0f, Deck);
		Wait(0.4f);
		ShotStep(TEXT("wave_wade_rings"), 0);
		Wait(0.6f);
		return;
	}
	if (Which == TEXT("shotsfix"))
	{
		// one still each: floor 3's board on its two days side by side in the tablet, the lobby's
		// stair notice, the taped lobby car, the stair railing, the shoe on the bar and the door that is a shoe short
		const auto Capture = [this](const TCHAR* Id)
		{
			FStep Step;
			Step.Type = EStep::Capture;
			Step.DoorId = Id;
			Steps.Add(Step);
		};
		Console(TEXT("Unchanged.Day 3"));
		Wait(7.0f);
		Capture(TEXT("EV-3-01"));
		Console(TEXT("Unchanged.Day 4"));
		Wait(7.0f);
		Capture(TEXT("EV-3-02"));
		Console(TEXT("Unchanged.Day 5"));
		Wait(7.0f);
		FStep Open;
		Open.Type = EStep::OpenStairs;
		Steps.Add(Open);

		Shoot(TEXT("fix_stair_notice"), 0.0f, 1180.0f, 120.0f, 1398.0f, 120.0f, 150.0f);
		Shoot(TEXT("fix_lobby_car_taped"), 0.0f, 420.0f, 0.0f, 100.0f, 0.0f, 110.0f);
		Shoot(TEXT("fix_stair_rail_from_door"), 680.0f, 1700.0f, 425.0f, 1560.0f, 900.0f, 100.0f);
		Shoot(TEXT("fix_stair_rail_walkway"), 680.0f, AUnchangedVilla::StairLane(false, false), 1200.0f, 1560.0f, 700.0f, 120.0f);
		Shoot(TEXT("fix_stray_shoe"), 1020.0f, 820.0f, 0.0f, 700.0f, -62.0f, 4.0f);
		Shoot(TEXT("fix_one_shoe_401"), 1020.0f, 100.0f, 1420.0f, 150.0f, 1580.0f, 20.0f);
		Shoot(TEXT("fix_two_shoes_403"), 1020.0f, 180.0f, 0.0f, 30.0f, -60.0f, 20.0f);

		FStep OpenTablet;
		OpenTablet.Type = EStep::OpenNotebook;
		Steps.Add(OpenTablet);
		Wait(0.5f);
		FStep Page;
		Page.Type = EStep::ShowPage;
		Page.Page = AUnchangedPlayerController::ETabletPage::Records;
		Steps.Add(Page);
		Wait(0.5f);
		FStep Floor;
		Floor.Type = EStep::ShowFloor;
		Floor.DoorId = TEXT("F3");
		Steps.Add(Floor);
		Wait(1.5f);
		ShotStep(TEXT("fix_records_floor3"), 1);
		Wait(1.0f);
		return;
	}
	if (Which == TEXT("shotscompare"))
	{
		// floor 4's board photographed on both of its days, then the records page: the two photos stand next to each other
		const auto Capture = [this](const TCHAR* Id)
		{
			FStep Step;
			Step.Type = EStep::Capture;
			Step.DoorId = Id;
			Steps.Add(Step);
		};
		Console(TEXT("Unchanged.Day 5"));
		Wait(7.0f);
		Capture(TEXT("EV-4-01"));
		Capture(TEXT("EV-4-N2"));
		Console(TEXT("Unchanged.Day 6"));
		Wait(7.0f);
		Capture(TEXT("EV-4-02"));
		FStep Open;
		Open.Type = EStep::OpenNotebook;
		Steps.Add(Open);
		Wait(0.5f);
		FStep Page;
		Page.Type = EStep::ShowPage;
		Page.Page = AUnchangedPlayerController::ETabletPage::Records;
		Steps.Add(Page);
		Wait(0.5f);
		FStep Floor;
		Floor.Type = EStep::ShowFloor;
		Floor.DoorId = TEXT("F4");
		Steps.Add(Floor);
		Wait(1.5f);
		ShotStep(TEXT("records_compare"), 1);
		Wait(1.0f);
		return;
	}
	if (Which == TEXT("shotscompare2"))
	{
		// floor 2's notes picked for comparing one by one: the first says a second is wanted, two go side by side, a
		// third goes under them, and taken off again the two are side by side once more
		const auto Capture = [this](const TCHAR* Id)
		{
			FStep Step;
			Step.Type = EStep::Capture;
			Step.DoorId = Id;
			Steps.Add(Step);
		};
		using ETabletPage = AUnchangedPlayerController::ETabletPage;
		Console(TEXT("Unchanged.Day 2"));
		Wait(7.0f);
		Capture(TEXT("EV-2-N1"));
		Capture(TEXT("EV-2-N2"));
		Capture(TEXT("EV-2-N3"));
		OpenTablet(ETabletPage::Records, 0.5f);
		ShowTabletFloor(TEXT("F2"), 1.5f);
		ShotStep(TEXT("compare_0_none"), 1);
		ClickUi(TEXT("together"), TEXT("EV-2-N1"), 0, 1.0f);
		ShotStep(TEXT("compare_1_first"), 1);
		ClickUi(TEXT("together"), TEXT("EV-2-N2"), 0, 1.5f);
		ShotStep(TEXT("compare_2_pair"), 1);
		ClickUi(TEXT("together"), TEXT("EV-2-N3"), 0, 1.5f);
		ShotStep(TEXT("compare_3_three"), 1);
		ClickUi(TEXT("together"), TEXT("EV-2-N3"), 0, 1.5f);
		ShotStep(TEXT("compare_4_pair_again"), 1);
		CloseTablet(0.6f);
		return;
	}
	if (Which == TEXT("shots4lamp"))
	{
		// floor 4's first lamp going out, seen from where the board is read: before, the moment, the blinks, after
		const float Deck = 1020.0f;
		Console(TEXT("Unchanged.Day 5"));
		Wait(4.0f);
		Teleport(FVector(1080.0f, -60.0f, Deck + 92.0f));
		Wait(0.4f);
		Look(1080.0f, 98.0f, Deck + 140.0f);
		Wait(2.0f);
		ShotStep(TEXT("f4lamp_0_before"), 0);
		Look(880.0f, 98.0f, Deck + 80.0f);
		Wait(1.0f);
		ShotStep(TEXT("f4lamp_0_guide"), 0);
		// read from a step back and to the side, the paper beside the board in the middle of the view
		Teleport(FVector(1040.0f, -70.0f, Deck + 92.0f));
		Wait(0.3f);
		Look(960.0f, 98.0f, Deck + 130.0f);
		Wait(1.0f);
		Wait(24.0f);
		ShotStep(TEXT("f4lamp_1_just_before"), 0);
		Wait(1.6f);
		ShotStep(TEXT("f4lamp_2_out"), 0);
		Wait(0.9f);
		ShotStep(TEXT("f4lamp_3_blink"), 0);
		Wait(5.0f);
		ShotStep(TEXT("f4lamp_4_after"), 0);
		Wait(0.6f);
		return;
	}
	if (Which == TEXT("shotsdoors"))
	{
		// every stair door opened, then the next day: the villa logs how many it shut
		FStep Open;
		Open.Type = EStep::OpenStairs;
		Steps.Add(Open);
		Wait(1.5f);
		Console(TEXT("Unchanged.Day 6"));
		Wait(7.0f);
		return;
	}
	if (Which == TEXT("shotscam"))
	{
		// the camera's picture: raised and idle, the instant after the shutter, and as the static dies away
		const auto ShotWithUi = [this](const TCHAR* Name, float After)
		{
			ShotStep(Name, 1);
			Wait(After);
		};
		FStep Raise;
		Raise.Type = EStep::Camera;
		FStep Shutter;
		Shutter.Type = EStep::Shutter;

		Wait(2.0f);
		Goto(1155.0f, -60.0f);
		Look(700.0f, 420.0f, 90.0f);
		Steps.Add(Raise);
		Wait(0.05f);
		ShotWithUi(TEXT("cam_raising"), 1.5f);
		ShotWithUi(TEXT("cam_idle"), 0.5f);
		Steps.Add(Shutter);
		Wait(0.05f);
		ShotWithUi(TEXT("cam_shutter"), 0.2f);
		ShotWithUi(TEXT("cam_fading"), 1.0f);
		return;
	}

	Console(TEXT("ShowFlag.HUD 0"));
	if (Which == TEXT("shotswade"))
	{
		// floor 5's bar, waded down and looked back along: the rings each stride left are still spreading
		const float Deck = Floor5;
		Console(TEXT("Unchanged.Day 8"));
		// the day's black-out puts the player back in the lobby when it ends: let it pass first
		Wait(7.0f);
		Teleport(FVector(2300.0f, 0.0f, Deck + 92.0f));
		Wait(1.0f);
		Goto(1500.0f, 0.0f);
		// down at the water a few steps back along the way just waded
		Look(1640.0f, 0.0f, Deck + 10.0f);
		ShotStep(TEXT("f5_wade_just_stopped"), 0);
		Wait(3.5f);
		ShotStep(TEXT("f5_wade_settling"), 0);
		Wait(3.0f);
		ShotStep(TEXT("f5_wade_still"), 0);
		Wait(0.6f);
		return;
	}
	if (Which == TEXT("shots3"))
	{
		const float Deck = 680.0f;
		Console(TEXT("Unchanged.Day 4"));
		Wait(4.0f);
		Shoot(TEXT("f3_note"), Deck, 150.0f, -500.0f, 2.0f, -500.0f, 150.0f);
		Shoot(TEXT("f3_corridor"), Deck, 1600.0f, -200.0f, 300.0f, 0.0f, 120.0f);
	}
	else if (Which == TEXT("shots4"))
	{
		const float Deck = 1020.0f;
		Console(TEXT("Unchanged.Day 5"));
		Wait(4.0f);
		Shoot(TEXT("f4_board"), Deck, 1080.0f, -60.0f, 1080.0f, 98.0f, 140.0f);
		Shoot(TEXT("f4_bar"), Deck, 1500.0f, 0.0f, 100.0f, 0.0f, 150.0f);
		Shoot(TEXT("f4_door_lamp"), Deck, 100.0f, -1250.0f, 100.0f, -1598.0f, 170.0f);
		Shoot(TEXT("f4_blank_plate"), Deck, 3100.0f, 1300.0f, 3100.0f, 1598.0f, 150.0f);
		Shoot(TEXT("f4_west_wing"), Deck, 100.0f, 300.0f, 100.0f, -1500.0f, 150.0f, 8.0f);
	}
	else if (Which == TEXT("shots5"))
	{
		const float Deck = Floor5;
		Console(TEXT("Unchanged.Day 8"));
		Wait(4.0f);
		// the two photos of floor 5's puzzle first, while the box found on 504's sill is still there
		Shoot(TEXT("f5_sill_marked"), Deck, 660.0f, -1562.0f, 777.0f, -1578.0f, 22.0f);
		// 506 at the north end of the east wing: its own low stand east of the door, the copied one west of it
		Shoot(TEXT("f5_sill_unmarked"), Deck, 3040.0f, 1450.0f, 3022.0f, 1577.0f, 40.0f);
		Shoot(TEXT("f5_two_sills"), Deck, 3100.0f, 1380.0f, 3100.0f, 1598.0f, 45.0f);
		// what the screen offers when 506's stand, its door and the copied stand are aimed at, with the prompt in the picture
		const auto Aim = [this, Deck](const TCHAR* Name, float LookX, float LookY, float LookZ)
		{
			Look(LookX, LookY, Deck + LookZ);
			Wait(1.0f);
			ShotStep(Name, 5);
			Wait(0.5f);
		};
		Aim(TEXT("f5_aim_stand"), 3178.0f, 1577.0f, 18.0f);
		Aim(TEXT("f5_aim_door"), 3100.0f, 1598.0f, 110.0f);
		Aim(TEXT("f5_aim_copy"), 3022.0f, 1577.0f, 40.0f);
		Shoot(TEXT("f5_note9"), Deck, 740.0f, -50.0f, 740.0f, 98.0f, 140.0f);
		Shoot(TEXT("f5_board"), Deck, 1000.0f, -70.0f, 1000.0f, 98.0f, 120.0f);
		Shoot(TEXT("f5_board_mirror"), Deck, 1000.0f, -70.0f, 1000.0f, 50.0f, 10.0f, 3.0f);
		Shoot(TEXT("f5_bar"), Deck, 1500.0f, 0.0f, 100.0f, 0.0f, 110.0f);
		Shoot(TEXT("f5_paper"), Deck, 1000.0f, -40.0f, 880.0f, -40.0f, 8.0f);
		Shoot(TEXT("f5_plate_507"), Deck, 2560.0f, 1500.0f, 2402.0f, 1500.0f, 100.0f);
		Shoot(TEXT("f5_stair_notice"), Deck + 36.0f, 1720.0f, 570.0f, AUnchangedVilla::StairLane(false, false) + AUnchangedVilla::StairFlightWidth * 0.5f, 570.0f, 140.0f);
		for (const TCHAR* Record : { TEXT("EV-5-N8"), TEXT("EV-5-N1"), TEXT("EV-5-01") })
		{
			ShotStep(FString(TEXT("doc_")) + Record, 0, Record);
			Wait(1.0f);
		}
	}
	else
	{
		const float Deck = Floor6;
		Console(TEXT("Unchanged.Day 10"));
		Wait(4.0f);
		Shoot(TEXT("f6_boards"), Deck, 890.0f, -80.0f, 890.0f, 98.0f, 140.0f);
		Shoot(TEXT("f6_boards_water"), Deck, 890.0f, -80.0f, 890.0f, 60.0f, 20.0f, 3.0f);
		Shoot(TEXT("f6_bar"), Deck, 1500.0f, 0.0f, 100.0f, 0.0f, 110.0f);
		Shoot(TEXT("f6_shelf"), Deck, 180.0f, 0.0f, 2.0f, 0.0f, 100.0f);
		Shoot(TEXT("f6_two_shelves_608"), Deck, 2560.0f, -1500.0f, 2402.0f, -1500.0f, 80.0f);
		Shoot(TEXT("f6_copy_door"), Deck, 2700.0f, 60.0f, 2700.0f, -98.0f, 130.0f);
		Shoot(TEXT("f6_fake_exit"), Deck, 1700.0f, 250.0f, 1404.0f, 250.0f, 100.0f);
		Shoot(TEXT("f6_reflection_home"), Deck, 2000.0f, 0.0f, 2150.0f, 0.0f, 0.0f, 4.0f);
		Shoot(TEXT("f6_reflection_away"), Deck, 2000.0f, 0.0f, 2150.0f, 0.0f, 0.0f, 22.0f);
		Shoot(TEXT("f6_water_risen"), Deck, 1500.0f, 0.0f, 3000.0f, 0.0f, 80.0f, 20.0f);
	}
	Wait(1.0f);
}

void UUnchangedAutoPlay::BeginPlay()
{
	Super::BeginPlay();

	if (AUnchangedPlayerController* PC = GetPlayer())
	{
		// the view key prints debug text that has no place in a recording
		PC->ConsoleCommand(TEXT("DisableAllScreenMessages"));
	}

	// a faster run for a local check: steps and their timeout are counted in game time, so they speed up with it
	if (float Asked = 1.0f; FParse::Value(FCommandLine::Get(), TEXT("UnchangedSpeed="), Asked) && Asked > 1.0f)
	{
		Speed = FMath::Min(Asked, 4.0f);
		UGameplayStatics::SetGlobalTimeDilation(this, Speed);
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY runs at %.1fx"), Speed);
	}

	const FString Mode = GetMode();
	if (Mode == TEXT("fail"))
	{
		BuildFail();
	}
	else if (Mode == TEXT("notebook"))
	{
		BuildNotebook();
	}
	else if (Mode == TEXT("model"))
	{
		BuildModel();
	}
	else if (Mode == TEXT("map"))
	{
		BuildMap();
	}
	else if (Mode == TEXT("pages"))
	{
		BuildPages();
	}
	else if (Mode == TEXT("keys"))
	{
		BuildKeys();
	}
	else if (Mode == TEXT("bench"))
	{
		// stand still while Tools/llm_eval/run_with_game_frames.ps1 loads the LLM; steps are capped by StepTimeoutSeconds
		for (int32 i = 0; i < 6; ++i)
		{
			Wait(30.0f);
		}
	}
	else if (Mode == TEXT("tour"))
	{
		BuildTour();
	}
	else if (Mode == TEXT("tourpages"))
	{
		BuildTourPages();
	}
	else if (Mode == TEXT("tourfloor4"))
	{
		BuildTourFloor4();
	}
	else if (Mode.StartsWith(TEXT("shots")))
	{
		BuildShots(Mode);
	}
	else if (Mode == TEXT("qamirror") || Mode == TEXT("qamirror6") || Mode == TEXT("qawave"))
	{
		BuildMirrorQa(Mode == TEXT("qamirror6"), Mode == TEXT("qawave"));
	}
	else if (Mode == TEXT("qafloor1"))
	{
		BuildFloor1LookQa();
	}
	else if (Mode == TEXT("qafloors49"))
	{
		BuildFloors4To9LookQa();
	}
	else if (Mode == TEXT("qaexits"))
	{
		BuildExitSignsQa();
	}
	else if (Mode == TEXT("qabuilt"))
	{
		BuildBuiltLookQa();
	}
	else if (Mode == TEXT("qadoors"))
	{
		BuildStairDoorQa();
	}
	else if (Mode == TEXT("qadust"))
	{
		BuildDustQa();
	}
	else if (Mode == TEXT("qafloor2"))
	{
		BuildFloor2LookQa();
	}
	else if (Mode == TEXT("qafloor3"))
	{
		BuildFloor3LookQa();
	}
	else if (Mode == TEXT("qaflower"))
	{
		BuildFlowerQa();
	}
	else if (Mode == TEXT("shorts13"))
	{
		BuildShorts13();
	}
	else if (Mode == TEXT("qahints"))
	{
		BuildHintQa();
	}
	else if (Mode == TEXT("qasettings"))
	{
		BuildSettingsQa();
	}
	else if (Mode == TEXT("qamaze"))
	{
		BuildMazeQa();
	}
	else if (Mode == TEXT("qasigns"))
	{
		BuildSignQa();
	}
	else if (Mode == TEXT("qastairs"))
	{
		BuildStairsQa();
	}
	else if (Mode == TEXT("qashelter"))
	{
		BuildShelterQa();
	}
	else if (Mode == TEXT("qawing"))
	{
		// The swell seen from a wing, looking back at the corner it has to come round: it runs along the bar, turns into
		// the wing and comes up it, and does not arrive through the wall. The run stands and is caught, like anyone
		FStep Day;
		Day.Type = EStep::Console;
		Day.Sentence = TEXT("Unchanged.Day 7");
		Steps.Add(Day);
		Wait(7.0f);
		Teleport(FVector(100.0f, 1150.0f, Floor5 + 92.0f));
		Wait(0.5f);
		Look(100.0f, 0.0f, Floor5 + 50.0f);
		Wait(38.0f);
		Wait(16.0f);
	}
	else if (Mode == TEXT("qaalleys"))
	{
		BuildAlleysQa();
	}
	else if (Mode == TEXT("qafloor9"))
	{
		BuildFloor9Qa();
	}
	else if (Mode == TEXT("qafloor10"))
	{
		BuildFloor10Qa();
	}
	else if (Mode == TEXT("qasave"))
	{
		BuildSaveQa();
	}
	else if (Mode == TEXT("qareader"))
	{
		BuildReaderQa();
	}
	else if (Mode == TEXT("qaending"))
	{
		BuildEndingQa();
	}
	else if (Mode == TEXT("qatablet"))
	{
		BuildTabletQa();
	}
	else if (Mode == TEXT("qasides"))
	{
		BuildSidesQa();
	}
	else if (Mode == TEXT("qawater") || Mode == TEXT("qalamps"))
	{
		BuildQa(Mode == TEXT("qawater"));
	}
	else if (Mode == TEXT("clear"))
	{
		BuildClear();
	}
	else
	{
		Finish(false, FString::Printf(TEXT("no run is called '%s'"), *Mode));
		return;
	}

	// the recording window loses focus to nothing, but a stray click must not mute the game
	FApp::SetUnfocusedVolumeMultiplier(1.0f);

	if (FParse::Param(FCommandLine::Get(), TEXT("UnchangedRecord")))
	{
		bRecording = true;
		UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 600.0f);
		// Tools/Record-Clip.ps1 lines the video up against this
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY RECORD START %lld"), FDateTime::UtcNow().ToUnixTimestamp() * 1000 + FDateTime::UtcNow().GetMillisecond());
	}

	// a run that could not be laid out has already said why
	if (bDone)
	{
		return;
	}

	UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY start, %d steps"), Steps.Num());
}

void UUnchangedAutoPlay::LogViewLine(const TCHAR* What, const FVector& ViewLocation, const FRotator& ViewRotation) const
{
	// what the view's line meets when a press or a shutter finds nothing: where the run stands, where it looks, and the
	// first thing the line hits within the reach of a hand
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(UnchangedAutoPlayViewLine), false, PC ? PC->GetPawn() : nullptr);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * 400.0f, ECC_Visibility, Params);
	UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY %s finds nothing yet (step %d): view %s looking %s, line meets %s / %s at %.0f cm"),
		What, Index, *ViewLocation.ToCompactString(), *ViewRotation.ToCompactString(),
		bHit && Hit.GetActor() ? *Hit.GetActor()->GetName() : TEXT("nothing"),
		bHit && Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("-"), bHit ? Hit.Distance : 0.0f);
}

bool UUnchangedAutoPlay::RunStep(const FStep& Step, float DeltaTime)
{
	AUnchangedPlayerController* PC = GetPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	SUnchangedHud* Hud = PC ? PC->GetHud() : nullptr;
	if (!Pawn || !Delivery || !Hud)
	{
		return false;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

	// Floors 7 and 8: steps that come while the run stands waiting are looked back at as they are on a walk (EStep::Goto
	// has its own, with the dark cells). Otherwise a day's last wait is where the one set of steps nobody answered catches up
	if (Step.Type == EStep::Wait && (GetMode() == TEXT("qaalleys") || GetMode() == TEXT("clear")) && UnchangedMaze::IsFloor(PC->GetCurrentFloorNumber())
		&& !FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysBreak")) && WalkedBack.Num() >= 3)
	{
		for (TActorIterator<AUnchangedVilla> It(GetWorld()); It; ++It)
		{
			if (It->GetMazeFollowTime() >= 0.0f && !It->IsMazeDarkAt(Pawn->GetActorLocation(), PC->GetCurrentFloorNumber()))
			{
				const FVector Back = WalkedBack[FMath::Max(0, WalkedBack.Num() - 6)];
				PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), (FVector(Back.X, Back.Y, ViewLocation.Z) - ViewLocation).Rotation(), DeltaTime, 9.0f));
				return false;
			}
		}
	}

	switch (Step.Type)
	{
	case EStep::Goto:
	{
		const FVector Here = Pawn->GetActorLocation();
		// Closed landings are called through the same visible button as a player uses.
		for (TActorIterator<AUnchangedElevatorCabin> It(GetWorld()); It; ++It)
		{
			if (!It->IsInside(FVector(Step.Target.X, Step.Target.Y, Here.Z)) || It->IsInside(Here) || It->AreDoorsOpen() || It->IsSealed()) continue;
			if (FVector::Dist2D(Here, It->GetActorLocation()) > 320.0f) continue;
			const auto* Call = It->GetHallCallButton(It->GetFloorNumber() == 1);
			if (!Call) continue;
			const FRotator Wanted = (Call->GetFaceLocation() - ViewLocation).Rotation();
			PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Wanted, DeltaTime, 7.0f));
			if ((Wanted - PC->GetControlRotation()).GetNormalized().Euler().GetAbsMax() < 1.0f) PC->OnPrimary();
			return false;
		}
		const FVector ToTarget = FVector(Step.Target.X, Step.Target.Y, Here.Z) - Here;
		if (ToTarget.Size2D() < 25.0f)
		{
			GreenWaited = 0.0f;
			return true;
		}
		// Floors 7 and 8, the runs that play them (their own, and the whole game's days 11 and 12): what follows is on, and the
		// run keeps the rules it meets
		static const bool bAlleys = GetMode() == TEXT("qaalleys") || GetMode() == TEXT("clear");
		static const bool bHeedless = FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysBreak"));
		static const bool bCounting = FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysFollower"));
		const int32 AlleyFloor = PC->GetCurrentFloorNumber();
		const bool bInAlleys = bAlleys && UnchangedMaze::IsFloor(AlleyFloor);
		const auto CellAt = [](const FVector& P) { return FIntPoint(FMath::FloorToInt32(P.X / 100.0f), UnchangedMaze::RowOf(FMath::FloorToInt32(P.Y / 100.0f))); };
		// the cells the walk in hand goes through, in order: every alley walk on this floor from the present one on
		const auto Planned = [this, AlleyFloor, &Here, &CellAt]()
		{
			TArray<FIntPoint> Cells;
			FIntPoint At = CellAt(Here);
			for (int32 i = Index; Steps.IsValidIndex(i) && Steps[i].Type == EStep::Goto && Steps[i].Floor == AlleyFloor; ++i)
			{
				const TArray<FIntPoint> Leg = AlleyPath(AlleyFloor, At, CellAt(Steps[i].Target));
				for (int32 c = 1; c < Leg.Num(); ++c)
				{
					Cells.Add(Leg[c]);
				}
				At = CellAt(Steps[i].Target);
			}
			return Cells;
		};
		// What a way has to keep off just now: the cells with fresh prints, and a blinking green lamp's cell and the cells
		// beside it. A way round one is found keeping off the other too: found one after the other, each undid the last
		TSet<FIntPoint> Printed;
		FIntPoint Blinking(-100, -100);
		for (TActorIterator<AUnchangedVilla> It(GetWorld()); It && bInAlleys; ++It)
		{
			for (const FVector& Print : It->GetMazeFreshPrints())
			{
				if (FMath::Abs(Print.Z - Here.Z) < 150.0f)
				{
					Printed.Add(CellAt(Print));
				}
			}
			FVector Lit;
			if (It->GetMazeGreen(Lit) && It->IsMazeGreenBlinking())
			{
				Blinking = CellAt(Lit);
			}
		}
		const auto NearBlinking = [Blinking](FIntPoint Cell) { return FMath::Abs(Cell.X - Blinking.X) + FMath::Abs(Cell.Y - Blinking.Y) <= 1; };
		if (bInAlleys)
		{
			// counting only: the flowers are put back before the last one goes, so the day is walked to its end
			if (bCounting && Delivery->GetFlowers() <= 1)
			{
				UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY flowers put back for the count"));
				PC->ConsoleCommand(TEXT("Unchanged.Flowers"));
			}
			if (WalkedBack.IsEmpty() || FVector::Dist2D(WalkedBack.Last(), Here) > 50.0f)
			{
				WalkedBack.Add(Here);
				if (WalkedBack.Num() > 40)
				{
					WalkedBack.RemoveAt(0);
				}
			}
			// Walking up and down before prints that cannot be got round (see below, where it begins)
			const auto Pace = [&]()
			{
				const FVector To = FVector(bPaceToFar ? PaceFar.X : PaceNear.X, bPaceToFar ? PaceFar.Y : PaceNear.Y, Here.Z) - Here;
				if (To.Size2D() < 25.0f)
				{
					bPaceToFar = !bPaceToFar;
				}
				else
				{
					PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), To.Rotation(), DeltaTime, 4.5f));
					Pawn->AddMovementInput(To.GetSafeNormal2D(), 1.0f);
				}
			};
			for (TActorIterator<AUnchangedVilla> It(GetWorld()); It && !bHeedless; ++It)
			{
				if (It->GetMazeFollowTime() >= 0.0f)
				{
					bStepsWereComing = true;
					// Floor 7: a look back from a cell whose lamp is out stops nothing, and costs a flower if nothing else
					// stops them. The run walks on to a lit cell, and stands and looks back there (공통 2, 7층의 어두운 칸)
					if (!It->IsMazeDarkAt(Here, AlleyFloor))
					{
						// "Back" is where the walker was two and a half metres of walking ago. On a walk that is behind. On a
						// stretch walked up and down it is as often ahead, or underfoot (within a metre, and then no look is a
						// look back: the run looks, and the steps come on). So while walking up and down the run
						// answers only at the near end, coming to it, with the far end three metres straight behind: the
						// newest prints are then that stretch, behind it, and under a metre of them is left to walk out of
						const FVector Back = WalkedBack[FMath::Max(0, WalkedBack.Num() - 6)];
						const bool bPacing = PaceHeldSince >= 0.0;
						if (FVector::Dist2D(Back, Here) > 130.0f && (!bPacing || (!bPaceToFar && FVector::Dist2D(PaceNear, Here) < 80.0f)))
						{
							PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), (FVector(Back.X, Back.Y, ViewLocation.Z) - ViewLocation).Rotation(), DeltaTime, 9.0f));
							return false;
						}
						if (bPacing)
						{
							StepTime = 0.0f;
							Pace();
							return false;
						}
					}
				}
				// A new walk begun while steps are coming again (just after a door, with the last steps' prints on the way come)
				// is looked over too: no look back can be made yet, and walked on as laid out it went back over those prints
				const bool bComingNow = It->GetMazeFollowTime() >= 0.0f;
				if ((bStepsWereComing && !bComingNow) || PrintsCheckedAt != Index)
				{
					// The steps have stopped, or a new walk begins: prints may lie on the way come, and they are not walked
					// back over for more than a few steps (공통 5). A walk that would is given another way
					bStepsWereComing = bComingNow;
					PrintsCheckedAt = Index;
					int32 OnPrints = 0, Longest = 0;
					for (const FIntPoint Cell : Planned())
					{
						OnPrints = Printed.Contains(Cell) ? OnPrints + 1 : 0;
						Longest = FMath::Max(Longest, OnPrints);
					}
					// two cells, not three: the rule allows 3 m against the prints, and a print is counted 45 cm round it, so two
					// cells walked along can already be more than 3 m of them
					UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY prints check: step %d, %d printed cells, %d along the way"), Index, Printed.Num(), Longest);
					if (Longest >= 2 && Step.Floor == AlleyFloor
						&& RerouteAlleyWalk(AlleyFloor, Here, NearBlinking, TEXT("prints on the way back"), &Printed))
					{
						return false;
					}
				}
			}
			// Prints that would have to be walked along lie just ahead, and no way went round them: a door in a corner with
			// the newest prints on both ways to it (805 on day 12: come up to from the north, left by the east, and the
			// steps answered within 27 m of it; no way on either floor then keeps off them). Only the newest prints are
			// judged, and they are the newest until steps have come again: 90 seconds at the least after the last, and 35 to
			// 60 m walked. Standing still walks nothing (the run stood two minutes and nothing came), so it walks up and down
			// three metres of the way it came, which is clean, until they have; then the way is looked over again
			// (bStepsWereComing, above).
			// Not for ever: where no steps come (by a stair door) it walks on after two and a half minutes, and pays
			bool bComing = false;
			for (TActorIterator<AUnchangedVilla> It(GetWorld()); It; ++It)
			{
				bComing |= It->GetMazeFollowTime() >= 0.0f;
			}
			int32 RunStart = INDEX_NONE;
			if (!bHeedless && !bComing && Step.Floor == AlleyFloor && Printed.Num() > 0)
			{
				const TArray<FIntPoint> Ahead = Planned();
				for (int32 i = 0, Begun = 0, Length = 0; i < Ahead.Num() && i < 12 && RunStart == INDEX_NONE; ++i)
				{
					if (!Printed.Contains(Ahead[i]))
					{
						Length = 0;
						continue;
					}
					Begun = Length == 0 ? i : Begun;
					if (++Length >= 3)
					{
						RunStart = Begun;
					}
				}
			}
			// The stretch to walk up and down has to be clean itself. Just after steps have been answered it is not: the way
			// come is the newest prints, and when the way on was walked the other way a little before (to a door and back by
			// the same alley) the prints lie ahead and behind. There is nowhere to wait then, and no way that keeps the rule:
			// the run says so and walks on (walking up and down on the prints themselves would cost a flower)
			bool bCleanBehind = WalkedBack.Num() >= 8 && !Printed.Contains(CellAt(Here));
			for (int32 i = WalkedBack.Num() - 7; bCleanBehind && i < WalkedBack.Num(); ++i)
			{
				bCleanBehind = !Printed.Contains(CellAt(WalkedBack[i]));
			}
			if (RunStart != INDEX_NONE && RunStart <= 1 && PaceHeldSince < 0.0 && !bCleanBehind)
			{
				if (PaceNowhereAt != Index)
				{
					PaceNowhereAt = Index;
					UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY prints ahead and behind, nowhere to wait: walking on over them"));
				}
				RunStart = INDEX_NONE;
			}
			// begun a cell short of the prints; kept up from anywhere on the stretch walked up and down
			if (RunStart != INDEX_NONE && RunStart <= (PaceHeldSince < 0.0 ? 1 : 6))
			{
				const double Now = GetWorld()->GetTimeSeconds();
				if (PaceHeldSince < 0.0)
				{
					PaceHeldSince = Now;
					PaceNear = Here;
					PaceFar = WalkedBack.Num() >= 8 ? WalkedBack[WalkedBack.Num() - 7] : Here;
					bPaceToFar = true;
					UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY prints ahead and no way round them: walking up and down until steps have come again"));
				}
				if (Now - PaceHeldSince < 150.0)
				{
					bPaceGaveUp = false;
					StepTime = 0.0f;
					Pace();
					return false;
				}
				if (!bPaceGaveUp)
				{
					bPaceGaveUp = true;
					UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY no steps came in two and a half minutes: walking on over the prints"));
				}
			}
			else
			{
				if (PaceHeldSince >= 0.0)
				{
					UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY the prints ahead are no longer in the way: walking on"));
				}
				PaceHeldSince = -1.0;
			}
		}
		// floors 7 and 8: a lamp ahead has turned green. The run stops and looks at it until it is out, as the board says.
		// On floor 8 an empty hand cannot put it out; then the run finds another way, or failing that walks on (and pays)
		for (TActorIterator<AUnchangedVilla> It(GetWorld()); It; ++It)
		{
			FVector Lamp;
			// floor 8's blinking one is not looked out, and not walked under: the run finds another way to where it was going.
			// Looked over at the start of every walk and when the lamp comes on, for the whole walk in hand: a way round
			// found only as far as the next corner can lead the walk after it under the lamp
			if (It->GetMazeGreen(Lamp) && It->IsMazeGreenBlinking())
			{
				if (BlinkCheckedAt != Index)
				{
					BlinkCheckedAt = Index;
					if (bInAlleys && !bHeedless && Step.Floor == AlleyFloor && Planned().ContainsByPredicate(NearBlinking)
						&& (RerouteAlleyWalk(AlleyFloor, Here, NearBlinking, TEXT("a blinking green lamp"), &Printed)
							// no way keeps off both: the lamp first (under it is a flower for certain, the prints only if walked along)
							|| RerouteAlleyWalk(AlleyFloor, Here, NearBlinking, TEXT("a blinking green lamp, over prints"))))
					{
						return false;
					}
				}
				// walked on without looking at it
				break;
			}
			BlinkCheckedAt = -1;
			if (!It->GetMazeGreen(Lamp))
			{
				GreenWaited = 0.0f;
				bDetoured = false;
			}
			// -UnchangedAlleysBreak: the lamp is not looked at, to see what walking under it costs
			else if (static const bool bBreak = FParse::Param(FCommandLine::Get(), TEXT("UnchangedAlleysBreak")); bBreak)
			{
			}
			// Floor 8's lamp on the way to 807 is lit while there are still walls between: a lamp that cannot be seen is not
			// stood and stared at (or the run would give six seconds to a wall at every corner on the way there)
			else if (FHitResult Hit; GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, Lamp + (ViewLocation - Lamp).GetSafeNormal() * 15.0f,
				ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(UnchangedAutoPlayGreen), false, Pawn)))
			{
				GreenWaited = 0.0f;
			}
			else if (GreenWaited < 6.0f)
			{
				GreenWaited += DeltaTime;
				if (GreenWaited >= 6.0f)
				{
					UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY a green lamp in plain sight would not go out"));
					const FIntPoint LampCell = CellAt(Lamp);
					if (bInAlleys && Step.Floor == AlleyFloor
						&& RerouteAlleyWalk(AlleyFloor, Here, [LampCell](FIntPoint Cell) { return FMath::Abs(Cell.X - LampCell.X) + FMath::Abs(Cell.Y - LampCell.Y) <= 1; },
							TEXT("a green lamp that would not go out")))
					{
						return false;
					}
				}
				PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), (Lamp - ViewLocation).Rotation(), DeltaTime, 7.0f));
				return false;
			}
		}
		// the head comes round to the way it walks at a walker's pace, not a machine's
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), ToTarget.Rotation(), DeltaTime, 4.5f));
		Pawn->AddMovementInput(ToTarget.GetSafeNormal2D(), 1.0f);
		return false;
	}

	case EStep::LookBehind:
	{
		// back along the way walked, three metres or so; the planned spot when nothing has been walked yet
		FVector Back = Step.Target;
		if (WalkedBack.Num() >= 3)
		{
			const FVector At = WalkedBack[FMath::Max(0, WalkedBack.Num() - 6)];
			Back = FVector(At.X, At.Y, ViewLocation.Z - 60.0f);
		}
		const FRotator Wanted = (Back - ViewLocation).Rotation();
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Wanted, DeltaTime, 7.0f));
		return (Wanted - PC->GetControlRotation()).GetNormalized().Euler().GetAbsMax() < 1.0f;
	}

	case EStep::Look:
	{
		const FRotator Wanted = (Step.Target - ViewLocation).Rotation();
		const float Within = Step.Seconds > 0.0f ? Step.Seconds : 1.0f;
		if (Within < 1.0f && (Wanted - PC->GetControlRotation()).GetNormalized().Euler().GetAbsMax() < 2.0f)
		{
			// the fine aim (LookClose) goes by the camera itself, which follows the control rotation not quite all the
			// way (the head's pitch): what is left between the two is taken off the control rotation until it is on it
			FVector CameraAt;
			FRotator CameraLooks;
			PC->GetPlayerViewPoint(CameraAt, CameraLooks);
			const FRotator Off = ((Step.Target - CameraAt).Rotation() - CameraLooks).GetNormalized();
			if (Off.Euler().GetAbsMax() < Within)
			{
				return true;
			}
			PC->SetControlRotation((PC->GetControlRotation() + Off * 0.6f).GetNormalized());
			return false;
		}
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Wanted, DeltaTime, 7.0f));
		return (Wanted - PC->GetControlRotation()).GetNormalized().Euler().GetAbsMax() < Within;
	}

	case EStep::Press:
		// floor 4: a box set down while the lamps blink sticks to the hand, so the run holds it until they are steady
		// floor 6: nothing goes on a shelf while the reflection stands somewhere else
		if (const FName Here(*FString::Printf(TEXT("F%d"), PC->GetCurrentFloorNumber()));
			Step.Input == EUnchangedInput::Place && (Delivery->AreLampsBlinking(Here) || Delivery->IsReflectionAway(Here)))
		{
			return false;
		}
		// floor 10: nothing goes down while the car is away with its doors shut (Floor 1 on the step: the break run's
		// press made on purpose while they are)
		if (Step.Input == EUnchangedInput::Place && Step.Floor != 1 && PC->GetCurrentFloorNumber() == 10 && !Delivery->IsF10CarOpen())
		{
			return false;
		}
		if (Step.Input == EUnchangedInput::Primary)
		{
			PC->OnPrimary();
		}
		else
		{
			// A knock or a box goes to what the view's trace has in focus, and with nothing in focus the press does nothing
			// at all (day 2's box for 204 was once left in hand that way). Up to three seconds for the door to come into
			// focus; past one, what the view's line meets instead is written down, so the next miss says why
			if (!PC->GetFocused() && StepTime < 3.0f)
			{
				if (StepTime >= 1.0f && StepTime - DeltaTime < 1.0f)
				{
					LogViewLine(TEXT("press"), ViewLocation, ViewRotation);
				}
				return false;
			}
			if (!PC->GetFocused())
			{
				UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY press with nothing in focus (step %d)"), Index);
			}
			PC->Interact(Step.Input);
		}
		return true;

	case EStep::WaitCar:
		// Floor 1: until the car has gone with its doors shut, otherwise until it stands open
		return Delivery->IsF10CarOpen() == (Step.Floor != 1);

	case EStep::TurnLamp:
	{
		AUnchangedWorkLamp* Lamp = nullptr;
		for (TActorIterator<AUnchangedWorkLamp> It(GetWorld()); It; ++It)
		{
			if (It->IsActiveLamp() && It->GetDoor() == Step.Floor && It->GetSide() == FMath::RoundToInt32(Step.Target.Y))
			{
				Lamp = *It;
			}
		}
		const int32 Door = FMath::RoundToInt32(Step.Target.X);
		const int32 Presses = Lamp ? Lamp->PressesTo(Door) : -1;
		if (Presses <= 0)
		{
			if (Presses < 0)
			{
				UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY lamp %d cannot be turned onto door %d"), Step.Floor, Door);
			}
			LampPressIn = 0.0f;
			return true;
		}
		// one press of E at a time, as a hand on the lamp's head would
		LampPressIn -= DeltaTime;
		if (LampPressIn <= 0.0f)
		{
			LampPressIn = 0.7f;
			Lamp->Interact(EUnchangedInput::Primary, PC);
		}
		return false;
	}

	case EStep::PressFloor:
	case EStep::WaitElevator:
	{
		AUnchangedElevatorCabin* Cabin = nullptr;
		for (TActorIterator<AUnchangedElevatorCabin> It(GetWorld()); It; ++It)
		{
			if (It->IsInside(Pawn->GetActorLocation()))
			{
				Cabin = *It;
				break;
			}
		}
		if (!Cabin || !Cabin->IsIdle())
		{
			return false;
		}

		int32 Floor = Step.Floor;
		if (Step.Type == EStep::WaitElevator)
		{
			if (!Cabin->IsWarningPending())
			{
				return true;
			}
			// it rang twice: stay in and press the same floor again
			Floor = Cabin->GetFloorNumber();
		}

		const AUnchangedElevatorButton* Button = Floor < 1 ? Cabin->GetDoorButton(true) : Cabin->GetButton(Floor);
		if (!Button)
		{
			return false;
		}
		const FRotator Wanted = (Button->GetFaceLocation() - ViewLocation).Rotation();
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Wanted, DeltaTime, 7.0f));
		if ((Wanted - PC->GetControlRotation()).GetNormalized().Euler().GetAbsMax() >= 1.0f)
		{
			return false;
		}

		// focus follows the view a frame late, so this may take a few tries
		PC->OnPrimary();
		if (Floor < 1)
		{
			const UUnchangedDeliverySubsystem* Rides = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
			return Rides && Rides->HasLeftTogether();
		}
		return Step.Type == EStep::PressFloor && !Cabin->IsIdle();
	}

	case EStep::Camera:
		PC->OnToggleCamera();
		return true;

	case EStep::Shutter:
		// The frame is judged by a trace on the shutter's tick, and now and then (one run in three on day 1's ledger) that
		// tick found nothing in a frame that had it the tick before. Up to half a second for something to be framed; a
		// photo of nothing (a sheet already taken) is still taken after that
		if (!PC->GetPhotoSubject() && StepTime < 1.5f)
		{
			if (StepTime >= 0.5f && StepTime - DeltaTime < 0.5f)
			{
				LogViewLine(TEXT("shutter"), ViewLocation, ViewRotation);
			}
			return false;
		}
		PC->OnShutter();
		return true;

	case EStep::Wait:
		return StepTime >= Step.Seconds;

	case EStep::WaitReplyEnd:
		return StepTime > 0.5f && !Delivery->IsReplyActive(Step.DoorId);

	case EStep::WaitDark:
		// right after it goes out, so the whole dark stretch is left for knocking
		bSawLit |= Delivery->IsDoorLit(Step.DoorId);
		if (bSawLit && !Delivery->IsDoorLit(Step.DoorId))
		{
			bSawLit = false;
			return true;
		}
		return false;

	case EStep::WaitLit:
		// the light under the door on, for a picture of it
		return Delivery->IsDoorLit(Step.DoorId);

	case EStep::WaitQuiet:
		// the same for a door knocking first: start the moment it stops
		bSawProbe |= Delivery->IsDoorProbing(Step.DoorId);
		if (bSawProbe && !Delivery->IsDoorProbing(Step.DoorId))
		{
			bSawProbe = false;
			return true;
		}
		return false;

	case EStep::WaitShoesIn:
		if (!Delivery->IsShoesOut(Step.DoorId))
		{
			return true;
		}
		// look the other way so they can turn back
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), FRotator(0.0f, PC->GetControlRotation().Yaw + 170.0f, 0.0f), DeltaTime, 3.0f));
		return false;

	case EStep::WaitPages:
		// right after the reading stops, so the quiet stretch is left for placing
		bSawPages |= Delivery->IsDoorReading(Step.DoorId);
		if (bSawPages && !Delivery->IsDoorReading(Step.DoorId))
		{
			bSawPages = false;
			return true;
		}
		return false;

	case EStep::CycleView:
		PC->OnCycleCharacterView();
		return true;

	case EStep::Screenshot:
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY screenshot: document %s, camera %d, at %s looking %s"), *PC->GetOpenDocumentId().ToString(), PC->IsCameraRaised(),
			PC->GetPawn() ? *PC->GetPawn()->GetActorLocation().ToCompactString() : TEXT("?"), *PC->GetControlRotation().ToCompactString());
		for (TActorIterator<AUnchangedNoticeBoard> It(GetWorld()); It; ++It)
		{
			UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY board %s (%s) at %s"), *It->BoardId.ToString(), *It->GetClass()->GetName(), *It->GetActorLocation().ToCompactString());
		}
		PC->ConsoleCommand(TEXT("shot showui"));
		return true;

	case EStep::CheckHeight:
	{
		// the capsule centre stands about 90 above the floor it is on
		const float Feet = Pawn->GetActorLocation().Z - 90.0f;
		if (FMath::Abs(Feet - Step.Seconds) > 30.0f)
		{
			Finish(false, FString::Printf(TEXT("step %d: feet at %.0f, expected %.0f"), Index, Feet, Step.Seconds));
		}
		return true;
	}

	case EStep::Console:
		// "Beat:<name>" is no command: it marks, in the log and by the clock a recording is cut by, where a view begins
		if (Step.Sentence.StartsWith(TEXT("Beat:")))
		{
			UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY BEAT %s %lld"), *Step.Sentence.Mid(5), FDateTime::UtcNow().ToUnixTimestamp() * 1000 + FDateTime::UtcNow().GetMillisecond());
			return true;
		}
		PC->ConsoleCommand(Step.Sentence);
		return true;

	case EStep::Teleport:
		Pawn->SetActorLocation(Step.Target, false, nullptr, ETeleportType::TeleportPhysics);
		return true;

	case EStep::Shot:
		if (!Step.DoorId.IsNone())
		{
			PC->OpenDocument(Step.DoorId);
		}
		// -UnchangedShotsNoHud: every still without the HUD, for store pictures
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / Step.Sentence + TEXT(".png"),
			(!Step.DoorId.IsNone() || Step.Floor != 0) && !FParse::Param(FCommandLine::Get(), TEXT("UnchangedShotsNoHud")), false);
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY shot %s at %s"), *Step.Sentence, *Pawn->GetActorLocation().ToCompactString());
		return true;

	case EStep::WaitDoorSafe:
		// floor 5: no ripples from under the door, its sill out of the water and free of an earlier box, and no swell on its way
		return !Delivery->IsDoorRippling(Step.DoorId) && !Delivery->IsSillUnder(Step.DoorId) && !Delivery->IsSillTaken(Step.DoorId)
			&& !Delivery->IsSurging(FName(*FString::Printf(TEXT("F%d"), PC->GetCurrentFloorNumber())));

	case EStep::WaitRetried:
		// the step timeout fails the run if the day never comes back
		return Delivery->GetStage() == EUnchangedStage::Working && Delivery->GetFlowers() == UUnchangedDeliverySubsystem::MaxFlowers && Delivery->GetCurrentDay() == 1;

	case EStep::CheckCarrying:
		if (Delivery->CountCarried(UUnchangedDeliverySubsystem::GetPlayerId(PC)) == 0)
		{
			Finish(false, FString::Printf(TEXT("step %d: the retried day handed out no cargo"), Index));
		}
		return true;

	case EStep::OpenStairs:
		for (TActorIterator<AUnchangedVilla> Villa(GetWorld()); Villa; ++Villa)
		{
			Villa->OpenStairDoors();
		}
		return true;

	case EStep::OpenNotebook:
	{
		// each time the tablet comes out: how much of what the day asks for has been photographed by now
		int32 Found = 0, Total = 0;
		Delivery->GetRecoveryProgress(Found, Total);
		UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY records: day %d, %d of %d"), Delivery->GetCurrentDay(), Found, Total);
	}
		PC->SetTabletOpen(true);
		PC->ShowPage(AUnchangedPlayerController::ETabletPage::Notebook);
		return true;

	case EStep::ShowPage:
		PC->ShowPage(Step.Page);
		return true;

	case EStep::Key:
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(FKey(*Step.Sentence), Step.Floor ? IE_Pressed : IE_Released, Step.Floor ? 1.0f : 0.0f));
		return true;

	case EStep::CheckUi:
	{
		const int32 Now = Step.Source == TEXT("tablet") ? (int32)PC->IsTabletOpen()
			: Step.Source == TEXT("menu") ? (int32)PC->IsMenuOpen()
			: Step.Source == TEXT("camera") ? (int32)PC->IsCameraRaised()
			: (int32)PC->GetTabletPage();
		if (Now != Step.Floor)
		{
			Finish(false, FString::Printf(TEXT("step %d: after key %s, %s is %d, expected %d"), Index, *Step.Sentence, *Step.Source, Now, Step.Floor));
		}
		return true;
	}

	case EStep::Hint:
		Hud->DriveHints(Step.Floor, Step.DoorId);
		return true;

	case EStep::Settings:
		Hud->DriveSettings(Step.Floor, FMath::RoundToInt32(Step.Seconds));
		return true;

	case EStep::Read:
	{
		// 0 puts the record away; otherwise the first record of that kind with something to read on it
		// (1 a team's note, 2 a notice, 3 a torn page)
		if (Step.Floor == 0)
		{
			PC->CloseDocument();
			return true;
		}
		const EUnchangedEvidenceMedium Wanted = Step.Floor == 1 || Step.Floor == 4 ? EUnchangedEvidenceMedium::HandNote
			: Step.Floor == 2 ? EUnchangedEvidenceMedium::PostedNotice : EUnchangedEvidenceMedium::TornPage;
		for (const FUnchangedEvidence& E : UnchangedDemoContent::Make().Evidence)
		{
			if (E.Medium == Wanted && E.RawText.Len() > 60)
			{
				// 4: the same note as 1, photographed rather than read, so the tablet has it
				if (Step.Floor == 4)
				{
					UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY photographing %s"), *E.EvidenceId.ToString());
					GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>()->CaptureRecord(UUnchangedDeliverySubsystem::GetPlayerId(PC), E.EvidenceId);
					break;
				}
				UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY reading %s"), *E.EvidenceId.ToString());
				PC->OpenDocument(E.EvidenceId);
				break;
			}
		}
		return true;
	}

	case EStep::Title:
		// 9: the run is over, and the file it kept goes with it
		if (Step.Floor == 9)
		{
			UnchangedSave::Discard();
		}
		else
		{
			Hud->DriveTitle(Step.Floor);
		}
		return true;

	case EStep::ShowFloor:
		Hud->SetShownFloor(Step.DoorId);
		return true;

	case EStep::CloseTablet:
		PC->SetTabletOpen(false);
		return true;

	case EStep::ClickUi:
	{
		if (bPointerHeld)
		{
			if (StepTime - PointerHeldAt < 0.12f)
			{
				return false;
			}
			SendPointer(2, PointerFrom);
			bPointerHeld = false;
			return true;
		}
		// "row?", "together?", "mode?": pressed if it is there. The run does not know beforehand how many records a
		// floor will have given it, and a detour may have shut the tablet meanwhile
		const bool bIfThere = Step.Source.EndsWith(TEXT("?"));
		const FString What = bIfThere ? Step.Source.LeftChop(1) : Step.Source;
		if (bIfThere && !PC->IsTabletOpen())
		{
			return true;
		}
		FVector2D At = FVector2D::ZeroVector;
		bool bFound = false;
		int32 ListedRow = INDEX_NONE;
		if (What == TEXT("mode"))
		{
			bFound = Hud->GetTogetherModeSpot(Step.Floor, At);
		}
		else
		{
			const int32 Row = Step.DoorId.IsNone() ? (Step.Floor < 0 ? Hud->GetListedRecordCount() + Step.Floor : Step.Floor) : Hud->FindListedRecord(Step.DoorId.ToString());
			bFound = Row >= 0 && Row < Hud->GetListedRecordCount() && Hud->GetListedRecordBox(Row, What == TEXT("together"), At);
			ListedRow = Row >= 0 && Row < Hud->GetListedRecordCount() ? Row : INDEX_NONE;
		}
		// A row that is in the list and not wholly on the screen (the list is longer than the tablet is tall): the list
		// is turned until the row is in the middle of what shows, and the press waits for it to be laid out there
		if (ListedRow != INDEX_NONE && StepTime < 5.0f)
		{
			if (PressTurnedAt != Index)
			{
				PressTurnedAt = Index;
				PressTurnedTime = StepTime;
				Hud->ShowListedRecord(ListedRow);
				return false;
			}
			if (StepTime - PressTurnedTime < 0.5f)
			{
				return false;
			}
		}
		if (!bFound && bIfThere)
		{
			return StepTime > 0.8f;
		}
		if (!bFound)
		{
			// not laid out yet; and a part of the tablet that never shows up is passed by rather than ending a long run
			// what the tablet showed when the part could not be found (Saved/Shots)
			if (StepTime > 5.3f && PressShotAt != Index)
			{
				PressShotAt = Index;
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / TEXT("press_not_found.png"), true, false);
			}
			if (StepTime > 6.0f)
			{
				FVector2D RowAt = FVector2D::ZeroVector;
				UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY could not find %s %s %d to press (listed at %d of %d; its row on the screen: %s)"), *Step.Source, *Step.DoorId.ToString(), Step.Floor,
					ListedRow, Hud->GetListedRecordCount(), ListedRow != INDEX_NONE && Hud->GetListedRecordBox(ListedRow, false, RowAt) ? TEXT("yes") : TEXT("no"));
				if (!bRecording)
				{
					Finish(false, TEXT("a part of the tablet never showed up"));
					return false;
				}
				++SkippedUiSteps;
				return true;
			}
			return false;
		}
		PointerFrom = At;
		SendPointer(0, At);
		SendPointer(1, At);
		bPointerHeld = true;
		PointerHeldAt = StepTime;
		return false;
	}

	case EStep::DragRecord:
	{
		// The list is longer than the tablet is tall (floor 3's records do not fit: five show). So the row is carried up
		// or down two rows at a time, and before each carry the list is turned until the
		// row is in the middle of what shows: its neighbours two away are then on the screen with it. A row half off the
		// screen is not pressed where its middle would be
		if (StepTime < 0.05f)
		{
			DragTurnedTime = -1.0f;
		}
		if (!bPointerHeld)
		{
			const int32 Row = Hud->FindListedRecord(Step.DoorId.ToString());
			const int32 Below = Hud->FindListedRecord(Step.Sentence);
			if (Row != INDEX_NONE && Row == Below + 1)
			{
				return true;
			}
			if (Row != INDEX_NONE && Below != INDEX_NONE && DragTurnedTime < 0.0f)
			{
				DragTurnedTime = StepTime;
				Hud->ShowListedRecord(Row);
				return false;
			}
			if (DragTurnedTime >= 0.0f && StepTime - DragTurnedTime < 0.6f)
			{
				return false;
			}
			// this carry: to under the row it is to come under when that is two rows off or nearer, two rows otherwise
			const bool bUp = Below < Row;
			const int32 Gap = bUp ? FMath::Max(Below + 1, Row - 2) : FMath::Min(Below + 1, Row + 3);
			FVector2D From = FVector2D::ZeroVector;
			FVector2D To = FVector2D::ZeroVector;
			FVector2D Size = FVector2D::ZeroVector;
			const bool bFromShown = Hud->GetListedRecordBox(Row, false, From);
			// the gap before row Gap: the upper part of that row, or under the last row when there is none after it
			bool bToShown = Hud->GetListedRecordBox(Gap, false, To, &Size);
			if (bToShown)
			{
				To -= FVector2D(0.0f, Size.Y * 0.3f);
			}
			else if (Hud->GetListedRecordBox(Gap - 1, false, To, &Size))
			{
				To += FVector2D(0.0f, Size.Y * 0.42f);
				bToShown = true;
			}
			if (!bFromShown || !bToShown)
			{
				// what the tablet showed when a row could not be found, with the windows in the picture (Saved/Shots)
				if (StepTime > 13.0f && DragShotAt != Index)
				{
					DragShotAt = Index;
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / TEXT("drag_not_found.png"), true, false);
				}
				if (StepTime > 14.0f)
				{
					UE_LOG(LogProjectUnchanged, Warning, TEXT("AUTOPLAY could not find %s or %s to drag (listed at %d and %d; on the screen: %s and %s)"), *Step.DoorId.ToString(), *Step.Sentence,
						Row, Below, bFromShown ? TEXT("yes") : TEXT("no"), bToShown ? TEXT("yes") : TEXT("no"));
					if (!bRecording)
					{
						Finish(false, TEXT("a record to drag never showed up"));
						return false;
					}
					++SkippedUiSteps;
					return true;
				}
				return false;
			}
			PointerFrom = From;
			PointerTo = To;
			SendPointer(0, From);
			SendPointer(1, From);
			bPointerHeld = true;
			PointerHeldAt = StepTime;
			return false;
		}
		// held a moment, carried over a second, rested over the gap, let go
		const float Carried = (StepTime - PointerHeldAt - 0.3f) / 1.0f;
		const FVector2D At = FMath::Lerp(PointerFrom, PointerTo, FMath::Clamp(Carried, 0.0f, 1.0f));
		SendPointer(0, At);
		if (Carried < 1.4f)
		{
			return false;
		}
		SendPointer(2, At);
		bPointerHeld = false;
		// the list is looked at again: the row is where it was to go, or is carried again from where it now is
		DragTurnedTime = -1.0f;
		return false;
	}

	case EStep::WaitFollower:
		// floors 7 and 8: until the footsteps behind have been coming for this long
		for (TActorIterator<AUnchangedVilla> It(GetWorld()); It; ++It)
		{
			return It->GetMazeFollowTime() >= Step.Seconds;
		}
		return false;

	case EStep::Capture:
		// as if the record had been photographed just now
		GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>()->CaptureRecord(UUnchangedDeliverySubsystem::GetPlayerId(PC), Step.DoorId);
		return true;

	case EStep::KeepRule:
		PC->SetRuleKept(Step.DoorId, Step.Sentence, Step.Source, true);
		return true;

	case EStep::HowRead:
		Hud->ShowHowEntriesWereRead(Step.Floor);
		return true;

	case EStep::StrikeLast:
	{
		// the sentence written last, if what was lived through says it is not so; a sentence the tablet let stand is left alone
		const TArray<FUnchangedNotebookEntry> Entries = Delivery->GetNotebook(UUnchangedDeliverySubsystem::GetPlayerId(PC));
		if (Entries.Num() > 0 && Entries.Last().Result.Verdict == EUnchangedReviewVerdict::Contradicted && !Entries.Last().bStruckOut)
		{
			PC->SetNotebookStruck(Entries.Last().Number, true);
		}
		return true;
	}

	case EStep::Write:
	{
		// a key every 90 ms, then Enter
		const int32 Typed = FMath::Min(FMath::FloorToInt32(StepTime / 0.09f), Step.Sentence.Len());
		const bool bEnter = Typed == Step.Sentence.Len() && StepTime > 0.09f * Step.Sentence.Len() + 0.5f;
		Hud->SetNotebookDraft(Step.Sentence.Left(Typed), bEnter);
		return bEnter;
	}

	case EStep::WaitWritten:
		// a slow read must not be cut off by the next sentence; the step timeout fails the run if it never ends
		return !Hud->IsNotebookReading();

	case EStep::WaitSurge:
	{
		// until a swell has come and the water is still again: hidden from (TickShelter counts those) or stood through
		const FName Floor = Delivery->GetPlayerFloor(UUnchangedDeliverySubsystem::GetPlayerId(PC));
		const bool bComing = !Floor.IsNone() && (Delivery->GetSurgeGather(Floor) > 0.0f || Delivery->IsSurging(Floor));
		bSurgeSeen |= bComing || SwellsMet > 0;
		if (bSurgeSeen && !bComing)
		{
			UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY the swell is over: %d flowers left"), Delivery->GetFlowers());
			bSurgeSeen = false;
			SwellsMet = 0;
			return true;
		}
		if (StepTime > 300.0f)
		{
			Finish(false, TEXT("no swell came"));
		}
		return false;
	}

	case EStep::CheckDay:
		if (Delivery->GetCurrentDay() != Step.Floor)
		{
			Finish(false, FString::Printf(TEXT("step %d: day is %d, expected %d"), Index, Delivery->GetCurrentDay(), Step.Floor));
		}
		else
		{
			UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY the morning after: day %d, floors %s"), Delivery->GetCurrentDay(), *Delivery->GetTodayFloorsLabel());
		}
		return true;

	case EStep::Check:
		if (Delivery->GetStage() != Step.Stage)
		{
			Finish(false, FString::Printf(TEXT("step %d: stage is %d, expected %d"), Index, (int32)Delivery->GetStage(), (int32)Step.Stage));
		}
		return true;
	}
	return true;
}

void UUnchangedAutoPlay::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bDone)
	{
		return;
	}

	if (GetMode() == TEXT("bench"))
	{
		LogFrames(DeltaTime / Speed);
	}

	if (!Steps.IsValidIndex(Index))
	{
		const FString Mode = GetMode();
		// a recording goes on past a tablet step it cannot find; the line says so, so a pass is not taken for a clean one
		const FString Skipped = SkippedUiSteps > 0 ? FString::Printf(TEXT(" (%d tablet steps skipped while recording)"), SkippedUiSteps) : FString();
		Finish(true, (Mode == TEXT("fail") ? FString(TEXT("failed day restarted"))
			: Mode == TEXT("clear") ? FString::Printf(TEXT("clear run reached the ending (%s)"), *ClearNote)
			: FString::Printf(TEXT("%s run finished"), *Mode)) + Skipped);
		return;
	}

	// The run turns the head itself. A mouse moved on this PC while it plays would turn it too, and a wait in front of
	// a door ended looking past it (day 2's box for 204, 22 degrees off after the knocks were answered)
	if (AUnchangedPlayerController* Player = GetPlayer())
	{
		Player->SetLookFromBotOnly(true);
	}

	// a blackout freezes the run where it stands, the way the floor 3 board asks
	if (const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>(); Delivery && GetPlayer())
	{
		const FName Floor = Delivery->GetPlayerFloor(UUnchangedDeliverySubsystem::GetPlayerId(GetPlayer()));
		if (!Floor.IsNone() && (Delivery->IsFloorDark(Floor) || Delivery->IsFloorDarkening(Floor)))
		{
			// a blackout lasts seconds: one that never ends would otherwise hold the run until the build's own time limit
			BlackoutWait += DeltaTime;
			if (BlackoutWait > 60.0f)
			{
				Finish(false, FString::Printf(TEXT("step %d: the lights never came back"), Index));
			}
			return;
		}
		BlackoutWait = 0.0f;
	}

	// floor 5's swell: out of its way as the floor's notes say, then on from where the run left off
	if (TickShelter(DeltaTime))
	{
		return;
	}

	// its own steps: grass underfoot on floor 3, no sound at all on floor 4
	if (TickFootsteps(DeltaTime))
	{
		return;
	}

	// a record within reach of the walk: read, photographed, and on
	if (TickRecords(DeltaTime))
	{
		return;
	}

	StepTime += DeltaTime;
	if (Detour.Num() > 0)
	{
		// another way for the alley walk in hand: it takes the place of the walks it was found for
		TArray<FStep> Round;
		for (const FVector& RoundSpot : Detour)
		{
			FStep Walk;
			Walk.Type = EStep::Goto;
			Walk.Target = RoundSpot;
			Walk.Floor = DetourFloor;
			Round.Add(Walk);
		}
		Detour.Reset();
		if (DetourReplaces > 0)
		{
			Steps.RemoveAt(Index, FMath::Min(DetourReplaces, Steps.Num() - Index));
			DetourReplaces = 0;
		}
		Steps.Insert(Round, Index);
		StepTime = 0.0f;
		return;
	}
	if (RunStep(Steps[Index], DeltaTime))
	{
		UE_LOG(LogProjectUnchanged, Log, TEXT("AUTOPLAY step %d/%d done"), Index + 1, Steps.Num());
		++Index;
		StepTime = 0.0f;
	}
	// the local LLM answers in real seconds, whatever the game's speed
	else if (StepTime > StepTimeoutSeconds * (Steps[Index].Type == EStep::WaitWritten ? Speed : 1.0f) && Steps[Index].Type != EStep::WaitSurge)
	{
		const APawn* Stuck = GetPlayer() ? GetPlayer()->GetPawn() : nullptr;
		Finish(false, FString::Printf(TEXT("step %d timed out (kind %d, to %s, standing at %s)"), Index, (int32)Steps[Index].Type,
			*Steps[Index].Target.ToCompactString(), Stuck ? *Stuck->GetActorLocation().ToCompactString() : TEXT("?")));
	}
}

void UUnchangedAutoPlay::LogFrames(float DeltaTime)
{
	constexpr float WindowSeconds = 5.0f;

	FrameMs.Add(DeltaTime * 1000.0f);
	FrameWindow += DeltaTime;
	if (FrameWindow < WindowSeconds)
	{
		return;
	}

	FrameMs.Sort();
	UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY frames: count %d, median %.1f ms, 1%% worst %.1f ms, max %.1f ms"),
		FrameMs.Num(), FrameMs[FrameMs.Num() / 2], FrameMs[FrameMs.Num() * 99 / 100], FrameMs.Last());
	FrameMs.Reset();
	FrameWindow = 0.0f;
}

void UUnchangedAutoPlay::Finish(bool bPass, const FString& Why)
{
	bDone = true;
	UE_LOG(LogProjectUnchanged, Display, TEXT("AUTOPLAY %s: %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *Why);

	float Delay = 0.1f;
	if (bRecording)
	{
		UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("clip"), FString());
		Delay = 3.0f;
	}
	GetWorld()->GetTimerManager().SetTimer(QuitTimer, this, &UUnchangedAutoPlay::Quit, Delay, false);
}

void UUnchangedAutoPlay::Quit()
{
	if (AUnchangedPlayerController* PC = GetPlayer())
	{
		PC->ConsoleCommand(TEXT("quit"));
	}
}
