// ProjectUnchanged - the villa, built from cells: the lobby, six floors on one plan, two floors of alleys, the stairs

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UnchangedVilla.generated.h"

class UMaterialInterface;
class AUnchangedDeliveryDoor;
class UPointLightComponent;
class UUnchangedDeliverySubsystem;
class APawn;
class UMaterialInstanceDynamic;
class AUnchangedStairDoor;
class AUnchangedExplorerNote;
class UClass;
class APlayerStart;
class APlayerController;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class USoundAttenuation;

struct FUnchangedFloorMapRoom
{
	int32 Room = 0;
	FVector2D Location = FVector2D::ZeroVector;

	/** The way the door faces, into the corridor */
	float Yaw = 0.0f;
};

/** A delivery floor's layout in building units, for anything that draws it */
struct FUnchangedFloorMap
{
	TArray<FBox2D> Corridors;
	TArray<FBox2D> Stairs;
	TArray<FUnchangedFloorMapRoom> Rooms;
	FVector2D Elevators = FVector2D::ZeroVector;

	/** Where the plan hangs on the wall */
	FVector2D Posted = FVector2D::ZeroVector;
};

/**
 *  Builds the first vertical slice in code so any empty level can host it.
 *  Floors are stacked StoreyHeight apart in Z and connected by the elevators and two stairwells.
 *  Placed in a map, it also draws the layout in the editor: rooms without ceilings under an outdoor light, parts as labelled markers.
 *  That preview is rebuilt by the editor and never saved; the real parts only exist in play.
 */
UCLASS()
class PROJECTUNCHANGED_API AUnchangedVilla : public AActor
{
	GENERATED_BODY()

public:

	/** Delivery floors all share one plan */
	static FUnchangedFloorMap GetFloorMap(int32 FloorNumber = 0);

	/** Storeys are this far apart. The corridors of floors 5 and 6 lie below their storeys, a step and four steps down */
	static constexpr float StoreyHeight = 340.0f;
	static constexpr float SinkOfFloor(int32 FloorNumber) { return FloorNumber == 5 ? 36.0f : FloorNumber == 6 ? 72.0f : 0.0f; }
	static constexpr float StoreyZ(int32 FloorNumber) { return StoreyHeight * (FloorNumber - 1); }

	/** The height of a floor's corridor: what is walked on. The bot's routes and the building agree by asking here */
	static constexpr float DeckZ(int32 FloorNumber) { return StoreyZ(FloorNumber) - SinkOfFloor(FloorNumber); }

	/** A stair flight is this wide: two can pass on it and no more. The wells are wider than two flights; what is left over is wall */
	static constexpr float StairFlightWidth = 135.0f;

	/** The middle of a stair flight, across the well: the flight that goes up from a door's landing (bUp) or the one beside it,
	 *  which comes up to that landing from the floor below. X in the central well, Y in the east one. The bot walks the flights by asking here */
	static float StairLane(bool bEast, bool bUp);

	/** One of the nine doors every floor has, 1 to 9: where it stands on the plan and the way it faces */
	static bool GetDoorSpot(int32 Room, FVector2D& OutSpot, float& OutYaw, int32 FloorNumber = 0);

	/** Every exit sign as built: X, Y and the floor's deck in the location, the way it faces in the yaw. The qaexits bot
	 *  stands in front of each one */
	TArray<FTransform> ExitSignSpots;

	/** Floor 5's swell: is a place on the plan out of its way. The four dead ends at the tips of the wings are, and the
	 *  stairwells behind their doors. The water's own picture, who it catches and where the run takes cover agree by asking here */
	static bool IsOutOfSurge(const FVector2D& Spot);

	/** How far the swell has to run to a place from where it starts, along the corridors (cm) */
	static float SurgePathTo(const FVector2D& Spot);

	/** Swings every stair door open at once. In play the doors unlock instead and the player opens them */
	void OpenStairDoors();

	AUnchangedVilla();

	/** Spawns geometry, lights and interactables. Safe to call more than once. */
	void Build();

