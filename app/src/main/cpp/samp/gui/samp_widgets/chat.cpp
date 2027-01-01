#include "../gui.h"
#include "../../main.h"
#include "../../game/game.h"
#include "../../net/netgame.h"
#include <algorithm>
#include <sstream>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <chrono>
#include "../settings.h"
#include "java/jniutil.h"
#include "../../game/VehControls.h"
#include "../../game/vehicle.h"
#include "../../game/AzPlate.h"
#include "../../game/Coronas.h"
#include "../../game/Streaming.h"
#include "../../game/Models/ModelInfo.h"
#include "../../game/World.h"
#include "../../LuaManager.h"
#include <cmath>
#include <dlfcn.h>

extern UI* pUI;
extern CGame* pGame;
extern CNetGame* pNetGame;
extern CSettings* pSettings;
extern CJavaWrapper *pJavaWrapper;

bool g_bHideAllUI = false;
extern bool g_bHideMinimap; // FAR_RGB_PATCH (patches.cpp)
void CamCtl_Command(const char* a, const char* b, char* rep, int n);   // AZ_PATCH4 (gui.cpp)
bool g_bShowHandlingDlg = false;   // /mm (kohne addi: /tuning)

Chat::Chat()
        : ListBox()
{

}

void Chat::addChatMessage(const std::string& message, const std::string& nick, const ImColor& nick_color)
{
        addPlayerMessage(message, nick, nick_color);
}

void Chat::addInfoMessage(const std::string& format, ...)
{
        char tmp_buf[512];

        va_list args;
        va_start(args, format);
        vsprintf(tmp_buf, format.c_str(), args);
        va_end(args);

        addMessage(std::string(tmp_buf), ImColor(0xE6, 0xE6, 0xE6));
}

void Chat::addDebugMessage(const std::string& format, ...)
{
        char tmp_buf[512];

        va_list args;
        va_start(args, format);
        vsprintf(tmp_buf, format.c_str(), args);
        va_end(args);

        addMessage(std::string(tmp_buf), ImColor(0xbe, 0xbe, 0xbe));
}

void Chat::addClientMessage(const std::string& message, const ImColor& color)
{
        addMessage(message, color);
}

// ===== CHATENC_V5: Azerbaycan herfleri + emoji =====
// Telde (serverde) Az herfleri bir baytliq idare kodlari ile, emoji ise :ad: ile gedir.
// Qebul edende hamisi geri cevrilir (yalniz bu client istifade edenler ucun).
static const char* const kAzUtf[14] = {
	"\xC9\x99", "\xC6\x8F", "\xC4\x9F", "\xC4\x9E", "\xC4\xB1", "\xC4\xB0", "\xC5\x9F",
	"\xC5\x9E", "\xC3\xA7", "\xC3\x87", "\xC3\xB6", "\xC3\x96", "\xC3\xBC", "\xC3\x9C" };
static const unsigned char kAzWire[14] = { 1, 2, 3, 4, 5, 6, 7, 8, 14, 15, 16, 17, 18, 19 };
static const char* const kEmoName[18] = {
	"smile", "grin", "joy", "love", "cool", "wink", "tongue", "sad", "cry",
	"angry", "wow", "neutral", "kiss", "heart", "star", "ok", "no", "fire" };

static void ChatAppendEmoji(std::string& out, int idx)
{
	const unsigned cp = 0xE000u + (unsigned)idx;
	out += (char)(0xE0 | (cp >> 12));
	out += (char)(0x80 | ((cp >> 6) & 0x3F));
	out += (char)(0x80 | (cp & 0x3F));
}

static std::string ChatEncode(const std::string& in)
{
	std::string out;
	out.reserve(in.size() + 8);
	const size_t n = in.size();
	for (size_t i = 0; i < n; )
	{
		const unsigned char c = (unsigned char)in[i];
		if (c == 0xEE && i + 2 < n + 0 && (unsigned char)in[i + 1] == 0x80 &&
		    (unsigned char)in[i + 2] >= 0x80 && (unsigned char)in[i + 2] < 0x80 + 18)
		{
			out += ':';
			out += kEmoName[(unsigned char)in[i + 2] - 0x80];
			out += ':';
			i += 3;
			continue;
		}
		if (c >= 0xC3 && c <= 0xC9 && i + 1 < n)
		{
			bool hit = false;
			for (int k = 0; k < 14; ++k)
			{
				if ((unsigned char)kAzUtf[k][0] == c && (unsigned char)kAzUtf[k][1] == (unsigned char)in[i + 1])
				{
					out += (char)kAzWire[k];
					i += 2;
					hit = true;
					break;
				}
			}
			if (hit) continue;
		}
		out += (char)c;
		++i;
	}
	return out;
}

