// Generate the cooked pickup mod, Mod Hub page and standalone diagnostic Blueprints.
#include "LootAuthorCommandlet.h"
#include "LootStockTypes.h"

#include "AssetRegistry/AssetRegistryState.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/BoxComponent.h"
#include "Components/CheckBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/PrimitiveComponent.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Blueprint.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameMode.h"
#include "GameFramework/SaveGame.h"
#include "HAL/FileManager.h"
#include "K2Node_CallFunction.h"
#include "K2Node_AddDelegate.h"
#include "K2Node_CallArrayFunction.h"
#include "K2Node_CallParentFunction.h"
#include "K2Node_ClassDynamicCast.h"
#include "K2Node_ComponentBoundEvent.h"
#include "K2Node_CreateDelegate.h"
#include "K2Node_CustomEvent.h"
#include "K2Node_DynamicCast.h"
#include "K2Node_Event.h"
#include "K2Node_ExecutionSequence.h"
#include "K2Node_FunctionEntry.h"
#include "K2Node_FunctionResult.h"
#include "K2Node_IfThenElse.h"
#include "K2Node_InputKey.h"
#include "K2Node_MakeArray.h"
#include "K2Node_MacroInstance.h"
#include "K2Node_Self.h"
#include "K2Node_VariableGet.h"
#include "K2Node_VariableSet.h"
#include "Kismet/BlueprintMapLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetArrayLibrary.h"
#include "Kismet/KismetGuidLibrary.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetStringLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/KismetTextLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FSD, "FSD");

