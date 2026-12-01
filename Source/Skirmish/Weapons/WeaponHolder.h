#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "WeaponHolder.generated.h"

class ASkirmishWeapon;

UINTERFACE(MinimalAPI)
class UWeaponHolder : public UInterface
{
    GENERATED_BODY()
};

class SKIRMISH_API IWeaponHolder
{
    GENERATED_BODY()

public:
    virtual ASkirmishWeapon* GetCurrentWeapon() const = 0;
    virtual bool IsAiming() const = 0;
    virtual bool IsFirstPerson() const { return false; }

    /** This screen shows the first person view : your own character in first person, or a bot a spectator watches through */
    virtual bool IsFirstPersonOnThisScreen() const { return false; }

    /** Server only : fire the current weapon at a point, with extra spread (bots) */
    virtual void FireAt(const FVector& AimTarget, float ExtraSpreadDegrees) {}
};
