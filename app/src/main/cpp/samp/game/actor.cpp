#include "../main.h"
#include "game.h"
#include "Streaming.h"

extern CGame* pGame;

// 0.3.7
CActor::CActor(int iSkin, float fX, float fY, float fZ, float fAngle)
{
    if (!CStreaming::TryLoadModel(iSkin))
        throw std::runtime_error("Model not loaded");

    if (!IsValidPedModel(iSkin))
    {
        iSkin = 0;
    }

    // SCM "v" outputs are 32-bit even in the ARM64 build. Receive the
    // actor handle in a 32-bit temporary, then widen it with zero extension.
    uint32_t actorHandle = 0;
    ScriptCommand(&create_actor, 5, iSkin, fX, fY, fZ, static_cast<void*>(&actorHandle));
    m_dwGTAId = static_cast<uintptr_t>(actorHandle);

    m_pPed = GamePool_Ped_GetAt(static_cast<int>(actorHandle));
    if (!m_pPed || !IsValidGamePed(m_pPed)) {
        m_pPed = nullptr;
        m_dwGTAId = 0;
        throw std::runtime_error("GTA actor creation failed");
    }

    ForceTargetRotation(fAngle);
    m_pPed->SetPosn(fX, fY, fZ);

    ScriptCommand(&set_actor_can_be_decapitated, static_cast<int>(actorHandle), 0);
}
// 0.3.7
CActor::~CActor()
{
    int modelId = -1;
    if (m_pPed && IsValidGamePed(m_pPed))
    {
        modelId = m_pPed->m_nModelIndex;
        ((void (*)(CPedGTA*))(g_libGTASA + (VER_x32 ? 0x004CE6A0 + 1 : 0x5CDC64)))(m_pPed);
    }

    m_pPed = nullptr;
    m_dwGTAId = 0;

    if (modelId >= 0)
        CStreaming::RemoveModelIfNoRefs(modelId);
}
void CActor::ForceTargetRotation(float fRotation)
{

    if (!m_pPed) return;
    if (!GamePool_Ped_GetAt(m_dwGTAId)) return;

    if (!IsValidGamePed(m_pPed))
    {
        return;
    }

    m_pPed->m_fCurrentRotation = DegToRad(fRotation);
    m_pPed->m_fAimingRotation = DegToRad(fRotation);

    ScriptCommand(&set_actor_z_angle, m_dwGTAId, fRotation);
}
// 0.3.7
void CActor::SetHealth(float fHealth)
{
	if (m_pPed) {
		m_pPed->m_fHealth = fHealth;
	}
}
// 0.3.7
void CActor::SetInvulnerable(bool bInvulnerable)
{
	m_bInvulnerable = bInvulnerable;

	if (bInvulnerable) {
		ScriptCommand(&set_actor_immunities, m_dwGTAId, 1, 1, 1, 1, 1);
	}
	else {
		ScriptCommand(&set_actor_immunities, m_dwGTAId, 0, 0, 0, 0, 0);
	}
}
// 0.3.7 (adapted)
void CActor::ApplyAnimation(const char* szAnimName, const char* szAnimLib, float fDelta,
	int bLoop, int bLockX, int bLockY, int bFreeze, int iTime)
{
	if (!m_pPed) return;
	if (!GamePool_Ped_GetAt(m_dwGTAId)) return;

	if (!strcasecmp(szAnimLib, "SEX")) return;

	if (!pGame->IsAnimationLoaded(szAnimLib)) {
		pGame->RequestAnimation(szAnimLib);

        ScriptCommand(&apply_animation, m_dwGTAId, szAnimName, szAnimLib, fDelta, bLoop, bLockX, bLockY, bFreeze, iTime);
		return;
	}

	ScriptCommand(&apply_animation, m_dwGTAId, szAnimName, szAnimLib, fDelta, bLoop, bLockX, bLockY, bFreeze, iTime);
}
// 0.3.7
void CActor::ClearAnimation()
{
	if (m_pPed) {
		// CPedIntelligence::FlushImmediately
		//((void (*)(PED_TASKS_TYPE*, bool))(g_libGTASA + 0x4C0A44 + 1))(m_pPed->Tasks, true);
	}
}
// 0.3.7
void CActor::SetFacingAngle(float fAngle)
{
	if (m_pPed && GamePool_Ped_GetAt(m_dwGTAId)) {
		m_pPed->m_fAimingRotation = DegToRad(fAngle);
	}
}