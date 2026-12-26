//
// Created by roman on 11/24/2024.
//

#include "CVehicleGTA.h"
#include "patch.h"
#include "game/Enums/ePedState.h"
#include "game/RegisteredCorona.h"
#include "game/Coronas.h"
#include "game/Models/ModelInfo.h"
#include "game/Camera.h"
#include "game/Entity/CPedGTA.h"
#include "game/Entity/CEntityGTA.h"
#include "game/VehTuner.h"
#include "game/VehControls.h"
#include "game/AzPlate.h"
#include <algorithm>
#include <unordered_map>
#include <chrono>
#include <cmath>
#include <utility>

void CVehicleGTA::RenderDriverAndPassengers() {
    if(IsRCVehicleModelID())
        return;

    if (pDriver && pDriver->m_nPedState == PEDSTATE_DRIVING) {
        CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x4A6964 + 1 : 0x59D3B8), pDriver);
        // pDriver->Render();
    }

    for (auto& passenger : m_apPassengers) {
        if (passenger && passenger->m_nPedState == PEDSTATE_DRIVING) {
            CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x4A6964 + 1 : 0x59D3B8), passenger);
            // passenger->Render();
        }
    }
}

void CVehicleGTA::SetDriver(CPedGTA* driver) {
    CEntityGTA::ChangeEntityReference(pDriver, driver);

    // GTA also calls SetDriver(nullptr) while clearing a seat during exit.
    // Only apply the entry force when a real occupant is being installed.
    if (driver)
        ApplyTurnForceToOccupantOnEntry(driver);
}

// DUZELDILDI: kohne versiya hec vaxt "bos yer" yoxlamirdi, hemise 1-ci oturacaga yazirdi ve false qaytarirdi.
bool CVehicleGTA::AddPassenger(CPedGTA* passenger) {
    if (!passenger || passenger == pDriver || GetPassengerIndex(passenger) >= 0)
        return false;

    // The game struct reserves eight passenger pointers. Never trust a
    // malformed native seat count to create an out-of-bounds span.
    const size_t seatCount = std::min<size_t>(m_nMaxPassengers, std::size(m_apPassengers));
    for (size_t i = 0; i < seatCount; ++i) {
        if (!m_apPassengers[i]) {
            m_apPassengers[i] = passenger;
            CEntityGTA::RegisterReference(m_apPassengers[i]);
            ++m_nNumPassengers;
            ApplyTurnForceToOccupantOnEntry(passenger);
            return true;
        }
    }

    return false;
}

bool CVehicleGTA::AddPassenger(CPedGTA* passenger, uint8 seatIdx) {
    if (!passenger || passenger == pDriver || GetPassengerIndex(passenger) >= 0)
        return false;

    if (m_nVehicleFlags.bIsBus)
        return AddPassenger(passenger);

    const size_t seatCount = std::min<size_t>(m_nMaxPassengers, std::size(m_apPassengers));
    if (seatIdx >= seatCount || m_apPassengers[seatIdx])
        return false;

    m_apPassengers[seatIdx] = passenger;
    CEntityGTA::RegisterReference(m_apPassengers[seatIdx]);
    ++m_nNumPassengers;
    ApplyTurnForceToOccupantOnEntry(passenger);
    return true;
}

void CVehicleGTA::ApplyTurnForceToOccupantOnEntry(CPedGTA* passenger) {
    if (!passenger)
        return;

    // Apply some turn force
    switch (m_nVehicleType) {
        case VEHICLE_TYPE_BIKE: {
            ApplyTurnForce(
                    GetUp() * passenger->m_fMass / -50.f,
                    GetForward() / -10.f // Behind the bike
            );
            break;
        }
        default: {
            ApplyTurnForce(
                    CVector{ .0f, .0f, passenger->m_fMass / -5.f },
                    CVector{ CVector2D{passenger->GetPosition() - GetPosition()}, 0.f }
            );
            break;
        }
    }
}

