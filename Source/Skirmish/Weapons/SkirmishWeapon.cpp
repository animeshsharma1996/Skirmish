#include "SkirmishWeapon.h"
#include "../Core/SkirmishEventSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "WeaponHolder.h"
#include "SkirmishBullet.h"
#include "SkirmishBulletPool.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/PlayerController.h"
#include "../SkirmishCharacter.h"
#include "../Core/SkirmishLagCompensation.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Perception/AISense_Hearing.h"
#include "Camera/PlayerCameraManager.h"

ASkirmishWeapon::ASkirmishWeapon()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;

    AimPivot = CreateDefaultSubobject<USceneComponent>(TEXT("AimPivot"));
    AimPivot->SetupAttachment(Root);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));

    if (Mesh)
    {
        Mesh->SetupAttachment(AimPivot);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }

    Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));

    if (Muzzle)
    {
        Muzzle->SetupAttachment(Mesh);
    }

    SetNetUpdateFrequency(10.f);
}

void ASkirmishWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION(ASkirmishWeapon, Ammo, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(ASkirmishWeapon, ReserveAmmo, COND_OwnerOnly);
    DOREPLIFETIME(ASkirmishWeapon, bIsReloading);
}

void ASkirmishWeapon::BeginPlay()
{
    Super::BeginPlay();

    // Start with a full magazine
    if (HasAuthority())
    {
        Ammo = MagazineSize;
        ReserveAmmo = StartingReserveAmmo;
		NotifyAmmoChanged();
    }

    // Make this weapon's bullets now, not in the middle of a fight
    USkirmishBulletPool* BulletPool = GetWorld() ? GetWorld()->GetSubsystem<USkirmishBulletPool>() : nullptr;

    if (BulletPool)
    {
        BulletPool->Prewarm(BulletClass, BulletPoolSize);
    }

    if (SprayPattern.Num() == 0)
    {
        BuildDefaultSprayPattern();
    }
}

void ASkirmishWeapon::OnRep_Ammo()
{
	NotifyAmmoChanged();
}

void ASkirmishWeapon::NotifyAmmoChanged() const
{
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    const AController* OwnerController = OwnerPawn ? OwnerPawn->GetController() : nullptr;

    if (!OwnerController || !OwnerController->IsLocalPlayerController())
    {
        return;
    }

    const IWeaponHolder* WeaponHolder = Cast<IWeaponHolder>(OwnerPawn);
    if (WeaponHolder && WeaponHolder->GetCurrentWeapon() != this)
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    USkirmishEventSubsystem* SkirmishEvent = World->GetSubsystem<USkirmishEventSubsystem>();
    if (SkirmishEvent)
    {
        // -1 tells the HUD the reserve never runs out
        const int32 ShownReserve = bUnlimitedReserve ? -1 : ReserveAmmo;
        SkirmishEvent->OnLocalAmmoChanged.Broadcast(Ammo, ShownReserve, bIsReloading);
    }
}

bool ASkirmishWeapon::CanFire() const
{
    const UWorld* World = GetWorld();

    if (!World || bIsReloading)
    {
        return false;
    }

    return Ammo > 0 && World->GetTimeSeconds() - LastFireTime >= GetTimeBetweenShots();
}

void ASkirmishWeapon::Fire(const FVector& AimTarget, const FVector& ShotDirection, bool bAiming, int32 ShotId)
{
    UWorld* World = GetWorld();

    if (!HasAuthority() || !World || !Muzzle || !CanFire())
    {
        return;
    }

    ConsumeAmmo();

    const FVector Start = Muzzle->GetComponentLocation();
    const FVector AimDirection = (AimTarget - Start).GetSafeNormal();

    // Never trust the client : its direction must be inside the furthest this weapon can ever shoot
    const float Spread = GetMaxShotAngle(bAiming);
    const float Dot = FMath::Clamp(FVector::DotProduct(AimDirection, ShotDirection.GetSafeNormal()), -1.f, 1.f);
    const float Angle = FMath::RadiansToDegrees(FMath::Acos(Dot));
    const FVector Direction = Angle <= Spread + 1.f ? ShotDirection.GetSafeNormal() : AimDirection;

    // No server bullet : the shooter's bullet reports its hits, and the server rewinds to check them
    USkirmishLagCompensation* LagCompensation = GetOwner() ? GetOwner()->FindComponentByClass<USkirmishLagCompensation>() : nullptr;

    if (LagCompensation)
    {
        LagCompensation->RecordShot(ShotId, Start, Direction, this);
    }

    MulticastFireEffects(Direction);
}

