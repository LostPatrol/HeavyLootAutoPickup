// Author the manual Shipping test and its persistent probe receipts.

// Use a visibly different stock chunk for the Aquarq test.
constexpr TCHAR GoldChunk[] = TEXT("/Game/GameElements/Resources/Veins/ResourceChunks/BP_GoldChunk.BP_GoldChunk_C");
// Leave enough space for the player to walk into the original pickup sphere.
constexpr TCHAR ManualDistance[] = TEXT("330.0");
constexpr TCHAR ManualSideGap[] = TEXT("95.0");
constexpr TCHAR ManualDropHeight[] = TEXT("20.0");

// Execute the next action only when the stock state or test condition is ready.
UK2Node_IfThenElse* ManualBranch(UEdGraph* Graph, UEdGraphPin* Exec, UEdGraphPin* Condition)
{
    auto* Result = Node<UK2Node_IfThenElse>(Graph);
    Result->AllocateDefaultPins();
    Wire(Exec, Result, TEXT("execute"));
    Wire(Condition, Result, TEXT("Condition"));
    return Result;
}

// Resolve a live object before reading its resource component.
UEdGraphPin* ManualValid(UEdGraph* Graph, UEdGraphPin* Value)
{
    auto* Check = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsValid"));
    Wire(Value, Check, TEXT("Object"));
    return Pin(Check, TEXT("ReturnValue"));
}

// Build a stable and filesystem-safe label from receipt fields.
UEdGraphPin* ManualText(UEdGraph* Graph, const TCHAR* Prefix, UEdGraphPin* Tail, UEdGraphPin* Head = nullptr)
{
    auto* Append = Call(Graph, UKismetStringLibrary::StaticClass(), TEXT("Concat_StrStr"));
    if (Head) { Wire(Head, Append, TEXT("A")); }
    else { Pin(Append, TEXT("A"))->DefaultValue = Prefix; }
    Wire(Tail, Append, TEXT("B"));
    return Pin(Append, TEXT("ReturnValue"));
}

// Serialize a quantity using the engine's invariant Blueprint conversion.
UEdGraphPin* ManualFloat(UEdGraph* Graph, UEdGraphPin* Value)
{
    auto* String = Call(Graph, UKismetStringLibrary::StaticClass(), TEXT("Conv_FloatToString"));
    Wire(Value, String, TEXT("InFloat"));
    return Pin(String, TEXT("ReturnValue"));
}

// Write one unique shipping-safe receipt, without relying on development-only PrintString.
UEdGraphPin* ManualRecord(UEdGraph* Graph, UEdGraphPin* Exec, UClass* SaveClass, const TCHAR* Name,
    UEdGraphPin* Details = nullptr)
{
    auto* New = Call(Graph, UKismetGuidLibrary::StaticClass(), TEXT("NewGuid"));
    auto* GuidText = Call(Graph, UKismetGuidLibrary::StaticClass(), TEXT("Conv_GuidToString"));
    Wire(Pin(New, TEXT("ReturnValue")), GuidText, TEXT("InGuid"));
    const FString Prefix = FString(TEXT("LLPM_")) + Name + TEXT("__");
    auto* Stem = ManualText(Graph, *Prefix, Pin(GuidText, TEXT("ReturnValue")));
    if (Details) { Stem = ManualText(Graph, nullptr, ManualText(Graph, TEXT("__"), Details), Stem); }
    auto* Save = Call(Graph, UGameplayStatics::StaticClass(), TEXT("CreateSaveGameObject"), Exec);
    Pin(Save, TEXT("SaveGameClass"))->DefaultObject = SaveClass;
    auto* Write = Call(Graph, UGameplayStatics::StaticClass(), TEXT("SaveGameToSlot"), Pin(Save, TEXT("then")));
    Wire(Pin(Save, TEXT("ReturnValue")), Write, TEXT("SaveGameObject"));
    Wire(Stem, Write, TEXT("SlotName"));
    return Pin(Write, TEXT("then"));
}

