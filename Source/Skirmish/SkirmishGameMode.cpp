// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkirmishGameMode.h"
#include "Core/SkirmishPlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Online/SkirmishSessionSubsystem.h"
#include "GameFramework/GameSession.h"
#include "SkirmishCharacter.h"
#include "Actors/SkirmishPickup.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "AI/SkirmishBot/SkirmishBotController.h"

ASkirmishGameMode::ASkirmishGameMode()
{
    bUseSeamlessTravel = true;

    PlayerStateClass = ASkirmishPlayerState::StaticClass();
    GameStateClass = ASkirmishGameState::StaticClass();
}

void ASkirmishGameMode::BeginPlay()
{
    Super::BeginPlay();

    // A different set of outline colours every match
    OutlineHue = FMath::FRand();

    EnterPhase(ESkirmishMatchPhase::Warmup);
    GetWorldTimerManager().SetTimer(MatchTimer, this, &ASkirmishGameMode::TickMatchTimer, 1.f, true);

    if (GetNetMode() == NM_DedicatedServer)
    {
        UGameInstance* GameInstance = GetGameInstance();
        USkirmishSessionSubsystem* SkirmishSession = GameInstance ? GameInstance->GetSubsystem<USkirmishSessionSubsystem>() : nullptr;

        if (SkirmishSession)
        {
            SkirmishSession->RegisterDedicatedServer(GameType, GameSession ? GameSession->MaxPlayers : 8);
        }
    }

    SpawnBots();
}

void ASkirmishGameMode::RestartPlayer(AController* NewPlayer)
{
    Super::RestartPlayer(NewPlayer);

    if (!NewPlayer) 
    {
        return;
    }

    ASkirmishCharacter* SkirmishCharacter = Cast<ASkirmishCharacter>(NewPlayer->GetPawn());
    ASkirmishPlayerState* PlayerState = NewPlayer->GetPlayerState<ASkirmishPlayerState>();

    if (SkirmishCharacter && PlayerState)
    {
        SkirmishCharacter->SetSkinMaterial(PlayerState->GetSkinMaterial());
        SkirmishCharacter->SetSkinMesh(PlayerState->GetSkinMesh());

        // Respawn with the weapon you were holding
        SkirmishCharacter->EquipLastWeapon();

        // Team games : the team's outline as it is. All vs All : the player's own colour
        UMaterialInterface* NewOutline = AllVsAllOutlineMaterial;
        FLinearColor NewColour = PlayerState->GetOutlineColour();
        const int32 Team = PlayerState->GetTeamIndex();

        if (IsTeamGame())
        {
            NewOutline = TeamOutlineMaterials.IsValidIndex(Team) ? TeamOutlineMaterials[Team].Get() : nullptr;
            NewColour = FLinearColor::Transparent;
        }

        SkirmishCharacter->SetOutline(NewOutline, NewColour);
    }
}


