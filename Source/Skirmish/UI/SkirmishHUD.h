#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SkirmishHUD.generated.h"

class USkirmishHUDWidget;
class USkirmishPauseMenuWidget;
class USkirmishScoreboardWidget;
class USkirmishSpectatorHUDWidget;

UCLASS()
class SKIRMISH_API ASkirmishHUD : public AHUD
{
    GENERATED_BODY()

public:
    void TogglePauseMenu();
    void ShowScoreboard(bool bShow);
    void ShowSpectatorHUD();

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<USkirmishHUDWidget> HUDWidgetClass;

    UPROPERTY()
    TObjectPtr<USkirmishHUDWidget> HUDWidget;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<USkirmishPauseMenuWidget> PauseMenuClass;

    UPROPERTY()
    TObjectPtr<USkirmishPauseMenuWidget> PauseMenu;

    UFUNCTION()
    void ClosePauseMenu();

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<USkirmishScoreboardWidget> ScoreboardClass;

    UPROPERTY()
    TObjectPtr<USkirmishScoreboardWidget> Scoreboard;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<USkirmishSpectatorHUDWidget> SpectatorHUDClass;

    UPROPERTY()
    TObjectPtr<USkirmishSpectatorHUDWidget> SpectatorHUD;
};