int CVehicleGTA::GetPassengerIndex(const CPedGTA* passenger) {
    for(int i = 0; i <  std::size(m_apPassengers); i++) {
        if(passenger == m_apPassengers[i])
            return i;
    }
    return -1;
}

void CVehicleGTA::AddVehicleUpgrade(int32 modelId) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x0058C66C + 1 : 0x6AFF4C), this, modelId);
}

void CVehicleGTA::RemoveVehicleUpgrade(int32 upgradeModelIndex) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x58CC2C + 1 : 0x6B0718), this, upgradeModelIndex);
}

// MM_V8: susp (hundurluk) handling deyisenden sonra xetlerin yeniden qurulmasi. Simvol tapilmasa HEC NE etmir (atma yoxdur).
#include <dlfcn.h>
void CVehicleGTA::RefreshSuspensionLines() {
    if (!m_pHandlingData) return;
    if (m_pHandlingData->m_bIsBike || m_pHandlingData->m_bIsHeli || m_pHandlingData->m_bIsPlane || m_pHandlingData->m_bIsBoat) return;
    static void (*fn)(CVehicleGTA*) = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        void* h = dlopen("libGTASA.so", RTLD_NOLOAD | RTLD_LAZY);
        if (h) fn = (void (*)(CVehicleGTA*))dlsym(h, "_ZN11CAutomobile20SetupSuspensionLinesEv");
    }
    if (fn) fn(this);
}

// 0x6D3000
void CVehicleGTA::SetGettingInFlags(uint8 doorId) {
    m_nGettingInFlags |= doorId;
}

// 0x6D3020
void CVehicleGTA::SetGettingOutFlags(uint8 doorId) {
    m_nGettingOutFlags |= doorId;
}

// 0x6D3040
void CVehicleGTA::ClearGettingInFlags(uint8 doorId) {
    m_nGettingInFlags &= ~doorId;
}

// 0x6D3060
void CVehicleGTA::ClearGettingOutFlags(uint8 doorId) {
    m_nGettingOutFlags &= ~doorId;
}

// ----------------------------------- hooks

void RenderDriverAndPassengers_hook(CVehicleGTA *thiz)
{
    thiz->RenderDriverAndPassengers();
    Plate::Render(thiz);   // PLATE_V7: PNG nomre lovhesi
}

void SetDriver_hook(CVehicleGTA *thiz, CPedGTA *pPed)
{
    thiz->SetDriver(pPed);
}

bool CVehicle__GetVehicleLightsStatus_hook(CVehicleGTA *pVehicle)
{
    return pVehicle->GetLightsStatus();
}

// ---------------------------------------------------------------------------
// DoVehicleLights: masinin butun isiqlari bu funksiyanin icinde cekilir.
// Burada (1) isiqlar motor sondukde de yansin deye bEngineOn=1 edirik (kohne davranis),
// (2) far rengi konteksti qururuq: bu cagirinin icindeki ON far koronalari
//     Coronas.cpp-deki RegisterCorona hook-unda custom renge boyanir.
// ---------------------------------------------------------------------------
void (*CVehicle__DoVehicleLights)(CVehicleGTA* thiz, CMatrix *matVehicle, uint32 nLightFlags);
// The native GTA beam routine writes pure white into all five vertices.
// Override only custom-colored vehicles and preserve stock rendering otherwise.
using DoHeadLightBeamFn = void (*)(CVehicleGTA*, int32_t, CMatrix&, uint8_t);
static DoHeadLightBeamFn CVehicle__DoHeadLightBeam = nullptr;

