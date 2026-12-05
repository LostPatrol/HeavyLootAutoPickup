// Author the host-only large loot manager as a standalone cooked Blueprint.

#include "LootBetaCatalog.inl"

// Use the stock chunk sphere's nominal radius, in Unreal units.
constexpr TCHAR BetaPickupRadius[] = TEXT("150.0");
// Bound the update rate without scanning the cave every frame.
constexpr TCHAR BetaTickSeconds[] = TEXT("0.20");
// Read the original additive armor and Deep Pockets stat.
constexpr TCHAR BetaCapacityStat[] = TEXT("/Game/GameElements/PawnStats/PST_CarryingCapacity.PST_CarryingCapacity");
// Float comparisons allow the rounding used by native resource entries.
constexpr TCHAR BetaAmountTolerance[] = TEXT("0.001");
// Each retained world instance still owns its original Blueprint callback and appearance.
constexpr TCHAR BetaOwners[] = TEXT("HeldOwners");
constexpr TCHAR BetaRows[] = TEXT("HeldNativeRows");
// Retain the stock resource data until any outstanding team credit is paid.
constexpr TCHAR BetaResources[] = TEXT("HeldResourceData");
constexpr TCHAR BetaRemaining[] = TEXT("HeldRemaining");
constexpr TCHAR BetaTotals[] = TEXT("HeldTotals");
constexpr TCHAR BetaCounts[] = TEXT("HeldCounts");
constexpr TCHAR BetaBanks[] = TEXT("LastBanks");
// Keep the bank and pawn from the debit that completed each original item.
constexpr TCHAR BetaDepositBanks[] = TEXT("FinalDepositBanks");
constexpr TCHAR BetaDepositPawns[] = TEXT("FinalDepositPawns");
constexpr TCHAR BetaLocations[] = TEXT("LastPlayerLocations");
constexpr TCHAR BetaDeparted[] = TEXT("DepartedPlayers");
// Preserve FIFO order independently of the ledger's hash-map layout.
constexpr TCHAR BetaOrder[] = TEXT("PickupOrder");
constexpr TCHAR BetaIteration[] = TEXT("PickupIteration");
// Keep the true value still owed over the native count and the original pickup policy.
constexpr TCHAR BetaBonus[] = TEXT("PendingValue");
constexpr TCHAR BetaByPiece[] = TEXT("DropsAsOriginalItem");
// Suspend row callbacks until the outermost pickup, settlement or departure has finished.
constexpr TCHAR BetaInventoryDepth[] = TEXT("InventoryChangeDepth");
// Bind each stock row once while the cave is active.
constexpr TCHAR BetaWatchedRows[] = TEXT("WatchedInventoryRows");
// Watch the pawn so a controller-driven destruction can release loot before stock logout.
constexpr TCHAR BetaPawnOwners[] = TEXT("WatchedPawnOwners");
constexpr TCHAR BetaOwnerPawns[] = TEXT("LastOwnerPawns");
constexpr TCHAR BetaControllers[] = TEXT("LastOwnerControllers");
// Restore physics only on original instances that had it before pickup.
constexpr TCHAR BetaPhysics[] = TEXT("HeldPhysics");
// Scratch values capture native balances before synchronous mutations.
constexpr TCHAR BetaBefore[] = TEXT("BalanceBeforeCredit");
constexpr TCHAR BetaMaxBefore[] = TEXT("MaxBeforeCredit");
constexpr TCHAR BetaChanged[] = TEXT("BalanceChange");

struct FBetaGraph
{
    UBlueprint* Blueprint;
    UEdGraph* Graph;
    UClass* SaveClass;
    UEdGraphPin* Self;

    // Continue on the condition's accepted route.
    UEdGraphPin* Require(UEdGraphPin* Exec, UEdGraphPin* Condition) const
    {
        return Pin(ManualBranch(Graph, Exec, Condition), TEXT("then"));
    }

