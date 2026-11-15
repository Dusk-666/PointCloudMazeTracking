#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>
#include "Board.h"

/* AT8236 dual-channel module: left wheel AIN1/AIN2, right wheel BIN1/BIN2. */

#define MOTOR_DEFAULT_TARGET_LIMIT                   325
#define MOTOR_DEFAULT_TARGET_RAMP_STEP               4
#define MOTOR_DEFAULT_PWM_MAX_LIMIT                  325
#define MOTOR_DEFAULT_LEFT_WHEEL_SCALE               1.08f
#define MOTOR_DEFAULT_RIGHT_WHEEL_SCALE              1.0f
#define MOTOR_DEFAULT_SPEED_KP                       3.0f
#define MOTOR_DEFAULT_SPEED_KI                       0.15f
#define MOTOR_DEFAULT_SPEED_KD                       0.0f
#define MOTOR_DEFAULT_INTEGRAL_LIMIT                 120.0f

typedef struct {
    float kp;
    float ki;
    float kd;
    float integral;
    float last_error;
    float output;
} MotorPidState;

typedef struct {
    int16_t target_limit;
    int16_t target_ramp_step;
    float left_wheel_scale;
    float right_wheel_scale;
} MotorParams;

typedef struct {
    uint16_t pwm_period;
    int16_t left_pwm_limit;
    int16_t right_pwm_limit;
    MotorParams params;
    int16_t requested_left_target;
    int16_t requested_right_target;
    int16_t ramped_left_target;
    int16_t ramped_right_target;
    int16_t left_pwm_output;
    int16_t right_pwm_output;
    MotorPidState left_pid;
    MotorPidState right_pid;
} MotorHandle;

void Motor_Init(MotorHandle *handle);
void Motor_SetTargetSpeed(MotorHandle *handle, int16_t left_target_speed, int16_t right_target_speed);
void Motor_SetDutyPercent(MotorHandle *handle, int16_t left_percent, int16_t right_percent);
void Motor_UpdateOpenLoop(MotorHandle *handle);
void Motor_UpdateClosedLoop(MotorHandle *handle, int16_t left_speed_feedback, int16_t right_speed_feedback);
void Motor_Stop(MotorHandle *handle);

#endif
