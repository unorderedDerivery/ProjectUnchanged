// ProjectUnchanged - player controller

#include "UnchangedPlayerController.h"
#include "FieldAgentAppearanceComponent.h"
#include "UnchangedAutoPlay.h"
#include "UnchangedReactions.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedHud.h"
#include "UnchangedLlm.h"
#include "ProjectUnchangedCameraManager.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SWeakWidget.h"

AUnchangedPlayerController::AUnchangedPlayerController()
{
	PlayerCameraManagerClass = AProjectUnchangedCameraManager::StaticClass();
	Reactions = CreateDefaultSubobject<UUnchangedReactions>(TEXT("Reactions"));

	// reuse the template mappings: move / look / jump, mouse look, horror sprint
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> DefaultIMC(TEXT("/Game/Input/IMC_Default.IMC_Default"));
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> MouseLookIMC(TEXT("/Game/Input/IMC_MouseLook.IMC_MouseLook"));
	static ConstructorHelpers::FObjectFinder<UInputMappingContext> HorrorIMC(TEXT("/Game/Variant_Horror/Input/IMC_Horror.IMC_Horror"));

	for (UInputMappingContext* Context : { DefaultIMC.Object, MouseLookIMC.Object, HorrorIMC.Object })
	{
		if (Context)
		{
			DefaultMappingContexts.Add(Context);
		}
	}
}

void AUnchangedPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		MessageHandle = Delivery->OnMessage.AddUObject(this, &AUnchangedPlayerController::HandleMessage);
		StateHandle = Delivery->OnStateChanged.AddUObject(this, &AUnchangedPlayerController::HandleStateChanged);
		DayHandle = Delivery->OnDayStarted.AddUObject(this, &AUnchangedPlayerController::HandleDayStarted);
	}

	if (GEngine && GEngine->GameViewport)
	{
		Hud = SNew(SUnchangedHud).Controller(this);
		HudContainer = SNew(SWeakWidget).PossiblyNullContent(Hud);
		GEngine->GameViewport->AddViewportWidgetContent(HudContainer.ToSharedRef(), 10);
	}

	// the model takes seconds to load; do it now rather than on the first notebook entry
	if (UnchangedLlm::IsEnabled())
	{
		UnchangedLlm::WarmUp();
	}

	if (UUnchangedAutoPlay::IsRequested())
	{
		NewObject<UUnchangedAutoPlay>(this)->RegisterComponent();
	}

	HandleMessage(UUnchangedDeliverySubsystem::GetPlayerId(this), EUnchangedSpeaker::Company,
		NSLOCTEXT("Unchanged", "Intro", "1일차. 그날 배송을 마치면 1층 현관으로 퇴근하십시오.\n마지막 날에는 배송을 모두 마친 뒤, 1층의 회수품을 지참하여 귀환하십시오."));
}

void AUnchangedPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UUnchangedDeliverySubsystem* Delivery = World->GetSubsystem<UUnchangedDeliverySubsystem>())
		{
			Delivery->OnMessage.Remove(MessageHandle);
			Delivery->OnStateChanged.Remove(StateHandle);
			Delivery->OnDayStarted.Remove(DayHandle);
		}
	}

	if (HudContainer.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(HudContainer.ToSharedRef());
	}
	HudContainer.Reset();
	Hud.Reset();

	Super::EndPlay(EndPlayReason);
}

void AUnchangedPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		for (UInputMappingContext* Context : DefaultMappingContexts)
		{
			Subsystem->AddMappingContext(Context, 0);
		}
	}

	InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AUnchangedPlayerController::OnCycleCharacterView);
	// TEMP: plain key bindings until interaction Input Action assets are authored in the editor
	InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AUnchangedPlayerController::OnPrimary);
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AUnchangedPlayerController::OnKnock);
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AUnchangedPlayerController::OnPlace);
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &AUnchangedPlayerController::OnToggleCamera);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AUnchangedPlayerController::OnShutter);
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AUnchangedPlayerController::OnToggleTablet);
	InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AUnchangedPlayerController::OnPage1);
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AUnchangedPlayerController::OnPage2);
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AUnchangedPlayerController::OnPage3);
	InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AUnchangedPlayerController::OnPage4);

	// Escape is taken by the editor to stop PIE, so M opens the menu there too
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AUnchangedPlayerController::OnToggleMenu);
	InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AUnchangedPlayerController::OnToggleMenu);
}

