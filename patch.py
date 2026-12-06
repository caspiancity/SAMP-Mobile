import re, shutil, sys
B = "app/src/main/cpp/samp/"

def patch(path, rules):
    src = open(path, encoding="utf-8").read()
    out = src
    for name, pat, rep, fl in rules:
        out, n = re.subn(pat, lambda m: rep(m) if callable(rep) else rep, out, count=0, flags=fl)
        if n != 1:
            print(f"XƏTA: {path} -> '{name}' {n} dəfə uyğunlaşdı (1 olmalı idi)")
            sys.exit(1)
    shutil.copy(path, path + ".bak")
    open(path, "w", encoding="utf-8").write(out)
    print("OK:", path)

# --- CUtil.cpp ---
patch(B + "util/CUtil.cpp", [
 ("Unregister həmişə",
  r'auto tex = CUtil::GetTexture\(texture\);\s*if\(!tex\)\s*\{\s*FLog\("Error: Texture[^\n]*\n\s*return nullptr;\s*\}\s*TextureDatabaseRuntime::Unregister\(db_handle\);',
  "auto tex = CUtil::GetTexture(texture);\n    TextureDatabaseRuntime::Unregister(db_handle);", 0),
 ("GetTexture log",
  r'\n\s*FLog\("WARNING! No tex = %s", name\);', "", 0),
])

# --- scriptrpc.cpp ---
patch(B + "net/scriptrpc.cpp", [
 ("ScrShowTextDraw log",
  r'\n\s*FLog\("ScrShowTextDraw"\);', "", 0),
])

# --- textdraw.cpp ---
CACHE_HEAD = '''static std::unordered_map<std::string, RwTexture*> s_texCache;
    std::string cacheKey = std::string(szSlot) + ":" + szTexture;
    {
        auto cit = s_texCache.find(cacheKey);
        if (cit != s_texCache.end() && cit->second) {
            ++cit->second->refCount;
            return (uintptr_t)cit->second;
        }
    }
    '''
CACHE_TAIL = '''if (tex) {
        ++tex->refCount;               // keşin öz ref-i
        s_texCache[cacheKey] = tex;
    }
    return (uintptr_t)tex;'''
SETTEXT = '''if (m_TextDrawData.dwStyle == 4 && m_TextDrawData.iTextureSlot >= 0 && m_TextDrawData.iTextureSlot < 200)
    {
        int s = m_TextDrawData.iTextureSlot;
        if (TextDrawTexture[s]) RwTextureDestroy((RwTexture*)TextDrawTexture[s]);
        TextDrawTexture[s] = 0;
        LoadTexture();
    }'''
SNAP = '''if (snapshot)
    {
        int s = GetFreeTextDrawTextureSlot();
        if (s == -1) { RwTextureDestroy((RwTexture*)snapshot); return; }
        m_TextDrawData.iTextureSlot = s;
        TextDrawTexture[s] = snapshot;
    }'''
patch(B + "game/textdraw.cpp", [
 ("destruktor",
  r'CTextDraw::~CTextDraw\(\)\s*\{.*?\n\}',
  "CTextDraw::~CTextDraw()\n{\n    DestroyTextDrawTexture(m_TextDrawData.iTextureSlot);\n}", re.S),
 ("SetText",
  r'if \(m_TextDrawData\.dwStyle == 4 && m_TextDrawData\.iTextureSlot != -1\)\s*\{\s*DestroyTextDrawTexture\(m_TextDrawData\.iTextureSlot\);\s*LoadTexture\(\);\s*\}',
  SETTEXT, 0),
 ("snapshot",
  r'if \(snapshot\)\s*\{\s*m_TextDrawData\.iTextureSlot = GetFreeTextDrawTextureSlot\(\);\s*TextDrawTexture\[m_TextDrawData\.iTextureSlot\] = snapshot;\s*\}',
  SNAP, 0),
 ("keş başı",
  r'(uintptr_t LoadFromTxdSlot\(const char\* szSlot, const char\* szTexture\)\s*\{\s*)RwTexture\* tex;',
  lambda m: m.group(1) + CACHE_HEAD + "RwTexture* tex;", 0),
 ("keş sonu",
  r'FLog\("%s loaded from %s", szTexture, szSlot\);\s*return \(uintptr_t\)tex;',
  CACHE_TAIL, 0),
 ("include",
  r'\A', "#include <unordered_map>\n#include <string>\n", 0),
])
print("Hamısı tətbiq olundu.")
