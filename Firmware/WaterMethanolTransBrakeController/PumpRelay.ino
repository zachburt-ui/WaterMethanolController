// Temporary binary pump relay output.
// GPIO26 is the only pump control signal in this revision. It is active HIGH:
// LOW means relay off and HIGH means relay energized. No PWM timer, edge
// scheduler, or partial-duty output is used.

// Bits recorded for the last GPIO26 application attempt. Keep the same
// diagnostic layout used by the former driver so existing fault logs remain
// machine-readable while the output implementation is now a relay.
static const uint8_t PUMP_GPIO_RESULT_PRELOAD = 0x01U;
static const uint8_t PUMP_GPIO_RESULT_DIRECTION = 0x02U;
static const uint8_t PUMP_GPIO_RESULT_FINAL_LEVEL = 0x04U;
static const uint8_t PUMP_GPIO_RESULT_READBACK = 0x08U;

static portMUX_TYPE g_pumpRelayMux = portMUX_INITIALIZER_UNLOCKED;
static bool g_pumpRelayLevelHigh = false;

// Preserve the first failure before the following fail-safe LOW write replaces
// the last GPIO-attempt telemetry. Faults clear only on a controller restart.
static void pumpRelayLatchFailureLocked(uint8_t reason, int32_t detail){
  if(!pumpPwmApplicationFaultLatched){
    pumpPwmFailureCount = pumpPwmFailureCount + 1U;
    pumpPwmFailureReasonCode = reason;
    pumpPwmFailureDetail = detail;
    pumpPwmFailureAtMs = millis();
    pumpPwmFailureRequestedDutyPct = pumpPwmLastRequestedDutyPct;
    pumpPwmFailureRequestedHz = 0.0f;
    pumpPwmFailureRequestedAuthorized = pumpPwmLastRequestedAuthorized;
    pumpPwmFailureAppliedDutyPct = pumpPwmAppliedDutyPct;
    pumpPwmFailureGpioApplyMask = pumpPwmLastGpioApplyMask;
    pumpPwmFailureGpioRequestedHigh = pumpPwmLastGpioRequestedHigh;
    pumpPwmFailureGpioReadbackLevel = pumpPwmLastGpioReadbackLevel;
    pumpPwmFailureGpioPreloadResult = pumpPwmLastGpioPreloadResult;
    pumpPwmFailureGpioDirectionResult = pumpPwmLastGpioDirectionResult;
    pumpPwmFailureGpioFinalLevelResult = pumpPwmLastGpioFinalLevelResult;
    pumpPwmFailureGpioReadbackResult = pumpPwmLastGpioReadbackResult;
  }
  pumpPwmApplicationFaultLatched = true;
  pumpPwmWriteOk = false;
  pumpPwmOutputAuthorized = false;
  pumpPwmAppliedDutyPct = 0.0f;
}

// Apply one physical GPIO26 level and immediately check the ESP32 pin readback.
// Reasserting input/output ownership on every transition keeps the controller
// pin diagnostic honest if another peripheral ever touched the pad.
static bool pumpRelaySetLevelLocked(bool high){
  const gpio_num_t pin = (gpio_num_t)PIN_PUMP_DRIVER;
  const bool requestedHigh = pump_relay_active_high ? high : !high;
  const esp_err_t preloadResult = gpio_set_level(pin, requestedHigh ? 1U : 0U);
  const esp_err_t directionResult = gpio_set_direction(pin, GPIO_MODE_INPUT_OUTPUT);
  const esp_err_t finalLevelResult = gpio_set_level(pin, requestedHigh ? 1U : 0U);
  const int readbackLevel = gpio_get_level(pin);
  const bool pinMatches = (readbackLevel != 0) == requestedHigh;

  pumpPwmLastGpioRequestedHigh = requestedHigh;
  pumpPwmLastGpioReadbackLevel = readbackLevel;
  pumpPwmLastGpioApplyMask = 0U;
  if(preloadResult != ESP_OK) pumpPwmLastGpioApplyMask |= PUMP_GPIO_RESULT_PRELOAD;
  if(directionResult != ESP_OK) pumpPwmLastGpioApplyMask |= PUMP_GPIO_RESULT_DIRECTION;
  if(finalLevelResult != ESP_OK) pumpPwmLastGpioApplyMask |= PUMP_GPIO_RESULT_FINAL_LEVEL;
  if(!pinMatches) pumpPwmLastGpioApplyMask |= PUMP_GPIO_RESULT_READBACK;
  pumpPwmLastGpioPreloadResult = (int32_t)preloadResult;
  pumpPwmLastGpioDirectionResult = (int32_t)directionResult;
  pumpPwmLastGpioFinalLevelResult = (int32_t)finalLevelResult;
  pumpPwmLastGpioReadbackResult = pinMatches ? (int32_t)ESP_OK : (int32_t)ESP_FAIL;
  g_pumpRelayLevelHigh = high;
  return pumpPwmLastGpioApplyMask == 0U;
}

