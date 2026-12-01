#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkirmishSpectatorHUDWidget.generated.h"

class UTextBlock;
class USkirmishEventSubsystem;

UCLASS(Abstract)
class SKIRMISH_API USkirmishSpectatorHUDWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> TargetText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> ViewText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> KillFeedText;

    UPROPERTY(EditDefaultsOnly, Category = "Kill Feed")
    int32 MaxFeedLines = 5;

private:
    TArray<FString> FeedLines;

    USkirmishEventSubsystem* GetSkirmishEvent() const;

    UFUNCTION()
    void HandleSpectateChanged(const FString& TargetName, const FString& ViewName);

    UFUNCTION()
    void HandleElimination(const FString& KillerName, const FString& VictimName, const FString& WeaponName);
};