	APlayerStart* GetLobbyStart() const { return LobbyStart; }

	/** Lights stutter for a while, then settle at EndScale of their normal brightness */
	void FlickerLights(float Seconds, float EndScale);

	/** Unlocks the stair doors of floors 7 and 8 and puts the player at that floor's way in (Unchanged.Maze) */
	void DebugOpenMaze(int32 FloorNumber);

	/** Puts the player in floor 10's elevator hall (Unchanged.Line) */
	void DebugGoToLine();

	/** The footsteps next come once this many metres have been walked on floors 7 and 8 (Unchanged.MazeWalk) */
	void DebugSetMazeWalk(float Metres) { MazeNextWalk = Metres * 100.0f; }

	/** The footsteps come now, whatever has been walked and however lately they last came (Unchanged.MazeStepsNow) */
	void DebugMazeStepsNow() { MazeNextWalk = 0.0f; MazeQuietUntil = 0.0; }

	/** Seconds the footsteps of floors 7 and 8 have been coming up behind; negative while nothing follows */
	float GetMazeFollowTime() const { return MazeFollowTime; }

	/** The newest prints of floors 7 and 8, the ones not to be walked back over, in the world */
	TArray<FVector> GetMazeFreshPrints() const;

	/** Whether the alley cell at a place in the world has its lamp out today. Floor 7: a look back from there stops nothing */
	bool IsMazeDarkAt(const FVector& World, int32 Floor) const;

	/** A lamp of floors 7 and 8 is green now: where it hangs, in the world */
	bool GetMazeGreen(FVector& OutLocation) const;

	/** The green lamp lit now is one that blinks (floor 8): it is gone round, not looked out */
	bool IsMazeGreenBlinking() const { return MazeGreen != INDEX_NONE && bMazeGreenBlinks; }

	/** The next green lamp comes on once this many metres have been walked on floors 7 and 8 (Unchanged.MazeGreenWalk) */
	void DebugSetMazeGreenWalk(float Metres) { MazeGreenNextWalk = Metres * 100.0f; }

protected:

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Running in the editor viewport rather than in a game */
	bool IsPreview() const { return GetWorld() && !GetWorld()->IsGameWorld(); }

	UPROPERTY(EditAnywhere, Category="Villa")
	TObjectPtr<UMaterialInterface> WallMaterial;

	UPROPERTY(EditAnywhere, Category="Villa")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY()
	TObjectPtr<APlayerStart> LobbyStart;

	/** Fixed exposure: the template's auto exposure brightened the corridor back up */
	UPROPERTY(EditAnywhere, Category="Villa")
	float ExposureBias = 0.8f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> Lights;

	TArray<float> LightIntensities;
	/** Floor 3 fluorescent surfaces follow the actual blackout, including their glow. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> FloorThreeTubeMaterials;
	/** Floor 3 fittings: the point at the diffuser and the downward tube, per unit of a fixture's strength */
	static constexpr float FloorThreeGlowShare = 0.35f;
	static constexpr float FloorThreeTubeShare = 2.2f;
	/** The air of the floor the worker is on: dust on the dry floors, mist over the water. One height fog, set per floor
	 *  (a height fog is world-wide, so only one is shown at a time), and the lens look that goes with it.
	 *  UnchangedVillaAtmosphere.cpp */
	UPROPERTY(Transient)
	TObjectPtr<class UExponentialHeightFogComponent> FloorAir;
	int32 FloorAirFloor = -1;
	UPROPERTY(Transient)
	TObjectPtr<class UPostProcessComponent> FloorLens;
	/** Motes of dust (or droplets over the water) drifting round the worker on floors 3, 4, 5 and 10 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UNiagaraComponent>> FloorMotes;
	static int32 DustLook();
	void PlaceFloorMotes(const APawn* Pawn, int32 Floor);
	void RefreshFloorAir(int32 Floor);

	/** The floor each entry of Lights belongs to */
	TArray<int32> LightFloors;

