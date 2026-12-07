//
// Created by x1y2z on 21.05.2023.
//

#include "Coronas.h"
#include "../vendor/armhook/patch.h"
#include "TxdStore.h"
#include "Entity/CVehicleGTA.h"
#include <unordered_map>
#include <algorithm>
#include <dlfcn.h>

#if __has_include(<shadowhook.h>)
#include <shadowhook.h>
#define CORONAS_HAVE_SHADOWHOOK 1
#endif


// Creates corona by texture
void CCoronas::RegisterCorona(uint32 id, CEntityGTA* attachTo, uint8 red, uint8 green, uint8 blue, uint8 alpha, const CVector& posn, float radius, float farClip, RwTexture* texture, eCoronaFlareType flareType, bool enableReflection, bool checkObstacles, int32 _param_not_used, float angle, bool longDistance, float nearClip, uint8 fadeState, float fadeSpeed, bool onlyFromBelow, bool reflectionDelay) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005A3AAC + 1 : 0x6C71D0), id, attachTo, red, green, blue, alpha, posn, radius, farClip, texture, flareType, enableReflection, checkObstacles, _param_not_used, angle, longDistance, nearClip, fadeState, fadeSpeed, onlyFromBelow, reflectionDelay);
}

// Creates corona by type
void CCoronas::RegisterCorona(uint32 id, CEntityGTA* attachTo, uint8 red, uint8 green, uint8 blue, uint8 alpha, const CVector* posn, float radius, float farClip, eCoronaType coronaType, eCoronaFlareType flareType, bool enableReflection, bool checkObstacles, int32 _param_not_used, float angle, bool longDistance, float nearClip, uint8 fadeState, float fadeSpeed, bool onlyFromBelow, bool reflectionDelay) {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005A3A20 + 1 : 0x6C7174), id, attachTo, red, green, blue, alpha, posn, radius, farClip, coronaType, flareType, enableReflection, checkObstacles, _param_not_used, angle, longDistance, nearClip, fadeState, fadeSpeed, onlyFromBelow, reflectionDelay);
}
void (*CCoronas__Init)();

// ============================================================================
//  FAR RENGI HOOK-U
//
//  Oyun on farin koronasini (CORONATYPE_HEADLIGHT) DoVehicleLights -> DoHeadLightEffect
//  icinde RegisterCorona(eCoronaType) ile qeyde alir. Reng bayt-ofsetinde deyil,
//  mehz bu cagirisin r/g/b parametrlerindedir. Buna gore burada hook qoyub, yalniz
//  custom reng teyin olunmus masinin on far koronasinin rengini evez edirik.
//
//  Mehdudiyyet: yerdeki isiq konusu (DoHeadLightBeam) boyanmir, yalniz koronalar.
// ============================================================================
using RegisterCoronaTypeFn = void (*)(uint32, CEntityGTA*, uint8, uint8, uint8, uint8, const CVector*,
                                      float, float, eCoronaType, eCoronaFlareType, bool, bool, int32,
                                      float, bool, float, uint8, float, bool, bool);

static RegisterCoronaTypeFn CCoronas__RegisterCorona_Type = nullptr;

static void RegisterCorona_Type_hook(uint32 id, CEntityGTA* attachTo, uint8 red, uint8 green, uint8 blue, uint8 alpha,
                                     const CVector* posn, float radius, float farClip, eCoronaType coronaType,
                                     eCoronaFlareType flareType, bool enableReflection, bool checkObstacles,
                                     int32 _param_not_used, float angle, bool longDistance, float nearClip,
                                     uint8 fadeState, float fadeSpeed, bool onlyFromBelow, bool reflectionDelay)
{
    // GTA's HEADLIGHTLINE corona creates a long, thin streak that looks like
    // a blue laser in the sky on the mobile renderer. Keep the normal headlamp
    // corona and road beam, but suppress this line-only flare.
    if (attachTo && coronaType == eCoronaType::CORONATYPE_HEADLIGHTLINE)
        return;

    const auto& ho = CCoronas::s_HeadlightOverride;

    if (ho.active && !ho.inTail
        && (coronaType == eCoronaType::CORONATYPE_HEADLIGHT || coronaType == eCoronaType::CORONATYPE_HEADLIGHTLINE)
        && attachTo != nullptr
        && static_cast<const void*>(attachTo) == ho.vehicle)
    {
        red   = ho.r;
        green = ho.g;
        blue  = ho.b;
    }

    CCoronas__RegisterCorona_Type(id, attachTo, red, green, blue, alpha, posn, radius, farClip, coronaType,
                                  flareType, enableReflection, checkObstacles, _param_not_used, angle,
                                  longDistance, nearClip, fadeState, fadeSpeed, onlyFromBelow, reflectionDelay);
}

