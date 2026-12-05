// Reconcile retained stock items with native deposits and observe player departures.

// Reject a cached bank when the player is no longer near its owning actor.
constexpr TCHAR BetaBankRange[] = TEXT("650.0");
// A nearby stock bag suggests that logout might have already copied the native balance.
constexpr TCHAR BetaPouchRange[] = TEXT("300.0");
// Ordinary pouches already lying in the cave cannot contain this departure's inventory.
constexpr TCHAR BetaNewPouchAge[] = TEXT("0.5");

// Match the departing state and current pawn against the authoritative live roster.
UEdGraphPin* BetaLiveDepositOwner(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Owner, UEdGraphPin* Pawn)
{
    Exec = B.Require(Exec, ManualValid(B.Graph, Owner));
    Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"), B.Contains(BetaDeparted, Owner)));
    Exec = B.Require(Exec, ManualValid(B.Graph, Pawn));
    auto* GetController = Call(B.Graph, APawn::StaticClass(), TEXT("GetController"));
    Wire(Pawn, GetController, TEXT("self"));
    auto* Controller = CastObject(B.Graph, Pin(GetController, TEXT("ReturnValue")), APlayerController::StaticClass());
    Exec = B.Require(Exec, ManualValid(B.Graph, Controller));
    Exec = B.Require(Exec, B.Math(TEXT("EqualEqual_ObjectObject"),
        Read(B.Graph, AController::StaticClass(), TEXT("PlayerState"), Controller), Owner));
    auto* State = Pin(Call(B.Graph, UGameplayStatics::StaticClass(), TEXT("GetGameState")), TEXT("ReturnValue"));
    Exec = B.Require(Exec, ManualValid(B.Graph, State));
    auto* Contains = Node<UK2Node_CallArrayFunction>(B.Graph);
    Contains->SetFromFunction(UKismetArrayLibrary::StaticClass()->FindFunctionByName(TEXT("Array_Contains")));
    Contains->AllocateDefaultPins();
    Wire(Read(B.Graph, AGameStateBase::StaticClass(), TEXT("PlayerArray"), State), Contains, TEXT("TargetArray"));
    Wire(Owner, Contains, TEXT("ItemToFind"));
    return B.Require(Exec, Pin(Contains, TEXT("ReturnValue")));
}

// Read the bank selected by the native interaction component.
UEdGraphPin* BetaActiveBank(const FBetaGraph& B, UEdGraphPin* Pawn)
{
    auto* Use = B.Component(Pawn, UCharacterUseComponent::StaticClass());
    auto* Active = Call(B.Graph, UCharacterUseComponent::StaticClass(), TEXT("GetActiveUsable"));
    Wire(Use, Active, TEXT("self"));
    return CastObject(B.Graph, Pin(Active, TEXT("ReturnValue")), UResourceBank::StaticClass());
}

// Remember the owning actor of the original deposit bank while its interaction is active.
void BetaRememberDepositBank(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Owner, UEdGraphPin* Bank)
{
    Exec = B.Require(Exec, ManualValid(B.Graph, Bank));
    auto* BankOwner = Call(B.Graph, UActorComponent::StaticClass(), TEXT("GetOwner"));
    Wire(Bank, BankOwner, TEXT("self"));
    auto* Actor = Pin(BankOwner, TEXT("ReturnValue"));
    Exec = B.Require(Exec, ManualValid(B.Graph, Actor));
    B.Edit(Exec, TEXT("Map_Add"), BetaBanks, Owner, Actor);
}

// Subtract a settled or departed amount from the tracked total for that original resource row.
UEdGraphPin* BetaReduceTotal(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Row, UEdGraphPin* Amount)
{
    auto* Difference = B.Math(TEXT("Subtract_FloatFloat"), B.Find(BetaTotals, Row), Amount);
    auto* Balance = B.Math(TEXT("FMax"), Difference, nullptr, TEXT("0.0"));
    return B.Edit(Exec, TEXT("Map_Add"), BetaTotals, Row, Balance);
}

