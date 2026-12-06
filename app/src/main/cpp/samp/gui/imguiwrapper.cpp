#include "../main.h"
#include "imguiwrapper.h"
#include "uisettings.h"
#include <unistd.h>
#include <dirent.h>
#include <vector>
#include <string>
#include <algorithm>

#include "../game/game.h"
#include "../net/netgame.h"

// voice
#include "../voice_new/MicroIcon.h"
#include "../voice_new/SpeakerList.h"
#include "../voice_new/include/util/Render.h"


extern UI* pUI;
extern CNetGame* pNetGame;


ImGuiWrapper::ImGuiWrapper(const ImVec2& display_size, const std::string& font_path)
{
	m_displaySize = display_size;
	m_renderer = 0;
	m_fontRaster = nullptr;
	m_fontPath = font_path;

	m_vertexBuffer = nullptr;
	m_vertexBufferSize = 10000;
}

ImGuiWrapper::~ImGuiWrapper()
{
	shutdown();
}

// ===== EMOJI_ASSETS: real Twemoji PNGs packed into ImGui's glyph atlas =====
#include <cstdio>
#include <cstring>
#include "../game/RW/RenderWare.h"

namespace EmojiAssets
{
    static int s_rect[72];
    static int s_size = 0;
    static const char* const s_files[72] = {
        "emoji_00.png",
        "emoji_01.png",
        "emoji_02.png",
        "emoji_03.png",
        "emoji_04.png",
        "emoji_05.png",
        "emoji_06.png",
        "emoji_07.png",
        "emoji_08.png",
        "emoji_09.png",
        "emoji_10.png",
        "emoji_11.png",
        "emoji_12.png",
        "emoji_13.png",
        "emoji_14.png",
        "emoji_15.png",
        "emoji_16.png",
        "emoji_17.png",
        "emoji_18.png",
        "emoji_19.png",
        "emoji_20.png",
        "emoji_21.png",
        "emoji_22.png",
        "emoji_23.png",
        "emoji_24.png",
        "emoji_25.png",
        "emoji_26.png",
        "emoji_27.png",
        "emoji_28.png",
        "emoji_29.png",
        "emoji_30.png",
        "emoji_31.png",
        "emoji_32.png",
        "emoji_33.png",
        "emoji_34.png",
        "emoji_35.png",
        "emoji_36.png",
        "emoji_37.png",
        "emoji_38.png",
        "emoji_39.png",
        "emoji_40.png",
        "emoji_41.png",
        "emoji_42.png",
        "emoji_43.png",
        "emoji_44.png",
        "emoji_45.png",
        "emoji_46.png",
        "emoji_47.png",
        "emoji_48.png",
        "emoji_49.png",
        "emoji_50.png",
        "emoji_51.png",
        "emoji_52.png",
        "emoji_53.png",
        "emoji_54.png",
        "emoji_55.png",
        "emoji_56.png",
        "emoji_57.png",
        "emoji_58.png",
        "emoji_59.png",
        "emoji_60.png",
        "emoji_61.png",
        "emoji_62.png",
        "emoji_63.png",
        "emoji_64.png",
        "emoji_65.png",
        "emoji_66.png",
        "emoji_67.png",
        "emoji_68.png",
        "emoji_69.png",
        "emoji_70.png",
        "emoji_71.png"
    };
}

void Emoji_Register(ImFontAtlas* atlas, ImFont* font, int size)
{
    if (!atlas || !font) return;
    EmojiAssets::s_size = size;
    for (int i = 0; i < 72; ++i) {
        EmojiAssets::s_rect[i] = atlas->AddCustomRectFontGlyph(
            font, (ImWchar)(0xE000 + i), size, size,
            (float)size + 1.0f, ImVec2(0.0f, (float)size * 0.08f));
    }
}

