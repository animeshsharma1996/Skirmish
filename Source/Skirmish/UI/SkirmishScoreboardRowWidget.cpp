#include "SkirmishScoreboardRowWidget.h"
#include "Components/TextBlock.h"

void USkirmishScoreboardRowWidget::Setup(const FString& PlayerName, int32 Kills, int32 Deaths, int32 PingMs, const FLinearColor& Color)
{
    if (NameText)
    {
        NameText->SetText(FText::FromString(PlayerName));
        NameText->SetColorAndOpacity(FSlateColor(Color));
    }

    if (KillsText)
    {
        KillsText->SetText(FText::AsNumber(Kills));
    }

    if (DeathsText)
    {
        DeathsText->SetText(FText::AsNumber(Deaths));
    }

    if (PingText)
    {
        const FString PingString = PingMs < 0 ? FString(TEXT("BOT")) : FString::Printf(TEXT("%d ms"), PingMs);
        PingText->SetText(FText::FromString(PingString));
    }
}
