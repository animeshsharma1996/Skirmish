#include "Animation/AnimNotify_SkirmishFootstep.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/GameplayStatics.h"

void UAnimNotify_SkirmishFootstep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::Notify(MeshComp, Animation, EventReference);

    if (!MeshComp || !Sound)
    {
        return;
    }

    // Servers have no speakers
    if (MeshComp->GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    // Only the movement component is asked, so this works for any pawn and never casts to the character
    const APawn* OwnerPawn = Cast<APawn>(MeshComp->GetOwner());
    const UPawnMovementComponent* MovementComponent = OwnerPawn ? OwnerPawn->GetMovementComponent() : nullptr;

    if (MovementComponent)
    {
        const bool bCrouching = MovementComponent->IsCrouching();
        const bool bWalking = OwnerPawn->GetVelocity().Size2D() < SilentBelowSpeed;

        // Walking and crouching are silent
        if (bCrouching || bWalking)
        {
            return;
        }
    }

    UGameplayStatics::PlaySoundAtLocation(MeshComp, Sound, MeshComp->GetComponentLocation(), VolumeMultiplier);
}

FString UAnimNotify_SkirmishFootstep::GetNotifyName_Implementation() const
{
    return TEXT("Skirmish Footstep");
}
