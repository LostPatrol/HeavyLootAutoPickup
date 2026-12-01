// Headless entry point for authoring the Heavy Loot Auto-Pickup Blueprints.
#pragma once

#include "Commandlets/Commandlet.h"
#include "LootAuthorCommandlet.generated.h"

UCLASS()
class ULootAuthorCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    // Generate and validate the Blueprints used by the current build stage.
    int32 Main(const FString& Params) override;
};
