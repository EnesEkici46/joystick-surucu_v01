// ayar_v4.cpp — joypad ayar ve besleme uygulaması (sürüm 4). GPL-3.0-or-later.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <winioctl.h>
#include <commctrl.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <cfgmgr32.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <objidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <math.h>
#include <algorithm>
#include <vector>

using std::min;
using std::max;
#include <gdiplus.h>
#include "joypad.h"
#include "kurulum.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "msimg32.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif

// Xbox tuş bitleri
#define XB_DPAD_UP    0x0001u
#define XB_DPAD_DOWN  0x0002u
#define XB_DPAD_LEFT  0x0004u
#define XB_DPAD_RIGHT 0x0008u
#define XB_START      0x0010u
#define XB_BACK       0x0020u
#define XB_LTHUMB     0x0040u
#define XB_RTHUMB     0x0080u
#define XB_LB         0x0100u
#define XB_RB         0x0200u
#define XB_GUIDE      0x0400u
#define XB_A          0x1000u
#define XB_B          0x2000u
#define XB_X          0x4000u
#define XB_Y          0x8000u
#define XB_LT         0x10000u
#define XB_RT         0x20000u

static void UpdateTimerRate(bool need_fast);

static constexpr int PLAYER_COUNT      = 2;
static constexpr int BTN_COUNT         = 17;
static constexpr int BTN_IDX_BACK      = 8;
static constexpr int BTN_IDX_START     = 9;
static constexpr int BTN_IDX_GUIDE     = 16;
static constexpr int BTN_IDX_PRECISION = 17;
static constexpr int UI_BTN_ROWS       = 18;
static constexpr int AXIS_COUNT        = 4;
static constexpr int BOUNDARY_BINS     = 36;

static constexpr UINT_PTR IDT_UI_TIMER      = 1;
static constexpr UINT_PTR IDT_PROFILE_TIMER = 2;
static constexpr int IDH_TOGGLE_PAD         = 1;

// Koyu tema renkleri
static constexpr DWORD COL_BG         = 0xFF14161Bu;
static constexpr DWORD COL_CARD       = 0xFF1C1F26u;
static constexpr DWORD COL_SUBCARD    = 0xFF171A21u;
static constexpr DWORD COL_BORDER     = 0xFF2A2E38u;
static constexpr DWORD COL_TEXT       = 0xFFE6E8EEu;
static constexpr DWORD COL_SUBTEXT    = 0xFF8B91A0u;
static constexpr DWORD COL_ACCENT     = 0xFF22C55Eu;
static constexpr DWORD COL_WARN       = 0xFFF59E0Bu;
static constexpr DWORD COL_ERR        = 0xFFEF4444u;
static constexpr DWORD COL_BLUE       = 0xFF3B82F6u;
static constexpr DWORD COL_YELLOW     = 0xFFFACC15u;

struct BTN_DEF {
    const WCHAR *key;
    const WCHAR *short_lbl;
    const WCHAR *ui_name;
    const WCHAR *badge;
    DWORD badge_col;
    DWORD xb_mask;
    int def_joy_btn;
};

static const BTN_DEF g_btn_defs[BTN_COUNT] = {
    { L"A",          L"A",     L"A",               L"A",  COL_ACCENT,   XB_A,          3  },
    { L"B",          L"B",     L"B",               L"B",  COL_ERR,      XB_B,          2  },
    { L"X",          L"X",     L"X",               L"X",  COL_BLUE,     XB_X,          4  },
    { L"Y",          L"Y",     L"Y",               L"Y",  COL_YELLOW,   XB_Y,          1  },
    { L"LB",         L"LB",    L"Sol omuz LB",     L"LB", 0xFF38BDF8u,  XB_LB,         7  },
    { L"RB",         L"RB",    L"Sağ omuz RB",     L"RB", 0xFF38BDF8u,  XB_RB,         8  },
    { L"LT",         L"LT",    L"Sol tetik LT",    L"LT", 0xFFA78BFAu,  XB_LT,         5  },
    { L"RT",         L"RT",    L"Sağ tetik RT",    L"RT", 0xFFA78BFAu,  XB_RT,         6  },
    { L"BACK",       L"BACK",  L"Geri",            L"⧉",  0xFF94A3B8u,  XB_BACK,       9  },
    { L"START",      L"START", L"Başlat",          L"≡",  0xFF94A3B8u,  XB_START,      10 },
    { L"LS",         L"LS",    L"Sol çubuk basma", L"LS", 0xFF2DD4BFu,  XB_LTHUMB,     11 },
    { L"RS",         L"RS",    L"Sağ çubuk basma", L"RS", 0xFF2DD4BFu,  XB_RTHUMB,     12 },
    { L"DPAD_UP",    L"↑",     L"D-pad yukarı",    L"▲",  0xFFFB923Cu,  XB_DPAD_UP,    0  },
    { L"DPAD_DOWN",  L"↓",     L"D-pad aşağı",     L"▼",  0xFFFB923Cu,  XB_DPAD_DOWN,  0  },
    { L"DPAD_LEFT",  L"←",     L"D-pad sol",       L"◀",  0xFFFB923Cu,  XB_DPAD_LEFT,  0  },
    { L"DPAD_RIGHT", L"→",     L"D-pad sağ",       L"▶",  0xFFFB923Cu,  XB_DPAD_RIGHT, 0  },
    { L"GUIDE",      L"Guide", L"Xbox tuşu",       L"⊗",  COL_ACCENT,   XB_GUIDE,      0  }
};

struct AXIS_DEF {
    const WCHAR *key;
    const WCHAR *inv_key;
    const WCHAR *label;
    const WCHAR *short_xy;
    const WCHAR *dir_hint;
    int def_axis;
    int def_inv;
};

static const AXIS_DEF g_axis_defs[AXIS_COUNT] = {
    { L"LX", L"LX_TERS", L"LX", L"X", L"sağa",   0, 0 },
    { L"LY", L"LY_TERS", L"LY", L"Y", L"yukarı", 1, 1 },
    { L"RX", L"RX_TERS", L"RX", L"X", L"sağa",   2, 0 },
    { L"RY", L"RY_TERS", L"RY", L"Y", L"yukarı", 3, 1 }
};

struct CONFIG {
    int btn_map[BTN_COUNT];   // 0..32 (0 = atanmamış)
    int precision_btn;        // 0..32: Hassas mod tuşu (Xbox çıktısı yok)
    int precision_rate;       // 20..90 yüzde: Hassas mod oranı
    int btn_hold_ms;          // 0..100 ms: Kısa basış minimum tutma (TUS_TUTMA)
    int btn_debounce_ms;      // 0..30 ms: Kontak titreşim koruması (TITRESIM_KORUMA)
    int combo_guide;          // 0 veya 1: Geri + Başlat 0,5 sn = Xbox tuşu
    int axis_map[AXIS_COUNT]; // -1..3 (-1 = yok, 0=x, 1=y, 2=z, 3=r)
    int axis_inv[AXIS_COUNT]; // 0 veya 1
    int deadzone;             // 0..50 yüzde
    int outer;                // 0..40 yüzde: dış bölge
    int sens;                 // 0..100: hassasiyet eğrisi, 50 = doğrusal
    int jitter;               // 0..10: titreme süzgeci
    int magnet_deg;           // 0..15 derece: yön mıknatısı (0 = kapalı)
    int circular_dz;          // 0 veya 1: dairesel ölü bölge
    int pov_dpad;             // 0 veya 1
    int poll_ms;              // 1, 2 veya 4 ms: okuma aralığı (ARALIK_MS)
    int calib_enabled;        // 0 veya 1
    int calib_min[4];         // ham X, Y, Z, R alt
    int calib_mid[4];         // ham X, Y, Z, R merkez
    int calib_max[4];         // ham X, Y, Z, R üst
    WCHAR game_exe[MAX_PATH]; // [profil] OYUN=
};

struct ProfileEntry {
    WCHAR name[64];
    WCHAR game_exe[MAX_PATH];
};

enum PadState {
    PAD_CLOSED = 0,
    PAD_OPEN   = 1,
    PAD_ERROR  = 2
};

enum ToastKind {
    TOAST_INFO = 0,
    TOAST_OK   = 1,
    TOAST_WARN = 2,
    TOAST_ERR  = 3
};

enum HitType {
    HIT_NONE = 0,
    HIT_PLAYER_TAB,
    HIT_P2_ENABLE_TOGGLE,
    HIT_JOY_MENU,
    HIT_TOGGLE_PAD,
    HIT_PROFILE_MENU,
    HIT_AUTO_PROFILE_TOGGLE,
    HIT_REFRESH_JOY,
    HIT_PREVIEW_BTN,
    HIT_TAB,
    HIT_ROW_ASSIGN,
    HIT_ROW_CLEAR,
    HIT_PRESS_CNT_RESET,
    HIT_COMBO_GUIDE_TOGGLE,
    HIT_CALIB_START,
    HIT_CALIB_RESET,
    HIT_CALIB_APPLY,
    HIT_CALIB_CANCEL,
    HIT_AUTO_DZ_BTN,
    HIT_TRAIL_RESET,
    HIT_AXIS_CYCLE,
    HIT_AXIS_INV,
    HIT_AXIS_DETECT,
    HIT_SLIDER_DZ,
    HIT_MAGNET_TOGGLE,
    HIT_CIRC_DZ_TOGGLE,
    HIT_POV_TOGGLE,
    HIT_POLL_RATE,
    HIT_BTN_DEFAULT,
    HIT_BTN_SAVE,
    HIT_APP_DRIVER,
    HIT_APP_REMOVE,
    HIT_APP_SHORTCUT,
    HIT_APP_INSTALL_APP,
    HIT_APP_OPEN_DATA,
    HIT_APP_ADD_PAD
};

struct HitKey {
    HitType type = HIT_NONE;
    int index = -1;
    bool operator==(const HitKey &o) const { return type == o.type && index == o.index; }
    bool operator!=(const HitKey &o) const { return !(*this == o); }
};

struct HitItem {
    HitKey key;
    Gdiplus::RectF rect;
    bool is_circle = false;
    float cx = 0.0f;
    float cy = 0.0f;
    float radius = 0.0f;
};

struct TrailPoint {
    double ms;
    float nx;
    float ny;
};

// Kısa basış koruması: tek tuş durumu (besleme iş parçacığına özel)
struct ShortPressBtnState {
    bool held_out = false;
    bool raw_prev = false;
    bool ever_pressed = false;
    double press_start_ms = 0.0;
    double last_raw_up_ms = -100000.0;
    double logical_rel_ms = -100000.0;
    double ui_glow_until_ms = 0.0;
};

// Her oyuncu için bağımsız durum ve kilit
struct PlayerState {
    int player_idx = 0;
    CRITICAL_SECTION cs{};
    BOOL enabled = TRUE;
    CONFIG cfg{};
    BOOL dirty = FALSE;
    int profile_idx = 0;

    int preferred_joy_id = -1;     // -1: otomatik, 0..15: seçili winmm id
    bool joy_explicit_none = false; // kullanıcı "Yok" seçtiyse
    int joy_id = -1;
    volatile LONG active_joy_id_atomic = -1;
    JOYCAPSW joy_caps{};
    BOOL joy_ok = FALSE;
    BOOL joy_had_conn = FALSE;
    BOOL joy_disconnected = FALSE;

    JOYINFOEX raw_joy{};
    DWORD held_joy_buttons = 0;
    DWORD ui_joy_buttons = 0;
    JOYPAD_REPORT out_rep{};
    DWORD out_buttons_ext = 0;
    DWORD ui_buttons_ext = 0;
    BOOL precision_active = FALSE;
    BOOL ui_precision_active = FALSE;
    BOOL digital_mode_warn = FALSE;

    // son 10 sn basış sayacı
    std::vector<double> press_times_ms[32];

    // çubuk izi (2 sn) ve 36 dilim sınır haritası
    std::vector<TrailPoint> trail[2];
    float boundary_max[2][BOUNDARY_BINS] = {};

    // gecikme ölçer ve döngü sıklığı
    double avg_latency_ms = 0.0;
    int actual_hz = 0;

    // Kalibrasyon sihirbazı durumu
    int calib_step = 0;
    ULONGLONG calib_phase_start = 0;
    double calib_sum[4] = {};
    DWORD calib_samples = 0;
    DWORD calib_min[4] = {};
    DWORD calib_max[4] = {};
    DWORD calib_center[4] = {};
    bool calib_axis_ok[4] = {};

    // otomatik ölü bölge ölçümü (3 sn)
    bool auto_dz_active = false;
    double auto_dz_start_ms = 0.0;
    double auto_dz_max_l = 0.0;
    double auto_dz_max_r = 0.0;
    DWORD auto_dz_samples = 0;

    // Sanal kol ve sürücü yeniden bağlanma durumu
    HANDLE pad = INVALID_HANDLE_VALUE;
    BOOL pad_active = FALSE;
    PadState pad_state = PAD_CLOSED;
    WCHAR pad_status[160] = L"Sanal kol kapalı";
    bool drv_reconnecting = false;
    int drv_retry_count = 0;
    double drv_last_retry_ms = 0.0;

    HANDLE thread = nullptr;
    volatile LONG rescan_req = 1;
};

static PlayerState g_players[PLAYER_COUNT];
static int g_sel_player = 0;
static int g_p2_enabled = 0;
static int g_last_magnet_deg[PLAYER_COUNT] = { 6, 6 };

static LARGE_INTEGER g_qpc_freq{};
static HANDLE g_stop_event = nullptr;

// Çubuk sağlığı geçmişi (profiller\saglik.csv)
static WCHAR g_health_csv_path[MAX_PATH];
static bool g_health_has_data = false;
static double g_health_first_pct = 0.0;
static double g_health_last_pct = 0.0;

// Arayüz ve profil durumu
static HWND g_hwnd = nullptr;
static HINSTANCE g_hinst = nullptr;
static UINT g_dpi = 96;
static WCHAR g_exe_dir[MAX_PATH];
static WCHAR g_data_dir[MAX_PATH];      // %APPDATA%\Joypad\ (ayarlar, profiller)
static KurulumDurum g_kurulum{};
static bool g_kurulum_mesgul = false;
static float g_scroll_app = 0.0f;
static float g_max_scroll_app = 0.0f;
static HANDLE g_tek_kopya = nullptr;
static WCHAR g_app_ini_path[MAX_PATH];
static WCHAR g_profiles_dir[MAX_PATH];
static std::vector<ProfileEntry> g_profiles;
static int g_auto_profile = 1;
static Gdiplus::RectF g_profile_pill_rect;
static Gdiplus::RectF g_joy_pill_rect;

static BOOL g_hotkey_ok = FALSE;
static bool g_fast_timer = false;
static bool g_modal_open = false;

static int g_active_tab = 0; // 0: Tuşlar, 1: Çubuklar
static float g_scroll_btns = 0.0f;
static float g_max_scroll_btns = 0.0f;
static float g_scroll_sticks = 0.0f;
static float g_max_scroll_sticks = 0.0f;
static Gdiplus::RectF g_right_card_rect;

static constexpr int SLIDER_COUNT = 8;
struct SLIDER_DEF {
    const WCHAR *title;
    int min_val;
    int max_val;
};
static const SLIDER_DEF g_slider_defs[SLIDER_COUNT] = {
    { L"Ölü bölge (ortadaki boşluk)",        0,  50  },
    { L"Dış bölge (sona varmadan tam değer)", 0,  40  },
    { L"Hassasiyet eğrisi",                  0,  100 },
    { L"Titreme süzgeci",                    0,  10  },
    { L"Yön mıknatısı",                      0,  15  },
    { L"Hassas mod oranı",                   20, 90  },
    { L"Kısa basış tutma (TUS_TUTMA)",       0,  100 },
    { L"Titreşim koruması (TITRESIM_KORUMA)", 0, 30  }
};
static Gdiplus::RectF g_slider_rect[SLIDER_COUNT];
static int g_drag_slider = 0;

static int *SliderField(CONFIG *c, int idx)
{
    if (idx == 0) return &c->deadzone;
    if (idx == 1) return &c->outer;
    if (idx == 2) return &c->sens;
    if (idx == 3) return &c->jitter;
    if (idx == 4) return &c->magnet_deg;
    if (idx == 5) return &c->precision_rate;
    if (idx == 6) return &c->btn_hold_ms;
    return &c->btn_debounce_ms;
}

static std::vector<HitItem> g_hits;
static HitKey g_hover;
static HitKey g_pressed;
static bool g_dragging_dz = false;
static bool g_tracking_mouse = false;

// Tuş yakalama / eksen algılama (seçili oyuncu üzerinde)
static int g_capture_btn = -1;
static ULONGLONG g_capture_start = 0;
static DWORD g_capture_init_btns = 0;

static int g_detect_axis = -1;
static ULONGLONG g_detect_start = 0;
static DWORD g_detect_init_raw[4] = {};

// Kısa bildirim (toast) — arka plan iş parçacıklarından güvenli erişim için ayrı kilit
static CRITICAL_SECTION g_toast_cs;
static WCHAR g_toast_msg[192] = L"";
static ToastKind g_toast_kind = TOAST_INFO;
static ULONGLONG g_toast_start = 0;
static ULONGLONG g_toast_until = 0;

// Yumuşak anahtar animasyonları (0..1)
static float g_anim_inv[AXIS_COUNT] = { 0.0f, 1.0f, 0.0f, 1.0f };
static float g_anim_pov = 1.0f;
static float g_anim_circ_dz = 1.0f;
static float g_anim_combo_guide = 1.0f;
static float g_anim_magnet = 0.0f;
static float g_anim_auto_prof = 1.0f;
static float g_anim_p2_enable = 0.0f;

// Çift tampon bellek yüzeyi
static HDC g_mem_dc = nullptr;
static HBITMAP g_mem_bmp = nullptr;
static HBITMAP g_old_bmp = nullptr;
static int g_buf_w = 0;
static int g_buf_h = 0;

static double QpcNowMs()
{
    LARGE_INTEGER c{};
    QueryPerformanceCounter(&c);
    if (g_qpc_freq.QuadPart <= 0) return static_cast<double>(GetTickCount64());
    return static_cast<double>(c.QuadPart) * 1000.0 / static_cast<double>(g_qpc_freq.QuadPart);
}

static int SI(int v)
{
    return MulDiv(v, static_cast<int>(g_dpi), 96);
}

static float SF(float v)
{
    return v * static_cast<float>(g_dpi) / 96.0f;
}

static int ClampInt(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float ClampF(float v, float lo, float hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static double ClampD(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static SHORT DoubleToShortAxis(double v)
{
    double cl = ClampD(v, -1.0, 1.0);
    return static_cast<SHORT>(cl >= 0.0 ? (cl * 32767.0 + 0.5) : (cl * 32767.0 - 0.5));
}

static int SanitizePollMs(int ms)
{
    if (ms <= 1) return 1;
    if (ms <= 3) return 2;
    return 4;
}

static Gdiplus::Color CArgb(DWORD argb)
{
    return Gdiplus::Color(static_cast<Gdiplus::ARGB>(argb));
}

static Gdiplus::Color CAlpha(DWORD rgb, int alpha)
{
    DWORD a = static_cast<DWORD>(ClampInt(alpha, 0, 255)) << 24;
    return Gdiplus::Color(static_cast<Gdiplus::ARGB>((rgb & 0x00FFFFFFu) | a));
}

static Gdiplus::Color CBlend(DWORD c1, DWORD c2, float t)
{
    t = ClampF(t, 0.0f, 1.0f);
    int r1 = static_cast<int>((c1 >> 16) & 0xFFu);
    int g1 = static_cast<int>((c1 >> 8) & 0xFFu);
    int b1 = static_cast<int>(c1 & 0xFFu);
    int r2 = static_cast<int>((c2 >> 16) & 0xFFu);
    int g2 = static_cast<int>((c2 >> 8) & 0xFFu);
    int b2 = static_cast<int>(c2 & 0xFFu);
    BYTE r = static_cast<BYTE>(ClampInt(static_cast<int>(r1 + (r2 - r1) * t + 0.5f), 0, 255));
    BYTE g = static_cast<BYTE>(ClampInt(static_cast<int>(g1 + (g2 - g1) * t + 0.5f), 0, 255));
    BYTE b = static_cast<BYTE>(ClampInt(static_cast<int>(b1 + (b2 - b1) * t + 0.5f), 0, 255));
    return Gdiplus::Color(255, r, g, b);
}

static void QueueToast(const WCHAR *msg, ToastKind kind, DWORD duration_ms = 4000)
{
    ULONGLONG now = GetTickCount64();
    EnterCriticalSection(&g_toast_cs);
    wcscpy_s(g_toast_msg, 192, msg);
    g_toast_kind = kind;
    g_toast_start = now;
    g_toast_until = now + duration_ms;
    LeaveCriticalSection(&g_toast_cs);
}

static void ShowToast(const WCHAR *msg, ToastKind kind, DWORD duration_ms = 4000)
{
    QueueToast(msg, kind, duration_ms);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static bool AnyPlayerDirty()
{
    bool d = false;
    for (int i = 0; i < PLAYER_COUNT; i++) {
        EnterCriticalSection(&g_players[i].cs);
        if (g_players[i].dirty) d = true;
        LeaveCriticalSection(&g_players[i].cs);
    }
    return d;
}

static void UpdateWindowTitle()
{
    if (!g_hwnd) return;
    const WCHAR *want = AnyPlayerDirty() ? L"Joypad *" : L"Joypad";
    WCHAR cur[128] = {};
    GetWindowTextW(g_hwnd, cur, 128);
    if (wcscmp(cur, want) != 0) {
        SetWindowTextW(g_hwnd, want);
    }
}

static void SyncAnimImmediate(const CONFIG &c)
{
    for (int i = 0; i < AXIS_COUNT; i++) {
        g_anim_inv[i] = c.axis_inv[i] ? 1.0f : 0.0f;
    }
    g_anim_pov = c.pov_dpad ? 1.0f : 0.0f;
    g_anim_circ_dz = c.circular_dz ? 1.0f : 0.0f;
    g_anim_combo_guide = c.combo_guide ? 1.0f : 0.0f;
    g_anim_magnet = (c.magnet_deg > 0) ? 1.0f : 0.0f;
    g_anim_auto_prof = g_auto_profile ? 1.0f : 0.0f;
    g_anim_p2_enable = g_p2_enabled ? 1.0f : 0.0f;
}

static void SetDefaultConfig(CONFIG *c, bool keep_game = false)
{
    WCHAR prev_game[MAX_PATH] = {};
    if (keep_game) {
        wcscpy_s(prev_game, MAX_PATH, c->game_exe);
    }
    memset(c, 0, sizeof(*c));
    for (int i = 0; i < BTN_COUNT; i++) {
        c->btn_map[i] = g_btn_defs[i].def_joy_btn;
    }
    c->precision_btn = 0;
    c->precision_rate = 50;
    c->btn_hold_ms = 50;
    c->btn_debounce_ms = 8;
    c->combo_guide = 1;
    for (int i = 0; i < AXIS_COUNT; i++) {
        c->axis_map[i] = g_axis_defs[i].def_axis;
        c->axis_inv[i] = g_axis_defs[i].def_inv;
    }
    c->deadzone = 8;
    c->outer = 5;
    c->sens = 50;
    c->jitter = 3;
    c->magnet_deg = 0;
    c->circular_dz = 1;
    c->pov_dpad = 1;
    c->poll_ms = 2;
    c->calib_enabled = 0;
    if (keep_game) {
        wcscpy_s(c->game_exe, MAX_PATH, prev_game);
    }
}

static void InitAppPaths()
{
    DWORD len = GetModuleFileNameW(nullptr, g_exe_dir, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) {
        wcscpy_s(g_exe_dir, MAX_PATH, L".\\");
    } else {
        WCHAR *slash = wcsrchr(g_exe_dir, L'\\');
        if (slash) *(slash + 1) = L'\0';
        else wcscpy_s(g_exe_dir, MAX_PATH, L".\\");
    }
    // Ayarlar exe'nin yaninda degil kullanicinin %APPDATA%\Joypad klasorunde (exe Program Files'ta olabilir).
    if (Kurulum_VeriKlasoru(g_data_dir, MAX_PATH)) {
        Kurulum_EskiAyarlariTasi(g_exe_dir, g_data_dir);
    } else {
        wcscpy_s(g_data_dir, MAX_PATH, g_exe_dir);
    }
    _snwprintf_s(g_app_ini_path, MAX_PATH, _TRUNCATE, L"%sjoypad.ini", g_data_dir);
    _snwprintf_s(g_profiles_dir, MAX_PATH, _TRUNCATE, L"%sprofiller", g_data_dir);
    _snwprintf_s(g_health_csv_path, MAX_PATH, _TRUNCATE, L"%s\\saglik.csv", g_profiles_dir);
}

static void BuildProfileIniPath(const WCHAR *prof_name, WCHAR *out_path, size_t cap)
{
    _snwprintf_s(out_path, cap, _TRUNCATE, L"%s\\%s.ini", g_profiles_dir, prof_name);
}

// Çubuk sağlığı CSV okuma ve ekleme
static void LoadHealthCsv()
{
    g_health_has_data = false;
    g_health_first_pct = 0.0;
    g_health_last_pct = 0.0;

    HANDLE hf = CreateFileW(g_health_csv_path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return;

    DWORD sz = GetFileSize(hf, nullptr);
    if (sz == 0 || sz == INVALID_FILE_SIZE || sz > 4 * 1024 * 1024) {
        CloseHandle(hf);
        return;
    }

    std::vector<char> buf(static_cast<size_t>(sz) + 1, '\0');
    DWORD rd = 0;
    if (ReadFile(hf, buf.data(), sz, &rd, nullptr) && rd > 0) {
        buf[static_cast<size_t>(rd)] = '\0';
        char *cur = buf.data();
        while (*cur) {
            char *eol = cur;
            while (*eol && *eol != '\r' && *eol != '\n') eol++;
            char saved = *eol;
            *eol = '\0';

            const char *comma = strchr(cur, ',');
            if (comma && comma[1] != '\0') {
                const char *val_str = comma + 1;
                while (*val_str == ' ' || *val_str == '\t') val_str++;
                if ((*val_str >= '0' && *val_str <= '9') || *val_str == '.') {
                    char *endp = nullptr;
                    double v = strtod(val_str, &endp);
                    if (endp != val_str && v >= 0.0 && v <= 100.0) {
                        if (!g_health_has_data) {
                            g_health_first_pct = v;
                            g_health_has_data = true;
                        }
                        g_health_last_pct = v;
                    }
                }
            }

            if (!saved) break;
            cur = eol + 1;
            while (*cur == '\r' || *cur == '\n') cur++;
        }
    }
    CloseHandle(hf);
}

static void AppendHealthCsv(double max_pct, double left_pct, double right_pct)
{
    CreateDirectoryW(g_profiles_dir, nullptr);
    HANDLE hf = CreateFileW(g_health_csv_path, GENERIC_WRITE,
        FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf != INVALID_HANDLE_VALUE) {
        DWORD sz = GetFileSize(hf, nullptr);
        SetFilePointer(hf, 0, nullptr, FILE_END);
        if (sz == 0) {
            const char *hdr = "tarih,titreme_yuzde,sol_yuzde,sag_yuzde\r\n";
            DWORD wr = 0;
            WriteFile(hf, hdr, static_cast<DWORD>(strlen(hdr)), &wr, nullptr);
        }
        SYSTEMTIME st{};
        GetLocalTime(&st);
        char line[128];
        int len = _snprintf_s(line, sizeof(line), _TRUNCATE,
            "%04u-%02u-%02u %02u:%02u:%02u,%.2f,%.2f,%.2f\r\n",
            static_cast<unsigned>(st.wYear), static_cast<unsigned>(st.wMonth), static_cast<unsigned>(st.wDay),
            static_cast<unsigned>(st.wHour), static_cast<unsigned>(st.wMinute), static_cast<unsigned>(st.wSecond),
            max_pct, left_pct, right_pct);
        if (len > 0) {
            DWORD wr = 0;
            WriteFile(hf, line, static_cast<DWORD>(len), &wr, nullptr);
        }
        CloseHandle(hf);
    }
    if (!g_health_has_data) {
        g_health_first_pct = max_pct;
        g_health_has_data = true;
    }
    g_health_last_pct = max_pct;
}

static const WCHAR *const g_cal_min_keys[4] = { L"X_MIN", L"Y_MIN", L"Z_MIN", L"R_MIN" };
static const WCHAR *const g_cal_mid_keys[4] = { L"X_ORTA", L"Y_ORTA", L"Z_ORTA", L"R_ORTA" };
static const WCHAR *const g_cal_max_keys[4] = { L"X_MAX", L"Y_MAX", L"Z_MAX", L"R_MAX" };

static void LoadConfigFromFile(CONFIG *c, const WCHAR *ini_path)
{
    SetDefaultConfig(c, false);
    for (int i = 0; i < BTN_COUNT; i++) {
        int v = static_cast<int>(GetPrivateProfileIntW(L"tuslar", g_btn_defs[i].key, c->btn_map[i], ini_path));
        c->btn_map[i] = ClampInt(v, 0, 32);
        if (c->btn_map[i] != 0) {
            for (int j = 0; j < i; j++) {
                if (c->btn_map[j] == c->btn_map[i]) c->btn_map[i] = 0;
            }
        }
    }
    c->combo_guide = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"tuslar", L"KOMBO_GUIDE", c->combo_guide, ini_path)), 0, 1);

    for (int i = 0; i < AXIS_COUNT; i++) {
        int a = static_cast<int>(GetPrivateProfileIntW(L"eksenler", g_axis_defs[i].key, c->axis_map[i], ini_path));
        int inv = static_cast<int>(GetPrivateProfileIntW(L"eksenler", g_axis_defs[i].inv_key, c->axis_inv[i], ini_path));
        c->axis_map[i] = ClampInt(a, -1, 3);
        c->axis_inv[i] = ClampInt(inv, 0, 1);
    }
    c->deadzone = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"OLU_BOLGE", c->deadzone, ini_path)), 0, 50);
    c->outer = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"DIS_BOLGE", c->outer, ini_path)), 0, 40);
    c->sens = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"HASSASIYET", c->sens, ini_path)), 0, 100);
    c->jitter = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"SUZGEC", c->jitter, ini_path)), 0, 10);
    c->circular_dz = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"DAIRESEL_OLU_BOLGE", c->circular_dz, ini_path)), 0, 1);
    c->pov_dpad = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"POV_DPAD", c->pov_dpad, ini_path)), 0, 1);

    int mag = static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"MIKNATIS", -1, ini_path));
    if (mag < 0) mag = static_cast<int>(GetPrivateProfileIntW(L"gelismis", L"MIKNATIS", c->magnet_deg, ini_path));
    c->magnet_deg = ClampInt(mag, 0, 15);

    int ptus = static_cast<int>(GetPrivateProfileIntW(L"gelismis", L"HASSAS_TUS", -1, ini_path));
    if (ptus < 0) ptus = static_cast<int>(GetPrivateProfileIntW(L"tuslar", L"HASSAS_TUS", c->precision_btn, ini_path));
    c->precision_btn = ClampInt(ptus, 0, 32);
    if (c->precision_btn != 0) {
        for (int i = 0; i < BTN_COUNT; i++) {
            if (c->btn_map[i] == c->precision_btn) c->btn_map[i] = 0;
        }
    }

    int poran = static_cast<int>(GetPrivateProfileIntW(L"gelismis", L"HASSAS_ORAN", -1, ini_path));
    if (poran < 0) poran = static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"HASSAS_ORAN", c->precision_rate, ini_path));
    c->precision_rate = ClampInt(poran, 20, 90);

    c->btn_hold_ms = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"gelismis", L"TUS_TUTMA", c->btn_hold_ms, ini_path)), 0, 100);
    c->btn_debounce_ms = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"gelismis", L"TITRESIM_KORUMA", c->btn_debounce_ms, ini_path)), 0, 30);

    int pms = static_cast<int>(GetPrivateProfileIntW(L"gelismis", L"ARALIK_MS", -1, ini_path));
    if (pms < 0) pms = static_cast<int>(GetPrivateProfileIntW(L"eksenler", L"ARALIK_MS", c->poll_ms, ini_path));
    c->poll_ms = SanitizePollMs(pms);

    c->calib_enabled = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"kalibrasyon", L"ETKIN", 0, ini_path)), 0, 1);
    for (int i = 0; i < 4; i++) {
        c->calib_min[i] = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"kalibrasyon", g_cal_min_keys[i], 0, ini_path)), 0, 65535);
        c->calib_mid[i] = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"kalibrasyon", g_cal_mid_keys[i], 0, ini_path)), 0, 65535);
        c->calib_max[i] = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"kalibrasyon", g_cal_max_keys[i], 0, ini_path)), 0, 65535);
    }

    GetPrivateProfileStringW(L"profil", L"OYUN", L"", c->game_exe, MAX_PATH, ini_path);
}

