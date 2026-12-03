// ProjectUnchanged - scripted run through the real input path, for packaged smoke tests and the play clip

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UnchangedInteractables.h"
#include "UnchangedTypes.h"
#include "UnchangedPlayerController.h"
#include "UnchangedAutoPlay.generated.h"

class AUnchangedPlayerController;

/**
 *  Only exists with -UnchangedAutoPlay=<run> on the command line. clear plays the whole game and fail loses a day on
 *  purpose (the two the package build runs); the rest are walks for recordings and checks, listed where BeginPlay
 *  picks one. A name that is not a run fails at once.
 *  Walks, looks and presses through the same controller calls a player uses, then logs AUTOPLAY PASS or FAIL and quits.
 *  -UnchangedRecord also writes the game's audio to Saved/BouncedWavFiles/clip.wav.
 */
UCLASS()
class PROJECTUNCHANGED_API UUnchangedAutoPlay : public UActorComponent
{
	GENERATED_BODY()

public:

	UUnchangedAutoPlay();

	static bool IsRequested();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;

	/** Places on a delivery floor; every route between them runs through the bar in the middle */
	enum class ESpot : uint8 { Cabin, Board, West, NorthEnd, NorthTip, SouthTip, SouthEnd, EastWing, EastNorthEnd, EastSouthEnd, EastNorthTip, EastSouthTip };

	enum class EStep : uint8 { Goto, Look, Press, PressFloor, WaitElevator, Camera, Shutter, Wait, WaitReplyEnd, WaitDark, WaitLit, WaitQuiet, WaitPages, WaitShoesIn, Check, CheckHeight, OpenStairs, OpenNotebook, ShowPage, KeepRule, Write, WaitWritten, CycleView, Screenshot, Console, WaitRetried, CheckCarrying, WaitDoorSafe, Teleport, Shot, Key, CheckUi, Capture, ShowFloor, WaitFollower, ClickUi, DragRecord, CloseTablet, Hint, Settings, Title, Read, HowRead, StrikeLast, CheckDay, WaitSurge, LookBehind, TurnLamp, WaitCar };

	struct FStep
	{
		EStep Type = EStep::Wait;
		FVector Target = FVector::ZeroVector;
		EUnchangedInput Input = EUnchangedInput::Primary;
		float Seconds = 0.0f;
		FName DoorId;

		/** Elevator button to press */
		int32 Floor = 0;
		EUnchangedStage Stage = EUnchangedStage::Working;
		FString Sentence;
		FString Source;
		AUnchangedPlayerController::ETabletPage Page = AUnchangedPlayerController::ETabletPage::Tasks;
	};

	void Goto(float X, float Y);
	/** Up the central stairs one storey, from the door side to the next level's walkway */
	void ClimbCentralFlight();
	void DescendCentralFlight();
	/** A console command run as a step of its own */
	void Console(const FString& Command);
	/** Presses and lets go of a real key */
	void TapKey(const TCHAR* Key);
	/** Moves the pawn straight to a point, no walking, then waits After seconds */
	void Teleport(const FVector& At, float After = 0.0f);
	/** Stands the pawn at (X, Y) on the deck at Deck */
	void StandOn(float X, float Y, float Deck, float After = 0.5f);
	/** Saves a still; see EStep::Shot */
	void ShotStep(const FString& Name, int32 Floor = 0, FName Record = NAME_None, float After = 0.0f);
	void Look(float X, float Y, float Z);
	/** Look, held until the aim is within a tenth or so of a degree: for things a few centimetres apart (the ledger's lines) */
	void LookClose(float X, float Y, float Z);
	void Press(EUnchangedInput Input, float After = 0.7f);
	void Wait(float Seconds);
	void Photo();
	/** Walks into a car and rides it to ToFloor: from the lobby when ToFloor is above it, otherwise from the delivery floor down */
	void TakeElevator(int32 ToFloor);

	/** Day 1 starts in the office: the company wants the ledger photographed before any pickup */
	void PhotoLedger();

	/** Today's board, and the plan beside it the first time on a floor */
	void CheckBoards(float FloorZ, bool bPlan);

	/** Until the pages behind a door stop turning */
	void WaitForPages(const TCHAR* DoorId);
	void WalkTo(ESpot To);
	void Deliver(ESpot Spot, float X, float Y, float Z);
	/** Every floor's two days and the way out; -UnchangedClearFloors=3,6 walks only those floors' days and skips the rest */
	void BuildClear();

