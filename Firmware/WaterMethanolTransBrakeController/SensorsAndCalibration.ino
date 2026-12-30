// Pressure Sensors And Analog Calibration
//
// This tab owns the common analog-voltage path used by the MAP and line pressure
// sensors. Both sensors pass through the same stages in this exact order:
//
// 1. The ESP32 core reads factory/eFuse-calibrated millivolts from the ADC pin.
// 2. A retained shared board-level gain and offset compatibility correction is applied.
// 3. A retained shared piecewise ADC compatibility curve is applied.
// 4. Controller-pin voltage is divided by that sensor's resistor-divider ratio
//    to reconstruct voltage at the pressure sensor.
// 5. Sensor-side voltage is converted to kPa absolute or PSI.
//
// Electrical unplug/short detection is deliberately performed from corrected
// sensor-side voltage in ControlLoop.ino before a Test Section pressure-value
// force changes the value used by the rest of the control model.
//
// This tab also captures the boot barometric reference. Normal Nozzle
// Differential Pressure uses that one stable reference for the complete key-on
// session. The Test Section can temporarily replace it without overwriting the
// boot capture.

// Read one ADC pin as volts using the ESP32 core's calibrated millivolt path.
// Eight samples reduce individual conversion noise without adding a long delay to
// the 10 ms control loop. The final value is bounded to the ADC's physical range.
static float adcVolts(int pin){  // Defines adcVolts and starts its implementation block.
  const uint8_t sampleCount = 8;  // Declares sampleCount for use by the controller.
  uint32_t mvSum = 0;  // Declares mvSum for use by the controller.

// analogReadMilliVolts() asks the ESP32 core to use factory eFuse calibration
// when the chip provides it; the core handles the calibration scheme internally.
  for(uint8_t i = 0; i < sampleCount; ++i){  // Repeats the following work while this loop condition allows it.
    mvSum += (uint32_t)analogReadMilliVolts(pin);  // Continues the expression from the preceding line.
  }  // Closes the current code block or declaration.

  const float mvAvg = (float)mvSum / (float)sampleCount;  // Declares mvAvg for use by the controller.
  const float volts = mvAvg * 0.001f;  // Declares volts for use by the controller.
  return clampf(volts, 0.0f, ADC_VREF);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Electrical-fault timing belongs to the sensor input path. A bad signal must
// remain outside its allowed voltage window for 100 ms before it is confirmed,
// while recovery must remain healthy for 500 ms before the live fault clears.
static uint32_t mapFaultStartedMs = 0;  // Declares mapFaultStartedMs for use by the controller.
static uint32_t mapRecoveryStartedMs = 0;  // Declares mapRecoveryStartedMs for use by the controller.
static uint32_t lineFaultStartedMs = 0;  // Declares lineFaultStartedMs for use by the controller.
static uint32_t lineRecoveryStartedMs = 0;  // Declares lineRecoveryStartedMs for use by the controller.
// This separate timer proves that the raw line-pressure voltage has remained
// inside the configured sensor window for one complete recovery dwell. The
// ordinary lineRecoveryStartedMs timer only runs after a confirmed fault, so it
// cannot recognize a healthy replacement sensor that is already connected when
// the controller boots with Degraded Linear Spray Mode still selected.
static uint32_t lineHealthyStartedMs = 0;  // Declares lineHealthyStartedMs for use by the controller.
static bool lastMapSensorElectricalFault = false;  // Declares lastMapSensorElectricalFault for use by the controller.
static bool lastLineSensorElectricalFault = false;  // Declares lastLineSensorElectricalFault for use by the controller.

// The pressure filters initialize directly from the first converted sample.
// The slower display filter keeps gauges calm, while the faster control filter
// reduces phase lag in request, ready, and modelled-delivery decisions. Both are
// still fed by the same eight-sample ADC average. Absolute Test Section pressure
// forces bypass both filters so an entered value applies immediately.
static bool pressureFiltersReady = false;  // Declares pressureFiltersReady for use by the controller.
static const float PRESSURE_DISPLAY_FILTER_ALPHA = 0.15f;  // Declares PRESSURE_DISPLAY_FILTER_ALPHA for use by the controller.
static const float PRESSURE_CONTROL_FILTER_ALPHA = 0.35f;  // Declares PRESSURE_CONTROL_FILTER_ALPHA for use by the controller.

// Update one confirmed electrical-fault state with different confirm and recovery
// delays. Zero timestamps mean their corresponding timer is not running.
static void updateSensorElectricalFault(  // Continues the parameter list for updateSensorElectricalFault.
  bool outOfRange,  // Continues the parameter list for the helper declared above.
  uint32_t nowMs,  // Continues the expression from the preceding line.
  uint32_t &faultStartedMs,  // Continues the expression from the preceding line.
  uint32_t &recoveryStartedMs,  // Continues the expression from the preceding line.
  volatile bool &faultActive  // Continues the expression from the preceding line.
){  // Starts the control block that follows this statement.
  if(outOfRange){  // Checks this condition before allowing the following operation.
    recoveryStartedMs = 0;  // Updates recoveryStartedMs for the next controller pass.
    if(faultActive) return;  // Checks this condition before allowing the following operation.
    if(faultStartedMs == 0) faultStartedMs = nowMs;  // Checks this condition before allowing the following operation.
    if(elapsedMs(faultStartedMs, nowMs) >= SENSOR_ELECTRICAL_FAULT_CONFIRM_MS){  // Checks this condition before allowing the following operation.
      faultActive = true;  // Updates faultActive for the next controller pass.
    }  // Closes the current code block or declaration.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.

  faultStartedMs = 0;  // Updates faultStartedMs for the next controller pass.
  if(!faultActive){  // Checks this condition before allowing the following operation.
    recoveryStartedMs = 0;  // Updates recoveryStartedMs for the next controller pass.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.

  if(recoveryStartedMs == 0) recoveryStartedMs = nowMs;  // Checks this condition before allowing the following operation.
  if(elapsedMs(recoveryStartedMs, nowMs) >= SENSOR_ELECTRICAL_FAULT_RECOVERY_MS){  // Checks this condition before allowing the following operation.
    faultActive = false;  // Updates faultActive for the next controller pass.
    recoveryStartedMs = 0;  // Updates recoveryStartedMs for the next controller pass.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Read, correct, validate, optionally force, and filter both pressure sensors for
// one control pass. The function writes the maintained live sensor globals and
// returns only the few immediate facts needed by the remaining control stages.
//
// Electrical validity is calculated before pressure-value forces. A Test force
// can intentionally substitute a model value, but it cannot hide whether the raw
// electrical sensor signal is unplugged or shorted.
static void updatePressureSensorInputs(  // Continues the parameter list for updatePressureSensorInputs.
  const RuntimeConfigSnapshot &cfg,  // Continues the expression from the preceding line.
  uint32_t nowMs,  // Continues the expression from the preceding line.
  float &baroPsiRef,  // Continues the parameter list for the helper declared above.
  bool &mapElectricalOutOfRange,  // Continues the parameter list for the helper declared above.
  bool &lineElectricalOutOfRange,  // Continues the parameter list for the helper declared above.
  bool &degradedLinearSprayModeNow  // Continues the parameter list for the helper declared above.
){  // Starts the control block that follows this statement.
  // Read controller-pin voltage, apply shared board correction, then reconstruct
  // voltage at each sensor using its configured divider ratio.
  const float mapVRaw = adcVolts(PIN_ADC_MAP);  // Declares mapVRaw for use by the controller.
  const float lineVRaw = adcVolts(PIN_ADC_LINE);  // Declares lineVRaw for use by the controller.
  const float mapVPin = applyAdcCurveCorrection((mapVRaw * cfg.adcInputGain) + cfg.adcInputOffsetV);  // Declares mapVPin for use by the controller.
  const float lineVPin = applyAdcCurveCorrection((lineVRaw * cfg.adcInputGain) + cfg.adcInputOffsetV);  // Declares lineVPin for use by the controller.
  const float mapVSensor = cfg.mapDivRatio > 0.01f ? mapVPin / cfg.mapDivRatio : 0.0f;  // Declares mapVSensor for use by the controller.
  const float lineVSensor = cfg.lineDivRatio > 0.01f ? lineVPin / cfg.lineDivRatio : 0.0f;  // Declares lineVSensor for use by the controller.
  mapAdcPinVoltsRawNow = mapVRaw;  // Updates mapAdcPinVoltsRawNow for the next controller pass.
  lineAdcPinVoltsRawNow = lineVRaw;  // Updates lineAdcPinVoltsRawNow for the next controller pass.
  mapAdcPinVoltsCorrectedNow = mapVPin;  // Updates mapAdcPinVoltsCorrectedNow for the next controller pass.
  lineAdcPinVoltsCorrectedNow = lineVPin;  // Updates lineAdcPinVoltsCorrectedNow for the next controller pass.
  mapSensorVoltsNow = mapVSensor;  // Updates mapSensorVoltsNow for the next controller pass.
  lineSensorVoltsNow = lineVSensor;  // Updates lineSensorVoltsNow for the next controller pass.

  // Convert sensor-side voltage to engineering units. Line pressure is bounded by
  // the configured sensor endpoints after the straight-line conversion.
  float kpaRaw = cfg.mapKpaPerV * mapVSensor + cfg.mapKpaOffsetHpt;  // Declares kpaRaw for use by the controller.
  float linePsiNow = cfg.linePsiPerV * lineVSensor + cfg.linePsiOffset;  // Declares linePsiNow for use by the controller.
  const float lineMinPsi = min(cfg.lineMinPsi, cfg.lineMaxPsi);  // Declares lineMinPsi for use by the controller.
  const float lineMaxPsi = max(cfg.lineMinPsi, cfg.lineMaxPsi);  // Declares lineMaxPsi for use by the controller.
  linePsiNow = clampf(linePsiNow, lineMinPsi, lineMaxPsi);  // Updates linePsiNow for the next controller pass.

  // The MAP uses its maintained 0.5-to-4.5-volt electrical window. The line
  // sensor uses its selected low/high voltage endpoints. Both receive the same
  // 0.10-volt outer margin before timing starts.
  mapElectricalOutOfRange =  // Updates mapElectricalOutOfRange for the next controller pass.
    mapVSensor < MAP_SIGNAL_LOW_VOLTS - SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS ||  // Continues the condition being evaluated by the surrounding controller logic.
    mapVSensor > MAP_SIGNAL_HIGH_VOLTS + SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS;  // Continues the expression from the preceding line.
  lineElectricalOutOfRange =  // Updates lineElectricalOutOfRange for the next controller pass.
    lineVSensor < min(cfg.lineLowVolts, cfg.lineHighVolts) - SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS ||  // Continues the condition being evaluated by the surrounding controller logic.
    lineVSensor > max(cfg.lineLowVolts, cfg.lineHighVolts) + SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS;  // Continues the expression from the preceding line.

  updateSensorElectricalFault(mapElectricalOutOfRange, nowMs,  // Calls updateSensorElectricalFault to perform this controller operation.
    mapFaultStartedMs, mapRecoveryStartedMs, mapSensorElectricalFault);  // Continues the expression from the preceding line.
  updateSensorElectricalFault(lineElectricalOutOfRange, nowMs,  // Calls updateSensorElectricalFault to perform this controller operation.
    lineFaultStartedMs, lineRecoveryStartedMs, lineSensorElectricalFault);  // Continues the expression from the preceding line.

  // Preserve the calibrated physical MAP separately from the Test Section force.
  // The forced value may drive the spray-curve bench test, but it must not pretend
  // that the engine is producing boost or subtract pressure from the nozzle model.
  const float mapKpaMeasuredNow = kpaRaw;  // Declares mapKpaMeasuredNow for use by the controller.
  mapKpaMeasuredRaw = mapKpaMeasuredNow;  // Updates mapKpaMeasuredRaw for the next controller pass.

  // Qualify raw line-sensor health independently of the confirmed fault flag.
  // Any out-of-window sample restarts the full 500 ms dwell. This makes recovery
  // work both after a live electrical fault and after booting with a healthy
  // replacement sensor while the saved fail-mode selection is still present.
  if(lineElectricalOutOfRange){  // Checks this condition before allowing the following operation.
    lineHealthyStartedMs = 0;  // Updates lineHealthyStartedMs for the next controller pass.
  }else if(lineHealthyStartedMs == 0){  // Defines if and starts its implementation block.
    lineHealthyStartedMs = nowMs;  // Updates lineHealthyStartedMs for the next controller pass.
  }  // Closes the current code block or declaration.
  const bool lineSignalHealthyForRecovery =  // Declares lineSignalHealthyForRecovery for use by the controller.
    !lineElectricalOutOfRange && lineHealthyStartedMs != 0 &&  // Continues the condition being evaluated by the surrounding controller logic.
    elapsedMs(lineHealthyStartedMs, nowMs) >= SENSOR_ELECTRICAL_FAULT_RECOVERY_MS;  // Calls elapsedMs to perform this controller operation.

  // Start with the saved Test Section state. A newly confirmed line unplug turns
  // Degraded Linear Spray Mode on immediately; persistence still occurs only if the
  // operator later presses Test Section Save.
  degradedLinearSprayModeNow = cfg.degradedLinearSprayMode;  // Updates degradedLinearSprayModeNow for the next controller pass.
  if(mapSensorElectricalFault != lastMapSensorElectricalFault){  // Checks this condition before allowing the following operation.
    if(cfg.serialDebugEnable){  // Checks this condition before allowing the following operation.
      Serial.printf("[EVENT] map_sensor_electrical_fault nowMs=%lu %s adcRawV=%.4f adcCorrectedV=%.4f sensorV=%.3f\n",  // Writes the diagnostic message used to understand this controller step.
        (unsigned long)nowMs, mapSensorElectricalFault ? "ON" : "OFF",  // Continues the expression or argument list from the preceding line.
        (double)mapVRaw, (double)mapVPin, (double)mapVSensor);  // Continues the expression or argument list from the preceding line.
    }  // Closes the current code block or declaration.
    if(mapSensorElectricalFault) recordFaultHistory("MAP Sensor Electrical Fault");  // Checks this condition before allowing the following operation.
    lastMapSensorElectricalFault = mapSensorElectricalFault;  // Updates lastMapSensorElectricalFault for the next controller pass.
  }  // Closes the current code block or declaration.
  if(lineSensorElectricalFault != lastLineSensorElectricalFault){  // Checks this condition before allowing the following operation.
    if(cfg.serialDebugEnable){  // Checks this condition before allowing the following operation.
      Serial.printf("[EVENT] line_sensor_electrical_fault nowMs=%lu %s adcRawV=%.4f adcCorrectedV=%.4f sensorV=%.3f\n",  // Writes the diagnostic message used to understand this controller step.
        (unsigned long)nowMs, lineSensorElectricalFault ? "ON" : "OFF",  // Continues the expression or argument list from the preceding line.
        (double)lineVRaw, (double)lineVPin, (double)lineVSensor);  // Continues the expression or argument list from the preceding line.
    }  // Closes the current code block or declaration.
    if(lineSensorElectricalFault){  // Checks this condition before allowing the following operation.
      recordFaultHistory("Line Pressure Sensor Electrical Fault");  // Calls recordFaultHistory to perform this controller operation.
      portENTER_CRITICAL(&runtimeConfigMux);  // Calls portENTER_CRITICAL to perform this controller operation.
      degraded_linear_spray_mode = true;  // Enable Degraded Linear Spray Mode for a failed line-pressure signal.
      portEXIT_CRITICAL(&runtimeConfigMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
      degradedLinearSprayModeNow = true;  // Report Degraded Linear Spray Mode immediately in this control pass.
      if(cfg.serialDebugEnable) Serial.printf("[EVENT] degraded_linear_spray_mode nowMs=%lu AUTO_ON\n", (unsigned long)nowMs);  // Report the automatic mode transition using the clear name.
    }  // Closes the current code block or declaration.
    lastLineSensorElectricalFault = lineSensorElectricalFault;  // Updates lastLineSensorElectricalFault for the next controller pass.
  }  // Closes the current code block or declaration.

  // Degraded Linear Spray Mode is needed only while the line-pressure signal is
  // electrically unavailable. Once raw voltage has remained valid for the full
  // recovery dwell and the confirmed fault has cleared, return the live setting
  // to normal automatically. This updates RAM only: Test Section Save remains
  // the sole operation that writes the persistent Test snapshot.
  if(degradedLinearSprayModeNow && !lineSensorElectricalFault && lineSignalHealthyForRecovery){  // Checks this condition before allowing the following operation.
    portENTER_CRITICAL(&runtimeConfigMux);  // Calls portENTER_CRITICAL to perform this controller operation.
    degraded_linear_spray_mode = false;  // Exit Degraded Linear Spray Mode after the line signal recovers.
    portEXIT_CRITICAL(&runtimeConfigMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
    degradedLinearSprayModeNow = false;  // Report that Degraded Linear Spray Mode has ended.
  }  // Closes the current code block or declaration.

  // Resolve the active barometric reference before a Nozzle Differential
  // Pressure force reconstructs the equivalent line-pressure value.
  const float baroKpaRef = cfg.forceBaroKpa >= 0.0f ? cfg.forceBaroKpa : baroKpa;  // Declares baroKpaRef for use by the controller.
  baroPsiRef = baroKpaRef * 0.1450377377f;  // Updates baroPsiRef for the next controller pass.

  // Apply absolute Test Section value forces only after raw electrical health was
  // captured above. A forced differential pressure changes linePsiNow so the
  // ordinary downstream equation produces the requested differential value.
  if(cfg.forceMapKpa >= 0.0f) kpaRaw = cfg.forceMapKpa;  // Checks this condition before allowing the following operation.
  if(cfg.forceLinePsi >= 0.0f) linePsiNow = cfg.forceLinePsi;  // Checks this condition before allowing the following operation.
  if(cfg.forceNozzleDpPsi >= 0.0f){  // Checks this condition before allowing the following operation.
    linePsiNow = (kpaRaw * 0.1450377377f + cfg.forceNozzleDpPsi) - baroPsiRef;  // Updates linePsiNow for the next controller pass.
  }  // Closes the current code block or declaration.
  mapKpaRaw = kpaRaw;  // Updates mapKpaRaw for the next controller pass.
  linePsiRaw = linePsiNow;  // Updates linePsiRaw for the next controller pass.

  // Initialize all filter paths from the first sample. Normal sensing keeps the
  // accepted 0.15 display smoothing and uses 0.35 for the time-critical control
  // path. Test forces bypass both paths independently for predictable bench use.
  if(!pressureFiltersReady){  // Checks this condition before allowing the following operation.
    mapKpaFilt = kpaRaw;  // Updates mapKpaFilt for the next controller pass.
    linePsiFilt = linePsiNow;  // Updates linePsiFilt for the next controller pass.
    mapKpaControl = kpaRaw;  // Updates mapKpaControl for the next controller pass.
    mapKpaMeasured = mapKpaMeasuredNow;  // Updates mapKpaMeasured for the next controller pass.
    mapKpaMeasuredControl = mapKpaMeasuredNow;  // Updates mapKpaMeasuredControl for the next controller pass.
    linePsiControl = linePsiNow;  // Updates linePsiControl for the next controller pass.
    pressureFiltersReady = true;  // Updates pressureFiltersReady for the next controller pass.
  }else{  // Starts the control block that follows this statement.
    if(cfg.forceMapKpa >= 0.0f || cfg.forceNozzleDpPsi >= 0.0f){  // Checks this condition before allowing the following operation.
      mapKpaFilt = kpaRaw;  // Updates mapKpaFilt for the next controller pass.
      mapKpaControl = kpaRaw;  // Updates mapKpaControl for the next controller pass.
    }else{  // Starts the control block that follows this statement.
      mapKpaFilt = mapKpaFilt * (1.0f - PRESSURE_DISPLAY_FILTER_ALPHA) + kpaRaw * PRESSURE_DISPLAY_FILTER_ALPHA;  // Declares PRESSURE_DISPLAY_FILTER_ALPHA for use by the controller.
      mapKpaControl = mapKpaControl * (1.0f - PRESSURE_CONTROL_FILTER_ALPHA) + kpaRaw * PRESSURE_CONTROL_FILTER_ALPHA;  // Declares PRESSURE_CONTROL_FILTER_ALPHA for use by the controller.
    }  // Closes the current code block or declaration.
    // The physical MAP path is always filtered independently of Force MAP.
    mapKpaMeasured = mapKpaMeasured * (1.0f - PRESSURE_DISPLAY_FILTER_ALPHA) +  // Updates mapKpaMeasured for the next controller pass.
      mapKpaMeasuredNow * PRESSURE_DISPLAY_FILTER_ALPHA;  // Declares PRESSURE_DISPLAY_FILTER_ALPHA for use by the controller.
    mapKpaMeasuredControl = mapKpaMeasuredControl * (1.0f - PRESSURE_CONTROL_FILTER_ALPHA) +  // Updates mapKpaMeasuredControl for the next controller pass.
      mapKpaMeasuredNow * PRESSURE_CONTROL_FILTER_ALPHA;  // Declares PRESSURE_CONTROL_FILTER_ALPHA for use by the controller.
    if(cfg.forceLinePsi >= 0.0f || cfg.forceNozzleDpPsi >= 0.0f){  // Checks this condition before allowing the following operation.
      linePsiFilt = linePsiNow;  // Updates linePsiFilt for the next controller pass.
      linePsiControl = linePsiNow;  // Updates linePsiControl for the next controller pass.
    }else{  // Starts the control block that follows this statement.
      linePsiFilt = linePsiFilt * (1.0f - PRESSURE_DISPLAY_FILTER_ALPHA) + linePsiNow * PRESSURE_DISPLAY_FILTER_ALPHA;  // Declares PRESSURE_DISPLAY_FILTER_ALPHA for use by the controller.
      linePsiControl = linePsiControl * (1.0f - PRESSURE_CONTROL_FILTER_ALPHA) + linePsiNow * PRESSURE_CONTROL_FILTER_ALPHA;  // Declares PRESSURE_CONTROL_FILTER_ALPHA for use by the controller.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.

  mapKpa = mapKpaFilt;  // Updates mapKpa for the next controller pass.
  linePsi = linePsiFilt;  // Updates linePsi for the next controller pass.
}  // Closes the current code block or declaration.

// Read and debounce the low-fluid switch, then apply its Test Section force.
//
// The physical input uses the configured active-high/active-low polarity. Force
// value 1 means force low-fluid, value 2 means force level OK, and value 0 uses
// the debounced hardware switch.
static bool updateFluidLevelInput(const RuntimeConfigSnapshot &cfg, uint32_t nowMs){  // Defines updateFluidLevelInput and starts its implementation block.
  // Reassert input ownership in case a peripheral or board support layer touched
  // the pad after setup. The pull-up wiring remains: grounded is level OK and an
  // open switch is low level.
  // Keep this explicit at the ESP-IDF layer as well as through Arduino pinMode.
  // GPIO27 is the only level-input authority; it must never be left in a stale
  // peripheral, output, or pull-down configuration after the common refactor.
  const gpio_num_t levelPin = (gpio_num_t)PIN_LEVEL_SWITCH;  // Declares levelPin for use by the controller.
  pinMode(PIN_LEVEL_SWITCH, INPUT_PULLUP);  // Sets or reads the related controller output pin.
  const esp_err_t directionResult = gpio_set_direction(levelPin, GPIO_MODE_INPUT);  // Declares directionResult for use by the controller.
  const esp_err_t pullResult = gpio_set_pull_mode(levelPin, GPIO_PULLUP_ONLY);  // Declares pullResult for use by the controller.
  const esp_err_t inputEnableResult = gpio_input_enable(levelPin);  // Declares inputEnableResult for use by the controller.
  levelPinDirectionResult = (int32_t)directionResult;  // Updates levelPinDirectionResult for the next controller pass.
  levelPinPullResult = (int32_t)pullResult;  // Updates levelPinPullResult for the next controller pass.
  levelPinInputEnableResult = (int32_t)inputEnableResult;  // Updates levelPinInputEnableResult for the next controller pass.
  levelInputReassertCount = levelInputReassertCount + 1U;  // Updates levelInputReassertCount for the next controller pass.
  if(directionResult != ESP_OK || pullResult != ESP_OK || inputEnableResult != ESP_OK){  // Checks this condition before allowing the following operation.
    levelInputConfigErrorCount = levelInputConfigErrorCount + 1U;  // Updates levelInputConfigErrorCount for the next controller pass.
  }  // Closes the current code block or declaration.
  const bool levelPinHigh = gpio_get_level(levelPin) != 0;  // Declares levelPinHigh for use by the controller.
  const bool levelLowRaw = level_active_high ? levelPinHigh : !levelPinHigh;  // Declares levelLowRaw for use by the controller.

  // Restart the stable-time timer whenever the raw electrical state changes.
  if(levelLowRaw != levelRawLast){  // Checks this condition before allowing the following operation.
    levelRawLast = levelLowRaw;  // Updates levelRawLast for the next controller pass.
    levelLastChangeMs = nowMs;  // Updates levelLastChangeMs for the next controller pass.
  }  // Closes the current code block or declaration.

  // Accept the new hardware state only after it remains unchanged for the saved
  // debounce interval.
  if(elapsedMs(levelLastChangeMs, nowMs) >= cfg.levelDebounceMs){  // Checks this condition before allowing the following operation.
    levelLowState = levelLowRaw;  // Updates levelLowState for the next controller pass.
  }  // Closes the current code block or declaration.

  bool levelLow = levelLowState;  // Declares levelLow for use by the controller.
  if(cfg.forceLevelMode == 1){  // Checks this condition before allowing the following operation.
    levelLow = true;  // Updates levelLow for the next controller pass.
  }else if(cfg.forceLevelMode == 2){  // Defines if and starts its implementation block.
    levelLow = false;  // Updates levelLow for the next controller pass.
  }  // Closes the current code block or declaration.
  return levelLow;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Guard MAP conversion settings loaded from preferences or received by the API.
// The public slope setting describes kPa across a five-volt sensor, so the final
// kPa-per-volt value is recalculated after validation.
void sanitizeMapCalibration(){  // Defines sanitizeMapCalibration and starts its implementation block.
  if(!isfinite(map_div_ratio) || map_div_ratio < 0.10f || map_div_ratio > 1.10f){  // Checks this condition before allowing the following operation.
    map_div_ratio = 0.66f;  // Updates map_div_ratio for the next controller pass.
  }  // Closes the current code block or declaration.
  if(!isfinite(map_kpa_linear_hpt) || map_kpa_linear_hpt < 50.0f || map_kpa_linear_hpt > 800.0f){  // Checks this condition before allowing the following operation.
    map_kpa_linear_hpt = 312.5f;  // Updates map_kpa_linear_hpt for the next controller pass.
  }  // Closes the current code block or declaration.
  if(!isfinite(map_kpa_offset_hpt) || map_kpa_offset_hpt < -200.0f || map_kpa_offset_hpt > 200.0f){  // Checks this condition before allowing the following operation.
    map_kpa_offset_hpt = -11.25f;  // Updates map_kpa_offset_hpt for the next controller pass.
  }  // Closes the current code block or declaration.
  map_kpa_per_v = map_kpa_linear_hpt / 5.0f;  // Updates map_kpa_per_v for the next controller pass.
}  // Closes the current code block or declaration.

// Guard line pressure sensor endpoints, then derive its straight-line PSI
// conversion. The default generic stainless 300 PSI sensor is 0.5 to 4.5 volts.
void sanitizeLineCalibration(){  // Defines sanitizeLineCalibration and starts its implementation block.
  if(!isfinite(line_div_ratio) || line_div_ratio < 0.10f || line_div_ratio > 1.10f){  // Checks this condition before allowing the following operation.
    line_div_ratio = 0.66f;  // Updates line_div_ratio for the next controller pass.
  }  // Closes the current code block or declaration.
  if(!isfinite(line_low_volts) || !isfinite(line_high_volts) || line_high_volts <= line_low_volts + 0.01f){  // Checks this condition before allowing the following operation.
    line_low_volts = 0.5f;  // Updates line_low_volts for the next controller pass.
    line_high_volts = 4.5f;  // Updates line_high_volts for the next controller pass.
  }  // Closes the current code block or declaration.
  if(!isfinite(line_low_psi) || !isfinite(line_high_psi) || line_high_psi <= line_low_psi){  // Checks this condition before allowing the following operation.
    line_low_psi = 0.0f;  // Updates line_low_psi for the next controller pass.
    line_high_psi = 300.0f;  // Updates line_high_psi for the next controller pass.
  }  // Closes the current code block or declaration.
  line_psi_per_v = (line_high_psi - line_low_psi) / (line_high_volts - line_low_volts);  // Updates line_psi_per_v for the next controller pass.
  line_psi_offset = line_low_psi - line_psi_per_v * line_low_volts;  // Declares line_low_volts for use by the controller.
}  // Closes the current code block or declaration.

// Guard shared straight-line correction for board-level ADC error. This trim is
// intentionally common to both pressure channels; individual sensor calibration
// remains in the MAP and line pressure settings above.
void sanitizeAdcInputCalibration(){  // Defines sanitizeAdcInputCalibration and starts its implementation block.
  if(!isfinite(adc_input_gain) || adc_input_gain < 0.80f || adc_input_gain > 1.20f){  // Checks this condition before allowing the following operation.
    adc_input_gain = 1.0000f;  // Updates adc_input_gain for the next controller pass.
  }  // Closes the current code block or declaration.
  if(!isfinite(adc_input_offset_v) || adc_input_offset_v < -0.50f || adc_input_offset_v > 0.50f){  // Checks this condition before allowing the following operation.
    adc_input_offset_v = 0.000f;  // Updates adc_input_offset_v for the next controller pass.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Copy the shared ADC curve outputs while holding the short cross-core lock.
// A caller therefore receives one coherent curve rather than half old points and
// half newly saved points.
void copyAdcCurveOutSnapshot(float *dest){  // Defines copyAdcCurveOutSnapshot and starts its implementation block.
  portENTER_CRITICAL(&adcCurveMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  memcpy(dest, adc_curve_out_v, sizeof(float) * ADC_CURVE_PTS);  // Calls memcpy to perform this controller operation.
  portEXIT_CRITICAL(&adcCurveMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
}  // Closes the current code block or declaration.

// Replace all ADC curve outputs under the same lock used by readers.
void commitAdcCurveOutSnapshot(const float *src){  // Defines commitAdcCurveOutSnapshot and starts its implementation block.
  portENTER_CRITICAL(&adcCurveMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  memcpy(adc_curve_out_v, src, sizeof(float) * ADC_CURVE_PTS);  // Calls memcpy to perform this controller operation.
  portEXIT_CRITICAL(&adcCurveMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
}  // Closes the current code block or declaration.

// Sanitize a caller-owned curve before committing it. Endpoints stay locked at
// zero and full ADC reference. Interior points are finite, in range, and
// non-decreasing so piecewise interpolation cannot reverse direction.
void sanitizeAdcCurveBuffer(float *values){  // Defines sanitizeAdcCurveBuffer and starts its implementation block.
  values[0] = 0.0f;  // Stores the calculated value for the next controller pass.
  values[ADC_CURVE_PTS - 1] = ADC_VREF;  // Stores the calculated value for the next controller pass.
  for(uint8_t i = 1; i < (ADC_CURVE_PTS - 1); ++i){  // Repeats the following work while this loop condition allows it.
    if(!isfinite(values[i])){  // Checks this condition before allowing the following operation.
      values[i] = adc_curve_in_v[i];  // Stores the calculated value for the next controller pass.
    }  // Closes the current code block or declaration.
    values[i] = clampf(values[i], 0.0f, ADC_VREF);  // Stores the calculated value for the next controller pass.
  }  // Closes the current code block or declaration.
  for(uint8_t i = 1; i < ADC_CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    if(values[i] < values[i - 1]){  // Checks this condition before allowing the following operation.
      values[i] = values[i - 1];  // Stores the calculated value for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Restore identity mapping: every curve output equals its fixed input breakpoint.
void resetAdcCurveCalibration(){  // Defines resetAdcCurveCalibration and starts its implementation block.
  float values[ADC_CURVE_PTS];  // Declares values for use by the controller.
  for(uint8_t i = 0; i < ADC_CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    values[i] = adc_curve_in_v[i];  // Stores the calculated value for the next controller pass.
  }  // Closes the current code block or declaration.
  commitAdcCurveOutSnapshot(values);  // Calls commitAdcCurveOutSnapshot to perform this controller operation.
}  // Closes the current code block or declaration.

// Revalidate the currently stored curve as one coherent snapshot.
void sanitizeAdcCurveCalibration(){  // Defines sanitizeAdcCurveCalibration and starts its implementation block.
  float values[ADC_CURVE_PTS];  // Declares values for use by the controller.
  copyAdcCurveOutSnapshot(values);  // Calls copyAdcCurveOutSnapshot to perform this controller operation.
  sanitizeAdcCurveBuffer(values);  // Calls sanitizeAdcCurveBuffer to perform this controller operation.
  commitAdcCurveOutSnapshot(values);  // Calls commitAdcCurveOutSnapshot to perform this controller operation.
}  // Closes the current code block or declaration.

// Apply piecewise linear correction to one already gain/offset-trimmed ADC-pin
// voltage. The fixed input breakpoints select a segment; the saved output points
// define the corrected voltage along that segment.
float applyAdcCurveCorrection(float pinVolts){  // Defines applyAdcCurveCorrection and starts its implementation block.
  if(!isfinite(pinVolts)) return 0.0f;  // Checks this condition before allowing the following operation.

  const float v = clampf(pinVolts, 0.0f, ADC_VREF);  // Declares v for use by the controller.
  float localCurve[ADC_CURVE_PTS];  // Declares localCurve for use by the controller.
  copyAdcCurveOutSnapshot(localCurve);  // Calls copyAdcCurveOutSnapshot to perform this controller operation.

  // Handle both endpoints before walking the interior segments.
  if(v <= adc_curve_in_v[0]) return localCurve[0];  // Checks this condition before allowing the following operation.
  if(v >= adc_curve_in_v[ADC_CURVE_PTS - 1]) return localCurve[ADC_CURVE_PTS - 1];  // Checks this condition before allowing the following operation.

  for(uint8_t i = 0; i < (ADC_CURVE_PTS - 1); ++i){  // Repeats the following work while this loop condition allows it.
    const float x0 = adc_curve_in_v[i];  // Declares x0 for use by the controller.
    const float x1 = adc_curve_in_v[i + 1];  // Declares x1 for use by the controller.
    if(v <= x1){  // Checks this condition before allowing the following operation.
      const float y0 = localCurve[i];  // Declares y0 for use by the controller.
      const float y1 = localCurve[i + 1];  // Declares y1 for use by the controller.
      if((x1 - x0) <= 0.0f) return y1;  // Checks this condition before allowing the following operation.
      const float t = (v - x0) / (x1 - x0);  // Declares t for use by the controller.
      return y0 + ((y1 - y0) * t);  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.

  // Sanitization makes this fallback unlikely, but keep the result bounded if a
  // caller reaches the end because of floating-point edge behavior.
  return localCurve[ADC_CURVE_PTS - 1];  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Capture ambient absolute pressure from the MAP sensor once during boot.
//
// The engine should be stopped and the manifold near atmosphere. Twelve samples
// are accepted only inside an 80-to-110-kPa ambient window. At least eight valid
// samples with no more than 2 kPa spread are required. The median resists one
// noisy reading; a weak or moving sample set falls back to standard atmosphere.
static void captureBaroReferenceAtBoot(){  // Defines captureBaroReferenceAtBoot and starts its implementation block.
  const uint8_t sampleCount = 12;  // Declares sampleCount for use by the controller.
  const uint8_t minValidSamples = 8;  // Declares minValidSamples for use by the controller.
  const float minValidKpa = 80.0f;  // Declares minValidKpa for use by the controller.
  const float maxValidKpa = 110.0f;  // Declares maxValidKpa for use by the controller.
  const float maxAllowedSpreadKpa = 2.0f;  // Declares maxAllowedSpreadKpa for use by the controller.

  float validSamplesKpa[sampleCount];  // Declares validSamplesKpa for use by the controller.
  uint8_t validCount = 0;  // Declares validCount for use by the controller.
  float minSeenKpa = 9999.0f;  // Declares minSeenKpa for use by the controller.
  float maxSeenKpa = -9999.0f;  // Declares maxSeenKpa for use by the controller.
  baroCaptureUsedFallback = false;  // Updates baroCaptureUsedFallback for the next controller pass.

  // Run each sample through the same ADC, divider, and MAP conversion used by
  // normal operation. Test Section value forces are intentionally not involved.
  for(uint8_t i = 0; i < sampleCount; ++i){  // Repeats the following work while this loop condition allows it.
    const float mapV_adc_raw = adcVolts(PIN_ADC_MAP);  // Declares mapV_adc_raw for use by the controller.
    const float mapV_adc_linear = (mapV_adc_raw * adc_input_gain) + adc_input_offset_v;  // Declares mapV_adc_linear for use by the controller.
    const float mapV_adc = applyAdcCurveCorrection(mapV_adc_linear);  // Declares mapV_adc for use by the controller.
    const float mapV_sens = (map_div_ratio > 0.01f) ? (mapV_adc / map_div_ratio) : 0.0f;  // Declares mapV_sens for use by the controller.
    const float mapKpaNow = (map_kpa_per_v * mapV_sens) + map_kpa_offset_hpt;  // Declares mapKpaNow for use by the controller.

    if(isfinite(mapKpaNow) && mapKpaNow >= minValidKpa && mapKpaNow <= maxValidKpa){  // Checks this condition before allowing the following operation.
      validSamplesKpa[validCount] = mapKpaNow;  // Stores the calculated value for the next controller pass.
      if(mapKpaNow < minSeenKpa) minSeenKpa = mapKpaNow;  // Checks this condition before allowing the following operation.
      if(mapKpaNow > maxSeenKpa) maxSeenKpa = mapKpaNow;  // Checks this condition before allowing the following operation.
      validCount++;  // Continues the expression from the preceding line.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.

  baroCaptureValidSamples = validCount;  // Updates baroCaptureValidSamples for the next controller pass.
  const float spreadKpa = (validCount > 0) ? (maxSeenKpa - minSeenKpa) : 9999.0f;  // Declares spreadKpa for use by the controller.
  if(validCount < minValidSamples || spreadKpa > maxAllowedSpreadKpa){  // Checks this condition before allowing the following operation.
    baroCaptureUsedFallback = true;  // Updates baroCaptureUsedFallback for the next controller pass.
  }  // Closes the current code block or declaration.

  // Standard atmosphere is the defined fallback when boot capture is invalid.
  float capturedKpa = 101.325f;  // Declares capturedKpa for use by the controller.
  if(!baroCaptureUsedFallback){  // Checks this condition before allowing the following operation.
    // Sort the small valid sample array in place, then select its median.
    for(uint8_t i = 1; i < validCount; ++i){  // Repeats the following work while this loop condition allows it.
      const float key = validSamplesKpa[i];  // Declares key for use by the controller.
      int8_t j = (int8_t)i - 1;  // Declares j for use by the controller.
      while(j >= 0 && validSamplesKpa[j] > key){  // Repeats the following work while this loop condition allows it.
        validSamplesKpa[j + 1] = validSamplesKpa[j];  // Stores the calculated value for the next controller pass.
        --j;  // Continues the expression from the preceding line.
      }  // Closes the current code block or declaration.
      validSamplesKpa[j + 1] = key;  // Stores the calculated value for the next controller pass.
    }  // Closes the current code block or declaration.
    if((validCount & 1U) != 0U){  // Checks this condition before allowing the following operation.
      capturedKpa = validSamplesKpa[validCount / 2];  // Updates capturedKpa for the next controller pass.
    }else{  // Starts the control block that follows this statement.
      const uint8_t upperIndex = validCount / 2;  // Declares upperIndex for use by the controller.
      capturedKpa = (validSamplesKpa[upperIndex - 1] + validSamplesKpa[upperIndex]) * 0.5f;  // Updates capturedKpa for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.

  // Store both pressure units once so later control passes do not recalculate the
  // boot reference. The Test Section override does not overwrite these values.
  capturedKpa = clampf(capturedKpa, minValidKpa, maxValidKpa);  // Updates capturedKpa for the next controller pass.
  baroKpa = capturedKpa;  // Updates baroKpa for the next controller pass.
  baroPsi = baroKpa * 0.1450377377f;  // Updates baroPsi for the next controller pass.

  if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print the barometric capture detail only for specialty diagnostics.
    Serial.printf("[BARO] Boot capture: %.2f kPa abs (%.2f psia) | valid=%u/%u | spread=%.2f kPa | fallback=%s\n",  // Writes the diagnostic message used to understand this controller step.
      (double)baroKpa, (double)baroPsi,  // Continues the expression or argument list from the preceding line.
      (unsigned)baroCaptureValidSamples, (unsigned)sampleCount, (double)spreadKpa,  // Continues the expression or argument list from the preceding line.
      baroCaptureUsedFallback ? "YES" : "NO");  // Continues the expression from the preceding line.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.
