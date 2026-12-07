// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "SkirmishBotController.generated.h"

class UStateTreeAIComponent;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UAISenseConfig_Hearing;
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

    /** Where to look next : the last enemy noise heard, or where an enemy was last seen, if it is recent. Used once, then forgotten */
    bool ConsumeRecentNoise(FVector& OutLocation);

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

    UPROPERTY(VisibleAnywhere, Category = "AI")
    TObjectPtr<UStateTreeAIComponent> StateTreeAI;

    UPROPERTY(VisibleAnywhere, Category = "AI")
    TObjectPtr<UAIPerceptionComponent> AIPerception;

    UPROPERTY(VisibleAnywhere, Category = "AI")
    TObjectPtr<UAISenseConfig_Sight> SightConfig;

    UPROPERTY(VisibleAnywhere, Category = "AI")
    TObjectPtr<UAISenseConfig_Hearing> HearingConfig;

    /** How far the bot sees an enemy, like a player scanning the map */
    UPROPERTY(EditDefaultsOnly, Category = "AI")
    float SightRadius = 5000.f;

    /** How far away a gunshot is heard. Footsteps report a shorter range themselves */
    UPROPERTY(EditDefaultsOnly, Category = "AI")
    float HearingRange = 5000.f;

    /** A noise older than this is not worth investigating */
    UPROPERTY(EditDefaultsOnly, Category = "AI")
    float NoiseMemory = 5.f;

    /** Running speed. Players run at 500 */
    UPROPERTY(EditDefaultsOnly, Category = "Movement")
    float RunSpeed = 600.f;

    UFUNCTION()
    void HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

    FVector LastNoiseLocation = FVector::ZeroVector;
    float LastNoiseTime = -1000.f;

    // Empty = the default (Normal) values in the State Tree tasks
    UPROPERTY(EditDefaultsOnly, Category = "Difficulty")
    TObjectPtr<USkirmishBotDifficulty> Difficulty;
};