static void CVehicle__DoHeadLightBeam_hook(
        CVehicleGTA* thiz,
        int32_t lightId,
        CMatrix& matVehicle,
        uint8_t isRight)
{
    if (!thiz || lightId < 0 || lightId > 1) {
        if (CVehicle__DoHeadLightBeam)
            CVehicle__DoHeadLightBeam(thiz, lightId, matVehicle, isRight);
        return;
    }

    uint8_t red = 255, green = 255, blue = 255;
    const bool custom =
            CCoronas::GetHeadlightRGB(thiz, red, green, blue) ||
            VehTuner::GetHeadlightRGB(thiz, red, green, blue);
    if (!custom) {
        if (CVehicle__DoHeadLightBeam)
            CVehicle__DoHeadLightBeam(thiz, lightId, matVehicle, isRight);
        return;
    }

    CVehicleModelInfo* model = CModelInfo::GetVehicleModelInfo(thiz->m_nModelIndex);
    if (!model || !model->m_pVehicleStruct) {
        if (CVehicle__DoHeadLightBeam)
            CVehicle__DoHeadLightBeam(thiz, lightId, matVehicle, isRight);
        return;
    }

    CVector lightPosLocal(
            *model->GetModelDummyPosition(
                    static_cast<eVehicleDummy>(DUMMY_LIGHT_FRONT_MAIN + lightId * 2)));
    if (lightId == 1 && lightPosLocal.x == 0.0f &&
        lightPosLocal.y == 0.0f && lightPosLocal.z == 0.0f)
        return;

    CVector lightPos = matVehicle * lightPosLocal;
    if (!isRight)
        lightPos -= 2.0f * lightPosLocal.x * matVehicle.GetRight();

    CCamera& camera = *reinterpret_cast<CCamera*>(
            g_libGTASA + (VER_x32 ? 0x00951FA8 : 0xBBA8D0));
    CVector lightToCamera = camera.GetPosition() - lightPos;
    const float cameraDistance = lightToCamera.NormaliseAndMag();
    if (!std::isfinite(cameraDistance) || cameraDistance < 0.001f)
        return;

    const float dot = DotProduct(lightToCamera, matVehicle.GetForward());
    const uint8_t edgeAlpha = static_cast<uint8_t>(
            std::clamp((1.0f - std::fabs(dot)) * 48.0f, 0.0f, 255.0f));

    float tilt = (thiz->m_nModelIndex == 530 /* forklift */) ? 0.5f : 0.15f;
    CVector lightForward = matVehicle.GetForward() - tilt * matVehicle.GetUp();
    lightForward.Normalise();
    CVector lightUp = CrossProduct(lightForward, lightToCamera);
    lightUp.Normalise();
    lightPos -= matVehicle.GetForward() * 0.1f;

    CVector positions[5];
    positions[0] = lightPos - lightUp * 0.05f;
    positions[1] = lightPos + lightUp * 0.05f;
    positions[2] = lightPos + lightForward * 3.0f - lightUp * 0.5f;
    positions[3] = lightPos + lightForward * 3.0f + lightUp * 0.5f;
    positions[4] = lightPos + lightForward * 0.2f;

    static RwImVertexIndex indices[12] = {
        0, 1, 4, 1, 3, 4, 2, 3, 4, 0, 2, 4
    };
    RwIm3DVertex vertices[5]{};

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void*)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void*)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void*)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void*)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void*)NULL);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void*)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void*)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void*)0);

    for (int i = 0; i < 5; ++i) {
        RwIm3DVertexSetPos(&vertices[i], positions[i].x, positions[i].y, positions[i].z);
        const uint8_t alpha = (i == 2 || i == 3) ? 0 : edgeAlpha;
        RwIm3DVertexSetRGBA(&vertices[i], red, green, blue, alpha);
    }

    if (RwIm3DTransform(vertices, 5, nullptr, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA)) {
        RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, indices, 12);
        RwIm3DEnd();
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void*)NULL);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void*)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void*)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void*)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void*)rwCULLMODECULLBACK);
}

