#include "EnvQueryContext_SkirmishBotTarget.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"
#include "AIController.h"

void UEnvQueryContext_SkirmishBotTarget::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
    // The query owner is the bot's pawn (bound to Query Owner in the State Tree)
    APawn* BotPawn = Cast<APawn>(QueryInstance.Owner.Get());
    if (!IsValid(BotPawn))
    {
        return;
    }

    AAIController* AIController = Cast<AAIController>(BotPawn->GetController());
    if (!IsValid(AIController))
    {
        return;
    }

    // Focus Target sets the focus when the bot engages
    AActor* FocusActor = AIController->GetFocusActor();
    if (!IsValid(FocusActor))
    {
        return;
    }

    UEnvQueryItemType_Actor::SetContextHelper(ContextData, FocusActor);
}