// Free the slot when the last unit leaves the native inventory.
void BetaFreeCarrySlot(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Owner)
{
    auto* Count = B.Math(TEXT("Subtract_IntInt"), B.Find(BetaCounts, Owner), nullptr, TEXT("1"));
    B.Edit(Exec, TEXT("Map_Add"), BetaCounts, Owner, B.Math(TEXT("Max"), Count, nullptr, TEXT("0")));
}

// Discard one ledger entry and optionally destroy its original actor.
void BetaReleaseSource(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source,
    UEdGraphPin* Owner, UEdGraphPin* Row, bool bDestroy = true)
{
    auto* Ordered = B.Sequence(Exec);
    auto* Empty = B.Require(Pin(Ordered, TEXT("then_0")),
        B.Math(TEXT("LessEqual_FloatFloat"), B.Find(BetaTotals, Row), nullptr, BetaAmountTolerance));
    B.Edit(Empty, TEXT("Map_Remove"), BetaTotals, Row);
    auto* Slot = B.Sequence(Pin(Ordered, TEXT("then_1")));
    auto* StillHeld = B.Require(Pin(Slot, TEXT("then_0")),
        B.Math(TEXT("Greater_FloatFloat"), B.Find(BetaRemaining, Source), nullptr, BetaAmountTolerance));
    BetaFreeCarrySlot(B, StillHeld, Owner);
    auto* Next = B.Edit(Pin(Slot, TEXT("then_1")), TEXT("Map_Remove"), BetaRemaining, Source);
    Next = B.Edit(Next, TEXT("Map_Remove"), BetaRows, Source);
    Next = B.Edit(Next, TEXT("Map_Remove"), BetaResources, Source);
    Next = B.Edit(Next, TEXT("Map_Remove"), BetaOwners, Source);
    Next = B.Edit(Next, TEXT("Map_Remove"), BetaPhysics, Source);
    Next = B.Edit(Next, TEXT("Map_Remove"), BetaBonus, Source);
    Next = B.Edit(Next, TEXT("Map_Remove"), BetaByPiece, Source);
    Next = B.Edit(Next, TEXT("Map_Remove"), BetaDepositBanks, Source);
    Next = B.Edit(Next, TEXT("Map_Remove"), BetaDepositPawns, Source);
    Next = B.OrderItem(Next, TEXT("Array_RemoveItem"), Source);
    if (!bDestroy) { return; }
    Next = B.Require(Next, ManualValid(B.Graph, Source));
    auto* Destroy = Call(B.Graph, AActor::StaticClass(), TEXT("K2_DestroyActor"), Next);
    Wire(Source, Destroy, TEXT("self"));
}

// Capture the native bank at the last debit so later ticks cannot substitute another one.
void BetaCaptureDeposit(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source,
    UEdGraphPin* Owner, UEdGraphPin* Pawn)
{
    auto* Bank = B.Find(BetaBanks, Owner);
    auto* Context = ManualBranch(B.Graph, Exec, ManualValid(B.Graph, Bank));
    B.Log(Pin(Context, TEXT("else")), TEXT("BetaDepositCallbackNoBank"), Source);
    auto* Distance = Call(B.Graph, AActor::StaticClass(), TEXT("GetDistanceTo"));
    Wire(Pawn, Distance, TEXT("self"));
    Wire(Bank, Distance, TEXT("OtherActor"));
    auto* Nearby = ManualBranch(B.Graph, Pin(Context, TEXT("then")),
        B.Math(TEXT("LessEqual_FloatFloat"), Pin(Distance, TEXT("ReturnValue")), nullptr, BetaBankRange));
    B.Log(Pin(Nearby, TEXT("else")), TEXT("BetaDepositCallbackBankTooFar"), Source);
    auto* Captured = B.Edit(Pin(Nearby, TEXT("then")), TEXT("Map_Add"), BetaDepositBanks, Source, Bank);
    B.Edit(Captured, TEXT("Map_Add"), BetaDepositPawns, Source, Pawn);
}