	/** Per light: 1 normally, 0 for a corridor lamp that has gone out on a floor that counts its lamps */
	TArray<float> LightLampFactors;

	/** Per floor: its corridor lamps as indices into Lights, the first to go out first; the last ones are nearest the stair doors */
	TMap<int32, TArray<int32>> FloorLamps;

	/** Per floor: how many of its lamps are out right now, so the lights are only touched when that changes */
	TMap<int32, int32> FloorLampsOut;

	/** Lights of the lit stairwell: a floor's blackouts and lamp counts are the corridor's business, not theirs */
	TSet<int32> StairLights;

	/** One floor's lamps blinking out how many are left */
	struct FLampBlink
	{
		int32 LastLit = -1;
		int32 Left = 0;
		float Time = 0.0f;
	};
	TMap<int32, FLampBlink> LampBlinks;

	/** The green lights over the stair doors; they stay on when everything else is out */
	TSet<int32> ExitLights;

	/** Where AddLight files the lights it makes */
	int32 LightBuildFloor = 1;

	FTimerHandle FloorLightTimer;
	FTimerHandle FlickerTimer;
	FTimerHandle NeonTimer;

	/** Glowing material slots of the neon signs, which sign each belongs to, and its normal strength */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> NeonMaterials;
	TArray<int32> NeonMaterialSign;
	TArray<float> NeonMaterialStrength;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> NeonLights;
	TArray<float> NeonLightStrength;
	/** Sign spill follows floor visibility, not corridor power or the darkness rule. */
	TArray<int32> NeonLightFloors;

	/** Per sign: chance to stutter each tick, and until when it is out */
	TArray<float> NeonFlicker;
	TArray<double> NeonOutUntil;
	float LightScale = 1.0f;

	/** Per floor: 1 normally, near 0 while that floor's corridor lights are out */
	TMap<int32, float> FloorLightFactors;
	float FlickerEndScale = 1.0f;
	double FlickerEndTime = 0.0;

	bool bBuilt = false;

	void TickFlicker();
	void ApplyLightScale(float Scale);
	void AddPostProcess();

	/** Adds an axis-aligned box given its center and full size in cm, relative to the villa */
	void AddBox(const FVector& Center, const FVector& Size, UMaterialInterface* Material, const FRotator& Rotation = FRotator::ZeroRotator);

	/** A modelled piece standing at Location (its origin is on the floor); false when the asset is missing */
	UStaticMeshComponent* AddArt(const TCHAR* MeshPath, const FVector& Location, float Yaw, bool bCollide = true, float Roll = 0.0f);

	/** A flyer or sticker from /Game/Unchanged/Art by name, centred at Location, tilted by Roll; never blocks */

	/** A glowing sign from /Game/Unchanged/Art by name with a coloured light in front; FlickerChance per tick, 0 = steady */
	void AddNeon(const TCHAR* Name, const FVector& Location, float Yaw, const FLinearColor& Glow, float Candelas, float FlickerChance, float Scale = 1.0f);

	/** The green sign over a stair door: on the wall between the door's top and the ceiling, in the middle of the door.
	 *  DoorFoot is the middle of the doorway on the floor the door stands on, a centimetre out from the wall; Ceiling is above that floor */
	void AddExitSign(const FVector& DoorFoot, float Yaw, float Ceiling, float FlickerChance);

	/** The floor's number inside a stairwell, over the door: both flights that arrive at a landing face that wall.
	 *  Landing is the height the floor's stair landings stand at. The ground floor has no such sign made */
	void AddStairFloorSign(bool bEast, int32 FloorNumber, const FVector& Landing);

	void TickNeon();

	/** The lobby's floor, ceiling and walls, with the entrance opening */
	void AddLobbyRoom();

	void AddLight(const FVector& Location, float Intensity, const FLinearColor& Color, float Radius = 900.0f, bool bShadows = true);

	/** Stand-in for a part in the editor: its shape plus a name above it */
	void AddMarker(UClass* Class, const FVector& Location, float Yaw, const FString& Label);