void ASkirmishWeapon::ApplyConfirmedHit(ASkirmishCharacter* HitCharacter, FName BoneName, const FVector& HitLocation, const FVector& ShotDirection)
{
    if (!HitCharacter)
    {
        return;
    }

    // Point damage carries the bone, so TakeDamage can pick the hit zone
    FHitResult Hit(HitCharacter, HitCharacter->GetDisplayMesh(), HitLocation, -ShotDirection);
    Hit.BoneName = BoneName;

    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    UGameplayStatics::ApplyPointDamage(HitCharacter, Damage, ShotDirection, Hit, OwnerPawn ? OwnerPawn->GetController() : nullptr, this, nullptr);

    const bool bHeadshot = HitCharacter->GetHitZone(BoneName) == ESkirmishHitZone::Head;
    OnWeaponHit.Broadcast(HitCharacter, HitLocation, bHeadshot);
}

float ASkirmishWeapon::GetBulletSpeed() const
{
    const ASkirmishBullet* DefaultBullet = BulletClass ? BulletClass->GetDefaultObject<ASkirmishBullet>() : nullptr;
    return DefaultBullet ? DefaultBullet->GetSpeed() : 0.f;
}

FString ASkirmishWeapon::GetWeaponName() const
{
    if (!WeaponName.IsEmpty())
    {
        return WeaponName;
    }

    // BP_WeaponRifleAK_C becomes RifleAK
    FString ClassName = GetClass()->GetName();
    ClassName.RemoveFromStart(TEXT("BP_"));
    ClassName.RemoveFromStart(TEXT("Weapon"));
    ClassName.RemoveFromEnd(TEXT("_C"));

    return ClassName;
}

float ASkirmishWeapon::GetDamageMultiplier(ESkirmishHitZone HitZone) const
{
    if (HitZone == ESkirmishHitZone::Head)
    {
        return HeadMultiplier;
    }

    if (HitZone == ESkirmishHitZone::Legs)
    {
        return LegsMultiplier;
    }

    return 1.f;
}

void ASkirmishWeapon::MulticastFireEffects_Implementation(FVector_NetQuantizeNormal ShotDirection)
{
    // The shooter already showed this shot when they fired. Bots did not : they have no screen
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    const AController* OwnerController = OwnerPawn ? OwnerPawn->GetController() : nullptr;

    if (OwnerController && OwnerController->IsLocalPlayerController())
    {
        return;
    }

    // Everyone else's copy of the shot never reports hits
    PlayFireEffects(ShotDirection, INDEX_NONE);
}

FRotator ASkirmishWeapon::AddRecoil()
{
    UWorld* World = GetWorld();

    if (!World)
    {
        return FRotator::ZeroRotator;
    }

    if (IsBurstOver())
    {
        ShotsInBurst = 0;
    }

    ShotsInBurst++;
    LastLocalShotTime = World->GetTimeSeconds();

    if (ShotsInBurst == 1)
    {
        return FRotator::ZeroRotator;
    }

    return FRotator(RecoilPitch, FMath::FRandRange(-RecoilYaw, RecoilYaw), 0.f);
}

bool ASkirmishWeapon::IsBurstOver() const
{
    const UWorld* World = GetWorld();

    if (!World)
    {
        return true;
    }

    return World->GetTimeSeconds() - LastLocalShotTime > RecoilResetTime;
}

void ASkirmishWeapon::BuildDefaultSprayPattern()
{
    // Climbs straight up for the first shots, then sways left and right near the top
    for (int32 Shot = 0; Shot < MagazineSize; Shot++)
    {
        const float Up = FMath::Min(Shot, 8) * 0.45f;
        const float Side = Shot < 9 ? 0.f : FMath::Sin((Shot - 9) * 0.6f) * 1.2f;

        SprayPattern.Add(FVector2D(Side, Up));
    }
}

float ASkirmishWeapon::GetBaseSpread(bool bAiming) const
{
    float Spread = bAiming ? AimSpread : HipSpread;

    const APawn* OwnerPawn = Cast<APawn>(GetOwner());

    if (!OwnerPawn)
    {
        return Spread;
    }

    // Running and gunning misses, like Valorant
    const float SpeedAlpha = FMath::Clamp(OwnerPawn->GetVelocity().Size2D() / FMath::Max(MovingSpreadSpeed, 1.f), 0.f, 1.f);
    Spread += MovingSpread * SpeedAlpha;

    const UPawnMovementComponent* MovementComponent = OwnerPawn->GetMovementComponent();

    if (MovementComponent && MovementComponent->IsFalling())
    {
        Spread += AirSpread;
    }

    return Spread;
}