static std::string ChatDecode(const std::string& in)
{
	std::string out;
	out.reserve(in.size() + 8);
	const size_t n = in.size();
	for (size_t i = 0; i < n; )
	{
		const unsigned char c = (unsigned char)in[i];
		if (c < 32)
		{
			bool hit = false;
			for (int k = 0; k < 14; ++k)
				if (kAzWire[k] == c) { out += kAzUtf[k]; hit = true; break; }
			++i;
			if (!hit) out += (char)c;
			continue;
		}
		if (c == ':' && i + 1 < n)
		{
			// :ad:
			size_t j = i + 1;
			while (j < n && j - i <= 9 && in[j] >= 'a' && in[j] <= 'z') ++j;
			if (j < n && in[j] == ':' && j > i + 1)
			{
				const std::string nm = in.substr(i + 1, j - i - 1);
				int idx = -1;
				for (int k = 0; k < 18; ++k) if (nm == kEmoName[k]) { idx = k; break; }
				if (idx >= 0) { ChatAppendEmoji(out, idx); i = j + 1; continue; }
			}
			// :) :( :D :P
			const char d = in[i + 1];
			int idx = -1;
			if (d == ')') idx = 0; else if (d == 'D') idx = 1; else if (d == '(') idx = 7; else if (d == 'P' || d == 'p') idx = 6;
			if (idx >= 0) { ChatAppendEmoji(out, idx); i += 2; continue; }
		}
		else if (c == ';' && i + 1 < n && in[i + 1] == ')') { ChatAppendEmoji(out, 5); i += 2; continue; }
		else if (c == '<' && i + 1 < n && in[i + 1] == '3') { ChatAppendEmoji(out, 13); i += 2; continue; }
		out += (char)c;
		++i;
	}
	return out;
}

bool VtSync_OnMessage(const std::string& msg);   // VTSYNC_V5 (gui.cpp)
void Chat::addMessage(const std::string& message_in, const ImColor& color)
{
        const std::string message = ChatDecode(message_in);
        if (VtSync_OnMessage(message)) return;   // VTSYNC_V5: gizli sinxron mesaji chatda gorunmur
        if (this->itemsCount() > UISettings::chatMaxMessages())
        {
                this->removeItem(0);
        }

        MessageItem* item = new MessageItem(message, color);
        this->addItem(item);
        /*if(!active())*/ this->setScrollY(1.0f);
        m_slide = std::min(m_slide + itemSize().y, itemSize().y * 3.0f);
}

void Chat::addPlayerMessage(const std::string& message_in, const std::string& nick, const ImColor& nick_color)
{
        const std::string message = ChatDecode(message_in);
        if (this->itemsCount() > UISettings::chatMaxMessages())
        {
                this->removeItem(0);
        }

        PlayerMessageItem* item = new PlayerMessageItem(message, nick, nick_color);
        this->addItem(item);
        /*if(!active())*/ this->setScrollY(1.0f);
        m_slide = std::min(m_slide + itemSize().y, itemSize().y * 3.0f);
}

void Chat::draw(ImGuiRenderer* renderer)
{
        // yeni mesajlar altdan yavas-yavas yuxari suruslenir
        static std::chrono::steady_clock::time_point s_last = std::chrono::steady_clock::now();
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - s_last).count();
        s_last = now;
        if (dt > 0.1f) dt = 0.1f;

        if (m_slide > 0.0f)
        {
                m_slide -= (m_slide * 7.0f + 10.0f) * dt;      // yumsaq basla, sona dogru yavasla
                if (m_slide < 0.5f) m_slide = 0.0f;
        }

        if (m_slide > 0.0f && !children().empty())
        {
                Widget* panel = children()[0];
                const ImVec2 pos = panel->position();
                panel->setPosition(ImVec2(pos.x, pos.y + m_slide));
                ListBox::draw(renderer);
                panel->setPosition(pos);
        }
        else
        {
                ListBox::draw(renderer);
        }
}

