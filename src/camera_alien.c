/*
 * CameraAlien: gamepad camera for Alien: Isolation (Steam AI.exe, 32-bit). MIT license.
 * https://github.com/sidnei-almeida/alien-isolation-cameraalien
 *
 * 1. Inertia. The player camera keeps a target angle (moved by the stick) and a visible angle that chases it once
 *    per frame: visible += d * |d|^(1 - movement_damping), d = target - visible (AI.exe 0x42E340..0x42E3C3,
 *    movement_damping read from [cam+0xD4], 0.75 in normal play). That chase is why the view keeps drifting after
 *    you let go of the stick. We scale the exponent by [Camera] Inercia: 1 = stock, 0 = the view stops with the stick.
 * 2. Quick turn. The QuickTurn mod (separate) recognises the gesture and keeps B from opening the inventory. It then
 *    pushes the camera input to full while the real right stick rests, but the camera turns at most ~170 deg/s at
 *    full stick, so 180 deg takes over a second. We spot that push and turn the target yaw ourselves, 180 deg in
 *    [GiroRapido] DuracaoMs with an eased curve, keep Amanda still while turning, hand the real left stick back to
 *    the game right at the end (QuickTurn would block it for ~650 ms) and accept the next turn after IntervaloMs
 *    once QuickTurn's push has stopped.
 * 3. Deadzone (optional). The camera input arrives already deadzoned: magnitude = (r - 0.31) / 0.69 (measured).
 *    [Analogico] CorrigirZonaMorta re-maps it to our own, smaller deadzone.
 * 4. Cinematic smoothing (optional). [Cinematico] smooths the camera input (the turn SPEED, not the angle), like a
 *    fluid-head tripod: the view eases into a pan and out of it, with no rubberband tail.
 *
 * Every patch site is checked byte for byte before it is touched; on any mismatch that part stays stock.
 * The ini is re-read while the game runs (checked every 250 ms).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define CAMALIEN_VERSION "1.1.0-dev"
#define IMAGE_BASE 0x400000u
#define VA_SMOOTH 0x42E353u /* movss xmm1,[1.0] ; subss xmm1,[esi+0xD4] ; movss [esp+1C],xmm1 ; call powf */
#define VA_INPUT 0x42D200u  /* camera vfunc 15: void __thiscall(float dt, Input *in) */

static uint8_t *g_base;
static char g_dir[MAX_PATH], g_ini[MAX_PATH + 32], g_log[MAX_PATH + 32];

/* read by the trampolines (absolute addresses baked into machine code) */
static volatile float g_one = 1.0f;
static volatile float g_inertia = 1.0f;
static volatile uint32_t g_cam_smooth;

static volatile LONG g_enabled = 1, g_diag = 0;
static volatile LONG g_log_level = 1;
/* right stick deadzone remap (v0.2) */
static volatile LONG g_dz_fix = 0;
/* quick turn (v0.4): when QuickTurn starts its turn, we rotate the camera target yaw ourselves, 180 deg in a fixed time */
static volatile LONG g_turn_ms = 350;      /* 0 = off (QuickTurn alone) */
static volatile LONG g_turn_curve = 0;     /* 0 = smooth in/out, 1 = fast start, soft stop */
static volatile LONG g_cooldown_ms = 100;  /* after a turn ends, no new turn for this long */
#define STICK_HOLD_MS 700.0                /* keep passing the real left stick this long after the turn ends:
                                            * QuickTurn alone blocks it until ~650 ms after the turn starts */
static volatile LONG g_after_turn;         /* we own the left stick: 1 = hold still (turning), 2 = real stick */
static volatile LONG g_release_early = 80; /* ms before the turn ends when the real left stick starts passing */
static volatile LONG g_back_grace = 150;   /* "back" only passes if still held this long after the turn ends */
static LARGE_INTEGER g_turn_end;           /* QPC at turn end; 0 while turning */
static volatile float g_dz = 0.08f;       /* our deadzone, fraction of stick travel */
static volatile float g_game_dz = 0.31f;  /* measured: camera magnitude = (r - 0.31) / 0.69 */
static volatile float g_curve = 1.0f;     /* right stick response: speed = magnitude ^ g_curve (1 = linear, v1.1) */
/* cinematic smoothing (v1.1): times in ms to cover 95% of a speed change, 0 = instant; coast cap in degrees */
static volatile LONG g_cine_rise = 0, g_cine_fall = 0;
static volatile float g_cine_stop = 3.0f;

