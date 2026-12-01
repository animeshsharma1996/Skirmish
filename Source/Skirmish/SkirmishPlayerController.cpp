// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkirmishPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "Skirmish.h"
#include "Online/SkirmishSessionSubsystem.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Core/SkirmishPlayerState.h"
#include "Core/SkirmishLobbyGameMode.h"
#include "EnhancedInputComponent.h"
#include "Core/SkirmishPlayerSettings.h"
#include "UI/SkirmishHUD.h"
#include "EngineUtils.h"
#include "SkirmishCharacter.h"
#include "GameFramework/SpectatorPawn.h"
#include "GameFramework/PlayerState.h"
#include "Core/SkirmishEventSubsystem.h"

void ASkirmishPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);
		} 
		else 
		{
			UE_LOG(LogSkirmish, Error, TEXT("Could not spawn mobile controls widget."));
		}
	}

	ApplyStartCameraMode();
}

void ASkirmishPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}

	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent);

	if (EnhancedInputComponent && MenuAction)
	{
		EnhancedInputComponent->BindAction(MenuAction, ETriggerEvent::Started, this, &ASkirmishPlayerController::ToggleMenu);
	}

	if (EnhancedInputComponent && ScoreboardAction)
	{
		EnhancedInputComponent->BindAction(ScoreboardAction, ETriggerEvent::Started, this, &ASkirmishPlayerController::OpenScoreboard);
		EnhancedInputComponent->BindAction(ScoreboardAction, ETriggerEvent::Completed, this, &ASkirmishPlayerController::CloseScoreboard);
	}

	if (EnhancedInputComponent && SpectateNextAction && SpectatePreviousAction && SpectateViewAction)
	{
		EnhancedInputComponent->BindAction(SpectateNextAction, ETriggerEvent::Started, this, &ASkirmishPlayerController::SpectateNext);
		EnhancedInputComponent->BindAction(SpectatePreviousAction, ETriggerEvent::Started, this, &ASkirmishPlayerController::SpectatePrevious);
		EnhancedInputComponent->BindAction(SpectateViewAction, ETriggerEvent::Started, this, &ASkirmishPlayerController::CycleSpectateView);
	}
}

void ASkirmishPlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	ApplyStartCameraMode();
}

void ASkirmishPlayerController::ApplyStartCameraMode()
{
	if (!IsLocalController())
	{
		return;
	}

	ASkirmishPlayerState* SkirmishPlayerState = GetPlayerState<ASkirmishPlayerState>();
	UGameInstance* GameInstance = GetGameInstance();
	USkirmishPlayerSettings* SkirmishPlayerSettings = GameInstance ? GameInstance->GetSubsystem<USkirmishPlayerSettings>() : nullptr;

	if (!SkirmishPlayerState || !SkirmishPlayerSettings)
	{
		return;
	}

	// A new Player State starts in the view picked in the main menu
	SkirmishPlayerState->SetCameraMode(SkirmishPlayerSettings->GetStartCameraMode());
}

void ASkirmishPlayerController::ToggleMenu()
{
	ASkirmishHUD* SkirmishHUD = GetHUD<ASkirmishHUD>();

	if (SkirmishHUD)
	{
		SkirmishHUD->TogglePauseMenu();
	}
}

void ASkirmishPlayerController::OpenScoreboard()
{
	ASkirmishHUD* SkirmishHUD = GetHUD<ASkirmishHUD>();

	if (SkirmishHUD)
	{
		SkirmishHUD->ShowScoreboard(true);
	}
}

void ASkirmishPlayerController::CloseScoreboard()
{
	ASkirmishHUD* SkirmishHUD = GetHUD<ASkirmishHUD>();

	if (SkirmishHUD)
	{
		SkirmishHUD->ShowScoreboard(false);
	}
}

bool ASkirmishPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void ASkirmishPlayerController::EOSLogin(const FString& CredentialName)
{
	USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

	if (SkirmishSession)
	{
		SkirmishSession->Login(CredentialName);
	}
}

USkirmishSessionSubsystem* ASkirmishPlayerController::GetSkirmishSession() const
{
	UGameInstance* GameInstance = GetGameInstance();

	if (!GameInstance)
	{
		return nullptr;
	}

	return GameInstance->GetSubsystem<USkirmishSessionSubsystem>();
}

void ASkirmishPlayerController::HostGame(const FString& GameTypeName)
{
	USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

	if (SkirmishSession)
	{
		const bool bTeam = GameTypeName.Equals(TEXT("Team"), ESearchCase::IgnoreCase);
		SkirmishSession->HostGame(bTeam ? ESkirmishGameType::Team : ESkirmishGameType::AllVsAll);
	}
}

void ASkirmishPlayerController::FindGames()
{
	USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

	if (SkirmishSession)
	{
		SkirmishSession->FindGames();
	}
}

void ASkirmishPlayerController::FindServers()
{
	USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

	if (SkirmishSession)
	{
		SkirmishSession->FindServers();
	}
}

void ASkirmishPlayerController::JoinGame(int32 Index)
{
	USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

	if (SkirmishSession)
	{
		SkirmishSession->JoinGame(Index);
	}
}

void ASkirmishPlayerController::Ready()
{
	ASkirmishPlayerState* SkirmishPlayerState = GetPlayerState<ASkirmishPlayerState>();

	if (SkirmishPlayerState)
	{
		ServerSetReady(!SkirmishPlayerState->IsReady());
	}
}

void ASkirmishPlayerController::QuickMatch(const FString& GameTypeName)
{
	USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

	if (SkirmishSession)
	{
		const bool bTeam = GameTypeName.Equals(TEXT("Team"), ESearchCase::IgnoreCase);
		SkirmishSession->QuickMatch(bTeam ? ESkirmishGameType::Team : ESkirmishGameType::AllVsAll);
	}
}