// Sample an existing resource entry without creating or crediting it.
UEdGraphPin* ManualReadBalance(UEdGraph* Graph, UEdGraphPin*& Exec, UEdGraphPin* Inventory, const TCHAR* Path,
    UEdGraphPin** Maximum = nullptr)
{
    auto* Data = Load(Graph, Exec, Path, false);
    auto* Row = Resource(Graph, Pin(Data, TEXT("then")), Inventory,
        CastObject(Graph, Pin(Data, TEXT("ReturnValue")), UResourceData::StaticClass()));
    Pin(Row, TEXT("createIfAmountIsZero"))->DefaultValue = TEXT("false");
    Exec = Pin(Row, TEXT("then"));
    if (Maximum)
    {
        *Maximum = Read(Graph, UCappedResource::StaticClass(), TEXT("MaxAmount"), Pin(Row, TEXT("ReturnValue")));
    }
    return Read(Graph, UCappedResource::StaticClass(), TEXT("currentAmount"), Pin(Row, TEXT("ReturnValue")));
}

// Log both resources for a particular original component.
UEdGraphPin* ManualBalance(UEdGraph* Graph, UEdGraphPin* Exec, UClass* SaveClass, const TCHAR* Phase,
    UEdGraphPin* Inventory, UEdGraphPin* Player = nullptr)
{
    auto* Exist = ManualBranch(Graph, Exec, ManualValid(Graph, Inventory));
    auto* Next = Pin(Exist, TEXT("then"));
    UEdGraphPin* NitraMax = nullptr;
    auto* Nitra = ManualReadBalance(Graph, Next, Inventory, NitraData, Player ? &NitraMax : nullptr);
    auto* Aq = ManualReadBalance(Graph, Next, Inventory, AquarqData);
    auto* Line = ManualText(Graph, TEXT("Nitra-"), ManualFloat(Graph, Nitra));
    Line = ManualText(Graph, nullptr, ManualText(Graph, TEXT("_Aquarq-"), ManualFloat(Graph, Aq)), Line);
    if (Player)
    {
        auto* Cap = Read(Graph, UResourcesComponent::StaticClass(), TEXT("ResourceCap"), Inventory);
        Line = ManualText(Graph, nullptr, ManualText(Graph, TEXT("_BaseCap-"), ManualFloat(Graph, Cap)), Line);
        Line = ManualText(Graph, nullptr, ManualText(Graph, TEXT("_NitraMax-"), ManualFloat(Graph, NitraMax)), Line);
        auto* Name = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"));
        Wire(Player, Name, TEXT("Object"));
        Line = ManualText(Graph, nullptr, ManualText(Graph, TEXT("_"), Line), Pin(Name, TEXT("ReturnValue")));
    }
    auto* Result = ManualRecord(Graph, Next, SaveClass, Phase, Line);
    ManualRecord(Graph, Pin(Exist, TEXT("else")), SaveClass, TEXT("InventoryUnavailable"));
    return Result;
}

// Count only the original game pouch class and subclasses.
UEdGraphPin* ManualPouches(UEdGraph* Graph, UEdGraphPin* Exec, UClass* SaveClass, const TCHAR* Phase)
{
    auto* Query = Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), Exec);
    Pin(Query, TEXT("ActorClass"))->DefaultObject = AResourcePouch::StaticClass();
    auto* Count = Node<UK2Node_CallArrayFunction>(Graph);
    Count->SetFromFunction(UKismetArrayLibrary::StaticClass()->FindFunctionByName(TEXT("Array_Length")));
    Count->AllocateDefaultPins();
    Wire(Pin(Query, TEXT("OutActors")), Count, TEXT("TargetArray"));
    auto* String = Call(Graph, UKismetStringLibrary::StaticClass(), TEXT("Conv_IntToString"));
    Wire(Pin(Count, TEXT("ReturnValue")), String, TEXT("InInt"));
    return ManualRecord(Graph, Pin(Query, TEXT("then")), SaveClass, Phase, Pin(String, TEXT("ReturnValue")));
}

// Read the original inventory accessor on the stock player state.
UEdGraphPin* ManualPlayerResources(UEdGraph* Graph, UEdGraphPin* State)
{
    auto* Inventory = Call(Graph, AFSDPlayerState::StaticClass(), TEXT("GetPlayerResourceComponent"));
    Wire(State, Inventory, TEXT("self"));
    return Pin(Inventory, TEXT("ReturnValue"));
}