namespace
{
// This directory is cooked only for the isolated Shipping probe.
constexpr TCHAR ProbeMount[] = TEXT("/Game/LargeLootProbe/");
// Keep handoff assets separate from experimental maps and startup helpers.
constexpr TCHAR ManualMount[] = TEXT("/Game/LargeLootPickupProbe/");
// MintCat loads this owned mount independently of the diagnostic packages.
constexpr TCHAR BetaMount[] = TEXT("/Game/LargeLootPickupBeta/");
// The production initializer contains no probe classes or save-slot logging.
constexpr TCHAR ReleaseMount[] = TEXT("/Game/HeavyLootAutoPickup/");
constexpr TCHAR ProbeMap[] = TEXT("LargeLootProbeMap");
constexpr TCHAR StockPlayer[] = TEXT("/Game/Character/BP_DrillerCharacter.BP_DrillerCharacter_C");
constexpr TCHAR StockChunk[] = TEXT("/Game/GameElements/Resources/Veins/ResourceChunks/BP_NitraChunk.BP_NitraChunk_C");
constexpr TCHAR AquarqData[] = TEXT("/Game/GameElements/Resources/Embedded/Gems/RES_EMBED_Aquarq.RES_EMBED_Aquarq");
constexpr TCHAR NitraData[] = TEXT("/Game/GameElements/Resources/Veins/RES_VEIN_Nitra.RES_VEIN_Nitra");

// Resolve a pin while identifying malformed authoring references.
UEdGraphPin* Pin(UEdGraphNode* Node, const TCHAR* Name)
{
    auto* Result = Node->FindPin(FName(Name));
    checkf(Result, TEXT("Missing pin %s on %s"), Name, *Node->GetName());
    return Result;
}

// Let the K2 schema resolve and verify compatible connections.
void Wire(UEdGraphPin* Value, UEdGraphPin* Input)
{
    checkf(GetDefault<UEdGraphSchema_K2>()->TryCreateConnection(Value, Input), TEXT("Cannot wire %s to %s"),
        *Value->PinName.ToString(), *Input->PinName.ToString());
}

// Connect an output to a named input.
void Wire(UEdGraphPin* Value, UEdGraphNode* Node, const TCHAR* Name)
{
    Wire(Value, Pin(Node, Name));
}

// Allocate a node and place it on the reproducible authoring grid.
template<class T> T* Node(UEdGraph* Graph)
{
    auto* Result = NewObject<T>(Graph);
    Graph->AddNode(Result, false, false);
    Result->CreateNewGuid();
    Result->NodePosX = (Graph->Nodes.Num() % 7) * 340;
    Result->NodePosY = (Graph->Nodes.Num() / 7) * 240;
    return Result;
}

// Call a stock function using its reflected owner and name.
UK2Node_CallFunction* Call(UEdGraph* Graph, UClass* Class, const TCHAR* Name, UEdGraphPin* Exec = nullptr)
{
    const auto* Function = Class->FindFunctionByName(Name);
    checkf(Function, TEXT("Missing function %s.%s"), *Class->GetName(), Name);
    auto* Result = Node<UK2Node_CallFunction>(Graph);
    Result->SetFromFunction(Function);
    Result->AllocateDefaultPins();
    if (Exec) { Wire(Exec, Result, TEXT("execute")); }
    return Result;
}

// Cast runtime assets and actors without bringing them into the editor project.
UEdGraphPin* CastObject(UEdGraph* Graph, UEdGraphPin* Object, UClass* Class)
{
    auto* Result = Node<UK2Node_DynamicCast>(Graph);
    Result->TargetType = Class;
    Result->SetPurity(true);
    Result->AllocateDefaultPins();
    Wire(Object, Result->GetCastSourcePin());
    return Result->GetCastResultPin();
}

// Read a stock field through the generated Blueprint's property reference.
UEdGraphPin* Read(UEdGraph* Graph, UClass* Class, const TCHAR* Name, UEdGraphPin* Target)
{
    auto* Result = Node<UK2Node_VariableGet>(Graph);
    Result->VariableReference.SetExternalMember(Name, Class);
    Result->AllocateDefaultPins();
    Wire(Target, Result, TEXT("self"));
    return Pin(Result, Name);
}

// Set a stock field through the generated Blueprint's property reference.
UEdGraphPin* Set(UEdGraph* Graph, UEdGraphPin* Exec, UClass* Class, const TCHAR* Name, UEdGraphPin* Target,
    UEdGraphPin* Value, const TCHAR* Default = nullptr)
{
    auto* Result = Node<UK2Node_VariableSet>(Graph);
    Result->VariableReference.SetExternalMember(Name, Class);
    Result->AllocateDefaultPins();
    Wire(Exec, Result, TEXT("execute"));
    Wire(Target, Result, TEXT("self"));
    if (Value) { Wire(Value, Result, Name); }
    if (Default) { Pin(Result, Name)->DefaultValue = Default; }
    return Pin(Result, TEXT("then"));
}

// Embed a soft game path and resolve it only in the Shipping process.
UK2Node_CallFunction* Load(UEdGraph* Graph, UEdGraphPin* Exec, const TCHAR* Path, bool bClass)
{
    auto* SoftPath = Call(Graph, UKismetSystemLibrary::StaticClass(), bClass ? TEXT("MakeSoftClassPath") : TEXT("MakeSoftObjectPath"));
    Pin(SoftPath, TEXT("PathString"))->DefaultValue = Path;
    auto* SoftReference = Call(Graph, UKismetSystemLibrary::StaticClass(), bClass
        ? TEXT("Conv_SoftClassPathToSoftClassRef") : TEXT("Conv_SoftObjPathToSoftObjRef"));
    Wire(Pin(SoftPath, TEXT("ReturnValue")), SoftReference, bClass ? TEXT("SoftClassPath") : TEXT("SoftObjectPath"));
    auto* Resolve = Call(Graph, UKismetSystemLibrary::StaticClass(), bClass ? TEXT("LoadClassAsset_Blocking") : TEXT("LoadAsset_Blocking"), Exec);
    Wire(Pin(SoftReference, TEXT("ReturnValue")), Resolve, bClass ? TEXT("AssetClass") : TEXT("Asset"));
    return Resolve;
}

// Give the original spawn functions a real by-reference transform pin.
UEdGraphPin* LocationTransform(UEdGraph* Graph, const TCHAR* X, const TCHAR* Z, UEdGraphPin* Origin = nullptr)
{
    auto* Vector = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("MakeVector"));
    Pin(Vector, TEXT("X"))->DefaultValue = X;
    Pin(Vector, TEXT("Z"))->DefaultValue = Z;
    auto* Transform = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("MakeTransform"));
    auto* Location = Pin(Vector, TEXT("ReturnValue"));
    if (Origin)
    {
        auto* Offset = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"));
        Wire(Origin, Offset, TEXT("A"));
        Wire(Location, Offset, TEXT("B"));
        Location = Pin(Offset, TEXT("ReturnValue"));
    }
    Wire(Location, Transform, TEXT("Location"));
    return Pin(Transform, TEXT("ReturnValue"));
}