	/** Yellow text for the editor; the default font has no Hangul, so keep it ASCII */
	void AddLabel(const FTransform& Frame, const FString& Text, float WorldSize);

	/** Lights the whole building from outside for the editor */
	void AddPreviewLighting();

	/** The preview goes away with the next construction run; nothing here reaches the saved map */
	template<class T>
	T* MakeComponent()
	{
		T* Component = NewObject<T>(this, NAME_None, RF_Transient);
		if (IsPreview())
		{
			Component->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		}
		return Component;
	}

	/** A delivery floor. Every floor shares one plan; the tutorial floor is bright so the plan can be learned */
	void BuildFloor(int32 FloorNumber, bool bBright);
	/** Floor 2's finish; floor 9 (floor 2's plan again, familiar so that only the tablet is wrong) wears the same */
	void BuildFloorTwoFinish(const FVector& Up, int32 FloorNumber = 2);
	void BuildFloorTwoLights(const FVector& Up);
	void BuildFloorThreeLights(const FVector& Up);
	void BuildFloorThreeFinish(const FVector& Up);

	/** Floor 10: one corridor straight out of the elevator hall, nine doors, a locked stair door on its end wall */
	void BuildLineFloor(int32 FloorNumber);

	/** Floor 10's lamps over its doors, as indices into Lights, in door order */
	TArray<int32> LineLamps;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LinePanels;
	/** Floor 10's one work lamp on the bare concrete, standing on the floor a stretch past where the finish stops */
	TObjectPtr<UPointLightComponent> LineWorkLamp;
	TArray<TObjectPtr<UStaticMeshComponent>> LineWorkLampStand;
	void BuildFloorTenLook(const FVector& Up);
	void PlaceLineWorkLamp(int32 Stretch);
	static float LineLampShareOf(int32 Lamp);

	/** Floor 10's finish stops part of the way along the corridor, and the bare part is longer on its second day. The
	 *  pieces of its shell, the stretch (door) each belongs to, and whether it is floor */
	void RefreshLineFinish(int32 Day);
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LineParts;
	TArray<int32> LinePartStretch;
	UPROPERTY(Transient) TArray<TObjectPtr<AUnchangedDeliveryDoor>> LineFloorDoors;
	TArray<bool> LinePartIsFloor;
	TArray<bool> LinePartIsCeiling;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LineFinishEdge;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LineSkirting;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> LineDoorGuards;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LineRaw;
	int32 LineFinished = -1;

	/** Floors 7 and 8: alleys a metre wide from UnchangedMaze's plans, with stand-in shapes for everything not made yet */
	void BuildMazeFloor(int32 FloorNumber);

	/** A plain coloured surface for stand-in shapes */
	UMaterialInstanceDynamic* MakeTint(const FLinearColor& Color);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Tints;

	/** Footsteps come up behind in the alleys of floors 7 and 8. Looking back stops them and shows the prints; not looking costs a flower */
	void TickMaze(UUnchangedDeliverySubsystem* Delivery, const APlayerController* PC, const APawn* Pawn, int32 Lowest, int32 Highest);
	void StopMazeFollower();

	/** Prints along the way the player came, ending Gap behind where the player stands (Local, relative to the villa) */
	void LayMazePrints(const FVector& Local, float Gap, float Aside = 0.0f);

	/** Where on the way the player came lies Distance back from Local */
	FVector MazeBehind(const FVector& Local, float Distance) const;

	/** Where the player has walked on floors 7 and 8, a point every half metre, the newest last; relative to the villa */
	TArray<FVector> MazeTrail;

	/** Walked there since the footsteps last came, and how much it takes before they come again */
	float MazeWalked = 0.0f;
	float MazeNextWalk = 3500.0f;

	/** Seconds the footsteps have been coming; negative while nothing follows */
	float MazeFollowTime = -1.0f;

