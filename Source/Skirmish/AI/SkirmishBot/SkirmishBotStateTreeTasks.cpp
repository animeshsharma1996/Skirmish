#include "SkirmishBotStateTreeTasks.h"
#include "StateTreeExecutionContext.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Navigation/PathFollowingComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "Weapons/WeaponHolder.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PawnMovementComponent.h"
#include "SkirmishBotController.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "SkirmishBotDifficulty.h"

// Finds the closest living pawn the bot can see
static void UpdateSenseTarget(FSkirmishBotSenseTargetInstanceData& InstanceData)
{
    // Remembered, so the bot stays on the enemy it is already fighting
    AActor* PreviousTarget = InstanceData.TargetActor;

    InstanceData.TargetActor = nullptr;
    InstanceData.bHasTarget = false;
    InstanceData.DistanceToTarget = 0.f;

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController))
    {
        return;
    }

    APawn* BotPawn = AIController->GetPawn();
    UAIPerceptionComponent* AIPerception = AIController->GetPerceptionComponent();
    if (!IsValid(BotPawn) || !IsValid(AIPerception))
    {
        return;
    }

    TArray<AActor*> SeenActors;
    AIPerception->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), SeenActors);

    float ClosestDistance = TNumericLimits<float>::Max();

    for (AActor* SeenActor : SeenActors)
    {
        APawn* SeenPawn = Cast<APawn>(SeenActor);
        if (!IsValid(SeenPawn) || SeenPawn == BotPawn)
        {
            continue;
        }

        // An eliminated pawn is detached from its controller
        if (!IsValid(SeenPawn->GetController()))
        {
            continue;
        }

        const float Distance = FVector::Dist(BotPawn->GetActorLocation(), SeenPawn->GetActorLocation());
        if (Distance < ClosestDistance)
        {
            ClosestDistance = Distance;
            InstanceData.TargetActor = SeenPawn;
        }
    }

    // Stay on the current enemy while it is still in sight and alive. Only a lost target lets the closest one take over,
    // so a bot does not flip between two enemies and turn back and forth
    const APawn* PreviousPawn = Cast<APawn>(PreviousTarget);

    if (IsValid(PreviousPawn) && PreviousPawn != BotPawn && IsValid(PreviousPawn->GetController()) && SeenActors.Contains(PreviousTarget))
    {
        InstanceData.TargetActor = PreviousTarget;
        ClosestDistance = FVector::Dist(BotPawn->GetActorLocation(), PreviousTarget->GetActorLocation());
    }

    if (IsValid(InstanceData.TargetActor))
    {
        InstanceData.bHasTarget = true;
        InstanceData.DistanceToTarget = ClosestDistance;
    }
}

