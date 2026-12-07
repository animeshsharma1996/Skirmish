#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "SkirmishBotCombatTypes.h"
#include "SkirmishBotStateTreeTasks.generated.h"

class AAIController;
class ACharacter;

USTRUCT()
struct FSkirmishBotSenseTargetInstanceData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context")
    TObjectPtr<AAIController> AIController;

    UPROPERTY(VisibleAnywhere, Category = "Output")
    TObjectPtr<AActor> TargetActor;

    UPROPERTY(VisibleAnywhere, Category = "Output")
    bool bHasTarget = false;

    UPROPERTY(VisibleAnywhere, Category = "Output")
    float DistanceToTarget = 0.f;
};

USTRUCT(meta = (DisplayName = "SkirmishBot Sense Target", Category = "SkirmishBot"))
struct SKIRMISH_API FSkirmishBotSenseTargetTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()

    using FInstanceDataType = FSkirmishBotSenseTargetInstanceData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

// ---------- Find Patrol Point ----------

USTRUCT()
struct FSkirmishBotFindPatrolPointInstanceData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context")
    TObjectPtr<AAIController> AIController;

    UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "100.0", Units = "cm"))
    float SearchRadius = 2000.f;

    /** Explore like a player : pick a point anywhere on the map, not just nearby. Search Radius is the fallback */
    UPROPERTY(EditAnywhere, Category = "Parameter")
    bool bExploreWholeMap = true;

    /** An explore point is at least this far away, so the bot crosses the map instead of shuffling on the spot */
    UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", Units = "cm"))
    float MinTravelDistance = 1500.f;

    UPROPERTY(VisibleAnywhere, Category = "Output")
    FVector PatrolLocation = FVector::ZeroVector;
};

USTRUCT(meta = (DisplayName = "SkirmishBot Find Patrol Point", Category = "SkirmishBot"))
struct SKIRMISH_API FSkirmishBotFindPatrolPointTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()

    FSkirmishBotFindPatrolPointTask()
    {
        bShouldCallTick = false;
    }

    using FInstanceDataType = FSkirmishBotFindPatrolPointInstanceData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

// ---------- Move To ----------

USTRUCT()
struct FSkirmishBotMoveToInstanceData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context")
    TObjectPtr<AAIController> AIController;

    // Used when no Target Actor is bound
    UPROPERTY(EditAnywhere, Category = "Parameter")
    FVector Destination = FVector::ZeroVector;

    // If bound, the bot follows this actor instead
    UPROPERTY(EditAnywhere, Category = "Parameter")
    TObjectPtr<AActor> TargetActor;

    UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", Units = "cm"))
    float AcceptanceRadius = 100.f;
};

USTRUCT(meta = (DisplayName = "SkirmishBot Move To", Category = "SkirmishBot"))
struct SKIRMISH_API FSkirmishBotMoveToTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()

    using FInstanceDataType = FSkirmishBotMoveToInstanceData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
    virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

// ---------- Focus Target ----------

USTRUCT()
struct FSkirmishBotFocusTargetInstanceData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context")
    TObjectPtr<AAIController> AIController;

    UPROPERTY(EditAnywhere, Category = "Context")
    TObjectPtr<ACharacter> Character;

    UPROPERTY(EditAnywhere, Category = "Input")
    TObjectPtr<AActor> TargetActor;
};

USTRUCT(meta = (DisplayName = "SkirmishBot Focus Target", Category = "SkirmishBot"))
struct SKIRMISH_API FSkirmishBotFocusTargetTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()

    using FInstanceDataType = FSkirmishBotFocusTargetInstanceData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
    virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

// ---------- Shoot Target ----------

USTRUCT()
struct FSkirmishBotShootTargetInstanceData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context")
    TObjectPtr<AAIController> AIController;

    UPROPERTY(EditAnywhere, Category = "Input")
    TObjectPtr<AActor> TargetActor;

    UPROPERTY(EditAnywhere, Category = "Parameter")
    FSkirmishBotShootSettings Settings;

    // ---- Weapon values - the same at every difficulty ----

    UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0"))
    float Damage = 10.f;

    UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "100.0", Units = "cm"))
    float Range = 3000.f;

    // 0 = hitscan (no travel time, no lead needed). In Skirmish, set this to the bullet speed
    UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0.0", Units = "cm/s"))
    float ProjectileSpeed = 0.f;

    UPROPERTY(EditAnywhere, Category = "Parameter")
    FName HeadBoneName = TEXT("head");

    // The task's own state - not shown in the editor
    UPROPERTY()
    float TimeUntilNextShot = 0.f;

    UPROPERTY()
    int32 ShotsLeftInBurst = 0;
};

USTRUCT(meta = (DisplayName = "SkirmishBot Shoot Target", Category = "SkirmishBot"))
struct SKIRMISH_API FSkirmishBotShootTargetTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()

    using FInstanceDataType = FSkirmishBotShootTargetInstanceData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

// ---------- Strafe ----------

USTRUCT()
struct FSkirmishBotStrafeInstanceData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context")
    TObjectPtr<AAIController> AIController;

    UPROPERTY(EditAnywhere, Category = "Input")
    TObjectPtr<AActor> TargetActor;

    UPROPERTY(EditAnywhere, Category = "Parameter")
    FSkirmishBotStrafeSettings Settings;

    // The task's own state - not shown in the editor
    UPROPERTY()
    int32 StepsLeft = 0;

    // 1 = right, -1 = left
    UPROPERTY()
    float Direction = 1.f;

    UPROPERTY()
    float PauseTimeLeft = 0.f;

    UPROPERTY()
    bool bStepping = false;
};

USTRUCT(meta = (DisplayName = "SkirmishBot Strafe", Category = "SkirmishBot"))
struct SKIRMISH_API FSkirmishBotStrafeTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()

    using FInstanceDataType = FSkirmishBotStrafeInstanceData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
    virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
    virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

// ---------- Difficulty (global task) ----------

USTRUCT()
struct FSkirmishBotDifficultyInstanceData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Context")
    TObjectPtr<AAIController> AIController;

    UPROPERTY(VisibleAnywhere, Category = "Output")
    FSkirmishBotStrafeSettings StrafeSettings;

    UPROPERTY(VisibleAnywhere, Category = "Output")
    FSkirmishBotShootSettings ShootSettings;
};

USTRUCT(meta = (DisplayName = "SkirmishBot Difficulty", Category = "SkirmishBot"))
struct SKIRMISH_API FSkirmishBotDifficultyTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()

    FSkirmishBotDifficultyTask()
    {
        bShouldCallTick = false;
    }

    using FInstanceDataType = FSkirmishBotDifficultyInstanceData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

class SKIRMISH_API SkirmishBotStateTreeTasks
{
public:
	SkirmishBotStateTreeTasks();
	~SkirmishBotStateTreeTasks();
};