void ASkirmishGameMode::PlayerEliminated(APawn* Victim, AController* VictimController, AController* KillerController, const FString& WeaponName)
{
    UE_LOG(LogTemp, Warning, TEXT("%s eliminated %s"), *GetNameSafe(KillerController), *GetNameSafe(VictimController));

    ASkirmishPlayerState* VictimState = VictimController ? VictimController->GetPlayerState<ASkirmishPlayerState>() : nullptr;
    ASkirmishPlayerState* KillerState = KillerController ? KillerController->GetPlayerState<ASkirmishPlayerState>() : nullptr;

    if (VictimState)
    {
        VictimState->AddDeath();
    }

    // No kill for eliminating yourself
    if (KillerState && KillerState != VictimState)
    {
        KillerState->AddKill();
    }

    if (VictimState)
    {
        VictimState->ForceNetUpdate();
    }

    if (KillerState)
    {
        KillerState->ForceNetUpdate();
    }

    ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>();

    if (IsTeamGame())
    {
        const bool bEnemyKill = KillerState && VictimState && KillerState != VictimState && KillerState->GetTeamIndex() != VictimState->GetTeamIndex();

        if (bEnemyKill && SkirmishGameState && SkirmishGameState->TeamScores.IsValidIndex(KillerState->GetTeamIndex()))
        {
            int32& TeamScore = SkirmishGameState->TeamScores[KillerState->GetTeamIndex()];
            TeamScore++;

            if (TeamScore >= TeamKillLimit)
            {
                EndTeamMatch(KillerState->GetTeamIndex());
            }
        }
    }
    else if (KillerState && KillerState->GetKills() >= KillLimit)
    {
        EndMatch(KillerState);
    }

    UE_LOG(LogTemp, Warning, TEXT("%s : %d kills | %s : %d deaths"),
        KillerState ? *KillerState->GetPlayerName() : TEXT("None"), KillerState ? KillerState->GetKills() : 0,
        VictimState ? *VictimState->GetPlayerName() : TEXT("None"), VictimState ? VictimState->GetDeaths() : 0);

    if (Victim)
    {
        const ASkirmishCharacter* VictimCharacter = Cast<ASkirmishCharacter>(Victim);
        const float DeathLength = VictimCharacter ? VictimCharacter->GetDeathAnimationLength() : 0.f;
        const FVector PickupLocation = Victim->GetActorLocation();

        // The pickup appears when the body vanishes, at the end of the death animation
        if (DeathLength > 0.f)
        {
            FTimerHandle PickupTimer;
            GetWorldTimerManager().SetTimer(PickupTimer, FTimerDelegate::CreateWeakLambda(this, [this, PickupLocation]()
            {
                SpawnEliminationPickup(PickupLocation);
            }), DeathLength, false);
        }
        else
        {
            SpawnEliminationPickup(PickupLocation);
        }

        Victim->DetachFromControllerPendingDestroy();

        // The body stays for its death animation, and at least a moment so the last health update and hit marker arrive
        Victim->SetLifeSpan(FMath::Max(DeathLength + 0.5f, 1.f));
    }

    if (VictimController)
    {
        FTimerHandle RespawnTimer;
        FTimerDelegate RespawnDelegate = FTimerDelegate::CreateUObject(this, &ASkirmishGameMode::RespawnPlayer, TWeakObjectPtr<AController>(VictimController));

        GetWorldTimerManager().SetTimer(RespawnTimer, RespawnDelegate, RespawnDelay, false);
    }

    if (SkirmishGameState)
    {
        SkirmishGameState->MulticastElimination(KillerState ? KillerState->GetPlayerName() : TEXT("World"), VictimState ? VictimState->GetPlayerName() : TEXT("Unknown"), WeaponName);
    }
}

void ASkirmishGameMode::RespawnPlayer(TWeakObjectPtr<AController> Controller)
{
    if (Controller.IsValid() && !Controller->GetPawn())
    {
        RestartPlayer(Controller.Get());
    }
}

void ASkirmishGameMode::EnterPhase(ESkirmishMatchPhase NewPhase)
{
    ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>();

    if (!SkirmishGameState)
    {
        return;
    }

    SkirmishGameState->SetPhase(NewPhase);

    switch (NewPhase)
    {
        case ESkirmishMatchPhase::Warmup:
            SkirmishGameState->Winner = nullptr;
            SkirmishGameState->RemainingSeconds = WarmupTime;
            break;
        case ESkirmishMatchPhase::InProgress:
            SkirmishGameState->RemainingSeconds = MatchTime;
            break;
        case ESkirmishMatchPhase::MatchOver:
            SkirmishGameState->RemainingSeconds = MatchOverTime;
            break;
    }
}

// LEAVE : what happens when a phase's timer runs out
void ASkirmishGameMode::TickMatchTimer()
{
    ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>();

    if (!SkirmishGameState) 
    {
        return;
    }

    // Bots count as players : one person and a few bots is a full match
    const bool bWaiting = SkirmishGameState->GetPhase() == ESkirmishMatchPhase::Warmup && GetNumPlayers() + BotCount < MinPlayersToStart;
    SkirmishGameState->bWaitingForPlayers = bWaiting;

    if (bWaiting)
    {
        SkirmishGameState->RemainingSeconds = WarmupTime;
        return;
    }

    SkirmishGameState->RemainingSeconds = FMath::Max(SkirmishGameState->RemainingSeconds - 1, 0);

    if (SkirmishGameState->RemainingSeconds > 0) 
    {
        return;
    }

    switch (SkirmishGameState->GetPhase())
    {
        case ESkirmishMatchPhase::Warmup:     EnterPhase(ESkirmishMatchPhase::InProgress); break;
        case ESkirmishMatchPhase::InProgress:
        {
            if (IsTeamGame())
            {
                EndTeamMatch(GetLeadingTeam());
            }
            else
            {
                EndMatch(GetTopPlayer());
            }
            break;
        }
        case ESkirmishMatchPhase::MatchOver:  ResetMatch();                                break;
    }
}

