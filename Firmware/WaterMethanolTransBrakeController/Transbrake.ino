// Trans-Brake Control
//
// This tab contains the trans-brake subsystem. It intentionally
// stays independent from methanol spray decisions. A methanol sensor fault or
// spray cut does not rewrite the trans-brake state machine, and trans-brake input
// activity does not become a methanol spray request.
//
// Electrical meaning:
//
// - GPIO18 is the main active-high trans-brake output. HIGH applies the brake.
// - GPIO5 is the active-high auxiliary output. It is HIGH only while the brake
//   input is held and the trans-brake is effectively armed.
// - Brake, bump, arm, and mode inputs are active low and use pull-ups. A closed
//   switch therefore reads LOW and means pressed, held, or armed.
//
// Operating meaning:
//
// - Normal brake hold is a solid HIGH output.
// - A bump temporarily PWM-releases and reapplies that output.
// - Single Shot runs the configured number of PWM cycles once per button press.
// - Continuous keeps PWM active while the bump input remains held.
// - The maximum bump timer returns the output to solid brake hold; it does not
//   release the vehicle by forcing the trans-brake output LOW.
//
// GPIO18 follows the command directly, as before B-189. Pin-status reporting
// does not gate output or create a reboot-only lockout. Keep state ownership
// and generation checks from v4.0.7; this rollback is not a timer redesign.

