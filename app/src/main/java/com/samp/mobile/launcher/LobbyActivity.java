package com.samp.mobile.launcher;

import android.animation.ValueAnimator;
import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.RenderEffect;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.text.format.Formatter;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.AccelerateDecelerateInterpolator;
import android.view.animation.DecelerateInterpolator;
import android.view.animation.LinearInterpolator;
import android.view.animation.OvershootInterpolator;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import com.samp.mobile.game.SAMP;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * LOBI: oyun acilanda ilk bu ekran gorunur (LAUNCHER).
 *  - oyunci adi (settings.ini -> [client] name)
 *  - data yoxlanisi (data yoxdursa oyun BASLAMIR, crash olmur)
 *  - ayarlar (settings.ini), haqqinda
 *  - BASLA -> oyun (SAMP activity, onlayn qoşulma)
 *
 *  Dizayn: iOS tərzi "glass" (şüşə) — blurlu aurora fon + şəffaf kartlar.
 *  Hec bir XML/resurs lazim deyil, butun UI proqramla qurulur.
 */
public class LobbyActivity extends Activity {

    // ============================== sabitler ==============================
    /** Data qovluğunun minimum həcmi. 0 = həcm yoxlanmasın. */
    private static final long MIN_DATA_BYTES = 200L * 1024 * 1024;
    /** Data qovluğunda (getExternalFilesDir) mütləq olmalı fayllar. */
    private static final String[] REQUIRED_FILES = { "SAMP/main.scm" };
    private static final String NAME_REGEX = "^[A-Za-z0-9_\\[\\]\\$=@\\(\\)\\.]{3,20}$";
    private static final String[] CHANGELOG = {
            "Yeni lobi və başlanğıc ekranı — zənginləşdirilmiş animasiyalarla",
            "/yt sistemi - canlı olaraq oyun içi youtube açıb istədiyin mahnıya qulaq asa bilmək.",
            "/mm sistemi (kohne adi /tuning) - hand dəyişmək, far rəngini dəyişmək, daimi HUD göstəriciləri və s.",
            "Və daha birçox şey yaxında gələcək!🙃",
    };

    // --- iOS tərzi palitra ---
    private static final int C_TXT = 0xFFFFFFFF, C_HINT = 0x99EBEBF5,
            C_ACC = 0xFF0A84FF, C_ACC2 = 0xFF5E5CE6,
            C_OK = 0xFF30D158, C_BAD = 0xFFFF453A,
            C_GLASS_FIELD = 0x26787880;

    private static final int MATCH = ViewGroup.LayoutParams.MATCH_PARENT, WRAP = ViewGroup.LayoutParams.WRAP_CONTENT;

    private static final int PAGE_COUNT = 4;
    private static final String[] NAV_TITLES = { "Başla", "Data", "Ayarlar", "Haqqında" };

    private static final String DEFAULT_INI =
            "[client]\nname = \npassword = \nhost = \nport = \n\n"
          + "[debug]\ndebug = true\nonline = true\n\n"
          + "[gui]\nandroidkeyboard = false\nautoaim = true\nfps = 90\nFPSLimit = 90\nChatMaxMessages = 10\n"
          + "Font = arial.ttf\nFontSize = 30.000000\nFontOutline = 2\nChatPosX = 325.000000\nChatPosY = 25.000000\n"
          + "ChatSizeX = 1150.000000\nChatSizeY = 220.000000\nHealthBarWidth = 60.000000\nHealthBarHeight = 10.000000\n"
          + "MicrophoneSize = 150.000000\nMicrophoneX = 1450.000000\nMicrophoneY = 600.000000\n";

    // ============================== veziyyet ==============================
    private float dp;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private IniFile ini;
    private DataStatus data;                // null = yoxlanilir
    private boolean starting;
    private boolean launcherIntroActive;
    private int animIdx;                    // kart giris animasiyasi ucun sayğac

    private FrameLayout pageHost;
    private final View[] pages = new View[PAGE_COUNT];
    private final NavItem[] navs = new NavItem[PAGE_COUNT];
    private int cur = -1;
    private TextView banner;
    private Runnable bannerHide;

    // yenilenen elementler
    private EditText nameField;
    private TextView nameHelp;
    private StartBtn startBtn;
    private TextView homeDataTxt, homeConnTxt, homePerfTxt;
    private View homeDataDot, sideDot;
    private TextView sideDataTxt;
    private TextView dataStatusTxt, dataPathTxt, dataFilesTxt;

    private int dp(float v) { return Math.round(v * dp); }

    // First-run notice is stored as XOR-obfuscated UTF-8 and checked at
    // multiple points. This is tamper resistance, not an impossible-to-patch lock.
    private static byte[] decodeNotice(int[] encoded) {
        byte[] out = new byte[encoded.length];
        for (int i = 0; i < encoded.length; i++) out[i] = (byte)(encoded[i] ^ 0x5A);
        return out;
    }

    private static long crc32(byte[] data) {
        java.util.zip.CRC32 crc = new java.util.zip.CRC32();
        crc.update(data);
        return crc.getValue();
    }


    // Five-second notice shown immediately when the launcher opens, before
    // the user can enter the game. This is deliberately independent of SAMP.
    private void showLauncherIntro(final FrameLayout root) {
        launcherIntroActive = true;
        final FrameLayout overlay = new FrameLayout(this);
        overlay.setBackgroundColor(Color.BLACK);
        overlay.setClickable(true);
        overlay.setFocusable(true);

        LinearLayout stack = new LinearLayout(this);
        stack.setOrientation(LinearLayout.VERTICAL);
        stack.setGravity(Gravity.CENTER);
        stack.setPadding(dp(28), dp(24), dp(28), dp(24));

        TextView title = new TextView(this);
        title.setText("OYUN PULSUZDUR!");
        title.setTextColor(Color.WHITE);
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 25);
        title.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        title.setLetterSpacing(0.12f);
        title.setGravity(Gravity.CENTER);
        title.setIncludeFontPadding(false);

        TextView message = new TextView(this);
        message.setText("Bu oyun tamamilə pulsuzdur.\\nƏgər bu oyunu pul qarşılığında almısınızsa,\\naldadılmısınız.");
        message.setTextColor(Color.WHITE);
        message.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        message.setTypeface(Typeface.create("sans-serif", Typeface.NORMAL));
        message.setLetterSpacing(0.04f);
        message.setGravity(Gravity.CENTER);
        message.setLineSpacing(dp(5), 1.0f);

        LinearLayout.LayoutParams mp = new LinearLayout.LayoutParams(MATCH, WRAP);
        mp.topMargin = dp(18);
        stack.addView(title, new LinearLayout.LayoutParams(MATCH, WRAP));
        stack.addView(message, mp);
        overlay.addView(stack, new FrameLayout.LayoutParams(MATCH, WRAP, Gravity.CENTER));

