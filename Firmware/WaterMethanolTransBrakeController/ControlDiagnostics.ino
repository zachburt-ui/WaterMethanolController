// Runtime Control Diagnostics
//
// This tab owns the serial messages produced by the 10 ms methanol control loop.
// It does not make safety or output decisions. ControlLoop.ino passes in the
// already-decided state, and this tab reports changes plus the periodic detailed
// snapshot used during bench diagnosis.
//
// Keeping last-printed values here is important: optional serial reporting must
// never own the previous-state memory used by real safety logic. The B-120 repair
// explicitly separated the always-updated low-level Fault History edge from the
// last low-level value printed to serial.

// Select one concise machine-readable reason for the current timing-cut output.
// The order mirrors safety priority: direct Test trigger, electrical sensors,
// pump application, spray response, modelled delivery, then low fluid level.
static const char* timingCutReasonText(bool levelLowEmergency){  // Defines timingCutReasonText and starts its implementation block.
  if(force_timing_cut) return "manual_timing";  // Checks this condition before allowing the following operation.
  if(mapSensorTimingCutLatched) return "map_sensor_electrical";  // Checks this condition before allowing the following operation.
  if(lineSensorTimingCutLatched) return "line_sensor_electrical";  // Checks this condition before allowing the following operation.
  if(pumpPwmTimingCutLatched) return "pump_output_application";  // Checks this condition before allowing the following operation.
  if(force_spray_response_fault) return "spray_response_manual";  // Checks this condition before allowing the following operation.
  if(pressureReadyFaultLatched) return "spray_response_timeout";  // Checks this condition before allowing the following operation.
  if(force_nozzle_delivery_fault) return "nozzle_delivery_manual";  // Checks this condition before allowing the following operation.
  if(faultLatched){  // Checks this condition before allowing the following operation.
    return nozzlePressureLastRealFaultPath == NOZZLE_PRESSURE_PATH_CRITICAL_LOW  // Returns this result to the function that called the current helper.
      ? "nozzle_delivery_fast"  // Continues the conditional expression from the preceding line.
      : "nozzle_delivery_shortfall";  // Continues the conditional expression from the preceding line.
  }  // Closes the current code block or declaration.
  if(levelLowEmergency) return "level_spray";  // Checks this condition before allowing the following operation.
  return "clear";  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Last states emitted as event lines. They suppress duplicate text without
// suppressing or changing any controller action.
static bool lastLevelLowLogged = false;  // Declares lastLevelLowLogged for use by the controller.
static bool lastTimingCutLogged = false;  // Declares lastTimingCutLogged for use by the controller.
static bool lastDeliveryFaultLogged = false;  // Declares lastDeliveryFaultLogged for use by the controller.
static bool lastSprayResponseFaultLogged = false;  // Declares lastSprayResponseFaultLogged for use by the controller.
static bool lastPressureReadyLogged = false;  // Declares lastPressureReadyLogged for use by the controller.
static bool lastPumpOnLogged = false;  // Declares lastPumpOnLogged for use by the controller.
static bool lastNozzleRestrictionLogged = false;  // Declares lastNozzleRestrictionLogged for use by the controller.
static bool lastPumpPwmApplicationFaultLogged = false;  // Declares lastPumpPwmApplicationFaultLogged for use by the controller.
static bool lastBoostCutLogged = false;  // Declares lastBoostCutLogged for use by the controller.
static bool lastOutputCommandsInitialized = false;  // Declares lastOutputCommandsInitialized for use by the controller.
static bool lastSolenoidCommandLogged = false;  // Declares lastSolenoidCommandLogged for use by the controller.
static bool lastRedLedLogged = false;  // Declares lastRedLedLogged for use by the controller.
static bool lastBlueLedLogged = false;  // Declares lastBlueLedLogged for use by the controller.
static bool lastYellowLedLogged = false;  // Declares lastYellowLedLogged for use by the controller.
static bool lastGreenLedLogged = false;  // Declares lastGreenLedLogged for use by the controller.
static uint8_t lastSprayControlStateLogged = 0xFFU;  // Declares lastSprayControlStateLogged for use by the controller.
static bool serialConfigurationLogged = false;  // Declares serialConfigurationLogged for use by the controller.

// The normal serial stream stays compact so diagnostic output cannot starve the
// web task. The old multi-line snapshot remains available for source-level
// troubleshooting by changing this one compile-time switch.
static const bool SERIAL_DETAILED_STATUS = false;  // Keeps the recurring serial stream in basic monitoring mode by default.
static uint32_t lastControlStatusPrintMs = 0;  // Declares lastControlStatusPrintMs for use by the controller.
static uint32_t lastControlDetailedStatusPrintMs = 0;  // Separates the optional dense snapshot timer from the basic status timer.

// The browser dropdowns are descriptions of numeric calibration values, not
// settings stored separately in firmware. Resolve those values back to compact
// preset IDs so a captured serial log proves which named choice is active.
static const char* mapPresetId(const RuntimeConfigSnapshot &cfg){  // Defines mapPresetId and starts its implementation block.
  const float mapSpan = cfg.mapKpaPerV * 5.0f;  // Declares mapSpan for use by the controller.
  if(fabsf(mapSpan - 200.0f) <= 0.01f && fabsf(cfg.mapKpaOffsetHpt - (-10.33f)) <= 0.05f) return "GM_2BAR_LNF_LHU";  // Checks this condition before allowing the following operation.
  if(fabsf(mapSpan - 256.0f) <= 0.01f && fabsf(cfg.mapKpaOffsetHpt - (-3.2f)) <= 0.05f) return "GM_2_5BAR_LS2_LS7";  // Checks this condition before allowing the following operation.
  if(fabsf(mapSpan - 305.0f) <= 0.01f && fabsf(cfg.mapKpaOffsetHpt - 10.33f) <= 0.05f) return "EFISOURCE_3BAR";  // Checks this condition before allowing the following operation.
  if(fabsf(mapSpan - 312.5f) <= 0.01f && fabsf(cfg.mapKpaOffsetHpt - (-11.25f)) <= 0.05f) return "GM_3BAR_LSA_LS9_TBSS";  // Checks this condition before allowing the following operation.
  if(fabsf(mapSpan - 350.0f) <= 0.01f && fabsf(cfg.mapKpaOffsetHpt - (-22.0f)) <= 0.05f) return "GM_3_5BAR_ZL1_CTSV";  // Checks this condition before allowing the following operation.
  if(fabsf(mapSpan - 400.0f) <= 0.01f && fabsf(cfg.mapKpaOffsetHpt - (-20.0f)) <= 0.05f) return "GM_4BAR_LT4_GEN5";  // Checks this condition before allowing the following operation.
  return "CUSTOM_MANUAL";  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

static const char* linePresetId(const RuntimeConfigSnapshot &cfg){  // Defines linePresetId and starts its implementation block.
  const float lineLowPsi = cfg.linePsiPerV * cfg.lineLowVolts + cfg.linePsiOffset;  // Declares lineLowPsi for use by the controller.
  const float lineHighPsi = cfg.linePsiPerV * cfg.lineHighVolts + cfg.linePsiOffset;  // Declares lineHighPsi for use by the controller.
  if(fabsf(cfg.lineLowVolts - 0.5f) <= 0.0005f && fabsf(lineLowPsi - 0.0f) <= 0.05f &&  // Checks this condition before allowing the following operation.
     fabsf(cfg.lineHighVolts - 4.5f) <= 0.0005f && fabsf(lineHighPsi - 100.0f) <= 0.05f) return "GENERIC_100PSI";  // Calls fabsf to perform this controller operation.
  if(fabsf(cfg.lineLowVolts - 0.5f) <= 0.0005f && fabsf(lineLowPsi - 0.0f) <= 0.05f &&  // Checks this condition before allowing the following operation.
     fabsf(cfg.lineHighVolts - 4.5f) <= 0.0005f && fabsf(lineHighPsi - 130.0f) <= 0.05f) return "GM_GENIII_LS_130PSI";  // Calls fabsf to perform this controller operation.
  if(fabsf(cfg.lineLowVolts - 0.5f) <= 0.0005f && fabsf(lineLowPsi - 0.0f) <= 0.05f &&  // Checks this condition before allowing the following operation.
     fabsf(cfg.lineHighVolts - 4.5f) <= 0.0005f && fabsf(lineHighPsi - 150.0f) <= 0.05f) return "GENERIC_150PSI";  // Calls fabsf to perform this controller operation.
  if(fabsf(cfg.lineLowVolts - 0.5f) <= 0.0005f && fabsf(lineLowPsi - 0.0f) <= 0.05f &&  // Checks this condition before allowing the following operation.
     fabsf(cfg.lineHighVolts - 4.5f) <= 0.0005f && fabsf(lineHighPsi - 200.0f) <= 0.05f) return "GENERIC_200PSI";  // Calls fabsf to perform this controller operation.
  if(fabsf(cfg.lineLowVolts - 0.5f) <= 0.0005f && fabsf(lineLowPsi - 0.0f) <= 0.05f &&  // Checks this condition before allowing the following operation.
     fabsf(cfg.lineHighVolts - 4.5f) <= 0.0005f && fabsf(lineHighPsi - 300.0f) <= 0.05f) return "GENERIC_300PSI";  // Calls fabsf to perform this controller operation.
  if(fabsf(cfg.lineLowVolts - 0.5f) <= 0.0005f && fabsf(lineLowPsi - 0.0f) <= 0.05f &&  // Checks this condition before allowing the following operation.
     fabsf(cfg.lineHighVolts - 4.5f) <= 0.0005f && fabsf(lineHighPsi - 500.0f) <= 0.05f) return "GENERIC_500PSI";  // Calls fabsf to perform this controller operation.
  if(fabsf(cfg.lineLowVolts - 0.5f) <= 0.0005f && fabsf(lineLowPsi - 0.0f) <= 0.05f &&  // Checks this condition before allowing the following operation.
     fabsf(cfg.lineHighVolts - 4.5f) <= 0.0005f && fabsf(lineHighPsi - 1000.0f) <= 0.05f) return "GENERIC_1000PSI";  // Calls fabsf to perform this controller operation.
  return "CUSTOM_MANUAL";  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Print the preserved first-failure record. This is deliberately emitted from
// the control task instead of the ESP Timer callback, so the fault line itself
// cannot disturb edge timing.
static void printPumpPwmFailureDiagnostics(){  // Defines printPumpPwmFailureDiagnostics and starts its implementation block.
  Serial.printf("[PUMPFAULT] state=ON count=%lu reason=%s code=%u detail=%ld atMs=%lu requestedDuty=%.2f requestedHz=%.2f authorized=%d appliedDuty=%.2f scheduledHz=%lu onUs=%lu offUs=%lu gpioReqHigh=%d gpioRead=%ld gpioMask=0x%02X gpioErr=%ld/%ld/%ld/%ld timerActive=%d timerStop=%ld timerStart=%ld edgeAgeUs=%lu edgeLimitUs=%lu edges=%lu\n",  // Writes the diagnostic message used to understand this controller step.
    (unsigned long)pumpPwmFailureCount,  // Continues the expression or argument list from the preceding line.
    pumpPwmFailureReasonName(pumpPwmFailureReasonCode),  // Calls pumpPwmFailureReasonName to perform this controller operation.
    (unsigned int)pumpPwmFailureReasonCode, (long)pumpPwmFailureDetail,  // Continues the expression or argument list from the preceding line.
    (unsigned long)pumpPwmFailureAtMs,  // Continues the expression or argument list from the preceding line.
    (double)pumpPwmFailureRequestedDutyPct, (double)pumpPwmFailureRequestedHz,  // Continues the expression or argument list from the preceding line.
    pumpPwmFailureRequestedAuthorized ? 1 : 0,  // Continues the expression from the preceding line.
    (double)pumpPwmFailureAppliedDutyPct,  // Continues the expression or argument list from the preceding line.
    (unsigned long)pumpPwmFailureScheduledHz,  // Continues the expression or argument list from the preceding line.
    (unsigned long)pumpPwmFailureAppliedOnUs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)pumpPwmFailureAppliedOffUs,  // Continues the expression or argument list from the preceding line.
    pumpPwmFailureGpioRequestedHigh ? 1 : 0,  // Continues the expression from the preceding line.
    (long)pumpPwmFailureGpioReadbackLevel,  // Continues the expression or argument list from the preceding line.
    (unsigned int)pumpPwmFailureGpioApplyMask,  // Continues the expression or argument list from the preceding line.
    (long)pumpPwmFailureGpioPreloadResult,  // Continues the expression or argument list from the preceding line.
    (long)pumpPwmFailureGpioDirectionResult,  // Continues the expression or argument list from the preceding line.
    (long)pumpPwmFailureGpioFinalLevelResult,  // Continues the expression or argument list from the preceding line.
    (long)pumpPwmFailureGpioReadbackResult,  // Continues the expression or argument list from the preceding line.
    pumpPwmFailureTimerWasActive ? 1 : 0,  // Continues the expression from the preceding line.
    (long)pumpPwmFailureTimerStopResult,  // Continues the expression or argument list from the preceding line.
    (long)pumpPwmFailureTimerStartResult,  // Continues the expression or argument list from the preceding line.
    (unsigned long)pumpPwmFailureEdgeAgeUs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)pumpPwmFailureLivenessLimitUs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)pumpPwmEdgeCount);  // Continues the expression or argument list from the preceding line.
}  // Closes the current code block or declaration.

