// Author the shared per-world pickup settings and optional Mod Hub bootstrap.

// Both maps read the same local SaveGame.
constexpr TCHAR LootSettingsSlot[] = TEXT("HeavyLootAutoPickup_v1");
// Keys are the original generated actor class names. Only disabled classes are stored.
constexpr TCHAR LootDisabledClasses[] = TEXT("DisabledClasses");
// InitCave inherits the settings owner so the page and pickup scan share the same object.
constexpr TCHAR LootSettingsField[] = TEXT("PickupSettings");
// Keep this class reference dynamic so the pickup mod can also run without Mod Hub.
constexpr TCHAR LootHubClassPath[] = TEXT("/Game/ModHub/Mod_ModHub.Mod_ModHub_C");
// The resolved Hub type is kept only for the current world's discovery timer.
constexpr TCHAR LootHubClassField[] = TEXT("OptionalHubClass");
// Load the registrar only after the real Mod Hub actor is available.
constexpr TCHAR LootHubRegistrarPath[] = TEXT("/Game/HeavyLootAutoPickup/BP_LootHub.BP_LootHub_C");
// The timer waits for the Hub actor and local controller in either map.
constexpr TCHAR LootHubPollEvent[] = TEXT("FindLootModHub");
constexpr TCHAR LootHubPollSeconds[] = TEXT("1.0");
// The timer manager runs the earlier discovery before rebuilding the visible pages.
constexpr TCHAR LootHubSearchDelay[] = TEXT("0.05");
constexpr TCHAR LootHubRefreshDelay[] = TEXT("0.15");

// Preserve all three existing spellings of the Aquarq launch override.
UEdGraphPin* LootAquarqLocked(const FBetaGraph& B)
{
    auto* Legacy = B.Math(TEXT("BooleanOR"), B.Option(TEXT("LLPNoAquarq")), B.Option(TEXT("LLPBetaNoAquarq")));
    return B.Math(TEXT("BooleanOR"), B.Option(TEXT("HLAPNoAquarq")), Legacy);
}

// Check a dynamic class before searching or spawning with it.
UEdGraphPin* LootValidClass(UEdGraph* Graph, UEdGraphPin* Class)
{
    auto* Valid = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsValidClass"));
    Wire(Class, Valid, TEXT("Class"));
    return Pin(Valid, TEXT("ReturnValue"));
}

// Resolve an instance inside the current world.
UK2Node_CallFunction* LootFindActor(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Class, UClass* Default = nullptr)
{
    auto* Find = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetActorOfClass"), Exec);
    auto* ClassPin = Pin(Find, TEXT("ActorClass"));
    if (Class) { Wire(Class, ClassPin); }
    else { GetDefault<UEdGraphSchema_K2>()->TrySetDefaultObject(*ClassPin, Default); }
    return Find;
}

// Address the stored map through the SaveGame object shared by the page and the pickup scan.
UK2Node_CallFunction* LootDisabledMap(UEdGraph* Graph, UEdGraphPin* Settings, UClass* SettingsClass,
    const TCHAR* Operation, UEdGraphPin* Exec = nullptr)
{
    auto* Map = Call(Graph, UBlueprintMapLibrary::StaticClass(), Operation, Exec);
    Wire(Read(Graph, SettingsClass, LootDisabledClasses, Settings), Map, TEXT("TargetMap"));
    return Map;
}

// Apply the preference to the primary stock class and any alternate classes for the same item.
UEdGraphPin* SetLootItemEnabled(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Settings, UClass* SettingsClass,
    const FBetaClassRule& Rule, bool bEnabled)
{
    // Add and remove keys so an empty saved map means every item was enabled.
    const auto EditClass = [&](UEdGraphPin* Previous, const TCHAR* Class) {
        auto* Edit = LootDisabledMap(Graph, Settings, SettingsClass, bEnabled ? TEXT("Map_Remove") : TEXT("Map_Add"),
            Previous);
        Pin(Edit, TEXT("Key"))->DefaultValue = Class;
        if (!bEnabled) { Pin(Edit, TEXT("Value"))->DefaultValue = TEXT("true"); }
        return Pin(Edit, TEXT("then"));
    };
    Exec = EditClass(Exec, Rule.ClassName);
    for (const auto* Alias : Rule.Aliases)
    {
        if (Alias) { Exec = EditClass(Exec, Alias); }
    }
    return Exec;
}

