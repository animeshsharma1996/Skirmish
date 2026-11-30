#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryContext.h"
#include "EnvQueryContext_SkirmishBotTarget.generated.h"

// The actor the SkirmishBot is focusing on - its current target
UCLASS()
class AIFORGAMES_API UEnvQueryContext_SkirmishBotTarget : public UEnvQueryContext
{
    GENERATED_BODY()

public:
    virtual void ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const override;
};
