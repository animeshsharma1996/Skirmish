#include "SkirmishMainMenuWidget.h"
#include "Components/Button.h"
#include "Kismet/KismetSystemLibrary.h"

void USkirmishMainMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (PlayButton)
    {
        PlayButton->OnClicked.AddDynamic(this, &USkirmishMainMenuWidget::HandlePlayClicked);
    }

    if (QuitButton)
    {
        QuitButton->OnClicked.AddDynamic(this, &USkirmishMainMenuWidget::HandleQuitClicked);
    }
}

void USkirmishMainMenuWidget::HandlePlayClicked()
{
    // The HUD owns both menus, so it decides what to show
    OnPlayRequested.Broadcast();
}

void USkirmishMainMenuWidget::HandleQuitClicked()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