	/** Which floors the clear run walked and which it skipped, for its last line in the log */
	FString ClearNote;
	void BuildFail();
	void BuildNotebook();
	void BuildModel();
	void BuildMap();
	void BuildPages();
	void BuildKeys();
	void BuildTour();
	/** The floor-3 walk for the dev-log short: the torn pages from a distance, never read */
	void BuildTourPages();
	/** The floor-4 walk for the dev-log short: the east corridor only */
	void BuildTourFloor4();
	/** A walk past one floor's effects for checking them on a recording: floor 5's water, or floor 4's lamps */
	void BuildQa(bool bWater);
	/** Stills for the design notes and the dev log: jumps to a day, stands at fixed spots and saves Saved/Shots/<name>.png */
	void BuildShots(const FString& Which);
	void CycleView(float After);

	/** What the water shows, from well behind the walker: floor 5's rings and swell, then floor 6's reflection that walks ahead */
	void BuildMirrorQa(bool bDeep, bool bWave);
	/** The hint window, one view after another: stills in Saved/Shots/hint_*.png */
	void BuildHintQa();
	void BuildShorts13();
	/** The settings screen, one state after another: stills in Saved/Shots/settings_*.png */
	void BuildSettingsQa();
	void BuildFlowerQa();
	void BuildFloor2LookQa();
	void BuildFloor1LookQa();
	void BuildFloors4To9LookQa();
	void BuildExitSignsQa();
	void BuildBuiltLookQa();
	void BuildDustQa();
	void BuildStairDoorQa();
	void BuildFloor3LookQa();

	/** Floors 7 and 8 as they stand: the yard, the alleys, the stairs between the two, the footsteps and their prints, the bridge */
	void BuildMazeQa();

	/** Stands in front of the stair doors of several floors and of floor 7's stand-in doors: are the signs and numbers on them */
	void BuildSignQa();

	/** The central stairs, lobby to floor 3 and one floor back down, with a look from each landing */
	void BuildStairsQa();

	/** Stands in the middle of floor 5's bar until the water gathers: does the run get to a dead end and back unhurt */
	void BuildShelterQa();

	/** Day 11 on floors 7 and 8: the day's six doors, the way between them found on the plan */
	void BuildAlleysQa();
	/** One day (11 to 13) on floors 7 and 8 from the counter: up the stairs from the lobby or set down at floor 7's stair
	 *  door, the day's doors, back down to the lobby if asked, and the notebook */
	void AddAlleysDay(int32 Day, bool bWalkUp, bool bWalkDown);
	void LogViewLine(const TCHAR* What, const FVector& ViewLocation, const FRotator& ViewRotation) const;
	/** One day (14 or 15) on floor 9 from the counter, ending in the lobby with the office's box handed in */
	void AddFloor9Day(int32 Day);
	/** One day (16 or 17) on floor 10 from the counter. Day 16 ends through the front door; day 17 at the book, or, for the
	 *  clear run (bClear, which also takes no stills), with every box set down and the way out left to the caller */
	void AddFloor10Day(int32 Day, bool bClear);
	/** floor 9, one day (-UnchangedFloor9Day=14 or 15): the manners kept, the photos taken, the office's box handed in */
	void BuildFloor9Qa();
	/** floor 10, one day (-UnchangedFloor10Day=16 or 17): the dark doors lit by the right lamp, the board read once; on
	 *  day 17 the box of one's own carried out with the book. -UnchangedFloor10Break breaks three rules on purpose first */
	void BuildFloor10Qa();
	/** Floor 10: looks at the lamp across from LampDoor on Side and turns it until it faces Door (EStep::TurnLamp) */
	void TurnLampTo(int32 LampDoor, int32 Side, int32 Door);

	/** Saving, in two runs of the level: a new run taken to its second day and left for the title, then picked up from
	 *  the title again. Stills in Saved/Shots/save_*.png. It keeps a save file of its own and deletes it when done */
	void BuildSaveQa();

	/** The reader's sheets: a note, a notice and a torn page. Stills in Saved/Shots/reader_*.png */
	void BuildReaderQa();

	/** The last minutes: the lobby board, the book under it, the company's list on the tablet, the way out */
	void BuildEndingQa();

	/** The tablet's pages, a record moved in the list, and two records read together */
	void BuildTabletQa();
	void BuildSidesQa();
	void Write(const TCHAR* Sentence);

