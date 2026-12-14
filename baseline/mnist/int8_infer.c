/*
 * INT8 baseline for the same MNIST MLP: the thing TernaRV is compared against.
 * Identical integer pipeline to the ternary model except the weights are int8, so the inner
 * loop is a real multiply-accumulate (MUL on RV32IM, a software multiply
 * routine on RV32I).
 */
#include "int8_infer.h"
#include "int8_weights.h"

static void int8_layer(const int8_t *w, const int32_t *b, const int8_t *in,
                       int n_in, int n_out, int shift, int8_t *out_act, int32_t *out_acc)
{
    for (int o = 0; o < n_out; o++) {
        int32_t acc = b[o];
        for (int i = 0; i < n_in; i++)
            acc += (int32_t)w[i] * (int32_t)in[i];
        w += n_in;
        if (out_act) {
            int32_t y = acc >> shift;
            out_act[o] = (int8_t)(y < 0 ? 0 : (y > 127 ? 127 : y));
        } else {
            out_acc[o] = acc;
        }
    }
}

static int8_t a0[I8_L1_IN], a1[I8_L2_IN], a2[I8_L3_IN];

int int8_infer(const uint8_t *image, int32_t *logits)
{
    int32_t acc[I8_L3_OUT];
    for (int i = 0; i < I8_L1_IN; i++)
        a0[i] = (int8_t)(image[i] >> 1);
    int8_layer(i8_l1_w, i8_l1_b, a0, I8_L1_IN, I8_L1_OUT, I8_L1_SHIFT, a1, 0);
    int8_layer(i8_l2_w, i8_l2_b, a1, I8_L2_IN, I8_L2_OUT, I8_L2_SHIFT, a2, 0);
    int8_layer(i8_l3_w, i8_l3_b, a2, I8_L3_IN, I8_L3_OUT, 0, 0, acc);
    int best = 0;
    for (int i = 0; i < I8_L3_OUT; i++) {
        if (logits) logits[i] = acc[i];
        if (acc[i] > acc[best]) best = i;
    }
    return best;
}
