#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SkirmishBotCombatTypes.h"
#include "SkirmishBotDifficulty.generated.h"

// One asset per difficulty : Easy, Normal, Hard, Insane
UCLASS(BlueprintType)
class AIFORGAMES_API USkirmishBotDifficulty : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
    FSkirmishBotStrafeSettings Strafe;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shooting")
    FSkirmishBotShootSettings Shoot;

    // How wide the bot can see
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "10.0", ClampMax = "180.0", Units = "Degrees"))
    float SightAngleDegrees = 70.f;
};
