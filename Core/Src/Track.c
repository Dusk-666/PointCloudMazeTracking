#include "Track.h"

static int16_t Track_ClampS16(int32_t input_value, int16_t lower_limit, int16_t upper_limit)
{
    if (input_value < lower_limit) {
        return lower_limit;
    }

    if (input_value > upper_limit) {
        return upper_limit;
    }

    return (int16_t) input_value;
}

static float Track_AbsFloat(float input_value)
{
    return (input_value >= 0.0f) ? input_value : -input_value;
}

static float Track_ApplyDeadband(float input_value, float deadband)
{
    float abs_value = Track_AbsFloat(input_value);

    if (abs_value <= deadband) {
        return 0.0f;
    }

    if (input_value > 0.0f) {
        return abs_value - deadband;
    }

    return deadband - abs_value;
}

static int16_t Track_RoundFloatToS16(float input_value)
{
    if (input_value >= 0.0f) {
        return (int16_t) (input_value + 0.5f);
    }

    return (int16_t) (input_value - 0.5f);
}

static int16_t Track_SlewS16(int16_t current_value, int16_t target_value, int16_t step_per_cycle)
{
    if (step_per_cycle <= 0) {
        return target_value;
    }

    if (current_value < target_value) {
        int32_t next_value = (int32_t) current_value + step_per_cycle;
        return (next_value > target_value) ? target_value : (int16_t) next_value;
    }

    if (current_value > target_value) {
        int32_t next_value = (int32_t) current_value - step_per_cycle;
        return (next_value < target_value) ? target_value : (int16_t) next_value;
    }

    return current_value;
}

static void Track_CopySensors(TrackSensorSample *destination, const TrackSensorSample *source)
{
    uint8_t channel_index;

    destination->mask = 0U;
    destination->active_count = 0U;

    for (channel_index = 0U; channel_index < TRACK_SENSOR_CHANNEL_COUNT; channel_index++) {
        destination->channel[channel_index] = (source->channel[channel_index] != 0U) ? 1U : 0U;
        if (destination->channel[channel_index] != 0U) {
            destination->mask |= (uint8_t) (1U << ((TRACK_SENSOR_CHANNEL_COUNT - 1U) - channel_index));
            destination->active_count++;
        }
    }
}

static TrackPatternClass Track_ClassifyPattern(const TrackSensorSample *sample)
{
    if (sample->active_count == 0U) {
        return TRACK_PATTERN_ALL_WHITE;
    }

    return TRACK_PATTERN_LINE;
}

static float Track_ComputeError(const TrackHandle *handle)
{
    /* Channels 0..7 are configured as the physical left-to-right order; verify on hardware. */
    static const float sensor_positions[TRACK_SENSOR_CHANNEL_COUNT] = {
        4.2f, 2.6f, 1.5f, 0.4f, -0.4f, -1.5f, -2.6f, -4.2f};
    float position_sum = 0.0f;
    float active_sum = 0.0f;

    for (uint8_t channel_index = 0U; channel_index < TRACK_SENSOR_CHANNEL_COUNT; channel_index++) {
        if (handle->sensors.channel[channel_index] != 0U) {
            position_sum += sensor_positions[channel_index];
            active_sum += 1.0f;
        }
    }

    if (handle->sensors.active_count >= TRACK_SENSOR_CHANNEL_COUNT) {
        return handle->last_valid_error;
    }

    if (active_sum > 0.0f) {
        return position_sum / active_sum;
    }

    return handle->last_valid_error;
}

static void Track_SetWheelTargets(TrackHandle *handle, int16_t speed_diff)
{
    int16_t wheel_trim = Track_RoundFloatToS16(handle->params.wheel_trim);
    int16_t left_target = Track_ClampS16(
        (int32_t) handle->base_speed - speed_diff + wheel_trim,
        handle->params.target_speed_min, handle->params.target_speed_limit);
    int16_t right_target = Track_ClampS16(
        (int32_t) handle->base_speed + speed_diff - wheel_trim,
        handle->params.target_speed_min, handle->params.target_speed_limit);

    handle->speed_diff = speed_diff;
    handle->left_target_speed = left_target;
    handle->right_target_speed = right_target;
    handle->left_unscaled_target_speed = left_target;
    handle->right_unscaled_target_speed = right_target;
}

static void Track_UpdateLostHoldDirection(TrackHandle *handle, int16_t speed_diff)
{
    if (speed_diff > 0) {
        handle->lost_hold_direction = 1;
    } else if (speed_diff < 0) {
        handle->lost_hold_direction = -1;
    } else if (handle->last_valid_error > handle->params.error_deadband) {
        handle->lost_hold_direction = 1;
    } else if (handle->last_valid_error < -handle->params.error_deadband) {
        handle->lost_hold_direction = -1;
    }
}

static void Track_RunNormal(TrackHandle *handle)
{
    int16_t line_base_speed = handle->params.base_speed;
    float control_error = Track_ApplyDeadband(handle->filtered_error, handle->params.error_deadband);
    float error_delta = control_error - handle->last_error_for_diff;
    float wheel_diff = handle->params.wheel_kp * control_error +
                       handle->params.wheel_kd * error_delta;
    uint8_t edge_active = (uint8_t) ((handle->sensors.channel[0] != 0U) ||
                                    (handle->sensors.channel[TRACK_SENSOR_CHANNEL_COUNT - 1U] != 0U));
    int16_t target_speed_diff;
    int16_t speed_diff;

    handle->last_error_for_diff = control_error;
    handle->wheel_diff_command = wheel_diff;
    if (edge_active != 0U) {
        handle->base_speed = line_base_speed;
    } else {
        handle->base_speed = Track_ClampS16(
            (int32_t) line_base_speed -
                (int32_t) Track_RoundFloatToS16(
                    Track_AbsFloat(control_error) * handle->params.error_brake_gain),
            0, handle->params.target_speed_limit);
    }
    target_speed_diff = Track_ClampS16(
        Track_RoundFloatToS16(wheel_diff), (int16_t) (-handle->params.diff_limit), handle->params.diff_limit);
    speed_diff = Track_SlewS16(handle->speed_diff, target_speed_diff, handle->params.diff_slew_step);
    Track_SetWheelTargets(handle, speed_diff);
    handle->last_valid_diff = handle->speed_diff;
    Track_UpdateLostHoldDirection(handle, handle->speed_diff);
}

