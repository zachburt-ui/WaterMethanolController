// Persistence.
// This file handles saving and loading configuration from flash.
// The ESP32 Preferences library stores key and value pairs in non volatile memory.

// Build tag used to detect a newly flashed firmware image.
// This value changes on each compile because it uses compile date and time macros.
// When the tag changes, compatible saved settings remain in place.
// Changed shipping defaults use their own one-time migration keys below.
static String firmwareBuildTag(){  // Defines firmwareBuildTag and starts its implementation block.
  return String(FIRMWARE_VERSION);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

static void normalizeFaultHistoryTextInto(const char* src, char* dst, size_t dstLen){  // Defines normalizeFaultHistoryTextInto and starts its implementation block.
  if(dstLen == 0) return;  // Checks this condition before allowing the following operation.
  if(src == nullptr){  // Checks this condition before allowing the following operation.
    strncpy(dst, "None", dstLen - 1);  // Calls strncpy to perform this controller operation.
    dst[dstLen - 1] = '\0';  // Stores the calculated value for the next controller pass.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  while(*src != '\0' && (unsigned char)(*src) <= 32){  // Repeats the following work while this loop condition allows it.
    ++src;  // Continues the expression from the preceding line.
  }  // Closes the current code block or declaration.
  size_t len = strlen(src);  // Declares len for use by the controller.
  while(len > 0 && (unsigned char)src[len - 1] <= 32){  // Repeats the following work while this loop condition allows it.
    --len;  // Continues the expression from the preceding line.
  }  // Closes the current code block or declaration.
  if(len == 0 || (len == 4 && strncmp(src, "None", 4) == 0)){  // Checks this condition before allowing the following operation.
    strncpy(dst, "None", dstLen - 1);  // Calls strncpy to perform this controller operation.
    dst[dstLen - 1] = '\0';  // Stores the calculated value for the next controller pass.
    return;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.
  const size_t copyLen = min(len, dstLen - 1);  // Declares copyLen for use by the controller.
  memcpy(dst, src, copyLen);  // Calls memcpy to perform this controller operation.
  dst[copyLen] = '\0';  // Stores the calculated value for the next controller pass.
}  // Closes the current code block or declaration.

// Return a normalized snapshot of fault history for cross-core readers and persistence writers.
static String faultHistorySnapshot(){  // Defines faultHistorySnapshot and starts its implementation block.
  char snapshotText[FAULT_HISTORY_TEXT_LEN];  // Declares snapshotText for use by the controller.
  portENTER_CRITICAL(&faultHistoryMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  memcpy(snapshotText, fault_history_text, sizeof(snapshotText));  // Calls memcpy to perform this controller operation.
  portEXIT_CRITICAL(&faultHistoryMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  return String(snapshotText);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Persist fault history immediately when a new active reason appears.
// This keeps last-known fault context visible after reboot without persisting active latches.
void persistFaultHistory(){  // Defines persistFaultHistory and starts its implementation block.
  const String snapshot = faultHistorySnapshot();  // Declares snapshot for use by the controller.
  Preferences historyPrefs;  // Handles the related saved-setting, network, or web-interface operation.
  historyPrefs.begin("methctl", false);  // Calls begin to perform this controller operation.
  historyPrefs.putString("fault_hist", snapshot);  // Calls putString to perform this controller operation.
  historyPrefs.end();  // Calls end to perform this controller operation.
}  // Closes the current code block or declaration.

// Persist fault history only when a new runtime reason has marked it dirty.
// This keeps flash writes out of the real-time control path.
void persistFaultHistoryIfDirty(){  // Defines persistFaultHistoryIfDirty and starts its implementation block.
  char snapshotText[FAULT_HISTORY_TEXT_LEN] = "None";  // Declares snapshotText for use by the controller.
  bool shouldPersist = false;  // Declares shouldPersist for use by the controller.
  portENTER_CRITICAL(&faultHistoryMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  if(faultHistoryDirty){  // Checks this condition before allowing the following operation.
    memcpy(snapshotText, fault_history_text, sizeof(snapshotText));  // Calls memcpy to perform this controller operation.
    faultHistoryDirty = false;  // Updates faultHistoryDirty for the next controller pass.
    shouldPersist = true;  // Updates shouldPersist for the next controller pass.
  }  // Closes the current code block or declaration.
  portEXIT_CRITICAL(&faultHistoryMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  if(!shouldPersist) return;  // Checks this condition before allowing the following operation.
  Preferences historyPrefs;  // Handles the related saved-setting, network, or web-interface operation.
  historyPrefs.begin("methctl", false);  // Calls begin to perform this controller operation.
  historyPrefs.putString("fault_hist", String(snapshotText));  // Calls putString to perform this controller operation.
  historyPrefs.end();  // Calls end to perform this controller operation.
}  // Closes the current code block or declaration.



// Record one new fault-history reason immediately from the runtime fault path.
// This keeps history tied to real controller events instead of user-interface polling.
void recordFaultHistory(const char* reason){  // Defines recordFaultHistory and starts its implementation block.
  if(reason == nullptr) return;  // Checks this condition before allowing the following operation.
  char newFaultHistory[FAULT_HISTORY_TEXT_LEN];  // Declares newFaultHistory for use by the controller.
  normalizeFaultHistoryTextInto(reason, newFaultHistory, sizeof(newFaultHistory));  // Calls normalizeFaultHistoryTextInto to perform this controller operation.
  if(strcmp(newFaultHistory, "None") == 0) return;  // Checks this condition before allowing the following operation.
  bool changed = false;  // Declares changed for use by the controller.
  portENTER_CRITICAL(&faultHistoryMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  if(strcmp(fault_history_text, newFaultHistory) != 0){  // Checks this condition before allowing the following operation.
    memcpy(fault_history_text, newFaultHistory, sizeof(fault_history_text));  // Calls memcpy to perform this controller operation.
    faultHistoryDirty = true;  // Updates faultHistoryDirty for the next controller pass.
    changed = true;  // Updates changed for the next controller pass.
  }  // Closes the current code block or declaration.
  portEXIT_CRITICAL(&faultHistoryMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  if(!changed) return;  // Checks this condition before allowing the following operation.
}  // Closes the current code block or declaration.

// Persist only accepted-event learning, outside the real-time task and outside active spraying.
void persistPumpTrimsIfDirty(bool beforeReboot){
  // Relay operation neither updates nor erases the saved PWM learning table.
  (void)beforeReboot;  // Retain the existing caller interface without issuing any NVS writes.
}  // End accepted-event trim persistence.

// Load settings from flash.
// If a key does not exist yet, the current global value is used as a default.
static void loadPrefs(){  // Defines loadPrefs and starts its implementation block.
  // One namespace holds ordinary settings, migration markers, the explicitly
  // saved Test snapshot, and informational Fault History.
  prefs.begin("methctl", false);  // Open preference namespace used by this controller.
  if(prefs.getBool("factory_reset", false)){  // Consume a deliberately confirmed reset before loading any old settings or starting control tasks.
    if(!prefs.clear()){  // Erase all controller keys together; never load stale forces after a failed factory reset.
      prefs.end();  // Release the namespace while remaining in the already safe startup state.
      while(true) delay(1000);  // Keep outputs in their safe boot states; power-cycle and service flash rather than run partially reset settings.
    }  // End failed factory-reset containment.
  }  // All absent keys now use their firmware defaults, including Wi-Fi, calibration and saved Test controls.
  const String currentBuildTag = firmwareBuildTag();  // Build identifier for the firmware currently running on the controller.
  const String storedBuildTag = prefs.getString("fw_build", "");  // Last build identifier that stored preferences were created under.
  if(storedBuildTag != currentBuildTag){  // Checks this condition before allowing the following operation.
    // Preserve compatible settings. New keys use their current firmware defaults when absent.
    prefs.putString("fw_build", currentBuildTag);  // Handles the related saved-setting, network, or web-interface operation.
    if(serial_debug_enable){  // Checks this condition before allowing the following operation.
      Serial.printf("[PREF] New firmware build detected. Migrating compatible settings into: %s\n", currentBuildTag.c_str());  // Writes the diagnostic message used to understand this controller step.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  // Restore Analog Front-End And Sensor Calibration.
  map_div_ratio  = prefs.getFloat("map_div",  map_div_ratio);  // Restore manifold sensor divider ratio.
  line_div_ratio = prefs.getFloat("line_div", line_div_ratio);  // Restore line sensor divider ratio.
  // Restore shared ADC input gain and offset correction.
  adc_input_gain = prefs.getFloat("adc_ag", adc_input_gain);  // Handles the related saved-setting, network, or web-interface operation.
  adc_input_offset_v = prefs.getFloat("adc_ao", adc_input_offset_v);  // Handles the related saved-setting, network, or web-interface operation.
  // Restore shared ADC curve midpoint values (endpoints are fixed and sanitized).
  for(uint8_t i = 0; i < ADC_CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    const String key = String("adc_c") + String(i);  // Declares key for use by the controller.
    adc_curve_out_v[i] = prefs.getFloat(key.c_str(), adc_curve_out_v[i]);  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  wifiSsid = prefs.getString("ap_ssid", wifiSsid);  // Restore access point network name.
  wifiPass = prefs.getString("ap_pass", wifiPass);  // Restore optional access point password.
  if(wifiPass.length() > 0 && wifiPass.length() < 8) wifiPass = "";  // Invalid short saved passwords fall back to open AP instead of carrying a bad protected-AP config forward.
  wifiUsePassword = wifiPass.length() >= 8;  // Blank keeps AP open; valid saved password protects it.
  mdnsHost = prefs.getString("mdns", mdnsHost);  // Restore mDNS host name.
  wifi_mode = (uint8_t)prefs.getUChar("wifi_mode", wifi_mode);  // Restore wireless mode selection.
  if(wifi_mode > 1U){  // Checks this condition before allowing the following operation.
    wifi_mode = 1U;  // Legacy AP+STA settings now migrate to STA-only.
  }  // Closes the current code block or declaration.
  sta_ssid = prefs.getString("sta_ssid", sta_ssid);  // Restore station network name.
  sta_pass = prefs.getString("sta_pass", sta_pass);  // Restore station password.
  // Owner-requested v4.1.3 Wi-Fi provisioning: changing defaults alone cannot replace saved credentials.
  // Apply once, preserve unrelated settings, and allow later UI Wi-Fi edits to survive subsequent boots.
  if(!prefs.getBool("wifi413", false)){  // Run this release's requested network update only until it is saved successfully.
    sta_ssid = FW_STA_SSID;  // Select the owner-supplied station network from the firmware preset.
    sta_pass = FW_STA_PASS;  // Select the matching password without printing it to diagnostics.
    wifi_mode = 1U;  // Join the supplied network in station-only mode.
    const bool ssidSaved = prefs.putString("sta_ssid", sta_ssid) == sta_ssid.length();  // Confirm the new network name was persisted.
    const bool passSaved = prefs.putString("sta_pass", sta_pass) == sta_pass.length();  // Confirm the new password was persisted.
    const bool modeSaved = prefs.putUChar("wifi_mode", wifi_mode) == sizeof(wifi_mode);  // Confirm station mode was persisted.
    if(ssidSaved && passSaved && modeSaved) prefs.putBool("wifi413", true);  // Mark completion only after all three requested settings are saved.
  }  // End the one-time owner-requested Wi-Fi update.
  String staSsidCheck = sta_ssid;  // Declares staSsidCheck for use by the controller.
  staSsidCheck.trim();  // Calls trim to perform this controller operation.
  const bool invalidStaOnlyConfig = wifi_mode == 1U &&  // Declares invalidStaOnlyConfig for use by the controller.
    (staSsidCheck.length() == 0U || sta_ssid.length() > 32U || sta_pass.length() > 64U);  // Continues the expression or argument list from the preceding line.
  if(invalidStaOnlyConfig){  // Checks this condition before allowing the following operation.
    // STA-only cannot provide first connection with unusable saved credentials, so restore the maintained firmware preset.
    sta_ssid = FW_STA_SSID;  // Updates sta_ssid for the next controller pass.
    sta_pass = FW_STA_PASS;  // Updates sta_pass for the next controller pass.
    prefs.putString("sta_ssid", sta_ssid);  // Handles the related saved-setting, network, or web-interface operation.
    prefs.putString("sta_pass", sta_pass);  // Handles the related saved-setting, network, or web-interface operation.
    Serial.printf("[PREF] Invalid STA-only saved configuration; restored firmware preset SSID=%s password=%s\n",  // Writes the diagnostic message used to understand this controller step.
      sta_ssid.c_str(), sta_pass.length() > 0 ? "set" : "blank");  // Calls c_str to perform this controller operation.
  }  // Closes the current code block or declaration.
  // Manifold absolute pressure is stored as linear and offset; derive the per volt slope.
  map_kpa_linear_hpt = prefs.getFloat("map_hlin", map_kpa_linear_hpt);  // Handles the related saved-setting, network, or web-interface operation.
  map_kpa_offset_hpt = prefs.getFloat("map_hoff", map_kpa_offset_hpt);  // Handles the related saved-setting, network, or web-interface operation.
  // Ensure the MAP calibration and divider ratio are within reasonable bounds.
  sanitizeMapCalibration();  // Calls sanitizeMapCalibration to perform this controller operation.
  line_low_volts = prefs.getFloat("line_lv", line_low_volts);  // Handles the related saved-setting, network, or web-interface operation.
  line_low_psi = prefs.getFloat("line_lp", line_low_psi);  // Handles the related saved-setting, network, or web-interface operation.
  line_high_volts = prefs.getFloat("line_hv", line_high_volts);  // Handles the related saved-setting, network, or web-interface operation.
  line_high_psi = prefs.getFloat("line_hp", line_high_psi);  // Handles the related saved-setting, network, or web-interface operation.
  sanitizeLineCalibration();  // Calls sanitizeLineCalibration to perform this controller operation.
  // ADC input gain and offset correction must also be sanitized after loading.
  sanitizeAdcInputCalibration();  // Calls sanitizeAdcInputCalibration to perform this controller operation.
  // Shared ADC curve correction values must be sanitized after loading.
  sanitizeAdcCurveCalibration();  // Calls sanitizeAdcCurveCalibration to perform this controller operation.
  // Restore fluid, safety, and trans-brake settings. The pump output is now a
  // fixed binary relay, so former pump-frequency preferences are ignored.
  nozzle_rated_gph_at_100psi = prefs.getFloat("noz_gph", nozzle_rated_gph_at_100psi);  // Handles the related saved-setting, network, or web-interface operation.
  methanol_pct_vol = prefs.getFloat("meth_pct", methanol_pct_vol);  // Handles the related saved-setting, network, or web-interface operation.
  tb_pwm_hz = prefs.getFloat("tb_hz", tb_pwm_hz);  // Restore transbrake bump PWM frequency.
  tb_duty_pct = prefs.getFloat("tb_duty", tb_duty_pct);  // Restore transbrake bump PWM duty.
  tb_bump_time_ms = prefs.getUInt("tb_time", tb_bump_time_ms);  // Restore transbrake single-shot bump time.
  tb_brake_debounce_ms = prefs.getUInt("tb_brkdb", tb_brake_debounce_ms);  // Restore transbrake brake debounce.
  tb_ramp_enabled = prefs.getBool("tb_rampen", tb_ramp_enabled);  // Restore transbrake ramp enable.
  tb_ramp_time_ms = prefs.getUInt("tb_rampms", tb_ramp_time_ms);  // Restore transbrake ramp time.
  tb_mode = prefs.getUChar("tb_mode", tb_mode);  // Restore transbrake default mode.
  tb_safety_max_on_ms = prefs.getUInt("tb_maxon", tb_safety_max_on_ms);  // Restore transbrake safety max on-time.
  delivery_fault_delay_ms = prefs.getUInt("flow_dly", delivery_fault_delay_ms);  // Handles the related saved-setting, network, or web-interface operation.
  timing_cut_auto_clear_ms = prefs.getUInt("tc_auto", timing_cut_auto_clear_ms);  // Handles the related saved-setting, network, or web-interface operation.
  nozzle_monitor_arm_target_pct = prefs.getFloat("np_arm", nozzle_monitor_arm_target_pct);  // Handles the related saved-setting, network, or web-interface operation.
  nozzle_monitor_settle_ms = prefs.getUInt("np_settle", nozzle_monitor_settle_ms);  // Handles the related saved-setting, network, or web-interface operation.
  level_debounce_ms     = prefs.getUInt("lvl_db", level_debounce_ms);  // Restore level switch debounce time.
  pressure_ready_timeout_ms = prefs.getUInt("prdy_to", pressure_ready_timeout_ms);  // Restore pressure-ready timeout.
  const bool hadSavedSprayReadyTarget = prefs.isKey("spray_psi");  // Handles the related saved-setting, network, or web-interface operation.
  spray_enable_line_target_psi = prefs.getFloat("spray_psi", spray_enable_line_target_psi);  // Handles the related saved-setting, network, or web-interface operation.
  // v3.7 raises the normal proof-of-pressure gate above the observed retained
  // line pressure. Preserve deliberate tuning; migrate only a missing value or
  // the untouched former 130 PSI shipping default.
  if(!prefs.getBool("spray170v1", false)){  // Checks this condition before allowing the following operation.
    if(!hadSavedSprayReadyTarget || fabsf(spray_enable_line_target_psi - 130.0f) < 0.01f){  // Checks this condition before allowing the following operation.
      spray_enable_line_target_psi = DEFAULT_SPRAY_ENABLE_LINE_TARGET_PSI;  // Updates spray_enable_line_target_psi for the next controller pass.
      prefs.putFloat("spray_psi", spray_enable_line_target_psi);  // Handles the related saved-setting, network, or web-interface operation.
    }  // Closes the current code block or declaration.
    prefs.putBool("spray170v1", true);  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  sanitizeSafetyTunables();  // Calls sanitizeSafetyTunables to perform this controller operation.
  sanitizeTransbrakeTunables();  // Calls sanitizeTransbrakeTunables to perform this controller operation.
  target_clamp_pct              = prefs.getFloat("dmax", target_clamp_pct);  // Restore the maximum percent target clamp.
  if(!isfinite(target_clamp_pct) || target_clamp_pct < 0.0f || target_clamp_pct > 100.0f){  // Checks this condition before allowing the following operation.
    target_clamp_pct = 100.0f;  // Updates target_clamp_pct for the next controller pass.
  }  // Closes the current code block or declaration.
  serial_debug_enable     = prefs.getBool("sdbg", serial_debug_enable);  // Restore serial debug enable flag.
  const bool hadSavedSerialPeriod = prefs.isKey("sper");  // Handles the related saved-setting, network, or web-interface operation.
  serial_status_period_ms = prefs.getUInt("sper", serial_status_period_ms);  // Restore serial status print interval.
  if(serial_status_period_ms > 60000UL) serial_status_period_ms = DEFAULT_SERIAL_STATUS_PERIOD_MS;  // Checks this condition before allowing the following operation.
  // The v3.9 full-function report was initially shipped at 250 ms. That cadence
  // can outpace the 115200 baud link once every diagnostic record is enabled.
  // Move only the old shipping default; preserve a deliberately chosen period
  // such as zero (disabled), 500 ms, or a longer interval.
  if(!prefs.getBool("serial1000v1", false)){  // Checks this condition before allowing the following operation.
    if(!hadSavedSerialPeriod || serial_status_period_ms == 250UL){  // Checks this condition before allowing the following operation.
      serial_status_period_ms = DEFAULT_SERIAL_STATUS_PERIOD_MS;  // Updates serial_status_period_ms for the next controller pass.
      prefs.putUInt("sper", serial_status_period_ms);  // Handles the related saved-setting, network, or web-interface operation.
    }  // Closes the current code block or declaration.
    prefs.putBool("serial1000v1", true);  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  // Restore The Explicitly Saved Test Section Snapshot.
  force_pump_mode = prefs.getUChar("t_pump", force_pump_mode);  // Handles the related saved-setting, network, or web-interface operation.
  force_solenoid_mode = prefs.getUChar("t_sol", force_solenoid_mode);  // Handles the related saved-setting, network, or web-interface operation.
  force_level_mode = prefs.getUChar("t_level", force_level_mode);  // Handles the related saved-setting, network, or web-interface operation.
  force_map_kpa = prefs.getFloat("t_map", force_map_kpa);  // Handles the related saved-setting, network, or web-interface operation.
  force_line_psi = prefs.getFloat("t_line", force_line_psi);  // Handles the related saved-setting, network, or web-interface operation.
  force_nozzle_dp_psi = prefs.getFloat("t_dp", force_nozzle_dp_psi);  // Handles the related saved-setting, network, or web-interface operation.
  force_baro_kpa = prefs.getFloat("t_baro", force_baro_kpa);  // Handles the related saved-setting, network, or web-interface operation.
  force_boost_cut = prefs.getBool("t_bcut", force_boost_cut);  // Handles the related saved-setting, network, or web-interface operation.
  force_timing_cut = prefs.getBool("t_tcut", force_timing_cut);  // Handles the related saved-setting, network, or web-interface operation.
  force_nozzle_delivery_fault = prefs.getBool("t_dfault", force_nozzle_delivery_fault);  // Handles the related saved-setting, network, or web-interface operation.
  force_spray_response_fault = prefs.getBool("t_rfault", force_spray_response_fault);  // Handles the related saved-setting, network, or web-interface operation.
  force_nozzle_restriction_warning = prefs.getBool("t_restrict", force_nozzle_restriction_warning);  // Handles the related saved-setting, network, or web-interface operation.
  force_map_sensor_electrical_fault = prefs.getBool("t_mfault", force_map_sensor_electrical_fault);  // Restore the saved MAP electrical-fault bench trigger.
  force_line_sensor_electrical_fault = prefs.getBool("t_lfault", force_line_sensor_electrical_fault);  // Restore the saved line-pressure electrical-fault bench trigger.
  low_level_safety_bypass = prefs.getBool("t_blvl", low_level_safety_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  spray_response_bypass = prefs.getBool("t_bresp", spray_response_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  nozzle_delivery_bypass = prefs.getBool("t_bdel", nozzle_delivery_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  map_sensor_monitor_bypass = prefs.getBool("t_bmap", map_sensor_monitor_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  line_sensor_monitor_bypass = prefs.getBool("t_bline", line_sensor_monitor_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  sensor_fault_safety_bypass = prefs.getBool("t_bflash", sensor_fault_safety_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  degraded_linear_spray_mode = prefs.getBool("t_dlinear", prefs.getBool("t_psfail", degraded_linear_spray_mode));  // Restore the renamed Degraded Linear Spray Mode, accepting the old key once for migration.
  nozzle_restriction_monitor_bypass = prefs.getBool("t_brestr", nozzle_restriction_monitor_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  force_tb_brake_mode = prefs.getUChar("t_tbbrk", force_tb_brake_mode);  // Handles the related saved-setting, network, or web-interface operation.
  force_tb_bump_mode = prefs.getUChar("t_tbbmp", force_tb_bump_mode);  // Handles the related saved-setting, network, or web-interface operation.
  force_tb_arm_mode = prefs.getUChar("t_tbarm", force_tb_arm_mode);  // Handles the related saved-setting, network, or web-interface operation.
  force_tb_mode_override = prefs.getUChar("t_tbmode", force_tb_mode_override);  // Handles the related saved-setting, network, or web-interface operation.
  force_tb_output_mode = prefs.getUChar("t_tbout", force_tb_output_mode);  // Handles the related saved-setting, network, or web-interface operation.
  force_tb_duty_pct = prefs.getFloat("t_tbduty", force_tb_duty_pct);  // Handles the related saved-setting, network, or web-interface operation.
  force_pump_mode = constrain(force_pump_mode, (uint8_t)0, (uint8_t)2);  // Updates force_pump_mode for the next controller pass.
  force_solenoid_mode = constrain(force_solenoid_mode, (uint8_t)0, (uint8_t)2);  // Updates force_solenoid_mode for the next controller pass.
  force_level_mode = constrain(force_level_mode, (uint8_t)0, (uint8_t)2);  // Updates force_level_mode for the next controller pass.
  force_tb_brake_mode = constrain(force_tb_brake_mode, (uint8_t)0, (uint8_t)2);  // Updates force_tb_brake_mode for the next controller pass.
  force_tb_bump_mode = constrain(force_tb_bump_mode, (uint8_t)0, (uint8_t)2);  // Updates force_tb_bump_mode for the next controller pass.
  force_tb_arm_mode = constrain(force_tb_arm_mode, (uint8_t)0, (uint8_t)2);  // Updates force_tb_arm_mode for the next controller pass.
  force_tb_mode_override = constrain(force_tb_mode_override, (uint8_t)0, (uint8_t)2);  // Updates force_tb_mode_override for the next controller pass.
  force_tb_output_mode = constrain(force_tb_output_mode, (uint8_t)0, (uint8_t)2);  // Updates force_tb_output_mode for the next controller pass.
  force_tb_duty_pct = constrain(force_tb_duty_pct, -1.0f, 100.0f);  // Updates force_tb_duty_pct for the next controller pass.
  {  // Starts the control block that follows this statement.
    const String faultHistoryPref = prefs.getString("fault_hist", String(fault_history_text));  // Restore last non-clear safety or fault reason shown as history.
    char normalizedFaultHistory[FAULT_HISTORY_TEXT_LEN];  // Declares normalizedFaultHistory for use by the controller.
    normalizeFaultHistoryTextInto(faultHistoryPref.c_str(), normalizedFaultHistory, sizeof(normalizedFaultHistory));  // Calls normalizeFaultHistoryTextInto to perform this controller operation.
    portENTER_CRITICAL(&faultHistoryMux);  // Calls portENTER_CRITICAL to perform this controller operation.
    memcpy(fault_history_text, normalizedFaultHistory, sizeof(fault_history_text));  // Calls memcpy to perform this controller operation.
    faultHistoryDirty = false;  // Boot loaded history already matches persisted flash state.
    portEXIT_CRITICAL(&faultHistoryMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  }  // Closes the current code block or declaration.
  // Restore And Validate The Ten-Point Spray Curve.
  // Restore each spray-curve point from preferences.
  bool restoredDefaultSprayCurve = false;  // Tracks whether an invalid saved curve had to be replaced in memory.
  for(int i=0;i<CURVE_PTS;i++){  // Repeats the following work while this loop condition allows it.
    String k="k"+String(i);  // Declares k for use by the controller.
    String d="d"+String(i);  // Declares d for use by the controller.
    curve_kpa[i]  = prefs.getFloat(k.c_str(), curve_kpa[i]);  // Handles the related saved-setting, network, or web-interface operation.
    curve_target_pct[i] = prefs.getFloat(d.c_str(), curve_target_pct[i]);  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  if(!validateSprayCurveMonotonicity()){  // Checks this condition before allowing the following operation.
    restoreDefaultSprayCurve();  // Invalid saved curve data must never reach runtime interpolation.
    restoredDefaultSprayCurve = true;  // Updates restoredDefaultSprayCurve for the next controller pass.
  }  // Closes the current code block or declaration.
  // Saved pump_trims remain in NVS for a future PWM restoration, but are not loaded or applied in relay mode.
  prefs.end();  // Close preference namespace after loading all settings.
  if(restoredDefaultSprayCurve){  // Checks this condition before allowing the following operation.
    if(serial_debug_enable){  // Checks this condition before allowing the following operation.
      Serial.println("[PREF] Invalid spray curve in preferences. Restoring shipping spray curve defaults.");  // Writes the diagnostic message used to understand this controller step.
    }  // Closes the current code block or declaration.
    savePrefs();  // Persist repaired curve values so the controller does not keep loading bad data on every boot.
  }  // Closes the current code block or declaration.
  // Print a summary when serial debug is enabled.
  if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print the large preference summary only for specialty diagnostics.
    Serial.println("[PREF] Loaded:");  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("       AP SSID: %s | MDNS: %s\n", wifiSsid.c_str(), mdnsHost.c_str());  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("       MAP span/offset (plain five-volt calibration): %.3f / %.3f (per-volt slope %.3f)\n", map_kpa_linear_hpt, map_kpa_offset_hpt, map_kpa_per_v);  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("       Line given spec: %.3f V=%.1f psi, %.3f V=%.1f psi | derived %.3f / %.3f\n",  // Writes the diagnostic message used to understand this controller step.
      line_low_volts, line_low_psi, line_high_volts, line_high_psi, line_psi_per_v, line_psi_offset);  // Continues the expression from the preceding line.
    Serial.printf("       ADC calibration (shared gain/offset V for MAP and line): %.4f / %.4f\n", adc_input_gain, adc_input_offset_v);  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("       ADC curve midpoints V (0.5/1.0/1.5/2.0/2.5/3.0): %.4f / %.4f / %.4f / %.4f / %.4f / %.4f\n",  // Writes the diagnostic message used to understand this controller step.
      adc_curve_out_v[1], adc_curve_out_v[2], adc_curve_out_v[3], adc_curve_out_v[4], adc_curve_out_v[5], adc_curve_out_v[6]);  // Continues the expression from the preceding line.
    const String historySnapshot = faultHistorySnapshot();  // Declares historySnapshot for use by the controller.
    Serial.printf("       Fault history: %s\n", historySnapshot.c_str());  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("       Target clamp: %.1f%% | pump output: binary relay GPIO26 active-high | nozzle: %.2f GPH | methanol: %.1f%%\n",  // Writes the diagnostic message used to understand this controller step.
      target_clamp_pct, nozzle_rated_gph_at_100psi, methanol_pct_vol);  // Continues the expression from the preceding line.
    Serial.printf("       Transbrake Hz/duty/time/mode/max: %.1f / %.1f / %lu ms / %s / %lu ms\n",  // Writes the diagnostic message used to understand this controller step.
      tb_pwm_hz, tb_duty_pct, (unsigned long)tb_bump_time_ms, tb_mode ? "Continuous" : "Single Shot", (unsigned long)tb_safety_max_on_ms);  // Continues the expression from the preceding line.
    Serial.printf("       Delivery arm/delay/auto clear: %.1f%% / %lu ms / %lu ms\n",  // Writes the diagnostic message used to understand this controller step.
      nozzle_monitor_arm_target_pct,  // Continues the expression from the preceding line.
      (unsigned long)delivery_fault_delay_ms, (unsigned long)timing_cut_auto_clear_ms);  // Continues the expression or argument list from the preceding line.
    Serial.printf("       Delivery monitor settle: %lu ms\n", (unsigned long)nozzle_monitor_settle_ms);  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("       Level debounce: %lu ms | pressure-ready target: %.1f PSI | timeout: %lu ms\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)level_debounce_ms, (double)spray_enable_line_target_psi,  // Continues the expression or argument list from the preceding line.
      (unsigned long)pressure_ready_timeout_ms);  // Continues the expression or argument list from the preceding line.
    Serial.printf("       Spray response timeout: %lu ms | corrected nozzle reference: %.2f GPH\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)pressure_ready_timeout_ms,  // Continues the expression or argument list from the preceding line.
      correctedNozzleReferenceGph(nozzle_rated_gph_at_100psi, mixtureDensityForMethanolPct(methanol_pct_vol)));  // Calls correctedNozzleReferenceGph to perform this controller operation.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.
// Save all tunable settings to flash.
static void savePrefs(){  // Defines savePrefs and starts its implementation block.
  // This stores ordinary controller, calibration, network, and curve settings.
  // Test forces and bypasses are owned by saveTestPrefs() below.
  float adcCurveSnapshot[ADC_CURVE_PTS];  // Declares adcCurveSnapshot for use by the controller.
  copyAdcCurveOutSnapshot(adcCurveSnapshot);  // Keep the persisted ADC curve coherent even if the web task updates it during save.
  prefs.begin("methctl", false);  // Open preference namespace used by this controller.
  prefs.putString("fw_build", firmwareBuildTag());  // Persist firmware build tag so settings stay stable across normal reboots on this build.
  prefs.putFloat("map_div", map_div_ratio);  // Persist manifold sensor divider ratio.
  prefs.putFloat("line_div", line_div_ratio);  // Persist line sensor divider ratio.
  prefs.putFloat("adc_ag", adc_input_gain);  // Persist shared ADC gain correction used by both analog inputs.
  prefs.putFloat("adc_ao", adc_input_offset_v);  // Persist shared ADC offset correction used by both analog inputs.
  // Persist shared ADC correction curve values for all fixed breakpoints.
  for(uint8_t i = 0; i < ADC_CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    const String key = String("adc_c") + String(i);  // Declares key for use by the controller.
    prefs.putFloat(key.c_str(), adcCurveSnapshot[i]);  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  // Remove old per-input ADC keys now that one shared ADC correction pair is the only supported format.
  if(prefs.isKey("map_ag")) prefs.remove("map_ag");  // Checks this condition before allowing the following operation.
  if(prefs.isKey("map_ao")) prefs.remove("map_ao");  // Checks this condition before allowing the following operation.
  prefs.putString("ap_ssid", wifiSsid);  // Persist access point network name.
  prefs.putString("ap_pass", wifiPass);  // Persist optional access point password.
  prefs.putString("mdns", mdnsHost);  // Persist mDNS host name.
  prefs.putUChar("wifi_mode", wifi_mode);  // Persist wireless mode selection.
  prefs.putString("sta_ssid", sta_ssid);  // Persist station network name.
  prefs.putString("sta_pass", sta_pass);  // Persist station password.
  prefs.putFloat("map_hlin", map_kpa_linear_hpt);  // Persist manifold calibration linear value.
  prefs.putFloat("map_hoff", map_kpa_offset_hpt);  // Persist manifold calibration offset value.
  prefs.putFloat("line_lv", line_low_volts);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putFloat("line_lp", line_low_psi);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putFloat("line_hv", line_high_volts);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putFloat("line_hp", line_high_psi);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putFloat("noz_gph", nozzle_rated_gph_at_100psi);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putFloat("meth_pct", methanol_pct_vol);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putFloat("tb_hz", tb_pwm_hz);  // Persist transbrake bump PWM frequency.
  prefs.putFloat("tb_duty", tb_duty_pct);  // Persist transbrake bump PWM duty.
  prefs.putUInt("tb_time", tb_bump_time_ms);  // Persist transbrake single-shot bump time.
  prefs.putUInt("tb_brkdb", tb_brake_debounce_ms);  // Persist transbrake brake debounce.
  prefs.putBool("tb_rampen", tb_ramp_enabled);  // Persist transbrake ramp enable.
  prefs.putUInt("tb_rampms", tb_ramp_time_ms);  // Persist transbrake ramp time.
  prefs.putUChar("tb_mode", tb_mode);  // Persist transbrake default mode.
  prefs.putUInt("tb_maxon", tb_safety_max_on_ms);  // Persist transbrake safety max on-time.
  prefs.putUInt("flow_dly", delivery_fault_delay_ms);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putUInt("tc_auto", timing_cut_auto_clear_ms);  // Persist timing cut auto-clear delay.
  prefs.putFloat("np_arm", nozzle_monitor_arm_target_pct);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putUInt("np_settle", nozzle_monitor_settle_ms);  // Handles the related saved-setting, network, or web-interface operation.
  prefs.putUInt("lvl_db", level_debounce_ms);  // Persist level switch debounce delay.
  prefs.putUInt("prdy_to", pressure_ready_timeout_ms);  // Persist pressure-ready timeout.
  prefs.putFloat("spray_psi", spray_enable_line_target_psi);  // Handles the related saved-setting, network, or web-interface operation.
  if(prefs.isKey("prime_ms")) prefs.remove("prime_ms");  // Remove old key now that pressure-ready timeout has replaced prime delay.
  prefs.putFloat("dmax", target_clamp_pct);  // Persist the percent target clamp.
  // mDNS is always on (no preference key needed).

  prefs.putBool("sdbg", serial_debug_enable);  // Persist serial debug enable flag.
  prefs.putUInt("sper", serial_status_period_ms);  // Persist serial status print interval.
  // Remove obsolete v3.3 solenoid-PWM and closed-prime keys after migration.
  const char* obsoleteKeys[] = {"sol_hz", "ready_line", "flow_rec", "np_crit", "np_critms", "line_s", "line_o"};  // Declares obsoleteKeys for use by the controller.
  for(const char* key : obsoleteKeys) if(prefs.isKey(key)) prefs.remove(key);  // Repeats the following work while this loop condition allows it.
  // Persist each spray-curve point under stable key names (k0..k9 and d0..d9).
  for(int i=0;i<CURVE_PTS;i++){  // Repeats the following work while this loop condition allows it.
    String k="k"+String(i);  // Declares k for use by the controller.
    String d="d"+String(i);  // Declares d for use by the controller.
    prefs.putFloat(k.c_str(), curve_kpa[i]);  // Handles the related saved-setting, network, or web-interface operation.
    prefs.putFloat(d.c_str(), curve_target_pct[i]);  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  prefs.end();  // Close preference namespace after all values are written.
}  // Closes the current code block or declaration.

// Persist only the bench Test Section state.
static void saveTestPrefs(){  // Defines saveTestPrefs and starts its implementation block.
  Preferences testPrefs;  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.begin("methctl", false);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putUChar("t_pump", force_pump_mode);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putUChar("t_sol", force_solenoid_mode);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putUChar("t_level", force_level_mode);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putFloat("t_map", force_map_kpa);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putFloat("t_line", force_line_psi);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putFloat("t_dp", force_nozzle_dp_psi);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putFloat("t_baro", force_baro_kpa);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_bcut", force_boost_cut);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_tcut", force_timing_cut);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_dfault", force_nozzle_delivery_fault);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_rfault", force_spray_response_fault);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_restrict", force_nozzle_restriction_warning);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_mfault", force_map_sensor_electrical_fault);  // Persist the MAP electrical-fault bench trigger with the Test Section snapshot.
  testPrefs.putBool("t_lfault", force_line_sensor_electrical_fault);  // Persist the line-pressure electrical-fault bench trigger with the Test Section snapshot.
  testPrefs.putBool("t_blvl", low_level_safety_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_bresp", spray_response_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_bdel", nozzle_delivery_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_bmap", map_sensor_monitor_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_bline", line_sensor_monitor_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_bflash", sensor_fault_safety_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putBool("t_dlinear", degraded_linear_spray_mode);  // Persist the clear Degraded Linear Spray Mode setting.
  testPrefs.putBool("t_brestr", nozzle_restriction_monitor_bypass);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putUChar("t_tbbrk", force_tb_brake_mode);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putUChar("t_tbbmp", force_tb_bump_mode);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putUChar("t_tbarm", force_tb_arm_mode);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putUChar("t_tbmode", force_tb_mode_override);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putUChar("t_tbout", force_tb_output_mode);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.putFloat("t_tbduty", force_tb_duty_pct);  // Handles the related saved-setting, network, or web-interface operation.
  testPrefs.end();  // Handles the related saved-setting, network, or web-interface operation.
}  // Closes the current code block or declaration.

// Clear runtime and saved Test Section commands without rebooting the controller.
static void resetTestState(){  // Defines resetTestState and starts its implementation block.
  portENTER_CRITICAL(&runtimeConfigMux);  // Calls portENTER_CRITICAL to perform this controller operation.
  force_pump_mode = 0;  // Updates force_pump_mode for the next controller pass.
  force_solenoid_mode = 0;  // Updates force_solenoid_mode for the next controller pass.
  force_level_mode = 0;  // Updates force_level_mode for the next controller pass.
  force_map_kpa = -1.0f;  // Updates force_map_kpa for the next controller pass.
  force_line_psi = -1.0f;  // Updates force_line_psi for the next controller pass.
  force_nozzle_dp_psi = -1.0f;  // Updates force_nozzle_dp_psi for the next controller pass.
  force_baro_kpa = -1.0f;  // Updates force_baro_kpa for the next controller pass.
  force_boost_cut = false;  // Updates force_boost_cut for the next controller pass.
  force_timing_cut = false;  // Updates force_timing_cut for the next controller pass.
  force_nozzle_delivery_fault = false;  // Updates force_nozzle_delivery_fault for the next controller pass.
  force_spray_response_fault = false;  // Updates force_spray_response_fault for the next controller pass.
  force_nozzle_restriction_warning = false;  // Updates force_nozzle_restriction_warning for the next controller pass.
  force_map_sensor_electrical_fault = false;  // Clear the MAP electrical-fault bench trigger.
  force_line_sensor_electrical_fault = false;  // Clear the line-pressure electrical-fault bench trigger.
  low_level_safety_bypass = false;  // Updates low_level_safety_bypass for the next controller pass.
  spray_response_bypass = false;  // Updates spray_response_bypass for the next controller pass.
  nozzle_delivery_bypass = false;  // Updates nozzle_delivery_bypass for the next controller pass.
  map_sensor_monitor_bypass = false;  // Updates map_sensor_monitor_bypass for the next controller pass.
  line_sensor_monitor_bypass = false;  // Updates line_sensor_monitor_bypass for the next controller pass.
  sensor_fault_safety_bypass = false;  // Updates sensor_fault_safety_bypass for the next controller pass.
  degraded_linear_spray_mode = false;  // Disable Degraded Linear Spray Mode when the Test Section is reset.
  nozzle_restriction_monitor_bypass = false;  // Updates nozzle_restriction_monitor_bypass for the next controller pass.
  force_tb_brake_mode = 0;  // Updates force_tb_brake_mode for the next controller pass.
  force_tb_bump_mode = 0;  // Updates force_tb_bump_mode for the next controller pass.
  force_tb_arm_mode = 0;  // Updates force_tb_arm_mode for the next controller pass.
  force_tb_mode_override = 0;  // Updates force_tb_mode_override for the next controller pass.
  force_tb_output_mode = 0;  // Updates force_tb_output_mode for the next controller pass.
  force_tb_duty_pct = -1.0f;  // Updates force_tb_duty_pct for the next controller pass.
  portEXIT_CRITICAL(&runtimeConfigMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  saveTestPrefs();  // Calls saveTestPrefs to perform this controller operation.
}  // Closes the current code block or declaration.


