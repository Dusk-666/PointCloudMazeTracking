#include "Motor.h"

static int16_t Motor_ClampS16(int32_t input_value, int16_t lower_limit, int16_t upper_limit)
{
    if (input_value < lower_limit) {
        return lower_limit;
    }

    if (input_value > upper_limit) {
        return upper_limit;
    }

    return (int16_t) input_value;
}

static uint16_t Motor_AbsS16(int16_t input_value)
{
    return (uint16_t)((input_value >= 0) ? input_value : -(int32_t)input_value);
}

static int16_t Motor_RoundFloatToS16(float input_value)
{
    if (input_value >= 0.0f) {
        return (int16_t) (input_value + 0.5f);
    }

    return (int16_t) (input_value - 0.5f);
}

static float Motor_ClampFloat(float input_value, float lower_limit, float upper_limit)
{
    if (input_value < lower_limit) {
        return lower_limit;
    }

    if (input_value > upper_limit) {
        return upper_limit;
    }

    return input_value;
}

static int16_t Motor_RampTarget(int16_t current_value, int16_t target_value, int16_t step_per_cycle)
{
    if (current_value < target_value) {
        current_value += step_per_cycle;
        if (current_value > target_value) {
            current_value = target_value;
        }
    } else if (current_value > target_value) {
        current_value -= step_per_cycle;
        if (current_value < target_value) {
            current_value = target_value;
        }
    }

    return current_value;
}

static void Motor_ApplySingleWheel(uint8_t forward_channel, uint8_t reverse_channel,
    int16_t pwm_output, int16_t pwm_limit)
{
    int16_t clamped_output = Motor_ClampS16(pwm_output, (int16_t) (-pwm_limit), pwm_limit);
    uint16_t duty_counts = (uint16_t)(((uint32_t)Motor_AbsS16(clamped_output) *
        BOARD_PWM_PERIOD + (uint16_t)pwm_limit / 2U) / (uint16_t)pwm_limit);

    /* Zero the inactive H-bridge input before applying PWM to the active input. */
    if (clamped_output > 0) {
        Board_SetMotorPwm(reverse_channel, 0U);
        Board_SetMotorPwm(forward_channel, duty_counts);
    } else if (clamped_output < 0) {
        Board_SetMotorPwm(forward_channel, 0U);
        Board_SetMotorPwm(reverse_channel, duty_counts);
    } else {
        Board_SetMotorPwm(forward_channel, 0U);
        Board_SetMotorPwm(reverse_channel, 0U);
    }
}

static void Motor_InitPid(MotorPidState *pid)
{
    pid->kp = MOTOR_DEFAULT_SPEED_KP;
    pid->ki = MOTOR_DEFAULT_SPEED_KI;
    pid->kd = MOTOR_DEFAULT_SPEED_KD;
    pid->integral = 0.0f;
    pid->last_error = 0.0f;
    pid->output = 0.0f;
}

static void Motor_ResetPid(MotorPidState *pid)
{
    pid->integral = 0.0f;
    pid->last_error = 0.0f;
    pid->output = 0.0f;
}

static int16_t Motor_UpdateWheelPid(
    MotorPidState *pid, int16_t target_speed, int16_t speed_feedback, int16_t pwm_limit)
{
    float error;
    float derivative;
    float output;

    if (target_speed == 0) {
        Motor_ResetPid(pid);
        return 0;
    }

    error = (float) target_speed - (float) speed_feedback;
    pid->integral = Motor_ClampFloat(
        pid->integral + error, -MOTOR_DEFAULT_INTEGRAL_LIMIT, MOTOR_DEFAULT_INTEGRAL_LIMIT);
    derivative = error - pid->last_error;
    output = (pid->kp * error) + (pid->ki * pid->integral) + (pid->kd * derivative);
    output = Motor_ClampFloat(output, (float) (-pwm_limit), (float) pwm_limit);

    pid->last_error = error;
    pid->output = output;

    return Motor_ClampS16(Motor_RoundFloatToS16(output), (int16_t) (-pwm_limit), pwm_limit);
}

void Motor_Init(MotorHandle *handle)
{
    int16_t timer_pwm_limit;
    int16_t pwm_limit;
    int16_t left_pwm_limit;
    int16_t right_pwm_limit;

    if (handle == 0) {
        return;
    }
    handle->pwm_period = BOARD_PWM_PERIOD;
    handle->params.target_limit = MOTOR_DEFAULT_TARGET_LIMIT;
    handle->params.target_ramp_step = MOTOR_DEFAULT_TARGET_RAMP_STEP;
    handle->params.left_wheel_scale = MOTOR_DEFAULT_LEFT_WHEEL_SCALE;
    handle->params.right_wheel_scale = MOTOR_DEFAULT_RIGHT_WHEEL_SCALE;
    handle->requested_left_target = 0;
    handle->requested_right_target = 0;
    handle->ramped_left_target = 0;
    handle->ramped_right_target = 0;
    handle->left_pwm_output = 0;
    handle->right_pwm_output = 0;
    Motor_InitPid(&handle->left_pid);
    Motor_InitPid(&handle->right_pid);

    timer_pwm_limit = (int16_t) handle->pwm_period;
    pwm_limit = Motor_ClampS16(MOTOR_DEFAULT_PWM_MAX_LIMIT, 0, timer_pwm_limit);
    left_pwm_limit = Motor_ClampS16(
        Motor_RoundFloatToS16((float) pwm_limit * handle->params.left_wheel_scale), 0, timer_pwm_limit);
    right_pwm_limit = Motor_ClampS16(
        Motor_RoundFloatToS16((float) pwm_limit * handle->params.right_wheel_scale), 0, timer_pwm_limit);
    handle->left_pwm_limit = left_pwm_limit;
    handle->right_pwm_limit = right_pwm_limit;

    Motor_Stop(handle);
}

