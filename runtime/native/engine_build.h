/* Exact client profiles. Keep historical measurements separate from the
 * supported build list in sof_engine_profile. */
#ifndef SOF_ENGINE_BUILD_H
#define SOF_ENGINE_BUILD_H
#include <string.h>
#include "vendor/emf_api.h"
#define SOF_EXE_SHA256 "5d9ef2f140b8ed49e30dbee655841b89d08baec20f799a1817e171a18a850c77"
#define SOF_CURRENT_TRANSFORM_HASH 41600356u
#define SOF_CURRENT_TRANSFORM_SIZE 56u
#define SOF_PLAYER_INPUT_HASH 4216296538u

/* Executable-relative entry points and exact reflected input size. */
typedef struct {
    uint32_t write_common, cache_current, cursor_near, alignment;
    uint32_t player_wait, availability, set_decision, set_state;
    uint32_t set_target, worker, field_write, enqueue;
    uint32_t entity_reference, registry, read_other, current_entity;
    uint32_t player_input_size;
} SofEngineProfile;
static const SofEngineProfile sof_november = {
    0x22a8c0, 0x44d1d0, 0x44d490, 0x44faa0,
    0x452eb0, 0x458500, 0x45a8a0, 0x45b320,
    0x45b680, 0x45c8f0, 0x95e8e0, 0x95f3c0,
    0x9b25f0, 0x9bd3e0, 0x9bf540, 0x9bf9e0,
    1472
};
static const SofEngineProfile sof_december = {
    0x22cd20, 0x452ca0, 0x452f60, 0x455570,
    0x458980, 0x45dfd0, 0x4603c0, 0x460e40,
    0x4611a0, 0x462410, 0x964f90, 0x965a70,
    0x9b8c80, 0x9c3a90, 0x9c5bf0, 0x9c6090,
    1480
};
#define SOF_DECEMBER_SHA256 "20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d"

/* Steam build 27093864, game data 1317040. */
static const SofEngineProfile sof_1317040 = {
    0x22ce50, 0x452dd0, 0x453090, 0x4556a0,
    0x458ab0, 0x45e100, 0x4604f0, 0x460f70,
    0x4612d0, 0x462540, 0x965090, 0x965b70,
    0x9b8fc0, 0x9c3dd0, 0x9c5f30, 0x9c63d0,
    1480
};
#define SOF_1317040_SHA256 "12360f808cd3116e4169269e7f8ffd012cdb37ed38956c8dbfebf3bc0bb4bc33"

/* Steam build 27410447, game data 1326332. */
static const SofEngineProfile sof_1326332 = {
    0x22cea0, 0x453480, 0x453740, 0x455d50,
    0x459160, 0x45e7b0, 0x460ba0, 0x461620,
    0x461980, 0x462bf0, 0x9654c0, 0x965fa0,
    0x9b93f0, 0x9c4200, 0x9c6270, 0x9c6710,
    1480
};
#define SOF_1326332_SHA256 "189a2b130a91ebcd87a5735c48e54ec6f6e29f8c91db6d49c3fece672add8478"

/* EMF's build number and digest must agree before any native address is used.
 * Compare all 65 bytes, including the terminator in the API's fixed buffer. */
static inline const SofEngineProfile *sof_engine_profile(const EmfGameBuild *build) {
    if (!build || !build->known || build->server) return NULL;
    if (build->number == 1326332 && !memcmp(build->sha256, SOF_1326332_SHA256, sizeof build->sha256))
        return &sof_1326332;
    if (build->number == 1317040 && !memcmp(build->sha256, SOF_1317040_SHA256, sizeof build->sha256))
        return &sof_1317040;
    return NULL;
}