// Begin spawning an original replicated gameplay class.
UK2Node_CallFunction* Spawn(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Class, UEdGraphPin* Transform)
{
    auto* Cast = Node<UK2Node_ClassDynamicCast>(Graph);
    Cast->TargetType = AActor::StaticClass();
    Cast->SetPurity(true);
    Cast->AllocateDefaultPins();
    Wire(Class, Cast->GetCastSourcePin());
    auto* Result = Call(Graph, UGameplayStatics::StaticClass(), TEXT("BeginDeferredActorSpawnFromClass"), Exec);
    Wire(Cast->GetCastResultPin(), Result, TEXT("ActorClass"));
    Wire(Transform, Result, TEXT("SpawnTransform"));
    Pin(Result, TEXT("CollisionHandlingOverride"))->DefaultValue = TEXT("AlwaysSpawn");
    return Result;
}

// Complete native spawn and retain the original class and construction script.
UK2Node_CallFunction* Finish(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Actor, UEdGraphPin* Transform)
{
    auto* Result = Call(Graph, UGameplayStatics::StaticClass(), TEXT("FinishSpawningActor"), Exec);
    Wire(Actor, Result, TEXT("Actor"));
    Wire(Transform, Result, TEXT("SpawnTransform"));
    return Result;
}

// Let original overlap, replication and native pickup animation finish.
UEdGraphPin* Delay(UEdGraph* Graph, UEdGraphPin* Exec, const TCHAR* Seconds)
{
    auto* Result = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("Delay"), Exec);
    Pin(Result, TEXT("Duration"))->DefaultValue = Seconds;
    return Pin(Result, TEXT("then"));
}

