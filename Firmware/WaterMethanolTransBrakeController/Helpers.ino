// Shared GPIO, timing, and settings helpers.

#include <string.h>  // Include the byte-copy routine used to copy calibration arrays elsewhere in the sketch.

// Direct digital pin command.
static inline void gpioFast(int pin, bool v){  // Set the selected digital pin from a Boolean command using the ESP32 driver.
  gpio_set_level((gpio_num_t)pin, v ? 1 : 0);  // Request HIGH for true or LOW for false; this write does not measure the connected load.
}  // Finish the direct GPIO write helper.
// Floating-point limits.
static inline float clampf(float x, float lo, float hi){  // Return x limited to the caller's lower and upper bounds, using the same units as x.
  if(x < lo) return lo;  // Replace values below the lower bound with that bound.
  if(x > hi) return hi;  // Replace values above the upper bound with that bound.
  return x;  // Keep the original value when neither bound is exceeded.
}  // Finish the floating-point limit helper.
// Elapsed time.
static inline uint32_t elapsedMs(uint32_t startMs, uint32_t nowMs){  // Calculate the interval between two millisecond timestamps.
  return nowMs - startMs;  // Unsigned subtraction keeps the elapsed interval valid across the 32-bit timer rollover.
}  // Finish the elapsed-time helper.
// Coherent runtime settings.
void copyRuntimeConfigSnapshot(RuntimeConfigSnapshot &cfg){  // Fill the caller's settings copy so one control pass uses a consistent configuration.
  portENTER_CRITICAL(&runtimeConfigMux);  // Lock shared settings briefly so a web update cannot split this copy between old and new values.
  cfg.adcInputGain = adc_input_gain;  // Copy the shared ADC voltage gain multiplier.
  cfg.adcInputOffsetV = adc_input_offset_v;  // Copy the shared ADC voltage offset in volts.
  cfg.mapDivRatio = map_div_ratio;  // Copy the MAP divider ratio used to recover sensor-side voltage.
  cfg.lineDivRatio = line_div_ratio;  // Copy the line-pressure divider ratio used to recover sensor-side voltage.
  cfg.mapKpaPerV = map_kpa_per_v;  // Copy the MAP conversion slope in absolute kPa per sensor volt.
  cfg.mapKpaOffsetHpt = map_kpa_offset_hpt;  // Copy the MAP conversion offset in absolute kPa.
  cfg.linePsiPerV = line_psi_per_v;  // Copy the line-pressure conversion slope in psi per sensor volt.
  cfg.linePsiOffset = line_psi_offset;  // Copy the line-pressure conversion offset in psi.
  cfg.lineMinPsi = min(line_low_psi, line_high_psi);  // Store the smaller pressure endpoint as the lower line-pressure bound in psi.
  cfg.lineMaxPsi = max(line_low_psi, line_high_psi);  // Store the larger pressure endpoint as the upper line-pressure bound in psi.
  cfg.lineLowVolts = line_low_volts;  // Copy the line sensor's low voltage calibration endpoint.
  cfg.lineHighVolts = line_high_volts;  // Copy the line sensor's high voltage calibration endpoint.
  cfg.levelDebounceMs = level_debounce_ms;  // Copy how long the level input must remain stable, in milliseconds.
  cfg.forceLevelMode = force_level_mode;  // Copy the level override selector: 0 uses the switch, 1 forces low fluid, and 2 forces OK.
  cfg.forceMapKpa = force_map_kpa;  // Copy the forced MAP value in absolute kPa; a negative value disables this force.
  cfg.forceLinePsi = force_line_psi;  // Copy the forced line pressure in psi; a negative value disables this force.
  cfg.forceNozzleDpPsi = force_nozzle_dp_psi;  // Copy the forced Nozzle Differential Pressure in psi; a negative value disables this force.
  cfg.forceBaroKpa = force_baro_kpa;  // Copy the temporary barometric reference in absolute kPa; negative selects boot capture.
  cfg.forceSolenoidMode = force_solenoid_mode;  // Copy the independent Snow solenoid override: 0 automatic, 1 closed, and 2 open.
  cfg.targetClampPct = target_clamp_pct;  // Copy the maximum automatic flow-target percentage allowed by the user.
  cfg.sprayResponseBypass = spray_response_bypass;  // Copy whether the automatic spray-response gate and monitor are bypassed.
  cfg.pressureReadyTimeoutMs = pressure_ready_timeout_ms;  // Copy the allowed pressure-build response time in milliseconds.
  cfg.sprayEnableLineTargetPsi = spray_enable_line_target_psi;  // Copy the line-pressure threshold in psi needed to qualify normal spray-ready.
  cfg.lowLevelSafetyBypass = low_level_safety_bypass;  // Copy whether automatic low-level safety is bypassed.
  cfg.nozzleDeliveryBypass = nozzle_delivery_bypass;  // Copy whether the automatic nozzle-delivery safety path is bypassed.
  cfg.mapSensorMonitorBypass = map_sensor_monitor_bypass;  // Copy whether the MAP electrical safety path is bypassed; raw faults remain reportable.
  cfg.lineSensorMonitorBypass = line_sensor_monitor_bypass;  // Copy whether the line-pressure electrical safety path is bypassed.
  cfg.sensorFaultSafetyBypass = sensor_fault_safety_bypass;  // Copy the combined sensor-safety bypass, including its critical MAP indication override.
  cfg.degradedLinearSprayMode = degraded_linear_spray_mode;  // Copy the current Degraded Linear Spray Mode selection from RAM.
  cfg.nozzleRestrictionMonitorBypass = nozzle_restriction_monitor_bypass;  // Copy whether the automatic suspected-restriction warning is bypassed.
  cfg.forceBoostCut = force_boost_cut;  // Copy the manual boost-cut trigger.
  cfg.forceTimingCut = force_timing_cut;  // Copy the manual timing-cut trigger.
  cfg.forceNozzleDeliveryFault = force_nozzle_delivery_fault;  // Copy the manual nozzle-delivery fault trigger.
  cfg.forceSprayResponseFault = force_spray_response_fault;  // Copy the manual spray-response fault trigger.
  cfg.forceNozzleRestrictionWarning = force_nozzle_restriction_warning;  // Copy the manual restriction warning, which is diagnostic only.
  cfg.forceMapSensorElectricalFault = force_map_sensor_electrical_fault;  // Copy the manual MAP electrical-fault trigger.
  cfg.forceLineSensorElectricalFault = force_line_sensor_electrical_fault;  // Copy the manual line-pressure electrical-fault trigger.
  cfg.timingCutAutoClearMs = timing_cut_auto_clear_ms;  // Copy the timing-cut auto-clear interval in milliseconds.
  cfg.forcePumpMode = force_pump_mode;  // Copy the independent pump override: 0 automatic, 1 off, and 2 on for the relay.
  cfg.nozzleRatedGphAt100Psi = nozzle_rated_gph_at_100psi;  // Copy the nozzle's water-flow rating in US gallons per hour at 100 psi differential pressure.
  cfg.methanolPctVol = methanol_pct_vol;  // Copy methanol percentage by volume for mixture-density modelling.
  cfg.tbPwmHz = tb_pwm_hz;  // Copy the trans-brake bump PWM frequency in hertz.
  cfg.tbDutyPct = tb_duty_pct;  // Copy the trans-brake bump duty percentage.
  cfg.tbBumpTimeMs = tb_bump_time_ms;  // Copy the trans-brake bump duration in milliseconds.
  cfg.tbBrakeDebounceMs = tb_brake_debounce_ms;  // Copy the brake-input stable-time requirement in milliseconds.
  cfg.tbRampEnabled = tb_ramp_enabled;  // Copy whether the trans-brake bump ramp is enabled.
  cfg.tbRampTimeMs = tb_ramp_time_ms;  // Copy the trans-brake ramp duration in milliseconds.
  cfg.tbMode = tb_mode;  // Copy the selected trans-brake operating mode.
  cfg.tbSafetyMaxOnMs = tb_safety_max_on_ms;  // Copy the trans-brake maximum-on safety interval in milliseconds.
  cfg.forceTbBrakeMode = force_tb_brake_mode;  // Copy the Test override selector for the brake input.
  cfg.forceTbBumpMode = force_tb_bump_mode;  // Copy the Test override selector for the bump input.
  cfg.forceTbArmMode = force_tb_arm_mode;  // Copy the Test override selector for the arm input.
  cfg.forceTbModeOverride = force_tb_mode_override;  // Copy the Test override selector for trans-brake operating mode.
  cfg.forceTbOutputMode = force_tb_output_mode;  // Copy the Test override selector for the main trans-brake output.
  cfg.forceTbDutyPct = force_tb_duty_pct;  // Copy the duty percentage used by a forced trans-brake output.
  cfg.tbSessionArmed = tb_session_armed;  // Copy whether this runtime session has been armed for trans-brake use.
  cfg.serialDebugEnable = serial_debug_enable;  // Copy whether optional serial diagnostics are enabled.
  cfg.serialStatusPeriodMs = serial_status_period_ms;  // Copy the recurring serial-status interval in milliseconds.
  cfg.deliveryFaultDelayMs = delivery_fault_delay_ms;  // Copy the normal delivery-shortfall confirmation delay in milliseconds.
  cfg.nozzleMonitorArmTargetPct = nozzle_monitor_arm_target_pct;  // Copy the automatic target percentage above which the delivery monitor may arm.
  cfg.nozzleMonitorSettleMs = nozzle_monitor_settle_ms;  // Copy the delivery monitor's settling interval in milliseconds.
  portEXIT_CRITICAL(&runtimeConfigMux);  // Release the settings lock after the complete snapshot has been copied.
}  // Finish the coherent settings-copy helper.
// Diagnostic state labels.
static const char* modeName(Mode m){  // Convert a safety-mode value into its existing display label.
  switch(m){  // Select the text matching the supplied safety mode.
    case MODE_IAT_CUT: return "Timing Cut";  // Describe the timing-cut mode using its maintained label.
    default: return "Normal";  // Use the normal-mode label for all other mode values.
  }  // Finish selecting the safety-mode label.
}  // Finish the safety-mode naming helper.
static const char* nozzlePressureStateName(uint8_t s){  // Convert a Nozzle Differential Pressure monitor state into its diagnostic label.
  switch((NozzlePressureMonitorState)s){  // Interpret the supplied byte as a monitor state before selecting its label.
    case NOZZLE_PRESSURE_STATE_ARMED: return "ARMED";  // Label the state where the nozzle-delivery monitor is armed.
    case NOZZLE_PRESSURE_STATE_PENDING: return "PENDING";  // Label the state where a potential delivery shortfall is being timed.
    case NOZZLE_PRESSURE_STATE_TIMING_CUT: return "TIMING_CUT";  // Label the monitor's timing-cut state.
    case NOZZLE_PRESSURE_STATE_BOOST_CUT_RETENTION: return "BOOST_CUT_RETENTION";  // Label the state retaining boost cut after a delivery fault.
    case NOZZLE_PRESSURE_STATE_OVERRIDE: return "OVERRIDE";  // Label the monitor override state.
    default: return "IDLE";  // Use the idle label for any other state value.
  }  // Finish selecting the nozzle-monitor label.
}  // Finish the nozzle-monitor naming helper.
