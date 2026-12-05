// Convert eligible real carryables to attributed native inventory credits on the host.

// Resolve the stock capacity before comparing an integer large-item count.
constexpr TCHAR BetaEffectiveCap[] = TEXT("EffectiveCapacity");
// Start with the ordinary unupgraded capacity when the native base is unavailable.
constexpr TCHAR BetaDefaultCap[] = TEXT("40.0");
// The crashed pod controls this replicated field independently of a gem's release flag.
constexpr TCHAR MemoryCoreUnlockField[] = TEXT("IsUnlocked");

// Declare the stock Season 07 Blueprint for the generated property read.
UClass* MakeMemoryCoreType()
{
    auto* Stock = MakeBlueprint(AGem::StaticClass(),
        TEXT("/Game/GameElements/GameEvents/GravitySalvage/BP_SalvagedDataCore"), TEXT("BP_SalvagedDataCore"));
    BetaMember(Stock, MemoryCoreUnlockField, UEdGraphSchema_K2::PC_Boolean);
    Save(Stock, FPackageName::GetAssetPackageExtension());
    return Stock->GeneratedClass;
}

// Read the original native avatar's linked controller.
UEdGraphPin* BetaController(const FBetaGraph& B, UEdGraphPin* Pawn)
{
    auto* Result = Call(B.Graph, APawn::StaticClass(), TEXT("GetController"));
    Wire(Pawn, Result, TEXT("self"));
    return CastObject(B.Graph, Pin(Result, TEXT("ReturnValue")), APlayerController::StaticClass());
}

// Preserve the native base and add the equipped armor and Deep Pockets modifier.
UEdGraphPin* BetaReadCapacity(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Pawn, UEdGraphPin* Inventory)
{
    auto* Base = B.Math(TEXT("FMax"), Read(B.Graph, UResourcesComponent::StaticClass(), TEXT("ResourceCap"), Inventory),
        nullptr, BetaDefaultCap);
    auto* AssignBase = B.Store(Exec, BetaEffectiveCap, Base);
    auto* Both = B.Sequence(AssignBase);
    auto* Stats = B.Component(Pawn, UPawnStatsComponent::StaticClass());
    auto* HasStats = B.Require(Pin(Both, TEXT("then_0")), ManualValid(B.Graph, Stats));
    auto* LoadStat = Load(B.Graph, HasStats, BetaCapacityStat, false);
    auto* Stat = CastObject(B.Graph, Pin(LoadStat, TEXT("ReturnValue")), UPawnStat::StaticClass());
    auto* HasStat = B.Require(Pin(LoadStat, TEXT("then")), ManualValid(B.Graph, Stat));
    auto* Mod = Call(B.Graph, UPawnStatsComponent::StaticClass(), TEXT("GetStatValue"));
    Wire(Stats, Mod, TEXT("self"));
    Wire(Stat, Mod, TEXT("Stat"));
    B.Store(HasStat, BetaEffectiveCap, B.Math(TEXT("Add_FloatFloat"), Base, Pin(Mod, TEXT("ReturnValue"))));
    return Pin(Both, TEXT("then_1"));
}

