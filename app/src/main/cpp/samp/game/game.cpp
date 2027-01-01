#include "../main.h"
#include "game.h"
#include "../vendor/armhook/patch.h"
#include "Streaming.h"
#include "MemoryMgr.h"
#include "CFileMgr.h"
#include "game/Textures/TextureDatabaseRuntime.h"
#include "Scene.h"
#include "TxdStore.h"
#include "VisibilityPlugins.h"
#include "World.h"
#include "net/netgame.h"
#include "CrossHair.h"
#include "Pickups.h"
#include "game/Models/ModelInfo.h"
#include "game/Collision/Collision.h"
#include "Renderer.h"
#include <dlfcn.h>
#include <link.h>
#include <elf.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstring>
#include <string>


/*
 * GTA SA 2.10's libGTASA contains a full ELF symbol table, but many game
 * functions are not exported through .dynsym and therefore dlsym() cannot
 * find them. Resolve a function from .symtab on the already loaded module.
 * dlsym remains the fast first choice; this is the fallback for native
 * single-player systems such as CPopulation and CCarCtrl.
 */
struct GameModuleInfo {
    uintptr_t base = 0;
    std::string path;
};

static int FindGameModuleCallback(struct dl_phdr_info* info, size_t, void* opaque)
{
    if (!info || !info->dlpi_name || !opaque) return 0;
    const char* name = info->dlpi_name;
    if (!strstr(name, "libGTASA.so")) return 0;
    GameModuleInfo* module = static_cast<GameModuleInfo*>(opaque);
    module->base = (uintptr_t)info->dlpi_addr;
    module->path = name;
    return 1;
}

template <typename Ehdr, typename Shdr, typename Sym>
static uintptr_t FindElfSymbolTyped(const uint8_t* file, size_t fileSize,
                                    uintptr_t base, const char* wanted)
{
    if (!file || fileSize < sizeof(Ehdr) || !wanted || !*wanted) return 0;
    const Ehdr* eh = reinterpret_cast<const Ehdr*>(file);
    if (eh->e_shoff == 0 || eh->e_shentsize != sizeof(Shdr) ||
        eh->e_shnum == 0 || eh->e_shstrndx >= eh->e_shnum) return 0;

    const size_t shoff = (size_t)eh->e_shoff;
    const size_t shnum = (size_t)eh->e_shnum;
    if (shoff > fileSize || shnum > (fileSize - shoff) / sizeof(Shdr)) return 0;
    const Shdr* sections = reinterpret_cast<const Shdr*>(file + shoff);

    for (size_t si = 0; si < shnum; ++si) {
        const Shdr& section = sections[si];
        if (section.sh_type != SHT_SYMTAB && section.sh_type != SHT_DYNSYM) continue;
        if (section.sh_entsize != sizeof(Sym) || section.sh_link >= shnum) continue;

        const size_t symOff = (size_t)section.sh_offset;
        const size_t symSize = (size_t)section.sh_size;
        const size_t strOff = (size_t)sections[section.sh_link].sh_offset;
        const size_t strSize = (size_t)sections[section.sh_link].sh_size;
        if (symOff > fileSize || symSize > fileSize - symOff ||
            strOff > fileSize || strSize > fileSize - strOff) continue;

        const Sym* symbols = reinterpret_cast<const Sym*>(file + symOff);
        const char* strings = reinterpret_cast<const char*>(file + strOff);
        const size_t count = symSize / sizeof(Sym);
        for (size_t i = 0; i < count; ++i) {
            const Sym& symbol = symbols[i];
            if (symbol.st_name >= strSize || symbol.st_shndx == SHN_UNDEF ||
                symbol.st_value == 0) continue;
            const char* name = strings + symbol.st_name;
            const size_t left = strSize - symbol.st_name;
            if (strnlen(name, left) != strlen(wanted) ||
                strncmp(name, wanted, left) != 0) continue;
            return base + (uintptr_t)symbol.st_value;
        }
    }
    return 0;
}