// Snapshot the live roster, the team bank, and the number of original pouches.
void ManualSnapshot(UEdGraph* Graph, UEdGraphPin* Exec, UClass* SaveClass, UEdGraphPin* GameState)
{
    auto* Before = ManualPouches(Graph, Exec, SaveClass, TEXT("SnapshotPouches"));
    auto* Team = Read(Graph, AFSDGameState::StaticClass(), TEXT("TeamResources"), GameState);

    auto* Macros = LoadObject<UBlueprint>(nullptr, TEXT("/Engine/EditorBlueprintResources/StandardMacros.StandardMacros"));
    check(Macros);
    auto** ForEach = Macros->MacroGraphs.FindByPredicate([](const UEdGraph* Candidate) {
        return Candidate && Candidate->GetFName() == TEXT("ForEachLoop");
    });
    check(ForEach);
    auto* Loop = Node<UK2Node_MacroInstance>(Graph);
    Loop->SetMacroGraph(*ForEach);
    Loop->AllocateDefaultPins();
    Wire(Read(Graph, AGameStateBase::StaticClass(), TEXT("PlayerArray"), GameState), Loop, TEXT("Array"));
    auto* Both = Node<UK2Node_ExecutionSequence>(Graph);
    Both->AllocateDefaultPins();
    Wire(Before, Both, TEXT("execute"));
    // Run independent records even if a team inventory has not appeared yet.
    Wire(Pin(Both, TEXT("then_0")), Loop, TEXT("Exec"));
    ManualBalance(Graph, Pin(Both, TEXT("then_1")), SaveClass, TEXT("TeamBank"), Team);
    auto* State = CastObject(Graph, Pin(Loop, TEXT("Array Element")), AFSDPlayerState::StaticClass());
    auto* Active = ManualBranch(Graph, Pin(Loop, TEXT("LoopBody")), ManualValid(Graph, State));
    ManualBalance(Graph, Pin(Active, TEXT("then")), SaveClass, TEXT("PlayerBank"), ManualPlayerResources(Graph, State), State);
}

// Build a point in front of the host, offset sideways so the controls are distinct.
UEdGraphPin* ManualChunkPoint(UEdGraph* Graph, UEdGraphPin* Pawn, const TCHAR* Side)
{
    auto* Center = Call(Graph, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
    Wire(Pawn, Center, TEXT("self"));
    auto* Forward = Call(Graph, AActor::StaticClass(), TEXT("GetActorForwardVector"));
    Wire(Pawn, Forward, TEXT("self"));
    auto* Right = Call(Graph, AActor::StaticClass(), TEXT("GetActorRightVector"));
    Wire(Pawn, Right, TEXT("self"));
    auto* ForwardOffset = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Multiply_VectorFloat"));
    Wire(Pin(Forward, TEXT("ReturnValue")), ForwardOffset, TEXT("A"));
    Pin(ForwardOffset, TEXT("B"))->DefaultValue = ManualDistance;
    auto* RightOffset = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Multiply_VectorFloat"));
    Wire(Pin(Right, TEXT("ReturnValue")), RightOffset, TEXT("A"));
    Pin(RightOffset, TEXT("B"))->DefaultValue = Side;
    auto* Ahead = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"));
    Wire(Pin(Center, TEXT("ReturnValue")), Ahead, TEXT("A"));
    Wire(Pin(ForwardOffset, TEXT("ReturnValue")), Ahead, TEXT("B"));
    auto* Offset = Call(Graph, UKismetMathLibrary::StaticClass(), TEXT("Add_VectorVector"));
    Wire(Pin(Ahead, TEXT("ReturnValue")), Offset, TEXT("A"));
    Wire(Pin(RightOffset, TEXT("ReturnValue")), Offset, TEXT("B"));
    return LocationTransform(Graph, TEXT("0.0"), ManualDropHeight, Pin(Offset, TEXT("ReturnValue")));
}

// Spawn an ordinary control or a gold-looking native chunk carrying one Aquarq.
UEdGraphPin* ManualChunk(UEdGraph* Graph, UEdGraphPin* Exec, UClass* SaveClass, UEdGraphPin* Pawn, bool bAquarq)
{
    auto* Data = Load(Graph, Exec, bAquarq ? AquarqData : NitraData, false);
    auto* ResourceData = CastObject(Graph, Pin(Data, TEXT("ReturnValue")), UResourceData::StaticClass());
    auto* DataReady = ManualBranch(Graph, Pin(Data, TEXT("then")), ManualValid(Graph, ResourceData));
    ManualRecord(Graph, Pin(DataReady, TEXT("else")), SaveClass, TEXT("ChunkResourceMissing"));
    auto* Class = Load(Graph, Pin(DataReady, TEXT("then")), bAquarq ? GoldChunk : StockChunk, true);
    const FString Side = bAquarq ? ManualSideGap : FString(TEXT("-")) + ManualSideGap;
    auto* Transform = ManualChunkPoint(Graph, Pawn, *Side);
    auto* Deferred = Spawn(Graph, Pin(Class, TEXT("then")), Pin(Class, TEXT("ReturnValue")), Transform);
    auto* Chunk = CastObject(Graph, Pin(Deferred, TEXT("ReturnValue")), AResourceChunk::StaticClass());
    auto* ValidChunk = ManualBranch(Graph, Pin(Deferred, TEXT("then")), ManualValid(Graph, Chunk));
    ManualRecord(Graph, Pin(ValidChunk, TEXT("else")), SaveClass, TEXT("ChunkSpawnFailed"));
    auto* Next = Set(Graph, Pin(ValidChunk, TEXT("then")), AResourceChunk::StaticClass(), TEXT("ResourceAmount"),
        Chunk, nullptr, TEXT("1.0"));
    if (bAquarq) { Next = Set(Graph, Next, AResourceChunk::StaticClass(), TEXT("ResourceData"), Chunk, ResourceData); }
    auto* Live = Finish(Graph, Next, Chunk, Transform);
    auto* Open = Call(Graph, AResourceChunk::StaticClass(), TEXT("SetCollectOpen"), Pin(Live, TEXT("then")));
    Wire(Chunk, Open, TEXT("self"));
    auto* Actual = Call(Graph, AResourceChunk::StaticClass(), TEXT("GetResourceData"));
    Wire(Chunk, Actual, TEXT("self"));
    auto* Name = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("GetObjectName"));
    Wire(Pin(Actual, TEXT("ReturnValue")), Name, TEXT("Object"));
    auto* Amount = Call(Graph, AResourceChunk::StaticClass(), TEXT("GetResourceAmount"));
    Wire(Chunk, Amount, TEXT("self"));
    auto* Details = ManualText(Graph, nullptr, ManualText(Graph, TEXT("_Amount-"), ManualFloat(Graph, Pin(Amount, TEXT("ReturnValue")))),
        Pin(Name, TEXT("ReturnValue")));
    return ManualRecord(Graph, Pin(Open, TEXT("then")), SaveClass, bAquarq ? TEXT("AquarqChunk") : TEXT("NitraControl"),
        Details);
}

