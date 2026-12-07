// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Actors/PickupReceiver.h"
#include "Weapons/WeaponHolder.h"
#include "Core/SkirmishTypes.h"
#include "SkirmishCharacter.generated.h"

class USpringArmComponent;
class USkirmishLagCompensation;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
class UTextRenderComponent;
class UMaterialInterface;
class ASkirmishWeapon;
class USkirmishEventSubsystem;
class UNiagaraSystem;
class USoundBase;
class UAnimMontage;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UCameraShakeBase;
class USkeletalMesh;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

UCLASS(config=Game)
class ASkirmishCharacter : public ACharacter, public IPickupReceiver, public IWeaponHolder
{
	GENERATED_BODY()

public:
	ASkirmishCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> VisualMesh;

	//////UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkirmishLagCompensation> LagCompensation;

	UFUNCTION(Client, Unreliable)
	void ClientShowHitMarker(bool bKill, bool bHeadshot);

	UFUNCTION(Client, Unreliable)
	void ClientShowDamageDirection(FVector_NetQuantize SourceLocation);

	/** A headshot on this character : everyone sees the effect. Only the shooter hears it, from their own HUD */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHeadshot(FVector_NetQuantize Location, APawn* Shooter);

	/** A hit that did not kill : a short flinch on every screen */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitReact(ESkirmishHitDirection Direction, bool bHeadshot);

	/** Server : the skin chosen for this player, kept across respawns on the Player State */
	void SetSkinMesh(USkeletalMesh* NewMesh);

	/** Server : equip the weapon this player last held, remembered on the Player State */
	void EquipLastWeapon();

	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoMove(float Right, float Forward);

	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoLook(float Yaw, float Pitch);

	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpStart();

	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpEnd();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void ReceivePickup(int32 InPoints, int32 InAmmo) override;
	virtual void ReceiveWeapon(TSubclassOf<ASkirmishWeapon> WeaponClass) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Destroyed() override;
	virtual ASkirmishWeapon* GetCurrentWeapon() const override { return CurrentWeapon; }
	virtual bool IsAiming() const override { return bIsAiming; }

	void SetSkinMaterial(UMaterialInterface* NewMaterial);
	void SetOutline(UMaterialInterface* NewMaterial, const FLinearColor& NewColour);
	ESkirmishHitZone GetHitZone(FName BoneName) const;
	void Heal(int32 Amount);
	bool IsDead() const { return Health <= 0.f; }
	void GiveWeapon(TSubclassOf<ASkirmishWeapon> WeaponClass);
	virtual bool IsFirstPerson() const override { return GetCameraMode() == ESkirmishCameraMode::FirstPerson; }
	ESkirmishCameraMode GetCameraMode() const;

	USkeletalMeshComponent* GetDisplayMesh() const;

	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	virtual void FireAt(const FVector& AimTarget, float ExtraSpreadDegrees) override;

	/** A person on this machine controls it. Bots are locally controlled on the server, but not by a player */
	bool IsLocalPlayer() const;

	/** This screen only : a spectator watches through this character's eyes */
	void SetViewedInFirstPerson(bool bNewViewedInFirstPerson);

	virtual bool IsFirstPersonOnThisScreen() const override;

	/** Where the first person camera looks : the control rotation for your own character, the replicated aim for anyone else */
	FRotator GetFirstPersonViewRotation() const;
	
protected:
	bool bDeathHandled = false;
	bool bViewedInFirstPerson = false;
	ESkirmishCameraMode AppliedCameraMode = ESkirmishCameraMode::ThirdPerson;
	FRotator RecoilOffset = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* CrouchAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* WalkAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> CycleWeaponAction;

	UPROPERTY(VisibleAnywhere, Category = "Score")
	TObjectPtr<UTextRenderComponent> StatusLabel;

	UPROPERTY(ReplicatedUsing = OnRep_SkinMaterial)
	TObjectPtr<UMaterialInterface> SkinMaterial;

	/** Team outline, drawn over the mesh as an Overlay Material (works with any mesh) */
	UPROPERTY(ReplicatedUsing = OnRep_OutlineMaterial)
	TObjectPtr<UMaterialInterface> OutlineMaterial;