EStateTreeRunStatus FSkirmishBotSenseTargetTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
    UpdateSenseTarget(InstanceData);

    // A global task keeps running for as long as the tree runs
    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSkirmishBotSenseTargetTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
    UpdateSenseTarget(InstanceData);

    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSkirmishBotFindPatrolPointTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController))
    {
        return EStateTreeRunStatus::Failed;
    }

    APawn* BotPawn = AIController->GetPawn();
    if (!IsValid(BotPawn))
    {
        return EStateTreeRunStatus::Failed;
    }

    UNavigationSystemV1* NavigationSystem = UNavigationSystemV1::GetCurrent(BotPawn->GetWorld());
    if (!IsValid(NavigationSystem))
    {
        return EStateTreeRunStatus::Failed;
    }

    // Search from the nav mesh under the bot. A bot standing just off the nav mesh (a ledge, a crate, a spawn
    // outside the Nav Mesh Bounds Volume) would otherwise find no point and no path, and stand still forever
    FNavLocation BotNavLocation;
    if (!NavigationSystem->ProjectPointToNavigation(BotPawn->GetActorLocation(), BotNavLocation, FVector(300.f, 300.f, 500.f)))
    {
        UE_LOG(LogTemp, Warning, TEXT("%s is off the nav mesh at %s : it cannot patrol. Check the Nav Mesh Bounds Volume covers it (press P)"),
            *BotPawn->GetName(), *BotPawn->GetActorLocation().ToString());
        return EStateTreeRunStatus::Failed;
    }

    const FVector BotLocation = BotNavLocation.Location;

    // 1. A fight was heard : go and look
    ASkirmishBotController* SkirmishBotController = Cast<ASkirmishBotController>(AIController);
    FVector NoiseLocation;

    if (IsValid(SkirmishBotController) && SkirmishBotController->ConsumeRecentNoise(NoiseLocation))
    {
        FNavLocation NoisePoint;
        if (NavigationSystem->ProjectPointToNavigation(NoiseLocation, NoisePoint, FVector(500.f, 500.f, 500.f)))
        {
            InstanceData.PatrolLocation = NoisePoint.Location;
            return EStateTreeRunStatus::Running;
        }
    }

    // 2. Explore : somewhere far away on the map. Player Starts are spread over the whole map, so they make good goals
    if (InstanceData.bExploreWholeMap)
    {
        TArray<FVector> Goals;

        for (TActorIterator<APlayerStart> It(BotPawn->GetWorld()); It; ++It)
        {
            const FVector StartLocation = It->GetActorLocation();

            if (FVector::Dist(BotLocation, StartLocation) >= InstanceData.MinTravelDistance)
            {
                Goals.Add(StartLocation);
            }
        }

        // A few random points too, so bots do not only walk between spawns
        for (int32 Try = 0; Try < 4; Try++)
        {
            FNavLocation FarPoint;
            if (NavigationSystem->GetRandomReachablePointInRadius(BotLocation, InstanceData.MinTravelDistance * 4.f, FarPoint)
                && FVector::Dist(BotLocation, FarPoint.Location) >= InstanceData.MinTravelDistance)
            {
                Goals.Add(FarPoint.Location);
            }
        }

        // Shuffle through them until one has a path
        while (Goals.Num() > 0)
        {
            const int32 Index = FMath::RandRange(0, Goals.Num() - 1);
            FNavLocation GoalPoint;

            if (NavigationSystem->ProjectPointToNavigation(Goals[Index], GoalPoint, FVector(300.f, 300.f, 300.f)))
            {
                const UNavigationPath* Path = NavigationSystem->FindPathToLocationSynchronously(BotPawn->GetWorld(), BotLocation, GoalPoint.Location, BotPawn);

                if (Path && Path->IsValid() && !Path->IsPartial())
                {
                    InstanceData.PatrolLocation = GoalPoint.Location;
                    return EStateTreeRunStatus::Running;
                }
            }

            Goals.RemoveAtSwap(Index);
        }
    }

    // 3. Fallback : anywhere nearby
    FNavLocation RandomPoint;
    if (!NavigationSystem->GetRandomReachablePointInRadius(BotLocation, InstanceData.SearchRadius, RandomPoint))
    {
        UE_LOG(LogTemp, Warning, TEXT("%s found no patrol point from %s"), *BotPawn->GetName(), *BotLocation.ToString());
        return EStateTreeRunStatus::Failed;
    }

    InstanceData.PatrolLocation = RandomPoint.Location;

    // Keep running so the output stays available to the child state
    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSkirmishBotMoveToTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController))
    {
        return EStateTreeRunStatus::Failed;
    }

    EPathFollowingRequestResult::Type Result;
    if (IsValid(InstanceData.TargetActor))
    {
        Result = AIController->MoveToActor(InstanceData.TargetActor, InstanceData.AcceptanceRadius);
    }
    else
    {
        Result = AIController->MoveToLocation(InstanceData.Destination, InstanceData.AcceptanceRadius);
    }

    if (Result == EPathFollowingRequestResult::Failed)
    {
        return EStateTreeRunStatus::Failed;
    }

    if (Result == EPathFollowingRequestResult::AlreadyAtGoal)
    {
        return EStateTreeRunStatus::Succeeded;
    }

    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSkirmishBotMoveToTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController))
    {
        return EStateTreeRunStatus::Failed;
    }

    UPathFollowingComponent* PathFollowingComponent = AIController->GetPathFollowingComponent();
    if (!IsValid(PathFollowingComponent))
    {
        return EStateTreeRunStatus::Failed;
    }

    // Idle means the move has finished
    if (PathFollowingComponent->GetStatus() == EPathFollowingStatus::Idle)
    {
        return EStateTreeRunStatus::Succeeded;
    }

    return EStateTreeRunStatus::Running;
}

void FSkirmishBotMoveToTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController))
    {
        return;
    }

    // Leaving the state early (for example, a player was spotted) - stop walking
    UPathFollowingComponent* PathFollowingComponent = AIController->GetPathFollowingComponent();
    if (IsValid(PathFollowingComponent) && PathFollowingComponent->GetStatus() != EPathFollowingStatus::Idle)
    {
        AIController->StopMovement();
    }
}

EStateTreeRunStatus FSkirmishBotFocusTargetTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController) || !IsValid(InstanceData.TargetActor))
    {
        return EStateTreeRunStatus::Failed;
    }

    AIController->SetFocus(InstanceData.TargetActor);

    ACharacter* Character = InstanceData.Character;
    if (IsValid(Character))
    {
        UCharacterMovementComponent* CharacterMovement = Character->GetCharacterMovement();
        if (IsValid(CharacterMovement))
        {
            // Turn towards the focus, not the movement direction
            CharacterMovement->bOrientRotationToMovement = false;
            CharacterMovement->bUseControllerDesiredRotation = true;
        }
    }

    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSkirmishBotFocusTargetTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController))
    {
        return EStateTreeRunStatus::Failed;
    }

    // The closest target can change - keep the focus up to date
    if (IsValid(InstanceData.TargetActor) && AIController->GetFocusActor() != InstanceData.TargetActor)
    {
        AIController->SetFocus(InstanceData.TargetActor);
    }

    return EStateTreeRunStatus::Running;
}

void FSkirmishBotFocusTargetTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    AAIController* AIController = InstanceData.AIController;
    if (IsValid(AIController))
    {
        AIController->ClearFocus(EAIFocusPriority::Gameplay);
    }

    ACharacter* Character = InstanceData.Character;
    if (!IsValid(Character))
    {
        return;
    }

    UCharacterMovementComponent* CharacterMovement = Character->GetCharacterMovement();
    if (IsValid(CharacterMovement))
    {
        CharacterMovement->bOrientRotationToMovement = true;
        CharacterMovement->bUseControllerDesiredRotation = false;
    }
}

// Where to aim : the head bone if wanted, plus a lead for moving targets
static FVector GetAimPoint(const FSkirmishBotShootTargetInstanceData& InstanceData, AActor* TargetActor, const FVector& Start)
{
    FVector AimPoint = TargetActor->GetActorLocation();

    if (InstanceData.Settings.bAimAtHead)
    {
        ACharacter* TargetCharacter = Cast<ACharacter>(TargetActor);
        if (IsValid(TargetCharacter))
        {
            USkeletalMeshComponent* SkeletalMesh = TargetCharacter->GetMesh();
            if (IsValid(SkeletalMesh) && SkeletalMesh->DoesSocketExist(InstanceData.HeadBoneName))
            {
                AimPoint = SkeletalMesh->GetSocketLocation(InstanceData.HeadBoneName);
            }
        }
    }

    // Lead : aim where the target will be when a slow bullet arrives
    if (InstanceData.ProjectileSpeed > 0.f && InstanceData.Settings.LeadAmount > 0.f)
    {
        const float TravelTime = FVector::Dist(Start, AimPoint) / InstanceData.ProjectileSpeed;
        AimPoint += TargetActor->GetVelocity() * TravelTime * InstanceData.Settings.LeadAmount;
    }

    return AimPoint;
}

// 0 when standing still, 1 at full speed
static float GetSpeedRatio(APawn* BotPawn)
{
    UPawnMovementComponent* PawnMovement = BotPawn->GetMovementComponent();
    if (!IsValid(PawnMovement) || PawnMovement->GetMaxSpeed() <= 0.f)
    {
        return 0.f;
    }

    return FMath::Clamp(BotPawn->GetVelocity().Size2D() / PawnMovement->GetMaxSpeed(), 0.f, 1.f);
}

// How many shots the next tap, burst or spray has
static int32 GetShotsForNextBurst(const FSkirmishBotShootSettings& Settings)
{
    switch (Settings.FireMode)
    {
    case ESkirmishBotFireMode::Tap:
        return 1;
    case ESkirmishBotFireMode::Burst:
        return Settings.BurstSize;
    case ESkirmishBotFireMode::Spray:
        return TNumericLimits<int32>::Max();
    case ESkirmishBotFireMode::Mixed:
        return FMath::RandBool() ? 1 : Settings.BurstSize;
    }

    return 1;
}

