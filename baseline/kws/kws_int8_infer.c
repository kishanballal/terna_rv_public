/* INT8 baseline for the KWS CNN (needs a multiplier). */
#include <stdint.h>
#include "kws_int8_weights.h"

static inline uint8_t rq(int32_t acc, int shift)
{
    int32_t y = acc >> shift;
    return (uint8_t)(y < 0 ? 0 : (y > 127 ? 127 : y));
}

static void conv8(const uint8_t *in, int H, int W, int CIN, uint8_t *out, int OH, int OW, int COUT,
                  int KH, int KW, int SH, int SW, int PH, int PW, int shift,
                  const int8_t *w, const int32_t *b)
{
    const int K = KH * KW * CIN;
    for (int oy = 0; oy < OH; oy++)
        for (int ox = 0; ox < OW; ox++)
            for (int o = 0; o < COUT; o++) {
                int32_t acc = b[o];
                const int8_t *wr = w + o * K;
                for (int ky = 0; ky < KH; ky++)
                    for (int kx = 0; kx < KW; kx++) {
                        int iy = oy * SH - PH + ky, ix = ox * SW - PW + kx;
                        if (iy < 0 || iy >= H || ix < 0 || ix >= W) { wr += CIN; continue; }
                        const uint8_t *src = in + (iy * W + ix) * CIN;
                        for (int ci = 0; ci < CIN; ci++)
                            acc += (int32_t)(*wr++) * (int32_t)src[ci];
                    }
                out[(oy * OW + ox) * COUT + o] = rq(acc, shift);
            }
}

#define OD(n, k, s, p) (((n) + 2 * (p) - (k)) / (s) + 1)
#define H1 OD(KWS_IN_H, KWS_C1_KH, KWS_C1_SH, KWS_C1_PH)
#define W1 OD(KWS_IN_W, KWS_C1_KW, KWS_C1_SW, KWS_C1_PW)
#define H2 OD(H1, KWS_C2_KH, KWS_C2_SH, KWS_C2_PH)
#define W2 OD(W1, KWS_C2_KW, KWS_C2_SW, KWS_C2_PW)
#define H3 OD(H2, KWS_C3_KH, KWS_C3_SH, KWS_C3_PH)
#define W3 OD(W2, KWS_C3_KW, KWS_C3_SW, KWS_C3_PW)
#define H4 OD(H3, KWS_C4_KH, KWS_C4_SH, KWS_C4_PH)
#define W4 OD(W3, KWS_C4_KW, KWS_C4_SW, KWS_C4_PW)
#define L(n) KWS_##n##_CIN
static uint8_t ba[H1 * W1 * KWS_C1_OUT], bb[H2 * W2 * KWS_C2_OUT];

int kws_int8_infer(const uint8_t *input, int32_t *logits)
{
    conv8(input, KWS_IN_H, KWS_IN_W, 1, ba, H1, W1, KWS_C1_OUT, KWS_C1_KH, KWS_C1_KW, KWS_C1_SH, KWS_C1_SW,
          KWS_C1_PH, KWS_C1_PW, KWS_C1_SHIFT, kws8_c1_w, kws8_c1_b);
    conv8(ba, H1, W1, L(C2), bb, H2, W2, KWS_C2_OUT, KWS_C2_KH, KWS_C2_KW, KWS_C2_SH, KWS_C2_SW,
          KWS_C2_PH, KWS_C2_PW, KWS_C2_SHIFT, kws8_c2_w, kws8_c2_b);
    conv8(bb, H2, W2, L(C3), ba, H3, W3, KWS_C3_OUT, KWS_C3_KH, KWS_C3_KW, KWS_C3_SH, KWS_C3_SW,
          KWS_C3_PH, KWS_C3_PW, KWS_C3_SHIFT, kws8_c3_w, kws8_c3_b);
    conv8(ba, H3, W3, L(C4), bb, H4, W4, KWS_C4_OUT, KWS_C4_KH, KWS_C4_KW, KWS_C4_SH, KWS_C4_SW,
          KWS_C4_PH, KWS_C4_PW, KWS_C4_SHIFT, kws8_c4_w, kws8_c4_b);
    uint8_t p[KWS_C4_OUT];
    for (int c = 0; c < KWS_C4_OUT; c++) {
        int32_t s = 0;
        for (int i = 0; i < H4 * W4; i++) s += bb[i * KWS_C4_OUT + c];
        p[c] = rq(s, KWS_POOL_SHIFT);
    }
    int best = 0;
    int32_t acc[KWS_NUM_CLASSES];
    for (int o = 0; o < KWS_NUM_CLASSES; o++) {
        acc[o] = kws8_fc_b[o];
        for (int i = 0; i < KWS_FC_K; i++) acc[o] += (int32_t)kws8_fc_w[o * KWS_FC_K + i] * p[i];
        if (logits) logits[o] = acc[o];
        if (acc[o] > acc[best]) best = o;
    }
    return best;
}
