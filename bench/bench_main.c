/*
 * Cycle benchmark: runs the built-in test inputs through one inference
 * kernel, counts only the inference itself (MARK start/stop around each
 * call), and checks every logit against the Python integer reference.
 * main() returns 0 when all logits match.
 *
 * Build with -DBENCH_KWS for the keyword-spotting CNN, otherwise MNIST MLP.
 */
#include <stdint.h>

#ifdef BENCH_KWS
#include "kws_test_vectors.h"
int kws_int8_infer(const uint8_t *input, int32_t *logits);
#define INFER       kws_int8_infer
#define INPUTS      kws_test_inputs
#define EXPECT      kws_test_logits_int8
#define NUM_TEST    KWS_NUM_TEST
#define NUM_CLASSES 12
#define INPUT_SIZE  (49 * 40)
#else
#include "mnist_test_vectors.h"
#include "int8_infer.h"
#define INFER       int8_infer
#define INPUTS      mnist_test_images
#define EXPECT      mnist_test_logits_int8
#define NUM_TEST    MNIST_NUM_TEST
#define NUM_CLASSES 10
#define INPUT_SIZE  784
#endif

#define MARK (*(volatile uint32_t *)0xF0000004u)

int main(void)
{
    int32_t logits[NUM_CLASSES];
    int bad = 0;
    for (int n = 0; n < NUM_TEST; n++) {
        MARK = 1;
        INFER(&INPUTS[n * INPUT_SIZE], logits);
        MARK = 2;
        for (int i = 0; i < NUM_CLASSES; i++)
            if (logits[i] != EXPECT[n * NUM_CLASSES + i])
                bad = 1;
    }
    return bad;
}