// Credit an entire original item or refund a partial credit and keep the source usable.
UEdGraphPin* BetaCredit(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Source, UEdGraphPin* State,
    UEdGraphPin* Pawn, UEdGraphPin* Data, UEdGraphPin* Original, UEdGraphPin* ByPiece)
{
    auto* Payload = Original;
    if (ByPiece)
    {
        auto* Choice = Call(B.Graph, UKismetMathLibrary::StaticClass(), TEXT("SelectFloat"));
        Pin(Choice, TEXT("A"))->DefaultValue = TEXT("1.0");
        Wire(Original, Choice, TEXT("B"));
        Wire(ByPiece, Choice, TEXT("bPickA"));
        Payload = Pin(Choice, TEXT("ReturnValue"));
    }
    auto* Personal = ManualPlayerResources(B.Graph, State);
    Exec = B.Require(Exec, ManualValid(B.Graph, Personal));
    auto* Count = B.Find(BetaCounts, State);
    auto* CountFloat = Call(B.Graph, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"));
    Wire(Count, CountFloat, TEXT("InInt"));
    auto* Cap = BetaReadCapacity(B, Exec, Pawn, Personal);
    Exec = B.Require(Cap, B.Math(TEXT("Less_FloatFloat"), Pin(CountFloat, TEXT("ReturnValue")), B.Get(BetaEffectiveCap)));
    auto* Position = Call(B.Graph, AActor::StaticClass(), TEXT("K2_GetActorLocation"));
    Wire(Pawn, Position, TEXT("self"));
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaLocations, State, Pin(Position, TEXT("ReturnValue")));
    auto* Lookup = Resource(B.Graph, Exec, Personal, Data);
    auto* Row = Pin(Lookup, TEXT("ReturnValue"));
    Exec = B.Require(Pin(Lookup, TEXT("then")), ManualValid(B.Graph, Row));
    // Native resource capacity is measured in units, whereas a large item occupies one slot.
    Exec = BetaAddNative(B, Exec, Row, Payload);
    auto* Credited = ManualBranch(B.Graph, Exec, BetaEqualAmounts(B, B.Get(BetaChanged), Payload));
    // Leave this source eligible for the rest of the roster and later scans.
    auto* Partial = ManualBranch(B.Graph, Pin(Credited, TEXT("else")),
        B.Math(TEXT("Greater_FloatFloat"), B.Get(BetaChanged), nullptr, TEXT("0.0")));
    auto* Refunded = BetaDeduct(B, Pin(Partial, TEXT("then")), Row, B.Get(BetaChanged));
    if (B.SaveClass)
    {
        auto* Restored = ManualBranch(B.Graph, Refunded, BetaEqualAmounts(B, BetaAmount(B, Row), B.Get(BetaBefore)));
        B.Log(Pin(Restored, TEXT("then")), TEXT("BetaPartialRefund"), Source, B.Get(BetaChanged));
        B.Log(Pin(Restored, TEXT("else")), TEXT("BetaPartialRefundMismatch"), Source, B.Get(BetaChanged));
    }
    B.Log(Pin(Partial, TEXT("else")), TEXT("BetaCreditRejected"), Source);

    Exec = B.Edit(Pin(Credited, TEXT("then")), TEXT("Map_Add"), BetaOwners, Source, State);
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaRows, Source, Row);
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaResources, Source, Data);
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaRemaining, Source, B.Get(BetaChanged));
    // Classify the original credit, so a bulk resource's last unit stays a bulk resource.
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaByPiece, Source, BetaEqualAmounts(B, Payload, nullptr, TEXT("1.0")));
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaBonus, Source,
        B.Math(TEXT("FMax"), B.Math(TEXT("Subtract_FloatFloat"), Original, Payload), nullptr, TEXT("0.0")));
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaTotals, Row,
        B.Math(TEXT("Add_FloatFloat"), B.Find(BetaTotals, Row), B.Get(BetaChanged)));
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaCounts, State, B.Math(TEXT("Add_IntInt"), Count, nullptr, TEXT("1")));
    Exec = B.OrderItem(Exec, TEXT("Array_Add"), Source);
    Exec = BetaVisible(B, Exec, Source, false);
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaOwnerPawns, State, Pawn);
    Exec = B.Edit(Exec, TEXT("Map_Add"), BetaControllers, State, BetaController(B, Pawn));
    auto* Watch = B.Sequence(Exec);
    BetaWatch(B, Pin(Watch, TEXT("then_0")), Pawn, BetaPawnOwners, State, AActor::StaticClass(),
        TEXT("OnDestroyed"), TEXT("OnLootPawnDestroyed"));
    auto* RowWatch = B.Sequence(Pin(Watch, TEXT("then_1")));
    BetaWatch(B, Pin(RowWatch, TEXT("then_0")), Row, BetaWatchedRows, nullptr, UCappedResource::StaticClass(),
        TEXT("OnChanged"), TEXT("OnLootInventoryChanged"));
    return B.Log(Pin(RowWatch, TEXT("then_1")), TEXT("BetaPickedUp"), Source, B.Get(BetaChanged));
}

