#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SkirmishMenuHUD.generated.h"

class UUserWidget;
class USkirmishMainMenuWidget;
class USkirmishSessionsMenuWidget;

/** The HUD of the main menu map : swaps between the main menu and the sessions menu */
UCLASS()
class SKIRMISH_API ASkirmishMenuHUD : public AHUD
{
    GENERATED_BODY()

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<USkirmishMainMenuWidget> MainMenuClass;

    UPROPERTY(EditDefaultsOnly, Category = "UI")
    TSubclassOf<USkirmishSessionsMenuWidget> SessionsMenuClass;

    UPROPERTY()
    TObjectPtr<USkirmishMainMenuWidget> MainMenu;

    UPROPERTY()
    TObjectPtr<USkirmishSessionsMenuWidget> SessionsMenu;

    UFUNCTION()
    void ShowMainMenu();

    UFUNCTION()
    void ShowSessionsMenu();

private:
    void FocusMenu(UUserWidget* Menu);
};
