// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "SkirmishTypes.h"
#include "SkirmishGameState.generated.h"

class ASkirmishPlayerState;

UENUM(BlueprintType)
enum class ESkirmishMatchPhase : uint8
{
    Warmup,
    InProgress,
    MatchOver
};

UCLASS()
class SKIRMISH_API ASkirmishGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void SetPhase(ESkirmishMatchPhase NewPhase);

    ESkirmishMatchPhase GetPhase() const { return Phase; }

    bool CanDealDamage() const { return Phase == ESkirmishMatchPhase::InProgress; }
    bool CanFire() const { return Phase != ESkirmishMatchPhase::MatchOver; }

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
    int32 RemainingSeconds = 0;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
    TObjectPtr<APlayerState> Winner;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
    ESkirmishGameType GameType = ESkirmishGameType::AllVsAll;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
    TArray<int32> TeamScores;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
    int32 WinningTeam = INDEX_NONE;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
    bool bWaitingForPlayers = false;

    UFUNCTION(NetMulticast, Reliable)
    void MulticastElimination(const FString& KillerName, const FString& VictimName, const FString& WeaponName);

    UFUNCTION(BlueprintPure, Category = "Match")
    FString GetPhaseText() const;

    /** The team score, and only this player's K / D - everyone else is on the Tab scoreboard */
    UFUNCTION(BlueprintPure, Category = "Match")
    FString GetScoreboardText(const ASkirmishPlayerState* LocalPlayerState) const;

    bool IsTeamGame() const { return GameType == ESkirmishGameType::Team; }
    static FString GetTeamName(int32 TeamIndex);

protected:
    UPROPERTY(ReplicatedUsing = OnRep_Phase, BlueprintReadOnly, Category = "Match")
    ESkirmishMatchPhase Phase = ESkirmishMatchPhase::Warmup;

    UFUNCTION()
    void OnRep_Phase();

    void HandlePhaseChanged();
};