// Emit the saved/runtime configuration once at boot and again at the beginning
// of every spray event. Keeping the configuration beside the measurements makes
// a captured log self-describing even if preferences were changed between
// tests. Secrets are represented only by presence flags.
static void printSerialConfiguration(const RuntimeConfigSnapshot &cfg, const char* scope){  // Defines printSerialConfiguration and starts its implementation block.
  Serial.printf("[DIAG] nowMs=%lu schema=full-function-v1 scope=%s timestamp=millis outputReadback=controller_pin diagnosticOnly=1\n",  // Writes the diagnostic message used to understand this controller step.
    (unsigned long)millis(), scope);  // Performs the timing or task operation needed by this controller step.
  Serial.printf("[CFG] scope=%s serialDebug=%d statusPeriodMs=%lu heartbeatMs=%lu adcSamples=%u adcGain=%.5f adcOffsetV=%.5f mapDiv=%.5f lineDiv=%.5f mapKpaPerV=%.5f mapOffset=%.5f linePsiPerV=%.5f lineOffset=%.5f\n",  // Writes the diagnostic message used to understand this controller step.
    scope, cfg.serialDebugEnable ? 1 : 0, (unsigned long)cfg.serialStatusPeriodMs,  // Continues the expression from the preceding line.
    (unsigned long)serial_print_heartbeat_ms, 8U, (double)cfg.adcInputGain,  // Continues the expression or argument list from the preceding line.
    (double)cfg.adcInputOffsetV, (double)cfg.mapDivRatio, (double)cfg.lineDivRatio,  // Continues the expression or argument list from the preceding line.
    (double)cfg.mapKpaPerV, (double)cfg.mapKpaOffsetHpt,  // Continues the expression or argument list from the preceding line.
    (double)cfg.linePsiPerV, (double)cfg.linePsiOffset);  // Continues the expression or argument list from the preceding line.
  Serial.printf("[CFG] scope=%s mapWindowV=%.3f..%.3f lineWindowV=%.3f..%.3f lineRangePsi=%.1f..%.1f baroKpa=%.3f baroPsi=%.3f baroFallback=%d baroValid=%u\n",  // Writes the diagnostic message used to understand this controller step.
    scope, (double)MAP_SIGNAL_LOW_VOLTS, (double)MAP_SIGNAL_HIGH_VOLTS,  // Continues the expression from the preceding line.
    (double)min(cfg.lineLowVolts, cfg.lineHighVolts),  // Continues the expression or argument list from the preceding line.
    (double)max(cfg.lineLowVolts, cfg.lineHighVolts), (double)cfg.lineMinPsi,  // Continues the expression or argument list from the preceding line.
    (double)cfg.lineMaxPsi, (double)baroKpa, (double)baroPsi,  // Continues the expression or argument list from the preceding line.
    baroCaptureUsedFallback ? 1 : 0, (unsigned)baroCaptureValidSamples);  // Continues the expression from the preceding line.
  Serial.printf("[CFG] scope=%s mapSpanKpa5V=%.3f mapOffsetHpt=%.3f adcCurvePts=%u sensorFaultMarginV=%.3f sensorFaultConfirmMs=%lu sensorFaultRecoveryMs=%lu readyDwellMs=%lu fastRatio=%.3f fastMs=%lu normalRatio=%.3f restrictionRatio=%.3f restrictionMaxDutyPct=%.2f restrictionDecayPsi=%.2f restrictionConfirmMs=%lu\n",  // Writes the diagnostic message used to understand this controller step.
    scope, (double)map_kpa_linear_hpt, (double)cfg.mapKpaOffsetHpt,  // Continues the expression from the preceding line.
    (unsigned)ADC_CURVE_PTS, (double)SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS,  // Continues the expression or argument list from the preceding line.
    (unsigned long)SENSOR_ELECTRICAL_FAULT_CONFIRM_MS,  // Continues the expression or argument list from the preceding line.
    (unsigned long)SENSOR_ELECTRICAL_FAULT_RECOVERY_MS,  // Continues the expression or argument list from the preceding line.
    (unsigned long)DEFAULT_DELIVERY_READY_DWELL_MS, (double)DEFAULT_DELIVERY_FAST_RATIO,  // Continues the expression or argument list from the preceding line.
    (unsigned long)DEFAULT_DELIVERY_FAST_MS, (double)DEFAULT_DELIVERY_NORMAL_RATIO,  // Continues the expression or argument list from the preceding line.
    (double)RESTRICTION_MIN_AVAILABLE_RATIO,  // Continues the expression or argument list from the preceding line.
    (double)max(RESTRICTION_MAX_PUMP_DUTY_PCT, (float)pumpDemandDutyFloorPctNow),  // Continues the expression or argument list from the preceding line.
    (double)RESTRICTION_MAX_DP_DECAY_PSI, (unsigned long)RESTRICTION_CONFIRM_MS);  // Continues the expression or argument list from the preceding line.
  Serial.printf("[CFG] scope=%s pumpOutput=binary_relay_gpio26_active_high=1 pumpLearningEnabled=0 pumpFeedbackEnabled=0 automaticRestrictionAvailable=0\n", scope);  // Report unavailable PWM-dependent features truthfully.
  Serial.printf("[CFG] scope=%s nozzleRatedGph=%.3f methanolPct=%.2f targetClampPct=%.2f readyTargetPsi=%.2f readyTimeoutMs=%lu deliveryFaultMs=%lu monitorArmPct=%.2f settleMs=%lu timingAutoClearMs=%lu levelDebounceMs=%lu\n",  // Writes the diagnostic message used to understand this controller step.
    scope, (double)cfg.nozzleRatedGphAt100Psi, (double)cfg.methanolPctVol,  // Continues the expression from the preceding line.
    (double)cfg.targetClampPct,  // Continues the expression or argument list from the preceding line.
    (double)cfg.sprayEnableLineTargetPsi, (unsigned long)cfg.pressureReadyTimeoutMs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.deliveryFaultDelayMs, (double)cfg.nozzleMonitorArmTargetPct,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.nozzleMonitorSettleMs, (unsigned long)cfg.timingCutAutoClearMs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.levelDebounceMs);  // Continues the expression or argument list from the preceding line.
  Serial.printf("[CFG] scope=%s tbHz=%.2f tbDutyPct=%.2f tbBumpMs=%lu tbBrakeDebounceMs=%lu tbRamp=%d tbRampMs=%lu tbMode=%u tbSafetyMaxOnMs=%lu tbSessionArmed=%d forceTbBrake=%u forceTbBump=%u forceTbArm=%u forceTbMode=%u forceTbOutput=%u forceTbDutyPct=%.2f\n",  // Writes the diagnostic message used to understand this controller step.
    scope, (double)cfg.tbPwmHz, (double)cfg.tbDutyPct, (unsigned long)cfg.tbBumpTimeMs,  // Continues the expression from the preceding line.
    (unsigned long)cfg.tbBrakeDebounceMs, cfg.tbRampEnabled ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.tbRampTimeMs, (unsigned)cfg.tbMode,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.tbSafetyMaxOnMs, cfg.tbSessionArmed ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    (unsigned)cfg.forceTbBrakeMode, (unsigned)cfg.forceTbBumpMode,  // Continues the expression or argument list from the preceding line.
    (unsigned)cfg.forceTbArmMode, (unsigned)cfg.forceTbModeOverride,  // Continues the expression or argument list from the preceding line.
    (unsigned)cfg.forceTbOutputMode, (double)cfg.forceTbDutyPct);  // Continues the expression or argument list from the preceding line.
  Serial.printf("[CFG] scope=%s forcePumpMode=%u forceSolenoidMode=%u forceLevelMode=%u forceMapKpa=%.2f forceLinePsi=%.2f forceNozzleDpPsi=%.2f forceBaroKpa=%.2f\n",  // Writes the diagnostic message used to understand this controller step.
    scope, (unsigned)cfg.forcePumpMode,  // Continues the expression from the preceding line.
    (unsigned)cfg.forceSolenoidMode, (unsigned)cfg.forceLevelMode,  // Continues the expression or argument list from the preceding line.
    (double)cfg.forceMapKpa, (double)cfg.forceLinePsi,  // Continues the expression or argument list from the preceding line.
    (double)cfg.forceNozzleDpPsi, (double)cfg.forceBaroKpa);  // Continues the expression or argument list from the preceding line.
  Serial.printf("[CFG] scope=%s forceBoost=%d forceTiming=%d forceDelivery=%d forceResponse=%d forceRestriction=%d bypassLevel=%d bypassResponse=%d bypassDelivery=%d bypassMap=%d bypassLine=%d bypassSensor=%d degradedLinearSprayMode=%d bypassRestriction=%d\n",  // Write the configuration summary using the clear Degraded Linear Spray Mode name.
    scope, cfg.forceBoostCut ? 1 : 0, cfg.forceTimingCut ? 1 : 0,  // Continues the expression from the preceding line.
    cfg.forceNozzleDeliveryFault ? 1 : 0, cfg.forceSprayResponseFault ? 1 : 0,  // Continues the expression from the preceding line.
    cfg.forceNozzleRestrictionWarning ? 1 : 0, cfg.lowLevelSafetyBypass ? 1 : 0,  // Continues the expression from the preceding line.
    cfg.sprayResponseBypass ? 1 : 0, cfg.nozzleDeliveryBypass ? 1 : 0,  // Continues the expression from the preceding line.
    cfg.mapSensorMonitorBypass ? 1 : 0, cfg.lineSensorMonitorBypass ? 1 : 0,  // Continues the expression from the preceding line.
    cfg.sensorFaultSafetyBypass ? 1 : 0, cfg.degradedLinearSprayMode ? 1 : 0,  // Continues the expression from the preceding line.
    cfg.nozzleRestrictionMonitorBypass ? 1 : 0);  // Continues the expression from the preceding line.
  Serial.printf("[CFG] scope=%s pins=solenoid:%d pump:%d dac25:%d timing:%d boost:%d wifiLed:%d level:%d mapAdc:%d lineAdc:%d tbOut:%d tbAux:%d tbBrake:%d tbBump:%d tbMode:%d tbArm:%d leds:red%d/blue%d/yellow%d/green%d polarity=levelActiveHigh:%d timingActiveHigh:%d boostActiveHigh:%d wifiLedActiveHigh:%d netMode:%u mdnsRunning:%d\n",  // Writes the diagnostic message used to understand this controller step.
    scope, PIN_SOLENOID_DRIVER, PIN_PUMP_DRIVER, PIN_PUMP_DUTY_DAC,  // Continues the expression from the preceding line.
    PIN_TIMING_CUT_DRIVER, PIN_BOOST_CUT_DRIVER, PIN_WIFI_LED, PIN_LEVEL_SWITCH,  // Continues the expression from the preceding line.
    PIN_ADC_MAP, PIN_ADC_LINE, PIN_TB_OUTPUT, PIN_TB_AUX_OUT, PIN_TB_BRAKE,  // Continues the expression from the preceding line.
    PIN_TB_BUMP, PIN_TB_MODE, PIN_TB_ARM, PIN_RED_LED, PIN_BLUE_LED,  // Continues the expression from the preceding line.
    PIN_YELLOW_LED, PIN_GREEN_LED, level_active_high ? 1 : 0,  // Continues the expression from the preceding line.
    timing_cut_driver_active_high ? 1 : 0, boost_cut_driver_active_high ? 1 : 0,  // Continues the expression from the preceding line.
    wifi_led_active_high ? 1 : 0, (unsigned)wifi_mode, mdnsRunning ? 1 : 0);  // Continues the expression from the preceding line.
  Serial.printf("[PRESET] scope=%s mapId=%s lineId=%s\n",  // Writes the diagnostic message used to understand this controller step.
    scope, mapPresetId(cfg), linePresetId(cfg));  // Continues the expression from the preceding line.

  // Copy the curve under its short lock, then release the lock before writing
  // to UART so web/API curve updates are never held behind serial transmission.
  float curveKpaSnapshot[CURVE_PTS];  // Declares curveKpaSnapshot for use by the controller.
  float curveTargetSnapshot[CURVE_PTS];  // Declares curveTargetSnapshot for use by the controller.
  portENTER_CRITICAL(&sprayCurveMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  memcpy(curveKpaSnapshot, curve_kpa, sizeof(curveKpaSnapshot));  // Calls memcpy to perform this controller operation.
  memcpy(curveTargetSnapshot, curve_target_pct, sizeof(curveTargetSnapshot));  // Calls memcpy to perform this controller operation.
  portEXIT_CRITICAL(&sprayCurveMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  for(int i = 0; i < CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    Serial.printf("[CURVE] scope=%s index=%d mapKpa=%.3f targetPct=%.3f\n",  // Writes the diagnostic message used to understand this controller step.
      scope, i, (double)curveKpaSnapshot[i], (double)curveTargetSnapshot[i]);  // Continues the expression from the preceding line.
  }  // Closes the current code block or declaration.

  float adcCurveSnapshot[ADC_CURVE_PTS];  // Declares adcCurveSnapshot for use by the controller.
  portENTER_CRITICAL(&adcCurveMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  memcpy(adcCurveSnapshot, adc_curve_out_v, sizeof(adcCurveSnapshot));  // Calls memcpy to perform this controller operation.
  portEXIT_CRITICAL(&adcCurveMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  for(uint8_t i = 0; i < ADC_CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    Serial.printf("[ADCCURVE] scope=%s index=%u inputV=%.4f outputV=%.4f\n",  // Writes the diagnostic message used to understand this controller step.
      scope, (unsigned)i, (double)adc_curve_in_v[i], (double)adcCurveSnapshot[i]);  // Continues the expression from the preceding line.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Print every maintained digital/analog output command beside the controller
// pin readback. GPIO25 is intentionally labelled as a command: this board has
// no ADC loopback which could prove the voltage actually present at that pin.
static void printOutputDiagnostics(uint32_t nowMs, float finalPumpDuty){  // Defines printOutputDiagnostics and starts its implementation block.
  const int solenoidPin = gpio_get_level((gpio_num_t)PIN_SOLENOID_DRIVER);  // Declares solenoidPin for use by the controller.
  const int pumpPin = gpio_get_level((gpio_num_t)PIN_PUMP_DRIVER);  // Declares pumpPin for use by the controller.
  const int timingPin = gpio_get_level((gpio_num_t)PIN_TIMING_CUT_DRIVER);  // Declares timingPin for use by the controller.
  const int boostPin = gpio_get_level((gpio_num_t)PIN_BOOST_CUT_DRIVER);  // Declares boostPin for use by the controller.
  const int wifiPin = gpio_get_level((gpio_num_t)PIN_WIFI_LED);  // Declares wifiPin for use by the controller.
  const int tbAuxPin = gpio_get_level((gpio_num_t)PIN_TB_AUX_OUT);  // Declares tbAuxPin for use by the controller.
  const int tbOutputPin = gpio_get_level((gpio_num_t)PIN_TB_OUTPUT);  // Declares tbOutputPin for use by the controller.
  const int redPin = gpio_get_level((gpio_num_t)PIN_RED_LED);  // Declares redPin for use by the controller.
  const int bluePin = gpio_get_level((gpio_num_t)PIN_BLUE_LED);  // Declares bluePin for use by the controller.
  const int yellowPin = gpio_get_level((gpio_num_t)PIN_YELLOW_LED);  // Declares yellowPin for use by the controller.
  const int greenPin = gpio_get_level((gpio_num_t)PIN_GREEN_LED);  // Declares greenPin for use by the controller.
  const int timingExpected = timing_cut_driver_active_high ? (timingCutOn ? 1 : 0) : (timingCutOn ? 0 : 1);  // Declares timingExpected for use by the controller.
  const int boostExpected = boost_cut_driver_active_high ? (boostCutOn ? 0 : 1) : (boostCutOn ? 1 : 0);  // Declares boostExpected for use by the controller.
  const bool wifiCommandOn = wifi_mode == 0U ? wifiApClientCount > 0U : wifiStaHasIp;  // Declares wifiCommandOn for use by the controller.
  const int wifiExpected = wifi_led_active_high ? (wifiCommandOn ? 1 : 0) : (wifiCommandOn ? 0 : 1);  // Declares wifiExpected for use by the controller.
  const int pumpStaticExpected = finalPumpDuty <= 0.01f ? 0 : (finalPumpDuty >= 99.99f ? 1 : -1);  // Declares pumpStaticExpected for use by the controller.
  const int pumpStaticMatch = pumpStaticExpected < 0 ? -1 : (pumpPin == pumpStaticExpected ? 1 : 0);  // Declares pumpStaticMatch for use by the controller.
  uint16_t mismatchMask = 0U;  // Declares mismatchMask for use by the controller.
  if(solenoidPin != (solenoidOpen ? 1 : 0)) mismatchMask |= 0x0001U;  // Checks this condition before allowing the following operation.
  if(pumpStaticMatch == 0) mismatchMask |= 0x0002U;  // Checks this condition before allowing the following operation.
  if(timingPin != timingExpected) mismatchMask |= 0x0004U;  // Checks this condition before allowing the following operation.
  if(boostPin != boostExpected) mismatchMask |= 0x0008U;  // Checks this condition before allowing the following operation.
  if(wifiPin != wifiExpected) mismatchMask |= 0x0010U;  // Checks this condition before allowing the following operation.
  if(tbAuxPin != (tbBrakeAuxOn ? 1 : 0)) mismatchMask |= 0x0020U;  // Checks this condition before allowing the following operation.
  if(tbOutputPin != (tbOutputOn ? 1 : 0)) mismatchMask |= 0x0040U;  // Checks this condition before allowing the following operation.
  if(redPin != (redLedOn ? 1 : 0)) mismatchMask |= 0x0080U;  // Checks this condition before allowing the following operation.
  if(bluePin != (blueLedOn ? 1 : 0)) mismatchMask |= 0x0100U;  // Checks this condition before allowing the following operation.
  if(yellowPin != (yellowLedOn ? 1 : 0)) mismatchMask |= 0x0200U;  // Checks this condition before allowing the following operation.
  if(greenPin != (greenLedOn ? 1 : 0)) mismatchMask |= 0x0400U;  // Checks this condition before allowing the following operation.
  Serial.printf("[OUT] nowMs=%lu solenoidCmd=%d solenoidPin=%d solenoidMatch=%d pumpDutyCmd=%.2f pumpAuth=%d pumpPin=%d pumpStaticExpected=%d pumpStaticMatch=%d dac25CmdPct=%.2f dac25Cmd8=%u timingCutCmd=%d timingPin=%d timingExpected=%d boostCutCmd=%d boostPin=%d boostExpected=%d wifiCmd=%d wifiPin=%d wifiExpected=%d tbAuxCmd=%d tbAuxPin=%d tbOutputCmd=%d tbOutputPin=%d ledCmd=%d/%d/%d/%d ledPin=%d/%d/%d/%d mismatchMask=0x%04X\n",  // Writes the diagnostic message used to understand this controller step.
    (unsigned long)nowMs, solenoidOpen ? 1 : 0, solenoidPin,  // Continues the expression or argument list from the preceding line.
    solenoidPin == (solenoidOpen ? 1 : 0) ? 1 : 0, (double)finalPumpDuty,  // Updates solenoidPin for the next controller pass.
    pumpPwmOutputAuthorized ? 1 : 0, pumpPin, pumpStaticExpected, pumpStaticMatch,  // Continues the expression from the preceding line.
    (double)cmdDuty, (unsigned)pumpDutyDacLevel, timingCutOn ? 1 : 0, timingPin,  // Continues the expression or argument list from the preceding line.
    timingExpected, boostCutOn ? 1 : 0, boostPin, boostExpected,  // Continues the expression from the preceding line.
    wifiCommandOn ? 1 : 0, wifiPin, wifiExpected, tbBrakeAuxOn ? 1 : 0, tbAuxPin,  // Continues the expression from the preceding line.
    tbOutputOn ? 1 : 0, tbOutputPin, redLedOn ? 1 : 0, blueLedOn ? 1 : 0,  // Continues the expression from the preceding line.
    yellowLedOn ? 1 : 0, greenLedOn ? 1 : 0, redPin, bluePin, yellowPin, greenPin,  // Continues the expression from the preceding line.
    (unsigned)mismatchMask);  // Continues the expression or argument list from the preceding line.
}  // Closes the current code block or declaration.

// Print the trans-brake connector inputs, effective debounced meanings, output
// state, timer internals, and all related Test Section forces in one record.
static void printTransbrakeDiagnostics(const RuntimeConfigSnapshot &cfg, uint32_t nowMs){  // Defines printTransbrakeDiagnostics and starts its implementation block.
  const int brakePin = gpio_get_level((gpio_num_t)PIN_TB_BRAKE);  // Declares brakePin for use by the controller.
  const int bumpPin = gpio_get_level((gpio_num_t)PIN_TB_BUMP);  // Declares bumpPin for use by the controller.
  const int modePin = gpio_get_level((gpio_num_t)PIN_TB_MODE);  // Declares modePin for use by the controller.
  const int armPin = gpio_get_level((gpio_num_t)PIN_TB_ARM);  // Declares armPin for use by the controller.
  const uint8_t effectiveMode = cfg.forceTbModeOverride == 1U ? 0U :  // Declares effectiveMode for use by the controller.
    (cfg.forceTbModeOverride == 2U ? 1U : cfg.tbMode);  // Updates forceTbModeOverride for the next controller pass.
  const uint32_t nowUs = micros();  // Performs the timing or task operation needed by this controller step.
  const int32_t safetyRemainingUs = tbBumpActive &&  // Declares safetyRemainingUs for use by the controller.
    (int32_t)(tbBumpSafetyEndUs - nowUs) > 0  // Continues the expression or argument list from the preceding line.
    ? (int32_t)(tbBumpSafetyEndUs - nowUs) : 0;  // Continues the conditional expression from the preceding line.
  Serial.printf("[TBSTAT] nowMs=%lu brakePin=%d brakeRawHeld=%d brake=%d bumpPin=%d bumpRawPressed=%d bump=%d modePin=%d modeRawPressed=%d mode=%u armPin=%d armRawArmed=%d arm=%d sessionArm=%d armed=%d auxCmd=%d auxPin=%d outputCmd=%d outputPin=%d outputMode=%u bumpActive=%d outputInterlock=%d pwmMode=%u pwmLevelHigh=%d cyclesRemaining=%lu bumpLatch=%d bumpRearm=%d safetyRemainingUs=%ld timerCreated=%d timerCreate=%ld timerStop=%ld timerStart=%ld callbackCount=%lu lastDelayUs=%lu cfgHz=%.2f cfgDuty=%.2f cfgBumpMs=%lu cfgBrakeDebounceMs=%lu cfgRamp=%d cfgRampMs=%lu cfgMode=%u cfgSafetyMaxOnMs=%lu forceBrake=%u forceBump=%u forceArm=%u forceMode=%u forceOutput=%u forceDutyPct=%.2f\n",  // Writes the diagnostic message used to understand this controller step.
    (unsigned long)nowMs, brakePin, brakePin == LOW ? 1 : 0, tbBrakeInputOn ? 1 : 0,  // Updates brakePin for the next controller pass.
    bumpPin, bumpPin == LOW ? 1 : 0, tbBumpInputOn ? 1 : 0, modePin,  // Updates bumpPin for the next controller pass.
    modePin == LOW ? 1 : 0, (unsigned)effectiveMode, armPin, armPin == LOW ? 1 : 0,  // Updates modePin for the next controller pass.
    tbArmInputOn ? 1 : 0, cfg.tbSessionArmed ? 1 : 0, tbArmedEffective ? 1 : 0,  // Continues the expression from the preceding line.
    tbBrakeAuxOn ? 1 : 0, gpio_get_level((gpio_num_t)PIN_TB_AUX_OUT),  // Continues the expression from the preceding line.
    tbOutputOn ? 1 : 0, gpio_get_level((gpio_num_t)PIN_TB_OUTPUT),  // Continues the expression from the preceding line.
    (unsigned)tbOutputModeNow, tbBumpActive ? 1 : 0, tbOutputInterlock ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    (unsigned)tbPwmModeNow, tbPwmLevelHighNow ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    (unsigned long)tbCyclesRemainingNow, tbBumpLatchPending ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    tbBumpRearmReadyNow ? 1 : 0, (long)safetyRemainingUs,  // Continues the expression from the preceding line.
    tbPwmTimerCreated ? 1 : 0, (long)tbPwmTimerCreateResult,  // Continues the expression from the preceding line.
    (long)tbPwmTimerStopResult, (long)tbPwmTimerStartResult,  // Continues the expression or argument list from the preceding line.
    (unsigned long)tbPwmTimerCallbackCount, (unsigned long)tbPwmLastDelayUs,  // Continues the expression or argument list from the preceding line.
    (double)cfg.tbPwmHz, (double)cfg.tbDutyPct, (unsigned long)cfg.tbBumpTimeMs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.tbBrakeDebounceMs, cfg.tbRampEnabled ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.tbRampTimeMs, (unsigned)cfg.tbMode,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.tbSafetyMaxOnMs, (unsigned)cfg.forceTbBrakeMode,  // Continues the expression or argument list from the preceding line.
    (unsigned)cfg.forceTbBumpMode, (unsigned)cfg.forceTbArmMode,  // Continues the expression or argument list from the preceding line.
    (unsigned)cfg.forceTbModeOverride, (unsigned)cfg.forceTbOutputMode,  // Continues the expression or argument list from the preceding line.
    (double)cfg.forceTbDutyPct);  // Continues the expression or argument list from the preceding line.
}  // Closes the current code block or declaration.

// Print timing, heap, station/AP status, and every active safety path. The
// derived check booleans mirror ControlLoop's order so a future log can answer
// both "what latched" and "which condition currently owns the outputs".
static void printControlHealthAndFlags(  // Continues the parameter list for printControlHealthAndFlags.
  const RuntimeConfigSnapshot &cfg,  // Continues the expression from the preceding line.
  uint32_t nowMs,  // Continues the expression from the preceding line.
  bool sprayRequested,  // Continues the parameter list for the helper declared above.
  bool degradedLinearSprayModeNow,  // Continues the parameter list for the helper declared above.
  bool levelLow,  // Continues the parameter list for the helper declared above.
  bool restrictionArm  // Continues the parameter list for the helper declared above.
){  // Starts the control block that follows this statement.
  const bool mapOutOfRange = mapSensorVoltsNow < MAP_SIGNAL_LOW_VOLTS - SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS ||  // Declares mapOutOfRange for use by the controller.
    mapSensorVoltsNow > MAP_SIGNAL_HIGH_VOLTS + SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS;  // Continues the expression from the preceding line.
  const float lineWindowLow = min(cfg.lineLowVolts, cfg.lineHighVolts);  // Declares lineWindowLow for use by the controller.
  const float lineWindowHigh = max(cfg.lineLowVolts, cfg.lineHighVolts);  // Declares lineWindowHigh for use by the controller.
  const bool lineOutOfRange = lineSensorVoltsNow < lineWindowLow - SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS ||  // Declares lineOutOfRange for use by the controller.
    lineSensorVoltsNow > lineWindowHigh + SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS;  // Continues the expression from the preceding line.
  const bool mapQualificationBypassed = cfg.forceMapKpa >= 0.0f ||  // Declares mapQualificationBypassed for use by the controller.
    cfg.mapSensorMonitorBypass || cfg.sensorFaultSafetyBypass;  // Continues the condition being evaluated by the surrounding controller logic.
  const bool mapRequestInputUsable = mapQualificationBypassed || !mapOutOfRange;  // Declares mapRequestInputUsable for use by the controller.
  const bool mapFaultConfirmedForRequest = cfg.forceMapKpa < 0.0f &&  // Declares mapFaultConfirmedForRequest for use by the controller.
    mapSensorElectricalFault && !cfg.mapSensorMonitorBypass && !cfg.sensorFaultSafetyBypass;  // Continues the condition being evaluated by the surrounding controller logic.
  const bool pressureModelInputsValid = cfg.forceNozzleDpPsi >= 0.0f || (!mapOutOfRange && !lineOutOfRange);  // Declares pressureModelInputsValid for use by the controller.
  const bool degradedLineSensorMode = degradedLinearSprayModeNow && lineSensorElectricalFault && !mapSensorElectricalFault;  // Declares degradedLineSensorMode for use by the controller.
  const bool flowModelInputsValid = pressureModelInputsValid && !degradedLineSensorMode &&  // Declares flowModelInputsValid for use by the controller.
    cfg.forcePumpMode == 0U && cfg.forceSolenoidMode == 0U;  // Updates forcePumpMode for the next controller pass.
  const bool mapFaultEffective = mapSensorElectricalFault &&  // Declares mapFaultEffective for use by the controller.
    !cfg.mapSensorMonitorBypass && !cfg.sensorFaultSafetyBypass;  // Continues the condition being evaluated by the surrounding controller logic.
  const bool lineFaultEffective = lineSensorElectricalFault &&  // Declares lineFaultEffective for use by the controller.
    !cfg.lineSensorMonitorBypass && !cfg.sensorFaultSafetyBypass && !degradedLinearSprayModeNow;  // Continues the condition being evaluated by the surrounding controller logic.
  const bool lowLevelEffective = levelLow && !cfg.lowLevelSafetyBypass;  // Declares lowLevelEffective for use by the controller.
  const bool pumpFaultEffective = pumpPwmApplicationFaultLatched && sprayRequested && cfg.forcePumpMode == 0U;  // Declares pumpFaultEffective for use by the controller.
  const bool realTimingCut = levelLowTimingCutLatched || pressureReadyFaultLatched || faultLatched ||  // Declares realTimingCut for use by the controller.
    mapSensorTimingCutLatched || lineSensorTimingCutLatched || pumpPwmTimingCutLatched ||  // Continues the condition being evaluated by the surrounding controller logic.
    cfg.forceSprayResponseFault || cfg.forceNozzleDeliveryFault;  // Continues the condition being evaluated by the surrounding controller logic.
  const bool retainedBoostCut = levelLowBoostCutRetention || pressureReadyBoostCutRetention ||  // Declares retainedBoostCut for use by the controller.
    nozzlePressureBoostCutRetention || mapSensorBoostCutRetention || lineSensorBoostCutRetention ||  // Continues the condition being evaluated by the surrounding controller logic.
    pumpPwmBoostCutRetention;  // Continues the expression from the preceding line.
  const bool automaticSafetyStop = lowLevelEffective || mapFaultEffective || lineFaultEffective ||  // Declares automaticSafetyStop for use by the controller.
    pumpFaultEffective || realTimingCut || retainedBoostCut;  // Continues the condition being evaluated by the surrounding controller logic.
  const bool readyAtTarget = linePsiControl >= cfg.sprayEnableLineTargetPsi;  // Declares readyAtTarget for use by the controller.
  const bool readyGateOpen = pressureReady || cfg.sprayResponseBypass || degradedLineSensorMode;  // Declares readyGateOpen for use by the controller.
  const float automaticTargetPct = min(clampf(curvePctLive, 0.0f, 100.0f), cfg.targetClampPct);  // Declares automaticTargetPct for use by the controller.
  const bool deliveryMonitorArm = flowModelInputsValid && sprayRequested && pressureReady &&  // Declares deliveryMonitorArm for use by the controller.
    solenoidOpen && !automaticSafetyStop && automaticTargetPct > cfg.nozzleMonitorArmTargetPct;  // Continues the condition being evaluated by the surrounding controller logic.
  const bool restrictionInputsNormal = cfg.forcePumpMode == 0U && cfg.forceSolenoidMode == 0U &&  // Declares restrictionInputsNormal for use by the controller.
    cfg.forceMapKpa < 0.0f && cfg.forceLinePsi < 0.0f && cfg.forceNozzleDpPsi < 0.0f &&  // Continues the condition being evaluated by the surrounding controller logic.
    cfg.forceBaroKpa < 0.0f && !mapSensorElectricalFault && !lineSensorElectricalFault;  // Continues the condition being evaluated by the surrounding controller logic.
  const bool pumpPermitExpected = cfg.forcePumpMode == 2U ||  // Declares pumpPermitExpected for use by the controller.
    (cfg.forcePumpMode == 0U && sprayRequested && !automaticSafetyStop);  // Updates forcePumpMode for the next controller pass.
  Serial.printf("[HEALTH] nowMs=%lu passGapMs=%lu prevPassUs=%lu maxPassUs=%lu lateCount=%lu heap=%lu wifiMode=%u staAssoc=%d staIp=%d apClients=%u mdns=%d staAttempts=%lu staDisconnects=%lu staLastReason=%u staLastEventMs=%lu staLastAttemptMs=%lu\n",  // Writes the diagnostic message used to understand this controller step.
    (unsigned long)nowMs, (unsigned long)controlLoopGapMs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)controlPassDurationUs, (unsigned long)controlPassMaxDurationUs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)controlLoopLateCount, (unsigned long)ESP.getFreeHeap(),  // Continues the expression or argument list from the preceding line.
    (unsigned)wifi_mode, wifiStaAssociated ? 1 : 0, wifiStaHasIp ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    (unsigned)wifiApClientCount, mdnsRunning ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    (unsigned long)wifiStaAttemptCount, (unsigned long)wifiStaDisconnectCount,  // Continues the expression or argument list from the preceding line.
    (unsigned)wifiStaLastDisconnectReason, (unsigned long)wifiStaLastEventMs,  // Continues the expression or argument list from the preceding line.
    (unsigned long)wifiStaLastAttemptMs);  // Continues the expression or argument list from the preceding line.
  Serial.printf("[CHECKS] nowMs=%lu mapOutOfRange=%d mapFault=%d mapFaultEffective=%d mapQualificationBypassed=%d mapRequestUsable=%d mapFaultConfirmedForRequest=%d lineOutOfRange=%d lineFault=%d lineFaultEffective=%d degradedLinearSprayMode=%d degradedLinearSprayActive=%d pressureModelInputsValid=%d flowModelInputsValid=%d flowModelValid=%d readyAtTarget=%d pressureReady=%d readyGateOpen=%d deliveryMonitorArm=%d restrictionArm=%d restrictionInputsNormal=%d pumpPermitExpected=%d pumpAuthorized=%d automaticSafetyStop=%d\n",  // Use the clear Degraded Linear Spray Mode wording in the specialty checks record.
    (unsigned long)nowMs, mapOutOfRange ? 1 : 0, mapSensorElectricalFault ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    mapFaultEffective ? 1 : 0, mapQualificationBypassed ? 1 : 0,  // Continues the expression from the preceding line.
    mapRequestInputUsable ? 1 : 0, mapFaultConfirmedForRequest ? 1 : 0,  // Continues the expression from the preceding line.
    lineOutOfRange ? 1 : 0, lineSensorElectricalFault ? 1 : 0,  // Continues the expression from the preceding line.
    lineFaultEffective ? 1 : 0, degradedLinearSprayModeNow ? 1 : 0,  // Continues the expression from the preceding line.
    degradedLineSensorMode ? 1 : 0, pressureModelInputsValid ? 1 : 0,  // Continues the expression from the preceding line.
    flowModelInputsValid ? 1 : 0, flowModelValid ? 1 : 0, readyAtTarget ? 1 : 0,  // Continues the expression from the preceding line.
    pressureReady ? 1 : 0, readyGateOpen ? 1 : 0, deliveryMonitorArm ? 1 : 0,  // Continues the expression from the preceding line.
    restrictionArm ? 1 : 0, restrictionInputsNormal ? 1 : 0,  // Continues the expression from the preceding line.
    pumpPermitExpected ? 1 : 0, pumpPwmOutputAuthorized ? 1 : 0,  // Continues the expression from the preceding line.
    automaticSafetyStop ? 1 : 0);  // Continues the expression from the preceding line.
  Serial.printf("[FLAGS] nowMs=%lu sprayRequested=%d onPending=%d reentryHold=%d pressureBuild=%d pressureReady=%d responseWindowAgeMs=%lu degradedSpray=%d lowLevelRaw=%d lowLevel=%d lowLevelEffective=%d levelTiming=%d levelBoost=%d mapTiming=%d mapBoost=%d lineTiming=%d lineBoost=%d responseFault=%d responseBoost=%d deliveryFault=%d deliveryBoost=%d pumpAppFault=%d pumpTiming=%d pumpBoost=%d timingCut=%d boostCut=%d mode=%u restrictionPending=%d restrictionWarning=%d nozzleMonitorArmed=%d pressureState=%u pressureFaultPath=%u faultHistoryDirty=%d\n",  // Writes the diagnostic message used to understand this controller step.
    (unsigned long)nowMs, sprayRequested ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    sprayRequestOnPending ? 1 : 0, sprayReentryHoldActive ? 1 : 0,  // Continues the expression from the preceding line.
    pressureBuildActive ? 1 : 0, pressureReady ? 1 : 0,  // Continues the expression from the preceding line.
    (unsigned long)sprayResponseWindowAgeMsNow,  // Continues the expression or argument list from the preceding line.
    degradedLineSensorSprayActive ? 1 : 0, levelRawLast ? 1 : 0,  // Continues the expression from the preceding line.
    levelLow ? 1 : 0, lowLevelEffective ? 1 : 0,  // Continues the expression from the preceding line.
    levelLowTimingCutLatched ? 1 : 0, levelLowBoostCutRetention ? 1 : 0,  // Continues the expression from the preceding line.
    mapSensorTimingCutLatched ? 1 : 0, mapSensorBoostCutRetention ? 1 : 0,  // Continues the expression from the preceding line.
    lineSensorTimingCutLatched ? 1 : 0, lineSensorBoostCutRetention ? 1 : 0,  // Continues the expression from the preceding line.
    pressureReadyFaultLatched ? 1 : 0, pressureReadyBoostCutRetention ? 1 : 0,  // Continues the expression from the preceding line.
    faultLatched ? 1 : 0, nozzlePressureBoostCutRetention ? 1 : 0,  // Continues the expression from the preceding line.
    pumpPwmApplicationFaultLatched ? 1 : 0, pumpPwmTimingCutLatched ? 1 : 0,  // Continues the expression from the preceding line.
    pumpPwmBoostCutRetention ? 1 : 0, timingCutOn ? 1 : 0, boostCutOn ? 1 : 0,  // Continues the expression from the preceding line.
    (unsigned)modeNow, nozzleRestrictionPending ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    nozzleRestrictionSuspected ? 1 : 0, nozzleMonitorArmedNow ? 1 : 0,  // Continues the expression from the preceding line.
    (unsigned)nozzlePressureStateNow, (unsigned)nozzlePressureLastRealFaultPath,  // Continues the expression or argument list from the preceding line.
    faultHistoryDirty ? 1 : 0);  // Continues the expression from the preceding line.
  const float deliveryRatio = targetFlowGph > 0.01f ? modeledFlowGph / targetFlowGph : 1.0f;  // Declares deliveryRatio for use by the controller.
  const float automaticTargetForDelivery = min(clampf(curvePctLive, 0.0f, 100.0f), cfg.targetClampPct);  // Declares automaticTargetForDelivery for use by the controller.
  const bool deliveryFastBelow = deliveryRatio < DEFAULT_DELIVERY_FAST_RATIO;  // Declares deliveryFastBelow for use by the controller.
  const bool deliveryNormalBelow = deliveryRatio < DEFAULT_DELIVERY_NORMAL_RATIO;  // Declares deliveryNormalBelow for use by the controller.
  const uint32_t criticalAgeMs = nozzleCriticalSince == 0U ? 0U : elapsedMs(nozzleCriticalSince, nowMs);  // Declares criticalAgeMs for use by the controller.
  const uint32_t shortfallAgeMs = deliveryShortfallSince == 0U ? 0U : elapsedMs(deliveryShortfallSince, nowMs);  // Declares shortfallAgeMs for use by the controller.
  const bool deliveryMonitorArmNow = flowModelInputsValid && sprayRequested && pressureReady &&  // Declares deliveryMonitorArmNow for use by the controller.
    solenoidOpen && !automaticSafetyStop && automaticTargetForDelivery > cfg.nozzleMonitorArmTargetPct;  // Continues the condition being evaluated by the surrounding controller logic.
  Serial.printf("[DELIVERY] nowMs=%lu armCondition=%d monitorArmed=%d settleRemainingMs=%lu requestedGph=%.3f modeledGph=%.3f ratio=%.3f fastBelow=%d criticalAgeMs=%lu fastThresholdMs=%lu normalBelow=%d shortfallAgeMs=%lu shortfallMs=%lu normalThresholdMs=%lu minDpPsi=%.2f maxDpPsi=%.2f fault=%d fastPath=%d boostRetention=%d bypass=%d\n",  // Writes the diagnostic message used to understand this controller step.
    (unsigned long)nowMs, deliveryMonitorArmNow ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    nozzleMonitorArmedNow ? 1 : 0, (unsigned long)nozzleMonitorSettleRemainingMsNow,  // Continues the expression from the preceding line.
    (double)targetFlowGph, (double)modeledFlowGph, (double)deliveryRatio,  // Continues the expression or argument list from the preceding line.
    deliveryFastBelow ? 1 : 0, (unsigned long)criticalAgeMs,  // Continues the expression from the preceding line.
    (unsigned long)DEFAULT_DELIVERY_FAST_MS, deliveryNormalBelow ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    (unsigned long)shortfallAgeMs, (unsigned long)deliveryShortfallForMsNow,  // Continues the expression or argument list from the preceding line.
    (unsigned long)cfg.deliveryFaultDelayMs, (double)nozzleDpMinSeenPsiNow,  // Continues the expression or argument list from the preceding line.
    (double)nozzleDpMaxSeenPsiNow, faultLatched ? 1 : 0,  // Continues the expression or argument list from the preceding line.
    nozzlePressureLastRealFaultPath == NOZZLE_PRESSURE_PATH_CRITICAL_LOW ? 1 : 0,  // Updates nozzlePressureLastRealFaultPath for the next controller pass.
    nozzlePressureBoostCutRetention ? 1 : 0, cfg.nozzleDeliveryBypass ? 1 : 0);  // Continues the expression from the preceding line.
}  // Closes the current code block or declaration.

// Report state transitions and periodic controller details after one control pass
// has applied its final decisions.
//
// Serial runs after the completed control pass, so these values describe the
// same finalized decisions which are copied into coherent API telemetry.
static void publishControlSerialDiagnostics(  // Continues the parameter list for publishControlSerialDiagnostics.
  const RuntimeConfigSnapshot &cfg,  // Continues the expression from the preceding line.
  uint32_t nowMs,  // Continues the expression from the preceding line.
  float nozzleDpPsiNow,  // Continues the parameter list for the helper declared above.
  float finalPumpDuty,  // Continues the parameter list for the helper declared above.
  float pumpHz,  // Continues the parameter list for the helper declared above.
  bool sprayRequested,  // Continues the parameter list for the helper declared above.
  bool restrictionArm,  // Continues the parameter list for the helper declared above.
  bool degradedLinearSprayModeNow,  // Continues the parameter list for the helper declared above.
  bool levelLow  // Continues the parameter list for the helper declared above.
){  // Starts the control block that follows this statement.
  if(!cfg.serialDebugEnable) return;  // Checks this condition before allowing the following operation.

  if(SERIAL_SPECIALTY_DIAGNOSTICS && !serialConfigurationLogged){  // Print the large configuration block only for specialty diagnostics.
    printSerialConfiguration(cfg, "first_control_pass");  // Calls printSerialConfiguration to perform this controller operation.
    serialConfigurationLogged = true;  // Updates serialConfigurationLogged for the next controller pass.
  }  // Closes the current code block or declaration.

  // Ready latches once per continuous normal spray request. Degraded line-sensor
  // spray deliberately does not fake this latch.
  if(pressureReady != lastPressureReadyLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] spray_ready nowMs=%lu %s green=%d\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, pressureReady ? "LATCHED" : "RESET", greenLedOn ? 1 : 0);  // Continues the expression or argument list from the preceding line.
    lastPressureReadyLogged = pressureReady;  // Updates lastPressureReadyLogged for the next controller pass.
  }  // Closes the current code block or declaration.

  if(sprayControlStateNow != lastSprayControlStateLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] spray_control_state nowMs=%lu %s request=%d ready=%d hold=%d\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, sprayControlStateName(sprayControlStateNow), sprayRequested ? 1 : 0,  // Continues the expression or argument list from the preceding line.
      pressureReady ? 1 : 0, sprayReentryHoldActive ? 1 : 0);  // Continues the expression from the preceding line.
    if(sprayControlStateNow == SPRAY_CONTROL_PRIME && sprayRequested){  // Checks this condition before allowing the following operation.
      Serial.printf("[RUN] spray_begin nowMs=%lu map=%.1fkPa line=%.1fpsi nozzleDp=%.1fpsi target=%.2fGph pumpDuty=%.1f%% pumpHz=%.1f levelLow=%d mapFault=%d lineFault=%d forcePump=%u forceSolenoid=%u forceLevel=%u forceMapFault=%d forceLineFault=%d bypassLevel=%d bypassResponse=%d bypassDelivery=%d bypassMap=%d bypassLine=%d bypassSensor=%d\n",  // Writes one compact spray-start record without repeating the full configuration block.
        (unsigned long)nowMs, (double)mapKpa, (double)linePsi, (double)nozzleDpPsiNow,  // Reports the sensor values used at spray start.
        (double)targetFlowGph, (double)finalPumpDuty, (double)pumpHz, levelLow ? 1 : 0,  // Reports the requested flow and final output command.
        mapSensorElectricalFault ? 1 : 0, lineSensorElectricalFault ? 1 : 0,  // Reports the physical sensor fault states.
        (unsigned int)cfg.forcePumpMode, (unsigned int)cfg.forceSolenoidMode, (unsigned int)cfg.forceLevelMode,  // Reports the active hardware test forces.
        cfg.forceMapSensorElectricalFault ? 1 : 0, cfg.forceLineSensorElectricalFault ? 1 : 0,  // Reports the hidden sensor-fault test triggers.
        cfg.lowLevelSafetyBypass ? 1 : 0, cfg.sprayResponseBypass ? 1 : 0, cfg.nozzleDeliveryBypass ? 1 : 0,  // Reports the primary safety bypasses.
        cfg.mapSensorMonitorBypass ? 1 : 0, cfg.lineSensorMonitorBypass ? 1 : 0, cfg.sensorFaultSafetyBypass ? 1 : 0);  // Reports the sensor-specific and combined bypasses.
    }  // Closes the current code block or declaration.
    lastSprayControlStateLogged = sprayControlStateNow;  // Updates lastSprayControlStateLogged for the next controller pass.
  }  // Closes the current code block or declaration.

  if(pumpPwmApplicationFaultLatched != lastPumpPwmApplicationFaultLogged){  // Checks this condition before allowing the following operation.
    if(pumpPwmApplicationFaultLatched) printPumpPwmFailureDiagnostics();  // Checks this condition before allowing the following operation.
    else Serial.printf("[PUMPFAULT] state=OFF atMs=%lu\n", (unsigned long)nowMs);  // Runs the alternate path when the preceding condition was false.
    lastPumpPwmApplicationFaultLogged = pumpPwmApplicationFaultLatched;  // Updates lastPumpPwmApplicationFaultLogged for the next controller pass.
  }  // Closes the current code block or declaration.

  // Report the final pump command after safety and Test Section forces.
  if(pumpOn != lastPumpOnLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] pump_pwm nowMs=%lu %s duty=%.1f%% hz=%.1f\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, pumpOn ? "ON" : "OFF", (double)finalPumpDuty, (double)pumpHz);  // Continues the expression or argument list from the preceding line.
    lastPumpOnLogged = pumpOn;  // Updates lastPumpOnLogged for the next controller pass.
  }  // Closes the current code block or declaration.

  // Delivery and response faults have separate latches and separate histories.
  if(faultLatched != lastDeliveryFaultLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] nozzle_delivery_fault nowMs=%lu %s\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, faultLatched ? "ON" : "OFF");  // Continues the expression or argument list from the preceding line.
    lastDeliveryFaultLogged = faultLatched;  // Updates lastDeliveryFaultLogged for the next controller pass.
  }  // Closes the current code block or declaration.
  if(pressureReadyFaultLatched != lastSprayResponseFaultLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] spray_response_fault nowMs=%lu %s\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, pressureReadyFaultLatched ? "ON" : "OFF");  // Continues the expression or argument list from the preceding line.
    lastSprayResponseFaultLogged = pressureReadyFaultLatched;  // Updates lastSprayResponseFaultLogged for the next controller pass.
  }  // Closes the current code block or declaration.


  // Restriction is warning-only, so include the clues which produced it.
  if(nozzleRestrictionSuspected != lastNozzleRestrictionLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] nozzle_restriction_suspected nowMs=%lu %s ratio=%.2f dpDecay=%.1fpsi pumpDuty=%.1f%%\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, nozzleRestrictionSuspected ? "ON" : "OFF", (double)nozzleRestrictionAvailableRatio,  // Continues the expression or argument list from the preceding line.
      (double)nozzleRestrictionDpDecayPsi, (double)finalPumpDuty);  // Continues the expression or argument list from the preceding line.
    lastNozzleRestrictionLogged = nozzleRestrictionSuspected;  // Updates lastNozzleRestrictionLogged for the next controller pass.
  }  // Closes the current code block or declaration.

  // The detailed snapshot is retained as an opt-in source diagnostic. It is
  // intentionally disabled in the normal test image because it can monopolize
  // the serial driver and delay browser requests while a spray event runs.
  if(SERIAL_SPECIALTY_DIAGNOSTICS && SERIAL_DETAILED_STATUS && cfg.serialStatusPeriodMs > 0 && elapsedMs(lastControlDetailedStatusPrintMs, nowMs) >= cfg.serialStatusPeriodMs){  // Keep the dense snapshot behind the explicit specialty switch.
    lastControlDetailedStatusPrintMs = nowMs;  // Updates the optional detailed snapshot timer.
    Serial.printf("[STAT] nowMs=%lu mode=%s sprayState=%s mapRaw=%.1fkPa mapCtl=%.1fkPa map=%.1fkPa lineRaw=%.1fpsi lineCtl=%.1fpsi line=%.1fpsi nozzleDp=%.1fpsi targetPct=%.1f targetGph=%.2f modeledGph=%.2f flowModelValid=%d feedbackDuty=%.1f%% dutyFloor=%.1f%% pumpDuty=%.1f%% pumpDutyApplied=%.2f%% pumpHzReq=%.1f pumpHzScheduled=%lu pumpPwmOnUs=%lu pumpPwmOffUs=%lu pumpPwmEdges=%lu pumpPwmEdgeAgeUs=%lu pumpAuthorized=%d pumpPwmTimerReady=%d pumpPwmApplied=%d pumpDriverPin=%d solenoidOpen=%d solenoidPin=%d sprayRequested=%d onPending=%d reentryHold=%d sprayReady=%d responseWindowAgeMs=%lu degradedLinearSprayActive=%d greenLed=%d greenPin=%d boostCut=%d timingCut=%d levelLow=%d mapSensorFault=%d lineSensorFault=%d fastPending=%d shortfallMs=%lu bypassLevel=%d bypassResponse=%d bypassDelivery=%d bypassMapSensor=%d bypassLineSensor=%d bypassSensorFlash=%d degradedLinearSprayMode=%d\n",  // Write the detailed snapshot using the clear Degraded Linear Spray Mode name.
      (unsigned long)nowMs, modeName((Mode)modeNow), sprayControlStateName(sprayControlStateNow),  // Continues the expression or argument list from the preceding line.
      (double)mapKpaRaw, (double)mapKpaControl, (double)mapKpa,  // Continues the expression or argument list from the preceding line.
      (double)linePsiRaw, (double)linePsiControl, (double)linePsi, (double)nozzleDpPsiNow,  // Continues the expression or argument list from the preceding line.
      (double)curvePctLive, (double)targetFlowGph, (double)modeledFlowGph, flowModelValid ? 1 : 0,  // Continues the expression or argument list from the preceding line.
      (double)feedbackPumpDutyPctNow, (double)pumpDemandDutyFloorPctNow,  // Continues the expression or argument list from the preceding line.
      (double)cmdDuty, (double)pumpPwmAppliedDutyPct,  // Continues the expression or argument list from the preceding line.
      (double)pumpHz, (unsigned long)pumpPwmScheduledHz,  // Continues the expression or argument list from the preceding line.
      (unsigned long)pumpPwmAppliedOnUs, (unsigned long)pumpPwmAppliedOffUs,  // Continues the expression or argument list from the preceding line.
      (unsigned long)pumpPwmEdgeCount, (unsigned long)pumpPwmLastEdgeAgeUs,  // Continues the expression or argument list from the preceding line.
      pumpPwmOutputAuthorized ? 1 : 0,  // Continues the expression from the preceding line.
      pumpPwmTimerReady ? 1 : 0, pumpPwmWriteOk ? 1 : 0,  // Continues the expression from the preceding line.
      gpio_get_level((gpio_num_t)PIN_PUMP_DRIVER),  // Calls gpio_get_level to perform this controller operation.
      solenoidOpen ? 1 : 0, gpio_get_level((gpio_num_t)PIN_SOLENOID_DRIVER), sprayRequested ? 1 : 0,  // Continues the expression from the preceding line.
      sprayRequestOnPending ? 1 : 0, sprayReentryHoldActive ? 1 : 0,  // Continues the expression from the preceding line.
      pressureReady ? 1 : 0, (unsigned long)sprayResponseWindowAgeMsNow,  // Continues the expression from the preceding line.
      degradedLineSensorSprayActive ? 1 : 0,  // Continues the expression from the preceding line.
      greenLedOn ? 1 : 0, gpio_get_level((gpio_num_t)PIN_GREEN_LED),  // Continues the expression from the preceding line.
      boostCutOn ? 1 : 0, timingCutOn ? 1 : 0, levelLow ? 1 : 0,  // Continues the expression from the preceding line.
      mapSensorElectricalFault ? 1 : 0, lineSensorElectricalFault ? 1 : 0,  // Continues the expression from the preceding line.
      nozzleCriticalSince > 0 ? 1 : 0, (unsigned long)deliveryShortfallForMsNow,  // Continues the expression from the preceding line.
      cfg.lowLevelSafetyBypass ? 1 : 0, cfg.sprayResponseBypass ? 1 : 0, cfg.nozzleDeliveryBypass ? 1 : 0,  // Continues the expression from the preceding line.
      cfg.mapSensorMonitorBypass ? 1 : 0, cfg.lineSensorMonitorBypass ? 1 : 0,  // Continues the expression from the preceding line.
      cfg.sensorFaultSafetyBypass ? 1 : 0, degradedLinearSprayModeNow ? 1 : 0);  // Continues the expression from the preceding line.
    Serial.printf("[PUMP] nowMs=%lu appFault=%d bootPinFault=%d timingLatched=%d boostRetention=%d reason=%s requestedDuty=%.2f requestedHz=%.2f authorized=%d writeOk=%d timerReady=%d driverPin=%d gpioReqHigh=%d gpioRead=%ld gpioMask=0x%02X gpioErr=%ld/%ld/%ld/%ld timerActive=%d timerStop=%ld timerStart=%ld edgeAgeUs=%lu edgeLimitUs=%lu failureCount=%lu\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, pumpPwmApplicationFaultLatched ? 1 : 0,  // Continues the expression or argument list from the preceding line.
      pumpPwmBootPinFaultLatched ? 1 : 0, pumpPwmTimingCutLatched ? 1 : 0,  // Continues the expression from the preceding line.
      pumpPwmBoostCutRetention ? 1 : 0,  // Continues the expression from the preceding line.
      pumpPwmFailureReasonName(pumpPwmFailureReasonCode),  // Calls pumpPwmFailureReasonName to perform this controller operation.
      (double)pumpPwmLastRequestedDutyPct, (double)pumpPwmLastRequestedHz,  // Continues the expression or argument list from the preceding line.
      pumpPwmLastRequestedAuthorized ? 1 : 0, pumpPwmWriteOk ? 1 : 0,  // Continues the expression from the preceding line.
      pumpPwmTimerReady ? 1 : 0, gpio_get_level((gpio_num_t)PIN_PUMP_DRIVER),  // Continues the expression from the preceding line.
      pumpPwmLastGpioRequestedHigh ? 1 : 0, (long)pumpPwmLastGpioReadbackLevel,  // Continues the expression from the preceding line.
      (unsigned int)pumpPwmLastGpioApplyMask,  // Continues the expression or argument list from the preceding line.
      (long)pumpPwmLastGpioPreloadResult, (long)pumpPwmLastGpioDirectionResult,  // Continues the expression or argument list from the preceding line.
      (long)pumpPwmLastGpioFinalLevelResult, (long)pumpPwmLastGpioReadbackResult,  // Continues the expression or argument list from the preceding line.
      pumpPwmLastTimerWasActive ? 1 : 0, (long)pumpPwmLastTimerStopResult,  // Continues the expression from the preceding line.
      (long)pumpPwmLastTimerStartResult, (unsigned long)pumpPwmLastEdgeAgeUs,  // Continues the expression or argument list from the preceding line.
      (unsigned long)pumpPwmLastLivenessLimitUs, (unsigned long)pumpPwmFailureCount);  // Continues the expression or argument list from the preceding line.
    const bool mapOutOfRangeNow = mapSensorVoltsNow < MAP_SIGNAL_LOW_VOLTS - SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS ||  // Declares mapOutOfRangeNow for use by the controller.
      mapSensorVoltsNow > MAP_SIGNAL_HIGH_VOLTS + SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS;  // Continues the expression from the preceding line.
    const float lineWindowLowNow = min(cfg.lineLowVolts, cfg.lineHighVolts);  // Declares lineWindowLowNow for use by the controller.
    const float lineWindowHighNow = max(cfg.lineLowVolts, cfg.lineHighVolts);  // Declares lineWindowHighNow for use by the controller.
    const bool lineOutOfRangeNow = lineSensorVoltsNow < lineWindowLowNow - SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS ||  // Declares lineOutOfRangeNow for use by the controller.
      lineSensorVoltsNow > lineWindowHighNow + SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS;  // Continues the expression from the preceding line.
    const int levelPinNow = gpio_get_level((gpio_num_t)PIN_LEVEL_SWITCH);  // Declares levelPinNow for use by the controller.
    Serial.printf("[IO] nowMs=%lu mapAdcRawV=%.4f mapAdcCorrectedV=%.4f mapSensorV=%.4f mapOutOfRange=%d mapRaw=%.2fkPa mapMeasuredRaw=%.2fkPa mapMeasured=%.2fkPa mapFault=%d lineAdcRawV=%.4f lineAdcCorrectedV=%.4f lineSensorV=%.4f lineOutOfRange=%d lineRaw=%.2fpsi lineControl=%.2fpsi lineFault=%d levelPin=%d levelPinHigh=%d levelRawLow=%d levelDebouncedLow=%d levelEffectiveLow=%d levelForce=%u levelBypass=%d levelChangeAgeMs=%lu levelCfgDir=%ld levelCfgPull=%ld levelCfgInput=%ld levelCfgErrors=%lu levelReasserts=%lu\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, (double)mapAdcPinVoltsRawNow,  // Continues the expression or argument list from the preceding line.
      (double)mapAdcPinVoltsCorrectedNow, (double)mapSensorVoltsNow,  // Continues the expression or argument list from the preceding line.
      mapOutOfRangeNow ? 1 : 0, (double)mapKpaRaw, (double)mapKpaMeasuredRaw,  // Continues the expression from the preceding line.
      (double)mapKpaMeasured, mapSensorElectricalFault ? 1 : 0,  // Continues the expression or argument list from the preceding line.
      (double)lineAdcPinVoltsRawNow, (double)lineAdcPinVoltsCorrectedNow,  // Continues the expression or argument list from the preceding line.
      (double)lineSensorVoltsNow, lineOutOfRangeNow ? 1 : 0,  // Continues the expression or argument list from the preceding line.
      (double)linePsiRaw, (double)linePsiControl, lineSensorElectricalFault ? 1 : 0,  // Continues the expression or argument list from the preceding line.
      levelPinNow, levelPinNow == HIGH ? 1 : 0, levelRawLast ? 1 : 0,  // Updates levelPinNow for the next controller pass.
      levelLowState ? 1 : 0, levelLow ? 1 : 0, (unsigned int)cfg.forceLevelMode,  // Continues the expression from the preceding line.
      cfg.lowLevelSafetyBypass ? 1 : 0,  // Continues the expression from the preceding line.
      (unsigned long)elapsedMs(levelLastChangeMs, nowMs),  // Continues the expression or argument list from the preceding line.
      (long)levelPinDirectionResult, (long)levelPinPullResult,  // Continues the expression or argument list from the preceding line.
      (long)levelPinInputEnableResult, (unsigned long)levelInputConfigErrorCount,  // Continues the expression or argument list from the preceding line.
      (unsigned long)levelInputReassertCount);  // Continues the expression or argument list from the preceding line.
    const bool boostMeasuredValid = !mapSensorElectricalFault && !cfg.forceMapSensorElectricalFault &&  // Declares boostMeasuredValid for use by the controller.
      isfinite(mapKpaMeasured) && isfinite(mapKpaMeasuredRaw) &&  // Calls isfinite to perform this controller operation.
      isfinite(baroKpa) && mapKpaMeasuredRaw > 0.0f;  // Calls isfinite to perform this controller operation.
    const float boostMeasuredPsi = max(0.0f, (mapKpaMeasured - baroKpa) * 0.1450377377f);  // Clamp vacuum to zero because this gauge reports boost, not vacuum.
    const float modeledFullOpenDiagnostic = flowModelValid && nozzleDpPsiNow > 0.0f  // Declares modeledFullOpenDiagnostic for use by the controller.
      ? correctedNozzleFlowGph * sqrtf(nozzleDpPsiNow / NOZZLE_REFERENCE_DP_PSI) : 0.0f;  // Declares sqrtf for use by the controller.
    Serial.printf("[MODEL] nowMs=%lu mapMeasured=%.1fkPa mapMeasuredCtl=%.1fkPa boostMeasured=%.1fpsi boostValid=%d baro=%.1fkPa nozzleDp=%.1fpsi nozzleDpMap=%.1fkPa fullOpenModel=%.2fGph modeledDelivery=%.2fGph target=%.2fGph density=%.5fgcc correctedNozzle=%.2fGph\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs,  // Continues the expression or argument list from the preceding line.
      (double)mapKpaMeasured, (double)mapKpaMeasuredControl,  // Continues the expression or argument list from the preceding line.
      (double)boostMeasuredPsi, boostMeasuredValid ? 1 : 0, (double)baroKpa,  // Continues the expression or argument list from the preceding line.
      (double)nozzleDpPsiNow,  // Continues the expression or argument list from the preceding line.
      (double)(cfg.forceNozzleDpPsi >= 0.0f ? mapKpaControl : mapKpaMeasuredControl),  // Continues the expression or argument list from the preceding line.
      (double)modeledFullOpenDiagnostic,  // Continues the expression or argument list from the preceding line.
      (double)modeledFlowGph, (double)targetFlowGph,  // Continues the expression or argument list from the preceding line.
      (double)mixtureDensityGPerCc, (double)correctedNozzleFlowGph);  // Continues the expression or argument list from the preceding line.
    Serial.printf("[LEDS] nowMs=%lu red=%d/%d blue=%d/%d yellow=%d/%d green=%d/%d\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs,  // Continues the expression or argument list from the preceding line.
      redLedOn ? 1 : 0, gpio_get_level((gpio_num_t)PIN_RED_LED),  // Continues the expression from the preceding line.
      blueLedOn ? 1 : 0, gpio_get_level((gpio_num_t)PIN_BLUE_LED),  // Continues the expression from the preceding line.
      yellowLedOn ? 1 : 0, gpio_get_level((gpio_num_t)PIN_YELLOW_LED),  // Continues the expression from the preceding line.
      greenLedOn ? 1 : 0, gpio_get_level((gpio_num_t)PIN_GREEN_LED));  // Continues the expression from the preceding line.
    Serial.printf("[RESTRICT] nowMs=%lu armed=%d pending=%d warning=%d pendingMs=%lu ratio=%.2f startDp=%.1fpsi decay=%.1fpsi pumpDuty=%.1f%% bypass=%d\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs,  // Continues the expression or argument list from the preceding line.
      restrictionArm ? 1 : 0, nozzleRestrictionPending ? 1 : 0, nozzleRestrictionSuspected ? 1 : 0,  // Continues the expression from the preceding line.
      (unsigned long)nozzleRestrictionPendingMs, (double)nozzleRestrictionAvailableRatio,  // Continues the expression or argument list from the preceding line.
      (double)nozzleRestrictionStartDpPsi, (double)nozzleRestrictionDpDecayPsi,  // Continues the expression or argument list from the preceding line.
      (double)finalPumpDuty, cfg.nozzleRestrictionMonitorBypass ? 1 : 0);  // Continues the expression or argument list from the preceding line.
    printControlHealthAndFlags(cfg, nowMs, sprayRequested, degradedLinearSprayModeNow,  // Calls printControlHealthAndFlags to perform this controller operation.
      levelLow, restrictionArm);  // Continues the expression from the preceding line.
    printOutputDiagnostics(nowMs, finalPumpDuty);  // Calls printOutputDiagnostics to perform this controller operation.
    printTransbrakeDiagnostics(cfg, nowMs);  // Calls printTransbrakeDiagnostics to perform this controller operation.
  }  // Closes the current code block or declaration.

  // Emit one compact recurring line for normal bench testing. It contains the
  // sensor values, controller state, outputs, every automatic safety latch,
  // every exposed test force, and every bypass without flooding the web task.
  if(cfg.serialStatusPeriodMs > 0 && elapsedMs(lastControlStatusPrintMs, nowMs) >= cfg.serialStatusPeriodMs){  // Checks this condition before allowing the following operation.
    lastControlStatusPrintMs = nowMs;  // Updates the basic status timer for the next controller pass.
    const bool basicBoostValid = !mapSensorElectricalFault && !cfg.forceMapSensorElectricalFault &&  // Only reports boost when the MAP source is usable.
      isfinite(mapKpaMeasured) && isfinite(mapKpaMeasuredRaw) && isfinite(baroKpa) && mapKpaMeasuredRaw > 0.0f;  // Rejects invalid sensor and barometric values.
    const float basicBoostPsi = basicBoostValid ? max(0.0f, (mapKpaMeasured - baroKpa) * 0.1450377377f) : 0.0f;  // Reports zero instead of an invalid or non-boost value.
    Serial.printf("[STAT] nowMs=%lu mode=%s sprayState=%s map=%.1fkPa boost=%.1fpsi boostValid=%d line=%.1fpsi nozzleDp=%.1fpsi target=%.2fGph modeled=%.2fGph flowValid=%d pumpDuty=%.1f%% pumpAuth=%d solenoid=%d requested=%d ready=%d levelLow=%d levelPin=%d mapFault=%d/%d lineFault=%d/%d responseFault=%d deliveryFault=%d pumpFault=%d tbBlock=%d timingCut=%d boostCut=%d leds=%d/%d/%d/%d bypass=%d/%d/%d/%d/%d/%d/%d degradedLinearSpray=%d restriction=%d\n",  // Writes the compact recurring diagnostic record using the clear Degraded Linear Spray Mode name.
      (unsigned long)nowMs, modeName((Mode)modeNow), sprayControlStateName(sprayControlStateNow),  // Reports the controller mode and automatic spray state.
      (double)mapKpa, (double)basicBoostPsi, basicBoostValid ? 1 : 0, (double)linePsi, (double)nozzleDpPsiNow,  // Reports the pressure inputs used by the controller.
      (double)targetFlowGph, (double)modeledFlowGph, flowModelValid ? 1 : 0,  // Reports the flow-model target, result, and validity.
      (double)finalPumpDuty, pumpPwmOutputAuthorized ? 1 : 0, solenoidOpen ? 1 : 0, sprayRequested ? 1 : 0, pressureReady ? 1 : 0,  // Reports the commanded output and spray state.
      levelLow ? 1 : 0, gpio_get_level((gpio_num_t)PIN_LEVEL_SWITCH),  // Reports both effective low level and the physical input level.
      mapSensorElectricalFault ? 1 : 0, cfg.forceMapSensorElectricalFault ? 1 : 0,  // Reports physical and test-forced MAP faults separately.
      lineSensorElectricalFault ? 1 : 0, cfg.forceLineSensorElectricalFault ? 1 : 0,  // Reports physical and test-forced line-pressure faults separately.
      pressureReadyFaultLatched ? 1 : 0, faultLatched ? 1 : 0, pumpPwmApplicationFaultLatched ? 1 : 0,  // Reports response, delivery and pump-integrity stops.
      tbOutputInterlock ? 1 : 0,  // Preserve the existing bump-limit status field.
      timingCutOn ? 1 : 0, boostCutOn ? 1 : 0, redLedOn ? 1 : 0, blueLedOn ? 1 : 0, yellowLedOn ? 1 : 0, greenLedOn ? 1 : 0,  // Reports cuts and all four commanded external LEDs.
      cfg.lowLevelSafetyBypass ? 1 : 0, cfg.sprayResponseBypass ? 1 : 0, cfg.nozzleDeliveryBypass ? 1 : 0, cfg.mapSensorMonitorBypass ? 1 : 0, cfg.lineSensorMonitorBypass ? 1 : 0, cfg.sensorFaultSafetyBypass ? 1 : 0, cfg.nozzleRestrictionMonitorBypass ? 1 : 0,  // Reports all active bypass controls in fixed order.
      degradedLinearSprayModeNow ? 1 : 0, nozzleRestrictionSuspected ? 1 : 0);  // Reports Degraded Linear Spray Mode and the restriction state.
  }  // Closes the basic recurring status block.

  // These event memories are diagnostic only. The independent Fault History
  // transition memory is updated unconditionally in ControlLoop.ino.
  if(levelLow != lastLevelLowLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] level_low nowMs=%lu %s pin=%d rawLow=%d debouncedLow=%d force=%u bypass=%d\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, levelLow ? "ON" : "OFF", gpio_get_level((gpio_num_t)PIN_LEVEL_SWITCH),  // Continues the expression or argument list from the preceding line.
      levelRawLast ? 1 : 0, levelLowState ? 1 : 0, (unsigned int)cfg.forceLevelMode,  // Continues the expression from the preceding line.
      cfg.lowLevelSafetyBypass ? 1 : 0);  // Continues the expression from the preceding line.
    lastLevelLowLogged = levelLow;  // Updates lastLevelLowLogged for the next controller pass.
  }  // Closes the current code block or declaration.
  if(timingCutOn != lastTimingCutLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] timing_cut nowMs=%lu %s reason=%s\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, timingCutOn ? "ON" : "OFF", timingCutReasonText(levelLowTimingCutLatched));  // Continues the expression or argument list from the preceding line.
    lastTimingCutLogged = timingCutOn;  // Updates lastTimingCutLogged for the next controller pass.
  }  // Closes the current code block or declaration.
  if(boostCutOn != lastBoostCutLogged){  // Checks this condition before allowing the following operation.
    Serial.printf("[EVENT] boost_cut nowMs=%lu %s\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, boostCutOn ? "ON" : "OFF");  // Continues the expression or argument list from the preceding line.
    lastBoostCutLogged = boostCutOn;  // Updates lastBoostCutLogged for the next controller pass.
  }  // Closes the current code block or declaration.
  if(!lastOutputCommandsInitialized ||  // Log meaningful output transitions without treating the flashing red warning as a transition flood.
     solenoidOpen != lastSolenoidCommandLogged ||  // Continues the condition being evaluated by the surrounding controller logic.
     blueLedOn != lastBlueLedLogged ||  // Continues the condition being evaluated by the surrounding controller logic.
     yellowLedOn != lastYellowLedLogged || greenLedOn != lastGreenLedLogged){  // Starts the control block that follows this statement.
    Serial.printf("[EVENT] output_state nowMs=%lu solenoid=%d pumpDuty=%.2f timingCut=%d boostCut=%d leds=%d/%d/%d/%d tbAux=%d tbOutput=%d\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)nowMs, solenoidOpen ? 1 : 0, (double)finalPumpDuty,  // Continues the expression or argument list from the preceding line.
      timingCutOn ? 1 : 0, boostCutOn ? 1 : 0, redLedOn ? 1 : 0,  // Continues the expression from the preceding line.
      blueLedOn ? 1 : 0, yellowLedOn ? 1 : 0, greenLedOn ? 1 : 0,  // Continues the expression from the preceding line.
      tbBrakeAuxOn ? 1 : 0, tbOutputOn ? 1 : 0);  // Continues the expression from the preceding line.
    lastOutputCommandsInitialized = true;  // Updates lastOutputCommandsInitialized for the next controller pass.
    lastSolenoidCommandLogged = solenoidOpen;  // Updates lastSolenoidCommandLogged for the next controller pass.
    lastRedLedLogged = redLedOn;  // Updates lastRedLedLogged for the next controller pass.
    lastBlueLedLogged = blueLedOn;  // Updates lastBlueLedLogged for the next controller pass.
    lastYellowLedLogged = yellowLedOn;  // Updates lastYellowLedLogged for the next controller pass.
    lastGreenLedLogged = greenLedOn;  // Updates lastGreenLedLogged for the next controller pass.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.
