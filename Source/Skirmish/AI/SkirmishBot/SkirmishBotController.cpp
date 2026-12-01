#include "SkirmishBotController.h"
#include "Components/StateTreeAIComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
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
        SightConfig->SightRadius = 2500.f;
        SightConfig->LoseSightRadius = 3000.f;
        SightConfig->PeripheralVisionAngleDegrees = 70.f;

        // Only enemies are perceived - teammates are invisible to the bot's sight
        SightConfig->DetectionByAffiliation.bDetectEnemies = true;
        SightConfig->DetectionByAffiliation.bDetectNeutrals = false;
        SightConfig->DetectionByAffiliation.bDetectFriendlies = false;

        AIPerception->ConfigureSense(*SightConfig);
        AIPerception->SetDominantSense(SightConfig->GetSenseImplementation());
    }
}

void ASkirmishBotController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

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

USkirmishBotDifficulty* ASkirmishBotController::GetDifficulty() const
{
    return Difficulty;
}