// Bind a host-only test chord without consuming game input.
UEdGraphPin* ManualKey(UEdGraph* Graph, const FKey& Key)
{
    auto* Input = Node<UK2Node_InputKey>(Graph);
    Input->InputKey = Key;
    Input->bControl = true;
    Input->bConsumeInput = false;
    Input->AllocateDefaultPins();
    return Input->GetPressedPin();
}

// Observe stock leave timing and avoid modifying the native bag or the player's inventory.
void ManualWatchLeave(UEdGraph* Graph, UEdGraphPin* Exec, UClass* SaveClass, UEdGraphPin* GameState, UEdGraphPin* Self)
{
    auto* Leave = Node<UK2Node_CustomEvent>(Graph);
    Leave->CustomFunctionName = TEXT("ObserveProbePlayerLeave");
    Leave->AllocateDefaultPins();
    FEdGraphPinType StateType;
    StateType.PinCategory = UEdGraphSchema_K2::PC_Object;
    StateType.PinSubCategoryObject = AFSDPlayerState::StaticClass();
    auto* State = Leave->CreateUserDefinedPin(TEXT("PlayerState"), StateType, EGPD_Output);
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(FBlueprintEditorUtils::FindBlueprintForGraph(Graph));
    auto* Reference = Node<UK2Node_CreateDelegate>(Graph);
    Reference->AllocateDefaultPins();
    Wire(Self, Reference->GetObjectInPin());
    auto* Listen = Node<UK2Node_AddDelegate>(Graph);
    Listen->DelegateReference.SetExternalMember(TEXT("OnPlayerLeave"), AFSDGameState::StaticClass());
    Listen->AllocateDefaultPins();
    Wire(GameState, Listen, TEXT("self"));
    Wire(Reference->GetDelegateOutPin(), Listen->GetDelegatePin());
    Reference->SetFunction(TEXT("ObserveProbePlayerLeave"));
    Wire(Exec, Listen, TEXT("execute"));

    auto* Immediate = ManualPouches(Graph, Pin(Leave, TEXT("then")), SaveClass, TEXT("OnLeavePouches"));
    auto* Sequence = Node<UK2Node_ExecutionSequence>(Graph);
    Sequence->AllocateDefaultPins();
    Wire(Immediate, Sequence, TEXT("execute"));
    auto* Live = ManualBranch(Graph, Pin(Sequence, TEXT("then_0")), ManualValid(Graph, State));
    ManualBalance(Graph, Pin(Live, TEXT("then")), SaveClass, TEXT("OnLeavePlayerBank"), ManualPlayerResources(Graph, State), State);
    ManualRecord(Graph, Pin(Live, TEXT("else")), SaveClass, TEXT("OnLeaveStateUnavailable"));
    ManualPouches(Graph, Delay(Graph, Pin(Sequence, TEXT("then_1")), TEXT("1.0")), SaveClass, TEXT("AfterLeavePouches"));
}