static void Track_RunLostHold(TrackHandle *handle)
{
    int16_t target_diff = 0;

    handle->lost_hold_active = 1U;
    if (handle->lost_hold_ticks < TRACK_LOST_HOLD_TICKS) {
        handle->lost_hold_ticks++;
    }

    handle->position_error = handle->last_valid_error;
    handle->filtered_error = handle->last_valid_error;
    handle->wheel_diff_command = (float) target_diff;
    handle->base_speed = TRACK_LOST_BASE_SPEED;
    Track_SetWheelTargets(handle, target_diff);
}

void Track_Init(TrackHandle *handle)
{
    uint8_t index;
    if (handle == 0) {
        return;
    }
    for (index = 0U; index < TRACK_SENSOR_CHANNEL_COUNT; index++) {
        handle->sensors.channel[index] = 0U;
    }
    handle->sensors.mask = 0U;
    handle->sensors.active_count = 0U;

    handle->params.error_filter_alpha = TRACK_DEFAULT_ERROR_FILTER_ALPHA;
    handle->params.error_deadband = TRACK_DEFAULT_ERROR_DEADBAND;
    handle->params.wheel_kp = TRACK_DEFAULT_WHEEL_KP;
    handle->params.wheel_kd = TRACK_DEFAULT_WHEEL_KD;
    handle->params.error_brake_gain = TRACK_DEFAULT_ERROR_BRAKE_GAIN;
    handle->params.base_speed = TRACK_LINE_BASE_SPEED;
    handle->params.target_speed_min = TRACK_DEFAULT_TARGET_SPEED_MIN;
    handle->params.target_speed_limit = TRACK_DEFAULT_TARGET_SPEED_LIMIT;
    handle->params.diff_limit = TRACK_DEFAULT_DIFF_LIMIT;
    handle->params.diff_slew_step = TRACK_DEFAULT_DIFF_SLEW_STEP;
    handle->params.wheel_trim = TRACK_DEFAULT_WHEEL_TRIM;

    handle->pattern = Track_ClassifyPattern(&handle->sensors);
    handle->control_pattern = handle->pattern;
    handle->control_candidate_pattern = handle->pattern;
    handle->control_candidate_count = 0U;
    handle->position_error = 0.0f;
    handle->filtered_error = 0.0f;
    handle->last_valid_error = 0.0f;
    handle->last_error_for_diff = 0.0f;
    handle->wheel_diff_command = 0.0f;
    handle->base_speed = 0;
    handle->speed_diff = 0;
    handle->last_valid_diff = 0;
    handle->left_target_speed = 0;
    handle->right_target_speed = 0;
    handle->left_unscaled_target_speed = 0;
    handle->right_unscaled_target_speed = 0;
    handle->last_pattern = handle->control_pattern;
    handle->lost_hold_active = 0U;
    handle->lost_hold_direction = 0;
    handle->lost_hold_ticks = 0U;

    /* No physical sensor is attached during initialization. Keep outputs zero. */
}

void Track_SetLineBaseSpeed(TrackHandle *handle, int16_t base_speed)
{
    if (handle == 0) {
        return;
    }

    handle->params.base_speed = Track_ClampS16(
        base_speed, 0, handle->params.target_speed_limit);
}

void Track_UpdateFromSample(TrackHandle *handle, const TrackSensorSample *sample)
{
    TrackPatternClass control_pattern;

    if ((handle == 0) || (sample == 0)) {
        return;
    }
    Track_CopySensors(&handle->sensors, sample);
    handle->pattern = Track_ClassifyPattern(&handle->sensors);
    handle->control_pattern = handle->pattern;
    handle->control_candidate_pattern = handle->pattern;
    handle->control_candidate_count = 0U;
    control_pattern = handle->control_pattern;

    if (control_pattern == TRACK_PATTERN_ALL_WHITE) {
        Track_RunLostHold(handle);
        handle->last_pattern = control_pattern;
        return;
    }

    handle->lost_hold_active = 0U;
    handle->lost_hold_ticks = 0U;
    handle->position_error = Track_ComputeError(handle);
    handle->last_valid_error = handle->position_error;
    handle->filtered_error +=
        handle->params.error_filter_alpha * (handle->position_error - handle->filtered_error);
    Track_RunNormal(handle);
    handle->last_pattern = control_pattern;
}

void Track_ApplyOutputScale(TrackHandle *handle, float output_scale)
{
    if (handle == 0) {
        return;
    }

    if (output_scale < 0.0f) {
        output_scale = 0.0f;
    } else if (output_scale > 1.0f) {
        output_scale = 1.0f;
    }

    handle->left_target_speed = Track_RoundFloatToS16(
        (float) handle->left_unscaled_target_speed * output_scale);
    handle->right_target_speed = Track_RoundFloatToS16(
        (float) handle->right_unscaled_target_speed * output_scale);
}
