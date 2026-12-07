// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/SkirmishGameState.h"
#include "Core/SkirmishTypes.h"
#include "SkirmishGameMode.generated.h"

class ASkirmishPickup;
class ASkirmishBotController;
class USkirmishBotDifficulty;
class USkeletalMesh;

UCLASS(abstract)
class ASkirmishGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASkirmishGameMode();

	void PlayerEliminated(APawn* Victim, AController* VictimController, AController* KillerController, const FString& WeaponName = FString());
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void BeginPlay() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void GenericPlayerInitialization(AController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	bool CanDamage(AController* InstigatorController, AController* VictimController) const;

	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	/** Every respawn chooses a new start, instead of reusing the first one */
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }

protected :
	UPROPERTY(EditDefaultsOnly, Category = "Players")
	float RespawnDelay = 3.f;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	int32 WarmupTime = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	int32 MatchTime = 180;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	int32 MatchOverTime = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	int32 KillLimit = 10;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	ESkirmishGameType DefaultGameType = ESkirmishGameType::AllVsAll;

	/** Team outlines : [0] Red, [1] Blue */
	UPROPERTY(EditDefaultsOnly, Category = "Players")
	TArray<TObjectPtr<UMaterialInterface>> TeamOutlineMaterials;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	int32 TeamKillLimit = 20;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	int32 MinPlayersToStart = 1;

	void RespawnPlayer(TWeakObjectPtr<AController> Controller);

	/** Dropped where a player is eliminated */
	UPROPERTY(EditDefaultsOnly, Category = "Pickups")
	TSubclassOf<ASkirmishPickup> EliminationPickupClass;

	/** Seconds before an unclaimed pickup disappears */
	UPROPERTY(EditDefaultsOnly, Category = "Pickups")
	float EliminationPickupLifetime = 20.f;

	void SpawnEliminationPickup(const FVector& Location);

	/** One of this many best starts is picked at random */
	UPROPERTY(EditDefaultsOnly, Category = "Spawning")
	int32 SpawnChoices = 3;

	/** Score multiplier for a start an enemy can see */
	UPROPERTY(EditDefaultsOnly, Category = "Spawning")
	float SeenStartPenalty = 0.25f;

	float ScoreStart(const FVector& Location, const TArray<FVector>& EnemyEyes) const;
	bool IsStartBlocked(const FVector& Location) const;

	/** All vs All : the outline every player gets, in their own colour */
	UPROPERTY(EditDefaultsOnly, Category = "Players")
	TObjectPtr<UMaterialInterface> AllVsAllOutlineMaterial;

	FLinearColor PickOutlineColour();

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	TSubclassOf<ASkirmishBotController> BotControllerClass;

	/** Easy, Normal, Hard, Insane : the menu sends the index */
	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	TArray<TObjectPtr<USkirmishBotDifficulty>> BotDifficulties;

	/** Bots Only with no count chosen */
	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	int32 DefaultBotsOnlyCount = 6;

	void SpawnBots();
	void InitPlayerTeam(AController* NewPlayer);

	/** Skins : SCK meshes on the same skeleton. Each player and bot gets one at random for the whole match */
	UPROPERTY(EditDefaultsOnly, Category = "Players")
	TArray<TObjectPtr<USkeletalMesh>> CharacterSkins;

private:
	int32 BotCount = 0;
	int32 BotDifficultyIndex = 1;
	bool bBotsOnly = false;

	FTimerHandle MatchTimer;
	float OutlineHue = 0.f;
	ESkirmishGameType GameType = ESkirmishGameType::AllVsAll;

	bool IsTeamGame() const { return GameType == ESkirmishGameType::Team; }
	int32 PickTeam() const;
	int32 GetLeadingTeam() const;
	void EndTeamMatch(int32 WinningTeam);

	void EnterPhase(ESkirmishMatchPhase NewPhase);
	void TickMatchTimer();
	void EndMatch(APlayerState* Winner);
	void ResetMatch();
	APlayerState* GetTopPlayer() const;
};



