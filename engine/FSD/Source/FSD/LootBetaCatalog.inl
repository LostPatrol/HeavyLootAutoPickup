// List stock large resource actors and the release gate used by each family.

struct FBetaClassRule
{
    const TCHAR* ClassName;
    bool bRequireReleased;
    const TCHAR* DisableOption;
    bool bSettleByPiece = false;
};

// Steam launch option that disables automatic Aquarq pickup.
constexpr TCHAR AquarqDisableOption[] = TEXT("HLAPNoAquarq");

// Match exact generated classes so unrelated carryables keep their stock handling.
constexpr FBetaClassRule BetaClassRules[] =
{
    // Terrain-embedded resources become eligible after their stock release.
    { TEXT("BP_Gem_Aquarq_C"), true, AquarqDisableOption },
    { TEXT("BP_Gem_Bittergem_C"), true, nullptr, true },
    { TEXT("BP_Gem_Jadiz_C"), true, nullptr },
    { TEXT("BP_AlienEgg_C"), true, nullptr },
    { TEXT("BP_Compressed_Gold_C"), true, nullptr, true },
    { TEXT("BP_EnorEmd_C"), true, nullptr },
    { TEXT("BP_UnknownArtifact_C"), true, nullptr },
    { TEXT("BP_TunnelGem_C"), true, nullptr }, // Ossium

    // Boss, container, and mission drops already enter the world as carryables.
    { TEXT("BP_HydraWeedCoreFragment_C"), false, nullptr },
    { TEXT("BP_HydraWeedCoreFragment_01_C"), false, nullptr },
    { TEXT("BP_HydraWeedCoreFragment_02_C"), false, nullptr },
    { TEXT("BP_HydraWeedCoreFragment_03_C"), false, nullptr },
    { TEXT("BP_EscortGem_Heartstone_C"), false, nullptr },
    { TEXT("BP_GunkSeed_C"), false, nullptr },
    { TEXT("BP_DataCell_C"), false, nullptr },
    { TEXT("BP_PlagueHeart_C"), false, nullptr },
    { TEXT("BP_FacilityCore_DataRack_C"), false, nullptr },

    // Several seasonal props share the terrain-release mechanic.
    { TEXT("BP_Anniversary_Trophy8_InCave_C"), true, nullptr },
    { TEXT("BP_Lunar2023_RabbitStatue_InCave_C"), true, nullptr },
    { TEXT("BP_Lunar2026_HorseStatue_InCave_C"), true, nullptr },
    { TEXT("BP_BeachParty_Inflatable_InCave_C"), true, nullptr },
    { TEXT("BP_InCaveOktoberfestMug_C"), true, nullptr },

    // The three throwable forms use DepositableResource on BasicDepositableItem.
    { TEXT("BP_GreatEggHunt_ThrowableBunny_C"), false, nullptr },
    { TEXT("BP_Halloween_Skull_Throwable_C"), false, nullptr },
    { TEXT("BP_ThrowableNisse_C"), false, nullptr },
};