void Emoji_Fill(ImFontAtlas* atlas)
{
    if (!atlas) {
        FLog("Emoji atlas unavailable");
        return;
    }
    if (!g_pszStorage) {
        FLog("Emoji loading skipped: native storage path is unset");
        return;
    }
    if ((!RtPNGImageRead && !RwImageRead) || !RwImageDestroy) {
        FLog("Emoji loading skipped: RenderWare image readers are unavailable");
        return;
    }
    if (EmojiAssets::s_size <= 0) {
        FLog("Emoji loading skipped: invalid glyph size");
        return;
    }

    unsigned char* atlasPixels = nullptr;
    int atlasW = 0, atlasH = 0;
    atlas->GetTexDataAsRGBA32(&atlasPixels, &atlasW, &atlasH);
    if (!atlasPixels || atlasW <= 0 || atlasH <= 0) return;

    const int size = EmojiAssets::s_size;
    char path[512];
    for (int i = 0; i < 72; ++i) {
        const ImFontAtlas::CustomRect* rect =
            atlas->GetCustomRectByIndex(EmojiAssets::s_rect[i]);
        if (!rect || !rect->IsPacked()) {
            FLog("Emoji glyph rectangle %d was not packed", i);
            continue;
        }

        snprintf(path, sizeof(path), "%sSAMP/emoji/%s",
            g_pszStorage, EmojiAssets::s_files[i]);
        RwImage* image = RtPNGImageRead ? RtPNGImageRead(path) : nullptr;
        // Fall back to the generic RW image reader if the PNG plugin export is absent.
        if (!image && RwImageRead) image = RwImageRead(path);
        if (!image || !image->cpPixels || image->width <= 0 ||
            image->height <= 0 || image->depth != 32 || image->stride < image->width * 4) {
            if (image) RwImageDestroy(image);
            FLog("Emoji asset unavailable or unsupported: %s", path);
            continue;
        }

        for (int y = 0; y < size; ++y) {
            const int sy = (y * image->height) / size;
            const unsigned char* srcRow = image->cpPixels + sy * image->stride;
            for (int x = 0; x < size; ++x) {
                const int sx = (x * image->width) / size;
                const unsigned char* src = srcRow + sx * 4;
                const size_t dst = (size_t)(rect->Y + y) * (size_t)atlasW +
                    (size_t)(rect->X + x);
                const unsigned int pixel = (unsigned int)src[0] |
                    ((unsigned int)src[1] << 8) |
                    ((unsigned int)src[2] << 16) |
                    ((unsigned int)src[3] << 24);
                ((unsigned int*)atlasPixels)[dst] = pixel;
                if (atlas->TexPixelsAlpha8)
                    atlas->TexPixelsAlpha8[dst] = src[3];
            }
        }
        RwImageDestroy(image);
        if (i == 0 || i == 71) FLog("Emoji PNG loaded: %s", path);
    }
}

