#ifndef ENCODER_H
#define ENCODER_H

#include <stdint.h>
#include "Board.h"

/* Hardware quadrature decoder timer mappings: TIM1 and TIM8. */
#define ENCODER_LEFT_FORWARD_SIGN_DEFAULT            1
#define ENCODER_RIGHT_FORWARD_SIGN_DEFAULT           -1
#define ENCODER_DEFAULT_FILTER_ALPHA                 0.45f
#define ENCODER_LEFT_SPEED_SCALE                     (60.0f / 1320.0f)
#define ENCODER_RIGHT_SPEED_SCALE                    (60.0f / 1320.0f)
#define ENCODER_NOMINAL_SAMPLE_PERIOD_MS             10U
typedef struct {
    volatile int32_t edge_count;
    TIM_TypeDef *timer;
    int8_t forward_sign;
    int32_t last_counter;
    int16_t speed_feedback;
    float filtered_speed;
    float speed_scale;
} EncoderChannel;

typedef struct {
    float filter_alpha;
} EncoderParams;

typedef struct {
    EncoderChannel left_channel;
    EncoderChannel right_channel;
    EncoderParams params;
} EncoderHandle;

void Encoder_Init(EncoderHandle *handle);
void Encoder_Start(EncoderHandle *handle);
void Encoder_Update(EncoderHandle *handle, uint32_t elapsed_ms);
int16_t Encoder_GetLeftSpeed(const EncoderHandle *handle);
int16_t Encoder_GetRightSpeed(const EncoderHandle *handle);
int32_t Encoder_GetLeftCount(const EncoderHandle *handle);
int32_t Encoder_GetRightCount(const EncoderHandle *handle);

#endif
