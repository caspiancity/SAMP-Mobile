#include <GLES2/gl2.h>
#include "../main.h"
#include "../vendor/armhook/patch.h"
#include "game.h"
#include "../net/netgame.h"
#include "../gui/gui.h"
#include "Textures/TextureDatabase.h"
#include "Textures/TextureDatabaseEntry.h"
#include "Textures/TextureDatabaseRuntime.h"
#include "Scene.h"
#include "sprite2d.h"
#include "Entity/PlayerPedGta.h"
#include "Pools.h"
#include "java/jniutil.h"
#include "game/Models/ModelInfo.h"
#include "MatrixLink.h"
#include "MatrixLinkList.h"
#include "game/Collision/Collision.h"
#include "TxdStore.h"
#include "util/CUtil.h"
#include "Coronas.h"
#include "multitouch.h"
#include "Streaming.h"
#include "References.h"
#include "VisibilityPlugins.h"
#include "game/Animation/AnimManager.h"
#include "FileLoader.h"
#include "Renderer.h"
#include "CrossHair.h"
#include "World.h"

extern UI* pUI;
extern CGame* pGame;
extern CNetGame *pNetGame;
extern MaterialTextGenerator* pMaterialTextGenerator;

uint8_t byteInternalPlayer = 0;
CPedGTA* dwCurPlayerActor = 0;
uint8_t byteCurPlayer = 0;

extern "C" uintptr_t get_lib()
{
	return g_libGTASA;
}
// 0.3.7
PLAYERID FindPlayerIDFromGtaPtr(CEntityGTA* pEntity)
{
	if (pEntity == nullptr || !pNetGame) return INVALID_PLAYER_ID;

	CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
	CVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();

	PLAYERID PlayerID = pPlayerPool->FindRemotePlayerIDFromGtaPtr((CPedGTA*)pEntity);
	if (PlayerID != INVALID_PLAYER_ID) return PlayerID;

	VEHICLEID VehicleID = pVehiclePool->FindIDFromGtaPtr((CVehicleGTA*)pEntity);
	if (VehicleID != INVALID_VEHICLE_ID)
	{
		for (PLAYERID i = 0; i < MAX_PLAYERS; i++)
		{
			CRemotePlayer* pRemotePlayer = pPlayerPool->GetAt(i);
			if (pRemotePlayer && pRemotePlayer->CurrentVehicleID() == VehicleID) {
				return i;
			}
		}
	}

	return INVALID_PLAYER_ID;
}
// 0.3.7
PLAYERID FindActorIDFromGtaPtr(CPedGTA* pPed)
{
	if (pPed && pNetGame && pNetGame->GetActorPool()) {
		return pNetGame->GetActorPool()->FindIDFromGtaPtr(pPed);
	}

	return INVALID_PLAYER_ID;
}

/* =============================================================================== */

void RenderEffects() {
//	RenderEffects();
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x0059DA40 + 1 : 0x6C1D6C));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005BE914 + 1 : 0x6E2FB4));
//    CRopes::Render();
//    CGlass::Render();
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005A6BC8 + 1 : 0x6CA5D0));
    CVisibilityPlugins::RenderReallyDrawLastObjects();
    CCoronas::Render();

    // FIXME
    CCamera& TheCamera = *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));
    auto g_fx = *(uintptr_t *) (g_libGTASA + (VER_x32 ? 0x00820520 : 0xA062A8));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x00363DF0 + 1 : 0x433F54), &g_fx, TheCamera.m_pRwCamera, false);

    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005CBBAC + 1 : 0x6F054C));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x0059BF84 + 1 : 0x6C0268));
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005A1C38 + 1 : 0x6C552C));
    //   CClouds::VolumetricCloudsRender();
////    if (CHeli::NumberOfSearchLights || CTheScripts::NumberOfScriptSearchLights) {
////        CHeli::Pre_SearchLightCone();
////        CHeli::RenderAllHeliSearchLights();
////        CTheScripts::RenderAllSearchLights();
////        CHeli::Post_SearchLightCone();
////    }
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005E3390 + 1 : 0x708DF0));
////    if (CReplay::Mode != MODE_PLAYBACK && !CPad::GetPad(0)->DisablePlayerControls) {
////        FindPlayerPed()->DrawTriangleForMouseRecruitPed();
////    }
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005C0B14 + 1 : 0x6E50CC));
//    //CVehicleRecording::Render();
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005B19D0 + 1 : 0x6D6068));
//    //CRenderer::RenderFirstPersonVehicle();
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005B5F78 + 1 : 0x6DA2B8));

    //DebugModules::Render3D();
}

/*void MainLoop();
void(*Render2dStuff)();
void Render2dStuff_hook()
{
    Render2dStuff();
    if(pNetGame)
    {
        CTextDrawPool* pTextDrawPool = pNetGame->GetTextDrawPool();
        if(pTextDrawPool) pTextDrawPool->Draw();
    }
    if (pUI) pUI->render();
    return;
}*/
extern bool g_bHideAllUI;
void Render2dStuff()
{
    if( CHook::CallFunction<bool>(g_libGTASA + (VER_x32 ? 0x001BB7F4 + 1 : 0x24EA90)) ) // emu_IsAltRenderTarget()
        CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x001BC20C + 1 : 0x24F5B8)); // emu_FlushAltRenderTarget()

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, RWRSTATE(FALSE));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, RWRSTATE(FALSE));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, RWRSTATE(TRUE));
    RwRenderStateSet(rwRENDERSTATESRCBLEND, RWRSTATE(rwBLENDSRCALPHA));
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, RWRSTATE(rwBLENDINVSRCALPHA));
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, RWRSTATE(rwRENDERSTATENARENDERSTATE));
    RwRenderStateSet(rwRENDERSTATECULLMODE, RWRSTATE(rwCULLMODECULLNONE));

    //((void (*)()) (g_libGTASA + (VER_x32 ? 0x00437B0C + 1 : 0x51CFF0)))(); // CHud::DrawRadar
    //CHook::CallFunction<void>("_ZN4CHud14DrawScriptTextEh", true);
    if (!g_bHideAllUI) CHook::CallFunction<void>("_ZN4CHud4DrawEv");
    //	GPS::Draw();
    //
    if (!g_bHideAllUI) ((void(*)(bool) )(g_libGTASA + (VER_x32 ? 0x002B0BD8 + 1 : 0x36FB00)) )(false); // CTouchInterface::DrawAll

    CHook::CallFunction<void>("_Z12emu_GammaSeth", 1);

    ((void (*)(bool)) (g_libGTASA + (VER_x32 ? 0x0054BDD4 + 1 : 0x66B678)))(1u); // CMessages::Display - gametext
    ((void (*)(bool)) (g_libGTASA + (VER_x32 ? 0x005A9120 + 1 : 0x6CCEA0)))(1u); // CFont::RenderFontBuffer
    CHook::CallFunction<void>("_Z12emu_GammaSeth", 0);

    if(pNetGame)
    {
        CTextDrawPool* pTextDrawPool = pNetGame->GetTextDrawPool();
        if(pTextDrawPool && !g_bHideAllUI) pTextDrawPool->Draw();
    }

    if (pUI) pUI->render();
}

/* =============================================================================== */