static uintptr_t FindGameElfSymbol(const char* symbolName)
{
    GameModuleInfo module;
    dl_iterate_phdr(FindGameModuleCallback, &module);
    if (!module.base || module.path.empty()) return 0;

    const int fd = open(module.path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        FLog("Game symbol resolver: cannot open %s", module.path.c_str());
        return 0;
    }

    struct stat st;
    if (fstat(fd, &st) != 0 || st.st_size <= 0) {
        close(fd);
        return 0;
    }

    const size_t fileSize = (size_t)st.st_size;
    void* mapped = mmap(nullptr, fileSize, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (mapped == MAP_FAILED) return 0;

    const uint8_t* bytes = static_cast<const uint8_t*>(mapped);
    uintptr_t result = 0;
    if (fileSize >= EI_NIDENT && bytes[EI_MAG0] == ELFMAG0 &&
        bytes[EI_MAG1] == ELFMAG1 && bytes[EI_MAG2] == ELFMAG2 &&
        bytes[EI_MAG3] == ELFMAG3) {
        if (bytes[EI_CLASS] == ELFCLASS64) {
            result = FindElfSymbolTyped<Elf64_Ehdr, Elf64_Shdr, Elf64_Sym>(
                bytes, fileSize, module.base, symbolName);
        } else if (bytes[EI_CLASS] == ELFCLASS32) {
            result = FindElfSymbolTyped<Elf32_Ehdr, Elf32_Shdr, Elf32_Sym>(
                bytes, fileSize, module.base, symbolName);
        }
    }
    munmap(mapped, fileSize);
    if (!result) FLog("Game symbol resolver: %s not found in %s", symbolName, module.path.c_str());
    return result;
}

static uintptr_t ResolveGameSymbol(const char* symbolName)
{
    void* symbol = dlsym(RTLD_DEFAULT, symbolName);
    if (!symbol) {
        void* handle = dlopen("libGTASA.so", RTLD_NOW | RTLD_NOLOAD);
        if (handle) {
            symbol = dlsym(handle, symbolName);
            dlclose(handle);
        }
    }
    return symbol ? (uintptr_t)symbol : FindGameElfSymbol(symbolName);
}

/*
 * PED_FIX: Bu klientin oz CStreaming::Update-i GTA-nin piyada/masin model
 * yuklemesini cagirmir. Model yuklenmeyince CPopulation piyada yarada bilmir.
 * Offline modda hemin native funksiyalari burada cagiririq.
 */
static void StreamOfflinePeds(CPlayerPedGta* player)
{
    using PosFn  = void (*)(const CVector*);
    using VoidFn = void (*)();

    static bool resolved = false;
    static PosFn  streamAlways = nullptr;
    static VoidFn streamPeds = nullptr;
    static PosFn  streamZone = nullptr;
    static void** currZoneInfo = nullptr;

    if (!resolved) {
        resolved = true;
        streamAlways = reinterpret_cast<PosFn>(ResolveGameSymbol(
            "_ZN10CStreaming28StreamVehiclesAndPeds_AlwaysERK7CVector"));
        streamPeds = reinterpret_cast<VoidFn>(ResolveGameSymbol(
            "_ZN10CStreaming21StreamVehiclesAndPedsEv"));
        streamZone = reinterpret_cast<PosFn>(ResolveGameSymbol(
            "_ZN10CStreaming16StreamZoneModelsERK7CVector"));
        currZoneInfo = reinterpret_cast<void**>(ResolveGameSymbol(
            "_ZN9CPopCycle15m_pCurrZoneInfoE"));
        FLog("PED_FIX: always=%d peds=%d zone=%d zoneInfo=%d",
             streamAlways != nullptr, streamPeds != nullptr,
             streamZone != nullptr, currZoneInfo != nullptr);
    }

    if (!player || CGame::currArea != AREA_CODE_NORMAL_WORLD) return;
    if (currZoneInfo && !*currZoneInfo) return;

    const CVector pos = player->GetPosition();
    if (streamAlways) streamAlways(&pos);

    // Streaming novbesi dolu deyilse (GTA-nin IsVeryBusy sherti)
    if (!CRenderer::m_loadingPriority && CStreaming::ms_numModelsRequested <= 5) {
        if (streamPeds) streamPeds();
        if (streamZone) streamZone(&pos);
    }
}

// Settings obyektinin mövcudluğunu bildiririk
extern CSettings* pSettings; 

void ApplyFPSPatch(uint8_t fps);
#include "PerfTweaks.h"
void ApplyFPSLimit(int iFPS)
{
    if (iFPS <= 0) iFPS = 60; // Hər ehtimala qarşı standart 60 FPS

    // 32-bit və 64-bit mühərriklərdə RsGlobal.frameLimit offset-i
    uintptr_t fpsAddr = g_libGTASA + (VER_x32 ? 0x00B53770 : 0x00E7B2C0);

    // Yaddaşa yazma icazəsini açırıq və yeni FPS kilitini yazırıq
    CHook::UnFuck(fpsAddr);
    *(uint32_t*)fpsAddr = (uint32_t)iFPS;
    ApplyFPSPatch((uint8_t)(iFPS > 255 ? 255 : iFPS));
}


void ApplySAMPPatchesInGame();
void InitScripting();

bool bUsedPlayerSlots[PLAYER_PED_SLOTS];

uint16_t *szGameTextMessage;

bool CGame::bIsGameExiting = false;

inline int FindFirstFreePlayerPedSlot()
{
    for (uint8_t x = 2; x < PLAYER_PED_SLOTS; ++x) {
        if (!bUsedPlayerSlots[x]) {
            FLog("Found free slot: %d", x);
            return x;
        }
    }
    FLog("No free slot found!");
    // Return -1 or an appropriate error code if no free slot is found
    return -1;
}

CGame::CGame()
{
	m_pGamePlayer = nullptr;
	m_bCheckpointsEnabled = false;
	m_bRaceCheckpointsEnabled = false;
	m_dwRaceCheckpointHandle = 0;

	m_bClockEnabled = false;
	m_bInputEnable = true;

	memset(bUsedPlayerSlots, 0, sizeof(bUsedPlayerSlots));
	memset(m_bPreloadedVehicleModels, 0, sizeof(m_bPreloadedVehicleModels));
}

CGame::~CGame()
{

}

void ApplyGlobalPatches();
void InstallHooks();
void CGame::StartGame()
{
	FLog("Starting game..");

	// OnNewGameCheck
    //(( void (*)())(g_libGTASA + (VER_x32 ? 0x002A7270 + 1 : 0x365EA0)))();

	//*(int*)(g_libGTASA + 0xA987C8) = 8;
	//*(char*)(g_libGTASA + 0x96B514) = 0;
	//*(short*)(g_libGTASA + 0x6E00C0) = 0;
	//*(int*)(g_libGTASA + 0x6E0098) = 0;
	//*(char*)(g_libGTASA + 0x6E00D9) = 0;

    // SA-MP hooks and command runtime are still required by the Android
    // client layer, but its global gameplay patches must not alter stock
    // GTA single-player behavior in offline mode.
    InstallHooks();
    if (!g_bOfflineMode)
    {
        ApplyGlobalPatches();
    }
    else
    {
        FLog("Offline: skipping SA-MP global gameplay patches");
    }

	GameAimSyncInit();
	InitScripting();
}

void InstallSAMPHooks();
void InstallWidgetHooks();

void CGame::Initialize()
{
    FLog("CGame initializing..");

    if (!g_bOfflineMode)
    {
        ApplySAMPPatchesInGame();
    }
    else
    {
        FLog("Offline: skipping SA-MP in-game patches");
    }
    GameResetRadarColors();

    // Settings faylından oxunan FPS limitini mühərrikə tətbiq edirik
    if (pSettings) 
    {
        ApplyFPSLimit(pSettings->Get().iFPSCount);
    } 
    else 
    {
        ApplyFPSLimit(60);
    }

    szGameTextMessage = new uint16_t[1076];
}

// 0.3.7
void CGame::SetMaxStats()
{
    CHook::CallFunction<void>("_ZN6CCheat18VehicleSkillsCheatEv");
    CHook::CallFunction<void>("_ZN6CCheat17WeaponSkillsCheatEv");

    // CStats::SetStatValue nop
    CHook::RET("_ZN6CStats12SetStatValueEtf");
}
// 0.3.7
void CGame::ToggleThePassingOfTime(bool bOnOff)
{
	/*if (bOnOff)
	{
		CHook::WriteMemory(g_libGTASA + 0x3E33C8, (uintptr_t)"\xD0\xB5", 2);
		this->m_bClockEnabled = true;
	}
	else
	{
		CHook::RET(g_libGTASA + 0x3E33C8);
		this->m_bClockEnabled = false;
	}*/
}
// 0.3.7
void CGame::EnableClock(bool bEnable)
{
	/*char byteClockData[] = { '%', '0', '2', 'd', ':', '%', '0', '2', 'd', 0 };
	CHook::UnFuck(g_libGTASA + 0x2BD618);

	if (bEnable)
	{
		ToggleThePassingOfTime(true);
		memcpy((void*)(g_libGTASA + 0x2BD618), byteClockData, 10);
	}
	else
	{
		ToggleThePassingOfTime(false);
		memset((void*)(g_libGTASA + 0x2BD618), 0, 10);
	}*/
}
// 0.3.7
void CGame::EnableZoneNames(bool bEnable)
{
	ScriptCommand(&enable_zone_names, bEnable);
}
// 0.3.7
void CGame::SetWorldTime(int iHour, int iMinute)
{
    *(uint8_t*)(g_libGTASA + (VER_x32 ? 0x00953143 : 0xBBBC1B)) = (uint8_t)iMinute;
    *(uint8_t*)(g_libGTASA + (VER_x32 ? 0x00953142 : 0xBBBC1A)) = (uint8_t)iHour;
    ScriptCommand(&set_current_time, iHour, iMinute);
}
// 0.3.7
void CGame::GetWorldTime(int *iHour, int *iMinute)
{
	*iMinute = *(uint8_t*)(g_libGTASA + (VER_x32 ? 0x00953143 : 0xBBBC1B));
	*iHour = *(uint8_t*)(g_libGTASA + (VER_x32 ? 0x00953142 : 0xBBBC1A));
}
// 0.3.7
void CGame::PreloadObjectsAnims()
{
	// keep the throwable weapon models loaded
	if(!IsModelLoaded(WEAPON_MODEL_TEARGAS)) RequestModel(WEAPON_MODEL_TEARGAS);
	if(!IsModelLoaded(WEAPON_MODEL_GRENADE)) RequestModel(WEAPON_MODEL_GRENADE);
	if(!IsModelLoaded(WEAPON_MODEL_MOLOTOV)) RequestModel(WEAPON_MODEL_MOLOTOV);

	// special action object
	if(!IsModelLoaded(330)) RequestModel(330);
	if(!IsModelLoaded(OBJECT_PARACHUTE)) RequestModel(OBJECT_PARACHUTE);
	if(!IsModelLoaded(OBJECT_CJ_CIGGY)) RequestModel(OBJECT_CJ_CIGGY);
	if(!IsModelLoaded(OBJECT_DYN_BEER_1)) RequestModel(OBJECT_DYN_BEER_1);
	if(!IsModelLoaded(OBJECT_CJ_BEER_B_2)) RequestModel(OBJECT_CJ_BEER_B_2);
	if(!IsModelLoaded(OBJECT_CJ_PINT_GLASS)) RequestModel(OBJECT_CJ_PINT_GLASS);
	if(!IsModelLoaded(18631)) RequestModel(18631);

	// special action anim
	if(IsAnimationLoaded("PARACHUTE") == 0) RequestAnimation("PARACHUTE");
	if(IsAnimationLoaded("PAULNMAC") == 0) RequestAnimation("PAULNMAC");
	if(IsAnimationLoaded("BAR") == 0) RequestAnimation("BAR");
	if(IsAnimationLoaded("SMOKING") == 0) RequestAnimation("SMOKING");
	if(IsAnimationLoaded("DANCING") == 0) RequestAnimation("DANCING");
	if(IsAnimationLoaded("GFUNK") == 0) RequestAnimation("GFUNK");
	if(IsAnimationLoaded("RUNNINGMAN") == 0) RequestAnimation("RUNNINGMAN");
	if(IsAnimationLoaded("STRIP") == 0) RequestAnimation("STRIP");
	if(IsAnimationLoaded("WOP") == 0) RequestAnimation("WOP");
}
// 0.3.7
void CGame::SetWorldWeather(int byteWeatherID)
{
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005CDF88 + 1 : 0x6F24E8), byteWeatherID);

    if(!m_bClockEnabled)
    {
        *(uint16_t*)(g_libGTASA + (VER_x32 ? 0x00A7D136 : 0xD216F2)) = byteWeatherID;
        *(uint16_t*)(g_libGTASA + (VER_x32 ? 0x00A7D134 : 0xD216F0)) = byteWeatherID;
    }
}
// 0.3.7
void CGame::DisplayHUD(bool bDisp)
{
	if (bDisp)
	{
		*(uint8_t*)(g_libGTASA + (VER_x32 ? 0x819D88 : 0x9FF3A8)) = 1;
		*(uint8_t*)(g_libGTASA + (VER_x32 ? 0x991FD8 : 0xC20DFC)) = 0;
	}
	else
	{
		*(uint8_t*)(g_libGTASA + (VER_x32 ? 0x819D88 : 0x9FF3A8)) = 0;
		*(uint8_t*)(g_libGTASA + (VER_x32 ? 0x991FD8 : 0xC20DFC)) = 1;
	}
}
// 0.3.7
uint8_t CGame::GetActiveInterior()
{
	return CGame::currArea;
}