// Give the first live player within the pickup radius a single atomic claim.
void BetaPickupForRoster(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Roster,
    UEdGraphPin* Source, UEdGraphPin* Data, UEdGraphPin* Payload, UEdGraphPin* ByPiece = nullptr)
{
    Exec = B.Require(Exec, ManualValid(B.Graph, Data));
    Exec = B.Require(Exec, B.Math(TEXT("Greater_FloatFloat"), Payload, nullptr, TEXT("0.0")));
    auto* Players = B.Each(Exec, Roster, true);
    auto* State = CastObject(B.Graph, Pin(Players, TEXT("Array Element")), AFSDPlayerState::StaticClass());
    Exec = B.Require(Pin(Players, TEXT("LoopBody")), ManualValid(B.Graph, State));
    Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"), B.Contains(BetaDeparted, State)));
    auto* Pawn = BetaPawn(B, State);
    Exec = B.Require(Exec, ManualValid(B.Graph, Pawn));
    auto* Controller = BetaController(B, Pawn);
    Exec = B.Require(Exec, ManualValid(B.Graph, Controller));
    auto* Distance = Call(B.Graph, AActor::StaticClass(), TEXT("GetDistanceTo"));
    Wire(Source, Distance, TEXT("self"));
    Wire(Pawn, Distance, TEXT("OtherActor"));
    Exec = B.Require(Exec, B.Math(TEXT("LessEqual_FloatFloat"), Pin(Distance, TEXT("ReturnValue")), nullptr, BetaPickupRadius));
    auto* Seen = Call(B.Graph, AController::StaticClass(), TEXT("LineOfSightTo"));
    Wire(Controller, Seen, TEXT("self"));
    Wire(Source, Seen, TEXT("Other"));
    Exec = B.Require(Exec, Pin(Seen, TEXT("ReturnValue")));
    Wire(BetaCredit(B, Exec, Source, State, Pawn, Data, Payload, ByPiece), Players, TEXT("Break"));
}