/* ------------------------------------------------------------------ log */
static CRITICAL_SECTION g_log_cs;
static void LOG(const char *fmt, ...) {
    char line[512];
    SYSTEMTIME st;
    GetLocalTime(&st);
    int n = snprintf(line, sizeof line, "%02d:%02d:%02d.%03d ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line + n, sizeof line - n, fmt, ap);
    va_end(ap);
    EnterCriticalSection(&g_log_cs);
    FILE *f = fopen(g_log, "a");
    if (f) { fputs(line, f); fputc('\n', f); fclose(f); }
    LeaveCriticalSection(&g_log_cs);
}

/* ------------------------------------------------------------------ ini */
static float ini_f(const char *s, const char *k, float d) {
    char b[64], def[32];
    snprintf(def, sizeof def, "%g", d);
    GetPrivateProfileStringA(s, k, def, b, sizeof b, g_ini);
    for (char *p = b; *p; p++) if (*p == ',') *p = '.';
    return (float)atof(b);
}
static int ini_i(const char *s, const char *k, int d) { return (int)GetPrivateProfileIntA(s, k, d, g_ini); }

static void load_config(int first) {
    LONG en = ini_i("Geral", "Ativo", 1) != 0;
    float k = ini_f("Camera", "Inercia", 0.0f);
    if (k < 0.0f) k = 0.0f;
    if (k > 1.0f) k = 1.0f;
    LONG diag = ini_i("Diagnostico", "Ativo", 0) != 0;
    LONG lvl = ini_i("Geral", "LogLevel", 1);
    LONG dzfix = ini_i("Analogico", "CorrigirZonaMorta", 0) != 0;
    LONG tms = ini_i("GiroRapido", "DuracaoMs", 350);
    LONG tcurve = ini_i("GiroRapido", "Curva", 0);
    LONG early = ini_i("GiroRapido", "LiberarAntesMs", 80);
    if (early < 0) early = 0;
    if (first || early != g_release_early) LOG("config: GiroRapido LiberarAntesMs=%ld", early);
    g_release_early = early;
    LONG grace = ini_i("GiroRapido", "TrasDepoisDeMs", 150);
    if (grace < 0) grace = 0;
    if (first || grace != g_back_grace) LOG("config: GiroRapido TrasDepoisDeMs=%ld", grace);
    g_back_grace = grace;
    LONG cool = ini_i("GiroRapido", "IntervaloMs", 100);
    if (cool < 0) cool = 0;
    if (cool > 5000) cool = 5000;
    if (first || cool != g_cooldown_ms) LOG("config: GiroRapido IntervaloMs=%ld", cool);
    g_cooldown_ms = cool;
    if (tms < 0) tms = 0;
    if (tms > 2000) tms = 2000;
    if (first || tms != g_turn_ms || tcurve != g_turn_curve)
        LOG("config: GiroRapido DuracaoMs=%ld Curva=%ld", tms, tcurve);
    g_turn_ms = tms;
    g_turn_curve = tcurve;
    LONG crise = ini_i("Cinematico", "AceleracaoMs", 0);
    LONG cfall = ini_i("Cinematico", "FrenagemMs", 0);
    float cstop = ini_f("Cinematico", "ParadaMaxGraus", 3.0f);
    if (crise < 0) crise = 0;
    if (crise > 2000) crise = 2000;
    if (cfall < 0) cfall = 0;
    if (cfall > 3000) cfall = 3000;
    if (cstop < 0.0f) cstop = 0.0f;
    if (cstop > 90.0f) cstop = 90.0f;
    if (first || crise != g_cine_rise || cfall != g_cine_fall || cstop != g_cine_stop)
        LOG("config: Cinematico AceleracaoMs=%ld FrenagemMs=%ld ParadaMaxGraus=%.1f", crise, cfall, cstop);
    g_cine_rise = crise;
    g_cine_fall = cfall;
    g_cine_stop = cstop;
    float dz = ini_f("Analogico", "ZonaMorta", 0.08f);
    float gdz = ini_f("Analogico", "ZonaMortaDoJogo", 0.31f);
    if (dz < 0.0f) dz = 0.0f;
    if (gdz < 0.05f) gdz = 0.05f;
    if (gdz > 0.6f) gdz = 0.6f;
    if (dz > gdz) dz = gdz;
    float curve = ini_f("Analogico", "Expoente", 1.0f);
    if (!(curve >= 0.5f)) curve = 0.5f;
    if (curve > 3.0f) curve = 3.0f;
    if (first || curve != g_curve) LOG("config: Analogico Expoente=%.2f", curve);
    g_curve = curve;
    if (first || en != g_enabled || k != g_inertia || diag != g_diag || dzfix != g_dz_fix || dz != g_dz || gdz != g_game_dz)
        LOG("config: Ativo=%ld Inercia=%.2f CorrigirZonaMorta=%ld ZonaMorta=%.2f ZonaMortaDoJogo=%.2f Diagnostico=%ld",
            en, k, dzfix, dz, gdz, diag);
    g_enabled = en;
    g_inertia = en ? k : 1.0f;
    g_diag = diag;
    g_log_level = lvl;
    g_dz = dz;
    g_game_dz = gdz;
    g_dz_fix = dzfix;
}

/* ------------------------------------------------------------------ xinput (real pad state, read directly) */
typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } XState;
typedef DWORD(WINAPI *XGetState_t)(DWORD, XState *);
static XGetState_t g_xget;
static int g_xpad = -1;