const char* CGame::GetDataDirectory()
{
	return ""; // StorageRootBuffer
}
// 0.3.7
void CGame::UpdateCheckpoints()
{
	if (m_bCheckpointsEnabled)
	{
		CPlayerPed* pPlayerPed = this->FindPlayerPed();
		if (pPlayerPed) 
		{
			ScriptCommand(&is_actor_near_point_3d, pPlayerPed->m_dwGTAId,
				m_vecCheckpointPos.x, m_vecCheckpointPos.y, m_vecCheckpointPos.z,
				m_vecCheckpointExtent.x, m_vecCheckpointExtent.y, m_vecCheckpointExtent.z, 1);

			if (!m_dwCheckpointMarker)
			{
				m_dwCheckpointMarker = CreateRadarMarkerIcon(0, m_vecCheckpointPos.x,
					m_vecCheckpointPos.y, m_vecCheckpointPos.z, 1005, 0);
			}
		}
	}
	else if (m_dwCheckpointMarker)
	{
		DisableMarker(m_dwCheckpointMarker);
		m_dwCheckpointMarker = 0;
	}

	if (m_bRaceCheckpointsEnabled)
	{
		CPlayerPed* pPlayerPed = this->FindPlayerPed();
		if (pPlayerPed)
		{
			if (!m_dwRaceCheckpointMarker)
			{
				m_dwRaceCheckpointMarker = CreateRadarMarkerIcon(0, m_vecRaceCheckpointPos.x,
					m_vecRaceCheckpointPos.y, m_vecRaceCheckpointPos.z, 1005, 0);
			}
		}
	}
	else if (m_dwRaceCheckpointMarker)
	{
		DisableMarker(m_dwRaceCheckpointMarker);
		DisableRaceCheckpoint();
		m_dwRaceCheckpointMarker = 0;
	}
}
// 0.3.7
uint8_t CGame::GetPedSlotsUsed()
{
	uint8_t count = 0;
	for (int i = 2; i < PLAYER_PED_SLOTS; i++)
	{
		if (bUsedPlayerSlots[i])
			count++;
	}

	return count;
}

void CGame::PlaySound(int iSound, float fX, float fY, float fZ)
{
	ScriptCommand(&play_sound, fX, fY, fZ, iSound);
}
// 0.3.7
void CGame::RefreshStreamingAt(float x, float y)
{
	ScriptCommand(&refresh_streaming_at, x, y);
}
// 0.3.7
void CGame::DisableTrainTraffic()
{
	ScriptCommand(&enable_train_traffic, 0);
}
// 0.3.7
void CGame::UpdateGlobalTimer(uint32_t dwTimer)
{
	if (!m_bClockEnabled)
	{
		*(uint32_t*)(g_libGTASA + 0x96B4D8) = dwTimer & 0x3FFFFFFF;
	}
}
// 0.3.7
void CGame::SetGravity(float fGravity)
{
#if VER_x32
    CHook::UnFuck(g_libGTASA + (VER_2_1 ? 0x003FE810 : 0x3A0B64));
    *(float*)(g_libGTASA + (VER_2_1 ? 0x003FE810 : 0x3A0B64)) = fGravity;
#endif
}

bool CGame::IsGamePaused()
{
	return *(uint8_t*)(g_libGTASA + (VER_x32 ? 0x96B514 : 0xBDC594));
}

bool CGame::IsGameLoaded()
{
	return true;
}

