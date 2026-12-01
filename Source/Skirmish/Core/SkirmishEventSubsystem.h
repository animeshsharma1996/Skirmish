#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SkirmishGameState.h"
#include "SkirmishEventSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnEliminationEvent, const FString&, KillerName, const FString&, VictimName, const FString&, WeaponName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPhaseChangedEvent, ESkirmishMatchPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnLocalAmmoChangedEvent, int32, Ammo, int32, ReserveAmmo, bool, bIsReloading);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLobbyChangedEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLocalHealthChangedEvent, float, Health, float, MaxHaealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLocalHitMarkerEvent, bool, bKill, bool, bHeadshot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLocalDamageTakenEvent, FVector, SourceLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLocalAimBlockedEvent, bool, bBlocked);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSpectateChangedEvent, const FString&, TargetName, const FString&, ViewName);

UCLASS()
class SKIRMISH_API USkirmishEventSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnEliminationEvent OnElimination;

    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnPhaseChangedEvent OnPhaseChanged;

    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnLocalAmmoChangedEvent OnLocalAmmoChanged;

    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnLobbyChangedEvent OnLobbyChanged;

    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnLocalHealthChangedEvent OnLocalHealthChanged;

    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnLocalHitMarkerEvent OnLocalHitMarker;

    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnLocalDamageTakenEvent OnLocalDamageTaken;

    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnLocalAimBlockedEvent OnLocalAimBlocked;

    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnSpectateChangedEvent OnSpectateChanged;
};
