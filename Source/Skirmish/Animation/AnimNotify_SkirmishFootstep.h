#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_SkirmishFootstep.generated.h"

class USoundBase;

/** A footstep that stays silent when the character walks (Shift) or crouches, like Valorant */
UCLASS(meta = (DisplayName = "Skirmish Footstep"))
class SKIRMISH_API UAnimNotify_SkirmishFootstep : public UAnimNotify
{
    GENERATED_BODY()

public:
    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

protected:
    UPROPERTY(EditAnywhere, Category = "Footstep")
    TObjectPtr<USoundBase> Sound;

    UPROPERTY(EditAnywhere, Category = "Footstep")
    float VolumeMultiplier = 1.f;

    /** Slower than this is walking : no sound. Between Shift walk (250) and running (500) */
    UPROPERTY(EditAnywhere, Category = "Footstep")
    float SilentBelowSpeed = 300.f;
};