bool ImGuiWrapper::initialize()
{
	Log::traceLastFunc("ImGuiWrapper::initialize");

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = m_displaySize;
	io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

	Log::addParameter("Loading font: %s", m_fontPath.c_str());
	ImFontConfig fontCfg;
	fontCfg.GlyphExtraSpacing.x = UISettings::outlineSize();

	static const ImWchar ranges[] =
    {
        0x0020, 0x00FF, // Basic Latin + Latin Supplement
        0x0100, 0x017F, // Latin Extended-A (Azərbaycan hərfləri: ç, ğ, ı, ö, ş, ü)
        0x0180, 0x024F, // Latin Extended-B (U+018F = Ə)
        0x0250, 0x02AF, // IPA Extensions (Kiçik 'ə' hərfi üçün)
        0x0400, 0x04FF, // Cyrillic + Cyrillic Supplement
		0x0E00, 0x0E7F, // Thai
        0x2DE0, 0x2DFF, // Cyrillic Extended-A
        0xA640, 0xA69F, // Cyrillic Extended-B
        0xF020, 0xF0FF,
		0
    };
	
	ImFont* font = io.Fonts->AddFontFromFileTTF(m_fontPath.c_str(),
		UISettings::fontSize(), &fontCfg, ranges);

	if (font == nullptr)
	{
		Log::addParameter("font", font);
		return false;
	}

	// ---- AZ_FALLBACK_FONT v2 (AZ_PATCH3) ----
	// Ə (U+018F) / ə (U+0259): sistem fontlarinin HAMISINDAN (4-e qeder) birlesdirilir.
	// Glyph olmayan font sadece kecilir, oldugu font ise doldurur.
	{
		static const ImWchar azRanges[] = { 0x018F, 0x018F, 0x0259, 0x0259, 0 };
		std::vector<std::string> cands;
		static const char* kFixed[] = {
			"/system/fonts/Roboto-Regular.ttf", "/system/fonts/RobotoStatic-Regular.ttf",
			"/system/fonts/NotoSans-Regular.ttf", "/system/fonts/DroidSans.ttf",
			"/system/fonts/DejaVuSans.ttf", "/system/fonts/Arial.ttf", nullptr
		};
		for (int i = 0; kFixed[i]; i++) cands.push_back(kFixed[i]);

		if (DIR* d = opendir("/system/fonts"))
		{
			while (dirent* e = readdir(d))
			{
				std::string n = e->d_name;
				if (n.size() < 5) continue;
				std::string ext = n.substr(n.size() - 4);
				if (ext != ".ttf" && ext != ".otf") continue;
				if (n.find("Roboto") == std::string::npos && n.find("NotoSans-") == std::string::npos &&
					n.find("DejaVu") == std::string::npos) continue;
				if (n.find("Mono") != std::string::npos || n.find("Condensed") != std::string::npos ||
					n.find("Italic") != std::string::npos) continue;
				cands.push_back("/system/fonts/" + n);
			}
			closedir(d);
		}

		std::vector<std::string> done;
		int merged = 0;
		for (const std::string& path : cands)
		{
			if (merged >= 4) break;
			if (std::find(done.begin(), done.end(), path) != done.end()) continue;
			done.push_back(path);
			if (access(path.c_str(), R_OK) != 0) continue;

			ImFontConfig azCfg;
			azCfg.MergeMode = true;
			azCfg.PixelSnapH = true;
			azCfg.GlyphExtraSpacing.x = UISettings::outlineSize();

			if (io.Fonts->AddFontFromFileTTF(path.c_str(), UISettings::fontSize(), &azCfg, azRanges))
			{
				Log::addParameter("AZ fallback font: %s", path.c_str());
				merged++;
			}
		}
	}


	// NICKFONT_V4: oyuncu adi ucun oz fontun. Font qovlugunda nick.ttf (ve ya nick.otf) varsa istifade olunur.
	{
		extern ImFont* g_pNickFont;
		g_pNickFont = nullptr;
		std::string nfDir = m_fontPath;
		const size_t nfSlash = nfDir.find_last_of('/');
		nfDir = (nfSlash == std::string::npos) ? std::string("") : nfDir.substr(0, nfSlash + 1);

		static const ImWchar nickRanges[] =
		{
			0x0020, 0x00FF,
			0x0100, 0x017F,   // c g i o s u
			0x018F, 0x018F,   // Ə
			0x0259, 0x0259,   // ə
			0x0400, 0x04FF,
			0
		};
		static const char* nickNames[] = { "nick.ttf", "nick.otf", "Nick.ttf", "Nick.otf", "NICK.TTF", "NICK.OTF" };
		for (const char* nm : nickNames)
		{
			const std::string np = nfDir + nm;
			if (access(np.c_str(), R_OK) != 0) continue;
			ImFontConfig nc;
			nc.PixelSnapH = true;
			g_pNickFont = io.Fonts->AddFontFromFileTTF(np.c_str(), UISettings::fontSize(), &nc, nickRanges);
			if (g_pNickFont) { Log::addParameter("Nick font: %s", np.c_str()); break; }
		}
	}

	// PLATEFONT_V7: DIN 1451 (assets/Fonts/plate.ttf -> <storage>/SAMP/plate/plate.ttf) nomre lovhesi ucun
	{
		extern ImFont* g_pPlateFont;
		extern char* g_pszStorage;
		g_pPlateFont = nullptr;
		if (true)   // PLATE_V8
		{
			extern std::string PlateFindFile(const char*);
			const std::string plateP = PlateFindFile("plate/plate.ttf");
			if (access(plateP.c_str(), R_OK) == 0)
			{
				static const ImWchar plateRanges[] = { 0x0020, 0x0020, 0x0030, 0x0039, 0x0041, 0x005A, 0 };
				ImFontConfig pc;
				pc.PixelSnapH = true;
				g_pPlateFont = io.Fonts->AddFontFromFileTTF(plateP.c_str(), 128.0f, &pc, plateRanges);
				if (g_pPlateFont) Log::addParameter("Plate font: %s", plateP.c_str());
			}
		}
	}

	// EMOJI_V5: vektor emoji glifleri
	{
		extern void Emoji_Register(ImFontAtlas* atlas, ImFont* font, int size);
		extern void Emoji_Fill(ImFontAtlas* atlas);
		int es = (int)UISettings::fontSize();
		if (es < 24) es = 24;
		if (es > 64) es = 64;
		Emoji_Register(io.Fonts, font, es);
		Emoji_Fill(io.Fonts);
	}

	createFontTexture();

	m_renderer = new ImGuiRenderer(ImGui::GetBackgroundDrawList(), font);

	// voice 
	/*for (const auto& deviceInitCallback : Render::deviceInitCallbacks) {
		if (deviceInitCallback != nullptr) {
			deviceInitCallback();
		}
	}*/

	return true;
}

