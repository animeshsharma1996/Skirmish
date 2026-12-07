// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkirmishCharacter.h"
#include "Engine/DamageEvents.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "Skirmish.h"
#include "Net/UnrealNetwork.h"
#include "Components/TextRenderComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "SkirmishGameMode.h"
#include "Core/SkirmishGameState.h"
#include "Weapons/SkirmishWeapon.h"
#include "Animation/AnimMontage.h"
#include "Core/SkirmishPlayerState.h"
#include "Core/SkirmishLagCompensation.h"
#include "Core/SkirmishEventSubsystem.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/AudioComponent.h"
#include "Perception/AISense_Hearing.h"
#include "Camera/CameraShakeBase.h"
#include "Engine/SkeletalMesh.h"

ASkirmishCharacter::ASkirmishCharacter()
{
	// Tick after physics, when this frame's animation is finished
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Bullet, ECR_Ignore);

	// The aim trace must find the body under the crosshair, not the capsule in front of it
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Weapon, ECR_Ignore);
		
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true; // Always face where the camera looks, like Fortnite
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();

	if(Movement)
	{
		Movement->bOrientRotationToMovement = false;
		Movement->bUseControllerDesiredRotation = false;
		Movement->JumpZVelocity = 500.f;
		Movement->AirControl = 0.35f;
		Movement->MaxWalkSpeed = 500.f;
		Movement->MinAnalogWalkSpeed = 20.f;
		Movement->BrakingDecelerationWalking = 2000.f;
		Movement->BrakingDecelerationFalling = 1500.0f;

		// Crouching is built in : it only has to be switched on
		Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
		Movement->SetCrouchedHalfHeight(60.f);
		Movement->MaxWalkSpeedCrouched = 200.f;
		Movement->bCanWalkOffLedgesWhenCrouching = true;
	}

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));

	if (CameraBoom)
	{
		CameraBoom->SetupAttachment(RootComponent);
		CameraBoom->TargetArmLength = 250.f;
		CameraBoom->SocketOffset = FVector(0.f, 60.f, 60.f);
		CameraBoom->bUsePawnControlRotation = true;
	}

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)

	StatusLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("PointsLabel"));

	if (StatusLabel)
	{
		StatusLabel->SetupAttachment(RootComponent);
		StatusLabel->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
		StatusLabel->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
		StatusLabel->SetHorizontalAlignment(EHTA_Center);
		StatusLabel->SetTextRenderColor(FColor::Yellow);
		StatusLabel->SetText(FText::FromString(" "));
	}

	// Montages play on the hidden mannequin - the VisualMesh copies its pose
	USkeletalMeshComponent* CharacterMesh = GetMesh();

	if (CharacterMesh)
	{
		CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		CharacterMesh->SetCollisionResponseToChannel(ECC_Bullet, ECR_Ignore);
		CharacterMesh->SetCollisionResponseToChannel(ECC_Weapon, ECR_Ignore);
	}

	VisualMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VisualMesh"));

	if (VisualMesh && CharacterMesh)
	{
		VisualMesh->SetupAttachment(CharacterMesh);
		// Bullets hit what players see - the hidden mannequin can be a different shape
		VisualMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		VisualMesh->SetCollisionObjectType(ECC_Pawn);
		VisualMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		VisualMesh->SetCollisionResponseToChannel(ECC_Bullet, ECR_Block);
		VisualMesh->SetCollisionResponseToChannel(ECC_Weapon, ECR_Block);
		VisualMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}

	LagCompensation = CreateDefaultSubobject<USkirmishLagCompensation>(TEXT("LagCompensation"));

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));

	if (FirstPersonCamera)
	{
		// Starts at eye height - UpdateFirstPersonCamera moves it to the head every frame
		FirstPersonCamera->SetupAttachment(RootComponent);
		FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, BaseEyeHeight));
		FirstPersonCamera->bUsePawnControlRotation = true;
		FirstPersonCamera->SetAutoActivate(false);
	}
}

void ASkirmishCharacter::BeginPlay()
{
	Super::BeginPlay();

	USkeletalMeshComponent* CharacterMesh = GetMesh();

	if (CharacterMesh && VisualMesh && VisualMesh->GetSkeletalMeshAsset())
	{
		CharacterMesh->SetVisibility(false);

		VisualMesh->AddTickPrerequisiteComponent(CharacterMesh);
	}

	if (HasAuthority())
	{
		for (const TSubclassOf<ASkirmishWeapon>& WeaponClass : DefaultWeapons)
		{
			GiveWeapon(WeaponClass);
		}

		EquipWeapon(0);
		StartSpawnProtection();
	}

	NotifyHealthChanged();

	if (CameraBoom)
	{
		CameraBoomBaseLocation = CameraBoom->GetRelativeLocation();
	}

	if (VisualMesh)
	{
		VisualMeshBaseLocation = VisualMesh->GetRelativeLocation();
		VisualMeshBaseRotation = VisualMesh->GetRelativeRotation();

		// Steady the hands after the animation has run, never before : before, the bones are a frame old and the gun jitters
		VisualMesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ASkirmishCharacter::OnVisualMeshBonesFinalized));
	}

	CurrentEyeHeight = StandingEyeHeight;


}

void ASkirmishCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsLocalPlayer())
	{
		// Also catches a respawn : the new character reads the mode from the Player State
		const ESkirmishCameraMode CameraMode = GetCameraMode();

		if (CameraMode != AppliedCameraMode)
		{
			ApplyCameraMode(CameraMode);
		}

		UpdateEyeHeight(DeltaSeconds);
		UpdateFirstPersonCamera();

		UCameraComponent* ActiveCamera = GetActiveCamera();

		if (ActiveCamera)
		{
			const float TargetFOV = bIsAiming ? AimFOV : DefaultFOV;
			ActiveCamera->SetFieldOfView(FMath::FInterpTo(ActiveCamera->FieldOfView, TargetFOV, DeltaSeconds, FOVInterpSpeed));
		}

		RecoverRecoil(DeltaSeconds);
		UpdateAimBlocked();
	}
	else if (bViewedInFirstPerson)
	{
		// A spectator is watching through these eyes
		UpdateEyeHeight(DeltaSeconds);
		UpdateFirstPersonCamera();
	}

	UpdateFootsteps();

	if (CurrentWeapon && GetNetMode() != NM_DedicatedServer) // Cosmetic, so a dedicated server skips it
	{
		// Both views : the weapon stays in the hand and points at the target
		CurrentWeapon->UpdateAimCorrection(GetWeaponAimTarget(), DeltaSeconds);
	}
}

void ASkirmishCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) 
	{
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASkirmishCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ASkirmishCharacter::Look);
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASkirmishCharacter::Look);
		EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &ASkirmishCharacter::StartAiming);
		EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &ASkirmishCharacter::StopAiming);
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &ASkirmishCharacter::StartFire);
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &ASkirmishCharacter::StopFire);
		EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &ASkirmishCharacter::Reload);
		EnhancedInputComponent->BindAction(CycleWeaponAction, ETriggerEvent::Triggered, this, &ASkirmishCharacter::CycleWeapon);
		EnhancedInputComponent->BindAction(ToggleCameraAction, ETriggerEvent::Started, this, &ASkirmishCharacter::ToggleCameraMode);
		EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Started, this, &ASkirmishCharacter::StartCrouch);
		EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Completed, this, &ASkirmishCharacter::StopCrouch);
		EnhancedInputComponent->BindAction(WalkAction, ETriggerEvent::Started, this, &ASkirmishCharacter::StartWalking);
		EnhancedInputComponent->BindAction(WalkAction, ETriggerEvent::Completed, this, &ASkirmishCharacter::StopWalking);
	}
	else
	{
		UE_LOG(LogSkirmish, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ASkirmishCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (CurrentWeapon)
	{
		CurrentWeapon->NotifyAmmoChanged();
	}

	// Only true once a controller has possessed this character. Bots are local on the server, but not players
	if (IsLocalPlayer())
	{
		bIsLocalPlayerCharacter = true;
	}

	NotifyHealthChanged();
}

void ASkirmishCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ASkirmishCharacter, SkinMaterial);
	DOREPLIFETIME(ASkirmishCharacter, OutlineMaterial);
	DOREPLIFETIME(ASkirmishCharacter, Health);
	DOREPLIFETIME(ASkirmishCharacter, DeathDirection);
	DOREPLIFETIME(ASkirmishCharacter, DeathVariant);
	DOREPLIFETIME(ASkirmishCharacter, SkinMesh);
	DOREPLIFETIME(ASkirmishCharacter, CurrentWeapon);
	DOREPLIFETIME_CONDITION(ASkirmishCharacter, bIsAiming, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ASkirmishCharacter, bIsWalking, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ASkirmishCharacter, Weapons, COND_OwnerOnly);
	DOREPLIFETIME(ASkirmishCharacter, OutlineColour);
	DOREPLIFETIME(ASkirmishCharacter, bSpawnProtected);
}

void ASkirmishCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();
	DoMove(MovementVector.X, MovementVector.Y);
}

void ASkirmishCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void ASkirmishCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ASkirmishCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ASkirmishCharacter::DoJumpStart()
{
	Jump();
}

void ASkirmishCharacter::DoJumpEnd()
{
	StopJumping();
}

void ASkirmishCharacter::SetSkinMaterial(UMaterialInterface* NewMaterial)
{
	if (!HasAuthority())
	{
		return;
	}

	SkinMaterial = NewMaterial;
	ApplySkin(); 
}

void ASkirmishCharacter::OnRep_SkinMaterial()
{
	ApplySkin();
}

void ASkirmishCharacter::ApplySkin()
{
	USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();

	if (SkinMaterial && DisplayMesh)
	{
		DisplayMesh->SetMaterial(0, SkinMaterial);
	}
}

void ASkirmishCharacter::SetOutline(UMaterialInterface* NewMaterial, const FLinearColor& NewColour)
{
	if (!HasAuthority())
	{
		return;
	}

	OutlineMaterial = NewMaterial;
	OutlineColour = NewColour;
	ApplyOutline(); // OnRep_OutlineMaterial does not run on the server
}

void ASkirmishCharacter::OnRep_OutlineMaterial()
{
	ApplyOutline();
}

void ASkirmishCharacter::ApplyOutline()
{
	USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();

	if (!DisplayMesh)
	{
		return;
	}

	// Spawn protection shows over everything else
	if (bSpawnProtected && SpawnProtectionMaterial)
	{
		DisplayMesh->SetOverlayMaterial(SpawnProtectionMaterial);
		return;
	}

	if (!OutlineMaterial || OutlineColour.A <= 0.f)
	{
		DisplayMesh->SetOverlayMaterial(OutlineMaterial);
		return;
	}

	// One instance per character, so each can have its own colour
	if (!OutlineInstance || OutlineInstance->Parent != OutlineMaterial)
	{
		OutlineInstance = UMaterialInstanceDynamic::Create(OutlineMaterial, this);
	}

	if (OutlineInstance)
	{
		OutlineInstance->SetVectorParameterValue(OutlineColourParameter, OutlineColour);
	}

	DisplayMesh->SetOverlayMaterial(OutlineInstance);
}

void ASkirmishCharacter::StartSpawnProtection()
{
	if (SpawnProtectionTime <= 0.f)
	{
		return;
	}

	bSpawnProtected = true;
	ApplyOutline(); // OnRep_SpawnProtected does not run on the server

	GetWorldTimerManager().SetTimer(SpawnProtectionTimer, this, &ASkirmishCharacter::EndSpawnProtection, SpawnProtectionTime, false);
}

void ASkirmishCharacter::EndSpawnProtection()
{
	if (!HasAuthority() || !bSpawnProtected)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(SpawnProtectionTimer);
	bSpawnProtected = false;
	ApplyOutline();
}

void ASkirmishCharacter::OnRep_SpawnProtected()
{
	ApplyOutline();
}

USkeletalMeshComponent* ASkirmishCharacter::GetDisplayMesh() const
{
	if (VisualMesh && VisualMesh->GetSkeletalMeshAsset())
	{
		return VisualMesh;
	}

	return GetMesh();
}

ESkirmishCameraMode ASkirmishCharacter::GetCameraMode() const
{
	const ASkirmishPlayerState* SkirmishPlayerState = GetPlayerState<ASkirmishPlayerState>();

	if (!SkirmishPlayerState)
	{
		return ESkirmishCameraMode::ThirdPerson;
	}

	return SkirmishPlayerState->GetCameraMode();
}

UCameraComponent* ASkirmishCharacter::GetActiveCamera() const
{
	if (IsFirstPerson() && FirstPersonCamera)
	{
		return FirstPersonCamera;
	}

	return FollowCamera;
}

void ASkirmishCharacter::ToggleCameraMode()
{
	ASkirmishPlayerState* SkirmishPlayerState = GetPlayerState<ASkirmishPlayerState>();

	if (!SkirmishPlayerState)
	{
		return;
	}

	const ESkirmishCameraMode NewMode = IsFirstPerson() ? ESkirmishCameraMode::ThirdPerson : ESkirmishCameraMode::FirstPerson;

	// Only this player needs to know - nothing is sent to the server
	SkirmishPlayerState->SetCameraMode(NewMode);
}

void ASkirmishCharacter::ApplyCameraMode(ESkirmishCameraMode NewMode)
{
	AppliedCameraMode = NewMode;

	const bool bFirstPerson = NewMode == ESkirmishCameraMode::FirstPerson;

	if (FollowCamera)
	{
		FollowCamera->SetActive(!bFirstPerson);
	}

	if (FirstPersonCamera)
	{
		FirstPersonCamera->SetActive(bFirstPerson);
	}

	USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();

	if (!DisplayMesh)
	{
		return;
	}

	for (const FName& BoneName : FirstPersonHiddenBones)
	{
		if (bFirstPerson)
		{
			DisplayMesh->HideBoneByName(BoneName, EPhysBodyOp::PBO_None);
		}
		else
		{
			DisplayMesh->UnHideBoneByName(BoneName);
		}
	}
}