	/** Alpha 0 uses the material as it is (the team outlines) */
	UPROPERTY(ReplicatedUsing = OnRep_OutlineMaterial)
	FLinearColor OutlineColour = FLinearColor::Transparent;

	/** The colour parameter in your outline material */
	UPROPERTY(EditDefaultsOnly, Category = "Outline")
	FName OutlineColourParameter = TEXT("TeamColour");

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> OutlineInstance;

	UPROPERTY(EditDefaultsOnly, Category = "Aiming")
	float WalkSpeed = 500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Aiming")
	float AimWalkSpeed = 250.f;

	/** Holding Shift : slow and silent, like Valorant */
	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	float ShiftWalkSpeed = 250.f;

	UPROPERTY(ReplicatedUsing = OnRep_IsWalking, VisibleAnywhere, Category = "Movement")
	bool bIsWalking = false;

	UPROPERTY(EditDefaultsOnly, Category = "Aiming")
	float DefaultFOV = 90.f;

	UPROPERTY(EditDefaultsOnly, Category = "Aiming")
	float AimFOV = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Aiming")
	float FOVInterpSpeed = 10.f;

	UPROPERTY(ReplicatedUsing = OnRep_IsAiming, VisibleAnywhere, Category = "Aiming")
	bool bIsAiming = false;