void AUnchangedPlayerController::SetTabletOpen(bool bOpen)
{
	if (bOpen && IsDayFading())
	{
		return;
	}

	bTabletOpen = bOpen;
	if (bOpen)
	{
		OpenDocumentId = NAME_None;
		bMenuOpen = false;
		UnreadCount = 0;
	}
	RefreshInputMode();
}

void AUnchangedPlayerController::SetMenuOpen(bool bOpen)
{
	if (bOpen && IsDayFading())
	{
		return;
	}

	// Escape closes the reader first
	if (bOpen && IsDocumentOpen())
	{
		CloseDocument();
		return;
	}

	// Escape closes an open tablet before it opens the menu
	if (bOpen && bTabletOpen)
	{
		SetTabletOpen(false);
		return;
	}

	bMenuOpen = bOpen;
	RefreshInputMode();
}

void AUnchangedPlayerController::SetNotebookStruck(int32 Number, bool bStruck)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->SetNotebookStruck(UUnchangedDeliverySubsystem::GetPlayerId(this), Number, bStruck);
	}
}

void AUnchangedPlayerController::WriteHypothesis(const FUnchangedHypothesis& Hypothesis)
{
	if (UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>())
	{
		Delivery->WriteHypothesis(UUnchangedDeliverySubsystem::GetPlayerId(this), Hypothesis);
	}
}

void AUnchangedPlayerController::OpenDocument(FName EvidenceId)
{
	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Delivery || !Delivery->FindEvidence(EvidenceId))
	{
		return;
	}

	Delivery->ReadNotice(UUnchangedDeliverySubsystem::GetPlayerId(this), EvidenceId);
	OpenDocumentId = EvidenceId;
	bTabletOpen = false;
	bMenuOpen = false;
	RefreshInputMode();
}

void AUnchangedPlayerController::CloseDocument()
{
	OpenDocumentId = NAME_None;
	RefreshInputMode();
}

void AUnchangedPlayerController::OnPrimary()
{
	if (IsDocumentOpen())
	{
		CloseDocument();
		return;
	}
	Interact(EUnchangedInput::Primary);
}

void AUnchangedPlayerController::SetCameraRaised(bool bRaised)
{
	if (bRaised && (bTabletOpen || bMenuOpen || IsDocumentOpen() || IsDayFading()))
	{
		return;
	}

	bCameraRaised = bRaised;
	if (PlayerCameraManager)
	{
		if (bRaised)
		{
			PlayerCameraManager->SetFOV(CameraFOV);
		}
		else
		{
			PlayerCameraManager->UnlockFOV();
		}
	}
	PhotoSubject.Reset();
}

void AUnchangedPlayerController::OnShutter()
{
	if (!bCameraRaised || GetWorld()->GetTimeSeconds() - LastShutterTime < ShutterCooldown)
	{
		return;
	}
	LastShutterTime = GetWorld()->GetTimeSeconds();
	Reactions->PlayShutter();

	UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Delivery)
	{
		return;
	}

	if (AUnchangedInteractable* Subject = PhotoSubject.Get())
	{
		Subject->OnPhotographed(this);
	}
	else
	{
		Delivery->RecordPhoto(UUnchangedDeliverySubsystem::GetPlayerId(this), GetCurrentFloorNumber() == 2 ? FName(TEXT("F2")) : FName(TEXT("F1")), TEXT("nothing"));
	}
}

void AUnchangedPlayerController::UpdatePhotoSubject()
{
	PhotoSubject.Reset();
	if (!bCameraRaised || !GetPawn())
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector Forward = ViewRotation.Vector();

	// generous framing: anything near the centre of the frame and not hidden behind a wall counts
	float BestAngle = PhotoMaxAngle;
	for (TActorIterator<AUnchangedInteractable> It(GetWorld()); It; ++It)
	{
		AUnchangedInteractable* Candidate = *It;
		if (!Candidate->CanBePhotographed())
		{
			continue;
		}

		const FVector Point = Candidate->GetPhotoPoint();
		const FVector ToPoint = Point - ViewLocation;
		const float Distance = ToPoint.Size();
		if (Distance > PhotoMaxDistance || Distance < KINDA_SMALL_NUMBER)
		{
			continue;
		}

		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Forward, ToPoint / Distance)));
		if (Angle >= BestAngle)
		{
			continue;
		}

		FCollisionQueryParams Params(SCENE_QUERY_STAT(UnchangedPhoto), false, GetPawn());
		FHitResult Hit;
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, Point, ECC_Visibility, Params) && Hit.GetActor() != Candidate;
		if (!bBlocked)
		{
			BestAngle = Angle;
			PhotoSubject = Candidate;
		}
	}
}