void CGame::DrawGangZone(float fPos[], uint32_t dwColor, uint32_t dwUnk)
{
	// CRadar::DrawAreaOnRadar
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x00443C60 + 1 : 0x528EC4), fPos, &dwColor, dwUnk);
}
// 0.3.7
uint32_t CGame::CreatePickup(int iModel, int iType, float x, float y, float z, int *pdwIndex)
{
    uintptr_t hnd = 0;

    auto dwModelArray = CModelInfo::ms_modelInfoPtrs;
    if(dwModelArray[iModel] == nullptr)
        iModel = 18631; // вопросик

    ScriptCommand(&create_pickup, iModel, iType, x, y, z, static_cast<void*>(&hnd));

    int lol = 32 * (uint16_t)hnd;
    if(lol) lol /= 32;
    if(pdwIndex) *pdwIndex = lol;

    return hnd;
}
// 0.3.7
bool CGame::IsModelLoaded(int iModel)
{
	if (iModel > 20000 || iModel < 0) {
		return true;
	}
	else {
		return ScriptCommand(&is_model_available, iModel);
	}
}
// 0.3.7
void CGame::RequestModel(uint16_t iModelId, uint8_t iLoadingStream) 
{
	// CStreaming::RequestModel
	//(( void (*)(int32_t, int32_t))(g_libGTASA+0x2D292C+1))(iModelId, iLoadingStream);
    //CStreaming::TryLoadModel(iModelId);
    ScriptCommand(&request_model, iModelId);
}
// 0.3.7
void CGame::LoadRequestedModels()
{
	ScriptCommand(&load_requested_models);
}
// 0.3.7
void CGame::RemoveModel(int iModel, bool bFromStreaming)
{
	if (iModel >= 0 && iModel < 20000)
	{
		if (bFromStreaming)
		{
			if(ScriptCommand(&is_model_available, iModel))
				// CStreaming::RemoveModel x64	0000000000391FF0 x32 002D0128
				((void(*)(int))(g_libGTASA + (VER_x32 ? 0x2D0128 + 1 : 0x391FF0)))(iModel);
		}
		else
		{
			if (ScriptCommand(&is_model_available, iModel))
				ScriptCommand(&release_model, iModel);
		}
	}
}
// 0.3.7 (������������ 2 ��������� ��������� ��������� � 0.3DL)
CObject* CGame::NewObject(int iModel, CVector vecPos, CVector vecRot, float fDrawDistance)
{
	CObject *pObjectNew = new CObject(iModel, vecPos, vecRot, fDrawDistance, 0);
	return pObjectNew;
}
// 0.3.7 (�� ����������� ������ bIsNPC)
CPlayerPed* CGame::NewPlayer(int iSkin, float fX, float fY, float fZ, float fRotation, bool unk, bool bIsNPC)
{
    const int slot = FindFirstFreePlayerPedSlot();
    if (slot < 2 || slot >= PLAYER_PED_SLOTS) {
        FLog("CGame::NewPlayer: no free player-ped slot");
        return nullptr;
    }

    const uint8_t bytePedSlot = static_cast<uint8_t>(slot);
    CPlayerPed* pPed = new CPlayerPed(bytePedSlot, iSkin, fX, fY, fZ, fRotation);
    if (!pPed)
        return nullptr;

    if (!pPed->m_pPed) {
        FLog("CGame::NewPlayer: native ped creation failed for slot %u", bytePedSlot);
        delete pPed;
        return nullptr;
    }

    bUsedPlayerSlots[bytePedSlot] = true;
    return pPed;
}
// 0.3.7
bool CGame::RemovePlayer(CPlayerPed* pPed)
{
    if (!pPed)
        return false;

    const uint8_t slot = pPed->m_bytePlayerNumber;
    delete pPed;

    if (slot >= 2 && slot < PLAYER_PED_SLOTS)
        bUsedPlayerSlots[slot] = false;
    return true;
}
// 0.3.7
void CGame::DisableMarker(uint32_t dwMarker)
{
	ScriptCommand(&disable_marker, dwMarker);
}
// 0.3.7
uint32_t CGame::CreateRadarMarkerIcon(uint8_t byteType, float fPosX, float fPosY, float fPosZ, uint32_t dwColor, uint8_t byteStyle)
{
    uintptr dwMarkerID = 0;

    if(byteStyle == 1)
        ScriptCommand(&create_marker_icon, fPosX, fPosY, fPosZ, byteType, static_cast<void*>(&dwMarkerID));
    else if(byteStyle == 2)
        ScriptCommand(&create_radar_marker_icon, fPosX, fPosY, fPosZ, byteType, static_cast<void*>(&dwMarkerID));
    else if(byteStyle == 3)
        ScriptCommand(&create_icon_marker_sphere, fPosX, fPosY, fPosZ, byteType, static_cast<void*>(&dwMarkerID));
    else
        ScriptCommand(&create_radar_marker_without_sphere, fPosX, fPosY, fPosZ, byteType, static_cast<void*>(&dwMarkerID));

    if(byteType == 0)
    {
        if(dwColor >= 1004)
        {
            ScriptCommand(&set_marker_color, dwMarkerID, dwColor);
            ScriptCommand(&show_on_radar, dwMarkerID, 3);
        }
        else
        {
            ScriptCommand(&set_marker_color, dwMarkerID, dwColor);
            ScriptCommand(&show_on_radar, dwMarkerID, 2);
        }
    }

    return dwMarkerID;
}
// 0.3.7
bool CGame::IsAnimationLoaded(const char* szAnimLib)
{
	return ScriptCommand(&is_animation_loaded, szAnimLib);
}
// 0.3.7
void CGame::RequestAnimation(const char* szAnimLib)
{
	ScriptCommand(&request_animation, szAnimLib);
}
// 0.3.7
float CGame::FindGroundZForCoord(float fX, float fY, float fZ)
{
    // SCM local variables are always 32-bit. Receive the raw float bits in
    // a zero-initialized pointer-sized temporary, then decode the low word.
    uintptr_t groundResult = 0;
    ScriptCommand(&get_ground_z, fX, fY, fZ, static_cast<void*>(&groundResult));

    const uint32_t groundBits = static_cast<uint32_t>(groundResult);
    float fGroundZ = 0.0f;
    std::memcpy(&fGroundZ, &groundBits, sizeof(fGroundZ));
    return fGroundZ;
}
// 0.3.7
void CGame::DisableAutoAim()
{
	//CHook::RET(g_libGTASA + 0x4C6CF4); // CPlayerPed::FindWeaponLockOnTarget
	//CHook::RET(g_libGTASA + 0x4C7CDC); // CPlayerPed::FindNextWeaponLockOnTarget

	// CPed::SetWeaponLockOnTarget
	//CHook::RET(g_libGTASA + 0x4A82D4/*0x438DB4*/);
}

// 0.3.7
void CGame::EnabledAutoAim()
{
	CHook::RET(g_libGTASA + 0x4C6CF4); // CPlayerPed::FindWeaponLockOnTarget
	CHook::RET(g_libGTASA + 0x4C7CDC); // CPlayerPed::FindNextWeaponLockOnTarget
}
// 0.3.7
CVehicle* CGame::NewVehicle(int iVehicleType, float fX, float fY, float fZ, float fRotation, bool bAddSiren)
{
	if (iVehicleType < 400 || iVehicleType > 611)
		return nullptr;

	bool bPreloaded = false;
	if (m_bPreloadedVehicleModels[iVehicleType - 400] == true) {
		bPreloaded = true;
	}

    // Model loading and SCM vehicle creation can fail on a full/invalid pool.
    // Do not let a constructor exception escape the game loop and abort the app.
    CVehicle* pNewVehicle = nullptr;
    try {
        pNewVehicle = new CVehicle(iVehicleType, fX, fY, fZ, fRotation, bPreloaded, bAddSiren);
    } catch (...) {
        FLog("CGame::NewVehicle failed safely: model=%d", iVehicleType);
        return nullptr;
    }

    if (!pNewVehicle)
        return nullptr;

    if (!pNewVehicle->m_pVehicle) {
        FLog("CGame::NewVehicle returned an empty vehicle: model=%d", iVehicleType);
        pNewVehicle->m_bNonOwningProxy = true;
        delete pNewVehicle;
        return nullptr;
    }

    return pNewVehicle;
}
// 0.3.7
void CGame::SetCheckpointInformation(CVector* vecPos, CVector* vecSize)
{
	m_vecCheckpointPos.x = vecPos->x;
	m_vecCheckpointPos.y = vecPos->y;
	m_vecCheckpointPos.z = vecPos->z;

	m_vecCheckpointExtent.x = vecSize->x;
	m_vecCheckpointExtent.y = vecSize->y;
	m_vecCheckpointExtent.z = vecSize->z;
	
	if (m_dwCheckpointMarker)
	{
		DisableMarker(m_dwCheckpointMarker);
		m_dwCheckpointMarker = 0;

		m_dwCheckpointMarker = CreateRadarMarkerIcon(0,
			m_vecCheckpointPos.x,
			m_vecCheckpointPos.y,
			m_vecCheckpointPos.z,
			1005, 0);
	}
}
// 0.3.7
void CGame::SetRaceCheckpointInformation(uint8_t byteType, CVector* vecPos, CVector* vecNextPos, float fRadius)
{
	m_vecRaceCheckpointPos.x = vecPos->x;
	m_vecRaceCheckpointPos.y = vecPos->y;
	m_vecRaceCheckpointPos.z = vecPos->z;

	m_vecRaceCheckpointNextPos.x = vecNextPos->x;
	m_vecRaceCheckpointNextPos.y = vecNextPos->y;
	m_vecRaceCheckpointNextPos.z = vecNextPos->z;

	m_byteRaceType = byteType;
	m_fRaceCheckpointRadius = fRadius;

	if (m_dwRaceCheckpointMarker)
	{
		DisableMarker(m_dwRaceCheckpointMarker);
		
		m_dwRaceCheckpointMarker = CreateRadarMarkerIcon(0,
			m_vecRaceCheckpointPos.x,
			m_vecRaceCheckpointPos.y,
			m_vecRaceCheckpointPos.z,
			1005,
			0);
	}

	MakeRaceCheckpoint();
}
// 0.3.7
void CGame::MakeRaceCheckpoint()
{
	DisableRaceCheckpoint();

	ScriptCommand(&create_racing_checkpoint, (int)m_byteRaceType,
		m_vecRaceCheckpointPos.x, m_vecRaceCheckpointPos.y, m_vecRaceCheckpointPos.z,
		m_vecRaceCheckpointNextPos.x, m_vecRaceCheckpointNextPos.y, m_vecRaceCheckpointNextPos.z,
		m_fRaceCheckpointRadius, static_cast<void*>(&m_dwRaceCheckpointHandle));

	m_bRaceCheckpointsEnabled = true;
}
// 0.3.7
void CGame::DisableRaceCheckpoint()
{
	if (m_dwRaceCheckpointHandle)
	{
		ScriptCommand(&destroy_racing_checkpoint, m_dwRaceCheckpointHandle);
		m_dwRaceCheckpointHandle = 0;
	}

	m_bRaceCheckpointsEnabled = false;
}

