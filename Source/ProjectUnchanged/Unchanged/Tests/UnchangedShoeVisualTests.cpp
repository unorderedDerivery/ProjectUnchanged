// Regression: the visible single shoe must agree with the pickup/return rule.
#include "Misc/AutomationTest.h"
#include "Unchanged/UnchangedDeliverySubsystem.h"
#include "Unchanged/UnchangedInteractables.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedSplitShoeTest, "ProjectUnchanged.Art.SplitShoeInteraction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedSplitShoeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SplitShoeTestWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	UUnchangedDeliverySubsystem* D = World->GetSubsystem<UUnchangedDeliverySubsystem>();
	D->SetProcedureChecks(false);
	const FString Player = UUnchangedDeliverySubsystem::GetPlayerId(nullptr);
	const auto VisibleShoes = [](AActor* Actor)
	{
		TArray<UStaticMeshComponent*> Parts;
		Actor->GetComponents(Parts);
		int32 Count = 0;
		for (const auto* Part : Parts)
			if (Part->IsVisible() && Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().StartsWith(TEXT("SM_Tripo_Shoe_"))) ++Count;
		return Count;
	};
	for (int32 Day : { 5, 6 })
	{
		const FName Id = Day == 5 ? FName(TEXT("F4_401")) : FName(TEXT("F4_402"));
		D->DebugSkipToDay(Player, Day);
		auto* Pair = World->SpawnActor<AUnchangedDoorShoes>();
		auto* Stray = World->SpawnActor<AUnchangedStrayShoe>();
		auto* Door = World->SpawnActor<AUnchangedDeliveryDoor>();
		auto* WrongDoor = World->SpawnActor<AUnchangedDeliveryDoor>();
		Pair->DoorId = Stray->DoorId = Door->DoorId = Id;
		WrongDoor->DoorId = TEXT("F4_403");
		Pair->SetSplitShoeArt(); Stray->SetSplitShoeArt();
		Pair->Tick(0.1f); Stray->Tick(0.2f);
		TestEqual(TEXT("one visible shoe remains beside the door"), VisibleShoes(Pair), 1);
		TestEqual(TEXT("the pickup is one matching shoe"), VisibleShoes(Stray), 1);
		TestTrue(TEXT("stray can be picked up"), Stray->IsInteractable());
		TestTrue(TEXT("pickup has a collision target"), Stray->GetActorEnableCollision());
		Stray->Interact(EUnchangedInput::Primary, nullptr); Stray->Tick(0.2f);
		TestEqual(TEXT("only this shoe is carried"), D->GetCarriedShoe(Player), Id);
		TestTrue(TEXT("picked up shoe disappears"), Stray->IsHidden());
		TestFalse(TEXT("picked up target is disabled"), Stray->GetActorEnableCollision());
		WrongDoor->Interact(EUnchangedInput::Primary, nullptr); Pair->Tick(0.1f);
		TestEqual(TEXT("wrong door does not restore the pair"), VisibleShoes(Pair), 1);
		Door->Interact(EUnchangedInput::Primary, nullptr); Pair->Tick(0.1f);
		TestEqual(TEXT("correct return restores two independent shoes"), VisibleShoes(Pair), 2);
		TestFalse(TEXT("missing-shoe rule clears"), D->IsOneShoe(Id));
		Pair->Destroy(); Stray->Destroy(); Door->Destroy(); WrongDoor->Destroy();
	}
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