// Store opt-outs only. An absent key enables the corresponding item.
UBlueprint* MakeLootSettings()
{
    auto* Blueprint = MakeBlueprint(USaveGame::StaticClass(), FString(ReleaseMount) + TEXT("SG_LootSettings"),
        TEXT("SG_LootSettings"));
    FEdGraphPinType Type;
    Type.PinCategory = UEdGraphSchema_K2::PC_String;
    Type.ContainerType = EPinContainerType::Map;
    Type.PinValueType.TerminalCategory = UEdGraphSchema_K2::PC_Boolean;
    check(FBlueprintEditorUtils::AddMemberVariable(Blueprint, LootDisabledClasses, Type));
    return Blueprint;
}

// Schedule a no-argument Blueprint event on its owning instance.
UEdGraphPin* LootTimer(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Target, const TCHAR* Event,
    const TCHAR* Seconds, bool bLoop = false)
{
    auto* Timer = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), Exec);
    Wire(Target, Timer, TEXT("Object"));
    Pin(Timer, TEXT("FunctionName"))->DefaultValue = Event;
    Pin(Timer, TEXT("Time"))->DefaultValue = Seconds;
    Pin(Timer, TEXT("bLooping"))->DefaultValue = bLoop ? TEXT("true") : TEXT("false");
    return Pin(Timer, TEXT("then"));
}

