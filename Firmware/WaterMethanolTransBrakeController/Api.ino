// Application Interface.
// This file defines the web application programming interface that the web interface uses.
// The interface has two main responsibilities:
// 1) Serve the single page web interface.
// 2) Provide JSON data for live status and configuration.

extern const unsigned char UI_BACKGROUND_WEBP[] PROGMEM;  // Declares UI_BACKGROUND_WEBP for use by the controller.
extern const unsigned int UI_BACKGROUND_WEBP_LEN;  // Declares UI_BACKGROUND_WEBP_LEN for use by the controller.

// Log incoming requests to the serial monitor when debug is enabled.
static void logReq(const char* path){  // Defines logReq and starts its implementation block.
  if(!serial_debug_enable || !SERIAL_SPECIALTY_DIAGNOSTICS) return;  // Keep request logging out of the normal stream.
  Serial.printf("[HTTP] %s from %s\n", path, server.client().remoteIP().toString().c_str());  // Writes the diagnostic message used to understand this controller step.
}  // Closes the current code block or declaration.
// Send no-cache headers so browsers always fetch the current UI and status data.
// This prevents stale interface markup from hiding new status tiles after firmware updates.
static void sendNoCacheHeaders(){  // Defines sendNoCacheHeaders and starts its implementation block.
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");  // Handles the related saved-setting, network, or web-interface operation.
  server.sendHeader("Pragma", "no-cache");  // Handles the related saved-setting, network, or web-interface operation.
  server.sendHeader("Expires", "0");  // Handles the related saved-setting, network, or web-interface operation.
}  // Closes the current code block or declaration.
// Return true when a JSON variant is a plain numeric scalar.
// Reject strings, booleans, arrays, and objects so numeric settings stay strict.
static bool jsonIsNumericScalar(JsonVariantConst v){  // Defines jsonIsNumericScalar and starts its implementation block.
  if(v.isNull()) return false;  // Checks this condition before allowing the following operation.
  if(v.is<bool>() || v.is<const char*>() || v.is<JsonArrayConst>() || v.is<JsonObjectConst>()) return false;  // Checks this condition before allowing the following operation.
  return true;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.
// Validate that one optional field is numeric when present.
static bool validateOptionalNumber(JsonObjectConst d, const char* key, String &err){  // Defines validateOptionalNumber and starts its implementation block.
  JsonVariantConst v = d[key];  // Declares v for use by the controller.
  if(v.isNull()) return true;  // Checks this condition before allowing the following operation.
  if(!jsonIsNumericScalar(v)){  // Checks this condition before allowing the following operation.
    err = String(key) + " must be numeric";  // Updates err for the next controller pass.
    return false;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  return true;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.
// Validate that one optional field is boolean when present.
static bool validateOptionalBool(JsonObjectConst d, const char* key, String &err){  // Defines validateOptionalBool and starts its implementation block.
  JsonVariantConst v = d[key];  // Declares v for use by the controller.
  if(v.isNull()) return true;  // Checks this condition before allowing the following operation.
  if(!v.is<bool>()){  // Checks this condition before allowing the following operation.
    err = String(key) + " must be boolean";  // Updates err for the next controller pass.
    return false;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  return true;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.
// Validate that one optional field is a string when present.
static bool validateOptionalString(JsonObjectConst d, const char* key, String &err){  // Defines validateOptionalString and starts its implementation block.
  JsonVariantConst v = d[key];  // Declares v for use by the controller.
  if(v.isNull()) return true;  // Checks this condition before allowing the following operation.
  if(!v.is<const char*>()){  // Checks this condition before allowing the following operation.
    err = String(key) + " must be a string";  // Updates err for the next controller pass.
    return false;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  return true;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.
// Validate one optional string field for length and control characters.
static bool validateOptionalStringField(JsonObjectConst d, const char* key, size_t maxLen, String &err){  // Defines validateOptionalStringField and starts its implementation block.
  if(!validateOptionalString(d, key, err)) return false;  // Checks this condition before allowing the following operation.
  JsonVariantConst v = d[key];  // Declares v for use by the controller.
  if(v.isNull()) return true;  // Checks this condition before allowing the following operation.
  const char* raw = v.as<const char*>();  // Declares raw for use by the controller.
  const size_t len = strlen(raw);  // Declares len for use by the controller.
  if(len > maxLen){  // Checks this condition before allowing the following operation.
    err = String(key) + " must be " + String((unsigned)maxLen) + " characters or fewer";  // Updates err for the next controller pass.
    return false;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  for(size_t i = 0; i < len; ++i){  // Repeats the following work while this loop condition allows it.
    const unsigned char c = (unsigned char)raw[i];  // Declares c for use by the controller.
    if(c < 32 || c == 127){  // Checks this condition before allowing the following operation.
      err = String(key) + " contains invalid control characters";  // Updates err for the next controller pass.
      return false;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  return true;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.
// Serve the embedded web page markup at the root path.
static void handleRoot(){  // Defines handleRoot and starts its implementation block.
  logReq("/");  // Calls logReq to perform this controller operation.
  sendNoCacheHeaders();  // Calls sendNoCacheHeaders to perform this controller operation.
  server.send_P(200, "text/html", INDEX_HTML);  // Handles the related saved-setting, network, or web-interface operation.
}  // Closes the current code block or declaration.
// Serve the embedded background artwork used by the live user interface.
void handleUiBackground(){  // Defines handleUiBackground and starts its implementation block.
  sendNoCacheHeaders();  // Calls sendNoCacheHeaders to perform this controller operation.
  server.send_P(200, "image/webp", reinterpret_cast<PGM_P>(UI_BACKGROUND_WEBP), UI_BACKGROUND_WEBP_LEN);  // Handles the related saved-setting, network, or web-interface operation.
}  // Closes the current code block or declaration.
// Build the live status JSON for the UI and WebSocket clients.
// Every controller value below comes from one completed 10 ms control pass.
void buildStatusJson(JsonDocument& d){  // Defines buildStatusJson and starts its implementation block.
  RuntimeTelemetrySnapshot rt;  // Declares rt for use by the controller.
  copyRuntimeTelemetrySnapshot(rt);  // Calls copyRuntimeTelemetrySnapshot to perform this controller operation.
  const RuntimeConfigSnapshot &cfg = rt.config;  // Updates cfg for the next controller pass.

  // Local names intentionally mirror the older global names used throughout this
  // builder. They now point at the immutable snapshot, which keeps the rest of
  // this long field-mapping section readable while preventing cross-pass mixing.
  const float mapKpa = rt.mapKpa;  // Declares mapKpa for use by the controller.
  const float mapKpaRaw = rt.mapKpaRaw;  // Declares mapKpaRaw for use by the controller.
  const float mapKpaControl = rt.mapKpaControl;  // Declares mapKpaControl for use by the controller.
  const float mapKpaMeasured = rt.mapKpaMeasured;  // Declares mapKpaMeasured for use by the controller.
  const float mapKpaMeasuredRaw = rt.mapKpaMeasuredRaw;  // Declares mapKpaMeasuredRaw for use by the controller.
  const float mapKpaMeasuredControl = rt.mapKpaMeasuredControl;  // Declares mapKpaMeasuredControl for use by the controller.
  const float linePsi = rt.linePsi;  // Declares linePsi for use by the controller.
  const float linePsiRaw = rt.linePsiRaw;  // Declares linePsiRaw for use by the controller.
  const float linePsiControl = rt.linePsiControl;  // Declares linePsiControl for use by the controller.
  const float cmdDuty = rt.cmdDuty;  // Declares cmdDuty for use by the controller.
  const float feedbackPumpDutyPct = rt.feedbackPumpDutyPct;  // Declares feedbackPumpDutyPct for use by the controller.
  const float pumpDemandDutyFloorPct = rt.pumpDemandDutyFloorPct;  // Declares pumpDemandDutyFloorPct for use by the controller.
  const float curvePctLive = rt.curvePctLive;  // Declares curvePctLive for use by the controller.
  const float targetFlowGph = rt.targetFlowGph;  // Declares targetFlowGph for use by the controller.
  const float modeledFlowGph = rt.modeledFlowGph;  // Declares modeledFlowGph for use by the controller.
  const float mixtureDensityGPerCc = rt.mixtureDensityGPerCc;  // Declares mixtureDensityGPerCc for use by the controller.
  const float correctedNozzleFlowGph = rt.correctedNozzleFlowGph;  // Declares correctedNozzleFlowGph for use by the controller.
  const float mapSensorVoltsNow = rt.mapSensorVoltsNow;  // Declares mapSensorVoltsNow for use by the controller.
  const float lineSensorVoltsNow = rt.lineSensorVoltsNow;  // Declares lineSensorVoltsNow for use by the controller.
  const float nozzleDpMinSeenPsiNow = rt.nozzleDpMinSeenPsiNow;  // Declares nozzleDpMinSeenPsiNow for use by the controller.
  const float nozzleDpMaxSeenPsiNow = rt.nozzleDpMaxSeenPsiNow;  // Declares nozzleDpMaxSeenPsiNow for use by the controller.
  const float nozzleRestrictionAvailableRatio = rt.nozzleRestrictionAvailableRatio;  // Declares nozzleRestrictionAvailableRatio for use by the controller.
  const float nozzleRestrictionStartDpPsi = rt.nozzleRestrictionStartDpPsi;  // Declares nozzleRestrictionStartDpPsi for use by the controller.
  const float nozzleRestrictionDpDecayPsi = rt.nozzleRestrictionDpDecayPsi;  // Declares nozzleRestrictionDpDecayPsi for use by the controller.
  const uint32_t deliveryShortfallSince = rt.deliveryShortfallSince;  // Declares deliveryShortfallSince for use by the controller.
  const uint32_t deliveryShortfallForMsNow = rt.deliveryShortfallForMsNow;  // Declares deliveryShortfallForMsNow for use by the controller.
  const uint32_t nozzleMonitorSettleRemainingMsNow = rt.nozzleMonitorSettleRemainingMsNow;  // Declares nozzleMonitorSettleRemainingMsNow for use by the controller.
  const uint32_t nozzleRestrictionPendingMs = rt.nozzleRestrictionPendingMs;  // Declares nozzleRestrictionPendingMs for use by the controller.
  const uint8_t baroCaptureValidSamples = rt.baroCaptureValidSamples;  // Declares baroCaptureValidSamples for use by the controller.
  const Mode modeNow = (Mode)rt.modeNow;  // Declares modeNow for use by the controller.
  const uint8_t sprayControlStateNow = rt.sprayControlStateNow;  // Declares sprayControlStateNow for use by the controller.
  const uint8_t nozzlePressureStateNow = rt.nozzlePressureStateNow;  // Declares nozzlePressureStateNow for use by the controller.
  const uint8_t nozzlePressureLastRealFaultPath = rt.nozzlePressureLastRealFaultPath;  // Declares nozzlePressureLastRealFaultPath for use by the controller.
  const uint8_t tbOutputModeNow = rt.tbOutputModeNow;  // Declares tbOutputModeNow for use by the controller.
  const bool baroCaptureUsedFallback = rt.baroCaptureUsedFallback;  // Declares baroCaptureUsedFallback for use by the controller.
  const bool flowModelValid = rt.flowModelValid;  // Declares flowModelValid for use by the controller.
  const bool pumpOn = rt.pumpOn;  // Declares pumpOn for use by the controller.
  const bool pumpPwmWriteOk = rt.pumpPwmWriteOk;  // Declares pumpPwmWriteOk for use by the controller.
  const bool pumpPwmApplicationFaultLatched = rt.pumpPwmApplicationFaultLatched;  // Declares pumpPwmApplicationFaultLatched for use by the controller.
  const bool pumpPwmBoostCutRetention = rt.pumpPwmBoostCutRetention;  // Declares pumpPwmBoostCutRetention for use by the controller.
  const bool pumpPwmOutputAuthorized = rt.pumpPwmOutputAuthorized;  // Declares pumpPwmOutputAuthorized for use by the controller.
  const bool solenoidOpen = rt.solenoidOpen;  // Declares solenoidOpen for use by the controller.
  const bool sprayRequestedNow = rt.sprayRequestedNow;  // Declares sprayRequestedNow for use by the controller.
  const bool sprayRequestOnPending = rt.sprayRequestOnPending;  // Declares sprayRequestOnPending for use by the controller.
  const bool sprayReentryHoldActive = rt.sprayReentryHoldActive;  // Declares sprayReentryHoldActive for use by the controller.
  const bool redLedOn = rt.redLedOn;  // Declares redLedOn for use by the controller.
  const bool blueLedOn = rt.blueLedOn;  // Declares blueLedOn for use by the controller.
  const bool yellowLedOn = rt.yellowLedOn;  // Declares yellowLedOn for use by the controller.
  const bool greenLedOn = rt.greenLedOn;  // Declares greenLedOn for use by the controller.
  const bool redLedPinLevel = rt.redLedPinLevel;  // Declares redLedPinLevel for use by the controller.
  const bool blueLedPinLevel = rt.blueLedPinLevel;  // Declares blueLedPinLevel for use by the controller.
  const bool yellowLedPinLevel = rt.yellowLedPinLevel;  // Declares yellowLedPinLevel for use by the controller.
  const bool greenLedPinLevel = rt.greenLedPinLevel;  // Declares greenLedPinLevel for use by the controller.
  const bool boostCutOn = rt.boostCutOn;  // Declares boostCutOn for use by the controller.
  const bool timingCutOn = rt.timingCutOn;  // Declares timingCutOn for use by the controller.
  const bool levelLowState = rt.levelLowState;  // Declares levelLowState for use by the controller.
  const bool levelRawLast = rt.levelRawLast;  // Declares levelRawLast for use by the controller.
  const bool levelLowTimingCutLatched = rt.levelLowTimingCutLatched;  // Declares levelLowTimingCutLatched for use by the controller.
  const bool levelLowBoostCutRetention = rt.levelLowBoostCutRetention;  // Declares levelLowBoostCutRetention for use by the controller.
  const bool faultLatched = rt.faultLatched;  // Declares faultLatched for use by the controller.
  const bool pressureReadyFaultLatched = rt.pressureReadyFaultLatched;  // Declares pressureReadyFaultLatched for use by the controller.
  const bool nozzlePressureBoostCutRetention = rt.nozzlePressureBoostCutRetention;  // Declares nozzlePressureBoostCutRetention for use by the controller.
  const bool pressureReadyBoostCutRetention = rt.pressureReadyBoostCutRetention;  // Declares pressureReadyBoostCutRetention for use by the controller.
  const bool mapSensorElectricalFault = rt.mapSensorElectricalFault;  // Declares mapSensorElectricalFault for use by the controller.
  const bool lineSensorElectricalFault = rt.lineSensorElectricalFault;  // Declares lineSensorElectricalFault for use by the controller.
  const float baroKpaMeasured = rt.baroKpa;  // Declares baroKpaMeasured for use by the controller.
  const float baroPsiMeasured = baroKpaMeasured * 0.1450377377f;  // Declares baroPsiMeasured for use by the controller.
  // Boost is a physical MAP-minus-ambient report. Never derive it from the
  // active Force MAP value used to exercise the spray-request curve.
  const bool boostMeasuredValid = !mapSensorElectricalFault && !cfg.forceMapSensorElectricalFault &&  // Declares boostMeasuredValid for use by the controller.
    isfinite(mapKpaMeasured) && isfinite(mapKpaMeasuredRaw) &&  // Calls isfinite to perform this controller operation.
    isfinite(baroKpaMeasured) && mapKpaMeasuredRaw > 0.0f;  // Calls isfinite to perform this controller operation.
  const float boostPsiMeasured = max(0.0f, (mapKpaMeasured - baroKpaMeasured) * 0.1450377377f);  // Clamp vacuum to zero because this gauge reports boost, not vacuum.
  const bool mapSensorBoostCutRetention = rt.mapSensorBoostCutRetention;  // Declares mapSensorBoostCutRetention for use by the controller.
  const bool lineSensorBoostCutRetention = rt.lineSensorBoostCutRetention;  // Declares lineSensorBoostCutRetention for use by the controller.
  const bool nozzleRestrictionSuspected = rt.nozzleRestrictionSuspected;  // Declares nozzleRestrictionSuspected for use by the controller.
  const bool nozzleRestrictionPending = rt.nozzleRestrictionPending;  // Declares nozzleRestrictionPending for use by the controller.
  const bool nozzleMonitorArmedNow = rt.nozzleMonitorArmedNow;  // Declares nozzleMonitorArmedNow for use by the controller.
  const bool pressureReady = rt.pressureReady;  // Declares pressureReady for use by the controller.
  const bool pressureBuildActive = rt.pressureBuildActive;  // Declares pressureBuildActive for use by the controller.
  const bool degradedLineSensorSprayActive = rt.degradedLineSensorSprayActive;  // Declares degradedLineSensorSprayActive for use by the controller.
  const bool tbBrakeInputOn = rt.tbBrakeInputOn;  // Declares tbBrakeInputOn for use by the controller.
  const bool tbBrakeAuxOn = rt.tbBrakeAuxOn;  // Declares tbBrakeAuxOn for use by the controller.
  const bool tbBumpInputOn = rt.tbBumpInputOn;  // Declares tbBumpInputOn for use by the controller.
  const bool tbArmInputOn = rt.tbArmInputOn;  // Declares tbArmInputOn for use by the controller.
  const bool tbModeInputPressed = rt.tbModeInputPressed;  // Declares tbModeInputPressed for use by the controller.
  const bool tbArmedEffective = rt.tbArmedEffective;  // Declares tbArmedEffective for use by the controller.
  const bool tbBumpActive = rt.tbBumpActive;  // Declares tbBumpActive for use by the controller.
  const bool tbOutputInterlock = rt.tbOutputInterlock;  // Declares tbOutputInterlock for use by the controller.
  const bool tbOutputOn = rt.tbOutputOn;  // Declares tbOutputOn for use by the controller.
  const bool timingCutPinLevel = gpio_get_level((gpio_num_t)PIN_TIMING_CUT_DRIVER) != 0;  // Read the physical timing-cut driver pin for status readback.
  const bool boostCutPinLevel = gpio_get_level((gpio_num_t)PIN_BOOST_CUT_DRIVER) != 0;  // Read the physical boost-cut driver pin for status readback.
  const bool tbBrakePinLevel = gpio_get_level((gpio_num_t)PIN_TB_BRAKE) != 0;  // Read the physical trans-brake input pin for status readback.
  const bool tbBumpPinLevel = gpio_get_level((gpio_num_t)PIN_TB_BUMP) != 0;  // Read the physical bump input pin for status readback.
  const bool tbModePinLevel = gpio_get_level((gpio_num_t)PIN_TB_MODE) != 0;  // Read the physical mode-button input pin for status readback.
  const bool tbArmPinLevel = gpio_get_level((gpio_num_t)PIN_TB_ARM) != 0;  // Read the physical arm input pin for status readback.
  const bool tbAuxPinLevel = gpio_get_level((gpio_num_t)PIN_TB_AUX_OUT) != 0;  // Read the physical auxiliary-output pin for status readback.
  const bool tbOutputPinLevel = gpio_get_level((gpio_num_t)PIN_TB_OUTPUT) != 0;  // Read the physical trans-brake output pin for status readback.
  const bool timingCutPinExpectedLevel = timing_cut_driver_active_high ? timingCutOn : !timingCutOn;  // Calculate the electrical timing-cut level expected from the active-high setting.
  const bool boostCutPinExpectedLevel = boost_cut_driver_active_high ? !boostCutOn : boostCutOn;  // Calculate the electrical boost-cut level expected from the active-high setting.
  const bool timingCutPinFailure = timingCutPinLevel != timingCutPinExpectedLevel;  // Flag a timing-cut command/readback failure for the UI.
  const bool boostCutPinFailure = boostCutPinLevel != boostCutPinExpectedLevel;  // Flag a boost-cut command/readback failure for the UI.
  const bool tbAuxPinFailure = tbAuxPinLevel != tbBrakeAuxOn;  // Flag an auxiliary-output command/readback failure for the UI.
  const bool tbOutputPwmActive = tbBumpActive;  // Treat an active trans-brake bump as PWM because GPIO18 intentionally alternates HIGH and LOW during that state.
  const bool tbOutputPinFailure = (!tbOutputPwmActive && tbOutputPinLevel != tbOutputOn);  // Retain the pre-B-189 status-only check; this flag never changes brake control.
  const bool pumpRelayExpectedPinLevel = pumpOn ? pump_relay_active_high : !pump_relay_active_high;  // Calculate the relay command's stable GPIO level.
  const bool pumpPinFailure = rt.pumpPinLevel != pumpRelayExpectedPinLevel;  // Report controller command/readback mismatch.
  const bool solenoidPinFailure = rt.solenoidPinLevel != solenoidOpen;  // Flag a GPIO16 command/readback failure.
  const bool redLedPinFailure = redLedPinLevel != redLedOn;  // Flag a GPIO33 command/readback failure.
  const bool blueLedPinFailure = blueLedPinLevel != blueLedOn;  // Flag a GPIO22 command/readback failure.
  const bool yellowLedPinFailure = yellowLedPinLevel != yellowLedOn;  // Flag a GPIO26 command/readback failure.
  const bool greenLedPinFailure = greenLedPinLevel != greenLedOn;  // Flag a GPIO4 command/readback failure.

  // The configuration paired with this telemetry pass is also snapshotted.
  const uint8_t force_level_mode = cfg.forceLevelMode;  // Declares force_level_mode for use by the controller.
  const float force_map_kpa = cfg.forceMapKpa;  // Declares force_map_kpa for use by the controller.
  const float force_line_psi = cfg.forceLinePsi;  // Declares force_line_psi for use by the controller.
  const float force_nozzle_dp_psi = cfg.forceNozzleDpPsi;  // Declares force_nozzle_dp_psi for use by the controller.
  const float force_baro_kpa = cfg.forceBaroKpa;  // Declares force_baro_kpa for use by the controller.
  const uint8_t force_solenoid_mode = cfg.forceSolenoidMode;  // Declares force_solenoid_mode for use by the controller.
  const uint8_t force_pump_mode = cfg.forcePumpMode;  // Declares force_pump_mode for use by the controller.
  const float target_clamp_pct = cfg.targetClampPct;  // Declares target_clamp_pct for use by the controller.
  const bool spray_response_bypass = cfg.sprayResponseBypass;  // Declares spray_response_bypass for use by the controller.
  const float spray_enable_line_target_psi = cfg.sprayEnableLineTargetPsi;  // Declares spray_enable_line_target_psi for use by the controller.
  const bool low_level_safety_bypass = cfg.lowLevelSafetyBypass;  // Declares low_level_safety_bypass for use by the controller.
  const bool nozzle_delivery_bypass = cfg.nozzleDeliveryBypass;  // Declares nozzle_delivery_bypass for use by the controller.
  const bool map_sensor_monitor_bypass = cfg.mapSensorMonitorBypass;  // Declares map_sensor_monitor_bypass for use by the controller.
  const bool line_sensor_monitor_bypass = cfg.lineSensorMonitorBypass;  // Declares line_sensor_monitor_bypass for use by the controller.
  const bool sensor_fault_safety_bypass = cfg.sensorFaultSafetyBypass;  // Declares sensor_fault_safety_bypass for use by the controller.
  const bool degraded_linear_spray_mode = cfg.degradedLinearSprayMode;  // Declare the clear Degraded Linear Spray Mode state for status building.
  const bool nozzle_restriction_monitor_bypass = cfg.nozzleRestrictionMonitorBypass;  // Declares nozzle_restriction_monitor_bypass for use by the controller.
  const bool force_boost_cut = cfg.forceBoostCut;  // Declares force_boost_cut for use by the controller.
  const bool force_timing_cut = cfg.forceTimingCut;  // Declares force_timing_cut for use by the controller.
  const bool force_nozzle_delivery_fault = cfg.forceNozzleDeliveryFault;  // Declares force_nozzle_delivery_fault for use by the controller.
  const bool force_spray_response_fault = cfg.forceSprayResponseFault;  // Declares force_spray_response_fault for use by the controller.
  const bool force_nozzle_restriction_warning = cfg.forceNozzleRestrictionWarning;  // Declares force_nozzle_restriction_warning for use by the controller.
  const bool force_map_sensor_electrical_fault = cfg.forceMapSensorElectricalFault;  // Declares force_map_sensor_electrical_fault for use by the controller.
  const bool force_line_sensor_electrical_fault = cfg.forceLineSensorElectricalFault;  // Declares force_line_sensor_electrical_fault for use by the controller.
  const uint32_t delivery_fault_delay_ms = cfg.deliveryFaultDelayMs;  // Declares delivery_fault_delay_ms for use by the controller.
  const float nozzle_monitor_arm_target_pct = cfg.nozzleMonitorArmTargetPct;  // Declares nozzle_monitor_arm_target_pct for use by the controller.
  const uint32_t nozzle_monitor_settle_ms = cfg.nozzleMonitorSettleMs;  // Declares nozzle_monitor_settle_ms for use by the controller.
  const uint32_t level_debounce_ms = cfg.levelDebounceMs;  // Declares level_debounce_ms for use by the controller.
  const float tb_pwm_hz = cfg.tbPwmHz;  // Declares tb_pwm_hz for use by the controller.
  const float tb_duty_pct = cfg.tbDutyPct;  // Declares tb_duty_pct for use by the controller.
  const uint32_t tb_bump_time_ms = cfg.tbBumpTimeMs;  // Declares tb_bump_time_ms for use by the controller.
  const uint32_t tb_brake_debounce_ms = cfg.tbBrakeDebounceMs;  // Declares tb_brake_debounce_ms for use by the controller.
  const bool tb_ramp_enabled = cfg.tbRampEnabled;  // Declares tb_ramp_enabled for use by the controller.
  const uint32_t tb_ramp_time_ms = cfg.tbRampTimeMs;  // Declares tb_ramp_time_ms for use by the controller.
  const uint8_t tb_mode = cfg.tbMode;  // Declares tb_mode for use by the controller.
  const uint32_t tb_safety_max_on_ms = cfg.tbSafetyMaxOnMs;  // Declares tb_safety_max_on_ms for use by the controller.
  const uint8_t force_tb_brake_mode = cfg.forceTbBrakeMode;  // Declares force_tb_brake_mode for use by the controller.
  const uint8_t force_tb_bump_mode = cfg.forceTbBumpMode;  // Declares force_tb_bump_mode for use by the controller.
  const uint8_t force_tb_arm_mode = cfg.forceTbArmMode;  // Declares force_tb_arm_mode for use by the controller.
  const uint8_t force_tb_mode_override = cfg.forceTbModeOverride;  // Declares force_tb_mode_override for use by the controller.
  const uint8_t force_tb_output_mode = cfg.forceTbOutputMode;  // Declares force_tb_output_mode for use by the controller.
  const float force_tb_duty_pct = cfg.forceTbDutyPct;  // Declares force_tb_duty_pct for use by the controller.
  const bool tb_session_armed = cfg.tbSessionArmed;  // Declares tb_session_armed for use by the controller.

  const float baroKpaNow = force_baro_kpa >= 0.0f ? force_baro_kpa : rt.baroKpa;  // Reference used by this exact pass.
  const float baroPsiNow = baroKpaNow * 0.1450377377f;  // Convert active barometric reference from kilopascal absolute to pounds per square inch absolute.
  const float nozzleDpPsiNow = rt.nozzleDpPsi;  // Use the exact differential pressure calculated by this control pass.
  bool levelLow = levelLowState;  // Start from debounced level switch state.
  if(force_level_mode==1) levelLow = true;  // Bench test override that forces low level.
  else if(force_level_mode==2) levelLow = false;  // Bench test override that forces level okay.
  const bool levelLowEffective = levelLow && !low_level_safety_bypass;  // Declares levelLowEffective for use by the controller.
  const bool levelLowTimingCutNow = levelLowTimingCutLatched && !low_level_safety_bypass;  // Declares levelLowTimingCutNow for use by the controller.
  const bool levelLowBoostCutRetentionNow = levelLowBoostCutRetention && !low_level_safety_bypass;  // Declares levelLowBoostCutRetentionNow for use by the controller.
  const bool levelOkNow = !levelLowEffective;  // Convenience flag used by status and safety summaries.
  // Monitor bypasses clear automatic latches, but the runtime safety resolver
  // still honors absolute manual fault triggers. Report those same commands;
  // never show a forced fault CLEAR while its real cut outputs remain active.
  const bool nozzlePressureFaultManualNow = force_nozzle_delivery_fault;  // Declares nozzlePressureFaultManualNow for use by the controller.
  const bool nozzlePressureFaultRealNow = faultLatched && !nozzle_delivery_bypass;  // Declares nozzlePressureFaultRealNow for use by the controller.
  const bool nozzlePressureFaultNow = nozzlePressureFaultManualNow || nozzlePressureFaultRealNow;  // Declares nozzlePressureFaultNow for use by the controller.
  const bool pressureReadyFaultNow = force_spray_response_fault ||  // Declares pressureReadyFaultNow for use by the controller.
    (pressureReadyFaultLatched && !spray_response_bypass);  // Continues the expression or argument list from the preceding line.
  const bool nozzlePressureBoostCutRetentionNow = nozzlePressureBoostCutRetention;  // Declares nozzlePressureBoostCutRetentionNow for use by the controller.
  const bool nozzlePressureBoostCutRetentionRealNow = nozzlePressureBoostCutRetention;  // Declares nozzlePressureBoostCutRetentionRealNow for use by the controller.
  const bool pressureReadyBoostCutRetentionNow = pressureReadyBoostCutRetention;  // Real pressure-ready boost cut retention remains visible until reboot.
  const bool mapSensorFaultForSafety = mapSensorElectricalFault || force_map_sensor_electrical_fault;  // Include the physical MAP fault or its explicit Test trigger in safety evaluation.
  const bool lineSensorFaultForSafety = lineSensorElectricalFault || force_line_sensor_electrical_fault;  // Include the physical line fault or its explicit Test trigger in safety evaluation.
  const bool mapSensorFaultEffective = mapSensorFaultForSafety && !map_sensor_monitor_bypass && !sensor_fault_safety_bypass;  // Apply both MAP bypass controls without hiding raw or forced diagnostics.
  const bool lineSensorFaultEffective = lineSensorFaultForSafety && !line_sensor_monitor_bypass && !sensor_fault_safety_bypass && !degraded_linear_spray_mode;  // Apply line bypasses and Degraded Linear Spray Mode to raw or forced line faults.
  const bool nozzleRestrictionWarningRaw = nozzleRestrictionSuspected || force_nozzle_restriction_warning;  // Declares nozzleRestrictionWarningRaw for use by the controller.
  const bool nozzleRestrictionWarningNow = nozzleRestrictionWarningRaw && !nozzle_restriction_monitor_bypass;  // Declares nozzleRestrictionWarningNow for use by the controller.
  const bool nozzlePressurePendingNow = (deliveryShortfallSince > 0) && !nozzlePressureFaultNow && nozzleMonitorArmedNow;  // Declares nozzlePressurePendingNow for use by the controller.
  const char* nozzlePressureStateDetail = "NONE";  // Declares nozzlePressureStateDetail for use by the controller.
  if(nozzlePressureFaultManualNow){  // Checks this condition before allowing the following operation.
    nozzlePressureStateDetail = "FAULT (MANUAL)";  // Updates nozzlePressureStateDetail for the next controller pass.
  }else if(nozzlePressureFaultRealNow){  // Defines if and starts its implementation block.
    nozzlePressureStateDetail = (nozzlePressureLastRealFaultPath == NOZZLE_PRESSURE_PATH_CRITICAL_LOW) ? "FAULT (CRITICAL LOW)" : "FAULT (DELIVERY SHORTFALL)";  // Updates nozzlePressureStateDetail for the next controller pass.
  }else if(nozzlePressureBoostCutRetentionRealNow){  // Defines if and starts its implementation block.
    if(nozzlePressureLastRealFaultPath == NOZZLE_PRESSURE_PATH_CRITICAL_LOW){  // Checks this condition before allowing the following operation.
      nozzlePressureStateDetail = "BOOST CUT RETENTION (CRITICAL LOW)";  // Updates nozzlePressureStateDetail for the next controller pass.
    }else if(nozzlePressureLastRealFaultPath == NOZZLE_PRESSURE_PATH_DELIVERY_SHORTFALL){  // Defines if and starts its implementation block.
      nozzlePressureStateDetail = "BOOST CUT RETENTION (DELIVERY SHORTFALL)";  // Updates nozzlePressureStateDetail for the next controller pass.
    }else{  // Starts the control block that follows this statement.
      nozzlePressureStateDetail = "BOOST CUT RETENTION";  // Updates nozzlePressureStateDetail for the next controller pass.
    }  // Closes the current code block or declaration.
  }else if(nozzlePressurePendingNow){  // Defines if and starts its implementation block.
    nozzlePressureStateDetail = "PENDING (DELIVERY SHORTFALL)";  // Updates nozzlePressureStateDetail for the next controller pass.
  }  // Closes the current code block or declaration.
  const char* reason = "None";  // Human-readable current fault status used uniformly across status outputs.
  if(mapSensorFaultForSafety && lineSensorFaultForSafety) reason = (!mapSensorFaultEffective && !lineSensorFaultEffective)  // Checks this condition before allowing the following operation.
    ? "MAP and Line Pressure Sensor Electrical Faults (Bypassed)"  // Continues the conditional expression from the preceding line.
    : "MAP and Line Pressure Sensor Electrical Faults";  // Continues the conditional expression from the preceding line.
  else if(mapSensorFaultForSafety) reason = (map_sensor_monitor_bypass || sensor_fault_safety_bypass) ? "MAP Sensor Electrical Fault (Bypassed)" : (force_map_sensor_electrical_fault && !mapSensorElectricalFault ? "MAP Sensor Electrical Fault (Test Forced)" : "MAP Sensor Electrical Fault");  // Runs the alternate path when the preceding condition was false.
  else if(lineSensorFaultForSafety) reason = degraded_linear_spray_mode  // Runs the alternate path when the preceding condition was false.
    ? "Line Pressure Sensor Electrical Fault (Degraded Relay Spray Mode)"  // Continues the conditional expression from the preceding line.
    : ((line_sensor_monitor_bypass || sensor_fault_safety_bypass) ? "Line Pressure Sensor Electrical Fault (Bypassed)" : (force_line_sensor_electrical_fault && !lineSensorElectricalFault ? "Line Pressure Sensor Electrical Fault (Test Forced)" : "Line Pressure Sensor Electrical Fault"));  // Continues the conditional expression from the preceding line.
  else if(mapSensorBoostCutRetention) reason = "MAP Sensor Electrical Fault (Boost Cut Retention)";  // Runs the alternate path when the preceding condition was false.
  else if(lineSensorBoostCutRetention) reason = "Line Pressure Sensor Electrical Fault (Boost Cut Retention)";  // Runs the alternate path when the preceding condition was false.
  else if(pumpPwmApplicationFaultLatched) reason = pumpPwmBoostCutRetention  // Runs the alternate path when the preceding condition was false.
    ? "Pump Output Application Fault (Boost Cut Retention)"  // Continues the conditional expression from the preceding line.
    : "Pump Output Application Fault";  // Continues the conditional expression from the preceding line.
  else if(force_timing_cut) reason = "Manual Timing Cut";  // Manual timing cut latch takes highest priority after live sensor wiring faults.
  else if(force_boost_cut) reason = "Manual Boost Cut";  // Manual boost cut latch is next priority.
  else if(force_spray_response_fault) reason = "Spray Response Fault (Manual)";  // Runs the alternate path when the preceding condition was false.
  else if(pressureReadyFaultNow) reason = "Spray Response Timeout Fault";  // Runs the alternate path when the preceding condition was false.
  else if(nozzlePressureFaultManualNow) reason = "Nozzle Delivery Fault (Manual)";  // Runs the alternate path when the preceding condition was false.
  else if(nozzlePressureFaultRealNow) reason = (nozzlePressureLastRealFaultPath == NOZZLE_PRESSURE_PATH_CRITICAL_LOW) ? "Nozzle Delivery Fault (Fast Loss)" : "Nozzle Delivery Fault (Pressure Limited)";  // Runs the alternate path when the preceding condition was false.
  else if(pressureReadyBoostCutRetentionNow) reason = "Spray Response Timeout Fault (Boost Cut Retention)";  // Runs the alternate path when the preceding condition was false.
  else if(nozzlePressureBoostCutRetentionRealNow){  // Runs the alternate path when the preceding condition was false.
    if(nozzlePressureLastRealFaultPath == NOZZLE_PRESSURE_PATH_CRITICAL_LOW){  // Checks this condition before allowing the following operation.
      reason = "Nozzle Delivery Fault (Boost Cut Retention - Fast Loss)";  // Updates reason for the next controller pass.
    }else if(nozzlePressureLastRealFaultPath == NOZZLE_PRESSURE_PATH_DELIVERY_SHORTFALL){  // Defines if and starts its implementation block.
      reason = "Nozzle Delivery Fault (Boost Cut Retention)";  // Updates reason for the next controller pass.
    }else{  // Starts the control block that follows this statement.
      reason = "Nozzle Delivery Fault (Boost Cut Retention)";  // Updates reason for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  else if(levelLowTimingCutNow) reason = "Low Level (Timing Cut)";  // Low level happened during spray and the timing-cut portion is still active.
  else if(levelLowBoostCutRetentionNow) reason = "Low Level (Boost Cut Retention)";  // Low level spray event timing cut has cleared, but boost cut stays retained until refill.
  else if(levelLowEffective) reason = "Low Level";  // Low level boost cut before spray.
  else if(nozzleRestrictionWarningNow) reason = force_nozzle_restriction_warning ? "Suspected Nozzle Restriction (Manual)" : "Suspected Nozzle Restriction";  // Runs the alternate path when the preceding condition was false.
  const bool sprayActiveNow = solenoidOpen && sprayRequestedNow;  // Declares sprayActiveNow for use by the controller.
  const float modeledFlowCcMinNow = modeledFlowGph * 3785.411784f / 60.0f;  // Declares modeledFlowCcMinNow for use by the controller.
  // The network line displayed in the user interface is built here.
  String n;  // Declares n for use by the controller.
  if(WiFi.getMode() == WIFI_AP){  // Checks this condition before allowing the following operation.
    n += String("AP: ") + wifiSsid + "  IP: " + WiFi.softAPIP().toString();  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  if(WiFi.getMode() == WIFI_STA){  // Checks this condition before allowing the following operation.
    if(n.length()) n += "  |  ";  // Checks this condition before allowing the following operation.
    n += String("STA: ") + (WiFi.isConnected() ? WiFi.localIP().toString() : "connecting...");  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  netLine = n;  // Save network summary string for user interface status card.
  if(modeNow==MODE_IAT_CUT) d["stateText"] = "Timing Cut";  // Primary state banner for user interface.
  else if(boostCutOn) d["stateText"] = "Boost Cut";  // Secondary state banner when boost cut is active without timing cut.
  else d["stateText"] = "";  // No banner when system is healthy.

  // Live Sensor And Output Values Shown In Gauges And Status Tiles.
  d["mapKpa"] = (double)mapKpa;  // Adds this named field to the JSON status response.
  d["controlPassMs"] = (uint32_t)rt.controlPassMs;  // Adds this named field to the JSON status response.
  d["mapKpaRaw"] = (double)mapKpaRaw;  // Adds this named field to the JSON status response.
  d["mapKpaControl"] = (double)mapKpaControl;  // Adds this named field to the JSON status response.
  d["mapKpaMeasured"] = (double)mapKpaMeasured;  // Adds this named field to the JSON status response.
  d["mapKpaMeasuredRaw"] = (double)mapKpaMeasuredRaw;  // Adds this named field to the JSON status response.
  d["mapKpaMeasuredControl"] = (double)mapKpaMeasuredControl;  // Adds this named field to the JSON status response.
  d["linePsi"] = (double)linePsi;  // Adds this named field to the JSON status response.
  d["linePsiRaw"] = (double)linePsiRaw;  // Adds this named field to the JSON status response.
  d["linePsiControl"] = (double)linePsiControl;  // Adds this named field to the JSON status response.
  d["baroKpa"] = (double)baroKpaNow;  // Adds this named field to the JSON status response.
  d["baroPsi"] = (double)baroPsiNow;  // Adds this named field to the JSON status response.
  d["baroKpaMeasured"] = (double)baroKpaMeasured;  // Adds this named field to the JSON status response.
  d["baroPsiMeasured"] = (double)baroPsiMeasured;  // Adds this named field to the JSON status response.
  if(boostMeasuredValid) d["boostPsi"] = (double)boostPsiMeasured;  // Checks this condition before allowing the following operation.
  else d["boostPsi"] = nullptr;  // Runs the alternate path when the preceding condition was false.
  d["boostPsiValid"] = boostMeasuredValid;  // Adds this named field to the JSON status response.
  d["baroCaptureFallback"] = baroCaptureUsedFallback;  // Adds this named field to the JSON status response.
  d["baroCaptureValidSamples"] = (int)baroCaptureValidSamples;  // Adds this named field to the JSON status response.
  d["nozzleDpPsi"] = (double)nozzleDpPsiNow;  // Adds this named field to the JSON status response.
  d["pumpDutyPct"] = (double)cmdDuty;  // Adds this named field to the JSON status response.
  d["flowControlTrimScale"] = 1.0f;  // Expose the applied automatic damping for engineering checks, not user tuning.
  d["pumpTrimLearnedCells"] = rt.pumpTrimLearnedCells;  // Report the count of actually observed hidden table cells.
  d["feedbackPumpDutyPct"] = (double)feedbackPumpDutyPct;  // Adds this named field to the JSON status response.
  d["pumpDemandDutyFloorPct"] = (double)pumpDemandDutyFloorPct;  // Adds this named field to the JSON status response.
  d["curvePct"] = (double)curvePctLive;  // Adds this named field to the JSON status response.
  d["targetClampPct"] = (double)target_clamp_pct;  // Adds this named field to the JSON status response.
  d["pumpOn"] = pumpOn;  // Adds this named field to the JSON status response.
  d["pumpLearningEnabled"] = false;
  d["pumpFeedbackEnabled"] = false;
  d["nozzleRestrictionAutomaticAvailable"] = false;
  d["pumpRelayActiveHigh"] = pump_relay_active_high;  // Report the fixed relay polarity used by this revision.
  d["pumpRelayApplied"] = pumpPwmWriteOk;  // Report controller-pin application/readback health.
  d["pumpRelayApplicationFault"] = pumpPwmApplicationFaultLatched;  // Report the reboot-latched relay output fault.
  d["pumpRelayBoostCutRetention"] = pumpPwmBoostCutRetention;  // Report boost retention associated with a relay application fault.
  d["pumpRelayOutputAuthorized"] = pumpPwmOutputAuthorized;  // Report the current logical energize permit.
  d["pumpRelayPinLevel"] = rt.pumpPinLevel;  // Report the raw GPIO26 controller-pin level.
  d["pumpDriverPin"] = PIN_PUMP_DRIVER;  // Adds this named field to the JSON status response.
  d["pumpDriverPinLevel"] = rt.pumpPinLevel;  // Adds this named field to the JSON status response.
  d["pumpPinFailure"] = pumpPinFailure;  // Adds the stable GPIO17 failure flag to the JSON status response.
  d["solenoidOpen"] = solenoidOpen;  // Adds this named field to the JSON status response.
  d["solenoidPinLevel"] = rt.solenoidPinLevel;  // Adds this named field to the JSON status response.
  d["solenoidPinFailure"] = solenoidPinFailure;  // Adds the GPIO16 failure flag to the JSON status response.
  d["sprayActive"] = sprayActiveNow;  // Adds this named field to the JSON status response.
  d["levelOk"] = levelOkNow;  // Adds this named field to the JSON status response.
  d["redLedOn"]    = redLedOn;  // Adds this named field to the JSON status response.
  d["blueLedOn"]   = blueLedOn;  // Adds this named field to the JSON status response.
  d["yellowLedOn"] = yellowLedOn;  // Adds this named field to the JSON status response.
  d["greenLedOn"]  = greenLedOn;  // Adds this named field to the JSON status response.
  d["redLedPinLevel"] = redLedPinLevel;  // Adds this named field to the JSON status response.
  d["redLedPinFailure"] = redLedPinFailure;  // Adds the GPIO33 failure flag to the JSON status response.
  d["blueLedPinLevel"] = blueLedPinLevel;  // Adds this named field to the JSON status response.
  d["blueLedPinFailure"] = blueLedPinFailure;  // Adds the GPIO22 failure flag to the JSON status response.
  d["yellowLedPinLevel"] = yellowLedPinLevel;  // Adds this named field to the JSON status response.
  d["yellowLedPinFailure"] = yellowLedPinFailure;  // Adds the GPIO26 failure flag to the JSON status response.
  d["greenLedPinLevel"] = greenLedPinLevel;  // Adds this named field to the JSON status response.
  d["greenLedPinFailure"] = greenLedPinFailure;  // Adds the GPIO4 failure flag to the JSON status response.
  d["boostCutOn"] = boostCutOn;  // Adds this named field to the JSON status response.
  d["boostCutPinLevel"] = boostCutPinLevel;  // Adds the raw boost-cut GPIO23 level to the JSON status response.
  d["boostCutPinFailure"] = boostCutPinFailure;  // Adds the boost-cut GPIO23 failure flag to the JSON status response.
  d["levelLow"] = levelLow;  // Adds this named field to the JSON status response.
  d["levelDebounced"] = levelLowState;  // Adds this named field to the JSON status response.
  d["forcePumpMode"] = (int)force_pump_mode;  // Adds this named field to the JSON status response.
  d["forceSolenoidMode"] = (int)force_solenoid_mode;  // Adds this named field to the JSON status response.
  d["forceLevel"] = (int)force_level_mode;  // Adds this named field to the JSON status response.
  d["forceMapKpa"] = (double)force_map_kpa;  // Adds this named field to the JSON status response.
  d["forceLinePsi"] = (double)force_line_psi;  // Adds this named field to the JSON status response.
  d["forceNozzleDpPsi"] = (double)force_nozzle_dp_psi;  // Adds this named field to the JSON status response.
  d["forceBaroKpa"] = (double)force_baro_kpa;  // Adds this named field to the JSON status response.
  d["timingCutOn"] = timingCutOn;  // Adds this named field to the JSON status response.
  d["timingCutPinLevel"] = timingCutPinLevel;  // Adds the raw timing-cut GPIO32 level to the JSON status response.
  d["timingCutPinFailure"] = timingCutPinFailure;  // Adds the timing-cut GPIO32 failure flag to the JSON status response.
  d["levelBoostCutRetention"] = levelLowBoostCutRetentionNow;  // Adds this named field to the JSON status response.
  d["tbBrakeInput"] = (bool)tbBrakeInputOn;  // Adds this named field to the JSON status response.
  d["tbBrakePinLevel"] = tbBrakePinLevel;  // Adds the raw trans-brake brake-input GPIO19 level to the JSON status response.
  d["tbBrakeAuxOn"] = (bool)tbBrakeAuxOn;  // Adds this named field to the JSON status response.
  d["tbAuxPinLevel"] = tbAuxPinLevel;  // Adds the raw trans-brake auxiliary-output GPIO5 level to the JSON status response.
  d["tbAuxPinFailure"] = tbAuxPinFailure;  // Adds the trans-brake auxiliary-output GPIO5 failure flag to the JSON status response.
  d["tbBumpInput"] = (bool)tbBumpInputOn;  // Adds this named field to the JSON status response.
  d["tbBumpPinLevel"] = tbBumpPinLevel;  // Adds the raw trans-brake bump-input GPIO21 level to the JSON status response.
  d["tbArmInput"] = (bool)tbArmInputOn;  // Adds this named field to the JSON status response.
  d["tbArmPinLevel"] = tbArmPinLevel;  // Adds the raw trans-brake arm-input GPIO13 level to the JSON status response.
  d["tbModeInput"] = (bool)tbModeInputPressed;  // Adds this named field to the JSON status response.
  d["tbModePinLevel"] = tbModePinLevel;  // Adds the raw trans-brake mode-input GPIO14 level to the JSON status response.
  d["tbArmed"] = (bool)tbArmedEffective;  // Adds this named field to the JSON status response.
  d["tbSessionArmed"] = tb_session_armed;  // Adds this named field to the JSON status response.
  d["tbBumpActive"] = (bool)tbBumpActive;  // Adds this named field to the JSON status response.
  d["tbOutputInterlock"] = (bool)tbOutputInterlock;  // Adds the trans-brake output interlock state to the JSON status response.
  d["tbOutputOn"] = (bool)tbOutputOn;  // Adds this named field to the JSON status response.
  d["tbOutputPinLevel"] = tbOutputPinLevel;  // Adds the raw trans-brake output GPIO18 level to the JSON status response.
  d["tbOutputPinFailure"] = tbOutputPinFailure;  // Adds the trans-brake output GPIO18 failure flag to the JSON status response.
  d["tbOutputState"] = transbrakeOutputStateName(tbOutputModeNow);  // Adds this named field to the JSON status response.
  d["tbModeName"] = transbrakeModeName((force_tb_mode_override == 1) ? 0 : ((force_tb_mode_override == 2) ? 1 : tb_mode));  // Adds this named field to the JSON status response.
  d["forceTbBrake"] = (int)force_tb_brake_mode;  // Adds this named field to the JSON status response.
  d["forceTbBump"] = (int)force_tb_bump_mode;  // Adds this named field to the JSON status response.
  d["forceTbArm"] = (int)force_tb_arm_mode;  // Adds this named field to the JSON status response.
  d["forceTbMode"] = (int)force_tb_mode_override;  // Adds this named field to the JSON status response.
  d["forceTbOutput"] = (int)force_tb_output_mode;  // Adds this named field to the JSON status response.
  d["forceTbDutyPct"] = (double)force_tb_duty_pct;  // Adds this named field to the JSON status response.

  // Safety State And Latch Visibility Fields.
  d["levelFault"] = levelLowEffective;  // Adds this named field to the JSON status response.
  d["nozzleDeliveryFault"] = nozzlePressureFaultNow;  // Adds this named field to the JSON status response.
  d["nozzleDeliveryStateDetail"] = nozzlePressureStateDetail;  // Adds this named field to the JSON status response.
  d["sprayResponseFault"] = pressureReadyFaultNow;  // Adds this named field to the JSON status response.
  d["nozzleDeliveryBoostCutRetention"] = nozzlePressureBoostCutRetentionNow;  // Adds this named field to the JSON status response.
  d["sprayResponseBoostCutRetention"] = pressureReadyBoostCutRetentionNow;  // Adds this named field to the JSON status response.
  d["faultActive"] = (strcmp(reason, "None") != 0);  // Adds this named field to the JSON status response.
  d["forceBoostCut"] = force_boost_cut;  // Adds this named field to the JSON status response.
  d["forceTimingCut"] = force_timing_cut;  // Adds this named field to the JSON status response.
  d["forceNozzleDeliveryFault"] = force_nozzle_delivery_fault;  // Adds this named field to the JSON status response.
  d["forceSprayResponseFault"] = force_spray_response_fault;  // Adds this named field to the JSON status response.
  d["forceNozzleRestrictionWarning"] = force_nozzle_restriction_warning;  // Adds this named field to the JSON status response.
  d["forceMapSensorElectricalFault"] = force_map_sensor_electrical_fault;  // Adds the manual MAP electrical-fault trigger to the JSON status response.
  d["forceLineSensorElectricalFault"] = force_line_sensor_electrical_fault;  // Adds the manual line-pressure electrical-fault trigger to the JSON status response.
  d["lowLevelSafetyBypass"] = low_level_safety_bypass;  // Adds this named field to the JSON status response.
  d["sprayResponseBypass"] = spray_response_bypass;  // Adds this named field to the JSON status response.
  d["nozzleDeliveryBypass"] = nozzle_delivery_bypass;  // Adds this named field to the JSON status response.
  d["mapSensorMonitorBypass"] = map_sensor_monitor_bypass;  // Adds this named field to the JSON status response.
  d["lineSensorMonitorBypass"] = line_sensor_monitor_bypass;  // Adds this named field to the JSON status response.
  d["sensorFaultSafetyBypass"] = sensor_fault_safety_bypass;  // Adds this named field to the JSON status response.
  d["degradedLinearSprayMode"] = degraded_linear_spray_mode;  // Add the clear Degraded Linear Spray Mode state to the JSON status response.
  d["nozzleRestrictionMonitorBypass"] = nozzle_restriction_monitor_bypass;  // Adds this named field to the JSON status response.

  // Nozzle-pressure and modelled-delivery diagnostics.
  d["nozzleDeliveryPending"] = nozzlePressurePendingNow;  // Adds this named field to the JSON status response.
  d["nozzleDeliveryState"] = nozzlePressureStateName(nozzlePressureStateNow);  // Adds this named field to the JSON status response.
  d["deliveryShortfallMs"] = (uint32_t)deliveryShortfallForMsNow;  // Adds this named field to the JSON status response.
  d["nozzleDpMinSeen"] = (double)nozzleDpMinSeenPsiNow;  // Adds this named field to the JSON status response.
  d["nozzleDpMaxSeen"] = (double)nozzleDpMaxSeenPsiNow;  // Adds this named field to the JSON status response.
  d["nozzleMonitorArmed"] = nozzleMonitorArmedNow;  // Adds this named field to the JSON status response.
  d["nozzleMonitorSettleRemainingMs"] = (uint32_t)nozzleMonitorSettleRemainingMsNow;  // Adds this named field to the JSON status response.
  d["levelDebounceMs"] = level_debounce_ms;  // Adds this named field to the JSON status response.
  d["sprayReady"] = pressureReady;  // Adds this named field to the JSON status response.
  d["sprayResponseActive"] = pressureBuildActive;  // Adds this named field to the JSON status response.
  d["degradedLineSensorSprayActive"] = degradedLineSensorSprayActive;  // Adds this named field to the JSON status response.
  d["sprayControlState"] = sprayControlStateName(sprayControlStateNow);  // Adds this named field to the JSON status response.
  d["sprayRequestOnPending"] = sprayRequestOnPending;  // Adds this named field to the JSON status response.
  d["sprayReentryHoldActive"] = sprayReentryHoldActive;  // Adds this named field to the JSON status response.
  d["sprayEnableLineTargetPsi"] = spray_enable_line_target_psi;  // Adds this named field to the JSON status response.
  d["sprayRequested"] = sprayRequestedNow;  // Adds this named field to the JSON status response.
  d["mapAdcPinVoltsRaw"] = (double)rt.mapAdcPinVoltsRawNow;  // Report the core-calibrated MAP pin voltage before optional saved board correction.
  d["lineAdcPinVoltsRaw"] = (double)rt.lineAdcPinVoltsRawNow;  // Report the core-calibrated line pin voltage before optional saved board correction.
  d["mapAdcPinVoltsCorrected"] = (double)rt.mapAdcPinVoltsCorrectedNow;  // Report MAP pin volts after saved correction but before its resistor divider.
  d["lineAdcPinVoltsCorrected"] = (double)rt.lineAdcPinVoltsCorrectedNow;  // Report line pin volts after saved correction but before its resistor divider.
  d["mapSensorVolts"] = (double)mapSensorVoltsNow;  // Adds this named field to the JSON status response.
  d["lineSensorVolts"] = (double)lineSensorVoltsNow;  // Adds this named field to the JSON status response.
  d["mapSensorElectricalFault"] = mapSensorElectricalFault;  // Adds this named field to the JSON status response.
  d["lineSensorElectricalFault"] = lineSensorElectricalFault;  // Adds this named field to the JSON status response.
  d["mapSensorFaultForced"] = force_map_sensor_electrical_fault;  // Distinguish the MAP Test trigger from the physical sensor reading.
  d["lineSensorFaultForced"] = force_line_sensor_electrical_fault;  // Distinguish the line-pressure Test trigger from the physical sensor reading.
  d["mapSensorFaultEffective"] = mapSensorFaultEffective;  // Adds this named field to the JSON status response.
  d["lineSensorFaultEffective"] = lineSensorFaultEffective;  // Adds this named field to the JSON status response.
  d["mapSensorBoostCutRetention"] = mapSensorBoostCutRetention;  // Adds this named field to the JSON status response.
  d["lineSensorBoostCutRetention"] = lineSensorBoostCutRetention;  // Adds this named field to the JSON status response.
  d["mapFaultRedFlashActive"] = mapSensorFaultForSafety && !map_sensor_monitor_bypass && !sensor_fault_safety_bypass;  // Keep red MAP indication aligned with both individual and combined bypasses.
  d["nozzleRestrictionSuspected"] = nozzleRestrictionWarningNow;  // Adds this named field to the JSON status response.
  d["nozzleRestrictionAutomatic"] = nozzleRestrictionSuspected;  // Adds this named field to the JSON status response.
  d["nozzleRestrictionPending"] = nozzleRestrictionPending;  // Adds this named field to the JSON status response.
  d["nozzleRestrictionPendingMs"] = (uint32_t)nozzleRestrictionPendingMs;  // Adds this named field to the JSON status response.
  d["nozzleRestrictionAvailableRatio"] = (double)nozzleRestrictionAvailableRatio;  // Adds this named field to the JSON status response.
  d["nozzleRestrictionStartDpPsi"] = (double)nozzleRestrictionStartDpPsi;  // Adds this named field to the JSON status response.
  d["nozzleRestrictionDpDecayPsi"] = (double)nozzleRestrictionDpDecayPsi;  // Adds this named field to the JSON status response.
  d["levelRaw"] = levelRawLast;  // Adds this named field to the JSON status response.

  // Tunable Values Mirrored Back To The User Interface.
  d["deliveryFaultMs"] = delivery_fault_delay_ms;  // Adds this named field to the JSON status response.
  d["nozzleMonitorArmTargetPct"] = nozzle_monitor_arm_target_pct;  // Adds this named field to the JSON status response.
  d["nozzleMonitorSettleMs"] = nozzle_monitor_settle_ms;  // Adds this named field to the JSON status response.
  d["lvlDebounce"] = level_debounce_ms;  // Adds this named field to the JSON status response.
  d["tbPwmHz"] = tb_pwm_hz;  // Adds this named field to the JSON status response.
  d["tbDutyPct"] = tb_duty_pct;  // Adds this named field to the JSON status response.
  d["tbBumpTimeMs"] = tb_bump_time_ms;  // Adds this named field to the JSON status response.
  d["tbBrakeDebounceMs"] = tb_brake_debounce_ms;  // Adds this named field to the JSON status response.
  d["tbRampEnabled"] = tb_ramp_enabled;  // Adds this named field to the JSON status response.
  d["tbRampTimeMs"] = tb_ramp_time_ms;  // Adds this named field to the JSON status response.
  d["tbMode"] = (int)tb_mode;  // Adds this named field to the JSON status response.
  d["tbSafetyMaxOnMs"] = tb_safety_max_on_ms;  // Adds this named field to the JSON status response.
  const char* safetyState = timingCutOn ? "Timing Cut" : (boostCutOn ? "Boost Cut" : "OK");  // Compact safety state label for status tile.
  const char* safetyReason = (strcmp(reason, "None") == 0) ? "" : reason;  // Keep safety reason synchronized with the unified current-fault text.
  d["safetyState"] = safetyState;  // Adds this named field to the JSON status response.
  d["safetyReason"] = safetyReason;  // Adds this named field to the JSON status response.
  d["currentFaultStatus"] = reason;  // Adds this named field to the JSON status response.
  d["faultReason"] = reason;  // Adds this named field to the JSON status response.
  d["faultHistory"] = faultHistorySnapshot();  // Adds this named field to the JSON status response.

  // Model-derived mixture-flow outputs and network summary.
  d["targetFlowGph"] = (double)targetFlowGph;  // Adds this named field to the JSON status response.
  d["modeledFlowGph"] = (double)modeledFlowGph;  // Adds this named field to the JSON status response.
  d["modeledFlowCcMin"] = (double)modeledFlowCcMinNow;  // Adds this named field to the JSON status response.
  d["flowModelValid"] = flowModelValid;  // Adds this named field to the JSON status response.
  d["mixtureDensityGml"] = (double)mixtureDensityGPerCc;  // Adds this named field to the JSON status response.
  d["correctedNozzleFlowGph"] = (double)correctedNozzleFlowGph;  // Adds this named field to the JSON status response.
  d["netLine"] = netLine;  // Adds this named field to the JSON status response.
  // Wi-Fi diagnostics distinguish configured mode, association, address assignment, and controller-side LED command.
  const bool wifiStaLiveHasIp = (WiFi.status() == WL_CONNECTED) && (WiFi.localIP()[0] != 0);  // Handles the related saved-setting, network, or web-interface operation.
  const bool wifiApClientPresent = (WiFi.getMode() == WIFI_AP) && (WiFi.softAPgetStationNum() > 0);  // Handles the related saved-setting, network, or web-interface operation.
  const bool wifiLedCommandOn = wifiStaLiveHasIp || wifiApClientPresent;  // Declares wifiLedCommandOn for use by the controller.
  const bool wifiLedPinLevelNow = gpio_get_level((gpio_num_t)PIN_WIFI_LED) != 0;  // Read the physical Wi-Fi LED GPIO2 level for fault tracking.
  const bool wifiLedExpectedLevel = wifi_led_active_high ? wifiLedCommandOn : !wifiLedCommandOn;  // Calculate the electrical Wi-Fi LED level expected from the configured polarity.
  const bool wifiLedPinFailure = wifiLedPinLevelNow != wifiLedExpectedLevel;  // Flag a Wi-Fi LED command/readback failure.
  String pinFailureSummary;  // Collect every active controller-pin failure into the main fault summary.
  auto appendPinFailure = [&pinFailureSummary](const char* label){  // Define a small formatter that keeps the fault list comma-separated.
    if(pinFailureSummary.length()) pinFailureSummary += ", ";  // Separate this label from an earlier active pin failure.
    pinFailureSummary += label;  // Add the plain-English pin failure label to the summary.
  };  // Finish the local pin-failure formatter.
  if(pumpPinFailure) appendPinFailure("Pump GPIO26");  // Include a relay-pin failure in the active fault summary.
  if(solenoidPinFailure) appendPinFailure("Solenoid GPIO16");  // Include a Snow-solenoid pin failure in the active fault summary.
  if(redLedPinFailure) appendPinFailure("Red LED GPIO33");  // Include a red-LED pin failure in the active fault summary.
  if(blueLedPinFailure) appendPinFailure("Blue LED GPIO22");  // Include a blue-LED pin failure in the active fault summary.
  if(yellowLedPinFailure) appendPinFailure("Yellow LED GPIO17");  // Include a yellow-LED pin failure in the active fault summary.
  if(greenLedPinFailure) appendPinFailure("Green LED GPIO4");  // Include a green-LED pin failure in the active fault summary.
  if(boostCutPinFailure) appendPinFailure("Boost Cut GPIO23");  // Include a boost-cut pin failure in the active fault summary.
  if(timingCutPinFailure) appendPinFailure("Timing Cut GPIO32");  // Include a timing-cut pin failure in the active fault summary.
  if(tbAuxPinFailure) appendPinFailure("Trans-Brake Auxiliary GPIO5");  // Include a trans-brake auxiliary-output failure in the active fault summary.
  if(tbOutputPinFailure) appendPinFailure("Trans-Brake Output GPIO18");  // Include a trans-brake output failure in the active fault summary.
  if(wifiLedPinFailure) appendPinFailure("Wi-Fi LED GPIO2");  // Include a Wi-Fi LED pin failure in the active fault summary.
  d["wifiMode"] = wifi_mode;  // Adds this named field to the JSON status response.
  d["wifiStatus"] = (int)WiFi.status();  // Handles the related saved-setting, network, or web-interface operation.
  d["wifiStaAssociated"] = (bool)wifiStaAssociated;  // Adds this named field to the JSON status response.
  d["wifiStaHasIp"] = (bool)wifiStaHasIp;  // Adds this named field to the JSON status response.
  d["wifiStaAttemptCount"] = (uint32_t)wifiStaAttemptCount;  // Adds this named field to the JSON status response.
  d["wifiStaDisconnectCount"] = (uint32_t)wifiStaDisconnectCount;  // Adds this named field to the JSON status response.
  d["wifiStaLastDisconnectReasonCode"] = (uint8_t)wifiStaLastDisconnectReason;  // Adds this named field to the JSON status response.
  d["wifiStaLastDisconnectReason"] = wifiStaDisconnectReasonName(wifiStaLastDisconnectReason);  // Adds this named field to the JSON status response.
  d["wifiStaLastAttemptMs"] = (uint32_t)wifiStaLastAttemptMs;  // Adds this named field to the JSON status response.
  d["wifiStaLastEventMs"] = (uint32_t)wifiStaLastEventMs;  // Adds this named field to the JSON status response.
  d["wifiLedCommandOn"] = wifiLedCommandOn;  // Adds this named field to the JSON status response.
  d["wifiLedPinLevel"] = wifiLedPinLevelNow;  // Adds this named field to the JSON status response.
  d["wifiLedPinFailure"] = wifiLedPinFailure;  // Adds the GPIO2 failure flag to the JSON status response.
  d["pinFailureActive"] = pinFailureSummary.length() > 0;  // Adds the aggregate pin-failure state to the JSON status response.
  d["pinFailureSummary"] = pinFailureSummary;  // Adds every active pin failure to the JSON status response.
}  // Closes the current code block or declaration.
// This handler serves the status endpoint at /api/status.
// It returns live status data for the user interface.
static void handleStatus(){  // Defines handleStatus and starts its implementation block.
  logReq("/api/status");  // Calls logReq to perform this controller operation.
  JsonDocument d;  // Scratch JSON document for status response.
  buildStatusJson(d);  // Populate the status response with current runtime values.
  String out; serializeJson(d, out);  // Serialize JSON document to string.
  sendNoCacheHeaders();  // Calls sendNoCacheHeaders to perform this controller operation.
  server.send(200, "application/json", out);  // Return status payload to browser.
}  // Closes the current code block or declaration.
// This handler serves the configuration endpoint at /api/config.
// It returns the current configuration so the user interface can populate fields.
static void handleGetConfig(){  // Defines handleGetConfig and starts its implementation block.
  logReq("/api/config");  // Calls logReq to perform this controller operation.
  JsonDocument d;  // Scratch JSON document for configuration response.

  // Core Tunables.
  d["pumpOutputType"] = "binary_relay";  // Report that the pump output has no PWM setting in this revision.
  d["pumpRelayPin"] = PIN_PUMP_DRIVER;  // Report the fixed relay GPIO.
  d["pumpLearningEnabled"] = false;
  d["pumpFeedbackEnabled"] = false;
  d["nozzleRestrictionAutomaticAvailable"] = false;
  d["pumpRelayActiveHigh"] = pump_relay_active_high;  // Report the fixed relay polarity.
  d["nozzleRatedGphAt100Psi"] = nozzle_rated_gph_at_100psi;  // Adds this named field to the JSON status response.
  d["methanolPctVol"] = methanol_pct_vol;  // Adds this named field to the JSON status response.
  d["targetClampPct"] = target_clamp_pct;  // Adds this named field to the JSON status response.
  d["deliveryFaultMs"] = delivery_fault_delay_ms;  // Adds this named field to the JSON status response.
  d["nozzleMonitorArmTargetPct"] = nozzle_monitor_arm_target_pct;  // Adds this named field to the JSON status response.
  d["nozzleMonitorSettleMs"] = nozzle_monitor_settle_ms;  // Adds this named field to the JSON status response.
  d["timingCutAutoMs"] = timing_cut_auto_clear_ms;  // Adds this named field to the JSON status response.
  d["lvlDebounce"] = level_debounce_ms;  // Adds this named field to the JSON status response.
  d["pressureReadyTimeoutMs"] = pressure_ready_timeout_ms;  // Adds this named field to the JSON status response.
  d["sprayEnableLineTargetPsi"] = spray_enable_line_target_psi;  // Adds this named field to the JSON status response.
  d["fluid"] = "Water/Methanol";  // Adds this named field to the JSON status response.
  d["mixtureDensityGml"] = mixtureDensityForMethanolPct(methanol_pct_vol);  // Adds this named field to the JSON status response.
  d["nozzleReferenceDpPsi"] = NOZZLE_REFERENCE_DP_PSI;  // Adds this named field to the JSON status response.
  d["correctedNozzleFlowGph"] = correctedNozzleReferenceGph(nozzle_rated_gph_at_100psi, mixtureDensityForMethanolPct(methanol_pct_vol));  // Adds this named field to the JSON status response.
  d["tbPwmHz"] = tb_pwm_hz;  // Adds this named field to the JSON status response.
  d["tbDutyPct"] = tb_duty_pct;  // Adds this named field to the JSON status response.
  d["tbBumpTimeMs"] = tb_bump_time_ms;  // Adds this named field to the JSON status response.
  d["tbBrakeDebounceMs"] = tb_brake_debounce_ms;  // Adds this named field to the JSON status response.
  d["tbRampEnabled"] = tb_ramp_enabled;  // Adds this named field to the JSON status response.
  d["tbRampTimeMs"] = tb_ramp_time_ms;  // Adds this named field to the JSON status response.
  d["tbMode"] = (int)tb_mode;  // Adds this named field to the JSON status response.
  d["tbSafetyMaxOnMs"] = tb_safety_max_on_ms;  // Adds this named field to the JSON status response.

  // Sensor Calibration.
  d["mapLin"] = map_kpa_linear_hpt;  // Adds this named field to the JSON status response.
  d["mapOff"] = map_kpa_offset_hpt;  // Adds this named field to the JSON status response.
  d["lineLowVolts"] = line_low_volts;  // Adds this named field to the JSON status response.
  d["lineLowPsi"] = line_low_psi;  // Adds this named field to the JSON status response.
  d["lineHighVolts"] = line_high_volts;  // Adds this named field to the JSON status response.
  d["lineHighPsi"] = line_high_psi;  // Adds this named field to the JSON status response.

  // Network Settings.
  d["wifiMode"] = wifi_mode;  // Adds this named field to the JSON status response.
  d["apSsid"] = wifiSsid;  // Adds this named field to the JSON status response.
  d["apPass"] = wifiPass;  // Adds this named field to the JSON status response.
  d["mdnsHost"] = mdnsHost;  // Adds this named field to the JSON status response.
  d["staSsid"] = sta_ssid;  // Adds this named field to the JSON status response.
  d["staPass"] = sta_pass;  // Adds this named field to the JSON status response.

  // Test Section Force Values.
  d["forcePumpMode"] = (int)force_pump_mode;  // Adds this named field to the JSON status response.
  d["forceSolenoidMode"] = (int)force_solenoid_mode;  // Adds this named field to the JSON status response.
  d["forceLevel"] = (int)force_level_mode;  // Adds this named field to the JSON status response.
  d["forceMapKpa"] = force_map_kpa;  // Adds this named field to the JSON status response.
  d["forceLinePsi"] = force_line_psi;  // Adds this named field to the JSON status response.
  d["forceNozzleDpPsi"] = force_nozzle_dp_psi;  // Adds this named field to the JSON status response.
  d["forceBaroKpa"] = force_baro_kpa;  // Adds this named field to the JSON status response.
  d["mapDiv"] = map_div_ratio;  // Adds this named field to the JSON status response.
  d["lineDiv"] = line_div_ratio;  // Adds this named field to the JSON status response.
  // Legacy shared ADC trim is returned for compatibility and diagnostics; the current user interface does not expose these fields.
  d["adcGain"] = adc_input_gain;  // Adds this named field to the JSON status response.
  d["adcOffset"] = adc_input_offset_v;  // Adds this named field to the JSON status response.
  float adcCurveSnapshot[ADC_CURVE_PTS];  // Declares adcCurveSnapshot for use by the controller.
  copyAdcCurveOutSnapshot(adcCurveSnapshot);  // Keep the returned ADC curve coherent across both cores.
  JsonArray adcCurveX = d["adcCurveX"].to<JsonArray>();  // Declares adcCurveX for use by the controller.
  JsonArray adcCurveY = d["adcCurveY"].to<JsonArray>();  // Declares adcCurveY for use by the controller.
  for(uint8_t i = 0; i < ADC_CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    adcCurveX.add(adc_curve_in_v[i]);  // Calls add to perform this controller operation.
    adcCurveY.add(adcCurveSnapshot[i]);  // Calls add to perform this controller operation.
  }  // Closes the current code block or declaration.
  d["forceBoostCut"] = force_boost_cut;  // Adds this named field to the JSON status response.
  d["forceTimingCut"] = force_timing_cut;  // Adds this named field to the JSON status response.
  d["forceNozzleDeliveryFault"] = force_nozzle_delivery_fault;  // Adds this named field to the JSON status response.
  d["forceSprayResponseFault"] = force_spray_response_fault;  // Adds this named field to the JSON status response.
  d["forceNozzleRestrictionWarning"] = force_nozzle_restriction_warning;  // Adds this named field to the JSON status response.
  d["forceMapSensorElectricalFault"] = force_map_sensor_electrical_fault;  // Add the saved MAP electrical-fault trigger to the configuration response.
  d["forceLineSensorElectricalFault"] = force_line_sensor_electrical_fault;  // Add the saved line-pressure electrical-fault trigger to the configuration response.
  d["lowLevelSafetyBypass"] = low_level_safety_bypass;  // Adds this named field to the JSON status response.
  d["sprayResponseBypass"] = spray_response_bypass;  // Adds this named field to the JSON status response.
  d["nozzleDeliveryBypass"] = nozzle_delivery_bypass;  // Adds this named field to the JSON status response.
  d["mapSensorMonitorBypass"] = map_sensor_monitor_bypass;  // Adds this named field to the JSON status response.
  d["lineSensorMonitorBypass"] = line_sensor_monitor_bypass;  // Adds this named field to the JSON status response.
  d["sensorFaultSafetyBypass"] = sensor_fault_safety_bypass;  // Adds this named field to the JSON status response.
  d["degradedLinearSprayMode"] = degraded_linear_spray_mode;  // Add the clear Degraded Linear Spray Mode state to the configuration response.
  d["nozzleRestrictionMonitorBypass"] = nozzle_restriction_monitor_bypass;  // Adds this named field to the JSON status response.
  d["tbSessionArmed"] = tb_session_armed;  // Adds this named field to the JSON status response.
  d["forceTbBrake"] = (int)force_tb_brake_mode;  // Adds this named field to the JSON status response.
  d["forceTbBump"] = (int)force_tb_bump_mode;  // Adds this named field to the JSON status response.
  d["forceTbArm"] = (int)force_tb_arm_mode;  // Adds this named field to the JSON status response.
  d["forceTbMode"] = (int)force_tb_mode_override;  // Adds this named field to the JSON status response.
  d["forceTbOutput"] = (int)force_tb_output_mode;  // Adds this named field to the JSON status response.
  d["forceTbDutyPct"] = (double)force_tb_duty_pct;  // Adds this named field to the JSON status response.
  d["sdbg"] = serial_debug_enable;  // Adds this named field to the JSON status response.
  d["sper"] = serial_status_period_ms;  // Adds this named field to the JSON status response.
  // Spray curve points (manifold absolute pressure in kilopascal to spray duty percent).
  float curveKpaSnapshot[CURVE_PTS];  // Declares curveKpaSnapshot for use by the controller.
  float curveTargetPctSnapshot[CURVE_PTS];  // Declares curveTargetPctSnapshot for use by the controller.
  portENTER_CRITICAL(&sprayCurveMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  for(int i=0;i<CURVE_PTS;i++){  // Repeats the following work while this loop condition allows it.
    curveKpaSnapshot[i] = curve_kpa[i];  // Stores the calculated value for the next controller pass.
    curveTargetPctSnapshot[i] = curve_target_pct[i];  // Stores the calculated value for the next controller pass.
  }  // Closes the current code block or declaration.
  portEXIT_CRITICAL(&sprayCurveMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  JsonArray a = d["curve"].to<JsonArray>();  // Declares a for use by the controller.
  for(int i=0;i<CURVE_PTS;i++){  // Repeats the following work while this loop condition allows it.
    JsonObject p = a.add<JsonObject>();  // Declares p for use by the controller.
    p["kpa"] = curveKpaSnapshot[i];  // Stores the calculated value for the next controller pass.
    p["pct"] = curveTargetPctSnapshot[i];  // Stores the calculated value for the next controller pass.
  }  // Closes the current code block or declaration.
  String out; serializeJson(d, out);  // Serialize JSON document to string.
  sendNoCacheHeaders();  // Calls sendNoCacheHeaders to perform this controller operation.
  server.send(200, "application/json", out);  // Return configuration payload to browser.
}  // Closes the current code block or declaration.
// This handler accepts configuration updates at /api/config.
// It accepts a JSON settings object and applies it to runtime and preferences.
//
// The order below is important and intentionally visible for a beginner:
// 1. Decode the request and reject wrong field types.
// 2. Validate Wi-Fi, ADC-curve, and spray-curve structures before changing state.
// 3. Remember the old ordinary settings so persistence can detect real changes.
// 4. Apply network fields and one locked block of controller/Test fields.
// 5. Perform explicit Test Save or Test Reset only when requested.
// 6. Save ordinary changed settings, reply, then reboot only for network changes.
static void handlePostConfig(){  // Defines handlePostConfig and starts its implementation block.
  // A POST without a body cannot contain a settings object.
  logReq("/api/config:POST");  // Calls logReq to perform this controller operation.
  if(!server.hasArg("plain")){  // Checks this condition before allowing the following operation.
    server.send(400, "text/plain", "Missing body");  // Handles the related saved-setting, network, or web-interface operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  JsonDocument d;  // Scratch JSON document for decoded post body.
  DeserializationError e = deserializeJson(d, server.arg("plain"));  // Handles the related saved-setting, network, or web-interface operation.
  if(e){  // Checks this condition before allowing the following operation.
    server.send(400, "text/plain", String("JSON parse error: ")+e.c_str());  // Handles the related saved-setting, network, or web-interface operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  if(!d.is<JsonObject>()){  // Checks this condition before allowing the following operation.
    server.send(400, "text/plain", "JSON body must be an object");  // Handles the related saved-setting, network, or web-interface operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  if((bool)(d["resetPumpTrims"] | false)){  // Relay mode does not alter saved PWM learning.
    server.send(409, "text/plain", "Pump learning and trim reset are disabled in relay mode");  // Explain why this unavailable action is rejected.
    return;  // Reject before applying any settings or writing preferences.
  }
  JsonObjectConst body = d.as<JsonObjectConst>();  // Declares body for use by the controller.
  String validationError;  // Declares validationError for use by the controller.
  // First validate every optional scalar by category. Missing fields mean
  // "leave the current value alone" and are therefore valid.
  const char* numericFields[] = {  // Declares numericFields for use by the controller.
    "nozzleRatedGphAt100Psi", "methanolPctVol", "targetClampPct", "deliveryFaultMs", "nozzleMonitorArmTargetPct",  // Continues the expression from the preceding line.
    "nozzleMonitorSettleMs", "timingCutAutoMs", "lvlDebounce", "pressureReadyTimeoutMs", "sprayEnableLineTargetPsi",  // Continues the expression from the preceding line.
    "mapLin", "mapOff", "lineLowVolts", "lineLowPsi", "lineHighVolts", "lineHighPsi", "wifiMode", "forcePumpMode", "forceSolenoidMode",  // Continues the expression from the preceding line.
    "forceLevel", "forceMapKpa", "forceLinePsi", "forceNozzleDpPsi", "forceBaroKpa",  // Continues the expression from the preceding line.
    "mapDiv", "lineDiv", "adcGain", "adcOffset", "sper",  // Continues the expression from the preceding line.
    "tbPwmHz", "tbDutyPct", "tbBumpTimeMs", "tbBrakeDebounceMs", "tbRampTimeMs", "tbMode", "tbSafetyMaxOnMs",  // Continues the expression from the preceding line.
    "forceTbBrake", "forceTbBump", "forceTbArm", "forceTbMode", "forceTbOutput", "forceTbDutyPct"  // Continues the expression from the preceding line.
  };  // Closes the current code block or declaration.
  for(const char* key : numericFields){  // Repeats the following work while this loop condition allows it.
    if(!validateOptionalNumber(body, key, validationError)){  // Checks this condition before allowing the following operation.
      server.send(400, "text/plain", validationError);  // Handles the related saved-setting, network, or web-interface operation.
      return;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  const char* boolFields[] = {  // Declares boolFields for use by the controller.
    "adcCurveReset", "forceBoostCut", "forceTimingCut", "forceNozzleDeliveryFault", "forceSprayResponseFault", "forceNozzleRestrictionWarning", "forceMapSensorElectricalFault", "forceLineSensorElectricalFault",  // Continues the expression from the preceding line.
    "lowLevelSafetyBypass", "sprayResponseBypass", "nozzleDeliveryBypass", "mapSensorMonitorBypass", "lineSensorMonitorBypass", "sensorFaultSafetyBypass", "degradedLinearSprayMode", "pressureSensorFailMode", "nozzleRestrictionMonitorBypass", "resetPumpTrims", "persistTest", "resetTest", "sdbg",  // Validate the clear fields and accept only the old mode field as a compatibility alias.
    "tbRampEnabled", "tbSessionArmed"  // Continues the expression from the preceding line.
  };  // Closes the current code block or declaration.
  for(const char* key : boolFields){  // Repeats the following work while this loop condition allows it.
    if(!validateOptionalBool(body, key, validationError)){  // Checks this condition before allowing the following operation.
      server.send(400, "text/plain", validationError);  // Handles the related saved-setting, network, or web-interface operation.
      return;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  if(!validateOptionalStringField(body, "apSsid", 32, validationError) ||  // Checks this condition before allowing the following operation.
     !validateOptionalStringField(body, "apPass", 63, validationError) ||  // Continues the condition being evaluated by the surrounding controller logic.
     !validateOptionalStringField(body, "mdnsHost", 32, validationError) ||  // Continues the condition being evaluated by the surrounding controller logic.
     !validateOptionalStringField(body, "staSsid", 32, validationError) ||  // Continues the condition being evaluated by the surrounding controller logic.
     !validateOptionalStringField(body, "staPass", 63, validationError)){  // Starts the control block that follows this statement.
    server.send(400, "text/plain", validationError);  // Handles the related saved-setting, network, or web-interface operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  // Network settings have rules which depend on several fields together, such
  // as password length and STA-only requiring a nonblank network name.
  const bool touchesWifiSettings =  // Declares touchesWifiSettings for use by the controller.
    !body["wifiMode"].isNull() ||  // Continues the condition being evaluated by the surrounding controller logic.
    !body["apSsid"].isNull() ||  // Continues the condition being evaluated by the surrounding controller logic.
    !body["apPass"].isNull() ||  // Continues the condition being evaluated by the surrounding controller logic.
    !body["mdnsHost"].isNull() ||  // Continues the condition being evaluated by the surrounding controller logic.
    !body["staSsid"].isNull() ||  // Continues the condition being evaluated by the surrounding controller logic.
    !body["staPass"].isNull();  // Continues the expression from the preceding line.
  const uint8_t requestedWifiMode = body["wifiMode"].isNull() ? (uint8_t)((wifi_mode > 1U) ? 1U : wifi_mode) : (uint8_t)constrain((int)body["wifiMode"], 0, 1);  // Declares requestedWifiMode for use by the controller.
  const String requestedApPass = body["apPass"].isNull() ? wifiPass : String((const char*)body["apPass"]);  // Declares requestedApPass for use by the controller.
  String requestedStaSsid = body["staSsid"].isNull() ? sta_ssid : String((const char*)body["staSsid"]);  // Declares requestedStaSsid for use by the controller.
  requestedStaSsid.trim();  // Calls trim to perform this controller operation.
  if(touchesWifiSettings && requestedApPass.length() > 63){  // Checks this condition before allowing the following operation.
    server.send(400, "text/plain", "AP password must be 63 characters or fewer");  // Handles the related saved-setting, network, or web-interface operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  if(touchesWifiSettings && requestedApPass.length() > 0 && requestedApPass.length() < 8){  // Checks this condition before allowing the following operation.
    server.send(400, "text/plain", "AP password must be blank or at least 8 characters");  // Handles the related saved-setting, network, or web-interface operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  if(touchesWifiSettings && requestedWifiMode == 1 && requestedStaSsid.length() == 0){  // Checks this condition before allowing the following operation.
    server.send(400, "text/plain", "STA-only mode requires a station SSID");  // Handles the related saved-setting, network, or web-interface operation.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  // ADC curve edits are optional. Every supplied point must be numeric before
  // the runtime calibration buffer can be touched.
  JsonVariantConst adcCurveVariant = body["adcCurveY"];  // Declares adcCurveVariant for use by the controller.
  if(!adcCurveVariant.isNull()){  // Checks this condition before allowing the following operation.
    if(!adcCurveVariant.is<JsonArrayConst>()){  // Checks this condition before allowing the following operation.
      server.send(400, "text/plain", "adcCurveY must be an array");  // Handles the related saved-setting, network, or web-interface operation.
      return;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
    JsonArrayConst adcCurveArray = adcCurveVariant.as<JsonArrayConst>();  // Declares adcCurveArray for use by the controller.
    if(adcCurveArray.size() > ADC_CURVE_PTS){  // Checks this condition before allowing the following operation.
      server.send(400, "text/plain", "adcCurveY has too many entries");  // Handles the related saved-setting, network, or web-interface operation.
      return;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
    for(uint8_t i = 0; i < adcCurveArray.size(); ++i){  // Repeats the following work while this loop condition allows it.
      JsonVariantConst entry = adcCurveArray[i];  // Declares entry for use by the controller.
      if(!entry.isNull() && !jsonIsNumericScalar(entry)){  // Checks this condition before allowing the following operation.
        server.send(400, "text/plain", String("adcCurveY[") + i + "] must be numeric");  // Handles the related saved-setting, network, or web-interface operation.
        return;  // Returns this result to the function that called the current helper.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  // The spray curve is an optional array of objects containing kPa and percent.
  // Shape and scalar types are checked before values are clamped below.
  JsonVariantConst curveVariant = body["curve"];  // Declares curveVariant for use by the controller.
  if(!curveVariant.isNull()){  // Checks this condition before allowing the following operation.
    if(!curveVariant.is<JsonArrayConst>()){  // Checks this condition before allowing the following operation.
      server.send(400, "text/plain", "curve must be an array");  // Handles the related saved-setting, network, or web-interface operation.
      return;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
    JsonArrayConst curveArray = curveVariant.as<JsonArrayConst>();  // Declares curveArray for use by the controller.
    if(curveArray.size() > CURVE_PTS){  // Checks this condition before allowing the following operation.
      server.send(400, "text/plain", "curve has too many entries");  // Handles the related saved-setting, network, or web-interface operation.
      return;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
    for(uint8_t i = 0; i < curveArray.size(); ++i){  // Repeats the following work while this loop condition allows it.
      JsonVariantConst pointVariant = curveArray[i];  // Declares pointVariant for use by the controller.
      if(!pointVariant.is<JsonObjectConst>()){  // Checks this condition before allowing the following operation.
        server.send(400, "text/plain", String("curve[") + i + "] must be an object");  // Handles the related saved-setting, network, or web-interface operation.
        return;  // Returns this result to the function that called the current helper.
      }  // Closes the current code block or declaration.
      JsonObjectConst point = pointVariant.as<JsonObjectConst>();  // Declares point for use by the controller.
      JsonVariantConst kpaVariant = point["kpa"];  // Declares kpaVariant for use by the controller.
      JsonVariantConst pctVariant = point["pct"];  // Declares pctVariant for use by the controller.
      if(!kpaVariant.isNull() && !jsonIsNumericScalar(kpaVariant)){  // Checks this condition before allowing the following operation.
        server.send(400, "text/plain", String("curve[") + i + "].kpa must be numeric");  // Handles the related saved-setting, network, or web-interface operation.
        return;  // Returns this result to the function that called the current helper.
      }  // Closes the current code block or declaration.
      if(!pctVariant.isNull() && !jsonIsNumericScalar(pctVariant)){  // Checks this condition before allowing the following operation.
        server.send(400, "text/plain", String("curve[") + i + "].pct must be numeric");  // Handles the related saved-setting, network, or web-interface operation.
        return;  // Returns this result to the function that called the current helper.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  bool curvePosted = false;  // Tracks whether a validated spray curve payload should replace the runtime curve.
  float validatedCurveKpa[CURVE_PTS];  // Declares validatedCurveKpa for use by the controller.
  float validatedCurveTargetPct[CURVE_PTS];  // Declares validatedCurveTargetPct for use by the controller.
  if(!curveVariant.isNull()){  // Checks this condition before allowing the following operation.
    // Build the proposed curve locally. A bad curve returns an error and leaves
    // the running interpolation table completely unchanged.
    curvePosted = true;  // Updates curvePosted for the next controller pass.
    for(int i = 0; i < CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
      validatedCurveKpa[i] = curve_kpa[i];  // Stores the calculated value for the next controller pass.
      validatedCurveTargetPct[i] = curve_target_pct[i];  // Stores the calculated value for the next controller pass.
    }  // Closes the current code block or declaration.
    JsonArrayConst curveArray = curveVariant.as<JsonArrayConst>();  // Declares curveArray for use by the controller.
    for(int i = 0; i < CURVE_PTS && i < (int)curveArray.size(); ++i){  // Repeats the following work while this loop condition allows it.
      JsonObjectConst point = curveArray[i].as<JsonObjectConst>();  // Declares point for use by the controller.
      const float k = point["kpa"].isNull() ? validatedCurveKpa[i] : (float)point["kpa"];  // Declares k for use by the controller.
      const float c = point["pct"].isNull() ? validatedCurveTargetPct[i] : (float)point["pct"];  // Declares c for use by the controller.
      validatedCurveKpa[i] = constrain(k, 0.0f, 600.0f);  // Stores the calculated value for the next controller pass.
      validatedCurveTargetPct[i] = constrain(c, 0.0f, 100.0f);  // Stores the calculated value for the next controller pass.
    }  // Closes the current code block or declaration.
    if(!validateSprayCurveMonotonicity(validatedCurveKpa, validatedCurveTargetPct)){  // Checks this condition before allowing the following operation.
      server.send(400, "text/plain", "Spray curve must be strictly increasing in kPa");  // Handles the related saved-setting, network, or web-interface operation.
      return;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  // Capture old ordinary settings for change detection. Test forces are omitted
  // because only the Test Section Save button persists that separate group.
  float prevCurveKpa[CURVE_PTS];  // Declares prevCurveKpa for use by the controller.
  float prevCurveTargetPct[CURVE_PTS];  // Declares prevCurveTargetPct for use by the controller.
  for(int i = 0; i < CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    prevCurveKpa[i] = curve_kpa[i];  // Stores the calculated value for the next controller pass.
    prevCurveTargetPct[i] = curve_target_pct[i];  // Stores the calculated value for the next controller pass.
  }  // Closes the current code block or declaration.
  float prevAdcCurve[ADC_CURVE_PTS];  // Declares prevAdcCurve for use by the controller.
  copyAdcCurveOutSnapshot(prevAdcCurve);  // Calls copyAdcCurveOutSnapshot to perform this controller operation.
  const float prevNozzleRatedGph = nozzle_rated_gph_at_100psi;  // Declares prevNozzleRatedGph for use by the controller.
  const float prevMethanolPctVol = methanol_pct_vol;  // Declares prevMethanolPctVol for use by the controller.
  const float prevTargetClampPct = target_clamp_pct;  // Declares prevTargetClampPct for use by the controller.
  const uint32_t prevDeliveryFaultDelayMs = delivery_fault_delay_ms;  // Declares prevDeliveryFaultDelayMs for use by the controller.
  const float prevNozzleMonitorArmTargetPct = nozzle_monitor_arm_target_pct;  // Declares prevNozzleMonitorArmTargetPct for use by the controller.
  const uint32_t prevNozzleMonitorSettleMs = nozzle_monitor_settle_ms;  // Declares prevNozzleMonitorSettleMs for use by the controller.
  const uint32_t prevTimingCutAutoClearMs = timing_cut_auto_clear_ms;  // Declares prevTimingCutAutoClearMs for use by the controller.
  const uint32_t prevLevelDebounceMs = level_debounce_ms;  // Declares prevLevelDebounceMs for use by the controller.
  const uint32_t prevPressureReadyTimeoutMs = pressure_ready_timeout_ms;  // Declares prevPressureReadyTimeoutMs for use by the controller.
  const float prevSprayEnableLineTargetPsi = spray_enable_line_target_psi;  // Declares prevSprayEnableLineTargetPsi for use by the controller.
  const float prevTbPwmHz = tb_pwm_hz;  // Declares prevTbPwmHz for use by the controller.
  const float prevTbDutyPct = tb_duty_pct;  // Declares prevTbDutyPct for use by the controller.
  const uint32_t prevTbBumpTimeMs = tb_bump_time_ms;  // Declares prevTbBumpTimeMs for use by the controller.
  const uint32_t prevTbBrakeDebounceMs = tb_brake_debounce_ms;  // Declares prevTbBrakeDebounceMs for use by the controller.
  const bool prevTbRampEnabled = tb_ramp_enabled;  // Declares prevTbRampEnabled for use by the controller.
  const uint32_t prevTbRampTimeMs = tb_ramp_time_ms;  // Declares prevTbRampTimeMs for use by the controller.
  const uint8_t prevTbMode = tb_mode;  // Declares prevTbMode for use by the controller.
  const uint32_t prevTbSafetyMaxOnMs = tb_safety_max_on_ms;  // Declares prevTbSafetyMaxOnMs for use by the controller.
  const float prevMapKpaLinearHpt = map_kpa_linear_hpt;  // Declares prevMapKpaLinearHpt for use by the controller.
  const float prevMapKpaOffsetHpt = map_kpa_offset_hpt;  // Declares prevMapKpaOffsetHpt for use by the controller.
  const float prevLineLowVolts = line_low_volts;  // Declares prevLineLowVolts for use by the controller.
  const float prevLineLowPsi = line_low_psi;  // Declares prevLineLowPsi for use by the controller.
  const float prevLineHighVolts = line_high_volts;  // Declares prevLineHighVolts for use by the controller.
  const float prevLineHighPsi = line_high_psi;  // Declares prevLineHighPsi for use by the controller.
  const uint8_t prevWifiMode = wifi_mode;  // Declares prevWifiMode for use by the controller.
  const float prevMapDivRatio = map_div_ratio;  // Declares prevMapDivRatio for use by the controller.
  const float prevLineDivRatio = line_div_ratio;  // Declares prevLineDivRatio for use by the controller.
  const float prevAdcInputGain = adc_input_gain;  // Declares prevAdcInputGain for use by the controller.
  const float prevAdcInputOffsetV = adc_input_offset_v;  // Declares prevAdcInputOffsetV for use by the controller.
  const bool prevSerialDebugEnable = serial_debug_enable;  // Declares prevSerialDebugEnable for use by the controller.
  const uint32_t prevSerialStatusPeriodMs = serial_status_period_ms;  // Declares prevSerialStatusPeriodMs for use by the controller.
  const String prevApSsid = wifiSsid;  // Declares prevApSsid for use by the controller.
  const String prevApPass = wifiPass;  // Declares prevApPass for use by the controller.
  const String prevMdnsHost = mdnsHost;  // Declares prevMdnsHost for use by the controller.
  const String prevStaSsid = sta_ssid;  // Declares prevStaSsid for use by the controller.
  const String prevStaPass = sta_pass;  // Declares prevStaPass for use by the controller.

  // Wi-Fi settings are applied here, and they trigger a reboot when changed.
  bool wifiChanged = false;  // Tracks whether network settings changed and reboot is required.
  if(!d["wifiMode"].isNull()){  // Checks this condition before allowing the following operation.
    const uint8_t newWifiMode = (uint8_t)constrain((int)d["wifiMode"], 0, 1);  // Declares newWifiMode for use by the controller.
    if(newWifiMode != wifi_mode){  // Checks this condition before allowing the following operation.
      wifi_mode = newWifiMode;  // Updates wifi_mode for the next controller pass.
      wifiChanged = true;  // Updates wifiChanged for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  if(!d["apSsid"].isNull()){  // Checks this condition before allowing the following operation.
    String newApSsid = String((const char*)d["apSsid"]);  // Declares newApSsid for use by the controller.
    if(newApSsid.length() == 0) newApSsid = "watermeth";  // Checks this condition before allowing the following operation.
    if(newApSsid != wifiSsid){  // Checks this condition before allowing the following operation.
      wifiSsid = newApSsid;  // Updates wifiSsid for the next controller pass.
      wifiChanged = true;  // Updates wifiChanged for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  if(!d["apPass"].isNull()){  // Checks this condition before allowing the following operation.
    String newApPass = String((const char*)d["apPass"]);  // Declares newApPass for use by the controller.
    if(newApPass != wifiPass){  // Checks this condition before allowing the following operation.
      wifiPass = newApPass;  // Updates wifiPass for the next controller pass.
      wifiUsePassword = wifiPass.length() >= 8;  // Updates wifiUsePassword for the next controller pass.
      wifiChanged = true;  // Updates wifiChanged for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  if(!d["mdnsHost"].isNull()){  // Checks this condition before allowing the following operation.
    String newMdnsHost = String((const char*)d["mdnsHost"]);  // Declares newMdnsHost for use by the controller.
    if(newMdnsHost.length() == 0) newMdnsHost = "watermeth";  // Checks this condition before allowing the following operation.
    if(newMdnsHost != mdnsHost){  // Checks this condition before allowing the following operation.
      mdnsHost = newMdnsHost;  // Updates mdnsHost for the next controller pass.
      wifiChanged = true;  // Updates wifiChanged for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  if(!d["staSsid"].isNull()){  // Checks this condition before allowing the following operation.
    String newStaSsid = String((const char*)d["staSsid"]);  // Declares newStaSsid for use by the controller.
    if(newStaSsid != sta_ssid){  // Checks this condition before allowing the following operation.
      sta_ssid = newStaSsid;  // Updates sta_ssid for the next controller pass.
      wifiChanged = true;  // Updates wifiChanged for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  if(!d["staPass"].isNull()){  // Checks this condition before allowing the following operation.
    String newStaPass = String((const char*)d["staPass"]);  // Declares newStaPass for use by the controller.
    if(newStaPass != sta_pass){  // Checks this condition before allowing the following operation.
      sta_pass = newStaPass;  // Updates sta_pass for the next controller pass.
      wifiChanged = true;  // Updates wifiChanged for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  // Control-path settings are applied under one shared config lock so the control loop sees
  // one coherent settings snapshot per pass instead of a half-old, half-new mix.
  portENTER_CRITICAL(&runtimeConfigMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  if(!d["nozzleRatedGphAt100Psi"].isNull()) nozzle_rated_gph_at_100psi = constrain((float)d["nozzleRatedGphAt100Psi"], 0.1f, 100.0f);  // Checks this condition before allowing the following operation.
  if(!d["methanolPctVol"].isNull()) methanol_pct_vol = constrain((float)d["methanolPctVol"], 0.0f, 100.0f);  // Checks this condition before allowing the following operation.
  if(!d["targetClampPct"].isNull())  target_clamp_pct   = constrain((float)d["targetClampPct"], 0.0f, 100.0f);  // Checks this condition before allowing the following operation.
  if(!d["deliveryFaultMs"].isNull()) delivery_fault_delay_ms = (uint32_t)max(0, (int)d["deliveryFaultMs"]);  // Checks this condition before allowing the following operation.
  if(!d["nozzleMonitorArmTargetPct"].isNull()) nozzle_monitor_arm_target_pct = max(0.0f, (float)d["nozzleMonitorArmTargetPct"]);  // Checks this condition before allowing the following operation.
  if(!d["nozzleMonitorSettleMs"].isNull()) nozzle_monitor_settle_ms = (uint32_t)max(0, (int)d["nozzleMonitorSettleMs"]);  // Checks this condition before allowing the following operation.
  if(!d["timingCutAutoMs"].isNull()) timing_cut_auto_clear_ms = (uint32_t)max(0, (int)d["timingCutAutoMs"]);  // Checks this condition before allowing the following operation.
  if(!d["lvlDebounce"].isNull()) level_debounce_ms = (uint32_t)max(0, (int)d["lvlDebounce"]);  // Checks this condition before allowing the following operation.
  if(!d["pressureReadyTimeoutMs"].isNull()) pressure_ready_timeout_ms = (uint32_t)max(0, (int)d["pressureReadyTimeoutMs"]);  // Checks this condition before allowing the following operation.
  if(!d["sprayEnableLineTargetPsi"].isNull()) spray_enable_line_target_psi = constrain((float)d["sprayEnableLineTargetPsi"], 0.0f, 1000.0f);  // Checks this condition before allowing the following operation.
  if(!d["tbPwmHz"].isNull()) tb_pwm_hz = max(1.0f, (float)d["tbPwmHz"]);  // Checks this condition before allowing the following operation.
  if(!d["tbDutyPct"].isNull()) tb_duty_pct = constrain((float)d["tbDutyPct"], 0.0f, 100.0f);  // Checks this condition before allowing the following operation.
  if(!d["tbBumpTimeMs"].isNull()) tb_bump_time_ms = (uint32_t)max(0, (int)d["tbBumpTimeMs"]);  // Checks this condition before allowing the following operation.
  if(!d["tbBrakeDebounceMs"].isNull()) tb_brake_debounce_ms = (uint32_t)max(0, (int)d["tbBrakeDebounceMs"]);  // Checks this condition before allowing the following operation.
  if(!d["tbRampEnabled"].isNull()) tb_ramp_enabled = (bool)d["tbRampEnabled"];  // Checks this condition before allowing the following operation.
  if(!d["tbRampTimeMs"].isNull()) tb_ramp_time_ms = (uint32_t)max(0, (int)d["tbRampTimeMs"]);  // Checks this condition before allowing the following operation.
  if(!d["tbMode"].isNull()) tb_mode = (uint8_t)constrain((int)d["tbMode"], 0, 1);  // Checks this condition before allowing the following operation.
  if(!d["tbSafetyMaxOnMs"].isNull()) tb_safety_max_on_ms = (uint32_t)max(0, (int)d["tbSafetyMaxOnMs"]);  // Checks this condition before allowing the following operation.
  if(!d["mapLin"].isNull()) { map_kpa_linear_hpt  = (float)d["mapLin"]; }  // Checks this condition before allowing the following operation.
  if(!d["mapOff"].isNull()) { map_kpa_offset_hpt = (float)d["mapOff"]; }  // Checks this condition before allowing the following operation.
  if(!d["lineLowVolts"].isNull()) line_low_volts = (float)d["lineLowVolts"];  // Checks this condition before allowing the following operation.
  if(!d["lineLowPsi"].isNull()) line_low_psi = (float)d["lineLowPsi"];  // Checks this condition before allowing the following operation.
  if(!d["lineHighVolts"].isNull()) line_high_volts = (float)d["lineHighVolts"];  // Checks this condition before allowing the following operation.
  if(!d["lineHighPsi"].isNull()) line_high_psi = (float)d["lineHighPsi"];  // Checks this condition before allowing the following operation.
  // Test modes (bench overrides) are applied here.
  if(!d["forcePumpMode"].isNull()) force_pump_mode = (uint8_t)constrain((int)d["forcePumpMode"], 0, 2);  // Checks this condition before allowing the following operation.
  if(!d["forceSolenoidMode"].isNull()) force_solenoid_mode = (uint8_t)constrain((int)d["forceSolenoidMode"], 0, 2);  // Checks this condition before allowing the following operation.
  if(!d["forceLevel"].isNull()) force_level_mode = (uint8_t)constrain((int)d["forceLevel"], 0, 2);  // Checks this condition before allowing the following operation.
  if(!d["forceMapKpa"].isNull()) force_map_kpa = (float)d["forceMapKpa"];  // Checks this condition before allowing the following operation.
  if(!d["forceLinePsi"].isNull()) force_line_psi = (float)d["forceLinePsi"];  // Checks this condition before allowing the following operation.
  if(!d["forceNozzleDpPsi"].isNull()) force_nozzle_dp_psi = (float)d["forceNozzleDpPsi"];  // Checks this condition before allowing the following operation.
  if(!d["forceBaroKpa"].isNull()) force_baro_kpa = (float)d["forceBaroKpa"];  // Checks this condition before allowing the following operation.
  if(!d["tbSessionArmed"].isNull()) tb_session_armed = (bool)d["tbSessionArmed"];  // Checks this condition before allowing the following operation.
  if(!d["forceTbBrake"].isNull()) force_tb_brake_mode = (uint8_t)constrain((int)d["forceTbBrake"], 0, 2);  // Checks this condition before allowing the following operation.
  if(!d["forceTbBump"].isNull()) force_tb_bump_mode = (uint8_t)constrain((int)d["forceTbBump"], 0, 2);  // Checks this condition before allowing the following operation.
  if(!d["forceTbArm"].isNull()) force_tb_arm_mode = (uint8_t)constrain((int)d["forceTbArm"], 0, 2);  // Checks this condition before allowing the following operation.
  if(!d["forceTbMode"].isNull()) force_tb_mode_override = (uint8_t)constrain((int)d["forceTbMode"], 0, 2);  // Checks this condition before allowing the following operation.
  if(!d["forceTbOutput"].isNull()) force_tb_output_mode = (uint8_t)constrain((int)d["forceTbOutput"], 0, 2);  // Checks this condition before allowing the following operation.
  if(!d["forceTbDutyPct"].isNull()) force_tb_duty_pct = constrain((float)d["forceTbDutyPct"], -1.0f, 100.0f);  // Checks this condition before allowing the following operation.
  // Installer and debug settings are applied here.
  if(!d["mapDiv"].isNull())  map_div_ratio  = max(0.01f, (float)d["mapDiv"]);  // Checks this condition before allowing the following operation.
  if(!d["lineDiv"].isNull()) line_div_ratio = max(0.01f, (float)d["lineDiv"]);  // Checks this condition before allowing the following operation.
  // Legacy shared ADC trim keys remain accepted for compatibility with older saved clients.
  if(!d["adcGain"].isNull()) adc_input_gain = (float)d["adcGain"];  // Checks this condition before allowing the following operation.
  if(!d["adcOffset"].isNull()) adc_input_offset_v = (float)d["adcOffset"];  // Checks this condition before allowing the following operation.
  if((bool)(d["adcCurveReset"] | false) || !adcCurveVariant.isNull()){  // Checks this condition before allowing the following operation.
    float adcCurveTemp[ADC_CURVE_PTS];  // Declares adcCurveTemp for use by the controller.
    if((bool)(d["adcCurveReset"] | false)){  // Checks this condition before allowing the following operation.
      for(uint8_t i = 0; i < ADC_CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
        adcCurveTemp[i] = adc_curve_in_v[i];  // Stores the calculated value for the next controller pass.
      }  // Closes the current code block or declaration.
    }else{  // Starts the control block that follows this statement.
      copyAdcCurveOutSnapshot(adcCurveTemp);  // Calls copyAdcCurveOutSnapshot to perform this controller operation.
    }  // Closes the current code block or declaration.
    JsonArrayConst adcCurveArray = adcCurveVariant.as<JsonArrayConst>();  // Declares adcCurveArray for use by the controller.
    if(!adcCurveArray.isNull()){  // Checks this condition before allowing the following operation.
      const uint8_t count = (uint8_t)adcCurveArray.size();  // Declares count for use by the controller.
      for(uint8_t i = 0; i < count; ++i){  // Repeats the following work while this loop condition allows it.
        if(!adcCurveArray[i].isNull()){  // Checks this condition before allowing the following operation.
          adcCurveTemp[i] = (float)adcCurveArray[i];  // Stores the calculated value for the next controller pass.
        }  // Closes the current code block or declaration.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.
    sanitizeAdcCurveBuffer(adcCurveTemp);  // Calls sanitizeAdcCurveBuffer to perform this controller operation.
    commitAdcCurveOutSnapshot(adcCurveTemp);  // Calls commitAdcCurveOutSnapshot to perform this controller operation.
  }  // Closes the current code block or declaration.
  // Apply calibration sanity checks after updates.
  sanitizeSafetyTunables();  // Calls sanitizeSafetyTunables to perform this controller operation.
  sanitizeTransbrakeTunables();  // Calls sanitizeTransbrakeTunables to perform this controller operation.
  sanitizeMapCalibration();  // Calls sanitizeMapCalibration to perform this controller operation.
  sanitizeLineCalibration();  // Calls sanitizeLineCalibration to perform this controller operation.
  sanitizeAdcInputCalibration();  // Calls sanitizeAdcInputCalibration to perform this controller operation.
  sanitizeAdcCurveCalibration();  // Calls sanitizeAdcCurveCalibration to perform this controller operation.
  if(!d["forceBoostCut"].isNull()) force_boost_cut = (bool)d["forceBoostCut"];  // Checks this condition before allowing the following operation.
  if(!d["forceTimingCut"].isNull()) force_timing_cut = (bool)d["forceTimingCut"];  // Checks this condition before allowing the following operation.
  if(!d["forceNozzleDeliveryFault"].isNull()) force_nozzle_delivery_fault = (bool)d["forceNozzleDeliveryFault"];  // Checks this condition before allowing the following operation.
  if(!d["forceSprayResponseFault"].isNull()) force_spray_response_fault = (bool)d["forceSprayResponseFault"];  // Checks this condition before allowing the following operation.
  if(!d["forceNozzleRestrictionWarning"].isNull()) force_nozzle_restriction_warning = (bool)d["forceNozzleRestrictionWarning"];  // Checks this condition before allowing the following operation.
  if(!d["forceMapSensorElectricalFault"].isNull()) force_map_sensor_electrical_fault = (bool)d["forceMapSensorElectricalFault"];  // Apply the manual MAP electrical-fault trigger.
  if(!d["forceLineSensorElectricalFault"].isNull()) force_line_sensor_electrical_fault = (bool)d["forceLineSensorElectricalFault"];  // Apply the manual line-pressure electrical-fault trigger.
  if(!d["lowLevelSafetyBypass"].isNull()) low_level_safety_bypass = (bool)d["lowLevelSafetyBypass"];  // Checks this condition before allowing the following operation.
  if(!d["sprayResponseBypass"].isNull()) spray_response_bypass = (bool)d["sprayResponseBypass"];  // Checks this condition before allowing the following operation.
  if(!d["nozzleDeliveryBypass"].isNull()) nozzle_delivery_bypass = (bool)d["nozzleDeliveryBypass"];  // Checks this condition before allowing the following operation.
  if(!d["mapSensorMonitorBypass"].isNull()) map_sensor_monitor_bypass = (bool)d["mapSensorMonitorBypass"];  // Checks this condition before allowing the following operation.
  if(!d["lineSensorMonitorBypass"].isNull()) line_sensor_monitor_bypass = (bool)d["lineSensorMonitorBypass"];  // Checks this condition before allowing the following operation.
  if(!d["sensorFaultSafetyBypass"].isNull()) sensor_fault_safety_bypass = (bool)d["sensorFaultSafetyBypass"];  // Checks this condition before allowing the following operation.
  if(!d["degradedLinearSprayMode"].isNull()) degraded_linear_spray_mode = (bool)d["degradedLinearSprayMode"];  // Apply the clear Degraded Linear Spray Mode field.
  else if(!d["pressureSensorFailMode"].isNull()) degraded_linear_spray_mode = (bool)d["pressureSensorFailMode"];  // Accept the old field only as a compatibility alias.
  if(!d["nozzleRestrictionMonitorBypass"].isNull()) nozzle_restriction_monitor_bypass = (bool)d["nozzleRestrictionMonitorBypass"];  // Checks this condition before allowing the following operation.
  // Serial controls are kept writable from the user interface so bench sessions can adjust verbosity and cadence.
  if(!d["sdbg"].isNull())   serial_debug_enable   = (bool)d["sdbg"];  // Checks this condition before allowing the following operation.
  if(!d["sper"].isNull())   serial_status_period_ms = (uint32_t)max(0, (int)d["sper"]);  // Checks this condition before allowing the following operation.
  // Spray curve points are validated in a temporary buffer before they can reach runtime interpolation.
  if(curvePosted){  // Checks this condition before allowing the following operation.
    portENTER_CRITICAL(&sprayCurveMux);  // Calls portENTER_CRITICAL to perform this controller operation.
    for(int i = 0; i < CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
      curve_kpa[i] = validatedCurveKpa[i];  // Stores the calculated value for the next controller pass.
      curve_target_pct[i] = validatedCurveTargetPct[i];  // Stores the calculated value for the next controller pass.
    }  // Closes the current code block or declaration.
    portEXIT_CRITICAL(&sprayCurveMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  }  // Closes the current code block or declaration.
  portEXIT_CRITICAL(&runtimeConfigMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  // Test Reset clears runtime and saved Test state. Test Save stores the complete
  // current Test snapshot. Ordinary live Test edits do neither automatically.
  const bool resetTestRequested = (bool)(d["resetTest"] | false);  // Declares resetTestRequested for use by the controller.
  if(resetTestRequested){  // Checks this condition before allowing the following operation.
    resetTestState();  // Calls resetTestState to perform this controller operation.
  }else if((bool)(d["persistTest"] | false)){  // Defines if and starts its implementation block.
    saveTestPrefs();  // Calls saveTestPrefs to perform this controller operation.
  }  // Closes the current code block or declaration.
  bool persistChanged =  // Declares persistChanged for use by the controller.
    prevNozzleRatedGph != nozzle_rated_gph_at_100psi ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevMethanolPctVol != methanol_pct_vol ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTargetClampPct != target_clamp_pct ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevDeliveryFaultDelayMs != delivery_fault_delay_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevNozzleMonitorArmTargetPct != nozzle_monitor_arm_target_pct ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevNozzleMonitorSettleMs != nozzle_monitor_settle_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTimingCutAutoClearMs != timing_cut_auto_clear_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevLevelDebounceMs != level_debounce_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevPressureReadyTimeoutMs != pressure_ready_timeout_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevSprayEnableLineTargetPsi != spray_enable_line_target_psi ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTbPwmHz != tb_pwm_hz ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTbDutyPct != tb_duty_pct ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTbBumpTimeMs != tb_bump_time_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTbBrakeDebounceMs != tb_brake_debounce_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTbRampEnabled != tb_ramp_enabled ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTbRampTimeMs != tb_ramp_time_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTbMode != tb_mode ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevTbSafetyMaxOnMs != tb_safety_max_on_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevMapKpaLinearHpt != map_kpa_linear_hpt ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevMapKpaOffsetHpt != map_kpa_offset_hpt ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevLineLowVolts != line_low_volts ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevLineLowPsi != line_low_psi ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevLineHighVolts != line_high_volts ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevLineHighPsi != line_high_psi ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevWifiMode != wifi_mode ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevMapDivRatio != map_div_ratio ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevLineDivRatio != line_div_ratio ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevAdcInputGain != adc_input_gain ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevAdcInputOffsetV != adc_input_offset_v ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevSerialDebugEnable != serial_debug_enable ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevSerialStatusPeriodMs != serial_status_period_ms ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevApSsid != wifiSsid ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevApPass != wifiPass ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevMdnsHost != mdnsHost ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevStaSsid != sta_ssid ||  // Continues the condition being evaluated by the surrounding controller logic.
    prevStaPass != sta_pass;  // Continues the condition being evaluated by the surrounding controller logic.
  if(!persistChanged){  // Checks this condition before allowing the following operation.
    // Curve points live in arrays, so compare them only when the scalar settings
    // did not already establish that an ordinary save is required.
    for(int i = 0; i < CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
      if(prevCurveKpa[i] != curve_kpa[i] || prevCurveTargetPct[i] != curve_target_pct[i]){  // Checks this condition before allowing the following operation.
        persistChanged = true;  // Updates persistChanged for the next controller pass.
        break;  // Leaves the current switch case or loop immediately.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  if(!persistChanged){  // Checks this condition before allowing the following operation.
    // Apply the same change detection to the shared ADC correction curve.
    float adcCurveSnapshot[ADC_CURVE_PTS];  // Declares adcCurveSnapshot for use by the controller.
    copyAdcCurveOutSnapshot(adcCurveSnapshot);  // Calls copyAdcCurveOutSnapshot to perform this controller operation.
    for(uint8_t i = 0; i < ADC_CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
      if(prevAdcCurve[i] != adcCurveSnapshot[i]){  // Checks this condition before allowing the following operation.
        persistChanged = true;  // Updates persistChanged for the next controller pass.
        break;  // Leaves the current switch case or loop immediately.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  // Persist ordinary controller settings separately from explicitly saved Test state.
  if(persistChanged){  // Checks this condition before allowing the following operation.
    savePrefs();  // Calls savePrefs to perform this controller operation.
  }  // Closes the current code block or declaration.

  JsonDocument out;  // Response payload sent after configuration apply and save.
  out["ok"] = true;  // Simple acknowledge flag consumed by user interface save flow.
  String sOut; serializeJson(out, sOut);  // Serialize JSON document to string.
  sendNoCacheHeaders();  // Calls sendNoCacheHeaders to perform this controller operation.
  server.send(200, "application/json", sOut);  // Return success response before optional reboot.
  // If Wi-Fi settings changed, reboot to apply them cleanly.
  if(wifiChanged){  // Checks this condition before allowing the following operation.
    persistFaultHistoryIfDirty();  // Flush any newly recorded fault history before the intentional reboot path can drop it.
    if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.println("[WIFI] settings changed - rebooting to apply...");  // Print the reboot detail only for specialty diagnostics.
    delay(300);  // Performs the timing or task operation needed by this controller step.
    persistPumpTrimsIfDirty(true);  // Flush only accepted learning or an explicit reset before an intentional restart.
    ESP.restart();  // Calls restart to perform this controller operation.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.
// Restart the controller from a browser button after sending an acknowledgement.
static void handleControllerReset(){  // Defines handleControllerReset and starts its implementation block.
  logReq("/api/reset:POST");  // Calls logReq to perform this controller operation.
  persistFaultHistoryIfDirty();  // Keep the latest fault history before the intentional reset.
  JsonDocument out;  // Declares out for use by the controller.
  out["ok"] = true;  // Stores the calculated value for the next controller pass.
  out["restarting"] = true;  // Stores the calculated value for the next controller pass.
  String sOut; serializeJson(out, sOut);  // Serializes the current JSON object for the outgoing response.
  sendNoCacheHeaders();  // Calls sendNoCacheHeaders to perform this controller operation.
  server.send(200, "application/json", sOut);  // Handles the related saved-setting, network, or web-interface operation.
  if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.println("[HTTP] controller reset requested - rebooting...");  // Print the reset detail only for specialty diagnostics.
  delay(300);  // Performs the timing or task operation needed by this controller step.
  persistPumpTrimsIfDirty(true);  // Preserve an accepted table or queued reset before reboot, never an unfinished event.
  ESP.restart();  // Calls restart to perform this controller operation.
}  // Closes the current code block or declaration.
// A deliberate factory reset erases application settings on the next safe boot, not during active control.
static void handleFactoryReset(){  // Keep destructive settings reset separate from an ordinary reboot.
  JsonDocument request;  // Parse the explicit confirmation payload.
  if(deserializeJson(request, server.arg("plain")) || !request["confirm"].is<const char*>() || strcmp(request["confirm"], "RESET") != 0){  // Reject absent, malformed or accidental requests.
    server.send(400, "text/plain", "Factory reset requires explicit RESET confirmation.");  // Explain why no settings were changed.
    return;  // Do not write a reset marker for an unconfirmed request.
  }  // End confirmation validation.
  RuntimeTelemetrySnapshot rt;  // Check the last completed control pass before accepting this maintenance operation.
  copyRuntimeTelemetrySnapshot(rt);  // Read coherent spray and output states.
  if(rt.sprayRequestedNow || rt.pumpOn || rt.solenoidOpen || rt.tbOutputModeNow != 0U){  // Do not accept a settings wipe while spray or trans-brake output is active.
    server.send(409, "text/plain", "Stop outputs and spray demand before Factory Reset.");  // Require idle maintenance conditions.
    return;  // Leave every saved setting untouched.
  }  // End the idle maintenance gate.
  Preferences resetPrefs;  // Access only the controller application namespace.
  bool accepted = false;  // Report success only after the reset intent is actually saved.
  if(resetPrefs.begin("methctl", false)){  // Preserve unrelated device and factory/eFuse data.
    accepted = resetPrefs.putBool("factory_reset", true) == 1U;  // Save an atomic marker consumed before old settings are loaded on reboot.
    resetPrefs.end();  // Finish the marker write before responding.
  }  // End reset-intent persistence.
  if(!accepted){  // Keep a storage failure visible instead of claiming a completed reset.
    server.send(500, "text/plain", "Could not save factory reset request.");  // No reset was confirmed.
    return;  // Leave the configured controller running.
  }  // End storage-error handling.
  sendNoCacheHeaders();  // Prevent a cached response from impersonating a new reset.
  server.send(200, "application/json", "{\"ok\":true,\"restarting\":true}");  // Acknowledge durable reset intent before disconnecting.
  delay(300);  // Give the browser time to receive the acknowledgement.
  ESP.restart();  // Boot into safe pin states, clear all application settings, then load firmware defaults.
}  // End the confirmed factory-reset route.

// Captive portal handlers are used so phones show the web page immediately.
static void handleCaptiveOk(){  // Defines handleCaptiveOk and starts its implementation block.
  // Return a minimal success payload for probe endpoints that only need an HTTP 200 response.
  server.send(200, "text/plain", "OK");  // Handles the related saved-setting, network, or web-interface operation.
}  // Closes the current code block or declaration.
static void handleCaptive(){  // Defines handleCaptive and starts its implementation block.
  // Redirect all unknown captive-portal paths to the controller root page.
  IPAddress targetIp = server.client().localIP();  // Handles the related saved-setting, network, or web-interface operation.
  if(targetIp[0] == 0){  // Checks this condition before allowing the following operation.
    if(WiFi.isConnected() && WiFi.localIP()[0] != 0) targetIp = WiFi.localIP();  // Checks this condition before allowing the following operation.
    else targetIp = WiFi.softAPIP();  // Runs the alternate path when the preceding condition was false.
  }  // Closes the current code block or declaration.
  server.sendHeader("Location", String("http://") + targetIp.toString(), true);  // Handles the related saved-setting, network, or web-interface operation.
  server.send(302, "text/plain", "");  // Handles the related saved-setting, network, or web-interface operation.
}  // Closes the current code block or declaration.