void ASkirmishPlayerController::LeaveGame()
{
	USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

	if (SkirmishSession)
	{
		SkirmishSession->LeaveGame();
	}
}

void ASkirmishPlayerController::ServerSetReady_Implementation(bool bReady)
{
	ASkirmishPlayerState* SkirmishPlayerState = GetPlayerState<ASkirmishPlayerState>();

	if (!SkirmishPlayerState)
	{
		return;
	}

	SkirmishPlayerState->SetReady(bReady);

	UWorld* World = GetWorld();
	ASkirmishLobbyGameMode* LobbyGameMode = World ? World->GetAuthGameMode<ASkirmishLobbyGameMode>() : nullptr;

	if (LobbyGameMode)
	{
		LobbyGameMode->PlayerReadyChanged();
	}
}

bool ASkirmishPlayerController::IsWatchingBots() const
{
	// Only a spectator watches. IsOnlyASpectator replicates, so the client knows too
	return IsLocalController() && PlayerState && PlayerState->IsOnlyASpectator();
}

void ASkirmishPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (!IsWatchingBots())
	{
		return;
	}

	// Does nothing after the first time
	ASkirmishHUD* SkirmishHUD = GetHUD<ASkirmishHUD>();

	if (SkirmishHUD)
	{
		SkirmishHUD->ShowSpectatorHUD();
	}

	// No bot yet, or the watched bot was eliminated : move on after a moment
	const bool bLostTarget = !SpectatedCharacter.IsValid() || SpectatedCharacter->IsDead();

	if (SpectateView == ESkirmishSpectateView::Free || !bLostTarget)
	{
		return;
	}

	SpectateSwitchDelay -= DeltaTime;

	if (SpectateSwitchDelay <= 0.f)
	{
		SpectateSwitchDelay = 1.5f;
		SpectateStep(1);
	}
}

void ASkirmishPlayerController::SpectateNext()
{
	if (IsWatchingBots())
	{
		SpectateStep(1);
	}
}

void ASkirmishPlayerController::SpectatePrevious()
{
	if (IsWatchingBots())
	{
		SpectateStep(-1);
	}
}

void ASkirmishPlayerController::CycleSpectateView()
{
	if (!IsWatchingBots())
	{
		return;
	}

	// Third Person, First Person, Free, then round again
	const int32 NextView = (static_cast<int32>(SpectateView) + 1) % 3;
	SpectateView = static_cast<ESkirmishSpectateView>(NextView);

	ApplySpectateView();
}

void ASkirmishPlayerController::SpectateStep(int32 Step)
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return;
	}

	// Everyone still alive, in a fixed order so Next and Previous are predictable
	TArray<ASkirmishCharacter*> LivingCharacters;

	for (TActorIterator<ASkirmishCharacter> It(World); It; ++It)
	{
		ASkirmishCharacter* SkirmishCharacter = *It;

		if (SkirmishCharacter && !SkirmishCharacter->IsDead())
		{
			LivingCharacters.Add(SkirmishCharacter);
		}
	}

	if (LivingCharacters.Num() == 0)
	{
		return;
	}

	LivingCharacters.Sort([](const ASkirmishCharacter& A, const ASkirmishCharacter& B)
	{
		return A.GetName() < B.GetName();
	});

	const int32 CurrentIndex = LivingCharacters.IndexOfByKey(SpectatedCharacter.Get());
	const int32 NewIndex = CurrentIndex == INDEX_NONE ? 0 : (CurrentIndex + Step + LivingCharacters.Num()) % LivingCharacters.Num();

	// The old one goes back to normal on this screen
	if (SpectatedCharacter.IsValid())
	{
		SpectatedCharacter->SetViewedInFirstPerson(false);
	}

	SpectatedCharacter = LivingCharacters[NewIndex];

	// Watching a bot again : leave the free camera
	if (SpectateView == ESkirmishSpectateView::Free)
	{
		SpectateView = ESkirmishSpectateView::ThirdPerson;
	}

	ApplySpectateView();
}

void ASkirmishPlayerController::ApplySpectateView()
{
	ASkirmishCharacter* SkirmishCharacter = SpectatedCharacter.Get();
	FString TargetName = TEXT("Free Camera");
	FString ViewName = TEXT("Free");

	if (SkirmishCharacter)
	{
		SkirmishCharacter->SetViewedInFirstPerson(SpectateView == ESkirmishSpectateView::FirstPerson);
	}

	if (SpectateView == ESkirmishSpectateView::Free || !SkirmishCharacter)
	{
		ASpectatorPawn* Spectator = GetSpectatorPawn();

		if (Spectator && PlayerCameraManager)
		{
			// The free camera starts where the view is now
			Spectator->SetActorLocation(PlayerCameraManager->GetCameraLocation());
			SetControlRotation(PlayerCameraManager->GetCameraRotation());
			SetViewTargetWithBlend(Spectator, 0.2f);
		}
	}
	else
	{
		SetViewTargetWithBlend(SkirmishCharacter, 0.2f);

		const APlayerState* WatchedState = SkirmishCharacter->GetPlayerState();
		TargetName = WatchedState ? WatchedState->GetPlayerName() : SkirmishCharacter->GetName();
		ViewName = SpectateView == ESkirmishSpectateView::FirstPerson ? TEXT("First Person") : TEXT("Third Person");
	}

	UWorld* World = GetWorld();
	USkirmishEventSubsystem* SkirmishEvent = World ? World->GetSubsystem<USkirmishEventSubsystem>() : nullptr;

	if (SkirmishEvent)
	{
		SkirmishEvent->OnSpectateChanged.Broadcast(TargetName, ViewName);
	}
}
