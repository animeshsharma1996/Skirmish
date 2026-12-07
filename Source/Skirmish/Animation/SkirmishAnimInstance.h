// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "SkirmishAnimInstance.generated.h"

class IWeaponHolder;
class UBlendSpace;

UCLASS()
class SKIRMISH_API USkirmishAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
    void TriggerRecoil();

protected:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    FVector Velocity = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    float AimOffsetPitch = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    float GroundSpeed = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    float Direction = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    bool bShouldMove = false;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    bool bIsFalling = false;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    bool bIsCrouching = false;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    float AimPitch = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    bool bIsAiming = false;

    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    bool bHasWeapon = false;

    /** In first person the upper body holds still and only the legs move, like Valorant - on your own screen only */
    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    bool bIsFirstPerson = false;

    /** How strongly the upper body holds its aim pose over the movement clips. Use it as the
     *  Layered blend per bone's blend weight. 1 in first person. In third person : Third Person Hold Weight,
     *  or 0 while moving when Skirmish.NaturalThirdPersonMovement is 1, so the gun and hands swing with the steps */
    UPROPERTY(BlueprintReadOnly, Category = "Skirmish")
    float UpperBodyHoldWeight = 1.f;

    UPROPERTY(EditDefaultsOnly, Category = "Skirmish")
    float ThirdPersonHoldWeight = 0.7f;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon Animation")
    TObjectPtr<UBlendSpace> DefaultMovementBlendSpace; /** Used when the weapon does not set its own */

    UPROPERTY(EditDefaultsOnly, Category = "Weapon Animation")
    TObjectPtr<UBlendSpace> DefaultAimOffset;

    UPROPERTY(EditDefaultsOnly, Category = "Weapon Animation")
    TObjectPtr<UBlendSpace> DefaultCrouchBlendSpace;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon Animation")
    TObjectPtr<UBlendSpace> CrouchBlendSpace;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon Animation")
    TObjectPtr<UBlendSpace> MovementBlendSpace;

    /** What the locomotion states play : the crouch Blend Space while crouched, the movement one otherwise */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon Animation")
    TObjectPtr<UBlendSpace> LocomotionBlendSpace;

    UPROPERTY(BlueprintReadOnly, Category = "Weapon Animation")
    TObjectPtr<UBlendSpace> AimOffset;

    UPROPERTY(BlueprintReadOnly, Category = "Hand IK")
    FTransform LeftHandTransform; /** Where the left hand goes, relative to the right hand */

    UPROPERTY(BlueprintReadOnly, Category = "Hand IK")
    float LeftHandIKAlpha = 0.f;

    void UpdateWeaponAnimation(const IWeaponHolder* WeaponHolder);
    void UpdateHandIK(const IWeaponHolder* WeaponHolder, float DeltaSeconds);

private:
    UPROPERTY()
    TObjectPtr<APawn> OwnerPawn;
};