	/** A real press and release sent through Slate, as a mouse would: on a listed record's row ("row"), on its "together" button ("together"),
	 *  or on one of the two buttons that lay out records read together ("mode", Which 0 side by side, 1 one under the other) */
	void ClickUi(const TCHAR* What, const TCHAR* RecordId, int32 Which, float After);

	/** A real drag: the record's row is held, carried to just under another record's row and let go */
	void DragRecord(const TCHAR* RecordId, const TCHAR* BelowRecordId, float After);

	void OpenTablet(AUnchangedPlayerController::ETabletPage Page, float After);
	void ShowTabletPage(AUnchangedPlayerController::ETabletPage Page, float After);
	void ShowTabletFloor(const TCHAR* FloorId, float After);
	void CloseTablet(float After);

	/** 0 move, 1 left button down, 2 left button up, at a place on the desktop */
	void SendPointer(int32 Phase, const FVector2D& At);

	bool bPointerHeld = false;
	float PointerHeldAt = 0.0f;
	FVector2D PointerFrom = FVector2D::ZeroVector;
	FVector2D PointerTo = FVector2D::ZeroVector;
	FVector2D PointerLast = FVector2D::ZeroVector;

	bool RunStep(const FStep& Step, float DeltaTime);
	void Finish(bool bPass, const FString& Why);

	/** Bench mode: a line of frame times every few seconds, so a run shows the LLM's cost before and after it starts */
	void LogFrames(float DeltaTime);
	void Quit();

	AUnchangedPlayerController* GetPlayer() const;

	ESpot Spot = ESpot::Cabin;
	TArray<FStep> Steps;
	int32 Index = 0;
	float StepTime = 0.0f;
	// -UnchangedSpeed=N: the whole game runs N times faster for the bot (never for a person, a recording or Jenkins)
	float Speed = 1.0f;
	bool bSawLit = false;
	bool bSawProbe = false;

	/** Floor 5's swell: the run goes into the nearest dead end when the water gathers, waits there, and walks back to
	 *  where it left off. True while it is at that, and the step it was on waits */
	bool TickShelter(float DeltaTime);
	enum class EShelter : uint8 { None, Going, Waiting, Returning };
	EShelter Shelter = EShelter::None;
	/** Where it left off, then the way to the dead end */
	TArray<FVector2D> ShelterWay;
	int32 ShelterAt = 0;
	float ShelterTime = 0.0f;
	FRotator ShelterView = FRotator::ZeroRotator;
	/** The floor whose water it is hiding from: asked for once, so a moment of standing on no floor does not end the wait */
	FName ShelterFloor;
	/** Swells the run has gone to a dead end for, and whether the step that waits for one has seen it come */
	int32 SwellsMet = 0;
	bool bSurgeSeen = false;
	/** The swell was seen to start, and how long the water has now been still */
	bool bShelterSawSwell = false;
	float ShelterCalm = 0.0f;

	/** The run's own footsteps. Floor 3: when they sound of grass it walks into the central stairwell and back to where
	 *  it left off. Floor 4: when they stop sounding it walks back the way it came, waits for them, and goes on. True
	 *  while it is at either, and the step it was on waits */
	bool TickFootsteps(float DeltaTime);
	enum class EFootsteps : uint8 { None, Going, Waiting, Returning };
	EFootsteps Footsteps = EFootsteps::None;
	/** Where it left off, then the way to where the sound is put right */
	TArray<FVector2D> FootstepsWay;
	int32 FootstepsAt = 0;
	float FootstepsTime = 0.0f;
	FRotator FootstepsView = FRotator::ZeroRotator;
	/** The way it was last walking, for knowing which way is back */
	FVector2D LastWalkDir = FVector2D::ZeroVector;
	/** The detour under way is the step back from silence, not the walk to the stairwell */
	bool bFootstepsSilent = false;
	bool bSawPages = false;

	/** A step that only waits: for a time, or for a door to be safe. A detour that ends on one goes back to the look before it */
	static bool IsWaitingStep(EStep Type)
	{
		return Type == EStep::Wait || Type == EStep::WaitDoorSafe || Type == EStep::WaitShoesIn || Type == EStep::WaitDark || Type == EStep::WaitLit
			|| Type == EStep::WaitPages || Type == EStep::WaitQuiet || Type == EStep::WaitReplyEnd;
	}

