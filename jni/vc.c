/* DSP voice changer: dipanggil BASS di thread audio (tanpa Lua). Mono PCM 16-bit. */
#include <stdint.h>
#include <math.h>
#define N 4096
#define WIN 1920.0f   /* 40 ms @48 kHz */
#define PI 3.14159265f
#define API __attribute__((visibility("default")))

static float buf[N], phase, rphase;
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
            phase += (1.0f - ratio) / WIN;
            phase -= floorf(phase);
            float p2 = phase + 0.5f; if (p2 >= 1) p2 -= 1;
            float w = sinf(PI * phase); w *= w;
            y = tap(phase * WIN + 1) * w + tap(p2 * WIN + 1) * (1 - w);
        }
        if (robot > 0) {
            y *= sinf(2 * PI * rphase);
            rphase += robot / 48000.0f; if (rphase >= 1) rphase -= 1;
        }
        y *= gain;
        if (y > 32767) y = 32767; if (y < -32768) y = -32768;
        s[n] = (int16_t)y;
        wpos = (wpos + 1) % N;
    }
}