void CVehicle__DoVehicleLights_hook(CVehicleGTA* thiz, CMatrix *matVehicle, uint32 nLightFlags)
{
    uint8_t old = thiz->m_nVehicleFlags.bEngineOn;
    thiz->m_nVehicleFlags.bEngineOn = 1;

    auto& ho = CCoronas::s_HeadlightOverride;
    ho.vehicle = thiz;
    ho.inTail  = false;
    ho.r = ho.g = ho.b = 255;
    ho.active = CCoronas::GetHeadlightRGB(thiz, ho.r, ho.g, ho.b) ||
                VehTuner::GetHeadlightRGB(thiz, ho.r, ho.g, ho.b);

    CVehicle__DoVehicleLights(thiz, matVehicle, nLightFlags);

    ho.vehicle = nullptr;
    ho.active  = false;
    ho.inTail  = false;

    thiz->m_nVehicleFlags.bEngineOn = old;

    VehControls::ApplyRenderLightBits(thiz);
    VehControls::RenderSignals(thiz);
    VehControls::RenderStrobe(thiz);
}

// DUZELDILDI: parametr tipleri oyundaki real imza ile uygunlasdirildi
// (_ZN8CVehicle17DoTailLightEffectEiR7CMatrixhhjh -> int, CMatrix&, uchar, uchar, uint, uchar).
// int ile oxuyanda x64-de yuxari bitlerde zibil ola bilerdi.
bool CVehicle__DoTailLightEffect(CVehicleGTA* thisVehicle, int32_t lightId, CMatrix* matVehicle, uint8_t isRight, uint8_t forcedOff, uint32_t nLightFlags, uint8_t lightsOn) {

    constexpr int REVERSE_LIGHT_OFFSET = 5;

    // Arxa far koronalari ON far rengi ile boyanmasin
    CCoronas::s_HeadlightOverride.inTail = true;

    auto pModelInfoStart = CModelInfo::GetVehicleModelInfo(thisVehicle->m_nModelIndex);

    CVector* m_avDummyPos = pModelInfoStart->m_pVehicleStruct->m_avDummyPos;

    auto v = CVector(m_avDummyPos[1]);

    if (!isRight)
        v.x = -v.x;

    uint8_t alpha = (thisVehicle->m_fBreakPedal > 0) ? 200 : 96;
    if (thisVehicle->GetLightsStatus() || (thisVehicle->m_fBreakPedal > 0 && thisVehicle->pDriver)) {
        CCoronas::RegisterCorona(
                (uintptr) &thisVehicle->m_placement.m_vPosn.y + 2 * lightId + isRight,
                thisVehicle,
                100, 0, 0, alpha,
                &v,
                0.65f,
                /*TheCamera.LODDistMultiplier*/ 70.f,
                eCoronaType::CORONATYPE_HEADLIGHT,
                eCoronaFlareType::FLARETYPE_NONE,
                false,
                false,
                0,
                0.0f,
                false,
                0,
                0,
                15.0f,
                false,
                false
        );
    }

    if(thisVehicle->m_nCurrentGear == 0 && thisVehicle->m_pHandlingData->m_transmissionData.m_fCurrentSpeed < -0.01) {
        CCoronas::RegisterCorona(
                (uintptr) &thisVehicle->m_placement.m_vPosn.y + 2 * lightId + isRight + REVERSE_LIGHT_OFFSET,
                thisVehicle,
                255, 255, 255, 200,
                &v,
                0.70f,
                /*TheCamera.LODDistMultiplier*/ 70.f,
                eCoronaType::CORONATYPE_HEADLIGHT,
                eCoronaFlareType::FLARETYPE_NONE,
                false,
                false,
                0,
                0.0f,
                false,
                0,
                0,
                15.0f,
                false,
                false
        );
    }

    CCoronas::s_HeadlightOverride.inTail = false;
    return true;
}

// ---------------------------------------------------------------------------
//  Sinyal sistemi (sol / sag / avariya). Narıncı koronalar on ve arxa isiq
//  dummy-lerinde cekilir; her masinda isleyir. Hazirda yalniz yerli gorunur.
// ---------------------------------------------------------------------------
namespace VehControls
{
    static std::unordered_map<CVehicleGTA*, uint8_t> s_signals;
    static std::unordered_map<CVehicleGTA*, uint32_t> s_sigCt;
    static std::unordered_map<CVehicleGTA*, uint8_t> s_strobes;
    static std::unordered_map<CVehicleGTA*, uint32_t> s_strobeCt;

