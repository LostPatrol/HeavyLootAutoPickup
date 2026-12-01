// Editor-only declarations for reflected stock resource and player interfaces.
#pragma once

#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameMode.h"
#include "GameFramework/GameState.h"
#include "GameFramework/PlayerState.h"
#include "LootStockTypes.generated.h"

UCLASS(BlueprintType)
class UResourceData : public UDataAsset
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class APlayerCharacter : public ACharacter
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class UCarriableComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Stock carrier while the original item is being held.
    UPROPERTY(BlueprintReadOnly)
    APlayerCharacter* CarriedBy = nullptr;
};

UCLASS(BlueprintType)
class ACarriableItem : public AActor
{
    GENERATED_BODY()

public:
    // Strict carryables go to their mission-specific sink.
    UPROPERTY(BlueprintReadOnly)
    bool StrictDeposit = false;

    // Dispatch to the original Blueprint reward callback after native inventory deposit.
    UFUNCTION(BlueprintCallable, BlueprintImplementableEvent)
    void Receive_OnDeposited(APlayerCharacter* fromPlayer, AActor* toActor);
};

UCLASS(BlueprintType)
class AGem : public ACarriableItem
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly)
    UResourceData* ResourceType = nullptr;

    UPROPERTY(BlueprintReadWrite)
    float ResourceAmount = 0.0f;

    // Query the original dig-free state on embedded carryables.
    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool GetHasBeenReleased() { return false; }
};

UCLASS(BlueprintType)
class ABasicThrowableItem : public ACarriableItem
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class ABasicDepositableItem : public ABasicThrowableItem
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly)
    UResourceData* DepositableResource = nullptr;
};

UCLASS(BlueprintType)
class UUsableComponentBase : public UActorComponent
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class UResourceBank : public UUsableComponentBase
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class UCharacterUseComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Use the same active interaction the game reports for stock deposits.
    UFUNCTION(BlueprintCallable, BlueprintPure)
    UUsableComponentBase* GetActiveUsable() { return nullptr; }
};

UCLASS(BlueprintType)
class UPawnStat : public UDataAsset
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class UPawnStatsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Read the active value of the original armor and perk capacity stat.
    UFUNCTION(BlueprintCallable, BlueprintPure)
    float GetStatValue(UPawnStat* Stat) const { return 0.0f; }
};

class UCappedResource;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FResourceChangedSignature, UCappedResource*, Resource, float, amount);

UCLASS(BlueprintType)
class UCappedResource : public UObject
{
    GENERATED_BODY()

public:
    // Observe native deposits synchronously before a departing pawn loses its bank context.
    UPROPERTY(BlueprintAssignable)
    FResourceChangedSignature OnChanged;

    // Team top-ups target the same original material as the personal row.
    UPROPERTY(BlueprintReadOnly)
    UResourceData* Data = nullptr;

    UPROPERTY(BlueprintReadOnly)
    float currentAmount = 0.0f;

    UPROPERTY(BlueprintReadWrite)
    float MaxAmount = 0.0f;

    // Emit the native inventory credit call for the isolated test.
    UFUNCTION(BlueprintCallable)
    float Add(float Amount) { return 0.0f; }

    // Emit the native inventory removal call for the isolated test.
    UFUNCTION(BlueprintCallable)
    float Deduct(float Amount) { return 0.0f; }
};

UCLASS(BlueprintType)
class UResourcesComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly)
    float ResourceCap = 0.0f;

    // Resolve or initialize the original entry for one resource asset.
    UFUNCTION(BlueprintCallable)
    UCappedResource* GetResource(UResourceData* Data, bool createIfAmountIsZero) { return nullptr; }
};

UCLASS(BlueprintType)
class UPlayerResourceComponent : public UResourcesComponent
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class UTeamResourcesComponent : public UResourcesComponent
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class AFSDPlayerState : public APlayerState
{
    GENERATED_BODY()

public:
    // Resolve the inventory owned by the stock session state.
    UFUNCTION(BlueprintCallable, BlueprintPure)
    UPlayerResourceComponent* GetPlayerResourceComponent() { return nullptr; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPlayerDelegate, AFSDPlayerState*, PlayerState);

UCLASS(BlueprintType)
class AFSDGameState : public AGameState
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly)
    UTeamResourcesComponent* TeamResources = nullptr;

    UPROPERTY(BlueprintAssignable)
    FPlayerDelegate OnPlayerLeave;

    UPROPERTY(BlueprintAssignable)
    FPlayerDelegate OnPlayerJoined;
};

UCLASS(BlueprintType)
class AResourcePouch : public AActor
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class UGeneratedMission : public UObject
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class UFSDGameInstance : public UGameInstance
{
    GENERATED_BODY()

public:
    // Read the mission chosen through the stock Space Rig UI.
    UFUNCTION(BlueprintCallable, BlueprintPure)
    UGeneratedMission* GetGeneratedMission() { return nullptr; }
};

UCLASS(BlueprintType)
class AFSDGameModeSpaceRig : public AGameMode
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class AResourceChunk : public AActor
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadWrite)
    float ResourceAmount = 0.0f;

    UPROPERTY(BlueprintReadWrite)
    UResourceData* ResourceData = nullptr;

    UPROPERTY(BlueprintReadOnly)
    bool CanBeCollected = false;

    UPROPERTY(BlueprintReadOnly)
    bool CanBeCollectedNormally = false;

    // Open the same native collection gate used by scattered mineral chunks.
    UFUNCTION(BlueprintCallable)
    void SetCollectOpen() {}

    // Read the type that the native pickup logic will credit.
    UFUNCTION(BlueprintCallable, BlueprintPure)
    UResourceData* GetResourceData() { return nullptr; }

    // Read the chunk's current resource payload.
    UFUNCTION(BlueprintCallable, BlueprintPure)
    float GetResourceAmount() { return 0.0f; }
};
