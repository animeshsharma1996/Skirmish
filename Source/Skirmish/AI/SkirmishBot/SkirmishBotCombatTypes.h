#pragma once

#include "CoreMinimal.h"
#include "SkirmishBotCombatTypes.generated.h"

// How a SkirmishBot strafes while it fights
USTRUCT(BlueprintType)
struct FSkirmishBotStrafeSettings
{
    GENERATED_BODY()

    // Number of side steps before the bot looks for a new firing position
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strafe", meta = (ClampMin = "1"))
    int32 MinSteps = 2;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strafe", meta = (ClampMin = "1"))
    int32 MaxSteps = 4;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strafe", meta = (ClampMin = "20.0", Units = "cm"))
    float MinStepDistance = 120.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strafe", meta = (ClampMin = "20.0", Units = "cm"))
    float MaxStepDistance = 280.f;

    // A short stop after each step - the moment a good player shoots
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strafe", meta = (ClampMin = "0.0", Units = "s"))
    float MinPause = 0.2f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strafe", meta = (ClampMin = "0.0", Units = "s"))
    float MaxPause = 0.45f;

    // Chance the next step goes the other way : 0 = never switch, 1 = always switch
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strafe", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float ChangeDirectionChance = 0.55f;
};

UENUM(BlueprintType)
enum class ESkirmishBotFireMode : uint8
{
    Tap,    // one shot, then a pause
    Burst,  // a few quick shots, then a pause
    Spray,  // keeps firing, even while moving
    Mixed   // picks Tap or Burst at random - harder to read
};

// How a SkirmishBot shoots
USTRUCT(BlueprintType)
struct FSkirmishBotShootSettings
{
    GENERATED_BODY()

    // Delay before the first shot after engaging
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot", meta = (ClampMin = "0.0", Units = "s"))
    float ReactionTime = 0.5f;

    // How far a shot can miss when standing still
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot", meta = (ClampMin = "0.0", ClampMax = "20.0", Units = "Degrees"))
    float AimErrorDegrees = 3.f;

    // Extra miss angle at full running speed
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot", meta = (ClampMin = "0.0", ClampMax = "30.0", Units = "Degrees"))
    float MovingAimErrorDegrees = 8.f;

    // Above this speed the bot waits to fire (counter-strafe). Spray ignores it
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot", meta = (ClampMin = "0.0", Units = "cm/s"))
    float MaxFireSpeed = 150.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot")
    ESkirmishBotFireMode FireMode = ESkirmishBotFireMode::Burst;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot", meta = (ClampMin = "1"))
    int32 BurstSize = 3;

    // Time between shots in a burst or spray
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot", meta = (ClampMin = "0.03", Units = "s"))
    float ShotInterval = 0.12f;

    // Pause after a tap or burst
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot", meta = (ClampMin = "0.0", Units = "s"))
    float BurstCooldown = 0.4f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot")
    bool bAimAtHead = false;

    // 0 = aim where the target is, 1 = aim where it will be when the bullet arrives
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shoot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float LeadAmount = 0.5f;
};