float ASkirmishWeapon::GetMaxShotAngle(bool bAiming) const
{
    // The furthest the pattern ever goes, plus every kind of spread at once
    float Furthest = 0.f;

    for (const FVector2D& Point : SprayPattern)
    {
        Furthest = FMath::Max(Furthest, static_cast<float>(Point.Size()));
    }

    const float PatternScale = bAiming ? AimPatternScale : HipPatternScale;
    const float StillSpread = bAiming ? AimSpread : HipSpread;

    return Furthest * PatternScale + StillSpread + MovingSpread + AirSpread + PatternJitter;
}

FVector ASkirmishWeapon::GetShotDirection(const FVector& AimTarget, bool bAiming) const
{
    if (!Muzzle)
    {
        return GetActorForwardVector();
    }

    const FVector AimDirection = (AimTarget - Muzzle->GetComponentLocation()).GetSafeNormal();

    // Shot 1 uses the first point. Past the end of the list, the last point repeats
    FVector2D PatternOffset = FVector2D::ZeroVector;

    if (SprayPattern.Num() > 0)
    {
        const int32 PatternIndex = FMath::Clamp(ShotsInBurst - 1, 0, SprayPattern.Num() - 1);
        PatternOffset = SprayPattern[PatternIndex] * (bAiming ? AimPatternScale : HipPatternScale);
    }

    // Turn the aim right by X degrees and up by Y degrees
    const FRotator AimRotation = AimDirection.Rotation();
    const FRotator ShotRotation(AimRotation.Pitch + PatternOffset.Y, AimRotation.Yaw + PatternOffset.X, 0.f);

    const float Jitter = ShotsInBurst > 1 ? PatternJitter : 0.f;
    const float Spread = GetBaseSpread(bAiming) + Jitter;

    return FMath::VRandCone(ShotRotation.Vector(), FMath::DegreesToRadians(Spread));
}

void ASkirmishWeapon::PlayLocalFireEffects(const FVector& ShotDirection, int32 ShotId)
{
    PlayFireEffects(ShotDirection, ShotId);

    // The camera shake is only for the shooter
    const APawn* OwnerPawn = Cast<APawn>(GetOwner());
    APlayerController* PlayerController = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;

    if (PlayerController && FireCameraShake)
    {
        PlayerController->ClientStartCameraShake(FireCameraShake, RecoilShakeScale);
    }
}

void ASkirmishWeapon::PlayFireEffects(const FVector& ShotDirection, int32 ShotId)
{
    // A dedicated server has no screen or speakers
    if (GetNetMode() == NM_DedicatedServer || !Muzzle)
    {
        return;
    }

    const FVector Start = Muzzle->GetComponentLocation();

    if (MuzzleFlash)
    {
        // Pooled by Niagara, like the impacts
        UNiagaraFunctionLibrary::SpawnSystemAttached(MuzzleFlash, Muzzle, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true, true, ENCPoolMethod::AutoRelease);
    }

    if (FireSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, FireSound, Start);
    }

    // Only the shooter's own copy of the shot has a shot id
    const bool bMyShot = ShotId != INDEX_NONE;
    const bool bShowTracer = bMyShot ? bTracerForMe : bTracerForOthers;

    if (bShowTracer)
    {
        SpawnTracer(Start, ShotDirection);
    }

    SpawnBullet(Start, ShotDirection, ShotId);
    OnWeaponFired.Broadcast();
}

void ASkirmishWeapon::SpawnBullet(const FVector& Start, const FVector& Direction, int32 ShotId)
{
    UWorld* World = GetWorld();
    USkirmishBulletPool* BulletPool = World ? World->GetSubsystem<USkirmishBulletPool>() : nullptr;

    if (!BulletPool)
    {
        return;
    }

    // Take a sleeping bullet instead of spawning one
    ASkirmishBullet* SkirmishBullet = BulletPool->Acquire(BulletClass);

    if (!SkirmishBullet)
    {
       return;
    }

    SkirmishBullet->Fire(Start, Direction, this, Cast<APawn>(GetOwner()), ShotId);
}