void ImGuiWrapper::render()
{
	ImGui::NewFrame();


	// voice
	/*if (pNetGame) {

		if (pUI->dialog()->visible() || pUI->playertablist()->visible() || pNetGame->GetTextDrawPool()->GetState()) {
			SpeakerList::Hide();
			MicroIcon::Hide();
		}
		else if (MicroIcon::hasShowed) {
			SpeakerList::Show();
			MicroIcon::Show();
		}

		for (const auto& renderCallback : Render::renderCallbacks) {
			if (renderCallback != nullptr) {
				renderCallback();
			}
		}
	}*/

	drawList();
	ImGui::EndFrame();
	ImGui::Render();
	renderDrawData(ImGui::GetDrawData());
}

void ImGuiWrapper::shutdown()
{
	Log::traceLastFunc("ImGuiWrapper::shutdown");

	// voice
	/*for (const auto& deviceFreeCallback : Render::deviceFreeCallbacks) {
		if (deviceFreeCallback != nullptr) {
			deviceFreeCallback();
		}
	}*/

	destroyFontTexture();
}

void ImGuiWrapper::setupRenderState(ImDrawData* draw_data)
{
	RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void*)0);
	RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void*)0);
	RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void*)1);
	RwRenderStateSet(rwRENDERSTATESRCBLEND, (void*)rwBLENDSRCALPHA);
	RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void*)rwBLENDINVSRCALPHA);
	RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void*)0);
	RwRenderStateSet(rwRENDERSTATECULLMODE, (void*)rwCULLMODECULLNONE);
	RwRenderStateSet(rwRENDERSTATEBORDERCOLOR, (void*)0);
	RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void*)rwALPHATESTFUNCTIONGREATER);
	RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void*)2);
	RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void*)rwFILTERLINEAR);
	RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void*)rwTEXTUREADDRESSCLAMP);

}

void ImGuiWrapper::checkVertexBuffer(ImDrawData* draw_data)
{
	if (m_vertexBuffer == nullptr || m_vertexBufferSize < draw_data->TotalVtxCount)
	{
		Log::traceLastFunc("ImGuiWrapper::checkVertexBuffer");

		if (m_vertexBuffer)
		{
			delete m_vertexBuffer;
			m_vertexBuffer = nullptr;
		}

		m_vertexBufferSize = draw_data->TotalVtxCount + 10000;
		m_vertexBuffer = new RwIm2DVertex[m_vertexBufferSize];
		if (!m_vertexBuffer)
		{
			Log::addParameter("Buffer allocation error. Size", m_vertexBufferSize);
			return;
		}

		Log::addParameter("Vertex buffer reallocated. Size", m_vertexBufferSize);
	}

}