void ASkirmishGameMode::EndMatch(APlayerState* Winner)
{
    if (ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>())
    {
        SkirmishGameState->Winner = Winner;
    }

    EnterPhase(ESkirmishMatchPhase::MatchOver);
}

APlayerState* ASkirmishGameMode::GetTopPlayer() const
{
    ASkirmishPlayerState* Best = nullptr;

    if (!GameState)
    {
        return Best;
    }

    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        ASkirmishPlayerState* SkirmishPlayerState = Cast<ASkirmishPlayerState>(PlayerState);
        if (SkirmishPlayerState && (!Best || SkirmishPlayerState->GetKills() > Best->GetKills()))
        {
            Best = SkirmishPlayerState;
        }
    }

    return Best;
}

void ASkirmishGameMode::ResetMatch()
{
    UWorld* World = GetWorld();

    if (!World) 
    {
        return;
    }

    // Players and bots : everyone with a Player State. A copy, because RestartPlayer can change the list
    TArray<TObjectPtr<APlayerState>> Players = GameState ? GameState->PlayerArray : TArray<TObjectPtr<APlayerState>>();

    for (APlayerState* PlayerState : Players)
    {
        ASkirmishPlayerState* SkirmishPlayerState = Cast<ASkirmishPlayerState>(PlayerState);
        AController* OwningController = SkirmishPlayerState ? SkirmishPlayerState->GetOwningController() : nullptr;

        if (!SkirmishPlayerState || !OwningController)
        {
            continue;
        }

        SkirmishPlayerState->ResetStats();

        // Spectators only watch
        if (SkirmishPlayerState->IsOnlyASpectator())
        {
            continue;
        }

        APawn* Pawn = OwningController->GetPawn();

        if (Pawn)
        {
            OwningController->UnPossess();
            Pawn->Destroy();
        }

        RestartPlayer(OwningController);
    }

    ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>();

    if (SkirmishGameState)
    {
        SkirmishGameState->TeamScores.Init(0, 2);
        SkirmishGameState->WinningTeam = INDEX_NONE;
    }

    EnterPhase(ESkirmishMatchPhase::Warmup);
}

void ASkirmishGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);

    const int32 GameTypeValue = UGameplayStatics::GetIntOption(Options, TEXT("GameType"), static_cast<int32>(DefaultGameType));
    GameType = GameTypeValue == static_cast<int32>(ESkirmishGameType::Team) ? ESkirmishGameType::Team : ESkirmishGameType::AllVsAll;

    UE_LOG(LogTemp, Warning, TEXT("Game type : %s"), IsTeamGame() ? TEXT("Team") : TEXT("All vs All"));

    // The Game State already exists here - share the game type with every client
    ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>();

    if (SkirmishGameState)
    {
        SkirmishGameState->GameType = GameType;
        SkirmishGameState->TeamScores.Init(0, 2);
        SkirmishGameState->WinningTeam = INDEX_NONE;
    }

    BotCount = FMath::Max(UGameplayStatics::GetIntOption(Options, TEXT("Bots"), 0), 0);
    BotDifficultyIndex = UGameplayStatics::GetIntOption(Options, TEXT("BotDifficulty"), 1);
    bBotsOnly = UGameplayStatics::GetIntOption(Options, TEXT("BotsOnly"), 0) != 0;

    if (bBotsOnly && BotCount == 0)
    {
        BotCount = DefaultBotsOnlyCount;
    }
}

void ASkirmishGameMode::GenericPlayerInitialization(AController* NewPlayer)
{
    Super::GenericPlayerInitialization(NewPlayer);

    InitPlayerTeam(NewPlayer);
}

void ASkirmishGameMode::InitPlayerTeam(AController* NewPlayer)
{
    ASkirmishPlayerState* SkirmishPlayerState = NewPlayer ? NewPlayer->GetPlayerState<ASkirmishPlayerState>() : nullptr;

    if (!SkirmishPlayerState)
    {
        return;
    }

    // A random skin, kept for the whole match. Empty list : everyone keeps the Blueprint's mesh
    if (!SkirmishPlayerState->GetSkinMesh() && CharacterSkins.Num() > 0)
    {
        SkirmishPlayerState->SetSkinMesh(CharacterSkins[FMath::RandRange(0, CharacterSkins.Num() - 1)]);
    }

    if (IsTeamGame())
    {
        SkirmishPlayerState->SetTeamIndex(PickTeam());

        // The team shows as an outline, so the mesh keeps its own material
        SkirmishPlayerState->SetSkinMaterial(nullptr);
        return;
    }

    // All vs All : every player gets their own outline colour
    SkirmishPlayerState->SetTeamIndex(INDEX_NONE);
    SkirmishPlayerState->SetSkinMaterial(nullptr);
    SkirmishPlayerState->SetOutlineColour(PickOutlineColour());
}