// Save a named receipt because regular logs may be stripped from Shipping.
UEdGraphPin* Mark(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Save, const TCHAR* Name, UEdGraphPin* Number = nullptr)
{
    auto* Result = Call(Graph, UGameplayStatics::StaticClass(), TEXT("SaveGameToSlot"), Exec);
    Wire(Save, Result, TEXT("SaveGameObject"));
    Pin(Result, TEXT("SlotName"))->DefaultValue = Name;
    if (Number)
    {
        auto* String = Call(Graph, UKismetStringLibrary::StaticClass(), TEXT("Conv_FloatToString"));
        Wire(Number, String, TEXT("InFloat"));
        auto* Join = Call(Graph, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"));
        Pin(Join, TEXT("A"))->DefaultValue = Name;
        Wire(Pin(String, TEXT("ReturnValue")), Join, TEXT("B"));
        Wire(Pin(Join, TEXT("ReturnValue")), Result, TEXT("SlotName"));
    }
    return Pin(Result, TEXT("then"));
}

// Encode a true or false test observation in the same receipt format as quantities.
UEdGraphPin* MarkFlag(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Save, const TCHAR* Name, UEdGraphPin* Flag)
{
    auto* Choice = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"));
    Pin(Choice, TEXT("A"))->DefaultValue = TEXT("1.0");
    Pin(Choice, TEXT("B"))->DefaultValue = TEXT("0.0");
    Wire(Flag, Choice, TEXT("bPickA"));
    return Mark(Graph, Exec, Save, Name, Pin(Choice, TEXT("ReturnValue")));
}

// Find or create the canonical inventory entry for a ResourceData asset.
UK2Node_CallFunction* Resource(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Inventory, UEdGraphPin* Data)
{
    auto* Result = Call(Graph, UResourcesComponent::StaticClass(), TEXT("GetResource"), Exec);
    Wire(Inventory, Result, TEXT("self"));
    Wire(Data, Result, TEXT("Data"));
    Pin(Result, TEXT("createIfAmountIsZero"))->DefaultValue = TEXT("true");
    return Result;
}

// Save an asset to the project only after Blueprint compilation succeeds.
void Save(UObject* Object, const FString& Extension)
{
    if (auto* Blueprint = Cast<UBlueprint>(Object))
    {
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        checkf(Blueprint->Status != BS_Error, TEXT("Blueprint failed: %s"), *Blueprint->GetName());
    }
    const FString Path = FPackageName::LongPackageNameToFilename(Object->GetOutermost()->GetName(), Extension);
    check(UPackage::SavePackage(Object->GetOutermost(), Object, RF_Public | RF_Standalone, *Path, GError, nullptr,
        false, true, SAVE_NoError));
}

// Create a test-only Blueprint with an explicit package and original parent type.
UBlueprint* MakeBlueprint(UClass* Parent, const FString& Package, const TCHAR* Name)
{
    return FKismetEditorUtilities::CreateBlueprint(Parent, CreatePackage(*Package), Name, BPTYPE_Normal,
        UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
}

// Create a stock event override on a generated Blueprint.
UK2Node_Event* Override(UEdGraph* Graph, UClass* Owner, const TCHAR* Name)
{
    auto* Event = Node<UK2Node_Event>(Graph);
    Event->EventReference.SetExternalMember(Name, Owner);
    Event->bOverrideFunction = true;
    Event->AllocateDefaultPins();
    return Event;
}

// Let the isolated Space Rig start a mission selected through the normal solo UI.
UBlueprint* MakeRigProbe()
{
    auto* Mode = MakeBlueprint(AFSDGameModeSpaceRig::StaticClass(), TEXT("/Game/Game/SpaceRig/BP_SpaceRig_GamemOde"),
        TEXT("BP_SpaceRig_Gamemode"));
    auto* LaunchGraph = FBlueprintEditorUtils::CreateNewGraph(Mode, TEXT("InstantlyStartMission"),
        UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
    FBlueprintEditorUtils::AddFunctionGraph(Mode, LaunchGraph, true, static_cast<UClass*>(nullptr));
    Save(Mode, FPackageName::GetAssetPackageExtension());

    auto* Rig = MakeBlueprint(AActor::StaticClass(), FString(ProbeMount) + TEXT("InitSpacerig"), TEXT("InitSpacerig"));
    auto* Graph = Rig->UbergraphPages[0];
    auto* Begin = Override(Graph, AActor::StaticClass(), TEXT("ReceiveBeginPlay"));
    auto* Poll = Node<UK2Node_CustomEvent>(Graph);
    Poll->CustomFunctionName = TEXT("PollSelectedMission");
    Poll->AllocateDefaultPins();
    auto* Self = Node<UK2Node_Self>(Graph);
    Self->AllocateDefaultPins();

    // The timer is owned by this test actor and ends when the normal level travel destroys it.
    auto* Watch = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), Pin(Begin, TEXT("then")));
    Wire(Pin(Self, TEXT("self")), Watch, TEXT("Object"));
    Pin(Watch, TEXT("FunctionName"))->DefaultValue = TEXT("PollSelectedMission");
    Pin(Watch, TEXT("Time"))->DefaultValue = TEXT("1.0");
    Pin(Watch, TEXT("bLooping"))->DefaultValue = TEXT("true");

    auto* ReadInstance = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetGameInstance"));
    auto* Instance = CastObject(Graph, Pin(ReadInstance, TEXT("ReturnValue")), UFSDGameInstance::StaticClass());
    auto* Current = Call(Graph, UFSDGameInstance::StaticClass(), TEXT("GetGeneratedMission"));
    Wire(Instance, Current, TEXT("self"));
    auto* Selected = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"));
    Wire(Pin(Current, TEXT("ReturnValue")), Selected, TEXT("Object"));
    auto* ShouldStart = Node<UK2Node_IfThenElse>(Graph);
    ShouldStart->AllocateDefaultPins();
    Wire(Pin(Poll, TEXT("then")), ShouldStart, TEXT("execute"));
    Wire(Pin(Selected, TEXT("ReturnValue")), ShouldStart, TEXT("Condition"));

    auto* Clear = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), Pin(ShouldStart, TEXT("then")));
    Wire(Pin(Self, TEXT("self")), Clear, TEXT("Object"));
    Pin(Clear, TEXT("FunctionName"))->DefaultValue = TEXT("PollSelectedMission");
    auto* GameMode = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetGameMode"));
    auto* Travel = Call(Graph, Mode->GeneratedClass, TEXT("InstantlyStartMission"), Pin(Clear, TEXT("then")));
    Wire(CastObject(Graph, Pin(GameMode, TEXT("ReturnValue")), Mode->GeneratedClass), Travel, TEXT("self"));
    return Rig;
}