void CGame::SetWantedLevel(uint8_t level)
{
	//CHook::WriteMemory(g_libGTASA+0x2BDF6E, (uintptr_t)&level, 1);
}

// ULDUZ_FIX: CWanted::SetWantedLevel deyeri maksimumla kesir, ona gore maksimum qaldirilmalidir.
void CGame::SetMaxWantedLevel(int level)
{
    ScriptCommand(&set_max_wanted_level, level);
}

void CGame::EnableStuntBonus(bool bEnable)
{
	//CHook::UnFuck(0x7BE2A8);
	//*(int*)(g_libGTASA+0x7BE2A8) = (int)bEnable;
}
// 0.3.7
void CGame::DisplayGameText(const char* szStr, int iTime, int iSize)
{
    ScriptCommand(&text_clear_all);
    CFont::AsciiToGxtChar(szStr, szGameTextMessage);

    // CMessages::AddBigMesssage
    (( void (*)(uint16_t*, int, int))(g_libGTASA + (VER_x32 ? 0x0054C62C + 1 : 0x66C150)))(szGameTextMessage, iTime, iSize);
}
// 0.3.7
void CGame::AddToLocalMoney(int iAmmount)
{
	ScriptCommand(&add_to_player_money, 0, iAmmount);
}
// 0.3.7
void CGame::ResetLocalMoney()
{
	int iMoney = GetLocalMoney();
	if (!iMoney) return;

	if (iMoney < 0)
		AddToLocalMoney(abs(iMoney));
	else
		AddToLocalMoney(-(iMoney));
}
// 0.3.7
int CGame::GetLocalMoney()
{
	return 0;
}
// 0.3.7
void CGame::DisableEnterExits()
{
#if VER_x32
    uintptr_t addr = *(uintptr_t*)(g_libGTASA + (VER_2_1 ? 0x007A1E20 : 0x700120));
    int count = *(uint32_t*)(addr+8);

    addr = *(uintptr_t*)addr;

    for(int i=0; i<count; i++)
    {
        *(uint16_t*)(addr+0x30) = 0;
        addr += 0x3C;
    }
#endif
}

void CGame::ToggleCJWalk(bool bUseCJWalk)
{
        CHook::NOP(g_libGTASA + (VER_x32 ? 0x004C5F6A : 0x5C3970), 2);
}

void CGame::InitialiseOnceBeforeRW() {
    CMemoryMgr::Init();
    CHook::CallFunction<void>("_ZN14MobileSettings10InitializeEv"); // впадлу реверсить т.к. меню надо вообще удалить
    CHook::CallFunction<void>("_ZN13CLocalisation10InitialiseEv");
    CFileMgr::Initialise();
    CdStreamInit(TOTAL_IMG_ARCHIVES); // mb use TOTAL_IMG_ARCHIVES?
    CHook::CallFunction<void>("_ZN4CPad10InitialiseEv");
}

void CameraSize(RwCamera* camera, RwRect* rect, RwReal viewWindow, RwReal aspectRatio) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005D32AC + 1 : 0x6F7F84), camera, rect, viewWindow, aspectRatio);
}

void CameraDestroy(RwCamera* camera) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005D33A4 + 1 : 0x6F80C0), camera);
}


void LightsCreate(RpWorld* world) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x0046FC08 + 1 : 0x55BDCC), world);
}

void InitGui();

bool CGame::InitialiseRenderWare() {
    FLog("InitialiseRenderWare ..");

    CCamera& TheCamera = *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));

    CTxdStore::Initialise();
    CVisibilityPlugins::Initialise();