    // Reused entity addresses must not inherit old effects.
    static void Prune(CVehicleGTA* veh)
    {
        auto c = s_sigCt.find(veh);
        if (c != s_sigCt.end() && c->second != (uint32_t)veh->m_nCreationTime) {
            s_signals.erase(veh);
            s_sigCt.erase(c);
        }
        auto st = s_strobeCt.find(veh);
        if (st != s_strobeCt.end() && st->second != (uint32_t)veh->m_nCreationTime) {
            s_strobes.erase(veh);
            s_strobeCt.erase(st);
        }
    }

    bool BlinkOn()
    {
        using namespace std::chrono;
        const long long ms = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
        return ((ms / 330) & 1) == 0;
    }

    uint8_t GetSignal(CVehicleGTA* veh) { if (veh) Prune(veh); auto it = s_signals.find(veh);
        return it == s_signals.end() ? (uint8_t)0 : it->second;
    }

    void SetSignal(CVehicleGTA* veh, uint8_t mode)
    {
        if (!veh) return;
        if (mode == 0) { s_signals.erase(veh); s_sigCt.erase(veh); }
        else { s_signals[veh] = mode; s_sigCt[veh] = (uint32_t)veh->m_nCreationTime; }
    }

    void ToggleSignal(CVehicleGTA* veh, uint8_t mode)
    {
        SetSignal(veh, GetSignal(veh) == mode ? (uint8_t)0 : mode);
    }

    void Forget(CVehicleGTA* veh) { s_signals.erase(veh); s_sigCt.erase(veh); s_strobes.erase(veh); s_strobeCt.erase(veh); }

    uint8_t GetStrobe(CVehicleGTA* veh)
    {
        if (!veh) return 0;
        Prune(veh);
        auto it = s_strobes.find(veh);
        return it == s_strobes.end() ? (uint8_t)0 : it->second;
    }

    void SetStrobe(CVehicleGTA* veh, uint8_t mode)
    {
        if (!veh) return;
        if (mode > 4) return;
        if (mode == 0) {
            s_strobes.erase(veh);
            s_strobeCt.erase(veh);
        } else {
            s_strobes[veh] = mode;
            s_strobeCt[veh] = (uint32_t)veh->m_nCreationTime;
        }
    }

    void RenderStrobe(CVehicleGTA* veh)
    {
        if (!veh || s_strobes.empty()) return;
        Prune(veh);
        auto it = s_strobes.find(veh);
        if (it == s_strobes.end()) return;

        auto* model = CModelInfo::GetVehicleModelInfo(veh->m_nModelIndex);
        if (!model || !model->m_pVehicleStruct) return;
        const CVector* dummy = model->m_pVehicleStruct->m_avDummyPos;

        using namespace std::chrono;
        const uint64_t ms = (uint64_t)duration_cast<milliseconds>(
            steady_clock::now().time_since_epoch()).count();
        const uint8_t mode = it->second;

        for (int end = 0; end < 2; ++end) {
            for (int side = 0; side < 2; ++side) {
                if (mode == 1 && end != 0) continue; // front alternating
                CVector pos(dummy[end == 0 ? 0 : 1]);
                if (fabsf(pos.x) < 0.05f) continue;
                if (!side) pos.x = -pos.x;
                pos.x += (pos.x >= 0.0f ? 0.04f : -0.04f);
                pos.y += (end == 0 ? 0.08f : -0.08f);

                const int idx = end * 2 + side;
                bool on = false;
                uint8_t red = 255, green = 0, blue = 0;

                if (mode == 1) {
                    const bool leftPulse = ((ms / 90) & 1) == 0;
                    on = (side == 0) == leftPulse;
                    red = side == 0 ? 255 : 0;
                    blue = side == 0 ? 0 : 255;
                } else if (mode == 2) {
                    const bool diagonalA = ((ms / 70) & 1) == 0;
                    on = ((idx == 0 || idx == 3) == diagonalA);
                    red = ((idx == 0 || idx == 3) ? 255 : 0);
                    blue = ((idx == 0 || idx == 3) ? 0 : 255);
                } else if (mode == 3) {
                    const uint64_t phase = ms % 420;
                    on = (phase < 65 || (phase >= 135 && phase < 200));
                    red = side == 0 ? 255 : 0;
                    blue = side == 0 ? 0 : 255;
                    if (end == 1) { red = (uint8_t)(red / 2); blue = (uint8_t)(blue / 2); }
                } else if (mode == 4) {
                    const int chase = (int)((ms / 75) % 4);
                    on = (idx == chase);
                    red = (chase % 2 == 0) ? 255 : 0;
                    blue = (chase % 2 == 0) ? 0 : 255;
                }

                if (!on) continue;
                CCoronas::RegisterCorona(
                    (uint32)((uintptr)&veh->m_placement.m_vPosn.y + 52 + idx),
                    veh, red, green, blue, 255, &pos,
                    end == 0 ? 0.95f : 0.72f, 75.0f,
                    eCoronaType::CORONATYPE_SHINYSTAR,
                    eCoronaFlareType::FLARETYPE_HEADLIGHTS,
                    false, false, 0, 0.0f, false, 0.6f, 0, 20.0f, false, false
                );
            }
        }
    }