// Unvan ilə inline hook: CHook-da unvan overload-u varsa onu, yoxdursa shadowhook-u istifade edir.
// (C++20 `requires` ile derleme zamani secilir -> hansi variant olursa olsun KOMPILYASIYA ugurlu olur.)
template <typename H, typename O>
static bool InstallInlineHook(uintptr_t addr, H hook, O* orig)
{
    if constexpr (requires { CHook::InlineHook(addr, hook, orig); }) {
        CHook::InlineHook(addr, hook, orig);
        return true;
    } else {
#ifdef CORONAS_HAVE_SHADOWHOOK
        void* stub = shadowhook_hook_func_addr(reinterpret_cast<void*>(addr),
                                               reinterpret_cast<void*>(hook),
                                               reinterpret_cast<void**>(orig));
        return stub != nullptr;
#else
        return false;
#endif
    }
}

// HEADLIGHT_RGB_PATCH ------------------------------------------------------
namespace {
    struct HlEntry {
        uint32_t ct;
        uint8 r, g, b;
    };

    std::unordered_map<const void*, HlEntry> g_hlColors;
}

void CCoronas::SetHeadlightRGB(
    const void* veh,
    uint8 r,
    uint8 g,
    uint8 b
) {
    if (!veh) return;

    g_hlColors[veh] = HlEntry{
        (uint32_t)static_cast<const CVehicleGTA*>(veh)->m_nCreationTime,
        r, g, b
    };
}

void CCoronas::ClearHeadlightRGB(const void* veh) {
    g_hlColors.erase(veh);
}

bool CCoronas::GetHeadlightRGB(
    const void* veh,
    uint8& r,
    uint8& g,
    uint8& b
) {
    if (!veh || g_hlColors.empty())
        return false;

    auto it = g_hlColors.find(veh);

    if (it == g_hlColors.end())
        return false;

    if (it->second.ct !=
        (uint32_t)static_cast<const CVehicleGTA*>(veh)->m_nCreationTime) {

        // masina yeniden yaranib
        g_hlColors.erase(it);
        return false;
    }

    r = it->second.r;
    g = it->second.g;
    b = it->second.b;

    return true;
}


// Yerdeki far isigi: CShadows::StoreCarLightShadow.
// Qirmizi (arxa) kolgelere toxunulmur.

using StoreCarLightShadowFn = void (*)(
    void*, int, RwTexture*, CVector*,
    float, float, float, float,
    uint8, uint8, uint8, float
);

static StoreCarLightShadowFn CShadows__StoreCarLightShadow = nullptr;

// Recolor the five-vertex, untextured cone rendered by CVehicle::DoHeadLightBeam.
// This transform occurs while DoVehicleLights has the current car's override active.
using RwIm3DTransformFn = void* (*)(RwIm3DVertex*, uint32_t, RwMatrix*, uint32_t);
static RwIm3DTransformFn RwIm3DTransform_Original = nullptr;

static void* RwIm3DTransform_HeadlightHook(
    RwIm3DVertex* vertices, uint32_t vertexCount, RwMatrix* localMatrix, uint32_t flags)
{
    const auto& ho = CCoronas::s_HeadlightOverride;
    if (ho.active && !ho.inTail && vertices && vertexCount >= 3 && vertexCount <= 8 && !localMatrix &&
        (flags & (rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA)) ==
            (rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA) &&
        (flags & rwIM3D_VERTEXUV) == 0) {
        for (uint32_t i = 0; i < vertexCount; ++i) {
            const uint32_t alpha = vertices[i].color & 0xFF000000u;
            vertices[i].color = alpha |
                ((uint32_t)ho.r << 16) |
                ((uint32_t)ho.g << 8) |
                (uint32_t)ho.b;
        }
    }

    return RwIm3DTransform_Original
        ? RwIm3DTransform_Original(vertices, vertexCount, localMatrix, flags)
        : nullptr;
}