// Keep the mod registry limited to packages actually delivered with the probe.
bool WriteProbeRegistry(const FString& Input, const FString& Output, bool bManual, bool bBeta, bool bRelease)
{
    TUniquePtr<FArchive> Source(IFileManager::Get().CreateFileReader(*Input));
    FAssetRegistryState Registry;
    if (!Source || !Registry.Load(*Source)) { return false; }
    const FString Mount = bRelease ? ReleaseMount : bBeta ? BetaMount : bManual ? ManualMount : ProbeMount;
    TSet<FName> Packages{FName(*(Mount + TEXT("InitCave")))};
    if (bRelease)
    {
        for (const auto* Name : {TEXT("InitSpacerig"), TEXT("SG_LootSettings"), TEXT("BP_LootHub"), TEXT("WBP_LootSettings")})
        {
            Packages.Add(FName(*(Mount + Name)));
        }
    }
    else { Packages.Add(FName(*(Mount + TEXT("SG_Probe")))); }
    if (!bManual && !bBeta && !bRelease) { Packages.Add(TEXT("/Game/LargeLootProbe/InitSpacerig")); }
    FAssetRegistrySerializationOptions Options;
    Options.bSerializeAssetRegistry = true;
    Options.bSerializePackageData = true;
    Registry.PruneAssetData(Packages, {}, Options);
    TUniquePtr<FArchive> Destination(IFileManager::Get().CreateFileWriter(*Output));
    return Destination && Registry.GetNumAssets() >= Packages.Num() && Registry.Save(*Destination, Options);
}