void ASkirmishCharacter::StartAiming()
{
	SetAiming(true);
}

void ASkirmishCharacter::StopAiming()
{
	SetAiming(false);
}

void ASkirmishCharacter::SetAiming(bool bNewAiming)
{
	if (IsDead())
	{
		return;
	}

	bIsAiming = bNewAiming;
	ApplyMovementSpeed();

	if (!HasAuthority())
	{
		ServerSetAiming(bNewAiming);
	}
}

void ASkirmishCharacter::ServerSetAiming_Implementation(bool bNewAiming)
{
	bIsAiming = bNewAiming;
	ApplyMovementSpeed();
}

void ASkirmishCharacter::OnRep_IsAiming()
{
	ApplyMovementSpeed();
}

void ASkirmishCharacter::StartWalking()
{
	SetWalking(true);
}

void ASkirmishCharacter::StopWalking()
{
	SetWalking(false);
}

void ASkirmishCharacter::SetWalking(bool bNewWalking)
{
	if (IsDead())
	{
		return;
	}

	// Predicted : the owner slows down at once, the server follows
	bIsWalking = bNewWalking;
	ApplyMovementSpeed();

	if (!HasAuthority())
	{
		ServerSetWalking(bNewWalking);
	}
}

void ASkirmishCharacter::ServerSetWalking_Implementation(bool bNewWalking)
{
	bIsWalking = bNewWalking;
	ApplyMovementSpeed();
}

void ASkirmishCharacter::OnRep_IsWalking()
{
	ApplyMovementSpeed();
}

void ASkirmishCharacter::ApplyMovementSpeed()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();

	if (!Movement)
	{
		return;
	}

	// The slowest of everything that applies. Crouching uses Max Walk Speed Crouched on its own
	float NewSpeed = WalkSpeed;

	if (bIsAiming)
	{
		NewSpeed = FMath::Min(NewSpeed, AimWalkSpeed);
	}

	if (bIsWalking)
	{
		NewSpeed = FMath::Min(NewSpeed, ShiftWalkSpeed);
	}

	Movement->MaxWalkSpeed = NewSpeed;
}

FVector ASkirmishCharacter::GetWeaponAimTarget() const
{
	// The owner knows exactly what is under the crosshair. A bot aims along its view, like any other remote character
	if (IsLocalPlayer())
	{
		const UCameraComponent* ActiveCamera = GetActiveCamera();
		const FVector AimTarget = GetAimTarget();

		if (!ActiveCamera)
		{
			return AimTarget;
		}

		// Something close in front (a wall, a player) : aim at a point further along the same line,
		// so the gun keeps its angle instead of tilting towards it
		const FVector CameraLocation = ActiveCamera->GetComponentLocation();

		if (FVector::Dist(CameraLocation, AimTarget) < MinWeaponAimDistance)
		{
			return CameraLocation + ActiveCamera->GetForwardVector() * MinWeaponAimDistance;
		}

		return AimTarget;
	}

	// Everyone else : a point far along where this player is looking
	return GetPawnViewLocation() + GetBaseAimRotation().Vector() * 3000.f;
}

FVector ASkirmishCharacter::GetAimTarget() const
{
	UWorld* World = GetWorld();
	UCameraComponent* ActiveCamera = GetActiveCamera();

	if (!World || !ActiveCamera)
	{
		return GetActorLocation() + GetActorForwardVector() * 10000.f;
	}

	const FVector Start = ActiveCamera->GetComponentLocation();
	const FVector End = Start + ActiveCamera->GetForwardVector() * 10000.f;

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	if (CurrentWeapon)
	{
		Params.AddIgnoredActor(CurrentWeapon);
	}

	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Weapon, Params))
	{
		return Hit.ImpactPoint;
	}

	return End;
}

void ASkirmishCharacter::StartCrouch()
{
	if (IsDead())
	{
		return;
	}

	Crouch();
}

void ASkirmishCharacter::StopCrouch()
{
	// Under a low ceiling the character stays crouched until there is room
	UnCrouch();
}

float ASkirmishCharacter::GetFeetZ() const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();

	if (!Capsule)
	{
		return GetActorLocation().Z;
	}

	// The capsule shrinks when crouching, but the feet stay on the floor
	return GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
}

void ASkirmishCharacter::UpdateEyeHeight(float DeltaSeconds)
{
	const float TargetEyeHeight = bIsCrouched ? CrouchingEyeHeight : StandingEyeHeight;
	CurrentEyeHeight = FMath::FInterpTo(CurrentEyeHeight, TargetEyeHeight, DeltaSeconds, EyeHeightInterpSpeed);

	if (!CameraBoom)
	{
		return;
	}

	// Third person : the boom rides the same eye height, so the capsule's jump never shows
	const float EyeOffset = (GetFeetZ() + CurrentEyeHeight) - GetActorLocation().Z;
	const float StandingEyeOffset = StandingEyeHeight - GetDefaultHalfHeight();

	CameraBoom->SetRelativeLocation(CameraBoomBaseLocation + FVector(0.f, 0.f, EyeOffset - StandingEyeOffset));
}

void ASkirmishCharacter::UpdateFirstPersonCamera()
{
	if (!FirstPersonCamera || !IsFirstPersonOnThisScreen())
	{
		return;
	}

	// Riding on a socket : placed after the animation (OnVisualMeshBonesFinalized), so it is never a frame late
	if (FirstPersonCameraSocket != NAME_None)
	{
		return;
	}

	// The eyes ride on the capsule, not the head : animation can bob the head, never the view
	const FVector ActorLocation = GetActorLocation();
	const FVector EyeLocation(ActorLocation.X, ActorLocation.Y, GetFeetZ() + CurrentEyeHeight);
	const FRotator ViewRotation = GetFirstPersonViewRotation();

	// Your own character turns with your controller. A watched bot has none on your screen, so its aim is set directly
	FirstPersonCamera->bUsePawnControlRotation = IsLocalPlayer();
	FirstPersonCamera->SetWorldLocation(EyeLocation + ViewRotation.RotateVector(FirstPersonEyeOffset));

	if (!IsLocalPlayer())
	{
		FirstPersonCamera->SetWorldRotation(ViewRotation);
	}
}

