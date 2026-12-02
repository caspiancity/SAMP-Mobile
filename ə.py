#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
apply_ui_fps.py  -  SAMP-Mobile: chat spam + MTA-stil chat + yuksek yenileme tezliyi.
Istifade (layihenin kok qovlugunda, yeni 'app/' olan yerde):
    python3 apply_ui_fps.py            # tetbiq et
    python3 apply_ui_fps.py --dry      # yalniz yoxla, fayla toxunma
Hər dəyişiklik anchor ilə yoxlanır: tapılmasa SKIP yazır, heç nəyi pozmur.
Təkrar işlətmək təhlükəsizdir (artıq tətbiq olunanı keçir). Köhnə fayllar *.bak_uifps kimi saxlanır.
"""
import re, sys, pathlib

DRY = "--dry" in sys.argv
args = [a for a in sys.argv[1:] if not a.startswith("--")]
ROOT = pathlib.Path(args[0] if args else ".")
CPP = ROOT / "app/src/main/cpp/samp"
JAVA = ROOT / "app/src/main/java/com/nvidia/devtech"

report = []

def log(tag, msg):
    report.append(f"[{tag}] {msg}")
    print(f"[{tag}] {msg}")

def read(p):
    return p.read_text(encoding="utf-8", errors="surrogateescape")

def write(p, text, orig):
    if DRY:
        return
    bak = p.with_name(p.name + ".bak_uifps")
    if not bak.exists():
        bak.write_text(orig, encoding="utf-8", errors="surrogateescape")
    p.write_text(text, encoding="utf-8", errors="surrogateescape")

def patch(path, edits):
    """edits: (ad, regex, replacement, flags, marker_already_done)"""
    if not path.exists():
        log("SKIP", f"{path} tapilmadi")
        return
    orig = read(path)
    text = orig
    for name, rx, rep, flags, done in edits:
        if done and re.search(done, text, flags):
            log("OK  ", f"{path.name}: {name} (artiq tetbiq olunub)")
            continue
        new, n = re.subn(rx, rep, text, flags=flags)
        if n == 0:
            log("SKIP", f"{path.name}: {name} - anchor tapilmadi")
        else:
            text = new
            log("DONE", f"{path.name}: {name} ({n} yer)")
    if text != orig:
        write(path, text, orig)

M = re.M

# ---------------------------------------------------------------- 1) netgame.cpp: APACHE ONLINE spami
patch(CPP / "net/netgame.cpp", [
    ("MSG_BRAND bosaldildi", r'^#define\s+MSG_BRAND\b[^\n]*$', '#define MSG_BRAND ""', M, r'^#define\s+MSG_BRAND\s+""\s*$'),
    ("MSG_SEP bosaldildi",   r'^#define\s+MSG_SEP\b[^\n]*$',   '#define MSG_SEP ""',   M, r'^#define\s+MSG_SEP\s+""\s*$'),
    ("PFX_INFO sade",        r'^#define\s+PFX_INFO\b[^\n]*$',  '#define PFX_INFO CLR_DIM',  M, r'^#define\s+PFX_INFO\s+CLR_DIM\s*$'),
    ("PFX_OK sade",          r'^#define\s+PFX_OK\b[^\n]*$',    '#define PFX_OK   CLR_OK',   M, r'^#define\s+PFX_OK\s+CLR_OK\s*$'),
    ("PFX_WARN sade",        r'^#define\s+PFX_WARN\b[^\n]*$',  '#define PFX_WARN CLR_WARN', M, r'^#define\s+PFX_WARN\s+CLR_WARN\s*$'),
    ("PFX_ERR sade",         r'^#define\s+PFX_ERR\b[^\n]*$',   '#define PFX_ERR  CLR_ERR',  M, r'^#define\s+PFX_ERR\s+CLR_ERR\s*$'),
    ("'Klient versiyasi yuklendi' mesaji silindi",
        r'if\s*\(\s*pUI\s*\)\s*pUI->chat\(\)->addDebugMessage\(\s*PFX_INFO\s*"Klient versiyas[^"]*"[^;]*;',
        ';  /* chat spam silindi */', 0, None),
    ("'Servere qosulma qurulur' mesaji silindi",
        r'if\s*\(\s*pUI\s*\)\s*pUI->chat\(\)->addDebugMessage\(\s*PFX_INFO\s*"Server.\s+qo.ulma[^"]*"[^;]*;',
        ';  /* chat spam silindi */', 0, None),
])

# ---------------------------------------------------------------- 2) chat.cpp
TAGRX = r'(\{[0-9A-Fa-f]{6}\})\[(?:Client|MM)\]:\s*'
patch(CPP / "gui/samp_widgets/chat.cpp", [
    ("slide animasiyasi geri qaytarildi (evvelki versiya silibse)",
        r'/\* MTA: slide yoxdur \*/',
        'm_slide = std::min(m_slide + itemSize().y, itemSize().y * 3.0f);', 0, None),
    ("info mesaji: cyan -> aciq boz",
        r'addMessage\(\s*std::string\(tmp_buf\)\s*,\s*ImColor\(\s*0x00\s*,\s*0xc8\s*,\s*0xc8\s*\)\s*\)',
        'addMessage(std::string(tmp_buf), ImColor(0xE6, 0xE6, 0xE6))', 0, None),
    ("[Client]: / [MM]: prefiksleri silindi", TAGRX, r'\1', 0, None),
])
patch(CPP / "gui/gui.cpp", [
    ("[Client]: / [MM]: prefiksleri silindi", TAGRX, r'\1', 0, None),
])

# ---------------------------------------------------------------- 3) chat.h: yazi olcusu (CHAT_SCALE ile)
chath = CPP / "gui/samp_widgets/chat.h"
patch(chath, [
    ("CHAT_TEXT_SIZE (daha kicik yazi)",
        r'UISettings::fontSize\(\)\s*/\s*2(?![\d.])', 'CHAT_TEXT_SIZE', 0, None),
])
if chath.exists():
    t = read(chath); t0 = t
    t = t.replace("(UISettings::fontSize() / 2.5f)", "(UISettings::fontSize() * 0.5f * CHAT_SCALE)")
    t = t.replace("// chat yazi olcusu: boyutmek ucun bolmeni artir (2.5 -> 2.8), kicildmek ucun azalt\n", "")
    CS_COMMENT = "// chat olcusu: 1.0 = kohne boyuk, 0.8 = MTA kimi sixliq (yazi + setir hundurluyu birlikde)\n"
    if "CHAT_TEXT_SIZE" in t and "#define CHAT_TEXT_SIZE" not in t:
        t = t.replace("#pragma once",
            "#pragma once\n\n" + CS_COMMENT + "#define CHAT_SCALE 0.8f\n"
            "#define CHAT_TEXT_SIZE (UISettings::fontSize() * 0.5f * CHAT_SCALE)", 1)
    elif "CHAT_TEXT_SIZE" in t and "#define CHAT_SCALE" not in t:
        t = t.replace("#pragma once", "#pragma once\n\n" + CS_COMMENT + "#define CHAT_SCALE 0.8f", 1)
    if t != t0:
        write(chath, t, t0)
        log("DONE", "chat.h: CHAT_SCALE / CHAT_TEXT_SIZE define yenilendi")

# ---------------------------------------------------------------- 3a) chat setir hundurluyu + 7 setir (MTA default)
patch(CPP / "gui/gui.cpp", [
    ("chat setir hundurluyu CHAT_SCALE ile",
        r'm_chat->setItemSize\(\s*UISettings::chatItemSize\(\)\s*\)\s*;',
        '{ ImVec2 chatRow_ = UISettings::chatItemSize(); chatRow_.y *= CHAT_SCALE; m_chat->setItemSize(chatRow_); }',
        0, r'chatRow_'),
])
patch(CPP / "settings.cpp", [
    ("ChatMaxMessages default 6 -> 7 (MTA kimi)",
        r'("gui"\s*,\s*"ChatMaxMessages"\s*,\s*)6(\s*\))', r'\g<1>7\g<2>', 0, r'"ChatMaxMessages"\s*,\s*7\s*\)'),
])

# ---------------------------------------------------------------- 3c) ARM64: FPS limiti 60-a sabit idi
ARM64_NEW = (
"    // arm64: limit evvel 60-a sabit idi (mov w9/w8, #60). Indi MOVZ w9/w8, #fps ile istenilen deyer yazilir.\n"
"    {\n"
"        const uint32_t imm = (uint32_t)fps << 5;\n"
"        const uint32_t ins[3] = { 0x52800009u | imm, 0x52800008u | imm, 0x52800009u | imm };\n"
"        const uintptr_t off[3] = { 0x70A38C, 0x70A43C, 0x70A458 };\n"
"        for (int i = 0; i < 3; ++i)\n"
"        {\n"
"            char b[4] = { (char)(ins[i] & 0xFF), (char)((ins[i] >> 8) & 0xFF),\n"
"                          (char)((ins[i] >> 16) & 0xFF), (char)((ins[i] >> 24) & 0xFF) };\n"
"            CHook::WriteMemory(g_libGTASA + off[i], b, 4);\n"
"        }\n"
"    }\n")
patch(CPP / "game/patches.cpp", [
    ("arm64 FPS limiti: mov w9/w8,#60 -> #fps",
        r'^[ \t]*CHook::WriteMemory\(\s*g_libGTASA\s*\+\s*0x70A38C[^\n]*\n'
        r'[ \t]*CHook::WriteMemory\(\s*g_libGTASA\s*\+\s*0x70A43C[^\n]*\n'
        r'[ \t]*CHook::WriteMemory\(\s*g_libGTASA\s*\+\s*0x70A458[^\n]*\n',
        lambda m: ARM64_NEW, M, r'MOVZ w9/w8'),
])
patch(CPP / "game/game.cpp", [
    ("ApplyFPSPatch bildirisi",
        r'^(void ApplyFPSLimit\(int iFPS\))', r'void ApplyFPSPatch(uint8_t fps);\n\1', M, r'void ApplyFPSPatch\(uint8_t fps\);'),
    ("ApplyFPSLimit -> settings-deki FPSLimit-i patch-e de verir",
        r'(\*\(uint32_t\*\)fpsAddr\s*=\s*\(uint32_t\)iFPS\s*;)',
        r'\1\n    ApplyFPSPatch((uint8_t)(iFPS > 255 ? 255 : iFPS));', 0, r'ApplyFPSPatch\(\(uint8_t\)'),
])

# ---------------------------------------------------------------- 3d) yazi konturu: 4 AddText -> 1-2 (UI cizim xerci)
# settings.ini [gui] OutlineMode:  0 = 1 golge (en yungul) | 1 = 2 golge (default) | 2 = kohne tam kontur (4 kecid)
OUTLINE_NEW = (
"if (outline && g_uiOutlineMode < 2)\n"
"\t{\n"
"\t\t// qenaet rejimi: tam kontur 4 AddText idi; indi 1-2 (diagonal) golge\n"
"\t\tconst float o_ = UISettings::outlineSize();\n"
"\t\tconst ImColor sh_(0.0f, 0.0f, 0.0f);\n"
"\t\tm_drawList->AddText(m_font, sz_font, ImVec2(pos.x + o_, pos.y + o_), sh_, begin, end);\n"
"\t\tif (g_uiOutlineMode == 1)\n"
"\t\t\tm_drawList->AddText(m_font, sz_font, ImVec2(pos.x - o_, pos.y - o_), sh_, begin, end);\n"
"\t}\n"
"\tif (outline && g_uiOutlineMode >= 2)")
patch(CPP / "gui/imguirenderer.cpp", [
    ("g_uiOutlineMode qlobali",
        r'(void ImGuiRenderer::drawText\(const ImVec2& pos, const ImColor& color,\s*const char\* begin)',
        r'int g_uiOutlineMode = 1;   // settings.ini [gui] OutlineMode: 0=1 golge, 1=2 golge, 2=tam kontur\n\1', 0, r'int g_uiOutlineMode'),
    ("kontur: 4 kecid -> 1-2 kecid",
        r'(bool outline, float font_size\)\s*\{\s*float sz_font[^\n]*\n\s*)if\s*\(\s*outline\s*\)',
        lambda m: m.group(1) + OUTLINE_NEW, 0, r'g_uiOutlineMode < 2'),
])
patch(CPP / "settings.cpp", [
    ("OutlineMode oxunur",
        r'(FLog\(\s*"Settings loaded\."\s*\)\s*;)',
        r'{ extern int g_uiOutlineMode; g_uiOutlineMode = reader.GetInteger("gui", "OutlineMode", 1); }\n\t\1', 0, r'g_uiOutlineMode\s*='),
])

# ---------------------------------------------------------------- 3e) avtomatik uzaqliq (PerfTweaks)
PERF_H = r'''#pragma once
// PerfTweaks.h - avtomatik draw distance (far clip) tenzimi.
// Yalniz game.cpp-den include olunur (qlobal deyiserler burada teyin olunur).
//
// Mentiq: FPS hedefin altina dusurse uzaqliq 12%-le azalir, hedefden yuxari olanda yavas-yavas geri qalxir.
// Hedef: settings.ini [gui] PerfTargetFPS (0 = ekranin yenilenme tezliyi, Java terefden verilir; yoxdursa 60).
// Sondurmek ucun: [gui] PerfAuto=0.   Alt hedd: [gui] PerfMinFarClip=450.

#include <stdint.h>
#include <time.h>
#include <algorithm>
#include <jni.h>
#include "TimeCycle.h"

int g_perfAuto   = 1;     // [gui] PerfAuto
int g_perfTarget = 0;     // [gui] PerfTargetFPS
int g_perfMinFar = 450;   // [gui] PerfMinFarClip

namespace PerfTweaks
{
    static float s_refreshHz = 0.0f;     // FpsBoost.java verir
    static float s_cap       = 3000.0f;  // cari uzaqliq limiti (3000 = tehdid yoxdur)
    static bool  s_camTouched = false;

    // CTimeCycle::Update()-den SONRA, her kadr cagirilir
    inline void AfterTimeCycleUpdate()
    {
        if (!g_perfAuto) return;

        CColourSet& cc = CTimeCycle::m_CurrentColours;
        float natural = cc.m_fFarClip;
        const bool live = natural > 50.0f && natural < 20000.0f;
        if (!live) natural = 2000.0f;

        static unsigned frames = 0;
        static uint64_t t0 = 0;
        timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        const uint64_t now = (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL;
        if (t0 == 0) t0 = now;
        ++frames;

        const uint64_t el = now - t0;
        if (el >= 750)
        {
            // yukleme/pauza kimi uzun donmalari olcmeyek
            if (el < 1600 && frames >= 15)
            {
                const float fps    = (float)frames * 1000.0f / (float)el;
                const float target = g_perfTarget > 0 ? (float)g_perfTarget
                                   : (s_refreshHz > 1.0f ? s_refreshHz : 60.0f);
                const float minFar = (float)std::max(g_perfMinFar, 150);
                const float old    = s_cap;

                if (fps < target * 0.85f)
                    s_cap = std::max(minFar, std::min(s_cap, natural) * 0.88f);
                else if (fps > target * 1.10f && s_cap < 3000.0f)
                    s_cap = std::min(3000.0f, s_cap * 1.12f);
                else if (fps > target * 0.95f && s_cap < 3000.0f)
                    s_cap = std::min(3000.0f, s_cap * 1.05f);

                if (s_cap != old)
                    FLog("Perf: fps=%.0f hedef=%.0f uzaqliq=%.0f (tebii %.0f, %s)",
                         fps, target, s_cap, natural, live ? "timecycle" : "kamera");
            }
            frames = 0;
            t0 = now;
        }

        if (s_cap < natural)
        {
            if (live) cc.m_fFarClip = s_cap;
            if (Scene.m_pRwCamera) { RwCameraSetFarClipPlane(Scene.m_pRwCamera, s_cap); s_camTouched = true; }
        }
        else if (s_camTouched)
        {
            // limit tebii deyerden yuxari qalxdi: kamerani bir defe tebii deyere qaytar
            if (Scene.m_pRwCamera) RwCameraSetFarClipPlane(Scene.m_pRwCamera, natural);
            s_camTouched = false;
        }
    }
}

// Java: FpsBoost.nativeSetRefresh(float) - secilen ekran rejiminin yenilenme tezliyi
extern "C" JNIEXPORT void JNICALL Java_com_nvidia_devtech_FpsBoost_nativeSetRefresh(JNIEnv*, jclass, jfloat hz)
{
    PerfTweaks::s_refreshHz = hz;
}
'''

PH = CPP / "game/PerfTweaks.h"
if not PH.exists() or read(PH) != PERF_H:
    if not DRY:
        PH.parent.mkdir(parents=True, exist_ok=True)
        PH.write_text(PERF_H, encoding="utf-8")
    log("DONE", "game/PerfTweaks.h yazildi")
else:
    log("OK  ", "game/PerfTweaks.h artiq aktualdir")

patch(CPP / "game/game.cpp", [
    ("PerfTweaks.h include",
        r'^(void ApplyFPSLimit\(int iFPS\))', r'#include "PerfTweaks.h"\n\1', M, r'#include "PerfTweaks\.h"'),
    ("CTimeCycle::Update()-den sonra PerfTweaks cagirilir",
        r'(//\s*CTimeCycle::Update\(\)\s*crash without[^\n]*\n)',
        r'\1        PerfTweaks::AfterTimeCycleUpdate();\n', 0, r'PerfTweaks::AfterTimeCycleUpdate'),
])
patch(CPP / "settings.cpp", [
    ("PerfAuto / PerfTargetFPS / PerfMinFarClip oxunur",
        r'(FLog\(\s*"Settings loaded\."\s*\)\s*;)',
        '{ extern int g_perfAuto, g_perfTarget, g_perfMinFar;\n'
        '\t  g_perfAuto = reader.GetBoolean("gui", "PerfAuto", true) ? 1 : 0;\n'
        '\t  g_perfTarget = reader.GetInteger("gui", "PerfTargetFPS", 0);\n'
        '\t  g_perfMinFar = reader.GetInteger("gui", "PerfMinFarClip", 450); }\n\t\\1', 0, r'g_perfAuto\s*='),
])

# ---------------------------------------------------------------- 3b) kadr vaxti olcmesi (samp_log.txt)
patch(CPP / "main.cpp", [
    ("kadr vaxti sayaci (avg/worst ms)",
        r'(static void LogMainLoopFPS\(\)\s*\{[^}]*?static int frames\s*=\s*0;)',
        r'\1\n    static uint64_t s_lastNs = 0, s_sumNs = 0, s_worstNs = 0;\n'
        r'    {\n        timespec t2; clock_gettime(CLOCK_MONOTONIC, &t2);\n'
        r'        const uint64_t n = (uint64_t)t2.tv_sec * 1000000000ULL + (uint64_t)t2.tv_nsec;\n'
        r'        if (s_lastNs) { const uint64_t d = n - s_lastNs; s_sumNs += d; if (d > s_worstNs) s_worstNs = d; }\n'
        r'        s_lastNs = n;\n    }', 0, r's_sumNs'),
    ("FPS logu: avg/worst ms elave olundu",
        r'FLog\(\s*"MainLoop FPS: %d"\s*,\s*frames\s*\)\s*;',
        'FLog("MainLoop FPS: %d  avg %.1f ms  worst %.1f ms", frames, '
        'frames ? (double)s_sumNs / 1e6 / frames : 0.0, (double)s_worstNs / 1e6); s_sumNs = 0; s_worstNs = 0;', 0, r'worst %\.1f ms'),
])

# ---------------------------------------------------------------- 4) yuksek yenileme tezliyi (Java)
FB = JAVA / "FpsBoost.java"
FB_SRC = '''package com.nvidia.devtech;

import android.app.Activity;
import android.os.Build;
import android.view.Display;
import android.view.Window;
import android.view.WindowManager;

/** Ekranin yuksek yenileme tezliyini isteyir (90 Hz hedef). 60 Hz ekranda hec ne deyismir. */
public final class FpsBoost {
    private static final float TARGET_HZ = 90.0f;

    private FpsBoost() {}

    /** C++ terefe secilen yenilenme tezliyini verir (avtomatik uzaqliq tenzimi hedef FPS kimi istifade edir). */
    private static native void nativeSetRefresh(float hz);

    public static void apply(Activity act) {
        try {
            if (Build.VERSION.SDK_INT < 23 || act == null) return;
            Window w = act.getWindow();
            Display d = w.getWindowManager().getDefaultDisplay();
            Display.Mode cur = d.getMode();
            Display.Mode best = cur;
            for (Display.Mode m : d.getSupportedModes()) {
                if (m.getPhysicalWidth() != cur.getPhysicalWidth()
                        || m.getPhysicalHeight() != cur.getPhysicalHeight()) continue;
                float dm = Math.abs(m.getRefreshRate() - TARGET_HZ);
                float db = Math.abs(best.getRefreshRate() - TARGET_HZ);
                if (dm < db || (dm == db && m.getRefreshRate() > best.getRefreshRate())) best = m;
            }
            WindowManager.LayoutParams lp = w.getAttributes();
            lp.preferredDisplayModeId = best.getModeId();
            w.setAttributes(lp);
            try {
                nativeSetRefresh(best.getRefreshRate());
            } catch (Throwable ignored) {
                // native kitabxana hele yuklenmeyib: hedef FPS settings.ini-den (PerfTargetFPS) ve ya 60 goturulur
            }
        } catch (Throwable ignored) {
        }
    }
}
'''
FB.parent.mkdir(parents=True, exist_ok=True) if not DRY else None
_old = FB.read_text(encoding="utf-8", errors="surrogateescape") if FB.exists() else None
if _old is None:
    if not DRY:
        FB.write_text(FB_SRC, encoding="utf-8")
    log("DONE", "FpsBoost.java yaradildi")
elif "nativeSetRefresh" not in _old:
    if not DRY:
        FB.with_name(FB.name + ".bak_uifps").write_text(_old, encoding="utf-8", errors="surrogateescape")
        FB.write_text(FB_SRC, encoding="utf-8")
    log("DONE", "FpsBoost.java yenilendi (nativeSetRefresh elave olundu)")
else:
    log("OK  ", "FpsBoost.java artiq aktualdir")

patch(JAVA / "NvEventQueueActivity.java", [
    ("FpsBoost.apply(this) onCreate-e elave olundu",
        r'(super\.onCreate\(\s*\w+\s*\)\s*;)', r'\1\n        FpsBoost.apply(this);', 0, r'FpsBoost\.apply\('),
])

print("\n--- Xulase ---")
for r in report:
    if r.startswith("[SKIP]"):
        print(r)
if DRY:
    print("(dry-run: fayllara toxunulmadi)")