	/** Seconds the player has looked back while the footsteps come, added up: a look away and back again goes on counting */
	float MazeLookTime = 0.0f;
	/** Behind the player as they faced when the footsteps began: turning round to it is looking back too, wherever the way
	 *  walked lies */
	FVector2D MazeFollowBack = FVector2D::ZeroVector;
	double MazeQuietUntil = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MazeSteps;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> MazeAttenuation;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MazePrints;

	/** The right boots of MazePrints (the art is one model per foot) */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MazePrintsRight;

	/** The prints the follower leaves (LayMazePrints), one pair of components to a laying, and when each was laid. They
	 *  wear off the floor MazePrintSeconds later, and once worn off they are no longer the newest prints (MazeFresh) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> MazePrintBatches;
	TArray<double> MazePrintBatchAt;
	double MazeFreshAt = -1.0;
	// short: a wrong turn is waited out in a few breaths, not half a minute
	static constexpr double MazePrintSeconds = 10.0;
	void ClearMazePrintBatches();

	/** Lays one print: a left boot in Left, a right one in Right, which is made like Left the first time it is needed */
	void AddMazePrint(UInstancedStaticMeshComponent* Left, TObjectPtr<UInstancedStaticMeshComponent>& Right, const FTransform& Where, bool bRightFoot);

	/** Floors 7 and 8: now and then one of the alley's own lamps ahead turns green. Looked at, it goes out; walked under
	 *  and left lit behind, it costs a flower (Docs/기획/확정_정리.md, "초록 불") */
	void TickMazeGreen(UUnchangedDeliverySubsystem* Delivery, const APlayerController* PC, const FVector& Local, int32 Floor, bool bOnGround);
	void PutOutMazeGreen();

	struct FMazeLamp
	{
		int32 Floor = 0;
		/** Into Lights */
		int32 Light = INDEX_NONE;
		/** Relative to the villa */
		FVector Location = FVector::ZeroVector;
	};
	TArray<FMazeLamp> MazeLamps;

	/** Floors 7 and 8, set each morning: floor 7's lamps that are out, the stair prints have gone up, and the like */
	void StartMazeDay(int32 Day);
	/** Floor 7's chalk letters, on the walls of the left-hand round from the central stair door */
	void LayChalk(const FVector& Up);
	/** Floors 7 and 8: the management's house-number plates at the alleys' Ts and floor 7's yard mouths (HouseSigns) */
	void LayHouseSigns(int32 FloorNumber, const FVector& Up);
	/** Floor 8: the lamp lit every day on the way to 807 (into MazeLamps), and 11조's letter under it */
	int32 MazeFixedGreen = INDEX_NONE;
	bool bMazeFixedLitToday = false;
	UPROPERTY(Transient)
	TObjectPtr<AUnchangedExplorerNote> MazeGreenNote;

	/** The nail of the note about yesterday, seen from day 12 when the note is */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MazeMemoNail;
	void LayStairPrints(int32 Which);
	bool IsMazeDark(const FVector& Local, int32 Floor) const;
	void TickDoorPrints(UUnchangedDeliverySubsystem* Delivery, const FVector& Local, int32 Floor);
	int32 MazeDay = 0;
	/** Into Lights */
	TSet<int32> MazeDarkLights;
	/** Into UnchangedMaze::InnerStairs */
	int32 MazePrintedStair = INDEX_NONE;
	int32 MazeLastGround = 0;
	bool bMazeClimbingPrinted = false;
	/** The stair between the floors the player is on, and the last one floor 8 was come up to by */
	int32 MazeOnStair = INDEX_NONE;
	int32 MazeCameUpStair = INDEX_NONE;
	bool bMazeBridgeJudged = false;
	/** Floor 8: how long the eyes have been down over the opening from the bridge */
	float MazeLookingDown = 0.0f;
	/** Floor 8: seconds the player has been running in the alleys without a break, and whether they have heard it */
	/** Floor 7's shortcut: the cell of it the player stepped into first, while they are in it */
	FIntPoint MazeShortcutEntry = FIntPoint(-1, -1);
	/** The green lamp lit now blinks (floor 8), and how many have today */
	bool bMazeGreenBlinks = false;
	int32 MazeBlinksToday = 0;
	/** The newest prints, relative to the villa, and how far the player has just walked back on them */
	TArray<FVector> MazeFresh;
	/** which way each of MazeFresh's prints was walked: going against it is going back */
	TArray<FVector2D> MazeFreshDir;
	float MazeBackOnPrints = 0.0f;
	/** The prints were in two rows: when the second comes, and whether the one coming is it */
	double MazeSecondAt = -1.0;
	bool bMazeSecond = false;
	bool bMazeLookedInDark = false;
	FString MazeDoorPrintsKey;
	TSet<FName> MazeDoorPrintsNear;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MazeDoorPrints;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MazeDoorPrintsRight;