void ASkirmishGameMode::Logout(AController* Exiting)
{
    Super::Logout(Exiting);

    if (GetNumPlayers() > 0)
    {
        return;
    }

    ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>();

    if (SkirmishGameState)
    {
        SkirmishGameState->TeamScores.Init(0, 2);
        SkirmishGameState->WinningTeam = INDEX_NONE;
    }

    EnterPhase(ESkirmishMatchPhase::Warmup);
}

int32 ASkirmishGameMode::PickTeam() const
{
    int32 TeamSizes[2] = { 0, 0 };

    if (GameState)
    {
        for (APlayerState* PlayerState : GameState->PlayerArray)
        {
            const ASkirmishPlayerState* SkirmishPlayerState = Cast<ASkirmishPlayerState>(PlayerState);

            if (SkirmishPlayerState && (SkirmishPlayerState->GetTeamIndex() == 0 || SkirmishPlayerState->GetTeamIndex() == 1))
            {
                TeamSizes[SkirmishPlayerState->GetTeamIndex()]++;
            }
        }
    }

    // Join the smaller team (Red when equal)
    return TeamSizes[1] < TeamSizes[0] ? 1 : 0;
}

bool ASkirmishGameMode::CanDamage(AController* InstigatorController, AController* VictimController) const
{
    if (!IsTeamGame() || !InstigatorController || !VictimController || InstigatorController == VictimController)
    {
        return true;
    }

    const ASkirmishPlayerState* InstigatorState = InstigatorController->GetPlayerState<ASkirmishPlayerState>();
    const ASkirmishPlayerState* VictimState = VictimController->GetPlayerState<ASkirmishPlayerState>();

    if (!InstigatorState || !VictimState)
    {
        return true;
    }

    // No friendly fire
    return InstigatorState->GetTeamIndex() != VictimState->GetTeamIndex();
}

int32 ASkirmishGameMode::GetLeadingTeam() const
{
    const ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>();

    if (!SkirmishGameState || SkirmishGameState->TeamScores.Num() < 2 || SkirmishGameState->TeamScores[0] == SkirmishGameState->TeamScores[1])
    {
        return INDEX_NONE; // Draw
    }

    return SkirmishGameState->TeamScores[0] > SkirmishGameState->TeamScores[1] ? 0 : 1;
}

void ASkirmishGameMode::EndTeamMatch(int32 WinningTeam)
{
    ASkirmishGameState* SkirmishGameState = GetGameState<ASkirmishGameState>();

    if (SkirmishGameState)
    {
        SkirmishGameState->WinningTeam = WinningTeam;
    }

    EnterPhase(ESkirmishMatchPhase::MatchOver);
}

void ASkirmishGameMode::SpawnEliminationPickup(const FVector& Location)
{
    UWorld* World = GetWorld();

    if (!World || !EliminationPickupClass)
    {
        return;
    }

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    // A little above the body, so its physics drops it onto the floor
    ASkirmishPickup* SkirmishPickup = World->SpawnActor<ASkirmishPickup>(EliminationPickupClass, Location + FVector(0.f, 0.f, 50.f), FRotator::ZeroRotator, Params);

    if (SkirmishPickup)
    {
        SkirmishPickup->SetLifeSpan(EliminationPickupLifetime);
    }
}

FLinearColor ASkirmishGameMode::PickOutlineColour()
{
    // The golden ratio spreads the hues evenly around the colour wheel
    OutlineHue = FMath::Fmod(OutlineHue + 0.618034f, 1.f);

    // HSV : hue in degrees, then saturation and value
    return FLinearColor(OutlineHue * 360.f, 0.85f, 1.f).HSVToLinearRGB();
}