void ASkirmishCharacter::OnVisualMeshBonesFinalized()
{
	UWorld* World = GetWorld();

	// Your own character, or one a spectator watches through
	if (!World || !(IsLocalPlayer() || bViewedInFirstPerson))
	{
		return;
	}

	// Riding on a socket : the position comes from the socket, the rotation from where you look.
	// The socket's own rotation is ignored : bone axes do not point forward, and the hand turns with every animation
	USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();

	if (FirstPersonCameraSocket != NAME_None && IsFirstPersonOnThisScreen() && FirstPersonCamera && DisplayMesh && DisplayMesh->DoesSocketExist(FirstPersonCameraSocket))
	{
		const FRotator ViewRotation = GetFirstPersonViewRotation();
		const FVector SocketLocation = DisplayMesh->GetSocketLocation(FirstPersonCameraSocket);

		// Looking down : 0 when level, 1 when straight down
		const float LookDown = FMath::Clamp(-FRotator::NormalizeAxis(ViewRotation.Pitch) / 90.f, 0.f, 1.f);
		const FRotator YawOnly(0.f, ViewRotation.Yaw, 0.f);
		const FVector LookDownOffset = YawOnly.RotateVector(FirstPersonCameraLookDownOffset * LookDown);

		// Location : X forward, Y right, Z up, in the view's space. Rotation : added on top of where you look
		FirstPersonCamera->bUsePawnControlRotation = false;
		FirstPersonCamera->SetWorldLocationAndRotation(
			SocketLocation + ViewRotation.RotateVector(FirstPersonCameraSocketTransform.GetLocation()) + LookDownOffset,
			ViewRotation.Quaternion() * FirstPersonCameraSocketTransform.GetRotation());
		return;
	}

	UpdateHandStabilisation(World->GetDeltaSeconds());
}

void ASkirmishCharacter::UpdateHandStabilisation(float DeltaSeconds)
{
	USceneComponent* MeshParent = VisualMesh ? VisualMesh->GetAttachParent() : nullptr;

	if (!VisualMesh || !MeshParent || !FirstPersonCamera)
	{
		return;
	}

	// Take off last frame's correction, so the bones below are where the animation put them
	VisualMesh->SetRelativeLocationAndRotation(VisualMeshBaseLocation, VisualMeshBaseRotation);

	if (!IsFirstPersonOnThisScreen())
	{
		SmoothedHandInView = FVector::ZeroVector;
		SmoothedHandRotationInView = FQuat::Identity;
		HandOffset = FVector::ZeroVector;
		HandRotationOffset = FQuat::Identity;
		return;
	}

	// The hand, seen from the camera, so turning and looking up or down do not count as movement
	// The camera's own rotation is only updated later in the frame : use the control rotation, which is already this frame's
	const FTransform CameraTransform(GetFirstPersonViewRotation(), FirstPersonCamera->GetComponentLocation());
	const FTransform HandTransform = VisualMesh->GetSocketTransform(HandBoneName, RTS_World);
	const FTransform HandInView = HandTransform.GetRelativeTransform(CameraTransform);

	if (SmoothedHandInView.IsZero())
	{
		SmoothedHandInView = HandInView.GetLocation();
		SmoothedHandRotationInView = HandInView.GetRotation();
	}

	// The copy follows the real hand smoothly : quick bobs from the steps are cancelled, slow moves get through.
	// It never freezes, so switching view while moving is the same as switching while standing still.
	const float FollowAlpha = FMath::Clamp(DeltaSeconds * HandFollowSpeed, 0.f, 1.f);
	SmoothedHandInView = FMath::VInterpTo(SmoothedHandInView, HandInView.GetLocation(), DeltaSeconds, HandFollowSpeed);
	SmoothedHandRotationInView = FQuat::Slerp(SmoothedHandRotationInView, HandInView.GetRotation(), FollowAlpha);

	// Reloads and equips move the hands on purpose : let them through
	const bool bHandsBusy = CurrentWeapon && CurrentWeapon->IsReloading();
	const float Strength = bHandsBusy ? 0.f : HandStabilisation;

	// How far the hand has to move (and turn) to get back to the steady spot, seen from the camera
	const FVector TargetOffset = (SmoothedHandInView - HandInView.GetLocation()) * Strength;
	const FQuat TargetRotationOffset = FQuat::Slerp(FQuat::Identity, SmoothedHandRotationInView * HandInView.GetRotation().Inverse(), Strength);

	HandOffset = FMath::VInterpTo(HandOffset, TargetOffset, DeltaSeconds, 20.f);
	HandRotationOffset = FQuat::Slerp(HandRotationOffset, TargetRotationOffset, FMath::Clamp(DeltaSeconds * 20.f, 0.f, 1.f));

	// Where the hand should be in the world
	FTransform SteadyInView = HandInView;
	SteadyInView.SetLocation(HandInView.GetLocation() + HandOffset);
	SteadyInView.SetRotation(HandRotationOffset * HandInView.GetRotation());
	const FTransform SteadyHand = SteadyInView * CameraTransform;

	// Move the whole mesh so its hand lands there. The gun is attached to the hand, so it comes too
	const FTransform MeshTransform = VisualMesh->GetComponentTransform();
	const FTransform HandToMesh = MeshTransform.GetRelativeTransform(HandTransform);
	VisualMesh->SetWorldTransform(HandToMesh * SteadyHand);
}

void ASkirmishCharacter::StartFire()
{
	Fire();

	if (CurrentWeapon && CurrentWeapon->IsAutomatic())
	{
		GetWorldTimerManager().SetTimer(AutoFireTimer, this, &ASkirmishCharacter::Fire, CurrentWeapon->GetTimeBetweenShots(), true);
	}
}

void ASkirmishCharacter::StopFire()
{
	GetWorldTimerManager().ClearTimer(AutoFireTimer);
}

void ASkirmishCharacter::Fire()
{
	if (!CurrentWeapon || CurrentWeapon->IsReloading())
	{
		return;
	}

	if (CurrentWeapon->GetAmmo() <= 0)
	{
		Reload();
		return;
	}

	const FRotator RecoilKick = CurrentWeapon->AddRecoil();

	const FVector AimTarget = GetAimTarget();
	const FVector ShotDirection = CurrentWeapon->GetShotDirection(AimTarget, bIsAiming);

	// Local prediction : the shooter sees the shot straight away. The id lets its bullet report a hit later
	const int32 ShotId = CurrentWeapon->TakeShotId();
	CurrentWeapon->PlayLocalFireEffects(ShotDirection, ShotId);

	ServerFire(AimTarget, ShotDirection, ShotId);

	ApplyRecoil(RecoilKick);
}

void ASkirmishCharacter::ServerFire_Implementation(FVector_NetQuantize AimTarget, FVector_NetQuantizeNormal ShotDirection, int32 ShotId)
{
	UE_LOG(LogTemp, Warning, TEXT("ServerFire from %s"), *GetName());

	if (IsDead() || !CurrentWeapon)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const ASkirmishGameState* SkirmishGameState = World->GetGameState<ASkirmishGameState>();
	if (SkirmishGameState && !SkirmishGameState->CanFire())
	{
		return;
	}

	// Never trust the client : the target must be roughly where this player is looking
	const FVector ToTarget = (FVector(AimTarget) - GetActorLocation()).GetSafeNormal();
	if (FVector::DotProduct(ToTarget, GetBaseAimRotation().Vector()) < 0.5f)
	{
		UE_LOG(LogTemp, Warning, TEXT("ServerFire rejected: target not in front"));
		return;
	}

	CurrentWeapon->Fire(AimTarget, ShotDirection, bIsAiming, ShotId);

	// Shooting gives up the protection
	EndSpawnProtection();
}

