#ifndef TRACK_H
#define TRACK_H

#include <stdint.h>

#define TRACK_CONTROL_PERIOD_MS                     10U
#define TRACK_PATTERN_CONFIRM_COUNT                 5U
#define TRACK_LOST_HOLD_MS                          400U
#define TRACK_LOST_HOLD_TICKS                       \
    ((TRACK_LOST_HOLD_MS + TRACK_CONTROL_PERIOD_MS - 1U) / TRACK_CONTROL_PERIOD_MS)
#define TRACK_LOST_HOLD_FORCED_DIFF                 60

#define TRACK_SENSOR_CHANNEL_COUNT                  8U
#define TRACK_DEFAULT_ERROR_FILTER_ALPHA            0.5f
#define TRACK_DEFAULT_ERROR_DEADBAND                0.06f
#define TRACK_DEFAULT_WHEEL_KP                      43.2f
#define TRACK_DEFAULT_WHEEL_KD                      3.6f
#define TRACK_DEFAULT_ERROR_BRAKE_GAIN              4.5f

#define TRACK_DEFAULT_BASE_SPEED                    165
#define TRACK_LINE_BASE_SPEED                       275
#define TRACK_LOST_BASE_SPEED                       185
#define TRACK_DEFAULT_ALL_BLACK_SPEED               TRACK_DEFAULT_BASE_SPEED
#define TRACK_DEFAULT_TARGET_SPEED_LIMIT            325
#define TRACK_DEFAULT_TARGET_SPEED_MIN              1
#define TRACK_DEFAULT_DIFF_LIMIT                    108
#define TRACK_DEFAULT_DIFF_SLEW_STEP                8
#define TRACK_DEFAULT_WHEEL_TRIM                    0.0f

typedef enum {
    TRACK_PATTERN_LINE = 0,
    TRACK_PATTERN_ALL_WHITE,
    TRACK_PATTERN_ALL_BLACK
} TrackPatternClass;

typedef struct {
    uint8_t channel[TRACK_SENSOR_CHANNEL_COUNT];
    uint8_t mask;
    uint8_t active_count;
} TrackSensorSample;

typedef struct {
    float error_filter_alpha;
    float error_deadband;
    float wheel_kp;
    float wheel_kd;
    float error_brake_gain;
    int16_t base_speed;
    int16_t target_speed_min;
    int16_t target_speed_limit;
    int16_t diff_limit;
    int16_t diff_slew_step;
    float wheel_trim;
} TrackParams;

typedef struct {
    TrackPatternClass pattern;
    TrackPatternClass control_pattern;
    TrackPatternClass control_candidate_pattern;
    TrackSensorSample sensors;
    TrackParams params;
    float position_error;
    float filtered_error;
    float last_valid_error;
    float last_error_for_diff;
    float wheel_diff_command;
    int16_t base_speed;
    int16_t speed_diff;
    int16_t last_valid_diff;
    int16_t left_target_speed;
    int16_t right_target_speed;
    int16_t left_unscaled_target_speed;
    int16_t right_unscaled_target_speed;
    TrackPatternClass last_pattern;
    uint8_t control_candidate_count;
    uint8_t lost_hold_active;
    int8_t lost_hold_direction;
    uint16_t lost_hold_ticks;
} TrackHandle;

void Track_Init(TrackHandle *handle);
void Track_SetLineBaseSpeed(TrackHandle *handle, int16_t base_speed);
/* Caller supplies sensor bits; the excluded LineFollowerGpio8Ch driver is not built. */
void Track_UpdateFromSample(TrackHandle *handle, const TrackSensorSample *sample);
void Track_ApplyOutputScale(TrackHandle *handle, float output_scale);

#endif