// Match the original class and preserve the stock release requirement for buried items.
void BetaCheckSource(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* Roster, UEdGraphPin* Source,
    UClass* SettingsClass, UClass* MemoryCoreType)
{
    Exec = B.Require(Exec, ManualValid(B.Graph, Source));
    Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"), B.Contains(BetaOwners, Source)));
    Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"),
        Read(B.Graph, ACarriableItem::StaticClass(), TEXT("StrictDeposit"), Source)));
    auto* Collision = Call(B.Graph, AActor::StaticClass(), TEXT("GetActorEnableCollision"));
    Wire(Source, Collision, TEXT("self"));
    Exec = B.Require(Exec, Pin(Collision, TEXT("ReturnValue")));

    auto* Name = BetaClassName(B, Source);
    UEdGraphPin* Allowed = nullptr;
    UEdGraphPin* MustRelease = nullptr;
    UEdGraphPin* ConvertValue = nullptr;
    for (const auto& Rule : BetaClassRules)
    {
        auto* Match = BetaMatches(B, Name, Rule.ClassName);
        for (const auto* Alias : Rule.Aliases)
        {
            if (Alias) { Match = B.Math(TEXT("BooleanOR"), Match, BetaMatches(B, Name, Alias)); }
        }
        Allowed = Allowed ? B.Math(TEXT("BooleanOR"), Allowed, Match) : Match;
        if (Rule.bRequireReleased) { MustRelease = MustRelease ? B.Math(TEXT("BooleanOR"), MustRelease, Match) : Match; }
        if (Rule.bSettleByPiece) { ConvertValue = ConvertValue ? B.Math(TEXT("BooleanOR"), ConvertValue, Match) : Match; }
    }
    Exec = B.Require(Exec, Allowed);
    auto* AquarqDisabled = B.Math(TEXT("BooleanAND"), BetaMatches(B, Name, AquarqClass), LootAquarqLocked(B));
    Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"), AquarqDisabled));
    if (SettingsClass)
    {
        // Consult the live preference only for new pickups. Existing ledger entries still settle normally.
        auto* Disabled = LootDisabledMap(B.Graph, B.Get(LootSettingsField), SettingsClass, TEXT("Map_Contains"));
        Wire(Name, Disabled, TEXT("Key"));
        Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"), Pin(Disabled, TEXT("ReturnValue"))));
    }

    auto* Attached = Call(B.Graph, AActor::StaticClass(), TEXT("GetAttachParentActor"));
    Wire(Source, Attached, TEXT("self"));
    Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"), ManualValid(B.Graph, Pin(Attached, TEXT("ReturnValue")))));
    auto* Carrier = B.Component(Source, UCarriableComponent::StaticClass());
    Exec = B.Require(Exec, B.Math(TEXT("Not_PreBool"), ManualValid(B.Graph,
        Read(B.Graph, UCarriableComponent::StaticClass(), TEXT("CarriedBy"), Carrier))));

    auto* Gem = CastObject(B.Graph, Source, AGem::StaticClass());
    auto* IsGem = ManualBranch(B.Graph, Exec, ManualValid(B.Graph, Gem));
    auto* Released = Call(B.Graph, AGem::StaticClass(), TEXT("GetHasBeenReleased"));
    Wire(Gem, Released, TEXT("self"));
    auto* CanTakeGem = B.Math(TEXT("BooleanOR"), B.Math(TEXT("Not_PreBool"), MustRelease),
        Pin(Released, TEXT("ReturnValue")));

    // A locked core is already a visible, uncarried gem with collision enabled.
    auto* Core = CastObject(B.Graph, Gem, MemoryCoreType);
    auto* NeedsUnlock = ManualBranch(B.Graph, Pin(IsGem, TEXT("then")), ManualValid(B.Graph, Core));
    auto* Ready = ManualBranch(B.Graph, Pin(NeedsUnlock, TEXT("else")), CanTakeGem);
    auto* Unlocked = B.Require(Pin(NeedsUnlock, TEXT("then")), Read(B.Graph, MemoryCoreType, MemoryCoreUnlockField, Core));
    Wire(Unlocked, Ready, TEXT("execute"));
    auto* Open = Pin(Ready, TEXT("then"));
    BetaPickupForRoster(B, Open, Roster, Source, Read(B.Graph, AGem::StaticClass(), TEXT("ResourceType"), Gem),
        Read(B.Graph, AGem::StaticClass(), TEXT("ResourceAmount"), Gem), ConvertValue);

    auto* Basic = CastObject(B.Graph, Source, ABasicDepositableItem::StaticClass());
    auto* CanTakeBasic = B.Require(Pin(IsGem, TEXT("else")), ManualValid(B.Graph, Basic));
    auto* Unit = Call(B.Graph, UKismetMathLibrary::StaticClass(), TEXT("Conv_IntToFloat"));
    Pin(Unit, TEXT("InInt"))->DefaultValue = TEXT("1");
    BetaPickupForRoster(B, CanTakeBasic, Roster, Source,
        Read(B.Graph, ABasicDepositableItem::StaticClass(), TEXT("DepositableResource"), Basic),
        Pin(Unit, TEXT("ReturnValue")));
}

// Scan only original carryables, then apply the whitelist and pickup gates.
void BetaScan(const FBetaGraph& B, UEdGraphPin* Exec, UEdGraphPin* GameState, UClass* SettingsClass, UClass* MemoryCoreType)
{
    auto* Find = Call(B.Graph, UGameplayStatics::StaticClass(), TEXT("GetAllActorsOfClass"), Exec);
    Pin(Find, TEXT("ActorClass"))->DefaultObject = ACarriableItem::StaticClass();
    auto* Items = B.Each(Pin(Find, TEXT("then")), Pin(Find, TEXT("OutActors")));
    auto* Source = CastObject(B.Graph, Pin(Items, TEXT("Array Element")), ACarriableItem::StaticClass());
    BetaCheckSource(B, Pin(Items, TEXT("LoopBody")),
        Read(B.Graph, AGameStateBase::StaticClass(), TEXT("PlayerArray"), GameState), Source, SettingsClass, MemoryCoreType);
}
