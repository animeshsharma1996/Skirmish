// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/SkirmishTypes.h"
#include "SkirmishPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class USkirmishSessionSubsystem;
class UInputAction;
class ASkirmishCharacter;

UCLASS(abstract)
class ASkirmishPlayerController : public APlayerController
{
	GENERATED_BODY()
	
protected:
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	UFUNCTION(Exec)
	void EOSLogin(const FString& CredentialName);

	UFUNCTION(Exec)
	void HostGame(const FString& GameTypeName);

	UFUNCTION(Exec)
	void FindGames();

	UFUNCTION(Exec)
	void FindServers();

	UFUNCTION(Exec)
	void JoinGame(int32 Index);

	UFUNCTION(Exec)
	void QuickMatch(const FString& GameTypeName);

	UFUNCTION(Exec)
	void LeaveGame();

	UFUNCTION(Server, Reliable)
	void ServerSetReady(bool bReady);

	USkirmishSessionSubsystem* GetSkirmishSession() const;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MenuAction;

	void ToggleMenu();

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> ScoreboardAction;

	void OpenScoreboard();
	void CloseScoreboard();
	void ApplyStartCameraMode();

	/** Bots Only : the same actions as Fire, Aim and Toggle Camera */
	UPROPERTY(EditAnywhere, Category = "Input|Spectating")
	TObjectPtr<UInputAction> SpectateNextAction;

	UPROPERTY(EditAnywhere, Category = "Input|Spectating")
	TObjectPtr<UInputAction> SpectatePreviousAction;

	UPROPERTY(EditAnywhere, Category = "Input|Spectating")
	TObjectPtr<UInputAction> SpectateViewAction;

	virtual void PlayerTick(float DeltaTime) override;

	ESkirmishSpectateView SpectateView = ESkirmishSpectateView::ThirdPerson;
	TWeakObjectPtr<ASkirmishCharacter> SpectatedCharacter;
	float SpectateSwitchDelay = 0.f;

	bool IsWatchingBots() const;
	void SpectateNext();
	void SpectatePrevious();
	void CycleSpectateView();
	void SpectateStep(int32 Step);
	void ApplySpectateView();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	bool ShouldUseTouchControls() const;

public:
	/** Lobby only : toggles this player's Ready */
	UFUNCTION(Exec)
	void Ready();

	virtual void OnRep_PlayerState() override;
};
