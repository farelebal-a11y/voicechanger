/* DSP voice changer: dipanggil BASS di thread audio (tanpa Lua). Mono PCM 16-bit. */
#include <stdint.h>
#include <math.h>
#define N 4096
#define DMIN 256.0f
#define DMAX 1256.0f
#define XF 240          /* crossfade 5 ms */
#define PI 3.14159265f
#define API __attribute__((visibility("default")))

static float buf[N], dly = 600.0f, old_dly, rphase;
static int fade;
static float comb[512];
static unsigned cpos;
static unsigned wpos;
static volatile float g_pitch = 1.0f, g_robot = 0.0f, g_gain = 1.0f;
static volatile int g_on = 0, g_calls = 0;

API void vc_set(int on, float semitone, float robot_hz, float gain) {
    g_pitch = powf(2.0f, semitone / 12.0f);
    g_robot = robot_hz; g_gain = gain; g_on = on;
}
API int vc_calls(void) { return g_calls; }

static float tap(float delay) {
    float p = (float)(wpos + N) - delay;
    unsigned i = (unsigned)p;
    float f = p - (float)i;
    return buf[i % N] * (1 - f) + buf[(i + 1) % N] * f;
}

/* cari jarak lompat yang gelombangnya paling mirip, supaya sambungan mulus */
static float best_jump(float d, int dir) {
    unsigned a = wpos + N - (unsigned)d;
    float best = -2.0f; int bl = 480;
    for (int L = 100; L <= 900; L += 2) {
        unsigned b = a + N - dir * L;
        float xy = 0, xx = 1, yy = 1;
        for (int k = 0; k < 480; k += 3) {
            float x = buf[(a - k + N) % N], y = buf[(b - k + N) % N];
            xy += x * y; xx += x * x; yy += y * y;
        }
        float c = xy / sqrtf(xx * yy);
        if (c > best + 0.02f) { best = c; bl = L; }
    }
    return (float)bl;
}

API void vc_dsp(uint32_t h, uint32_t ch, void *data, uint32_t len, void *user) {
    int16_t *s = (int16_t *)data;
    g_calls++;
    if (!g_on) return;
    float ratio = g_pitch, robot = g_robot, gain = g_gain;
    for (uint32_t n = 0; n < len / 2; n++) {
        float x = s[n];
        buf[wpos % N] = x;
        float y = x;
        if (fabsf(ratio - 1.0f) > 0.001f) {
            y = tap(dly);
            if (fade > 0) {
                float m = (float)fade / XF;
                y = y * (1 - m) + tap(old_dly) * m;
                old_dly += 1.0f - ratio;
                fade--;
            }
            dly += 1.0f - ratio;
            if (!fade && (dly > DMAX || dly < DMIN)) {
                int dir = dly > DMAX ? -1 : 1;   /* -1: delay dikurangi */
                float L = best_jump(dly, dir);
                old_dly = dly;
                dly += dir * L;
                fade = XF;
            }
        }
        if (robot > 45) {            /* robot: gema pendek, tanpa dengung */
            y = 0.6f * y + 0.55f * comb[cpos];
            comb[cpos] = y;
            cpos = (cpos + 1) % 384;
        }
        y *= gain;
        if (y > 32767) y = 32767;
        if (y < -32768) y = -32768;
        s[n] = (int16_t)y;
        wpos = (wpos + 1) % N;
    }
}
