import os, re
OUT = []
def rd(p): return open(p, encoding="utf-8", errors="replace").read().replace("\r", "")
def sec(t): OUT.append("\n######## %s ########\n" % t)
def srcs(exts=(".cpp", ".h", ".hpp", ".c", ".java", ".kt")):
    for d, _, fs in os.walk("app/src/main"):
        if any(x in d for x in ("imgui", "rapidjson", "vendor", "/res/", "/build")): continue
        for f in fs:
            if f.endswith(exts): yield os.path.join(d, f)
def find(name):
    for p in srcs():
        if os.path.basename(p) == name: return p
def whole(name, cap=40000):
    p = find(name)
    if p: s = rd(p); OUT.append("// %s (%d setir)\n%s\n" % (p, s.count("\n"), s[:cap]))
    else: OUT.append("// YOX: " + name)
def ctx(pat, b=2, a=6, maxn=30, files=None):
    n = 0
    for p in (files or srcs()):
        try: L = rd(p).split("\n")
        except Exception: continue
        for i, l in enumerate(L):
            if re.search(pat, l):
                OUT.append("// %s:%d\n%s\n" % (p, i + 1, "\n".join(L[max(0, i - b):i + a + 1]))); n += 1
                if n >= maxn: return

sec("1) CHAT (tam)");            whole("chat.h"); whole("chat.cpp")
sec("2) 'APACHE' yazilari hardan gelir");  ctx(r"(?i)apache", 3, 4, 25)
sec("3) Chata avtomatik mesaj yazan yerler"); ctx(r"addDebugMessage\(|addClientMessage\(|AddClientMessage", 1, 1, 45)
sec("4) KLAVIATURA");            whole("keyboard.h", 12000); ctx(r"(?i)emoji", 3, 10, 25, [find("keyboard.cpp")] if find("keyboard.cpp") else None)
sec("5) Font / emoji / atlas");  ctx(r"AddFont|GlyphRanges|FreeType|ImFontConfig|(?i:emoji.*(png|ttf|texture))", 3, 8, 20)
OUT.append("// fontlar/fayllar:")
for d, _, fs in os.walk("app/src/main"):
    for f in fs:
        if re.search(r"(?i)\.(ttf|otf)$|emoji", f) and "/build" not in d: OUT.append("   %s  %d KB" % (os.path.join(d, f), os.path.getsize(os.path.join(d, f)) // 1024))
sec("6) FPS: swap interval, limit, ayarlar"); ctx(r"eglSwapInterval|SwapInterval|[Ff]rameLimit|MainLoop FPS|fps_limit|FPSLimit|ReadSettingFile", 3, 8, 20)
sec("7) Build flaglari")
for d, _, fs in os.walk("app"):
    if "/build" in d: continue
    for f in fs:
        if f in ("CMakeLists.txt", "build.gradle", "build.gradle.kts", "Android.mk", "Application.mk"):
            p = os.path.join(d, f)
            for i, l in enumerate(rd(p).split("\n")):
                if re.search(r"FLAGS|-O[0-3s]|Ofast|march|mcpu|mfpu|NEON|neon|abiFilters|cppFlags|arguments|debuggable|minify|BUILD_TYPE|lto|fvisibility|ffast|target_compile|add_definitions|add_compile|ANDROID_STL|ndk", l):
                    OUT.append("%s:%d: %s" % (p, i + 1, l.strip()))
sec("8) CPedGTA.h: donme sahələri"); ctx(r"Rotation|Heading|Orient", 1, 2, 14, [find("CPedGTA.h")] if find("CPedGTA.h") else None)
sec("9) gui.cpp: ImGui kadri, /mm sehifeleri, NEZARET")
g = find("gui.cpp")
ctx(r"ImGui::NewFrame|ImGui::Render\(\)|ImGuiWrapper::render|void UI::render|kPages\s*\[|kTabs\s*\[", 3, 10, 12, [g])
ctx(r"s_page == 0\)", 1, 30, 1, [g])
os.makedirs("txt", exist_ok=True)
t = "\n".join(OUT)
open("txt/ui_fps.txt", "w", encoding="utf-8").write(t)
print("txt/ui_fps.txt  %d KB" % (len(t) // 1024))