void Chat::activateEvent(bool active)
{
        if (active)
        {
                this->setScrollable(true);
        }
        else
        {
                this->setScrollable(false);
        }
}

void Chat::touchPopEvent()
{
        if (pUI->playertablist()->visible()) return;

        pUI->keyboard()->show(this);
}

bool ProcessClientCommands(const std::string& input)
{
        if (input.empty() || input[0] != '/') return false;

        std::stringstream ss(input);
        std::string cmd;
        ss >> cmd;

        std::transform(cmd.begin(), cmd.end(), cmd.begin(), ::tolower);

        // The local command index belongs to offline single-player only.
        // Intercept it before Lua dispatch so online mode cannot handle or
        // forward /k to a server.
        if (cmd == "/k" && !g_bOfflineMode) {
                if (pUI && pUI->chat())
                        pUI->chat()->addDebugMessage("{FFAA33}/k yalnız offline modda işləyir.");
                return true;
        }

        // ===== Lua =====
        {
                std::string luaArgs;
                std::getline(ss, luaArgs);
                size_t lp = luaArgs.find_first_not_of(" \t");
                luaArgs = (lp == std::string::npos) ? "" : luaArgs.substr(lp);

                if (LuaManager::OnCommand(cmd, luaArgs)) return true;

                // stream-i basa qaytar ki, asagidaki C++ komandalari duzgun isleye
                ss.clear();
                ss.str(input);
                ss >> cmd;
                std::transform(cmd.begin(), cmd.end(), cmd.begin(), ::tolower);
        }
        // ===============

        if (cmd == "/radar") {   // FAR_RGB_PATCH
                g_bHideMinimap = !g_bHideMinimap;
                pUI->chat()->addDebugMessage(
                    "{00FF00}Minimap: %s",
                    g_bHideMinimap ? "gizli" : "aciq"
                );
                return true;
        }

        if (cmd == "/gizle") {
                g_bHideAllUI = !g_bHideAllUI;
                if (!g_bHideAllUI) {
                        pUI->chat()->addDebugMessage("{00FF00}Arayuz aktiv edildi.");
                }
                return true;
        }

        if (cmd == "/mm") {   // MM_NO_VEHICLE_PATCH: artiq masinsiz da acilir
                g_bShowHandlingDlg = !g_bShowHandlingDlg;
                return true;
        }

        if (g_bOfflineMode && cmd == "/k") {
                if (pUI && pUI->dialog()) {
                        const std::string commands =
                                "/k  — bütün komandalar\n"
                                "/v [400-611]  — maşın yarat\n"
                                "/skin [0-311]  — görünüş dəyiş\n"
                                "/silah [0-46]  — silah ver; 0 = təmizlə\n"
                                "/hava [0-45]  — hava\n"
                                "/vaxt [0-23] [0-59]  — saat\n"
                                "/ulduz [0-6]  — axtarış səviyyəsi\n"
                                "/mm  — handling redaktoru\n"
                                "/strobe [0-4]  — işıq rejimi\n"
                                "/tp  — xəritədə seçilmiş nöqtəyə keç\n"
                                "/radar  — minimapı göstər/gizlət\n"
                                "/gizle  — interfeysi göstər/gizlət\n"
                                "/far [r] [g] [b]  — far rəngi\n"
                                "/sinyal [sol|sag|avariya|off]  — dönmə siqnalları\n"
                                "/sinyalayar [ters|korona|lampa]  — siqnal ayarları\n"
                                "/suret [maks_suret]  — maksimum sürət\n"
                                "/manevr [bucaq]  — sükan bucağı\n"
                                "/tormoz [guc]  — əyləc gücü";
                        pUI->dialog()->showLocal(
                                DialogStyle::MSGBOX, "KOMANDALAR", commands, "BAĞLA");
                }
                return true;
        }

        // Offline single-player commands. They operate on GTA's native local
        // player/world and never require a server or CNetGame.
        if (g_bOfflineMode && (cmd == "/silah" || cmd == "/hava" ||
            cmd == "/vaxt" || cmd == "/v" || cmd == "/ulduz" ||
            cmd == "/skin" || cmd == "/strobe" || cmd == "/tp"))
        {
                CPlayerPed* player = pGame ? pGame->FindPlayerPed() : nullptr;
                if (!player || !player->m_pPed) {
                        pUI->chat()->addDebugMessage("{FF5555}Oyunçu hələ hazır deyil.");
                        return true;
                }

                int id = -1;
                if (cmd == "/silah") {
                        if (!(ss >> id) || id < 0 || id > 46) {
                                pUI->chat()->addDebugMessage("{FF5555}İstifadə: /silah [0-46]");
                                return true;
                        }
                        if (id == 0) {
                                player->ClearWeapons();
                                pUI->chat()->addDebugMessage("{00FF00}Silahlar təmizləndi.");
                                return true;
                        }

                        // CPedGTA::GiveWeapon loads the right weapon model and
                        // calls GTA's SetCurrentWeapon. Do not overwrite the
                        // native active slot manually; it is not one-to-one with
                        // the SA-MP command's old slot table.
                        // CPedGTA::GiveWeapon loads and selects the weapon natively.
                        // Do not rebuild the ped hierarchy again from the command handler.
                        player->GiveWeapon(id, 9999);
                        if (!player->FindWeaponSlot(static_cast<uint8_t>(id))) {
                                pUI->chat()->addDebugMessage("{FF5555}Silah %d verilmədi. Model yüklənmədi və ya native silah əməliyyatı uğursuz oldu.", id);
                                return true;
                        }
                        pUI->chat()->addDebugMessage("{00FF00}Silah %d verildi. Sursat: 9,999", id);
                        return true;
                }

                if (cmd == "/hava") {
                        if (!(ss >> id) || id < 0 || id > 45) {
                                pUI->chat()->addDebugMessage("{FF5555}İstifadə: /hava [0-45]");
                                return true;
                        }
                        pGame->SetWorldWeather(id);
                        pUI->chat()->addDebugMessage("{00FF00}Hava rejimi: %d", id);
                        return true;
                }

                if (cmd == "/vaxt") {
                        int hour = -1, minute = 0;
                        if (!(ss >> hour) || hour < 0 || hour > 23) {
                                pUI->chat()->addDebugMessage("{FF5555}İstifadə: /vaxt [0-23] [0-59]");
                                return true;
                        }
                        if (ss >> minute) {
                                if (minute < 0 || minute > 59) {
                                        pUI->chat()->addDebugMessage("{FF5555}Dəqiqə 0-59 olmalıdır.");
                                        return true;
                                }
                        }
                        pGame->SetWorldTime(hour, minute);
                        pUI->chat()->addDebugMessage("{00FF00}Vaxt %02d:%02d edildi.", hour, minute);
                        return true;
                }

                if (cmd == "/skin") {
                        if (!(ss >> id) || id < 0 || id > 311) {
                                pUI->chat()->addDebugMessage("{FF5555}İstifadə: /skin [0-311]");
                                return true;
                        }
                        player->SetModelIndex((uint32_t)id);
                        if (!player->m_pPed || player->m_pPed->m_nModelIndex != static_cast<uint16_t>(id)) {
                                pUI->chat()->addDebugMessage("{FF5555}Skin %d tətbiq olunmadı. Model yüklənmədi və ya native dəyişiklik uğursuz oldu.", id);
                                return true;
                        }
                        pUI->chat()->addDebugMessage("{00FF00}Skin ID %d tətbiq edildi.", id);
                        return true;
                }

                if (cmd == "/strobe") {
                        if (!(ss >> id) || id < 0 || id > 4) {
                                pUI->chat()->addDebugMessage("{FF5555}İstifadə: /strobe [0-4] (0=off, 1-4=rejim)");
                                return true;
                        }
                        CVehicleGTA* veh = player->m_pPed->pVehicle;
                        if (!veh) {
                                pUI->chat()->addDebugMessage("{FF5555}Strob üçün maşında olmalısan.");
                                return true;
                        }
                        VehControls::SetStrobe(veh, (uint8_t)id);
                        const char* labels[] = {"Sönülü", "Ön qırmızı/mavi", "Diaqonal", "İkiqat impuls", "Dörd nöqtəli chase"};
                        pUI->chat()->addDebugMessage("{00FF00}Strob: %s", labels[id]);
                        return true;
                }

                if (cmd == "/tp") {
                        // CRadar::ms_RadarTrace is a pointer exported by libGTASA.
                        // Resolve it dynamically: Android builds do not share the PC
                        // Plugin-SDK static address.
                        void* sym = dlsym(RTLD_DEFAULT, "_ZN6CRadar13ms_RadarTraceE");
                        if (!sym) {
                                void* gta = dlopen("libGTASA.so", RTLD_NOW | RTLD_NOLOAD);
                                if (gta) sym = dlsym(gta, "_ZN6CRadar13ms_RadarTraceE");
                        }
                        // ms_RadarTrace is an exported static array, not a
                        // pointer variable. dlsym already returns the array's
                        // address; dereferencing it interprets trace bytes as a
                        // pointer and can crash before the waypoint scan.
                        uint8_t* traces = static_cast<uint8_t*>(sym);
                        if (!traces) {
                                pUI->chat()->addDebugMessage("{FF5555}Xəritə waypoint məlumatı tapılmadı.");
                                return true;
                        }

                        bool found = false;
                        float wx = 0.0f, wy = 0.0f, wz = 0.0f;
                        for (int n = 0; n < 175; ++n) {
                                uint8_t* trace = traces + (size_t)n * 0x28;
                                const uint8_t sprite = trace[0x24];
                                const uint8_t state = trace[0x25];
                                // m_nBlipType occupies the upper nibble of
                                // the flags byte at 0x25 (same byte as m_bInUse).
                                const uint8_t type = trace[0x25] >> 4;
                                if ((state & 0x02) == 0 || type != 4 || sprite != 41)
                                        continue;
                                const float* pos = reinterpret_cast<const float*>(trace + 0x08);
                                if (!std::isfinite(pos[0]) || !std::isfinite(pos[1]) ||
                                    !std::isfinite(pos[2]) || std::fabs(pos[0]) > 3000.0f ||
                                    std::fabs(pos[1]) > 3000.0f)
                                        continue;
                                wx = pos[0]; wy = pos[1]; wz = pos[2];
                                found = true;
                                break;
                        }

                        if (!found) {
                                pUI->chat()->addDebugMessage("{FFAA33}Xəritədə əvvəlcə waypoint (işarə) qoy.");
                                return true;
                        }

                        player->ExitCurrentVehicle();
                        pGame->RefreshStreamingAt(wx, wy);
                        const float ground = pGame->FindGroundZForCoord(wx, wy, 1000.0f);
                        if (std::isfinite(ground) && ground > -100.0f && ground < 2000.0f)
                                wz = ground + 1.0f;
                        else
                                wz += 1.0f;

                        player->m_pPed->SetPosn(wx, wy, wz);
                        pGame->RefreshStreamingAt(wx, wy);
                        pUI->chat()->addDebugMessage("{00FF00}Waypoint-ə teleport edildi.");
                        return true;
                }

                if (cmd == "/ulduz") {
                        if (!(ss >> id) || id < 0 || id > 6) {
                                pUI->chat()->addDebugMessage("{FF5555}İstifadə: /ulduz [0-6]");
                                return true;
                        }
                        const int playerIndex = CWorld::PlayerInFocus;
                        if (playerIndex < 0 || playerIndex >= 1004) {
                                pUI->chat()->addDebugMessage("{FF5555}Aktiv oyunçu yuvası etibarsızdır.");
                                return true;
                        }
                        void* wanted = reinterpret_cast<void*>(
                            CWorld::Players[playerIndex].PlayerPedData.m_pWanted);
                        if (!wanted) {
                                pUI->chat()->addDebugMessage("{FF5555}Wanted sistemi hələ hazır deyil.");
                                return true;
                        }

                        using SetWantedLevelFn = void (*)(void*, int);
                        SetWantedLevelFn setWanted = reinterpret_cast<SetWantedLevelFn>(
                            dlsym(RTLD_DEFAULT, "_ZN7CWanted14SetWantedLevelEi"));
                        if (!setWanted) {
                                void* gta = dlopen("libGTASA.so", RTLD_NOW | RTLD_NOLOAD);
                                if (gta) setWanted = reinterpret_cast<SetWantedLevelFn>(
                                    dlsym(gta, "_ZN7CWanted14SetWantedLevelEi"));
                        }
                        // Never write guessed offsets into CWanted: its layout is
                        // build/ABI dependent and a wrong offset corrupts game memory.
                        if (!setWanted) {
                                pUI->chat()->addDebugMessage("{FF5555}Wanted funksiyası tapılmadı; təhlükəsizlik üçün dəyişiklik edilmədi.");
                                return true;
                        }
                        pGame->SetMaxWantedLevel(6);   // ULDUZ_FIX: evvelce limiti ac
                        setWanted(wanted, id);
                        pUI->chat()->addDebugMessage("{00FF00}Axtarış ulduzu: %d", id);
                        return true;
                }

                if (cmd == "/v") {
                        if (!(ss >> id) || id < 400 || id > 611) {
                                pUI->chat()->addDebugMessage("{FF5555}İstifadə: /v [400-611] — GTA maşın ID-si");
                                return true;
                        }
                        static std::vector<CVehicle*> offlineVehicles;
                        if (offlineVehicles.size() >= 48) {
                                pUI->chat()->addDebugMessage("{FF5555}48 maşın limiti dolub. Oyunu yenidən başlat.");
                                return true;
                        }
                        CBaseModelInfo* modelInfo = CModelInfo::GetModelInfo(id);
                        if (!modelInfo || !modelInfo->AsVehicleModelInfoPtr()) {
                                pUI->chat()->addDebugMessage("{FF5555}Bu ID avtomobil modeli deyil.");
                                return true;
                        }
                        const RwMatrix matrix = player->m_pPed->GetMatrix().ToRwMatrix();
                        const float x = matrix.pos.x + matrix.at.x * 6.0f;
                        const float y = matrix.pos.y + matrix.at.y * 6.0f;
                        const float heading = player->m_pPed->m_fCurrentRotation;
                        float z = matrix.pos.z + 0.75f;
                        const float ground = pGame->FindGroundZForCoord(x, y, matrix.pos.z + 8.0f);
                        if (std::isfinite(ground) && ground > -100.0f &&
                            std::fabs(ground - matrix.pos.z) < 20.0f)
                                z = ground + 0.75f;
                        if (!std::isfinite(x) || !std::isfinite(y) ||
                            !std::isfinite(z) || !std::isfinite(heading)) {
                                FLog("[OfflineVehicle] invalid spawn transform: model=%d pos=(%.2f, %.2f, %.2f) heading=%.2f",
                                     id, x, y, z, heading);
                                pUI->chat()->addDebugMessage("{FF5555}Maşın yaratmaq mümkün olmadı: mövqe etibarsızdır.");
                                return true;
                        }

                        FLog("[OfflineVehicle] request model=%d pos=(%.2f, %.2f, %.2f) heading=%.2f",
                             id, x, y, z, heading);
                        pGame->RefreshStreamingAt(x, y);
                        CVehicle* vehicle = nullptr;
                        try {
                                // Use the typed CVehicle wrapper rather than a raw
                                // CCarCtrl address that varies between libGTASA builds.
                                // This runs on GTA's main thread via keyboardEvent().
                                FLog("[OfflineVehicle] calling CGame::NewVehicle model=%d", id);
                                vehicle = pGame->NewVehicle(id, x, y, z, heading, false);
                                FLog("[OfflineVehicle] NewVehicle returned wrapper=%p gta=%p",
                                     (void*)vehicle,
                                     (void*)(vehicle ? vehicle->m_pVehicle : nullptr));
                        } catch (...) {
                                FLog("[OfflineVehicle] CGame::NewVehicle threw for model=%d", id);
                                vehicle = nullptr;
                        }
                        if (!vehicle || !vehicle->m_pVehicle) {
                                pUI->chat()->addDebugMessage("{FF5555}Maşın yaradılmadı. Model yüklənmədi və ya oyun hələ hazır deyil.");
                                return true;
                        }

                        // CVehicle's constructor already sets the requested angle
                        // and position. Avoid a second native vehicle mutation here.
                        offlineVehicles.push_back(vehicle);
                        FLog("[OfflineVehicle] model=%d stored successfully (count=%zu)",
                             id, offlineVehicles.size());
                        pUI->chat()->addDebugMessage(
                                "{00FF00}Maşın %d yaradıldı. Yaxınlaşıb normal qaydada min.", id);
                        return true;
                }
        }

        if (cmd == "/sinyalayar")
        {
                std::string a;
                ss >> a;
                std::transform(a.begin(), a.end(), a.begin(), ::tolower);
                if (a == "ters") {
                        VehControls::g_sigSwapSides = !VehControls::g_sigSwapSides;
                        pUI->chat()->addDebugMessage("{00FF00}Sinyal terefleri: %s", VehControls::g_sigSwapSides ? "TERS" : "normal");
                } else if (a == "lampa") {
                        VehControls::g_sigLamp = !VehControls::g_sigLamp;
                        pUI->chat()->addDebugMessage("{00FF00}Sinyal lampa parildamasi: %s", VehControls::g_sigLamp ? "aciq" : "bagli");
                } else if (a == "korona") {
                        VehControls::g_sigCorona = !VehControls::g_sigCorona;
                        pUI->chat()->addDebugMessage("{00FF00}Sinyal koronasi: %s", VehControls::g_sigCorona ? "aciq" : "bagli");
                } else {
                        pUI->chat()->addDebugMessage("{FF0000}Istifade: /sinyalayar [ters|korona|lampa]");
                }
                return true;
        }

        if (cmd == "/sinyal")
        {
                CPlayerPed* pLocalPlayer = pGame ? pGame->FindPlayerPed() : nullptr;
                if (!pLocalPlayer || !pLocalPlayer->IsInVehicle()) {
                        pUI->chat()->addDebugMessage("{FF0000}Xeta: Avtomobilde deyilsiniz!");
                        return true;
                }

                CVehicleGTA* gtaVeh = pLocalPlayer->m_pPed ? pLocalPlayer->m_pPed->pVehicle : nullptr;
                if (!gtaVeh) {
                        pUI->chat()->addDebugMessage("{FF0000}Avtomobil tapılmadı!");
                        return true;
                }

                std::string arg;
                ss >> arg;
                std::transform(arg.begin(), arg.end(), arg.begin(), ::tolower);

                int mode = -1;
                if (arg == "sol")                          mode = VEH_SIGNAL_LEFT;
                else if (arg == "sag")                     mode = VEH_SIGNAL_RIGHT;
                else if (arg == "avariya")                 mode = VEH_SIGNAL_HAZARD;
                else if (arg == "off" || arg == "0")       mode = VEH_SIGNAL_OFF;

                if (mode < 0) {
                        pUI->chat()->addDebugMessage("{FF0000}Istifade: /sinyal [sol|sag|avariya|off]");
                        return true;
                }

                VehControls::SetSignal(gtaVeh, (uint8_t)mode);
                pUI->chat()->addDebugMessage("{00FF00}Sinyal: %s", arg.c_str());
                return true;
        }

        if (cmd == "/far")
        {
                CPlayerPed* pLocalPlayer =
                    pGame ? pGame->FindPlayerPed() : nullptr;

                if (!pLocalPlayer || !pLocalPlayer->IsInVehicle()) {
                        pUI->chat()->addDebugMessage(
                            "{FF0000}Xeta: Avtomobilde deyilsiniz!"
                        );
                        return true;
                }

                CVehicleGTA* gtaVeh = pLocalPlayer->m_pPed ? pLocalPlayer->m_pPed->pVehicle : nullptr;
                if (!gtaVeh) {
                        pUI->chat()->addDebugMessage("{FF0000}Avtomobil tapılmadı!");
                        return true;
                }

                std::string a1;
                ss >> a1;

                std::transform(
                    a1.begin(), a1.end(),
                    a1.begin(), ::tolower
                );

                if (a1 == "off" || a1 == "0" || a1 == "standart") {
                        CCoronas::ClearHeadlightRGB(gtaVeh);

                        pUI->chat()->addDebugMessage(
                            "{00FF00}Far rengi standarta qaytarildi."
                        );

                        return true;
                }

                int fr = -1, fg = -1, fb = -1;

                if (a1.size() == 7 && a1[0] == '#') {
                        const unsigned long hv =
                            strtoul(a1.c_str() + 1, nullptr, 16);

                        fr = (int)((hv >> 16) & 255);
                        fg = (int)((hv >> 8) & 255);
                        fb = (int)(hv & 255);

                } else if (!a1.empty()) {
                        std::string a2, a3;

                        ss >> a2 >> a3;

                        if (!a2.empty() && !a3.empty()) {
                                fr = atoi(a1.c_str());
                                fg = atoi(a2.c_str());
                                fb = atoi(a3.c_str());
                        }
                }

                if (fr < 0 || fg < 0 || fb < 0 ||
                    fr > 255 || fg > 255 || fb > 255) {

                        pUI->chat()->addDebugMessage(
                            "{FF0000}Istifade: "
                            "/far R G B (0-255) ve ya "
                            "/far #RRGGBB ve ya /far off"
                        );

                        return true;
                }

                CCoronas::SetHeadlightRGB(
                    gtaVeh,
                    (uint8_t)fr,
                    (uint8_t)fg,
                    (uint8_t)fb
                );

                pUI->chat()->addDebugMessage(
                    "{00FF00}Far rengi: #%02X%02X%02X",
                    fr, fg, fb
                );

                return true;
        }

        if (cmd == "/suret" || cmd == "/manevr" || cmd == "/tormoz")
        {
                CPlayerPed* pLocalPlayer = pGame ? pGame->FindPlayerPed() : nullptr;
                if (!pLocalPlayer || !pLocalPlayer->IsInVehicle()) {
                        pUI->chat()->addDebugMessage("{FF0000}Xeta: Avtomobilde deyilsiniz!");
                        return true;
                }

                CVehicle* pVeh = nullptr;
                if (pNetGame && pNetGame->GetVehiclePool() && pLocalPlayer->m_pPed) {
                        CVehiclePool* pPool = pNetGame->GetVehiclePool();
                        VEHICLEID vehID = pPool->FindIDFromGtaPtr(pLocalPlayer->m_pPed->pVehicle);
                        if (vehID != INVALID_VEHICLE_ID) pVeh = pPool->GetAt(vehID);
                } else if (g_bOfflineMode && pLocalPlayer->m_pPed && pLocalPlayer->m_pPed->pVehicle) {
                        static CVehicle proxy;
                        proxy.m_pVehicle = pLocalPlayer->m_pPed->pVehicle;
                        proxy.m_pTrailer = nullptr;
                        proxy.m_dwGTAId = 0;
                        proxy.m_bNonOwningProxy = true;
                        pVeh = &proxy;
                }

                if (!pVeh) {
                        pUI->chat()->addDebugMessage("{FF0000}Avtomobil tapilmadi!");
                        return true;
                }

                float val = 0.0f;
                int intVal = 0;

                if (cmd == "/suret") {
                        if (!(ss >> val)) {
                                pUI->chat()->addDebugMessage("{FF0000}Istifade: /suret [maks_suret]");
                                return true;
                        }
                        pVeh->SetMaxSpeed(val);
                        pUI->chat()->addDebugMessage("{00FF00}Maksimum suret deyisdirildi: %.1f", val);
                }
                else if (cmd == "/manevr") {
                        if (!(ss >> val)) {
                                pUI->chat()->addDebugMessage("{FF0000}Istifade: /manevr [donme_bucagi]");
                                return true;
                        }
                        pVeh->SetSteeringAngle(val);
                        pUI->chat()->addDebugMessage("{00FF00}Manevr bucagi deyisdirildi: %.1f", val);
                }
                else if (cmd == "/tormoz") {
                        if (!(ss >> val)) {
                                pUI->chat()->addDebugMessage("{FF0000}Istifade: /tormoz [guc]");
                                return true;
                        }
                        pVeh->SetBrakePower(val);
                        pUI->chat()->addDebugMessage("{00FF00}Tormoz gucu deyisdirildi: %.1f", val);
                }

                return true;
        }

        return false;
}