// Register after Mod Hub and its local player are ready, even when its initializer ran first.
void BuildLootHubBootstrap(const FBetaGraph& B, UEdGraphPin* Exec)
{
    auto* LoadHub = Load(B.Graph, Exec, LootHubClassPath, true);
    auto* ActorClass = Node<UK2Node_ClassDynamicCast>(B.Graph);
    ActorClass->TargetType = AActor::StaticClass();
    ActorClass->SetPurity(true);
    ActorClass->AllocateDefaultPins();
    Wire(Pin(LoadHub, TEXT("ReturnValue")), ActorClass->GetCastSourcePin());
    auto* Ready = B.Require(Pin(LoadHub, TEXT("then")), LootValidClass(B.Graph, ActorClass->GetCastResultPin()));
    LootTimer(B.Graph, B.Store(Ready, LootHubClassField, ActorClass->GetCastResultPin()), B.Self,
        LootHubPollEvent, LootHubPollSeconds, true);

    auto* Poll = Node<UK2Node_CustomEvent>(B.Graph);
    Poll->CustomFunctionName = LootHubPollEvent;
    Poll->AllocateDefaultPins();
    auto* Find = LootFindActor(B.Graph, Pin(Poll, TEXT("then")), B.Get(LootHubClassField));
    auto* Hub = Pin(Find, TEXT("ReturnValue"));
    auto* Player = Pin(Call(B.Graph, UGameplayStatics::StaticClass(), TEXT("GetPlayerController")), TEXT("ReturnValue"));
    auto* Found = B.Require(Pin(Find, TEXT("then")), B.Math(TEXT("BooleanAND"), ManualValid(B.Graph, Hub),
        ManualValid(B.Graph, Player)));
    auto* Clear = Call(B.Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_ClearTimer"), Found);
    Wire(B.Self, Clear, TEXT("Object"));
    Pin(Clear, TEXT("FunctionName"))->DefaultValue = LootHubPollEvent;

    auto* Registrar = Load(B.Graph, Pin(Clear, TEXT("then")), LootHubRegistrarPath, true);
    auto* RegistrarClass = Pin(Registrar, TEXT("ReturnValue"));
    auto* SpawnReady = B.Require(Pin(Registrar, TEXT("then")), LootValidClass(B.Graph, RegistrarClass));
    auto* Transform = LocationTransform(B.Graph, TEXT("0.0"), TEXT("0.0"));
    auto* Actor = Spawn(B.Graph, SpawnReady, RegistrarClass, Transform);
    auto* Finished = Finish(B.Graph, Pin(Actor, TEXT("then")), Pin(Actor, TEXT("ReturnValue")), Transform);
    // Schedule the existing Hub functions by name to avoid a hard dependency on its actor class.
    auto* Search = LootTimer(B.Graph, Pin(Finished, TEXT("then")), Hub, TEXT("SearchForMods"), LootHubSearchDelay);
    LootTimer(B.Graph, Search, Hub, TEXT("RefreshPages"), LootHubRefreshDelay);
}

// Initialize a single settings object before the mission scan or Hub page can use it.
UBlueprint* MakeLootSettingsOwner(UClass* SettingsClass)
{
    auto* Blueprint = MakeBlueprint(AActor::StaticClass(), FString(ReleaseMount) + TEXT("InitSpacerig"),
        TEXT("InitSpacerig"));
    BetaMember(Blueprint, LootSettingsField, UEdGraphSchema_K2::PC_Object, SettingsClass);
    BetaMember(Blueprint, LootHubClassField, UEdGraphSchema_K2::PC_Class, AActor::StaticClass());
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);

    auto* Graph = Blueprint->UbergraphPages[0];
    auto* Self = Node<UK2Node_Self>(Graph);
    Self->AllocateDefaultPins();
    const FBetaGraph B{Blueprint, Graph, nullptr, Pin(Self, TEXT("self"))};
    auto* Begin = Override(Graph, AActor::StaticClass(), TEXT("ReceiveBeginPlay"));
    auto* Host = Pin(Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsServer")), TEXT("ReturnValue"));
    auto* Boot = B.Sequence(B.Require(Pin(Begin, TEXT("then")), Host));

    auto* Exists = Call(Graph, UGameplayStatics::StaticClass(), TEXT("DoesSaveGameExist"), Pin(Boot, TEXT("then_0")));
    Pin(Exists, TEXT("SlotName"))->DefaultValue = LootSettingsSlot;
    auto* HasFile = ManualBranch(Graph, Pin(Exists, TEXT("then")), Pin(Exists, TEXT("ReturnValue")));
    auto* LoadSave = Call(Graph, UGameplayStatics::StaticClass(), TEXT("LoadGameFromSlot"), Pin(HasFile, TEXT("then")));
    Pin(LoadSave, TEXT("SlotName"))->DefaultValue = LootSettingsSlot;
    B.Store(Pin(LoadSave, TEXT("then")), LootSettingsField,
        CastObject(Graph, Pin(LoadSave, TEXT("ReturnValue")), SettingsClass));

    // Seed the catalog defaults only for a missing or unusable save.
    auto* NeedsDefault = B.Require(Pin(Boot, TEXT("then_1")),
        B.Math(TEXT("Not_PreBool"), ManualValid(Graph, B.Get(LootSettingsField))));
    auto* Create = Call(Graph, UGameplayStatics::StaticClass(), TEXT("CreateSaveGameObject"), NeedsDefault);
    Pin(Create, TEXT("SaveGameClass"))->DefaultObject = SettingsClass;
    auto* Defaults = B.Store(Pin(Create, TEXT("then")), LootSettingsField,
        CastObject(Graph, Pin(Create, TEXT("ReturnValue")), SettingsClass));
    auto* Settings = B.Get(LootSettingsField);
    for (const auto& Rule : BetaClassRules)
    {
        if (Rule.bDisabledByDefault) { Defaults = SetLootItemEnabled(Graph, Defaults, Settings, SettingsClass, Rule, false); }
    }

    Boot->AddInputPin();
    BuildLootHubBootstrap(B, Pin(Boot, TEXT("then_2")));
    return Blueprint;
}