namespace {  // Starts a private namespace for helpers in this source file.

// Describe what the timing engine is currently doing to the physical output.
enum TbPwmMode : uint8_t {  // Starts the control block that follows this statement.
  TB_PWM_SOLID_LOW = 0,  // Updates TB_PWM_SOLID_LOW for the next controller pass.
  TB_PWM_SOLID_HIGH = 1,  // Updates TB_PWM_SOLID_HIGH for the next controller pass.
  TB_PWM_CONT = 2,  // Updates TB_PWM_CONT for the next controller pass.
  TB_PWM_SHOT = 3  // Updates TB_PWM_SHOT for the next controller pass.
};  // Closes the current code block or declaration.

// Provide a user-facing operating state that is simpler than the timer details.
// Api.ino turns these values into OFF, BRAKE HOLD, BUMP PWM, or FORCED text.
enum TbOutputState : uint8_t {  // Starts the control block that follows this statement.
  TB_OUTPUT_OFF = 0,  // Updates TB_OUTPUT_OFF for the next controller pass.
  TB_OUTPUT_HOLD = 1,  // Updates TB_OUTPUT_HOLD for the next controller pass.
  TB_OUTPUT_BUMP = 2,  // Updates TB_OUTPUT_BUMP for the next controller pass.
  TB_OUTPUT_FORCED = 3  // Updates TB_OUTPUT_FORCED for the next controller pass.
};  // Closes the current code block or declaration.

// Timer-callback state. These values are volatile because esp_timer can update
// them between normal control-task instructions.
static volatile TbPwmMode g_tbPwmMode = TB_PWM_SOLID_LOW;  // Declares g_tbPwmMode for use by the controller.
static volatile bool g_tbLevelHigh = false;  // Declares g_tbLevelHigh for use by the controller.
static volatile uint32_t g_tbCyclesRemaining = 0;  // Declares g_tbCyclesRemaining for use by the controller.
static esp_timer_handle_t g_tbPwmTimer = nullptr;  // Declares g_tbPwmTimer for use by the controller.
// The control task runs on core 1 while esp_timer callbacks run independently.
// Serialize state/GPIO transitions and use a generation so an old callback cannot
// reassert an edge after launch, force-off, or a new bump has taken ownership.
static portMUX_TYPE g_tbPwmMux = portMUX_INITIALIZER_UNLOCKED;  // Protects trans-brake state shared by the control task and timer callback.
static volatile uint32_t g_tbPwmGeneration = 0U;  // Invalidates callbacks from an older trans-brake command generation.

// Debounced input state. Raw switch changes must remain stable before these
// values are accepted by the slower control state machine.
static bool g_tbBrakeStable = false;  // Declares g_tbBrakeStable for use by the controller.
static bool g_tbLastBrakeRaw = false;  // Declares g_tbLastBrakeRaw for use by the controller.
static uint32_t g_tbBrakeLastChangeMs = 0;  // Declares g_tbBrakeLastChangeMs for use by the controller.
static bool g_tbBumpStable = false;  // Declares g_tbBumpStable for use by the controller.
static bool g_tbLastBumpRaw = false;  // Declares g_tbLastBumpRaw for use by the controller.
static uint32_t g_tbBumpLastChangeMs = 0;  // Declares g_tbBumpLastChangeMs for use by the controller.
// Single Shot accepts one bump per press. This flag becomes true again only
// after the bump input is released.
static bool g_tbBumpRearmReady = true;  // Declares g_tbBumpRearmReady for use by the controller.

// Previous input and decision states used for edge detection and concise logs.
static bool g_tbLastModeRaw = false;  // Declares g_tbLastModeRaw for use by the controller.
static bool g_tbLastArmRaw = false;  // Declares g_tbLastArmRaw for use by the controller.
static bool g_tbLastAllow = false;  // Declares g_tbLastAllow for use by the controller.
static bool g_tbLastForced = false;  // Declares g_tbLastForced for use by the controller.
static bool g_tbLastOutputInterlockLogged = false;  // Declares g_tbLastOutputInterlockLogged for use by the controller.
// Last values printed to serial. A new [TB] line is emitted only when one of
// these externally useful states changes.
static bool g_tbLastLoggedBrake = false;  // Declares g_tbLastLoggedBrake for use by the controller.
static bool g_tbLastLoggedBump = false;  // Declares g_tbLastLoggedBump for use by the controller.
static bool g_tbLastLoggedArmed = false;  // Declares g_tbLastLoggedArmed for use by the controller.
static bool g_tbLastLoggedOutput = false;  // Declares g_tbLastLoggedOutput for use by the controller.
static bool g_tbLastLoggedOutputInterlock = false;  // Declares g_tbLastLoggedOutputInterlock for use by the controller.
static uint8_t g_tbLastLoggedMode = 0xFFU;  // Declares g_tbLastLoggedMode for use by the controller.
static uint8_t g_tbLastLoggedOutputState = 0xFFU;  // Declares g_tbLastLoggedOutputState for use by the controller.
// Microsecond timestamps used by the duty ramp and maximum-on safety deadline.
static uint32_t g_tbBumpStartUs = 0;  // Declares g_tbBumpStartUs for use by the controller.
static uint32_t g_tbBumpSafetyEndUs = 0;  // Declares g_tbBumpSafetyEndUs for use by the controller.
// The falling-edge interrupt records a bump request quickly. The normal control
// task consumes the latch and makes every actual output decision.
static volatile bool g_tbBumpLatch = false;  // Declares g_tbBumpLatch for use by the controller.
static const uint32_t TB_BUMP_ISR_DEBOUNCE_US = 8000;  // Declares TB_BUMP_ISR_DEBOUNCE_US for use by the controller.
static volatile uint32_t g_tbLastBumpIsrUs = 0;  // Declares g_tbLastBumpIsrUs for use by the controller.

// The normal input sampler applies this additional stable-time requirement.
static const uint32_t TB_BUMP_STABLE_DEBOUNCE_MS = 2;  // Declares TB_BUMP_STABLE_DEBOUNCE_MS for use by the controller.

static const char* tbModeName(uint8_t modeValue){  // Defines tbModeName and starts its implementation block.
  return (modeValue == 1U) ? "Continuous" : "Single Shot";  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

static const char* tbOutputStateName(uint8_t stateValue){  // Defines tbOutputStateName and starts its implementation block.
  switch(stateValue){  // Chooses one handling path from the value being examined.
    case TB_OUTPUT_HOLD: return "BRAKE HOLD";  // Selects this branch of the surrounding switch statement.
    case TB_OUTPUT_BUMP: return "BUMP PWM";  // Selects this branch of the surrounding switch statement.
    case TB_OUTPUT_FORCED: return "FORCED";  // Selects this branch of the surrounding switch statement.
    default: return "OFF";  // Selects this branch of the surrounding switch statement.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Print a compact state record only after something meaningful changed. This
// avoids flooding serial on every 10 ms control pass.
static void tbLogStateIfChanged(uint8_t modeValue, uint32_t nowMs){  // Defines tbLogStateIfChanged and starts its implementation block.
  if(!serial_debug_enable || !SERIAL_SPECIALTY_DIAGNOSTICS) return;  // Keep detailed trans-brake internals out of the normal stream.
  if(g_tbLastLoggedBrake == tbBrakeInputOn &&  // Checks this condition before allowing the following operation.
     g_tbLastLoggedBump == tbBumpInputOn &&  // Updates g_tbLastLoggedBump for the next controller pass.
     g_tbLastLoggedArmed == tbArmedEffective &&  // Updates g_tbLastLoggedArmed for the next controller pass.
     g_tbLastLoggedOutput == tbOutputOn &&  // Updates g_tbLastLoggedOutput for the next controller pass.
     g_tbLastLoggedOutputInterlock == tbOutputInterlock &&  // Updates g_tbLastLoggedOutputInterlock for the next controller pass.
     g_tbLastLoggedMode == modeValue &&  // Updates g_tbLastLoggedMode for the next controller pass.
     g_tbLastLoggedOutputState == tbOutputModeNow){  // Updates g_tbLastLoggedOutputState for the next controller pass.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  Serial.printf("[TB] nowMs=%lu armed=%s brake=%s bump=%s mode=%s out=%s state=%s block=%s pwmMode=%u pwmLevelHigh=%d bumpLatch=%d rearm=%d cycles=%lu timerCreated=%d timerStart=%ld lastDelayUs=%lu\n",  // Writes the diagnostic message used to understand this controller step.
                (unsigned long)nowMs,  // Continues the expression or argument list from the preceding line.
                tbArmedEffective ? "ON" : "OFF",  // Continues the expression from the preceding line.
                tbBrakeInputOn ? "HELD" : "RELEASED",  // Continues the expression from the preceding line.
                tbBumpInputOn ? "PRESSED" : "RELEASED",  // Continues the expression from the preceding line.
                tbModeName(modeValue),  // Calls tbModeName to perform this controller operation.
                tbOutputOn ? "ON" : "OFF",  // Continues the expression from the preceding line.
                tbOutputStateName(tbOutputModeNow),  // Calls tbOutputStateName to perform this controller operation.
                tbOutputInterlock ? "ON" : "OFF",  // Continues the expression from the preceding line.
                (unsigned)tbPwmModeNow, tbPwmLevelHighNow ? 1 : 0,  // Continues the expression or argument list from the preceding line.
                tbBumpLatchPending ? 1 : 0, tbBumpRearmReadyNow ? 1 : 0,  // Continues the expression from the preceding line.
                (unsigned long)tbCyclesRemainingNow, tbPwmTimerCreated ? 1 : 0,  // Continues the expression or argument list from the preceding line.
                (long)tbPwmTimerStartResult, (unsigned long)tbPwmLastDelayUs);  // Continues the expression or argument list from the preceding line.
  g_tbLastLoggedBrake = tbBrakeInputOn;  // Updates g_tbLastLoggedBrake for the next controller pass.
  g_tbLastLoggedBump = tbBumpInputOn;  // Updates g_tbLastLoggedBump for the next controller pass.
  g_tbLastLoggedArmed = tbArmedEffective;  // Updates g_tbLastLoggedArmed for the next controller pass.
  g_tbLastLoggedOutput = tbOutputOn;  // Updates g_tbLastLoggedOutput for the next controller pass.
  g_tbLastLoggedOutputInterlock = tbOutputInterlock;  // Updates g_tbLastLoggedOutputInterlock for the next controller pass.
  g_tbLastLoggedMode = modeValue;  // Updates g_tbLastLoggedMode for the next controller pass.
  g_tbLastLoggedOutputState = tbOutputModeNow;  // Updates g_tbLastLoggedOutputState for the next controller pass.
}  // Closes the current code block or declaration.

// Resolve Test Section mode forcing before falling back to the saved mode.
// 0 means Single Shot and 1 means Continuous.
static inline uint8_t tbEffectiveModeValue(const RuntimeConfigSnapshot &cfg){  // Defines tbEffectiveModeValue and starts its implementation block.
  if(cfg.forceTbModeOverride == 1U) return 0U;  // Checks this condition before allowing the following operation.
  if(cfg.forceTbModeOverride == 2U) return 1U;  // Checks this condition before allowing the following operation.
  return (cfg.tbMode > 0U) ? 1U : 0U;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Convert one pull-up input into positive logic for the rest of the program.
// LOW at the connector becomes true inside the state machine.
static inline bool tbReadActiveLowPin(int pin){  // Defines tbReadActiveLowPin and starts its implementation block.
  if(pin < 0) return false;  // Checks this condition before allowing the following operation.
  return digitalRead(pin) == LOW;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Resolve Test Section brake forcing. Force value 1 means released, value 2
// means held, and value 0 reads the physical GPIO19 switch.
static inline bool tbBrakeInputRaw(const RuntimeConfigSnapshot &cfg){  // Defines tbBrakeInputRaw and starts its implementation block.
  if(cfg.forceTbBrakeMode == 1U) return false;  // Checks this condition before allowing the following operation.
  if(cfg.forceTbBrakeMode == 2U) return true;  // Checks this condition before allowing the following operation.
  return tbReadActiveLowPin(PIN_TB_BRAKE);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Resolve the bump-button force using the same 0/1/2 convention.
static inline bool tbBumpInputRaw(const RuntimeConfigSnapshot &cfg){  // Defines tbBumpInputRaw and starts its implementation block.
  if(cfg.forceTbBumpMode == 1U) return false;  // Checks this condition before allowing the following operation.
  if(cfg.forceTbBumpMode == 2U) return true;  // Checks this condition before allowing the following operation.
  return tbReadActiveLowPin(PIN_TB_BUMP);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Resolve the arm-input force before reading physical GPIO13.
static inline bool tbArmInputRaw(const RuntimeConfigSnapshot &cfg){  // Defines tbArmInputRaw and starts its implementation block.
  if(cfg.forceTbArmMode == 1U) return false;  // Checks this condition before allowing the following operation.
  if(cfg.forceTbArmMode == 2U) return true;  // Checks this condition before allowing the following operation.
  return tbReadActiveLowPin(PIN_TB_ARM);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// The physical mode button is not value-forced. Its press toggles the saved
// mode; the separate mode override chooses an effective mode for bench testing.
static inline bool tbModeInputRaw(){  // Defines tbModeInputRaw and starts its implementation block.
  return tbReadActiveLowPin(PIN_TB_MODE);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Convert the saved frequency in hertz to one complete PWM period in
// microseconds. The one-hertz fallback prevents division by zero.
static inline uint32_t tbPeriodUs(){  // Defines tbPeriodUs and starts its implementation block.
  const float hz = (tb_pwm_hz > 0.0f) ? tb_pwm_hz : 1.0f;  // Declares hz for use by the controller.
  return max(1UL, (uint32_t)lroundf(1000000.0f / hz));  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Allow three complete PWM periods before declaring the edge chain stalled,
// while retaining a 50 ms floor so the 10 ms service task cannot false-trip.

// Choose the live Test Section duty when present, otherwise use the saved duty.
// If ramping is enabled, scale that final duty from zero to its requested value
// over the configured ramp duration after a bump begins.
static inline float tbEffectiveDutyPercent(){  // Defines tbEffectiveDutyPercent and starts its implementation block.
  const float sourceDuty = (force_tb_duty_pct >= 0.0f) ? force_tb_duty_pct : tb_duty_pct;  // Declares sourceDuty for use by the controller.
  float duty = clampf(sourceDuty, 0.0f, 100.0f);  // Declares duty for use by the controller.
  if(!tb_ramp_enabled || tb_ramp_time_ms == 0U || !tbBumpActive) return duty;  // Checks this condition before allowing the following operation.
  const uint32_t elapsedUs = micros() - g_tbBumpStartUs;  // Performs the timing or task operation needed by this controller step.
  const uint32_t rampUs = tb_ramp_time_ms * 1000UL;  // Declares rampUs for use by the controller.
  if(elapsedUs >= rampUs) return duty;  // Checks this condition before allowing the following operation.
  const float scale = (float)elapsedUs / (float)rampUs;  // Declares scale for use by the controller.
  return duty * clampf(scale, 0.0f, 1.0f);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Calculate the HIGH part of one PWM period. A bump uses PWM on the same
// active-high brake output, so HIGH means the trans-brake remains applied during
// this portion of the cycle.
static inline uint32_t tbOnUs(){  // Defines tbOnUs and starts its implementation block.
  const uint32_t p = tbPeriodUs();  // Declares p for use by the controller.
  float duty = tbEffectiveDutyPercent() / 100.0f;  // Declares duty for use by the controller.
  duty = clampf(duty, 0.0f, 1.0f);  // Updates duty for the next controller pass.
  uint32_t on = (uint32_t)(duty * (float)p + 0.5f);  // Declares on for use by the controller.
  if(duty <= 0.0f) on = 1U;  // Checks this condition before allowing the following operation.
  if(duty >= 1.0f) on = p - 1U;  // Checks this condition before allowing the following operation.
  if(on < 1U) on = 1U;  // Checks this condition before allowing the following operation.
  if(on >= p) on = p - 1U;  // Checks this condition before allowing the following operation.
  return on;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// The LOW release time is whatever remains after the HIGH time is removed from
// one complete PWM period.
static inline uint32_t tbOffUs(){  // Defines tbOffUs and starts its implementation block.
  return tbPeriodUs() - tbOnUs();  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Convert the configured Single Shot duration to a whole number of PWM cycles.
// At the locked defaults, 150 ms at 20 Hz rounds to three requested cycles.
static inline uint32_t tbShotCyclesFromMs(){  // Defines tbShotCyclesFromMs and starts its implementation block.
  const float hz = (tb_pwm_hz > 0.0f) ? tb_pwm_hz : 1.0f;  // Declares hz for use by the controller.
  uint32_t cycles = (uint32_t)(((float)tb_bump_time_ms * hz) / 1000.0f + 0.5f);  // Declares cycles for use by the controller.
  if(cycles < 1U) cycles = 1U;  // Checks this condition before allowing the following operation.
  return cycles;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// TRANSBRAKE_TIMER_RACE_FIX_START

// Apply the commanded GPIO18 level under the shared state lock.

static inline void tbOutputSetLocked(bool high){
  gpioFast(PIN_TB_OUTPUT, high);
  tbOutputOn = high;
}

static inline void tbMirrorPwmDiagnostics();  // Forward-declare the diagnostics mirror used by the locked output wrapper.

// This is the sole maintained runtime writer for the GPIO18 trans-brake output.
// The live-data flag records the commanded level, as before B-189.
static inline void tbOutputSet(bool high){
  portENTER_CRITICAL(&g_tbPwmMux);
  tbOutputSetLocked(high);
  portEXIT_CRITICAL(&g_tbPwmMux);
  tbMirrorPwmDiagnostics();
}

// Drive GPIO5 and its live-data flag together. The state machine calls this with
// true only when both the debounced brake and effective arm states are true.
static inline void tbAuxOutputSet(bool high){  // Defines tbAuxOutputSet and starts its implementation block.
  gpioFast(PIN_TB_AUX_OUT, high);  // Calls gpioFast to perform this controller operation.
  tbBrakeAuxOn = high;  // Updates tbBrakeAuxOn for the next controller pass.
}  // Closes the current code block or declaration.

// Mirror private pulse-engine state for the control-task diagnostic record.
// This never participates in a decision and is intentionally cheap enough to
// update after every timer or control-task state transition.
static inline void tbMirrorPwmDiagnostics(){  // Defines tbMirrorPwmDiagnostics and starts its implementation block.
  tbPwmModeNow = (uint8_t)g_tbPwmMode;  // Updates tbPwmModeNow for the next controller pass.
  tbPwmLevelHighNow = g_tbLevelHigh;  // Updates tbPwmLevelHighNow for the next controller pass.
  tbCyclesRemainingNow = g_tbCyclesRemaining;  // Updates tbCyclesRemainingNow for the next controller pass.
  tbBumpLatchPending = g_tbBumpLatch;  // Updates tbBumpLatchPending for the next controller pass.
  tbBumpRearmReadyNow = g_tbBumpRearmReady;  // Updates tbBumpRearmReadyNow for the next controller pass.
  tbBumpSafetyEndUs = g_tbBumpSafetyEndUs;  // Updates tbBumpSafetyEndUs for the next controller pass.
}  // Closes the current code block or declaration.

// Cancel the next scheduled PWM edge. The private state is invalidated by the
// caller before this function runs, so an in-flight callback cannot schedule a
// valid new edge after the stop.
static inline void tbStopTimer(){  // Defines tbStopTimer and starts its implementation block.
  if(g_tbPwmTimer){  // Checks this condition before allowing the following operation.
    tbPwmTimerStopResult = esp_timer_stop(g_tbPwmTimer);  // Updates tbPwmTimerStopResult for the next controller pass.
  }else{  // Starts the control block that follows this statement.
    tbPwmTimerStopResult = ESP_ERR_INVALID_ARG;  // Updates tbPwmTimerStopResult for the next controller pass.
    tbPwmTimerCreated = false;  // Updates tbPwmTimerCreated for the next controller pass.
  }  // Closes the current code block or declaration.
  tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
}  // Closes the current code block or declaration.

// Schedule one edge only if the command generation that requested it still owns
// the PWM engine. The timer API is deliberately called outside g_tbPwmMux.
static inline esp_err_t tbStartTimerOnce(uint32_t delayUs, uint32_t generation){  // Defines tbStartTimerOnce and starts its implementation block.
  esp_timer_handle_t timer = nullptr;  // Hold the stable timer handle for this serialized start.
  esp_err_t result = ESP_ERR_INVALID_STATE;  // Default to a stale-command rejection.
  portENTER_CRITICAL(&g_tbPwmMux);  // Snapshot command ownership under the state lock.
  tbPwmLastDelayUs = delayUs;  // Record the requested delay for diagnostics.
  if(!g_tbPwmTimer){  // Reject a missing timer handle explicitly.
    result = ESP_ERR_INVALID_ARG;  // Report the missing timer handle.
    tbPwmTimerCreated = false;  // Keep diagnostics honest when timer creation failed.
  }else if(generation == g_tbPwmGeneration && (g_tbPwmMode == TB_PWM_CONT || g_tbPwmMode == TB_PWM_SHOT)){  // Accept only the current active command.
    timer = g_tbPwmTimer;  // Retain the handle while the API lock prevents replacement.
  }  // Closes the timer-ownership decision.
  portEXIT_CRITICAL(&g_tbPwmMux);  // Release state before entering the timer API.
  if(timer) result = esp_timer_start_once(timer, delayUs);  // Schedule exactly one next PWM edge outside the state lock.
  portENTER_CRITICAL(&g_tbPwmMux);  // Publish the API result under the state lock.
  tbPwmTimerStartResult = result;  // Preserve the exact timer API result for diagnostics.
  tbPwmTimerCreated = g_tbPwmTimer != nullptr;  // Report whether the timer handle exists.
  portEXIT_CRITICAL(&g_tbPwmMux);  // Release the state lock after recording the result.
  tbMirrorPwmDiagnostics();  // Publish the timer-start result.
  return result;  // Return the serialized timer API result.
}  // Closes the current code block or declaration.


// Apply a solid HIGH state and invalidate every older timer callback before
// stopping the timer. This ordering prevents an old edge from changing GPIO18
// after the control task has chosen a new brake state.
static void tbSetHighMode(TbOutputState outputState){  // Defines tbSetHighMode and starts its implementation block.
  portENTER_CRITICAL(&g_tbPwmMux);  // Own the output state before cancelling the old timer.
  g_tbPwmGeneration = g_tbPwmGeneration + 1U;  // Invalidate any callback from the prior PWM command first.
  g_tbPwmMode = TB_PWM_SOLID_HIGH;  // Change the private state before the timer can run again.
  g_tbLevelHigh = true;  // Mark the solid output phase as HIGH.
  g_tbCyclesRemaining = 0U;  // Discard any prior Single Shot count.
  tbBumpActive = false;  // Stop reporting an active bump.
  tbOutputModeNow = outputState;  // Report ordinary hold or forced HIGH as requested.
  tbOutputSetLocked(true);  // Apply the physical HIGH level while the state is owned.
  tbMirrorPwmDiagnostics();  // Publish the new solid state before timer cancellation.
  portEXIT_CRITICAL(&g_tbPwmMux);  // Release state ownership after the output command.
  tbStopTimer();  // Cancel the old timer only after its callback is invalidated.
}  // Closes the current code block or declaration.

// Ordinary brake hold and forced-output hold share the same serialized HIGH
// transition; only the published diagnostic state differs.
static inline void tbSetSolidHigh(){  // Defines tbSetSolidHigh and starts its implementation block.
  tbSetHighMode(TB_OUTPUT_HOLD);  // Apply ordinary held-brake output.
}  // Closes the current code block or declaration.

static inline void tbSetForcedHigh(){  // Defines tbSetForcedHigh and starts its implementation block.
  tbSetHighMode(TB_OUTPUT_FORCED);  // Apply forced HIGH output.
}  // Closes the current code block or declaration.

// Apply the safe released state and invalidate every older timer callback before
// stopping the timer. This is the brake-release transition.
static void tbSetSolidLow(){  // Defines tbSetSolidLow and starts its implementation block.
  portENTER_CRITICAL(&g_tbPwmMux);  // Own the output state before cancelling the old timer.
  g_tbPwmGeneration = g_tbPwmGeneration + 1U;  // Invalidate any callback from the prior PWM command first.
  g_tbPwmMode = TB_PWM_SOLID_LOW;  // Change the private state before the timer can run again.
  g_tbLevelHigh = false;  // Mark the solid output phase as LOW.
  g_tbCyclesRemaining = 0U;  // Discard any prior Single Shot count.
  tbBumpActive = false;  // Stop reporting an active bump.
  tbOutputModeNow = TB_OUTPUT_OFF;  // Report the released trans-brake state.
  tbOutputSetLocked(false);  // Apply the physical LOW level while the state is owned.
  tbMirrorPwmDiagnostics();  // Publish the new released state before timer cancellation.
  portEXIT_CRITICAL(&g_tbPwmMux);  // Release state ownership after the output command.
  tbStopTimer();  // Cancel the old timer only after its callback is invalidated.
}  // Closes the current code block or declaration.



// Begin continuous bump PWM at a HIGH edge. The brake itself remains a held
// interlock; this mode only controls the optional bump pulse train.
static void tbStartContinuous(){  // Defines tbStartContinuous and starts its implementation block.
  tbSetHighMode(TB_OUTPUT_HOLD);  // Clear any prior timer command while keeping the brake applied.
  portENTER_CRITICAL(&g_tbPwmMux);  // Own the command state before replacing the old sequence.
  g_tbPwmGeneration = g_tbPwmGeneration + 1U;  // Give this bump sequence a new ownership generation.
  g_tbPwmMode = TB_PWM_CONT;  // Select continuous bump-PWM mode.
  g_tbLevelHigh = true;  // Start at the applied HIGH phase.
  g_tbCyclesRemaining = 0U;  // Continuous bump mode has no finite cycle count.
  tbBumpActive = true;  // Mark the bump sequence active.
  tbOutputModeNow = TB_OUTPUT_BUMP;  // Publish bump-PWM state.
  g_tbBumpStartUs = micros();  // Record the ramp origin.
  g_tbBumpSafetyEndUs = g_tbBumpStartUs + (tb_safety_max_on_ms * 1000UL);  // Set the maximum bump deadline.
  tbOutputSetLocked(true);
  const uint32_t generation = g_tbPwmGeneration;  // Capture the current command generation.
  const uint32_t firstDelayUs = tbOnUs();  // Calculate the first falling-edge delay while this command owns the state.
  tbMirrorPwmDiagnostics();  // Publish the new bump state before timer replacement.
  portEXIT_CRITICAL(&g_tbPwmMux);  // Release state ownership after the initial output command.
  tbStartTimerOnce(firstDelayUs, generation);
}  // Closes the current code block or declaration.

// Begin one finite Single Shot sequence. Existing cycle accounting and edge
// order are preserved; timer ownership is now serialized.
static void tbStartShot(uint32_t cycles){  // Defines tbStartShot and starts its implementation block.
  tbSetHighMode(TB_OUTPUT_HOLD);  // Clear any prior timer command while keeping the brake applied.
  portENTER_CRITICAL(&g_tbPwmMux);  // Own the command state before replacing the old sequence.
  g_tbPwmGeneration = g_tbPwmGeneration + 1U;  // Give this shot sequence a new ownership generation.
  g_tbPwmMode = TB_PWM_SHOT;  // Select finite Single Shot mode.
  g_tbLevelHigh = true;  // Start at the applied HIGH phase.
  g_tbCyclesRemaining = cycles;  // Preserve the configured cycle count.
  tbBumpActive = true;  // Mark the bump sequence active.
  tbOutputModeNow = TB_OUTPUT_BUMP;  // Publish bump-PWM state.
  g_tbBumpStartUs = micros();  // Record the ramp origin.
  g_tbBumpSafetyEndUs = g_tbBumpStartUs + (tb_safety_max_on_ms * 1000UL);  // Set the maximum bump deadline.
  tbOutputSetLocked(true);
  if(g_tbCyclesRemaining > 0U) g_tbCyclesRemaining = g_tbCyclesRemaining - 1U;  // Consume the initial requested cycle.
  if(g_tbCyclesRemaining == 0U){  // Return immediately to ordinary brake hold for a one-cycle shot.
    g_tbPwmGeneration = g_tbPwmGeneration + 1U;  // Invalidate any older callback before entering solid hold.
    g_tbPwmMode = TB_PWM_SOLID_HIGH;  // Finish this shot in solid brake hold.
    g_tbLevelHigh = true;  // Keep GPIO18 applied.
    tbBumpActive = false;  // End the finite bump sequence.
    tbOutputModeNow = TB_OUTPUT_HOLD;  // Publish ordinary brake hold.
  }  // Closes the one-cycle shot block.
  const uint32_t generation = g_tbPwmGeneration;  // Capture the final command generation.
  const uint32_t firstDelayUs = tbOnUs();  // Calculate the first falling-edge delay.
  tbMirrorPwmDiagnostics();  // Publish the new shot state before timer replacement.
  portEXIT_CRITICAL(&g_tbPwmMux);  // Release state ownership after the initial output command.
  if(tbBumpActive) tbStartTimerOnce(firstDelayUs, generation);
}  // Closes the current code block or declaration.

// Alternate GPIO18 between HIGH and LOW. The callback checks ownership before
// the edge and again before scheduling, so a brake release cannot create a new
// valid edge from an old command.
static void tbPwmTimerCb(void*){
  tbPwmTimerCallbackCount = tbPwmTimerCallbackCount + 1U;
  bool scheduleNext = false;
  uint32_t nextDelayUs = 0U;
  uint32_t generation = 0U;
  const bool newerOneShotAlreadyActive = g_tbPwmTimer && esp_timer_is_active(g_tbPwmTimer);
  portENTER_CRITICAL(&g_tbPwmMux);
  const TbPwmMode modeNow = g_tbPwmMode;
  if(newerOneShotAlreadyActive || (modeNow != TB_PWM_CONT && modeNow != TB_PWM_SHOT)){
    tbMirrorPwmDiagnostics();
    portEXIT_CRITICAL(&g_tbPwmMux);
    return;
  }
  generation = g_tbPwmGeneration;
  if(g_tbLevelHigh){
    g_tbLevelHigh = false;
    tbOutputSetLocked(false);
    nextDelayUs = tbOffUs();
    scheduleNext = true;
  }else{
    tbOutputSetLocked(true);
    g_tbLevelHigh = true;
    if(modeNow == TB_PWM_SHOT){
      if(g_tbCyclesRemaining > 0U) g_tbCyclesRemaining = g_tbCyclesRemaining - 1U;
      if(g_tbCyclesRemaining == 0U){
        g_tbPwmGeneration = g_tbPwmGeneration + 1U;
        g_tbPwmMode = TB_PWM_SOLID_HIGH;
        tbBumpActive = false;
        tbOutputModeNow = TB_OUTPUT_HOLD;
      }else{
        nextDelayUs = tbOnUs();
        scheduleNext = true;
      }
    }else{
      nextDelayUs = tbOnUs();
      scheduleNext = true;
    }
  }
  tbMirrorPwmDiagnostics();
  portEXIT_CRITICAL(&g_tbPwmMux);
  if(scheduleNext) tbStartTimerOnce(nextDelayUs, generation);
}

// TRANSBRAKE_TIMER_RACE_FIX_END

// Capture the bump button's falling edge quickly. The interrupt never decides
// whether output is allowed; it only latches a request for the control task.
void IRAM_ATTR transbrakeBumpIsr(){  // Defines transbrakeBumpIsr and starts its implementation block.
  if(tbBumpActive) return;  // Checks this condition before allowing the following operation.
  const uint32_t nowUs = (uint32_t)micros();  // Performs the timing or task operation needed by this controller step.
  if((uint32_t)(nowUs - g_tbLastBumpIsrUs) < TB_BUMP_ISR_DEBOUNCE_US) return;  // Checks this condition before allowing the following operation.
  g_tbLastBumpIsrUs = nowUs;  // Updates g_tbLastBumpIsrUs for the next controller pass.
  g_tbBumpLatch = true;  // Updates g_tbBumpLatch for the next controller pass.
  tbBumpLatchPending = true;  // Updates tbBumpLatchPending for the next controller pass.
}  // Closes the current code block or declaration.

// Release GPIO18 when the brake/arm interlock is no longer satisfied. This is
// the normal launch transition after the driver releases the brake input.
static void tbStopForLaunch(){  // Defines tbStopForLaunch and starts its implementation block.
  tbSetSolidLow();  // Invalidate the active timer command before releasing GPIO18.
}  // Closes the current code block or declaration.

// Establish all private state, create the private pulse timer, and attach the
// bump-button interrupt. Outputs were already claimed LOW during early boot.
static void transbrakeInitImpl(){  // Defines transbrakeInitImpl and starts its implementation block.
  g_tbPwmGeneration = 0U;  // Reset callback ownership for this controller initialization.
  tbSetSolidLow();  // Calls tbSetSolidLow to perform this controller operation.
  g_tbBrakeStable = false;  // Updates g_tbBrakeStable for the next controller pass.
  g_tbLastBrakeRaw = false;  // Updates g_tbLastBrakeRaw for the next controller pass.
  g_tbBrakeLastChangeMs = millis();  // Performs the timing or task operation needed by this controller step.
  g_tbBumpStable = false;  // Updates g_tbBumpStable for the next controller pass.
  g_tbLastBumpRaw = false;  // Updates g_tbLastBumpRaw for the next controller pass.
  g_tbBumpLastChangeMs = millis();  // Performs the timing or task operation needed by this controller step.
  g_tbBumpRearmReady = true;  // Updates g_tbBumpRearmReady for the next controller pass.
  g_tbLastModeRaw = false;  // Updates g_tbLastModeRaw for the next controller pass.
  g_tbLastArmRaw = false;  // Updates g_tbLastArmRaw for the next controller pass.
  g_tbLastAllow = false;  // Updates g_tbLastAllow for the next controller pass.
  g_tbLastForced = false;  // Updates g_tbLastForced for the next controller pass.
  g_tbLastOutputInterlockLogged = false;  // Updates g_tbLastOutputInterlockLogged for the next controller pass.
  g_tbLastLoggedBrake = false;  // Updates g_tbLastLoggedBrake for the next controller pass.
  g_tbLastLoggedBump = false;  // Updates g_tbLastLoggedBump for the next controller pass.
  g_tbLastLoggedArmed = false;  // Updates g_tbLastLoggedArmed for the next controller pass.
  g_tbLastLoggedOutput = false;  // Updates g_tbLastLoggedOutput for the next controller pass.
  g_tbLastLoggedOutputInterlock = false;  // Updates g_tbLastLoggedOutputInterlock for the next controller pass.
  g_tbLastLoggedMode = 0xFFU;  // Updates g_tbLastLoggedMode for the next controller pass.
  g_tbLastLoggedOutputState = 0xFFU;  // Updates g_tbLastLoggedOutputState for the next controller pass.
  tbBrakeInputOn = false;  // Updates tbBrakeInputOn for the next controller pass.
  tbBrakeAuxOn = false;  // Updates tbBrakeAuxOn for the next controller pass.
  tbBumpInputOn = false;  // Updates tbBumpInputOn for the next controller pass.
  tbArmInputOn = false;  // Updates tbArmInputOn for the next controller pass.
  tbModeInputPressed = false;  // Updates tbModeInputPressed for the next controller pass.
  tbArmedEffective = false;  // Updates tbArmedEffective for the next controller pass.
  tbBumpActive = false;  // Updates tbBumpActive for the next controller pass.
  tbOutputInterlock = false;  // Clears the trans-brake output interlock during initialization.
  tbOutputOn = false;  // Updates tbOutputOn for the next controller pass.
  tbOutputModeNow = TB_OUTPUT_OFF;  // Updates tbOutputModeNow for the next controller pass.
  g_tbBumpLatch = false;  // Updates g_tbBumpLatch for the next controller pass.
  tbAuxOutputSet(false);  // Calls tbAuxOutputSet to perform this controller operation.
  tbPwmTimerCreateResult = 0;  // Updates tbPwmTimerCreateResult for the next controller pass.
  tbPwmTimerStopResult = 0;  // Updates tbPwmTimerStopResult for the next controller pass.
  tbPwmTimerStartResult = 0;  // Updates tbPwmTimerStartResult for the next controller pass.
  tbPwmTimerCallbackCount = 0U;  // Updates tbPwmTimerCallbackCount for the next controller pass.
  tbPwmLastDelayUs = 0U;  // Updates tbPwmLastDelayUs for the next controller pass.
  tbPwmTimerCreated = false;  // Updates tbPwmTimerCreated for the next controller pass.
  tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
  esp_timer_create_args_t timerArgs = {};  // Declares timerArgs for use by the controller.
  timerArgs.callback = &tbPwmTimerCb;  // Updates callback for the next controller pass.
  timerArgs.name = "tb_pwm";  // Updates name for the next controller pass.
  g_tbPwmTimer = nullptr;  // Updates g_tbPwmTimer for the next controller pass.
  tbPwmTimerCreateResult = esp_timer_create(&timerArgs, &g_tbPwmTimer);  // Updates tbPwmTimerCreateResult for the next controller pass.
  tbPwmTimerCreated = tbPwmTimerCreateResult == ESP_OK && g_tbPwmTimer != nullptr;  // Updates tbPwmTimerCreated for the next controller pass.
  tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
  if(PIN_TB_BUMP >= 0){  // Checks this condition before allowing the following operation.
    attachInterrupt(digitalPinToInterrupt(PIN_TB_BUMP), transbrakeBumpIsr, FALLING);  // Calls attachInterrupt to perform this controller operation.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Run one complete trans-brake decision pass. controlTask calls this every 10 ms.
// The sections below execute in safety order: sample inputs, resolve arming,
// honor absolute Test forces, enforce brake-plus-arm permission, and finally run
// the selected Continuous or Single Shot mode.
static void transbrakeServiceImpl(const RuntimeConfigSnapshot &cfg, uint32_t nowMs, uint32_t nowUs){  // Defines transbrakeServiceImpl and starts its implementation block.
  // Debounce the brake switch using the user-configured stable time.
  const bool brakeRaw = tbBrakeInputRaw(cfg);  // Declares brakeRaw for use by the controller.
  if(brakeRaw != g_tbLastBrakeRaw){  // Checks this condition before allowing the following operation.
    g_tbLastBrakeRaw = brakeRaw;  // Updates g_tbLastBrakeRaw for the next controller pass.
    g_tbBrakeLastChangeMs = nowMs;  // Updates g_tbBrakeLastChangeMs for the next controller pass.
  }  // Closes the current code block or declaration.
  if(elapsedMs(g_tbBrakeLastChangeMs, nowMs) >= cfg.tbBrakeDebounceMs){  // Checks this condition before allowing the following operation.
    g_tbBrakeStable = brakeRaw;  // Updates g_tbBrakeStable for the next controller pass.
  }  // Closes the current code block or declaration.

  // Debounce the bump switch with its fixed short stable-time filter. The ISR
  // provides prompt edge capture, while this value confirms the button is held.
  bool bumpRaw = tbBumpInputRaw(cfg);  // Declares bumpRaw for use by the controller.
  if(bumpRaw != g_tbLastBumpRaw){  // Checks this condition before allowing the following operation.
    g_tbLastBumpRaw = bumpRaw;  // Updates g_tbLastBumpRaw for the next controller pass.
    g_tbBumpLastChangeMs = nowMs;  // Updates g_tbBumpLastChangeMs for the next controller pass.
  }  // Closes the current code block or declaration.
  if(elapsedMs(g_tbBumpLastChangeMs, nowMs) >= TB_BUMP_STABLE_DEBOUNCE_MS){  // Checks this condition before allowing the following operation.
    g_tbBumpStable = bumpRaw;  // Updates g_tbBumpStable for the next controller pass.
  }  // Closes the current code block or declaration.
  // A software-forced bump has no physical falling edge, so create the same
  // request latch here once the forced input is stable and rearmed.
  if(cfg.forceTbBumpMode == 2U && g_tbBumpStable && g_tbBumpRearmReady && !tbBumpActive){  // Checks this condition before allowing the following operation.
    g_tbBumpLatch = true;  // Updates g_tbBumpLatch for the next controller pass.
  }  // Closes the current code block or declaration.

  // Publish effective input states for serial, API, and the browser UI.
  const bool armRaw = tbArmInputRaw(cfg);  // Declares armRaw for use by the controller.
  const bool modeRaw = tbModeInputRaw();  // Declares modeRaw for use by the controller.
  tbBrakeInputOn = g_tbBrakeStable;  // Updates tbBrakeInputOn for the next controller pass.
  tbBumpInputOn = g_tbBumpStable;  // Updates tbBumpInputOn for the next controller pass.
  tbArmInputOn = armRaw;  // Updates tbArmInputOn for the next controller pass.
  tbModeInputPressed = modeRaw;  // Updates tbModeInputPressed for the next controller pass.

  // Toggle the stored normal mode once on the mode button's press edge.
  if(modeRaw && !g_tbLastModeRaw){  // Checks this condition before allowing the following operation.
    // API/config writes use the same cross-core lock. Keep a physical-button
    // toggle from racing a simultaneous browser update and losing one change.
    portENTER_CRITICAL(&runtimeConfigMux);  // Calls portENTER_CRITICAL to perform this controller operation.
    tb_mode = (tb_mode > 0U) ? 0U : 1U;  // Updates tb_mode for the next controller pass.
    portEXIT_CRITICAL(&runtimeConfigMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  }  // Closes the current code block or declaration.
  g_tbLastModeRaw = modeRaw;  // Updates g_tbLastModeRaw for the next controller pass.
  g_tbLastArmRaw = armRaw;  // Updates g_tbLastArmRaw for the next controller pass.

  // Effective arming can come from the physical arm input or the browser/API
  // session arm, unless the Test Section explicitly forces arm off or on.
  const bool armedEffective = (cfg.forceTbArmMode == 1U) ? false : ((cfg.forceTbArmMode == 2U) ? true : (armRaw || cfg.tbSessionArmed));  // Declares armedEffective for use by the controller.
  tbArmedEffective = armedEffective;  // Updates tbArmedEffective for the next controller pass.
  tbAuxOutputSet(g_tbBrakeStable && armedEffective);  // Calls tbAuxOutputSet to perform this controller operation.

  // Absolute output forces are evaluated before the normal brake-and-arm
  // interlock because their purpose is direct bench verification.
  if(cfg.forceTbOutputMode == 1U){  // Checks this condition before allowing the following operation.
    tbOutputInterlock = false;  // Clears the output interlock after the bump input is released.
    g_tbBumpLatch = false;  // Updates g_tbBumpLatch for the next controller pass.
    tbSetSolidLow();  // Calls tbSetSolidLow to perform this controller operation.
    g_tbLastForced = true;  // Updates g_tbLastForced for the next controller pass.
    tbOutputModeNow = TB_OUTPUT_OFF;  // Updates tbOutputModeNow for the next controller pass.
    tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
    tbLogStateIfChanged(tbEffectiveModeValue(cfg), nowMs);  // Calls tbLogStateIfChanged to perform this controller operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  if(cfg.forceTbOutputMode == 2U){  // Checks this condition before allowing the following operation.
    tbOutputInterlock = false;  // Clears the output interlock after a fresh bump request is accepted.
    g_tbBumpLatch = false;  // Updates g_tbBumpLatch for the next controller pass.
    tbSetForcedHigh();  // Invalidate any active timer command before applying forced HIGH.
    g_tbLastForced = true;  // Updates g_tbLastForced for the next controller pass.
    tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
    tbLogStateIfChanged(tbEffectiveModeValue(cfg), nowMs);  // Calls tbLogStateIfChanged to perform this controller operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  g_tbLastForced = false;  // Updates g_tbLastForced for the next controller pass.

  // Normal operation is allowed only while the debounced brake is held and the
  // system is effectively armed. Losing either condition releases GPIO18.
  const bool allow = g_tbBrakeStable && armedEffective;  // Declares allow for use by the controller.
  if(!allow){  // Checks this condition before allowing the following operation.
    tbOutputInterlock = false;  // Clears the output interlock after the trans-brake state is safely reset.
    g_tbBumpLatch = false;  // Updates g_tbBumpLatch for the next controller pass.
    g_tbBumpRearmReady = true;  // Updates g_tbBumpRearmReady for the next controller pass.
    tbStopForLaunch();  // Calls tbStopForLaunch to perform this controller operation.
    g_tbLastAllow = false;  // Updates g_tbLastAllow for the next controller pass.
    tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
    tbLogStateIfChanged(tbEffectiveModeValue(cfg), nowMs);  // Calls tbLogStateIfChanged to perform this controller operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  g_tbLastAllow = true;  // Updates g_tbLastAllow for the next controller pass.

  // Continuous mode PWM follows the held bump input. Exceeding the maximum bump
  // time stops PWM at solid HIGH and blocks another bump until release.
  const uint8_t modeValue = tbEffectiveModeValue(cfg);  // Declares modeValue for use by the controller.
  if(modeValue == 1U){  // Checks this condition before allowing the following operation.
    if(g_tbBumpStable && !tbOutputInterlock){  // Checks this condition before allowing the following operation.
      if(!tbBumpActive){  // Checks this condition before allowing the following operation.
        tbStartContinuous();  // Calls tbStartContinuous to perform this controller operation.
      }else if((int32_t)(nowUs - g_tbBumpSafetyEndUs) >= 0){  // Defines if and starts its implementation block.
        tbOutputInterlock = true;  // Activates the output interlock when maximum bump time expires.
        tbSetSolidHigh();  // Calls tbSetSolidHigh to perform this controller operation.
      }  // Closes the current code block or declaration.
    }else{  // Starts the control block that follows this statement.
      if(!g_tbBumpStable) tbOutputInterlock = false;  // Clears the output interlock when the bump button is released.
      tbSetSolidHigh();  // Calls tbSetSolidHigh to perform this controller operation.
    }  // Closes the current code block or declaration.
    tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
    tbLogStateIfChanged(modeValue, nowMs);  // Calls tbLogStateIfChanged to perform this controller operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.

  // Single Shot keeps its timer-driven sequence running after the initial press.
  // The same maximum-duration protection returns it to solid brake hold.
  if(tbBumpActive && (int32_t)(nowUs - g_tbBumpSafetyEndUs) >= 0){  // Checks this condition before allowing the following operation.
    tbOutputInterlock = true;  // Activates the output interlock when maximum-on-time protection expires.
    tbSetSolidHigh();  // Calls tbSetSolidHigh to perform this controller operation.
  }  // Closes the current code block or declaration.
  if(tbBumpActive){  // Checks this condition before allowing the following operation.
    g_tbBumpLatch = false;  // Updates g_tbBumpLatch for the next controller pass.
    tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
    tbLogStateIfChanged(modeValue, nowMs);  // Calls tbLogStateIfChanged to perform this controller operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  // Releasing the bump button rearms the next Single Shot and clears a previous
  // maximum-duration block.
  if(!g_tbBumpStable){  // Checks this condition before allowing the following operation.
    g_tbBumpRearmReady = true;  // Updates g_tbBumpRearmReady for the next controller pass.
    tbOutputInterlock = false;  // Clears the output interlock after the release/re-arm condition is met.
  }  // Closes the current code block or declaration.
  // Consume exactly one latched press when every Single Shot condition is valid.
  if(g_tbBumpLatch && g_tbBumpRearmReady && g_tbBumpStable && !tbOutputInterlock){  // Checks this condition before allowing the following operation.
    g_tbBumpLatch = false;  // Updates g_tbBumpLatch for the next controller pass.
    g_tbBumpRearmReady = false;  // Updates g_tbBumpRearmReady for the next controller pass.
    tbStartShot(tbShotCyclesFromMs());  // Calls tbStartShot to perform this controller operation.
    tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
    tbLogStateIfChanged(modeValue, nowMs);  // Calls tbLogStateIfChanged to perform this controller operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  // No bump is active or newly requested, so maintain the ordinary brake hold.
  tbSetSolidHigh();  // Calls tbSetSolidHigh to perform this controller operation.
  tbMirrorPwmDiagnostics();  // Calls tbMirrorPwmDiagnostics to perform this controller operation.
  tbLogStateIfChanged(modeValue, nowMs);  // Calls tbLogStateIfChanged to perform this controller operation.
}  // Closes the current code block or declaration.

// Keep the public wrappers below simple while the implementation remains private
// to this tab's anonymous namespace.
static const char* transbrakeModeNameImpl(uint8_t modeValue){  // Defines transbrakeModeNameImpl and starts its implementation block.
  return tbModeName(modeValue);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

static const char* transbrakeOutputStateNameImpl(uint8_t stateValue){  // Defines transbrakeOutputStateNameImpl and starts its implementation block.
  return tbOutputStateName(stateValue);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

}  // namespace

// Validate trans-brake settings loaded from flash or posted by the browser. The
// tested 20 Hz and 65 percent defaults are deliberately retained. Invalid data is
// repaired before the working timer state machine starts.
void sanitizeTransbrakeTunables(){  // Defines sanitizeTransbrakeTunables and starts its implementation block.
  if(!isfinite(tb_pwm_hz) || tb_pwm_hz < 1.0f || tb_pwm_hz > 400.0f){  // Checks this condition before allowing the following operation.
    tb_pwm_hz = 20.0f;  // Updates tb_pwm_hz for the next controller pass.
  }  // Closes the current code block or declaration.
  if(!isfinite(tb_duty_pct) || tb_duty_pct < 0.0f || tb_duty_pct > 100.0f){  // Checks this condition before allowing the following operation.
    tb_duty_pct = 65.0f;  // Updates tb_duty_pct for the next controller pass.
  }  // Closes the current code block or declaration.
  if(tb_bump_time_ms < 1UL || tb_bump_time_ms > 5000UL){  // Checks this condition before allowing the following operation.
    tb_bump_time_ms = 150UL;  // Updates tb_bump_time_ms for the next controller pass.
  }  // Closes the current code block or declaration.
  if(tb_brake_debounce_ms > 1000UL){  // Checks this condition before allowing the following operation.
    tb_brake_debounce_ms = 30UL;  // Updates tb_brake_debounce_ms for the next controller pass.
  }  // Closes the current code block or declaration.
  if(tb_ramp_time_ms > 5000UL){  // Checks this condition before allowing the following operation.
    tb_ramp_time_ms = 30UL;  // Updates tb_ramp_time_ms for the next controller pass.
  }  // Closes the current code block or declaration.
  if(tb_mode > 1U){  // Checks this condition before allowing the following operation.
    tb_mode = 0U;  // Updates tb_mode for the next controller pass.
  }  // Closes the current code block or declaration.
  if(tb_safety_max_on_ms < 1UL || tb_safety_max_on_ms > 10000UL){  // Checks this condition before allowing the following operation.
    tb_safety_max_on_ms = 2000UL;  // Updates tb_safety_max_on_ms for the next controller pass.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

void transbrakeInit(){  // Defines transbrakeInit and starts its implementation block.
  transbrakeInitImpl();  // Calls transbrakeInitImpl to perform this controller operation.
}  // Closes the current code block or declaration.

void transbrakeService(const RuntimeConfigSnapshot &cfg, uint32_t nowMs, uint32_t nowUs){  // Defines transbrakeService and starts its implementation block.
  transbrakeServiceImpl(cfg, nowMs, nowUs);  // Calls transbrakeServiceImpl to perform this controller operation.
}  // Closes the current code block or declaration.

const char* transbrakeModeName(uint8_t modeValue){  // Defines transbrakeModeName and starts its implementation block.
  return transbrakeModeNameImpl(modeValue);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

const char* transbrakeOutputStateName(uint8_t stateValue){  // Defines transbrakeOutputStateName and starts its implementation block.
  return transbrakeOutputStateNameImpl(stateValue);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.