void ASkirmishWeapon::SpawnTracer(const FVector& Start, const FVector& Direction)
{
    UWorld* World = GetWorld();

    if (!TracerEffect || !World)
    {
        return;
    }

    // Find where this shot stops, so the streak never flies through a wall
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    Params.AddIgnoredActor(GetOwner());

    FHitResult Hit;
    const bool bHit = World->LineTraceSingleByChannel(Hit, Start, Start + Direction * Range, ECC_Weapon, Params);
    const float Distance = bHit ? Hit.Distance : Range;

    // Too close for the streak to fit - the impact is enough
    if (Distance <= TracerLength)
    {
        return;
    }

    // The tail starts at the muzzle, and the streak lives until its head reaches the hit
    const FVector SpawnLocation = Start + Direction * (TracerLength * 0.5f);
    const float Lifetime = (Distance - TracerLength) / FMath::Max(TracerSpeed, 1.f);

    UNiagaraComponent* Tracer = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, TracerEffect, SpawnLocation, Direction.Rotation(), FVector(1.f), true, false, ENCPoolMethod::AutoRelease);

    if (!Tracer)
    {
        return;
    }

    // A thin streak far away is smaller than a pixel, so it flickers and looks jagged.
    // Keep it at least a couple of pixels wide on this screen, measured at its closest point to the camera
    float Width = TracerWidth;
    APlayerCameraManager* CameraManager = UGameplayStatics::GetPlayerCameraManager(this, 0);

    if (CameraManager)
    {
        const FVector CameraLocation = CameraManager->GetCameraLocation();
        const FVector Closest = FMath::ClosestPointOnSegment(CameraLocation, Start, Start + Direction * Distance);
        Width = FMath::Max(TracerWidth, FVector::Dist(CameraLocation, Closest) * TracerWidthPerDistance);
    }

    Tracer->SetVariableFloat(TEXT("TracerLifetime"), Lifetime);
    Tracer->SetVariableVec2(TEXT("TracerSize"), FVector2D(Width, TracerLength));
    Tracer->SetVariableVec3(TEXT("TracerVelocity"), FVector(TracerSpeed, 0.f, 0.f));
    Tracer->SetVariableLinearColor(TEXT("TracerColour"), TracerColour);
    Tracer->Activate(true);
}

void ASkirmishWeapon::ConsumeAmmo()
{
    UWorld* World = GetWorld();

    if (!HasAuthority() || !World)
    {
        return;
    }

    Ammo = FMath::Max(Ammo - 1, 0);
    LastFireTime = World->GetTimeSeconds();
    NotifyAmmoChanged();

    // Every shot is loud : bots in hearing range turn towards it. Runs on the server, where the bots are
    if (Muzzle)
    {
        UAISense_Hearing::ReportNoiseEvent(World, Muzzle->GetComponentLocation(), 1.f, Cast<APawn>(GetOwner()), 0.f, TEXT("Gunshot"));
    }
}

void ASkirmishWeapon::AddAmmo(int32 Amount)
{
    if (!HasAuthority())
    {
        return;
    }

    if (bUnlimitedReserve)
    {
        // The reserve is endless, so a pickup tops up the magazine
        Ammo = FMath::Min(Ammo + Amount, MagazineSize);
    }
    else
    {
        ReserveAmmo = FMath::Min(ReserveAmmo + Amount, MaxReserveAmmo);
    }

    NotifyAmmoChanged();
}

bool ASkirmishWeapon::CanReload() const
{
    const bool bHasReserve = bUnlimitedReserve || ReserveAmmo > 0;
    return !bIsReloading && Ammo < MagazineSize && bHasReserve;
}

void ASkirmishWeapon::StartReload()
{
    UWorld* World = GetWorld();
    if (!HasAuthority() || !World || !CanReload())
    {
        return;
    }

    bIsReloading = true;
    NotifyAmmoChanged();
    OnReloadStarted.Broadcast(); // server does not get OnRep_IsReloading

    World->GetTimerManager().SetTimer(ReloadTimer, this, &ASkirmishWeapon::FinishReload, ReloadTime, false);
}

void ASkirmishWeapon::FinishReload()
{
    const int32 Needed = MagazineSize - Ammo;
    const int32 Taken = bUnlimitedReserve ? Needed : FMath::Min(Needed, ReserveAmmo);

    Ammo += Taken;

    if (!bUnlimitedReserve)
    {
        ReserveAmmo -= Taken;
    }

    bIsReloading = false;
    NotifyAmmoChanged();
}