void ASkirmishCharacter::ApplyRecoil(const FRotator& Kick)
{
	if (!Controller || !CurrentWeapon)
	{
		return;
	}

	// Never climb past the weapon's limit
	FRotator ClampedKick = Kick;
	ClampedKick.Pitch = FMath::Clamp(Kick.Pitch, 0.f, FMath::Max(CurrentWeapon->GetMaxRecoilPitch() - RecoilOffset.Pitch, 0.f));

	RecoilOffset += ClampedKick;
	Controller->SetControlRotation(Controller->GetControlRotation() + ClampedKick);
}

void ASkirmishCharacter::RecoverRecoil(float DeltaSeconds)
{
	if (!Controller || !CurrentWeapon || RecoilOffset.IsNearlyZero(0.01f) || !CurrentWeapon->IsBurstOver())
	{
		return;
	}

	const FRotator Remaining = FMath::RInterpTo(RecoilOffset, FRotator::ZeroRotator, DeltaSeconds, CurrentWeapon->GetRecoilRecoverySpeed());
	Controller->SetControlRotation(Controller->GetControlRotation() - (RecoilOffset - Remaining));
	RecoilOffset = Remaining;
}

USkirmishEventSubsystem* ASkirmishCharacter::GetSkirmishEvent() const
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return nullptr;
	}

	return World->GetSubsystem<USkirmishEventSubsystem>();
}

void ASkirmishCharacter::NotifyHealthChanged() const
{
	USkirmishEventSubsystem* SkirmishEvent = GetSkirmishEvent();

	// Only your own health goes on your HUD - including the 0 that arrives after the controller has gone
	if (!SkirmishEvent || !(IsLocalPlayer() || bIsLocalPlayerCharacter))
	{
		return;
	}

	SkirmishEvent->OnLocalHealthChanged.Broadcast(Health, MaxHealth);
}

void ASkirmishCharacter::ClientShowHitMarker_Implementation(bool bKill, bool bHeadshot)
{
	USkirmishEventSubsystem* SkirmishEvent = GetSkirmishEvent();

	if (SkirmishEvent)
	{
		SkirmishEvent->OnLocalHitMarker.Broadcast(bKill, bHeadshot);
	}
}

void ASkirmishCharacter::ClientShowDamageDirection_Implementation(FVector_NetQuantize SourceLocation)
{
	USkirmishEventSubsystem* SkirmishEvent = GetSkirmishEvent();

	if (SkirmishEvent)
	{
		SkirmishEvent->OnLocalDamageTaken.Broadcast(SourceLocation);
	}
}

void ASkirmishCharacter::HandleWeaponHit(AActor* HitActor, FVector Location, bool bHeadshot)
{
	ASkirmishCharacter* HitCharacter = Cast<ASkirmishCharacter>(HitActor);

	// Bots have no screen to show a hit marker on
	if (HitCharacter && Controller && Controller->IsPlayerController())
	{
		ClientShowHitMarker(HitCharacter->IsDead(), bHeadshot);
	}

	if (HitCharacter)
	{
		if (bHeadshot)
		{
			HitCharacter->MulticastHeadshot(Location, this);
		}
	}
}

void ASkirmishCharacter::UpdateFootsteps()
{
	// Server : running is a noise bots can hear, a couple of times a second. Walking and crouching stay silent
	UWorld* World = GetWorld();

	if (HasAuthority() && World)
	{
		const UCharacterMovementComponent* NoiseMovement = GetCharacterMovement();
		const bool bRunning = !IsDead() && NoiseMovement && NoiseMovement->IsMovingOnGround() && !bIsCrouched && GetVelocity().Size2D() >= FootstepMinSpeed;

		FootstepNoiseTimer -= World->GetDeltaSeconds();

		if (bRunning && FootstepNoiseTimer <= 0.f)
		{
			FootstepNoiseTimer = 0.4f;
			UAISense_Hearing::ReportNoiseEvent(World, GetActorLocation(), 0.5f, this, FootstepNoiseRange, TEXT("Footstep"));
		}
	}

	// Every machine runs this from the replicated velocity, so everyone hears it. A dedicated server has no speakers
	if (!FootstepLoopSound || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bShouldPlay = !IsDead() && Movement && Movement->IsMovingOnGround() && !bIsCrouched && GetVelocity().Size2D() >= FootstepMinSpeed;

	// Only act when it changes, so the fades are not restarted every frame
	if (bShouldPlay == bFootstepsPlaying)
	{
		return;
	}

	bFootstepsPlaying = bShouldPlay;

	if (!FootstepAudio)
	{
		// Created once at the feet, kept for the character's whole life
		FootstepAudio = UGameplayStatics::SpawnSoundAttached(FootstepLoopSound, GetRootComponent(), NAME_None, FVector(0.f, 0.f, -90.f), EAttachLocation::KeepRelativeOffset, true, 1.f, 1.f, 0.f, nullptr, nullptr, false);

		if (FootstepAudio)
		{
			FootstepAudio->Stop();
		}
	}

	if (!FootstepAudio)
	{
		return;
	}

	if (bShouldPlay)
	{
		FootstepAudio->FadeIn(0.1f);
	}
	else
	{
		FootstepAudio->FadeOut(0.15f, 0.f);
	}
}

void ASkirmishCharacter::MulticastHeadshot_Implementation(FVector_NetQuantize Location, APawn* Shooter)
{
	// A dedicated server has no screen and no speakers
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// Everyone sees the headshot, the shooter too : above where the head was when it was hit, for HeadshotEffectTime.
	// Placed in the world, not attached, so it stays put while the body falls in its death animation
	USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();
	UWorld* World = GetWorld();

	if (HeadshotEffect && DisplayMesh && World)
	{
		const FVector EffectLocation = DisplayMesh->GetSocketLocation(HeadshotEffectSocket) + HeadshotEffectOffset;
		UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HeadshotEffect, EffectLocation, FRotator::ZeroRotator,
			FVector(1.f), false);

		if (Effect)
		{
			TWeakObjectPtr<UNiagaraComponent> WeakEffect = Effect;
			FTimerHandle EffectTimer;
			World->GetTimerManager().SetTimer(EffectTimer, FTimerDelegate::CreateWeakLambda(this, [WeakEffect]()
			{
				if (WeakEffect.IsValid())
				{
					WeakEffect->DestroyComponent();
				}
			}), HeadshotEffectTime, false);
		}
	}

	// No sound here : the headshot sound is the shooter's reward, played by their own HUD only
}

