#include "SkirmishScoreboardWidget.h"
#include "SkirmishScoreboardRowWidget.h"
#include "Components/VerticalBox.h"
#include "Core/SkirmishGameState.h"
#include "Core/SkirmishPlayerState.h"

void USkirmishScoreboardWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UWorld* World = GetWorld();

    if (World)
    {
        World->GetTimerManager().SetTimer(RefreshTimer, this, &USkirmishScoreboardWidget::Refresh, 0.5f, true);
    }

    Refresh();
}

void USkirmishScoreboardWidget::NativeDestruct()
{
    UWorld* World = GetWorld();

    if (World)
    {
        World->GetTimerManager().ClearTimer(RefreshTimer);
    }

    Super::NativeDestruct();
}

void USkirmishScoreboardWidget::Refresh()
{
    UWorld* World = GetWorld();
    const ASkirmishGameState* SkirmishGameState = World ? World->GetGameState<ASkirmishGameState>() : nullptr;

    if (!RowList || !SkirmishGameState)
    {
        return;
    }

    TArray<ASkirmishPlayerState*> Players;

    for (APlayerState* PlayerState : SkirmishGameState->PlayerArray)
    {
        ASkirmishPlayerState* SkirmishPlayerState = Cast<ASkirmishPlayerState>(PlayerState);

        if (SkirmishPlayerState)
        {
            Players.Add(SkirmishPlayerState);
        }
    }

    // Most kills first, then fewest deaths
    Players.Sort([](const ASkirmishPlayerState& A, const ASkirmishPlayerState& B)
    {
        if (A.GetKills() != B.GetKills())
        {
            return A.GetKills() > B.GetKills();
        }

        return A.GetDeaths() < B.GetDeaths();
    });

    RowList->ClearChildren();

    for (const ASkirmishPlayerState* SkirmishPlayerState : Players)
    {
        USkirmishScoreboardRowWidget* Row = CreateWidget<USkirmishScoreboardRowWidget>(this, RowClass);

        if (!Row)
        {
            continue;
        }

        const int32 TeamIndex = SkirmishPlayerState->GetTeamIndex();
        const bool bHasTeamColor = SkirmishGameState->IsTeamGame() && TeamColors.IsValidIndex(TeamIndex);
        const FLinearColor Color = bHasTeamColor ? TeamColors[TeamIndex] : FLinearColor::White;

        // Bots have no network connection, so their ping is meaningless
        const int32 PingMs = SkirmishPlayerState->IsABot() ? -1 : FMath::RoundToInt(SkirmishPlayerState->GetPingInMilliseconds());

        Row->Setup(SkirmishPlayerState->GetPlayerName(), SkirmishPlayerState->GetKills(), SkirmishPlayerState->GetDeaths(), PingMs, Color);

        RowList->AddChild(Row);
    }
}