        overlay.setAlpha(0f);
        root.addView(overlay, new FrameLayout.LayoutParams(MATCH, MATCH));
        overlay.animate().alpha(1f).setDuration(900L).withEndAction(() ->
                ui.postDelayed(() -> overlay.animate().alpha(0f).setDuration(900L)
                        .withEndAction(() -> {
                            if (overlay.getParent() == root) root.removeView(overlay);
                            launcherIntroActive = false;
                            startBgMusic();
                        }).start(), 3200L)).start();
    }

    private void showFirstRunNotice(FrameLayout root) {
        final SharedPreferences noticePrefs = getSharedPreferences("first_run_notice", MODE_PRIVATE);
        if (noticePrefs.getBoolean("shown_v1", false)) return;

        final byte[] titleBytes = decodeNotice(new int[] {
                21, 3, 15, 20, 122, 10, 15, 22, 9, 15, 0, 30, 15, 8, 123
        });
        final byte[] bodyBytes = decodeNotice(new int[] {
                24, 47, 122, 53, 35, 47, 52, 122, 46, 59, 55, 59, 55, 51, 54,
                147, 195, 122, 42, 47, 54, 41, 47, 32, 62, 47, 40, 116, 122,
                156, 213, 61, 147, 195, 40, 122, 56, 47, 122, 53, 35, 47, 52,
                47, 122, 42, 47, 54, 122, 43, 59, 40, 159, 197, 158, 235,
                54, 158, 235, 158, 197, 158, 235, 52, 62, 59, 122, 59, 54,
                55, 158, 235, 41, 158, 235, 52, 158, 235, 32, 41, 59, 122,
                27, 54, 62, 59, 62, 158, 235, 54, 62, 158, 235, 52, 158,
                235, 32, 116
        });
        if (crc32(titleBytes) != 0xF24D04EFL ||
                crc32(bodyBytes) != 0x7BB4B0B4L) return;

        final String title = new String(titleBytes, java.nio.charset.StandardCharsets.UTF_8);
        final String body = new String(bodyBytes, java.nio.charset.StandardCharsets.UTF_8);
        final byte[] joined = (title + body).getBytes(java.nio.charset.StandardCharsets.UTF_8);
        if (crc32(joined) != 0x32B9E062L) return;

        final FrameLayout overlay = new FrameLayout(this);
        overlay.setBackgroundColor(0xF20A0D14);
        overlay.setAlpha(0f);

        LinearLayout stack = new LinearLayout(this);
        stack.setOrientation(LinearLayout.VERTICAL);
        stack.setGravity(Gravity.CENTER);
        stack.setPadding(dp(28), dp(28), dp(28), dp(28));

        TextView heading = new TextView(this);
        heading.setText(title);
        heading.setTextColor(Color.WHITE);
        heading.setTextSize(TypedValue.COMPLEX_UNIT_SP, 27);
        heading.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        heading.setGravity(Gravity.CENTER);

        TextView message = new TextView(this);
        message.setText(body);
        message.setTextColor(0xFFE2E6EF);
        message.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        message.setGravity(Gravity.CENTER);
        message.setLineSpacing(dp(5), 1.0f);
        LinearLayout.LayoutParams mp = new LinearLayout.LayoutParams(MATCH, WRAP);
        mp.topMargin = dp(18);

        stack.addView(heading, new LinearLayout.LayoutParams(MATCH, WRAP));
        stack.addView(message, mp);
        FrameLayout.LayoutParams sp = new FrameLayout.LayoutParams(MATCH, WRAP, Gravity.CENTER);
        overlay.addView(stack, sp);
        root.addView(overlay, new FrameLayout.LayoutParams(MATCH, MATCH));

        overlay.animate().alpha(1f).setDuration(450).start();
        ui.postDelayed(() -> overlay.animate().alpha(0f).setDuration(450)
                .withEndAction(() -> {
                    root.removeView(overlay);
                    noticePrefs.edit().putBoolean("shown_v1", true).apply();
                }).start(), 4100);
    }

    // ============================== yasam dovru ==============================
    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        dp = getResources().getDisplayMetrics().density;

        ini = new IniFile(iniFile());
        ensureIni();

        FrameLayout root = new FrameLayout(this);
        root.addView(new Backdrop(this), new FrameLayout.LayoutParams(MATCH, MATCH));

        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.HORIZONTAL);
        root.addView(content, new FrameLayout.LayoutParams(MATCH, MATCH));

        LinearLayout.LayoutParams slp = new LinearLayout.LayoutParams(dp(204), MATCH);
        slp.setMargins(dp(14), dp(14), 0, dp(14));
        content.addView(buildSidebar(), slp);

        pageHost = new FrameLayout(this);
        content.addView(pageHost, new LinearLayout.LayoutParams(0, MATCH, 1f));

        banner = new TextView(this);
        banner.setTextColor(C_TXT);
        banner.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
        banner.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        banner.setPadding(dp(20), dp(12), dp(20), dp(12));
        banner.setBackground(rr(0xE62C2C34, 24, 0x33FFFFFF));
        banner.setAlpha(0f);
        FrameLayout.LayoutParams blp = new FrameLayout.LayoutParams(WRAP, WRAP, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        blp.bottomMargin = dp(22);
        root.addView(banner, blp);

        setContentView(root);

        showPage(0);
        scanData();
        showFirstRunNotice(root);
        showLauncherIntro(root);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            getWindow().getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                  | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                  | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }

    // ===== MM2_V2: arxa fon musiqisi (res/raw/bg_music1, bg_music2, bg_music3) =====
    private android.media.MediaPlayer bgMusic;

    private void startBgMusic() {
        if (launcherIntroActive) return;
        try {
            if (bgMusic != null) {
                if (!bgMusic.isPlaying()) bgMusic.start();
                return;
            }
            int[] ids = new int[3];
            int n = 0;
            for (int i = 1; i <= 3; i++) {
                int id = getResources().getIdentifier("bg_music" + i, "raw", getPackageName());
                if (id != 0) ids[n++] = id;
            }
            if (n == 0) return;
            int pick = ids[new java.util.Random().nextInt(n)];
            bgMusic = android.media.MediaPlayer.create(this, pick);
            if (bgMusic == null) return;
            bgMusic.setVolume(0.6f, 0.6f);
            bgMusic.setOnCompletionListener(new android.media.MediaPlayer.OnCompletionListener() {
                @Override public void onCompletion(android.media.MediaPlayer mp) {
                    releaseBgMusic();
                    startBgMusic();   // novbeti tesaduf mahni
                }
            });
            bgMusic.start();
        } catch (Throwable t) {
            bgMusic = null;
        }
    }

    private void pauseBgMusic() {
        try { if (bgMusic != null && bgMusic.isPlaying()) bgMusic.pause(); } catch (Throwable ignored) {}
    }

    private void releaseBgMusic() {
        try { if (bgMusic != null) { bgMusic.release(); } } catch (Throwable ignored) {}
        bgMusic = null;
    }

    @Override
    protected void onPause() {
        super.onPause();
        pauseBgMusic();
    }

    @Override
    protected void onDestroy() {
        releaseBgMusic();
        ui.removeCallbacksAndMessages(null);
        super.onDestroy();
    }
    // ===== /MM2_V2 =====

    @Override
    protected void onResume() {
        super.onResume();
        startBgMusic();
        starting = false;
        if (startBtn != null) startBtn.setBusy(false);
        scanData();
    }

    // ============================== fayl / ini ==============================
    private File filesDir() {
        File d = getExternalFilesDir(null);
        return d != null ? d : getFilesDir();
    }

    private File iniFile() { return new File(filesDir(), "SAMP/settings.ini"); }

    private void ensureIni() {
        File f = iniFile();
        if (f.exists() && f.length() > 0) return;
        try {
            File p = f.getParentFile();
            if (p != null && !p.exists()) p.mkdirs();
            Writer w = new OutputStreamWriter(new FileOutputStream(f), "UTF-8");
            w.write(DEFAULT_INI);
            w.close();
            ini.load();
        } catch (IOException ignored) { }
    }

    private void iniSet(String sec, String key, String val) {
        ini.set(sec, key, val);
        ini.save();
        refreshHome();
    }

    private static String f6(float v) { return String.format(Locale.US, "%.6f", v); }

    /** Sade INI: sirani, serhleri, sirasini saxlayir. */
    static final class IniFile {
        private final File file;
        private final List<String> lines = new ArrayList<>();

        IniFile(File f) { file = f; load(); }

        void load() {
            lines.clear();
            if (!file.exists()) return;
            try {
                BufferedReader br = new BufferedReader(new InputStreamReader(new FileInputStream(file), "UTF-8"));
                String l;
                while ((l = br.readLine()) != null) lines.add(l);
                br.close();
            } catch (IOException ignored) { }
        }

        private static String keyOf(String line) {
            int eq = line.indexOf('=');
            return eq < 0 ? null : line.substring(0, eq).trim();
        }

        private static String sectionOf(String line) {
            String t = line.trim();
            return (t.startsWith("[") && t.endsWith("]")) ? t.substring(1, t.length() - 1).trim() : null;
        }

        String get(String sec, String key, String def) {
            String cur = "";
            for (String l : lines) {
                String s = sectionOf(l);
                if (s != null) { cur = s; continue; }
                if (!cur.equalsIgnoreCase(sec)) continue;
                String k = keyOf(l);
                if (k != null && k.equalsIgnoreCase(key)) return l.substring(l.indexOf('=') + 1).trim();
            }
            return def;
        }

        void set(String sec, String key, String val) {
            String cur = "";
            int lastInSec = -1, secStart = -1;
            for (int i = 0; i < lines.size(); i++) {
                String l = lines.get(i);
                String s = sectionOf(l);
                if (s != null) { cur = s; if (cur.equalsIgnoreCase(sec)) { secStart = i; lastInSec = i; } continue; }
                if (!cur.equalsIgnoreCase(sec)) continue;
                lastInSec = i;
                String k = keyOf(l);
                if (k != null && k.equalsIgnoreCase(key)) { lines.set(i, k + " = " + val); return; }
            }
            if (secStart >= 0) {
                int pos = lastInSec + 1;
                while (pos > secStart + 1 && lines.get(pos - 1).trim().isEmpty()) pos--;
                lines.add(pos, key + " = " + val);
            } else {
                if (!lines.isEmpty() && !lines.get(lines.size() - 1).trim().isEmpty()) lines.add("");
                lines.add("[" + sec + "]");
                lines.add(key + " = " + val);
            }
        }

        boolean save() {
            try {
                File p = file.getParentFile();
                if (p != null && !p.exists()) p.mkdirs();
                Writer w = new OutputStreamWriter(new FileOutputStream(file), "UTF-8");
                for (String l : lines) { w.write(l); w.write("\n"); }
                w.close();
                return true;
            } catch (IOException e) {
                return false;
            }
        }
    }

    // ============================== data yoxlanisi ==============================
    static final class DataStatus {
        boolean ok, mainOk;
        long bytes;
        String reason = "";
        List<String> missing = new ArrayList<>();
    }

    private static long folderSize(File f) {
        if (f == null || !f.exists()) return 0;
        if (f.isFile()) return f.length();
        File[] list = f.listFiles();
        if (list == null) return 0;
        long s = 0;
        for (File c : list) s += folderSize(c);
        return s;
    }

    private DataStatus checkData() {
        DataStatus st = new DataStatus();
        File dir = filesDir();
        for (String rel : REQUIRED_FILES) {
            if (!new File(dir, rel).exists()) st.missing.add(rel);
        }
        st.mainOk = st.missing.isEmpty();
        st.bytes = folderSize(dir);
        boolean sizeOk = MIN_DATA_BYTES <= 0 || st.bytes >= MIN_DATA_BYTES;
        st.ok = st.mainOk && sizeOk;
        if (!st.mainOk) st.reason = "Çatışmayan fayl: " + st.missing.get(0);
        else if (!sizeOk) st.reason = "Data həcmi çox azdır";
        return st;
    }

    private void scanData() {
        data = null;
        applyData();
        new Thread(new Runnable() {
            @Override public void run() {
                final DataStatus s = checkData();
                runOnUiThread(new Runnable() { @Override public void run() { data = s; applyData(); } });
            }
        }).start();
    }

    private void applyData() {
        boolean scanning = data == null;
        int col = scanning ? C_HINT : (data.ok ? C_OK : C_BAD);
        String sz = scanning ? "" : Formatter.formatShortFileSize(this, data.bytes);
        String head = scanning ? "Yoxlanılır..." : (data.ok ? "Onlayn" : "Data tapılmadı");

        if (sideDot != null) sideDot.setBackground(oval(col));
        if (sideDataTxt != null) sideDataTxt.setText(scanning ? "Data yoxlanılır" : (data.ok ? "Onlayn" : "Data yoxdur"));
        if (homeDataDot != null) homeDataDot.setBackground(oval(col));
        if (homeDataTxt != null) homeDataTxt.setText(scanning ? head : (data.ok ? head + " · " + sz : head + " · " + data.reason));
        if (dataStatusTxt != null) { dataStatusTxt.setText(scanning ? head : (data.ok ? head + " · " + sz : head)); dataStatusTxt.setTextColor(scanning ? C_TXT : col); }
        if (dataPathTxt != null) dataPathTxt.setText(filesDir().getAbsolutePath());
        if (dataFilesTxt != null) dataFilesTxt.setText(filesReport());
        if (startBtn != null) {
            if (scanning) startBtn.setState(false, "Yoxlanılır...");
            else if (!data.ok) startBtn.setState(false, "DATA YOXDUR");
            else startBtn.setState(true, "BAŞLA");
        }
    }

    private String filesReport() {
        if (data == null) return "Yoxlanılır...";
        StringBuilder sb = new StringBuilder();
        for (String rel : REQUIRED_FILES) {
            boolean ok = !data.missing.contains(rel);
            sb.append(ok ? "✓  " : "✗  ").append(rel).append(ok ? "" : "   (yoxdur)").append('\n');
        }
        boolean szOk = MIN_DATA_BYTES <= 0 || data.bytes >= MIN_DATA_BYTES;
        sb.append(szOk ? "✓  " : "✗  ").append("Həcm: ").append(Formatter.formatShortFileSize(this, data.bytes));
        if (MIN_DATA_BYTES > 0) sb.append("  (minimum ").append(Formatter.formatShortFileSize(this, MIN_DATA_BYTES)).append(")");
        return sb.toString();
    }

    // ============================== baslat ==============================
    private void onStartPressed(final boolean offlineMode) {
        if (starting || data == null) return;
        String name = nameField.getText().toString().trim();
        if (!name.matches(NAME_REGEX)) {
            nameHelp.setText("Ad 3-20 simvol olmalıdır: A-Z a-z 0-9 _ [ ] $ = @ ( ) .");
            nameHelp.setTextColor(C_BAD);
            shake(nameField);
            return;
        }
        iniSet("client", "name", name);

        if (!data.ok) {
            banner("Data tapılmadı. Data bölməsinə bax.");
            showPage(1);
            return;
        }

        starting = true;
        startBtn.setBusy(true);
        ui.postDelayed(new Runnable() {
            @Override public void run() {
                try {
                    Intent gameIntent = new Intent(LobbyActivity.this, SAMP.class);
                    gameIntent.putExtra("offline_mode", offlineMode);
                    startActivity(gameIntent);
                    overridePendingTransition(android.R.anim.fade_in, android.R.anim.fade_out);
                    finish();
                } catch (Throwable t) {
                    starting = false;
                    startBtn.setBusy(false);
                    banner("Oyunu başlatmaq alınmadı: " + t.getClass().getSimpleName());
                }
            }
        }, 650);
    }

    private void refreshHome() {
        if (homeConnTxt != null) {
            String h = ini.get("client", "host", ""), p = ini.get("client", "port", "");
            homeConnTxt.setText(h.isEmpty() ? "Standart server" : (h + (p.isEmpty() ? "" : ":" + p)));
        }
        if (homePerfTxt != null) {
            homePerfTxt.setText("FPS limit: " + ini.get("gui", "FPSLimit", "90") + "   ·   Şrift: " + ini.get("gui", "FontSize", "30").replaceAll("\\.0+$", ""));
        }
    }

    // ============================== naviqasiya ==============================
    private View buildSidebar() {
        LinearLayout sb = new LinearLayout(this);
        sb.setOrientation(LinearLayout.VERTICAL);
        sb.setBackground(glass(28, 0x2EFFFFFF, 0x0DFFFFFF, 0x2EFFFFFF));
        sb.setPadding(dp(14), dp(22), dp(14), dp(14));

        LinearLayout brand = new LinearLayout(this);
        brand.setOrientation(LinearLayout.VERTICAL);
        brand.setPadding(dp(8), 0, 0, 0);
        brand.addView(text("APACHE ONLINE", 18, C_TXT, true));
        TextView ver = text("Mobile · v" + versionName(), 12, C_HINT, false);
        ver.setPadding(0, dp(2), 0, 0);
        brand.addView(ver);
        sb.addView(brand, new LinearLayout.LayoutParams(MATCH, WRAP));

        sb.addView(new View(this), new LinearLayout.LayoutParams(MATCH, dp(22)));

        for (int i = 0; i < PAGE_COUNT; i++) {
            final int idx = i;
            navs[i] = new NavItem(this, i, NAV_TITLES[i], dp);
            navs[i].setOnClickListener(new View.OnClickListener() { @Override public void onClick(View v) { showPage(idx); } });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(MATCH, dp(46));
            lp.bottomMargin = dp(4);
            sb.addView(navs[i], lp);
        }

        sb.addView(new View(this), new LinearLayout.LayoutParams(MATCH, 0, 1f));

        LinearLayout chip = new LinearLayout(this);
        chip.setOrientation(LinearLayout.HORIZONTAL);
        chip.setGravity(Gravity.CENTER_VERTICAL);
        chip.setBackground(rr(0x1FFFFFFF, 16, 0));
        chip.setPadding(dp(14), dp(11), dp(14), dp(11));
        sideDot = new View(this);
        sideDot.setBackground(oval(C_HINT));
        chip.addView(sideDot, new LinearLayout.LayoutParams(dp(9), dp(9)));
        sideDataTxt = text("Data yoxlanılır", 13, C_TXT, false);
        sideDataTxt.setPadding(dp(10), 0, 0, 0);
        chip.addView(sideDataTxt);
        sb.addView(chip, new LinearLayout.LayoutParams(MATCH, WRAP));
        return sb;
    }

    private void showPage(int idx) {
        if (idx == cur) return;
        View next = pages[idx];
        if (next == null) { next = buildPage(idx); pages[idx] = next; }
        if (next.getParent() != null) ((ViewGroup) next.getParent()).removeView(next);
        pageHost.addView(next, new FrameLayout.LayoutParams(MATCH, MATCH));
        next.setAlpha(0f);
        next.setTranslationX(dp(26));
        next.animate().alpha(1f).translationX(0f).setDuration(320)
                .setInterpolator(new DecelerateInterpolator(1.6f)).start();

        if (cur >= 0) {
            final View old = pages[cur];
            old.animate().alpha(0f).translationX(-dp(12)).setDuration(160).withEndAction(new Runnable() {
                @Override public void run() { if (old.getParent() == pageHost && old != pages[cur]) pageHost.removeView(old); }
            }).start();
        }
        cur = idx;
        for (int i = 0; i < PAGE_COUNT; i++) navs[i].setSelectedAnimated(i == idx);
        applyData();
        refreshHome();
        hideIme();
    }

    private View buildPage(int idx) {
        switch (idx) {
            case 0: return buildHome();
            case 1: return buildData();
            case 2: return buildSettings();
            default: return buildAbout();
        }
    }

    // ============================== kart giris animasiyasi ==============================
    private void animIn(View v) {
        final int i = animIdx++;
        v.setAlpha(0f);
        v.setTranslationY(dp(20));
        v.animate().alpha(1f).translationY(0f)
                .setStartDelay(Math.min(i, 6) * 55L).setDuration(380)
                .setInterpolator(new DecelerateInterpolator(1.8f)).start();
    }

    // ============================== SEHIFE: BASLA ==============================
    private View buildHome() {
        animIdx = 0;
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setPadding(dp(26), dp(24), dp(26), dp(22));

        LinearLayout left = new LinearLayout(this);
        left.setOrientation(LinearLayout.VERTICAL);
        left.setGravity(Gravity.CENTER_VERTICAL);
        left.setPadding(0, 0, dp(22), 0);

        left.addView(text("Xoş gəldin", 34, C_TXT, true));
        TextView sub = text("Sadəcə ad qoy və başla!", 15, C_HINT, false);
        sub.setPadding(0, dp(4), 0, dp(22));
        left.addView(sub);

        left.addView(label("OYUNÇU ADI"));
        nameField = field("Ad (3-20 simvol)");
        nameField.setText(ini.get("client", "name", ""));
        nameField.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        nameField.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int a, int b, int c) { }
            @Override public void onTextChanged(CharSequence s, int a, int b, int c) { }
            @Override public void afterTextChanged(Editable e) {
                String n = e.toString().trim();
                if (n.isEmpty()) { nameHelp.setText("Ad lazımdır"); nameHelp.setTextColor(C_HINT); }
                else if (n.matches(NAME_REGEX)) { nameHelp.setText("Ad uyğundur"); nameHelp.setTextColor(C_OK); }
                else { nameHelp.setText("3-20 simvol: A-Z a-z 0-9 _ [ ] $ = @ ( ) ."); nameHelp.setTextColor(C_BAD); }
            }
        });
        left.addView(nameField, new LinearLayout.LayoutParams(MATCH, dp(50)));
        nameHelp = text(nameField.getText().length() == 0 ? "Ad lazımdır" : "", 12, C_HINT, false);
        nameHelp.setPadding(dp(4), dp(6), 0, dp(20));
        left.addView(nameHelp);

        startBtn = new StartBtn(this, dp);
        startBtn.setOnClickListener(new View.OnClickListener() { @Override public void onClick(View v) { onStartPressed(false); } });
        left.addView(startBtn, new LinearLayout.LayoutParams(MATCH, dp(58)));

        TextView offlineBtn = button("OFFLINE MODE  ·  İNTERNETSİZ", false, new View.OnClickListener() {
            @Override public void onClick(View v) { onStartPressed(true); }
        });
        LinearLayout.LayoutParams offlineLp = new LinearLayout.LayoutParams(MATCH, dp(46));
        offlineLp.topMargin = dp(10);
        left.addView(offlineBtn, offlineLp);

        row.addView(left, new LinearLayout.LayoutParams(0, MATCH, 1.25f));

        LinearLayout right = new LinearLayout(this);
        right.setOrientation(LinearLayout.VERTICAL);
        right.setGravity(Gravity.CENTER_VERTICAL);

        LinearLayout c1 = card();
        c1.addView(label("DATA"));
        LinearLayout r1 = new LinearLayout(this);
        r1.setGravity(Gravity.CENTER_VERTICAL);
        homeDataDot = new View(this);
        homeDataDot.setBackground(oval(C_HINT));
        r1.addView(homeDataDot, new LinearLayout.LayoutParams(dp(10), dp(10)));
        homeDataTxt = text("Yoxlanılır...", 14, C_TXT, false);
        homeDataTxt.setPadding(dp(10), 0, 0, 0);
        r1.addView(homeDataTxt);
        c1.addView(r1);
        right.addView(c1, cardLp());
        animIn(c1);

        LinearLayout c2 = card();
        c2.addView(label("QOŞULMA"));
        homeConnTxt = text("", 14, C_TXT, false);
        c2.addView(homeConnTxt);
        right.addView(c2, cardLp());
        animIn(c2);

        LinearLayout c3 = card();
        c3.addView(label("PERFORMANS"));
        homePerfTxt = text("", 14, C_TXT, false);
        c3.addView(homePerfTxt);
        right.addView(c3, cardLp());
        animIn(c3);

        row.addView(right, new LinearLayout.LayoutParams(0, MATCH, 1f));

        applyData();
        refreshHome();
        return row;
    }

    // ============================== SEHIFE: DATA ==============================
    private View buildData() {
        animIdx = 0;
        LinearLayout col = pageColumn("Data", "Oyun faylları və yoxlanış");

        LinearLayout c = card();
        dataStatusTxt = text("Yoxlanılır...", 20, C_TXT, true);
        c.addView(dataStatusTxt);
        dataPathTxt = text("", 12, C_HINT, false);
        dataPathTxt.setPadding(0, dp(6), 0, dp(14));
        c.addView(dataPathTxt);

        LinearLayout btns = new LinearLayout(this);
        btns.setOrientation(LinearLayout.HORIZONTAL);
        btns.addView(button("Yenidən yoxla", false, new View.OnClickListener() {
            @Override public void onClick(View v) { scanData(); banner("Data yoxlanılır..."); }
        }), btnLp());
        btns.addView(button("Yolu kopyala", false, new View.OnClickListener() {
            @Override public void onClick(View v) { copy(filesDir().getAbsolutePath()); banner("Yol kopyalandı"); }
        }), btnLp());
        btns.addView(button("Datanı yüklə", true, new View.OnClickListener() {
            @Override public void onClick(View v) { banner("Test mərhələsi: data yükləmə hələ aktiv deyil"); }
        }), btnLp());
        c.addView(btns);
        col.addView(c, cardLp());
        animIn(c);

        LinearLayout c2 = card();
        c2.addView(label("YOXLANIŞ"));
        dataFilesTxt = text("", 13, C_TXT, false);
        dataFilesTxt.setTypeface(Typeface.MONOSPACE);
        dataFilesTxt.setLineSpacing(dp(3), 1f);
        c2.addView(dataFilesTxt);
        col.addView(c2, cardLp());
        animIn(c2);

        LinearLayout c3 = card();
        c3.addView(label("YÜKLƏMƏ"));
        c3.addView(text("Hələlik test mərhələsindədir. Data yükləmə sonradan əlavə olunacaq.", 13, C_HINT, false));
        col.addView(c3, cardLp());
        animIn(c3);

        applyData();
        return scroll(col);
    }

    // ============================== SEHIFE: AYARLAR ==============================
    private View buildSettings() {
        animIdx = 0;
        LinearLayout col = pageColumn("Ayarlar", "Dəyişikliklər avtomatik saxlanılır və növbəti oyun açılışında tətbiq olunur");

        // --- qrafika ---
        LinearLayout g1 = card();
        g1.addView(label("QRAFİKA"));
        g1.addView(text("FPS limiti", 14, C_TXT, false));
        final int[] fpsVals = { 30, 45, 60, 90, 120 };
        int curFps = parseInt(ini.get("gui", "FPSLimit", "90"), 90);
        final TextView[] chips = new TextView[fpsVals.length];
        LinearLayout chipRow = new LinearLayout(this);
        chipRow.setPadding(0, dp(10), 0, 0);
        for (int i = 0; i < fpsVals.length; i++) {
            final int v = fpsVals[i];
            final int ci = i;
            chips[i] = chip(String.valueOf(v), v == curFps);
            chips[i].setOnClickListener(new View.OnClickListener() {
                @Override public void onClick(View x) {
                    for (int k = 0; k < chips.length; k++) styleChip(chips[k], k == ci);
                    iniSet("gui", "FPSLimit", String.valueOf(v));
                }
            });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(dp(64), dp(38));
            lp.rightMargin = dp(8);
            chipRow.addView(chips[i], lp);
        }
        g1.addView(chipRow);
        col.addView(g1, cardLp());
        animIn(g1);

        // --- interfeys ---
        LinearLayout g2 = card();
        g2.addView(label("İNTERFEYS"));
        addSlider(g2, "Şrift ölçüsü", "FontSize", 20, 45, true);
        addSlider(g2, "Şrift konturu", "FontOutline", 0, 4, false);
        addSlider(g2, "Çat mesaj sayı", "ChatMaxMessages", 5, 30, false);
        addSlider(g2, "Can zolağı eni", "HealthBarWidth", 30, 120, true);
        addSlider(g2, "Can zolağı hündürlüyü", "HealthBarHeight", 5, 20, true);
        addSlider(g2, "Mikrofon ölçüsü", "MicrophoneSize", 100, 250, true);
        col.addView(g2, cardLp());
        animIn(g2);

        // --- nezaret ---
        LinearLayout g3 = card();
        g3.addView(label("NƏZARƏT"));
        addSwitch(g3, "Android klaviaturası", "androidkeyboard");
        addSwitch(g3, "Avto-hədəf", "autoaim");
        col.addView(g3, cardLp());
        animIn(g3);

        // --- qosulma ---
        LinearLayout g4 = card();
        g4.addView(label("QOŞULMA  (boş = standart)"));
        final EditText host = field("Server ünvanı (host)");
        host.setText(ini.get("client", "host", ""));
        final EditText port = field("Port");
        port.setInputType(InputType.TYPE_CLASS_NUMBER);
        port.setText(ini.get("client", "port", ""));
        final EditText pass = field("Parol");
        pass.setText(ini.get("client", "password", ""));
        LinearLayout hp = new LinearLayout(this);
        hp.addView(host, new LinearLayout.LayoutParams(0, dp(48), 1f));
        LinearLayout.LayoutParams plp = new LinearLayout.LayoutParams(dp(110), dp(48));
        plp.leftMargin = dp(10);
        hp.addView(port, plp);
        g4.addView(hp);
        LinearLayout.LayoutParams passLp = new LinearLayout.LayoutParams(MATCH, dp(48));
        passLp.topMargin = dp(10);
        g4.addView(pass, passLp);
        LinearLayout sv = new LinearLayout(this);
        sv.setPadding(0, dp(12), 0, 0);
        sv.addView(button("Yadda saxla", true, new View.OnClickListener() {
            @Override public void onClick(View v) {
                ini.set("client", "host", host.getText().toString().trim());
                ini.set("client", "port", port.getText().toString().trim());
                ini.set("client", "password", pass.getText().toString());
                ini.save();
                refreshHome();
                banner("Qoşulma ayarları saxlanıldı");
            }
        }), btnLp());
        g4.addView(sv);
        col.addView(g4, cardLp());
        animIn(g4);

        // --- sifirla ---
        LinearLayout g5 = card();
        g5.addView(label("SIFIRLA"));
        g5.addView(button("İnterfeys və qrafikanı standarta qaytar", false, new View.OnClickListener() {
            @Override public void onClick(View v) { resetGui(); banner("Standart dəyərlər qaytarıldı"); rebuildPage(2); }
        }), btnLp());
        col.addView(g5, cardLp());
        animIn(g5);

        return scroll(col);
    }

    private void addSlider(LinearLayout parent, String title, final String key, float min, float max, final boolean decimal) {
        float cur = parseFloat(ini.get("gui", key, String.valueOf(min)), min);
        LinearLayout head = new LinearLayout(this);
        head.setGravity(Gravity.CENTER_VERTICAL);
        head.setPadding(0, dp(10), 0, 0);
        head.addView(text(title, 14, C_TXT, false), new LinearLayout.LayoutParams(0, WRAP, 1f));
        final TextView val = text(fmtVal(cur), 14, C_ACC, true);
        head.addView(val);
        parent.addView(head);
        Sl sl = new Sl(this, dp, min, max, cur);
        sl.setListener(new Sl.Listener() {
            @Override public void onValue(float v, boolean fin) {
                val.setText(fmtVal(v));
                if (fin) iniSet("gui", key, decimal ? f6(v) : String.valueOf(Math.round(v)));
            }
        });
        parent.addView(sl, new LinearLayout.LayoutParams(MATCH, dp(34)));
    }

    private void addSwitch(LinearLayout parent, String title, final String key) {
        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, dp(10), 0, dp(4));
        row.addView(text(title, 14, C_TXT, false), new LinearLayout.LayoutParams(0, WRAP, 1f));
        boolean on = "true".equalsIgnoreCase(ini.get("gui", key, "false")) || "1".equals(ini.get("gui", key, "0"));
        final Sw sw = new Sw(this, dp, on);
        sw.setListener(new Sw.Listener() { @Override public void onChange(boolean c) { iniSet("gui", key, c ? "true" : "false"); } });
        row.addView(sw, new LinearLayout.LayoutParams(dp(52), dp(32)));
        parent.addView(row);
    }

    private void resetGui() {
        IniFile def = new IniFile(new File("/nonexistent"));
        for (String l : DEFAULT_INI.split("\n")) def.lines.add(l);
        String[] keys = { "androidkeyboard", "autoaim", "FPSLimit", "ChatMaxMessages", "Font", "FontSize", "FontOutline",
                "ChatPosX", "ChatPosY", "ChatSizeX", "ChatSizeY", "HealthBarWidth", "HealthBarHeight", "MicrophoneSize", "MicrophoneX", "MicrophoneY" };
        for (String k : keys) ini.set("gui", k, def.get("gui", k, ""));
        ini.save();
        refreshHome();
    }

    private void rebuildPage(int idx) {
        pages[idx] = null;
        if (cur != idx) return;
        View old = pageHost.getChildAt(pageHost.getChildCount() - 1);
        View fresh = buildPage(idx);
        pages[idx] = fresh;
        pageHost.removeView(old);
        pageHost.addView(fresh, new FrameLayout.LayoutParams(MATCH, MATCH));
    }

    // ============================== SEHIFE: HAQQINDA ==============================
    private View buildAbout() {
        animIdx = 0;
        LinearLayout col = pageColumn("Haqqında", "Versiya və dəyişikliklər");
        LinearLayout c = card();
        c.addView(text("APACHE ONLINE", 22, C_TXT, true));
        TextView v = text("Versiya " + versionName() + "   ·   " + getPackageName(), 13, C_HINT, false);
        v.setPadding(0, dp(4), 0, 0);
        c.addView(v);
        col.addView(c, cardLp());
        animIn(c);

        LinearLayout c2 = card();
        c2.addView(label("YENİLİKLƏR"));
        for (String s : CHANGELOG) {
            TextView t = text("•  " + s, 14, C_TXT, false);
            t.setPadding(0, dp(4), 0, dp(4));
            c2.addView(t);
        }
        col.addView(c2, cardLp());
        animIn(c2);
        return scroll(col);
    }

    // ============================== yardimci ==============================
    private String versionName() {
        try {
            PackageInfo pi = getPackageManager().getPackageInfo(getPackageName(), 0);
            return pi.versionName == null ? "?" : pi.versionName;
        } catch (Throwable t) {
            return "?";
        }
    }

    private static int parseInt(String s, int d) { try { return Integer.parseInt(s.trim()); } catch (Exception e) { return d; } }
    private static float parseFloat(String s, float d) { try { return Float.parseFloat(s.trim()); } catch (Exception e) { return d; } }
    private static String fmtVal(float v) { return String.valueOf(Math.round(v)); }

    private void copy(String s) {
        ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        if (cm != null) cm.setPrimaryClip(ClipData.newPlainText("lobby", s));
    }

    private void hideIme() {
        InputMethodManager imm = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
        View f = getCurrentFocus();
        if (imm != null && f != null) { imm.hideSoftInputFromWindow(f.getWindowToken(), 0); f.clearFocus(); }
    }

    private void banner(String msg) {
        banner.setText(msg);
        banner.animate().cancel();
        banner.setTranslationY(dp(14));
        banner.animate().alpha(1f).translationY(0f).setDuration(220).setInterpolator(new DecelerateInterpolator(1.6f)).start();
        if (bannerHide != null) ui.removeCallbacks(bannerHide);
        bannerHide = new Runnable() { @Override public void run() { banner.animate().alpha(0f).translationY(dp(10)).setDuration(240).start(); } };
        ui.postDelayed(bannerHide, 2600);
    }

    private void shake(View v) {
        v.animate().cancel();
        ValueAnimator a = ValueAnimator.ofFloat(0f, 1f);
        a.setDuration(320);
        final View vv = v;
        a.addUpdateListener(new ValueAnimator.AnimatorUpdateListener() {
            @Override public void onAnimationUpdate(ValueAnimator an) {
                float f = (Float) an.getAnimatedValue();
                vv.setTranslationX((float) (Math.sin(f * Math.PI * 6) * dp(8) * (1f - f)));
            }
        });
        a.start();
    }

    // ---- UI fabrikasi ----
    private GradientDrawable rr(int color, float radiusDp, int stroke) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(color);
        g.setCornerRadius(dp(radiusDp));
        if (stroke != 0) g.setStroke(Math.max(1, dp(1)), stroke);
        return g;
    }

    /** "Shushe" effekti: diaqonal seffaf ag gradient + nazik kontur */
    private GradientDrawable glass(float radiusDp, int c1, int c2, int stroke) {
        GradientDrawable g = new GradientDrawable(GradientDrawable.Orientation.TL_BR, new int[]{ c1, c2 });
        g.setCornerRadius(dp(radiusDp));
        g.setStroke(Math.max(1, dp(1)), stroke);
        return g;
    }

    private GradientDrawable accentGrad(float radiusDp) {
        GradientDrawable g = new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT, new int[]{ C_ACC, C_ACC2 });
        g.setCornerRadius(dp(radiusDp));
        return g;
    }

    private GradientDrawable oval(int color) {
        GradientDrawable g = new GradientDrawable();
        g.setShape(GradientDrawable.OVAL);
        g.setColor(color);
        return g;
    }

    private TextView text(String s, float sp, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        t.setTextColor(color);
        if (bold) t.setTypeface(Typeface.create("sans-serif-medium", Typeface.BOLD));
        return t;
    }

    private TextView label(String s) {
        TextView t = text(s, 11, C_HINT, true);
        t.setLetterSpacing(0.1f);
        t.setPadding(dp(2), 0, 0, dp(8));
        return t;
    }

    private LinearLayout card() {
        LinearLayout c = new LinearLayout(this);
        c.setOrientation(LinearLayout.VERTICAL);
        c.setBackground(glass(22, 0x26FFFFFF, 0x0DFFFFFF, 0x26FFFFFF));
        c.setPadding(dp(18), dp(16), dp(18), dp(16));
        return c;
    }

    private LinearLayout.LayoutParams cardLp() {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(MATCH, WRAP);
        lp.bottomMargin = dp(12);
        return lp;
    }

    private LinearLayout.LayoutParams btnLp() {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(WRAP, dp(42));
        lp.rightMargin = dp(10);
        return lp;
    }

    private EditText field(String hint) {
        EditText e = new EditText(this);
        e.setHint(hint);
        e.setHintTextColor(0x66EBEBF5);
        e.setTextColor(C_TXT);
        e.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        e.setSingleLine(true);
        e.setPadding(dp(16), 0, dp(16), 0);
        e.setBackground(rr(C_GLASS_FIELD, 14, 0x1FFFFFFF));
        e.setImeOptions(EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        return e;
    }

    private TextView button(String s, boolean primary, View.OnClickListener l) {
        final TextView b = text(s, 14, C_TXT, true);
        b.setGravity(Gravity.CENTER);
        b.setPadding(dp(18), 0, dp(18), 0);
        b.setBackground(primary ? accentGrad(21) : rr(0x24FFFFFF, 21, 0x26FFFFFF));
        b.setOnClickListener(l);
        b.setOnTouchListener(new View.OnTouchListener() {
            @Override public boolean onTouch(View v, MotionEvent e) {
                int a = e.getActionMasked();
                if (a == MotionEvent.ACTION_DOWN) v.animate().scaleX(0.95f).scaleY(0.95f).alpha(0.85f).setDuration(80).start();
                else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) v.animate().scaleX(1f).scaleY(1f).alpha(1f).setDuration(160).setInterpolator(new OvershootInterpolator(2f)).start();
                return false;
            }
        });
        return b;
    }

    private TextView chip(String s, boolean sel) {
        TextView t = text(s, 14, C_TXT, true);
        t.setGravity(Gravity.CENTER);
        styleChip(t, sel);
        return t;
    }

    private void styleChip(TextView t, boolean sel) {
        t.setBackground(sel ? accentGrad(19) : rr(0x1FFFFFFF, 19, 0x22FFFFFF));
        t.setTextColor(C_TXT);
    }

    private LinearLayout pageColumn(String title, String sub) {
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(dp(26), dp(22), dp(26), dp(22));
        col.addView(text(title, 30, C_TXT, true));
        TextView s = text(sub, 13, C_HINT, false);
        s.setPadding(0, dp(3), 0, dp(16));
        col.addView(s);
        return col;
    }

    private View scroll(View child) {
        ScrollView sv = new ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        sv.setOverScrollMode(View.OVER_SCROLL_NEVER);
        sv.addView(child, new FrameLayout.LayoutParams(MATCH, WRAP));
        return sv;
    }

    // ============================== ozel View-lar ==============================
    /** yavas hereketli, blurlu aurora fon (Android 12+ da elave real blur) */
    private static final class Backdrop extends View {
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final ValueAnimator anim = ValueAnimator.ofFloat(0f, 1f);
        private float t;
        private LinearGradient lg;
        private int lw, lh;

        Backdrop(Context c) {
            super(c);
            if (Build.VERSION.SDK_INT >= 31) {
                setRenderEffect(RenderEffect.createBlurEffect(60f, 60f, Shader.TileMode.CLAMP));
            }
            anim.setDuration(48000);
            anim.setRepeatCount(ValueAnimator.INFINITE);
            anim.setInterpolator(new LinearInterpolator());
            anim.addUpdateListener(new ValueAnimator.AnimatorUpdateListener() {
                @Override public void onAnimationUpdate(ValueAnimator a) { t = (Float) a.getAnimatedValue(); invalidate(); }
            });
        }

        @Override protected void onAttachedToWindow() { super.onAttachedToWindow(); anim.start(); }
        @Override protected void onDetachedFromWindow() { anim.cancel(); super.onDetachedFromWindow(); }

        @Override protected void onDraw(Canvas c) {
            final int w = getWidth(), h = getHeight();
            if (lg == null || lw != w || lh != h) {
                lg = new LinearGradient(0, 0, 0, h, 0xFF05060B, 0xFF0B0C16, Shader.TileMode.CLAMP);
                lw = w; lh = h;
            }
            p.setShader(lg);
            c.drawRect(0, 0, w, h, p);
            final float a = t * (float) (Math.PI * 2);
            blob(c, w * (0.18f + 0.08f * (float) Math.sin(a)), h * (0.28f + 0.12f * (float) Math.cos(a)), h * 1.05f, 0x700A84FF);
            blob(c, w * (0.86f + 0.06f * (float) Math.cos(a * 1.3f)), h * (0.76f + 0.10f * (float) Math.sin(a)), h * 0.95f, 0x60BF5AF2);
            blob(c, w * (0.55f + 0.12f * (float) Math.sin(a * 2.1f)), h * (0.10f + 0.06f * (float) Math.cos(a)), h * 0.55f, 0x3830D5C8);
            blob(c, w * (0.10f + 0.05f * (float) Math.cos(a * 1.7f)), h * (0.90f + 0.06f * (float) Math.sin(a * 1.4f)), h * 0.5f, 0x38FF375F);
            p.setShader(null);
        }

        private void blob(Canvas c, float x, float y, float r, int col) {
            p.setShader(new RadialGradient(x, y, r, col, col & 0x00FFFFFF, Shader.TileMode.CLAMP));
            c.drawCircle(x, y, r, p);
        }
    }

    /** yan menyu elementi (iOS "pill" secimi) */
    private static final class NavItem extends View {
        private final int type;
        private final String label;
        private final float dp;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path path = new Path();
        private final RectF r = new RectF();
        private float sel;
        private ValueAnimator anim;

        NavItem(Context c, int type, String label, float dp) {
            super(c);
            this.type = type; this.label = label; this.dp = dp;
            setClickable(true);
        }

        void setSelectedAnimated(boolean on) {
            if (anim != null) anim.cancel();
            anim = ValueAnimator.ofFloat(sel, on ? 1f : 0f);
            anim.setDuration(240);
            anim.setInterpolator(new DecelerateInterpolator(1.4f));
            anim.addUpdateListener(new ValueAnimator.AnimatorUpdateListener() {
                @Override public void onAnimationUpdate(ValueAnimator a) { sel = (Float) a.getAnimatedValue(); invalidate(); }
            });
            anim.start();
        }

        @Override protected void onDraw(Canvas c) {
            final float w = getWidth(), h = getHeight();
            final float selC = Math.max(0f, Math.min(1f, sel));
            if (selC > 0.01f) {
                p.setStyle(Paint.Style.FILL);
                p.setShader(null);
                p.setColor(Color.argb((int) (46 * selC), 255, 255, 255));
                r.set(0, 0, w, h);
                c.drawRoundRect(r, 16 * dp, 16 * dp, p);
            }
            final int col = blend(0xFFA0A4B8, 0xFFFFFFFF, selC);
            p.setColor(col);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(1.9f * dp);
            p.setStrokeCap(Paint.Cap.ROUND);
            p.setStrokeJoin(Paint.Join.ROUND);
            final float cx = 24 * dp, cy = h / 2f, u = dp;
            path.reset();
            switch (type) {
                case 0: // play
                    p.setStyle(Paint.Style.FILL);
                    path.moveTo(cx - 4 * u, cy - 7 * u); path.lineTo(cx + 7 * u, cy); path.lineTo(cx - 4 * u, cy + 7 * u); path.close();
                    c.drawPath(path, p);
                    break;
                case 1: // data / disk
                    c.drawRoundRect(cx - 8 * u, cy - 7 * u, cx + 8 * u, cy + 7 * u, 3 * u, 3 * u, p);
                    c.drawLine(cx - 8 * u, cy + 1 * u, cx + 8 * u, cy + 1 * u, p);
                    c.drawLine(cx - 4 * u, cy + 4.5f * u, cx - 1 * u, cy + 4.5f * u, p);
                    break;
                case 2: // slayderler
                    c.drawLine(cx - 8 * u, cy - 4 * u, cx + 8 * u, cy - 4 * u, p);
                    c.drawLine(cx - 8 * u, cy + 4 * u, cx + 8 * u, cy + 4 * u, p);
                    p.setStyle(Paint.Style.FILL);
                    c.drawCircle(cx - 2 * u, cy - 4 * u, 2.6f * u, p);
                    c.drawCircle(cx + 3 * u, cy + 4 * u, 2.6f * u, p);
                    break;
                default: // info
                    c.drawCircle(cx, cy, 8.5f * u, p);
                    c.drawLine(cx, cy - 0.5f * u, cx, cy + 4 * u, p);
                    p.setStyle(Paint.Style.FILL);
                    c.drawCircle(cx, cy - 4 * u, 1.2f * u, p);
                    break;
            }
            p.setStyle(Paint.Style.FILL);
            p.setTextSize(15 * dp);
            p.setTypeface(selC > 0.5f ? Typeface.create("sans-serif-medium", Typeface.BOLD) : Typeface.DEFAULT);
            c.drawText(label, 46 * dp, cy + 5.2f * dp, p);
        }

        private static int blend(int a, int b, float t) {
            return Color.rgb((int) (Color.red(a) + (Color.red(b) - Color.red(a)) * t),
                             (int) (Color.green(a) + (Color.green(b) - Color.green(a)) * t),
                             (int) (Color.blue(a) + (Color.blue(b) - Color.blue(a)) * t));
        }
    }

    /** boyuk BASLA duymesi — kapsul formasi, nebz kimi parlaqliq + isiq zolagi */
    private static final class StartBtn extends View {
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF r = new RectF();
        private final Path rp = new Path();
        private final float dp;
        private final ValueAnimator shimmer = ValueAnimator.ofFloat(0f, 1f);
        private final ValueAnimator pulse = ValueAnimator.ofFloat(0f, 1f);
        private float sh, pulseT, busyT;
        private boolean enabledLook = true, busy;
        private String label = "BAŞLA";

        StartBtn(Context c, float dp) {
            super(c);
            this.dp = dp;
            setClickable(true);
            shimmer.setDuration(2400);
            shimmer.setRepeatCount(ValueAnimator.INFINITE);
            shimmer.setInterpolator(new LinearInterpolator());
            shimmer.addUpdateListener(new ValueAnimator.AnimatorUpdateListener() {
                @Override public void onAnimationUpdate(ValueAnimator a) {
                    sh = (Float) a.getAnimatedValue();
                    if (busy) busyT += 0.12f;
                    invalidate();
                }
            });
            pulse.setDuration(1800);
            pulse.setRepeatCount(ValueAnimator.INFINITE);
            pulse.setRepeatMode(ValueAnimator.REVERSE);
            pulse.setInterpolator(new AccelerateDecelerateInterpolator());
            pulse.addUpdateListener(new ValueAnimator.AnimatorUpdateListener() {
                @Override public void onAnimationUpdate(ValueAnimator a) { pulseT = (Float) a.getAnimatedValue(); invalidate(); }
            });
        }

        void setState(boolean ok, String text) { enabledLook = ok; label = text; invalidate(); }

        void setBusy(boolean b) { busy = b; if (b) label = "Yüklənir..."; else if (enabledLook) label = "BAŞLA"; invalidate(); }

        @Override protected void onAttachedToWindow() { super.onAttachedToWindow(); shimmer.start(); pulse.start(); }
        @Override protected void onDetachedFromWindow() { shimmer.cancel(); pulse.cancel(); super.onDetachedFromWindow(); }

        @Override public boolean onTouchEvent(MotionEvent e) {
            int a = e.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN) { animate().scaleX(0.97f).scaleY(0.97f).setDuration(90).start(); }
            else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) { animate().scaleX(1f).scaleY(1f).setDuration(160).setInterpolator(new OvershootInterpolator(2.4f)).start(); }
            return super.onTouchEvent(e);
        }

        @Override protected void onDraw(Canvas c) {
            final float w = getWidth(), h = getHeight(), rad = h / 2f;

            if (enabledLook && !busy) {
                final float glowA = 0.10f + 0.12f * pulseT;
                final float grow = pulseT * 6f * dp;
                r.set(-grow, -grow, w + grow, h + grow);
                p.setStyle(Paint.Style.FILL);
                p.setShader(null);
                p.setColor(Color.argb((int) (glowA * 255), 10, 132, 255));
                c.drawRoundRect(r, rad + grow, rad + grow, p);
            }

            r.set(0, 0, w, h);
            p.setStyle(Paint.Style.FILL);
            p.setShader(null);
            if (enabledLook) {
                p.setShader(new LinearGradient(0, 0, w, 0, C_ACC, C_ACC2, Shader.TileMode.CLAMP));
            } else {
                p.setColor(0x26FFFFFF);
            }
            c.drawRoundRect(r, rad, rad, p);
            p.setShader(null);

            if (enabledLook && !busy) {
                final float x = -w * 0.3f + (w * 1.6f) * sh;
                p.setShader(new LinearGradient(x, 0, x + w * 0.28f, 0, 0x00FFFFFF, 0x40FFFFFF, Shader.TileMode.CLAMP));
                c.save();
                c.clipPath(roundPath(w, h, rad));
                c.drawRect(x, 0, x + w * 0.28f, h, p);
                c.restore();
                p.setShader(null);
            }

            p.setColor(enabledLook ? Color.WHITE : 0x99FFFFFF);
            p.setTextSize(17 * dp);
            p.setTypeface(Typeface.create("sans-serif-medium", Typeface.BOLD));
            p.setLetterSpacing(0.14f);
            final float tw = p.measureText(label);
            float tx = (w - tw) / 2f;
            if (busy) {
                tx += 10 * dp;
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(2.4f * dp);
                p.setStrokeCap(Paint.Cap.ROUND);
                r.set(tx - 30 * dp, h / 2f - 8 * dp, tx - 14 * dp, h / 2f + 8 * dp);
                c.drawArc(r, busyT * 57f, 250f, false, p);
                p.setStyle(Paint.Style.FILL);
            }
            c.drawText(label, tx, h / 2f + 6.2f * dp, p);
            p.setLetterSpacing(0f);
        }

        private Path roundPath(float w, float h, float rad) {
            rp.reset();
            rp.addRoundRect(new RectF(0, 0, w, h), rad, rad, Path.Direction.CW);
            return rp;
        }
    }

    /** iOS tipli acar */
    private static final class Sw extends View {
        interface Listener { void onChange(boolean checked); }
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF r = new RectF();
        private final float dp;
        private boolean on;
        private float t;
        private Listener l;

        Sw(Context c, float dp, boolean on) {
            super(c);
            this.dp = dp; this.on = on; this.t = on ? 1f : 0f;
            setClickable(true);
            setOnClickListener(new OnClickListener() {
                @Override public void onClick(View v) {
                    Sw.this.on = !Sw.this.on;
                    ValueAnimator a = ValueAnimator.ofFloat(t, Sw.this.on ? 1f : 0f);
                    a.setDuration(220);
                    a.setInterpolator(new DecelerateInterpolator(1.5f));
                    a.addUpdateListener(new ValueAnimator.AnimatorUpdateListener() {
                        @Override public void onAnimationUpdate(ValueAnimator an) { t = Math.max(0f, Math.min(1f, (Float) an.getAnimatedValue())); invalidate(); }
                    });
                    a.start();
                    if (l != null) l.onChange(Sw.this.on);
                }
            });
        }

        void setListener(Listener l) { this.l = l; }

        @Override protected void onDraw(Canvas c) {
            final float w = getWidth(), h = getHeight();
            r.set(0, 0, w, h);
            p.setStyle(Paint.Style.FILL);
            // off: yarimseffaf boz  ->  on: iOS yasili (48,209,88)
            p.setColor(Color.argb((int) (90 + 165 * t), (int) (120 + (48 - 120) * t), (int) (120 + (209 - 120) * t), (int) (128 + (88 - 128) * t)));
            c.drawRoundRect(r, h / 2f, h / 2f, p);
            final float cx = h / 2f + t * (w - h), cy = h / 2f, rad = h / 2f - 2.5f * dp;
            p.setColor(0x33000000);
            c.drawCircle(cx, cy + dp, rad, p);
            p.setColor(Color.WHITE);
            c.drawCircle(cx, cy, rad, p);
        }
    }

    /** slayder */
    private static final class Sl extends View {
        interface Listener { void onValue(float v, boolean fin); }
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF r = new RectF();
        private final float dp, min, max;
        private float val;
        private Listener l;

        Sl(Context c, float dp, float min, float max, float val) {
            super(c);
            this.dp = dp; this.min = min; this.max = max;
            this.val = Math.max(min, Math.min(max, val));
        }

        void setListener(Listener l) { this.l = l; }

        @Override public boolean onTouchEvent(MotionEvent e) {
            final float pad = 14 * dp;
            final float f = Math.max(0f, Math.min(1f, (e.getX() - pad) / Math.max(1f, getWidth() - 2 * pad)));
            final int a = e.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN) getParent().requestDisallowInterceptTouchEvent(true);
            if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_MOVE || a == MotionEvent.ACTION_UP) {
                val = Math.round(min + f * (max - min));
                invalidate();
                if (l != null) l.onValue(val, a == MotionEvent.ACTION_UP);
                return true;
            }
            return a == MotionEvent.ACTION_CANCEL;
        }

        @Override protected void onDraw(Canvas c) {
            final float w = getWidth(), h = getHeight(), pad = 14 * dp;
            final float f = (val - min) / (max - min);
            final float x = pad + f * (w - 2 * pad), cy = h / 2f;
            p.setStyle(Paint.Style.FILL);
            p.setColor(0x2EFFFFFF);
            r.set(pad, cy - 2 * dp, w - pad, cy + 2 * dp);
            c.drawRoundRect(r, 2 * dp, 2 * dp, p);
            p.setShader(new LinearGradient(pad, 0, Math.max(x, pad + 1), 0, C_ACC, C_ACC2, Shader.TileMode.CLAMP));
            r.set(pad, cy - 2 * dp, x, cy + 2 * dp);
            c.drawRoundRect(r, 2 * dp, 2 * dp, p);
            p.setShader(null);
            p.setColor(0x44000000);
            c.drawCircle(x, cy + 1.5f * dp, 11 * dp, p);
            p.setColor(Color.WHITE);
            c.drawCircle(x, cy, 10.5f * dp, p);
        }
    }
}