void ASkirmishCharacter::UpdateAimBlocked()
{
	UWorld* World = GetWorld();
	USceneComponent* Muzzle = CurrentWeapon ? CurrentWeapon->GetMuzzle() : nullptr;

	if (!World || !Muzzle)
	{
		return;
	}

	const FVector AimTarget = GetAimTarget();

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	Params.AddIgnoredActor(CurrentWeapon);

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, Muzzle->GetComponentLocation(), AimTarget, ECC_Weapon, Params);
	const bool bBlocked = bHit && FVector::Dist(Hit.ImpactPoint, AimTarget) > BlockedAimTolerance;

	// Only tell the HUD when it changes
	if (bBlocked == bAimBlocked)
	{
		return;
	}

	bAimBlocked = bBlocked;

	USkirmishEventSubsystem* SkirmishEvent = GetSkirmishEvent();

	if (SkirmishEvent)
	{
		SkirmishEvent->OnLocalAimBlocked.Broadcast(bAimBlocked);
	}
}

float ASkirmishCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || IsDead()) 
	{
		return 0.f;
	}

	if (bSpawnProtected)
	{
		return 0.f;
	}
	
	UWorld* World = GetWorld();

	const ASkirmishGameState* SkirmishGameState = World ? World->GetGameState<ASkirmishGameState>() : nullptr;

	if (SkirmishGameState && !SkirmishGameState->CanDealDamage()) 
	{
		return 0.f;
	}

	const ASkirmishGameMode* SkirmishGameMode = World ? World->GetAuthGameMode<ASkirmishGameMode>() : nullptr;

	if (SkirmishGameMode && !SkirmishGameMode->CanDamage(EventInstigator, GetController()))
	{
		return 0.f;
	}

	float ZoneDamage = DamageAmount;
	bool bHeadshotHit = false;

	// Point damage knows which bone was hit
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& PointDamageEvent = static_cast<const FPointDamageEvent&>(DamageEvent);
		const ESkirmishHitZone HitZone = GetHitZone(PointDamageEvent.HitInfo.BoneName);
		bHeadshotHit = HitZone == ESkirmishHitZone::Head;
		const ASkirmishWeapon* SkirmishWeapon = Cast<ASkirmishWeapon>(DamageCauser);

		if (SkirmishWeapon)
		{
			ZoneDamage *= SkirmishWeapon->GetDamageMultiplier(HitZone);
		}
	}

	const float Applied = Super::TakeDamage(ZoneDamage, DamageEvent, EventInstigator, DamageCauser);

	Health = FMath::Clamp(Health - Applied, 0.f, MaxHealth);
	UpdateLabel();
	NotifyHealthChanged();

	if (DamageCauser && Controller && Controller->IsPlayerController())
	{
		ClientShowDamageDirection(DamageCauser->GetActorLocation());
	}

	// Still alive : a flinch everyone sees
	if (!IsDead() && Applied > 0.f)
	{
		MulticastHitReact(GetHitDirection(DamageCauser), bHeadshotHit);
	}

	if (IsDead())
	{
		ChooseDeathAnimation(DamageCauser);
		HandleDeath(); 

		if (World)
		{
			if (ASkirmishGameMode* GameMode = World->GetAuthGameMode<ASkirmishGameMode>())
			{
				// The damage causer is the weapon that fired the last shot
				const ASkirmishWeapon* KillerWeapon = Cast<ASkirmishWeapon>(DamageCauser);
				const FString WeaponName = KillerWeapon ? KillerWeapon->GetWeaponName() : FString();

				GameMode->PlayerEliminated(this, GetController(), EventInstigator, WeaponName);
			}
		}
	}

	return Applied;
}

bool ASkirmishCharacter::IsBoneInZone(FName BoneName, const TArray<FName>& ZoneBones) const
{
	const USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();

	if (!DisplayMesh)
	{
		return false;
	}

	for (const FName& ZoneBone : ZoneBones)
	{
		// The zone's top bone, or any bone under it
		if (BoneName == ZoneBone || DisplayMesh->BoneIsChildOf(BoneName, ZoneBone))
		{
			return true;
		}
	}

	return false;
}

ESkirmishHitZone ASkirmishCharacter::GetHitZone(FName BoneName) const
{
	if (IsBoneInZone(BoneName, HeadBones))
	{
		return ESkirmishHitZone::Head;
	}

	if (IsBoneInZone(BoneName, LegBones))
	{
		return ESkirmishHitZone::Legs;
	}

	return ESkirmishHitZone::Torso;
}

void ASkirmishCharacter::ReceivePickup(int32 HealthAmount, int32 AmmoAmount)
{
	if (HealthAmount > 0)
	{
		Heal(HealthAmount);
	}

	if (AmmoAmount > 0)
	{
		// Every weapon you carry, like Valorant
		for (ASkirmishWeapon* Weapon : Weapons)
		{
			if (Weapon)
			{
				Weapon->AddAmmo(AmmoAmount);
			}
		}
	}
}

void ASkirmishCharacter::Heal(int32 Amount)
{
	if (!HasAuthority() || IsDead())
	{
		return;
	}

	Health = FMath::Min(Health + Amount, MaxHealth);
	UpdateLabel();
	NotifyHealthChanged();
}

void ASkirmishCharacter::OnRep_Health()
{
	NotifyHealthChanged();
	UpdateLabel();

	if (IsDead())
	{
		HandleDeath();
	}
}

void ASkirmishCharacter::UpdateLabel()
{
	if (StatusLabel)
	{
		StatusLabel->SetText(FText::FromString(FString::Printf(TEXT("%.0f HP"), Health)));
	}
}

void ASkirmishCharacter::OnRep_CurrentWeapon()
{
	UE_LOG(LogTemp, Warning, TEXT("[%s] OnRep_CurrentWeapon: %s"), HasAuthority() ? TEXT("Server") : TEXT("Client"), *GetNameSafe(CurrentWeapon));

	AttachWeapon();
}

void ASkirmishCharacter::AttachWeapon()
{
	USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();

	if (!CurrentWeapon || !DisplayMesh)
	{
		return;
	}

	CurrentWeapon->AttachToComponent(DisplayMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocketName);
	CurrentWeapon->NotifyAmmoChanged();
	CurrentWeapon->OnWeaponFired.AddUniqueDynamic(this, &ASkirmishCharacter::PlayFireAnimation);
	CurrentWeapon->OnReloadStarted.AddUniqueDynamic(this, &ASkirmishCharacter::PlayReloadAnimation);

	PlayWeaponMontage(CurrentWeapon->GetEquipMontage());

	// Runs on every machine (OnRep_CurrentWeapon), but only the player holding the weapon hears the swap
	if (CurrentWeapon->GetEquipSound() && IsLocalPlayer())
	{
		UGameplayStatics::SpawnSoundAttached(CurrentWeapon->GetEquipSound(), CurrentWeapon->GetRootComponent());
	}
}

void ASkirmishCharacter::PlayFireAnimation()
{
	if (!CurrentWeapon)
	{
		return;
	}

	PlayWeaponMontage(CurrentWeapon->GetFireMontage());
}

void ASkirmishCharacter::PlayReloadAnimation()
{
	if (!CurrentWeapon)
	{
		return;
	}

	PlayWeaponMontage(CurrentWeapon->GetReloadMontage());
}

