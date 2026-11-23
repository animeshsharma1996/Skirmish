#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkirmishScoreboardWidget.generated.h"

class UVerticalBox;
class USkirmishScoreboardRowWidget;

/** Hold Tab : every player's kills, deaths and ping, best first */
UCLASS()
class SKIRMISH_API USkirmishScoreboardWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> RowList;

    UPROPERTY(EditDefaultsOnly, Category = "Scoreboard")
    TSubclassOf<USkirmishScoreboardRowWidget> RowClass;

    UPROPERTY(EditDefaultsOnly, Category = "Scoreboard")
    TArray<FLinearColor> TeamColors = { FLinearColor(1.f, 0.25f, 0.25f), FLinearColor(0.3f, 0.5f, 1.f) };

private:
    FTimerHandle RefreshTimer;

    void Refresh();
};