static void xinput_init(void) {
    HMODULE h = GetModuleHandleA("xinput1_3.dll");
    if (!h) h = LoadLibraryA("xinput1_3.dll");
    if (h) {
        g_xget = (XGetState_t)GetProcAddress(h, "XInputGetState");
        if (!g_xget) g_xget = (XGetState_t)GetProcAddress(h, (LPCSTR)2);
    }
    LOG("XInputGetState %s", g_xget ? "found" : "NOT FOUND (quick turn and deadzone fix need it)");
}

/* ------------------------------------------------------------------ diagnostic ring (game thread -> log thread) */
typedef struct {
    DWORD ms;
    float raw_rx, raw_ry, raw_lx, raw_ly;
    float in_x, in_y, in_mag, in_mx, in_my, in_k, dt, damping;
    float spd_h, spd_v, acc_d, acc_i, acc_o;
    float out_x, out_y, out_mag;
    uint8_t mouse, f29, f2a;
    uint32_t cam;
} Sample;
#define RING 512
static Sample g_ring[RING];
static volatile LONG g_head, g_tail;
static DWORD g_last_sample;

static float nshort(SHORT v) { float f = v / 32767.0f; return f < -1.0f ? -1.0f : f; }

static int read_pad(XState *xs) {
    memset(xs, 0, sizeof *xs);
    if (!g_xget) return 0;
    if (g_xpad >= 0 && g_xget((DWORD)g_xpad, xs) == 0) return 1;
    g_xpad = -1;
    for (int i = 0; i < 4; i++)
        if (g_xget((DWORD)i, xs) == 0) { g_xpad = i; return 1; }
    memset(xs, 0, sizeof *xs);
    return 0;
}

/* Right stick deadzone remap. The camera input arrives as (x, y, magnitude) after the game's own processing:
 * x = -RY, y = RX, magnitude = (r - ~0.31) / 0.69, flag +0x29 = "has input" (set exactly when magnitude > 0).
 *  - game magnitude > 0: keep the game's direction (it snaps near-axis pushes), recover the stick radius from the
 *    game's magnitude and re-map it with our deadzone. This also keeps input injected by other mods (QuickTurn).
 *  - game magnitude == 0 but the real stick is past our deadzone: build the input from the raw stick. */
static int remap_deadzone(uint8_t *in, const XState *xs, int have_pad) {
    float *px = (float *)(in + 0x00), *py = (float *)(in + 0x04), *pm = (float *)(in + 0x10);
    float gm = *pm, dz = g_dz, gdz = g_game_dz;
    if (gm > 1e-6f) {
        float r = gdz + gm * (1.0f - gdz);
        if (r > 1.0f) r = 1.0f;
        float m = (r - dz) / (1.0f - dz);
        if (m > 1.0f) m = 1.0f;
        float s = m / gm;
        *px *= s; *py *= s; *pm = m;
        return 1;
    }
    if (!have_pad) return 0;
    float rx = nshort(xs->rx), ry = nshort(xs->ry);
    float r = sqrtf(rx * rx + ry * ry);
    if (r <= dz || r >= gdz + 0.05f) return 0; /* outside the band the game leaves dead */
    float ux = -ry / r, uy = rx / r;
    if (fabsf(ux) < 0.06f) { ux = 0.0f; uy = uy > 0 ? 1.0f : -1.0f; }      /* same near-axis snap as the game */
    else if (fabsf(uy) < 0.06f) { uy = 0.0f; ux = ux > 0 ? 1.0f : -1.0f; }
    if (r > 1.0f) r = 1.0f;
    float m = (r - dz) / (1.0f - dz);
    *px = ux * m; *py = uy * m; *pm = m;
    in[0x29] = 1;
    return 1;
}

/* Right stick response curve ([Analogico] Expoente): magnitude m (0..1, past the deadzone) becomes m ^ Expoente,
 * direction kept. Above 1 the first part of the travel turns slower, so fine aim uses more of the stick, and full
 * travel is still full speed. Input at full magnitude (QuickTurn's push) is left as it is. */
static void response_curve(uint8_t *in) {
    float k = g_curve;
    if (k == 1.0f || !in[0x29]) return;
    float *px = (float *)(in + 0x00), *py = (float *)(in + 0x04), *pm = (float *)(in + 0x10);
    float m = *pm;
    if (!(m > 1e-6f) || m >= 1.0f) return;
    float c = powf(m, k), s = c / m;
    *px *= s; *py *= s; *pm = c;
}

static float wrap1(float a) { while (a > 1.0f) a -= 2.0f; while (a < -1.0f) a += 2.0f; return a; }