AActor* ASkirmishGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
    UWorld* World = GetWorld();

    if (!World)
    {
        return Super::ChoosePlayerStart_Implementation(Player);
    }

    // Where the eyes of every living enemy of this player are
    TArray<FVector> EnemyEyes;

    for (TActorIterator<ASkirmishCharacter> It(World); It; ++It)
    {
        ASkirmishCharacter* SkirmishCharacter = *It;
        AController* OtherController = SkirmishCharacter ? SkirmishCharacter->GetController() : nullptr;

        if (!SkirmishCharacter || SkirmishCharacter->IsDead() || !OtherController || OtherController == Player)
        {
            continue;
        }

        if (CanDamage(Player, OtherController))
        {
            EnemyEyes.Add(SkirmishCharacter->GetPawnViewLocation());
        }
    }

    TArray<TPair<APlayerStart*, float>> ScoredStarts;

    for (TActorIterator<APlayerStart> It(World); It; ++It)
    {
        APlayerStart* PlayerStart = *It;

        if (!PlayerStart || IsStartBlocked(PlayerStart->GetActorLocation()))
        {
            continue;
        }

        ScoredStarts.Add(TPair<APlayerStart*, float>(PlayerStart, ScoreStart(PlayerStart->GetActorLocation(), EnemyEyes)));
    }

    if (ScoredStarts.Num() == 0)
    {
        return Super::ChoosePlayerStart_Implementation(Player);
    }

    // Best first, then one of the best few at random
    ScoredStarts.Sort([](const TPair<APlayerStart*, float>& A, const TPair<APlayerStart*, float>& B)
    {
        return A.Value > B.Value;
    });

    const int32 Choices = FMath::Clamp(SpawnChoices, 1, ScoredStarts.Num());
    return ScoredStarts[FMath::RandRange(0, Choices - 1)].Key;
}

float ASkirmishGameMode::ScoreStart(const FVector& Location, const TArray<FVector>& EnemyEyes) const
{
    UWorld* World = GetWorld();

    // Nobody to avoid : any start is as good as another
    if (!World || EnemyEyes.Num() == 0)
    {
        return FMath::FRand();
    }

    // Roughly where the new player's head will be
    const FVector StartEyes = Location + FVector(0.f, 0.f, 60.f);

    float NearestDistance = TNumericLimits<float>::Max();
    bool bSeen = false;

    for (const FVector& Eyes : EnemyEyes)
    {
        NearestDistance = FMath::Min(NearestDistance, static_cast<float>(FVector::Dist(Eyes, Location)));

        // Nothing in the way : that enemy would see you appear
        if (!World->LineTraceTestByChannel(Eyes, StartEyes, ECC_Visibility))
        {
            bSeen = true;
        }
    }

    return bSeen ? NearestDistance * SeenStartPenalty : NearestDistance;
}

bool ASkirmishGameMode::IsStartBlocked(const FVector& Location) const
{
    UWorld* World = GetWorld();

    if (!World)
    {
        return false;
    }

    // The same size as a character's capsule
    const FCollisionShape Capsule = FCollisionShape::MakeCapsule(42.f, 96.f);
    return World->OverlapAnyTestByObjectType(Location, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), Capsule);
}

void ASkirmishGameMode::SpawnBots()
{
    UWorld* World = GetWorld();

    if (!World || !BotControllerClass)
    {
        return;
    }

    USkirmishBotDifficulty* SkirmishBotDifficulty = BotDifficulties.IsValidIndex(BotDifficultyIndex) ? BotDifficulties[BotDifficultyIndex].Get() : nullptr;

    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    for (int32 BotIndex = 0; BotIndex < BotCount; BotIndex++)
    {
        ASkirmishBotController* SkirmishBotController = World->SpawnActor<ASkirmishBotController>(BotControllerClass, Params);

        if (!SkirmishBotController)
        {
            continue;
        }

        // Set before the respawn, because OnPossess reads it
        SkirmishBotController->SetDifficulty(SkirmishBotDifficulty);

        APlayerState* BotState = SkirmishBotController->PlayerState;

        if (BotState)
        {
            BotState->SetPlayerName(FString::Printf(TEXT("Bot %d"), BotIndex + 1));
            BotState->SetIsABot(true);
        }

        // The same team and outline rules as players, then a body at a safe start
        InitPlayerTeam(SkirmishBotController);
        RestartPlayer(SkirmishBotController);
    }
}

void ASkirmishGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    // Bots Only : people watch, the bots play
    if (bBotsOnly && NewPlayer)
    {
        NewPlayer->StartSpectatingOnly();
        return;
    }

    Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}