	UPROPERTY(ReplicatedUsing = OnRep_Health, EditAnywhere, Category = "Health")
	float Health = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float MaxHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "Damage")
	TArray<FName> HeadBones = { TEXT("neck_01") };

	UPROPERTY(EditDefaultsOnly, Category = "Damage")
	TArray<FName> LegBones = { TEXT("thigh_l"), TEXT("thigh_r") };

	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	float Damage = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TArray<TSubclassOf<ASkirmishWeapon>> DefaultWeapons;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	int32 MaxWeapons = 2;

	// Only the owner needs the whole inventory
	UPROPERTY(Replicated, VisibleAnywhere, Category = "Weapon")
	TArray<TObjectPtr<ASkirmishWeapon>> Weapons;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FName WeaponSocketName = TEXT("WeaponSocket");

	UPROPERTY(ReplicatedUsing = OnRep_CurrentWeapon, VisibleAnywhere, Category = "Weapon")
	TObjectPtr<ASkirmishWeapon> CurrentWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> ToggleCameraAction;

	/** Hidden for the owner in first person, so the camera is not inside the head */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	TArray<FName> FirstPersonHiddenBones = { TEXT("head") };

	/** First person : from the eye point to the camera, turned with the view (X forward, Z up) */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FVector FirstPersonEyeOffset = FVector(12.f, 0.f, 0.f);

	/** From the feet to the eyes */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float StandingEyeHeight = 160.f;

	/** First person : a socket or bone on the body mesh the camera rides on (e.g. hand_r or WeaponSocket).
	 *  None : the camera rides on the capsule at eye height. With a socket, the gun is fixed on screen,
	 *  so the hand steadying is switched off */
	UPROPERTY(EditAnywhere, Category = "Camera")
	FName FirstPersonCameraSocket = NAME_None;

	/** Only used with a socket. Location : from the socket, in the view's space (X forward, Y right, Z up).
	 *  Rotation : added on top of where you look (0 looks straight where you aim). Can be tuned live while playing */
	UPROPERTY(EditAnywhere, Category = "Camera")
	FTransform FirstPersonCameraSocketTransform = FTransform(FVector(-35.f, 0.f, 15.f));

	/** Only used with a socket. Extra offset added as you look down, full at straight down : X forward, Y right, Z up
	 *  (turns with you, but not with the pitch). Moves the camera out of the arm and chest when you look at your feet */
	UPROPERTY(EditAnywhere, Category = "Camera")
	FVector FirstPersonCameraLookDownOffset = FVector(15.f, 0.f, 10.f);

	/** The gun never points at anything closer than this, so walls and players right in front do not tilt it */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	float MinWeaponAimDistance = 1500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float CrouchingEyeHeight = 138.f; // Keeps the view behind the arms when crouched, not under them

	/** How fast the eyes move between the two heights. High is snappy, like Valorant */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float EyeHeightInterpSpeed = 25.f;

	float CurrentEyeHeight = 160.f;
	FVector CameraBoomBaseLocation = FVector::ZeroVector;

	void StartCrouch();
	void StopCrouch();
	void UpdateEyeHeight(float DeltaSeconds);
	float GetFeetZ() const;

	/** First person : how much of the hands' quick bob is cancelled. 0 is none, 1 is all */
	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float HandStabilisation = 0.85f;

	/** How fast the filtered hand follows the real one. Lower lets fewer moves through */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float HandFollowSpeed = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FName HandBoneName = TEXT("hand_r");

	FVector SmoothedHandInView = FVector::ZeroVector;
	FQuat SmoothedHandRotationInView = FQuat::Identity;
	FVector HandOffset = FVector::ZeroVector;
	FQuat HandRotationOffset = FQuat::Identity;
	FVector VisualMeshBaseLocation = FVector::ZeroVector;
	FRotator VisualMeshBaseRotation = FRotator::ZeroRotator;

	void UpdateHandStabilisation(float DeltaSeconds);

	/** Runs right after the visual mesh has animated this frame, so the steadying uses this frame's bones, not last frame's */
	void OnVisualMeshBonesFinalized();

	void UpdateFirstPersonCamera();

	/** Death animations, by the side the killing shot came from. One is picked at random */
	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> FrontDeathMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> BackDeathMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> LeftDeathMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TArray<TObjectPtr<UAnimMontage>> RightDeathMontages;

	UPROPERTY(Replicated)
	ESkirmishHitDirection DeathDirection = ESkirmishHitDirection::Front;

	UPROPERTY(Replicated)
	uint8 DeathVariant = 0;

	/** Death animations play this much faster. Valorant's fall takes about a third of a second : Mixamo deaths need 2 to 3 */
	UPROPERTY(EditDefaultsOnly, Category = "Death", meta = (ClampMin = "0.1"))
	float DeathMontagePlayRate = 2.f;

	/** Seconds into the death animation it starts from, to skip a slow wind-up before the fall */
	UPROPERTY(EditDefaultsOnly, Category = "Death", meta = (ClampMin = "0.0"))
	float DeathMontageStartTime = 0.f;

	/** Plays where the body vanishes, when the death animation ends. Optional */
	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TObjectPtr<UNiagaraSystem> DeathEffect;

	FTimerHandle VanishTimer;

	void ChooseDeathAnimation(const AActor* DamageCauser);
	UAnimMontage* GetDeathMontage() const;
	void VanishBody();

	UPROPERTY(EditDefaultsOnly, Category = "Death")
	TObjectPtr<USoundBase> DeathSound;

	/** One looping footsteps sound. It plays while running on the ground and fades out otherwise. Tick Looping on the sound */
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	TObjectPtr<USoundBase> FootstepLoopSound;

	/** Slower than this is silent, so walking (Shift) and crouching make no noise */
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	float FootstepMinSpeed = 300.f;

	UPROPERTY()
	TObjectPtr<UAudioComponent> FootstepAudio;

	bool bFootstepsPlaying = false;

	/** Footsteps bots can hear : how far, and how often a running character reports one */
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	float FootstepNoiseRange = 1500.f;

	float FootstepNoiseTimer = 0.f;

	void UpdateFootsteps();

	/** Shown above the head after a headshot, on every screen (the shooter too) */
	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	TObjectPtr<UNiagaraSystem> HeadshotEffect;

	/** The bone or socket the headshot effect appears above (read once, at the moment of the hit) */
	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	FName HeadshotEffectSocket = TEXT("head");

	/** From that bone, in world space (Z up) : how far above the head the effect appears. It does not follow the head */
	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	FVector HeadshotEffectOffset = FVector(0.f, 0.f, 10.f);

	/** How long the effect stays, in seconds. It is removed after this, even if it loops */
	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback", meta = (ClampMin = "0.1"))
	float HeadshotEffectTime = 0.6f;

	/** Hit reacts by the side the shot came from. Upper body only : use a montage slot of its own (HitReact) */
	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	TArray<TObjectPtr<UAnimMontage>> FrontHitReactMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	TArray<TObjectPtr<UAnimMontage>> BackHitReactMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	TArray<TObjectPtr<UAnimMontage>> LeftHitReactMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	TArray<TObjectPtr<UAnimMontage>> RightHitReactMontages;

	/** A spray would restart the flinch every shot : at most one every this many seconds */
	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	float HitReactCooldown = 0.35f;

	/** Your own first person view : a small camera kick instead of the body animation */
	UPROPERTY(EditDefaultsOnly, Category = "Hit Feedback")
	TSubclassOf<UCameraShakeBase> HitReactCameraShake;

	float LastHitReactTime = -100.f;

	ESkirmishHitDirection GetHitDirection(const AActor* DamageCauser) const;

	/** The character mesh players see : a random skin from the Game Mode */
	UPROPERTY(ReplicatedUsing = OnRep_SkinMesh)
	TObjectPtr<USkeletalMesh> SkinMesh;

	UFUNCTION()
	void OnRep_SkinMesh();

	void ApplySkinMesh();

	UPROPERTY(EditDefaultsOnly, Category = "Spawn")
	float SpawnProtectionTime = 1.5f;

	/** Drawn over the body while protected, in place of the outline */
	UPROPERTY(EditDefaultsOnly, Category = "Spawn")
	TObjectPtr<UMaterialInterface> SpawnProtectionMaterial;

	UPROPERTY(ReplicatedUsing = OnRep_SpawnProtected)
	bool bSpawnProtected = false;

	FTimerHandle SpawnProtectionTimer;

	void StartSpawnProtection();
	void EndSpawnProtection();

	UFUNCTION()
	void OnRep_SpawnProtected();

	UFUNCTION()
	void PlayFireAnimation();

	UFUNCTION()
	void PlayReloadAnimation();

	UFUNCTION(Server, Reliable)
	void ServerFire(FVector_NetQuantize AimTarget, FVector_NetQuantizeNormal ShotDirection, int32 ShotId);

	UFUNCTION(Server, Reliable)
	void ServerSetAiming(bool bNewAiming);

	UFUNCTION(Server, Reliable)
	void ServerSetWalking(bool bNewWalking);

	UFUNCTION(Server, Reliable)
	void ServerReload();

	/** +1 for the next weapon, -1 for the previous one */
	UFUNCTION(Server, Reliable)
	void ServerCycleWeapon(int8 Step);

	UFUNCTION()
	void HandleWeaponHit(AActor* HitActor, FVector Location, bool bHeadshot);

	UFUNCTION()
	void OnRep_SkinMaterial();

	UFUNCTION()
	void OnRep_OutlineMaterial();

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_CurrentWeapon();

	UFUNCTION()
	void OnRep_IsAiming();

	UFUNCTION()
	void OnRep_IsWalking();

	void SpawnDefaultWeapon();
	void AttachWeapon();
	void ApplySkin();
	void ApplyOutline();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartAiming();
	void StopAiming();
	void SetAiming(bool bNewAiming);
	void StartWalking();
	void StopWalking();
	void SetWalking(bool bNewWalking);
	void PlayWeaponMontage(UAnimMontage* Montage);
	void ApplyMovementSpeed();
	void Fire();
	void ApplyRecoil(const FRotator& Kick);
	void RecoverRecoil(float DeltaSeconds);
	void UpdateLabel();
	void HandleDeath();

public:
	/** How long the body stays : the death animation, up to where it starts blending out */
	float GetDeathAnimationLength() const;

protected:
	void StartFire();
	void StopFire();
	void Reload();
	void CycleWeapon(const FInputActionValue& Value);
	void EquipWeapon(int32 Index);
	void ToggleCameraMode();
	void ApplyCameraMode(ESkirmishCameraMode NewMode);

	UCameraComponent* GetActiveCamera() const;
	FVector GetWeaponAimTarget() const;
	FVector GetAimTarget() const;

	/** Further than this from the aim point, a hit on the muzzle's path counts as blocked */
	UPROPERTY(EditDefaultsOnly, Category = "Aiming")
	float BlockedAimTolerance = 50.f;

	bool bAimBlocked = false;

	/** Stays true after death : the server takes the controller away in the same frame Health reaches 0 */
	bool bIsLocalPlayerCharacter = false;

	USkirmishEventSubsystem* GetSkirmishEvent() const;
	void NotifyHealthChanged() const;
	void UpdateAimBlocked();
	FTimerHandle AutoFireTimer;
	bool IsBoneInZone(FName BoneName, const TArray<FName>& ZoneBones) const;
	
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;
};