/* ---- game XInput poll hook (call sites 0xA0EE65 / 0xA0EE87 -> thunk 0x1008A7C, which QuickTurn may hook) ----
 * We sit between the game and whatever the thunk leads to, so we see QuickTurn's output and can override it:
 * Amanda stays still while we turn, and the real left stick passes again from LiberarAntesMs before the end
 * (QuickTurn alone keeps blocking it for ~650 ms). "Back" only passes once it has been held TrasDepoisDeMs after
 * the end, so moving the stick from back to forward doesn't nudge her backwards. */
static int write_code(uint8_t *dst, const uint8_t *src, size_t n);
typedef DWORD(WINAPI *xget_t)(DWORD, XState *);
static xget_t g_thunk;
#define WLOG_N 96
typedef struct { float ms; SHORT game_ly, real_ly, out_ly; } WSample;
static WSample g_wlog[WLOG_N];
static volatile LONG g_wlog_n, g_wlog_state; /* 0 idle, 1 recording, 2 ready to print */
static LARGE_INTEGER g_wlog_t0, g_qf;
static void walk_log_start(void) {
    if (g_diag && g_wlog_state == 0) { g_wlog_n = 0; QueryPerformanceCounter(&g_wlog_t0); g_wlog_state = 1; }
}
__attribute__((force_align_arg_pointer)) static DWORD WINAPI xget_hook(DWORD idx, XState *st) {
    DWORD r = g_thunk(idx, st);
    if (r != 0 || !st || !g_xget) return r;
    if (!g_after_turn && g_wlog_state != 1) return r;
    XState real;
    if (g_xget(idx, &real) != 0) return r;
    SHORT game_ly = st->ly;
    float ly = nshort(real.ly);
    if (g_after_turn && g_enabled) {
        /* 1: turning, Amanda stays put. 2: the real stick passes at once, any direction (held back = she walks
         * backwards, as usual), except "back" right after the end */
        int back_too_soon = 0;
        if (ly < -0.30f) { /* moving the stick from back to forward crosses "back": don't nudge her backwards */
            if (g_turn_end.QuadPart == 0) back_too_soon = 1;
            else {
                LARGE_INTEGER n;
                QueryPerformanceCounter(&n);
                back_too_soon = (double)(n.QuadPart - g_turn_end.QuadPart) * 1000.0 / (double)g_qf.QuadPart < (double)g_back_grace;
            }
        }
        if (g_after_turn == 1 || back_too_soon) { st->lx = 0; st->ly = 0; }
        else { st->lx = real.lx; st->ly = real.ly; }
    }
    if (g_wlog_state == 1) {
        LARGE_INTEGER n;
        QueryPerformanceCounter(&n);
        float ms = (float)((double)(n.QuadPart - g_wlog_t0.QuadPart) * 1000.0 / (double)g_qf.QuadPart);
        LONG i = g_wlog_n;
        if (i < WLOG_N && ms < 1500.0f) {
            g_wlog[i].ms = ms; g_wlog[i].game_ly = game_ly; g_wlog[i].real_ly = real.ly; g_wlog[i].out_ly = st->ly;
            g_wlog_n = i + 1;
        } else g_wlog_state = 2;
    }
    return r;
}

static int install_xinput_hook(void) {
    static const uint32_t sites[2] = {0xA0EE65u, 0xA0EE87u};
    uint8_t *thunk = g_base + (0x1008A7Cu - IMAGE_BASE);
    if (!(thunk[0] == 0xFF && thunk[1] == 0x25)) { LOG("stick: thunk bytes changed, NOT patched"); return 0; }
    for (int i = 0; i < 2; i++) {
        uint8_t *c = g_base + (sites[i] - IMAGE_BASE);
        int32_t rel;
        memcpy(&rel, c + 1, 4);
        if (c[0] != 0xE8 || c + 5 + rel != thunk) { LOG("stick: call site %p changed, NOT patched", c); return 0; }
    }
    g_thunk = (xget_t)thunk;
    for (int i = 0; i < 2; i++) {
        uint8_t *c = g_base + (sites[i] - IMAGE_BASE);
        uint8_t patch[5] = {0xE8};
        int32_t rel = (int32_t)((uint8_t *)xget_hook - (c + 5));
        memcpy(patch + 1, &rel, 4);
        if (!write_code(c, patch, 5)) { LOG("stick: VirtualProtect failed"); return 0; }
    }
    LOG("stick hook installed (game XInput poll)");
    return 1;
}

