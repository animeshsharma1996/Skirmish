#include "SkirmishMenuHUD.h"
#include "SkirmishMainMenuWidget.h"
#include "SkirmishSessionsMenuWidget.h"

void ASkirmishMenuHUD::BeginPlay()
{
    Super::BeginPlay();

    APlayerController* PlayerController = GetOwningPlayerController();

    if (!PlayerController)
    {
        return;
    }

    if (!MainMenuClass || !SessionsMenuClass)
    {
        return;
    }

    MainMenu = CreateWidget<USkirmishMainMenuWidget>(PlayerController, MainMenuClass);
    SessionsMenu = CreateWidget<USkirmishSessionsMenuWidget>(PlayerController, SessionsMenuClass);

    if (!MainMenu)
    {
        return;
    }

    if (!SessionsMenu)
    {
        return;
    }

    MainMenu->OnPlayRequested.AddDynamic(this, &ASkirmishMenuHUD::ShowSessionsMenu);
    SessionsMenu->OnBackRequested.AddDynamic(this, &ASkirmishMenuHUD::ShowMainMenu);

    // Both menus stay in the viewport, only one is visible at a time
    MainMenu->AddToViewport();
    SessionsMenu->AddToViewport();

    PlayerController->SetShowMouseCursor(true);
    ShowMainMenu();
}

void ASkirmishMenuHUD::ShowMainMenu()
{
    if (!MainMenu)
    {
        return;
    }

    if (!SessionsMenu)
    {
        return;
    }

    SessionsMenu->SetVisibility(ESlateVisibility::Collapsed);
    MainMenu->SetVisibility(ESlateVisibility::Visible);
    FocusMenu(MainMenu);
}

void ASkirmishMenuHUD::ShowSessionsMenu()
{
    if (!MainMenu)
    {
        return;
    }

    if (!SessionsMenu)
    {
        return;
    }

    MainMenu->SetVisibility(ESlateVisibility::Collapsed);
    SessionsMenu->SetVisibility(ESlateVisibility::Visible);
    FocusMenu(SessionsMenu);
}

void ASkirmishMenuHUD::FocusMenu(UUserWidget* Menu)
{
    APlayerController* PlayerController = GetOwningPlayerController();

    if (!PlayerController)
    {
        return;
    }

    // Only the menu gets input. Only a focusable widget can take keyboard focus
    Menu->SetIsFocusable(true);

    FInputModeUIOnly InputMode;
    InputMode.SetWidgetToFocus(Menu->TakeWidget());
    PlayerController->SetInputMode(InputMode);
}