int (*CRadar__SetCoordBlip)(int r0, float X, float Y, float Z, int r4, int r5, char* name);
int CRadar__SetCoordBlip_hook(int r0, float X, float Y, float Z, int r4, int r5, char* name)
{
	if(pNetGame && !strncmp(name, "CODEWAY", 7))
	{
		float fFindZ = CWorld::FindGroundZForCoord(X, Y) + 1.5f;

		if(pNetGame->GetGameState() != GAMESTATE_CONNECTED) return 0;

		RakNet::BitStream bsSend;
		bsSend.Write(X);
		bsSend.Write(Y);
		bsSend.Write(fFindZ);
		pNetGame->GetRakClient()->RPC(&RPC_MapMarker, &bsSend, HIGH_PRIORITY, RELIABLE, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
	}

	return CRadar__SetCoordBlip(r0, X, Y, Z, r4, r5, name);
}

/* =============================================================================== */

void(*CRadar_DrawRadarGangOverlay)(uint32_t unk);
void CRadar_DrawRadarGangOverlay_hook(uint32_t unk)
{
	if (pNetGame)
	{
		CGangZonePool *pGangZonePool = pNetGame->GetGangZonePool();
		if (pGangZonePool) {
			pGangZonePool->Draw(unk);
		}
	}
}

/* =============================================================================== */

typedef struct {
    CVector     vecPosObject;
    CQuaternion m_qRotation;
    int32       wModelIndex;
    union {
        struct { // CFileObjectInstanceType
            uint32 m_nAreaCode : 8;
            uint32 m_bRedundantStream : 1;
            uint32 m_bDontStream : 1; // Merely assumed, no countercheck possible.
            uint32 m_bUnderwater : 1;
            uint32 m_bTunnel : 1;
            uint32 m_bTunnelTransition : 1;
            uint32 m_nReserved : 19;
        };
        uint32 m_nInstanceType;
    };
    int32 m_nLodInstanceIndex; // -1 - without LOD model
} stLoadObjectInstance;
VALIDATE_SIZE(stLoadObjectInstance, (VER_x32 ? 0x28 : 0x28));

extern int iBuildingToRemoveCount;
extern REMOVEBUILDING_DATA BuildingToRemove[1000];

int (*CFileLoader__LoadObjectInstance)(stLoadObjectInstance *thiz);
int CFileLoader__LoadObjectInstance_hook(stLoadObjectInstance *thiz) {
	if (thiz) {
		if (iBuildingToRemoveCount >= 1) {
			for (int i = 0; i < iBuildingToRemoveCount; i++)
			{
				float fDistance = GetDistance(BuildingToRemove[i].vecPos, thiz->vecPosObject);
				if (fDistance <= BuildingToRemove[i].fRange) {
					if (BuildingToRemove[i].dwModel == -1 || thiz->wModelIndex == (uint16_t) BuildingToRemove[i].dwModel) {
						thiz->wModelIndex = 19300;
                        //thiz->vecPosObject = 0.0f;
						break;
					}
				}
			}
		}
	}

	return CFileLoader__LoadObjectInstance(thiz);
}

extern int iBuildingToRemoveCount;
extern std::list<REMOVE_BUILDING_DATA> RemoveBuildingData;
void (*CEntity_Render)(CEntityGTA* pEntity);
int g_iLastRenderedObject;
void CEntity_Render_hook(CEntityGTA* pEntity)
{
    if(iBuildingToRemoveCount > 1)
    {
        if(pEntity && pNetGame && pNetGame->GetObjectPool() && *(uintptr_t*)pEntity != g_libGTASA+(VER_x32 ? 0x667D18:0x8300A0) && !pNetGame->GetObjectPool()->GetObjectFromGtaPtr(pEntity))
        {
            for (auto &entry : RemoveBuildingData)
            {
                float fDistance = GetDistance(entry.vecPos, pEntity->GetMatrix().m_pos);
                if(fDistance <= entry.fRange)
                {
                    if(pEntity->GetModelId() == entry.usModelIndex)
                    {
                        pEntity->m_bUsesCollision = 0;
                        pEntity->m_bCollisionProcessed = 0;
                        return;
                    }
                }
            }
        }
    }
    g_iLastRenderedObject = pEntity->GetModelId();
    CEntity_Render(pEntity);
}

/* =============================================================================== */

/* =============================================================================== */

void (*CObject_Render)(CObjectGta* thiz);
void CObject_Render_hook(CObjectGta* thiz)
{
    CObjectGta *object = thiz;
    if (!object)
        return;

    // SA-MP material overrides are only available in online mode.
    if (pNetGame && pNetGame->GetObjectPool())
    {
        CObject *pObject = pNetGame->GetObjectPool()->FindObjectFromGtaPtr(object);
        if (pObject && pObject->m_pEntity)
        {
            RwObject* rwObject = (RwObject*)pObject->m_pEntity->m_pRwObject;
            if (rwObject)
            {
                if (pObject->m_bHasMaterial || pObject->m_bHasMaterialText)
                {
                    RwFrameForAllObjects((RwFrame*)rwObject->parent,
                        (RwObject *(*)(RwObject *, void *))ObjectMaterialCallBack, pObject);
                }
                if (pObject->m_bHasMaterialText)
                {
                    RwFrameForAllObjects((RwFrame*)rwObject->parent,
                        (RwObject *(*)(RwObject *, void *))ObjectMaterialTextCallBack, pObject);
                }
            }
        }
    }

    // Always draw the stock GTA object. Offline mode intentionally has no CNetGame.
    CObject_Render(object);
}

/* =============================================================================== */

/* =============================================================================== */

bool NotifyEnterVehicle(CVehicleGTA *_pVehicle)
{
	if(!pNetGame) {
		return false;
	}

	CVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
	if(!pVehiclePool) {
		return false;
	}

	CVehicle *pVehicle = nullptr;
	VEHICLEID VehicleID = pVehiclePool->FindIDFromGtaPtr(_pVehicle);

	if(VehicleID <= 0 || VehicleID >= MAX_VEHICLES) {
		return false;
	}

	if(!pVehiclePool->GetSlotState(VehicleID)) {
		return false;
	}

	pVehicle = pVehiclePool->GetAt(VehicleID);
	if(!pVehicle) {
		return false;
	}

	CLocalPlayer *pLocalPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();

	if(pLocalPlayer) {
		FLog("Vehicle ID: %d", VehicleID);
		pLocalPlayer->SendEnterVehicleNotification(VehicleID, false);
	}

	return true;
}

int (*TaskEnterVehicle)(uintptr_t a1, uintptr_t a2);
int TaskEnterVehicleHook(uintptr_t a1, uintptr_t a2)
{
    if(!NotifyEnterVehicle((CVehicleGTA*)a1)) {
        return false;
    }

    // CTask::operator new
    uintptr_t pTask = ((uintptr_t (*)(void))(g_libGTASA + (VER_x32 ? 0x4D6A70:0x5D7414)))();

    // CTaskComplexEnterCarAsDriver::CTaskComplexEnterCarAsDriver
    ((void (__fastcall *)(uintptr_t, uintptr_t))(g_libGTASA + (VER_x32 ? 0x4F6FE0:0x6007E0)))(pTask, a1);

    // CTaskManager::SetTask
    ((int (__fastcall *)(uintptr_t, uintptr_t, int, int))(g_libGTASA + (VER_x32 ? 0x53397A:0x64E084)))(a2, pTask, 3, 0);

    return true;
}

void (*CTaskComplexLeaveCar)(uintptr_t** thiz, CVehicleGTA* pVehicle, int iTargetDoor, int iDelayTime, bool bSensibleLeaveCar, bool bForceGetOut);
void CTaskComplexLeaveCar_hook(uintptr_t** thiz, CVehicleGTA* pVehicle, int iTargetDoor, int iDelayTime, bool bSensibleLeaveCar, bool bForceGetOut)
{
	uintptr_t dwRetAddr = 0;
	__asm__ volatile ("mov %0, lr" : "=r" (dwRetAddr));
	dwRetAddr -= g_libGTASA;

	if (dwRetAddr == 0x409A42+1 || dwRetAddr == 0x40A818+1)
	{
		if (pNetGame)
		{
			if ((CVehicleGTA*)GamePool_FindPlayerPed()->pVehicle == pVehicle)
			{
				CVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
				VEHICLEID VehicleID = pVehiclePool->FindIDFromGtaPtr((CVehicleGTA*)GamePool_FindPlayerPed()->pVehicle);
				if (VehicleID != INVALID_VEHICLE_ID)
				{
					CVehicle* pVehicle = pVehiclePool->GetAt(VehicleID);
					CLocalPlayer* pLocalPlayer = pNetGame->GetPlayerPool()->GetLocalPlayer();
					if (pVehicle && pLocalPlayer)
					{
						if (pVehicle->IsATrainPart())
						{
							RwMatrix mat = pVehicle->m_pVehicle->GetMatrix().ToRwMatrix();
							pLocalPlayer->GetPlayerPed()->RemoveFromVehicleAndPutAt(mat.pos.x + 2.5f, mat.pos.y + 2.5f, mat.pos.z);
						}
						else
						{
							pLocalPlayer->SendExitVehicleNotification(VehicleID);
						}
					}
				}
			}
		}
	}

	(*CTaskComplexLeaveCar)(thiz, pVehicle, iTargetDoor, iDelayTime, bSensibleLeaveCar, bForceGetOut);
}

/* =============================================================================== */

uint32_t CRadar__GetRadarTraceColor(uint32_t color, uint8_t bright, uint8_t friendly)
{
    return TranslateColorCodeToRGBA(color);
}

#if VER_x32
uint32_t CHudColours__GetIntColour(uint32 colour_id)
{
	return TranslateColorCodeToRGBA(colour_id);
}
#else
uint32_t CHudColours__GetIntColour(uintptr* thiz, uint8 colour_id)
{
    return TranslateColorCodeToRGBA(colour_id);
}
#endif

/* =============================================================================== */

void CamCtl_OnTouch(int type, int num, int x, int y);   // AZ_PATCH4 (gui.cpp)
bool CamX_OnTouch(int type, int num, int x, int y);   // AZ_CAMX
void CamX_InstallHooks();
void (*AND_TouchEvent)(int type, int num, int posX, int posY);
void AND_TouchEvent_hook(int type, int num, int posX, int posY)
{
	// imgui
	//bool bRet = pUI->OnTouchEvent(type, num, posX, posY);

	// FIRE_FIX: barmaq qaldirilmasi HEMISHE qeyde alinir. Eks halda pauza/dialog
	// zamani "itmish" barmaq qalir ve sonraki toxunushlar udulur.
	if (type == 1)
		CamX_OnTouch(type, num, posX, posY);

	if (pGame->IsGamePaused())
		return AND_TouchEvent(type, num, posX, posY);

	if (pUI != nullptr)
	{
		switch (type)
		{
			case 2: // push
				pUI->touchEvent(ImVec2(posX, posY), TouchType::push);
				break;

			case 3: // move
				pUI->touchEvent(ImVec2(posX, posY), TouchType::move);
				break;

			case 1: // pop
				pUI->touchEvent(ImVec2(posX, posY), TouchType::pop);
				break;
		}

        if (UI_HandlingDlgCapturedEvent()) {
            return AND_TouchEvent(1, 0, 0, 0);
        }

        if (pUI->keyboard()->visible() || pUI->dialog()->visible()) {
            AND_TouchEvent(1, 0, 0, 0);
            return;
        }
        else
        {
            if (pNetGame && pNetGame->GetTextDrawPool())
            {
                if (!pNetGame->GetTextDrawPool()->onTouchEvent(type, num, posX, posY)) {
                    return AND_TouchEvent(1, 0, 0, 0);
                }
            }
        }
	}

	if (type != 1 && CamX_OnTouch(type, num, posX, posY)) { AND_TouchEvent(1, num, posX, posY); return; }   // AZ_CAMX
	if (pGame->IsGameInputEnabled())
		AND_TouchEvent(type, num, posX, posY);
	else
		AND_TouchEvent(1, 0, 0, 0);
}

/* =============================================================================== */

/* =============================================================================== */

/* =============================================================================== */

uint32_t (*CPed__GetWeaponSkill)(CPedGTA *thiz);
uint32_t CPed__GetWeaponSkill_hook(CPedGTA *thiz)
{
	bool bWeaponSkillStored = false;

	dwCurPlayerActor = thiz;
	byteInternalPlayer = CWorld::PlayerInFocus;
	byteCurPlayer = FindPlayerNumFromPedPtr(dwCurPlayerActor);

	if(dwCurPlayerActor && byteCurPlayer != 0 && CWorld::PlayerInFocus == 0)
	{
		GameStoreLocalPlayerSkills();
		GameSetRemotePlayerSkills(byteCurPlayer);
		bWeaponSkillStored = true;
	}

	// CPed::GetWeaponSkill
	uint32_t result = (( uint32_t (*)(CPedGTA *, uint32_t))(g_libGTASA+0x4A55E2+1))(thiz, thiz->m_aWeapons[thiz->m_nActiveWeaponSlot].dwType);

	if(bWeaponSkillStored)
	{
		GameSetLocalPlayerSkills();
		bWeaponSkillStored = false;
	}

	return result;
}

/* =============================================================================== */

extern CPlayerPed* g_pCurrentFiredPed;
extern BULLET_DATA* g_pCurrentBulletData;

extern int g_iLagCompensationMode;

void SendBulletSync(CVector* vecOrigin, CVector* a2, CColPoint *colPoint, CEntityGTA** ppEntity)
{
    CMatrix mat1, mat2;

    static BULLET_DATA bulletData;
    memset(&bulletData, 0, sizeof(BULLET_DATA));

    bulletData.vecOrigin.x = vecOrigin->x;
    bulletData.vecOrigin.y = vecOrigin->y;
    bulletData.vecOrigin.z = vecOrigin->z;

    bulletData.vecPos.x = colPoint->m_vecPoint.x;
    bulletData.vecPos.y = colPoint->m_vecPoint.y;
    bulletData.vecPos.z = colPoint->m_vecPoint.z;

    if (ppEntity)
    {
        CEntityGTA* pEntity = *ppEntity;
        if (pEntity)
        {
            if (g_iLagCompensationMode != 0)
            {
                bulletData.vecOffset.x = colPoint->m_vecPoint.x - pEntity->m_matrix->m_pos.x;
                bulletData.vecOffset.y = colPoint->m_vecPoint.y - pEntity->m_matrix->m_pos.y;
                bulletData.vecOffset.z = colPoint->m_vecPoint.z - pEntity->m_matrix->m_pos.z;
            }
            else
            {
                memset(&mat1, 0, sizeof(CMatrix));
                memset(&mat2, 0, sizeof(CMatrix));
                // RwMatrixOrthoNormalize
                auto entMat = pEntity->GetMatrix().ToRwMatrix();
                RwMatrixOrthoNormalize(reinterpret_cast<RwMatrix *>(&mat2), &entMat);
                // RwMatrixInvert
                Invert(mat1, mat2);

                ProjectMatrix(&bulletData.vecOffset, &mat1, &colPoint->m_vecPoint);
            }

            bulletData.pEntity = pEntity;
        }
        else bulletData.vecOffset = 0;
    }

    pGame->FindPlayerPed()->ProcessBulletData(&bulletData);
}

extern bool g_customFire;
/* 0.3.7 */
uint32_t(*CWeapon__FireInstantHit)(CWeapon* thiz, CPedGTA* pFiringEntity, CVector* vecOrigin, CVector* muzzlePosn, CEntityGTA* targetEntity,
								  CVector* target, CVector* originForDriveBy, bool arg6, bool muzzle);
uint32_t CWeapon__FireInstantHit_hook(CWeapon* thiz, CPedGTA* pFiringEntity, CVector* vecOrigin, CVector* muzzlePosn, CEntityGTA* targetEntity,
									 CVector* target, CVector* originForDriveBy, bool arg6, bool muzzle)
{
    // Offline single-player must use GTA's original weapon path. The SA-MP
    // lag-compensation hook suppresses non-player ped shots and reroutes the
    // local player's bullets, which breaks both police AI and offline firing.
    if (g_bOfflineMode) {
        // Offline single-player uses GTA's own CWeapon::Fire path for both
        // the local player and AI. Do not re-enter the SA-MP FireInstant
        // wrapper here: it rebuilds muzzle coordinates and can lose the
        // native shot context supplied by the game.
        static unsigned int offFireCalls = 0;
        const unsigned int id = ++offFireCalls;
        if (id <= 20)
            FLog("OFF_FIRE enter #%u weapon=%p shooter=%p origin=%p muzzle=%p targetEntity=%p",
                 id, (void*)thiz, (void*)pFiringEntity, (void*)vecOrigin,
                 (void*)muzzlePosn, (void*)targetEntity);

        const uint32_t result = CWeapon__FireInstantHit(thiz, pFiringEntity, vecOrigin, muzzlePosn,
                                                        targetEntity, target, originForDriveBy, arg6, muzzle);
        if (id <= 20)
            FLog("OFF_FIRE exit #%u result=%u", id, result);
        return result;
    }

	if (pNetGame && pNetGame->GetPlayerPool() &&
            pNetGame->GetPlayerPool()->GetLocalPlayer() &&
            pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPlayerPed() &&
            pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPlayerPed()->m_pPed) // CWeapon::Fire
    {
       	if(pFiringEntity != GamePool_FindPlayerPed())
			return muzzle;

		if(pNetGame)
		{
            pNetGame->GetPlayerPool()->ApplyCollisionChecking();
		}

		if(pGame)
		{
			CPlayerPed *pPlayerPed = pGame->FindPlayerPed();
			if(pPlayerPed)
				pPlayerPed->FireInstant();
		}

		if(pNetGame)
		{
            pNetGame->GetPlayerPool()->ResetCollisionChecking();
		}

		return muzzle;
    }

    return CWeapon__FireInstantHit(thiz, pFiringEntity, vecOrigin, muzzlePosn, targetEntity,
                                  target, originForDriveBy, arg6, muzzle);
}

bool g_bForceWorldProcessLineOfSight = false;
uint32_t (*CWeapon__ProcessLineOfSight)(CVector *vecOrigin, CVector *vecEnd, CVector *vecPos, CPedGTA **ppEntity, CWeapon *pWeaponSlot, CPedGTA **ppEntity2, bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7);
uint32_t CWeapon__ProcessLineOfSight_hook(CVector *vecOrigin, CVector *vecEnd, CVector *vecPos, CPedGTA **ppEntity, CWeapon *pWeaponSlot, CPedGTA **ppEntity2, bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7)
{
    // Offline single-player must use GTA's native hit-test path; SA-MP's
    // lag-compensation bookkeeping is only valid when a network game exists.
    if (g_bOfflineMode) {
        static unsigned int offLosCalls = 0;
        const unsigned int id = ++offLosCalls;
        const uint32_t result = CWeapon__ProcessLineOfSight(vecOrigin, vecEnd, vecPos, ppEntity,
                                                            pWeaponSlot, ppEntity2, b1, b2, b3, b4, b5, b6, b7);
        if (id <= 30)
            FLog("OFF_LOS #%u result=%u hitPed=%p secondPed=%p",
                 id, result, (void*)(ppEntity ? *ppEntity : nullptr),
                 (void*)(ppEntity2 ? *ppEntity2 : nullptr));
        return result;
    }

    uintptr_t dwRetAddr = 0;
    GET_LR(dwRetAddr);

    FLog("dwRetAddr CWeapon__ProcessLineOfSight_hook 0x%llx", dwRetAddr);
#if VER_x32
    if(dwRetAddr >= 0x005DC178 && dwRetAddr <= 0x005DD684)
		g_bForceWorldProcessLineOfSight = true;
#else
    if(dwRetAddr >= 0x701494 && dwRetAddr <= 0x702B18)
        g_bForceWorldProcessLineOfSight = true;
#endif

    return CWeapon__ProcessLineOfSight(vecOrigin, vecEnd, vecPos, ppEntity, pWeaponSlot, ppEntity2, b1, b2, b3, b4, b5, b6, b7);
}

uint32_t(*CWorld__ProcessLineOfSight)(CVector*, CVector*, CColPoint *colPoint, CEntityGTA**, bool, bool, bool, bool, bool, bool, bool, bool);
uint32_t CWorld__ProcessLineOfSight_hook(CVector* vecOrigin, CVector* vecEnd, CColPoint *colPoint, CEntityGTA** ppEntity,
										bool b1, bool b2, bool b3, bool b4, bool b5, bool b6, bool b7, bool b8)
{
    if (g_bOfflineMode) {
        static unsigned int offWorldLosCalls = 0;
        const unsigned int id = ++offWorldLosCalls;
        const uint32_t result = CWorld__ProcessLineOfSight(vecOrigin, vecEnd, colPoint, ppEntity,
                                                           b1, b2, b3, b4, b5, b6, b7, b8);
        if (id <= 30)
            FLog("OFF_WORLD_LOS #%u result=%u hitEntity=%p",
                 id, result, (void*)(ppEntity ? *ppEntity : nullptr));
        return result;
    }

    uintptr_t dwRetAddr = 0;
    GET_LR(dwRetAddr);

    if(dwRetAddr == (VER_x32 ? 0x005dd0b0 + 1 : 0x70253C) || g_bForceWorldProcessLineOfSight)
    {
        g_bForceWorldProcessLineOfSight = false;
		//LOGI("CWorld_ProcessLineOfSight iLagCompensationMode: %d", g_iLagCompensationMode);
        static CVector vecPosPlusOffset;

		if (g_iLagCompensationMode != 2)
		{
			if (g_pCurrentFiredPed != pGame->FindPlayerPed())
			{
				if (g_pCurrentBulletData && g_pCurrentBulletData->pEntity)
				{
					if (*(uintptr_t*)(g_pCurrentBulletData->pEntity) != g_libGTASA+(VER_x32 ? 0x667D18:0x8300A0)) // CPlaceable
					{
                        if (g_iLagCompensationMode)
                        {
                            vecPosPlusOffset.x = g_pCurrentBulletData->pEntity->GetPosition().x + g_pCurrentBulletData->vecOffset.x;
                            vecPosPlusOffset.y = g_pCurrentBulletData->pEntity->GetPosition().y + g_pCurrentBulletData->vecOffset.y;
                            vecPosPlusOffset.z = g_pCurrentBulletData->pEntity->GetPosition().z + g_pCurrentBulletData->vecOffset.z;
                        }
                        else
                        {
                            //FLog("vecPosPlusOffset %f %f %f", vecPosPlusOffset.x, vecPosPlusOffset.y, vecPosPlusOffset.z);
                            //FLog("pEntity->GetMatrix().m_up %f %f %f", g_pCurrentBulletData->pEntity->GetMatrix().m_up.x, g_pCurrentBulletData->pEntity->GetMatrix().m_up.y, g_pCurrentBulletData->pEntity->GetMatrix().m_up.z);
                            //FLog("g_pCurrentBulletData->vecOffset %f %f %f", g_pCurrentBulletData->vecOffset.x, g_pCurrentBulletData->vecOffset.y, g_pCurrentBulletData->vecOffset.z);
                            ProjectMatrix((CVector*)&vecPosPlusOffset, &g_pCurrentBulletData->pEntity->GetMatrix(), &g_pCurrentBulletData->vecOffset);
                            //vecPosPlusOffset.x = pEntity->GetMatrix().m_up.x * g_pCurrentBulletData->vecOffset.z + pEntity->GetMatrix().m_forward.x * g_pCurrentBulletData->vecOffset.y + pEntity->GetMatrix().m_right.x * g_pCurrentBulletData->vecOffset.x + pEntity->GetMatrix().m_pos.x;
                            //vecPosPlusOffset.y = pEntity->GetMatrix().m_up.y * g_pCurrentBulletData->vecOffset.z + pEntity->GetMatrix().m_forward.y * g_pCurrentBulletData->vecOffset.y + pEntity->GetMatrix().m_right.y * g_pCurrentBulletData->vecOffset.x + pEntity->GetMatrix().m_pos.y;
                            //vecPosPlusOffset.z = pEntity->GetMatrix().m_up.z * g_pCurrentBulletData->vecOffset.z + pEntity->GetMatrix().m_forward.z * g_pCurrentBulletData->vecOffset.y + pEntity->GetMatrix().m_right.z * g_pCurrentBulletData->vecOffset.x + pEntity->GetMatrix().m_pos.z;
                        }

                        vecEnd->x = vecPosPlusOffset.x - vecOrigin->x + vecPosPlusOffset.x;
                        vecEnd->y = vecPosPlusOffset.y - vecOrigin->y + vecPosPlusOffset.y;
                        vecEnd->z = vecPosPlusOffset.z - vecOrigin->z + vecPosPlusOffset.z;
					}
				}
			}
		}

		uint32_t result = CWorld__ProcessLineOfSight(vecOrigin, vecEnd, colPoint, ppEntity, b1, b2, b3, b4, b5, b6, b7, b8);

		if (g_iLagCompensationMode == 2)
		{
			if (g_pCurrentFiredPed == pGame->FindPlayerPed()) {
				SendBulletSync(vecOrigin, vecEnd, colPoint, ppEntity);
			}
			return result;
		}

		if (g_pCurrentFiredPed)
		{
			if (g_pCurrentFiredPed != pGame->FindPlayerPed())
			{
				if (g_pCurrentBulletData)
				{
					if (g_pCurrentBulletData->pEntity == nullptr)
					{
                        CPedGTA* pLocalPed = GamePool_FindPlayerPed();
						if (*ppEntity == GamePool_FindPlayerPed() ||
                                pLocalPed->IsInVehicle() && *ppEntity == pLocalPed->pVehicle)
						{
							result = 0;
							*ppEntity = nullptr;
                            colPoint->m_vecPoint.x = 0.0f;
                            colPoint->m_vecPoint.y = 0.0f;
                            colPoint->m_vecPoint.z = 0.0f;
							return result;
						}
					}
				}
			}
			else {
				SendBulletSync(vecOrigin, vecEnd, colPoint, ppEntity);
			}
		}

		return result;
	}

	return CWorld__ProcessLineOfSight(vecOrigin, vecEnd, colPoint, ppEntity, b1, b2, b3, b4, b5, b6, b7, b8);
}
// 0.3.7
uint32_t(*CWeapon__FireSniper)(CWeapon* thiz, CPedGTA* pFiringEntity, CEntityGTA* victim, CVector* target);
uint32_t CWeapon__FireSniper_hook(CWeapon* thiz, CPedGTA* pFiringEntity, CEntityGTA* victim, CVector* target)
{
    // Offline mode must retain GTA's original sniper implementation. The old
    // SA-MP hook swallowed the native result for every sniper shot, so the
    // weapon animation could play without the bullet actually being fired.
    if (g_bOfflineMode) {
        // Keep GTA's native sniper shot path intact in single-player.
        return CWeapon__FireSniper(thiz, pFiringEntity, victim, target);
    }

    if (pFiringEntity == GamePool_FindPlayerPed())
    {
        if (pGame)
        {
            CPlayerPed* pPlayerPed = pGame->FindPlayerPed();
            if (pPlayerPed)
                pPlayerPed->FireInstant();
        }
    }

    return true;
}
// 0.3.7
bool(*CBulletInfo_AddBullet)(CEntityGTA* creator, int weaponType, CVector pos, CVector velocity);
bool CBulletInfo_AddBullet_hook(CEntityGTA* creator, int weaponType, CVector pos, CVector velocity)
{
    // Do not apply SA-MP bullet speed scaling or force an extra bullet update
    // in offline mode; GTA's native projectile simulation owns this path.
    if (g_bOfflineMode)
        return CBulletInfo_AddBullet(creator, weaponType, pos, velocity);

	velocity.x *= 50.0f;
	velocity.y *= 50.0f;
	velocity.z *= 50.0f;

	CBulletInfo_AddBullet(creator, weaponType, pos, velocity);

	// CBulletInfo::Update
	CHook::CallFunction<void>("_ZN11CBulletInfo6UpdateEv");
	return true;
}

#pragma pack(push, 1)
struct CPedDamageResponseCalculator
{
    CPedGTA* m_pDamager;
	float m_fDamageFactor;
	int m_pedPieceType;
	int m_weaponType;
};
#pragma pack(pop)
// 0.3.7
bool ComputeDamageResponse(CPedDamageResponseCalculator* calculator, CPedGTA* pPed)
{
    CPedGTA* pGamePed = GamePool_FindPlayerPed();
	bool isLocalPed = false;

	if (!pNetGame) return false;

    CPedGTA* pDamager = calculator->m_pDamager;
	if (pDamager != pGamePed && IsValidGamePed(pGamePed)) /* CCivilianPed */
		return true;

	if (pPed == pGamePed) {
		isLocalPed = true;
	}
	else if (pDamager != pGamePed) {
		return false;
	}

	CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
	CLocalPlayer* pLocalPlayer = pPlayerPool->GetLocalPlayer();
	PLAYERID PlayerID;

	if (isLocalPed)
	{
		PlayerID = FindPlayerIDFromGtaPtr(pDamager);
		pLocalPlayer->SendTakeDamageEvent(PlayerID,
										  calculator->m_fDamageFactor,
										  calculator->m_weaponType,
										  calculator->m_pedPieceType);
	}
	else
	{
		PlayerID = FindPlayerIDFromGtaPtr(pPed);
		if (PlayerID != INVALID_PLAYER_ID)
		{
			pLocalPlayer->SendGiveDamageEvent(PlayerID,
											  calculator->m_fDamageFactor,
											  calculator->m_weaponType,
											  calculator->m_pedPieceType);
			if (pPlayerPool->GetAt(PlayerID)->IsNPC())
				return true;
		}
		else
		{
			PLAYERID ActorID = FindActorIDFromGtaPtr(pPed);
			if (ActorID != INVALID_PLAYER_ID) {
				pLocalPlayer->SendGiveDamageEvent(ActorID,
												  calculator->m_fDamageFactor,
												  calculator->m_weaponType,
												  calculator->m_pedPieceType);
				return true;
			}
		}
	}


	// :check_friendly_fire
	if (!pNetGame->m_pNetSet->bFriendlyFire)
		return false;
	uint8_t byteTeam = pPlayerPool->GetLocalPlayer()->m_byteTeam;
	if (byteTeam == NO_TEAM ||
		PlayerID == INVALID_PLAYER_ID ||
		pPlayerPool->GetAt(PlayerID)->m_byteTeam != byteTeam) {
		return false;
	}

	return true;
}

// 0.3.7
void (*CPedDamageResponseCalculator__ComputeDamageResponse)(CPedDamageResponseCalculator* thiz, CPedGTA* pPed, uintptr_t* a3, uint32_t a4);
void CPedDamageResponseCalculator__ComputeDamageResponse_hook(CPedDamageResponseCalculator* thiz, CPedGTA* pPed, uintptr_t *a3, uint32_t a4)
{
    if (g_bOfflineMode) {
        static unsigned int offDamageCalls = 0;
        const unsigned int id = ++offDamageCalls;
        if (id <= 30)
            FLog("OFF_DAMAGE enter #%u calc=%p ped=%p response=%p",
                 id, (void*)thiz, (void*)pPed, (void*)a3);

        if (thiz && pPed && a3) {
            CPedDamageResponseCalculator__ComputeDamageResponse(thiz, pPed, a3, a4);
            if (id <= 30)
                FLog("OFF_DAMAGE native-called #%u", id);
        } else if (id <= 30) {
            FLog("OFF_DAMAGE SKIPPED #%u null argument", id);
        }
        return;
    }

	if (thiz == nullptr || pPed == nullptr || a3 == nullptr) return;

    if (ComputeDamageResponse(thiz, pPed))
        return;

	CPedDamageResponseCalculator__ComputeDamageResponse(thiz, pPed, a3, a4);
}

void (*CRenderer_RenderEverythingBarRoads)();
void CRenderer_RenderEverythingBarRoads_hook() {

	CRenderer_RenderEverythingBarRoads();

	if (pNetGame) {
		CObjectPool* pObjectPool = pNetGame->GetObjectPool();
		if (pObjectPool) {
			for (OBJECTID i = 0; i < MAX_OBJECTS; i++) {
				CObject* pObject = pObjectPool->GetAt(i);
				if (pObject && pObject->m_bForceRender) {
                    // CEntity::PreRender
                    ((void (*)(CEntityGTA*))(*(void**)(pObject->m_pEntity + (VER_x32 ? 0x48:0x48*2))))(pObject->m_pEntity);

                    // CRenderer::RenderOneNonRoad
                    ((void (*)(CEntityGTA*))(g_libGTASA+ (VER_x32 ? 0x41030C + 1:0x4F56E0)))(pObject->m_pEntity);
				}
			}
		}
	}
}

#include "CFPSFix.h"
#include "ES2VertexBuffer.h"
#include "RQ_Commands.h"
#include "Pickups.h"
#include "TimeCycle.h"
#include "game/Pipelines/CustomCar/CustomCarEnvMapPipeline.h"
#include "game/Pipelines/CustomBuilding/CustomBuildingDNPipeline.h"
#include "COcclusion.h"
#include "RealTimeShadowManager.h"
#include "game/Widgets/WidgetGta.h"

CFPSFix g_fps;

void (*ANDRunThread)(void* a1);
void ANDRunThread_hook(void* a1)
{
	g_fps.PushThread(gettid());

	ANDRunThread(a1);
}

static constexpr float ar43 = 4.0f/3.0f;
float *ms_fAspectRatio;
void (*DrawCrosshair)(uintptr_t* thiz);
void DrawCrosshair_hook(uintptr_t* thiz)
{
	float save1 = CCamera::m_f3rdPersonCHairMultX;
	CCamera::m_f3rdPersonCHairMultX = 0.530f - (*ms_fAspectRatio - ar43) * 0.01125f;

	float save2 = CCamera::m_f3rdPersonCHairMultY;
	CCamera::m_f3rdPersonCHairMultY = 0.400f + (*ms_fAspectRatio - ar43) * 0.03600f;

	DrawCrosshair(thiz);

	CCamera::m_f3rdPersonCHairMultX = save1;
	CCamera::m_f3rdPersonCHairMultY = save2;
}

CVector& (*FindPlayerSpeed)(int a1);
CVector& FindPlayerSpeed_hook(int a1)
{
	uintptr_t dwRetAddr = 0;
	__asm__ volatile ("mov %0, lr":"=r" (dwRetAddr));
	dwRetAddr -= g_libGTASA;

	if(dwRetAddr == 0x43E1F6 + 1)
	{
		if(pNetGame)
		{
			CPlayerPed *pPlayerPed = pGame->FindPlayerPed();
			if(pPlayerPed &&
			   pPlayerPed->IsInVehicle() &&
			   pPlayerPed->IsAPassenger())
			{
				CVector vec = CVector(-1.0f);
				return vec;
			}
		}
	}

	return FindPlayerSpeed(a1);
}

int (*RwFrameAddChild)(int a1, int a2);
int RwFrameAddChild_hook(int a1, int a2)
{
	if(a1 == 0 || a2 == 0) return 0;
	return RwFrameAddChild(a1, a2);
}

int iLastTouchedWidgetId = -1;

int iLastReleasedWidgetId = -1;

int (*CTouchInterface__IsReleased)(int iWidgetId, int iUnk, int iEnableWidget);
int CTouchInterface__IsReleased_hook(int iWidgetId, int iUnk, int iEnableWidget)
{
	uintptr_t dwRetAddr = 0;
	__asm__ volatile ("mov %0, lr" : "=r" (dwRetAddr));
	dwRetAddr -= g_libGTASA;

	int iReleased = CTouchInterface__IsReleased(iWidgetId, iUnk, iEnableWidget);
	if(iReleased && iEnableWidget)
	{
		iLastReleasedWidgetId = iWidgetId;
	}

	return iReleased;
}

int (*CTextureDatabaseRuntime__GetEntry)(uintptr_t thiz, const char* a2, bool* a3);
int CTextureDatabaseRuntime__GetEntry_hook(uintptr_t thiz, const char* a2, bool* a3)
{
	if (!thiz)
	{
		return -1;
	}
	return CTextureDatabaseRuntime__GetEntry(thiz, a2, a3);
}

uintptr_t (*CTxdStore__TxdStoreFindCB)(const char *a1);
uintptr_t CTxdStore__TxdStoreFindCB_hook(const char *a1)
{
	static char* texdbs[] = { "samp", "gta_int", "gta3" };
	for(auto &texdb : texdbs)
	{
		// TextureDatabaseRuntime::GetDatabase
		uintptr_t db_handle = ((uintptr_t (*)(const char *))(g_libGTASA+0x1EAC8C+1))(texdb);

		// TextureDatabaseRuntime::registered
		uint32_t unk_61B8D4 = *(uint32_t*)(g_libGTASA+0x6BD174+4);
		if(unk_61B8D4)
		{
			// TextureDatabaseRuntime::registered
			uintptr_t dword_61B8D8 = *(uintptr_t*)(g_libGTASA+0x6BD174+8);

			int index = 0;
			while(*(uint32_t*)(dword_61B8D8 + 4 * index) != db_handle)
			{
				if(++index >= unk_61B8D4)
					goto GetTheTexture;
			}

			continue;
		}

		GetTheTexture:
		// TextureDatabaseRuntime::Register
		((void (*)(int))(g_libGTASA+0x1E9BC8+1))(db_handle);

		// TextureDatabaseRuntime::GetTexture
		uintptr_t tex = ((uintptr_t (*)(const char *))(g_libGTASA+0x1E9C64+1))(a1);

		// TextureDatabaseRuntime::Unregister
		((void (*)(int))(g_libGTASA+0x1E9C80+1))(db_handle);

		if(tex) return tex;
	}

	// RwTexDictionaryGetCurrent
	int current = ((int (*)(void))(g_libGTASA+0x1DBA64+1))();
	if(current)
	{
		while(true)
		{
			// RwTexDictionaryFindNamedTexture
			uintptr_t tex = ((int (*)(int, const char *))(g_libGTASA+0x1DB9B0+1))(current, a1);
			if(tex) return tex;

			// CTxdStore::GetTxdParent
			current = ((int (*)(int))(g_libGTASA+0x5D428C+1))(current);
			if(!current) return 0;
		}
	}

	return 0;
}

int (*CCustomRoadsignMgr_RenderRoadsignAtomic)(int a1, int a2);
int CCustomRoadsignMgr_RenderRoadsignAtomic_hook(int a1, int a2)
{
	if ( a1 )
		return CCustomRoadsignMgr_RenderRoadsignAtomic(a1, a2);
}

int (*_RwTextureDestroy)(int a1);
int _RwTextureDestroy_hook(int a1)
{
	int result; // r0

	if ( (unsigned int)(a1 + 1) >= 2 )
		result = _RwTextureDestroy(a1);
	else
		result = 0;
	return result;
}

int (*CPed_UpdatePosition)(CPedGTA* a1);
int CPed_UpdatePosition_hook(CPedGTA* a1)
{
    if (!a1 || !CPed_UpdatePosition)
        return 0;

    // This is an SA-MP crash workaround: only the network local player is
    // allowed through the original CPed update. In offline single-player it
    // also freezes every ambient pedestrian (and can block local ped updates
    // when GTA's player pointer differs from the SA-MP pool pointer).
    if (g_bOfflineMode) {
        static bool loggedOfflineBypass = false;
        if (!loggedOfflineBypass) {
            FLog("Offline: bypassing SA-MP player-only CPed::UpdatePosition filter");
            loggedOfflineBypass = true;
        }
        return CPed_UpdatePosition(a1);
    }

    return (GamePool_FindPlayerPed() == a1)
        ? CPed_UpdatePosition(a1)
        : 0;
}

void (*CCamera__Process)(uintptr_t thiz);
void CCamera__Process_hook(uintptr_t thiz)
{

	//if(pGame->GetCamera())
		//pGame->GetCamera()->Update();

	CCamera__Process(thiz);
}

extern CJavaWrapper* pJavaWrapper;
void (*MainMenuScreen__OnExit)();
void MainMenuScreen__OnExit_hook()
{
	pGame->bIsGameExiting = true;

	if (pNetGame && pNetGame->GetRakClient()) pNetGame->GetRakClient()->Disconnect(0);

	pJavaWrapper->exitGame();
}

void (*rqVertexBufferSelect)(unsigned int **result);
void rqVertexBufferSelect_hook(unsigned int **result)
{
	uint32_t buffer = *(uint32_t *)*result;
	*result += 4;
	if ( buffer )
	{
		glBindBuffer(34962, *(uint32_t *)(buffer + 8));
		*(uint32_t*)(g_libGTASA + 0x6B8AF0) = 0;
	}
	else
	{
		glBindBuffer(34962, 0);
	}
}

uintptr_t* (*rpMaterialListDeinitialize)(RpMaterialList* matList);
uintptr_t* rpMaterialListDeinitialize_hook(RpMaterialList* matList)
{
	if(!matList || !matList->materials)
		return nullptr;

	return rpMaterialListDeinitialize(matList);
}

void (*rqVertexBufferDelete)(unsigned int **result);
void rqVertexBufferDelete_hook(unsigned int **result)
{
	uint32_t* buffer = *(uint32_t **)*result;
	*result += 4;
	glDeleteBuffers(1, reinterpret_cast<const GLuint *>(buffer + 2));
	buffer[2] = 0;
	if ( buffer )
		(*(void (**)(uint32_t *))(*buffer + 4))(buffer);
}

void rotate_ped_if_local(unsigned int *a1, unsigned int *a2)
{
	if ( GamePool_FindPlayerPed() == (CPedGTA*)a2 )
		*(uint32_t *)(a2 + 0x560) = *a1;
}

void (*player_control_zelda)(unsigned int *a2, unsigned int *a3);
void player_control_zelda_hook(unsigned int *a2, unsigned int *a3)
{
	rotate_ped_if_local(a2, a3);
}

// 006778B0
int (*rxOpenGLDefaultAllInOneRenderCB)(RwResEntry* resEntry, uintptr_t object, uint8_t type, uint32_t flags);
int rxOpenGLDefaultAllInOneRenderCB_hook(RwResEntry* resEntry, uintptr_t object, uint8_t type, uint32_t flags)
{
    if (!resEntry)
        return 0;

    // In single-player mode RenderWare may legitimately submit entries with
    // zero instance flags. The SA-MP guard below used to discard them, which
    // can leave the entire world invisible while the game loop still runs.
    // Keep the defensive SA-MP behavior online, but let GTA's original
    // renderer decide what to do with valid offline entries.
    if (!flags && !g_bOfflineMode)
        return 0;

    if (!flags && g_bOfflineMode) {
        static bool s_loggedOfflineZeroFlags = false;
        if (!s_loggedOfflineZeroFlags) {
            FLog("Offline: forwarding zero-flag RenderWare entries to GTA renderer");
            s_loggedOfflineZeroFlags = true;
        }
    }

    return rxOpenGLDefaultAllInOneRenderCB(resEntry, object, type, flags);
}

// 00677CB4
int (*CCustomBuildingDNPipeline__CustomPipeRenderCB)(RwResEntry* resEntry, uintptr_t object, uint8_t type, uint32_t flags);
int CCustomBuildingDNPipeline__CustomPipeRenderCB_hook(RwResEntry* resEntry, uintptr_t object, uint8_t type, uint32_t flags)
{
    if (!resEntry)
        return 0;

    // Match the stock RenderWare callback policy in offline single-player.
    // Do not let an SA-MP-specific zero-flags guard suppress world geometry.
    if (!flags && !g_bOfflineMode)
        return 0;

    if (!flags && g_bOfflineMode) {
        static bool s_loggedOfflineBuildingZeroFlags = false;
        if (!s_loggedOfflineBuildingZeroFlags) {
            FLog("Offline: forwarding zero-flag custom-building entries");
            s_loggedOfflineBuildingZeroFlags = true;
        }
    }

    return CCustomBuildingDNPipeline__CustomPipeRenderCB(resEntry, object, type, flags);
}

int (*EmuShader_Select)(uintptr_t *result);
int EmuShader_Select_hook(uintptr_t *result)
{
	int result1;
	if ( *result >= 0x1000 )
		return EmuShader_Select(result);
	return 0;
}

float float_4DD9E8;
float ms_fTimeStep;
float fMagic = 50.0f / 30.0f;
void (*CTaskSimpleUseGun__SetMoveAnim)(uintptr_t *thiz, uintptr_t *a2);
void CTaskSimpleUseGun__SetMoveAnim_hook(uintptr_t *thiz, uintptr_t *a2)
{
	ms_fTimeStep = *(float*)(g_libGTASA + 0x96B500);
	float_4DD9E8 = *(float*)(g_libGTASA + 0x4DD9E8);
	float_4DD9E8 = (fMagic) * (0.1f / ms_fTimeStep);
	CTaskSimpleUseGun__SetMoveAnim(thiz, a2);
}

int (*CAnimManager_UncompressAnimation)(int result);
int CAnimManager_UncompressAnimation_hook(int result)
{
	if ( result )
		return CAnimManager_UncompressAnimation(result);
	return 0;
}

void readVehiclesAudioSettings();

void (*CVehicleModelInfo__SetupCommonData)();

void CVehicleModelInfo__SetupCommonData_hook() {
	CVehicleModelInfo__SetupCommonData();
	readVehiclesAudioSettings();
}

extern VehicleAudioPropertiesStruct VehicleAudioProperties[20000];
static uintptr_t addr_veh_audio = (uintptr_t) &VehicleAudioProperties[0];

void (*CAEVehicleAudioEntity__GetVehicleAudioSettings)(uintptr_t thiz, int16_t a2, int a3);

void CAEVehicleAudioEntity__GetVehicleAudioSettings_hook(uintptr_t dest, int16_t a2, int ID) {
	memcpy((void *) dest, &VehicleAudioProperties[(ID - 400)], sizeof(VehicleAudioPropertiesStruct));
}

void (*CRadar_ClearBlip)(uint32_t a2);
void CRadar_ClearBlip_hook(uint32_t a2)
{
	uintptr_t dwRetAddr = 0;
	GET_LR(dwRetAddr);

	//LOGI("[CRadar::ClearBlip]: %d called from 0x%X", (uint16_t)a2, dwRetAddr);

	if ( (uint16_t)a2 > 249 )
	{
		LOGI("[CRadar::ClearBlip]: Invalid blip ID (%d) called from 0x%X", (uint16_t)a2, dwRetAddr);
	}
	else
	{
		CRadar_ClearBlip(a2);
	}
}

/* =============================================================================== */

void InstallHuaweiCrashFixHooks()
{
	CHook::InstallPLT(g_libGTASA + 0x677498, (uintptr_t)rqVertexBufferSelect_hook, (uintptr_t*)&rqVertexBufferSelect);
	CHook::InstallPLT(g_libGTASA + 0x679B14, (uintptr_t)rqVertexBufferDelete_hook, (uintptr_t*)&rqVertexBufferDelete);
	//CHook::InstallPLT(g_libGTASA + 0x677B6C, (uintptr_t)rqSetAlphaTest_hook, (uintptr_t*)&rqSetAlphaTest);
}

void InstallCrashFixHooks()
{
	// some crashfixes
	CHook::InstallPLT(g_libGTASA + 0x66F5AC, (uintptr_t)CCustomRoadsignMgr_RenderRoadsignAtomic_hook, (uintptr_t*)&CCustomRoadsignMgr_RenderRoadsignAtomic);
	CHook::InstallPLT(g_libGTASA + 0x67332C, (uintptr_t)_RwTextureDestroy_hook, (uintptr_t*)&_RwTextureDestroy);
	CHook::InstallPLT(g_libGTASA + 0x671458, (uintptr_t)CPed_UpdatePosition_hook, (uintptr_t*)&CPed_UpdatePosition);
	CHook::InstallPLT(g_libGTASA + 0x675490, (uintptr_t)RwFrameAddChild_hook, (uintptr_t*)&RwFrameAddChild);
	CHook::InstallPLT(g_libGTASA + 0x672D14, (uintptr_t)CTextureDatabaseRuntime__GetEntry_hook, (uintptr_t*)&CTextureDatabaseRuntime__GetEntry);
	//CHook::InstallPLT(g_libGTASA + 0x66FBD0, (uintptr_t)RpClumpForAllAtomics_hook, (uintptr_t*)&RpClumpForAllAtomics);
	CHook::InstallPLT(g_libGTASA + 0x6730F0, (uintptr_t)rpMaterialListDeinitialize_hook, (uintptr_t*)&rpMaterialListDeinitialize);
	//CHook::InstallPLT(g_libGTASA + 0x6778B0, (uintptr_t)rxOpenGLDefaultAllInOneRenderCB_hook, (uintptr_t*)&rxOpenGLDefaultAllInOneRenderCB);
	//CHook::InstallPLT(g_libGTASA + 0x677CB4, (uintptr_t)CCustomBuildingDNPipeline__CustomPipeRenderCB_hook, (uintptr_t*)&CCustomBuildingDNPipeline__CustomPipeRenderCB);
	//CHook::InstallPLT(g_libGTASA + 0x66F9E8, (uintptr_t)EmuShader_Select_hook, (uintptr_t*)&EmuShader_Select);
	CHook::InstallPLT(g_libGTASA + 0x6750D4, (uintptr_t)CAnimManager_UncompressAnimation_hook, (uintptr_t*)&CAnimManager_UncompressAnimation);
	//CHook::InstallPLT(g_libGTASA + 0x670E1C, (uintptr_t)CStreaming__MakeSpaceFor_hook, (uintptr_t*)&CStreaming__MakeSpaceFor);
}

void InstallWeaponFireHooks()
{
	//CHook::InstallPLT(g_libGTASA + 0x6716D0, (uintptr_t)CWeapon_FireInstantHit_hook, (uintptr_t*)&CWeapon_FireInstantHit);
	//CHook::InstallPLT(g_libGTASA + 0x671F10, (uintptr_t)CWorld_ProcessLineOfSight_hook, (uintptr_t*)&CWorld_ProcessLineOfSight);
	//CHook::InstallPLT(g_libGTASA + 0x670A10, (uintptr_t)CWeapon_FireSniper_hook, (uintptr_t*)&CWeapon_FireSniper);
	//CHook::InstallPLT(g_libGTASA + 0x66EAC4, (uintptr_t)CBulletInfo_AddBullet_hook, (uintptr_t*)&CBulletInfo_AddBullet);
}

void InstallSAMPHooks()
{
	//CHook::InstallPLT(g_libGTASA + 0x677EA0, (uintptr_t)MainMenuScreen__OnExit_hook, (uintptr_t*)&MainMenuScreen__OnExit);
	// samp main loop
	//CHook::InstallPLT(g_libGTASA + 0x67589C, (uintptr_t)Render2dStuff_hook, (uintptr_t*)&Render2dStuff);
	// imgui
	//CHook::InstallPLT(g_libGTASA + 0x6710C4, (uintptr_t)Idle_hook, (uintptr_t*)&Idle);
	//CHook::InstallPLT(g_libGTASA + 0x675DE4, (uintptr_t)AND_TouchEvent_hook, (uintptr_t*)&AND_TouchEvent);
	// splashscreen
	//ARMHook::installHook(g_libGTASA + 0x43AF28, (uintptr_t)DisplayScreen_hook, (uintptr_t*)&DisplayScreen);
	// gangzones
	//CHook::InstallPLT(g_libGTASA + 0x67196C, (uintptr_t)CRadar_DrawRadarGangOverlay_hook, (uintptr_t*)&CRadar_DrawRadarGangOverlay);
	// radar
	//CHook::InstallPLT(g_libGTASA+0x675914, (uintptr_t)CRadar__SetCoordBlip_hook, (uintptr_t*)&CRadar__SetCoordBlip);
	// removebuilding
	//CHook::InstallPLT(g_libGTASA + 0x675E6C, (uintptr_t)CFileLoader__LoadObjectInstance_hook, (uintptr_t*)&CFileLoader__LoadObjectInstance);
	// obj material
	//ARMHook::installHook(g_libGTASA + 0x454EF0, (uintptr_t)CObject_Render_hook, (uintptr_t*)& CObject_Render);
	// textdraw models
	//CHook::InstallPLT(g_libGTASA + 0x66FE58, (uintptr_t)CGame_Process_hook, (uintptr_t*)& CGame_Process);
	// enter vehicle as driver
	//ARMHook::codeInject(g_libGTASA + 0x40AC28, (uintptr_t)TaskEnterVehicle_hook, 0);
    //CHook::InstallPLT(g_libGTASA+0x6733F0, (uintptr_t)TaskEnterVehicle_hook, (uintptr_t*)&TaskEnterVehicle);
	// radar color
	//CHook::InstallPLT(g_libGTASA + 0x673950, (uintptr_t)CHudColours__GetIntColour_hook, (uintptr_t*)& CHudColours__GetIntColour);
	// exit vehicle
	CHook::InstallPLT(g_libGTASA + 0x671984, (uintptr_t)CTaskComplexLeaveCar_hook, (uintptr_t*)& CTaskComplexLeaveCar);
    CHook::InstallPLT(g_libGTASA + 0x675320, (uintptr_t)CTaskComplexLeaveCar_hook, (uintptr_t*)& CTaskComplexLeaveCar);
    // attach obj to ped
	//CHook::InstallPLT(g_libGTASA + 0x675C68, (uintptr_t)CWorld_ProcessPedsAfterPreRender_Hook, (uintptr_t*)&CWorld_ProcessPedsAfterPreRender);
	// game pause
	//CHook::InstallPLT(g_libGTASA + 0x672644, (uintptr_t)CTimer_StartUserPause_hook, (uintptr_t*)&CTimer_StartUserPause);
	//CHook::InstallPLT(g_libGTASA + 0x67056C, (uintptr_t)CTimer_EndUserPause_hook, (uintptr_t*)&CTimer_EndUserPause);
	// aim
	// Crosshair Fix
	//ms_fAspectRatio = (float*)(g_libGTASA+(VER_x32 ? 0xA26A90:0xCC7F00));
	//CHook::InstallPLT(g_libGTASA + 0x672880, (uintptr_t)DrawCrosshair_hook, (uintptr_t*)&DrawCrosshair);

	// fix radar in passenger
	CHook::InstallPLT(g_libGTASA+0x671BBC, (uintptr_t)FindPlayerSpeed_hook, (uintptr_t*)&FindPlayerSpeed);

	// fix texture loading
	CHook::InstallPLT(g_libGTASA + 0x676034, (uintptr_t)CTxdStore__TxdStoreFindCB_hook, (uintptr_t*)&CTxdStore__TxdStoreFindCB);

	// interpolate camera fix
	CHook::InstallPLT(g_libGTASA + 0x6717BC, (uintptr_t)CCamera__Process_hook, (uintptr_t*)&CCamera__Process);

	// for surfing
	//CHook::InstallPLT(g_libGTASA + 0x66EAE8, (uintptr_t)CWorld_ProcessAttachedEntities_Hook, (uintptr_t*)&CWorld_ProcessAttachedEntities);

	//CHook::InstallPLT(g_libGTASA + 0x67193C, (uintptr_t)player_control_zelda_hook, (uintptr_t*)&player_control_zelda);

	//ARMHook::installHook(g_libGTASA + 0x4DD5E8, (uintptr_t)CTaskSimpleUseGun__SetMoveAnim_hook, (uintptr_t*)&CTaskSimpleUseGun__SetMoveAnim);

    // hueta ne rabotaet no pust budet (tipo ne kak v 1.08)
	CHook::InstallPLT(g_libGTASA + 0x674280, (uintptr_t) CVehicleModelInfo__SetupCommonData_hook, (uintptr_t*)&CVehicleModelInfo__SetupCommonData);
	CHook::InstallPLT(g_libGTASA + 0x06D008, (uintptr_t) CAEVehicleAudioEntity__GetVehicleAudioSettings_hook, (uintptr_t*)&CAEVehicleAudioEntity__GetVehicleAudioSettings);

	CHook::InstallPLT(g_libGTASA + 0x66FF0C, (uintptr_t)CRadar_ClearBlip_hook, (uintptr_t*)&CRadar_ClearBlip);

	// skills
	CHook::InstallPLT(g_libGTASA + 0x6749D0, (uintptr_t)CPed__GetWeaponSkill_hook, (uintptr_t*)&CPed__GetWeaponSkill);

    //InstallHuaweiCrashFixHooks();
	InstallCrashFixHooks();
	InstallWeaponFireHooks();
	HookCPad();
}

void ReadSettingFile();
void ApplyFPSPatch(uint8_t fps);
void (*NvUtilInit)();
void NvUtilInit_hook()
{
    FLog("NvUtilInit");

    NvUtilInit();

    g_pszStorage = (char*)(g_libGTASA + (VER_x32 ? 0x6D687C : 0x8B46A8)); // StorageRootBuffer

    ReadSettingFile();

    ApplyFPSPatch(120);
}

struct stFile
{
    int isFileExist;
    FILE *f;
};

char lastFile[123];

stFile* NvFOpen(const char* r0, const char* r1, int r2, int r3)
{
    strcpy(lastFile, r1);

    static char path[255]{};
    memset(path, 0, sizeof(path));

    sprintf(path, "%s%s", g_pszStorage, r1);

    // SA-MP replaces GTA's script and data files for multiplayer.
    // Offline mode must read the original GTA:SA files instead.
    if (!g_bOfflineMode)
    {
    // ----------------------------
    if(!strncmp(r1+12, "mainV1.scm", 10))
    {
        sprintf(path, "%sSAMP/main.scm", g_pszStorage);
        FLog("Loading %s", path);
    }
    // ----------------------------
    if(!strncmp(r1+12, "SCRIPTV1.IMG", 12))
    {
        sprintf(path, "%sSAMP/script.img", g_pszStorage);
        FLog("Loading script.img..");
    }
    // ----------------------------
    if(!strncmp(r1, "DATA/PEDS.IDE", 13))
    {
        sprintf(path, "%sSAMP/peds.ide", g_pszStorage);
        FLog("Loading peds.ide..");
    }
    // ----------------------------
    if(!strncmp(r1, "DATA/VEHICLES.IDE", 17))
    {
        sprintf(path, "%sSAMP/vehicles.ide", g_pszStorage);
        FLog("Loading vehicles.ide..");
    }

    if (!strncmp(r1, "DATA/GTA.DAT", 12))
    {
        sprintf(path, "%sSAMP/gta.dat", g_pszStorage);
        FLog("Loading gta.dat..");
    }

    if (!strncmp(r1, "DATA/HANDLING.CFG", 17))
    {
        sprintf(path, "%sSAMP/handling_custom.cfg", g_pszStorage);   // MM2_V2: launcherden secilen fayl
        { FILE* hcf = fopen(path, "rb"); if (hcf) fclose(hcf); else sprintf(path, "%sSAMP/handling.cfg", g_pszStorage); }
        FLog("Loading handling.cfg..");
    }

    if (!strncmp(r1, "DATA/WEAPON.DAT", 15))
    {
        sprintf(path, "%sSAMP/weapon.dat", g_pszStorage);
        FLog("Loading weapon.dat..");
    }

    if (!strncmp(r1, "DATA/FONTS.DAT", 15))
    {
        sprintf(path, "%sdata/fonts.dat", g_pszStorage);
        FLog("Loading weapon.dat..");
    }

    if (!strncmp(r1, "DATA/PEDSTATS.DAT", 15))
    {
        sprintf(path, "%sdata/pedstats.dat", g_pszStorage);
        FLog("Loading weapon.dat..");
    }

    if (!strncmp(r1, "DATA/TIMECYC.DAT", 15))
    {
        sprintf(path, "%sdata/timecyc.dat", g_pszStorage);
        FLog("Loading weapon.dat..");
    }

    if (!strncmp(r1, "DATA/POPCYCLE.DAT", 15))
    {
        sprintf(path, "%sdata/popcycle.dat", g_pszStorage);
        FLog("Loading weapon.dat..");
    }
    }
    else if (strstr(r1, "mainV1.scm") || strstr(r1, "SCRIPTV1.IMG"))
    {
        FLog("Offline: using original GTA data file %s", r1);
    }


#if VER_x32
    auto *st = (stFile*)malloc(8);
#else
    auto *st = (stFile*)malloc(0x10);
#endif
    st->isFileExist = false;

    FILE *f  = fopen(path, "rb");

    if(f)
    {
        st->isFileExist = true;
        st->f = f;
        return st;
    }
    else
    {
        FLog("NVFOpen hook | Error: file not found (%s)", path);
        free(st);
        return nullptr;
    }
}


/*
 * Offline GTA must not restore the SA-MP storage collision cache.
 * CColAccel::cacheLoadCol() trusts every cached model ID and dereferences
 * CModelInfo without a null check. A cache from another game-data set can
 * therefore crash during CGame::Initialise / LoadLevel.
 *
 * Returning false makes the engine skip cached collision restoration and
 * continue through its regular COL/level loading path. Online behavior is
 * unchanged.
 */
static bool (*CColAccel_isCacheLoading_orig)() = nullptr;

static bool CColAccel_isCacheLoading_hook()
{
    if (g_bOfflineMode)
        return false;

    return CColAccel_isCacheLoading_orig
        ? CColAccel_isCacheLoading_orig()
        : false;
}

static bool g_bOfflinePrologSkipPending = false;
static bool g_bOfflinePrologSkipped = false;

static bool* g_pOfflineCutsceneWasSkipped = nullptr;
static bool* g_pOfflineCutsceneProcessing = nullptr;
static bool* g_pOfflineCutsceneRunning = nullptr;
static uint32_t* g_pOfflineCutsceneLoadStatus = nullptr;

static void CCutsceneMgr_ResolveOfflineState()
{
    if (!g_pOfflineCutsceneWasSkipped)
        g_pOfflineCutsceneWasSkipped = (bool*)dlsym(
            CHook::lib, "_ZN12CCutsceneMgr21ms_wasCutsceneSkippedE");

    if (!g_pOfflineCutsceneProcessing)
        g_pOfflineCutsceneProcessing = (bool*)dlsym(
            CHook::lib, "_ZN12CCutsceneMgr21ms_cutsceneProcessingE");

    if (!g_pOfflineCutsceneRunning)
        g_pOfflineCutsceneRunning = (bool*)dlsym(
            CHook::lib, "_ZN12CCutsceneMgr10ms_runningE");

    if (!g_pOfflineCutsceneLoadStatus)
        g_pOfflineCutsceneLoadStatus = (uint32_t*)dlsym(
            CHook::lib, "_ZN12CCutsceneMgr21ms_cutsceneLoadStatusE");
}

static void CCutsceneMgr_SetOfflineState(bool wasSkipped, bool processing, bool running)
{
    CCutsceneMgr_ResolveOfflineState();

    if (g_pOfflineCutsceneWasSkipped)
        *g_pOfflineCutsceneWasSkipped = wasSkipped;

    if (g_pOfflineCutsceneProcessing)
        *g_pOfflineCutsceneProcessing = processing;

    if (g_pOfflineCutsceneRunning)
        *g_pOfflineCutsceneRunning = running;
}

static void (*CCutsceneMgr_LoadCutsceneData_orig)(const char*) = nullptr;
static void (*CCutsceneMgr_StartCutscene_orig)() = nullptr;
static void (*CCutsceneMgr_Initialise_orig)() = nullptr;
static bool (*CCutsceneMgr_HasCutsceneFinished_orig)() = nullptr;
static void (*CCutsceneMgr_DeleteCutsceneData_orig)() = nullptr;
static void (*CCutsceneMgr_FinishCutscene_orig)() = nullptr;

static void CCutsceneMgr_Initialise_hook()
{
    // The upstream SA-MP client disables this for multiplayer. Offline mode
    // must run GTA's real initializer so cutscene/script state is valid.
    if (g_bOfflineMode && CCutsceneMgr_Initialise_orig)
    {
        CCutsceneMgr_Initialise_orig();
        g_bOfflinePrologSkipPending = false;
        g_bOfflinePrologSkipped = false;
        CCutsceneMgr_SetOfflineState(false, false, false);
        FLog("Offline: native cutscene manager initialized");
    }
}

static void CCutsceneMgr_LoadCutsceneData_hook(const char* name)
{
    // Preserve the upstream no-op online. In offline mode, bypass only the
    // broken PROLOG1 data load; the SCM cutscene-skipped branch is preserved.
    if (!g_bOfflineMode)
        return;

    if (name && strcmp(name, "PROLOG1") == 0)
    {
        CCutsceneMgr_ResolveOfflineState();
        if (g_pOfflineCutsceneLoadStatus)
        {
            *g_pOfflineCutsceneLoadStatus = 2;
            FLog("Offline: PROLOG1 cutscene load status set to READY");
        }
        else
        {
            FLog("Offline ERROR: cutscene load status symbol unavailable");
        }
        g_bOfflinePrologSkipPending = true;
        g_bOfflinePrologSkipped = false;
        CCutsceneMgr_SetOfflineState(false, false, false);
        FLog("Offline: PROLOG1 native data load bypassed; waiting for SCM start opcode");
        return;
    }

    // Loading another cutscene ends the one-shot PROLOG1 bypass. The original
    // loader resets GTA's was-skipped flag for the new cutscene.
    g_bOfflinePrologSkipPending = false;
    g_bOfflinePrologSkipped = false;

    if (CCutsceneMgr_LoadCutsceneData_orig)
        CCutsceneMgr_LoadCutsceneData_orig(name);
}

static void CCutsceneMgr_StartCutscene_hook()
{
    // Do not enter native cutscene setup without PROLOG1's data. Mark it as
    // skipped exactly where the SCM issues START_CUTSCENE.
    if (g_bOfflineMode && g_bOfflinePrologSkipPending)
    {
        CCutsceneMgr_SetOfflineState(true, false, false);
        g_bOfflinePrologSkipPending = false;
        g_bOfflinePrologSkipped = true;
        FLog("Offline: PROLOG1 start bypassed; GTA wasCutsceneSkipped state set");
        return;
    }

    if (CCutsceneMgr_StartCutscene_orig)
        CCutsceneMgr_StartCutscene_orig();
}

static bool CCutsceneMgr_HasCutsceneFinished_hook()
{
    // The skipped cutscene has no native playback timer. Tell the SCM its
    // CUTSCENE_REACHED_END condition is already satisfied.
    if (g_bOfflineMode && g_bOfflinePrologSkipped)
        return true;

    return CCutsceneMgr_HasCutsceneFinished_orig
        ? CCutsceneMgr_HasCutsceneFinished_orig()
        : false;
}

static void CCutsceneMgr_DeleteCutsceneData_hook()
{
    // No data was allocated for the bypassed PROLOG1, so its native teardown
    // must not walk cutscene objects that were never created.
    if (g_bOfflineMode && g_bOfflinePrologSkipped)
    {
        CCutsceneMgr_SetOfflineState(true, false, false);
        FLog("Offline: skipped native PROLOG1 teardown (no cutscene data allocated)");
        return;
    }

    if (CCutsceneMgr_DeleteCutsceneData_orig)
        CCutsceneMgr_DeleteCutsceneData_orig();
}

static void CCutsceneMgr_FinishCutscene_hook()
{
    // The native finish path reads the camera spline loaded by PROLOG1.
    // Since this offline path intentionally did not load that data, avoid
    // invoking camera-finish code against an uninitialized cutscene camera.
    if (g_bOfflineMode && g_bOfflinePrologSkipped)
    {
        CCutsceneMgr_SetOfflineState(true, false, false);
        FLog("Offline: skipped native PROLOG1 camera finish (no camera path loaded)");
        return;
    }

    if (CCutsceneMgr_FinishCutscene_orig)
        CCutsceneMgr_FinishCutscene_orig();
}

bool g_bPlaySAMP = false;

void MainMenu_OnStartSAMP()
{
    if(g_bPlaySAMP) return;

    // Initialize the client-side hook/runtime layer in both modes.
    // CGame::StartGame now skips SA-MP gameplay patches when offline, so the
    // original GTA SCM can run without multiplayer gameplay modifications.
    pGame->StartGame();

    // StartGameScreen::OnNewGameCheck()
    (( void (*)())(g_libGTASA + (VER_x32 ? 0x002A7270 + 1 : 0x365EA0)))();

    g_bPlaySAMP = true;
}

unsigned int (*MainMenuScreen__Update)(uintptr_t thiz, float a2);
unsigned int MainMenuScreen__Update_hook(uintptr_t thiz, float a2)
{
    unsigned int ret = MainMenuScreen__Update(thiz, a2);
    MainMenu_OnStartSAMP();
    return ret;
}

void (*StartGameScreen__OnNewGameCheck)();
void StartGameScreen__OnNewGameCheck_hook()
{
    // Online mode owns the start flow; offline mode must let GTA's
    // original single-player new-game sequence run.
    if(g_bPlaySAMP && !g_bOfflineMode)
        return;

    StartGameScreen__OnNewGameCheck();
}

void (*CTaskSimpleUseGun__RemoveStanceAnims)(uintptr* thiz, void* ped, float a3);
void CTaskSimpleUseGun__RemoveStanceAnims_hook(uintptr* thiz, void* ped, float a3)
{
    if(!thiz)
        return;

    uintptr* m_pAnim = (uintptr*)(thiz + 0x2c);
    if(m_pAnim) {
        if (!((uintptr *)(m_pAnim + 0x14)))
            return;
    }
    CTaskSimpleUseGun__RemoveStanceAnims(thiz, ped, a3);
}

int (*CCollision__ProcessVerticalLine)(float *a1, float *a2, int a3, int a4, int *a5, int a6, int a7, int a8);
int CCollision__ProcessVerticalLine_hook(float *a1, float *a2, int a3, int a4, int *a5, int a6, int a7, int a8)
{
    int result; // r0

    if (a3)
        result = CCollision__ProcessVerticalLine(a1, a2, a3, a4, a5, a6, a7, a8);
    else
        result = 0;
    return result;
}

int(*CUpsideDownCarCheck__IsCarUpsideDown)(int, int);
int CUpsideDownCarCheck__IsCarUpsideDown_hook(int a1, int a2)
{
    /* Passengers leave the vehicle out of fear if it overturns */

//	if (*(uintptr_t*)(a2 + 20))
//	{
//		return CUpsideDownCarCheck__IsCarUpsideDown(a1, a2);
//	}
    return 0;
}

int (*CTaskSimpleGetUp__ProcessPed)(uintptr_t* thiz, CPedGTA* ped);
int CTaskSimpleGetUp__ProcessPed_hook(uintptr_t* thiz, CPedGTA* ped)
{
    //return false;
    if(!ped)return 0;
    int res = 0;
    try {
        res = CTaskSimpleGetUp__ProcessPed(thiz, ped);
    }
    catch(...) {
        return 0;
    }

    return res;
}

int64 getmip()
{
    return 1;
}

uint64_t* RQCommand_rqSetAlphaTest(uint64_t *result)
{
    *result += 8;
    return result;
}

int64 GetInputType(void)
{
    return 0LL;
}

int(*CAnimBlendNode__FindKeyFrame)(int, float, int, int);
int CAnimBlendNode__FindKeyFrame_hook(int a1, float a2, int a3, int a4)
{
    if (*(uintptr_t*)(a1 + 16))
    {
        return CAnimBlendNode__FindKeyFrame(a1, a2, a3, a4);
    }
    else return 0;
}

RwFrame* CClumpModelInfo_GetFrameFromId_Post(RwFrame* pFrameResult, RpClump* pClump, int id)
{
    if (pFrameResult)
        return pFrameResult;

    uintptr_t calledFrom = 0;
    __asm__ volatile ("mov %0, lr" : "=r" (calledFrom));
    calledFrom -= g_libGTASA;

    if (calledFrom == 0x00515708                // CVehicle::SetWindowOpenFlag
        || calledFrom == 0x00515730             // CVehicle::ClearWindowOpenFlag
        || calledFrom == 0x00338698             // CVehicleModelInfo::GetOriginalCompPosition
        || calledFrom == 0x00338B2C)            // CVehicleModelInfo::CreateInstance
        return nullptr;

    for (uint i = 2; i < 40; i++)
    {
        RwFrame* pNewFrameResult = nullptr;
        uint     uiNewId = id + (i / 2) * ((i & 1) ? -1 : 1);

        pNewFrameResult = ((RwFrame * (*)(RpClump * pClump, int id))(g_libGTASA + (VER_2_1 ? 0x003856D0 : 0x00335CC0) + 1))(pClump, i);

        if (pNewFrameResult)
        {
            return pNewFrameResult;
        }
    }

    return nullptr;
}
RwFrame* (*CClumpModelInfo_GetFrameFromId)(RpClump*, int);
RwFrame* CClumpModelInfo_GetFrameFromId_hook(RpClump* a1, int a2)
{
    return CClumpModelInfo_GetFrameFromId_Post(CClumpModelInfo_GetFrameFromId(a1, a2), a1, a2);
}

void (*FxEmitterBP_c__Render)(uintptr_t* a1, int a2, int a3, float a4, char a5);
void FxEmitterBP_c__Render_hook(uintptr_t* a1, int a2, int a3, float a4, char a5)
{
    if(!a1 || !a2) return;
    uintptr_t* temp = *((uintptr_t**)a1 + 3);
    if (!temp)
    {
        return;
    }
    FxEmitterBP_c__Render(a1, a2, a3, a4, a5);
}

bool (*RwResourcesFreeResEntry)(void* entry);
bool RwResourcesFreeResEntry_hook(void* entry)
{
    bool result;
    if (entry) result = RwResourcesFreeResEntry(entry);
    else result = false;
    return result;
}

static uint32_t dwRLEDecompressSourceSize = 0;

size_t (*OS_FileRead)(OSFile a1, void *buffer, size_t numBytes);
size_t OS_FileRead_hook(OSFile a1, void *buffer, size_t numBytes)
{
    dwRLEDecompressSourceSize = numBytes;

    return OS_FileRead(a1, buffer, numBytes);
}

void (*RLEDecompress)(uint8_t* pDest, size_t uiDestSize, uint8_t const* pSrc, size_t uiSegSize, uint32_t uiEscape);
void RLEDecompress_hook(uint8_t* pDest, size_t uiDestSize, const uint8_t* pSrc, size_t uiSegSize, uint32_t uiEscape) {

    // The hand-written bounds-checked decoder below is not compatible with
    // every RenderWare stream chunk used by the Android game files. In
    // offline mode, bypass it and call GTA's original decoder so map/model/
    // texture archives are decompressed with the engine's own framing rules.
    // Keep the existing online path unchanged.
    if (g_bOfflineMode && RLEDecompress) {
        static bool s_loggedNativeRle = false;
        if (!s_loggedNativeRle) {
            FLog("Offline: using original GTA RLE decompressor");
            s_loggedNativeRle = true;
        }
        RLEDecompress(pDest, uiDestSize, pSrc, uiSegSize, uiEscape);
        return;
    }

    if (!pDest || !pSrc || uiDestSize == 0 || uiSegSize == 0) {
        // Обработка некорректных входных данных или размеров
        // Здесь можно сгенерировать исключение или вернуть код ошибки
        return;
    }

    const uint8_t* pTempSrc = pSrc;
    const uint8_t* const pEndOfDest = pDest + uiDestSize;
    const uint8_t* const pEndOfSrc = pSrc + dwRLEDecompressSourceSize; // Предполагается, что dwRLEDecompressSourceSize определено правильно

    try {
        while (pDest < pEndOfDest && pTempSrc < pEndOfSrc) {
            if (*pTempSrc == uiEscape) {
                if (pTempSrc + 1 >= pEndOfSrc || pTempSrc[1] == 0 || pTempSrc + 2 + uiSegSize > pEndOfSrc) {
                    // Обработка ошибки, неверное значение ucCurSeg или недостаточно данных в исходном буфере
                    throw std::runtime_error("rled error 1");
                }

                uint8_t ucCurSeg = pTempSrc[1];
                while (ucCurSeg--) {
                    if (pDest + uiSegSize > pEndOfDest) {
                        // Обработка ошибки, недостаточно места в целевом буфере
                        throw std::runtime_error("rled error 2");
                    }
                    memcpy(pDest, pTempSrc + 2, uiSegSize);
                    pDest += uiSegSize;
                }
                pTempSrc += 2 + uiSegSize;
            } else {
                if (pDest + uiSegSize > pEndOfDest || pTempSrc + uiSegSize > pEndOfSrc) {
                    // Обработка ошибки, недостаточно данных в исходном буфере или недостаточно места в целевом буфере
                    throw std::runtime_error("rled error 3");
                }
                memcpy(pDest, pTempSrc, uiSegSize);
                pDest += uiSegSize;
                pTempSrc += uiSegSize;
            }
        }

        dwRLEDecompressSourceSize = 0;
    } catch (const std::exception& e) {
        FLog("%s", e.what());
    }
}

void (*CGame_Process)();
void CGame_Process_hook()
{
    if(pGame->bIsGameExiting)return;

    CGame_Process();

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
}

float g_camxFovOffset = 0.0f;   // AZ_CAMX
float (*CDraw__SetFOV)(float thiz, float a2);
float CDraw__SetFOV_hook(float thiz, float a2)
{
    float tmp = (float)((float)((float)(*(float *)&*(float *)(g_libGTASA + (VER_x32 ? 0x00A26A90 : 0xCC7F00)) - 1.3333) * 11.0) / 0.44444) + thiz + g_camxFovOffset;
    { const float cap = (g_camxFovOffset != 0.0f) ? 140.0f : 100.0f; if (tmp > cap) tmp = cap; if (tmp < 20.0f) tmp = 20.0f; }
    *(float *)(g_libGTASA + (VER_x32 ? 0x006B1CB8 : 0x88E6BC)) = tmp;
    return thiz;
}

void(*CStreaming__Init2)();
void CStreaming__Init2_hook()
{
    CStreaming__Init2();
    *(uint32_t*)(g_libGTASA+(VER_x32 ? 0x00685FA0:0x85EBD8)) = 536870912;
}

int(*mpg123_param)(void* mh, int key, long val, int ZERO, double fval);
int mpg123_param_hook(void* mh, int key, long val, int ZERO, double fval)
{
    // 0x2000 = MPG123_SKIP_ID3V2
    // 0x200  = MPG123_FUZZY
    // 0x100  = MPG123_SEEKBUFFER
    // 0x40   = MPG123_GAPLESS
    return mpg123_param(mh, key, val | (0x2000 | 0x200 | 0x100 | 0x40), ZERO, fval);
}

#include "Widgets/TouchInterface.h"
void InjectHooks()
{
    FLog("InjectHooks");
    CHook::Write(g_libGTASA + (VER_x32 ? 0x678954 : 0x84F2D0), &Scene);

#if !VER_x32 // Keep the known ARM64 player-skin workaround.
    CHook::RET("_ZN11CPlayerInfo14LoadPlayerSkinEv");
    // SA-MP disables population startup for multiplayer. Let stock GTA
    // initialise its ambient-ped/traffic system in the offline world.
    if (!g_bOfflineMode)
        CHook::RET("_ZN11CPopulation10InitialiseEv");
#endif
    CCustomCarEnvMapPipeline::InjectHooks();
    CCamera::InjectHooks(); //
    CReferences::InjectHooks(); //
    CModelInfo::injectHooks(); //
    CTimer::InjectHooks(); //
    //cTransmission::InjectHooks(); //
    CAnimBlendAssociation::InjectHooks(); //
    //cHandlingDataMgr::InjectHooks(); //
    CPools::InjectHooks(); //
    CVehicleGTA::InjectHooks(); //
    CMatrixLink::InjectHooks(); //
    CMatrixLinkList::InjectHooks(); //
    CStreaming::InjectHooks();
    CPlaceable::InjectHooks(); //
    CMatrix::InjectHooks(); //
    CCollision::InjectHooks(); //
    //CIdleCam::InjectHooks(); //
    CTouchInterface::InjectHooks(); //
    CWidgetGta::InjectHooks();
    CEntityGTA::InjectHooks(); //
    CPhysical::InjectHooks(); //
    CAnimManager::InjectHooks(); //
    //CCarEnterExit::InjectHooks();
    CPlayerPedGta::InjectHooks(); //
    CTaskManager::InjectHooks(); //
    //CPedIntelligence::InjectHooks(); //
    CWorld::InjectHooks(); //
    CGame::InjectHooks();
    ES2VertexBuffer::InjectHooks();
    CRQ_Commands::InjectHooks();
    CTxdStore::InjectHooks();
    CVisibilityPlugins::InjectHooks();
    //CAdjustableHUD::InjectHooks();

    // new
    //CClouds::InjectHooks();
    //CWeather::InjectHooks();
    //RenderBuffer::InjectHooks();
    CTimeCycle::InjectHooks();
    CCoronas::InjectHooks();
    //CDraw::InjectHooks();
    //CClock::InjectHooks();
    //CBirds::Init();
    CVehicleModelInfo::InjectHooks();
    //CPathFind::InjectHooks();
    CSprite2d::InjectHooks();
    //CFileLoader::InjectHooks();
    //CShadows::InjectHooks();
    CPickups::InjectHooks();
    CRenderer::InjectHooks();
    CStreamingInfo::InjectHooks();
    TextureDatabase::InjectHooks();
    TextureDatabaseEntry::InjectHooks();
    TextureDatabaseRuntime::InjectHooks();
    CCustomBuildingDNPipeline::InjectHooks();
    //CWidgetRadar::InjectHooks();

    //CRealTimeShadowManager::InjectHooks();
    CHook::Write(g_libGTASA+(VER_x32 ? 0xA41140 : 0xCE3EE8), &COcclusion::aOccluders);
    CHook::Write(g_libGTASA+(VER_x32 ? 0xA45790:0xCE8538), &COcclusion::NumOccludersOnMap);
}

void InstallUrezHooks()
{
    CHook::UnFuck(g_libGTASA + (VER_x32 ? 0x1E87A0 : 0x714003 ));
    *(char*)(g_libGTASA + (VER_x32 ? 0x1E87A0 : 0x714003 ) + 12) = 'd';
    *(char*)(g_libGTASA + (VER_x32 ? 0x1E87A0 : 0x714003 ) + 13) = 'x';
    *(char*)(g_libGTASA + (VER_x32 ? 0x1E87A0 : 0x714003 ) + 14) = 't';

    CHook::UnFuck(g_libGTASA + (VER_x32 ? 0x1E8C04 : 0x71406F));
    *(char*)(g_libGTASA + (VER_x32 ? 0x1E8C04 : 0x71406F) + 12) = 'd';
    *(char*)(g_libGTASA + (VER_x32 ? 0x1E8C04 : 0x71406F) + 13) = 'x';
    *(char*)(g_libGTASA + (VER_x32 ? 0x1E8C04 : 0x71406F) + 14) = 't';
}

void InstallSpecialHooks()
{
    InjectHooks();
    CHook::InlineHook("_ZN9CColAccel14isCacheLoadingEv", &CColAccel_isCacheLoading_hook, &CColAccel_isCacheLoading_orig);

    InstallUrezHooks();

    CHook::Redirect("_ZN5CGame20InitialiseRenderWareEv", &CGame::InitialiseRenderWare);
    CHook::InstallPLT(g_libGTASA + (VER_x32 ? 0x6785FC : 0x84EC20), &StartGameScreen__OnNewGameCheck_hook, &StartGameScreen__OnNewGameCheck);

    CHook::InlineHook("_Z10NvUtilInitv", &NvUtilInit_hook, &NvUtilInit);

    CHook::InlineHook("_ZN12CCutsceneMgr16LoadCutsceneDataEPKc", &CCutsceneMgr_LoadCutsceneData_hook, &CCutsceneMgr_LoadCutsceneData_orig);
    CHook::InlineHook("_ZN12CCutsceneMgr10InitialiseEv", &CCutsceneMgr_Initialise_hook, &CCutsceneMgr_Initialise_orig);
    CHook::InlineHook("_ZN12CCutsceneMgr13StartCutsceneEv", &CCutsceneMgr_StartCutscene_hook, &CCutsceneMgr_StartCutscene_orig);
    CHook::InlineHook("_ZN12CCutsceneMgr19HasCutsceneFinishedEv", &CCutsceneMgr_HasCutsceneFinished_hook, &CCutsceneMgr_HasCutsceneFinished_orig);
    CHook::InlineHook("_ZN12CCutsceneMgr18DeleteCutsceneDataEv", &CCutsceneMgr_DeleteCutsceneData_hook, &CCutsceneMgr_DeleteCutsceneData_orig);
    CHook::InlineHook("_ZN12CCutsceneMgr14FinishCutsceneEv", &CCutsceneMgr_FinishCutscene_hook, &CCutsceneMgr_FinishCutscene_orig);

    CHook::Redirect("_Z7NvFOpenPKcS0_bb", &NvFOpen);

    CHook::InlineHook("_ZN14MainMenuScreen6UpdateEf", &MainMenuScreen__Update_hook, &MainMenuScreen__Update);

    CHook::RET("_ZN4CPed31RemoveWeaponWhenEnteringVehicleEi"); // CPed::RemoveWeaponWhenEnteringVehicle

    // The offline crash trace reaches GTA's native RLEDecompress from
    // TextureDatabaseRuntime::LoadFullTexture. Do not interpose this PLT entry
    // in offline mode: let the game's original call resolve directly. The
    // custom decoder and its OS_FileRead size tracking remain online-only.
    if (!g_bOfflineMode)
    {
        CHook::InstallPLT(g_libGTASA + (VER_x32 ? 0x6701D4 : 0x840708), &RLEDecompress_hook, &RLEDecompress);
        CHook::InlineHook("_Z11OS_FileReadPvS_i", &OS_FileRead_hook, &OS_FileRead);
    }
    else
    {
        FLog("Offline: leaving native RLE decompressor and file reads unhooked");
    }

	CHook::InlineHook("_Z32_rxOpenGLDefaultAllInOneRenderCBP10RwResEntryPvhj", &rxOpenGLDefaultAllInOneRenderCB_hook, &rxOpenGLDefaultAllInOneRenderCB);
	CHook::InlineHook("_ZN25CCustomBuildingDNPipeline18CustomPipeRenderCBEP10RwResEntryPvhj", &CCustomBuildingDNPipeline__CustomPipeRenderCB_hook, &CCustomBuildingDNPipeline__CustomPipeRenderCB);
}

#include <EGL/egl.h>
#include <GLES2/gl2.h>   // If using OpenGL ES 2.0 or 3.0

void InstallHooks()
{
    CHook::Redirect("_Z13Render2dStuffv", &Render2dStuff);
    CHook::Redirect("_Z13RenderEffectsv", &RenderEffects);
    CHook::InlineHook("_Z14AND_TouchEventiiii", &AND_TouchEvent_hook, &AND_TouchEvent);

    CHook::Redirect("_ZN11CHudColours12GetIntColourEh", &CHudColours__GetIntColour); // dangerous
    CHook::Redirect("_ZN6CRadar19GetRadarTraceColourEjhh", &CRadar__GetRadarTraceColor); // dangerous
    CHook::InlineHook("_ZN6CRadar12SetCoordBlipE9eBlipType7CVectorj12eBlipDisplayPc", &CRadar__SetCoordBlip_hook, &CRadar__SetCoordBlip);
    CHook::InlineHook("_ZN6CRadar20DrawRadarGangOverlayEb", &CRadar_DrawRadarGangOverlay_hook, &CRadar_DrawRadarGangOverlay);

    CHook::Redirect("_Z10GetTexturePKc", &CUtil::GetTexture);

    CHook::InlineHook("_ZN14MainMenuScreen6OnExitEv", &MainMenuScreen__OnExit_hook, &MainMenuScreen__OnExit);

    CHook::InlineHook("_ZN17CTaskSimpleUseGun17RemoveStanceAnimsEP4CPedf", &CTaskSimpleUseGun__RemoveStanceAnims_hook, &CTaskSimpleUseGun__RemoveStanceAnims);

    // Bullet sync
    CHook::InlineHook("_ZN7CWeapon14FireInstantHitEP7CEntityP7CVectorS3_S1_S3_S3_bb", &CWeapon__FireInstantHit_hook, &CWeapon__FireInstantHit);
    CHook::InlineHook("_ZN7CWeapon10FireSniperEP4CPedP7CEntityP7CVector", &CWeapon__FireSniper_hook, &CWeapon__FireSniper);
    CHook::InlineHook("_ZN6CWorld18ProcessLineOfSightERK7CVectorS2_R9CColPointRP7CEntitybbbbbbbb", &CWorld__ProcessLineOfSight_hook, &CWorld__ProcessLineOfSight);
    CHook::InlineHook("_ZN28CPedDamageResponseCalculator21ComputeDamageResponseEP4CPedR18CPedDamageResponseb", &CPedDamageResponseCalculator__ComputeDamageResponse_hook, &CPedDamageResponseCalculator__ComputeDamageResponse);
    CHook::InlineHook("_ZN7CWeapon18ProcessLineOfSightERK7CVectorS2_R9CColPointRP7CEntity11eWeaponTypeS6_bbbbbbb", &CWeapon__ProcessLineOfSight_hook, &CWeapon__ProcessLineOfSight);
    CHook::InlineHook("_ZN11CBulletInfo9AddBulletEP7CEntity11eWeaponType7CVectorS3_", &CBulletInfo_AddBullet_hook, &CBulletInfo_AddBullet);

    //CHook::InlineHook("_ZN11CFileLoader18LoadObjectInstanceEPKc", &CFileLoader__LoadObjectInstance_hook, &CFileLoader__LoadObjectInstance);

    CHook::InlineHook("_ZN6CRadar9ClearBlipEi", &CRadar_ClearBlip_hook, &CRadar_ClearBlip);

    // These SA-MP gameplay overrides are intentionally disabled in the
    // offline world. GTA's native collision/get-up/vehicle state must run.
    if (!g_bOfflineMode)
    {
        CHook::InlineHook("_ZN10CCollision19ProcessVerticalLineERK8CColLineRK7CMatrixR9CColModelR9CColPointRfbbP15CStoredCollPoly", &CCollision__ProcessVerticalLine_hook, &CCollision__ProcessVerticalLine);
        CHook::InlineHook("_ZN19CUpsideDownCarCheck15IsCarUpsideDownEPK8CVehicle", &CUpsideDownCarCheck__IsCarUpsideDown_hook, &CUpsideDownCarCheck__IsCarUpsideDown);
        CHook::InlineHook("_ZN16CTaskSimpleGetUp10ProcessPedEP4CPed", &CTaskSimpleGetUp__ProcessPed_hook, &CTaskSimpleGetUp__ProcessPed);
        CHook::Redirect("_Z19PlayerIsEnteringCarv", &PlayerIsEnteringCar);

        // The one-mip fallback is a multiplayer compatibility workaround.
        if (*(uint8_t *)(g_libGTASA + (VER_x32 ? 0x6B8B9C:0x896135)))
            CHook::Redirect("_ZNK14TextureListing11GetMipCountEv", &getmip);
    }
    else
    {
        FLog("Offline: native collision, get-up and texture mip handling retained");
    }

    CHook::InlineHook("_ZN7CObject6RenderEv", &CObject_Render_hook, &CObject_Render);

    if (!eglGetProcAddress("glAlphaFuncQCOM")) {
        // If "glAlphaFuncQCOM" is not available, try "glAlphaFunc"

        if (eglGetProcAddress("glAlphaFunc")) {
            // If "glAlphaFunc" is found, store the address in the global library
            *((void**)(g_libGTASA + (VER_x32 ? 0x6BCBF8:0x89A1B0))) = (void*)eglGetProcAddress("glAlphaFunc");
        } else {
            // If neither function is available, hook the fallback symbol
            CHook::Redirect("_Z25RQ_Command_rqSetAlphaTestRPc", &RQCommand_rqSetAlphaTest);
        }
    }

    CHook::Redirect("_ZN4CHID12GetInputTypeEv", &GetInputType);

#if VER_x32
    CHook::InlineHook("_ZN14CAnimBlendNode12FindKeyFrameEf", &CAnimBlendNode__FindKeyFrame_hook, &CAnimBlendNode__FindKeyFrame);
    CHook::InlineHook("_ZN15CClumpModelInfo14GetFrameFromIdEP7RpClumpi", &CClumpModelInfo_GetFrameFromId_hook, &CClumpModelInfo_GetFrameFromId);
#endif

    CHook::InlineHook("_ZN13FxEmitterBP_c6RenderEP8RwCamerajfh", &FxEmitterBP_c__Render_hook, &FxEmitterBP_c__Render);
    CHook::InlineHook("_Z23RwResourcesFreeResEntryP10RwResEntry", &RwResourcesFreeResEntry_hook, &RwResourcesFreeResEntry);

    //CHook::InlineHook("_ZN9CRenderer24RenderEverythingBarRoadsEv", &CRenderer_RenderEverythingBarRoads_hook, &CRenderer_RenderEverythingBarRoads);

    ms_fAspectRatio = (float*)(g_libGTASA+(VER_x32 ? 0xA26A90:0xCC7F00));
    CHook::InlineHook("_ZN4CHud14DrawCrossHairsEv", &DrawCrosshair_hook, &DrawCrosshair);

    // retexture
    CHook::InlineHook("_ZN7CEntity6RenderEv", &CEntity_Render_hook, &CEntity_Render);

    //CHook::InlineHook("_ZN26CAEGlobalWeaponAudioEntity21ServiceAmbientGunFireEv", &TaskEnterVehicleHook, &TaskEnterVehicle);
#if VER_x32
    CHook::UnFuck(g_libGTASA + 0x4DD9E8);
    *(float*)(g_libGTASA + 0x4DD9E8) = 0.015f;
#else
    CHook::Write(g_libGTASA + 0x5DF790, 0x90000AA9);
    CHook::Write(g_libGTASA + 0x5DF794, 0xBD48D521);
#endif

    CHook::InlineHook("_ZN5CDraw6SetFOVEfb", &CDraw__SetFOV_hook, &CDraw__SetFOV);
    CamX_InstallHooks();   // AZ_CAMX

    CHook::InlineHook("_ZN10CStreaming5Init2Ev", &CStreaming__Init2_hook, &CStreaming__Init2);

/*#if VER_x32
    CHook::InstallPLT( g_libGTASA + 0x66F3D4, &mpg123_param_hook, &mpg123_param);
#else
    CHook::Write(g_libGTASA + 0x339134, 0x52846C02);
    CHook::Write(g_libGTASA + 0x339404, 0x52846C02);
#endif*/

    HookCPad();
}
// AZ_PATCH4

// ============================================================================
// AZ_CAMX v2 : kamera sistemi (oyunun OZ kamerasinin ustunde, script komandasi yoxdur)
// ============================================================================
#include <dlfcn.h>
#include <chrono>
#include <cmath>
#include <cstring>
int LineOfSight(RwV3d* start, RwV3d* end, void* colpoint, uintptr_t ent, char buildings, char vehicles, char peds, char objects, char dummies, bool seeThrough, bool camera, bool unk);

namespace CamX
{
    enum { M_GAME = 0, M_MTA = 1, M_FPS = 2, MAXP = 8 };
    struct V3 { float x, y, z; };
    static V3 Mk(float x, float y, float z) { V3 v; v.x = x; v.y = y; v.z = z; return v; }
    static V3 Sub(V3 a, V3 b) { return Mk(a.x - b.x, a.y - b.y, a.z - b.z); }
    static V3 Add(V3 a, V3 b) { return Mk(a.x + b.x, a.y + b.y, a.z + b.z); }
    static V3 Mul(V3 a, float k) { return Mk(a.x * k, a.y * k, a.z * k); }
    static float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    static V3 Cross(V3 a, V3 b) { return Mk(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
    static V3 Norm(V3 a) { const float l = sqrtf(Dot(a, a)); return l < 1e-6f ? Mk(0.0f, 1.0f, 0.0f) : Mul(a, 1.0f / l); }
    static V3 Get(const CVector& c) { return Mk(c.x, c.y, c.z); }
    static void Put(CVector& c, V3 v) { c.x = v.x; c.y = v.y; c.z = v.z; }
    static float Clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
    static float WrapPi(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
    static CCamera& Cam() { return *reinterpret_cast<CCamera*>(g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0)); }

    static int   s_mode = M_GAME, s_prevMode = M_GAME;
    static bool  s_drone = false, s_droneInit = false, s_needInit = true, s_haveT = false, s_pinching = false;
    static float s_yaw = 0.0f, s_pitch = -0.2f, s_extra = 0.0f, s_d0 = 5.0f, s_distMta = 7.5f;
    static float s_sens = 0.0045f, s_dspeed = 22.0f, s_lastH = 0.0f;
    static V3    s_T = { 0.0f, 0.0f, 0.0f }, s_dpos = { 0.0f, 0.0f, 0.0f };
    // oyunun oz kamera veziyyeti (bizim deyisiklik ona qayidib dolasmasin)
    static CCam* s_natCam = nullptr; static int s_natMode = -1;
    static V3    s_natSrc = { 0, 0, 0 }, s_natFront = { 0, 1, 0 }, s_natUp = { 0, 0, 1 };
    // toxunus
    static bool  p_down[MAXP] = {}, p_rz[MAXP] = {}, p_pz[MAXP] = {};
    static bool  s_pinchArmed = false;
    static float s_pinchStart = 0.0f;
    static float p_x[MAXP] = {}, p_y[MAXP] = {};
    static int   s_look = -1, s_stick = -1, s_pa = -1, s_pb = -1;
    static float s_lx = 0, s_ly = 0, s_sx = 0, s_sy = 0, s_mx = 0, s_my = 0, s_pinchPrev = 0, s_pinchAcc = 0;

    static void ClampPitch()
    {
        const bool wide = (s_drone || s_mode == M_FPS);
        s_pitch = Clampf(s_pitch, wide ? -1.45f : -1.25f, wide ? 1.45f : 0.12f);
    }
    static void SetMode(int m)
    {
        if (m == s_mode) return;
        const int old = s_mode;
        s_mode = m; s_needInit = true;
        if (m == M_FPS) s_prevMode = (old == M_FPS) ? (int)M_GAME : old;
    }
    static void SetDrone(bool on)
    {
        if (on == s_drone) return;
        s_drone = on; s_droneInit = on; s_stick = -1; s_mx = s_my = 0.0f; s_needInit = true;
    }
    static void ApplyPinch(float delta)          // delta>0 : barmaqlar aralanir = yaxinlasdir
    {
        if (s_drone) { s_dspeed = Clampf(s_dspeed + delta * 0.06f, 5.0f, 120.0f); return; }
        if (s_mode == M_FPS) {
            if (delta < 0.0f) {
                s_pinchAcc += delta;
                if (s_pinchAcc < -70.0f) {
                    s_pinchAcc = 0.0f;
                    if (s_prevMode == M_MTA) { s_distMta = 2.6f; SetMode(M_MTA); }
                    else { s_extra = 2.4f - s_d0; SetMode(M_GAME); }
                }
            } else s_pinchAcc = 0.0f;
            return;
        }
        const float k = 0.02f;
        if (s_mode == M_MTA) {
            s_distMta -= delta * k * (1.0f + s_distMta * 0.15f);
            if (s_distMta < 1.3f) { s_distMta = 2.6f; SetMode(M_FPS); s_pinchAcc = 0.0f; return; }
            s_distMta = Clampf(s_distMta, 1.3f, 25.0f);
            return;
        }
        float dn = s_d0 + s_extra;               // oyun kamerasi: native mesafe + elave
        dn -= delta * k * (1.0f + dn * 0.15f);
        if (dn < 1.3f) { s_extra = 2.4f - s_d0; SetMode(M_FPS); s_pinchAcc = 0.0f; return; }
        s_extra = Clampf(dn, 1.3f, 16.0f) - s_d0;
    }
    static bool LosClear(V3 a, V3 b)
    {
        RwV3d s = { a.x, a.y, a.z }, e = { b.x, b.y, b.z };
        alignas(16) char col[256]; uintptr_t hitEnt = 0;
        return LineOfSight(&s, &e, col, (uintptr_t)&hitEnt, 1, 0, 0, 0, 0, false, true, false) == 0;
    }
    static bool GetTarget(CPedGTA*& g, V3& t, float& h, bool& inVeh)
    {
        CPlayerPed* p = pGame ? pGame->FindPlayerPed() : nullptr;
        if (!p || !p->m_pPed) return false;
        g = p->m_pPed;
        inVeh = g->IsInVehicle();
        if (inVeh) {
            CVehicleGTA* v = g->pVehicle;
            const RwMatrix m = v->GetMatrix().ToRwMatrix();
            h = atan2f(m.up.y, m.up.x); t = Mk(m.pos.x, m.pos.y, m.pos.z + 0.9f);
        } else {
            const RwMatrix m = g->GetMatrix().ToRwMatrix();
            h = atan2f(m.up.y, m.up.x); t = Mk(m.pos.x, m.pos.y, m.pos.z + 0.75f);
        }
        return true;
    }
    static void SetView(CCam* c, V3 src, V3 front)
    {
        front = Norm(front);
        V3 right = Cross(front, Mk(0.0f, 0.0f, 1.0f));
        if (Dot(right, right) < 1e-6f) right = Mk(1.0f, 0.0f, 0.0f);
        right = Norm(right);
        Put(c->Source, src); Put(c->Front, front); Put(c->Up, Cross(right, front));
    }

    static void PostProcess(CCam* c)
    {
        CCamera& TC = Cam();
        if (c != &TC.m_aCams[TC.m_nActiveCam]) return;
        s_natCam = c; s_natMode = (int)c->m_nMode;
        s_natSrc = Get(c->Source); s_natFront = Get(c->Front); s_natUp = Get(c->Up);
        if (!pGame || !pNetGame || pGame->IsGamePaused()) return;

        static auto last = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - last).count(); last = now;
        dt = Clampf(dt, 0.0f, 0.05f);

        CPedGTA* g = nullptr; V3 T; float h = 0.0f; bool inVeh = false;
        if (!GetTarget(g, T, h, inVeh)) return;
        const float dH = WrapPi(h - s_lastH); s_lastH = h;
        if (!s_haveT || sqrtf(Dot(Sub(T, s_T), Sub(T, s_T))) > 8.0f) { s_T = T; s_haveT = true; }
        else if (inVeh || s_mode == M_FPS || s_drone) s_T = T;   // CAMFIX: masinda/FPS-de gecikme olmasin
        else s_T = Add(s_T, Mul(Sub(T, s_T), Clampf(dt * 30.0f, 0.0f, 1.0f)));

        const V3 curSrc = s_natSrc, curFront = Norm(s_natFront);

        if (s_drone) {                                     // ---------------- DRON
            if (s_droneInit) {
                s_dpos = curSrc; s_yaw = atan2f(curFront.y, curFront.x);
                s_pitch = asinf(Clampf(curFront.z, -1.0f, 1.0f)); s_droneInit = false; ClampPitch();
            }
            const float cp = cosf(s_pitch), sp = sinf(s_pitch), cy = cosf(s_yaw), sy = sinf(s_yaw);
            const V3 dir = Mk(cp * cy, cp * sy, sp);
            const float fwd = -s_my, str = s_mx, sp2 = s_dspeed * dt;
            s_dpos = Add(s_dpos, Mk((dir.x * fwd + sy * str) * sp2, (dir.y * fwd - cy * str) * sp2, dir.z * fwd * sp2));
            V3 e = Sub(s_dpos, T); const float dd = sqrtf(Dot(e, e));
            if (dd > 300.0f) s_dpos = Add(T, Mul(e, 300.0f / dd));
            SetView(c, s_dpos, dir);
            return;
        }

        const int nm = (int)c->m_nMode;                    // nisan, snayper, script kamera = oyunun oz kamerasi
        if (!(nm == 4 || nm == 18 || nm == 3 || nm == 22)) return;

        if (s_mode == M_MTA) {                             // ---------------- MTA (PC) kamerasi
            if (s_needInit) {
                s_yaw = atan2f(curFront.y, curFront.x);
                s_pitch = asinf(Clampf(curFront.z, -1.0f, 1.0f)); s_needInit = false; ClampPitch();
            }
            const float cp = cosf(s_pitch), sp = sinf(s_pitch);
            const V3 dir = Mk(cp * cosf(s_yaw), cp * sinf(s_yaw), sp);
            float dd = s_distMta; V3 P = Sub(s_T, Mul(dir, dd));
            for (int i = 0; i < 6 && !LosClear(s_T, P); ++i) { dd *= 0.75f; P = Sub(s_T, Mul(dir, dd)); }
            SetView(c, P, dir);
            return;
        }

        if (s_mode == M_FPS) {                             // ---------------- birinci shexs (bashin icinden)
            if (s_needInit) {
                s_yaw = atan2f(curFront.y, curFront.x);
                s_pitch = asinf(Clampf(curFront.z, -1.0f, 1.0f)); s_needInit = false; ClampPitch();
            }
            if (inVeh) s_yaw += dH;                        // masin donende baxis da donsun
            else {                                         // CAMFIX: piyada, stick buraxilibsa bedenle birge don
                uint16_t lrA = 0, udA = 0;
                CPlayerPed* lp = pGame->FindPlayerPed();
                if (lp) lp->GetKeys(&lrA, &udA);
                if (abs((int)(int16_t)lrA) < 8 && abs((int)(int16_t)udA) < 8) s_yaw += dH;
            }
            RwV3d bp = { 0.0f, 0.0f, 0.0f };
            if (g) g->GetBonePosition(&bp, 5, true);      // 5 = bash
            if (bp.x == 0.0f && bp.y == 0.0f && bp.z == 0.0f) { bp.x = T.x; bp.y = T.y; bp.z = T.z - 0.1f; }
            const float cp = cosf(s_pitch), sp = sinf(s_pitch);
            const V3 dir = Mk(cp * cosf(s_yaw), cp * sinf(s_yaw), sp);
            SetView(c, Mk(bp.x + dir.x * 0.12f, bp.y + dir.y * 0.12f, bp.z + dir.z * 0.12f + 0.03f), dir);
            return;
        }

        // ---------------- OYUN kamerasi: oyunun oz kamerasi + hamar elave yaxinlasma/uzaqlasma
        const float d0 = Dot(Sub(T, curSrc), curFront);
        s_d0 = d0;
        if (d0 < 0.8f || fabsf(s_extra) < 0.01f) return;
        float ex = s_extra;
        if (d0 + ex < 1.0f) ex = 1.0f - d0;
        V3 P = Sub(curSrc, Mul(curFront, ex));
        for (int i = 0; ex > 0.0f && i < 5 && !LosClear(T, P); ++i) { ex *= 0.7f; P = Sub(curSrc, Mul(curFront, ex)); }
        Put(c->Source, P);                                 // Front/Up oyunun oz qalir
    }
}

static void (*CCam_Process_orig)(CCam*);
static void CCam_Process_hook(CCam* self)
{
    using namespace CamX;
    if (self == s_natCam && (int)self->m_nMode == s_natMode) {   // oyun oz evvelki veziyyetini gorsun
        Put(self->Source, s_natSrc); Put(self->Front, s_natFront); Put(self->Up, s_natUp);
    }
    CCam_Process_orig(self);
    PostProcess(self);
}

void CamX_OnCameraButton()
{
    using namespace CamX;
    static auto last = std::chrono::steady_clock::now() - std::chrono::seconds(2);
    const auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count() < 350) return;
    last = now;
    if (s_drone) SetDrone(false); else SetMode((s_mode + 1) % 3);
}

static uint32_t (*CPad_CycleCamDown_orig)(uintptr_t thiz);
static uint32_t CPad_CycleCamDown_hook(uintptr_t thiz)
{
    const uint32_t r = CPad_CycleCamDown_orig(thiz);
    if (r) CamX_OnCameraButton();
    return 0;      // oyunun oz kamera dovru yeyilir, bizimki isleyir
}

void CamX_InstallHooks()
{
    void* hl = dlopen("libGTASA.so", RTLD_NOW | RTLD_NOLOAD);
    const char* sProc = "_ZN4CCam7ProcessEv";
    const char* sDn = "_ZN4CPad27CycleCameraModeDownJustDownEv";
    if (hl && dlsym(hl, sProc)) CHook::InlineHook(sProc, &CCam_Process_hook, &CCam_Process_orig);
    else FLog("CamX: %s tapilmadi", sProc);
    if (hl && dlsym(hl, sDn)) CHook::InlineHook(sDn, &CPad_CycleCamDown_hook, &CPad_CycleCamDown_orig);
    else FLog("CamX: %s tapilmadi", sDn);
}

bool CamX_OnTouch(int type, int num, int x, int y)
{
    using namespace CamX;
    if (num < 0 || num >= MAXP) return false;
    // Offline modda PostProcess kameraya toxunmur, ona gore toxunush da udulmamalidir.
    if (!pNetGame) return false;
    const ImVec2 d = ImGui::GetIO().DisplaySize;
    const float fx = (float)x, fy = (float)y;
    const bool ownLook = (s_mode != M_GAME) || s_drone;
    bool consume = false;

    if (type == 2) {                                       // push
        p_down[num] = true; p_x[num] = fx; p_y[num] = fy;
        p_rz[num] = fx > d.x * 0.35f && fy < d.y * 0.72f;
        // Pinch yalniz ekranin ortasinda: sagdaki ates/nishan duymeleri bura dushmur
        p_pz[num] = fx > d.x * 0.30f && fx < d.x * 0.72f && fy > d.y * 0.10f && fy < d.y * 0.68f;
        if (s_drone && fx < d.x * 0.35f && fy > d.y * 0.30f && s_stick < 0) { s_stick = num; s_sx = fx; s_sy = fy; s_mx = s_my = 0.0f; }
        if (num == s_stick) consume = true;
        else if (p_rz[num] && s_look < 0 && ownLook && !s_pinching) { s_look = num; s_lx = fx; s_ly = fy; }
    }
    else if (type == 3) {                                  // move
        p_x[num] = fx; p_y[num] = fy;
        if (num == s_stick) {
            const float Rr = d.y * 0.16f;
            s_mx = Clampf((fx - s_sx) / Rr, -1.0f, 1.0f); s_my = Clampf((fy - s_sy) / Rr, -1.0f, 1.0f);
            consume = true;
        } else if (num == s_look && !s_pinching) {
            s_yaw -= (fx - s_lx) * s_sens;                 // saga surusdur -> saga bax
            s_pitch -= (fy - s_ly) * s_sens;
            s_lx = fx; s_ly = fy; ClampPitch();
        } else if (s_look < 0 && p_rz[num] && ownLook && !s_pinching) { s_look = num; s_lx = fx; s_ly = fy; }
    }
    else if (type == 1) {                                  // pop
        if (num == s_stick) { s_stick = -1; s_mx = s_my = 0.0f; consume = true; }
        if (num == s_look) s_look = -1;
        if (s_pinching && (num == s_pa || num == s_pb)) consume = true;
        p_down[num] = false; p_rz[num] = false; p_pz[num] = false;
    }

    // iki barmaqla yaxinlasdirma: yalniz mesafe HEQIQETEN deyishende ishe dushur
    int a = -1, b = -1;
    for (int i = 0; i < MAXP; ++i) if (p_down[i] && p_pz[i]) { if (a < 0) a = i; else if (b < 0) b = i; }
    if (a < 0 || b < 0) { s_pinching = false; s_pinchArmed = false; return consume; }

    const float dist = hypotf(p_x[a] - p_x[b], p_y[a] - p_y[b]);
    if (!s_pinchArmed || a != s_pa || b != s_pb) {
        s_pinchArmed = true; s_pinching = false; s_pa = a; s_pb = b; s_pinchStart = dist;
        return consume;
    }
    const bool pinchFinger = (num == s_pa || num == s_pb);
    if (type == 3 && pinchFinger) {
        if (!s_pinching && fabsf(dist - s_pinchStart) > d.y * 0.05f) {
            s_pinching = true; s_pinchPrev = dist; s_pinchAcc = 0.0f; s_look = -1;
        }
        if (s_pinching) { const float dl = dist - s_pinchPrev; s_pinchPrev = dist; ApplyPinch(dl); }
    }
    if (s_pinching && pinchFinger) consume = true;   // oyunun oz zoomu qarismasin
    return consume;
}

// ---- /mm menyusu ucun
int   CamX_GetMode()       { return CamX::s_mode; }
void  CamX_Cycle()         { if (CamX::s_drone) CamX::SetDrone(false); else CamX::SetMode((CamX::s_mode + 1) % 3); }
bool  CamX_IsDrone()       { return CamX::s_drone; }
void  CamX_ToggleDrone()   { CamX::SetDrone(!CamX::s_drone); }
float CamX_GetFov()        { return 70.0f + g_camxFovOffset; }
void  CamX_SetFov(float v) { g_camxFovOffset = CamX::Clampf(v - 70.0f, -30.0f, 45.0f); }

bool CamX_Command(const char* a, const char* b, char* rep, int n)
{
    using namespace CamX;
    static const char* names[3] = { "Oyun kamerasi", "MTA (el ile)", "Birinci shexs" };
    auto eq = [&](const char* s) { return a && !strcmp(a, s); };
    if (!a || !a[0])                                { SetDrone(false); SetMode((s_mode + 1) % 3); }
    else if (eq("game") || eq("off") || eq("chase")) { SetDrone(false); SetMode(M_GAME); s_extra = 0.0f; }
    else if (eq("mta") || eq("pc"))                  { SetDrone(false); SetMode(M_MTA); }
    else if (eq("fps"))                              { SetDrone(false); SetMode(M_FPS); }
    else if (eq("drone"))  { SetDrone(!s_drone); snprintf(rep, n, "Dron: %s", s_drone ? "ACIQ" : "bagli"); return true; }
    else if (eq("speed"))  { s_dspeed = Clampf(b ? (float)atof(b) : 22.0f, 5.0f, 120.0f); snprintf(rep, n, "Dron sureti: %.0f", s_dspeed); return true; }
    else if (eq("fov"))    { const float v = b ? (float)atof(b) : 0.0f; if (v <= 0.0f) g_camxFovOffset = 0.0f; else CamX_SetFov(v); snprintf(rep, n, "FOV: %.0f", CamX_GetFov()); return true; }
    else if (eq("sens"))   { s_sens = Clampf(b ? (float)atof(b) : 5.0f, 1.0f, 20.0f) * 0.0009f; snprintf(rep, n, "Hessasliq: %.1f", s_sens / 0.0009f); return true; }
    else return false;
    snprintf(rep, n, "Kamera: %s", names[s_mode]);
    return true;
}