enum { QT_IDLE, QT_TURNING, QT_SETTLE };
static int g_qt_state, g_qt_frames, g_qt_quiet;
static float g_qt_yaw0, g_qt_dir;
static LARGE_INTEGER g_qt_t0;
static double qt_ms_since(LARGE_INTEGER t0) {
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    return (double)(n.QuadPart - t0.QuadPart) * 1000.0 / (double)g_qf.QuadPart;
}
static float ease(float p) {
    if (p <= 0.0f) return 0.0f;
    if (p >= 1.0f) return 1.0f;
    if (g_turn_curve == 1) { float q = 1.0f - p; return 1.0f - q * q * q; } /* fast start, soft stop */
    return p * p * (3.0f - 2.0f * p);                                         /* smooth in/out */
}
static void quick_turn(uint8_t *in, XState *xs, int *have, uint32_t cam) {
    if (!g_enabled || g_turn_ms <= 0 || !cam || in[0x28]) { g_qt_state = QT_IDLE; g_qt_frames = 0; g_after_turn = 0; return; }
    if (!*have) *have = read_pad(xs);
    if (!*have) return;
    if (g_after_turn == 2 && g_qt_state != QT_TURNING && g_turn_end.QuadPart && qt_ms_since(g_turn_end) > STICK_HOLD_MS)
        g_after_turn = 0; /* QuickTurn has let go of the left stick by now */
    float *yaw = (float *)(cam + 0x204);
    float rr = sqrtf(nshort(xs->rx) * nshort(xs->rx) + nshort(xs->ry) * nshort(xs->ry));
    float gy = *(const float *)(in + 4);
    int resting = rr < 0.10f;
    int gesture = (xs->buttons & 0x2000) != 0; /* B held: QuickTurn's controller gesture is B + left stick back */
    int pushing = resting && fabsf(gy) > 0.9f;
    switch (g_qt_state) {
    case QT_IDLE:
        /* gesture present: start on the first pushed frame; keyboard (no gesture): need 2 frames */
        g_qt_frames = pushing ? g_qt_frames + 1 : 0;
        if (g_qt_frames >= (gesture ? 1 : 2)) {
            g_qt_state = QT_TURNING;
            g_qt_yaw0 = *yaw;
            g_qt_dir = gy > 0 ? 1.0f : -1.0f;
            QueryPerformanceCounter(&g_qt_t0);
            g_after_turn = 1; /* own the left stick from the start: still while turning */
            g_turn_end.QuadPart = 0;
            walk_log_start();
        } else return;
        /* fall through */
    case QT_TURNING: {
        double ms = qt_ms_since(g_qt_t0);
        float p = (float)(ms / (double)g_turn_ms);
        *yaw = wrap1(g_qt_yaw0 + g_qt_dir * ease(p));
        *(float *)(in + 4) = 0.0f;
        if (ms >= (double)(g_turn_ms - g_release_early)) g_after_turn = 2;
        if (p >= 1.0f) {
            LOG("quick turn: 180 deg in %.0f ms (curve %ld)", ms, (long)g_turn_curve);
            g_qt_state = QT_SETTLE;
            g_qt_quiet = 0;
            QueryPerformanceCounter(&g_qt_t0);
            g_after_turn = 2;
            QueryPerformanceCounter(&g_turn_end);
        }
        return;
    }
    case QT_SETTLE: {
        /* After the turn: swallow QuickTurn's leftover push / corrections while the right stick rests. A new turn is
         * accepted once IntervaloMs has passed AND that push has been gone for 3 frames in a row, so its tail can
         * never start a second turn. Real right-stick input always passes. Hard stop 1500 ms after IntervaloMs.
         * The left stick is handed back on its own clock (STICK_HOLD_MS), not here. */
        double ms = qt_ms_since(g_qt_t0);
        int qt_busy = fabsf(gy) > 0.02f && resting;
        g_qt_quiet = qt_busy ? 0 : g_qt_quiet + 1;
        if ((ms >= (double)g_cooldown_ms && g_qt_quiet >= 3) || ms > (double)g_cooldown_ms + 1500.0) {
            g_qt_state = QT_IDLE; g_qt_frames = 0;
            return;
        }
        if (qt_busy) *(float *)(in + 4) = 0.0f;
        return;
    }
    }
}

/* Cinematic smoothing. Filters the camera input vector (x = pitch, y = yaw: the turn speed the game will apply), not
 * the angle, so the view eases into a pan and out of it without a rubberband tail.
 *  - Speeding up (target magnitude >= current): exponential, tau = AceleracaoMs / 3 (95% in AceleracaoMs).
 *  - Slowing down / letting go: tau_f = FrenagemMs / 3, shortened at speed: above v_ref = stop / (2 tau_f) deg/s it is
 *    tau_f * (v_ref / v)^2, which bounds the coast after letting go to ParadaMaxGraus however fast the turn was
 *    (coast = integral of v dt <= 2 v_ref tau_f). Slow pans glide; fast flicks stop short.
 *  - Integrated in <= 2 ms sub-steps, so it feels the same at 30 or 144 fps.
 *  - While AceleracaoMs > 0 the game's own acceleration ramp (cam+0x244 -> 0x435A70: from 0.25 to 1.0 over
 *    acceleration_duration, restarted every time the input magnitude crosses 0.1) is held at its end: our rise
 *    replaces it, and slow pans no longer dip to 25% speed when they cross 10% of the stick.
 *  - Off while a quick turn owns the camera, with the mouse, or when the camera object changes. */
