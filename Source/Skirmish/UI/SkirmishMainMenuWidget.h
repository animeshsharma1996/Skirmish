#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkirmishMainMenuWidget.generated.h"

class UButton;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayRequested);

/** The title screen : Play opens the sessions menu, Quit closes the game */
UCLASS()
class SKIRMISH_API USkirmishMainMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    /** The HUD listens to this and swaps to the sessions menu */
    UPROPERTY(BlueprintAssignable, Category = "Menu")
    FOnPlayRequested OnPlayRequested;

protected:
    virtual void NativeOnInitialized() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> PlayButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> QuitButton;

private:
    UFUNCTION()
    void HandlePlayClicked();

    UFUNCTION()
    void HandleQuitClicked();
};