#define SOF_SERVER_CURSOR_HASH 2191242526u
#define SOF_SERVER_CURSOR_SIZE 112u
#define SOF_NPC_TEMPLATE_HASH 445339913u
#define SOF_NPC_TEMPLATE_SIZE 456u
#define SOF_NPC_DYNAMIC_HASH 2657439866u
#define SOF_NPC_DYNAMIC_SIZE 136u
#define SOF_NPC_COMMON_HASH 120438199u
#define SOF_NPC_COMMON_SIZE 1688u
#define SOF_NPC_SAVED_HASH 513739400u
#define SOF_NPC_SAVED_SIZE 48u
/* Exact-build distance branch checked on disk, November 16. These are worker
 * context/template fields, not portable offsets for another executable. */
#define SOF_WORKER_SAVED_CONTEXT 0x1e0u
#define SOF_WORKER_TEMPLATE_CONTEXT 0x450u
#define SOF_NPC_TARGET_RADIUS_OFFSET 0xb8u
#define SOF_NPC_BED_RADIUS_OFFSET 0xbcu
#define SOF_CHAIR_TEMPLATE_HASH 1261373533u
#define SOF_CHAIR_TEMPLATE_SIZE 68u
#define SOF_CHAIR_DYNAMIC_HASH 1264711116u
#define SOF_CHAIR_DYNAMIC_SIZE 32u
typedef struct { unsigned item,npc; const char *name; } SofStaffNpc;
static const SofStaffNpc sof_staff_npcs[]={
{387784553u,1731045065u,"NPC_Workshop_Blacksmith_Assistant_01"},
{321292257u,2884455235u,"Townsfolk_Male_villager_05_RobertGibson"},
{1004393385u,974506154u,"NPC_Workshop_Farmer01"},
{1100674176u,218342694u,"NPC_Workshop_Bard01"},
{2202966376u,3159593666u,"NPC_Workshop_Alchemist_Assistant_01"},
{2205178126u,2031808579u,"NPC_Workshop_Carpenter_Assistant_01"},
{1710067644u,1095951179u,"NPC_Workshop_ancientResearcher_LoraineCrim"},
{1055693550u,2051296717u,"Townsfolk_Female_villager_03_GabrielleFairburn"},
{4146744324u,4057418535u,"NPC_Workshop_Alchemist01"},
{1149463877u,2103948589u,"NPC_Workshop_Carpenter01"},
{2375735512u,2797365275u,"NPC_Workshop_ChineseNewYear_Trader"},
{1209217157u,1669027340u,"NPC_Workshop_Farmer_Assistant_01"},
{1340233313u,2242206866u,"NPC_Workshop_Hunter01"},
{3954545655u,2159156280u,"NPC_Workshop_cryptKeeper_Assistant_01"},
{841170834u,3865858997u,"Townsfolk_Female_villager_01_HannahReed"},
{3764330463u,757847452u,"NPC_Workshop_cryptKeeper01"},
{1689944669u,210448717u,"Townsfolk_Male_villager_06_HugoVanderhall"},
{3298879737u,2228043345u,"Townsfolk_Female_villager_04_KaoriConway"},
{786532879u,1201801546u,"NPC_Workshop_Blacksmith01"},
{1240116813u,1551167056u,"Townsfolk_Female_villager_02_MarianneReed"},
{3991532476u,1633192162u,"NPC_Workshop_Hunter_Assistant_01"},
{2684532648u,4192796482u,"NPC_Workshop_Fisher_Trader"},
{1607688361u,3851040981u,"Townsfolk_Male_villager_01_GuntherGaleforth"},
{3721320872u,3689431984u,"NPC_Workshop_Barber01"},
{3944857827u,2327016443u,"Townsfolk_Male_villager_04_AntonGodwin"},
{2801667479u,1497472537u,"Townsfolk_Male_villager_03_OscarGodwin"},
{2159713419u,1779249664u,"Townsfolk_Male_villager_02_RamoneJones"},
{279729468u,1640210983u,"NPC_Workshop_Bard_Assistant_01"},
{1620700476u,1637478095u,"Visitor_Resident"},
};
#define SOF_STAFF_NPC_COUNT (sizeof sof_staff_npcs/sizeof sof_staff_npcs[0])
#endif