// Fires one shot with the bot's current weapon. Skirmish does the rest : pattern, damage, effects, kill feed
static void FireShot(const FSkirmishBotShootTargetInstanceData& InstanceData, float AimErrorDegrees)
{
    AAIController* AIController = InstanceData.AIController;
    AActor* TargetActor = InstanceData.TargetActor;

    if (!IsValid(AIController) || !IsValid(TargetActor))
    {
        return;
    }

    APawn* BotPawn = AIController->GetPawn();
    IWeaponHolder* WeaponHolder = Cast<IWeaponHolder>(BotPawn);

    if (!IsValid(BotPawn) || !WeaponHolder)
    {
        return;
    }

    const FVector Start = BotPawn->GetPawnViewLocation();
    WeaponHolder->FireAt(GetAimPoint(InstanceData, TargetActor, Start), AimErrorDegrees);
}

EStateTreeRunStatus FSkirmishBotShootTargetTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    // React first, then shoot
    InstanceData.TimeUntilNextShot = InstanceData.Settings.ReactionTime;
    InstanceData.ShotsLeftInBurst = GetShotsForNextBurst(InstanceData.Settings);

    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSkirmishBotShootTargetTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
    const FSkirmishBotShootSettings& Settings = InstanceData.Settings;

    InstanceData.TimeUntilNextShot -= DeltaTime;
    if (InstanceData.TimeUntilNextShot > 0.f)
    {
        return EStateTreeRunStatus::Running;
    }

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController))
    {
        return EStateTreeRunStatus::Failed;
    }

    APawn* BotPawn = AIController->GetPawn();
    if (!IsValid(BotPawn))
    {
        return EStateTreeRunStatus::Failed;
    }

    // Counter-strafe : wait until the bot has (almost) stopped. Spray fires on the move
    const bool bCanFireWhileMoving = Settings.FireMode == ESkirmishBotFireMode::Spray;
    if (!bCanFireWhileMoving && BotPawn->GetVelocity().Size2D() > Settings.MaxFireSpeed)
    {
        return EStateTreeRunStatus::Running;
    }

    // Moving makes the shot less accurate
    const float AimErrorDegrees = Settings.AimErrorDegrees + Settings.MovingAimErrorDegrees * GetSpeedRatio(BotPawn);
    FireShot(InstanceData, AimErrorDegrees);

    InstanceData.ShotsLeftInBurst--;
    if (InstanceData.ShotsLeftInBurst > 0)
    {
        InstanceData.TimeUntilNextShot = Settings.ShotInterval;
    }
    else
    {
        // Tap or burst over - pause, then pick the next one
        InstanceData.ShotsLeftInBurst = GetShotsForNextBurst(Settings);
        InstanceData.TimeUntilNextShot = Settings.BurstCooldown;
    }

    // Keeps shooting for as long as the state is active
    return EStateTreeRunStatus::Running;
}

// Starts one side step, left or right of the target. Returns false if there is nowhere to step
static bool StartStrafeStep(FSkirmishBotStrafeInstanceData& InstanceData)
{
    AAIController* AIController = InstanceData.AIController;
    AActor* TargetActor = InstanceData.TargetActor;
    if (!IsValid(AIController) || !IsValid(TargetActor))
    {
        return false;
    }

    APawn* BotPawn = AIController->GetPawn();
    if (!IsValid(BotPawn))
    {
        return false;
    }

    UNavigationSystemV1* NavigationSystem = UNavigationSystemV1::GetCurrent(BotPawn->GetWorld());
    if (!IsValid(NavigationSystem))
    {
        return false;
    }

    // Sideways is measured from the target, so each step keeps about the same distance to it
    const FVector BotLocation = BotPawn->GetActorLocation();
    const FVector ToTarget = (TargetActor->GetActorLocation() - BotLocation).GetSafeNormal2D();
    const FVector Right = FVector::CrossProduct(FVector::UpVector, ToTarget);

    const FSkirmishBotStrafeSettings& Settings = InstanceData.Settings;
    const float StepDistance = FMath::FRandRange(Settings.MinStepDistance, Settings.MaxStepDistance);

    // Try the chosen side first. If it is blocked (a wall, the edge of the Nav Mesh), try the other side
    for (int32 Attempt = 0; Attempt < 2; ++Attempt)
    {
        const FVector StepLocation = BotLocation + Right * InstanceData.Direction * StepDistance;

        FNavLocation NavLocation;
        if (NavigationSystem->ProjectPointToNavigation(StepLocation, NavLocation, FVector(50.f, 50.f, 200.f)))
        {
            const EPathFollowingRequestResult::Type Result = AIController->MoveToLocation(NavLocation.Location, 20.f);
            if (Result != EPathFollowingRequestResult::Failed)
            {
                InstanceData.bStepping = true;
                return true;
            }
        }

        InstanceData.Direction *= -1.f;
    }

    return false;
}