    // ms_lightsOn / m_renderLights indeksleri: 0 = surucu terefi on, 1 = sernisin terefi on,
    //                                           2 = surucu terefi arxa, 3 = sernisin terefi arxa
    static void ComputeSides(uint8_t mode, bool& left, bool& right)
    {
        left  = (mode == VEH_SIGNAL_HAZARD) || (mode == VEH_SIGNAL_LEFT);
        right = (mode == VEH_SIGNAL_HAZARD) || (mode == VEH_SIGNAL_RIGHT);
        if (g_sigSwapSides) std::swap(left, right);
    }

    // DoVehicleLights hook-undan (PreRender): oyunun oz "bu lampa yanir" bayraqlari
    void ApplyRenderLightBits(CVehicleGTA* veh) { if (!veh) return; Prune(veh); if (s_signals.empty()) return;
        auto it = s_signals.find(veh);
        if (it == s_signals.end()) return;

        if (!g_sigLamp) return;

        bool l, r;
        ComputeSides(it->second, l, r);
        const uint8_t on = BlinkOn() ? 1 : 0;
        if (l) { veh->m_renderLights.m_bLeftFront  = on; veh->m_renderLights.m_bLeftRear  = on; }
        if (r) { veh->m_renderLights.m_bRightFront = on; veh->m_renderLights.m_bRightRear = on; }
    }

    // CVehicleModelInfo::SetupLightFlags-dan SONRA: render zamani lampa materiallarinin yanma massivi
    void ApplyLampArray(CVehicleGTA* veh)
    {
#if !VER_x32
        if (s_signals.empty() || !veh) return;
        auto it = s_signals.find(veh);
        if (it == s_signals.end()) return;

        if (!g_sigLamp) return;

        bool l, r;
        ComputeSides(it->second, l, r);
        const uint8_t on = BlinkOn() ? 1 : 0;
        uint8_t* lamps = reinterpret_cast<uint8_t*>(g_libGTASA + 0xB8DB40);   // CVehicleModelInfo::ms_lightsOn (libGTASA nm)
        if (l) { lamps[0] = on; lamps[2] = on; }
        if (r) { lamps[1] = on; lamps[3] = on; }
#else
        (void)veh;
#endif
    }