void AUnchangedPlayerController::ShowPage(ETabletPage Page)
{
	// page keys only act while the tablet is open
	if (bTabletOpen)
	{
		TabletPage = Page;
	}
}

void AUnchangedPlayerController::OpenControlsFromMenu()
{
	TabletPage = ETabletPage::Controls;
	SetTabletOpen(true);
}

void AUnchangedPlayerController::RestartFromMenu()
{
	RestartLevel();
}

void AUnchangedPlayerController::QuitFromMenu()
{
	ConsoleCommand(TEXT("quit"));
}

void AUnchangedPlayerController::RefreshInputMode()
{
	const bool bWindowOpen = bTabletOpen || bMenuOpen || IsDocumentOpen();

	// windows and the camera never share the screen
	if (bWindowOpen && bCameraRaised)
	{
		SetCameraRaised(false);
	}

	// SetIgnoreLookInput stacks, so only touch it when the state really changes
	if (bWindowOpen != bLookBlockedByWindow)
	{
		bLookBlockedByWindow = bWindowOpen;
		SetIgnoreLookInput(bWindowOpen);
	}

	SetShowMouseCursor(bWindowOpen);

	const TSharedPtr<SWidget> TextEntry = Hud.IsValid() ? Hud->GetFocusedTextEntry() : nullptr;
	if (bWindowOpen && TextEntry.IsValid())
	{
		// the game must not see keys while the player writes; Enter or Esc in the box gives them back
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(TextEntry);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(Mode);
	}
	else if (bWindowOpen)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

int32 AUnchangedPlayerController::GetCurrentFloorNumber() const
{
	// TEMP: matches AUnchangedVilla::Floor2Z until floors become data
	const APawn* MyPawn = GetPawn();
	return MyPawn && MyPawn->GetActorLocation().Z > 1000.0f ? 2 : 1;
}

void AUnchangedPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateFocus();
	UpdatePhotoSubject();

	// text boxes take focus by click, so follow them here
	const bool bNowTyping = Hud.IsValid() && Hud->GetFocusedTextEntry().IsValid();
	if (bNowTyping != bTyping)
	{
		bTyping = bNowTyping;
		RefreshInputMode();
	}
}

void AUnchangedPlayerController::UpdateFocus()
{
	Focused.Reset();

	APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayerViewPoint(ViewLocation, ViewRotation);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(UnchangedInteract), false, MyPawn);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * InteractDistance, ECC_Visibility, Params))
	{
		AUnchangedInteractable* Target = Cast<AUnchangedInteractable>(Hit.GetActor());
		if (Target && Target->IsInteractable())
		{
			Focused = Target;
		}
	}
}

void AUnchangedPlayerController::Interact(EUnchangedInput Input)
{
	if (bTabletOpen || bMenuOpen || IsDocumentOpen() || IsDayFading())
	{
		return;
	}

	if (AUnchangedInteractable* Target = Focused.Get())
	{
		Target->Interact(Input, this);
	}
}

bool AUnchangedPlayerController::GetLatestMessage(EUnchangedSpeaker& OutSpeaker, FText& OutText) const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

	// only the latest one; older messages stay readable in the tablet
	if (Messages.IsEmpty() || Now - Messages.Last().Time >= MessageLifetime)
	{
		return false;
	}

	OutSpeaker = Messages.Last().Speaker;
	OutText = Messages.Last().Text;
	return true;
}

FText AUnchangedPlayerController::GetMessageLog(int32 MaxCount) const
{
	TArray<FString> Lines;
	for (int32 i = Messages.Num() - 1; i >= 0 && Lines.Num() < MaxCount; --i)
	{
		const int32 Seconds = FMath::FloorToInt32(Messages[i].Time);
		Lines.Add(FString::Printf(TEXT("%02d:%02d  %s\n%s"), Seconds / 60, Seconds % 60, GetSpeakerLabel(Messages[i].Speaker), *Messages[i].Text.ToString()));
	}
	return FText::FromString(FString::Join(Lines, TEXT("\n\n")));
}