static void copyPumpPwmTelemetry(RuntimeTelemetrySnapshot &snapshot){
  portENTER_CRITICAL(&g_pumpRelayMux);
  snapshot.pumpPwmAppliedDutyPct = g_pumpRelayLevelHigh ? 100.0f : 0.0f;
  snapshot.pumpPwmScheduledHz = 0U;
  snapshot.pumpPwmAppliedOnUs = 0U;
  snapshot.pumpPwmAppliedOffUs = 0U;
  snapshot.pumpPwmEdgeCount = pumpPwmEdgeCount;
  snapshot.pumpPwmLastEdgeAgeUs = 0U;
  snapshot.pumpPwmWriteOk = pumpPwmWriteOk;
  snapshot.pumpPwmApplicationFaultLatched = pumpPwmApplicationFaultLatched;
  snapshot.pumpPwmTimerReady = pumpPwmTimerReady;
  snapshot.pumpPwmOutputAuthorized = pumpPwmOutputAuthorized;
  snapshot.pumpPinLevel = gpio_get_level((gpio_num_t)PIN_PUMP_DRIVER) != 0;
  portEXIT_CRITICAL(&g_pumpRelayMux);
}

// Apply the controller's numeric demand as a binary relay command. The numeric
// demand remains available to the pressure/model diagnostics, but GPIO26 only
// receives OFF or ON because a relay cannot represent intermediate duty.
static void pumpRelayWrite(float demandPct, float ignoredHz, bool energizeAuthorized){
  pumpPwmLastRequestedDutyPct = demandPct;
  pumpPwmLastRequestedHz = 0.0f;
  pumpPwmLastRequestedAuthorized = energizeAuthorized;

  const bool finiteDemand = isfinite(demandPct);
  const bool requestedOn = finiteDemand && demandPct > 0.0f && energizeAuthorized &&
    !pumpPwmBootPinFaultLatched && !pumpPwmApplicationFaultLatched;

  portENTER_CRITICAL(&g_pumpRelayMux);
  if(!finiteDemand) pumpRelayLatchFailureLocked(PUMP_PWM_FAILURE_NONFINITE_COMMAND, 1);
  const bool previousOn = g_pumpRelayLevelHigh;
  const bool applied = pumpRelaySetLevelLocked(requestedOn);
  if(applied){
    pumpPwmWriteOk = finiteDemand && !pumpPwmApplicationFaultLatched;
    pumpPwmOutputAuthorized = energizeAuthorized && pumpPwmWriteOk;
    pumpPwmAppliedDutyPct = requestedOn ? 100.0f : 0.0f;
    pumpPwmScheduledHz = 0U;
    pumpPwmAppliedOnUs = 0U;
    pumpPwmAppliedOffUs = 0U;
    pumpPwmLastEdgeAgeUs = 0U;
    if(previousOn != requestedOn) pumpPwmEdgeCount = pumpPwmEdgeCount + 1U;
  }else{
    // A controller-pin application/readback failure is reboot-latched and the
    // relay is immediately commanded OFF before the safety path sees it.
    pumpRelayLatchFailureLocked(requestedOn ? PUMP_PWM_FAILURE_GPIO_HIGH_APPLY : PUMP_PWM_FAILURE_GPIO_LOW_APPLY,
      (int32_t)pumpPwmLastGpioApplyMask);
    pumpRelaySetLevelLocked(false);
  }
  portEXIT_CRITICAL(&g_pumpRelayMux);
}

static void pumpRelayInit(){
  pumpPwmTimerReady = false;
  pumpPwmWriteOk = false;
  pumpPwmApplicationFaultLatched = false;
  pumpPwmOutputAuthorized = false;
  pumpPwmScheduledHz = 0U;
  pumpPwmAppliedOnUs = 0U;
  pumpPwmAppliedOffUs = 0U;
  pumpPwmLastEdgeAgeUs = 0U;
  pumpPwmAppliedDutyPct = 0.0f;
  pumpPwmFailureReasonCode = PUMP_PWM_FAILURE_NONE;
  pumpPwmFailureDetail = 0;
  pumpPwmFailureAtMs = 0U;
  pumpPwmLastTimerWasActive = false;
  pumpPwmLastTimerStopResult = (int32_t)ESP_OK;
  pumpPwmLastTimerStartResult = (int32_t)ESP_OK;
  pumpPwmLastLivenessLimitUs = 0U;

  const bool safeOff = claimPumpDriverPinSafeLow();
  if(!safeOff) pumpPwmBootPinFaultLatched = true;
  if(pumpPwmBootPinFaultLatched){
    pumpRelayLatchFailureLocked(PUMP_PWM_FAILURE_BOOT_GPIO, 1);
  }
  pumpPwmTimerReady = safeOff && !pumpPwmBootPinFaultLatched;
  pumpRelayWrite(0.0f, 0.0f, false);
}