void Chat::keyboardEvent(const std::string& input)
{
        if (input.empty()) return;

        if (g_bOfflineMode && !input.empty() && input[0] == '/') {
                std::stringstream commandStream(input);
                std::string command;
                commandStream >> command;
                std::transform(command.begin(), command.end(), command.begin(), ::tolower);
                if (command == "/skin" || command == "/silah" || command == "/v" ||
                    command == "/hava" || command == "/vaxt" || command == "/ulduz" ||
                    command == "/strobe" || command == "/tp" ||
                    command == "/far" || command == "/sinyal" || command == "/sinyalayar" ||
                    command == "/suret" || command == "/manevr" || command == "/tormoz") {
                        // Offline commands that touch GTA state must run on the game thread.
                        CGame::PostToMainThread([input]() { ProcessClientCommands(input); });
                        return;
                }
        }
        if (ProcessClientCommands(input)) return;

        if (pNetGame) {
                const std::string wire = ChatEncode(input);
                if (input[0] == '/') pNetGame->SendChatCommand(wire.c_str());
                else pNetGame->SendChatMessage(wire.c_str());
        } else if (g_bOfflineMode && input[0] == '/') {
                pUI->chat()->addDebugMessage("{FFAA33}Offline: bu komanda tanınmadı.");
        }
}

// AZ_PATCH4

// MM2_V2: /cam, /dump, /nomre silindi