#include "../game/sprite2d.h"
void ImGuiWrapper::renderDrawData(ImDrawData* draw_data)
{
	const RwReal nearScreenZ = CSprite2d::NearScreenZ;
	const RwReal recipNearClip = CSprite2d::RecipNearClip;

	checkVertexBuffer(draw_data);
	setupRenderState(draw_data);

	RwIm2DVertex* vtx_dst = m_vertexBuffer;
	int vtx_offset = 0;

	for (int n = 0; n < draw_data->CmdListsCount; n++)
	{
		const ImDrawList* cmd_list = draw_data->CmdLists[n];
		const ImDrawVert* vtx_src = cmd_list->VtxBuffer.Data;
		const ImDrawIdx* idx_src = cmd_list->IdxBuffer.Data;

		for (int i = 0; i < cmd_list->VtxBuffer.Size; i++)
		{
			RwIm2DVertexSetScreenX(vtx_dst, vtx_src->pos.x);
			RwIm2DVertexSetScreenY(vtx_dst, vtx_src->pos.y);
			RwIm2DVertexSetScreenZ(vtx_dst, nearScreenZ);
			RwIm2DVertexSetRecipCameraZ(vtx_dst, recipNearClip);
			vtx_dst->emissiveColor = vtx_src->col;
			RwIm2DVertexSetU(vtx_dst, vtx_src->uv.x, recipCameraZ);
			RwIm2DVertexSetV(vtx_dst, vtx_src->uv.y, recipCameraZ);

			vtx_dst++;
			vtx_src++;
		}

		const ImDrawIdx* idx_buffer = cmd_list->IdxBuffer.Data;
		for (int cmd_i = 0; cmd_i < cmd_list->CmdBuffer.Size; cmd_i++)
		{
			const ImDrawCmd* pcmd = &cmd_list->CmdBuffer[cmd_i];
			if (pcmd->UserCallback)
			{
				pcmd->UserCallback(cmd_list, pcmd);
			}
			else
			{
				ImVec4 clip_rect;
				clip_rect.x = pcmd->ClipRect.x;
				clip_rect.y = pcmd->ClipRect.w;
				clip_rect.z = pcmd->ClipRect.z;
				clip_rect.w = pcmd->ClipRect.y;
				SetScissorRect((void*)&clip_rect);

				RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void*)pcmd->TextureId);
				RwIm2DRenderIndexedPrimitive(rwPRIMTYPETRILIST,
					&m_vertexBuffer[vtx_offset], (RwInt32)cmd_list->VtxBuffer.Size,
					(RwImVertexIndex*)idx_buffer, pcmd->ElemCount);
				RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void*)0);

				clip_rect = { 0.0f, 0.0f, 0.0f, 0.0f };
				SetScissorRect((void*)&clip_rect);
			}

			idx_buffer += pcmd->ElemCount;
		}
		vtx_offset += cmd_list->VtxBuffer.Size;
	}

}

bool ImGuiWrapper::createFontTexture()
{
	Log::traceLastFunc("ImGuiWrapper::createFontTexture");

	ImGuiIO& io = ImGui::GetIO();
	unsigned char* pxs;
	int width, height, bytes_per_pixel;
	io.Fonts->GetTexDataAsRGBA32(&pxs, &width, &height, &bytes_per_pixel);

	RwImage* font_img = RwImageCreate(width, height, bytes_per_pixel * 8);
	RwImageAllocatePixels(font_img);

	if (font_img == nullptr)
	{
		Log::addParameter("Font image pointer", font_img);
		return false;
	}

	RwUInt8* pixels = font_img->cpPixels;
	for (int y = 0; y < font_img->height; y++)
	{
		memcpy((void*)pixels, pxs + font_img->stride * y, font_img->stride);
		pixels += font_img->stride;
	}

	RwInt32 w, h, d, flags;
	RwImageFindRasterFormat(font_img, rwRASTERTYPETEXTURE, &w, &h, &d, &flags);
	m_fontRaster = RwRasterCreate(w, h, d, flags);
	if (m_fontRaster == nullptr)
	{
		Log::addParameter("font raster pointer", m_fontRaster);
		return false;
	}

	m_fontRaster = RwRasterSetFromImage(m_fontRaster, font_img);
	io.Fonts->TexID = (ImTextureID*)m_fontRaster;

	RwImageDestroy(font_img);

	Log::addParameter("Atlas width", width);
	Log::addParameter("Atlas height", height);
	return true;

}

void ImGuiWrapper::destroyFontTexture()
{
	if (m_fontRaster)
	{
		ImGuiIO& io = ImGui::GetIO();
		RwRasterDestroy(m_fontRaster);
		m_fontRaster = nullptr;
		io.Fonts->TexID = (ImTextureID)0;
	}

}
