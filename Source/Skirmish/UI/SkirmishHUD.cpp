#include "SkirmishHUD.h"
#include "SkirmishHUDWidget.h"
#include "SkirmishPauseMenuWidget.h"
#include "SkirmishScoreboardWidget.h"
#include "SkirmishSpectatorHUDWidget.h"

void ASkirmishHUD::BeginPlay()
{
    Super::BeginPlay();

    APlayerController* PlayerController = GetOwningPlayerController();

    if (!PlayerController)
    {
        return;
    }

    // The main menu left the viewport in UI Only mode - it survives map travel, so hand input back to the game
    PlayerController->SetInputMode(FInputModeGameOnly());
    PlayerController->SetShowMouseCursor(false);

    if (!HUDWidgetClass)
    {
        return;
    }

    HUDWidget = CreateWidget<USkirmishHUDWidget>(PlayerController, HUDWidgetClass);

    if (HUDWidget)
    {
        HUDWidget->AddToViewport();
    }
}

void ASkirmishHUD::TogglePauseMenu()
{
    APlayerController* PlayerController = GetOwningPlayerController();

    if (!PlayerController || !PauseMenuClass)
    {
        return;
    }

    if (PauseMenu && PauseMenu->IsInViewport())
    {
        ClosePauseMenu();
        return;
    }

    if (!PauseMenu)
    {
        PauseMenu = CreateWidget<USkirmishPauseMenuWidget>(PlayerController, PauseMenuClass);

        if (!PauseMenu)
        {
            return;
        }

        PauseMenu->SetIsFocusable(true);
        PauseMenu->OnResumeRequested.AddDynamic(this, &ASkirmishHUD::ClosePauseMenu);
    }

    PauseMenu->AddToViewport(10);

    // Online games never pause - the menu only frees the mouse
    FInputModeGameAndUI InputMode;
    InputMode.SetWidgetToFocus(PauseMenu->TakeWidget());
    PlayerController->SetInputMode(InputMode);
    PlayerController->SetShowMouseCursor(true);
}

void ASkirmishHUD::ClosePauseMenu()
{
    APlayerController* PlayerController = GetOwningPlayerController();

    if (PauseMenu)
    {
        PauseMenu->RemoveFromParent();
    }

    if (PlayerController)
    {
        PlayerController->SetInputMode(FInputModeGameOnly());
        PlayerController->SetShowMouseCursor(false);
    }
}

void ASkirmishHUD::ShowScoreboard(bool bShow)
{
    APlayerController* PlayerController = GetOwningPlayerController();

    if (!PlayerController || !ScoreboardClass)
    {
        return;
    }

    if (!Scoreboard)
    {
        Scoreboard = CreateWidget<USkirmishScoreboardWidget>(PlayerController, ScoreboardClass);

        if (!Scoreboard)
        {
            return;
        }
    }

    if (bShow && !Scoreboard->IsInViewport())
    {
        Scoreboard->AddToViewport(5);
    }
    else if (!bShow)
    {
        Scoreboard->RemoveFromParent();
    }
}

void ASkirmishHUD::ShowSpectatorHUD()
{
    // Only once
    if (SpectatorHUD || !SpectatorHUDClass)
    {
        return;
    }

    APlayerController* PlayerController = GetOwningPlayerController();

    if (!PlayerController)
    {
        return;
    }

    // Watching : your own health and ammo mean nothing, so the game HUD goes
    if (HUDWidget)
    {
        HUDWidget->RemoveFromParent();
    }

    SpectatorHUD = CreateWidget<USkirmishSpectatorHUDWidget>(PlayerController, SpectatorHUDClass);

    if (SpectatorHUD)
    {
        SpectatorHUD->AddToViewport();
    }
}
