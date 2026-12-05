// Define the stock carryables, pickup rules and Mod Hub cards in one catalog.

struct FBetaClassRule
{
    const TCHAR* Id;
    const TCHAR* ClassName;
    const TCHAR* Icon;
    const TCHAR* English;
    const TCHAR* Chinese;
    bool bRequireReleased;
    bool bSettleByPiece = false;
    // Apply only when creating a settings object without a usable save.
    bool bDisabledByDefault = false;
    const TCHAR* Aliases[3] = {};
};

// Stock objective and resource icons are resolved in the game at runtime.
constexpr TCHAR LootIconFolder[] = TEXT("/Game/UI/Art/Icons/Icons_Resources/New_Resource_Icons/");
// The Aquarq card also reflects the three legacy launch overrides.
constexpr TCHAR AquarqClass[] = TEXT("BP_Gem_Aquarq_C");
// The crashed pod unlocks this actor through its own replicated state.
constexpr TCHAR MemoryCoreClass[] = TEXT("BP_SalvagedDataCore_C");

// Each entry represents one player-facing item, even when several stock classes implement it.
constexpr FBetaClassRule BetaClassRules[] =
{
    { TEXT("Aquarq"), AquarqClass, TEXT("Icons_Resources_Outline_Aquarq"), TEXT("Aquarq"), TEXT("水痕碑石"), true, false, true },
    { TEXT("Bittergem"), TEXT("BP_Gem_Bittergem_C"), TEXT("Icons_Resources_Outline_Bittergem"), TEXT("Bittergem"), TEXT("辛宝石"), true, true },
    { TEXT("Jadiz"), TEXT("BP_Gem_Jadiz_C"), TEXT("Icons_Resources_Outline_Jadiz_Green"), TEXT("Jadiz"), TEXT("玉石"), true },
    { TEXT("AlienEgg"), TEXT("BP_AlienEgg_C"), TEXT("Icons_Resources_Outline_AlienEgg"), TEXT("Alien Egg"), TEXT("外星虫蛋"), true, false, true },
    { TEXT("CompressedGold"), TEXT("BP_Compressed_Gold_C"), TEXT("Icons_Resources_Outline_CompressedGold"), TEXT("Compressed Gold"), TEXT("压缩黄金"), true, true },
    { TEXT("EnorPearl"), TEXT("BP_EnorEmd_C"), TEXT("Icons_Resources_Outline_EnorPearl"), TEXT("Enor Pearl"), TEXT("妙绝珠"), true },
    { TEXT("ErrorCube"), TEXT("BP_UnknownArtifact_C"), TEXT("Icons_Resources_Outline_UnknownArtifact"), TEXT("Error Cube"), TEXT("错误方块"), true },
    { TEXT("Ossium"), TEXT("BP_TunnelGem_C"), TEXT("Icons_Resources_Detailed_Outline_Ossium"), TEXT("Ossium"), TEXT("异骸结晶"), true },

    { TEXT("TyrantShard"), TEXT("BP_HydraWeedCoreFragment_C"), TEXT("Icons_Resources_Outline_HydraWeedFragment"), TEXT("Tyrant Shard"), TEXT("王草碎片"), false, false, false,
        { TEXT("BP_HydraWeedCoreFragment_01_C"), TEXT("BP_HydraWeedCoreFragment_02_C"), TEXT("BP_HydraWeedCoreFragment_03_C") } },
    { TEXT("Heartstone"), TEXT("BP_EscortGem_Heartstone_C"), TEXT("Icons_Resources_Detailed_Outline_Ommoran_Heartstone_Core"), TEXT("Ommoran Heartstone"), TEXT("奥魔兰心之石"), false, false, true },
    { TEXT("GunkSeed"), TEXT("BP_GunkSeed_C"), TEXT("Icons_Resources_Outline_Gunk_Seeds"), TEXT("Gunk Seed"), TEXT("黏液种子"), false },
    { TEXT("DataCell"), TEXT("BP_DataCell_C"), TEXT("Icon_Facility_DataCell"), TEXT("Data Cell"), TEXT("数据单元"), false },
    { TEXT("Plagueheart"), TEXT("BP_PlagueHeart_C"), TEXT("Icons_Resources_Detailed_Outline_Plague_Heart_V1"), TEXT("Plagueheart"), TEXT("瘟疫源体"), false },
    { TEXT("DataRack"), TEXT("BP_FacilityCore_DataRack_C"), TEXT("Icon_Facility_DataRack"), TEXT("Data Rack"), TEXT("数据储存器"), false, false, true },
    { TEXT("MemoryCore"), MemoryCoreClass, TEXT("Icons_Resources_Detailed_Outline_MemoryCore"), TEXT("Memory Core"), TEXT("存储核心"), false },

    { TEXT("AnniversaryTrophy"), TEXT("BP_Anniversary_Trophy8_InCave_C"), TEXT("Icon_Simplified_AnniversaryYear08"), TEXT("Anniversary Trophy"), TEXT("周年庆奖杯"), true },
    { TEXT("RabbitStatue"), TEXT("BP_Lunar2023_RabbitStatue_InCave_C"), TEXT("Icon_Simplified_Lunar_2023_RabbitStatue"), TEXT("Lunar Rabbit"), TEXT("新年兔兔"), true },
    { TEXT("HorseStatue"), TEXT("BP_Lunar2026_HorseStatue_InCave_C"), TEXT("Icon_Simplified_Lunar_2026_HorseStatue"), TEXT("Lunar Horse"), TEXT("新年小马"), true },
    { TEXT("BeachInflatable"), TEXT("BP_BeachParty_Inflatable_InCave_C"), TEXT("Icon_Simplified_BeachParty_2023"), TEXT("Pool Float"), TEXT("泳池玩具"), true },
    { TEXT("OktoberfestMug"), TEXT("BP_InCaveOktoberfestMug_C"), TEXT("Icon_Simplified_Oktoberfest_beer_2022"), TEXT("Beer Mug"), TEXT("啤酒杯"), true },
    { TEXT("SpringBunny"), TEXT("BP_GreatEggHunt_ThrowableBunny_C"), TEXT("Icon_Simplified_GreatEggHunt_2023"), TEXT("Spring Bunny"), TEXT("春日兔兔"), false },
    { TEXT("HalloweenSkull"), TEXT("BP_Halloween_Skull_Throwable_C"), TEXT("Icon_Simplified_Halloween_Skull_2023"), TEXT("Halloween Skull"), TEXT("万圣节头骨"), false },
    { TEXT("YuletideElf"), TEXT("BP_ThrowableNisse_C"), TEXT("Icon_Simplified_Christmas_elf_2022"), TEXT("Yuletide Elf"), TEXT("圣诞小精灵"), false },
};
