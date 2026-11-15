#include "RunStopController.h"

static uint8_t RunStopController_FinishLineDetected(const TrackSensorSample *sample)
{
    return ((sample != 0) && (sample->channel[1] != 0U)) ? 1U : 0U;
}

static uint8_t RunStopController_Mode2StopDetected(const TrackSensorSample *sample)
{
    return ((sample != 0) &&
        (sample->active_count >= RUN_STOP_MODE2_STOP_ACTIVE_COUNT)) ? 1U : 0U;
}

static uint8_t RunStopController_ModeUsesDelayedFinishLine(RunStopMode mode)
{
    return ((mode == RUN_STOP_MODE_MODE5) ||
        (mode == RUN_STOP_MODE_MODE6)) ? 1U : 0U;
}

static RunStopDecision RunStopController_MakeDecision(
    const RunStopController *controller, float drive_scale)
{
    RunStopDecision decision;

    decision.state = controller->state;
    decision.stop_requested = controller->stop_latched;
    decision.complete = (controller->state == RUN_STOP_STATE_DONE) ? 1U : 0U;
    decision.drive_scale = drive_scale;
    return decision;
}

static void RunStopController_RequestStop(
    RunStopController *controller, uint32_t current_ms)
{
    controller->stop_latched = 1U;
    controller->ramp_start_ms = current_ms;
    controller->state = RUN_STOP_STATE_RAMP_STOP;
}

void RunStopController_Reset(RunStopController *controller)
{
    if (controller == 0) {
        return;
    }

    controller->mode = RUN_STOP_MODE_NONE;
    controller->state = RUN_STOP_STATE_IDLE;
    controller->run_start_ms = 0U;
    controller->finish_detected_ms = 0U;
    controller->ramp_start_ms = 0U;
    controller->stop_latched = 0U;
}

void RunStopController_Start(
    RunStopController *controller, RunStopMode mode, uint32_t start_ms)
{
    if (controller == 0) {
        return;
    }

    RunStopController_Reset(controller);
    controller->mode = mode;
    controller->run_start_ms = start_ms;
    controller->state = (mode == RUN_STOP_MODE_NONE) ? RUN_STOP_STATE_IDLE :
        RUN_STOP_STATE_ARMING;
}

RunStopDecision RunStopController_Update(RunStopController *controller,
    const TrackSensorSample *sample, uint32_t current_ms)
{
    uint32_t elapsed_ms;

    if (controller == 0) {
        RunStopDecision decision = { RUN_STOP_STATE_IDLE, 0U, 0U, 0.0f };

        return decision;
    }

    if (controller->state == RUN_STOP_STATE_DONE) {
        return RunStopController_MakeDecision(controller, 0.0f);
    }

    elapsed_ms = (uint32_t) (current_ms - controller->run_start_ms);
    if (elapsed_ms < RUN_STOP_STARTUP_IGNORE_STOP_MS) {
        return RunStopController_MakeDecision(controller, 1.0f);
    }

    if (controller->state == RUN_STOP_STATE_RAMP_STOP) {
        elapsed_ms = (uint32_t) (current_ms - controller->ramp_start_ms);
        if (elapsed_ms >= RUN_STOP_RAMP_MS) {
            controller->state = RUN_STOP_STATE_DONE;
            return RunStopController_MakeDecision(controller, 0.0f);
        }

        return RunStopController_MakeDecision(controller,
            (float) (RUN_STOP_RAMP_MS - elapsed_ms) / (float) RUN_STOP_RAMP_MS);
    }

    if (controller->state == RUN_STOP_STATE_WAIT_STOP_DELAY) {
        elapsed_ms = (uint32_t) (current_ms - controller->finish_detected_ms);
        if (elapsed_ms >= RUN_STOP_MODE5_6_TRACK_AFTER_DETECT_MS) {
            RunStopController_RequestStop(controller, current_ms);
        }
        return RunStopController_MakeDecision(controller, 1.0f);
    }

    if (controller->mode == RUN_STOP_MODE_MODE4) {
        if (elapsed_ms >= RUN_STOP_MODE4_STOP_MS) {
            controller->stop_latched = 1U;
            controller->state = RUN_STOP_STATE_DONE;
            return RunStopController_MakeDecision(controller, 0.0f);
        }
        return RunStopController_MakeDecision(controller, 1.0f);
    }

    if (controller->mode == RUN_STOP_MODE_MODE2) {
        if (RunStopController_Mode2StopDetected(sample) != 0U) {
            controller->stop_latched = 1U;
            controller->state = RUN_STOP_STATE_DONE;
            return RunStopController_MakeDecision(controller, 0.0f);
        }
    } else if ((RunStopController_ModeUsesDelayedFinishLine(controller->mode) != 0U) &&
        (RunStopController_FinishLineDetected(sample) != 0U)) {

        controller->finish_detected_ms = current_ms;
        controller->state = RUN_STOP_STATE_WAIT_STOP_DELAY;
    }

    return RunStopController_MakeDecision(controller, 1.0f);
}