#if VER_SAMP
    TextureDatabaseRuntime::Load("mobile", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("txd", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("gta3", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("gta_int", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("cutscene", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("player", false, TextureDatabaseFormat::DF_PVR);
    TextureDatabaseRuntime::Load("menu", false, TextureDatabaseFormat::DF_PVR);
#else
    TextureDatabaseRuntime::Load("samp", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("mobile", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("txd", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("gta3", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("gta_int", false, TextureDatabaseFormat::DF_Default);
    TextureDatabaseRuntime::Load("player", false, TextureDatabaseFormat::DF_PVR);
    TextureDatabaseRuntime::Load("menu", false, TextureDatabaseFormat::DF_PVR);
    //TextureDatabaseRuntime::Load("cutscene", false, TextureDatabaseFormat::DF_Default);

    /*TextureDatabaseRuntime* radar = TextureDatabaseRuntime::Load("radar", false, TextureDatabaseFormat::DF_ETC);
    TextureDatabaseRuntime::Register(radar);

    //skins
    TextureDatabaseRuntime* skins = TextureDatabaseRuntime::Load("skins", false, TextureDatabaseFormat::DF_ETC);
    TextureDatabaseRuntime::Register(skins);

    // cars
    TextureDatabaseRuntime* cars = TextureDatabaseRuntime::Load("cars", false, TextureDatabaseFormat::DF_ETC);
    TextureDatabaseRuntime::Register(cars);*/
#endif


    const auto camera = RwCameraCreate();
    if (!camera) {
        CameraDestroy(camera);
        return false;
    }

    const auto frame = RwFrameCreate();
    rwObjectHasFrameSetFrame(&camera->object.object, frame);
    camera->frameBuffer = RwRasterCreate(RsGlobal->maximumWidth, RsGlobal->maximumHeight, 0, rwRASTERTYPECAMERA);
    camera->zBuffer = RwRasterCreate(RsGlobal->maximumWidth, RsGlobal->maximumHeight, 0, rwRASTERTYPEZBUFFER);
    if (!camera->object.object.parent) {
        CameraDestroy(camera);
        return false;
    }
    Scene.m_pRwCamera = camera;
    TheCamera.Init();
    TheCamera.SetRwCamera(Scene.m_pRwCamera);
    RwCameraSetFarClipPlane(Scene.m_pRwCamera, 2000.0f);
    RwCameraSetNearClipPlane(Scene.m_pRwCamera, 0.9f);
    CameraSize(Scene.m_pRwCamera, nullptr, 0.7f, 4.0f / 3.0f);

    RwBBox bb;
    bb.sup = { 10'000.0f,  10'000.0f,  10'000.0f};
    bb.inf = {-10'000.0f, -10'000.0f, -10'000.0f};

    if (Scene.m_pRpWorld = RpWorldCreate(&bb); !Scene.m_pRpWorld) {
        CameraDestroy(Scene.m_pRwCamera);
        Scene.m_pRwCamera = nullptr;

        return false;
    }
    RpWorldAddCamera(Scene.m_pRpWorld, Scene.m_pRwCamera);
    LightsCreate(Scene.m_pRpWorld);
//	CreateDebugFont();
    CFont::Initialise();
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x0046FF38 + 1 : 0x55C1C8)); // CHud::Initialise();
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005B1188 + 1 : 0x6D5970)); // CPlayerSkin::Initialise();
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005B28D4 + 1 : 0x6D6E30)); // CPostEffects::Initialise();
    CGame::m_pWorkingMatrix1 = RwMatrixCreate();
    CGame::m_pWorkingMatrix2 = RwMatrixCreate();

    InitGui();

    return true;
}

void CGame::PostToMainThread(std::function<void()> task)
{
    std::lock_guard<std::mutex> lock(mtx);
    tasks.push(std::move(task));
}

void CGame::ProcessMainThreadTasks()
{
    std::function<void()> task;
    {
        std::lock_guard<std::mutex> lock(mtx);
        if (tasks.empty())
            return;
        task = std::move(tasks.front());
        tasks.pop();
    }
    if (task)
        task();
}
extern CGame* pGame;
extern CNetGame* pNetGame;
extern UI *pUI;

void MainLoop();
void PerfLog_Frame();   // settings.cpp
void CGame::Process() {
    if(bIsGameExiting)return;
    PerfLog_Frame();   // CRASHLOG

    MainLoop();
    if (pNetGame)
    {
        if(pGame && pGame->FindPlayerPed() && pUI && pUI->buttonpanel() && pUI->buttonpanel()->m_bH)
        {
            if(pGame->FindPlayerPed()->IsInVehicle())
            {
                pUI->buttonpanel()->m_bH->setCaption("D/B");
            }
            else
                pUI->buttonpanel()->m_bH->setCaption("H");
        }

        CObjectPool* pObjectPool = pNetGame->GetObjectPool();
        if (pObjectPool) {
            pObjectPool->Process();
            pObjectPool->ProcessMaterialText();
        }

        CTextDrawPool* pTextDrawPool = pNetGame->GetTextDrawPool();
        if (pTextDrawPool) {
            pTextDrawPool->SnapshotProcess();
        }
    }

    ProcessMainThreadTasks();

    uint32_t CurrentTimeInCycles;
    uint32_t v1; // r4
    uint32_t v2; // r5
    uint32_t v3; // r5

    //FIXME
    ((void(*)())(g_libGTASA + (VER_x32 ? 0x003F8B50 + 1 : 0x4DB464)))(); // CPad::UpdatePads()
    ((void(*)())(g_libGTASA + (VER_x32 ? 0x002B03F8 + 1 : 0x36F374)))(); // CTouchInterface::Clear()
    ((void(*)())(g_libGTASA + (VER_x32 ? 0x0028C178 + 1 : 0x3467BC)))(); // CHID::Update()

//	CLoadMonitor::BeginFrame(&g_LoadMonitor);
    CurrentTimeInCycles = CTimer::GetCurrentTimeInCycles();
    v1 = CurrentTimeInCycles / CTimer::GetCyclesPerMillisecond();

    CStreaming::Update();

    v2 = CTimer::GetCurrentTimeInCycles();
    v3 = v2 / CTimer::GetCyclesPerMillisecond();

    //	CCutsceneMgr::Update();

    if ( !(CTimer::m_CodePause << 0x18) )
    {
        auto gMobileMenu = (uintptr_t *) (g_libGTASA + (VER_x32 ? 0x006E0074 : 0x8BE780));
        ((void(*)(uintptr_t*))(g_libGTASA + (VER_x32 ? 0x0029A730 + 1 : 0x356A7C)))(gMobileMenu); // MobileMenu::Update
    }

    // CTheZones::Update()

    // CCover::Update()

    CCamera& TheCamera = *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));

//	auto p_tx = (CSimpleTransform *)&TheCamera + 0x14 + 0x30;
//	if ( !TheCamera.m_pMat )
//		p_tx = *TheCamera + 0x4;

    //CAudioZones::Update(0, p_tx->m_translate);

    *(int32_t*)(g_libGTASA + (VER_x32 ? 0x00A7D22C: 0xD217F8)) = 0; // CWindModifiers::Number

    if ( !CTimer::m_CodePause && !CTimer::m_UserPause )
    {
        CSprite2d::SetRecipNearClip();
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005C89F8 + 1 : 0x6ECF00)))(); // CSprite2d::InitPerFrame();
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005A8A74 + 1 : 0x6CC898)))(); // CFont::InitPerFrame()
        // CCheat::DoCheats();
        // CClock::Update()

        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005CC2E8 + 1 : 0x6F0BD8)))(); // CWeather::Update()
        ((void(*)())(g_libGTASA + (VER_x32 ? 0x0032AED8 + 1 : 0x3F3AD8)))(); // CTheScripts::Process()
        // CCollision::Update()
        //CCollision::Update();

        // CPathFind::UpdateStreaming

        CHook::CallFunction<void>(g_libGTASA+(VER_x32?0x57D098+1:0x6A0A14));// CTrain::UpdateTrains();
        //CHook::CallFunction<void>(g_libGTASA+(VER_x32?0x572EBC+1:0x695608));// CHeli::UpdatHelis
        // CDarkel::Update()
        ((void(*)())(g_libGTASA + (VER_x32 ? 0x005BE838 + 1 : 0x6E2F08)))(); // CSkidmarks::Update();
        ((void(*)())(g_libGTASA + (VER_x32 ? 0x005AB4C8 + 1 : 0x6D032C)))(); // CGlass::Update()
        // CWanted::UpdateEachFrame();
        // CCreepingFire::Update();
        // CSetPieces::Update();

        auto gFireManager = (uintptr_t *) (g_libGTASA + (VER_x32 ? 0x00958800 : 0xBC12D8));
        ((void (*)(uintptr_t *)) (g_libGTASA + (VER_x32 ? 0x003F1628 + 1 : 0x4D361C)))(gFireManager); // CFireManager::Update

        // Do not initialise the single-player world while the title/menu
        // sequence is still active. The new-game sequence can reset population
        // and traffic state, so wait until GTA has a real local player ped.
        // Read GTA's native player slot directly. CGame::FindPlayerPed()
        // lazily constructs the SA-MP wrapper and executes SCM commands, which
        // is not appropriate as a readiness probe during menu/startup frames.
        const int focusedPlayer = CWorld::PlayerInFocus;
        const bool offlineWorldReady =
            g_bOfflineMode && focusedPlayer >= 0 && focusedPlayer < 1004 &&
            CWorld::Players[focusedPlayer].m_pPed != nullptr;

        // Re-enable GTA's native single-player population and traffic only
        // after the offline player exists. Resolve symbols first; retain the
        // verified 2.10 address fallbacks for builds whose ELF table is stripped.
        static uint32_t lastMaxWantedApply = 0;
        if (g_bOfflineMode && offlineWorldReady && g_libGTASA) {
            // ULDUZ_FIX: hekaye skripti (main.scm) maksimumu 4 edir; 6-da saxla.
            if (GetTickCount() - lastMaxWantedApply >= 5000) {
                lastMaxWantedApply = GetTickCount();
                SetMaxWantedLevel(6);
            }

            using NativeVoidFn = void (*)();
            using NativeThisFn = void (*)(void*);
            using PopulationUpdateFn = void (*)(bool);
            static bool worldInitialised = false;
            static uint32_t lastWorldLookup = 0;
            const uint32_t now = GetTickCount();

            if (!worldInitialised &&
                (lastWorldLookup == 0 || now - lastWorldLookup >= 3000)) {
                lastWorldLookup = now;
                auto resolveOrOffset = [](const char* name, uintptr_t armv7, uintptr_t arm64) -> uintptr_t {
                    uintptr_t address = ResolveGameSymbol(name);
                    if (!address)
                        address = g_libGTASA + (VER_x32 ? armv7 : arm64);
                    return address;
                };

                // GTA's native initialisation order matters: traffic controller,
                // path graph, population cycle, population groups, generators.
                const uintptr_t carCtrlReInit = resolveOrOffset(
                    "_ZN8CCarCtrl6ReInitEv", 0x002E7515, 0x003AAC74);
                const uintptr_t pathReInit = resolveOrOffset(
                    "_ZN9CPathFind6ReInitEv", 0x00315315, 0x003DB450);
                const uintptr_t popCycleInit = resolveOrOffset(
                    "_ZN9CPopCycle10InitialiseEv", 0x004717E1, 0x0055DD5C);
                const uintptr_t populationInit = resolveOrOffset(
                    "_ZN11CPopulation10InitialiseEv", 0x004CC235, 0x005CB4A4);
                const uintptr_t generatorsInit = resolveOrOffset(
                    "_ZN17CTheCarGenerators4InitEv", 0x0056E60D, 0x006907A8);

                if (carCtrlReInit)
                    reinterpret_cast<NativeVoidFn>(carCtrlReInit)();

                if (pathReInit) {
                    // ThePaths is a global CPathFind instance in GTA SA 2.10.
                    // Resolve the actual object from ELF symbols first; the
                    // old fixed address is only a compatibility fallback.
                    uintptr_t pathsObjectAddress = ResolveGameSymbol("_Z8ThePaths");
                    if (!pathsObjectAddress)
                        pathsObjectAddress = g_libGTASA + (VER_x32 ? 0x007A61F0 : 0x009869C0);

                    if (pathsObjectAddress) {
                        reinterpret_cast<NativeThisFn>(pathReInit)(
                            reinterpret_cast<void*>(pathsObjectAddress));
                    } else {
                        FLog("Offline CPathFind::ReInit skipped: ThePaths object unavailable");
                    }
                }

                if (popCycleInit)
                    reinterpret_cast<NativeVoidFn>(popCycleInit)();

                if (populationInit) {
                    reinterpret_cast<NativeVoidFn>(populationInit)();
                    if (generatorsInit)
                        reinterpret_cast<NativeVoidFn>(generatorsInit)();
                    worldInitialised = true;
                    FLog("Offline GTA world initialised: paths, population and traffic generators");
                } else {
                    FLog("Offline CPopulation::Initialise unavailable; will retry");
                }
            }

            // GTA's normal main loop streams path nodes. SA-MP's custom
            // loop omitted this call, so traffic/ped population could be
            // initialised without the path graph being kept current.
            static NativeVoidFn pathStreamingUpdate = nullptr;
            static uint32_t lastPathStreamingLookup = 0;
            if (!pathStreamingUpdate &&
                (lastPathStreamingLookup == 0 || now - lastPathStreamingLookup >= 3000)) {
                lastPathStreamingLookup = now;
                pathStreamingUpdate = reinterpret_cast<NativeVoidFn>(
                    ResolveGameSymbol("_ZN9CPathFind15UpdateStreamingEv"));
                FLog("Offline CPathFind::UpdateStreaming: %s",
                     pathStreamingUpdate ? "resolved" : "not found");
            }
            if (pathStreamingUpdate)
                pathStreamingUpdate();

            // Increase the stock population slightly before generating peds.
            // Keep GTA's native pool limits untouched to avoid pool pressure.
            // Script (main.scm) sonradan sixligi sifirlaya biler, ona gore her kadr yazilir.
            static float* pedDensity = nullptr;
            static uint32_t lastPedDensityLookup = 0;
            if (!pedDensity &&
                (lastPedDensityLookup == 0 || now - lastPedDensityLookup >= 3000)) {
                lastPedDensityLookup = now;
                pedDensity = reinterpret_cast<float*>(
                    ResolveGameSymbol("_ZN11CPopulation20PedDensityMultiplierE"));
            }
            if (worldInitialised && pedDensity)
                *pedDensity = 1.20f;

            // The stock startup loop calls GeneratePedsAtStartOfGame through
            // CPopulation::Update after a short countdown. This custom loop may
            // enter population processing with that countdown already consumed,
            // so explicitly seed the initial pedestrian wave once. Clear the
            // countdown afterwards to prevent a duplicate startup wave.
            static bool startPedsGenerated = false;
            static uint32_t lastStartPedLookup = 0;
            if (worldInitialised && !startPedsGenerated &&
                (lastStartPedLookup == 0 || now - lastStartPedLookup >= 3000)) {
                lastStartPedLookup = now;
                const uintptr_t generatePedsAtStart =
                    ResolveGameSymbol("_ZN11CPopulation25GeneratePedsAtStartOfGameEv");
                const uintptr_t pedStartCountdown =
                    ResolveGameSymbol("_ZN11CPopulation24m_CountDownToPedsAtStartE");
                if (generatePedsAtStart) {
                    reinterpret_cast<NativeVoidFn>(generatePedsAtStart)();
                    if (pedStartCountdown)
                        *reinterpret_cast<uint8_t*>(pedStartCountdown) = 0;
                    startPedsGenerated = true;
                    FLog("Offline: initial pedestrian population generated");
                } else {
                    FLog("Offline: CPopulation::GeneratePedsAtStartOfGame not found; will retry");
                }
            }

            static PopulationUpdateFn populationUpdate = nullptr;
            if (!populationUpdate) {
                uintptr_t address = ResolveGameSymbol("_ZN11CPopulation6UpdateEb");
                if (!address)
                    address = g_libGTASA + (VER_x32 ? 0x004CC380 + 1 : 0x5CB5E0);
                populationUpdate = reinterpret_cast<PopulationUpdateFn>(address);
            }
            if (populationUpdate)
                populationUpdate(true);

            // SA-MP owns the frame loop instead of GTA's stock single-player
            // loop. Keep native projectile and bullet entities moving in
            // offline mode; AddBullet itself only creates their records.
            static NativeVoidFn bulletInfoUpdate = nullptr;
            static NativeVoidFn projectileInfoUpdate = nullptr;
            static uint32_t lastWeaponUpdateLookup = 0;
            if ((!bulletInfoUpdate || !projectileInfoUpdate) &&
                (lastWeaponUpdateLookup == 0 || now - lastWeaponUpdateLookup >= 3000)) {
                lastWeaponUpdateLookup = now;
                if (!bulletInfoUpdate) {
                    bulletInfoUpdate = reinterpret_cast<NativeVoidFn>(
                        ResolveGameSymbol("_ZN11CBulletInfo6UpdateEv"));
                    FLog("Offline CBulletInfo::Update: %s",
                         bulletInfoUpdate ? "resolved" : "not found");
                }
                if (!projectileInfoUpdate) {
                    projectileInfoUpdate = reinterpret_cast<NativeVoidFn>(
                        ResolveGameSymbol("_ZN15CProjectileInfo6UpdateEv"));
                    FLog("Offline CProjectileInfo::Update: %s",
                         projectileInfoUpdate ? "resolved" : "not found");
                }
            }
            if (bulletInfoUpdate)
                bulletInfoUpdate();
            if (projectileInfoUpdate)
                projectileInfoUpdate();

            // This update is normally called by the single-player game loop.
            // SA-MP's custom loop leaves it disabled, so police pursuit tasks
            // and wanted-level state otherwise become partially stale.
            static NativeVoidFn wantedUpdate = nullptr;
            if (!wantedUpdate)
                wantedUpdate = reinterpret_cast<NativeVoidFn>(
                    ResolveGameSymbol("_ZN7CWanted15UpdateEachFrameEv"));
            if (wantedUpdate)
                wantedUpdate();

            using TrafficFn = void (*)();
            static TrafficFn processCarGenerators = nullptr;
            static TrafficFn generateRandomCars = nullptr;
            static TrafficFn removeDistantCars = nullptr;
            static TrafficFn removeCarsIfFull = nullptr;
            static uint32_t lastTrafficLookup = 0;

            const bool trafficReady = processCarGenerators && generateRandomCars &&
                                      removeDistantCars && removeCarsIfFull;
            if (!trafficReady &&
                (lastTrafficLookup == 0 || now - lastTrafficLookup >= 3000)) {
                lastTrafficLookup = now;
                auto resolveTraffic = [](const char* name, uintptr_t armv7, uintptr_t arm64) -> TrafficFn {
                    uintptr_t address = ResolveGameSymbol(name);
                    if (!address)
                        address = g_libGTASA + (VER_x32 ? armv7 : arm64);
                    return reinterpret_cast<TrafficFn>(address);
                };
                if (!processCarGenerators)
                    processCarGenerators = resolveTraffic(
                        "_ZN17CTheCarGenerators7ProcessEv", 0x0056E3C1, 0x00690560);
                if (!generateRandomCars)
                    generateRandomCars = resolveTraffic(
                        "_ZN8CCarCtrl18GenerateRandomCarsEv", 0x002E833D, 0x003ABB3C);
                if (!removeDistantCars)
                    removeDistantCars = resolveTraffic(
                        "_ZN8CCarCtrl17RemoveDistantCarsEv", 0x002EC525, 0x003B02F4);
                if (!removeCarsIfFull)
                    removeCarsIfFull = resolveTraffic(
                        "_ZN8CCarCtrl27RemoveCarsIfThePoolGetsFullEv", 0x002ECA8D, 0x003B0920);

                FLog("Offline traffic functions: generators=%d random=%d distant=%d pool=%d",
                    processCarGenerators != nullptr, generateRandomCars != nullptr,
                    removeDistantCars != nullptr, removeCarsIfFull != nullptr);
            }

            if (processCarGenerators)
                processCarGenerators();
            if (!CTimer::bSkipProcessThisFrame) {
                // GTA staggers random road traffic generation to avoid spikes.
                if ((CTimer::m_FrameCounter & 3) == 0 && generateRandomCars)
                    generateRandomCars();
                if (removeDistantCars)
                    removeDistantCars();
                if (removeCarsIfFull)
                    removeCarsIfFull();
            }
        }
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005DB8E8 + 1 : 0x700AF4)))(); // CWeapon::UpdateWeapons()
//		if ( !CCutsceneMgr::ms_running )
//			CTheCarGenerators::Process();
//		CCranes::UpdateCranes();
//		CClouds::Update();
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005A6720 + 1 : 0x6CA130)))(); // CMovingThings::Update();
        ((void(*)())(g_libGTASA + (VER_x32 ? 0x005CBB20 + 1 : 0x6F04CC)))(); // CWaterCannons::Update()
