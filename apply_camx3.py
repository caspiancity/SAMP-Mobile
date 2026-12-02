import re, shutil, sys
P = "app/src/main/cpp/samp/game/hooks.cpp"
s = open(P, encoding="utf-8", errors="surrogateescape", newline="").read()
if "CamX_FovExtra" in s: print("artiq yamalidir"); sys.exit(0)
def one(s, pat, fn, name):
    r, n = re.subn(pat, fn, s, flags=re.M)
    if n != 1: print("XETA: %s (n=%d) -> hec ne yazilmadi" % (name, n)); sys.exit(1)
    return r
s = one(s, r"if \(!s_haveT \|\| sqrtf\([^\n]*\n\s*else s_T = Add\([^\n]*\n",
        lambda m: "s_T = T; s_haveT = true;   // yumshatma yoxdur (gecikme/titreme olurdu)\n", "hedef yumshatma")
s = one(s, r"if \(inVeh\) s_yaw \+= dH;[^\n]*",
        lambda m: "if (inVeh) s_yaw += dH;\n            else if (s_look < 0) {                           // piyada: kamera karakterin donushunu izleyir\n                const float df = WrapPi(h - s_yaw);\n                if (fabsf(df) < 1.8f) s_yaw += df * Clampf(dt * 8.0f, 0.0f, 1.0f);\n            }", "FPS izleme")
s = one(s, r"^float g_camxFovOffset = 0\.0f;[^\n]*$", lambda m: m.group(0) + "\nfloat CamX_FovExtra();", "fov decl")
s = one(s, r"\+ thiz \+ g_camxFovOffset;", lambda m: "+ thiz + g_camxFovOffset + CamX_FovExtra();", "fov body")
s = one(s, r"\(g_camxFovOffset != 0\.0f\) \? 140\.0f : 100\.0f", lambda m: "(g_camxFovOffset != 0.0f || CamX_FovExtra() != 0.0f) ? 125.0f : 100.0f", "fov cap")
s = one(s, r"^float CamX_GetFov\(\)[^\n]*$", lambda m: m.group(0) + "\nfloat CamX_FovExtra()   { return CamX::s_drone ? 0.0f : (CamX::s_mode == CamX::M_FPS ? 16.0f : (CamX::s_mode == CamX::M_MTA ? 6.0f : 0.0f)); }", "fov func")
shutil.copy(P, P + ".bak_camx3")
open(P, "w", encoding="utf-8", errors="surrogateescape", newline="").write(s)
print("OK - kamera yamasi tetbiq olundu")
