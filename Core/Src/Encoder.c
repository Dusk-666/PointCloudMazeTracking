#include "Encoder.h"

static float Encoder_ClampFloat(float input_value, float lower_limit, float upper_limit)
{
    if (input_value < lower_limit) {
        return lower_limit;
    }

    if (input_value > upper_limit) {
        return upper_limit;
    }

    return input_value;
}

static int16_t Encoder_RoundFloatToS16(float input_value)
{
    if (input_value >= 0.0f) {
        return (int16_t) (input_value + 0.5f);
    }

    return (int16_t) (input_value - 0.5f);
}

static void Encoder_UpdateChannel(EncoderChannel *channel, float filter_alpha, uint32_t elapsed_ms)
{
    uint16_t current_counter = (uint16_t)channel->timer->CNT;
    int16_t delta = (int16_t)(current_counter - (uint16_t)channel->last_counter);
    int32_t signed_delta;
    float normalized_delta;

    signed_delta = (int32_t)delta * (int32_t) channel->forward_sign;
    channel->edge_count += signed_delta;
    channel->last_counter = (int32_t)current_counter;
    /* TIM1/TIM8 encoder mode uses x4 decoding: 11 * 30 * 4 = 1320 counts/rev. */
    normalized_delta = ((float)signed_delta * 1000.0f) / (float)elapsed_ms;
    channel->filtered_speed += filter_alpha * (normalized_delta - channel->filtered_speed);
    channel->speed_feedback = Encoder_RoundFloatToS16(channel->filtered_speed * channel->speed_scale);
}

void Encoder_Init(EncoderHandle *handle)
{
    handle->params.filter_alpha = ENCODER_DEFAULT_FILTER_ALPHA;

    handle->left_channel.edge_count = 0;
    handle->left_channel.timer = TIM8;
    handle->left_channel.forward_sign = ENCODER_LEFT_FORWARD_SIGN_DEFAULT;
    handle->left_channel.last_counter = 0;
    handle->left_channel.speed_feedback = 0;
    handle->left_channel.filtered_speed = 0.0f;
    handle->left_channel.speed_scale = ENCODER_LEFT_SPEED_SCALE;

    handle->right_channel.edge_count = 0;
    handle->right_channel.timer = TIM1;
    handle->right_channel.forward_sign = ENCODER_RIGHT_FORWARD_SIGN_DEFAULT;
    handle->right_channel.last_counter = 0;
    handle->right_channel.speed_feedback = 0;
    handle->right_channel.filtered_speed = 0.0f;
    handle->right_channel.speed_scale = ENCODER_RIGHT_SPEED_SCALE;
}

void Encoder_Start(EncoderHandle *handle)
{
    handle->left_channel.edge_count = 0;
    handle->right_channel.edge_count = 0;
    handle->left_channel.last_counter = 0;
    handle->right_channel.last_counter = 0;
    handle->left_channel.speed_feedback = 0;
    handle->right_channel.speed_feedback = 0;
    handle->left_channel.filtered_speed = 0.0f;
    handle->right_channel.filtered_speed = 0.0f;

    handle->left_channel.timer->CNT = 0U;
    handle->right_channel.timer->CNT = 0U;
}

void Encoder_Update(EncoderHandle *handle, uint32_t elapsed_ms)
{
    float filter_alpha = Encoder_ClampFloat(handle->params.filter_alpha, 0.0f, 1.0f);

    if (elapsed_ms == 0U) {
        return;
    }

    Encoder_UpdateChannel(&handle->left_channel, filter_alpha, elapsed_ms);
    Encoder_UpdateChannel(&handle->right_channel, filter_alpha, elapsed_ms);
}

int16_t Encoder_GetLeftSpeed(const EncoderHandle *handle)
{
    return handle->left_channel.speed_feedback;
}

int16_t Encoder_GetRightSpeed(const EncoderHandle *handle)
{
    return handle->right_channel.speed_feedback;
}

int32_t Encoder_GetLeftCount(const EncoderHandle *handle)
{
    return handle->left_channel.edge_count;
}

int32_t Encoder_GetRightCount(const EncoderHandle *handle)
{
    return handle->right_channel.edge_count;
}