static float g_cv_x, g_cv_y;
static uint32_t g_cv_cam;
static void cinematic(float dt, uint8_t *in, uint32_t cam) {
    int on = g_enabled && (g_cine_rise > 0 || g_cine_fall > 0) && cam && !in[0x28];
    int turn_free = g_qt_state == QT_IDLE && g_qt_frames == 0; /* no quick turn starting, running or settling */
    if (cam != g_cv_cam) { g_cv_x = g_cv_y = 0.0f; g_cv_cam = cam; }
    if (!on || !turn_free || !(dt > 0.0f) || dt > 0.25f) { g_cv_x = g_cv_y = 0.0f; return; }
    float tx = *(const float *)(in + 0x00), ty = *(const float *)(in + 0x04);
    if (!in[0x29]) tx = ty = 0.0f;
    float tm = sqrtf(tx * tx + ty * ty);
    float tr = (float)g_cine_rise / 3000.0f, tf = (float)g_cine_fall / 3000.0f, stop = g_cine_stop;
    float full = 180.0f * *(const float *)(cam + 0xC4) * *(const float *)(in + 0x20); /* deg/s at full stick */
    if (!(full > 1.0f && full < 2000.0f)) full = 171.0f;
    int n = (int)ceilf(dt / 0.002f);
    if (n < 1) n = 1;
    if (n > 128) n = 128;
    float h = dt / (float)n;
    for (int i = 0; i < n; i++) {
        float cur = sqrtf(g_cv_x * g_cv_x + g_cv_y * g_cv_y), tau;
        if (tm >= cur) tau = tr;
        else {
            tau = tf;
            if (stop > 0.0f && tf > 0.0f) {
                float vref = stop / (2.0f * tf), v = cur * full;
                if (v > vref) { float q = vref / v; tau = tf * q * q; }
            }
        }
        float a = tau > 0.0f ? 1.0f - expf(-h / tau) : 1.0f;
        g_cv_x += (tx - g_cv_x) * a;
        g_cv_y += (ty - g_cv_y) * a;
    }
    float m = sqrtf(g_cv_x * g_cv_x + g_cv_y * g_cv_y);
    if (tm == 0.0f && m < 0.003f) { g_cv_x = g_cv_y = 0.0f; m = 0.0f; } /* under 0.5 deg/s: stopped */
    *(float *)(in + 0x00) = g_cv_x;
    *(float *)(in + 0x04) = g_cv_y;
    *(float *)(in + 0x10) = m;
    in[0x29] = m > 0.0f;
    if (g_cine_rise > 0) {
        float *ramp = (float *)(cam + 0x244), dur = *(const float *)(cam + 0xE0);
        if (dur > 0.0f && dur < 5.0f && *ramp < dur) *ramp = dur;
    }
}

/* called on the game thread at the top of the camera vfunc, every frame */
__attribute__((force_align_arg_pointer)) static void __cdecl on_input(float dt, uint8_t *in, uint32_t cam) {
    if (!in) return;
    XState xs;
    int have = 0;
    float ix = *(const float *)(in + 0x00), iy = *(const float *)(in + 0x04), im = *(const float *)(in + 0x10);
    uint8_t if29 = in[0x29];
    if (g_enabled && g_dz_fix && !in[0x28]) {
        have = read_pad(&xs);
        remap_deadzone(in, &xs, have);
    }
    quick_turn(in, &xs, &have, cam);
    /* after quick_turn: its 0.9 "push" and 0.02 "busy" thresholds are for QuickTurn's linear input, and whatever it
     * swallowed is zero by now, so the curve only shapes what reaches the camera */
    if (g_enabled && !in[0x28]) response_curve(in);
    cinematic(dt, in, cam);
    if (!g_diag) return;
    DWORD now = GetTickCount();
    if (now - g_last_sample < 33) return;
    if (!have) read_pad(&xs);
    float rx = nshort(xs.rx), ry = nshort(xs.ry);
    int active = fabsf(rx) > 0.02f || fabsf(ry) > 0.02f || fabsf(ix) > 1e-6f || fabsf(iy) > 1e-6f;
    static int was_active;
    if (!active && !was_active) return;
    was_active = active;
    g_last_sample = now;
    LONG h = g_head, nh = (h + 1) % RING;
    if (nh == g_tail) return; /* full: drop */
    Sample *s = &g_ring[h];
    s->ms = now;
    s->raw_rx = rx; s->raw_ry = ry; s->raw_lx = nshort(xs.lx); s->raw_ly = nshort(xs.ly);
    s->in_x = ix; s->in_y = iy; s->in_mag = im;
    s->out_x = *(const float *)(in + 0x00); s->out_y = *(const float *)(in + 0x04); s->out_mag = *(const float *)(in + 0x10);
    s->in_mx = *(const float *)(in + 0x18);
    s->in_my = *(const float *)(in + 0x1C);
    s->in_k = *(const float *)(in + 0x20);
    s->mouse = in[0x28]; s->f29 = if29; s->f2a = in[0x2A];
    s->dt = dt;
    s->damping = cam ? *(const float *)(cam + 0xD4) : -1.0f;
    if (cam) {
        s->spd_h = *(const float *)(cam + 0xC4); s->spd_v = *(const float *)(cam + 0xC8);
        s->acc_d = *(const float *)(cam + 0xE0); s->acc_i = *(const float *)(cam + 0xE4); s->acc_o = *(const float *)(cam + 0xE8);
    }
    s->cam = cam;
    g_head = nh;
}