static BOOL SaveConfigToFile(const CONFIG *c, const WCHAR *ini_path)
{
    WCHAR buf[32];
    for (int i = 0; i < BTN_COUNT; i++) {
        _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->btn_map[i]);
        if (!WritePrivateProfileStringW(L"tuslar", g_btn_defs[i].key, buf, ini_path)) return FALSE;
    }
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->combo_guide);
    if (!WritePrivateProfileStringW(L"tuslar", L"KOMBO_GUIDE", buf, ini_path)) return FALSE;

    for (int i = 0; i < AXIS_COUNT; i++) {
        _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->axis_map[i]);
        if (!WritePrivateProfileStringW(L"eksenler", g_axis_defs[i].key, buf, ini_path)) return FALSE;
        _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->axis_inv[i]);
        if (!WritePrivateProfileStringW(L"eksenler", g_axis_defs[i].inv_key, buf, ini_path)) return FALSE;
    }
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->deadzone);
    if (!WritePrivateProfileStringW(L"eksenler", L"OLU_BOLGE", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->outer);
    if (!WritePrivateProfileStringW(L"eksenler", L"DIS_BOLGE", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->sens);
    if (!WritePrivateProfileStringW(L"eksenler", L"HASSASIYET", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->jitter);
    if (!WritePrivateProfileStringW(L"eksenler", L"SUZGEC", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->circular_dz);
    if (!WritePrivateProfileStringW(L"eksenler", L"DAIRESEL_OLU_BOLGE", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->pov_dpad);
    if (!WritePrivateProfileStringW(L"eksenler", L"POV_DPAD", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->magnet_deg);
    if (!WritePrivateProfileStringW(L"eksenler", L"MIKNATIS", buf, ini_path)) return FALSE;

    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->precision_btn);
    if (!WritePrivateProfileStringW(L"gelismis", L"HASSAS_TUS", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->precision_rate);
    if (!WritePrivateProfileStringW(L"gelismis", L"HASSAS_ORAN", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->btn_hold_ms);
    if (!WritePrivateProfileStringW(L"gelismis", L"TUS_TUTMA", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->btn_debounce_ms);
    if (!WritePrivateProfileStringW(L"gelismis", L"TITRESIM_KORUMA", buf, ini_path)) return FALSE;
    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", SanitizePollMs(c->poll_ms));
    if (!WritePrivateProfileStringW(L"gelismis", L"ARALIK_MS", buf, ini_path)) return FALSE;

    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->calib_enabled);
    if (!WritePrivateProfileStringW(L"kalibrasyon", L"ETKIN", buf, ini_path)) return FALSE;
    for (int i = 0; i < 4; i++) {
        _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->calib_min[i]);
        if (!WritePrivateProfileStringW(L"kalibrasyon", g_cal_min_keys[i], buf, ini_path)) return FALSE;
        _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->calib_mid[i]);
        if (!WritePrivateProfileStringW(L"kalibrasyon", g_cal_mid_keys[i], buf, ini_path)) return FALSE;
        _snwprintf_s(buf, 32, _TRUNCATE, L"%d", c->calib_max[i]);
        if (!WritePrivateProfileStringW(L"kalibrasyon", g_cal_max_keys[i], buf, ini_path)) return FALSE;
    }

    if (!WritePrivateProfileStringW(L"profil", L"OYUN", c->game_exe, ini_path)) return FALSE;
    return TRUE;
}

static void SaveAppSettings()
{
    WCHAR buf[32];
    if (!g_profiles.empty()) {
        int idx0 = ClampInt(g_players[0].profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
        int idx1 = ClampInt(g_players[1].profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
        WritePrivateProfileStringW(L"uygulama", L"PROFIL", g_profiles[static_cast<size_t>(idx0)].name, g_app_ini_path);
        WritePrivateProfileStringW(L"uygulama", L"PROFIL1", g_profiles[static_cast<size_t>(idx0)].name, g_app_ini_path);
        WritePrivateProfileStringW(L"uygulama", L"PROFIL2", g_profiles[static_cast<size_t>(idx1)].name, g_app_ini_path);
    }

    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", g_p2_enabled ? 1 : 0);
    WritePrivateProfileStringW(L"uygulama", L"OYUNCU2", buf, g_app_ini_path);

    for (int p = 0; p < PLAYER_COUNT; p++) {
        int save_joy = -1;
        EnterCriticalSection(&g_players[p].cs);
        if (!g_players[p].joy_explicit_none) {
            if (g_players[p].preferred_joy_id >= 0) save_joy = g_players[p].preferred_joy_id;
            else if (g_players[p].joy_id >= 0) save_joy = g_players[p].joy_id;
        }
        LeaveCriticalSection(&g_players[p].cs);
        _snwprintf_s(buf, 32, _TRUNCATE, L"%d", save_joy);
        WritePrivateProfileStringW(L"uygulama", (p == 0) ? L"JOY1" : L"JOY2", buf, g_app_ini_path);
    }

    _snwprintf_s(buf, 32, _TRUNCATE, L"%d", g_auto_profile ? 1 : 0);
    WritePrivateProfileStringW(L"uygulama", L"OTO_PROFIL", buf, g_app_ini_path);
}

static void ScanProfilesListAll(const WCHAR *keep_p0, const WCHAR *keep_p1)
{
    WCHAR sel0[64] = L"Genel";
    WCHAR sel1[64] = L"Genel";
    if (keep_p0 && keep_p0[0]) {
        wcscpy_s(sel0, 64, keep_p0);
    } else if (!g_profiles.empty() && g_players[0].profile_idx >= 0 &&
               g_players[0].profile_idx < static_cast<int>(g_profiles.size())) {
        wcscpy_s(sel0, 64, g_profiles[static_cast<size_t>(g_players[0].profile_idx)].name);
    }
    if (keep_p1 && keep_p1[0]) {
        wcscpy_s(sel1, 64, keep_p1);
    } else if (!g_profiles.empty() && g_players[1].profile_idx >= 0 &&
               g_players[1].profile_idx < static_cast<int>(g_profiles.size())) {
        wcscpy_s(sel1, 64, g_profiles[static_cast<size_t>(g_players[1].profile_idx)].name);
    }

    g_profiles.clear();
    WCHAR pattern[MAX_PATH];
    _snwprintf_s(pattern, MAX_PATH, _TRUNCATE, L"%s\\*.ini", g_profiles_dir);

    WIN32_FIND_DATAW fd{};
    HANDLE hf = FindFirstFileW(pattern, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
            size_t flen = wcslen(fd.cFileName);
            if (flen <= 4 || _wcsicmp(fd.cFileName + flen - 4, L".ini") != 0) continue;
            ProfileEntry pe{};
            wcsncpy_s(pe.name, 64, fd.cFileName, flen - 4);
            WCHAR ppath[MAX_PATH];
            BuildProfileIniPath(pe.name, ppath, MAX_PATH);
            GetPrivateProfileStringW(L"profil", L"OYUN", L"", pe.game_exe, MAX_PATH, ppath);
            g_profiles.push_back(pe);
        } while (FindNextFileW(hf, &fd));
        FindClose(hf);
    }

    std::sort(g_profiles.begin(), g_profiles.end(), [](const ProfileEntry &a, const ProfileEntry &b) {
        bool ag = (_wcsicmp(a.name, L"Genel") == 0);
        bool bg = (_wcsicmp(b.name, L"Genel") == 0);
        if (ag != bg) return ag;
        return _wcsicmp(a.name, b.name) < 0;
    });

    if (g_profiles.empty()) {
        CONFIG def_cfg;
        SetDefaultConfig(&def_cfg, false);
        WCHAR gpath[MAX_PATH];
        BuildProfileIniPath(L"Genel", gpath, MAX_PATH);
        SaveConfigToFile(&def_cfg, gpath);
        ProfileEntry pe{};
        wcscpy_s(pe.name, 64, L"Genel");
        g_profiles.push_back(pe);
    }

    g_players[0].profile_idx = 0;
    g_players[1].profile_idx = 0;
    for (size_t i = 0; i < g_profiles.size(); i++) {
        if (_wcsicmp(g_profiles[i].name, sel0) == 0) g_players[0].profile_idx = static_cast<int>(i);
        if (_wcsicmp(g_profiles[i].name, sel1) == 0) g_players[1].profile_idx = static_cast<int>(i);
    }
}

static void InitProfilesAndLoad()
{
    CreateDirectoryW(g_profiles_dir, nullptr);
    LoadHealthCsv();

    WCHAR genel_path[MAX_PATH];
    BuildProfileIniPath(L"Genel", genel_path, MAX_PATH);
    if (GetFileAttributesW(genel_path) == INVALID_FILE_ATTRIBUTES) {
        if (GetFileAttributesW(g_app_ini_path) != INVALID_FILE_ATTRIBUTES) {
            CopyFileW(g_app_ini_path, genel_path, TRUE);
        } else {
            CONFIG def_cfg;
            SetDefaultConfig(&def_cfg, false);
            SaveConfigToFile(&def_cfg, genel_path);
        }
    }

    WCHAR leg_prof[64] = L"Genel";
    WCHAR wanted_p0[64] = L"";
    WCHAR wanted_p1[64] = L"Genel";
    GetPrivateProfileStringW(L"uygulama", L"PROFIL", L"Genel", leg_prof, 64, g_app_ini_path);
    GetPrivateProfileStringW(L"uygulama", L"PROFIL1", leg_prof, wanted_p0, 64, g_app_ini_path);
    GetPrivateProfileStringW(L"uygulama", L"PROFIL2", L"Genel", wanted_p1, 64, g_app_ini_path);

    g_p2_enabled = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"uygulama", L"OYUNCU2", 0, g_app_ini_path)), 0, 1);
    g_auto_profile = ClampInt(static_cast<int>(GetPrivateProfileIntW(L"uygulama", L"OTO_PROFIL", 1, g_app_ini_path)), 0, 1);

    int j1 = static_cast<int>(GetPrivateProfileIntW(L"uygulama", L"JOY1", -2, g_app_ini_path));
    int j2 = static_cast<int>(GetPrivateProfileIntW(L"uygulama", L"JOY2", -2, g_app_ini_path));

    g_players[0].enabled = TRUE;
    if (j1 >= 0 && j1 < 16) {
        g_players[0].preferred_joy_id = j1;
        g_players[0].joy_explicit_none = false;
    } else if (j1 == -1) {
        g_players[0].preferred_joy_id = -1;
        g_players[0].joy_explicit_none = false; // varsayılanda bağlı ilk kolu bulabilsin
    } else {
        g_players[0].preferred_joy_id = -1;
        g_players[0].joy_explicit_none = false;
    }

    g_players[1].enabled = g_p2_enabled ? TRUE : FALSE;
    if (!g_p2_enabled) {
        wcscpy_s(g_players[1].pad_status, 160, L"Oyuncu 2 kapalı");
    }
    if (j2 >= 0 && j2 < 16) {
        g_players[1].preferred_joy_id = j2;
        g_players[1].joy_explicit_none = false;
    } else {
        g_players[1].preferred_joy_id = -1;
        g_players[1].joy_explicit_none = false;
    }

    ScanProfilesListAll(wanted_p0, wanted_p1);

    for (int p = 0; p < PLAYER_COUNT; p++) {
        WCHAR ppath[MAX_PATH];
        int pidx = g_players[p].profile_idx;
        BuildProfileIniPath(g_profiles[static_cast<size_t>(pidx)].name, ppath, MAX_PATH);
        LoadConfigFromFile(&g_players[p].cfg, ppath);
        if (g_players[p].cfg.magnet_deg > 0) {
            g_last_magnet_deg[p] = g_players[p].cfg.magnet_deg;
        }
        wcscpy_s(g_profiles[static_cast<size_t>(pidx)].game_exe, MAX_PATH, g_players[p].cfg.game_exe);
    }
    SaveAppSettings();
}

static BOOL SavePlayerProfile(int pidx, bool silent)
{
    if (g_profiles.empty() || pidx < 0 || pidx >= PLAYER_COUNT) return FALSE;
    PlayerState &pl = g_players[pidx];
    CONFIG snap{};
    EnterCriticalSection(&pl.cs);
    snap = pl.cfg;
    LeaveCriticalSection(&pl.cs);

    int prof_i = ClampInt(pl.profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
    const WCHAR *pname = g_profiles[static_cast<size_t>(prof_i)].name;
    WCHAR ppath[MAX_PATH];
    BuildProfileIniPath(pname, ppath, MAX_PATH);
    BOOL ok = SaveConfigToFile(&snap, ppath);
    if (ok) {
        wcscpy_s(g_profiles[static_cast<size_t>(prof_i)].game_exe, MAX_PATH, snap.game_exe);
        EnterCriticalSection(&pl.cs);
        pl.dirty = FALSE;
        LeaveCriticalSection(&pl.cs);

        // Diğer oyuncu da aynı profildeyse ve kirli değilse eşitle
        int other = 1 - pidx;
        if (g_players[other].profile_idx == prof_i) {
            EnterCriticalSection(&g_players[other].cs);
            if (!g_players[other].dirty) {
                g_players[other].cfg = snap;
            }
            LeaveCriticalSection(&g_players[other].cs);
        }

        SaveAppSettings();
        UpdateWindowTitle();
        if (!silent) {
            WCHAR msg[192];
            _snwprintf_s(msg, 192, _TRUNCATE, L"Ayarlar '%s' profiline kaydedildi", pname);
            ShowToast(msg, TOAST_OK, 4000);
        }
    } else if (!silent) {
        ShowToast(L"Profil dosyasına yazılamadı", TOAST_ERR, 4000);
    }
    return ok;
}

static void SwitchPlayerToProfileIndex(int pidx, int prof_idx, bool show_switch_toast)
{
    if (pidx < 0 || pidx >= PLAYER_COUNT) return;
    if (prof_idx < 0 || prof_idx >= static_cast<int>(g_profiles.size())) return;

    PlayerState &pl = g_players[pidx];
    BOOL was_dirty = FALSE;
    EnterCriticalSection(&pl.cs);
    was_dirty = pl.dirty;
    LeaveCriticalSection(&pl.cs);
    if (was_dirty) {
        SavePlayerProfile(pidx, true);
    }

    WCHAR ppath[MAX_PATH];
    BuildProfileIniPath(g_profiles[static_cast<size_t>(prof_idx)].name, ppath, MAX_PATH);
    CONFIG loaded{};
    LoadConfigFromFile(&loaded, ppath);

    EnterCriticalSection(&pl.cs);
    pl.cfg = loaded;
    pl.dirty = FALSE;
    LeaveCriticalSection(&pl.cs);

    pl.profile_idx = prof_idx;
    if (loaded.magnet_deg > 0) g_last_magnet_deg[pidx] = loaded.magnet_deg;
    wcscpy_s(g_profiles[static_cast<size_t>(prof_idx)].game_exe, MAX_PATH, loaded.game_exe);
    if (pidx == g_sel_player) {
        SyncAnimImmediate(loaded);
    }
    SaveAppSettings();
    UpdateWindowTitle();

    if (show_switch_toast) {
        WCHAR msg[192];
        _snwprintf_s(msg, 192, _TRUNCATE, L"Oyuncu %d: %s profili açıldı",
            pidx + 1, g_profiles[static_cast<size_t>(prof_idx)].name);
        ShowToast(msg, TOAST_OK, 3500);
    } else if (g_hwnd) {
        InvalidateRect(g_hwnd, nullptr, FALSE);
    }
}

// Eksen normalleştirme: kalibrasyon etkinse asimetrik, değilse JOYCAPS aralığı (-1..+1)
static double NormalizeRawAxis(DWORD v, UINT caps_lo, UINT caps_hi, const CONFIG *cfg, int src)
{
    if (src < 0 || src > 3) return 0.0;
    if (cfg->calib_enabled &&
        cfg->calib_max[src] > cfg->calib_min[src] &&
        cfg->calib_mid[src] > cfg->calib_min[src] &&
        cfg->calib_max[src] > cfg->calib_mid[src]) {
        double vv = static_cast<double>(v);
        double mid = static_cast<double>(cfg->calib_mid[src]);
        double t = 0.0;
        if (vv >= mid) {
            t = (vv - mid) / static_cast<double>(cfg->calib_max[src] - cfg->calib_mid[src]);
        } else {
            t = (vv - mid) / static_cast<double>(cfg->calib_mid[src] - cfg->calib_min[src]);
        }
        return ClampD(t, -1.0, 1.0);
    }
    if (caps_hi <= caps_lo) return 0.0;
    double t = (static_cast<double>(v) - static_cast<double>(caps_lo)) /
               static_cast<double>(caps_hi - caps_lo) * 2.0 - 1.0;
    return ClampD(t, -1.0, 1.0);
}

static double ShapeNormalizedAxisD(double t, double dz, double outer, double expo)
{
    double a = fabs(t);
    if (a <= dz) return 0.0;
    double span = 1.0 - dz - outer;
    if (span < 0.05) span = 0.05;
    a = (a - dz) / span;
    if (a > 1.0) a = 1.0;
    a = pow(a, expo);
    return (t < 0.0) ? -a : a;
}

// Yön mıknatısı — 8 ana/çapraz yöne oturtma (büyüklük korunur)
static void ApplyAngleMagnet(double *io_x, double *io_y, int magnet_deg)
{
    if (magnet_deg <= 0) return;
    double vx = *io_x;
    double vy = *io_y;
    double mag = hypot(vx, vy);
    if (mag <= 1e-6) return;
    constexpr double kPi = 3.14159265358979323846;
    double ang_deg = atan2(vy, vx) * (180.0 / kPi);
    double nearest_deg = floor(ang_deg / 45.0 + 0.5) * 45.0;
    if (fabs(ang_deg - nearest_deg) <= static_cast<double>(magnet_deg)) {
        double rad = nearest_deg * (kPi / 180.0);
        *io_x = ClampD(mag * cos(rad), -1.0, 1.0);
        *io_y = ClampD(mag * sin(rad), -1.0, 1.0);
    }
}

static void MapStickPair(const JOYINFOEX *j, const JOYCAPSW *c, const CONFIG *cfg,
                         int src_x, BOOL inv_x, int src_y, BOOL inv_y,
                         double dz, double outer, double expo,
                         SHORT *out_x, SHORT *out_y)
{
    DWORD raw[4] = { j->dwXpos, j->dwYpos, j->dwZpos, j->dwRpos };
    UINT mins[4] = { c->wXmin, c->wYmin, c->wZmin, c->wRmin };
    UINT maxs[4] = { c->wXmax, c->wYmax, c->wZmax, c->wRmax };

    double x = (src_x >= 0 && src_x <= 3) ? NormalizeRawAxis(raw[src_x], mins[src_x], maxs[src_x], cfg, src_x) : 0.0;
    double y = (src_y >= 0 && src_y <= 3) ? NormalizeRawAxis(raw[src_y], mins[src_y], maxs[src_y], cfg, src_y) : 0.0;
    if (inv_x) x = -x;
    if (inv_y) y = -y;

    double rx = 0.0;
    double ry = 0.0;
    if (cfg->circular_dz) {
        double m = hypot(x, y);
        if (m > dz && m >= 1e-9) {
            double span = 1.0 - dz - outer;
            if (span < 0.05) span = 0.05;
            double mp = ClampD((m - dz) / span, 0.0, 1.0);
            double shaped = ClampD(pow(mp, expo), 0.0, 1.0);
            rx = ClampD((x / m) * shaped, -1.0, 1.0);
            ry = ClampD((y / m) * shaped, -1.0, 1.0);
        }
    } else {
        rx = ShapeNormalizedAxisD(x, dz, outer, expo);
        ry = ShapeNormalizedAxisD(y, dz, outer, expo);
    }

    ApplyAngleMagnet(&rx, &ry, cfg->magnet_deg);

    *out_x = DoubleToShortAxis(rx);
    *out_y = DoubleToShortAxis(ry);
}

static USHORT Pov(DWORD pov)
{
    if (pov == JOY_POVCENTERED || pov > 35999) return 0;
    if (pov >= 31500 || pov <= 4500) {
        USHORT b = static_cast<USHORT>(XB_DPAD_UP);
        if (pov == 4500) b |= static_cast<USHORT>(XB_DPAD_RIGHT);
        if (pov == 31500) b |= static_cast<USHORT>(XB_DPAD_LEFT);
        return b;
    }
    if (pov < 13500) return static_cast<USHORT>(XB_DPAD_RIGHT);
    if (pov == 13500) return static_cast<USHORT>(XB_DPAD_RIGHT | XB_DPAD_DOWN);
    if (pov < 22500) return static_cast<USHORT>(XB_DPAD_DOWN);
    if (pov == 22500) return static_cast<USHORT>(XB_DPAD_DOWN | XB_DPAD_LEFT);
    return static_cast<USHORT>(XB_DPAD_LEFT);
}

static bool ProbeJoystickId(int id, JOYCAPSW *caps_out)
{
    if (id < 0 || id >= 16) return false;
    JOYINFOEX j{};
    j.dwSize = sizeof(j);
    j.dwFlags = JOY_RETURNALL;
    JOYCAPSW caps{};
    if (joyGetPosEx(static_cast<UINT>(id), &j) == JOYERR_NOERROR &&
        joyGetDevCapsW(static_cast<UINT>(id), &caps, sizeof(caps)) == JOYERR_NOERROR) {
        if (caps_out) *caps_out = caps;
        return true;
    }
    return false;
}

static int FindJoystick(JOYCAPSW *caps, int exclude_id = -1)
{
    for (int id = 0; id < 16; id++) {
        if (id == exclude_id) continue;
        if (ProbeJoystickId(id, caps)) {
            return id;
        }
    }
    return -1;
}

static HANDLE OpenControl(DWORD *err_out, BOOL *present_out, int *iface_count_out = nullptr)
{
    GUID guid = JOYPAD_CONTROL_GUID_INIT;
    ULONG len = 0;
    HANDLE h = INVALID_HANDLE_VALUE;
    if (present_out) *present_out = FALSE;
    if (err_out) *err_out = ERROR_FILE_NOT_FOUND;
    if (iface_count_out) *iface_count_out = 0;

    if (CM_Get_Device_Interface_List_SizeW(&len, &guid, nullptr,
            CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || len <= 1) {
        return INVALID_HANDLE_VALUE;
    }
    WCHAR *list = static_cast<WCHAR *>(calloc(len, sizeof(WCHAR)));
    if (list == nullptr) return INVALID_HANDLE_VALUE;
    if (CM_Get_Device_Interface_ListW(&guid, nullptr, list, len,
            CM_GET_DEVICE_INTERFACE_LIST_PRESENT) == CR_SUCCESS) {
        int cnt = 0;
        for (WCHAR *q = list; *q; q += wcslen(q) + 1) {
            cnt++;
        }
        if (iface_count_out) *iface_count_out = cnt;
        for (WCHAR *p = list; *p && h == INVALID_HANDLE_VALUE; p += wcslen(p) + 1) {
            if (present_out) *present_out = TRUE;
            h = CreateFileW(p, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE && err_out) {
                *err_out = GetLastError();
            }
        }
    }
    free(list);
    return h;
}

// held_buttons üzerinden Xbox raporu üretir; precision_btn Xbox tuşu olarak gönderilmez
static void ConvertWithConfig(const JOYINFOEX *j, DWORD held_buttons, const JOYCAPSW *c, const CONFIG *cfg,
                              JOYPAD_REPORT *r, DWORD *ext_mask)
{
    double dz = static_cast<double>(cfg->deadzone) / 100.0;
    double outer = static_cast<double>(cfg->outer) / 100.0;
    double expo = pow(2.0, static_cast<double>(50 - cfg->sens) / 50.0);
    DWORD mask = 0;
    memset(r, 0, sizeof(*r));

    MapStickPair(j, c, cfg,
        cfg->axis_map[0], cfg->axis_inv[0] != 0,
        cfg->axis_map[1], cfg->axis_inv[1] != 0,
        dz, outer, expo, &r->ThumbLX, &r->ThumbLY);
    MapStickPair(j, c, cfg,
        cfg->axis_map[2], cfg->axis_inv[2] != 0,
        cfg->axis_map[3], cfg->axis_inv[3] != 0,
        dz, outer, expo, &r->ThumbRX, &r->ThumbRY);

    if (cfg->pov_dpad) {
        USHORT pv = Pov(j->dwPOV);
        r->Buttons |= pv;
        mask |= pv;
    }

    for (int i = 0; i < BTN_COUNT; i++) {
        int jb = cfg->btn_map[i];
        if (jb >= 1 && jb <= 32 && jb != cfg->precision_btn) {
            if (held_buttons & (1u << (jb - 1))) {
                DWORD xb = g_btn_defs[i].xb_mask;
                mask |= xb;
                if (xb == XB_LT) r->LeftTrigger = 255;
                else if (xb == XB_RT) r->RightTrigger = 255;
                else r->Buttons |= static_cast<USHORT>(xb);
            }
        }
    }
    if (ext_mask) *ext_mask = mask;
}

struct StickHistorySample {
    double ms;
    DWORD vx;
    DWORD vy;
};

static int CountDistinctValues(const StickHistorySample *buf, size_t count, bool use_x, int max_cap)
{
    DWORD seen[12];
    int n_seen = 0;
    for (size_t i = 0; i < count; i++) {
        DWORD v = use_x ? buf[i].vx : buf[i].vy;
        bool exists = false;
        for (int k = 0; k < n_seen; k++) {
            if (seen[k] == v) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            seen[n_seen++] = v;
            if (n_seen >= max_cap) return n_seen;
        }
    }
    return n_seen;
}

// Her oyuncu için ayrı besleme iş parçacığı
static DWORD WINAPI FeederThread(LPVOID param)
{
    PlayerState *pl = static_cast<PlayerState *>(param);
    const int other_idx = 1 - pl->player_idx;

    double filt_prev[4] = {};
    bool filt_init = false;

    double combo_both_since_ms = 0.0;
    bool combo_active_prev = false;
    bool combo_latched = false;

    ShortPressBtnState btn_st[32] = {};
    double pov_glow_until_ms[4] = {};
    double guide_combo_glow_until_ms = 0.0;

    std::vector<StickHistorySample> hist;
    hist.reserve(900);
    BOOL dig_warn_state = FALSE;

    double last_joy_retry_ms = 0.0;
    double last_trail_sample_ms = 0.0;

    // son 100 örnek gecikme ve döngü süresi halkası
    double lat_ring[100] = {};
    int lat_pos = 0;
    int lat_cnt = 0;
    double loop_ring[100] = {};
    int loop_pos = 0;
    int loop_cnt = 0;
    double prev_loop_ms = 0.0;

    timeBeginPeriod(1);

    DWORD wait_ms = 2;
    while (WaitForSingleObject(g_stop_event, wait_ms) == WAIT_TIMEOUT) {
        double loop_now_ms = QpcNowMs();
        if (prev_loop_ms > 0.0) {
            double dt = loop_now_ms - prev_loop_ms;
            if (dt > 0.05 && dt < 500.0) {
                loop_ring[loop_pos] = dt;
                loop_pos = (loop_pos + 1) % 100;
                if (loop_cnt < 100) loop_cnt++;
            }
        }
        prev_loop_ms = loop_now_ms;

        CONFIG cfg_snap{};
        BOOL is_enabled = TRUE;
        int joy_id = -1;
        int pref_joy = -1;
        bool explicit_none = false;
        JOYCAPSW caps{};

        EnterCriticalSection(&pl->cs);
        cfg_snap = pl->cfg;
        is_enabled = pl->enabled;
        joy_id = pl->joy_id;
        pref_joy = pl->preferred_joy_id;
        explicit_none = pl->joy_explicit_none;
        caps = pl->joy_caps;
        LeaveCriticalSection(&pl->cs);

        wait_ms = is_enabled ? static_cast<DWORD>(SanitizePollMs(cfg_snap.poll_ms)) : 25u;
        if (!is_enabled) {
            prev_loop_ms = 0.0;
            loop_cnt = 0;
            lat_cnt = 0;
            filt_init = false;
            for (int b = 0; b < 32; b++) btn_st[b] = ShortPressBtnState{};
            continue;
        }

        int other_joy = static_cast<int>(InterlockedCompareExchange(&g_players[other_idx].active_joy_id_atomic, 0, 0));

        // Manuel yeniden tarama isteği
        if (InterlockedExchange(&pl->rescan_req, 0) != 0) {
            JOYCAPSW new_caps{};
            int new_id = -1;
            if (!explicit_none) {
                if (pref_joy >= 0 && pref_joy != other_joy && ProbeJoystickId(pref_joy, &new_caps)) {
                    new_id = pref_joy;
                } else if (pref_joy < 0) {
                    new_id = FindJoystick(&new_caps, other_joy);
                }
            }
            InterlockedExchange(&pl->active_joy_id_atomic, new_id);
            EnterCriticalSection(&pl->cs);
            pl->joy_id = new_id;
            if (new_id >= 0) {
                pl->joy_caps = new_caps;
                pl->joy_had_conn = TRUE;
                pl->joy_disconnected = FALSE;
                caps = new_caps;
            }
            pl->joy_ok = (new_id >= 0);
            joy_id = new_id;
            LeaveCriticalSection(&pl->cs);
            hist.clear();
            dig_warn_state = FALSE;
            filt_init = false;
            for (int b = 0; b < 32; b++) btn_st[b] = ShortPressBtnState{};
            last_joy_retry_ms = loop_now_ms;
        }

        // Joystick bağlı değilse 1 sn'de bir otomatik yeniden bağlanma denemesi
        if (joy_id < 0 && !explicit_none && (loop_now_ms - last_joy_retry_ms >= 1000.0)) {
            last_joy_retry_ms = loop_now_ms;
            JOYCAPSW retry_caps{};
            int found_id = -1;
            if (pref_joy >= 0 && pref_joy != other_joy && ProbeJoystickId(pref_joy, &retry_caps)) {
                found_id = pref_joy;
            } else {
                found_id = FindJoystick(&retry_caps, other_joy);
            }
            if (found_id >= 0) {
                BOOL was_disc = FALSE;
                InterlockedExchange(&pl->active_joy_id_atomic, found_id);
                EnterCriticalSection(&pl->cs);
                was_disc = pl->joy_disconnected;
                pl->joy_id = found_id;
                pl->joy_caps = retry_caps;
                pl->joy_ok = TRUE;
                pl->joy_had_conn = TRUE;
                pl->joy_disconnected = FALSE;
                caps = retry_caps;
                joy_id = found_id;
                LeaveCriticalSection(&pl->cs);
                filt_init = false;
                for (int b = 0; b < 32; b++) btn_st[b] = ShortPressBtnState{};
                if (was_disc) {
                    QueueToast(L"Joystick yeniden bağlandı", TOAST_OK, 3500);
                }
            }
        }

        double read_start_ms = QpcNowMs();

        JOYINFOEX j{};
        j.dwSize = sizeof(j);
        j.dwFlags = JOY_RETURNALL;
        JOYPAD_REPORT rep{};
        DWORD ext_mask = 0;
        DWORD ui_ext_mask = 0;
        DWORD held_btns = 0;
        DWORD ui_btns = 0;
        BOOL prec_on = FALSE;
        BOOL ui_prec_on = FALSE;
        BOOL ok = FALSE;
        bool new_press_flags[32] = {};

        if (joy_id >= 0 && joyGetPosEx(static_cast<UINT>(joy_id), &j) == JOYERR_NOERROR) {
            ok = TRUE;

            // Kısa basış koruması + kontak titreşim koruması (öncelikli)
            const double hold_ms = static_cast<double>(ClampInt(cfg_snap.btn_hold_ms, 0, 100));
            const double debounce_ms = static_cast<double>(ClampInt(cfg_snap.btn_debounce_ms, 0, 30));

            for (int b = 0; b < 32; b++) {
                const bool raw_down = (j.dwButtons & (1u << b)) != 0;
                ShortPressBtnState &bs = btn_st[b];

                if (bs.raw_prev && !raw_down) {
                    bs.last_raw_up_ms = read_start_ms;
                }

                if (raw_down) {
                    if (!bs.held_out) {
                        const bool is_bounce = bs.ever_pressed &&
                            ((read_start_ms - bs.last_raw_up_ms <= debounce_ms) ||
                             (read_start_ms - bs.logical_rel_ms <= debounce_ms));
                        bs.held_out = true;
                        bs.ever_pressed = true;
                        if (!is_bounce) {
                            bs.press_start_ms = read_start_ms;
                            bs.ui_glow_until_ms = read_start_ms + 150.0;
                            new_press_flags[b] = true;
                        }
                    }
                } else if (bs.held_out) {
                    if (read_start_ms - bs.press_start_ms >= hold_ms) {
                        bs.held_out = false;
                        bs.logical_rel_ms = read_start_ms;
                    }
                }

                bs.raw_prev = raw_down;
                if (bs.held_out) {
                    held_btns |= (1u << b);
                }
                if (bs.held_out || (bs.ever_pressed && read_start_ms < bs.ui_glow_until_ms)) {
                    ui_btns |= (1u << b);
                }
            }

            // Hassas mod durumu
            if (cfg_snap.precision_btn >= 1 && cfg_snap.precision_btn <= 32) {
                DWORD pbit = 1u << (cfg_snap.precision_btn - 1);
                if (held_btns & pbit) prec_on = TRUE;
                if (ui_btns & pbit) ui_prec_on = TRUE;
            }

            ConvertWithConfig(&j, held_btns, &caps, &cfg_snap, &rep, &ext_mask);

            // Önizleme ve tuş listesi yanması (tutulmuş durum + en az 150 ms)
            if (cfg_snap.pov_dpad) {
                USHORT pv = Pov(j.dwPOV);
                const DWORD dpad_masks[4] = { XB_DPAD_UP, XB_DPAD_DOWN, XB_DPAD_LEFT, XB_DPAD_RIGHT };
                for (int d = 0; d < 4; d++) {
                    if (pv & dpad_masks[d]) {
                        if (read_start_ms >= pov_glow_until_ms[d]) {
                            pov_glow_until_ms[d] = read_start_ms + 150.0;
                        }
                    }
                    if ((pv & dpad_masks[d]) || read_start_ms < pov_glow_until_ms[d]) {
                        ui_ext_mask |= dpad_masks[d];
                    }
                }
            }
            for (int i = 0; i < BTN_COUNT; i++) {
                int jb = cfg_snap.btn_map[i];
                if (jb >= 1 && jb <= 32 && jb != cfg_snap.precision_btn) {
                    if (ui_btns & (1u << (jb - 1))) {
                        ui_ext_mask |= g_btn_defs[i].xb_mask;
                    }
                }
            }

            // Titreme süzgeci
            SHORT *thumbs[4] = { &rep.ThumbLX, &rep.ThumbLY, &rep.ThumbRX, &rep.ThumbRY };
            if (cfg_snap.jitter > 0) {
                double thresh = static_cast<double>(cfg_snap.jitter) * 0.004;
                for (int k = 0; k < 4; k++) {
                    double cur_v = static_cast<double>(*thumbs[k]) / 32767.0;
                    if (!filt_init) {
                        filt_prev[k] = cur_v;
                    } else {
                        double diff = fabs(cur_v - filt_prev[k]);
                        if (diff < thresh) {
                            filt_prev[k] += (cur_v - filt_prev[k]) * 0.25;
                        } else {
                            filt_prev[k] = cur_v;
                        }
                    }
                    *thumbs[k] = DoubleToShortAxis(filt_prev[k]);
                }
                filt_init = true;
            } else {
                for (int k = 0; k < 4; k++) {
                    filt_prev[k] = static_cast<double>(*thumbs[k]) / 32767.0;
                }
                filt_init = true;
            }

            // Hassas mod basılıyken iki çubuk çıktısını oranla çarp
            if (prec_on) {
                double pr = ClampD(static_cast<double>(cfg_snap.precision_rate) / 100.0, 0.20, 0.90);
                for (int k = 0; k < 4; k++) {
                    double sv = (static_cast<double>(*thumbs[k]) / 32767.0) * pr;
                    *thumbs[k] = DoubleToShortAxis(sv);
                }
            }

            // Geri + Başlat 0,5 sn basılı = Xbox tuşu
            if (cfg_snap.combo_guide) {
                bool back_down = (ext_mask & XB_BACK) != 0;
                bool start_down = (ext_mask & XB_START) != 0;
                if (back_down && start_down) {
                    if (!combo_active_prev) {
                        combo_both_since_ms = read_start_ms;
                        combo_active_prev = true;
                    }
                    rep.Buttons = static_cast<USHORT>(rep.Buttons & ~(XB_BACK | XB_START));
                    ext_mask &= ~(XB_BACK | XB_START);
                    ui_ext_mask &= ~(XB_BACK | XB_START);
                    if (read_start_ms - combo_both_since_ms >= 500.0) {
                        if (!combo_latched) {
                            guide_combo_glow_until_ms = read_start_ms + 150.0;
                        }
                        combo_latched = true;
                        rep.Buttons = static_cast<USHORT>(rep.Buttons | XB_GUIDE);
                        ext_mask |= XB_GUIDE;
                        ui_ext_mask |= XB_GUIDE;
                    }
                } else {
                    combo_active_prev = false;
                    if (combo_latched) {
                        if (back_down || start_down) {
                            rep.Buttons = static_cast<USHORT>(rep.Buttons & ~(XB_BACK | XB_START));
                            ext_mask &= ~(XB_BACK | XB_START);
                            ui_ext_mask &= ~(XB_BACK | XB_START);
                        } else {
                            combo_latched = false;
                        }
                    }
                }
                if (read_start_ms < guide_combo_glow_until_ms) {
                    ui_ext_mask |= XB_GUIDE;
                }
            } else {
                combo_active_prev = false;
                combo_latched = false;
            }

            // Dijital mod algılama (son 3 sn sol çubuk ham eksenleri)
            DWORD raw_arr[4] = { j.dwXpos, j.dwYpos, j.dwZpos, j.dwRpos };
            UINT mins_arr[4] = { caps.wXmin, caps.wYmin, caps.wZmin, caps.wRmin };
            UINT maxs_arr[4] = { caps.wXmax, caps.wYmax, caps.wZmax, caps.wRmax };
            int ax_lx = (cfg_snap.axis_map[0] >= 0 && cfg_snap.axis_map[0] <= 3) ? cfg_snap.axis_map[0] : 0;
            int ax_ly = (cfg_snap.axis_map[1] >= 0 && cfg_snap.axis_map[1] <= 3) ? cfg_snap.axis_map[1] : 1;

            hist.push_back({ read_start_ms, raw_arr[ax_lx], raw_arr[ax_ly] });
            size_t drop = 0;
            while (drop < hist.size() && read_start_ms - hist[drop].ms > 3000.0) {
                drop++;
            }
            if (drop > 0) {
                hist.erase(hist.begin(), hist.begin() + static_cast<ptrdiff_t>(drop));
            }

            if (hist.size() >= 20) {
                double span_x = (maxs_arr[ax_lx] > mins_arr[ax_lx]) ? static_cast<double>(maxs_arr[ax_lx] - mins_arr[ax_lx]) : 65535.0;
                double span_y = (maxs_arr[ax_ly] > mins_arr[ax_ly]) ? static_cast<double>(maxs_arr[ax_ly] - mins_arr[ax_ly]) : 65535.0;
                double mid_x = (cfg_snap.calib_enabled && cfg_snap.calib_max[ax_lx] > cfg_snap.calib_min[ax_lx])
                    ? static_cast<double>(cfg_snap.calib_mid[ax_lx])
                    : (static_cast<double>(mins_arr[ax_lx]) + span_x * 0.5);
                double mid_y = (cfg_snap.calib_enabled && cfg_snap.calib_max[ax_ly] > cfg_snap.calib_min[ax_ly])
                    ? static_cast<double>(cfg_snap.calib_mid[ax_ly])
                    : (static_cast<double>(mins_arr[ax_ly]) + span_y * 0.5);

                int center_x = 0, defl_x = 0;
                int center_y = 0, defl_y = 0;
                DWORD min_vx = hist[0].vx, max_vx = hist[0].vx;
                DWORD min_vy = hist[0].vy, max_vy = hist[0].vy;

                for (size_t i = 0; i < hist.size(); i++) {
                    DWORD vx = hist[i].vx;
                    DWORD vy = hist[i].vy;
                    if (vx < min_vx) min_vx = vx;
                    if (vx > max_vx) max_vx = vx;
                    if (vy < min_vy) min_vy = vy;
                    if (vy > max_vy) max_vy = vy;

                    double dx = fabs(static_cast<double>(vx) - mid_x);
                    double dy = fabs(static_cast<double>(vy) - mid_y);
                    if (dx < span_x * 0.15) center_x++;
                    else if (dx > span_x * 0.30) defl_x++;
                    if (dy < span_y * 0.15) center_y++;
                    else if (dy > span_y * 0.30) defl_y++;
                }

                int dist_x = CountDistinctValues(hist.data(), hist.size(), true, 10);
                int dist_y = CountDistinctValues(hist.data(), hist.size(), false, 10);
                bool spread_x = (static_cast<double>(max_vx - min_vx) > span_x * 0.10);
                bool spread_y = (static_cast<double>(max_vy - min_vy) > span_y * 0.10);

                if ((spread_x && dist_x >= 6) || (spread_y && dist_y >= 6)) {
                    dig_warn_state = FALSE;
                } else {
                    bool x_dig_move = (center_x >= 3 && defl_x >= 3 && dist_x <= 4);
                    bool y_dig_move = (center_y >= 3 && defl_y >= 3 && dist_y <= 4);
                    if ((x_dig_move || y_dig_move) && dist_x <= 4 && dist_y <= 4) {
                        dig_warn_state = TRUE;
                    }
                }
            }
        } else {
            // Joystick okunamadı — nötr rapor gönderilecek, sanal kol açık kalacak
            j.dwPOV = JOY_POVCENTERED;
            filt_init = false;
            combo_active_prev = false;
            combo_latched = false;
            hist.clear();
            dig_warn_state = FALSE;
            for (int b = 0; b < 32; b++) btn_st[b] = ShortPressBtnState{};
            if (joy_id >= 0) {
                InterlockedExchange(&pl->active_joy_id_atomic, -1);
                last_joy_retry_ms = read_start_ms;
            }
        }

        // Sürücüye gönderim + sürücü kopunca yeniden bağlanma + QPC gecikme ölçümü
        EnterCriticalSection(&pl->cs);
        if (!ok && pl->joy_id >= 0) {
            pl->joy_id = -1;
            if (pl->joy_had_conn) {
                pl->joy_disconnected = TRUE;
            }
        }
        pl->joy_ok = ok;
        pl->raw_joy = j;
        pl->held_joy_buttons = held_btns;
        pl->ui_joy_buttons = ui_btns;
        pl->out_rep = rep;
        pl->out_buttons_ext = ext_mask;
        pl->ui_buttons_ext = ui_ext_mask;
        pl->precision_active = prec_on;
        pl->ui_precision_active = ui_prec_on;
        pl->digital_mode_warn = dig_warn_state;

        // son 10 sn basış sayacı güncellemesi
        for (int b = 0; b < 32; b++) {
            std::vector<double> &pt = pl->press_times_ms[b];
            if (new_press_flags[b]) {
                pt.push_back(read_start_ms);
            }
            size_t drop_p = 0;
            while (drop_p < pt.size() && read_start_ms - pt[drop_p] > 10000.0) {
                drop_p++;
            }
            if (drop_p > 0) {
                pt.erase(pt.begin(), pt.begin() + static_cast<ptrdiff_t>(drop_p));
            }
        }

        // çubuk izi (2 sn) ve 36 açı dilimi sınır haritası
        if (ok) {
            const float snx[2] = {
                static_cast<float>(rep.ThumbLX) / 32767.0f,
                static_cast<float>(rep.ThumbRX) / 32767.0f
            };
            const float sny[2] = {
                -static_cast<float>(rep.ThumbLY) / 32767.0f,
                -static_cast<float>(rep.ThumbRY) / 32767.0f
            };
            constexpr float kPiF = 3.14159265f;
            if (!prec_on) {
                for (int s = 0; s < 2; s++) {
                    float mag = hypotf(snx[s], sny[s]);
                    if (mag > 0.02f) {
                        float deg = atan2f(sny[s], snx[s]) * (180.0f / kPiF);
                        if (deg < 0.0f) deg += 360.0f;
                        int bin = static_cast<int>(deg / 10.0f) % BOUNDARY_BINS;
                        float capped_mag = ClampF(mag, 0.0f, 1.15f);
                        if (capped_mag > pl->boundary_max[s][bin]) {
                            pl->boundary_max[s][bin] = capped_mag;
                        }
                    }
                }
            }
            if (read_start_ms - last_trail_sample_ms >= 14.0) {
                last_trail_sample_ms = read_start_ms;
                for (int s = 0; s < 2; s++) {
                    pl->trail[s].push_back({ read_start_ms, snx[s], sny[s] });
                }
            }
        }
        for (int s = 0; s < 2; s++) {
            size_t drop_t = 0;
            while (drop_t < pl->trail[s].size() && read_start_ms - pl->trail[s][drop_t].ms > 2000.0) {
                drop_t++;
            }
            if (drop_t > 0) {
                pl->trail[s].erase(pl->trail[s].begin(), pl->trail[s].begin() + static_cast<ptrdiff_t>(drop_t));
            }
        }

        // Kalibrasyon sihirbazı örneklemesi
        if (ok && (pl->calib_step == 1 || pl->calib_step == 2)) {
            DWORD raws[4] = { j.dwXpos, j.dwYpos, j.dwZpos, j.dwRpos };
            if (pl->calib_step == 1) {
                for (int k = 0; k < 4; k++) {
                    pl->calib_sum[k] += static_cast<double>(raws[k]);
                }
                pl->calib_samples++;
            } else if (pl->calib_step == 2) {
                for (int k = 0; k < 4; k++) {
                    if (raws[k] < pl->calib_min[k]) pl->calib_min[k] = raws[k];
                    if (raws[k] > pl->calib_max[k]) pl->calib_max[k] = raws[k];
                }
            }
        }

        // Otomatik ölü bölge 3 sn sapma örneklemesi (kalibrasyon sonrası -1..+1)
        if (ok && pl->auto_dz_active) {
            DWORD raws4[4] = { j.dwXpos, j.dwYpos, j.dwZpos, j.dwRpos };
            UINT mins4[4] = { caps.wXmin, caps.wYmin, caps.wZmin, caps.wRmin };
            UINT maxs4[4] = { caps.wXmax, caps.wYmax, caps.wZmax, caps.wRmax };
            auto SampleNorm = [&](int aidx) -> double {
                int src = cfg_snap.axis_map[aidx];
                if (src < 0 || src > 3) return 0.0;
                double nv = NormalizeRawAxis(raws4[src], mins4[src], maxs4[src], &cfg_snap, src);
                return cfg_snap.axis_inv[aidx] ? -nv : nv;
            };
            double nlx = SampleNorm(0), nly = SampleNorm(1);
            double nrx = SampleNorm(2), nry = SampleNorm(3);
            double dev_l = cfg_snap.circular_dz ? ClampD(hypot(nlx, nly), 0.0, 1.0) : (max)(fabs(nlx), fabs(nly));
            double dev_r = cfg_snap.circular_dz ? ClampD(hypot(nrx, nry), 0.0, 1.0) : (max)(fabs(nrx), fabs(nry));
            if (dev_l > pl->auto_dz_max_l) pl->auto_dz_max_l = dev_l;
            if (dev_r > pl->auto_dz_max_r) pl->auto_dz_max_r = dev_r;
            pl->auto_dz_samples++;
        }

        // Sürücü koptuysa 2 sn'de bir yeniden açmayı dene (en çok 10 kez)
        if (pl->pad_active && pl->drv_reconnecting && pl->pad == INVALID_HANDLE_VALUE) {
            if (read_start_ms - pl->drv_last_retry_ms >= 2000.0) {
                pl->drv_last_retry_ms = read_start_ms;
                pl->drv_retry_count++;
                DWORD opn_err = 0;
                BOOL opn_pres = FALSE;
                int iface_cnt = 0;
                HANDLE nh = OpenControl(&opn_err, &opn_pres, &iface_cnt);
                if (nh != INVALID_HANDLE_VALUE) {
                    pl->pad = nh;
                    pl->drv_reconnecting = false;
                    pl->drv_retry_count = 0;
                    pl->pad_state = PAD_OPEN;
                    wcscpy_s(pl->pad_status, 160, L"Sanal kol açık");
                    QueueToast(L"Sanal kol bağlantısı yeniden kuruldu", TOAST_OK, 3500);
                } else if (pl->drv_retry_count >= 10) {
                    pl->drv_reconnecting = false;
                    pl->pad_active = FALSE;
                    pl->pad_state = PAD_ERROR;
                    if (pl->player_idx == 1 && iface_cnt < 2) {
                        wcscpy_s(pl->pad_status, 160, L"İkinci sanal kol yok — Uygulama sekmesinden ekle");
                    } else {
                        wcscpy_s(pl->pad_status, 160, L"Sürücü bağlantısı koptu (10/10 başarısız)");
                    }
                    QueueToast(L"Sürücüye yeniden bağlanılamadı", TOAST_ERR, 4000);
                } else {
                    _snwprintf_s(pl->pad_status, 160, _TRUNCATE,
                        L"Sürücü koptu — deneniyor (%d/10)", pl->drv_retry_count);
                }
            }
        }

        if (pl->pad != INVALID_HANDLE_VALUE && pl->pad_active) {
            DWORD ret = 0;
            BOOL io_ok = DeviceIoControl(pl->pad, IOCTL_JOYPAD_SET_REPORT,
                &rep, sizeof(rep), nullptr, 0, &ret, nullptr);
            double after_io_ms = QpcNowMs();
            if (io_ok) {
                lat_ring[lat_pos] = after_io_ms - read_start_ms;
                lat_pos = (lat_pos + 1) % 100;
                if (lat_cnt < 100) lat_cnt++;
            } else {
                DWORD err = GetLastError();
                CloseHandle(pl->pad);
                pl->pad = INVALID_HANDLE_VALUE;
                pl->pad_state = PAD_ERROR;
                pl->drv_reconnecting = true;
                pl->drv_retry_count = 0;
                pl->drv_last_retry_ms = after_io_ms;
                _snwprintf_s(pl->pad_status, 160, _TRUNCATE,
                    L"Sürücü koptu (hata %lu) — yeniden deneniyor…", err);
            }
        } else {
            double after_proc_ms = QpcNowMs();
            lat_ring[lat_pos] = after_proc_ms - read_start_ms;
            lat_pos = (lat_pos + 1) % 100;
            if (lat_cnt < 100) lat_cnt++;
        }

        if (lat_cnt > 0) {
            double sum_lat = 0.0;
            for (int k = 0; k < lat_cnt; k++) sum_lat += lat_ring[k];
            pl->avg_latency_ms = sum_lat / static_cast<double>(lat_cnt);
        }
        if (loop_cnt > 0) {
            double sum_dt = 0.0;
            for (int k = 0; k < loop_cnt; k++) sum_dt += loop_ring[k];
            double avg_dt = sum_dt / static_cast<double>(loop_cnt);
            pl->actual_hz = (avg_dt > 0.05) ? static_cast<int>(1000.0 / avg_dt + 0.5) : 0;
        }
        LeaveCriticalSection(&pl->cs);
    }

    timeEndPeriod(1);
    return 0;
}

static void StopPlayerPad(int pidx, WCHAR *toast_out, size_t toast_cap, ToastKind *tkind_out)
{
    if (pidx < 0 || pidx >= PLAYER_COUNT) return;
    PlayerState &pl = g_players[pidx];
    EnterCriticalSection(&pl.cs);
    if (pl.pad != INVALID_HANDLE_VALUE) {
        JOYPAD_REPORT zero{};
        DWORD ret = 0;
        DeviceIoControl(pl.pad, IOCTL_JOYPAD_SET_REPORT, &zero, sizeof(zero), nullptr, 0, &ret, nullptr);
        CloseHandle(pl.pad);
        pl.pad = INVALID_HANDLE_VALUE;
    }
    pl.pad_active = FALSE;
    pl.drv_reconnecting = false;
    pl.drv_retry_count = 0;
    pl.pad_state = PAD_CLOSED;
    wcscpy_s(pl.pad_status, 160, (!pl.enabled && pidx == 1) ? L"Oyuncu 2 kapalı" : L"Sanal kol kapalı");
    LeaveCriticalSection(&pl.cs);

    if (toast_out && toast_cap > 0) {
        _snwprintf_s(toast_out, toast_cap, _TRUNCATE, L"Oyuncu %d: Sanal kol durduruldu", pidx + 1);
    }
    if (tkind_out) *tkind_out = TOAST_INFO;
}

static bool StartPlayerPad(int pidx, WCHAR *toast_out, size_t toast_cap, ToastKind *tkind_out)
{
    if (pidx < 0 || pidx >= PLAYER_COUNT) return false;
    PlayerState &pl = g_players[pidx];

    BOOL other_open = FALSE;
    EnterCriticalSection(&g_players[1 - pidx].cs);
    other_open = (g_players[1 - pidx].pad != INVALID_HANDLE_VALUE);
    LeaveCriticalSection(&g_players[1 - pidx].cs);

    bool ok_open = false;
    EnterCriticalSection(&pl.cs);
    if (pl.pad != INVALID_HANDLE_VALUE && pl.pad_active) {
        ok_open = true;
    } else {
        DWORD err = 0;
        BOOL present = FALSE;
        int iface_cnt = 0;
        HANDLE h = OpenControl(&err, &present, &iface_cnt);
        if (h != INVALID_HANDLE_VALUE) {
            pl.pad = h;
            pl.pad_active = TRUE;
            pl.drv_reconnecting = false;
            pl.drv_retry_count = 0;
            pl.pad_state = PAD_OPEN;
            wcscpy_s(pl.pad_status, 160, L"Sanal kol açık");
            if (toast_out && toast_cap > 0) {
                _snwprintf_s(toast_out, toast_cap, _TRUNCATE,
                    L"Oyuncu %d: Sanal kol başlatıldı — Xbox kolu hazır", pidx + 1);
            }
            if (tkind_out) *tkind_out = TOAST_OK;
            ok_open = true;
        } else {
            pl.pad_active = FALSE;
            pl.drv_reconnecting = false;
            pl.pad_state = PAD_ERROR;
            if (pidx == 1 && (other_open || iface_cnt < 2)) {
                wcscpy_s(pl.pad_status, 160, L"İkinci sanal kol yok — Uygulama sekmesinden ekle");
            } else if (!present) {
                _snwprintf_s(pl.pad_status, 160, _TRUNCATE, L"Sürücü kurulu değil (hata %lu)", err);
            } else if (err == ERROR_ACCESS_DENIED || err == ERROR_SHARING_VIOLATION) {
                _snwprintf_s(pl.pad_status, 160, _TRUNCATE, L"Sürücü başka programda açık (hata %lu)", err);
            } else {
                _snwprintf_s(pl.pad_status, 160, _TRUNCATE, L"Sürücü açılamadı (hata %lu)", err);
            }
            if (toast_out && toast_cap > 0) {
                wcscpy_s(toast_out, toast_cap, pl.pad_status);
            }
            if (tkind_out) *tkind_out = TOAST_ERR;
        }
    }
    LeaveCriticalSection(&pl.cs);
    return ok_open;
}

static void SetPlayer2Enabled(bool on, bool notify)
{
    g_p2_enabled = on ? 1 : 0;
    if (on) {
        EnterCriticalSection(&g_players[1].cs);
        g_players[1].enabled = TRUE;
        if (!g_players[1].pad_active) {
            wcscpy_s(g_players[1].pad_status, 160, L"Sanal kol kapalı");
        }
        LeaveCriticalSection(&g_players[1].cs);
        InterlockedExchange(&g_players[1].rescan_req, 1);
        if (notify) ShowToast(L"Oyuncu 2 etkinleştirildi", TOAST_OK, 3000);
    } else {
        StopPlayerPad(1, nullptr, 0, nullptr);
        InterlockedExchange(&g_players[1].active_joy_id_atomic, -1);
        EnterCriticalSection(&g_players[1].cs);
        g_players[1].enabled = FALSE;
        g_players[1].joy_id = -1;
        g_players[1].joy_ok = FALSE;
        g_players[1].joy_disconnected = FALSE;
        g_players[1].calib_step = 0;
        g_players[1].auto_dz_active = false;
        wcscpy_s(g_players[1].pad_status, 160, L"Oyuncu 2 kapalı");
        LeaveCriticalSection(&g_players[1].cs);
        if (g_sel_player == 1) {
            g_capture_btn = -1;
            g_detect_axis = -1;
        }
        if (notify) ShowToast(L"Oyuncu 2 kapatıldı", TOAST_INFO, 3000);
    }
    SaveAppSettings();
    UpdateTimerRate(true);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void ToggleVirtualPad(int pidx)
{
    if (pidx < 0 || pidx >= PLAYER_COUNT) return;
    if (pidx == 1 && !g_p2_enabled) {
        SetPlayer2Enabled(true, false);
    }

    BOOL was_active = FALSE;
    EnterCriticalSection(&g_players[pidx].cs);
    was_active = g_players[pidx].pad_active;
    LeaveCriticalSection(&g_players[pidx].cs);

    WCHAR toast_buf[192] = L"";
    ToastKind tkind = TOAST_INFO;
    if (was_active) {
        StopPlayerPad(pidx, toast_buf, 192, &tkind);
    } else {
        StartPlayerPad(pidx, toast_buf, 192, &tkind);
    }
    if (toast_buf[0]) {
        ShowToast(toast_buf, tkind);
    }
}

// Ctrl+Alt+J her iki oyuncunun sanal kolunu birlikte aç/kapatır
static void ToggleBothVirtualPads()
{
    BOOL p0_act = FALSE;
    BOOL p1_act = FALSE;
    EnterCriticalSection(&g_players[0].cs);
    p0_act = g_players[0].pad_active;
    LeaveCriticalSection(&g_players[0].cs);
    EnterCriticalSection(&g_players[1].cs);
    p1_act = g_players[1].pad_active;
    LeaveCriticalSection(&g_players[1].cs);

    if (p0_act || p1_act) {
        StopPlayerPad(0, nullptr, 0, nullptr);
        StopPlayerPad(1, nullptr, 0, nullptr);
        ShowToast(g_p2_enabled ? L"Her iki sanal kol durduruldu" : L"Sanal kol durduruldu", TOAST_INFO, 3500);
    } else {
        WCHAR t0[192] = L"";
        ToastKind k0 = TOAST_INFO;
        bool ok0 = StartPlayerPad(0, t0, 192, &k0);
        if (g_p2_enabled) {
            WCHAR t1[192] = L"";
            ToastKind k1 = TOAST_INFO;
            bool ok1 = StartPlayerPad(1, t1, 192, &k1);
            if (ok0 && ok1) {
                ShowToast(L"Oyuncu 1 ve Oyuncu 2 sanal kolları başlatıldı", TOAST_OK, 4000);
            } else if (ok0 && !ok1) {
                WCHAR msg[192];
                _snwprintf_s(msg, 192, _TRUNCATE, L"Oyuncu 1 açıldı · Oyuncu 2: %s", t1);
                ShowToast(msg, TOAST_WARN, 4500);
            } else {
                ShowToast(t0[0] ? t0 : L"Sanal kollar açılamadı", TOAST_ERR, 4000);
            }
        } else {
            if (t0[0]) ShowToast(t0, k0, 4000);
        }
    }
}

static void CancelInteractiveModes(bool notify)
{
    bool had_mode = false;
    for (int p = 0; p < PLAYER_COUNT; p++) {
        EnterCriticalSection(&g_players[p].cs);
        if (g_players[p].calib_step != 0) {
            g_players[p].calib_step = 0;
            had_mode = true;
        }
        if (g_players[p].auto_dz_active) {
            g_players[p].auto_dz_active = false;
            had_mode = true;
        }
        LeaveCriticalSection(&g_players[p].cs);
    }

    if (g_capture_btn >= 0 || g_detect_axis >= 0) {
        had_mode = true;
    }
    g_capture_btn = -1;
    g_detect_axis = -1;
    if (had_mode && notify) {
        ShowToast(L"İşlem iptal edildi", TOAST_INFO, 2500);
    } else if (had_mode && g_hwnd) {
        InvalidateRect(g_hwnd, nullptr, FALSE);
    }
}

static void StartCalibrationWizard()
{
    PlayerState &pl = g_players[g_sel_player];
    BOOL joy_ok = FALSE;
    EnterCriticalSection(&pl.cs);
    joy_ok = pl.joy_ok;
    LeaveCriticalSection(&pl.cs);

    if (!joy_ok) {
        ShowToast(L"Joystick bağlı değil — takıp Yenile düğmesine basın", TOAST_WARN, 3500);
        return;
    }

    CancelInteractiveModes(false);

    EnterCriticalSection(&pl.cs);
    pl.calib_step = 1;
    pl.calib_phase_start = GetTickCount64();
    pl.calib_samples = 0;
    for (int k = 0; k < 4; k++) {
        pl.calib_sum[k] = 0.0;
        pl.calib_min[k] = 65535;
        pl.calib_max[k] = 0;
        pl.calib_center[k] = 32767;
        pl.calib_axis_ok[k] = false;
    }
    LeaveCriticalSection(&pl.cs);

    UpdateTimerRate(true);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void ApplyCalibrationWizard()
{
    PlayerState &pl = g_players[g_sel_player];
    bool any_ok = false;
    EnterCriticalSection(&pl.cs);
    for (int k = 0; k < 4; k++) {
        if (pl.calib_axis_ok[k]) {
            pl.cfg.calib_min[k] = static_cast<int>(pl.calib_min[k]);
            pl.cfg.calib_mid[k] = static_cast<int>(pl.calib_center[k]);
            pl.cfg.calib_max[k] = static_cast<int>(pl.calib_max[k]);
            any_ok = true;
        } else {
            pl.cfg.calib_min[k] = 0;
            pl.cfg.calib_mid[k] = 0;
            pl.cfg.calib_max[k] = 0;
        }
    }
    if (any_ok) {
        pl.cfg.calib_enabled = 1;
        pl.dirty = TRUE;
    }
    pl.calib_step = 0;
    LeaveCriticalSection(&pl.cs);

    UpdateWindowTitle();
    if (any_ok) {
        ShowToast(L"Kalibrasyon uygulandı", TOAST_OK, 3500);
    } else {
        ShowToast(L"Hiçbir eksende yeterli hareket algılanmadı", TOAST_WARN, 4000);
    }
}

static void ResetCalibration()
{
    PlayerState &pl = g_players[g_sel_player];
    EnterCriticalSection(&pl.cs);
    pl.cfg.calib_enabled = 0;
    for (int k = 0; k < 4; k++) {
        pl.cfg.calib_min[k] = 0;
        pl.cfg.calib_mid[k] = 0;
        pl.cfg.calib_max[k] = 0;
    }
    pl.calib_step = 0;
    pl.dirty = TRUE;
    LeaveCriticalSection(&pl.cs);

    UpdateWindowTitle();
    ShowToast(L"Kalibrasyon sıfırlandı", TOAST_INFO, 3000);
}

// Otomatik ölü bölge ölçümü başlat/iptal
static void ToggleAutoDeadzone()
{
    PlayerState &pl = g_players[g_sel_player];
    bool was_on = false;
    BOOL joy_ok = FALSE;
    EnterCriticalSection(&pl.cs);
    was_on = pl.auto_dz_active;
    joy_ok = pl.joy_ok;
    LeaveCriticalSection(&pl.cs);

    if (was_on) {
        CancelInteractiveModes(true);
        return;
    }
    if (!joy_ok) {
        ShowToast(L"Joystick bağlı değil — takıp Yenile düğmesine basın", TOAST_WARN, 3500);
        return;
    }

    CancelInteractiveModes(false);
    EnterCriticalSection(&pl.cs);
    pl.auto_dz_active = true;
    pl.auto_dz_start_ms = QpcNowMs();
    pl.auto_dz_max_l = 0.0;
    pl.auto_dz_max_r = 0.0;
    pl.auto_dz_samples = 0;
    LeaveCriticalSection(&pl.cs);

    ShowToast(L"Çubuklara dokunma — 3 sn titreme ölçülüyor…", TOAST_INFO, 3200);
    UpdateTimerRate(true);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

// Çubuk izi ve sınır haritasını sıfırla
static void ResetStickTrail(int stick_idx)
{
    if (stick_idx < 0 || stick_idx > 1) return;
    PlayerState &pl = g_players[g_sel_player];
    EnterCriticalSection(&pl.cs);
    pl.trail[stick_idx].clear();
    for (int b = 0; b < BOUNDARY_BINS; b++) {
        pl.boundary_max[stick_idx][b] = 0.0f;
    }
    LeaveCriticalSection(&pl.cs);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

// Son 10 sn basış sayacını sıfırla
static void ResetPressCounter()
{
    PlayerState &pl = g_players[g_sel_player];
    EnterCriticalSection(&pl.cs);
    for (int b = 0; b < 32; b++) {
        pl.press_times_ms[b].clear();
    }
    LeaveCriticalSection(&pl.cs);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void StartButtonCapture(int idx)
{
    if (idx < 0 || idx >= UI_BTN_ROWS) return;
    if (g_capture_btn == idx) {
        CancelInteractiveModes(false);
        return;
    }
    PlayerState &pl = g_players[g_sel_player];
    g_detect_axis = -1;
    BOOL joy_ok = FALSE;
    EnterCriticalSection(&pl.cs);
    pl.calib_step = 0;
    pl.auto_dz_active = false;
    g_capture_init_btns = pl.raw_joy.dwButtons | pl.held_joy_buttons;
    joy_ok = pl.joy_ok;
    LeaveCriticalSection(&pl.cs);

    g_capture_btn = idx;
    g_capture_start = GetTickCount64();
    if (!joy_ok) {
        ShowToast(L"Joystick bağlı değil — takıp Yenile düğmesine basın", TOAST_WARN, 3500);
    }
    UpdateTimerRate(true);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void StartAxisDetect(int idx)
{
    if (idx < 0 || idx >= AXIS_COUNT) return;
    if (g_detect_axis == idx) {
        CancelInteractiveModes(false);
        return;
    }
    PlayerState &pl = g_players[g_sel_player];
    g_capture_btn = -1;
    BOOL joy_ok = FALSE;
    EnterCriticalSection(&pl.cs);
    pl.calib_step = 0;
    pl.auto_dz_active = false;
    g_detect_init_raw[0] = pl.raw_joy.dwXpos;
    g_detect_init_raw[1] = pl.raw_joy.dwYpos;
    g_detect_init_raw[2] = pl.raw_joy.dwZpos;
    g_detect_init_raw[3] = pl.raw_joy.dwRpos;
    joy_ok = pl.joy_ok;
    LeaveCriticalSection(&pl.cs);

    g_detect_axis = idx;
    g_detect_start = GetTickCount64();

    WCHAR msg[160];
    if (!joy_ok) {
        _snwprintf_s(msg, 160, _TRUNCATE, L"Joystick bağlı değil (%s algılama bekleniyor)", g_axis_defs[idx].label);
        ShowToast(msg, TOAST_WARN, 4000);
    } else {
        _snwprintf_s(msg, 160, _TRUNCATE, L"%s için: çubuğu %s yönüne sonuna kadar it… (Esc: iptal)",
            g_axis_defs[idx].label, g_axis_defs[idx].dir_hint);
        ShowToast(msg, TOAST_INFO, 5000);
    }
    UpdateTimerRate(true);
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void DoSaveAction()
{
    SavePlayerProfile(g_sel_player, false);
}

static void DoDefaultAction(HWND hwnd)
{
    if (MessageBoxW(hwnd, L"Bu profildeki tüm ayarlar varsayılan değerlere döndürülsün mü?",
                    L"Varsayılan Ayarlar", MB_YESNO | MB_ICONQUESTION) == IDYES) {
        CancelInteractiveModes(false);
        PlayerState &pl = g_players[g_sel_player];
        CONFIG def_snap{};
        EnterCriticalSection(&pl.cs);
        SetDefaultConfig(&pl.cfg, true);
        def_snap = pl.cfg;
        pl.dirty = TRUE;
        LeaveCriticalSection(&pl.cs);
        SyncAnimImmediate(def_snap);
        UpdateWindowTitle();
        ShowToast(L"Varsayılan ayarlar yüklendi", TOAST_INFO, 4000);
    }
}

static void UpdateTimerRate(bool need_fast)
{
    if (!g_hwnd || need_fast == g_fast_timer) return;
    g_fast_timer = need_fast;
    SetTimer(g_hwnd, IDT_UI_TIMER, need_fast ? 16u : 30u, nullptr);
}

static void OnProfileAutoSwitchTimer()
{
    if (!g_auto_profile || g_modal_open) return;
    if (g_capture_btn >= 0 || g_detect_axis >= 0) return;

    for (int p = 0; p < PLAYER_COUNT; p++) {
        bool busy = false;
        EnterCriticalSection(&g_players[p].cs);
        busy = (g_players[p].calib_step != 0) || g_players[p].auto_dz_active;
        LeaveCriticalSection(&g_players[p].cs);
        if (busy) return;
    }

    HWND fg = GetForegroundWindow();
    if (!fg || fg == g_hwnd) return;

    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == 0 || pid == GetCurrentProcessId()) return;

    HANDLE hproc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hproc) return;

    WCHAR full_img[MAX_PATH] = {};
    DWORD cch = MAX_PATH;
    BOOL got = QueryFullProcessImageNameW(hproc, 0, full_img, &cch);
    CloseHandle(hproc);
    if (!got || !full_img[0]) return;

    const WCHAR *slash = wcsrchr(full_img, L'\\');
    const WCHAR *exe_name = slash ? (slash + 1) : full_img;
    if (!exe_name[0]) return;

    int cur_idx0 = g_players[0].profile_idx;
    if (cur_idx0 >= 0 && cur_idx0 < static_cast<int>(g_profiles.size())) {
        const WCHAR *cur_game = g_profiles[static_cast<size_t>(cur_idx0)].game_exe;
        if (cur_game[0] && _wcsicmp(cur_game, exe_name) == 0) {
            return;
        }
    }

    for (size_t i = 0; i < g_profiles.size(); i++) {
        if (g_profiles[i].game_exe[0] && _wcsicmp(g_profiles[i].game_exe, exe_name) == 0) {
            SwitchPlayerToProfileIndex(0, static_cast<int>(i), true);
            break;
        }
    }
}

static void OnUiTimer()
{
    PlayerState &pl = g_players[g_sel_player];
    BOOL joy_ok = FALSE;
    JOYINFOEX raw{};
    DWORD held_btns = 0;
    JOYCAPSW caps{};
    CONFIG cfg_snap{};
    int cal_step = 0;
    ULONGLONG cal_start = 0;
    bool auto_dz_done = false;
    int auto_dz_result = 8;
    double auto_dz_max_pct = 0.0;
    double auto_dz_l_pct = 0.0;
    double auto_dz_r_pct = 0.0;
    bool auto_dz_still_on = false;

    ULONGLONG now = GetTickCount64();
    double now_ms = QpcNowMs();

    EnterCriticalSection(&pl.cs);
    joy_ok = pl.joy_ok;
    raw = pl.raw_joy;
    held_btns = pl.held_joy_buttons;
    caps = pl.joy_caps;
    cfg_snap = pl.cfg;
    cal_step = pl.calib_step;
    cal_start = pl.calib_phase_start;

    // Kalibrasyon sihirbazı adım geçişleri
    if (cal_step == 1 || cal_step == 2) {
        if (!joy_ok) {
            pl.calib_step = 0;
            cal_step = 0;
        } else if (cal_step == 1 && now - cal_start >= 2000) {
            DWORD cur_raw[4] = { raw.dwXpos, raw.dwYpos, raw.dwZpos, raw.dwRpos };
            for (int k = 0; k < 4; k++) {
                DWORD cval = (pl.calib_samples > 0)
                    ? static_cast<DWORD>(pl.calib_sum[k] / static_cast<double>(pl.calib_samples) + 0.5)
                    : cur_raw[k];
                pl.calib_center[k] = cval;
                pl.calib_min[k] = cval;
                pl.calib_max[k] = cval;
            }
            pl.calib_step = 2;
            pl.calib_phase_start = now;
            cal_step = 2;
        } else if (cal_step == 2 && now - cal_start >= 6000) {
            UINT mins[4] = { caps.wXmin, caps.wYmin, caps.wZmin, caps.wRmin };
            UINT maxs[4] = { caps.wXmax, caps.wYmax, caps.wZmax, caps.wRmax };
            for (int k = 0; k < 4; k++) {
                double tot_span = (maxs[k] > mins[k]) ? static_cast<double>(maxs[k] - mins[k]) : 65535.0;
                double meas_span = (pl.calib_max[k] > pl.calib_min[k])
                    ? static_cast<double>(pl.calib_max[k] - pl.calib_min[k]) : 0.0;
                pl.calib_axis_ok[k] = (meas_span >= tot_span * 0.20) &&
                                      (pl.calib_max[k] > pl.calib_center[k]) &&
                                      (pl.calib_center[k] > pl.calib_min[k]);
            }
            pl.calib_step = 3;
            cal_step = 3;
        }
    }

    // Otomatik ölü bölge 3 sn tamamlanma kontrolü
    if (pl.auto_dz_active) {
        if (!joy_ok) {
            pl.auto_dz_active = false;
        } else if (now_ms - pl.auto_dz_start_ms >= 3000.0) {
            double max_dev = (max)(pl.auto_dz_max_l, pl.auto_dz_max_r);
            double dz_frac = max_dev * 1.3 + 0.02;
            auto_dz_result = ClampInt(static_cast<int>(dz_frac * 100.0 + 0.5), 2, 40);
            auto_dz_max_pct = max_dev * 100.0;
            auto_dz_l_pct = pl.auto_dz_max_l * 100.0;
            auto_dz_r_pct = pl.auto_dz_max_r * 100.0;
            pl.cfg.deadzone = auto_dz_result;
            cfg_snap = pl.cfg;
            pl.dirty = TRUE;
            pl.auto_dz_active = false;
            auto_dz_done = true;
        } else {
            auto_dz_still_on = true;
        }
    }
    LeaveCriticalSection(&pl.cs);

    if (auto_dz_done) {
        AppendHealthCsv(auto_dz_max_pct, auto_dz_l_pct, auto_dz_r_pct);
        UpdateWindowTitle();
        int m_pct = static_cast<int>(auto_dz_max_pct + 0.5);
        WCHAR dz_msg[160];
        _snwprintf_s(dz_msg, 160, _TRUNCATE, L"Ölü bölge %%%d yapıldı (titreme %%%d)", auto_dz_result, m_pct);
        ShowToast(dz_msg, TOAST_OK, 4000);
    }

    // 1. Tuş yakalama kontrolü (17 Xbox tuşu + Hassas mod)
    if (g_capture_btn >= 0) {
        if (now - g_capture_start >= 5000) {
            g_capture_btn = -1;
            ShowToast(L"Tuş atama zaman aşımına uğradı", TOAST_WARN, 3000);
        } else if (joy_ok) {
            DWORD cur_btns = raw.dwButtons | held_btns;
            g_capture_init_btns &= cur_btns;
            DWORD newly_pressed = cur_btns & (~g_capture_init_btns);
            if (newly_pressed != 0) {
                int found_btn = 0;
                for (int i = 0; i < 32; i++) {
                    if (newly_pressed & (1u << i)) {
                        found_btn = i + 1;
                        break;
                    }
                }
                if (found_btn > 0) {
                    int target_idx = g_capture_btn;
                    EnterCriticalSection(&pl.cs);
                    for (int i = 0; i < BTN_COUNT; i++) {
                        if (pl.cfg.btn_map[i] == found_btn) pl.cfg.btn_map[i] = 0;
                    }
                    if (pl.cfg.precision_btn == found_btn) pl.cfg.precision_btn = 0;

                    if (target_idx == BTN_IDX_PRECISION) {
                        pl.cfg.precision_btn = found_btn;
                    } else if (target_idx >= 0 && target_idx < BTN_COUNT) {
                        pl.cfg.btn_map[target_idx] = found_btn;
                    }
                    pl.dirty = TRUE;
                    LeaveCriticalSection(&pl.cs);
                    g_capture_btn = -1;
                    UpdateWindowTitle();

                    WCHAR msg[128];
                    const WCHAR *row_lbl = (target_idx == BTN_IDX_PRECISION)
                        ? L"Hassas mod" : g_btn_defs[target_idx].ui_name;
                    _snwprintf_s(msg, 128, _TRUNCATE, L"%s → Tuş %d atandı", row_lbl, found_btn);
                    ShowToast(msg, TOAST_OK, 3000);
                }
            }
        }
    }

    // 2. Eksen algılama kontrolü
    if (g_detect_axis >= 0) {
        if (now - g_detect_start >= 5000) {
            g_detect_axis = -1;
            ShowToast(L"Eksen algılama zaman aşımına uğradı", TOAST_WARN, 3000);
        } else if (joy_ok) {
            DWORD cur_raw[4] = { raw.dwXpos, raw.dwYpos, raw.dwZpos, raw.dwRpos };
            UINT mins[4] = { caps.wXmin, caps.wYmin, caps.wZmin, caps.wRmin };
            UINT maxs[4] = { caps.wXmax, caps.wYmax, caps.wZmax, caps.wRmax };
            int best_ax = -1;
            double best_diff = 0.45;
            double best_signed = 0.0;

            for (int i = 0; i < 4; i++) {
                if (maxs[i] > mins[i]) {
                    double span = static_cast<double>(maxs[i] - mins[i]);
                    double diff = (static_cast<double>(cur_raw[i]) - static_cast<double>(g_detect_init_raw[i])) / span * 2.0;
                    if (fabs(diff) > best_diff) {
                        best_diff = fabs(diff);
                        best_ax = i;
                        best_signed = diff;
                    }
                }
            }

            if (best_ax >= 0) {
                int inv = (best_signed < 0.0) ? 1 : 0;
                int target_ax = g_detect_axis;
                const WCHAR *ax_names[4] = { L"x", L"y", L"z", L"r" };
                EnterCriticalSection(&pl.cs);
                pl.cfg.axis_map[target_ax] = best_ax;
                pl.cfg.axis_inv[target_ax] = inv;
                cfg_snap = pl.cfg;
                pl.dirty = TRUE;
                LeaveCriticalSection(&pl.cs);
                g_detect_axis = -1;
                UpdateWindowTitle();

                WCHAR msg[128];
                _snwprintf_s(msg, 128, _TRUNCATE, L"%s → Eksen %s%s algılandı",
                    g_axis_defs[target_ax].label, ax_names[best_ax], inv ? L" (ters)" : L"");
                ShowToast(msg, TOAST_OK, 3500);
            }
        }
    }

    // 3. Anahtar animasyonları
    bool animating = false;
    auto StepAnim = [&](float &cur_a, bool on) {
        float target = on ? 1.0f : 0.0f;
        float diff = target - cur_a;
        if (fabsf(diff) > 0.01f) {
            cur_a += diff * 0.32f;
            animating = true;
        } else {
            cur_a = target;
        }
    };
    for (int i = 0; i < AXIS_COUNT; i++) {
        StepAnim(g_anim_inv[i], cfg_snap.axis_inv[i] != 0);
    }
    StepAnim(g_anim_pov, cfg_snap.pov_dpad != 0);
    StepAnim(g_anim_circ_dz, cfg_snap.circular_dz != 0);
    StepAnim(g_anim_combo_guide, cfg_snap.combo_guide != 0);
    StepAnim(g_anim_magnet, cfg_snap.magnet_deg > 0);
    StepAnim(g_anim_auto_prof, g_auto_profile != 0);
    StepAnim(g_anim_p2_enable, g_p2_enabled != 0);

    ULONGLONG toast_end = 0;
    EnterCriticalSection(&g_toast_cs);
    toast_end = g_toast_until;
    LeaveCriticalSection(&g_toast_cs);

    bool need_fast = animating || (g_capture_btn >= 0) || (g_detect_axis >= 0) ||
                     (cal_step > 0) || auto_dz_still_on || (now < toast_end) || g_dragging_dz;
    UpdateTimerRate(need_fast);

    if (g_hwnd) {
        InvalidateRect(g_hwnd, nullptr, FALSE);
    }
}

// Çift tampon yönetimi
static void FreeBackBuffer()
{
    if (g_mem_dc) {
        if (g_old_bmp) {
            SelectObject(g_mem_dc, g_old_bmp);
            g_old_bmp = nullptr;
        }
        if (g_mem_bmp) {
            DeleteObject(g_mem_bmp);
            g_mem_bmp = nullptr;
        }
        DeleteDC(g_mem_dc);
        g_mem_dc = nullptr;
    }
    g_buf_w = 0;
    g_buf_h = 0;
}

static bool EnsureBackBuffer(HDC ref_dc, int w, int h)
{
    if (w <= 0 || h <= 0) return false;
    if (g_mem_dc && g_buf_w == w && g_buf_h == h) return true;
    FreeBackBuffer();
    g_mem_dc = CreateCompatibleDC(ref_dc);
    if (!g_mem_dc) return false;
    g_mem_bmp = CreateCompatibleBitmap(ref_dc, w, h);
    if (!g_mem_bmp) {
        DeleteDC(g_mem_dc);
        g_mem_dc = nullptr;
        return false;
    }
    g_old_bmp = static_cast<HBITMAP>(SelectObject(g_mem_dc, g_mem_bmp));
    g_buf_w = w;
    g_buf_h = h;
    return true;
}

// GDI+ çizim yardımcıları
static void MakeRoundRect(Gdiplus::GraphicsPath &path, const Gdiplus::RectF &r, float rad)
{
    path.Reset();
    if (r.Width <= 0.0f || r.Height <= 0.0f) return;
    float d = (min)(rad * 2.0f, (min)(r.Width, r.Height));
    if (d <= 1.0f) {
        path.AddRectangle(r);
        return;
    }
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

static void FillRoundRect(Gdiplus::Graphics &g, const Gdiplus::RectF &r, float rad, Gdiplus::Color fill)
{
    Gdiplus::GraphicsPath path;
    MakeRoundRect(path, r, rad);
    Gdiplus::SolidBrush br(fill);
    g.FillPath(&br, &path);
}

static void StrokeRoundRect(Gdiplus::Graphics &g, const Gdiplus::RectF &r, float rad, Gdiplus::Color col, float width = 1.0f)
{
    Gdiplus::GraphicsPath path;
    MakeRoundRect(path, r, rad);
    Gdiplus::Pen pen(col, width);
    g.DrawPath(&pen, &path);
}

static void DrawCard(Gdiplus::Graphics &g, const Gdiplus::RectF &r, float rad, DWORD fill_col, DWORD border_col)
{
    FillRoundRect(g, r, rad, CArgb(fill_col));
    StrokeRoundRect(g, r, rad, CArgb(border_col), SF(1.0f));
}

static void DrawGlowRect(Gdiplus::Graphics &g, const Gdiplus::RectF &r, float rad, DWORD col, float strength)
{
    for (int k = 3; k >= 1; k--) {
        float ex = SF(2.2f * static_cast<float>(k));
        Gdiplus::RectF gr(r.X - ex, r.Y - ex, r.Width + ex * 2.0f, r.Height + ex * 2.0f);
        int a = static_cast<int>(28.0f * strength / static_cast<float>(k));
        FillRoundRect(g, gr, rad + ex, CAlpha(col, a));
    }
}

static void DrawGlowCircle(Gdiplus::Graphics &g, float cx, float cy, float rad, DWORD col, float strength)
{
    for (int k = 3; k >= 1; k--) {
        float rr = rad + SF(2.5f * static_cast<float>(k));
        int a = static_cast<int>(30.0f * strength / static_cast<float>(k));
        Gdiplus::SolidBrush br(CAlpha(col, a));
        g.FillEllipse(&br, cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
    }
}

static void DrawLabel(Gdiplus::Graphics &g, const WCHAR *txt, const Gdiplus::Font &font,
                      const Gdiplus::RectF &rc, Gdiplus::Color col,
                      Gdiplus::StringAlignment halign = Gdiplus::StringAlignmentNear,
                      Gdiplus::StringAlignment valign = Gdiplus::StringAlignmentCenter)
{
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(halign);
    fmt.SetLineAlignment(valign);
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    fmt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    Gdiplus::SolidBrush br(col);
    g.DrawString(txt, -1, &font, rc, &fmt, &br);
}

static void DrawWrappedLabel(Gdiplus::Graphics &g, const WCHAR *txt, const Gdiplus::Font &font,
                             const Gdiplus::RectF &rc, Gdiplus::Color col)
{
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
    fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::SolidBrush br(col);
    g.DrawString(txt, -1, &font, rc, &fmt, &br);
}

static float MeasureTextWidth(Gdiplus::Graphics &g, const WCHAR *txt, const Gdiplus::Font &font)
{
    Gdiplus::RectF box;
    Gdiplus::StringFormat fmt;
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    g.MeasureString(txt, -1, &font, Gdiplus::PointF(0.0f, 0.0f), &fmt, &box);
    return box.Width;
}

static void AddHitRect(HitType type, int index, const Gdiplus::RectF &r)
{
    HitItem item;
    item.key = { type, index };
    item.rect = r;
    item.is_circle = false;
    g_hits.push_back(item);
}

static void AddHitClipped(HitType type, int index, const Gdiplus::RectF &r, const Gdiplus::RectF &clip)
{
    float x1 = (max)(r.X, clip.X);
    float y1 = (max)(r.Y, clip.Y);
    float x2 = (min)(r.GetRight(), clip.GetRight());
    float y2 = (min)(r.GetBottom(), clip.GetBottom());
    if (x2 > x1 && y2 > y1) {
        AddHitRect(type, index, Gdiplus::RectF(x1, y1, x2 - x1, y2 - y1));
    }
}

static void AddHitCircle(HitType type, int index, float cx, float cy, float rad)
{
    HitItem item;
    item.key = { type, index };
    item.rect = Gdiplus::RectF(cx - rad, cy - rad, rad * 2.0f, rad * 2.0f);
    item.is_circle = true;
    item.cx = cx;
    item.cy = cy;
    item.radius = rad;
    g_hits.push_back(item);
}

static HitKey HitTestPoint(float mx, float my)
{
    for (int i = static_cast<int>(g_hits.size()) - 1; i >= 0; i--) {
        const HitItem &it = g_hits[static_cast<size_t>(i)];
        if (it.is_circle) {
            float dx = mx - it.cx;
            float dy = my - it.cy;
            if (dx * dx + dy * dy <= it.radius * it.radius) {
                return it.key;
            }
        } else if (it.rect.Contains(mx, my)) {
            return it.key;
        }
    }
    return HitKey{};
}

// Özel düğme çizimi
enum BtnStyle {
    BTN_SECONDARY = 0,
    BTN_PRIMARY_GREEN,
    BTN_PRIMARY_STOP,
    BTN_BLUE_WAIT,
    BTN_GHOST_DANGER
};

static void DrawUiButton(Gdiplus::Graphics &g, const Gdiplus::RectF &r, const WCHAR *text,
                         const Gdiplus::Font &font, BtnStyle style, HitKey key, float pulse)
{
    bool hov = (g_hover == key);
    bool prs = (g_pressed == key && hov);
    float rad = (min)(SF(7.0f), r.Height * 0.45f);

    Gdiplus::Color bg, border, fg;
    if (style == BTN_PRIMARY_GREEN) {
        bg = prs ? CArgb(0xFF16A34Au) : (hov ? CArgb(0xFF34D36Eu) : CArgb(COL_ACCENT));
        border = bg;
        fg = CArgb(0xFF07150Cu);
    } else if (style == BTN_PRIMARY_STOP) {
        bg = prs ? CArgb(0xFF281A1Eu) : (hov ? CArgb(0xFF362127u) : CArgb(0xFF281C22u));
        border = CAlpha(COL_ERR, hov ? 210 : 150);
        fg = CArgb(0xFFFCA5A5u);
    } else if (style == BTN_BLUE_WAIT) {
        int a = 55 + static_cast<int>(pulse * 65.0f);
        bg = CAlpha(COL_BLUE, a);
        border = CAlpha(COL_BLUE, 160 + static_cast<int>(pulse * 95.0f));
        fg = CArgb(0xFFDBEAFEu);
    } else if (style == BTN_GHOST_DANGER) {
        bg = prs ? CAlpha(COL_ERR, 70) : (hov ? CAlpha(COL_ERR, 40) : CArgb(0xFF232732u));
        border = hov ? CAlpha(COL_ERR, 160) : CArgb(COL_BORDER);
        fg = hov ? CArgb(0xFFFCA5A5u) : CArgb(COL_SUBTEXT);
    } else {
        bg = prs ? CArgb(0xFF1D2029u) : (hov ? CArgb(0xFF2E3342u) : CArgb(0xFF252934u));
        border = hov ? CArgb(0xFF3B4254u) : CArgb(COL_BORDER);
        fg = CArgb(COL_TEXT);
    }

    FillRoundRect(g, r, rad, bg);
    StrokeRoundRect(g, r, rad, border, SF(1.0f));
    DrawLabel(g, text, font, r, fg, Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
}

// Özel anahtar (toggle) çizimi
static void DrawToggle(Gdiplus::Graphics &g, const Gdiplus::RectF &r, float anim_t, HitKey key)
{
    bool hov = (g_hover == key);
    float rad = r.Height * 0.5f;
    Gdiplus::Color bg = CBlend(hov ? 0xFF323846u : 0xFF282D38u, COL_ACCENT, anim_t);
    FillRoundRect(g, r, rad, bg);
    if (anim_t < 0.5f) {
        StrokeRoundRect(g, r, rad, CArgb(hov ? 0xFF3E4556u : COL_BORDER), SF(1.0f));
    }

    float tpad = SF(2.5f);
    float knob_d = r.Height - tpad * 2.0f;
    float kx = r.X + tpad + (r.Width - knob_d - tpad * 2.0f) * ClampF(anim_t, 0.0f, 1.0f);
    Gdiplus::SolidBrush knob_br(CArgb(0xFFF8FAFCu));
    g.FillEllipse(&knob_br, kx, r.Y + tpad, knob_d, knob_d);
}

// Xbox kolu vektör önizlemesi
static void DrawXboxController(Gdiplus::Graphics &g, const Gdiplus::RectF &area,
                               const JOYPAD_REPORT &rep, DWORD ext_mask, BOOL pad_is_open,
                               float pulse, bool allow_hits,
                               const Gdiplus::Font &f_small, const Gdiplus::Font &f_abxy,
                               const Gdiplus::Font &f_hint)
{
    float s = (min)(area.Width / 500.0f, area.Height / 365.0f);
    if (s <= 0.05f) return;
    float ox = area.X + (area.Width - 500.0f * s) * 0.5f;
    float oy = area.Y + (area.Height - 365.0f * s) * 0.5f;

    auto PX = [&](float px_v) { return ox + px_v * s; };
    auto PY = [&](float py_v) { return oy + py_v * s; };
    auto PR = [&](float rx_v, float ry_v, float rw_v, float rh_v) {
        return Gdiplus::RectF(ox + rx_v * s, oy + ry_v * s, rw_v * s, rh_v * s);
    };

    Gdiplus::RectF hover_ctrl_rc;
    bool has_hover_ctrl = false;

    auto StyleCtrlHighlight = [&](int btn_idx, const Gdiplus::RectF &hrc, float hrad, bool is_circ) {
        if (!allow_hits) return;
        HitKey hk{ HIT_PREVIEW_BTN, btn_idx };
        if (g_hover == hk) {
            has_hover_ctrl = true;
            hover_ctrl_rc = hrc;
            if (is_circ) {
                Gdiplus::Pen hp(CAlpha(0xFFFFFFFFu, 200), SF(1.6f));
                float ex = SF(3.0f);
                g.DrawEllipse(&hp, hrc.X - ex, hrc.Y - ex, hrc.Width + ex * 2.0f, hrc.Height + ex * 2.0f);
            } else {
                float ex = SF(2.5f);
                Gdiplus::RectF hr(hrc.X - ex, hrc.Y - ex, hrc.Width + ex * 2.0f, hrc.Height + ex * 2.0f);
                StrokeRoundRect(g, hr, hrad + ex, CAlpha(0xFFFFFFFFu, 200), SF(1.6f));
            }
        }
        if (g_capture_btn == btn_idx) {
            float ex = SF(2.5f + pulse * 4.0f);
            int a = 150 + static_cast<int>(pulse * 105.0f);
            if (is_circ) {
                DrawGlowCircle(g, hrc.X + hrc.Width * 0.5f, hrc.Y + hrc.Height * 0.5f, hrc.Width * 0.5f, COL_BLUE, 0.7f + pulse * 0.7f);
                Gdiplus::Pen bp(CAlpha(COL_BLUE, a), SF(2.2f));
                g.DrawEllipse(&bp, hrc.X - ex, hrc.Y - ex, hrc.Width + ex * 2.0f, hrc.Height + ex * 2.0f);
            } else {
                DrawGlowRect(g, hrc, hrad, COL_BLUE, 0.7f + pulse * 0.7f);
                Gdiplus::RectF br_rc(hrc.X - ex, hrc.Y - ex, hrc.Width + ex * 2.0f, hrc.Height + ex * 2.0f);
                StrokeRoundRect(g, br_rc, hrad + ex, CAlpha(COL_BLUE, a), SF(2.2f));
            }
        }
    };

    // 1. LT ve RT tetik çubukları
    auto DrawTrigger = [&](int idx, float tx_v, float ty_v, float tw_v, float th_v, UCHAR val, const WCHAR *lbl) {
        Gdiplus::RectF trc = PR(tx_v, ty_v, tw_v, th_v);
        float trad = 6.0f * s;
        float ratio = static_cast<float>(val) / 255.0f;
        bool active = (val > 0) || ((ext_mask & g_btn_defs[idx].xb_mask) != 0);
        if (active && ratio < 0.1f) ratio = 1.0f;

        if (active) DrawGlowRect(g, trc, trad, COL_ACCENT, 0.9f);
        FillRoundRect(g, trc, trad, CArgb(0xFF151820u));
        if (ratio > 0.005f) {
            Gdiplus::GraphicsPath clip_p;
            MakeRoundRect(clip_p, trc, trad);
            Gdiplus::Region old_clip;
            g.GetClip(&old_clip);
            g.SetClip(&clip_p, Gdiplus::CombineModeIntersect);
            Gdiplus::SolidBrush fbr(CAlpha(COL_ACCENT, 225));
            g.FillRectangle(&fbr, trc.X, trc.Y, trc.Width * ratio, trc.Height);
            g.SetClip(&old_clip, Gdiplus::CombineModeReplace);
        }
        StrokeRoundRect(g, trc, trad, active ? CArgb(COL_ACCENT) : CArgb(0xFF333948u), SF(1.2f));
        DrawLabel(g, lbl, f_small, trc, active ? CArgb(0xFFFFFFFFu) : CArgb(COL_SUBTEXT),
            Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
        if (allow_hits) AddHitRect(HIT_PREVIEW_BTN, idx, trc);
        StyleCtrlHighlight(idx, trc, trad, false);
    };
    DrawTrigger(6, 102.0f, 2.0f, 84.0f, 20.0f, rep.LeftTrigger, L"LT");
    DrawTrigger(7, 314.0f, 2.0f, 84.0f, 20.0f, rep.RightTrigger, L"RT");

    // 2. LB ve RB omuz düğmeleri
    auto DrawBumper = [&](int idx, float bx_v, float by_v, float bw_v, float bh_v, const WCHAR *lbl) {
        Gdiplus::RectF brc = PR(bx_v, by_v, bw_v, bh_v);
        float brad = 9.0f * s;
        bool active = (ext_mask & g_btn_defs[idx].xb_mask) != 0;
        if (active) DrawGlowRect(g, brc, brad, COL_ACCENT, 1.0f);
        FillRoundRect(g, brc, brad, active ? CArgb(COL_ACCENT) : CArgb(0xFF232834u));
        StrokeRoundRect(g, brc, brad, active ? CArgb(0xFF86EFACu) : CArgb(0xFF383F50u), SF(1.2f));
        DrawLabel(g, lbl, f_small, brc, active ? CArgb(0xFF07160Cu) : CArgb(COL_TEXT),
            Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
        if (allow_hits) AddHitRect(HIT_PREVIEW_BTN, idx, brc);
        StyleCtrlHighlight(idx, brc, brad, false);
    };
    DrawBumper(4, 86.0f, 27.0f, 108.0f, 22.0f, L"LB");
    DrawBumper(5, 306.0f, 27.0f, 108.0f, 22.0f, L"RB");

    // 3. Xbox kolu gövdesi
    Gdiplus::GraphicsPath body;
    body.StartFigure();
    body.AddBezier(PX(194.0f), PY(62.0f), PX(222.0f), PY(67.0f), PX(278.0f), PY(67.0f), PX(306.0f), PY(62.0f));
    body.AddBezier(PX(306.0f), PY(62.0f), PX(356.0f), PY(56.0f), PX(404.0f), PY(66.0f), PX(424.0f), PY(98.0f));
    body.AddBezier(PX(424.0f), PY(98.0f), PX(448.0f), PY(138.0f), PX(466.0f), PY(214.0f), PX(456.0f), PY(286.0f));
    body.AddBezier(PX(456.0f), PY(286.0f), PX(450.0f), PY(328.0f), PX(414.0f), PY(344.0f), PX(386.0f), PY(324.0f));
    body.AddBezier(PX(386.0f), PY(324.0f), PX(362.0f), PY(306.0f), PX(350.0f), PY(266.0f), PX(322.0f), PY(254.0f));
    body.AddBezier(PX(322.0f), PY(254.0f), PX(288.0f), PY(242.0f), PX(212.0f), PY(242.0f), PX(178.0f), PY(254.0f));
    body.AddBezier(PX(178.0f), PY(254.0f), PX(150.0f), PY(266.0f), PX(138.0f), PY(306.0f), PX(114.0f), PY(324.0f));
    body.AddBezier(PX(114.0f), PY(324.0f), PX(86.0f), PY(344.0f), PX(50.0f), PY(328.0f), PX(44.0f), PY(286.0f));
    body.AddBezier(PX(44.0f), PY(286.0f), PX(34.0f), PY(214.0f), PX(52.0f), PY(138.0f), PX(76.0f), PY(98.0f));
    body.AddBezier(PX(76.0f), PY(98.0f), PX(96.0f), PY(66.0f), PX(144.0f), PY(56.0f), PX(194.0f), PY(62.0f));
    body.CloseFigure();

    Gdiplus::LinearGradientBrush body_br(
        Gdiplus::PointF(PX(250.0f), PY(56.0f)),
        Gdiplus::PointF(PX(250.0f), PY(342.0f)),
        CArgb(0xFF262B37u), CArgb(0xFF191C24u));
    g.FillPath(&body_br, &body);

    Gdiplus::Pen seam_pen(CAlpha(0xFF3A4152u, 110), SF(1.1f));
    g.DrawBezier(&seam_pen, PX(86.0f), PY(112.0f), PX(70.0f), PY(170.0f), PX(68.0f), PY(240.0f), PX(82.0f), PY(304.0f));
    g.DrawBezier(&seam_pen, PX(414.0f), PY(112.0f), PX(430.0f), PY(170.0f), PX(432.0f), PY(240.0f), PX(418.0f), PY(304.0f));

    Gdiplus::Pen body_rim(CArgb(0xFF363D4Eu), SF(1.6f));
    g.DrawPath(&body_rim, &body);

    // Üst orta etkileşimli Xbox (Guide) tuşu
    {
        float gx = PX(250.0f), gy = PY(92.0f), gr = 13.5f * s;
        bool guide_active = (ext_mask & XB_GUIDE) != 0;
        if (guide_active) {
            DrawGlowCircle(g, gx, gy, gr, COL_ACCENT, 1.0f);
        } else if (pad_is_open) {
            DrawGlowCircle(g, gx, gy, gr, COL_ACCENT, 0.55f);
        }
        Gdiplus::SolidBrush gbr(guide_active ? CArgb(COL_ACCENT)
            : (pad_is_open ? CAlpha(COL_ACCENT, 38) : CArgb(0xFF232834u)));
        Gdiplus::Pen gpen(guide_active ? CArgb(0xFF86EFACu)
            : (pad_is_open ? CAlpha(COL_ACCENT, 170) : CArgb(0xFF3A4154u)), SF(1.4f));
        g.FillEllipse(&gbr, gx - gr, gy - gr, gr * 2.0f, gr * 2.0f);
        g.DrawEllipse(&gpen, gx - gr, gy - gr, gr * 2.0f, gr * 2.0f);

        Gdiplus::Pen xpen(guide_active ? CArgb(0xFF07160Cu)
            : (pad_is_open ? CArgb(COL_ACCENT) : CArgb(COL_TEXT)), SF(1.5f));
        float xr = gr * 0.46f;
        g.DrawLine(&xpen, gx - xr, gy - xr, gx + xr, gy + xr);
        g.DrawLine(&xpen, gx + xr, gy - xr, gx - xr, gy + xr);

        if (allow_hits) AddHitCircle(HIT_PREVIEW_BTN, BTN_IDX_GUIDE, gx, gy, gr);
        Gdiplus::RectF grc(gx - gr, gy - gr, gr * 2.0f, gr * 2.0f);
        StyleCtrlHighlight(BTN_IDX_GUIDE, grc, gr, true);
    }

    // 4. Sol ve Sağ Çubuklar
    auto DrawStick = [&](int btn_idx, float cx_n, float cy_n, SHORT vx, SHORT vy, const WCHAR *lbl) {
        float scx = PX(cx_n), scy = PY(cy_n);
        float well_r = 32.0f * s;
        float cap_r = 17.0f * s;
        bool pressed = (ext_mask & g_btn_defs[btn_idx].xb_mask) != 0;

        float nx = static_cast<float>(vx) / 32767.0f;
        float ny = -static_cast<float>(vy) / 32767.0f;
        float mag = sqrtf(nx * nx + ny * ny);
        if (mag > 1.0f) { nx /= mag; ny /= mag; }

        if (pressed) DrawGlowCircle(g, scx, scy, well_r, COL_ACCENT, 1.0f);
        Gdiplus::SolidBrush well_br(CArgb(0xFF151820u));
        g.FillEllipse(&well_br, scx - well_r, scy - well_r, well_r * 2.0f, well_r * 2.0f);
        Gdiplus::Pen ring_pen(pressed ? CArgb(COL_ACCENT) : CArgb(0xFF343B4Cu), pressed ? SF(2.2f) : SF(1.4f));
        g.DrawEllipse(&ring_pen, scx - well_r, scy - well_r, well_r * 2.0f, well_r * 2.0f);

        float dot_x = scx + nx * (13.0f * s);
        float dot_y = scy + ny * (13.0f * s);
        bool moved = (mag > 0.04f);

        Gdiplus::SolidBrush cap_br(pressed ? CArgb(COL_ACCENT) : (moved ? CArgb(0xFF2B3834u) : CArgb(0xFF262B38u)));
        g.FillEllipse(&cap_br, dot_x - cap_r, dot_y - cap_r, cap_r * 2.0f, cap_r * 2.0f);
        Gdiplus::Pen cap_pen(pressed ? CArgb(0xFFBBF7D0u) : (moved ? CArgb(COL_ACCENT) : CArgb(0xFF424A5Eu)), SF(1.3f));
        g.DrawEllipse(&cap_pen, dot_x - cap_r, dot_y - cap_r, cap_r * 2.0f, cap_r * 2.0f);

        Gdiplus::RectF lrc(dot_x - cap_r, dot_y - cap_r, cap_r * 2.0f, cap_r * 2.0f);
        DrawLabel(g, lbl, f_small, lrc, pressed ? CArgb(0xFF07160Cu) : CArgb(COL_SUBTEXT),
            Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

        if (allow_hits) AddHitCircle(HIT_PREVIEW_BTN, btn_idx, scx, scy, well_r);
        Gdiplus::RectF sbrc(scx - well_r, scy - well_r, well_r * 2.0f, well_r * 2.0f);
        StyleCtrlHighlight(btn_idx, sbrc, well_r, true);
    };
    DrawStick(10, 140.0f, 124.0f, rep.ThumbLX, rep.ThumbLY, L"LS");
    DrawStick(11, 305.0f, 192.0f, rep.ThumbRX, rep.ThumbRY, L"RS");

    // 5. D-pad
    {
        float dcx = PX(195.0f), dcy = PY(192.0f);
        float dish_r = 33.0f * s;
        Gdiplus::SolidBrush dish_br(CArgb(0xFF161921u));
        Gdiplus::Pen dish_pen(CArgb(0xFF2D3342u), SF(1.2f));
        g.FillEllipse(&dish_br, dcx - dish_r, dcy - dish_r, dish_r * 2.0f, dish_r * 2.0f);
        g.DrawEllipse(&dish_pen, dcx - dish_r, dcy - dish_r, dish_r * 2.0f, dish_r * 2.0f);

        Gdiplus::RectF center_rc = PR(185.0f, 182.0f, 20.0f, 20.0f);
        Gdiplus::SolidBrush cbr(CArgb(0xFF222733u));
        g.FillRectangle(&cbr, center_rc);

        auto DrawDpadArm = [&](int idx, float ax_v, float ay_v, float aw_v, float ah_v, const WCHAR *sym) {
            Gdiplus::RectF arm_rc = PR(ax_v, ay_v, aw_v, ah_v);
            float arad = 4.0f * s;
            bool active = (ext_mask & g_btn_defs[idx].xb_mask) != 0;
            if (active) DrawGlowRect(g, arm_rc, arad, COL_ACCENT, 0.9f);
            FillRoundRect(g, arm_rc, arad, active ? CArgb(COL_ACCENT) : CArgb(0xFF262C3Au));
            StrokeRoundRect(g, arm_rc, arad, active ? CArgb(0xFF86EFACu) : CArgb(0xFF394154u), SF(1.0f));
            DrawLabel(g, sym, f_small, arm_rc, active ? CArgb(0xFF07160Cu) : CArgb(COL_SUBTEXT),
                Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
            if (allow_hits) AddHitRect(HIT_PREVIEW_BTN, idx, arm_rc);
            StyleCtrlHighlight(idx, arm_rc, arad, false);
        };
        DrawDpadArm(12, 185.0f, 162.0f, 20.0f, 20.0f, L"▲");
        DrawDpadArm(13, 185.0f, 202.0f, 20.0f, 20.0f, L"▼");
        DrawDpadArm(14, 165.0f, 182.0f, 20.0f, 20.0f, L"◀");
        DrawDpadArm(15, 205.0f, 182.0f, 20.0f, 20.0f, L"▶");
    }

    // 6. Back / Start
    auto DrawCenterBtn = [&](int idx, float cx_n, float cy_n, bool is_start) {
        float bcx = PX(cx_n), bcy = PY(cy_n), br_r = 12.0f * s;
        bool active = (ext_mask & g_btn_defs[idx].xb_mask) != 0;
        if (active) DrawGlowCircle(g, bcx, bcy, br_r, COL_ACCENT, 0.95f);
        Gdiplus::SolidBrush c_br(active ? CArgb(COL_ACCENT) : CArgb(0xFF242936u));
        Gdiplus::Pen c_pen(active ? CArgb(0xFF86EFACu) : CArgb(0xFF3A4154u), SF(1.2f));
        g.FillEllipse(&c_br, bcx - br_r, bcy - br_r, br_r * 2.0f, br_r * 2.0f);
        g.DrawEllipse(&c_pen, bcx - br_r, bcy - br_r, br_r * 2.0f, br_r * 2.0f);

        Gdiplus::Pen ipen(active ? CArgb(0xFF07160Cu) : CArgb(COL_TEXT), SF(1.3f));
        if (is_start) {
            float hw = 4.5f * s;
            for (int ln = -1; ln <= 1; ln++) {
                float ly = bcy + static_cast<float>(ln) * 3.2f * s;
                g.DrawLine(&ipen, bcx - hw, ly, bcx + hw, ly);
            }
        } else {
            float sq = 5.2f * s;
            g.DrawRectangle(&ipen, bcx - sq * 0.85f, bcy - sq * 0.85f, sq, sq);
            g.DrawRectangle(&ipen, bcx - sq * 0.15f, bcy - sq * 0.15f, sq, sq);
        }

        if (allow_hits) AddHitCircle(HIT_PREVIEW_BTN, idx, bcx, bcy, br_r);
        Gdiplus::RectF cbrc(bcx - br_r, bcy - br_r, br_r * 2.0f, br_r * 2.0f);
        StyleCtrlHighlight(idx, cbrc, br_r, true);
    };
    DrawCenterBtn(BTN_IDX_BACK, 222.0f, 128.0f, false);
    DrawCenterBtn(BTN_IDX_START, 278.0f, 128.0f, true);

    // 7. ABXY düğmeleri
    struct AbxyPos { int idx; float x; float y; };
    const AbxyPos abxy[4] = {
        { 3, 362.0f, 93.0f  },
        { 1, 393.0f, 124.0f },
        { 0, 362.0f, 155.0f },
        { 2, 331.0f, 124.0f }
    };
    for (int k = 0; k < 4; k++) {
        int idx = abxy[k].idx;
        float acx = PX(abxy[k].x), acy = PY(abxy[k].y), ar = 16.5f * s;
        bool active = (ext_mask & g_btn_defs[idx].xb_mask) != 0;
        if (active) DrawGlowCircle(g, acx, acy, ar, COL_ACCENT, 1.0f);

        Gdiplus::SolidBrush abr(active ? CArgb(COL_ACCENT) : CArgb(0xFF232834u));
        Gdiplus::Pen apen(active ? CArgb(0xFF86EFACu) : CAlpha(g_btn_defs[idx].badge_col, 150), SF(1.4f));
        g.FillEllipse(&abr, acx - ar, acy - ar, ar * 2.0f, ar * 2.0f);
        g.DrawEllipse(&apen, acx - ar, acy - ar, ar * 2.0f, ar * 2.0f);

        Gdiplus::RectF atrc(acx - ar, acy - ar, ar * 2.0f, ar * 2.0f);
        Gdiplus::Color lcol = active ? CArgb(0xFF07160Cu) : CArgb(g_btn_defs[idx].badge_col);
        DrawLabel(g, g_btn_defs[idx].badge, f_abxy, atrc, lcol,
            Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

        if (allow_hits) AddHitCircle(HIT_PREVIEW_BTN, idx, acx, acy, ar);
        StyleCtrlHighlight(idx, atrc, ar, true);
    }

    if (allow_hits && has_hover_ctrl && g_capture_btn < 0) {
        const WCHAR *tip = L"Tıkla, sonra koldaki tuşa bas";
        float tw = MeasureTextWidth(g, tip, f_hint) + SF(18.0f);
        float th = SF(24.0f);
        float tx = ClampF(hover_ctrl_rc.X + (hover_ctrl_rc.Width - tw) * 0.5f, area.X + SF(6.0f), area.GetRight() - tw - SF(6.0f));
        float ty = hover_ctrl_rc.GetBottom() + SF(7.0f);
        if (ty + th > area.GetBottom() - SF(2.0f)) {
            ty = hover_ctrl_rc.Y - th - SF(7.0f);
        }
        Gdiplus::RectF tip_rc(tx, ty, tw, th);
        FillRoundRect(g, tip_rc, SF(6.0f), CAlpha(0xFF111318u, 235));
        StrokeRoundRect(g, tip_rc, SF(6.0f), CArgb(0xFF384052u), SF(1.0f));
        DrawLabel(g, tip, f_hint, tip_rc, CArgb(COL_TEXT),
            Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
    }
}

// Ana çizim yordamı
// ==================== UYGULAMA SEKMESİ: sürücü kur/kaldır, kısayollar ====================
static void RefreshKurulum()
{
    Kurulum_DurumOku(&g_kurulum);
}

static void DrawTextBlock(Gdiplus::Graphics &g, const WCHAR *txt, const Gdiplus::Font &font,
                          const Gdiplus::RectF &rc, Gdiplus::Color col)
{
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(Gdiplus::StringAlignmentNear);
    fmt.SetLineAlignment(Gdiplus::StringAlignmentNear);
    fmt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    Gdiplus::SolidBrush br(col);
    g.DrawString(txt, -1, &font, rc, &fmt, &br);
}

static void DrawAppTab(Gdiplus::Graphics &g, const Gdiplus::RectF &content_rc,
                       const Gdiplus::Font &f_sec_b, const Gdiplus::Font &f_body,
                       const Gdiplus::Font &f_small, const Gdiplus::Font &f_small_b, float pulse)
{
    const KurulumDurum &k = g_kurulum;
    const bool kurulu = k.aygit_sayisi > 0;
    const bool sorunlu = kurulu && k.sorun_kodu != 0;
    const bool tamam = kurulu && !sorunlu;
    const float gap = SF(10.0f);
    const bool ek_kol = tamam && k.aygit_sayisi < 2;  // Oyuncu 2 icin ikinci sanal kol yok
    const float drv_h = tamam ? (ek_kol ? SF(140.0f) : SF(96.0f)) : SF(156.0f);
    const float sc_h = k.yuklu_konumda ? SF(122.0f) : SF(188.0f);
    const float info_h = SF(100.0f);
    const float total = drv_h + sc_h + info_h + gap * 2.0f;
    g_max_scroll_app = (max)(0.0f, total - content_rc.Height);
    g_scroll_app = ClampF(g_scroll_app, 0.0f, g_max_scroll_app);
    const float w = content_rc.Width - (g_max_scroll_app > 0.5f ? SF(8.0f) : 0.0f);
    float y = content_rc.Y - g_scroll_app;
    WCHAR buf[512];

    // --- Sürücü kartı ---
    {
        Gdiplus::RectF c(content_rc.X, y, w, drv_h);
        DWORD vurgu = !kurulu ? COL_WARN : (sorunlu ? COL_ERR : COL_ACCENT);
        DrawCard(g, c, SF(10.0f), COL_SUBCARD, tamam ? COL_BORDER : vurgu);
        float dot_r = SF(5.0f);
        Gdiplus::SolidBrush dbr(CArgb(vurgu));
        g.FillEllipse(&dbr, c.X + SF(16.0f) - dot_r, c.Y + SF(24.0f) - dot_r, dot_r * 2.0f, dot_r * 2.0f);
        const WCHAR *baslik = g_kurulum_mesgul ? L"İşlem sürüyor…"
            : (!kurulu ? L"Sürücü kurulu değil" : (sorunlu ? L"Sürücü sorunlu" : L"Sürücü kurulu"));
        DrawLabel(g, baslik, f_sec_b, Gdiplus::RectF(c.X + SF(30.0f), c.Y + SF(12.0f), c.Width - SF(200.0f), SF(24.0f)),
            CArgb(COL_TEXT));
        if (!kurulu) {
            wcscpy_s(buf, k.paket_var
                ? L"Sanal Xbox kolunun oyunlarda görünmesi için sürücü bir kez kurulur. Yönetici izni ister; kurmadan önce neyin değişeceği gösterilir."
                : L"Sürücü paketi bulunamadı: joypad.dll, joypad.inf ve joypad.cat, Joypad.exe ile aynı klasörde olmalı.");
        } else if (sorunlu) {
            _snwprintf_s(buf, 512, _TRUNCATE,
                L"Sanal kol aygıtı hata veriyor (Windows kodu %d). Kaldırıp yeniden kurmayı dene.", k.sorun_kodu);
        } else if (ek_kol) {
            wcscpy_s(buf, L"1 sanal kol hazır. Oyuncu 2 için ikinci sanal kolu ekle (yönetici izni ister).");
        } else {
            _snwprintf_s(buf, 512, _TRUNCATE,
                L"%d sanal kol hazır. Kaldırınca aygıt, sürücü paketi ve Joypad sertifikası silinir; ayarların kalır.",
                k.aygit_sayisi);
        }
        float txt_w = c.Width - SF(32.0f) - (tamam ? SF(150.0f) : 0.0f);
        DrawTextBlock(g, buf, f_small, Gdiplus::RectF(c.X + SF(16.0f), c.Y + SF(42.0f), txt_w, SF(48.0f)), CArgb(COL_SUBTEXT));
        if (!g_kurulum_mesgul) {
            if (!tamam) {
                Gdiplus::RectF kb(c.X + SF(16.0f), c.GetBottom() - SF(52.0f), SF(176.0f), SF(38.0f));
                DrawUiButton(g, kb, kurulu ? L"Yeniden kur" : L"Sürücüyü kur", f_sec_b, BTN_PRIMARY_GREEN,
                    HitKey{ HIT_APP_DRIVER, 0 }, pulse);
                AddHitClipped(HIT_APP_DRIVER, 0, kb, content_rc);
                if (kurulu) {
                    Gdiplus::RectF rb(kb.GetRight() + SF(10.0f), kb.Y, SF(150.0f), kb.Height);
                    DrawUiButton(g, rb, L"Sürücüyü kaldır", f_small_b, BTN_GHOST_DANGER, HitKey{ HIT_APP_REMOVE, 0 }, pulse);
                    AddHitClipped(HIT_APP_REMOVE, 0, rb, content_rc);
                }
            } else {
                Gdiplus::RectF rb(c.GetRight() - SF(150.0f), c.Y + SF(14.0f), SF(136.0f), SF(30.0f));
                DrawUiButton(g, rb, L"Sürücüyü kaldır", f_small_b, BTN_GHOST_DANGER, HitKey{ HIT_APP_REMOVE, 0 }, pulse);
                AddHitClipped(HIT_APP_REMOVE, 0, rb, content_rc);
                if (ek_kol) {
                    Gdiplus::RectF eb(c.X + SF(16.0f), c.GetBottom() - SF(46.0f), SF(214.0f), SF(32.0f));
                    DrawUiButton(g, eb, L"İkinci sanal kolu ekle", f_small_b, BTN_PRIMARY_GREEN, HitKey{ HIT_APP_ADD_PAD, 0 }, pulse);
                    AddHitClipped(HIT_APP_ADD_PAD, 0, eb, content_rc);
                }
            }
        }
        y += drv_h + gap;
    }

    // --- Kısayollar kartı ---
    {
        Gdiplus::RectF c(content_rc.X, y, w, sc_h);
        DrawCard(g, c, SF(10.0f), COL_SUBCARD, COL_BORDER);
        DrawLabel(g, L"Kısayollar", f_sec_b, Gdiplus::RectF(c.X + SF(16.0f), c.Y + SF(10.0f), c.Width - SF(32.0f), SF(24.0f)),
            CArgb(COL_TEXT));
        const WCHAR *adlar[2] = { L"Masaüstü kısayolu", L"Başlat menüsü girdisi" };
        for (int i = 0; i < 2; i++) {
            Gdiplus::RectF row(c.X + SF(16.0f), c.Y + SF(40.0f) + i * SF(32.0f), c.Width - SF(32.0f), SF(28.0f));
            float tw = SF(40.0f), th = SF(21.0f);
            Gdiplus::RectF tog(row.GetRight() - tw, row.Y + (row.Height - th) * 0.5f, tw, th);
            DrawLabel(g, adlar[i], f_body, Gdiplus::RectF(row.X, row.Y, row.Width - tw - SF(8.0f), row.Height), CArgb(COL_TEXT));
            DrawToggle(g, tog, k.kisayol[i] ? 1.0f : 0.0f, HitKey{ HIT_APP_SHORTCUT, i });
            AddHitClipped(HIT_APP_SHORTCUT, i, row, content_rc);
        }
        Gdiplus::RectF alt(c.X + SF(16.0f), c.Y + SF(106.0f), c.Width - SF(32.0f), SF(18.0f));
        if (k.yuklu_konumda) {
            DrawLabel(g, L"Joypad bu bilgisayara yüklü. Windows açılınca kendiliğinden başlamaz.", f_small, alt, CArgb(COL_SUBTEXT));
        } else {
            DrawTextBlock(g, L"Joypad şu an bu klasörden çalışıyor. Kalıcı bir yere yükleyip iki kısayolu oraya kurmak için:",
                f_small, Gdiplus::RectF(alt.X, alt.Y, alt.Width, SF(36.0f)), CArgb(COL_SUBTEXT));
            Gdiplus::RectF ib(c.X + SF(16.0f), c.GetBottom() - SF(44.0f), SF(220.0f), SF(32.0f));
            DrawUiButton(g, ib, L"Programlar klasörüne yükle", f_small_b, BTN_SECONDARY, HitKey{ HIT_APP_INSTALL_APP, 0 }, pulse);
            AddHitClipped(HIT_APP_INSTALL_APP, 0, ib, content_rc);
        }
        y += sc_h + gap;
    }

    // --- Bilgi kartı ---
    {
        Gdiplus::RectF c(content_rc.X, y, w, info_h);
        DrawCard(g, c, SF(10.0f), COL_SUBCARD, COL_BORDER);
        DrawLabel(g, L"Ayarlar ve profiller", f_sec_b, Gdiplus::RectF(c.X + SF(16.0f), c.Y + SF(10.0f), c.Width - SF(150.0f), SF(24.0f)),
            CArgb(COL_TEXT));
        Gdiplus::RectF ob(c.GetRight() - SF(120.0f), c.Y + SF(10.0f), SF(106.0f), SF(28.0f));
        DrawUiButton(g, ob, L"Klasörü aç", f_small_b, BTN_SECONDARY, HitKey{ HIT_APP_OPEN_DATA, 0 }, pulse);
        AddHitClipped(HIT_APP_OPEN_DATA, 0, ob, content_rc);
        DrawLabel(g, g_data_dir, f_small, Gdiplus::RectF(c.X + SF(16.0f), c.Y + SF(44.0f), c.Width - SF(32.0f), SF(20.0f)),
            CArgb(COL_SUBTEXT));
        _snwprintf_s(buf, 512, _TRUNCATE, L"Uygulama: %s", g_exe_dir);
        DrawLabel(g, buf, f_small, Gdiplus::RectF(c.X + SF(16.0f), c.Y + SF(68.0f), c.Width - SF(32.0f), SF(20.0f)),
            CArgb(COL_SUBTEXT));
    }
}

static void StopAllPads()
{
    for (int p = 0; p < PLAYER_COUNT; p++) StopPlayerPad(p, nullptr, 0, nullptr);
}

static bool SetupConfirm(HWND hwnd, const WCHAR *baslik, const WCHAR *icerik, const WCHAR *dugme)
{
    TASKDIALOG_BUTTON btn{ 100, dugme };
    TASKDIALOGCONFIG tc{};
    tc.cbSize = sizeof(tc);
    tc.hwndParent = hwnd;
    tc.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION;
    tc.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    tc.pszWindowTitle = L"Joypad";
    tc.pszMainIcon = TD_SHIELD_ICON;
    tc.pszMainInstruction = baslik;
    tc.pszContent = icerik;
    tc.cButtons = 1;
    tc.pButtons = &btn;
    tc.nDefaultButton = IDCANCEL;
    int sec = 0;
    return SUCCEEDED(TaskDialogIndirect(&tc, &sec, nullptr, nullptr)) && sec == 100;
}

static void ShowSetupResult(HWND hwnd, bool kur, DWORD err, DWORD code)
{
    if (err == ERROR_CANCELLED) {
        ShowToast(L"Yönetici izni verilmedi; hiçbir şey değişmedi", TOAST_WARN, 4500);
        return;
    }
    if (err != ERROR_SUCCESS) {
        WCHAR m[160];
        _snwprintf_s(m, 160, _TRUNCATE, L"Yönetici işlemi başlatılamadı (hata %lu)", err);
        ShowToast(m, TOAST_ERR, 5000);
        return;
    }
    static WCHAR log[8192];
    Kurulum_GunlukOku(log, 8192);
    const bool ok = (code == 0 || code == 3010);
    TASKDIALOGCONFIG tc{};
    tc.cbSize = sizeof(tc);
    tc.hwndParent = hwnd;
    tc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    tc.dwCommonButtons = TDCBF_OK_BUTTON;
    tc.pszWindowTitle = L"Joypad";
    tc.pszMainIcon = ok ? TD_INFORMATION_ICON : TD_ERROR_ICON;
    tc.pszMainInstruction = kur ? (ok ? L"Sürücü kuruldu" : L"Sürücü kurulamadı")
                                : (ok ? L"Sürücü kaldırıldı" : L"Sürücü kaldırılamadı");
    tc.pszContent = code == 3010 ? L"İşlemin bitmesi için Windows'u yeniden başlat."
        : (!ok ? L"Ayrıntılar aşağıda. Kurulumda yarım kalan adımlar geri alındı."
               : (kur ? L"Üstteki “Sanal kolu başlat” düğmesiyle kolu açabilirsin." : L"Ayarların ve profillerin duruyor."));
    tc.pszExpandedInformation = log[0] ? log : nullptr;
    tc.pszExpandedControlText = L"Ayrıntıları gizle";
    tc.pszCollapsedControlText = L"Ayrıntılar";
    if (!ok) tc.dwFlags |= TDF_EXPANDED_BY_DEFAULT;
    TaskDialogIndirect(&tc, nullptr, nullptr, nullptr);
}

static void RunSetup(HWND hwnd, bool kur)
{
    g_kurulum_mesgul = true;
    InvalidateRect(hwnd, nullptr, FALSE);
    UpdateWindow(hwnd);
    DWORD code = 1;
    DWORD err = Kurulum_YoneticiCalistir(hwnd, kur ? L"--kur" : L"--kaldir", &code);
    g_kurulum_mesgul = false;
    RefreshKurulum();
    InvalidateRect(hwnd, nullptr, FALSE);
    ShowSetupResult(hwnd, kur, err, code);
}

static void AppInstallDriver(HWND hwnd)
{
    if (g_kurulum_mesgul) return;
    RefreshKurulum();
    if (!g_kurulum.paket_var) {
        ShowToast(L"Sürücü paketi yok: joypad.dll, joypad.inf, joypad.cat Joypad.exe'nin yanında olmalı", TOAST_ERR, 6000);
        return;
    }
    if (!SetupConfirm(hwnd, L"Joypad sürücüsü kurulsun mu?",
            L"Bu bilgisayarda şunlar değişecek:\n\n"
            L"• Yalnız bu bilgisayara özel bir imza sertifikası üretilir. Sürücü kataloğu onunla imzalanır ve sertifikanın "
            L"özel anahtarı hemen silinir; onunla başka hiçbir şey imzalanamaz.\n"
            L"• Sertifikanın açık kısmı Yerel Bilgisayar'ın “Güvenilen Kök Sertifika Yetkilileri” ve “Güvenilen Yayımcılar” "
            L"listelerine eklenir.\n"
            L"• Joypad sürücüsü Windows sürücü deposuna eklenir ve bir sanal Xbox 360 kolu aygıtı oluşturulur.\n\n"
            L"Hepsi bu sekmedeki “Sürücüyü kaldır” ile geri alınır.",
            L"Kur\nYönetici izni istenecek")) {
        return;
    }
    if (g_kurulum.aygit_sayisi > 0) StopAllPads();
    RunSetup(hwnd, true);
}

static void AppRemoveDriver(HWND hwnd)
{
    if (g_kurulum_mesgul) return;
    if (!SetupConfirm(hwnd, L"Joypad sürücüsü kaldırılsın mı?",
            L"Şunlar silinecek:\n\n"
            L"• Sanal Xbox kolu aygıtı (oyunlar kolu artık görmez)\n"
            L"• Joypad sürücü paketi (Windows sürücü deposundan)\n"
            L"• Joypad imza sertifikası (Güvenilen Kök ve Güvenilen Yayımcılar listelerinden)\n\n"
            L"Ayarların ve profillerin silinmez. İstediğin zaman yeniden kurabilirsin.",
            L"Kaldır\nYönetici izni istenecek")) {
        return;
    }
    StopAllPads();
    RunSetup(hwnd, false);
}

static void AppAddPad(HWND hwnd)
{
    if (g_kurulum_mesgul) return;
    if (!SetupConfirm(hwnd, L"İkinci sanal kol eklensin mi?",
            L"Oyuncu 2 için ikinci bir sanal Xbox 360 kolu aygıtı oluşturulur. Kurulu Joypad sürücüsü kullanılır; "
            L"yeni sertifika üretilmez.\n\n“Sürücüyü kaldır” iki kolu da kaldırır.",
            L"Ekle\nYönetici izni istenecek")) {
        return;
    }
    g_kurulum_mesgul = true;
    InvalidateRect(hwnd, nullptr, FALSE);
    UpdateWindow(hwnd);
    DWORD code = 1;
    DWORD err = Kurulum_YoneticiCalistir(hwnd, L"--kol-ekle", &code);
    g_kurulum_mesgul = false;
    RefreshKurulum();
    InvalidateRect(hwnd, nullptr, FALSE);
    if (err == ERROR_CANCELLED) {
        ShowToast(L"Yönetici izni verilmedi; hiçbir şey değişmedi", TOAST_WARN, 4500);
    } else if (err != ERROR_SUCCESS || (code != 0 && code != 3010)) {
        static WCHAR log[4096];
        Kurulum_GunlukOku(log, 4096);
        TASKDIALOGCONFIG tc{};
        tc.cbSize = sizeof(tc);
        tc.hwndParent = hwnd;
        tc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_EXPANDED_BY_DEFAULT;
        tc.dwCommonButtons = TDCBF_OK_BUTTON;
        tc.pszWindowTitle = L"Joypad";
        tc.pszMainIcon = TD_ERROR_ICON;
        tc.pszMainInstruction = L"İkinci sanal kol eklenemedi";
        tc.pszExpandedInformation = log[0] ? log : nullptr;
        TaskDialogIndirect(&tc, nullptr, nullptr, nullptr);
    } else {
        ShowToast(code == 3010 ? L"İkinci sanal kol eklendi; Windows yeniden başlatılınca hazır"
                               : L"İkinci sanal kol eklendi — Oyuncu 2 sekmesinden başlatabilirsin", TOAST_OK, 5000);
    }
}

static void AppToggleShortcut(int i)
{
    if (i < 0 || i > 1) return;
    bool ac = !g_kurulum.kisayol[i];
    if (!Kurulum_KisayolAyarla(i, ac)) {
        ShowToast(L"Kısayol değiştirilemedi", TOAST_ERR, 4000);
    } else {
        ShowToast(ac ? L"Kısayol oluşturuldu" : L"Kısayol kaldırıldı", TOAST_OK, 2500);
    }
    RefreshKurulum();
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void AppInstallApp(HWND hwnd)
{
    WCHAR yeni[MAX_PATH], hata[256];
    if (!Kurulum_UygulamayiYukle(yeni, MAX_PATH, hata, 256)) {
        ShowToast(hata, TOAST_ERR, 6000);
        return;
    }
    // Yüklü kopyayı aç, bu pencereyi kapat (tek kopya kilidini önce bırak).
    StopAllPads();
    if (g_tek_kopya) {
        CloseHandle(g_tek_kopya);
        g_tek_kopya = nullptr;
    }
    ShellExecuteW(nullptr, L"open", yeni, nullptr, nullptr, SW_SHOWNORMAL);
    PostMessageW(hwnd, WM_CLOSE, 0, 0);
}

static void RenderFrame(HDC target_dc, int client_w, int client_h)
{
    if (!EnsureBackBuffer(target_dc, client_w, client_h)) return;

    const int pidx = g_sel_player;
    PlayerState &pl = g_players[pidx];

    CONFIG cfg{};
    BOOL pl_enabled = TRUE;
    BOOL joy_ok = FALSE;
    BOOL joy_disc = FALSE;
    bool joy_exp_none = false;
    int cur_joy_id = -1;
    int pref_joy_id = -1;
    WCHAR joy_pname[64] = L"";
    JOYINFOEX raw{};
    DWORD held_joy_btns = 0;
    DWORD ui_joy_btns = 0;
    JOYPAD_REPORT rep{};
    DWORD ext_mask = 0;
    DWORD ui_ext_mask = 0;
    BOOL ui_prec_on = FALSE;
    BOOL pad_active = FALSE;
    PadState pad_state = PAD_CLOSED;
    WCHAR pad_status[160] = L"";
    BOOL dig_warn = FALSE;
    int cal_step = 0;
    ULONGLONG cal_start = 0;
    DWORD cal_min[4] = {}, cal_max[4] = {}, cal_mid[4] = {};
    bool cal_ok[4] = {};
    bool auto_dz_on = false;
    double auto_dz_start_ms = 0.0;
    double avg_lat_ms = 0.0;
    int loop_hz = 0;
    BOOL dirty_sel = FALSE;
    int press_counts_10s[32] = {};
    std::vector<TrailPoint> trail_snap[2];
    float bnd_snap[2][BOUNDARY_BINS] = {};

    double now_ms = QpcNowMs();

    EnterCriticalSection(&pl.cs);
    cfg = pl.cfg;
    pl_enabled = pl.enabled;
    joy_ok = pl.joy_ok;
    joy_disc = pl.joy_disconnected;
    joy_exp_none = pl.joy_explicit_none;
    cur_joy_id = pl.joy_id;
    pref_joy_id = pl.preferred_joy_id;
    if (joy_ok) {
        wcsncpy_s(joy_pname, 64, pl.joy_caps.szPname, _TRUNCATE);
    }
    raw = pl.raw_joy;
    held_joy_btns = pl.held_joy_buttons;
    ui_joy_btns = pl.ui_joy_buttons;
    rep = pl.out_rep;
    ext_mask = pl.out_buttons_ext;
    ui_ext_mask = pl.ui_buttons_ext;
    ui_prec_on = pl.ui_precision_active;
    pad_active = pl.pad_active;
    pad_state = pl.pad_state;
    wcscpy_s(pad_status, 160, pl.pad_status);
    dig_warn = pl.digital_mode_warn;
    cal_step = pl.calib_step;
    cal_start = pl.calib_phase_start;
    for (int k = 0; k < 4; k++) {
        cal_min[k] = pl.calib_min[k];
        cal_max[k] = pl.calib_max[k];
        cal_mid[k] = pl.calib_center[k];
        cal_ok[k] = pl.calib_axis_ok[k];
    }
    auto_dz_on = pl.auto_dz_active;
    auto_dz_start_ms = pl.auto_dz_start_ms;
    avg_lat_ms = pl.avg_latency_ms;
    loop_hz = pl.actual_hz;
    dirty_sel = pl.dirty;
    for (int b = 0; b < 32; b++) {
        int c10 = 0;
        for (size_t ti = 0; ti < pl.press_times_ms[b].size(); ti++) {
            if (now_ms - pl.press_times_ms[b][ti] <= 10000.0) c10++;
        }
        press_counts_10s[b] = c10;
    }
    if (g_active_tab == 1) {
        trail_snap[0] = pl.trail[0];
        trail_snap[1] = pl.trail[1];
        memcpy(bnd_snap, pl.boundary_max, sizeof(bnd_snap));
    }
    LeaveCriticalSection(&pl.cs);

    BOOL p_pad_open[PLAYER_COUNT] = { FALSE, FALSE };
    for (int pi = 0; pi < PLAYER_COUNT; pi++) {
        EnterCriticalSection(&g_players[pi].cs);
        p_pad_open[pi] = (g_players[pi].pad_state == PAD_OPEN);
        LeaveCriticalSection(&g_players[pi].cs);
    }

    g_hits.clear();
    ULONGLONG now_tick = GetTickCount64();
    float pulse = 0.5f + 0.5f * sinf(static_cast<float>(now_tick % 100000ULL) * 0.0075f);

    Gdiplus::Graphics g(g_mem_dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

    g.Clear(CArgb(COL_BG));

    Gdiplus::FontFamily ff_var(L"Segoe UI Variable");
    Gdiplus::FontFamily ff_var_txt(L"Segoe UI Variable Text");
    Gdiplus::FontFamily ff_std(L"Segoe UI");
    const Gdiplus::FontFamily *ff = ff_var.IsAvailable() ? &ff_var :
                                    (ff_var_txt.IsAvailable() ? &ff_var_txt : &ff_std);

    float px_title = 14.5f * static_cast<float>(g_dpi) / 72.0f;
    float px_body  = 11.0f * static_cast<float>(g_dpi) / 72.0f;
    float px_sub   = 9.5f  * static_cast<float>(g_dpi) / 72.0f;
    float px_abxy  = 11.5f * static_cast<float>(g_dpi) / 72.0f;

    Gdiplus::Font f_title(ff, px_title, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_sec_b(ff, px_body, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_body(ff, px_body, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font f_small(ff, px_sub, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font f_small_b(ff, px_sub, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font f_abxy(ff, px_abxy, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

    float outer_pad = SF(16.0f);
    float col_gap = SF(14.0f);
    float cw = static_cast<float>(client_w);
    float ch = static_cast<float>(client_h);

    float top_h = SF(60.0f);
    float bot_h = SF(48.0f);
    float mid_y = outer_pad + top_h + SF(10.0f);
    float mid_h = (max)(SF(200.0f), ch - mid_y - bot_h - outer_pad - SF(10.0f));
    float bot_y = mid_y + mid_h + SF(10.0f);

    float avail_w = cw - outer_pad * 2.0f;
    float left_w = floorf((avail_w - col_gap) * 0.55f);
    float right_w = avail_w - col_gap - left_w;

    // ==================== 1. ÜST ŞERİT ====================
    {
        // Sol: Başlık + Oyuncu 1 / Oyuncu 2 sekme seçici
        Gdiplus::RectF title_rc(outer_pad, outer_pad - SF(2.0f), SF(190.0f), SF(28.0f));
        DrawLabel(g, L"Joypad", f_title, title_rc, CArgb(COL_TEXT),
            Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter);

        float ptab_y = outer_pad + SF(30.0f);
        float ptab_h = SF(27.0f);
        float ptab_w = SF(182.0f);
        Gdiplus::RectF pgrp_rc(outer_pad, ptab_y, ptab_w, ptab_h);
        FillRoundRect(g, pgrp_rc, SF(7.0f), CArgb(0xFF191C24u));
        StrokeRoundRect(g, pgrp_rc, SF(7.0f), CArgb(COL_BORDER), SF(1.0f));

        const WCHAR *pl_names[PLAYER_COUNT] = { L"Oyuncu 1", L"Oyuncu 2" };
        float half_pw = (ptab_w - SF(4.0f)) * 0.5f;
        for (int pi = 0; pi < PLAYER_COUNT; pi++) {
            Gdiplus::RectF prc(pgrp_rc.X + SF(2.0f) + static_cast<float>(pi) * half_pw,
                pgrp_rc.Y + SF(2.0f), half_pw, ptab_h - SF(4.0f));
            bool sel = (pidx == pi);
            bool hov = (g_hover == HitKey{ HIT_PLAYER_TAB, pi });
            if (sel) {
                FillRoundRect(g, prc, SF(5.5f), CArgb(0xFF282E3Cu));
                StrokeRoundRect(g, prc, SF(5.5f), CAlpha(COL_ACCENT, 150), SF(1.0f));
            } else if (hov) {
                FillRoundRect(g, prc, SF(5.5f), CArgb(0xFF212632u));
            }

            if (p_pad_open[pi]) {
                float pdr = SF(3.0f);
                Gdiplus::SolidBrush pdbr(CArgb(COL_ACCENT));
                g.FillEllipse(&pdbr, prc.X + SF(9.0f) - pdr, prc.Y + prc.Height * 0.5f - pdr, pdr * 2.0f, pdr * 2.0f);
            }
            Gdiplus::RectF ptxt(prc.X + (p_pad_open[pi] ? SF(12.0f) : 0.0f), prc.Y,
                prc.Width - (p_pad_open[pi] ? SF(12.0f) : 0.0f), prc.Height);
            DrawLabel(g, pl_names[pi], sel ? f_small_b : f_small, ptxt,
                sel ? CArgb(COL_TEXT) : (pi == 1 && !g_p2_enabled ? CAlpha(COL_SUBTEXT, 155) : CArgb(COL_SUBTEXT)),
                Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
            AddHitRect(HIT_PLAYER_TAB, pi, prc);
        }

        // Sağda birincil düğme: Sanal kolu başlat / durdur
        const WCHAR *toggle_lbl = pad_active ? L"Sanal kolu durdur" : L"Sanal kolu başlat";
        float btn_w = SF(158.0f);
        float btn_h = SF(38.0f);
        Gdiplus::RectF btn_rc(cw - outer_pad - btn_w, outer_pad + (top_h - btn_h) * 0.5f, btn_w, btn_h);
        HitKey hk_pad{ HIT_TOGGLE_PAD, 0 };
        DrawUiButton(g, btn_rc, toggle_lbl, f_sec_b,
            pad_active ? BTN_PRIMARY_STOP : BTN_PRIMARY_GREEN, hk_pad, pulse);
        AddHitRect(HIT_TOGGLE_PAD, 0, btn_rc);

        // Orta alan sınırları
        float mid_x = outer_pad + ptab_w + SF(14.0f);

        // Sağ durum hapı
        float pill_h = SF(32.0f);
        float st_txt_w = MeasureTextWidth(g, pad_status, f_small_b);
        float pill_w = ClampF(st_txt_w + SF(32.0f), SF(136.0f), SF(246.0f));
        Gdiplus::RectF pill_rc(btn_rc.X - SF(10.0f) - pill_w, outer_pad + (top_h - pill_h) * 0.5f, pill_w, pill_h);

        // Üst satır (orta): Joystick seçici hapı + Profil seçici hapı
        float mid_avail_w = (max)(SF(220.0f), pill_rc.X - SF(12.0f) - mid_x);
        float joy_w = ClampF(mid_avail_w * 0.47f, SF(110.0f), SF(230.0f));
        float prof_x = mid_x + joy_w + SF(8.0f);
        float prof_avail_w = (max)(SF(106.0f), pill_rc.X - SF(12.0f) - prof_x);

        WCHAR joy_lbl[128];
        if (joy_exp_none) {
            wcscpy_s(joy_lbl, 128, L"Kol: Yok  ▾");
        } else if (joy_ok && cur_joy_id >= 0) {
            _snwprintf_s(joy_lbl, 128, _TRUNCATE, L"Kol #%d: %s  ▾", cur_joy_id, joy_pname);
        } else if (pref_joy_id >= 0) {
            _snwprintf_s(joy_lbl, 128, _TRUNCATE, L"Kol #%d (yok)  ▾", pref_joy_id);
        } else {
            wcscpy_s(joy_lbl, 128, L"Kol: Otomatik (yok)  ▾");
        }

        float sel_h = SF(26.0f);
        Gdiplus::RectF joy_rc(mid_x, outer_pad + SF(1.0f), joy_w, sel_h);
        g_joy_pill_rect = joy_rc;
        bool joy_hov = (g_hover == HitKey{ HIT_JOY_MENU, 0 });
        FillRoundRect(g, joy_rc, sel_h * 0.5f, joy_hov ? CArgb(0xFF2B303Eu) : CArgb(0xFF222631u));
        StrokeRoundRect(g, joy_rc, sel_h * 0.5f, joy_hov ? CArgb(0xFF3E4658u) : CArgb(COL_BORDER), SF(1.0f));
        Gdiplus::RectF joy_txt_rc(joy_rc.X + SF(10.0f), joy_rc.Y, joy_rc.Width - SF(18.0f), joy_rc.Height);
        DrawLabel(g, joy_lbl, f_small_b, joy_txt_rc, CArgb(COL_TEXT),
            Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
        AddHitRect(HIT_JOY_MENU, 0, joy_rc);

        int sel_prof_i = ClampInt(pl.profile_idx, 0, (max)(0, static_cast<int>(g_profiles.size()) - 1));
        const WCHAR *prof_name = (!g_profiles.empty()) ? g_profiles[static_cast<size_t>(sel_prof_i)].name : L"Genel";
        WCHAR prof_lbl[192];
        if (cfg.game_exe[0]) {
            _snwprintf_s(prof_lbl, 192, _TRUNCATE, L"Profil: %s (%s)  ▾", prof_name, cfg.game_exe);
        } else {
            _snwprintf_s(prof_lbl, 192, _TRUNCATE, L"Profil: %s  ▾", prof_name);
        }
        float prof_w = ClampF(MeasureTextWidth(g, prof_lbl, f_small_b) + SF(24.0f), SF(106.0f), (min)(SF(260.0f), prof_avail_w));
        Gdiplus::RectF prof_rc(prof_x, outer_pad + SF(1.0f), prof_w, sel_h);
        g_profile_pill_rect = prof_rc;

        bool prof_hov = (g_hover == HitKey{ HIT_PROFILE_MENU, 0 });
        FillRoundRect(g, prof_rc, sel_h * 0.5f, prof_hov ? CArgb(0xFF2B303Eu) : CArgb(0xFF222631u));
        StrokeRoundRect(g, prof_rc, sel_h * 0.5f, prof_hov ? CArgb(0xFF3E4658u) : CArgb(COL_BORDER), SF(1.0f));
        Gdiplus::RectF prof_txt_rc(prof_rc.X + SF(10.0f), prof_rc.Y, prof_rc.Width - SF(18.0f), prof_rc.Height);
        DrawLabel(g, prof_lbl, f_small_b, prof_txt_rc, CArgb(COL_TEXT),
            Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
        AddHitRect(HIT_PROFILE_MENU, 0, prof_rc);

        // Alt satır (orta): Oyuncu 2 etkinleştir anahtarı + Otomatik oyun profili anahtarı
        float arow_y = outer_pad + SF(32.0f);
        float arow_h = SF(23.0f);
        float atog_w = SF(32.0f), atog_h = SF(17.0f);
        float cur_ax = mid_x;

        if (pidx == 1) {
            Gdiplus::RectF p2tog_rc(cur_ax, arow_y + (arow_h - atog_h) * 0.5f, atog_w, atog_h);
            DrawToggle(g, p2tog_rc, g_anim_p2_enable, HitKey{ HIT_P2_ENABLE_TOGGLE, 0 });
            const WCHAR *p2_txt = L"Oyuncu 2'yi etkinleştir";
            float p2_tw = MeasureTextWidth(g, p2_txt, f_small_b) + SF(6.0f);
            Gdiplus::RectF p2lbl_rc(p2tog_rc.GetRight() + SF(6.0f), arow_y, p2_tw, arow_h);
            DrawLabel(g, p2_txt, f_small_b, p2lbl_rc, g_p2_enabled ? CArgb(COL_ACCENT) : CArgb(COL_TEXT));
            Gdiplus::RectF p2hit_rc(cur_ax, arow_y, p2lbl_rc.GetRight() - cur_ax, arow_h);
            AddHitRect(HIT_P2_ENABLE_TOGGLE, 0, p2hit_rc);
            cur_ax = p2hit_rc.GetRight() + SF(12.0f);
        }

        if (cur_ax + SF(90.0f) < pill_rc.X - SF(6.0f)) {
            Gdiplus::RectF atog_rc(cur_ax, arow_y + (arow_h - atog_h) * 0.5f, atog_w, atog_h);
            DrawToggle(g, atog_rc, g_anim_auto_prof, HitKey{ HIT_AUTO_PROFILE_TOGGLE, 0 });
            const WCHAR *auto_txt = (pidx == 1) ? L"Oto profil" : L"Oyun açılınca profili değiştir";
            float auto_tw = MeasureTextWidth(g, auto_txt, f_small);
            float auto_avail = (max)(SF(50.0f), pill_rc.X - SF(8.0f) - (atog_rc.GetRight() + SF(6.0f)));
            Gdiplus::RectF albl_rc(atog_rc.GetRight() + SF(6.0f), arow_y, (min)(auto_tw + SF(6.0f), auto_avail), arow_h);
            DrawLabel(g, auto_txt, f_small, albl_rc, CArgb(COL_SUBTEXT));
            Gdiplus::RectF ahit_rc(cur_ax, arow_y, albl_rc.GetRight() - cur_ax, arow_h);
            AddHitRect(HIT_AUTO_PROFILE_TOGGLE, 0, ahit_rc);
        }

        // Sağ durum hapı çizimi
        DWORD pcol = COL_SUBTEXT;
        Gdiplus::Color pbg = CArgb(0xFF21252Eu);
        Gdiplus::Color pbrd = CArgb(COL_BORDER);
        if (pad_state == PAD_OPEN) {
            pcol = COL_ACCENT;
            pbg = CAlpha(COL_ACCENT, 30);
            pbrd = CAlpha(COL_ACCENT, 110);
        } else if (pad_state == PAD_ERROR) {
            pcol = COL_ERR;
            pbg = CAlpha(COL_ERR, 32);
            pbrd = CAlpha(COL_ERR, 120);
        }
        FillRoundRect(g, pill_rc, pill_h * 0.5f, pbg);
        StrokeRoundRect(g, pill_rc, pill_h * 0.5f, pbrd, SF(1.0f));

        float dot_r = SF(4.0f);
        float d_x = pill_rc.X + SF(13.0f);
        float d_y = pill_rc.Y + pill_rc.Height * 0.5f;
        Gdiplus::SolidBrush dbr(CArgb(pcol));
        g.FillEllipse(&dbr, d_x - dot_r, d_y - dot_r, dot_r * 2.0f, dot_r * 2.0f);

        Gdiplus::RectF ptxt_rc(d_x + SF(8.0f), pill_rc.Y, pill_rc.Width - SF(28.0f), pill_rc.Height);
        DrawLabel(g, pad_status, f_small_b, ptxt_rc,
            pad_state == PAD_CLOSED ? CArgb(COL_SUBTEXT) : CArgb(pcol),
            Gdiplus::StringAlignmentNear, Gdiplus::StringAlignmentCenter);
    }

    // ==================== 2. SOL KART — KOL ÖNİZLEMESİ ====================
    {
        Gdiplus::RectF lcard(outer_pad, mid_y, left_w, mid_h);
        float crad = SF(12.0f);
        DrawCard(g, lcard, crad, COL_CARD, COL_BORDER);

        WCHAR hdr_title[64];
        _snwprintf_s(hdr_title, 64, _TRUNCATE, L"Kol Önizlemesi · Oyuncu %d", pidx + 1);
        Gdiplus::RectF hdr_rc(lcard.X + SF(16.0f), lcard.Y + SF(12.0f), lcard.Width - SF(32.0f), SF(24.0f));
        DrawLabel(g, hdr_title, f_sec_b, hdr_rc, CArgb(COL_TEXT));

        if (auto_dz_on) {
            double rem_dz = (max)(0.0, (3000.0 - (now_ms - auto_dz_start_ms)) / 1000.0);
            WCHAR dz_hint[128];
            _snwprintf_s(dz_hint, 128, _TRUNCATE, L"Çubuklara dokunma… %.1f sn (Esc: iptal)", rem_dz);
            DrawLabel(g, dz_hint, f_small_b, hdr_rc, CArgb(0xFF93C5FDu),
                Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);
        } else if (g_capture_btn >= 0) {
            WCHAR cap_hint[128];
            const WCHAR *cname = (g_capture_btn == BTN_IDX_PRECISION)
                ? L"Hassas mod" : g_btn_defs[g_capture_btn].ui_name;
            _snwprintf_s(cap_hint, 128, _TRUNCATE, L"%s için koldaki tuşa bas… (Esc: iptal)", cname);
            DrawLabel(g, cap_hint, f_small_b, hdr_rc, CArgb(0xFF93C5FDu),
                Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);
        } else if (g_detect_axis >= 0) {
            WCHAR det_hint[128];
            _snwprintf_s(det_hint, 128, _TRUNCATE, L"%s: %s yönüne it… (Esc: iptal)",
                g_axis_defs[g_detect_axis].label, g_axis_defs[g_detect_axis].dir_hint);
            DrawLabel(g, det_hint, f_small_b, hdr_rc, CArgb(0xFF93C5FDu),
                Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);
        } else {
            DrawLabel(g, L"Atamak için önizlemedeki kontrole tıkla", f_small, hdr_rc, CArgb(COL_SUBTEXT),
                Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);
        }

        float warn_offset = 0.0f;

        // Joystick çıkarıldı kırmızı uyarı şeridi
        if (pl_enabled && !joy_ok && joy_disc) {
            float ban_h = SF(28.0f);
            Gdiplus::RectF ban_rc(lcard.X + SF(14.0f), lcard.Y + SF(38.0f) + warn_offset, lcard.Width - SF(28.0f), ban_h);
            FillRoundRect(g, ban_rc, SF(7.0f), CAlpha(COL_ERR, 42));
            StrokeRoundRect(g, ban_rc, SF(7.0f), CAlpha(COL_ERR, 185), SF(1.1f));

            float rdot = SF(4.0f);
            Gdiplus::SolidBrush rbr(CArgb(COL_ERR));
            g.FillEllipse(&rbr, ban_rc.X + SF(11.0f) - rdot, ban_rc.Y + ban_h * 0.5f - rdot, rdot * 2.0f, rdot * 2.0f);

            Gdiplus::RectF rtxt_rc(ban_rc.X + SF(21.0f), ban_rc.Y, ban_rc.Width - SF(28.0f), ban_h);
            DrawLabel(g, L"Joystick çıkarıldı — takınca kendiliğinden bağlanacak",
                f_small_b, rtxt_rc, CArgb(0xFFFCA5A5u));
            warn_offset += ban_h + SF(6.0f);
        } else if (pl_enabled && joy_ok && dig_warn) {
            float ban_h = SF(28.0f);
            Gdiplus::RectF ban_rc(lcard.X + SF(14.0f), lcard.Y + SF(38.0f) + warn_offset, lcard.Width - SF(28.0f), ban_h);
            FillRoundRect(g, ban_rc, SF(7.0f), CAlpha(COL_WARN, 38));
            StrokeRoundRect(g, ban_rc, SF(7.0f), CAlpha(COL_WARN, 175), SF(1.1f));

            float wdot_r = SF(4.0f);
            Gdiplus::SolidBrush wbr(CArgb(COL_WARN));
            g.FillEllipse(&wbr, ban_rc.X + SF(11.0f) - wdot_r, ban_rc.Y + ban_h * 0.5f - wdot_r,
                wdot_r * 2.0f, wdot_r * 2.0f);

            Gdiplus::RectF wtxt_rc(ban_rc.X + SF(21.0f), ban_rc.Y, ban_rc.Width - SF(28.0f), ban_h);
            DrawLabel(g, L"Kol dijital modda görünüyor — koldaki ANALOG düğmesine bas",
                f_small_b, wtxt_rc, CArgb(0xFFFCD34Du));
            warn_offset += ban_h + SF(6.0f);
        }

        float raw_bar_h = SF(36.0f);
        Gdiplus::RectF preview_rc(
            lcard.X + SF(14.0f),
            lcard.Y + SF(38.0f) + warn_offset,
            lcard.Width - SF(28.0f),
            lcard.Height - SF(42.0f) - warn_offset - raw_bar_h);

        bool allow_preview_hits = (cal_step == 0 && pl_enabled);
        DrawXboxController(g, preview_rc, rep, ui_ext_mask, (pad_state == PAD_OPEN),
            pulse, allow_preview_hits, f_small_b, f_abxy, f_small);

        // Hassas mod açıkken kartın köşesinde küçük "HASSAS" rozeti
        if (ui_prec_on && pl_enabled) {
            float hbw = SF(68.0f), hbh = SF(22.0f);
            Gdiplus::RectF hb_rc(lcard.GetRight() - SF(16.0f) - hbw,
                preview_rc.Y + SF(4.0f), hbw, hbh);
            DrawGlowRect(g, hb_rc, hbh * 0.5f, 0xFF38BDF8u, 0.75f);
            FillRoundRect(g, hb_rc, hbh * 0.5f, CAlpha(0xFF0284C7u, 85));
            StrokeRoundRect(g, hb_rc, hbh * 0.5f, CArgb(0xFF38BDF8u), SF(1.2f));
            DrawLabel(g, L"HASSAS", f_small_b, hb_rc, CArgb(0xFFE0F2FEu),
                Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
        }

        if (!pl_enabled && pidx == 1) {
            float box_w = SF(276.0f);
            float box_h = SF(94.0f);
            Gdiplus::RectF pbox(
                preview_rc.X + (preview_rc.Width - box_w) * 0.5f,
                preview_rc.Y + (preview_rc.Height - box_h) * 0.5f,
                box_w, box_h);
            FillRoundRect(g, pbox, SF(10.0f), CAlpha(0xFF14161Bu, 236));
            StrokeRoundRect(g, pbox, SF(10.0f), CArgb(0xFF363C4Cu), SF(1.2f));

            Gdiplus::RectF msg_rc(pbox.X + SF(10.0f), pbox.Y + SF(12.0f), pbox.Width - SF(20.0f), SF(24.0f));
            DrawLabel(g, L"Oyuncu 2 şu an kapalı", f_sec_b, msg_rc, CArgb(COL_TEXT),
                Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

            float ebw = SF(168.0f), ebh = SF(30.0f);
            Gdiplus::RectF ebtn(pbox.X + (pbox.Width - ebw) * 0.5f, pbox.Y + SF(48.0f), ebw, ebh);
            DrawUiButton(g, ebtn, L"Oyuncu 2'yi etkinleştir", f_small_b, BTN_PRIMARY_GREEN, HitKey{ HIT_P2_ENABLE_TOGGLE, 1 }, pulse);
            AddHitRect(HIT_P2_ENABLE_TOGGLE, 1, ebtn);
        } else if (!joy_ok && !joy_disc && cal_step == 0) {
            float box_w = SF(246.0f);
            float box_h = SF(88.0f);
            Gdiplus::RectF jbox(
                preview_rc.X + (preview_rc.Width - box_w) * 0.5f,
                preview_rc.Y + (preview_rc.Height - box_h) * 0.5f,
                box_w, box_h);
            FillRoundRect(g, jbox, SF(10.0f), CAlpha(0xFF14161Bu, 232));
            StrokeRoundRect(g, jbox, SF(10.0f), CArgb(0xFF363C4Cu), SF(1.2f));

            Gdiplus::RectF msg_rc(jbox.X + SF(10.0f), jbox.Y + SF(12.0f), jbox.Width - SF(20.0f), SF(24.0f));
            DrawLabel(g, joy_exp_none ? L"Joystick 'Yok' seçili" : L"Joystick bulunamadı",
                f_sec_b, msg_rc, CArgb(COL_TEXT),
                Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

            float rbw = SF(98.0f), rbh = SF(30.0f);
            Gdiplus::RectF rbtn(jbox.X + (jbox.Width - rbw) * 0.5f, jbox.Y + SF(46.0f), rbw, rbh);
            DrawUiButton(g, rbtn, joy_exp_none ? L"Kol seç…" : L"Yenile", f_small_b, BTN_SECONDARY,
                HitKey{ joy_exp_none ? HIT_JOY_MENU : HIT_REFRESH_JOY, 0 }, pulse);
            AddHitRect(joy_exp_none ? HIT_JOY_MENU : HIT_REFRESH_JOY, 0, rbtn);
        }

        // Alt ince ham veri satırı
        float line_y = lcard.GetBottom() - raw_bar_h;
        Gdiplus::Pen sep_pen(CArgb(COL_BORDER), SF(1.0f));
        g.DrawLine(&sep_pen, lcard.X + SF(14.0f), line_y, lcard.GetRight() - SF(14.0f), line_y);

        WCHAR raw_txt[256];
        if (!pl_enabled) {
            wcscpy_s(raw_txt, 256, L"Ham: Oyuncu 2 kapalı");
        } else if (!joy_ok) {
            wcscpy_s(raw_txt, 256, joy_disc ? L"Ham: joystick çıkarıldı (bekleniyor…)" : L"Ham: bağlı kol yok");
        } else {
            WCHAR btns_str[96] = L"";
            DWORD disp_btns = raw.dwButtons | held_joy_btns | ui_joy_btns;
            for (int i = 0; i < 32; i++) {
                if (disp_btns & (1u << i)) {
                    WCHAR tmp[12];
                    _snwprintf_s(tmp, 12, _TRUNCATE, L"%s%d", btns_str[0] ? L" " : L"", i + 1);
                    wcscat_s(btns_str, 96, tmp);
                }
            }
            if (!btns_str[0]) wcscpy_s(btns_str, 96, L"—");

            WCHAR pov_str[32];
            if (raw.dwPOV == JOY_POVCENTERED || raw.dwPOV > 35999) {
                wcscpy_s(pov_str, 32, L"merkez");
            } else {
                _snwprintf_s(pov_str, 32, _TRUNCATE, L"%lu°", raw.dwPOV / 100u);
            }
            _snwprintf_s(raw_txt, 256, _TRUNCATE,
                L"Ham: basılı %s · POV %s · x %lu y %lu z %lu r %lu",
                btns_str, pov_str, raw.dwXpos, raw.dwYpos, raw.dwZpos, raw.dwRpos);
        }

        float ref_w = (joy_ok && pl_enabled) ? SF(58.0f) : 0.0f;
        Gdiplus::RectF raw_rc(lcard.X + SF(16.0f), line_y, lcard.Width - SF(32.0f) - ref_w, raw_bar_h);
        DrawLabel(g, raw_txt, f_small, raw_rc, CArgb(COL_SUBTEXT));

        if (joy_ok && pl_enabled && cal_step == 0) {
            Gdiplus::RectF rbtn_sm(lcard.GetRight() - SF(14.0f) - SF(54.0f),
                line_y + (raw_bar_h - SF(22.0f)) * 0.5f, SF(54.0f), SF(22.0f));
            DrawUiButton(g, rbtn_sm, L"Yenile", f_small, BTN_SECONDARY, HitKey{ HIT_REFRESH_JOY, 1 }, pulse);
            AddHitRect(HIT_REFRESH_JOY, 1, rbtn_sm);
        }

        // Kalibrasyon sihirbazı yarı saydam katmanı
        if (cal_step > 0) {
            Gdiplus::RectF ov_rc(lcard.X + SF(1.0f), lcard.Y + SF(1.0f),
                lcard.Width - SF(2.0f), lcard.Height - SF(2.0f));
            FillRoundRect(g, ov_rc, crad, CAlpha(0xFF0E1117u, 228));

            float pw = (min)(ov_rc.Width - SF(32.0f), SF(436.0f));
            float ph = (cal_step == 3) ? SF(304.0f) : SF(236.0f);
            Gdiplus::RectF pnl(ov_rc.X + (ov_rc.Width - pw) * 0.5f,
                               ov_rc.Y + (ov_rc.Height - ph) * 0.5f, pw, ph);
            DrawCard(g, pnl, SF(11.0f), COL_SUBCARD, 0xFF384154u);

            if (cal_step == 1 || cal_step == 2) {
                DWORD total_ms = (cal_step == 1) ? 2000u : 6000u;
                ULONGLONG elapsed = (now_tick > cal_start) ? (now_tick - cal_start) : 0;
                float prog = ClampF(static_cast<float>(elapsed) / static_cast<float>(total_ms), 0.0f, 1.0f);
                float rem_sec = (elapsed < total_ms) ? static_cast<float>(total_ms - elapsed) / 1000.0f : 0.0f;

                Gdiplus::RectF step_rc(pnl.X + SF(18.0f), pnl.Y + SF(14.0f), pnl.Width - SF(36.0f), SF(20.0f));
                DrawLabel(g, (cal_step == 1) ? L"Kalibrasyon — Adım 1 / 3" : L"Kalibrasyon — Adım 2 / 3",
                    f_small_b, step_rc, CArgb(COL_ACCENT),
                    Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

                Gdiplus::RectF inst_rc(pnl.X + SF(18.0f), pnl.Y + SF(42.0f), pnl.Width - SF(36.0f), SF(54.0f));
                const WCHAR *inst_txt = (cal_step == 1)
                    ? L"Çubuklara dokunma"
                    : L"İki çubuğu da birkaç kez her yöne sonuna kadar çevir";
                DrawWrappedLabel(g, inst_txt, (cal_step == 1) ? f_title : f_sec_b, inst_rc, CArgb(COL_TEXT));

                WCHAR cnt_txt[64];
                _snwprintf_s(cnt_txt, 64, _TRUNCATE, L"Kalan süre: %.1f sn", rem_sec);
                Gdiplus::RectF cnt_rc(pnl.X + SF(18.0f), pnl.Y + SF(104.0f), pnl.Width - SF(36.0f), SF(22.0f));
                DrawLabel(g, cnt_txt, f_body, cnt_rc, CArgb(COL_SUBTEXT),
                    Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

                Gdiplus::RectF pbar(pnl.X + SF(26.0f), pnl.Y + SF(136.0f), pnl.Width - SF(52.0f), SF(10.0f));
                FillRoundRect(g, pbar, SF(5.0f), CArgb(0xFF252A36u));
                float pfw = pbar.Width * prog;
                if (pfw > 1.0f) {
                    FillRoundRect(g, Gdiplus::RectF(pbar.X, pbar.Y, pfw, pbar.Height), SF(5.0f), CArgb(COL_ACCENT));
                }
                StrokeRoundRect(g, pbar, SF(5.0f), CArgb(COL_BORDER), SF(1.0f));

                float cbw = SF(112.0f), cbh = SF(32.0f);
                Gdiplus::RectF cbtn(pnl.X + (pnl.Width - cbw) * 0.5f, pnl.GetBottom() - SF(18.0f) - cbh, cbw, cbh);
                DrawUiButton(g, cbtn, L"İptal (Esc)", f_small_b, BTN_SECONDARY, HitKey{ HIT_CALIB_CANCEL, 0 }, pulse);
                AddHitRect(HIT_CALIB_CANCEL, 0, cbtn);
            } else if (cal_step == 3) {
                Gdiplus::RectF step_rc(pnl.X + SF(18.0f), pnl.Y + SF(12.0f), pnl.Width - SF(36.0f), SF(22.0f));
                DrawLabel(g, L"Kalibrasyon Özeti", f_sec_b, step_rc, CArgb(COL_TEXT),
                    Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

                const WCHAR *ax_lbls[4] = { L"X ekseni", L"Y ekseni", L"Z ekseni", L"R ekseni" };
                bool any_warn = false;
                for (int k = 0; k < 4; k++) {
                    if (!cal_ok[k]) any_warn = true;
                    float ry = pnl.Y + SF(42.0f) + static_cast<float>(k) * SF(38.0f);
                    Gdiplus::RectF rrc(pnl.X + SF(16.0f), ry, pnl.Width - SF(32.0f), SF(33.0f));
                    FillRoundRect(g, rrc, SF(6.0f), CArgb(0xFF1F232Du));
                    StrokeRoundRect(g, rrc, SF(6.0f), cal_ok[k] ? CArgb(COL_BORDER) : CAlpha(COL_WARN, 130), SF(1.0f));

                    Gdiplus::RectF nl(rrc.X + SF(10.0f), rrc.Y, SF(66.0f), rrc.Height);
                    DrawLabel(g, ax_lbls[k], f_small_b, nl, CArgb(COL_TEXT));

                    WCHAR vline[128];
                    _snwprintf_s(vline, 128, _TRUNCATE, L"merkez %lu / alt %lu / üst %lu",
                        cal_mid[k], cal_min[k], cal_max[k]);
                    Gdiplus::RectF vl(nl.GetRight(), rrc.Y, rrc.Width - SF(168.0f), rrc.Height);
                    DrawLabel(g, vline, f_small, vl, CArgb(COL_SUBTEXT));

                    Gdiplus::RectF sl(rrc.GetRight() - SF(94.0f), rrc.Y, SF(84.0f), rrc.Height);
                    DrawLabel(g, cal_ok[k] ? L"Uygun" : L"⚠ <%20 aralık",
                        f_small_b, sl, cal_ok[k] ? CArgb(COL_ACCENT) : CArgb(COL_WARN),
                        Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);
                }

                if (any_warn) {
                    Gdiplus::RectF wrc(pnl.X + SF(16.0f), pnl.Y + SF(198.0f), pnl.Width - SF(32.0f), SF(36.0f));
                    DrawWrappedLabel(g, L"Uyarı: <%20 aralıklı eksenlerin kalibrasyonu uygulanmaz.",
                        f_small_b, wrc, CArgb(COL_WARN));
                }

                float b_w = SF(106.0f), b_h = SF(32.0f);
                float b_y = pnl.GetBottom() - SF(16.0f) - b_h;
                float start_x = pnl.X + (pnl.Width - (b_w * 2.0f + SF(12.0f))) * 0.5f;
                Gdiplus::RectF cancel_rc(start_x, b_y, b_w, b_h);
                Gdiplus::RectF apply_rc(start_x + b_w + SF(12.0f), b_y, b_w, b_h);

                DrawUiButton(g, cancel_rc, L"İptal", f_small_b, BTN_SECONDARY, HitKey{ HIT_CALIB_CANCEL, 0 }, pulse);
                AddHitRect(HIT_CALIB_CANCEL, 0, cancel_rc);
                DrawUiButton(g, apply_rc, L"Uygula", f_sec_b, BTN_PRIMARY_GREEN, HitKey{ HIT_CALIB_APPLY, 0 }, pulse);
                AddHitRect(HIT_CALIB_APPLY, 0, apply_rc);
            }
        }
    }

    // Kaydırıcı çizim yardımcısı (hem Tuşlar hem Çubuklar sekmesinde kullanılır)
    auto DrawSliderTrack = [&](int si, const Gdiplus::RectF &trk_rc, const Gdiplus::RectF &clip_rc) {
        g_slider_rect[si] = trk_rc;
        FillRoundRect(g, trk_rc, SF(3.0f), CArgb(0xFF282D3Au));
        const int sval = *SliderField(&cfg, si);
        const int lo = g_slider_defs[si].min_val;
        const int hi = g_slider_defs[si].max_val;
        const float st = (hi > lo)
            ? ClampF(static_cast<float>(sval - lo) / static_cast<float>(hi - lo), 0.0f, 1.0f)
            : 0.0f;
        const float fw = trk_rc.Width * st;
        if (fw > 1.0f) {
            FillRoundRect(g, Gdiplus::RectF(trk_rc.X, trk_rc.Y, fw, trk_rc.Height), SF(3.0f), CArgb(COL_ACCENT));
        }
        const bool shov = (g_hover == HitKey{ HIT_SLIDER_DZ, si }) || (g_dragging_dz && g_drag_slider == si);
        const float tr = shov ? SF(8.0f) : SF(6.5f);
        const float kx = trk_rc.X + fw;
        const float ky = trk_rc.Y + trk_rc.Height * 0.5f;
        if (shov) DrawGlowCircle(g, kx, ky, tr, COL_ACCENT, 0.8f);
        Gdiplus::SolidBrush tbr(CArgb(0xFFF8FAFCu));
        Gdiplus::Pen tpen(CArgb(COL_ACCENT), SF(2.0f));
        g.FillEllipse(&tbr, kx - tr, ky - tr, tr * 2.0f, tr * 2.0f);
        g.DrawEllipse(&tpen, kx - tr, ky - tr, tr * 2.0f, tr * 2.0f);
        Gdiplus::RectF hit_rc(trk_rc.X - SF(8.0f), trk_rc.Y - SF(9.0f), trk_rc.Width + SF(16.0f), SF(24.0f));
        AddHitClipped(HIT_SLIDER_DZ, si, hit_rc, clip_rc);
    };

    // ==================== 3. SAĞ KART — SEKME PANELİ ====================
    {
        Gdiplus::RectF rcard(outer_pad + left_w + col_gap, mid_y, right_w, mid_h);
        g_right_card_rect = rcard;
        DrawCard(g, rcard, SF(12.0f), COL_CARD, COL_BORDER);

        float tab_bar_h = SF(42.0f);
        const WCHAR *tab_names[3] = { L"Tuşlar", L"Çubuklar", L"Uygulama" };
        float tx = rcard.X + SF(16.0f);
        for (int t = 0; t < 3; t++) {
            float tw = MeasureTextWidth(g, tab_names[t], f_sec_b) + SF(26.0f);
            Gdiplus::RectF trc(tx, rcard.Y + SF(4.0f), tw, tab_bar_h - SF(4.0f));
            bool sel = (g_active_tab == t);
            bool hov = (g_hover == HitKey{ HIT_TAB, t });
            DrawLabel(g, tab_names[t], f_sec_b, trc,
                sel ? CArgb(COL_TEXT) : (hov ? CArgb(0xFFC8CDD8u) : CArgb(COL_SUBTEXT)),
                Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
            if (sel) {
                Gdiplus::RectF ul(trc.X + SF(8.0f), rcard.Y + tab_bar_h - SF(2.5f), trc.Width - SF(16.0f), SF(2.5f));
                FillRoundRect(g, ul, SF(1.5f), CArgb(COL_ACCENT));
            }
            AddHitRect(HIT_TAB, t, trc);
            tx += tw + SF(6.0f);
        }

        Gdiplus::Pen tab_sep(CArgb(COL_BORDER), SF(1.0f));
        g.DrawLine(&tab_sep, rcard.X + SF(1.0f), rcard.Y + tab_bar_h, rcard.GetRight() - SF(1.0f), rcard.Y + tab_bar_h);

        Gdiplus::RectF content_rc(
            rcard.X + SF(12.0f),
            rcard.Y + tab_bar_h + SF(8.0f),
            rcard.Width - SF(24.0f),
            rcard.Height - tab_bar_h - SF(16.0f));

        Gdiplus::Region prev_clip;
        g.GetClip(&prev_clip);
        g.SetClip(content_rc, Gdiplus::CombineModeIntersect);

        if (g_active_tab == 0) {
            // -------- TUŞLAR SEKMESİ (18 SATIR + HASSAS ORAN + KISA BASIŞ KORUMASI + BASIŞ SAYACI) --------
            float footer_h = SF(144.0f);
            Gdiplus::RectF list_rc(content_rc.X, content_rc.Y, content_rc.Width,
                (max)(SF(80.0f), content_rc.Height - footer_h));

            Gdiplus::Region tab0_clip;
            g.GetClip(&tab0_clip);
            g.SetClip(list_rc, Gdiplus::CombineModeIntersect);

            float row_h = SF(30.0f);
            float row_gap = SF(2.0f);
            float prec_slider_h = SF(44.0f);
            float total_h = UI_BTN_ROWS * row_h + UI_BTN_ROWS * row_gap + prec_slider_h;
            g_max_scroll_btns = (max)(0.0f, total_h - list_rc.Height);
            g_scroll_btns = ClampF(g_scroll_btns, 0.0f, g_max_scroll_btns);

            float usable_w = list_rc.Width - (g_max_scroll_btns > 0.5f ? SF(8.0f) : 0.0f);
            for (int i = 0; i < UI_BTN_ROWS; i++) {
                float ry = list_rc.Y + static_cast<float>(i) * (row_h + row_gap) - g_scroll_btns;
                Gdiplus::RectF row_rc(list_rc.X, ry, usable_w, row_h);
                if (row_rc.GetBottom() < list_rc.Y || row_rc.Y > list_rc.GetBottom()) continue;

                const bool is_prec_row = (i == BTN_IDX_PRECISION);
                const bool active = is_prec_row
                    ? (ui_prec_on != FALSE)
                    : ((ui_ext_mask & g_btn_defs[i].xb_mask) != 0);
                const bool capturing = (g_capture_btn == i);
                const DWORD bcol = is_prec_row ? 0xFF38BDF8u : g_btn_defs[i].badge_col;
                const WCHAR *btxt = is_prec_row ? L"◎" : g_btn_defs[i].badge;
                const WCHAR *uname = is_prec_row ? L"Hassas mod" : g_btn_defs[i].ui_name;
                const int mapped_jb = is_prec_row ? cfg.precision_btn : cfg.btn_map[i];

                if (capturing) {
                    FillRoundRect(g, row_rc, SF(6.0f), CAlpha(COL_BLUE, 26 + static_cast<int>(pulse * 26.0f)));
                } else if (active) {
                    FillRoundRect(g, row_rc, SF(6.0f), CAlpha(is_prec_row ? 0xFF38BDF8u : COL_ACCENT, 24));
                } else if (i % 2 == 1) {
                    FillRoundRect(g, row_rc, SF(6.0f), CAlpha(0xFFFFFFFFu, 5));
                }

                float dot_r = SF(3.5f);
                float dot_x = row_rc.X + SF(9.0f);
                float dot_y = row_rc.Y + row_h * 0.5f;
                DWORD glow_c = is_prec_row ? 0xFF38BDF8u : COL_ACCENT;
                if (active) DrawGlowCircle(g, dot_x, dot_y, dot_r, glow_c, 0.9f);
                Gdiplus::SolidBrush dbr(active ? CArgb(glow_c) : CArgb(0xFF2B303Du));
                g.FillEllipse(&dbr, dot_x - dot_r, dot_y - dot_r, dot_r * 2.0f, dot_r * 2.0f);

                float b_sz = SF(21.0f);
                Gdiplus::RectF badge_rc(row_rc.X + SF(19.0f), row_rc.Y + (row_h - b_sz) * 0.5f, SF(25.0f), b_sz);
                FillRoundRect(g, badge_rc, SF(5.0f), CAlpha(bcol, 34));
                StrokeRoundRect(g, badge_rc, SF(5.0f), CAlpha(bcol, 110), SF(1.0f));
                if (i == BTN_IDX_GUIDE) {
                    float bcx = badge_rc.X + badge_rc.Width * 0.5f;
                    float bcy = badge_rc.Y + badge_rc.Height * 0.5f;
                    float br_i = SF(6.5f);
                    Gdiplus::Pen gp(CArgb(bcol), SF(1.3f));
                    g.DrawEllipse(&gp, bcx - br_i, bcy - br_i, br_i * 2.0f, br_i * 2.0f);
                    float xr = br_i * 0.48f;
                    g.DrawLine(&gp, bcx - xr, bcy - xr, bcx + xr, bcy + xr);
                    g.DrawLine(&gp, bcx + xr, bcy - xr, bcx - xr, bcy + xr);
                } else {
                    DrawLabel(g, btxt, f_small_b, badge_rc, CArgb(bcol),
                        Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
                }

                float clr_w = SF(24.0f), btn_h = SF(23.0f);
                float ata_w = SF(46.0f);
                float pill_w = SF(86.0f);
                float cy_btn = row_rc.Y + (row_h - btn_h) * 0.5f;

                Gdiplus::RectF clr_rc(row_rc.GetRight() - SF(4.0f) - clr_w, cy_btn, clr_w, btn_h);
                Gdiplus::RectF ata_rc(clr_rc.X - SF(5.0f) - ata_w, cy_btn, ata_w, btn_h);
                Gdiplus::RectF val_rc(ata_rc.X - SF(6.0f) - pill_w, cy_btn, pill_w, btn_h);

                Gdiplus::RectF name_rc(badge_rc.GetRight() + SF(8.0f), row_rc.Y,
                    (max)(SF(40.0f), val_rc.X - badge_rc.GetRight() - SF(12.0f)), row_h);
                DrawLabel(g, uname, active ? f_sec_b : f_body, name_rc,
                    active ? CArgb(glow_c) : CArgb(COL_TEXT));

                if (capturing) {
                    FillRoundRect(g, val_rc, btn_h * 0.5f, CAlpha(COL_BLUE, 45 + static_cast<int>(pulse * 65.0f)));
                    StrokeRoundRect(g, val_rc, btn_h * 0.5f, CAlpha(COL_BLUE, 190), SF(1.0f));
                    DrawLabel(g, L"Bekleniyor…", f_small_b, val_rc, CArgb(0xFFDBEAFEu),
                        Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
                } else if (mapped_jb > 0) {
                    WCHAR vtxt[32];
                    _snwprintf_s(vtxt, 32, _TRUNCATE, L"Tuş %d", mapped_jb);
                    FillRoundRect(g, val_rc, btn_h * 0.5f, CArgb(0xFF242936u));
                    StrokeRoundRect(g, val_rc, btn_h * 0.5f, CArgb(0xFF323848u), SF(1.0f));
                    DrawLabel(g, vtxt, f_small_b, val_rc, CArgb(COL_TEXT),
                        Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
                } else {
                    FillRoundRect(g, val_rc, btn_h * 0.5f, CArgb(0xFF191C24u));
                    StrokeRoundRect(g, val_rc, btn_h * 0.5f, CArgb(0xFF252934u), SF(1.0f));
                    DrawLabel(g, L"Atanmadı", f_small, val_rc, CAlpha(COL_SUBTEXT, 155),
                        Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
                }

                DrawUiButton(g, ata_rc, capturing ? L"İptal" : L"Ata", f_small_b,
                    capturing ? BTN_BLUE_WAIT : BTN_SECONDARY, HitKey{ HIT_ROW_ASSIGN, i }, pulse);
                AddHitClipped(HIT_ROW_ASSIGN, i, ata_rc, list_rc);

                DrawUiButton(g, clr_rc, L"×", f_sec_b, BTN_GHOST_DANGER, HitKey{ HIT_ROW_CLEAR, i }, pulse);
                AddHitClipped(HIT_ROW_CLEAR, i, clr_rc, list_rc);
            }

            // Hassas mod oranı kaydırıcısı (%20-90) — Hassas mod satırının hemen altında
            {
                float py = list_rc.Y + static_cast<float>(UI_BTN_ROWS) * (row_h + row_gap) - g_scroll_btns;
                Gdiplus::RectF prc(list_rc.X, py, usable_w, prec_slider_h);
                if (prc.GetBottom() >= list_rc.Y && prc.Y <= list_rc.GetBottom()) {
                    FillRoundRect(g, prc, SF(7.0f), CArgb(COL_SUBCARD));
                    StrokeRoundRect(g, prc, SF(7.0f), CArgb(COL_BORDER), SF(1.0f));

                    Gdiplus::RectF phdr(prc.X + SF(10.0f), prc.Y + SF(4.0f), prc.Width - SF(20.0f), SF(19.0f));
                    DrawLabel(g, L"Hassas mod oranı (çubuk çarpanı)", f_small, phdr, CArgb(COL_TEXT));
                    WCHAR pvtxt[24];
                    _snwprintf_s(pvtxt, 24, _TRUNCATE, L"%%%d", cfg.precision_rate);
                    DrawLabel(g, pvtxt, f_small_b, phdr, CArgb(0xFF38BDF8u),
                        Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);

                    Gdiplus::RectF ptrk(prc.X + SF(12.0f), prc.Y + SF(29.0f), prc.Width - SF(24.0f), SF(5.5f));
                    DrawSliderTrack(5, ptrk, list_rc);
                }
            }

            if (g_max_scroll_btns > 0.5f) {
                float sb_x = list_rc.GetRight() - SF(3.5f);
                float track_h = list_rc.Height;
                float thumb_h = (max)(SF(28.0f), track_h * (list_rc.Height / total_h));
                float thumb_y = list_rc.Y + (track_h - thumb_h) * (g_scroll_btns / g_max_scroll_btns);
                FillRoundRect(g, Gdiplus::RectF(sb_x, thumb_y, SF(3.5f), thumb_h), SF(2.0f), CArgb(0xFF3A4154u));
            }

            g.SetClip(&tab0_clip, Gdiplus::CombineModeReplace);

            // Alt sabit bölüm: Kısa basış koruması kaydırıcıları + Basış sayacı + Kombo anahtarı
            float fy = content_rc.GetBottom() - footer_h + SF(4.0f);
            Gdiplus::Pen fsp(CArgb(COL_BORDER), SF(1.0f));
            g.DrawLine(&fsp, content_rc.X + SF(2.0f), fy, content_rc.GetRight() - SF(2.0f), fy);

            // TUS_TUTMA (0-100 ms) ve TITRESIM_KORUMA (0-30 ms) yan yana iki kompakt kaydırıcı
            float half_sw = (content_rc.Width - SF(14.0f)) * 0.5f;
            for (int sk = 0; sk < 2; sk++) {
                int sidx = 6 + sk;
                float sx = content_rc.X + SF(2.0f) + static_cast<float>(sk) * (half_sw + SF(10.0f));
                float sy = fy + SF(6.0f);
                Gdiplus::RectF shdr(sx, sy, half_sw, SF(18.0f));
                DrawLabel(g, (sk == 0) ? L"En az basılı tutma" : L"Titreşim koruması", f_small, shdr, CArgb(COL_TEXT));
                WCHAR svtxt[24];
                int ms_v = *SliderField(&cfg, sidx);
                _snwprintf_s(svtxt, 24, _TRUNCATE, L"%d ms", ms_v);
                DrawLabel(g, svtxt, f_small_b, shdr, CArgb(COL_ACCENT),
                    Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);

                Gdiplus::RectF strk(sx + SF(2.0f), sy + SF(24.0f), half_sw - SF(4.0f), SF(5.5f));
                DrawSliderTrack(sidx, strk, content_rc);
            }

            // Basış sayacı (son 10 sn) + Sıfırla
            float cnt_row_y = fy + SF(46.0f);
            float cnt_row_h = SF(32.0f);
            Gdiplus::RectF cnt_box(content_rc.X + SF(2.0f), cnt_row_y, content_rc.Width - SF(4.0f), cnt_row_h);
            FillRoundRect(g, cnt_box, SF(6.0f), CArgb(COL_SUBCARD));
            StrokeRoundRect(g, cnt_box, SF(6.0f), CArgb(COL_BORDER), SF(1.0f));

            WCHAR cnt_summary[256] = L"";
            for (int b = 0; b < 32; b++) {
                if (press_counts_10s[b] > 0) {
                    const WCHAR *mapped_short = nullptr;
                    for (int m = 0; m < BTN_COUNT; m++) {
                        if (cfg.btn_map[m] == b + 1) {
                            mapped_short = g_btn_defs[m].short_lbl;
                            break;
                        }
                    }
                    if (!mapped_short && cfg.precision_btn == b + 1) mapped_short = L"H";
                    WCHAR item_s[32];
                    if (mapped_short) {
                        _snwprintf_s(item_s, 32, _TRUNCATE, L"%sT%d(%s):%d",
                            cnt_summary[0] ? L" · " : L"", b + 1, mapped_short, press_counts_10s[b]);
                    } else {
                        _snwprintf_s(item_s, 32, _TRUNCATE, L"%sT%d:%d",
                            cnt_summary[0] ? L" · " : L"", b + 1, press_counts_10s[b]);
                    }
                    wcscat_s(cnt_summary, 256, item_s);
                }
            }

            WCHAR full_cnt_txt[300];
            if (cnt_summary[0]) {
                _snwprintf_s(full_cnt_txt, 300, _TRUNCATE, L"Basış sayacı (10 sn): %s", cnt_summary);
            } else {
                wcscpy_s(full_cnt_txt, 300, L"Basış sayacı (son 10 sn): henüz basış yok");
            }

            float crst_w = SF(56.0f), crst_h = SF(22.0f);
            Gdiplus::RectF crst_rc(cnt_box.GetRight() - SF(6.0f) - crst_w,
                cnt_box.Y + (cnt_row_h - crst_h) * 0.5f, crst_w, crst_h);
            DrawUiButton(g, crst_rc, L"Sıfırla", f_small, BTN_SECONDARY, HitKey{ HIT_PRESS_CNT_RESET, 0 }, pulse);
            AddHitClipped(HIT_PRESS_CNT_RESET, 0, crst_rc, content_rc);

            Gdiplus::RectF clbl_cnt(cnt_box.X + SF(9.0f), cnt_box.Y,
                crst_rc.X - cnt_box.X - SF(14.0f), cnt_row_h);
            DrawLabel(g, full_cnt_txt, cnt_summary[0] ? f_small_b : f_small, clbl_cnt,
                cnt_summary[0] ? CArgb(COL_TEXT) : CArgb(COL_SUBTEXT));

            // Alt kombo anahtarı
            float fsep2_y = cnt_box.GetBottom() + SF(5.0f);
            g.DrawLine(&fsp, content_rc.X + SF(2.0f), fsep2_y, content_rc.GetRight() - SF(2.0f), fsep2_y);

            Gdiplus::RectF crow_rc(content_rc.X + SF(4.0f), fsep2_y + SF(3.0f),
                content_rc.Width - SF(8.0f), content_rc.GetBottom() - fsep2_y - SF(4.0f));
            float ctog_w = SF(40.0f), ctog_h = SF(21.0f);
            Gdiplus::RectF ctog_rc(crow_rc.GetRight() - ctog_w,
                crow_rc.Y + (crow_rc.Height - ctog_h) * 0.5f, ctog_w, ctog_h);
            Gdiplus::RectF clbl_rc(crow_rc.X, crow_rc.Y, crow_rc.Width - ctog_w - SF(8.0f), crow_rc.Height);
            DrawLabel(g, L"Geri + Başlat 0,5 sn basılı = Xbox tuşu", f_body, clbl_rc, CArgb(COL_TEXT));
            DrawToggle(g, ctog_rc, g_anim_combo_guide, HitKey{ HIT_COMBO_GUIDE_TOGGLE, 0 });
            AddHitClipped(HIT_COMBO_GUIDE_TOGGLE, 0, crow_rc, content_rc);
        } else if (g_active_tab == 2) {
            DrawAppTab(g, content_rc, f_sec_b, f_body, f_small, f_small_b, pulse);
        } else {
            // -------- ÇUBUKLAR SEKMESİ --------
            float calib_card_h = SF(46.0f);
            float stick_h = SF(172.0f);
            float bot_card_h = SF(404.0f);
            float sgap = SF(10.0f);
            float total_h = calib_card_h + stick_h * 2.0f + bot_card_h + sgap * 3.0f;
            g_max_scroll_sticks = (max)(0.0f, total_h - content_rc.Height);
            g_scroll_sticks = ClampF(g_scroll_sticks, 0.0f, g_max_scroll_sticks);

            float usable_w = content_rc.Width - (g_max_scroll_sticks > 0.5f ? SF(8.0f) : 0.0f);
            float cur_y = content_rc.Y - g_scroll_sticks;

            // Kalibrasyon kartı
            {
                Gdiplus::RectF ccard(content_rc.X, cur_y, usable_w, calib_card_h);
                DrawCard(g, ccard, SF(10.0f), COL_SUBCARD, COL_BORDER);

                bool is_cal = (cfg.calib_enabled != 0);
                float dot_r = SF(4.0f);
                float cdx = ccard.X + SF(16.0f);
                float cdy = ccard.Y + calib_card_h * 0.5f;
                Gdiplus::SolidBrush dbr(is_cal ? CArgb(COL_ACCENT) : CArgb(0xFF475569u));
                g.FillEllipse(&dbr, cdx - dot_r, cdy - dot_r, dot_r * 2.0f, dot_r * 2.0f);

                float btn_h = SF(28.0f);
                float cal_bw = SF(88.0f);
                float rst_bw = SF(68.0f);
                float by = ccard.Y + (calib_card_h - btn_h) * 0.5f;

                Gdiplus::RectF cal_btn_rc(ccard.GetRight() - SF(12.0f) - cal_bw, by, cal_bw, btn_h);
                DrawUiButton(g, cal_btn_rc, L"Kalibre et", f_small_b, BTN_SECONDARY, HitKey{ HIT_CALIB_START, 0 }, pulse);
                AddHitClipped(HIT_CALIB_START, 0, cal_btn_rc, content_rc);

                float right_limit = cal_btn_rc.X - SF(8.0f);
                if (is_cal) {
                    Gdiplus::RectF rst_btn_rc(cal_btn_rc.X - SF(6.0f) - rst_bw, by, rst_bw, btn_h);
                    DrawUiButton(g, rst_btn_rc, L"Sıfırla", f_small, BTN_GHOST_DANGER, HitKey{ HIT_CALIB_RESET, 0 }, pulse);
                    AddHitClipped(HIT_CALIB_RESET, 0, rst_btn_rc, content_rc);
                    right_limit = rst_btn_rc.X - SF(8.0f);
                }

                Gdiplus::RectF st_rc(cdx + SF(10.0f), ccard.Y, (max)(SF(60.0f), right_limit - cdx - SF(10.0f)), calib_card_h);
                DrawLabel(g, is_cal ? L"Kalibre edildi" : L"Kalibre edilmedi",
                    is_cal ? f_sec_b : f_body, st_rc,
                    is_cal ? CArgb(COL_ACCENT) : CArgb(COL_SUBTEXT));

                cur_y += calib_card_h + sgap;
            }

            // Sol ve Sağ Çubuk alt kartları (2 sn iz + 36 açı dilimi sınır poligonu + Sıfırla bağlantısı)
            auto DrawStickSubcard = [&](int stick_i, const WCHAR *stitle, int ax_x, int ax_y, SHORT vx, SHORT vy) {
                Gdiplus::RectF sc(content_rc.X, cur_y, usable_w, stick_h);
                DrawCard(g, sc, SF(10.0f), COL_SUBCARD, COL_BORDER);

                Gdiplus::RectF thdr(sc.X + SF(12.0f), sc.Y + SF(8.0f), sc.Width - SF(24.0f), SF(20.0f));
                DrawLabel(g, stitle, f_sec_b, thdr, CArgb(COL_TEXT));

                float sq = SF(88.0f);
                Gdiplus::RectF box2d(sc.GetRight() - SF(12.0f) - sq, sc.Y + SF(32.0f), sq, sq);
                FillRoundRect(g, box2d, SF(8.0f), CArgb(0xFF12151Cu));

                float bcx = box2d.X + sq * 0.5f;
                float bcy = box2d.Y + sq * 0.5f;
                float br_s = sq * 0.42f;
                Gdiplus::Pen grid_pen(CArgb(0xFF232834u), SF(1.0f));
                g.DrawLine(&grid_pen, box2d.X + SF(6.0f), bcy, box2d.GetRight() - SF(6.0f), bcy);
                g.DrawLine(&grid_pen, bcx, box2d.Y + SF(6.0f), bcx, box2d.GetBottom() - SF(6.0f));
                g.DrawEllipse(&grid_pen, bcx - br_s, bcy - br_s, br_s * 2.0f, br_s * 2.0f);

                // 36 açı dilimi sınır haritası (ince poligon)
                bool any_bnd = false;
                for (int bi = 0; bi < BOUNDARY_BINS; bi++) {
                    if (bnd_snap[stick_i][bi] > 0.02f) { any_bnd = true; break; }
                }
                if (any_bnd) {
                    constexpr float kPiF = 3.14159265f;
                    Gdiplus::PointF poly_pts[BOUNDARY_BINS];
                    for (int bi = 0; bi < BOUNDARY_BINS; bi++) {
                        float ang = (static_cast<float>(bi) + 0.5f) * (2.0f * kPiF / static_cast<float>(BOUNDARY_BINS));
                        float rr = bnd_snap[stick_i][bi] * br_s;
                        poly_pts[bi].X = bcx + cosf(ang) * rr;
                        poly_pts[bi].Y = bcy + sinf(ang) * rr;
                    }
                    Gdiplus::SolidBrush poly_br(CAlpha(COL_BLUE, 26));
                    Gdiplus::Pen poly_pen(CAlpha(0xFF60A5FAu, 165), SF(1.0f));
                    g.FillPolygon(&poly_br, poly_pts, BOUNDARY_BINS);
                    g.DrawPolygon(&poly_pen, poly_pts, BOUNDARY_BINS);
                }

                if (cfg.deadzone > 0) {
                    float dz_r = br_s * (static_cast<float>(cfg.deadzone) / 100.0f);
                    Gdiplus::Pen dz_pen(CAlpha(COL_WARN, 75), SF(1.0f));
                    if (cfg.circular_dz) {
                        g.DrawEllipse(&dz_pen, bcx - dz_r, bcy - dz_r, dz_r * 2.0f, dz_r * 2.0f);
                    } else {
                        g.DrawRectangle(&dz_pen, bcx - dz_r, bcy - dz_r, dz_r * 2.0f, dz_r * 2.0f);
                    }
                }

                // Son 2 sn solan iz noktaları
                const std::vector<TrailPoint> &tr_vec = trail_snap[stick_i];
                for (size_t ti = 0; ti < tr_vec.size(); ti++) {
                    double age = now_ms - tr_vec[ti].ms;
                    if (age < 0.0 || age > 2000.0) continue;
                    float life = 1.0f - static_cast<float>(age / 2000.0);
                    int a_tr = static_cast<int>(life * life * 145.0f);
                    if (a_tr <= 2) continue;
                    float tr_r = SF(1.3f + life * 1.4f);
                    float tdx = bcx + ClampF(tr_vec[ti].nx, -1.1f, 1.1f) * br_s;
                    float tdy = bcy + ClampF(tr_vec[ti].ny, -1.1f, 1.1f) * br_s;
                    Gdiplus::SolidBrush tbr(CAlpha(COL_ACCENT, a_tr));
                    g.FillEllipse(&tbr, tdx - tr_r, tdy - tr_r, tr_r * 2.0f, tr_r * 2.0f);
                }

                StrokeRoundRect(g, box2d, SF(8.0f), CArgb(COL_BORDER), SF(1.0f));

                float pnx = ClampF(static_cast<float>(vx) / 32767.0f, -1.0f, 1.0f);
                float pny = ClampF(-static_cast<float>(vy) / 32767.0f, -1.0f, 1.0f);
                float pdx = bcx + pnx * br_s;
                float pdy = bcy + pny * br_s;
                DrawGlowCircle(g, pdx, pdy, SF(4.5f), COL_ACCENT, 0.85f);
                Gdiplus::SolidBrush pbr(CArgb(COL_ACCENT));
                g.FillEllipse(&pbr, pdx - SF(4.5f), pdy - SF(4.5f), SF(9.0f), SF(9.0f));

                // 2B karenin altında küçük "Sıfırla" bağlantısı
                Gdiplus::RectF lnk_rc(box2d.X, box2d.GetBottom() + SF(3.0f), box2d.Width, SF(20.0f));
                HitKey hk_tr{ HIT_TRAIL_RESET, stick_i };
                bool lhov = (g_hover == hk_tr);
                DrawLabel(g, L"Sıfırla", lhov ? f_small_b : f_small, lnk_rc,
                    lhov ? CArgb(COL_ACCENT) : CArgb(COL_SUBTEXT),
                    Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
                if (lhov) {
                    float uw = MeasureTextWidth(g, L"Sıfırla", f_small_b);
                    Gdiplus::Pen upen(CArgb(COL_ACCENT), SF(1.0f));
                    g.DrawLine(&upen, bcx - uw * 0.45f, lnk_rc.GetBottom() - SF(3.0f),
                        bcx + uw * 0.45f, lnk_rc.GetBottom() - SF(3.0f));
                }
                AddHitClipped(HIT_TRAIL_RESET, stick_i, lnk_rc, content_rc);

                float left_ctrl_w = box2d.X - sc.X - SF(22.0f);
                int idxs[2] = { ax_x, ax_y };
                SHORT vals[2] = { vx, vy };
                const WCHAR *axis_names[5] = { L"x", L"y", L"z", L"r", L"yok" };

                for (int r = 0; r < 2; r++) {
                    int aidx = idxs[r];
                    float ry = sc.Y + SF(34.0f) + static_cast<float>(r) * SF(66.0f);
                    float ctrl_h = SF(24.0f);

                    Gdiplus::RectF xl_rc(sc.X + SF(12.0f), ry, SF(18.0f), ctrl_h);
                    DrawLabel(g, g_axis_defs[aidx].short_xy, f_sec_b, xl_rc, CArgb(COL_TEXT));

                    int amap = cfg.axis_map[aidx];
                    int name_i = (amap >= 0 && amap <= 3) ? amap : 4;
                    WCHAR sel_txt[32];
                    _snwprintf_s(sel_txt, 32, _TRUNCATE, L"Eksen: %s", axis_names[name_i]);
                    Gdiplus::RectF cyc_rc(xl_rc.GetRight() + SF(4.0f), ry, SF(78.0f), ctrl_h);
                    DrawUiButton(g, cyc_rc, sel_txt, f_small_b, BTN_SECONDARY, HitKey{ HIT_AXIS_CYCLE, aidx }, pulse);
                    AddHitClipped(HIT_AXIS_CYCLE, aidx, cyc_rc, content_rc);

                    bool detecting = (g_detect_axis == aidx);
                    float det_w = SF(56.0f);
                    Gdiplus::RectF det_rc(sc.X + SF(12.0f) + left_ctrl_w - det_w, ry, det_w, ctrl_h);
                    DrawUiButton(g, det_rc, detecting ? L"İt…" : L"Algıla", f_small_b,
                        detecting ? BTN_BLUE_WAIT : BTN_SECONDARY, HitKey{ HIT_AXIS_DETECT, aidx }, pulse);
                    AddHitClipped(HIT_AXIS_DETECT, aidx, det_rc, content_rc);

                    float tog_w = SF(34.0f), tog_h = SF(18.0f);
                    float ters_lbl_w = SF(30.0f);
                    float group_x = cyc_rc.GetRight() + (det_rc.X - cyc_rc.GetRight() - (ters_lbl_w + tog_w + SF(4.0f))) * 0.5f;
                    Gdiplus::RectF tlbl_rc(group_x, ry, ters_lbl_w, ctrl_h);
                    DrawLabel(g, L"Ters", f_small, tlbl_rc, CArgb(COL_SUBTEXT));
                    Gdiplus::RectF tog_rc(tlbl_rc.GetRight() + SF(3.0f), ry + (ctrl_h - tog_h) * 0.5f, tog_w, tog_h);
                    DrawToggle(g, tog_rc, g_anim_inv[aidx], HitKey{ HIT_AXIS_INV, aidx });
                    Gdiplus::RectF tog_hit(group_x, ry, ters_lbl_w + tog_w + SF(4.0f), ctrl_h);
                    AddHitClipped(HIT_AXIS_INV, aidx, tog_hit, content_rc);

                    Gdiplus::RectF bar_rc(sc.X + SF(12.0f), ry + SF(30.0f), left_ctrl_w, SF(18.0f));
                    FillRoundRect(g, bar_rc, SF(5.0f), CArgb(0xFF12151Cu));

                    int pct = ClampInt(static_cast<int>(floor(static_cast<double>(vals[r]) / 32767.0 * 100.0 + 0.5)), -100, 100);
                    float b_mid_x = bar_rc.X + bar_rc.Width * 0.5f;
                    if (pct != 0) {
                        float span = (bar_rc.Width * 0.5f) * (fabsf(static_cast<float>(pct)) / 100.0f);
                        float fx = (pct > 0) ? b_mid_x : (b_mid_x - span);
                        Gdiplus::RectF fill_r(fx, bar_rc.Y + SF(1.0f), span, bar_rc.Height - SF(2.0f));
                        FillRoundRect(g, fill_r, SF(4.0f), CAlpha(COL_ACCENT, 190));
                    }
                    Gdiplus::Pen cpen(CArgb(0xFF394050u), SF(1.0f));
                    g.DrawLine(&cpen, b_mid_x, bar_rc.Y + SF(2.0f), b_mid_x, bar_rc.GetBottom() - SF(2.0f));
                    StrokeRoundRect(g, bar_rc, SF(5.0f), CArgb(COL_BORDER), SF(1.0f));

                    WCHAR ptxt[24];
                    _snwprintf_s(ptxt, 24, _TRUNCATE, L"%+d", pct);
                    if (pct == 0) wcscpy_s(ptxt, 24, L"0");
                    DrawLabel(g, ptxt, f_small_b, bar_rc, CArgb(COL_TEXT),
                        Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
                }

                cur_y += stick_h + sgap;
            };

            DrawStickSubcard(0, L"Sol Çubuk", 0, 1, rep.ThumbLX, rep.ThumbLY);
            DrawStickSubcard(1, L"Sağ Çubuk", 2, 3, rep.ThumbRX, rep.ThumbRY);

            // Alt ayar kartı: Ölü bölge (+ Otomatik ayarla + Sağlık) + 3 kaydırıcı + Yön mıknatısı + Anahtarlar + Okuma aralığı
            Gdiplus::RectF bcard(content_rc.X, cur_y, usable_w, bot_card_h);
            DrawCard(g, bcard, SF(10.0f), COL_SUBCARD, COL_BORDER);

            float sy = bcard.Y + SF(10.0f);

            // 1) Ölü bölge + Otomatik ayarla düğmesi + Çubuk sağlığı satırı
            {
                Gdiplus::RectF dz_hdr(bcard.X + SF(12.0f), sy, bcard.Width - SF(24.0f), SF(24.0f));
                WCHAR dz_val[24];
                _snwprintf_s(dz_val, 24, _TRUNCATE, L"%%%d", cfg.deadzone);
                DrawLabel(g, dz_val, f_sec_b, dz_hdr, CArgb(COL_ACCENT),
                    Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);

                WCHAR auto_btn_lbl[48] = L"Otomatik ayarla";
                if (auto_dz_on) {
                    double rem_s = (max)(0.0, (3000.0 - (now_ms - auto_dz_start_ms)) / 1000.0);
                    _snwprintf_s(auto_btn_lbl, 48, _TRUNCATE, L"Dokunma… %.1fs", rem_s);
                }
                float abw = SF(112.0f), abh = SF(23.0f);
                Gdiplus::RectF auto_rc(dz_hdr.GetRight() - SF(42.0f) - abw, sy + SF(0.5f), abw, abh);
                DrawUiButton(g, auto_rc, auto_btn_lbl, f_small_b,
                    auto_dz_on ? BTN_BLUE_WAIT : BTN_SECONDARY, HitKey{ HIT_AUTO_DZ_BTN, 0 }, pulse);
                AddHitClipped(HIT_AUTO_DZ_BTN, 0, auto_rc, content_rc);

                Gdiplus::RectF dz_title_rc(dz_hdr.X, sy, auto_rc.X - dz_hdr.X - SF(6.0f), SF(24.0f));
                DrawLabel(g, g_slider_defs[0].title, f_body, dz_title_rc, CArgb(COL_TEXT));

                Gdiplus::RectF dz_trk(bcard.X + SF(14.0f), sy + SF(30.0f), bcard.Width - SF(28.0f), SF(6.0f));
                DrawSliderTrack(0, dz_trk, content_rc);

                // Çubuk sağlığı küçük satırı
                Gdiplus::RectF hlth_rc(bcard.X + SF(14.0f), sy + SF(42.0f), bcard.Width - SF(28.0f), SF(18.0f));
                if (g_health_has_data) {
                    int m_cur = static_cast<int>(g_health_last_pct + 0.5);
                    int m_fst = static_cast<int>(g_health_first_pct + 0.5);
                    int k_delta = m_cur - m_fst;
                    bool worn = (k_delta >= 3);
                    WCHAR htxt[192];
                    const WCHAR *sign_s = (k_delta >= 0) ? L"+" : L"-";
                    if (worn) {
                        _snwprintf_s(htxt, 192, _TRUNCATE,
                            L"Çubuk sağlığı: titreme %%%d · ilk ölçüme göre %s%%%d · Çubuk aşınıyor olabilir",
                            m_cur, sign_s, abs(k_delta));
                    } else {
                        _snwprintf_s(htxt, 192, _TRUNCATE,
                            L"Çubuk sağlığı: titreme %%%d · ilk ölçüme göre %s%%%d",
                            m_cur, sign_s, abs(k_delta));
                    }
                    DrawLabel(g, htxt, worn ? f_small_b : f_small, hlth_rc,
                        worn ? CArgb(COL_WARN) : CArgb(COL_SUBTEXT));
                } else {
                    DrawLabel(g, L"Çubuk sağlığı: henüz ölçüm yok ('Otomatik ayarla' ile kaydedilir)",
                        f_small, hlth_rc, CArgb(COL_SUBTEXT));
                }
                sy += SF(66.0f);
            }

            // 2) Dış bölge, Hassasiyet eğrisi, Titreme süzgeci (si = 1..3)
            for (int si = 1; si <= 3; si++) {
                Gdiplus::RectF hdr(bcard.X + SF(12.0f), sy, bcard.Width - SF(24.0f), SF(22.0f));
                const int sval = *SliderField(&cfg, si);
                DrawLabel(g, g_slider_defs[si].title, f_body, hdr, CArgb(COL_TEXT));
                WCHAR vtxt[32];
                if (si == 2) {
                    if (sval == 50) wcscpy_s(vtxt, 32, L"Doğrusal");
                    else if (sval > 50) _snwprintf_s(vtxt, 32, _TRUNCATE, L"Hızlı +%d", sval - 50);
                    else _snwprintf_s(vtxt, 32, _TRUNCATE, L"Hassas +%d", 50 - sval);
                } else if (si == 3) {
                    if (sval == 0) wcscpy_s(vtxt, 32, L"Kapalı");
                    else _snwprintf_s(vtxt, 32, _TRUNCATE, L"%d", sval);
                } else {
                    _snwprintf_s(vtxt, 32, _TRUNCATE, L"%%%d", sval);
                }
                DrawLabel(g, vtxt, f_sec_b, hdr, CArgb(COL_ACCENT),
                    Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);

                Gdiplus::RectF trk(bcard.X + SF(14.0f), sy + SF(28.0f), bcard.Width - SF(28.0f), SF(6.0f));
                DrawSliderTrack(si, trk, content_rc);
                sy += SF(44.0f);
            }

            // 3) Yön mıknatısı (Anahtar + kaydırıcı 0-15 derece)
            {
                float mtog_w = SF(36.0f), mtog_h = SF(19.0f);
                Gdiplus::RectF mhdr(bcard.X + SF(12.0f), sy, bcard.Width - SF(24.0f), SF(22.0f));
                Gdiplus::RectF mtog_rc(mhdr.GetRight() - mtog_w, sy + (SF(22.0f) - mtog_h) * 0.5f, mtog_w, mtog_h);
                DrawToggle(g, mtog_rc, g_anim_magnet, HitKey{ HIT_MAGNET_TOGGLE, 0 });
                AddHitClipped(HIT_MAGNET_TOGGLE, 0, mtog_rc, content_rc);

                WCHAR mvtxt[32];
                if (cfg.magnet_deg <= 0) wcscpy_s(mvtxt, 32, L"Kapalı");
                else _snwprintf_s(mvtxt, 32, _TRUNCATE, L"%d°", cfg.magnet_deg);
                Gdiplus::RectF mval_rc(mhdr.X, sy, mtog_rc.X - mhdr.X - SF(8.0f), SF(22.0f));
                DrawLabel(g, L"Yön mıknatısı (8 yöne oturtma)", f_body, mval_rc, CArgb(COL_TEXT));
                DrawLabel(g, mvtxt, f_sec_b, mval_rc,
                    cfg.magnet_deg > 0 ? CArgb(COL_ACCENT) : CArgb(COL_SUBTEXT),
                    Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);

                Gdiplus::RectF mtrk(bcard.X + SF(14.0f), sy + SF(28.0f), bcard.Width - SF(28.0f), SF(6.0f));
                DrawSliderTrack(4, mtrk, content_rc);
                sy += SF(44.0f);
            }

            Gdiplus::Pen sp(CArgb(COL_BORDER), SF(1.0f));
            float ptog_w = SF(40.0f), ptog_h = SF(21.0f);

            // 4) Dairesel ölü bölge anahtarı
            g.DrawLine(&sp, bcard.X + SF(12.0f), sy, bcard.GetRight() - SF(12.0f), sy);
            Gdiplus::RectF cdz_row(bcard.X + SF(12.0f), sy + SF(2.0f), bcard.Width - SF(24.0f), SF(36.0f));
            DrawLabel(g, L"Dairesel ölü bölge", f_body, cdz_row, CArgb(COL_TEXT));
            Gdiplus::RectF cdz_tog(cdz_row.GetRight() - ptog_w, cdz_row.Y + (cdz_row.Height - ptog_h) * 0.5f, ptog_w, ptog_h);
            DrawToggle(g, cdz_tog, g_anim_circ_dz, HitKey{ HIT_CIRC_DZ_TOGGLE, 0 });
            AddHitClipped(HIT_CIRC_DZ_TOGGLE, 0, cdz_row, content_rc);
            sy += SF(40.0f);

            // 5) D-pad'i POV'dan al anahtarı
            g.DrawLine(&sp, bcard.X + SF(12.0f), sy, bcard.GetRight() - SF(12.0f), sy);
            Gdiplus::RectF pov_row(bcard.X + SF(12.0f), sy + SF(2.0f), bcard.Width - SF(24.0f), SF(36.0f));
            DrawLabel(g, L"D-pad'i POV'dan al", f_body, pov_row, CArgb(COL_TEXT));
            Gdiplus::RectF ptog_rc(pov_row.GetRight() - ptog_w, pov_row.Y + (pov_row.Height - ptog_h) * 0.5f, ptog_w, ptog_h);
            DrawToggle(g, ptog_rc, g_anim_pov, HitKey{ HIT_POV_TOGGLE, 0 });
            AddHitClipped(HIT_POV_TOGGLE, 0, pov_row, content_rc);
            sy += SF(40.0f);

            // 6) Okuma aralığı (1 / 2 / 4 ms üç seçenekli düğme grubu)
            g.DrawLine(&sp, bcard.X + SF(12.0f), sy, bcard.GetRight() - SF(12.0f), sy);
            Gdiplus::RectF poll_row(bcard.X + SF(12.0f), sy + SF(4.0f), bcard.Width - SF(24.0f), SF(36.0f));
            DrawLabel(g, L"Okuma aralığı", f_body, poll_row, CArgb(COL_TEXT));

            const int poll_opts[3] = { 1, 2, 4 };
            const WCHAR *poll_lbls[3] = { L"1 ms", L"2 ms", L"4 ms" };
            float grp_w = SF(156.0f), grp_h = SF(26.0f);
            Gdiplus::RectF grp_rc(poll_row.GetRight() - grp_w, poll_row.Y + (poll_row.Height - grp_h) * 0.5f, grp_w, grp_h);
            FillRoundRect(g, grp_rc, SF(6.0f), CArgb(0xFF191C24u));
            StrokeRoundRect(g, grp_rc, SF(6.0f), CArgb(COL_BORDER), SF(1.0f));

            float seg_w = (grp_w - SF(4.0f)) / 3.0f;
            int cur_poll = SanitizePollMs(cfg.poll_ms);
            for (int pi = 0; pi < 3; pi++) {
                int pval = poll_opts[pi];
                Gdiplus::RectF seg_rc(grp_rc.X + SF(2.0f) + static_cast<float>(pi) * seg_w,
                    grp_rc.Y + SF(2.0f), seg_w, grp_h - SF(4.0f));
                bool psel = (cur_poll == pval);
                bool phov = (g_hover == HitKey{ HIT_POLL_RATE, pval });
                if (psel) {
                    FillRoundRect(g, seg_rc, SF(4.5f), CArgb(COL_ACCENT));
                } else if (phov) {
                    FillRoundRect(g, seg_rc, SF(4.5f), CArgb(0xFF282E3Cu));
                }
                DrawLabel(g, poll_lbls[pi], psel ? f_small_b : f_small, seg_rc,
                    psel ? CArgb(0xFF07150Cu) : CArgb(COL_TEXT),
                    Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
                AddHitClipped(HIT_POLL_RATE, pval, seg_rc, content_rc);
            }

            if (g_max_scroll_sticks > 0.5f) {
                float sb_x = content_rc.GetRight() - SF(3.5f);
                float track_h = content_rc.Height;
                float thumb_h = (max)(SF(28.0f), track_h * (content_rc.Height / total_h));
                float ty = content_rc.Y + (track_h - thumb_h) * (g_scroll_sticks / g_max_scroll_sticks);
                FillRoundRect(g, Gdiplus::RectF(sb_x, ty, SF(3.5f), thumb_h), SF(2.0f), CArgb(0xFF3A4154u));
            }
        }

        g.SetClip(&prev_clip, Gdiplus::CombineModeReplace);
    }

    // ==================== 4. ALT ŞERİT ====================
    {
        float btn_h = SF(34.0f);
        float by = bot_y + (bot_h - btn_h) * 0.5f;

        Gdiplus::RectF def_rc(outer_pad, by, SF(98.0f), btn_h);
        DrawUiButton(g, def_rc, L"Varsayılan", f_body, BTN_SECONDARY, HitKey{ HIT_BTN_DEFAULT, 0 }, pulse);
        AddHitRect(HIT_BTN_DEFAULT, 0, def_rc);

        Gdiplus::RectF save_rc(def_rc.GetRight() + SF(8.0f), by, SF(90.0f), btn_h);
        DrawUiButton(g, save_rc, L"Kaydet", dirty_sel ? f_sec_b : f_body,
            dirty_sel ? BTN_PRIMARY_GREEN : BTN_SECONDARY, HitKey{ HIT_BTN_SAVE, 0 }, pulse);
        AddHitRect(HIT_BTN_SAVE, 0, save_rc);

        float left_end = save_rc.GetRight() + SF(10.0f);
        if (dirty_sel) {
            Gdiplus::RectF dirty_rc(left_end, by, SF(104.0f), btn_h);
            DrawLabel(g, L"• kaydedilmedi", f_small_b, dirty_rc, CArgb(COL_WARN));
            left_end = dirty_rc.GetRight() + SF(4.0f);
        }

        const WCHAR *hk_hint = L"Ctrl+Alt+J: sanal kol aç/kapat";
        float hk_w = MeasureTextWidth(g, hk_hint, f_small) + SF(6.0f);
        Gdiplus::RectF hk_rc(left_end, by, hk_w, btn_h);
        DrawLabel(g, hk_hint, f_small, hk_rc, CAlpha(COL_SUBTEXT, 185));
        left_end = hk_rc.GetRight() + SF(8.0f);

        // Gecikme ölçer + okuma hızı ve Xbox çıktı özeti (iki satırlı sağ bilgi alanı)
        WCHAR lat_txt[128];
        if (!pl_enabled) {
            wcscpy_s(lat_txt, 128, L"Gecikme: — (Oyuncu 2 kapalı)");
        } else {
            _snwprintf_s(lat_txt, 128, _TRUNCATE,
                L"Gecikme: okuma→sürücü %.1f ms · %d Hz", avg_lat_ms, loop_hz);
        }

        WCHAR xb_btns[128] = L"";
        for (int i = 0; i < BTN_COUNT; i++) {
            if (ext_mask & g_btn_defs[i].xb_mask) {
                if (xb_btns[0]) wcscat_s(xb_btns, 128, L" ");
                wcscat_s(xb_btns, 128, g_btn_defs[i].short_lbl);
            }
        }
        if (!xb_btns[0]) wcscpy_s(xb_btns, 128, L"—");

        WCHAR sum_txt[256];
        _snwprintf_s(sum_txt, 256, _TRUNCATE,
            L"Xbox: %s · LX %d LY %d RX %d RY %d · LT %u RT %u",
            xb_btns,
            static_cast<int>(rep.ThumbLX), static_cast<int>(rep.ThumbLY),
            static_cast<int>(rep.ThumbRX), static_cast<int>(rep.ThumbRY),
            static_cast<unsigned>(rep.LeftTrigger), static_cast<unsigned>(rep.RightTrigger));

        float rinfo_w = (max)(SF(80.0f), cw - outer_pad - left_end);
        Gdiplus::RectF lat_rc(left_end, bot_y + SF(4.0f), rinfo_w, SF(20.0f));
        Gdiplus::RectF sum_rc(left_end, bot_y + SF(24.0f), rinfo_w, SF(20.0f));
        DrawLabel(g, lat_txt, f_small_b, lat_rc, CArgb(COL_TEXT),
            Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);
        DrawLabel(g, sum_txt, f_small, sum_rc, CArgb(COL_SUBTEXT),
            Gdiplus::StringAlignmentFar, Gdiplus::StringAlignmentCenter);

        // Toast bildirimi
        WCHAR t_msg[192] = L"";
        ToastKind t_kind = TOAST_INFO;
        ULONGLONG t_start = 0, t_until = 0;
        EnterCriticalSection(&g_toast_cs);
        if (now_tick < g_toast_until && g_toast_msg[0]) {
            wcscpy_s(t_msg, 192, g_toast_msg);
            t_kind = g_toast_kind;
            t_start = g_toast_start;
            t_until = g_toast_until;
        }
        LeaveCriticalSection(&g_toast_cs);

        if (t_msg[0]) {
            float fade_in = ClampF(static_cast<float>(now_tick - t_start) / 140.0f, 0.0f, 1.0f);
            float fade_out = ClampF(static_cast<float>(t_until - now_tick) / 320.0f, 0.0f, 1.0f);
            float alpha_f = (min)(fade_in, fade_out);
            int bg_a = static_cast<int>(245.0f * alpha_f);
            int fg_a = static_cast<int>(255.0f * alpha_f);

            DWORD tcol = COL_BLUE;
            if (t_kind == TOAST_OK) tcol = COL_ACCENT;
            else if (t_kind == TOAST_WARN) tcol = COL_WARN;
            else if (t_kind == TOAST_ERR) tcol = COL_ERR;

            float max_tw = (max)(SF(180.0f), cw - save_rc.GetRight() - outer_pad * 2.0f);
            float tw = ClampF(MeasureTextWidth(g, t_msg, f_small_b) + SF(36.0f), SF(180.0f), max_tw);
            Gdiplus::RectF trc(cw - outer_pad - tw, by, tw, btn_h);
            FillRoundRect(g, trc, SF(8.0f), CAlpha(0xFF20242Fu, bg_a));
            StrokeRoundRect(g, trc, SF(8.0f), CAlpha(tcol, static_cast<int>(180.0f * alpha_f)), SF(1.2f));

            float dr = SF(4.0f);
            Gdiplus::SolidBrush dbr(CAlpha(tcol, fg_a));
            g.FillEllipse(&dbr, trc.X + SF(12.0f) - dr, trc.Y + btn_h * 0.5f - dr, dr * 2.0f, dr * 2.0f);

            Gdiplus::RectF tm_rc(trc.X + SF(22.0f), trc.Y, trc.Width - SF(30.0f), trc.Height);
            DrawLabel(g, t_msg, f_small_b, tm_rc, CAlpha(COL_TEXT, fg_a));
        }
    }

    BitBlt(target_dc, 0, 0, client_w, client_h, g_mem_dc, 0, 0, SRCCOPY);
}

// ==================== PROFİL AD İSTEME MODAL PENCERESİ ====================

static bool ValidateProfileName(const WCHAR *raw_in, int ignore_idx,
                                WCHAR *clean_out, size_t clean_cap,
                                WCHAR *err_out, size_t err_cap)
{
    err_out[0] = L'\0';
    clean_out[0] = L'\0';
    if (!raw_in) {
        wcscpy_s(err_out, err_cap, L"Profil adı boş olamaz.");
        return false;
    }

    while (*raw_in == L' ' || *raw_in == L'\t') raw_in++;
    size_t len = wcslen(raw_in);
    while (len > 0 && (raw_in[len - 1] == L' ' || raw_in[len - 1] == L'\t' || raw_in[len - 1] == L'.')) {
        len--;
    }
    if (len == 0) {
        wcscpy_s(err_out, err_cap, L"Profil adı boş olamaz.");
        return false;
    }
    if (len >= clean_cap || len > 48) {
        wcscpy_s(err_out, err_cap, L"Profil adı çok uzun.");
        return false;
    }

    for (size_t i = 0; i < len; i++) {
        WCHAR ch = raw_in[i];
        if (ch < 32 || wcschr(L"<>:\"/\\|?*", ch) != nullptr) {
            wcscpy_s(err_out, err_cap, L"Geçersiz dosya adı karakteri var.");
            return false;
        }
    }

    wcsncpy_s(clean_out, clean_cap, raw_in, len);

    const WCHAR *reserved[] = {
        L"CON", L"PRN", L"AUX", L"NUL",
        L"COM1", L"COM2", L"COM3", L"COM4", L"COM5", L"COM6", L"COM7", L"COM8", L"COM9",
        L"LPT1", L"LPT2", L"LPT3", L"LPT4", L"LPT5", L"LPT6", L"LPT7", L"LPT8", L"LPT9"
    };
    for (size_t i = 0; i < sizeof(reserved) / sizeof(reserved[0]); i++) {
        if (_wcsicmp(clean_out, reserved[i]) == 0) {
            wcscpy_s(err_out, err_cap, L"Bu ad sistem tarafından ayrılmış.");
            return false;
        }
    }

    for (size_t i = 0; i < g_profiles.size(); i++) {
        if (static_cast<int>(i) == ignore_idx) continue;
        if (_wcsicmp(g_profiles[i].name, clean_out) == 0) {
            wcscpy_s(err_out, err_cap, L"Bu adda bir profil zaten var.");
            return false;
        }
    }
    return true;
}

struct NameModalState {
    const WCHAR *prompt_lbl;
    WCHAR err_msg[128];
    WCHAR result[64];
    int ignore_idx;
    bool accepted;
    bool done;
    HWND hwnd_edit;
    HBRUSH edit_brush;
    HFONT edit_font;
    int hover_btn;
    int press_btn;
    Gdiplus::RectF rc_ok;
    Gdiplus::RectF rc_cancel;
};

static void TryConfirmNameModal(HWND dlg, NameModalState *st)
{
    WCHAR raw_buf[128] = {};
    GetWindowTextW(st->hwnd_edit, raw_buf, 128);
    if (ValidateProfileName(raw_buf, st->ignore_idx, st->result, 64, st->err_msg, 128)) {
        st->accepted = true;
        st->done = true;
    } else {
        InvalidateRect(dlg, nullptr, FALSE);
        SetFocus(st->hwnd_edit);
    }
}

static LRESULT CALLBACK ModalEditSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
                                              UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
    NameModalState *st = reinterpret_cast<NameModalState *>(dwRefData);
    if (uMsg == WM_KEYDOWN && st) {
        if (wParam == VK_RETURN) {
            TryConfirmNameModal(GetParent(hWnd), st);
            return 0;
        }
        if (wParam == VK_ESCAPE) {
            st->accepted = false;
            st->done = true;
            return 0;
        }
    }
    if (uMsg == WM_CHAR && (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
        return 0;
    }
    if (uMsg == WM_NCDESTROY) {
        RemoveWindowSubclass(hWnd, ModalEditSubclassProc, uIdSubclass);
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

static LRESULT CALLBACK NameModalWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    NameModalState *st = reinterpret_cast<NameModalState *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_NCCREATE: {
        CREATESTRUCTW *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }

    case WM_CREATE: {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        if (st) {
            st->edit_brush = CreateSolidBrush(RGB(0x14, 0x17, 0x1E));
            st->edit_font = CreateFontW(-SI(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
            st->hwnd_edit = CreateWindowExW(0, L"EDIT", st->result,
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                SI(22), SI(48), SI(336), SI(24),
                hwnd, nullptr, g_hinst, nullptr);
            SendMessageW(st->hwnd_edit, WM_SETFONT, reinterpret_cast<WPARAM>(st->edit_font), TRUE);
            SendMessageW(st->hwnd_edit, EM_SETLIMITTEXT, 48, 0);
            SendMessageW(st->hwnd_edit, EM_SETSEL, 0, -1);
            SetWindowSubclass(st->hwnd_edit, ModalEditSubclassProc, 1, reinterpret_cast<DWORD_PTR>(st));
        }
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_CTLCOLOREDIT: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetTextColor(hdc, RGB(0xE6, 0xE8, 0xEE));
        SetBkColor(hdc, RGB(0x14, 0x17, 0x1E));
        return st ? reinterpret_cast<LRESULT>(st->edit_brush) : 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;

        HDC mdc = CreateCompatibleDC(hdc);
        HBITMAP mbmp = CreateCompatibleBitmap(hdc, w, h);
        HBITMAP obmp = static_cast<HBITMAP>(SelectObject(mdc, mbmp));

        {
            Gdiplus::Graphics g(mdc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
            g.Clear(CArgb(COL_CARD));

            Gdiplus::FontFamily ff_std(L"Segoe UI");
            float px_b = 10.5f * static_cast<float>(g_dpi) / 72.0f;
            float px_s = 9.5f * static_cast<float>(g_dpi) / 72.0f;
            Gdiplus::Font f_b(&ff_std, px_b, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
            Gdiplus::Font f_r(&ff_std, px_b, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
            Gdiplus::Font f_s(&ff_std, px_s, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);

            if (st) {
                Gdiplus::RectF lbl_rc(SF(18.0f), SF(14.0f), static_cast<float>(w) - SF(36.0f), SF(22.0f));
                DrawLabel(g, st->prompt_lbl, f_b, lbl_rc, CArgb(COL_TEXT));

                Gdiplus::RectF ed_frame(SF(16.0f), SF(42.0f), static_cast<float>(w) - SF(32.0f), SF(36.0f));
                FillRoundRect(g, ed_frame, SF(6.0f), CArgb(0xFF14171Eu));
                StrokeRoundRect(g, ed_frame, SF(6.0f),
                    st->err_msg[0] ? CArgb(COL_ERR) : CArgb(0xFF3A4254u), SF(1.2f));

                if (st->err_msg[0]) {
                    Gdiplus::RectF err_rc(SF(18.0f), SF(82.0f), static_cast<float>(w) - SF(36.0f), SF(20.0f));
                    DrawLabel(g, st->err_msg, f_s, err_rc, CArgb(COL_ERR));
                }

                float bw = SF(92.0f), bh = SF(32.0f);
                float by = static_cast<float>(h) - SF(16.0f) - bh;
                st->rc_ok = Gdiplus::RectF(static_cast<float>(w) - SF(16.0f) - bw, by, bw, bh);
                st->rc_cancel = Gdiplus::RectF(st->rc_ok.X - SF(10.0f) - bw, by, bw, bh);

                Gdiplus::Color c_bg = (st->hover_btn == 2) ? CArgb(0xFF2E3342u) : CArgb(0xFF252934u);
                FillRoundRect(g, st->rc_cancel, SF(6.0f), c_bg);
                StrokeRoundRect(g, st->rc_cancel, SF(6.0f), CArgb(COL_BORDER), SF(1.0f));
                DrawLabel(g, L"İptal", f_r, st->rc_cancel, CArgb(COL_TEXT),
                    Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);

                Gdiplus::Color o_bg = (st->hover_btn == 1) ? CArgb(0xFF34D36Eu) : CArgb(COL_ACCENT);
                FillRoundRect(g, st->rc_ok, SF(6.0f), o_bg);
                DrawLabel(g, L"Tamam", f_b, st->rc_ok, CArgb(0xFF07150Cu),
                    Gdiplus::StringAlignmentCenter, Gdiplus::StringAlignmentCenter);
            }
        }

        BitBlt(hdc, 0, 0, w, h, mdc, 0, 0, SRCCOPY);
        SelectObject(mdc, obmp);
        DeleteObject(mbmp);
        DeleteDC(mdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_MOUSEMOVE:
        if (st) {
            float mx = static_cast<float>(static_cast<short>(LOWORD(lParam)));
            float my = static_cast<float>(static_cast<short>(HIWORD(lParam)));
            int nh = st->rc_ok.Contains(mx, my) ? 1 : (st->rc_cancel.Contains(mx, my) ? 2 : 0);
            if (nh != st->hover_btn) {
                st->hover_btn = nh;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;

    case WM_LBUTTONDOWN:
        if (st) {
            float mx = static_cast<float>(static_cast<short>(LOWORD(lParam)));
            float my = static_cast<float>(static_cast<short>(HIWORD(lParam)));
            st->press_btn = st->rc_ok.Contains(mx, my) ? 1 : (st->rc_cancel.Contains(mx, my) ? 2 : 0);
        }
        return 0;

    case WM_LBUTTONUP:
        if (st) {
            float mx = static_cast<float>(static_cast<short>(LOWORD(lParam)));
            float my = static_cast<float>(static_cast<short>(HIWORD(lParam)));
            int up = st->rc_ok.Contains(mx, my) ? 1 : (st->rc_cancel.Contains(mx, my) ? 2 : 0);
            if (up == 1 && st->press_btn == 1) {
                TryConfirmNameModal(hwnd, st);
            } else if (up == 2 && st->press_btn == 2) {
                st->accepted = false;
                st->done = true;
            }
            st->press_btn = 0;
        }
        return 0;

    case WM_CLOSE:
        if (st) {
            st->accepted = false;
            st->done = true;
        }
        return 0;

    case WM_DESTROY:
        if (st) {
            if (st->edit_brush) { DeleteObject(st->edit_brush); st->edit_brush = nullptr; }
            if (st->edit_font) { DeleteObject(st->edit_font); st->edit_font = nullptr; }
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool PromptProfileNameModal(HWND owner, const WCHAR *caption, const WCHAR *prompt_lbl,
                                   const WCHAR *initial_text, int ignore_idx,
                                   WCHAR *out_name, size_t out_cap)
{
    static bool cls_registered = false;
    if (!cls_registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = NameModalWndProc;
        wc.hInstance = g_hinst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"JoypadNameModalClassV4";
        RegisterClassExW(&wc);
        cls_registered = true;
    }

    NameModalState st{};
    st.prompt_lbl = prompt_lbl;
    st.ignore_idx = ignore_idx;
    if (initial_text) wcscpy_s(st.result, 64, initial_text);

    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT rc = { 0, 0, SI(380), SI(158) };
    AdjustWindowRectExForDpi(&rc, style, FALSE, 0, g_dpi);
    int dlg_w = rc.right - rc.left;
    int dlg_h = rc.bottom - rc.top;

    RECT orc{};
    GetWindowRect(owner, &orc);
    int dx = orc.left + ((orc.right - orc.left) - dlg_w) / 2;
    int dy = orc.top + ((orc.bottom - orc.top) - dlg_h) / 2;

    g_modal_open = true;
    EnableWindow(owner, FALSE);
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"JoypadNameModalClassV4", caption, style,
        dx, dy, dlg_w, dlg_h, owner, nullptr, g_hinst, &st);
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);
    if (st.hwnd_edit) SetFocus(st.hwnd_edit);

    MSG m{};
    while (!st.done && GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && m.hwnd == dlg) {
            if (m.wParam == VK_RETURN) { TryConfirmNameModal(dlg, &st); continue; }
            if (m.wParam == VK_ESCAPE) { st.done = true; continue; }
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
        if (!IsWindow(dlg)) break;
    }

    EnableWindow(owner, TRUE);
    SetActiveWindow(owner);
    if (IsWindow(dlg)) DestroyWindow(dlg);
    g_modal_open = false;

    if (m.message == WM_QUIT) {
        PostQuitMessage(static_cast<int>(m.wParam));
        return false;
    }

    if (st.accepted) {
        wcscpy_s(out_name, out_cap, st.result);
        return true;
    }
    return false;
}

// ==================== PROFİL VE JOYSTICK MENÜLERİ ====================

static void DoProfileNew(HWND hwnd)
{
    WCHAR new_name[64] = {};
    if (!PromptProfileNameModal(hwnd, L"Yeni Profil", L"Yeni profil adı:", L"", -1, new_name, 64)) {
        return;
    }
    PlayerState &pl = g_players[g_sel_player];
    BOOL was_dirty = FALSE;
    EnterCriticalSection(&pl.cs);
    was_dirty = pl.dirty;
    LeaveCriticalSection(&pl.cs);
    if (was_dirty) {
        SavePlayerProfile(g_sel_player, true);
    }

    CONFIG snap{};
    EnterCriticalSection(&pl.cs);
    snap = pl.cfg;
    LeaveCriticalSection(&pl.cs);
    snap.game_exe[0] = L'\0';

    WCHAR npath[MAX_PATH];
    BuildProfileIniPath(new_name, npath, MAX_PATH);
    if (!SaveConfigToFile(&snap, npath)) {
        ShowToast(L"Yeni profil dosyası oluşturulamadı", TOAST_ERR, 4000);
        return;
    }

    int other = 1 - g_sel_player;
    WCHAR other_name[64] = L"Genel";
    if (!g_profiles.empty()) {
        int oi = ClampInt(g_players[other].profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
        wcscpy_s(other_name, 64, g_profiles[static_cast<size_t>(oi)].name);
    }
    if (g_sel_player == 0) ScanProfilesListAll(new_name, other_name);
    else ScanProfilesListAll(other_name, new_name);

    SwitchPlayerToProfileIndex(g_sel_player, pl.profile_idx, false);

    WCHAR msg[192];
    _snwprintf_s(msg, 192, _TRUNCATE, L"%s profili oluşturuldu", new_name);
    ShowToast(msg, TOAST_OK, 3500);
}

static void DoProfileRename(HWND hwnd)
{
    if (g_profiles.empty()) return;
    PlayerState &pl = g_players[g_sel_player];
    int cur_i = ClampInt(pl.profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
    WCHAR old_name[64];
    wcscpy_s(old_name, 64, g_profiles[static_cast<size_t>(cur_i)].name);

    WCHAR new_name[64] = {};
    if (!PromptProfileNameModal(hwnd, L"Yeniden Adlandır", L"Profil için yeni ad:",
                                old_name, cur_i, new_name, 64)) {
        return;
    }
    if (wcscmp(old_name, new_name) == 0) return;

    BOOL was_dirty = FALSE;
    EnterCriticalSection(&pl.cs);
    was_dirty = pl.dirty;
    LeaveCriticalSection(&pl.cs);
    if (was_dirty) {
        SavePlayerProfile(g_sel_player, true);
    }

    int other = 1 - g_sel_player;
    int other_i = ClampInt(g_players[other].profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
    WCHAR other_name[64];
    wcscpy_s(other_name, 64, (other_i == cur_i) ? new_name : g_profiles[static_cast<size_t>(other_i)].name);

    WCHAR old_path[MAX_PATH], new_path[MAX_PATH];
    BuildProfileIniPath(old_name, old_path, MAX_PATH);
    BuildProfileIniPath(new_name, new_path, MAX_PATH);
    if (!MoveFileW(old_path, new_path)) {
        ShowToast(L"Profil yeniden adlandırılamadı", TOAST_ERR, 4000);
        return;
    }

    if (g_sel_player == 0) ScanProfilesListAll(new_name, other_name);
    else ScanProfilesListAll(other_name, new_name);

    SaveAppSettings();
    InvalidateRect(hwnd, nullptr, FALSE);

    WCHAR msg[192];
    _snwprintf_s(msg, 192, _TRUNCATE, L"Profil '%s' olarak adlandırıldı", new_name);
    ShowToast(msg, TOAST_OK, 3500);
}

static void DoProfileDelete(HWND hwnd)
{
    if (g_profiles.size() <= 1) {
        ShowToast(L"Tek kalan profil silinemez", TOAST_WARN, 3500);
        return;
    }

    PlayerState &pl = g_players[g_sel_player];
    int cur_i = ClampInt(pl.profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
    WCHAR cur_name[64];
    wcscpy_s(cur_name, 64, g_profiles[static_cast<size_t>(cur_i)].name);

    WCHAR ask[192];
    _snwprintf_s(ask, 192, _TRUNCATE, L"'%s' profili silinsin mi?", cur_name);
    g_modal_open = true;
    int res = MessageBoxW(hwnd, ask, L"Profili Sil", MB_YESNO | MB_ICONQUESTION);
    g_modal_open = false;
    if (res != IDYES) return;

    int other = 1 - g_sel_player;
    int other_i = ClampInt(g_players[other].profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
    bool other_same = (other_i == cur_i);
    WCHAR other_name[64];
    wcscpy_s(other_name, 64, other_same ? L"Genel" : g_profiles[static_cast<size_t>(other_i)].name);

    WCHAR del_path[MAX_PATH];
    BuildProfileIniPath(cur_name, del_path, MAX_PATH);
    DeleteFileW(del_path);

    EnterCriticalSection(&pl.cs);
    pl.dirty = FALSE;
    LeaveCriticalSection(&pl.cs);
    if (other_same) {
        EnterCriticalSection(&g_players[other].cs);
        g_players[other].dirty = FALSE;
        LeaveCriticalSection(&g_players[other].cs);
    }

    if (g_sel_player == 0) ScanProfilesListAll(L"Genel", other_name);
    else ScanProfilesListAll(other_name, L"Genel");

    SwitchPlayerToProfileIndex(g_sel_player, pl.profile_idx, false);
    if (other_same) {
        SwitchPlayerToProfileIndex(other, g_players[other].profile_idx, false);
    }
    ShowToast(L"Profil silindi", TOAST_INFO, 3500);
}

static void DoProfilePickGame(HWND hwnd)
{
    if (g_profiles.empty()) return;
    WCHAR file_buf[MAX_PATH] = {};

    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = L"Oyun Çalıştırılabilir Dosyası (*.exe)\0*.exe\0\0";
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Bu Profil İçin Oyun Seç";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;

    g_modal_open = true;
    BOOL picked = GetOpenFileNameW(&ofn);
    g_modal_open = false;
    if (!picked || !file_buf[0]) return;

    const WCHAR *slash = wcsrchr(file_buf, L'\\');
    const WCHAR *exe_only = slash ? (slash + 1) : file_buf;
    if (!exe_only[0]) return;

    PlayerState &pl = g_players[g_sel_player];
    EnterCriticalSection(&pl.cs);
    wcscpy_s(pl.cfg.game_exe, MAX_PATH, exe_only);
    LeaveCriticalSection(&pl.cs);

    int cur_i = ClampInt(pl.profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
    wcscpy_s(g_profiles[static_cast<size_t>(cur_i)].game_exe, MAX_PATH, exe_only);
    SavePlayerProfile(g_sel_player, true);

    WCHAR msg[192];
    _snwprintf_s(msg, 192, _TRUNCATE, L"Oyun seçildi: %s", exe_only);
    ShowToast(msg, TOAST_OK, 4000);
}

static void ShowProfilePopupMenu(HWND hwnd)
{
    CancelInteractiveModes(false);
    WCHAR keep0[64] = L"Genel";
    WCHAR keep1[64] = L"Genel";
    if (!g_profiles.empty()) {
        int i0 = ClampInt(g_players[0].profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
        int i1 = ClampInt(g_players[1].profile_idx, 0, static_cast<int>(g_profiles.size()) - 1);
        wcscpy_s(keep0, 64, g_profiles[static_cast<size_t>(i0)].name);
        wcscpy_s(keep1, 64, g_profiles[static_cast<size_t>(i1)].name);
    }
    ScanProfilesListAll(keep0, keep1);

    PlayerState &pl = g_players[g_sel_player];
    HMENU hmenu = CreatePopupMenu();
    if (!hmenu) return;

    constexpr UINT IDM_PROF_BASE   = 1000;
    constexpr UINT IDM_PROF_NEW    = 2001;
    constexpr UINT IDM_PROF_RENAME = 2002;
    constexpr UINT IDM_PROF_DELETE = 2003;
    constexpr UINT IDM_PROF_GAME   = 2004;

    for (size_t i = 0; i < g_profiles.size() && i < 500; i++) {
        WCHAR item_txt[260];
        if (g_profiles[i].game_exe[0]) {
            _snwprintf_s(item_txt, 260, _TRUNCATE, L"%s  (%s)", g_profiles[i].name, g_profiles[i].game_exe);
        } else {
            wcscpy_s(item_txt, 260, g_profiles[i].name);
        }
        UINT flags = MF_STRING | ((static_cast<int>(i) == pl.profile_idx) ? MF_CHECKED : 0u);
        AppendMenuW(hmenu, flags, IDM_PROF_BASE + static_cast<UINT>(i), item_txt);
    }

    AppendMenuW(hmenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hmenu, MF_STRING, IDM_PROF_NEW, L"Yeni profil…");
    AppendMenuW(hmenu, MF_STRING, IDM_PROF_RENAME, L"Yeniden adlandır…");
    AppendMenuW(hmenu, MF_STRING | (g_profiles.size() <= 1 ? MF_GRAYED : 0u), IDM_PROF_DELETE, L"Sil");
    AppendMenuW(hmenu, MF_STRING, IDM_PROF_GAME, L"Bu profil için oyun seç…");

    POINT pt = {
        static_cast<LONG>(g_profile_pill_rect.X),
        static_cast<LONG>(g_profile_pill_rect.GetBottom() + SF(3.0f))
    };
    ClientToScreen(hwnd, &pt);

    g_modal_open = true;
    UINT cmd = static_cast<UINT>(TrackPopupMenu(hmenu,
        TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON,
        pt.x, pt.y, 0, hwnd, nullptr));
    g_modal_open = false;
    DestroyMenu(hmenu);

    if (cmd >= IDM_PROF_BASE && cmd < IDM_PROF_BASE + g_profiles.size()) {
        int picked_idx = static_cast<int>(cmd - IDM_PROF_BASE);
        if (picked_idx != pl.profile_idx) {
            SwitchPlayerToProfileIndex(g_sel_player, picked_idx, true);
        }
    } else if (cmd == IDM_PROF_NEW) {
        DoProfileNew(hwnd);
    } else if (cmd == IDM_PROF_RENAME) {
        DoProfileRename(hwnd);
    } else if (cmd == IDM_PROF_DELETE) {
        DoProfileDelete(hwnd);
    } else if (cmd == IDM_PROF_GAME) {
        DoProfilePickGame(hwnd);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

// WinMM joystick id seçici açılır menüsü (joyGetDevCapsW szPname + id + "Yok")
static void ShowJoystickPopupMenu(HWND hwnd)
{
    CancelInteractiveModes(false);
    PlayerState &pl = g_players[g_sel_player];
    const int other_idx = 1 - g_sel_player;
    int other_joy = static_cast<int>(InterlockedCompareExchange(&g_players[other_idx].active_joy_id_atomic, 0, 0));

    int cur_id = -1;
    int pref_id = -1;
    bool exp_none = false;
    EnterCriticalSection(&pl.cs);
    cur_id = pl.joy_id;
    pref_id = pl.preferred_joy_id;
    exp_none = pl.joy_explicit_none;
    LeaveCriticalSection(&pl.cs);

    HMENU hmenu = CreatePopupMenu();
    if (!hmenu) return;

    constexpr UINT IDM_JOY_NONE   = 3000;
    constexpr UINT IDM_JOY_AUTO   = 3001;
    constexpr UINT IDM_JOY_RESCAN = 3002;
    constexpr UINT IDM_JOY_BASE   = 3100;

    AppendMenuW(hmenu, MF_STRING | (exp_none ? MF_CHECKED : 0u), IDM_JOY_NONE, L"Yok");
    AppendMenuW(hmenu, MF_STRING | ((!exp_none && pref_id < 0) ? MF_CHECKED : 0u),
        IDM_JOY_AUTO, L"Otomatik (ilk boş kol)");
    AppendMenuW(hmenu, MF_SEPARATOR, 0, nullptr);

    int found_any = 0;
    for (int id = 0; id < 16; id++) {
        JOYCAPSW jcaps{};
        if (ProbeJoystickId(id, &jcaps)) {
            found_any++;
            WCHAR item_lbl[160];
            if (id == other_joy) {
                _snwprintf_s(item_lbl, 160, _TRUNCATE, L"#%d: %s  (Oyuncu %d'de)",
                    id, jcaps.szPname, other_idx + 1);
            } else {
                _snwprintf_s(item_lbl, 160, _TRUNCATE, L"#%d: %s", id, jcaps.szPname);
            }
            bool checked = (!exp_none) && ((pref_id == id) || (pref_id < 0 && cur_id == id));
            AppendMenuW(hmenu, MF_STRING | (checked ? MF_CHECKED : 0u),
                IDM_JOY_BASE + static_cast<UINT>(id), item_lbl);
        }
    }
    if (found_any == 0) {
        AppendMenuW(hmenu, MF_STRING | MF_GRAYED, 0, L"(Bağlı joystick bulunamadı)");
    }

    AppendMenuW(hmenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hmenu, MF_STRING, IDM_JOY_RESCAN, L"Yeniden tara");

    POINT pt = {
        static_cast<LONG>(g_joy_pill_rect.X),
        static_cast<LONG>(g_joy_pill_rect.GetBottom() + SF(3.0f))
    };
    ClientToScreen(hwnd, &pt);

    g_modal_open = true;
    UINT cmd = static_cast<UINT>(TrackPopupMenu(hmenu,
        TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON,
        pt.x, pt.y, 0, hwnd, nullptr));
    g_modal_open = false;
    DestroyMenu(hmenu);

    if (cmd == IDM_JOY_NONE) {
        InterlockedExchange(&pl.active_joy_id_atomic, -1);
        EnterCriticalSection(&pl.cs);
        pl.preferred_joy_id = -1;
        pl.joy_explicit_none = true;
        pl.joy_had_conn = FALSE;
        pl.joy_disconnected = FALSE;
        LeaveCriticalSection(&pl.cs);
        InterlockedExchange(&pl.rescan_req, 1);
        SaveAppSettings();
        ShowToast(L"Joystick 'Yok' olarak ayarlandı", TOAST_INFO, 2500);
    } else if (cmd == IDM_JOY_AUTO) {
        EnterCriticalSection(&pl.cs);
        pl.preferred_joy_id = -1;
        pl.joy_explicit_none = false;
        pl.joy_disconnected = FALSE;
        LeaveCriticalSection(&pl.cs);
        InterlockedExchange(&pl.rescan_req, 1);
        SaveAppSettings();
        ShowToast(L"Otomatik kol seçimi etkin", TOAST_INFO, 2500);
    } else if (cmd == IDM_JOY_RESCAN) {
        EnterCriticalSection(&pl.cs);
        pl.joy_explicit_none = false;
        LeaveCriticalSection(&pl.cs);
        InterlockedExchange(&pl.rescan_req, 1);
        ShowToast(L"Joystick yeniden taranıyor…", TOAST_INFO, 2200);
    } else if (cmd >= IDM_JOY_BASE && cmd < IDM_JOY_BASE + 16u) {
        int picked_id = static_cast<int>(cmd - IDM_JOY_BASE);
        // Diğer oyuncu bu kolu kullanıyorsa diğerini boşa çıkar
        if (other_joy == picked_id) {
            InterlockedExchange(&g_players[other_idx].active_joy_id_atomic, -1);
            EnterCriticalSection(&g_players[other_idx].cs);
            g_players[other_idx].preferred_joy_id = -1;
            g_players[other_idx].joy_id = -1;
            g_players[other_idx].joy_ok = FALSE;
            g_players[other_idx].joy_disconnected = FALSE;
            LeaveCriticalSection(&g_players[other_idx].cs);
            InterlockedExchange(&g_players[other_idx].rescan_req, 1);
        }
        if (g_sel_player == 1 && !g_p2_enabled) {
            SetPlayer2Enabled(true, false);
        }
        EnterCriticalSection(&pl.cs);
        pl.preferred_joy_id = picked_id;
        pl.joy_explicit_none = false;
        pl.joy_disconnected = FALSE;
        LeaveCriticalSection(&pl.cs);
        InterlockedExchange(&pl.rescan_req, 1);
        SaveAppSettings();

        WCHAR msg[128];
        _snwprintf_s(msg, 128, _TRUNCATE, L"Oyuncu %d → Kol #%d seçildi", g_sel_player + 1, picked_id);
        ShowToast(msg, TOAST_OK, 3000);
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void UpdateSliderFromMouse(int idx, float mx)
{
    if (idx < 0 || idx >= SLIDER_COUNT) return;
    const Gdiplus::RectF &r = g_slider_rect[idx];
    if (r.Width <= 1.0f) return;
    const float t = ClampF((mx - r.X) / r.Width, 0.0f, 1.0f);
    const int lo = g_slider_defs[idx].min_val;
    const int hi = g_slider_defs[idx].max_val;
    const int val = ClampInt(lo + static_cast<int>(t * static_cast<float>(hi - lo) + 0.5f), lo, hi);

    PlayerState &pl = g_players[g_sel_player];
    bool changed = false;
    EnterCriticalSection(&pl.cs);
    int *field = SliderField(&pl.cfg, idx);
    if (*field != val) {
        *field = val;
        pl.dirty = TRUE;
        changed = true;
    }
    LeaveCriticalSection(&pl.cs);
    if (idx == 4 && val > 0) {
        g_last_magnet_deg[g_sel_player] = val;
    }
    if (changed) {
        UpdateWindowTitle();
        UpdateTimerRate(true);
        if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
    }
}

static void CycleAxisMap(int idx, int delta)
{
    if (idx < 0 || idx >= AXIS_COUNT) return;
    CancelInteractiveModes(false);
    const int order[5] = { 0, 1, 2, 3, -1 };
    PlayerState &pl = g_players[g_sel_player];
    EnterCriticalSection(&pl.cs);
    int cur = pl.cfg.axis_map[idx];
    int pos = 4;
    for (int k = 0; k < 5; k++) {
        if (order[k] == cur) { pos = k; break; }
    }
    pos = (pos + delta + 5) % 5;
    pl.cfg.axis_map[idx] = order[pos];
    pl.dirty = TRUE;
    LeaveCriticalSection(&pl.cs);
    UpdateWindowTitle();
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void ActivateHit(HWND hwnd, HitKey hk)
{
    PlayerState &pl = g_players[g_sel_player];

    switch (hk.type) {
    case HIT_PLAYER_TAB:
        if ((hk.index == 0 || hk.index == 1) && hk.index != g_sel_player) {
            CancelInteractiveModes(false);
            g_sel_player = hk.index;
            CONFIG snap{};
            EnterCriticalSection(&g_players[g_sel_player].cs);
            snap = g_players[g_sel_player].cfg;
            LeaveCriticalSection(&g_players[g_sel_player].cs);
            SyncAnimImmediate(snap);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;

    case HIT_P2_ENABLE_TOGGLE:
        SetPlayer2Enabled(!g_p2_enabled, true);
        break;

    case HIT_JOY_MENU:
        ShowJoystickPopupMenu(hwnd);
        break;

    case HIT_TOGGLE_PAD:
        RefreshKurulum();
        if (g_kurulum.aygit_sayisi == 0) {
            g_active_tab = 2;
            ShowToast(L"Önce sürücüyü kur (Uygulama sekmesi)", TOAST_WARN, 4500);
            InvalidateRect(hwnd, nullptr, FALSE);
            break;
        }
        ToggleVirtualPad(g_sel_player);
        OnUiTimer();
        break;

    case HIT_PROFILE_MENU:
        ShowProfilePopupMenu(hwnd);
        break;

    case HIT_AUTO_PROFILE_TOGGLE:
        g_auto_profile = g_auto_profile ? 0 : 1;
        SaveAppSettings();
        UpdateTimerRate(true);
        InvalidateRect(hwnd, nullptr, FALSE);
        break;

    case HIT_REFRESH_JOY:
        EnterCriticalSection(&pl.cs);
        pl.joy_explicit_none = false;
        LeaveCriticalSection(&pl.cs);
        InterlockedExchange(&pl.rescan_req, 1);
        ShowToast(L"Joystick yeniden taranıyor…", TOAST_INFO, 2200);
        break;

    case HIT_PREVIEW_BTN:
    case HIT_ROW_ASSIGN:
        StartButtonCapture(hk.index);
        break;

    case HIT_ROW_CLEAR:
        if (hk.index >= 0 && hk.index < UI_BTN_ROWS) {
            CancelInteractiveModes(false);
            bool cleared = false;
            EnterCriticalSection(&pl.cs);
            if (hk.index == BTN_IDX_PRECISION) {
                if (pl.cfg.precision_btn != 0) {
                    pl.cfg.precision_btn = 0;
                    pl.dirty = TRUE;
                    cleared = true;
                }
            } else if (pl.cfg.btn_map[hk.index] != 0) {
                pl.cfg.btn_map[hk.index] = 0;
                pl.dirty = TRUE;
                cleared = true;
            }
            LeaveCriticalSection(&pl.cs);
            if (cleared) {
                UpdateWindowTitle();
                if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
            }
        }
        break;

    case HIT_PRESS_CNT_RESET:
        ResetPressCounter();
        break;

    case HIT_COMBO_GUIDE_TOGGLE:
        EnterCriticalSection(&pl.cs);
        pl.cfg.combo_guide = pl.cfg.combo_guide ? 0 : 1;
        pl.dirty = TRUE;
        LeaveCriticalSection(&pl.cs);
        UpdateWindowTitle();
        UpdateTimerRate(true);
        InvalidateRect(hwnd, nullptr, FALSE);
        break;

    case HIT_CALIB_START:
        StartCalibrationWizard();
        break;

    case HIT_CALIB_RESET:
        ResetCalibration();
        break;

    case HIT_CALIB_APPLY:
        ApplyCalibrationWizard();
        break;

    case HIT_CALIB_CANCEL:
        CancelInteractiveModes(true);
        break;

    case HIT_AUTO_DZ_BTN:
        ToggleAutoDeadzone();
        break;

    case HIT_TRAIL_RESET:
        ResetStickTrail(hk.index);
        break;

    case HIT_TAB:
        if (hk.index >= 0 && hk.index <= 2) {
            g_active_tab = hk.index;
            if (hk.index == 2) RefreshKurulum();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;

    case HIT_AXIS_CYCLE:
        CycleAxisMap(hk.index, 1);
        break;

    case HIT_AXIS_INV:
        if (hk.index >= 0 && hk.index < AXIS_COUNT) {
            EnterCriticalSection(&pl.cs);
            pl.cfg.axis_inv[hk.index] = pl.cfg.axis_inv[hk.index] ? 0 : 1;
            pl.dirty = TRUE;
            LeaveCriticalSection(&pl.cs);
            UpdateWindowTitle();
            UpdateTimerRate(true);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;

    case HIT_AXIS_DETECT:
        StartAxisDetect(hk.index);
        break;

    case HIT_MAGNET_TOGGLE: {
        EnterCriticalSection(&pl.cs);
        if (pl.cfg.magnet_deg > 0) {
            g_last_magnet_deg[g_sel_player] = pl.cfg.magnet_deg;
            pl.cfg.magnet_deg = 0;
        } else {
            int restore = (g_last_magnet_deg[g_sel_player] > 0) ? g_last_magnet_deg[g_sel_player] : 6;
            pl.cfg.magnet_deg = ClampInt(restore, 1, 15);
        }
        pl.dirty = TRUE;
        LeaveCriticalSection(&pl.cs);
        UpdateWindowTitle();
        UpdateTimerRate(true);
        InvalidateRect(hwnd, nullptr, FALSE);
        break;
    }

    case HIT_CIRC_DZ_TOGGLE:
        EnterCriticalSection(&pl.cs);
        pl.cfg.circular_dz = pl.cfg.circular_dz ? 0 : 1;
        pl.dirty = TRUE;
        LeaveCriticalSection(&pl.cs);
        UpdateWindowTitle();
        UpdateTimerRate(true);
        InvalidateRect(hwnd, nullptr, FALSE);
        break;

    case HIT_POV_TOGGLE:
        EnterCriticalSection(&pl.cs);
        pl.cfg.pov_dpad = pl.cfg.pov_dpad ? 0 : 1;
        pl.dirty = TRUE;
        LeaveCriticalSection(&pl.cs);
        UpdateWindowTitle();
        UpdateTimerRate(true);
        InvalidateRect(hwnd, nullptr, FALSE);
        break;

    case HIT_POLL_RATE: {
        int new_pms = SanitizePollMs(hk.index);
        bool changed = false;
        EnterCriticalSection(&pl.cs);
        if (pl.cfg.poll_ms != new_pms) {
            pl.cfg.poll_ms = new_pms;
            pl.dirty = TRUE;
            changed = true;
        }
        LeaveCriticalSection(&pl.cs);
        if (changed) {
            UpdateWindowTitle();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;
    }

    case HIT_BTN_DEFAULT:
        DoDefaultAction(hwnd);
        break;

    case HIT_APP_DRIVER:
        AppInstallDriver(hwnd);
        break;

    case HIT_APP_REMOVE:
        AppRemoveDriver(hwnd);
        break;

    case HIT_APP_SHORTCUT:
        AppToggleShortcut(hk.index);
        break;

    case HIT_APP_INSTALL_APP:
        AppInstallApp(hwnd);
        break;

    case HIT_APP_ADD_PAD:
        AppAddPad(hwnd);
        break;

    case HIT_APP_OPEN_DATA:
        ShellExecuteW(hwnd, L"open", g_data_dir, nullptr, nullptr, SW_SHOWNORMAL);
        break;

    case HIT_BTN_SAVE:
        DoSaveAction();
        break;

    default:
        break;
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE: {
        g_hwnd = hwnd;
        UINT dpi = GetDpiForWindow(hwnd);
        if (dpi > 0) g_dpi = dpi;
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        SetTimer(hwnd, IDT_UI_TIMER, 30u, nullptr);
        SetTimer(hwnd, IDT_PROFILE_TIMER, 1000u, nullptr);
        g_hotkey_ok = RegisterHotKey(hwnd, IDH_TOGGLE_PAD, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'J');
        if (!g_hotkey_ok) {
            ShowToast(L"Ctrl+Alt+J başka bir programda kullanılıyor", TOAST_WARN, 5000);
        }
        return 0;
    }

    case WM_HOTKEY:
        if (wParam == IDH_TOGGLE_PAD) {
            ToggleBothVirtualPads();
            OnUiTimer();
        }
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_SIZE:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = reinterpret_cast<MINMAXINFO *>(lParam);
        DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
        DWORD ex_style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
        RECT rc = { 0, 0, SI(960), SI(640) };
        AdjustWindowRectExForDpi(&rc, style, FALSE, ex_style, g_dpi);
        mmi->ptMinTrackSize.x = rc.right - rc.left;
        mmi->ptMinTrackSize.y = rc.bottom - rc.top;
        return 0;
    }

    case WM_DPICHANGED: {
        g_dpi = HIWORD(wParam);
        const RECT *suggested = reinterpret_cast<const RECT *>(lParam);
        if (suggested) {
            SetWindowPos(hwnd, nullptr,
                suggested->left, suggested->top,
                suggested->right - suggested->left,
                suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        RenderFrame(hdc, rc.right - rc.left, rc.bottom - rc.top);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_TIMER:
        if (wParam == IDT_UI_TIMER) {
            OnUiTimer();
        } else if (wParam == IDT_PROFILE_TIMER) {
            OnProfileAutoSwitchTimer();
        }
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            SetCursor(LoadCursorW(nullptr, (g_hover.type != HIT_NONE || g_dragging_dz) ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        break;

    case WM_MOUSEMOVE: {
        float mx = static_cast<float>(static_cast<short>(LOWORD(lParam)));
        float my = static_cast<float>(static_cast<short>(HIWORD(lParam)));
        if (!g_tracking_mouse) {
            TRACKMOUSEEVENT tme{};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            if (TrackMouseEvent(&tme)) g_tracking_mouse = true;
        }
        if (g_dragging_dz) {
            UpdateSliderFromMouse(g_drag_slider, mx);
            return 0;
        }
        HitKey nh = HitTestPoint(mx, my);
        if (nh != g_hover) {
            g_hover = nh;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        g_tracking_mouse = false;
        if (g_hover.type != HIT_NONE) {
            g_hover = HitKey{};
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        float mx = static_cast<float>(static_cast<short>(LOWORD(lParam)));
        float my = static_cast<float>(static_cast<short>(HIWORD(lParam)));
        HitKey hk = HitTestPoint(mx, my);
        g_hover = hk;
        if (hk.type == HIT_SLIDER_DZ) {
            CancelInteractiveModes(false);
            g_dragging_dz = true;
            g_drag_slider = hk.index;
            g_pressed = hk;
            SetCapture(hwnd);
            UpdateSliderFromMouse(g_drag_slider, mx);
            return 0;
        }
        if (hk.type != HIT_NONE) {
            g_pressed = hk;
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        float mx = static_cast<float>(static_cast<short>(LOWORD(lParam)));
        float my = static_cast<float>(static_cast<short>(HIWORD(lParam)));
        bool was_drag = g_dragging_dz;
        HitKey was_pressed = g_pressed;
        g_dragging_dz = false;
        g_pressed = HitKey{};
        if (GetCapture() == hwnd) ReleaseCapture();

        HitKey up_hit = HitTestPoint(mx, my);
        g_hover = up_hit;
        if (!was_drag && was_pressed.type != HIT_NONE && up_hit == was_pressed) {
            ActivateHit(hwnd, up_hit);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    case WM_RBUTTONUP: {
        float mx = static_cast<float>(static_cast<short>(LOWORD(lParam)));
        float my = static_cast<float>(static_cast<short>(HIWORD(lParam)));
        HitKey hk = HitTestPoint(mx, my);
        if (hk.type == HIT_AXIS_CYCLE) {
            CycleAxisMap(hk.index, -1);
        }
        return 0;
    }

    case WM_CAPTURECHANGED:
        g_dragging_dz = false;
        g_pressed = HitKey{};
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_MOUSEWHEEL: {
        POINT pt = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
        ScreenToClient(hwnd, &pt);
        float mx = static_cast<float>(pt.x);
        float my = static_cast<float>(pt.y);
        if (g_right_card_rect.Contains(mx, my)) {
            int zdelta = GET_WHEEL_DELTA_WPARAM(wParam);
            float step = -static_cast<float>(zdelta) / 120.0f * SF(36.0f);
            if (g_active_tab == 0 && g_max_scroll_btns > 0.0f) {
                g_scroll_btns = ClampF(g_scroll_btns + step, 0.0f, g_max_scroll_btns);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_active_tab == 1 && g_max_scroll_sticks > 0.0f) {
                g_scroll_sticks = ClampF(g_scroll_sticks + step, 0.0f, g_max_scroll_sticks);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_active_tab == 2 && g_max_scroll_app > 0.0f) {
                g_scroll_app = ClampF(g_scroll_app + step, 0.0f, g_max_scroll_app);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    }

    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            CancelInteractiveModes(true);
            return 0;
        }
        if (wParam == 'S' && (GetKeyState(VK_CONTROL) & 0x8000) != 0 && (lParam & 0x40000000) == 0) {
            DoSaveAction();
            return 0;
        }
        break;

    case WM_CLOSE:
        if (AnyPlayerDirty()) {
            int res = MessageBoxW(hwnd, L"Kaydedilmemiş değişiklikler var. Kaydedilsin mi?",
                                  L"Çıkış", MB_YESNOCANCEL | MB_ICONQUESTION);
            if (res == IDCANCEL) return 0;
            if (res == IDYES) {
                for (int p = 0; p < PLAYER_COUNT; p++) {
                    BOOL p_dirty = FALSE;
                    EnterCriticalSection(&g_players[p].cs);
                    p_dirty = g_players[p].dirty;
                    LeaveCriticalSection(&g_players[p].cs);
                    if (p_dirty && !SavePlayerProfile(p, true)) {
                        MessageBoxW(hwnd, L"Ayarlar kaydedilemedi.", L"Hata", MB_ICONERROR);
                        return 0;
                    }
                }
            }
        }
        SaveAppSettings();
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        if (g_hotkey_ok) {
            UnregisterHotKey(hwnd, IDH_TOGGLE_PAD);
            g_hotkey_ok = FALSE;
        }
        KillTimer(hwnd, IDT_PROFILE_TIMER);
        KillTimer(hwnd, IDT_UI_TIMER);
        FreeBackBuffer();
        g_hwnd = nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    g_hinst = hInstance;

    // Yönetici olarak çağrıldıysa (--kur / --kaldir) pencere açmadan işi yap ve çık.
    {
        int argc = 0;
        LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argv && Kurulum_YoneticiKomutuMu(argc, argv)) {
            int rc = Kurulum_YoneticiAna(argc, argv);
            LocalFree(argv);
            return rc;
        }
        if (argv && Kurulum_UygulamaKaldirmaMi(argc, argv)) {  // Ayarlar > Uygulamalar > Kaldır
            LocalFree(argv);
            return Kurulum_UygulamayiKaldirAna();
        }
        if (argv) LocalFree(argv);
    }

    // Tek kopya: ikinci açılış var olan pencereyi öne getirir (iki kopya aynı sanal kolu açamaz).
    g_tek_kopya = CreateMutexW(nullptr, FALSE, L"Local\\JoypadUygulamasi");
    if (g_tek_kopya && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND w = FindWindowW(L"JoypadPencere", nullptr);
        if (w) {
            if (IsIconic(w)) ShowWindow(w, SW_RESTORE);
            SetForegroundWindow(w);
        }
        CloseHandle(g_tek_kopya);
        return 0;
    }

    QueryPerformanceFrequency(&g_qpc_freq);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    Gdiplus::GdiplusStartupInput gsi;
    ULONG_PTR gdiplus_token = 0;
    if (Gdiplus::GdiplusStartup(&gdiplus_token, &gsi, nullptr) != Gdiplus::Ok) {
        return 1;
    }

    HDC screen_dc = GetDC(nullptr);
    if (screen_dc) {
        g_dpi = static_cast<UINT>(GetDeviceCaps(screen_dc, LOGPIXELSX));
        ReleaseDC(nullptr, screen_dc);
    }

    InitializeCriticalSection(&g_toast_cs);
    for (int p = 0; p < PLAYER_COUNT; p++) {
        g_players[p].player_idx = p;
        InitializeCriticalSection(&g_players[p].cs);
    }

    InitAppPaths();
    InitProfilesAndLoad();
    RefreshKurulum();
    if (g_kurulum.aygit_sayisi == 0) g_active_tab = 2;  // sürücü yoksa kur kartı ilk görünsün
    SyncAnimImmediate(g_players[0].cfg);

    g_stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    for (int p = 0; p < PLAYER_COUNT; p++) {
        g_players[p].thread = CreateThread(nullptr, 0, FeederThread, &g_players[p], 0, nullptr);
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"JoypadPencere";
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    RegisterClassExW(&wc);

    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rc = { 0, 0, SI(1120), SI(730) };
    AdjustWindowRectExForDpi(&rc, style, FALSE, 0, g_dpi);

    RECT work = { 0, 0, 1920, 1080 };
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int winW = (std::min)(static_cast<int>(rc.right - rc.left), static_cast<int>(work.right - work.left));
    const int winH = (std::min)(static_cast<int>(rc.bottom - rc.top), static_cast<int>(work.bottom - work.top));
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Joypad", style,
        work.left + ((work.right - work.left) - winW) / 2, work.top + ((work.bottom - work.top) - winH) / 2, winW, winH,
        nullptr, nullptr, hInstance, nullptr);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    // Kapanışta iki iş parçacığı da durdurulur, iki sanal kola nötr gönderilip kapatılır
    if (g_stop_event) SetEvent(g_stop_event);
    for (int p = 0; p < PLAYER_COUNT; p++) {
        if (g_players[p].thread) {
            WaitForSingleObject(g_players[p].thread, 2500);
            CloseHandle(g_players[p].thread);
            g_players[p].thread = nullptr;
        }
    }
    if (g_stop_event) {
        CloseHandle(g_stop_event);
        g_stop_event = nullptr;
    }

    for (int p = 0; p < PLAYER_COUNT; p++) {
        EnterCriticalSection(&g_players[p].cs);
        if (g_players[p].pad != INVALID_HANDLE_VALUE) {
            JOYPAD_REPORT zero{};
            DWORD ret = 0;
            DeviceIoControl(g_players[p].pad, IOCTL_JOYPAD_SET_REPORT, &zero, sizeof(zero), nullptr, 0, &ret, nullptr);
            CloseHandle(g_players[p].pad);
            g_players[p].pad = INVALID_HANDLE_VALUE;
        }
        for (int b = 0; b < 32; b++) {
            g_players[p].press_times_ms[b].clear();
            g_players[p].press_times_ms[b].shrink_to_fit();
        }
        for (int s = 0; s < 2; s++) {
            g_players[p].trail[s].clear();
            g_players[p].trail[s].shrink_to_fit();
        }
        LeaveCriticalSection(&g_players[p].cs);
        DeleteCriticalSection(&g_players[p].cs);
    }
    DeleteCriticalSection(&g_toast_cs);

    FreeBackBuffer();
    g_hits.clear();
    g_hits.shrink_to_fit();
    g_profiles.clear();
    g_profiles.shrink_to_fit();

    Gdiplus::GdiplusShutdown(gdiplus_token);
    if (g_tek_kopya) CloseHandle(g_tek_kopya);
    return static_cast<int>(msg.wParam);
}
