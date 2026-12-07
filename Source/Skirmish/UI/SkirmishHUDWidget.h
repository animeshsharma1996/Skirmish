#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkirmishHUDWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UImage;
class USoundBase;

UCLASS()
class SKIRMISH_API USkirmishHUDWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PhaseText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> ScoreboardText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> KillFeedText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> AmmoText;

    UPROPERTY(EditDefaultsOnly, Category = "Kill Feed")
    int32 MaxFeedLines = 5;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UProgressBar> HealthBar;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> HealthText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> Crosshair;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> HitMarker;

    /** A square centred on the screen with an arrow at its top - the whole square turns */
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UWidget> DamageIndicator;

    UPROPERTY(EditDefaultsOnly, Category = "Feedback")
    float HitMarkerTime = 0.15f;

    UPROPERTY(EditDefaultsOnly, Category = "Feedback")
    TObjectPtr<USoundBase> HitSound;

    UPROPERTY(EditDefaultsOnly, Category = "Feedback")
    TObjectPtr<USoundBase> HeadshotSound;

    /** A headshot gets its own hit marker : this colour, a little bigger, and shown a little longer */
    UPROPERTY(EditDefaultsOnly, Category = "Feedback")
    FLinearColor HeadshotMarkerColour = FLinearColor(1.f, 0.8f, 0.1f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "Feedback")
    float HeadshotMarkerScale = 1.5f;

    UPROPERTY(EditDefaultsOnly, Category = "Feedback")
    TObjectPtr<USoundBase> KillSound;

    UPROPERTY(EditDefaultsOnly, Category = "Feedback")
    float DamageIndicatorTime = 1.f;

    UPROPERTY(EditDefaultsOnly, Category = "Feedback")
    FLinearColor BlockedCrosshairColor = FLinearColor(1.f, 0.2f, 0.2f, 0.6f);

    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void UpdateMatchInfo();
    void UpdateAmmo();

    UFUNCTION()
    void HandleElimination(const FString& KillerName, const FString& VictimName, const FString& WeaponName);

    UFUNCTION()
    void HandleAmmoChanged(int32 Ammo, int32 ReserveAmmo, bool bIsReloading);

    TArray<FString> FeedLines;
    FTimerHandle RefreshTimer;

    float HitMarkerTimeLeft = 0.f;
    float DamageTimeLeft = 0.f;
    FVector LastDamageSource = FVector::ZeroVector;

    void UpdateDamageIndicator();

    UFUNCTION()
    void HandleHealthChanged(float Health, float MaxHealth);

    UFUNCTION()
    void HandleHitMarker(bool bKill, bool bHeadshot);

    UFUNCTION()
    void HandleDamageTaken(FVector SourceLocation);

    UFUNCTION()
    void HandleAimBlocked(bool bBlocked);
};