/* ------------------------------------------------------------------ patching */
static int bytes_match(const uint8_t *p, const char *hex) {
    for (const char *c = hex; *c;) {
        while (*c == ' ') c++;
        if (!*c) break;
        if (c[0] == '?') { p++; c += 2; continue; }
        unsigned v;
        if (sscanf(c, "%2x", &v) != 1 || *p != (uint8_t)v) return 0;
        p++; c += 2;
    }
    return 1;
}

static int write_code(uint8_t *dst, const uint8_t *src, size_t n) {
    DWORD old;
    if (!VirtualProtect(dst, n, PAGE_EXECUTE_READWRITE, &old)) return 0;
    memcpy(dst, src, n);
    VirtualProtect(dst, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), dst, n);
    return 1;
}

static uint8_t *g_tramp; /* one RWX page for both trampolines */

static void put32(uint8_t **p, uint32_t v) { memcpy(*p, &v, 4); *p += 4; }
static void put_rel(uint8_t **p, uint8_t *target) { int32_t r = (int32_t)(target - (*p + 4)); memcpy(*p, &r, 4); *p += 4; }
static void put_bytes(uint8_t **p, const char *hex) {
    for (const char *c = hex; *c;) {
        while (*c == ' ') c++;
        if (!*c) break;
        unsigned v;
        sscanf(c, "%2x", &v);
        *(*p)++ = (uint8_t)v;
        c += 2;
    }
}

static int install_smoothing(uint8_t *t) {
    uint8_t *site = g_base + (VA_SMOOTH - IMAGE_BASE);
    if (!bytes_match(site, "F3 0F 10 0D ?? ?? ?? ?? F3 0F 5C 8E D4 00 00 00 F3 0F 11 4C 24 1C E8")) {
        LOG("inertia: signature mismatch at %p, NOT patched (game stays stock)", site);
        return 0;
    }
    const float *one = *(const float **)(site + 4);
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(one, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT || *one != 1.0f) {
        LOG("inertia: constant check failed, NOT patched");
        return 0;
    }
    uint8_t *p = t;
    put_bytes(&p, "F3 0F 10 0D"); put32(&p, (uint32_t)&g_one);      /* movss xmm1,[g_one]        */
    put_bytes(&p, "F3 0F 5C 8E D4 00 00 00");                       /* subss xmm1,[esi+0xD4]     */
    put_bytes(&p, "F3 0F 59 0D"); put32(&p, (uint32_t)&g_inertia);  /* mulss xmm1,[g_inertia]    */
    put_bytes(&p, "89 35"); put32(&p, (uint32_t)&g_cam_smooth);     /* mov [g_cam_smooth],esi    */
    put_bytes(&p, "E9"); put_rel(&p, site + 16);                    /* jmp back                  */
    uint8_t patch[16];
    memset(patch, 0x90, sizeof patch);
    patch[0] = 0xE9;
    int32_t r = (int32_t)(t - (site + 5));
    memcpy(patch + 1, &r, 4);
    if (!write_code(site, patch, sizeof patch)) { LOG("inertia: VirtualProtect failed"); return 0; }
    LOG("inertia hook installed @ %p", site);
    return (int)(p - t);
}

static int install_input(uint8_t *t) {
    uint8_t *site = g_base + (VA_INPUT - IMAGE_BASE);
    if (!bytes_match(site, "83 EC 14 53 56 8B F1 32 DB 38 9E 64 02 00 00")) {
        LOG("camera input: signature mismatch at %p, NOT patched (quick turn and deadzone fix off)", site);
        return 0;
    }
    uint8_t *p = t;
    put_bytes(&p, "60 9C");                    /* pushad ; pushfd                        */
    put_bytes(&p, "51");                       /* push ecx (camera)                      */
    put_bytes(&p, "FF 74 24 30");              /* push [esp+30] (input*)                 */
    put_bytes(&p, "FF 74 24 30");              /* push [esp+30] (dt)                     */
    put_bytes(&p, "B8"); put32(&p, (uint32_t)on_input);
    put_bytes(&p, "FF D0");                    /* call eax                               */
    put_bytes(&p, "83 C4 0C");                 /* add esp,12                             */
    put_bytes(&p, "9D 61");                    /* popfd ; popad                          */
    put_bytes(&p, "83 EC 14 53 56");           /* stolen: sub esp,14 ; push ebx ; push esi */
    put_bytes(&p, "E9"); put_rel(&p, site + 5);
    uint8_t patch[5] = {0xE9};
    int32_t r = (int32_t)(t - (site + 5));
    memcpy(patch + 1, &r, 4);
    if (!write_code(site, patch, sizeof patch)) { LOG("camera input: VirtualProtect failed"); return 0; }
    LOG("camera input hook installed @ %p", site);
    return (int)(p - t);
}

