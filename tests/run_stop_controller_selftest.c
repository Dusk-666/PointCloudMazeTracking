#include <assert.h>

#include "RunStopController.h"

static TrackSensorSample RunStopControllerSelfTest_Sample(uint8_t s2, uint8_t s3,
    uint8_t active_count)
{
    TrackSensorSample sample = { { 0U }, 0U, 0U };

    sample.channel[1] = s2;
    sample.channel[2] = s3;
    sample.active_count = active_count;
    return sample;
}

static RunStopDecision RunStopControllerSelfTest_Update(RunStopController *controller,
    uint32_t current_ms, uint8_t s2, uint8_t s3, uint8_t active_count)
{
    TrackSensorSample sample = RunStopControllerSelfTest_Sample(s2, s3, active_count);

    return RunStopController_Update(controller, &sample, current_ms);
}

static void RunStopControllerSelfTest_Mode2StopsAfterStartupGracePeriod(void)
{
    RunStopController controller;
    RunStopDecision decision;

    RunStopController_Start(&controller, RUN_STOP_MODE_MODE2, 0U);
    decision = RunStopControllerSelfTest_Update(&controller, 0U, 1U, 1U,
        RUN_STOP_MODE2_STOP_ACTIVE_COUNT - 1U);
    assert(decision.state == RUN_STOP_STATE_ARMING);
    assert(decision.stop_requested == 0U);

    decision = RunStopControllerSelfTest_Update(&controller, 10U, 1U, 1U,
        RUN_STOP_MODE2_STOP_ACTIVE_COUNT);
    assert(decision.state == RUN_STOP_STATE_ARMING);
    assert(decision.stop_requested == 0U);
    assert(decision.complete == 0U);

    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_STARTUP_IGNORE_STOP_MS, 1U, 1U, RUN_STOP_MODE2_STOP_ACTIVE_COUNT);
    assert(decision.state == RUN_STOP_STATE_DONE);
    assert(decision.stop_requested != 0U);
    assert(decision.complete != 0U);
    assert(decision.drive_scale == 0.0f);

    RunStopController_Start(&controller, RUN_STOP_MODE_MODE2, 0U);
    decision = RunStopControllerSelfTest_Update(&controller, 100U, 1U, 0U, 1U);
    assert(decision.state == RUN_STOP_STATE_ARMING);
    assert(decision.stop_requested == 0U);
    assert(decision.complete == 0U);
}

static void RunStopControllerSelfTest_Mode5And6DelayThenRamp(void)
{
    RunStopController controller;
    RunStopDecision decision;

    RunStopController_Start(&controller, RUN_STOP_MODE_MODE5, 0U);
    decision = RunStopControllerSelfTest_Update(&controller, 100U, 1U, 0U, 1U);
    assert(decision.state == RUN_STOP_STATE_ARMING);
    assert(decision.stop_requested == 0U);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_STARTUP_IGNORE_STOP_MS, 1U, 0U, 1U);
    assert(decision.state == RUN_STOP_STATE_WAIT_STOP_DELAY);
    assert(decision.stop_requested == 0U);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_STARTUP_IGNORE_STOP_MS + RUN_STOP_MODE5_6_TRACK_AFTER_DETECT_MS - 1U,
        0U, 0U, 0U);
    assert(decision.state == RUN_STOP_STATE_WAIT_STOP_DELAY);
    assert(decision.drive_scale == 1.0f);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_STARTUP_IGNORE_STOP_MS + RUN_STOP_MODE5_6_TRACK_AFTER_DETECT_MS,
        0U, 0U, 0U);
    assert(decision.state == RUN_STOP_STATE_RAMP_STOP);
    assert(decision.stop_requested != 0U);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_STARTUP_IGNORE_STOP_MS + RUN_STOP_MODE5_6_TRACK_AFTER_DETECT_MS + 1U,
        0U, 0U, 0U);
    assert(decision.drive_scale < 1.0f);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_STARTUP_IGNORE_STOP_MS + RUN_STOP_MODE5_6_TRACK_AFTER_DETECT_MS + RUN_STOP_RAMP_MS,
        0U, 0U, 0U);
    assert(decision.state == RUN_STOP_STATE_DONE);
    assert(decision.complete != 0U);
    assert(decision.drive_scale == 0.0f);

    RunStopController_Start(&controller, RUN_STOP_MODE_MODE6, 0U);
    decision = RunStopControllerSelfTest_Update(&controller, 100U, 1U, 0U, 1U);
    assert(decision.state == RUN_STOP_STATE_ARMING);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_STARTUP_IGNORE_STOP_MS, 1U, 0U, 1U);
    assert(decision.state == RUN_STOP_STATE_WAIT_STOP_DELAY);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_STARTUP_IGNORE_STOP_MS + RUN_STOP_MODE5_6_TRACK_AFTER_DETECT_MS,
        0U, 0U, 0U);
    assert(decision.state == RUN_STOP_STATE_RAMP_STOP);
    assert(decision.stop_requested != 0U);
}

static void RunStopControllerSelfTest_Mode4StopsAfterEightSeconds(void)
{
    RunStopController controller;
    RunStopDecision decision;

    RunStopController_Start(&controller, RUN_STOP_MODE_MODE4, 0U);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_MODE4_STOP_MS - 1U, 1U, 1U, 2U);
    assert(decision.stop_requested == 0U);
    decision = RunStopControllerSelfTest_Update(&controller,
        RUN_STOP_MODE4_STOP_MS, 0U, 0U, 0U);
    assert(decision.state == RUN_STOP_STATE_DONE);
    assert(decision.stop_requested != 0U);
    assert(decision.complete != 0U);
    assert(decision.drive_scale == 0.0f);
}

int main(void)
{
    RunStopControllerSelfTest_Mode2StopsAfterStartupGracePeriod();
    RunStopControllerSelfTest_Mode5And6DelayThenRamp();
    RunStopControllerSelfTest_Mode4StopsAfterEightSeconds();
    return 0;
}