// Attribute a stock debit to the oldest retained source for this player's native row.
void BetaConsumeDeposit(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source,
    UEdGraphPin* Owner, UEdGraphPin* Row, UEdGraphPin* Pawn)
{
    auto* Remaining = B.Find(BetaRemaining, Source);
    auto* Difference = B.Math(TEXT("Subtract_FloatFloat"), B.Find(BetaTotals, Row), BetaAmount(B, Row));
    auto* Changed = B.Math(TEXT("FMin"), Remaining, Difference);
    auto* Current = B.Require(Exec, B.Math(TEXT("Greater_FloatFloat"), Changed, nullptr, BetaAmountTolerance));
    Current = B.Store(Current, BetaChanged, Changed);
    Current = BetaReduceTotal(B, Current, Row, B.Get(BetaChanged));
    auto* After = B.Math(TEXT("FMax"), B.Math(TEXT("Subtract_FloatFloat"), Remaining, B.Get(BetaChanged)),
        nullptr, TEXT("0.0"));
    Current = B.Edit(Current, TEXT("Map_Add"), BetaRemaining, Source, After);
    Current = B.Log(Current, TEXT("BetaInventoryDebit"), Source, B.Get(BetaChanged));
    auto* Drained = B.Require(Current,
        B.Math(TEXT("LessEqual_FloatFloat"), B.Find(BetaRemaining, Source), nullptr, BetaAmountTolerance));
    auto* Final = B.Sequence(Drained);
    BetaFreeCarrySlot(B, Pin(Final, TEXT("then_0")), Owner);
    BetaCaptureDeposit(B, Pin(Final, TEXT("then_1")), Source, Owner, Pawn);
}

// Add only the value above the stock count, retaining any rejected portion for the next tick.
void BetaSettleBonus(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source)
{
    auto* Bonus = B.Find(BetaBonus, Source);
    Exec = B.Require(Exec, B.Math(TEXT("Greater_FloatFloat"), Bonus, nullptr, BetaAmountTolerance));
    auto* State = CastObject(B.Graph, Pin(Call(B.Graph, UGameplayStatics::StaticClass(), TEXT("GetGameState")),
        TEXT("ReturnValue")), AFSDGameState::StaticClass());
    Exec = B.Require(Exec, ManualValid(B.Graph, State));
    auto* Team = Read(B.Graph, AFSDGameState::StaticClass(), TEXT("TeamResources"), State);
    Exec = B.Require(Exec, ManualValid(B.Graph, Team));
    auto* Data = B.Find(BetaResources, Source);
    Exec = B.Require(Exec, ManualValid(B.Graph, Data));
    auto* Lookup = Resource(B.Graph, Exec, Team, Data);
    auto* TeamRow = Pin(Lookup, TEXT("ReturnValue"));
    Exec = B.Require(Pin(Lookup, TEXT("then")), ManualValid(B.Graph, TeamRow));
    Exec = BetaAddNative(B, Exec, TeamRow, Bonus);
    auto* Added = B.Math(TEXT("FMax"), B.Get(BetaChanged), nullptr, TEXT("0.0"));
    auto* Outstanding = B.Math(TEXT("FMax"), B.Math(TEXT("Subtract_FloatFloat"), Bonus, Added), nullptr, TEXT("0.0"));
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaBonus, Source, Outstanding);
    B.Log(Exec, TEXT("BetaValueSettled"), Source, Added);
}