/* ------------------------------------------------------------------ worker */
static FILETIME ini_mtime(void) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    FILETIME z = {0, 0};
    return GetFileAttributesExA(g_ini, GetFileExInfoStandard, &a) ? a.ftLastWriteTime : z;
}

static DWORD WINAPI worker(LPVOID unused) {
    (void)unused;
    FILETIME last = ini_mtime();
    DWORD last_status = GetTickCount();
    float last_damp = -2.0f;
    for (;;) {
        Sleep(250);
        FILETIME m = ini_mtime();
        if (CompareFileTime(&m, &last) != 0) { last = m; load_config(0); }
        /* flush diagnostic samples */
        while (g_tail != g_head) {
            Sample *s = &g_ring[g_tail];
            if (s->damping != last_damp) {
                LOG("camera %08X speed h/v=%.3f/%.3f accel dur/in/out=%.3f/%.3f/%.3f", s->cam, s->spd_h, s->spd_v,
                    s->acc_d, s->acc_i, s->acc_o);
                LOG("camera %08X movement_damping=%.3f (smoothing hook saw camera %08X)", s->cam, s->damping,
                    (unsigned)g_cam_smooth);
                last_damp = s->damping;
            }
            if (g_log_level >= 1)
                LOG("S t=%lu rawR=(%+.3f,%+.3f) rawL=(%+.3f,%+.3f) in=(%+.4f,%+.4f) mag=%.4f mouse=%u m=(%+.4f,%+.4f) k20=%.4f f29=%u f2a=%u dt=%.4f out=(%+.4f,%+.4f) omag=%.4f",
                    (unsigned long)s->ms, s->raw_rx, s->raw_ry, s->raw_lx, s->raw_ly, s->in_x, s->in_y, s->in_mag,
                    s->mouse, s->in_mx, s->in_my, s->in_k, s->f29, s->f2a, s->dt, s->out_x, s->out_y, s->out_mag);
            g_tail = (g_tail + 1) % RING;
        }
        if (g_wlog_state == 2) {
            char line[2048];
            int n = 0;
            float last_ms = -100.0f;
            for (LONG i = 0; i < g_wlog_n && n < (int)sizeof line - 40; i++) {
                if (g_wlog[i].ms - last_ms < 45.0f && i != g_wlog_n - 1) continue; /* ~every 50 ms */
                last_ms = g_wlog[i].ms;
                n += snprintf(line + n, sizeof line - n, " %.0f:%+.2f/%+.2f/%+.2f", g_wlog[i].ms, g_wlog[i].game_ly / 32767.0f,
                              g_wlog[i].real_ly / 32767.0f, g_wlog[i].out_ly / 32767.0f);
            }
            LOG("left stick after turn (ms:quickturnLY/realLY/sentLY):%s", line);
            g_wlog_state = 0;
        }
        if (g_diag && GetTickCount() - last_status > 60000) {
            last_status = GetTickCount();
            LOG("alive: Inercia=%.2f camera(smoothing)=%08X", g_inertia, (unsigned)g_cam_smooth);
        }
    }
    return 0;
}

static DWORD WINAPI init_thread(LPVOID unused) {
    (void)unused;
    LOG("--- CameraAlien %s ---", CAMALIEN_VERSION);
    QueryPerformanceFrequency(&g_qf);
    load_config(1);
    g_base = (uint8_t *)GetModuleHandleA(NULL);
    LOG("AI.exe base %p", g_base);
    g_tramp = (uint8_t *)VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!g_tramp) { LOG("ERROR: VirtualAlloc failed"); return 0; }
    int used = install_smoothing(g_tramp);
    xinput_init();
    install_input(g_tramp + ((used + 15) & ~15) + 16);
    install_xinput_hook();
    CreateThread(NULL, 0, worker, NULL, 0, NULL);
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        InitializeCriticalSection(&g_log_cs);
        GetModuleFileNameA(inst, g_dir, MAX_PATH);
        char *slash = strrchr(g_dir, '\\');
        if (slash) slash[1] = 0;
        snprintf(g_ini, sizeof g_ini, "%sCameraAlien.ini", g_dir);
        snprintf(g_log, sizeof g_log, "%sCameraAlien.log", g_dir);
        char prev[MAX_PATH + 48];
        snprintf(prev, sizeof prev, "%sCameraAlien.previous.log", g_dir);
        MoveFileExA(g_log, prev, MOVEFILE_REPLACE_EXISTING);
        HANDLE t = CreateThread(NULL, 0, init_thread, NULL, 0, NULL);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