void Motor_SetTargetSpeed(MotorHandle *handle, int16_t left_target_speed, int16_t right_target_speed)
{
    int16_t left_target_limit = Motor_ClampS16(
        Motor_RoundFloatToS16((float) handle->params.target_limit * handle->params.left_wheel_scale),
        0, handle->left_pwm_limit);
    int16_t right_target_limit = Motor_ClampS16(
        Motor_RoundFloatToS16((float) handle->params.target_limit * handle->params.right_wheel_scale),
        0, handle->right_pwm_limit);

    handle->requested_left_target = Motor_ClampS16(
        Motor_RoundFloatToS16((float) left_target_speed * handle->params.left_wheel_scale),
        (int16_t) (-left_target_limit), left_target_limit);
    handle->requested_right_target = Motor_ClampS16(
        Motor_RoundFloatToS16((float) right_target_speed * handle->params.right_wheel_scale),
        (int16_t) (-right_target_limit), right_target_limit);
}

void Motor_SetDutyPercent(MotorHandle *handle, int16_t left_percent, int16_t right_percent)
{
    if (handle == 0) {
        return;
    }
    left_percent = Motor_ClampS16(left_percent, -100, 100);
    right_percent = Motor_ClampS16(right_percent, -100, 100);
    Motor_ApplySingleWheel(BOARD_MOTOR_BIN1_CHANNEL, BOARD_MOTOR_BIN2_CHANNEL,
        left_percent, 100);
    /* The measured right-wheel polarity is reversed relative to AIN1/AIN2. */
    Motor_ApplySingleWheel(BOARD_MOTOR_AIN1_CHANNEL, BOARD_MOTOR_AIN2_CHANNEL,
        (int16_t)(-right_percent), 100);
}

void Motor_UpdateOpenLoop(MotorHandle *handle)
{
    handle->ramped_left_target = Motor_RampTarget(
        handle->ramped_left_target, handle->requested_left_target, handle->params.target_ramp_step);
    handle->ramped_right_target = Motor_RampTarget(
        handle->ramped_right_target, handle->requested_right_target, handle->params.target_ramp_step);

    handle->left_pwm_output = Motor_ClampS16(
        handle->ramped_left_target, (int16_t) (-handle->left_pwm_limit), handle->left_pwm_limit);
    handle->right_pwm_output = Motor_ClampS16(
        handle->ramped_right_target, (int16_t) (-handle->right_pwm_limit), handle->right_pwm_limit);

    Motor_ApplySingleWheel(BOARD_MOTOR_BIN1_CHANNEL, BOARD_MOTOR_BIN2_CHANNEL,
        handle->left_pwm_output, handle->left_pwm_limit);
    /* AIN is wired to the physical right wheel with reversed polarity. */
    Motor_ApplySingleWheel(BOARD_MOTOR_AIN1_CHANNEL, BOARD_MOTOR_AIN2_CHANNEL,
        (int16_t)(-handle->right_pwm_output), handle->right_pwm_limit);
}

void Motor_UpdateClosedLoop(MotorHandle *handle, int16_t left_speed_feedback, int16_t right_speed_feedback)
{
    if (handle->requested_left_target == 0) {
        handle->ramped_left_target = 0;
    } else {
        handle->ramped_left_target = Motor_RampTarget(
            handle->ramped_left_target, handle->requested_left_target, handle->params.target_ramp_step);
    }

    if (handle->requested_right_target == 0) {
        handle->ramped_right_target = 0;
    } else {
        handle->ramped_right_target = Motor_RampTarget(
            handle->ramped_right_target, handle->requested_right_target, handle->params.target_ramp_step);
    }

    handle->left_pwm_output = Motor_UpdateWheelPid(
        &handle->left_pid, handle->ramped_left_target, left_speed_feedback, handle->left_pwm_limit);
    handle->right_pwm_output = Motor_UpdateWheelPid(
        &handle->right_pid, handle->ramped_right_target, right_speed_feedback, handle->right_pwm_limit);

    Motor_ApplySingleWheel(BOARD_MOTOR_BIN1_CHANNEL, BOARD_MOTOR_BIN2_CHANNEL,
        handle->left_pwm_output, handle->left_pwm_limit);
    Motor_ApplySingleWheel(BOARD_MOTOR_AIN1_CHANNEL, BOARD_MOTOR_AIN2_CHANNEL,
        (int16_t)(-handle->right_pwm_output), handle->right_pwm_limit);
}

void Motor_Stop(MotorHandle *handle)
{
    handle->requested_left_target = 0;
    handle->requested_right_target = 0;
    handle->ramped_left_target = 0;
    handle->ramped_right_target = 0;
    handle->left_pwm_output = 0;
    handle->right_pwm_output = 0;
    Motor_ResetPid(&handle->left_pid);
    Motor_ResetPid(&handle->right_pid);

    Board_MotorAllOff();
}
