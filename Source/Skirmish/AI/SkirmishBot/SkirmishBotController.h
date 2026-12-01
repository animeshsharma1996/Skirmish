// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "SkirmishBotController.generated.h"

class UStateTreeAIComponent;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class USkirmishBotDifficulty;

UCLASS()
class SKIRMISH_API ASkirmishBotController : public AAIController
{
	GENERATED_BODY()

public:
    ASkirmishBotController();

    // Friendly, Neutral or Hostile - AI Perception asks this for every pawn the bot senses
    virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& Other) const override;

    USkirmishBotDifficulty* GetDifficulty() const;

    void SetDifficulty(USkirmishBotDifficulty* NewDifficulty) { Difficulty = NewDifficulty; }

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

    UPROPERTY(VisibleAnywhere, Category = "AI")
    TObjectPtr<UStateTreeAIComponent> StateTreeAI;

    UPROPERTY(VisibleAnywhere, Category = "AI")
    TObjectPtr<UAIPerceptionComponent> AIPerception;

    UPROPERTY(VisibleAnywhere, Category = "AI")
    TObjectPtr<UAISenseConfig_Sight> SightConfig;

    // Empty = the default (Normal) values in the State Tree tasks
    UPROPERTY(EditDefaultsOnly, Category = "Difficulty")
    TObjectPtr<USkirmishBotDifficulty> Difficulty;
};
