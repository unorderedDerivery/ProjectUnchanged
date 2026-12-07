#include "Misc/AutomationTest.h"
#include "Unchanged/UnchangedInteractables.h"
#include "Unchanged/UnchangedDeliverySubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/PlayerController.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedElevatorLandingTest, "ProjectUnchanged.Delivery.ElevatorLandings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedElevatorLandingTest::RunTest(const FString& Parameters)
{
	UWorld* W = UWorld::CreateWorld(EWorldType::Game, false, TEXT("ElevatorLandingTestWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(W);
	W->InitializeActorsForPlay(FURL());
	auto* D = W->GetSubsystem<UUnchangedDeliverySubsystem>();
	D->SetProcedureChecks(false);
	int32 HallChimes = 0;
	const FDelegateHandle SoundListener = D->OnReaction.AddLambda([&HallChimes](const FString&, EUnchangedReaction Reaction, FName)
	{
		if (Reaction == EUnchangedReaction::Elevator) ++HallChimes;
	});
	auto* PC = W->SpawnActor<APlayerController>();
	auto* Pawn = W->SpawnActor<ADefaultPawn>();
	PC->Possess(Pawn);
	Pawn->SetActorLocation(FVector(250,0,90));
	auto* West = W->SpawnActor<AUnchangedElevatorCabin>(); West->Setup(2,0);
	auto* East = W->SpawnActor<AUnchangedElevatorCabin>(FVector(0,500,0),FRotator::ZeroRotator); East->Setup(2,1);
	const auto Advance = [](AUnchangedElevatorCabin* Cabin, float Seconds)
	{
		for (int32 i=0;i<FMath::RoundToInt(Seconds*10);++i) Cabin->Tick(.1f);
	};
	TestFalse(TEXT("west starts shut"),West->AreDoorsOpen());
	TestFalse(TEXT("east starts shut"),East->AreDoorsOpen());
	TestTrue(TEXT("hall call accepted"),West->CallFromHall(PC));
	TestEqual(TEXT("opening from a hall call plays one chime"),HallChimes,1);
	TestTrue(TEXT("repeat call during opening accepted"),West->CallFromHall(PC));
	TestEqual(TEXT("repeat call during opening does not ring twice"),HallChimes,1);
	Advance(West,1.5f);
	TestTrue(TEXT("called car opens"),West->AreDoorsOpen());
	TestTrue(TEXT("call while open accepted"),West->CallFromHall(PC));
	TestEqual(TEXT("a call to an already open car does not ring"),HallChimes,1);
	TestFalse(TEXT("unused car remains shut"),East->AreDoorsOpen());
	Pawn->SetActorLocation(FVector(110,0,90)); Advance(West,10);
	TestTrue(TEXT("doorway occupancy holds doors open"),West->AreDoorsOpen());
	Pawn->SetActorLocation(FVector(250,0,90)); Advance(West,5.2f);
	Pawn->SetActorLocation(FVector(110,0,90)); Advance(West,1.5f);
	TestTrue(TEXT("entering a closing doorway reopens it"),West->AreDoorsOpen());
	Pawn->SetActorLocation(FVector(0,0,90)); Advance(West,10);
	TestTrue(TEXT("occupied car stays open for reading the notice"),West->AreDoorsOpen());
	Pawn->SetActorLocation(FVector(250,0,90)); Advance(West,8);
	TestFalse(TEXT("empty car closes"),West->AreDoorsOpen());
	TestTrue(TEXT("empty closing does not start a trip"),West->IsIdle());
	Advance(West,15); TestFalse(TEXT("empty car stays shut afterwards"),West->AreDoorsOpen());
	TestTrue(TEXT("closed car can be called again"),West->CallFromHall(PC));
	TestEqual(TEXT("a new opening rings once again"),HallChimes,2);
	Advance(West,1.5f);
	TestTrue(TEXT("repeat call opens normally"),West->AreDoorsOpen());
	Pawn->SetActorLocation(FVector(0,0,90)); West->PressDoorButton(false,PC); Advance(West,1.5f);
	TestFalse(TEXT("close button closes without travelling"),West->AreDoorsOpen());
	TestTrue(TEXT("closed occupied car remains idle"),West->IsIdle());
	West->PressDoorButton(true,PC); Advance(West,1.5f);
	TestTrue(TEXT("open button releases the closed car"),West->AreDoorsOpen());
	Pawn->SetActorLocation(FVector(250,0,90));
	D->DebugSkipToDay(UUnchangedDeliverySubsystem::GetPlayerId(PC),5);
	West->Setup(7,0); West->Tick(.1f);
	TestTrue(TEXT("out of service still seals landing"),West->IsSealed());
	TestFalse(TEXT("calling cannot bypass the seal"),West->CallFromHall(PC));
	Advance(West,2); TestFalse(TEXT("sealed car stays shut"),West->AreDoorsOpen());
	// DebugSkipToDay moves forward only. Check recovery after the sealed day.
	D->DebugSkipToDay(UUnchangedDeliverySubsystem::GetPlayerId(PC),11); D->SetDoubleChimeChance(1);
	West->Tick(.1f);
	TestTrue(TEXT("running day permits hall call"),West->CallFromHall(PC)); Advance(West,1.5f);
	TestEqual(TEXT("hall call did not consume the double-chime arrival"),D->ArriveByElevator(7),2);
	D->OnReaction.Remove(SoundListener);
	GEngine->DestroyWorldContext(W); W->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedElevatorAutoBoardingTest, "ProjectUnchanged.Delivery.ElevatorAutoBoarding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedElevatorAutoBoardingTest::RunTest(const FString& Parameters)
{
    UWorld* W = UWorld::CreateWorld(EWorldType::Game, false, TEXT("ElevatorAutoBoardingTestWorld"));
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.SetCurrentWorld(W);
    W->InitializeActorsForPlay(FURL());
    auto* D = W->GetSubsystem<UUnchangedDeliverySubsystem>();
    D->SetProcedureChecks(false);
    auto* PC = W->SpawnActor<APlayerController>();
    auto* Pawn = W->SpawnActor<ADefaultPawn>();
    PC->Possess(Pawn);
    Pawn->SetActorLocation(FVector(250, 0, 90));
    auto* Lobby = W->SpawnActor<AUnchangedElevatorCabin>();
    Lobby->Setup(1, 0);
    auto* Upstairs = W->SpawnActor<AUnchangedElevatorCabin>(FVector(0, 500, 0), FRotator::ZeroRotator);
    Upstairs->Setup(2, 0);
    const auto Advance = [](AUnchangedElevatorCabin* Cabin, float Seconds)
    {
        for (int32 i = 0; i < FMath::RoundToInt(Seconds * 10); ++i) Cabin->Tick(.1f);
    };
    TestEqual(TEXT("first day's target is floor 2"), Lobby->GetPanelDestination(), 2);
    TestTrue(TEXT("hall call accepted"), Lobby->CallFromHall(PC));
    Advance(Lobby, 1.5f);
    Pawn->SetActorLocation(FVector(0, 0, 90));
    Advance(Lobby, 4.0f);
    TestTrue(TEXT("boarding leaves time before departure"), Lobby->IsIdle() && Lobby->AreDoorsOpen());
    Advance(Lobby, 2.5f);
    TestFalse(TEXT("boarding starts automatic trip to today's floor"), Lobby->IsIdle());
    Lobby->PressDoorButton(true, PC);
    Advance(Lobby, 2.0f);
    Advance(Lobby, 8.0f);
    TestTrue(TEXT("open cancels auto departure while passenger stays aboard"), Lobby->IsIdle() && Lobby->AreDoorsOpen());
    Pawn->SetActorLocation(FVector(250, 0, 90));
    Advance(Lobby, .2f);
    Pawn->SetActorLocation(FVector(0, 0, 90));
    Advance(Lobby, 6.5f);
    TestFalse(TEXT("leaving and boarding again rearms automatic departure"), Lobby->IsIdle());
    GEngine->DestroyWorldContext(W);
    W->DestroyWorld(false);
    return true;
}
#endif