	/** Into MazeLamps; INDEX_NONE while none is green */
	int32 MazeGreen = INDEX_NONE;
	float MazeGreenStare = 0.0f;
	/** The player has been under it; how far past it they have walked since */
	bool bMazeGreenUnder = false;
	float MazeGreenWalked = 0.0f;
	float MazeGreenNextWalk = 4000.0f;
	/** Lamps lit today, and the day they were counted for */
	int32 MazeGreensToday = 0;
	int32 MazeGreenDay = 0;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MazeGreenBulb;

	/** Unchanged.Maze was used: the stair doors of floors 7 and 8 are unlocked */
	bool bMazeOpen = false;

	/** Closes a span of cells along X or Y, leaving a 1.1m opening in the middle */
	void AddDoorway(int32 Start, int32 End, int32 Line, float Height, const FVector& Up, bool bAlongX = true, float Sill = 0.0f, UMaterialInterface* Finish = nullptr);

	/** One storey of the central stairwell, or of the east one behind the exit */
	void BuildStairLevel(bool bEast, const FVector& Up, bool bBottom, bool bTop, UMaterialInterface* LandingFinish = nullptr);
	/** Boards and hazard tape across the foot of a flight nobody is to go up */
	void AddStairBarricade(const FVector& Mouth, const FVector& Across, const FVector& Into, float Width);

	/** The way from the lobby into the stairwell */
	void BuildStairFoyer();

	/** Hinge at Location; the door runs along local +Y and swings by Swing degrees */
	void AddStairDoor(const FVector& Location, float Yaw, float Swing, bool bEast = false);

	void RefreshStairDoors();

	UPROPERTY(Transient)
	TArray<TObjectPtr<AUnchangedStairDoor>> StairDoors;

	/** The day the stair doors were last shut for */
	int32 StairDoorsDay = 0;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class AUnchangedNoticeBoard>> LatePostedBoards;
	bool bStairDoorsRead = false;

	/** The floor each stair door is on */
	TArray<int32> StairDoorFloors;

	/** Whether each stair door is the east stairwell's */
	TArray<bool> StairDoorEast;

	/** Last direction the player moved along a stair flight: +1 along the well, -1 against it */
	float StairTravelSign = 0.0f;

	FDelegateHandle StateHandle;
	FDelegateHandle DayHandle;

	/** Bound to the start of every day, a restarted one included */
	void ShutStairDoors(const FString& PlayerId, int32 Day);

	/** StairSill: how far the corridor lies below the stair landings; their doorways open that much above the corridor floor */
	void BuildFloorShell(const FVector& Up, float StairSill = 0.0f);

	/** Landing: the height of the floor's stair landings, which is not the corridor's on the flooded floor */
	void BuildFloorLights(const FVector& Up, bool bBright, const FVector& Landing);

	/** The stairwell that starts at the lobby is lit on every level; the one behind the east exit has no light of its own */
	void AddStairLights(const FVector& Landing);

	/** Only the floors the player is on stay lit: stacked floors would otherwise pile their lights onto the same pixels */
	void RefreshFloorLights();

	/** Doors, the shoes before them and the shoe that strayed look their own state up several times a second. Only those
	 *  on the floors from Lowest to Highest go on doing it: the rest are behind shut stair doors, where nobody sees them */
	void RefreshFloorParts(int32 Lowest, int32 Highest);