void AUnchangedPlayerController::HandleMessage(const FString& PlayerId, EUnchangedSpeaker Speaker, const FText& Message)
{
	if (PlayerId != UUnchangedDeliverySubsystem::GetPlayerId(this))
	{
		return;
	}

	Messages.Add({ Speaker, Message, GetWorld()->GetTimeSeconds() });
	if (!bTabletOpen)
	{
		++UnreadCount;
	}
	if (Messages.Num() > 60)
	{
		Messages.RemoveAt(0);
	}
}

void AUnchangedPlayerController::HandleStateChanged()
{
	const UUnchangedDeliverySubsystem* Delivery = GetWorld()->GetSubsystem<UUnchangedDeliverySubsystem>();
	if (!Delivery)
	{
		return;
	}

	switch (Delivery->GetStage())
	{
	case EUnchangedStage::Exited:
		if (APawn* MyPawn = GetPawn())
		{
			MyPawn->DisableInput(this);
		}
		SetIgnoreLookInput(true);
		break;

	case EUnchangedStage::Failed:
		// TEMP: full restart until the checkpoint policy is decided (기획 §5 꽃과 괴이)
		if (!RestartTimer.IsValid())
		{
			GetWorldTimerManager().SetTimer(RestartTimer, this, &AUnchangedPlayerController::RestartLevel, 4.0f, false);
		}
		break;

	default:
		break;
	}
}

void AUnchangedPlayerController::HandleDayStarted(const FString& PlayerId, int32 NewDay)
{
	if (PlayerId != UUnchangedDeliverySubsystem::GetPlayerId(this))
	{
		return;
	}

	// nothing stays open across the night
	bTabletOpen = false;
	bMenuOpen = false;
	OpenDocumentId = NAME_None;
	SetCameraRaised(false);
	RefreshInputMode();

	// look and move both stack, so they are released exactly once in FinishDayFade
	if (DayFadeStart < 0.0)
	{
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
	}

	DayFadeStart = GetWorld()->GetTimeSeconds();
	FadeNewDay = NewDay;

	GetWorldTimerManager().SetTimer(DayMoveTimer, this, &AUnchangedPlayerController::MoveToDayStart, DayFadeOutSeconds, false);
	GetWorldTimerManager().SetTimer(DayEndTimer, this, &AUnchangedPlayerController::FinishDayFade, DayFadeOutSeconds + DayTitleSeconds + DayFadeInSeconds, false);
}

void AUnchangedPlayerController::MoveToDayStart()
{
	APawn* MyPawn = GetPawn();
	AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
	AActor* Start = GameMode ? GameMode->FindPlayerStart(this) : nullptr;
	if (!MyPawn || !Start)
	{
		return;
	}

	const FRotator StartRotation(0.0f, Start->GetActorRotation().Yaw, 0.0f);
	MyPawn->TeleportTo(Start->GetActorLocation(), StartRotation);
	SetControlRotation(StartRotation);
}

void AUnchangedPlayerController::FinishDayFade()
{
	if (DayFadeStart < 0.0)
	{
		return;
	}

	DayFadeStart = -1.0;
	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
}

float AUnchangedPlayerController::GetDayFadeAlpha() const
{
	if (DayFadeStart < 0.0 || !GetWorld())
	{
		return 0.0f;
	}

	const float T = GetWorld()->GetTimeSeconds() - DayFadeStart;
	if (T < DayFadeOutSeconds)
	{
		return FMath::Max(0.01f, T / DayFadeOutSeconds);
	}
	if (T < DayFadeOutSeconds + DayTitleSeconds)
	{
		return 1.0f;
	}

	// stays above zero until FinishDayFade so input is never released early
	return FMath::Max(0.01f, 1.0f - (T - DayFadeOutSeconds - DayTitleSeconds) / DayFadeInSeconds);
}

FText AUnchangedPlayerController::GetDayFadeText() const
{
	return FText::Format(NSLOCTEXT("Unchanged", "DayFade", "{0}일차 업무 종료\n\n\n{1}일차"), FadeNewDay - 1, FadeNewDay);
}

void AUnchangedPlayerController::OnCycleCharacterView()
{
 if(bTabletOpen || bMenuOpen || IsDocumentOpen()) return;
 if(APawn* ControlledPawn=GetPawn())
  if(auto* Appearance=ControlledPawn->FindComponentByClass<UFieldAgentAppearanceComponent>()) Appearance->CycleView();
}