	/** The view comes round to where it looked before a detour: turned, not set */
	bool TurnBackTo(const FRotator& View, float DeltaTime);

	/** Before a detour: the tablet shut, a sheet being read put away, the camera down, a record half photographed let go */
	void PutThingsAway();

	/** The clear run looks at what hangs on the walls and lies on the floors as it walks past, as the company asks: it
	 *  stops, turns to the record, reads the first few of a day where they are, photographs it and walks on. Nothing
	 *  about a record is written into the route: the run finds whatever the floor has today. True while it is at that */
	bool TickRecords(float DeltaTime);
	enum class ERecordPhase : uint8 { None, Turn, Aim, Read, Raise, Shoot };
	ERecordPhase RecordPhase = ERecordPhase::None;
	TWeakObjectPtr<AUnchangedInteractable> RecordActor;
	float RecordTime = 0.0f;
	float RecordReadSeconds = 0.0f;
	/** The one in hand is nailed to the wall (floors 7 and 8): read, and not photographed */
	bool bRecordNailed = false;
	float RecordScanIn = 0.0f;
	/** Floor 10: seconds until the next press of E on the lamp being turned */
	float LampPressIn = 0.0f;
	/** How often each was stopped for today: twice at most, photographed or not */
	TMap<TWeakObjectPtr<AUnchangedInteractable>, int32> RecordsTried;
	/** How many it has read where they hang today; the rest are read on the tablet */
	int32 RecordsReadToday = 0;
	int32 RecordsDay = 0;

	/** On a floor, by the board: the tablet's records page, two of what was photographed opened and read */
	void PeekRecords(int32 FloorNumber);

	/** In the lobby with the round done: the day's records read on the tablet, two sentences written in the notebook
	 *  and judged, the first of them kept in the rulebook. bLayOut: two records are also set to be read together.
	 *  Wrong: a third sentence, one the day's own deliveries contradict, struck out once the tablet has said so */
	void Review(int32 FloorNumber, const TCHAR* First, const TCHAR* Second, bool bLayOut, const TCHAR* Wrong = nullptr);

	/** Seconds the run has stood looking at the green lamp of floors 7 and 8 that is lit now */
	float GreenWaited = 0.0f;
	/** Where the run has walked, a point every half metre: the way it came is where it looks when steps follow */
	TArray<FVector> WalkedBack;

	/** A way round a blinking green lamp, worked out in a walk and put in front of it once that step has returned */
	TArray<FVector> Detour;
	/** How many of the walks from the present one the way round stands in for (0: it is walked before the present one) */
	int32 DetourReplaces = 0;
	int32 DetourFloor = 0;
	/** Floors 7 and 8: steps were coming a moment ago; and the walks last looked over for prints and for a blinking lamp */
	bool bStepsWereComing = false;
	int32 PrintsCheckedAt = -1;
	int32 BlinkCheckedAt = -1;
	/** Another way for the alley walk in hand (every walk on Floor from the present one on), keeping off the cells Blocked names */
	bool RerouteAlleyWalk(int32 Floor, const FVector& Here, TFunctionRef<bool(FIntPoint)> Blocked, const TCHAR* Why, const TSet<FIntPoint>* Printed = nullptr);
	bool bDetoured = false;
	bool bDone = false;
	bool bRecording = false;

	/** Tablet steps a recording went past because it could not find them (a check run fails on the first instead) */
	int32 SkippedUiSteps = 0;

	/** How long the run has stood still for the current blackout */
	float BlackoutWait = 0.0f;

	/** Walking up and down before prints that cannot be got round (floors 7 and 8): since when, between which two
	 *  points, which way now, and the step it was first logged and given up on */
	double PaceHeldSince = -1.0;
	FVector PaceNear = FVector::ZeroVector;
	FVector PaceFar = FVector::ZeroVector;
	bool bPaceToFar = false;
	int32 PaceNowhereAt = -1;
	bool bPaceGaveUp = false;

	/** A press on a tablet row: the step its list was last turned for and when, and the step its picture was saved for */
	int32 PressTurnedAt = -1;
	float PressTurnedTime = 0.0f;
	int32 PressShotAt = -1;

	/** A record dragged in the tablet: when its list was turned, and the step its picture was saved for */
	float DragTurnedTime = -1.0f;
	int32 DragShotAt = -1;

	TArray<float> FrameMs;
	float FrameWindow = 0.0f;
	FTimerHandle QuitTimer;
};