	/** Those parts and the floor each stands on */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> FloorParts;
	TArray<int32> FloorPartFloors;

	/** The floors whose parts are looking now; nothing has been switched off before the player first stands somewhere */
	FIntPoint FloorPartsLive = FIntPoint::ZeroValue;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> WaterMaterial;

	/** Water, sills, ripples and drifting boxes of a floor whose corridor stands in water */
	void BuildFloodedFloor(int32 FloorNumber);

	/** The water rises and falls, ripples come and go under doors, and whoever walks in it wades */
	void RefreshWater(UUnchangedDeliverySubsystem* Delivery, APawn* Pawn, const FString& PlayerId);

	/** The pieces of each flooded floor's surface, and the floor each lies on */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMeshComponent>> WaterPlanes;
	TArray<int32> WaterPlaneFloors;

	/** One material for every piece of water, so a ring started on one piece runs on across its neighbours */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WaterSurface;

	/** Rings where the player wades: M_Water draws the last StepRingCount of them (its Ring0.. parameters) */
	static constexpr int32 StepRingCount = 6;
	int32 NextStepRing = 0;
	double LastStepRingSeconds = -100.0;

	/** The floor a swell runs on; 0 when no floor has one */
	int32 SurgeFloor = 0;
	bool bSurgeShown = false;
	/** How far the water has gathered for the next swell, as the material was last told (its SurgeGather) */
	float SurgeGatherShown = 0.0f;
	/** M_Water has been told where the walker stands (its Wader) */
	bool bWaderShown = false;
	/** How much the surface's slope pushes what the water shows about (M_Water's MirrorBend): less once the walker has stood still a moment */
	float MirrorBendShown = 0.08f;
	/** How far the swell's front had come from the middle of the bar last frame, so nobody it passed between two frames is missed */
	float SurgeCrestSeen = 0.0f;

	/** The second, higher lines on a rising floor's walls; shown from the day the content says */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SecondLines;

	/** What the water shows: a camera under the surface draws the corridor each frame and the water's material lays the
	 *  picture over itself. Everything standing above the water is in it, the walker too */
	UPROPERTY(Transient)
	TObjectPtr<class UUnchangedWaterMirrorComponent> WaterMirror;
	int32 WaterMirrorFloor = 0;

	/** Keeps what lies under the surface out of the picture: the floor itself and every storey below would stand in the way */
	void HideFromWaterMirror(float SurfaceZ);

public:
	/** Writes the mirror camera's picture to Saved/Shots/<Name>.hdr, to see what the water is being shown (Unchanged.MirrorDump) */
	void DumpWaterMirror(const FString& Name) const;

protected:

	/** Per door that can ripple: the foot of the door the rings spread from (relative to the villa), the door, its floor, and how strong the rings are now */
	TArray<FVector> RippleSpots;
	TArray<FName> RippleDoors;
	TArray<int32> RippleFloors;
	TArray<float> RippleStrengths;

	/** A yellow line along the top of each sill: bright while the sill is dry, dull once the water is over it */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> MarkMaterial;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SillMarks;
	TArray<FName> SillMarkDoors;
	TArray<int8> SillMarkStates;

	/** World-relative height of a floor */
	FVector FloorUp(int32 FloorNumber) const { return FVector(0.0f, 0.0f, StoreyHeight * (FloorNumber - 1)); }

	/** Where a floor's corridor floor is: the flooded floor's lies below its stair landings, so its water stays in */
	FVector FloorDeck(int32 FloorNumber) const;

	/** Returns null in the editor, where the part is only marked */
	template<class T>
	T* SpawnPart(const FVector& Location, float Yaw, const FString& Label = FString())
	{
		if (IsPreview())
		{
			AddMarker(T::StaticClass(), Location, Yaw, Label);
			return nullptr;
		}

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return GetWorld()->SpawnActor<T>(GetActorTransform().TransformPosition(Location), FRotator(0.0f, Yaw, 0.0f) + GetActorRotation(), Params);
	}
};