void ASkirmishCharacter::PlayWeaponMontage(UAnimMontage* Montage)
{
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!Montage || !CharacterMesh)
	{
		return;
	}

	UAnimInstance* AnimInstance = CharacterMesh->GetAnimInstance();
	if (!AnimInstance)
	{
		return;
	}

	AnimInstance->Montage_Play(Montage);
}

void ASkirmishCharacter::GiveWeapon(TSubclassOf<ASkirmishWeapon> WeaponClass)
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World || !WeaponClass)
	{
		return;
	}

	for (ASkirmishWeapon* Weapon : Weapons)
	{
		if (Weapon && Weapon->GetClass() == WeaponClass)
		{
			Weapon->AddAmmo(Weapon->GetMagazineSize());
			return;
		}
	}

	if (Weapons.Num() >= MaxWeapons && CurrentWeapon)
	{
		Weapons.Remove(CurrentWeapon);
		CurrentWeapon->Destroy();
		CurrentWeapon = nullptr;
	}

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ASkirmishWeapon* NewWeapon = World->SpawnActor<ASkirmishWeapon>(WeaponClass, GetActorTransform(), Params);
	if (!NewWeapon)
	{
		return;
	}

	NewWeapon->OnWeaponHit.AddDynamic(this, &ASkirmishCharacter::HandleWeaponHit);
	NewWeapon->SetActorHiddenInGame(true);

	const int32 Index = Weapons.Add(NewWeapon);
	EquipWeapon(Index);
}

void ASkirmishCharacter::EquipWeapon(int32 Index)
{
	// The client sends the index - always check it
	if (!HasAuthority() || !Weapons.IsValidIndex(Index))
	{
		return;
	}

	ASkirmishWeapon* NewWeapon = Weapons[Index];
	if (!NewWeapon || NewWeapon == CurrentWeapon)
	{
		return;
	}

	// Put the old weapon away
	if (CurrentWeapon)
	{
		CurrentWeapon->CancelReload();
		CurrentWeapon->SetActorHiddenInGame(true);
	}

	CurrentWeapon = NewWeapon;
	CurrentWeapon->SetActorHiddenInGame(false);

	// Remembered on the Player State, so the next life starts with the same weapon
	ASkirmishPlayerState* SkirmishPlayerState = GetPlayerState<ASkirmishPlayerState>();

	if (SkirmishPlayerState)
	{
		SkirmishPlayerState->SetLastWeaponIndex(Index);
	}

	AttachWeapon(); // server does not get OnRep_CurrentWeapon
}

void ASkirmishCharacter::ReceiveWeapon(TSubclassOf<ASkirmishWeapon> WeaponClass)
{
	if (IsDead())
	{
		return;
	}

	GiveWeapon(WeaponClass);
}

void ASkirmishCharacter::CycleWeapon(const FInputActionValue& Value)
{
	const float WheelValue = Value.Get<float>();

	if (FMath::IsNearlyZero(WheelValue) || Weapons.Num() < 2)
	{
		return;
	}

	StopFire();

	// Send which way the player scrolled - the server works out the weapon
	ServerCycleWeapon(WheelValue > 0.f ? 1 : -1);
}

void ASkirmishCharacter::ServerCycleWeapon_Implementation(int8 Step)
{
	if (IsDead() || Weapons.Num() == 0)
	{
		return;
	}

	// Never trust the client : only ever move one weapon at a time
	const int32 SafeStep = Step > 0 ? 1 : -1;
	const int32 CurrentIndex = FMath::Max(Weapons.IndexOfByKey(CurrentWeapon), 0);

	// Wraps around : after the last weapon comes the first
	const int32 NewIndex = (CurrentIndex + SafeStep + Weapons.Num()) % Weapons.Num();

	EquipWeapon(NewIndex);
}

void ASkirmishCharacter::Reload()
{
	if (CurrentWeapon && CurrentWeapon->CanReload())
	{
		StopFire();
		ServerReload();
	}
}

void ASkirmishCharacter::ServerReload_Implementation()
{
	if (IsDead() || !CurrentWeapon)
	{
		return;
	}

	CurrentWeapon->StartReload();
}


void ASkirmishCharacter::HandleDeath()
{
	if (bDeathHandled)
	{
		GetWorldTimerManager().ClearTimer(AutoFireTimer);
		return;
	}

	bDeathHandled = true;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->DisableMovement();
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// No more hits on the body while it falls
	USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();

	if (DisplayMesh)
	{
		DisplayMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		// Fast and from a chosen start, so the fall is quick like Valorant's
		UAnimMontage* DeathMontage = GetDeathMontage();
		USkeletalMeshComponent* CharacterMesh = GetMesh();
		UAnimInstance* AnimInstance = CharacterMesh ? CharacterMesh->GetAnimInstance() : nullptr;

		if (DeathMontage && AnimInstance)
		{
			AnimInstance->Montage_Play(DeathMontage, DeathMontagePlayRate, EMontagePlayReturnType::MontageLength, DeathMontageStartTime);
		}

		// The body vanishes the moment the death animation ends (straight away if there is none)
		const float DeathLength = GetDeathAnimationLength();

		if (DeathLength > 0.f)
		{
			GetWorldTimerManager().SetTimer(VanishTimer, this, &ASkirmishCharacter::VanishBody, DeathLength, false);
		}
		else
		{
			VanishBody();
		}

		// Only the player who died hears it. bIsLocalPlayerCharacter, because the controller may already be gone
		if (DeathSound && (IsLocalPlayer() || bIsLocalPlayerCharacter))
		{
			UGameplayStatics::PlaySoundAtLocation(this, DeathSound, GetActorLocation());
		}
	}

	if (StatusLabel)
	{
		StatusLabel->SetVisibility(false);
	}
}

void ASkirmishCharacter::Destroyed()
{
	if (HasAuthority())
	{
		for (ASkirmishWeapon* Weapon : Weapons)
		{
			if (Weapon)
			{
				Weapon->Destroy();
			}
		}
	}

	Super::Destroyed();
}

bool ASkirmishCharacter::IsLocalPlayer() const
{
	return Controller && Controller->IsLocalPlayerController();
}

void ASkirmishCharacter::FireAt(const FVector& AimTarget, float ExtraSpreadDegrees)
{
	UWorld* World = GetWorld();

	if (!HasAuthority() || !World || IsDead() || !CurrentWeapon || CurrentWeapon->IsReloading())
	{
		return;
	}

	const ASkirmishGameState* SkirmishGameState = World->GetGameState<ASkirmishGameState>();

	if (SkirmishGameState && !SkirmishGameState->CanFire())
	{
		return;
	}

	if (CurrentWeapon->GetAmmo() <= 0)
	{
		CurrentWeapon->StartReload();
		return;
	}

	// Moves the spray pattern on, exactly as for a player
	CurrentWeapon->AddRecoil();

	const FVector PatternDirection = CurrentWeapon->GetShotDirection(AimTarget, false);
	const FVector ShotDirection = FMath::VRandCone(PatternDirection, FMath::DegreesToRadians(ExtraSpreadDegrees));

	CurrentWeapon->FireServerShot(ShotDirection);

	// Shooting gives up the protection, for bots too
	EndSpawnProtection();
}