EStateTreeRunStatus FSkirmishBotStrafeTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
    const FSkirmishBotStrafeSettings& Settings = InstanceData.Settings;

    InstanceData.StepsLeft = FMath::RandRange(Settings.MinSteps, FMath::Max(Settings.MinSteps, Settings.MaxSteps));
    InstanceData.Direction = FMath::RandBool() ? 1.f : -1.f;
    InstanceData.PauseTimeLeft = 0.f;
    InstanceData.bStepping = false;

    if (!StartStrafeStep(InstanceData))
    {
        return EStateTreeRunStatus::Failed;
    }

    return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FSkirmishBotStrafeTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);
    const FSkirmishBotStrafeSettings& Settings = InstanceData.Settings;

    AAIController* AIController = InstanceData.AIController;
    if (!IsValid(AIController))
    {
        return EStateTreeRunStatus::Failed;
    }

    if (InstanceData.bStepping)
    {
        UPathFollowingComponent* PathFollowingComponent = AIController->GetPathFollowingComponent();
        if (!IsValid(PathFollowingComponent))
        {
            return EStateTreeRunStatus::Failed;
        }

        // Still stepping
        if (PathFollowingComponent->GetStatus() != EPathFollowingStatus::Idle)
        {
            return EStateTreeRunStatus::Running;
        }

        // Step finished - stop for a moment
        InstanceData.bStepping = false;
        InstanceData.PauseTimeLeft = FMath::FRandRange(Settings.MinPause, Settings.MaxPause);
        return EStateTreeRunStatus::Running;
    }

    InstanceData.PauseTimeLeft -= DeltaTime;
    if (InstanceData.PauseTimeLeft > 0.f)
    {
        return EStateTreeRunStatus::Running;
    }

    InstanceData.StepsLeft--;
    if (InstanceData.StepsLeft <= 0)
    {
        return EStateTreeRunStatus::Succeeded;
    }

    // Mix it up : sometimes the same way again (left, left), sometimes back (left, right)
    if (FMath::FRand() < Settings.ChangeDirectionChance)
    {
        InstanceData.Direction *= -1.f;
    }

    // Boxed in on both sides - finish and let EQS find a better position
    if (!StartStrafeStep(InstanceData))
    {
        return EStateTreeRunStatus::Succeeded;
    }

    return EStateTreeRunStatus::Running;
}

void FSkirmishBotStrafeTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    // Leaving in the middle of a step - stop walking
    AAIController* AIController = InstanceData.AIController;
    if (InstanceData.bStepping && IsValid(AIController))
    {
        AIController->StopMovement();
    }

    InstanceData.bStepping = false;
}

EStateTreeRunStatus FSkirmishBotDifficultyTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
    FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

    // No difficulty asset : the struct defaults (Normal) are used
    ASkirmishBotController* SkirmishBotController = Cast<ASkirmishBotController>(InstanceData.AIController);
    if (!IsValid(SkirmishBotController))
    {
        return EStateTreeRunStatus::Running;
    }

    USkirmishBotDifficulty* SkirmishBotDifficulty = SkirmishBotController->GetDifficulty();
    if (!IsValid(SkirmishBotDifficulty))
    {
        return EStateTreeRunStatus::Running;
    }

    InstanceData.StrafeSettings = SkirmishBotDifficulty->Strafe;
    InstanceData.ShootSettings = SkirmishBotDifficulty->Shoot;

    // A global task keeps running, so its outputs stay available
    return EStateTreeRunStatus::Running;
}