// Test native pickup of a redirected chunk after verifying the original inventory interfaces.
UBlueprint* MakeProbe(UClass* SaveClass, bool bDirectInventory, bool bNativeMission)
{
    const TCHAR* ClassName = bNativeMission ? TEXT("InitCave") : TEXT("BP_Probe");
    auto* Blueprint = MakeBlueprint(AActor::StaticClass(), FString(ProbeMount) + ClassName, ClassName);
    auto* Graph = FBlueprintEditorUtils::CreateNewGraph(Blueprint, TEXT("Probe"), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
    FBlueprintEditorUtils::AddUbergraphPage(Blueprint, Graph);
    auto* Begin = Node<UK2Node_Event>(Graph);
    Begin->EventReference.SetExternalMember(TEXT("ReceiveBeginPlay"), AActor::StaticClass());
    Begin->bOverrideFunction = true;
    Begin->AllocateDefaultPins();

    auto* Slot = Call(Graph, UGameplayStatics::StaticClass(), TEXT("CreateSaveGameObject"), Pin(Begin, TEXT("then")));
    Pin(Slot, TEXT("SaveGameClass"))->DefaultObject = SaveClass;
    auto* SaveObject = Pin(Slot, TEXT("ReturnValue"));
    auto* Boot = Mark(Graph, Pin(Slot, TEXT("then")), SaveObject, TEXT("LLP_01_Boot"));
    auto* Controller = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetPlayerController"));
    auto* ControllerState = Read(Graph, AController::StaticClass(), TEXT("PlayerState"), Pin(Controller, TEXT("ReturnValue")));
    auto* State = CastObject(Graph, ControllerState, AFSDPlayerState::StaticClass());
    auto* GetInventory = Call(Graph, AFSDPlayerState::StaticClass(), TEXT("GetPlayerResourceComponent"));
    Wire(State, GetInventory, TEXT("self"));
    auto* Inventory = Pin(GetInventory, TEXT("ReturnValue"));
    auto* Start = Mark(Graph, Delay(Graph, Boot, bNativeMission ? TEXT("12.0") : TEXT("1.0")), SaveObject, TEXT("LLP_02_Cap_"),
        Read(Graph, UResourcesComponent::StaticClass(), TEXT("ResourceCap"), Inventory));
    if (bDirectInventory || bNativeMission)
    {
        // The inventory transaction needs the original game state, but no world pawn.
        auto* Nitra = Load(Graph, Start, NitraData, false);
        auto* Loaded = Mark(Graph, Pin(Nitra, TEXT("then")), SaveObject, TEXT("LLP_02_StockResourceLoaded"));
        auto* NitraEntry = Resource(Graph, Loaded, Inventory,
            CastObject(Graph, Pin(Nitra, TEXT("ReturnValue")), UResourceData::StaticClass()));
        auto* NativeNitra = Pin(NitraEntry, TEXT("ReturnValue"));
        auto* Resolved = Mark(Graph, Pin(NitraEntry, TEXT("then")), SaveObject, TEXT("LLP_02_StockResourceEntry_"),
            Read(Graph, UCappedResource::StaticClass(), TEXT("MaxAmount"), NativeNitra));
        auto* Add = Call(Graph, UCappedResource::StaticClass(), TEXT("Add"), Resolved);
        Wire(NativeNitra, Add, TEXT("self"));
        Pin(Add, TEXT("Amount"))->DefaultValue = TEXT("7.0");
        Start = Mark(Graph, Pin(Add, TEXT("then")), SaveObject, bDirectInventory ? TEXT("LLP_04_Nitra_") : TEXT("LLP_02_NitraControl_"),
            Read(Graph, UCappedResource::StaticClass(), TEXT("currentAmount"), NativeNitra));
        if (bDirectInventory) { return Blueprint; }
    }
    UEdGraphPin* Pawn;
    UEdGraphPin* SpawnOrigin = nullptr;
    if (bNativeMission)
    {
        auto* ControlledPawn = Call(Graph, AController::StaticClass(), TEXT("K2_GetPawn"));
        Wire(Pin(Controller, TEXT("ReturnValue")), ControlledPawn, TEXT("self"));
        Pawn = Pin(ControlledPawn, TEXT("ReturnValue"));
        auto* Position = Call(Graph, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
        Wire(Pawn, Position, TEXT("self"));
        SpawnOrigin = Pin(Position, TEXT("ReturnValue"));
    }
    else
    {
        auto* Player = Load(Graph, Start, StockPlayer, true);
        auto* PlayerTransform = LocationTransform(Graph, TEXT("0.0"), TEXT("94.0"));
        auto* PlayerSpawn = Spawn(Graph, Pin(Player, TEXT("then")), Pin(Player, TEXT("ReturnValue")), PlayerTransform);
        auto* PawnFinish = Finish(Graph, Pin(PlayerSpawn, TEXT("then")), Pin(PlayerSpawn, TEXT("ReturnValue")), PlayerTransform);
        Pawn = CastObject(Graph, Pin(PawnFinish, TEXT("ReturnValue")), APawn::StaticClass());
        // Only the synthetic map needs to attach a state to its unpossessed pawn.
        auto* Ready = Mark(Graph, Pin(PawnFinish, TEXT("then")), SaveObject, TEXT("LLP_01_PawnSpawned"));
        auto* SetState = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("SetObjectPropertyByName"), Ready);
        Wire(Pawn, SetState, TEXT("Object"));
        Pin(SetState, TEXT("PropertyName"))->DefaultValue = TEXT("PlayerState");
        Wire(ControllerState, SetState, TEXT("Value"));
        Start = Mark(Graph, Pin(SetState, TEXT("then")), SaveObject, TEXT("LLP_01_StateAttached"));
    }

    auto* TargetData = Load(Graph, Start, AquarqData, false);
    auto* Aquarq = CastObject(Graph, Pin(TargetData, TEXT("ReturnValue")), UResourceData::StaticClass());
    auto* Class = Load(Graph, Pin(TargetData, TEXT("then")), StockChunk, true);
    auto* IsData = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"));
    Wire(Aquarq, IsData, TEXT("Object"));
    auto* LoadedData = MarkFlag(Graph, Pin(Class, TEXT("then")), SaveObject, TEXT("LLP_03_DataValid_"),
        Pin(IsData, TEXT("ReturnValue")));
    auto* ChunkTransform = LocationTransform(Graph, bNativeMission ? TEXT("275.0") : TEXT("350.0"), TEXT("25.0"), SpawnOrigin);
    auto* ChunkSpawn = Spawn(Graph, LoadedData, Pin(Class, TEXT("ReturnValue")), ChunkTransform);
    auto* Chunk = CastObject(Graph, Pin(ChunkSpawn, TEXT("ReturnValue")), AResourceChunk::StaticClass());
    auto* BeforeFinish = Set(Graph, Pin(ChunkSpawn, TEXT("then")), AResourceChunk::StaticClass(), TEXT("ResourceData"), Chunk, Aquarq);
    BeforeFinish = Set(Graph, BeforeFinish, AResourceChunk::StaticClass(), TEXT("ResourceAmount"), Chunk, nullptr, TEXT("1.0"));
    auto* ChunkFinish = Finish(Graph, BeforeFinish, Chunk, ChunkTransform);
    auto* Amount = Call(Graph, AResourceChunk::StaticClass(), TEXT("GetResourceAmount"));
    Wire(Chunk, Amount, TEXT("self"));
    auto* Spawned = Mark(Graph, Pin(ChunkFinish, TEXT("then")), SaveObject, TEXT("LLP_03_ChunkAmount_"),
        Pin(Amount, TEXT("ReturnValue")));
    auto* GetType = Call(Graph, AResourceChunk::StaticClass(), TEXT("GetResourceData"));
    Wire(Chunk, GetType, TEXT("self"));
    auto* SameData = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("EqualEqual_ObjectObject"));
    Wire(Aquarq, SameData, TEXT("A"));
    Wire(Pin(GetType, TEXT("ReturnValue")), SameData, TEXT("B"));
    Spawned = MarkFlag(Graph, Spawned, SaveObject, TEXT("LLP_03_ChunkDataMatches_"), Pin(SameData, TEXT("ReturnValue")));
    Spawned = MarkFlag(Graph, Spawned, SaveObject, TEXT("LLP_03_CollectNormally_"),
        Read(Graph, AResourceChunk::StaticClass(), TEXT("CanBeCollectedNormally"), Chunk));
    auto* Collection = Call(Graph, AResourceChunk::StaticClass(), TEXT("SetCollectOpen"), Spawned);
    Wire(Chunk, Collection, TEXT("self"));
    auto* Contact = MarkFlag(Graph, Pin(Collection, TEXT("then")), SaveObject, TEXT("LLP_03_CollectOpen_"),
        Read(Graph, AResourceChunk::StaticClass(), TEXT("CanBeCollected"), Chunk));
    auto* Move = Call(Graph, AActor::StaticClass(), TEXT("K2_SetActorLocation"), Delay(Graph, Contact, TEXT("0.75")));
    Wire(Pawn, Move, TEXT("self"));
    Pin(Move, TEXT("bTeleport"))->DefaultValue = TEXT("true");
    if (bNativeMission)
    {
        // Explicitly enter the stock pickup sphere after the game opens its collection gate.
        auto* Center = Call(Graph, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
        Wire(Chunk, Center, TEXT("self"));
        Wire(Pin(Center, TEXT("ReturnValue")), Move, TEXT("NewLocation"));
    }
    else
    {
        Pin(Move, TEXT("NewLocation"))->DefaultValue = TEXT("250.0,0.0,94.0");
    }
    Contact = MarkFlag(Graph, Pin(Move, TEXT("then")), SaveObject, TEXT("LLP_03_Entered_"), Pin(Move, TEXT("ReturnValue")));
    auto* AfterContact = Mark(Graph, Delay(Graph, Contact, TEXT("2.0")), SaveObject,
        TEXT("LLP_03_ContactFinished"));
    auto* AquarqEntry = Resource(Graph, AfterContact, Inventory, Aquarq);
    Pin(AquarqEntry, TEXT("createIfAmountIsZero"))->DefaultValue = TEXT("false");
    Mark(Graph, Pin(AquarqEntry, TEXT("then")), SaveObject, TEXT("LLP_04_Aquarq_"),
        Read(Graph, UCappedResource::StaticClass(), TEXT("currentAmount"), Pin(AquarqEntry, TEXT("ReturnValue"))));
    return Blueprint;
}

#include "LootManualProbe.inl"
#include "LootBeta.inl"
#include "LootModHub.inl"
}

