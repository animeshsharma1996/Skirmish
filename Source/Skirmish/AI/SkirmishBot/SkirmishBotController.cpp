#include "SkirmishBotController.h"
#include "Components/StateTreeAIComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "SkirmishBotDifficulty.h"
#include "Core/SkirmishPlayerState.h"
#include "SkirmishCharacter.h"

ASkirmishBotController::ASkirmishBotController()
{
    // A Player State puts the bot on the scoreboard, in the kill feed and on a team
    bWantsPlayerState = true;

    // We start the State Tree ourselves when the bot is possessed
    bStartAILogicOnPossess = false;

    StateTreeAI = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeAI"));
    if (IsValid(StateTreeAI))
    {
        StateTreeAI->SetStartLogicAutomatically(false);
    }

    AIPerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerception"));
    if (!IsValid(AIPerception))
    {
        return;
    }
    SetPerceptionComponent(*AIPerception);

    SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
    if (IsValid(SightConfig))
    {
        SightConfig->SightRadius = SightRadius;
        SightConfig->LoseSightRadius = SightRadius + 500.f;
        SightConfig->PeripheralVisionAngleDegrees = 70.f;

        // Only enemies are perceived - teammates are invisible to the bot's sight
        SightConfig->DetectionByAffiliation.bDetectEnemies = true;
        SightConfig->DetectionByAffiliation.bDetectNeutrals = false;
        SightConfig->DetectionByAffiliation.bDetectFriendlies = false;

        AIPerception->ConfigureSense(*SightConfig);
        AIPerception->SetDominantSense(SightConfig->GetSenseImplementation());
    }

    // Hearing : gunshots and footsteps report noises, so a bot turns to a fight it cannot see
    HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("HearingConfig"));
    if (IsValid(HearingConfig))
    {
        HearingConfig->HearingRange = HearingRange;
        HearingConfig->SetMaxAge(NoiseMemory);
        HearingConfig->DetectionByAffiliation.bDetectEnemies = true;
        HearingConfig->DetectionByAffiliation.bDetectNeutrals = false;
        HearingConfig->DetectionByAffiliation.bDetectFriendlies = false;

        AIPerception->ConfigureSense(*HearingConfig);
    }
}

void ASkirmishBotController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

    // The values from the Blueprint, which the constructor could not read yet
    if (IsValid(SightConfig) && IsValid(AIPerception))
    {
        SightConfig->SightRadius = SightRadius;
        SightConfig->LoseSightRadius = SightRadius + 500.f;
        AIPerception->ConfigureSense(*SightConfig);
    }

    if (IsValid(HearingConfig) && IsValid(AIPerception))
    {
        HearingConfig->HearingRange = HearingRange;
        AIPerception->ConfigureSense(*HearingConfig);
        AIPerception->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &ASkirmishBotController::HandleTargetPerceptionUpdated);
    }

    // Bots run a little faster than players
    ACharacter* BotCharacter = Cast<ACharacter>(InPawn);
    if (IsValid(BotCharacter))
    {
        UCharacterMovementComponent* CharacterMovement = BotCharacter->GetCharacterMovement();
        if (IsValid(CharacterMovement))
        {
            CharacterMovement->MaxWalkSpeed = RunSpeed;
        }
    }

    // Difficulty also changes how wide the bot can see
    if (IsValid(Difficulty) && IsValid(SightConfig) && IsValid(AIPerception))
    {
        SightConfig->PeripheralVisionAngleDegrees = Difficulty->SightAngleDegrees;
        AIPerception->ConfigureSense(*SightConfig);
    }

    // Perception caches who it can sense - ask it to update for the new team
    if (IsValid(AIPerception))
    {
        AIPerception->RequestStimuliListenerUpdate();
    }

    // The pawn exists now, so the State Tree can find its context
    if (IsValid(StateTreeAI))
    {
        StateTreeAI->StartLogic();
    }
}

void ASkirmishBotController::OnUnPossess()
{
    // Stop the State Tree while the pawn is still here : its tasks need the Character context.
    // After Super the pawn is gone, and stopping then fails the tree's context check
    if (IsValid(StateTreeAI))
    {
        StateTreeAI->StopLogic(TEXT("Unpossessed"));
    }

    Super::OnUnPossess();
}

ETeamAttitude::Type ASkirmishBotController::GetTeamAttitudeTowards(const AActor& Other) const
{
    // Only a living Skirmish character can be fought. Walls, pickups and a spectator's free camera
    // (a pawn with a Player State) are on no side
    const ASkirmishCharacter* OtherPawn = Cast<ASkirmishCharacter>(&Other);

    if (!IsValid(OtherPawn) || OtherPawn->IsDead())
    {
        return ETeamAttitude::Neutral;
    }

    // Players and bots keep their team on the Player State
    const ASkirmishPlayerState* MyState = GetPlayerState<ASkirmishPlayerState>();
    const ASkirmishPlayerState* OtherState = OtherPawn->GetPlayerState<ASkirmishPlayerState>();

    if (!IsValid(MyState) || !IsValid(OtherState))
    {
        return ETeamAttitude::Hostile;
    }

    // INDEX_NONE is All vs All : everyone is an enemy
    if (MyState->GetTeamIndex() == INDEX_NONE || MyState->GetTeamIndex() != OtherState->GetTeamIndex())
    {
        return ETeamAttitude::Hostile;
    }

    return ETeamAttitude::Friendly;
}

void ASkirmishBotController::HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
    UWorld* World = GetWorld();

    if (!World)
    {
        return;
    }

    const bool bHeard = Stimulus.Type == UAISense::GetSenseID<UAISense_Hearing>() && Stimulus.WasSuccessfullySensed();

    // Lost sight of an enemy (out of the view cone, behind cover) : remember where, and go there next
    // instead of turning back to a random patrol point
    const bool bLostSight = Stimulus.Type == UAISense::GetSenseID<UAISense_Sight>() && !Stimulus.WasSuccessfullySensed();

    if (!bHeard && !bLostSight)
    {
        return;
    }

    LastNoiseLocation = Stimulus.StimulusLocation;
    LastNoiseTime = World->GetTimeSeconds();

    // Only remembered : Find Patrol Point uses it as the next goal. Stopping the current move here made bots
    // halt and idle every time anyone fired or ran nearby
}

bool ASkirmishBotController::ConsumeRecentNoise(FVector& OutLocation)
{
    UWorld* World = GetWorld();

    if (!World || World->GetTimeSeconds() - LastNoiseTime > NoiseMemory)
    {
        return false;
    }

    OutLocation = LastNoiseLocation;
    LastNoiseTime = -1000.f;
    return true;
}

USkirmishBotDifficulty* ASkirmishBotController::GetDifficulty() const
{
    return Difficulty;
}