//		CUserDisplay::Process();
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x00427744 + 1 : 0x50BE40)))(); // CWorld::Process()

//		CLoadMonitor::EndFrame(&g_LoadMonitor);

        if ( !CTimer::bSkipProcessThisFrame )
        {
            CPickups::Update();
//			CCarCtrl::PruneVehiclesOfInterest();
            CHook::CallFunction<void>(g_libGTASA+(VER_x32?0x30E760+1:0x3D4134)); //CGarages::Update();
// 			CEntryExitManager::Update();
            CHook::CallFunction<void>(g_libGTASA+(VER_x32?0x3616C4+1:0x4304D0)); //	CStuntJumpManager::Update();
            ((void (*)()) (g_libGTASA + (VER_x32 ? 0x0059CFC0 + 1 : 0x6C13F0)))(); // CBirds::Update()
            ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005C03E4 + 1 : 0x6E4A7C)))(); // CSpecialFX::Update()
            // CRopes::Update();
        }
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005B28D8 + 1 : 0x6D6E34)))(); // CPostEffects::Update()
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x0041EF78 + 1 : 0x502ADC)))(); // CTimeCycle::Update() crash without
        PerfTweaks::AfterTimeCycleUpdate();

        // CPopCycle selects the pedestrian groups and population density for
        // the current zone/time. It is normally called by the stock game loop,
        // but this client owns CGame::Process and had left it disabled.
        if (g_bOfflineMode && offlineWorldReady) {
            using NativeVoidFn = void (*)();
            static NativeVoidFn populationCycleUpdate = nullptr;
            static uint32_t lastPopulationCycleLookup = 0;
            const uint32_t now = GetTickCount();
            if (!populationCycleUpdate &&
                (lastPopulationCycleLookup == 0 || now - lastPopulationCycleLookup >= 3000)) {
                lastPopulationCycleLookup = now;
                populationCycleUpdate = reinterpret_cast<NativeVoidFn>(
                    ResolveGameSymbol("_ZN9CPopCycle6UpdateEv"));
                FLog("Offline CPopCycle::Update: %s",
                     populationCycleUpdate ? "resolved" : "not found");
            }
            if (populationCycleUpdate) {
                populationCycleUpdate();

                // PED_FIX: zonanin piyada modellerini yukle. CPopCycle::Update-den
                // SONRA cagirilmalidir (cari zona melumati lazimdir).
                StreamOfflinePeds(CWorld::Players[CWorld::PlayerInFocus].m_pPed);
            }
        }

        // CInterestingEvents::ScanForNearbyEntities

        ((void (*)(CCamera*)) (g_libGTASA + (VER_x32 ? 0x003DC7D0 + 1 : 0x4BAB78)))(&TheCamera); // CCamera::Process()

        // CCullZones::Update() менты не могут найти?
        CHook::CallFunction<void>(g_libGTASA+(VER_x32 ? 0x307D8C+1:0x3CD630));// CGameLogic::Update()
        // CGangWars::Update();
        // CConversations::Update()
        // CPedToPlayerConversations::Update()
        // CBridge::Update()

        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005A3E40 + 1 : 0x6C75E4)))(); // CCoronas::DoSunAndMoon()
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005A22C8 + 1 : 0x6C5BE0)))(); // CCoronas::Update()
        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x005BD370 + 1 : 0x6E1BC4)))(); // CShadows::UpdatePermanentShadows()

        // CPlantMgr::Update

        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x002CA3A4 + 1 : 0x38B6DC)))(); // CCustomBuildingRenderer::Update()