    // Emit one Blueprint math or comparison operation.
    UEdGraphPin* Math(const TCHAR* Name, UEdGraphPin* A, UEdGraphPin* B = nullptr,
        const TCHAR* Default = nullptr) const
    {
        auto* Op = Call(Graph, UKismetMathLibrary::StaticClass(), Name);
        Wire(A, Op, TEXT("A"));
        if (B) { Wire(B, Op, TEXT("B")); }
        if (Default) { Pin(Op, TEXT("B"))->DefaultValue = Default; }
        return Pin(Op, TEXT("ReturnValue"));
    }

    // Read an owned manager member.
    UEdGraphPin* Get(const TCHAR* Name) const
    {
        auto* NodeRef = Node<UK2Node_VariableGet>(Graph);
        NodeRef->VariableReference.SetSelfMember(FName(Name));
        NodeRef->AllocateDefaultPins();
        return Pin(NodeRef, Name);
    }

    // Store a manager value before changing native or ledger state.
    UEdGraphPin* Store(UEdGraphPin* Exec, const TCHAR* Name, UEdGraphPin* Value) const
    {
        auto* NodeRef = Node<UK2Node_VariableSet>(Graph);
        NodeRef->VariableReference.SetSelfMember(FName(Name));
        NodeRef->AllocateDefaultPins();
        Wire(Exec, NodeRef, TEXT("execute"));
        Wire(Value, NodeRef, Name);
        return Pin(NodeRef, TEXT("then"));
    }