// Finish a drained item once, using the bank and payer captured at the last debit.
void BetaFinishDeposit(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source, UEdGraphPin* Owner, UEdGraphPin* Row)
{
    Exec = B.Require(Exec, B.Contains(BetaOwners, Source));
    Exec = B.Require(Exec, B.Math(TEXT("LessEqual_FloatFloat"), B.Find(BetaRemaining, Source), nullptr, BetaAmountTolerance));
    auto* Payment = B.Sequence(Exec);
    BetaSettleBonus(B, Pin(Payment, TEXT("then_0")), Source);
    Exec = B.Require(Pin(Payment, TEXT("then_1")),
        B.Math(TEXT("LessEqual_FloatFloat"), B.Find(BetaBonus, Source), nullptr, BetaAmountTolerance));

    auto* Item = CastObject(B.Graph, Source, ACarriableItem::StaticClass());
    auto* Bank = B.Find(BetaDepositBanks, Source);
    auto* Pawn = B.Find(BetaDepositPawns, Source);
    auto* HasContext = B.Math(TEXT("BooleanAND"), ManualValid(B.Graph, Bank), ManualValid(B.Graph, Pawn));
    auto* CanReplay = B.Math(TEXT("BooleanAND"), HasContext, ManualValid(B.Graph, Item));
    if (B.SaveClass)
    {
        CanReplay = B.Math(TEXT("BooleanAND"), CanReplay,
            B.Math(TEXT("Not_PreBool"), B.Option(TEXT("LLPBetaSkipDepositCallbacks"))));
    }
    auto* Complete = ManualBranch(B.Graph, Exec, CanReplay);
    auto* Invoke = Call(B.Graph, ACarriableItem::StaticClass(), TEXT("Receive_OnDeposited"), Pin(Complete, TEXT("then")));
    Wire(Item, Invoke, TEXT("self"));
    Wire(Pawn, Invoke, TEXT("fromPlayer"));
    Wire(Bank, Invoke, TEXT("toActor"));
    auto* Invoked = B.Log(Pin(Invoke, TEXT("then")), TEXT("BetaDepositCallback"), Source);
    BetaReleaseSource(B, Invoked, Source, Owner, Row);

    // A drained item with lost context stays hidden until the cave unloads.
    auto* Unavailable = B.Log(Pin(Complete, TEXT("else")), TEXT("BetaDepositCallbackUnavailable"), Source);
    BetaReleaseSource(B, Unavailable, Source, Owner, Row, false);
}

