#include "SkirmishSpectatorHUDWidget.h"
#include "Components/TextBlock.h"
#include "Core/SkirmishEventSubsystem.h"

void USkirmishSpectatorHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();

    USkirmishEventSubsystem* SkirmishEvent = GetSkirmishEvent();

    if (SkirmishEvent)
    {
        SkirmishEvent->OnSpectateChanged.AddDynamic(this, &USkirmishSpectatorHUDWidget::HandleSpectateChanged);
        SkirmishEvent->OnElimination.AddDynamic(this, &USkirmishSpectatorHUDWidget::HandleElimination);
    }
}

void USkirmishSpectatorHUDWidget::NativeDestruct()
{
    USkirmishEventSubsystem* SkirmishEvent = GetSkirmishEvent();

    if (SkirmishEvent)
    {
        SkirmishEvent->OnSpectateChanged.RemoveDynamic(this, &USkirmishSpectatorHUDWidget::HandleSpectateChanged);
        SkirmishEvent->OnElimination.RemoveDynamic(this, &USkirmishSpectatorHUDWidget::HandleElimination);
    }

    Super::NativeDestruct();
}

USkirmishEventSubsystem* USkirmishSpectatorHUDWidget::GetSkirmishEvent() const
{
    UWorld* World = GetWorld();

    if (!World)
    {
        return nullptr;
    }

    return World->GetSubsystem<USkirmishEventSubsystem>();
}

void USkirmishSpectatorHUDWidget::HandleSpectateChanged(const FString& TargetName, const FString& ViewName)
{
    if (TargetText)
    {
        TargetText->SetText(FText::FromString(TargetName));
    }

    if (ViewText)
    {
        ViewText->SetText(FText::FromString(ViewName));
    }
}

void USkirmishSpectatorHUDWidget::HandleElimination(const FString& KillerName, const FString& VictimName, const FString& WeaponName)
{
    FeedLines.Insert(FString::Printf(TEXT("%s killed %s with %s"), *KillerName, *VictimName, *WeaponName), 0);

    if (FeedLines.Num() > MaxFeedLines)
    {
        FeedLines.SetNum(MaxFeedLines);
    }

    if (KillFeedText)
    {
        KillFeedText->SetText(FText::FromString(FString::Join(FeedLines, TEXT("\n"))));
    }
}