void ASkirmishCharacter::SetViewedInFirstPerson(bool bNewViewedInFirstPerson)
{
	bViewedInFirstPerson = bNewViewedInFirstPerson;

	// The same switch a player makes with V : cameras and the hidden head, on this screen only
	ApplyCameraMode(bViewedInFirstPerson ? ESkirmishCameraMode::FirstPerson : ESkirmishCameraMode::ThirdPerson);

	// Back to third person : undo the hand steadying, which no longer runs for this character
	if (!bViewedInFirstPerson)
	{
		UpdateHandStabilisation(0.f);
	}
}

bool ASkirmishCharacter::IsFirstPersonOnThisScreen() const
{
	return bViewedInFirstPerson || (IsFirstPerson() && IsLocalPlayer());
}

FRotator ASkirmishCharacter::GetFirstPersonViewRotation() const
{
	return IsLocalPlayer() ? GetControlRotation() : GetBaseAimRotation();
}

void ASkirmishCharacter::VanishBody()
{
	// Its weapon is attached to the body, so it goes too
	USkeletalMeshComponent* DisplayMesh = GetDisplayMesh();

	if (DisplayMesh)
	{
		DisplayMesh->SetVisibility(false, true);
	}

	if (DeathEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, DeathEffect, GetActorLocation());
	}
}

float ASkirmishCharacter::GetDeathAnimationLength() const
{
	const UAnimMontage* DeathMontage = GetDeathMontage();

	if (!DeathMontage)
	{
		return 0.f;
	}

	// Vanish before the blend out, so the body never starts to stand back up. Shorter at a faster play rate
	const float Remaining = DeathMontage->GetPlayLength() - DeathMontageStartTime - DeathMontage->BlendOut.GetBlendTime();
	return FMath::Max(Remaining, 0.f) / FMath::Max(DeathMontagePlayRate, 0.1f);
}

ESkirmishHitDirection ASkirmishCharacter::GetHitDirection(const AActor* DamageCauser) const
{
	if (!DamageCauser)
	{
		return ESkirmishHitDirection::Front;
	}

	const FVector ToCauser = (DamageCauser->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const float Forward = FVector::DotProduct(GetActorForwardVector(), ToCauser);
	const float Right = FVector::DotProduct(GetActorRightVector(), ToCauser);

	if (FMath::Abs(Forward) >= FMath::Abs(Right))
	{
		return Forward >= 0.f ? ESkirmishHitDirection::Front : ESkirmishHitDirection::Back;
	}

	return Right >= 0.f ? ESkirmishHitDirection::Right : ESkirmishHitDirection::Left;
}

void ASkirmishCharacter::ChooseDeathAnimation(const AActor* DamageCauser)
{
	DeathDirection = GetHitDirection(DamageCauser);

	// Picks one of the montages for that direction
	DeathVariant = static_cast<uint8>(FMath::RandRange(0, 255));
}

UAnimMontage* ASkirmishCharacter::GetDeathMontage() const
{
	const TArray<TObjectPtr<UAnimMontage>>* Montages = &FrontDeathMontages;

	switch (DeathDirection)
	{
		case ESkirmishHitDirection::Back:
			Montages = &BackDeathMontages;
			break;
		case ESkirmishHitDirection::Left:
			Montages = &LeftDeathMontages;
			break;
		case ESkirmishHitDirection::Right:
			Montages = &RightDeathMontages;
			break;
		default:
			break;
	}

	if (Montages->Num() == 0)
	{
		return nullptr;
	}

	return (*Montages)[DeathVariant % Montages->Num()];
}

void ASkirmishCharacter::MulticastHitReact_Implementation(ESkirmishHitDirection Direction, bool bHeadshot)
{
	UWorld* World = GetWorld();

	if (!World || GetNetMode() == NM_DedicatedServer || IsDead())
	{
		return;
	}

	// A spray would restart the flinch on every bullet
	if (World->GetTimeSeconds() - LastHitReactTime < HitReactCooldown)
	{
		return;
	}

	LastHitReactTime = World->GetTimeSeconds();

	// Your own first person view : a small camera kick, never a body animation that ruins your aim
	if (IsFirstPersonOnThisScreen())
	{
		APlayerController* PlayerController = Cast<APlayerController>(GetController());

		if (HitReactCameraShake && PlayerController && PlayerController->IsLocalController())
		{
			PlayerController->ClientStartCameraShake(HitReactCameraShake, bHeadshot ? 1.5f : 1.f);
		}

		return;
	}

	const TArray<TObjectPtr<UAnimMontage>>* Montages = &FrontHitReactMontages;

	switch (Direction)
	{
		case ESkirmishHitDirection::Back:
			Montages = &BackHitReactMontages;
			break;
		case ESkirmishHitDirection::Left:
			Montages = &LeftHitReactMontages;
			break;
		case ESkirmishHitDirection::Right:
			Montages = &RightHitReactMontages;
			break;
		default:
			break;
	}

	if (Montages->Num() == 0)
	{
		return;
	}

	USkeletalMeshComponent* CharacterMesh = GetMesh();
	UAnimInstance* AnimInstance = CharacterMesh ? CharacterMesh->GetAnimInstance() : nullptr;

	if (AnimInstance)
	{
		// Its own slot (HitReact), so it never cuts off a reload or a fire montage
		AnimInstance->Montage_Play((*Montages)[FMath::RandRange(0, Montages->Num() - 1)]);
	}
}

void ASkirmishCharacter::SetSkinMesh(USkeletalMesh* NewMesh)
{
	if (!HasAuthority())
	{
		return;
	}

	SkinMesh = NewMesh;
	ApplySkinMesh(); // the server does not get OnRep_SkinMesh
}

void ASkirmishCharacter::OnRep_SkinMesh()
{
	ApplySkinMesh();
}

void ASkirmishCharacter::ApplySkinMesh()
{
	// Same skeleton for every skin, so the Anim Blueprint, sockets, hit boxes and hand steadying all keep working
	if (!SkinMesh || !VisualMesh || VisualMesh->GetSkeletalMeshAsset() == SkinMesh)
	{
		return;
	}

	VisualMesh->SetSkeletalMeshAsset(SkinMesh);

	// The new mesh starts with its own materials and every bone shown : put the skin, outline and first person view back
	ApplySkin();
	ApplyOutline();

	if (IsFirstPersonOnThisScreen())
	{
		ApplyCameraMode(ESkirmishCameraMode::FirstPerson);
	}
}

void ASkirmishCharacter::EquipLastWeapon()
{
	const ASkirmishPlayerState* SkirmishPlayerState = GetPlayerState<ASkirmishPlayerState>();

	if (HasAuthority() && SkirmishPlayerState)
	{
		EquipWeapon(SkirmishPlayerState->GetLastWeaponIndex());
	}
}
