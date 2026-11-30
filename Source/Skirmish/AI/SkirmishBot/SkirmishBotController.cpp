#include "SkirmishBotController.h"
#include "Components/StateTreeAIComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "SkirmishBotNeedsComponent.h"
#include "SkirmishBotDifficulty.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"

ASkirmishBotController::ASkirmishBotController()
{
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

    // Set the team before the State Tree starts.
    // TeamId comes from the Blueprint, so it is read here, not in the constructor.
    SetGenericTeamId(FGenericTeamId(TeamId));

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

    // Listen for this bot being eliminated
    if (IsValid(InPawn))
    {
        USkirmishBotNeedsComponent* SkirmishBotNeeds = InPawn->FindComponentByClass<USkirmishBotNeedsComponent>();
        if (IsValid(SkirmishBotNeeds))
        {
            SkirmishBotNeeds->OnEliminated.AddUniqueDynamic(this, &ASkirmishBotController::HandleBotEliminated);
        }
    }

    // The pawn exists now, so the State Tree can find its context
    if (IsValid(StateTreeAI))
    {
        StateTreeAI->StartLogic();
    }
}

void ASkirmishBotController::OnUnPossess()
{
    // Stop listening to the old pawn
    APawn* BotPawn = GetPawn();
    if (IsValid(BotPawn))
    {
        USkirmishBotNeedsComponent* SkirmishBotNeeds = BotPawn->FindComponentByClass<USkirmishBotNeedsComponent>();
        if (IsValid(SkirmishBotNeeds))
        {
            SkirmishBotNeeds->OnEliminated.RemoveDynamic(this, &ASkirmishBotController::HandleBotEliminated);
        }
    }

    // The bot was eliminated - stop thinking until it respawns
    if (IsValid(StateTreeAI))
    {
        StateTreeAI->StopLogic(TEXT("Unpossessed"));
    }

    Super::OnUnPossess();
}

void ASkirmishBotController::HandleBotEliminated(AController* EliminatedBy)
{
    ACharacter* BotCharacter = Cast<ACharacter>(GetPawn());
    if (!IsValid(BotCharacter))
    {
        return;
    }

    UCharacterMovementComponent* CharacterMovement = BotCharacter->GetCharacterMovement();
    if (IsValid(CharacterMovement))
    {
        CharacterMovement->DisableMovement();
    }

    // Let the body fall as a ragdoll
    UCapsuleComponent* CapsuleComponent = BotCharacter->GetCapsuleComponent();
    if (IsValid(CapsuleComponent))
    {
        CapsuleComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }

    USkeletalMeshComponent* SkeletalMesh = BotCharacter->GetMesh();
    if (IsValid(SkeletalMesh))
    {
        SkeletalMesh->SetCollisionProfileName(TEXT("Ragdoll"));
        SkeletalMesh->SetSimulatePhysics(true);
    }

    // Remove the body after a few seconds
    BotCharacter->SetLifeSpan(5.f);

    // OnUnPossess stops the State Tree. A pawn with no controller is ignored by Sense Target
    UnPossess();
}

ETeamAttitude::Type ASkirmishBotController::GetTeamAttitudeTowards(const AActor& Other) const
{
    // Walls, stations and pickups are not on any side
    const APawn* OtherPawn = Cast<APawn>(&Other);
    if (!IsValid(OtherPawn))
    {
        return ETeamAttitude::Neutral;
    }

    // Pawns do not carry a team - their controller does
    const IGenericTeamAgentInterface* OtherTeamAgent = Cast<IGenericTeamAgentInterface>(OtherPawn->GetController());
    if (!OtherTeamAgent)
    {
        // No team (for example, the player in this project) - an enemy in a deathmatch
        return ETeamAttitude::Hostile;
    }

    const FGenericTeamId MyTeamId = GetGenericTeamId();
    const FGenericTeamId OtherTeamId = OtherTeamAgent->GetGenericTeamId();

    // No Team on either side means All vs All
    if (MyTeamId == FGenericTeamId::NoTeam || OtherTeamId == FGenericTeamId::NoTeam)
    {
        return ETeamAttitude::Hostile;
    }

    if (MyTeamId == OtherTeamId)
    {
        return ETeamAttitude::Friendly;
    }

    return ETeamAttitude::Hostile;
}

USkirmishBotDifficulty* ASkirmishBotController::GetDifficulty() const
{
    return Difficulty;
}
