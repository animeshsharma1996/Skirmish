// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "SkirmishTypes.h"
#include "SkirmishPlayerState.generated.h"

class UMaterialInterface;
class USkeletalMesh;

UCLASS()
class SKIRMISH_API ASkirmishPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void SetReady(bool bNewReady);
    bool IsReady() const { return bIsReady; }
    void AddKill() { Kills++; }
    void AddDeath() { Deaths++; }
    void ResetStats() { Kills = 0; Deaths = 0; }
    int32 GetKills() const { return Kills; }
    int32 GetDeaths() const { return Deaths; }
    UMaterialInterface* GetSkinMaterial() const { return SkinMaterial; }
    void SetSkinMaterial(UMaterialInterface* NewMaterial) { SkinMaterial = NewMaterial; }
    void SetTeamIndex(int32 NewTeamIndex) { TeamIndex = NewTeamIndex; }
    int32 GetTeamIndex() const { return TeamIndex; }
    void SetCameraMode(ESkirmishCameraMode NewMode);
    ESkirmishCameraMode GetCameraMode() const { return CameraMode; }
    void SetOutlineColour(const FLinearColor& NewColour) { OutlineColour = NewColour; }
    FLinearColor GetOutlineColour() const { return OutlineColour; }

    /** Server only : the weapon this player held last, equipped again on respawn */
    void SetLastWeaponIndex(int32 NewIndex) { LastWeaponIndex = NewIndex; }
    int32 GetLastWeaponIndex() const { return LastWeaponIndex; }

    /** Server only : this player's skin for the whole match. The character replicates it */
    void SetSkinMesh(USkeletalMesh* NewMesh) { SkinMesh = NewMesh; }
    USkeletalMesh* GetSkinMesh() const { return SkinMesh; }

protected:
    /** Only the server needs it : the character replicates the colour */
    FLinearColor OutlineColour = FLinearColor::Transparent;

    int32 LastWeaponIndex = 0;

    UPROPERTY()
    TObjectPtr<USkeletalMesh> SkinMesh;

    /** Set locally straight away, then sent to the server so other players see the right pose */
    UPROPERTY(Replicated)
    ESkirmishCameraMode CameraMode = ESkirmishCameraMode::ThirdPerson;

    UFUNCTION(Server, Reliable)
    void ServerSetCameraMode(ESkirmishCameraMode NewMode);

    UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Score")
    int32 Kills = 0;

    UPROPERTY(Replicated, VisibleAnywhere, BlueprintReadOnly, Category = "Score")
    int32 Deaths = 0;

    UPROPERTY(Replicated)
    TObjectPtr<UMaterialInterface> SkinMaterial;

    UPROPERTY(ReplicatedUsing = OnRep_IsReady, BlueprintReadOnly, Category = "Lobby")
    bool bIsReady = false;

    UPROPERTY(Replicated, BlueprintReadOnly, Category = "Team")
    int32 TeamIndex = INDEX_NONE;

    UFUNCTION()
    void OnRep_IsReady();

    void HandleReadyChanged();
};