static void StoreCarLightShadow_hook(
    void* veh,
    int id,
    RwTexture* tex,
    CVector* posn,
    float a,
    float b,
    float c,
    float d,
    uint8 r,
    uint8 g,
    uint8 bl,
    float maxViewAngle
) {
    const bool redDominant =
        (r > g * 2 + 10) &&
        (r > bl * 2 + 10);

    if (veh && !redDominant) {
        uint8 cr = 0, cg = 0, cb = 0;

        bool have =
            CCoronas::GetHeadlightRGB(veh, cr, cg, cb);

        if (!have) {
            const auto& ho = CCoronas::s_HeadlightOverride;

            if (ho.active && !ho.inTail && ho.vehicle == veh) {
                cr = ho.r;
                cg = ho.g;
                cb = ho.b;
                have = true;
            }
        }

        if (have) {
            const int mx = std::max(
                (int)r,
                std::max((int)g, (int)bl)
            );

            // Slightly lift the road reflection without washing out color.
            const float k = std::min(1.0f, std::max(0.92f, ((float)mx / 255.0f) * 1.35f));

            r  = (uint8)((float)cr * k);
            g  = (uint8)((float)cg * k);
            bl = (uint8)((float)cb * k);
        }
    }

    CShadows__StoreCarLightShadow(
        veh, id, tex, posn,
        a, b, c, d,
        r, g, bl,
        maxViewAngle
    );
}


void CCoronas::InjectHooks() {
    CHook::Write(g_libGTASA + (VER_x32 ? 0x00679A84 : 0x851528), &CCoronas::SunScreenX);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x00679784 : 0x850F20), &CCoronas::SunScreenY);

    CHook::Write(g_libGTASA + (VER_x32 ? 0x00679F40 : 0x851E90), &CCoronas::SunBlockedByClouds);
    CHook::Write(g_libGTASA + (VER_x32 ? 0x00675F6C : 0x849F60), &CCoronas::MoonSize);

    // Far rengi: RegisterCorona(eCoronaType) hook-u.
    if (!InstallInlineHook(g_libGTASA + (VER_x32 ? 0x005A3A20 + 1 : 0x6C7174),
                           &RegisterCorona_Type_hook, &CCoronas__RegisterCorona_Type)) {
        FLog("CCoronas: RegisterCorona hook qurulmadi, far rengi islemeyecek");
    }

   // Yer isigi (kolge) rengi
    // Tint the road beam geometry emitted by both headlights. Resolve it
    // non-fatally: CHook::InlineHook(const char*) exits the whole game if a
    // symbol is absent, so use the address overload and skip safely instead.
    void* rwHandle = dlopen("libGTASA.so", RTLD_NOW | RTLD_NOLOAD);
    void* rwTransform = dlsym(rwHandle ? rwHandle : RTLD_DEFAULT, "RwIm3DTransform");
    if (!rwTransform && rwHandle) rwTransform = dlsym(RTLD_DEFAULT, "RwIm3DTransform");
    if (rwTransform) {
        InstallInlineHook(reinterpret_cast<uintptr_t>(rwTransform),
                          &RwIm3DTransform_HeadlightHook, &RwIm3DTransform_Original);
    } else {
        FLog("CCoronas: RwIm3DTransform export unavailable; beam tint skipped");
    }
    if (rwHandle) dlclose(rwHandle);

    CHook::InlineHook(
        "_ZN8CShadows19StoreCarLightShadowEP8CVehicleiP9RwTextureP7CVectorffffhhhf",
        &StoreCarLightShadow_hook,
        &CShadows__StoreCarLightShadow
    );

   // CHook::InlineHook("_ZN8CCoronas4InitEv", &CCoronas::Init, &CCoronas__Init);
}

// Initialises coronas
// 0x6FAA70

void CCoronas::Init() {
    {
        CCoronas__Init();
        FLog("CCoronas::Init()");

        CTxdStore::ScopedTXDSlot txd{"particle"};
        //for (auto&& [tex, name, maskName] : rng::zip_view{ gpCoronaTexture, aCoronastar, coronaTexturesAlphaMasks }) { // TODO: C++23
        //    if (!tex) {
        //        tex = RwTextureRead(name, maskName);
        //    }
        //}
//        for (auto i = 0; i < CORONA_TEXTURES_COUNT; i++) {
//           gpCoronaTexture[i] = CUtil::LoadTextureFromDB("txd", "coronamoon");
//
//        }
    }

    for (auto & corona : aCoronas) {
        corona = CRegisteredCorona{}; // reset every corona to its default state
    }
}

void CCoronas::Render() {
    CHook::CallFunction<void>(g_libGTASA + (VER_x32 ? 0x005A23B8 + 1 : 0x6C5CD4) );
}