    // Read a typed key from one of the manager maps.
    UEdGraphPin* Find(const TCHAR* Table, UEdGraphPin* Key) const
    {
        auto* Result = Call(Graph, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Find"));
        Wire(Get(Table), Result, TEXT("TargetMap"));
        Wire(Key, Result, TEXT("Key"));
        return Pin(Result, TEXT("Value"));
    }

    // Test map membership without touching the stored value.
    UEdGraphPin* Contains(const TCHAR* Table, UEdGraphPin* Key) const
    {
        auto* Result = Call(Graph, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Contains"));
        Wire(Get(Table), Result, TEXT("TargetMap"));
        Wire(Key, Result, TEXT("Key"));
        return Pin(Result, TEXT("ReturnValue"));
    }

    // Add, update or remove a ledger entry.
    UEdGraphPin* Edit(UEdGraphPin* Exec, const TCHAR* Action, const TCHAR* Table,
        UEdGraphPin* Key, UEdGraphPin* Value = nullptr) const
    {
        auto* Result = Call(Graph, UBlueprintMapLibrary::StaticClass(), Action, Exec);
        Wire(Get(Table), Result, TEXT("TargetMap"));
        Wire(Key, Result, TEXT("Key"));
        if (Value) { Wire(Value, Result, TEXT("Value")); }
        return Pin(Result, TEXT("then"));
    }

    // Mutate the ordered array without relying on a map's iteration order.
    UEdGraphPin* OrderItem(UEdGraphPin* Exec, const TCHAR* Action, UEdGraphPin* Item) const
    {
        auto* Result = Node<UK2Node_CallArrayFunction>(Graph);
        Result->SetFromFunction(UKismetArrayLibrary::StaticClass()->FindFunctionByName(FName(Action)));
        Result->AllocateDefaultPins();
        Wire(Exec, Result, TEXT("execute"));
        Wire(Get(BetaOrder), Result, TEXT("TargetArray"));
        Wire(Item, Result, FCString::Strcmp(Action, TEXT("Array_Add")) == 0 ? TEXT("NewItem") : TEXT("Item"));
        return Pin(Result, TEXT("then"));
    }

    // Iterate a stable array of candidates or retained source keys.
    UK2Node_MacroInstance* Each(UEdGraphPin* Exec, UEdGraphPin* Array, bool bBreak = false) const
    {
        auto* Macros = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
        const FName Name(bBreak ? TEXT("ForEachLoopWithBreak") : TEXT("ForEachLoop"));
        check(Macros);
        auto** Match = Macros->MacroGraphs.FindByPredicate([Name](const UEdGraph* G) { return G && G->GetFName() == Name; });
        checkf(Match, TEXT("Missing macro %s"), *Name.ToString());
        auto* Result = Node<UK2Node_MacroInstance>(Graph);
        Result->SetMacroGraph(*Match);
        Result->AllocateDefaultPins();
        Wire(Exec, Result, TEXT("Exec"));
        Wire(Array, Result, TEXT("Array"));
        return Result;
    }

    // Run independent synchronous branches in order.
    UK2Node_ExecutionSequence* Sequence(UEdGraphPin* Exec) const
    {
        auto* Result = Node<UK2Node_ExecutionSequence>(Graph);
        Result->AllocateDefaultPins();
        Wire(Exec, Result, TEXT("execute"));
        return Result;
    }

    // Resolve one stock component by native class, independent of the Blueprint's SCS name.
    UEdGraphPin* Component(UEdGraphPin* Actor, UClass* Class) const
    {
        auto* Result = Call(Graph, AActor::StaticClass(), TEXT("GetComponentByClass"));
        Wire(Actor, Result, TEXT("self"));
        Pin(Result, TEXT("ComponentClass"))->DefaultObject = Class;
        Result->PinDefaultValueChanged(Pin(Result, TEXT("ComponentClass")));
        return CastObject(Graph, Pin(Result, TEXT("ReturnValue")), Class);
    }

    // Read a named flag from the current host process.
    UEdGraphPin* Option(const TCHAR* Name) const
    {
        auto* Result = Call(Graph, UGameplayStatics::StaticClass(), TEXT("HasLaunchOption"));
        Pin(Result, TEXT("OptionToCheck"))->DefaultValue = Name;
        return Pin(Result, TEXT("ReturnValue"));
    }

    // Record which stock item was affected and the relevant quantity.
    UEdGraphPin* Log(UEdGraphPin* Exec, const TCHAR* Phase, UEdGraphPin* Source = nullptr,
        UEdGraphPin* Amount = nullptr) const
    {
        if (!SaveClass) { return Exec; }
        UEdGraphPin* Detail = nullptr;
        if (Source)
        {
            auto* Name = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"));
            Wire(Source, Name, TEXT("Object"));
            Detail = Pin(Name, TEXT("ReturnValue"));
        }
        if (Amount)
        {
            auto* Numeric = ManualText(Graph, TEXT("Amount-"), ManualFloat(Graph, Amount));
            Detail = Detail ? ManualText(Graph, nullptr, ManualText(Graph, TEXT("_"), Numeric), Detail) : Numeric;
        }
        return ManualRecord(Graph, Exec, SaveClass, Phase, Detail);
    }
};

// Register an existing Blueprint event for a reflected instance delegate.
UEdGraphPin* BetaListen(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Object,
    UClass* Owner, const TCHAR* Delegate, const TCHAR* Function)
{
    auto* Reference = Node<UK2Node_CreateDelegate>(B.Graph);
    Reference->AllocateDefaultPins();
    Wire(B.Self, Reference->GetObjectInPin());
    auto* Listen = Node<UK2Node_AddDelegate>(B.Graph);
    Listen->DelegateReference.SetExternalMember(FName(Delegate), Owner);
    Listen->AllocateDefaultPins();
    Wire(Object, Listen, TEXT("self"));
    Wire(Reference->GetDelegateOutPin(), Listen->GetDelegatePin());
    Reference->SetFunction(FName(Function));
    Wire(Exec, Listen, TEXT("execute"));
    return Pin(Listen, TEXT("then"));
}

// Register one actor or native row while continuing when it was already watched.
void BetaWatch(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Object, const TCHAR* Table,
    UEdGraphPin* Value, UClass* Class, const TCHAR* Delegate, const TCHAR* Function)
{
    Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"), B.Contains(Table, Object)));
    Exec = B.Edit(Exec, TEXT("Map_Add"), Table, Object, Value);
    BetaListen(B, Exec, Object, Class, Delegate, Function);
}

// Set the authoring graph's transaction guard around a synchronous sequence.
UK2Node_ExecutionSequence* BetaInventoryTransaction(const FBetaGraph& B, UEdGraphPin* Exec)
{
    auto* Depth = B.Get(BetaInventoryDepth);
    auto* Enter = B.Math(TEXT("Add_IntInt"), Depth, nullptr, TEXT("1"));
    auto* Ordered = B.Sequence(B.Store(Exec, BetaInventoryDepth, Enter));
    auto* Exit = B.Math(TEXT("Subtract_IntInt"), Depth, nullptr, TEXT("1"));
    B.Store(Pin(Ordered, TEXT("then_1")), BetaInventoryDepth, Exit);
    return Ordered;
}

// Declare a regular member or a typed native-object map before authoring its nodes.
void BetaMember(UBlueprint* Blueprint, const TCHAR* Name, FName ValueType, UObject* ValueObject = nullptr,
    UClass* MapKey = nullptr)
{
    FEdGraphPinType PinType;
    if (MapKey)
    {
        PinType.PinCategory = UEdGraphSchema_K2::PC_Object;
        PinType.PinSubCategoryObject = MapKey;
        PinType.ContainerType = EPinContainerType::Map;
        PinType.PinValueType.TerminalCategory = ValueType;
        PinType.PinValueType.TerminalSubCategoryObject = ValueObject;
    }
    else
    {
        PinType.PinCategory = ValueType;
        PinType.PinSubCategoryObject = ValueObject;
    }
    check(FBlueprintEditorUtils::AddMemberVariable(Blueprint, FName(Name), PinType));
}

// Read the engine's pawn back-reference and retain the stock player-character type.
UEdGraphPin* BetaPawn(const FBetaGraph& B, UEdGraphPin* State)
{
    return CastObject(B.Graph, Read(B.Graph, APlayerState::StaticClass(), TEXT("PawnPrivate"), State),
        APlayerCharacter::StaticClass());
}

// Iterate a copy so releasing one item cannot skip the next FIFO entry.
UK2Node_MacroInstance* BetaEachSource(const FBetaGraph& B, UEdGraphPin* Exec)
{
    return B.Each(B.Store(Exec, BetaIteration, B.Get(BetaOrder)), B.Get(BetaIteration));
}

// Read the object class name used by the installed whitelist.
UEdGraphPin* BetaClassName(const FBetaGraph& B, UEdGraphPin* Actor)
{
    auto* Class = Call(B.Graph, UGameplayStatics::StaticClass(), TEXT("GetObjectClass"));
    Wire(Actor, Class, TEXT("Object"));
    auto* Soft = Call(B.Graph, UKismetSystemLibrary::StaticClass(), TEXT("Conv_ClassToSoftClassReference"));
    Wire(Pin(Class, TEXT("ReturnValue")), Soft, TEXT("Class"));
    auto* Path = Call(B.Graph, UKismetSystemLibrary::StaticClass(), TEXT("Conv_SoftClassReferenceToString"));
    Wire(Pin(Soft, TEXT("ReturnValue")), Path, TEXT("SoftClassReference"));
    auto* Name = Call(B.Graph, UKismetStringLibrary::StaticClass(), TEXT("Split"));
    Wire(Pin(Path, TEXT("ReturnValue")), Name, TEXT("SourceString"));
    Pin(Name, TEXT("InStr"))->DefaultValue = TEXT(".");
    return Pin(Name, TEXT("RightS"));
}

// Test one exact stock class name.
UEdGraphPin* BetaMatches(const FBetaGraph& B, UEdGraphPin* Name, const TCHAR* ClassName)
{
    auto* Compare = Call(B.Graph, UKismetStringLibrary::StaticClass(), TEXT("EqualEqual_StrStr"));
    Wire(Name, Compare, TEXT("A"));
    Pin(Compare, TEXT("B"))->DefaultValue = ClassName;
    return Pin(Compare, TEXT("ReturnValue"));
}

// Toggle the original world instance while its material is in the native mineral pouch.
UEdGraphPin* BetaVisible(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Actor, bool bVisible)
{
    auto* Collision = Call(B.Graph, AActor::StaticClass(), TEXT("SetActorEnableCollision"), Exec);
    Wire(Actor, Collision, TEXT("self"));
    Pin(Collision, TEXT("bNewActorEnableCollision"))->DefaultValue = bVisible ? TEXT("true") : TEXT("false");
    auto* Hidden = Call(B.Graph, AActor::StaticClass(), TEXT("SetActorHiddenInGame"), Pin(Collision, TEXT("then")));
    Wire(Actor, Hidden, TEXT("self"));
    Pin(Hidden, TEXT("bNewHidden"))->DefaultValue = bVisible ? TEXT("false") : TEXT("true");
    auto* Both = B.Sequence(Pin(Hidden, TEXT("then")));
    auto* Root = Call(B.Graph, AActor::StaticClass(), TEXT("K2_GetRootComponent"));
    Wire(Actor, Root, TEXT("self"));
    auto* Primitive = CastObject(B.Graph, Pin(Root, TEXT("ReturnValue")), UPrimitiveComponent::StaticClass());
    auto* Ready = B.Require(Pin(Both, TEXT("then_0")), ManualValid(B.Graph, Primitive));
    if (bVisible)
    {
        Ready = B.Require(Ready, B.Contains(BetaPhysics, Actor));
        Ready = B.Edit(Ready, TEXT("Map_Remove"), BetaPhysics, Actor);
    }
    else
    {
        auto* Simulating = Call(B.Graph, UPrimitiveComponent::StaticClass(), TEXT("IsSimulatingPhysics"));
        Wire(Primitive, Simulating, TEXT("self"));
        Ready = B.Require(Ready, Pin(Simulating, TEXT("ReturnValue")));
        Ready = B.Edit(Ready, TEXT("Map_Add"), BetaPhysics, Actor);
    }
    auto* Simulate = Call(B.Graph, UPrimitiveComponent::StaticClass(), TEXT("SetSimulatePhysics"), Ready);
    Wire(Primitive, Simulate, TEXT("self"));
    Pin(Simulate, TEXT("bSimulate"))->DefaultValue = bVisible ? TEXT("true") : TEXT("false");
    return Pin(Both, TEXT("then_1"));
}

// Use the original row object to bind attribution to the right player and resource type.
UEdGraphPin* BetaAmount(const FBetaGraph& B, UEdGraphPin* Row)
{
    return Read(B.Graph, UCappedResource::StaticClass(), TEXT("currentAmount"), Row);
}

// Subtract only the supplied positive quantity from the original native row.
UEdGraphPin* BetaDeduct(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Row, UEdGraphPin* Amount)
{
    auto* Deduct = Call(B.Graph, UCappedResource::StaticClass(), TEXT("Deduct"), Exec);
    Wire(Row, Deduct, TEXT("self"));
    Wire(Amount, Deduct, TEXT("Amount"));
    return Pin(Deduct, TEXT("then"));
}

// Compensate a native unit transfer while recording how much the row actually accepted.
UEdGraphPin* BetaAddNative(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Row, UEdGraphPin* Amount)
{
    Exec = B.Store(Exec, BetaBefore, BetaAmount(B, Row));
    Exec = B.Store(Exec, BetaMaxBefore, Read(B.Graph, UCappedResource::StaticClass(), TEXT("MaxAmount"), Row));
    auto* Space = B.Math(TEXT("FMax"), B.Get(BetaMaxBefore), B.Math(TEXT("Add_FloatFloat"), B.Get(BetaBefore), Amount));
    Exec = Set(B.Graph, Exec, UCappedResource::StaticClass(), TEXT("MaxAmount"), Row, Space);
    auto* Add = Call(B.Graph, UCappedResource::StaticClass(), TEXT("Add"), Exec);
    Wire(Row, Add, TEXT("self"));
    Wire(Amount, Add, TEXT("Amount"));
    Exec = B.Store(Pin(Add, TEXT("then")), BetaChanged,
        B.Math(TEXT("Subtract_FloatFloat"), BetaAmount(B, Row), B.Get(BetaBefore)));
    return Set(B.Graph, Exec, UCappedResource::StaticClass(), TEXT("MaxAmount"), Row, B.Get(BetaMaxBefore));
}

// Match the engine's float precision for whole-piece and balance comparisons.
UEdGraphPin* BetaEqualAmounts(const FBetaGraph& B, UEdGraphPin* A, UEdGraphPin* Other, const TCHAR* Default = nullptr)
{
    auto* Equal = Call(B.Graph, UKismetMathLibrary::StaticClass(), TEXT("NearlyEqual_FloatFloat"));
    Wire(A, Equal, TEXT("A"));
    if (Other) { Wire(Other, Equal, TEXT("B")); }
    if (Default) { Pin(Equal, TEXT("B"))->DefaultValue = Default; }
    Pin(Equal, TEXT("ErrorTolerance"))->DefaultValue = BetaAmountTolerance;
    return Pin(Equal, TEXT("ReturnValue"));
}

#include "LootSettings.inl"
#include "LootBetaPickup.inl"
#include "LootBetaLifecycle.inl"

// Create the manager and attach its work to the game's normal cave initializer.
UBlueprint* MakeBeta(UClass* SaveClass, UClass* SettingsOwner = nullptr, UClass* SettingsClass = nullptr)
{
    using K2 = UEdGraphSchema_K2;
    auto* MemoryCoreType = MakeMemoryCoreType();
    auto* ParentClass = SettingsOwner ? SettingsOwner : AActor::StaticClass();
    auto* Blueprint = MakeBlueprint(ParentClass, FString(SaveClass ? BetaMount : ReleaseMount) + TEXT("InitCave"), TEXT("InitCave"));
    BetaMember(Blueprint, BetaOwners, K2::PC_Object, AFSDPlayerState::StaticClass(), AActor::StaticClass());
    BetaMember(Blueprint, BetaRows, K2::PC_Object, UCappedResource::StaticClass(), AActor::StaticClass());
    BetaMember(Blueprint, BetaResources, K2::PC_Object, UResourceData::StaticClass(), AActor::StaticClass());
    BetaMember(Blueprint, BetaRemaining, K2::PC_Float, nullptr, AActor::StaticClass());
    BetaMember(Blueprint, BetaTotals, K2::PC_Float, nullptr, UCappedResource::StaticClass());
    BetaMember(Blueprint, BetaCounts, K2::PC_Int, nullptr, AFSDPlayerState::StaticClass());
    BetaMember(Blueprint, BetaBanks, K2::PC_Object, AActor::StaticClass(), AFSDPlayerState::StaticClass());
    BetaMember(Blueprint, BetaDepositBanks, K2::PC_Object, AActor::StaticClass(), AActor::StaticClass());
    BetaMember(Blueprint, BetaDepositPawns, K2::PC_Object, APlayerCharacter::StaticClass(), AActor::StaticClass());
    BetaMember(Blueprint, BetaLocations, K2::PC_Struct, TBaseStructure<FVector>::Get(), AFSDPlayerState::StaticClass());
    BetaMember(Blueprint, BetaDeparted, K2::PC_Boolean, nullptr, AFSDPlayerState::StaticClass());
    BetaMember(Blueprint, BetaPhysics, K2::PC_Boolean, nullptr, AActor::StaticClass());
    BetaMember(Blueprint, BetaBonus, K2::PC_Float, nullptr, AActor::StaticClass());
    BetaMember(Blueprint, BetaByPiece, K2::PC_Boolean, nullptr, AActor::StaticClass());
    BetaMember(Blueprint, BetaInventoryDepth, K2::PC_Int);
    BetaMember(Blueprint, BetaWatchedRows, K2::PC_Boolean, nullptr, UCappedResource::StaticClass());
    BetaMember(Blueprint, BetaPawnOwners, K2::PC_Object, AFSDPlayerState::StaticClass(), AActor::StaticClass());
    BetaMember(Blueprint, BetaOwnerPawns, K2::PC_Object, AActor::StaticClass(), AFSDPlayerState::StaticClass());
    BetaMember(Blueprint, BetaControllers, K2::PC_Object, APlayerController::StaticClass(), AFSDPlayerState::StaticClass());
    FEdGraphPinType ActorArray(K2::PC_Object, NAME_None, AActor::StaticClass(), EPinContainerType::Array, false, {});
    check(FBlueprintEditorUtils::AddMemberVariable(Blueprint, BetaOrder, ActorArray));
    check(FBlueprintEditorUtils::AddMemberVariable(Blueprint, BetaIteration, ActorArray));
    BetaMember(Blueprint, BetaBefore, K2::PC_Float);
    BetaMember(Blueprint, BetaMaxBefore, K2::PC_Float);
    BetaMember(Blueprint, BetaChanged, K2::PC_Float);
    BetaMember(Blueprint, BetaEffectiveCap, K2::PC_Float);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);

    auto* Graph = Blueprint->UbergraphPages[0];
    auto* Self = Node<UK2Node_Self>(Graph);
    Self->AllocateDefaultPins();
    const FBetaGraph B{Blueprint, Graph, SaveClass, Pin(Self, TEXT("self"))};
    auto* Begin = Override(Graph, AActor::StaticClass(), TEXT("ReceiveBeginPlay"));
    auto* Host = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsServer"));
    auto* Start = B.Require(Pin(Begin, TEXT("then")), Pin(Host, TEXT("ReturnValue")));
    if (SettingsOwner)
    {
        auto* Initialize = Node<UK2Node_CallParentFunction>(Graph);
        Initialize->SetFromFunction(SettingsOwner->FindFunctionByName(TEXT("ReceiveBeginPlay")));
        Initialize->AllocateDefaultPins();
        Wire(Start, Initialize, TEXT("execute"));
        Start = Pin(Initialize, TEXT("then"));
    }
    auto* Ready = Delay(Graph, Start, TEXT("2.0"));
    auto* NativeState = Pin(Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetGameState")), TEXT("ReturnValue"));
    auto* GameState = CastObject(Graph, NativeState, AFSDGameState::StaticClass());
    auto* StateReady = ManualBranch(Graph, Ready, ManualValid(Graph, GameState));
    B.Log(Pin(StateReady, TEXT("else")), TEXT("BetaGameStateUnavailable"));
    auto* Boot = B.Sequence(B.Log(Pin(StateReady, TEXT("then")), TEXT("BetaReady")));
    BetaBindLeave(B, Pin(Boot, TEXT("then_0")), GameState);
    BetaBindRowChanges(B);

    auto* Tick = Node<UK2Node_CustomEvent>(Graph);
    // The timer resolves the generated Blueprint event by name.
    const FName ScanEvent(TEXT("ScanHeavyLoot"));
    Tick->CustomFunctionName = ScanEvent;
    Tick->AllocateDefaultPins();
    auto* Run = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("K2_SetTimer"), Pin(Boot, TEXT("then_1")));
    Wire(B.Self, Run, TEXT("Object"));
    Pin(Run, TEXT("FunctionName"))->DefaultValue = ScanEvent.ToString();
    Pin(Run, TEXT("Time"))->DefaultValue = BetaTickSeconds;
    Pin(Run, TEXT("bLooping"))->DefaultValue = TEXT("true");

    auto* TickReady = B.Require(Pin(Tick, TEXT("then")), ManualValid(Graph, GameState));
    auto* Transaction = BetaInventoryTransaction(B, TickReady);
    auto* Steps = B.Sequence(Pin(Transaction, TEXT("then_0")));
    BetaObserveDeposits(B, Pin(Steps, TEXT("then_0")));
    BetaScan(B, Pin(Steps, TEXT("then_1")), GameState, SettingsClass, MemoryCoreType);

    if (SaveClass)
    {
        auto* Controller = Pin(Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetPlayerController")), TEXT("ReturnValue"));
        auto* Enable = Call(Graph, AActor::StaticClass(), TEXT("EnableInput"),
            B.Require(Pin(Run, TEXT("then")), ManualValid(Graph, Controller)));
        Wire(Controller, Enable, TEXT("PlayerController"));
        ManualSnapshot(Graph, B.Require(ManualKey(Graph, EKeys::F8), ManualValid(Graph, GameState)), SaveClass, GameState);
    }
    return Blueprint;
}