// Generate the probe map, original class references and receipt assets.
int32 ULootAuthorCommandlet::Main(const FString& Params)
{
    const bool bManual = FParse::Param(*Params, TEXT("ManualProbe"));
    const bool bBeta = FParse::Param(*Params, TEXT("Beta"));
    const bool bRelease = FParse::Param(*Params, TEXT("Release"));
    FString RegistryInput;
    FString RegistryOutput;
    if (FParse::Value(*Params, TEXT("RegistryInput="), RegistryInput)
        && FParse::Value(*Params, TEXT("RegistryOutput="), RegistryOutput))
    {
        return WriteProbeRegistry(RegistryInput, RegistryOutput, bManual, bBeta, bRelease) ? 0 : 1;
    }
    if (bRelease)
    {
        const auto& Extension = FPackageName::GetAssetPackageExtension();
        auto* Settings = MakeLootSettings();
        Save(Settings, Extension);
        auto* Owner = MakeLootSettingsOwner(Settings->GeneratedClass);
        Save(Owner, Extension);
        auto* Page = MakeLootPage(Owner->GeneratedClass, Settings->GeneratedClass);
        Save(Page, Extension);
        Save(MakeLootHub(Page->GeneratedClass), Extension);
        Save(MakeBeta(nullptr, Owner->GeneratedClass, Settings->GeneratedClass), Extension);
        UE_LOG(LogTemp, Display, TEXT("HLAP_RELEASE_GENERATED"));
        return 0;
    }
    const bool bDirectInventory = FParse::Param(*Params, TEXT("DirectInventory"));
    const bool bNativeMission = FParse::Param(*Params, TEXT("NativeMission"));
    auto* Slot = MakeBlueprint(USaveGame::StaticClass(),
        FString(bBeta ? BetaMount : bManual ? ManualMount : ProbeMount) + TEXT("SG_Probe"), TEXT("SG_Probe"));
    Save(Slot, FPackageName::GetAssetPackageExtension());
    if (bBeta)
    {
        Save(MakeBeta(Slot->GeneratedClass), FPackageName::GetAssetPackageExtension());
        UE_LOG(LogTemp, Display, TEXT("LLP_BETA_GENERATED"));
        return 0;
    }
    if (bManual)
    {
        Save(MakeManualProbe(Slot->GeneratedClass), FPackageName::GetAssetPackageExtension());
        UE_LOG(LogTemp, Display, TEXT("LLP_MANUAL_PROBE_GENERATED"));
        return 0;
    }
    if (bNativeMission)
    {
        auto* Probe = MakeProbe(Slot->GeneratedClass, bDirectInventory, true);
        Save(Probe, FPackageName::GetAssetPackageExtension());
        Save(MakeRigProbe(), FPackageName::GetAssetPackageExtension());
        UE_LOG(LogTemp, Display, TEXT("LLP_PROBE_GENERATED"));
        return 0;
    }
    // The Shipping process resolves this dependency to the unmodified game asset.
    auto* StockState = MakeBlueprint(AFSDPlayerState::StaticClass(), TEXT("/Game/Game/BP_PlayerState"), TEXT("BP_PlayerState"));
    Save(StockState, FPackageName::GetAssetPackageExtension());
    auto* Mode = MakeBlueprint(bDirectInventory ? AGameMode::StaticClass() : AGameModeBase::StaticClass(),
        FString(ProbeMount) + TEXT("BP_ProbeMode"), TEXT("BP_ProbeMode"));
    FKismetEditorUtilities::CompileBlueprint(Mode);
    auto* ModeDefaults = CastChecked<AGameModeBase>(Mode->GeneratedClass->GetDefaultObject());
    ModeDefaults->PlayerStateClass = StockState->GeneratedClass;
    if (bDirectInventory)
    {
        auto* GameState = MakeBlueprint(AFSDGameState::StaticClass(), TEXT("/Game/Game/BP_GameState"), TEXT("BP_GameState"));
        Save(GameState, FPackageName::GetAssetPackageExtension());
        ModeDefaults->GameStateClass = GameState->GeneratedClass;
    }
    ModeDefaults->DefaultPawnClass = nullptr;
    Save(Mode, FPackageName::GetAssetPackageExtension());

    auto* Probe = MakeProbe(Slot->GeneratedClass, bDirectInventory, false);
    Save(Probe, FPackageName::GetAssetPackageExtension());

    auto* Floor = MakeBlueprint(AActor::StaticClass(), FString(ProbeMount) + TEXT("BP_Floor"), TEXT("BP_Floor"));
    auto* FloorRoot = Floor->SimpleConstructionScript->CreateNode(UBoxComponent::StaticClass(), TEXT("Floor"));
    auto* Box = CastChecked<UBoxComponent>(FloorRoot->ComponentTemplate);
    Box->SetBoxExtent(FVector(2500, 2500, 100));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->SetGenerateOverlapEvents(false);
    Floor->SimpleConstructionScript->AddNode(FloorRoot);
    Save(Floor, FPackageName::GetAssetPackageExtension());

    auto* World = UWorld::CreateWorld(EWorldType::Editor, false, ProbeMap, CreatePackage(*(FString(ProbeMount) + ProbeMap)));
    const FVector FloorLocation(0, 0, -100);
    check(World->SpawnActor(Floor->GeneratedClass, &FloorLocation));
    check(World->SpawnActor(Probe->GeneratedClass));
    Save(World, FPackageName::GetMapPackageExtension());
    UE_LOG(LogTemp, Display, TEXT("LLP_PROBE_GENERATED"));
    return 0;
}
