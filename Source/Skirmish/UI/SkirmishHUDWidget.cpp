#include "SkirmishHUDWidget.h"
#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Image.h"
#include "../Core/SkirmishEventSubsystem.h"
#include "../Core/SkirmishGameState.h"
#include "../Core/SkirmishPlayerState.h"

void USkirmishHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();

    UWorld* World = GetWorld();

    if (!World)
    {
        return;
    }

    if (USkirmishEventSubsystem* Events = World->GetSubsystem<USkirmishEventSubsystem>())
    {
        Events->OnElimination.AddDynamic(this, &USkirmishHUDWidget::HandleElimination);
        Events->OnLocalAmmoChanged.AddDynamic(this, &USkirmishHUDWidget::HandleAmmoChanged);
        Events->OnLocalHealthChanged.AddDynamic(this, &USkirmishHUDWidget::HandleHealthChanged);
        Events->OnLocalHitMarker.AddDynamic(this, &USkirmishHUDWidget::HandleHitMarker);
        Events->OnLocalDamageTaken.AddDynamic(this, &USkirmishHUDWidget::HandleDamageTaken);
        Events->OnLocalAimBlocked.AddDynamic(this, &USkirmishHUDWidget::HandleAimBlocked);
    }

    World->GetTimerManager().SetTimer(RefreshTimer, this, &USkirmishHUDWidget::UpdateMatchInfo, 0.25f, true);
    UpdateMatchInfo();

    if (HitMarker)
    {
        HitMarker->SetRenderOpacity(0.f);
    }

    if (DamageIndicator)
    {
        DamageIndicator->SetRenderOpacity(0.f);
    }
}

void USkirmishHUDWidget::NativeDestruct()
{
    UWorld* World = GetWorld();

    if (World)
    {
        World->GetTimerManager().ClearTimer(RefreshTimer);

        // Unsubscribe so the bus never calls a destroyed widget
        if (USkirmishEventSubsystem* Events = World->GetSubsystem<USkirmishEventSubsystem>())
        {
            Events->OnElimination.RemoveDynamic(this, &USkirmishHUDWidget::HandleElimination);
            Events->OnLocalAmmoChanged.RemoveDynamic(this, &USkirmishHUDWidget::HandleAmmoChanged);
            Events->OnLocalHealthChanged.RemoveDynamic(this, &USkirmishHUDWidget::HandleHealthChanged);
            Events->OnLocalHitMarker.RemoveDynamic(this, &USkirmishHUDWidget::HandleHitMarker);
            Events->OnLocalDamageTaken.RemoveDynamic(this, &USkirmishHUDWidget::HandleDamageTaken);
            Events->OnLocalAimBlocked.RemoveDynamic(this, &USkirmishHUDWidget::HandleAimBlocked);
        }
    }

    Super::NativeDestruct();
}

void USkirmishHUDWidget::UpdateMatchInfo()
{
    UWorld* World = GetWorld();

    if (!World)
    {
        return;
    }

    // May be null for a moment on clients, before the GameState has replicated
    const ASkirmishGameState* SkirmishGameState = World->GetGameState<ASkirmishGameState>();

    if (!SkirmishGameState)
    {
        return;
    }

    if (PhaseText)
    {
        PhaseText->SetText(FText::FromString(SkirmishGameState->GetPhaseText()));
    }

    if (ScoreboardText)
    {
        ScoreboardText->SetText(FText::FromString(SkirmishGameState->GetScoreboardText(GetOwningPlayerState<ASkirmishPlayerState>())));
    }
}

void USkirmishHUDWidget::HandleElimination(const FString& KillerName, const FString& VictimName, const FString& WeaponName)
{
    // "A killed B with RifleAK" - a fall or the world has no weapon
    const FString Line = WeaponName.IsEmpty()
        ? FString::Printf(TEXT("%s killed %s"), *KillerName, *VictimName)
        : FString::Printf(TEXT("%s killed %s with %s"), *KillerName, *VictimName, *WeaponName);

    // Newest message at the top
    FeedLines.Insert(Line, 0);

    if (FeedLines.Num() > MaxFeedLines)
    {
        FeedLines.SetNum(MaxFeedLines);
    }

    if (KillFeedText)
    {
        KillFeedText->SetText(FText::FromString(FString::Join(FeedLines, TEXT("\n"))));
    }
}