//		if ( v6 <= 3 )
//			CCarCtrl::GenerateRandomCars();
//		CRoadBlocks::GenerateRoadBlocks();
//		CCarCtrl::RemoveDistantCars();
//		CCarCtrl::RemoveCarsIfThePoolGetsFull();
        auto temp = TheCamera.m_pRwCamera;

        auto g_fx = *(uintptr_t *) (g_libGTASA + (VER_x32 ? 0x00820520 : 0xA062A8));
        ((void (*)(uintptr_t*, RwCamera*, float )) (g_libGTASA + (VER_x32 ? 0x00363DE0 + 1 : 0x433F48)))(&g_fx, temp, CTimer::ms_fTimeStep / 50.0f); // Fx_c::Update

        auto g_breakMan = (uintptr_t *) (g_libGTASA + (VER_x32 ? 0x0099DD14 : 0xC31CF0));
        ((void (*)(uintptr_t*, float )) (g_libGTASA + (VER_x32 ? 0x0045267C + 1 : 0x53AFDC)))(g_breakMan, CTimer::ms_fTimeStep); // BreakManager_c::Update

        // InteriorManager_c::Update(&g_interiorMan);
        // ProcObjectMan_c::Update

        // WaterCreatureManager_c::Update

        ((void (*)()) (g_libGTASA + (VER_x32 ? 0x00596540 + 1 : 0x6BB3A8)))(); // CWaterLevel::PreRenderWater()
    }

    //CHook::CallFunction<void>(g_libGTASA+(VER_x32?0x572EBC+1:0x695608));
//	CCheat::ProcessAllCheats();
    static bool once = false;
    if (!once)
    {
        //CCrossHair::Init();
        once = true;
        return;
    }
}

void CGame::InjectHooks()
{
    CHook::Redirect("_ZN5CGame22InitialiseOnceBeforeRWEv", &CGame::InitialiseOnceBeforeRW);
    CHook::Redirect("_ZN5CGame7ProcessEv", &CGame::Process);

    CHook::Write(g_libGTASA + (VER_x32 ? 0x00678C38 : 0x84F8A0), &CGame::currArea);

    CHook::Write(g_libGTASA + (VER_x32 ? 0x006796E8 : 0x850DF0), &CGame::m_pWorkingMatrix1);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x00677B38 : 0x84D6A0), &CGame::m_pWorkingMatrix2);
}

bool CGame::CanSeeOutSideFromCurrArea() {
    return currArea == AREA_CODE_NORMAL_WORLD;
}