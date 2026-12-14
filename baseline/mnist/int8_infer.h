/* INT8 baseline inference (needs a multiplier in the MAC). */
#ifndef INT8_INFER_H
#define INT8_INFER_H
#include <stdint.h>
int int8_infer(const uint8_t *image, int32_t *logits);
#endif