// Author the opt-in host probe for a real mission, with no automatic movement or deposit.
UBlueprint* MakeManualProbe(UClass* SaveClass)
{
    auto* Blueprint = MakeBlueprint(AActor::StaticClass(), FString(ManualMount) + TEXT("InitCave"), TEXT("InitCave"));
    auto* Graph = Blueprint->UbergraphPages[0];
    auto* Begin = Override(Graph, AActor::StaticClass(), TEXT("ReceiveBeginPlay"));
    auto* SelfNode = Node<UK2Node_Self>(Graph);
    SelfNode->AllocateDefaultPins();
    auto* Self = Pin(SelfNode, TEXT("self"));
    auto* Host = Call(Graph, UKismetSystemLibrary::StaticClass(), TEXT("IsServer"));
    auto* Gate = ManualBranch(Graph, Pin(Begin, TEXT("then")), Pin(Host, TEXT("ReturnValue")));
    auto* Controller = Pin(Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetPlayerController")), TEXT("ReturnValue"));
    auto* NativeState = Pin(Call(Graph, UGameplayStatics::StaticClass(), TEXT("GetGameState")), TEXT("ReturnValue"));
    auto* GameState = CastObject(Graph, NativeState, AFSDGameState::StaticClass());
    auto* Ready = ManualBranch(Graph, Delay(Graph, Pin(Gate, TEXT("then")), TEXT("2.0")), ManualValid(Graph, Controller));
    ManualRecord(Graph, Pin(Ready, TEXT("else")), SaveClass, TEXT("ControllerUnavailable"));
    auto* Enable = Call(Graph, AActor::StaticClass(), TEXT("EnableInput"), Pin(Ready, TEXT("then")));
    Wire(Controller, Enable, TEXT("PlayerController"));
    auto* Record = ManualRecord(Graph, Pin(Enable, TEXT("then")), SaveClass, TEXT("Ready"));
    auto* Observe = ManualBranch(Graph, Record, ManualValid(Graph, GameState));
    ManualWatchLeave(Graph, Pin(Observe, TEXT("then")), SaveClass, GameState, Self);
    ManualRecord(Graph, Pin(Observe, TEXT("else")), SaveClass, TEXT("GameStateUnavailable"));

    auto* Possessed = Call(Graph, AController::StaticClass(), TEXT("K2_GetPawn"));
    Wire(Controller, Possessed, TEXT("self"));
    auto* Pawn = Pin(Possessed, TEXT("ReturnValue"));
    auto* CanSpawn = ManualBranch(Graph, ManualKey(Graph, EKeys::F7), ManualValid(Graph, Pawn));
    auto* Start = ManualPouches(Graph, Pin(CanSpawn, TEXT("then")), SaveClass, TEXT("BeforeSpawnPouches"));
    auto* Control = ManualChunk(Graph, Start, SaveClass, Pawn, false);
    auto* Off = Call(Graph, UGameplayStatics::StaticClass(), TEXT("HasLaunchOption"));
    Pin(Off, TEXT("OptionToCheck"))->DefaultValue = TEXT("LLPProbeNoAquarq");
    auto* Mode = ManualBranch(Graph, Control, Pin(Off, TEXT("ReturnValue")));
    ManualRecord(Graph, Pin(Mode, TEXT("then")), SaveClass, TEXT("AquarqDisabled"));
    ManualChunk(Graph, Pin(Mode, TEXT("else")), SaveClass, Pawn, true);
    auto* CanRead = ManualBranch(Graph, ManualKey(Graph, EKeys::F8), ManualValid(Graph, GameState));
    ManualSnapshot(Graph, Pin(CanRead, TEXT("then")), SaveClass, GameState);
    return Blueprint;
}