void USkirmishHUDWidget::HandleAmmoChanged(int32 Ammo, int32 ReserveAmmo, bool bIsReloading)
{
    if (!AmmoText)
    {
        return;
    }

    if (bIsReloading)
    {
        AmmoText->SetText(FText::FromString(TEXT("Reloading...")));
        return;
    }

    // \u221E is the infinity sign
    const FString Reserve = ReserveAmmo < 0 ? FString(TEXT("\u221E")) : FString::FromInt(ReserveAmmo);
    AmmoText->SetText(FText::FromString(FString::Printf(TEXT("%d / %s"), Ammo, *Reserve)));
}

void USkirmishHUDWidget::HandleHealthChanged(float Health, float MaxHealth)
{
    if (HealthBar)
    {
        HealthBar->SetPercent(MaxHealth > 0.f ? Health / MaxHealth : 0.f);
    }

    if (HealthText)
    {
        HealthText->SetText(FText::FromString(FString::Printf(TEXT("%.0f"), Health)));
    }
}

void USkirmishHUDWidget::HandleHitMarker(bool bKill, bool bHeadshot)
{
    if (HitMarker)
    {
        // White for a hit, gold and bigger for a headshot, red for a kill
        FLinearColor MarkerColour = FLinearColor::White;

        if (bKill)
        {
            MarkerColour = FLinearColor::Red;
        }
        else if (bHeadshot)
        {
            MarkerColour = HeadshotMarkerColour;
        }

        HitMarker->SetColorAndOpacity(MarkerColour);
        HitMarker->SetRenderScale(FVector2D(bHeadshot ? HeadshotMarkerScale : 1.f));
        HitMarkerTimeLeft = bHeadshot ? HitMarkerTime * 2.f : HitMarkerTime;
    }

    // A kill beats a headshot, a headshot beats a plain hit
    USoundBase* FeedbackSound = HitSound;

    if (bKill)
    {
        FeedbackSound = KillSound;
    }
    else if (bHeadshot)
    {
        FeedbackSound = HeadshotSound;
    }

    if (FeedbackSound)
    {
        PlaySound(FeedbackSound);
    }
}

void USkirmishHUDWidget::HandleDamageTaken(FVector SourceLocation)
{
    LastDamageSource = SourceLocation;
    DamageTimeLeft = DamageIndicatorTime;
    UpdateDamageIndicator();
}

void USkirmishHUDWidget::HandleAimBlocked(bool bBlocked)
{
    if (Crosshair)
    {
        Crosshair->SetColorAndOpacity(bBlocked ? BlockedCrosshairColor : FLinearColor::White);
    }
}

void USkirmishHUDWidget::UpdateDamageIndicator()
{
    APawn* OwningPawn = GetOwningPlayerPawn();
    APlayerController* PlayerController = GetOwningPlayer();

    if (!DamageIndicator || !OwningPawn || !PlayerController)
    {
        return;
    }

    // The angle between where you look and where the shot came from. 0 = in front, 90 = to the right
    const FVector ToSource = LastDamageSource - OwningPawn->GetActorLocation();
    const float SourceYaw = ToSource.Rotation().Yaw;
    const float ViewYaw = PlayerController->GetControlRotation().Yaw;

    DamageIndicator->SetRenderTransformAngle(FRotator::NormalizeAxis(SourceYaw - ViewYaw));
}

void USkirmishHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (HitMarker)
    {
        HitMarkerTimeLeft = FMath::Max(HitMarkerTimeLeft - InDeltaTime, 0.f);
        HitMarker->SetRenderOpacity(HitMarkerTimeLeft > 0.f ? 1.f : 0.f);
    }

    if (DamageIndicator)
    {
        DamageTimeLeft = FMath::Max(DamageTimeLeft - InDeltaTime, 0.f);

        // Keeps pointing at the shooter while you turn, and fades out
        UpdateDamageIndicator();
        DamageIndicator->SetRenderOpacity(DamageTimeLeft / FMath::Max(DamageIndicatorTime, 0.01f));
    }
}