void ASkirmishWeapon::CancelReload()
{
    UWorld* World = GetWorld();
    if (World)
    {
        World->GetTimerManager().ClearTimer(ReloadTimer);
    }

    bIsReloading = false;
    NotifyAmmoChanged();
}

void ASkirmishWeapon::OnRep_ReserveAmmo()
{
    NotifyAmmoChanged();
}

void ASkirmishWeapon::OnRep_IsReloading()
{
    NotifyAmmoChanged();

    if (bIsReloading)
    {
        OnReloadStarted.Broadcast();
    }
}

void ASkirmishWeapon::UpdateAimCorrection(const FVector& AimTarget, float DeltaSeconds)
{
    USceneComponent* Hand = Root ? Root->GetAttachParent() : nullptr;

    if (!Hand || !AimPivot || !Mesh || !Muzzle)
    {
        return;
    }

    const FTransform HandTransform = Hand->GetSocketTransform(Root->GetAttachSocketName());
    const FTransform MuzzleTransform = Muzzle->GetRelativeTransform() * Mesh->GetRelativeTransform() * HandTransform;
    const FVector MuzzleForward = MuzzleTransform.GetRotation().GetForwardVector();
    const FVector ToTarget = (AimTarget - MuzzleTransform.GetLocation()).GetSafeNormal();

    FQuat AimCorrection = FQuat::FindBetweenNormals(MuzzleForward, ToTarget);
    const float Angle = FMath::RadiansToDegrees(AimCorrection.GetAngle());

    // Never switch the correction off when the angle gets large : that made the gun pop up and down when
    // looking up or down quickly. It is only capped at MaxAimCorrection, so it changes smoothly.
    const float Limit = Angle > MaxAimCorrection ? MaxAimCorrection / Angle : 1.f;
    const FQuat TargetCorrection = FQuat::Slerp(FQuat::Identity, AimCorrection, Limit);

    // Eased a little, so a fast flick does not snap the gun
    SmoothedAimCorrection = FQuat::Slerp(SmoothedAimCorrection, TargetCorrection, FMath::Clamp(DeltaSeconds * AimCorrectionFadeSpeed, 0.f, 1.f));
    AimCorrection = SmoothedAimCorrection;

    const FQuat HandRotation = HandTransform.GetRotation();
    AimPivot->SetRelativeLocationAndRotation(FVector::ZeroVector, HandRotation.Inverse() * AimCorrection * HandRotation);
}

bool ASkirmishWeapon::GetLeftHandTransform(FTransform& OutTransform) const
{
    if (!bUseLeftHandIK || !Mesh || !Mesh->DoesSocketExist(LeftHandSocketName))
    {
        return false;
    }

    OutTransform = Mesh->GetSocketTransform(LeftHandSocketName);
    return true;
}

bool ASkirmishWeapon::GetLeftHandGripInPivot(FTransform& OutTransform) const
{
    if (!bUseLeftHandIK || !Mesh || !Mesh->DoesSocketExist(LeftHandSocketName))
    {
        return false;
    }

    // The socket inside the Mesh, then the Mesh inside the pivot
    OutTransform = Mesh->GetSocketTransform(LeftHandSocketName, RTS_Component) * Mesh->GetRelativeTransform();
    OutTransform.SetScale3D(FVector::OneVector);
    return true;
}

void ASkirmishWeapon::FireServerShot(const FVector& ShotDirection)
{
    UWorld* World = GetWorld();

    if (!HasAuthority() || !World || !Muzzle || !CanFire())
    {
        return;
    }

    ConsumeAmmo();

    const FVector Start = Muzzle->GetComponentLocation();
    const FVector Direction = ShotDirection.GetSafeNormal();

    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    Params.AddIgnoredActor(GetOwner());

    // The same channel as bullets, so it hits the VisualMesh bones
    FHitResult Hit;
    const bool bHit = World->LineTraceSingleByChannel(Hit, Start, Start + Direction * Range, ECC_Bullet, Params);

    if (bHit)
    {
        ASkirmishCharacter* HitCharacter = Cast<ASkirmishCharacter>(Hit.GetActor());

        if (HitCharacter)
        {
            ApplyConfirmedHit(HitCharacter, Hit.BoneName, Hit.ImpactPoint, Direction);
        }
    }

    MulticastFireEffects(Direction);
}
