#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkirmishScoreboardRowWidget.generated.h"

class UTextBlock;

UCLASS()
class SKIRMISH_API USkirmishScoreboardRowWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Setup(const FString& PlayerName, int32 Kills, int32 Deaths, int32 PingMs, const FLinearColor& Color);

protected:
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> NameText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> KillsText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> DeathsText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PingText;
};
