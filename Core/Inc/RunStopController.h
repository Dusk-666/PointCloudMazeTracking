#ifndef RUN_STOP_CONTROLLER_H
#define RUN_STOP_CONTROLLER_H

#include <stdint.h>

#include "Track.h"

#define RUN_STOP_RAMP_MS                          150U
#define RUN_STOP_STARTUP_IGNORE_STOP_MS           1000U
#define RUN_STOP_MODE2_STOP_ACTIVE_COUNT           4U
#define RUN_STOP_MODE5_6_TRACK_AFTER_DETECT_MS    2000U
#define RUN_STOP_MODE4_STOP_MS                    8000U

typedef enum {
    RUN_STOP_MODE_NONE = 0,
    RUN_STOP_MODE_MODE2,
    RUN_STOP_MODE_MODE4,
    RUN_STOP_MODE_MODE5,
    RUN_STOP_MODE_MODE6
} RunStopMode;

typedef enum {
    RUN_STOP_STATE_IDLE = 0,
    RUN_STOP_STATE_ARMING,
    RUN_STOP_STATE_WAIT_STOP_DELAY,
    RUN_STOP_STATE_RAMP_STOP,
    RUN_STOP_STATE_DONE
} RunStopState;

typedef struct {
    RunStopState state;
    uint8_t stop_requested;
    uint8_t complete;
    float drive_scale;
} RunStopDecision;

typedef struct {
    RunStopMode mode;
    RunStopState state;
    uint32_t run_start_ms;
    uint32_t finish_detected_ms;
    uint32_t ramp_start_ms;
    uint8_t stop_latched;
} RunStopController;

void RunStopController_Reset(RunStopController *controller);
void RunStopController_Start(
    RunStopController *controller, RunStopMode mode, uint32_t start_ms);
RunStopDecision RunStopController_Update(RunStopController *controller,
    const TrackSensorSample *sample, uint32_t current_ms);

#endif