// Reconcile native deposits per player and resource in pickup order.
void BetaObserveDeposits(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* ChangedRow = nullptr)
{
    auto* Sources = BetaEachSource(B, Exec);
    auto* Source = Pin(Sources, TEXT("Array Element"));
    auto* Owner = B.Find(BetaOwners, Source);
    auto* Row = B.Find(BetaRows, Source);
    auto* Pawn = BetaPawn(B, Owner);
    auto* Current = Pin(Sources, TEXT("LoopBody"));
    if (ChangedRow) { Current = B.Require(Current, B.Math(TEXT("EqualEqual_ObjectObject"), Row, ChangedRow)); }
    auto* Reconcile = B.Sequence(Current);
    Current = Pin(Reconcile, TEXT("then_0"));
    Current = BetaLiveDepositOwner(B, Current, Owner, Pawn);
    auto* Location = Call(B.Graph, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
    Wire(Pawn, Location, TEXT("self"));
    Current = B.Edit(Current, TEXT("Map_Add"), BetaLocations, Owner, Pin(Location, TEXT("ReturnValue")));
    Current = B.Require(Current, ManualValid(B.Graph, B.Component(Pawn, UCharacterUseComponent::StaticClass())));
    auto* Bank = BetaActiveBank(B, Pawn);
    if (ChangedRow) { Current = B.Require(Current, ManualValid(B.Graph, Bank)); }
    auto* Ordered = B.Sequence(Current);
    BetaRememberDepositBank(B, Pin(Ordered, TEXT("then_0")), Owner, Bank);
    Current = B.Require(Pin(Ordered, TEXT("then_1")), ManualValid(B.Graph, Row));
    BetaConsumeDeposit(B, Current, Source, Owner, Row, Pawn);
    BetaFinishDeposit(B, Pin(Reconcile, TEXT("then_1")), Source, Owner, Row);
}

// Declare an event and refresh the class skeleton for delegate and self-call pin resolution.
UK2Node_CustomEvent* BetaEvent(const FBetaGraph& B, const TCHAR* Name, const TCHAR* Parameter, UClass* Type,
    const TCHAR* FloatParameter = nullptr)
{
    auto* Event = Node<UK2Node_CustomEvent>(B.Graph);
    Event->CustomFunctionName = FName(Name);
    Event->AllocateDefaultPins();
    FEdGraphPinType ObjectType;
    ObjectType.PinCategory = UEdGraphSchema_K2::PC_Object;
    ObjectType.PinSubCategoryObject = Type;
    Event->CreateUserDefinedPin(FName(Parameter), ObjectType, EGPD_Output);
    if (FloatParameter)
    {
        FEdGraphPinType FloatType;
        FloatType.PinCategory = UEdGraphSchema_K2::PC_Float;
        Event->CreateUserDefinedPin(FName(FloatParameter), FloatType, EGPD_Output);
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(B.Blueprint);
    return Event;
}

// Flush a stock transfer immediately, including a deposit followed by a same-frame logout.
void BetaBindRowChanges(const FBetaGraph& B)
{
    auto* Event = BetaEvent(B, TEXT("OnLootInventoryChanged"), TEXT("Resource"), UCappedResource::StaticClass(), TEXT("amount"));
    auto* Row = Pin(Event, TEXT("Resource"));
    auto* Ready = B.Require(Pin(Event, TEXT("then")),
        B.Math(TEXT("EqualEqual_IntInt"), B.Get(BetaInventoryDepth), nullptr, TEXT("0")));
    Ready = B.Require(Ready, B.Math(TEXT("Greater_FloatFloat"), B.Find(BetaTotals, Row), Pin(Event, TEXT("amount"))));
    auto* Ordered = BetaInventoryTransaction(B, Ready);
    BetaObserveDeposits(B, Pin(Ordered, TEXT("then_0")), Row);
}

// Require a clear area before attempting to remove material from the leaving player's row.
UEdGraphPin* BetaClearOfPouches(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Location)
{
    auto* Clear = Call(B.Graph, UKismetSystemLibrary::StaticClass(), TEXT("MakeLiteralFloat"));
    Pin(Clear, TEXT("Value"))->DefaultValue = TEXT("0.0");
    auto* Found = Call(B.Graph, UKismetSystemLibrary::StaticClass(), TEXT("MakeLiteralFloat"));
    Pin(Found, TEXT("Value"))->DefaultValue = TEXT("1.0");
    Exec = B.Store(Exec, BetaChanged, Pin(Clear, TEXT("ReturnValue")));
    auto* Query = Call(B.Graph, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), Exec);
    Pin(Query, TEXT("ActorClass"))->DefaultObject = AResourcePouch::StaticClass();
    auto* Each = B.Each(Pin(Query, TEXT("then")), Pin(Query, TEXT("OutActors")), true);
    auto* Pouch = Pin(Each, TEXT("Array Element"));
    auto* PouchLocation = Call(B.Graph, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
    Wire(Pouch, PouchLocation, TEXT("self"));
    auto* Distance = B.Math(TEXT("VSize"), B.Math(TEXT("Subtract_VectorVector"),
        Pin(PouchLocation, TEXT("ReturnValue")), Location));
    auto* Time = Call(B.Graph, AActor::StaticClass(), TEXT("GetGameTimeSinceCreation"));
    Wire(Pouch, Time, TEXT("self"));
    auto* Valid = B.Require(Pin(Each, TEXT("LoopBody")), ManualValid(B.Graph, Pouch));
    Valid = B.Require(Valid, B.Math(TEXT("LessEqual_FloatFloat"), Pin(Time, TEXT("ReturnValue")), nullptr, BetaNewPouchAge));
    auto* Nearby = B.Require(Valid, B.Math(TEXT("LessEqual_FloatFloat"), Distance, nullptr, BetaPouchRange));
    Wire(B.Store(Nearby, BetaChanged, Pin(Found, TEXT("ReturnValue"))), Each, TEXT("Break"));
    return B.Require(Pin(Each, TEXT("Completed")), BetaEqualAmounts(B, B.Get(BetaChanged), nullptr, TEXT("0.0")));
}

// Restore the exact debit if scatter fails, temporarily allowing an over-cap balance.
void BetaRollbackScatter(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source, UEdGraphPin* Row)
{
    auto* Ordered = B.Sequence(Exec);
    auto* Debited = B.Require(Pin(Ordered, TEXT("then_0")),
        B.Math(TEXT("Greater_FloatFloat"), B.Get(BetaChanged), nullptr, TEXT("0.0")));
    Debited = B.Store(Debited, BetaMaxBefore, Read(B.Graph, UCappedResource::StaticClass(), TEXT("MaxAmount"), Row));
    auto* Space = B.Math(TEXT("FMax"), B.Get(BetaMaxBefore), B.Get(BetaBefore));
    Debited = Set(B.Graph, Debited, UCappedResource::StaticClass(), TEXT("MaxAmount"), Row, Space);
    auto* Refund = Call(B.Graph, UCappedResource::StaticClass(), TEXT("Add"), Debited);
    Wire(Row, Refund, TEXT("self"));
    Wire(B.Get(BetaChanged), Refund, TEXT("Amount"));
    Set(B.Graph, Pin(Refund, TEXT("then")), UCappedResource::StaticClass(), TEXT("MaxAmount"), Row, B.Get(BetaMaxBefore));
    auto* Balanced = ManualBranch(B.Graph, Pin(Ordered, TEXT("then_1")),
        BetaEqualAmounts(B, BetaAmount(B, Row), B.Get(BetaBefore)));
    B.Log(Pin(Balanced, TEXT("then")), TEXT("BetaScatterRolledBack"), Source, B.Get(BetaChanged));
    B.Log(Pin(Balanced, TEXT("else")), TEXT("BetaScatterRollbackMismatch"), Source, B.Get(BetaChanged));
}

// Remove the player's counted unit before the native pouch takes its inventory snapshot.
void BetaTryScatter(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source, UEdGraphPin* Owner, UEdGraphPin* Row)
{
    Exec = B.Require(Exec, B.Contains(BetaLocations, Owner));
    Exec = B.Require(Exec, ManualValid(B.Graph, Source));
    Exec = B.Require(Exec, ManualValid(B.Graph, Row));
    auto* Location = B.Find(BetaLocations, Owner);
    auto* Remaining = B.Find(BetaRemaining, Source);
    Exec = B.Require(Exec, B.Math(TEXT("Greater_FloatFloat"), Remaining, nullptr, BetaAmountTolerance));
    // Native Gems can retain a fractional remainder when stock deposits transfer part of a piece.
    auto* Gem = CastObject(B.Graph, Source, AGem::StaticClass());
    Exec = B.Require(Exec, B.Math(TEXT("BooleanOR"), ManualValid(B.Graph, Gem),
        BetaEqualAmounts(B, Remaining, nullptr, TEXT("1.0"))));
    auto* Shortage = B.Math(TEXT("Subtract_FloatFloat"), B.Find(BetaTotals, Row), BetaAmount(B, Row));
    Exec = B.Require(Exec, B.Math(TEXT("LessEqual_FloatFloat"), Shortage, nullptr, BetaAmountTolerance));
    Exec = BetaClearOfPouches(B, Exec, Location);

    Exec = B.Store(Exec, BetaBefore, BetaAmount(B, Row));
    Exec = BetaDeduct(B, Exec, Row, Remaining);
    auto* Debit = B.Math(TEXT("Subtract_FloatFloat"), B.Get(BetaBefore), BetaAmount(B, Row));
    Exec = B.Store(Exec, BetaChanged, Debit);
    auto* Verified = ManualBranch(B.Graph, Exec, BetaEqualAmounts(B, B.Get(BetaChanged), Remaining));
    BetaRollbackScatter(B, Pin(Verified, TEXT("else")), Source, Row);

    auto* Move = Call(B.Graph, AActor::StaticClass(), TEXT("K2_SetActorLocation"), Pin(Verified, TEXT("then")));
    Wire(Source, Move, TEXT("self"));
    Wire(Location, Move, TEXT("NewLocation"));
    Pin(Move, TEXT("bTeleport"))->DefaultValue = TEXT("true");
    auto* Moved = ManualBranch(B.Graph, Pin(Move, TEXT("then")), Pin(Move, TEXT("ReturnValue")));
    BetaRollbackScatter(B, Pin(Moved, TEXT("else")), Source, Row);

    auto* Restored = B.Sequence(Pin(Moved, TEXT("then")));
    auto* GemPresent = B.Require(Pin(Restored, TEXT("then_0")), ManualValid(B.Graph, Gem));
    Set(B.Graph, GemPresent, AGem::StaticClass(), TEXT("ResourceAmount"), Gem,
        B.Math(TEXT("Add_FloatFloat"), Remaining, B.Find(BetaBonus, Source)));
    Exec = BetaReduceTotal(B, Pin(Restored, TEXT("then_1")), Row, Remaining);
    Exec = BetaVisible(B, Exec, Source, true);
    Exec = B.Log(Exec, TEXT("BetaScatterRestored"), Source, Remaining);
    BetaReleaseSource(B, Exec, Source, Owner, Row, false);
}

// Preserve additional value on the ground if stock logout already took the count.
void BetaRestoreUnpaidValue(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source,
    UEdGraphPin* Owner, UEdGraphPin* Row)
{
    auto* Bonus = B.Find(BetaBonus, Source);
    Exec = B.Require(Exec, B.Math(TEXT("Greater_FloatFloat"), Bonus, nullptr, BetaAmountTolerance));
    auto* Gem = CastObject(B.Graph, Source, AGem::StaticClass());
    Exec = B.Require(Exec, ManualValid(B.Graph, Gem));
    Exec = Set(B.Graph, Exec, AGem::StaticClass(), TEXT("ResourceAmount"), Gem, Bonus);
    // The base unit remains in the stock snapshot. Only its unpaid value is restored.
    auto* Restore = B.Sequence(Exec);
    auto* Position = B.Require(Pin(Restore, TEXT("then_0")), B.Contains(BetaLocations, Owner));
    auto* Move = Call(B.Graph, AActor::StaticClass(), TEXT("K2_SetActorLocation"), Position);
    Wire(Gem, Move, TEXT("self"));
    Wire(B.Find(BetaLocations, Owner), Move, TEXT("NewLocation"));
    Pin(Move, TEXT("bTeleport"))->DefaultValue = TEXT("true");
    Exec = BetaReduceTotal(B, Pin(Restore, TEXT("then_1")), Row, B.Find(BetaRemaining, Source));
    Exec = BetaVisible(B, Exec, Source, true);
    BetaReleaseSource(B, Exec, Source, Owner, Row, false);
}

// Dispatch the common departure event through the generated class's self reference.
void BetaDispatchDeparture(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Player)
{
    auto* Dispatch = Node<UK2Node_CallFunction>(B.Graph);
    Dispatch->FunctionReference.SetSelfMember(TEXT("DropDepartingInventory"));
    Dispatch->AllocateDefaultPins();
    Wire(Exec, Dispatch, TEXT("execute"));
    Wire(Player, Dispatch, TEXT("PlayerState"));
}

// Scatter by-piece loot. Preserve the native pouch for rows that already hold actual material.
void BetaBindLeave(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* State)
{
    auto* Drop = BetaEvent(B, TEXT("DropDepartingInventory"), TEXT("PlayerState"), AFSDPlayerState::StaticClass());
    auto* Leave = BetaEvent(B, TEXT("OnLootPlayerLeaving"), TEXT("PlayerState"), AFSDPlayerState::StaticClass());
    auto* Join = BetaEvent(B, TEXT("OnLootPlayerJoining"), TEXT("PlayerState"), AFSDPlayerState::StaticClass());
    auto* End = BetaEvent(B, TEXT("OnLootPawnDestroyed"), TEXT("DestroyedActor"), AActor::StaticClass());
    auto* Bound = BetaListen(B, Exec, State, AFSDGameState::StaticClass(), TEXT("OnPlayerLeave"), TEXT("OnLootPlayerLeaving"));
    BetaListen(B, Bound, State, AFSDGameState::StaticClass(), TEXT("OnPlayerJoined"), TEXT("OnLootPlayerJoining"));
    B.Edit(Pin(Join, TEXT("then")), TEXT("Map_Remove"), BetaDeparted, Pin(Join, TEXT("PlayerState")));
    BetaDispatchDeparture(B, Pin(Leave, TEXT("then")), Pin(Leave, TEXT("PlayerState")));

    // During controller destruction, the possessed pawn can be destroyed before the roster callback.
    auto* Pawn = Pin(End, TEXT("DestroyedActor"));
    auto* PreviousOwner = B.Find(BetaPawnOwners, Pawn);
    auto* SamePawn = B.Math(TEXT("EqualEqual_ObjectObject"), B.Find(BetaOwnerPawns, PreviousOwner), Pawn);
    auto* Early = B.Require(Pin(End, TEXT("then")), SamePawn);
    auto* Controller = B.Find(BetaControllers, PreviousOwner);
    Early = B.Require(Early, ManualValid(B.Graph, Controller));
    auto* Destroying = Call(B.Graph, AActor::StaticClass(), TEXT("IsActorBeingDestroyed"));
    Wire(Controller, Destroying, TEXT("self"));
    BetaDispatchDeparture(B, B.Require(Early, Pin(Destroying, TEXT("ReturnValue"))), PreviousOwner);

    auto* Owner = Pin(Drop, TEXT("PlayerState"));
    auto* Leaving = B.Require(Pin(Drop, TEXT("then")), ManualValid(B.Graph, Owner));
    Leaving = B.Require(Leaving, B.Math(TEXT("Not_PreBool"), B.Contains(BetaDeparted, Owner)));
    auto* Mark = Call(B.Graph, UBlueprintMapLibrary::StaticClass(), TEXT("Map_Add"), Leaving);
    Wire(B.Get(BetaDeparted), Mark, TEXT("TargetMap"));
    Wire(Owner, Mark, TEXT("Key"));
    Pin(Mark, TEXT("Value"))->DefaultValue = TEXT("true");
    auto* Transaction = BetaInventoryTransaction(B, Pin(Mark, TEXT("then")));
    auto* Sources = BetaEachSource(B, Pin(Transaction, TEXT("then_0")));
    auto* Source = Pin(Sources, TEXT("Array Element"));
    auto* IsOwner = B.Math(TEXT("EqualEqual_ObjectObject"), B.Find(BetaOwners, Source), Owner);
    auto* Selected = B.Require(Pin(Sources, TEXT("LoopBody")), IsOwner);
    auto* Row = B.Find(BetaRows, Source);
    auto* Remaining = B.Find(BetaRemaining, Source);
    // A fully debited item can still have a team credit to settle after logout.
    Selected = B.Require(Selected, B.Math(TEXT("Greater_FloatFloat"), Remaining, nullptr, BetaAmountTolerance));
    auto* Policy = B.Sequence(Selected);
    auto* Scatter = B.Require(Pin(Policy, TEXT("then_0")), B.Find(BetaByPiece, Source));
    BetaTryScatter(B, Scatter, Source, Owner, Row);
    auto* Unresolved = B.Require(Pin(Policy, TEXT("then_1")), B.Contains(BetaOwners, Source));
    auto* Preserve = B.Sequence(Unresolved);
    BetaRestoreUnpaidValue(B, Pin(Preserve, TEXT("then_0")), Source, Owner, Row);
    auto* Merged = B.Require(Pin(Preserve, TEXT("then_1")), B.Contains(BetaOwners, Source));
    Merged = B.Log(Merged, TEXT("BetaLeaveNativePouch"), Source, Remaining);
    Merged = BetaReduceTotal(B, Merged, Row, Remaining);
    BetaReleaseSource(B, Merged, Source, Owner, Row);
    auto* Cleared = B.Edit(Pin(Sources, TEXT("Completed")), TEXT("Map_Remove"), BetaCounts, Owner);
    Cleared = B.Edit(Cleared, TEXT("Map_Remove"), BetaBanks, Owner);
    Cleared = B.Edit(Cleared, TEXT("Map_Remove"), BetaPawnOwners, B.Find(BetaOwnerPawns, Owner));
    Cleared = B.Edit(Cleared, TEXT("Map_Remove"), BetaOwnerPawns, Owner);
    Cleared = B.Edit(Cleared, TEXT("Map_Remove"), BetaControllers, Owner);
    B.Edit(Cleared, TEXT("Map_Remove"), BetaLocations, Owner);
}