    void RenderSignals(CVehicleGTA* veh) { if (!veh) return; Prune(veh); if (s_signals.empty()) return;

        auto it = s_signals.find(veh);
        if (it == s_signals.end()) return;
        if (!g_sigCorona) return;      // lampanin ozu yanir; ayri corona yalniz /sinyalayar korona ile
        if (!BlinkOn()) return;

        auto* pModelInfo = CModelInfo::GetVehicleModelInfo(veh->m_nModelIndex);
        if (!pModelInfo || !pModelInfo->m_pVehicleStruct) return;
        const CVector* dummy = pModelInfo->m_pVehicleStruct->m_avDummyPos;

        const uint8_t mode = it->second;

        for (int side = 0; side < 2; ++side)          // 0 = sol, 1 = sag
        {
            const bool wanted = (mode == VEH_SIGNAL_HAZARD) ||
                                (mode == VEH_SIGNAL_LEFT  && side == 0) ||
                                (mode == VEH_SIGNAL_RIGHT && side == 1);
            if (!wanted) continue;

            for (int end = 0; end < 2; ++end)         // 0 = on, 1 = arxa
            {
                CVector v(dummy[end == 0 ? 0 : 1]);
                if (fabsf(v.x) < 0.05f) continue;     // dummy yoxdur (motosiklet, qayiq ve s.)

                if (!side) v.x = -v.x;                // oyunun oz mentiqi ile eyni

                // lampanin ozunun yerinde qal, yalniz korpusun icinde itmesin deye azca xaricə / on-arxaya cək
                v.x += (v.x >= 0.0f ? 0.03f : -0.03f);
                v.y += (end == 0 ? 0.06f : -0.06f);

                CCoronas::RegisterCorona(
                        (uint32)((uintptr)&veh->m_placement.m_vPosn.y + 40 + end * 2 + side),
                        veh,
                        255, 150, 20, 255,
                        &v,
                        end == 0 ? 0.55f : 0.60f,
                        60.f,
                        eCoronaType::CORONATYPE_HEADLIGHT,
                        eCoronaFlareType::FLARETYPE_NONE,
                        false,
                        false,
                        0,
                        0.0f,
                        false,
                        0.6f,                         // nearClip: koronani kameraya dogru cekir -> korpusun icinde gizlenmir
                        0,
                        15.0f,
                        false,
                        false
                );
            }
        }
    }
}

// Render zamani lampa materiallarinin yanma massivini (ms_lightsOn) sinyala gore deyisir
#include "../VehDetach.h"   // MM_V8
void (*CVehicleModelInfo__SetupLightFlags)(CVehicleGTA* veh);
void CVehicleModelInfo__SetupLightFlags_hook(CVehicleGTA* veh)
{
    CVehicleModelInfo__SetupLightFlags(veh);
    VehControls::ApplyLampArray(veh);
    VehDetach::Apply(veh);   // MM_V8
}

void CVehicleGTA::InjectHooks() {
    // var
    CHook::Write(g_libGTASA + (VER_x32 ? 0x675F10 : 0x849EA8), &CVehicleGTA::m_aSpecialColModel);

    CHook::Redirect("_ZN8CVehicle25RenderDriverAndPassengersEv", &RenderDriverAndPassengers_hook);
    CHook::Redirect("_ZN8CVehicle9SetDriverEP4CPed", &SetDriver_hook);

    CHook::Redirect("_ZN8CVehicle17DoTailLightEffectEiR7CMatrixhhjh", &CVehicle__DoTailLightEffect);
    CHook::InlineHook("_ZN8CVehicle15DoVehicleLightsER7CMatrixj", &CVehicle__DoVehicleLights_hook, &CVehicle__DoVehicleLights);
    CHook::InlineHook(g_libGTASA + (VER_x32 ? 0x00590741 : 0x006B4744),
                       &CVehicle__DoHeadLightBeam_hook, &CVehicle__DoHeadLightBeam);
    CHook::Redirect("_ZN8CVehicle22GetVehicleLightsStatusEv", &CVehicle__GetVehicleLightsStatus_hook);
    CHook::InlineHook("_ZN17CVehicleModelInfo15SetupLightFlagsEP8CVehicle", &CVehicleModelInfo__SetupLightFlags_hook, &CVehicleModelInfo__SetupLightFlags);
    AzPlate::InstallHooks();
}

bool CVehicleGTA::IsRCVehicleModelID() {
    switch (m_nModelIndex) {
        case 441:
        case 464:
        case 465:
        case 594:
        case 501:
        case 564:
            return true;

        default:
            break;
    }
    return false;
}

// MM_V8
