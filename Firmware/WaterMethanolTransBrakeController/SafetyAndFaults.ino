// Safety history and one-shot pulse memory.
static bool lastLevelLowForHistory = false;  // Remember the previous bypass-resolved low-level state so Fault History detects transitions independently of serial logging.

static bool mapSensorTimingIssued = false;  // Remember whether the current confirmed MAP fault has already issued its one timing-cut pulse.
static bool lineSensorTimingIssued = false;  // Remember whether the current confirmed line-pressure fault has already issued its one timing-cut pulse.
static bool pumpPwmFaultHistoryIssued = false;  // Remember whether the reboot-latched pump-output application fault has already been recorded in history.

// Validate safety delays, pressure settings and fluid-model inputs.
void sanitizeSafetyTunables(){  // Validate shared safety and fluid-model settings in place before control uses them; takes no inputs.
  if(!isfinite(nozzle_rated_gph_at_100psi) || nozzle_rated_gph_at_100psi <= 0.0f || nozzle_rated_gph_at_100psi > 100.0f){  // Require a finite, positive water nozzle rating no higher than 100 GPH at the 100 PSI reference.
    nozzle_rated_gph_at_100psi = 16.0f;  // Restore the 16 GPH shipping nozzle rating when the saved rating is invalid.
  }  // End nozzle-rating validation.

  if(!isfinite(methanol_pct_vol) || methanol_pct_vol < 0.0f || methanol_pct_vol > 100.0f){  // Require methanol composition to be a finite percentage from 0% to 100% by volume.
    methanol_pct_vol = 100.0f;  // Restore the 100% methanol model setting when composition is invalid; this is not hardware compatibility approval.
  }  // End mixture-setting validation.

  if(delivery_fault_delay_ms > 60000UL){  // Reject a normal delivery-shortfall delay longer than 60000 ms.
    delivery_fault_delay_ms = DEFAULT_DELIVERY_FAULT_DELAY_MS;  // Restore the default normal-shortfall delay in milliseconds.
  }  // End delivery-fault delay validation.
  if(timing_cut_auto_clear_ms > 60000UL){  // Reject a timing-cut automatic-clear delay longer than one minute.
    timing_cut_auto_clear_ms = DEFAULT_TIMING_CUT_AUTO_CLEAR_MS;  // Restore the default timing-cut pulse duration in milliseconds.
  }  // End timing-cut delay validation.
  if(!isfinite(nozzle_monitor_arm_target_pct) || nozzle_monitor_arm_target_pct < 0.0f || nozzle_monitor_arm_target_pct > 95.0f){  // Require a finite delivery-monitor arming target between 0% and 95%.
    nozzle_monitor_arm_target_pct = DEFAULT_NOZZLE_MONITOR_ARM_TARGET_PCT;  // Restore the default target percentage above which delivery monitoring may arm.
  }  // End delivery-monitor target validation.
  if(nozzle_monitor_settle_ms > 10000UL){  // Reject a nozzle-monitor settling delay longer than 10000 ms.
    nozzle_monitor_settle_ms = DEFAULT_NOZZLE_MONITOR_SETTLE_MS;  // Restore the default settling allowance in milliseconds.
  }  // End nozzle-monitor settling validation.
  if(level_debounce_ms > 10000UL){  // Reject low-level switch debounce longer than 10000 ms.
    level_debounce_ms = DEFAULT_LEVEL_DEBOUNCE_MS;  // Restore the default low-level debounce interval in milliseconds.
  }  // End low-level debounce validation.
  if(pressure_ready_timeout_ms > 60000UL){  // Reject a pressure-ready response timeout longer than 60000 ms.
    pressure_ready_timeout_ms = DEFAULT_PRESSURE_READY_TIMEOUT_MS;  // Restore the default pressure-build response timeout in milliseconds.
  }  // End pressure-ready timeout validation.

  if(!isfinite(spray_enable_line_target_psi) ||  // Reject a prime pressure target that is not a finite number.
     spray_enable_line_target_psi < 0.0f || spray_enable_line_target_psi > 1000.0f){  // Also reject a target below 0 PSI or above the supported 1000 PSI setting limit.
    spray_enable_line_target_psi = DEFAULT_SPRAY_ENABLE_LINE_TARGET_PSI;  // Restore the default line-pressure prime target in PSI when validation fails.
  }  // End prime-target validation.
}  // End safety and fluid-model setting validation.

// Apply the shared automatic timing-cut pulse duration.
static void updateAutoClearLatch(  // Clear a timing-cut latch after its configured pulse duration while keeping boost retention separate.
  volatile bool &latch,  // Accept the shared timing-cut latch by reference so this helper can clear it.
  volatile uint32_t &startedAt,  // Accept its shared pulse-start timestamp in milliseconds by reference so this helper can reset it.
  uint32_t nowMs,  // Accept the current uptime in milliseconds for elapsed-time comparison.
  uint32_t clearMs  // Accept the pulse duration in milliseconds; zero disables automatic clearing.
){  // Begin the timing-cut pulse update.
  if(!latch){  // Discard timing state if the associated cut latch is already clear.
    startedAt = 0;  // Set its pulse-start timestamp to the inactive zero sentinel.
    return;  // Finish without starting a timer for an inactive latch.
  }  // End the inactive-latch check.

  if(startedAt == 0) startedAt = nowMs;  // Start the pulse clock if the latch is active but no start time has been recorded.
  if(clearMs > 0 && elapsedMs(startedAt, nowMs) >= clearMs){  // Clear only when automatic clearing is enabled and the configured interval has elapsed.
    latch = false;  // Release the timing-cut latch after its pulse completes.
    startedAt = 0;  // Reset its start timestamp for a future pulse.
  }  // End pulse-expiry handling.
}  // End the shared timing-cut automatic-clear helper.

// Stop automatic spray for a known controller-side pump application failure.
static bool latchPumpPwmApplicationSafety(  // Convert a controller-side pump application failure into an automatic safety stop and report whether it applies.
  const RuntimeConfigSnapshot &cfg,  // Read this pass's settings to distinguish normal pump control from direct Test forcing.
  uint32_t nowMs,  // Accept the current uptime in milliseconds for the timing-cut start.
  bool sprayRequested,  // Accept whether an automatic spray request currently exists.
  uint32_t &readyDwellStartedMs  // Accept the pressure-ready dwell timestamp by reference so a pump failure can cancel pressure proof.
){  // Begin pump-application safety evaluation.
  const bool effective = pumpPwmApplicationFaultLatched &&  // Require the controller's pump application-fault latch to be set.
    sprayRequested && cfg.forcePumpMode == 0;  // Also require an automatic request and normal pump control; direct Test forcing must not create automatic cuts.
  if(!effective) return false;  // Report no applicable automatic pump fault when those conditions are absent.

  if(!pumpPwmFaultHistoryIssued){  // Record this continuous controller-side fault only once.
    recordFaultHistory("Pump Output Application Fault");  // Add the pump output application fault to Fault History.
    pumpPwmFaultHistoryIssued = true;  // Remember that its history entry has been issued.
  }  // End one-time pump-fault history recording.

  if(!pumpPwmBoostCutRetention){  // Use reboot-retained boost-cut state to ensure this pump failure issues only one timing-cut pulse.
    pumpPwmTimingCutLatched = true;  // Latch the pump-fault timing cut on its first automatic safety activation.
    pumpPwmTimingCutAtMs = nowMs;  // Start that timing-cut pulse in milliseconds.
  }  // End one-time pump-fault pulse issuance.
  pumpPwmBoostCutRetention = true;  // Retain pump-fault boost cut until reboot, even after the timing pulse expires.
  pressureReady = false;  // Revoke pressure-ready because automatic pump application is unavailable.
  readyDwellStartedMs = 0;  // Cancel the unfinished pressure-ready dwell.
  return true;  // Report that this pump application fault requires an automatic safety stop.
}  // End pump-application safety evaluation.

// Resolve bypasses, electrical faults and low-level safety before delivery monitoring.
static bool updateSafetyBeforeDeliveryMonitor(  // Resolve existing safety paths before delivery monitoring and return whether automatic fluid outputs must stop.
  const RuntimeConfigSnapshot &cfg,  // Read one consistent settings and Test Section snapshot for this pass.
  uint32_t nowMs,  // Accept the current uptime in milliseconds for fault pulse timing.
  bool degradedLinearSprayModeNow,  // Accept Degraded Linear Spray Mode, which suppresses line-pressure proof while the linear fallback runs.
  bool degradedLineSensorMode,  // Accept whether failed-line degraded operation is effective with healthy MAP.
  bool sprayRequested,  // Accept the current automatic spray-request state.
  bool sensorFaultSprayContextBeforeRequestUpdate,  // Accept spray or prime context captured before request teardown so a new MAP fault still receives its timing cut.
  bool solenoidForcedOn,  // Accept whether the Snow solenoid is explicitly forced on for the low-level active-spray decision.
  bool levelLow,  // Accept the debounced, Test-force-resolved low-fluid indication.
  uint32_t &readyDwellStartedMs,  // Accept the pressure-ready dwell start by reference so safety can cancel it.
  bool &mapSensorFaultEffective,  // Return the MAP electrical fault after its safety bypasses are applied.
  bool &lineSensorFaultEffective,  // Return the line-pressure electrical fault after its bypasses and failed-sensor mode are applied.
  bool &lowLevelEffective  // Return the low-level fault after the dedicated low-level safety bypass is applied.
){  // Begin safety evaluation using the supplied inputs and output references.
  if(cfg.lowLevelSafetyBypass){  // Apply the dedicated low-level full-path bypass.
    levelLowTimingCutLatched = false;  // Clear only the low-level timing-cut pulse latch.
    levelLowBoostCutRetention = false;  // Clear only the low-level boost-cut retention.
    levelLowTimingCutAtMs = 0;  // Reset the low-level pulse start time.
  }  // End the low-level bypass reset.
  if(cfg.sprayResponseBypass){  // Apply the dedicated automatic spray-response bypass.
    pressureReadyFaultLatched = false;  // Clear the automatic pressure-ready timeout latch.
    pressureReadyBoostCutRetention = false;  // Clear retained boost cut belonging to the spray-response path.
    sprayResponseFaultAtMs = 0;  // Reset the response fault's timing-cut start time.
  }  // End the spray-response bypass reset.
  if(cfg.nozzleDeliveryBypass){  // Apply the dedicated automatic nozzle-delivery bypass.
    faultLatched = false;  // Clear the automatic delivery-fault latch.
    nozzlePressureBoostCutRetention = false;  // Clear retained boost cut belonging to nozzle-delivery safety.
    nozzleDeliveryFaultAtMs = 0;  // Reset the delivery fault's timing-cut start time.
  }  // End the nozzle-delivery bypass reset.
  if(cfg.mapSensorMonitorBypass || cfg.sensorFaultSafetyBypass){  // Suppress MAP safety when its individual monitor or combined sensor-safety bypass is enabled.
    mapSensorTimingCutLatched = false;  // Clear the MAP-fault timing-cut pulse latch while bypassed.
    mapSensorBoostCutRetention = false;  // Clear MAP-fault boost-cut retention while bypassed.
    mapSensorTimingCutAtMs = 0;  // Reset the MAP timing-cut start time.
    mapSensorTimingIssued = false;  // Allow a future effective MAP fault to issue a new pulse.
  }  // End the MAP-safety bypass reset.
  if(cfg.lineSensorMonitorBypass || cfg.sensorFaultSafetyBypass || degradedLinearSprayModeNow){  // Suppress line-sensor safety under its own bypass, the combined bypass or Degraded Linear Spray Mode.
    lineSensorTimingCutLatched = false;  // Clear the line-sensor timing-cut pulse latch while its safety path is suppressed.
    lineSensorBoostCutRetention = false;  // Clear the line-sensor boost-cut retention.
    lineSensorTimingCutAtMs = 0;  // Reset the line-sensor timing-cut start time.
    lineSensorTimingIssued = false;  // Allow a future effective line-sensor fault to issue a new pulse.
  }  // End the line-sensor safety reset.

  const bool pumpPwmFaultEffective = latchPumpPwmApplicationSafety(cfg,  // Resolve a known pump application fault before permitting pressure build or delivery control.
    nowMs, sprayRequested, readyDwellStartedMs);  // Supply the current time and request, allowing the helper to cancel the ready dwell.

  const bool mapSensorFaultForSafety = mapSensorElectricalFault || cfg.forceMapSensorElectricalFault;  // Include the physical MAP fault or its explicit Test trigger in safety evaluation.
  const bool lineSensorFaultForSafety = lineSensorElectricalFault || cfg.forceLineSensorElectricalFault;  // Include the physical line fault or its explicit Test trigger in safety evaluation.
  mapSensorFaultEffective = mapSensorFaultForSafety &&  // Start MAP safety evaluation from the confirmed raw or forced electrical fault.
    !cfg.mapSensorMonitorBypass && !cfg.sensorFaultSafetyBypass;  // Apply the individual MAP and combined sensor bypasses without hiding raw diagnostics.
  lineSensorFaultEffective = lineSensorFaultForSafety &&  // Start line-pressure safety evaluation from the confirmed raw or forced electrical fault.
    !cfg.lineSensorMonitorBypass && !cfg.sensorFaultSafetyBypass &&  // Require both the individual line-sensor bypass and combined sensor bypass to be off.
    !degradedLinearSprayModeNow;  // Also suppress this safety path while Degraded Linear Spray Mode is selected.

  if(degradedLineSensorMode){  // Remove unavailable pressure-dependent state when failed-line degraded operation is effective.
    pressureReady = false;  // Keep pressure-ready false because line pressure cannot be proven in this mode.
    readyDwellStartedMs = 0;  // Cancel any partly completed pressure-ready dwell.
    pressureReadyFaultLatched = false;  // Clear the automatic response-timeout fault while pressure feedback is unavailable.
    pressureReadyBoostCutRetention = false;  // Release boost retention belonging to the unavailable response monitor.
    sprayResponseFaultAtMs = 0;  // Reset the response fault's timing-cut start time.
    faultLatched = false;  // Clear the automatic modelled-delivery fault while its pressure model is unavailable.
    nozzlePressureBoostCutRetention = false;  // Release boost retention belonging to nozzle-delivery monitoring.
    nozzleDeliveryFaultAtMs = 0;  // Reset the delivery fault's timing-cut start time.
  }  // End failed-line degraded-mode pressure-state clearing.

  const bool sensorFaultSprayContext = sensorFaultSprayContextBeforeRequestUpdate ||  // Preserve active spray context captured before a MAP fault could tear down its request.
    sprayRequested || pressureBuildActive || pressureReady;  // Also count a current request, pressure-build stage or ready latch as electrical-fault spray context.
  if(!mapSensorFaultForSafety) mapSensorTimingIssued = false;  // Rearm the MAP timing pulse only after both the physical and forced MAP faults clear.
  if(!lineSensorFaultForSafety) lineSensorTimingIssued = false;  // Rearm the line timing pulse only after both the physical and forced line faults clear.
  if(mapSensorFaultEffective){  // Apply MAP electrical safety when its fault remains effective after bypass resolution.
    mapSensorBoostCutRetention = true;  // Retain MAP-related boost cut even if the sensor later recovers.
    if(sensorFaultSprayContext && !mapSensorTimingIssued){  // Issue timing cut only for spray context and only once per continuous MAP fault.
      mapSensorTimingCutLatched = true;  // Set the MAP-fault timing-cut pulse latch.
      mapSensorTimingCutAtMs = nowMs;  // Record the start of the MAP timing-cut pulse in milliseconds.
      mapSensorTimingIssued = true;  // Remember that this continuous MAP fault has received its pulse.
    }  // End MAP timing-cut pulse issuance.
  }  // End effective MAP-fault handling.
  if(lineSensorFaultEffective){  // Apply line-pressure electrical safety when its fault remains effective after bypass resolution.
    lineSensorBoostCutRetention = true;  // Retain line-sensor boost cut even if the sensor later recovers.
    if(sensorFaultSprayContext && !lineSensorTimingIssued){  // Issue timing cut only for spray context and only once per continuous line-sensor fault.
      lineSensorTimingCutLatched = true;  // Set the line-sensor timing-cut pulse latch.
      lineSensorTimingCutAtMs = nowMs;  // Record the start of the line-sensor timing-cut pulse in milliseconds.
      lineSensorTimingIssued = true;  // Remember that this continuous line-sensor fault has received its pulse.
    }  // End line-sensor timing-cut pulse issuance.
  }  // End effective line-sensor fault handling.

  lowLevelEffective = levelLow && !cfg.lowLevelSafetyBypass;  // Apply low-level safety only when fluid is low and its dedicated bypass is off.
  if(!lowLevelEffective) levelLowBoostCutRetention = false;  // Clear low-level boost retention on refill or bypass without shortening an already-issued timing pulse.
  const bool activeSprayForLevelSafety = sprayRequested &&  // Require an automatic request before classifying low level as occurring during spray.
    (pressureReady || cfg.sprayResponseBypass || degradedLineSensorMode || solenoidForcedOn);  // Count ready spray, response-bypassed spray, degraded spray or a forced-open Snow solenoid within that request.
  if(lowLevelEffective && activeSprayForLevelSafety && !levelLowTimingCutLatched){  // Start a low-level timing cut when fluid is low during qualifying spray and no such pulse is active.
    levelLowTimingCutLatched = true;  // Latch the low-level timing-cut pulse.
    levelLowTimingCutAtMs = nowMs;  // Record when the low-level timing-cut pulse starts, in milliseconds.
    levelLowBoostCutRetention = true;  // Retain low-level boost cut until effective low level clears.
    recordFaultHistory("Low Level During Spray");  // Record that low fluid was detected during qualifying spray.
  }else if(lowLevelEffective && !activeSprayForLevelSafety && !lastLevelLowForHistory){  // Otherwise record a newly effective low-level fault outside qualifying spray.
    recordFaultHistory("Low Level");  // Add the idle low-level fault to history without issuing a timing cut.
  }  // End low-level fault and history handling.

  lastLevelLowForHistory = lowLevelEffective;  // Remember effective low level every pass so re-enabling protection can create a history edge even with serial disabled.

  updateAutoClearLatch(levelLowTimingCutLatched, levelLowTimingCutAtMs, nowMs, cfg.timingCutAutoClearMs);  // Apply the configured pulse duration to low-level timing cut without clearing its separate boost retention.
  updateAutoClearLatch(pressureReadyFaultLatched, sprayResponseFaultAtMs, nowMs, cfg.timingCutAutoClearMs);  // Apply the configured pulse duration to the spray-response timeout latch.
  updateAutoClearLatch(faultLatched, nozzleDeliveryFaultAtMs, nowMs, cfg.timingCutAutoClearMs);  // Apply the configured pulse duration to the nozzle-delivery timing-cut latch.
  updateAutoClearLatch(mapSensorTimingCutLatched, mapSensorTimingCutAtMs, nowMs, cfg.timingCutAutoClearMs);  // Apply the configured pulse duration to the MAP-fault timing-cut latch.
  updateAutoClearLatch(lineSensorTimingCutLatched, lineSensorTimingCutAtMs, nowMs, cfg.timingCutAutoClearMs);  // Apply the configured pulse duration to the line-sensor timing-cut latch.
  updateAutoClearLatch(pumpPwmTimingCutLatched, pumpPwmTimingCutAtMs, nowMs, cfg.timingCutAutoClearMs);  // Apply the configured pulse duration to the pump application-fault timing-cut latch.

  const bool realTimingCutBeforeMonitor =  // Combine timing-cut sources already known before this pass's delivery check.
    levelLowTimingCutLatched || pressureReadyFaultLatched || faultLatched ||  // Include active low-level, response-timeout and nozzle-delivery fault pulses.
    mapSensorTimingCutLatched || lineSensorTimingCutLatched || pumpPwmTimingCutLatched ||  // Include MAP, line-pressure and pump-application pulses.
    cfg.forceSprayResponseFault || cfg.forceNozzleDeliveryFault;  // Include explicit manual response and delivery fault triggers even when automatic monitors are bypassed.
  const bool retainedBoostBeforeMonitor =  // Combine retained boost-cut sources before delivery monitoring.
    levelLowBoostCutRetention || pressureReadyBoostCutRetention ||  // Include retained low-level and spray-response boost cuts.
    nozzlePressureBoostCutRetention || mapSensorBoostCutRetention ||  // Include retained nozzle-delivery and MAP-sensor boost cuts.
    lineSensorBoostCutRetention || pumpPwmBoostCutRetention;  // Include retained line-sensor and pump application-fault boost cuts.

  return lowLevelEffective || mapSensorFaultEffective || lineSensorFaultEffective ||  // Stop automatic fluid outputs for effective low-level or electrical sensor faults.
    pumpPwmFaultEffective || realTimingCutBeforeMonitor || retainedBoostBeforeMonitor;  // Also stop for an applicable pump failure, active fault pulse or retained boost-cut source.
}  // End safety resolution before delivery monitoring.

// Include new delivery faults before publishing final cut commands.
static bool finalizeSafetyAfterDeliveryMonitor(  // Recalculate final cuts after delivery monitoring so a fault found this pass affects this pass's outputs.
  const RuntimeConfigSnapshot &cfg,  // Read the current settings and explicit manual cut or monitor-fault triggers.
  bool lowLevelEffective,  // Accept the already bypass-resolved low-level safety state.
  bool mapSensorFaultEffective,  // Accept the already bypass-resolved MAP electrical safety state.
  bool lineSensorFaultEffective  // Accept the already bypass-resolved line-pressure electrical safety state.
){  // Begin final safety resolution with the same effective faults used earlier in the pass.
  const bool realTimingCut =  // Collect all automatic and explicit monitor-fault timing-cut sources.
    levelLowTimingCutLatched || pressureReadyFaultLatched || faultLatched ||  // Include low-level, spray-response and newly updated delivery-fault pulses.
    mapSensorTimingCutLatched || lineSensorTimingCutLatched || pumpPwmTimingCutLatched ||  // Include MAP, line-pressure and pump-application pulses.
    cfg.forceSprayResponseFault || cfg.forceNozzleDeliveryFault;  // Honor explicit response and delivery fault triggers independently of automatic monitor bypasses.
  const bool retainedBoost =  // Collect boost-cut retention that may survive the timing-cut pulses.
    levelLowBoostCutRetention || pressureReadyBoostCutRetention ||  // Include retained low-level and spray-response boost cuts.
    nozzlePressureBoostCutRetention || mapSensorBoostCutRetention ||  // Include retained delivery-monitor and MAP-sensor boost cuts.
    lineSensorBoostCutRetention || pumpPwmBoostCutRetention;  // Include retained line-sensor and pump application-fault boost cuts.

  const bool automaticSafetyStop = lowLevelEffective || mapSensorFaultEffective ||  // Begin the automatic output-stop decision with effective low-level and MAP faults.
    lineSensorFaultEffective || realTimingCut || retainedBoost;  // Also stop for an effective line fault, active fault pulse or retained boost cut.

  timingCutOn = realTimingCut || cfg.forceTimingCut;  // Command timing cut for fault pulses or the independent Manual Timing Cut trigger.
  boostCutOn = lowLevelEffective || mapSensorFaultEffective ||  // Command boost cut for effective low-level or MAP faults.
    lineSensorFaultEffective || realTimingCut || retainedBoost || cfg.forceBoostCut;  // Also include line faults, fault pulses, retention and Manual Boost Cut; Manual Timing Cut alone is separate.
  modeNow = timingCutOn ? MODE_IAT_CUT : MODE_NORMAL;  // Publish timing-cut mode when the timing cut is active; otherwise publish normal mode.

  return automaticSafetyStop;  // Return the automatic fluid-output stop decision before direct Test output forces are applied.
}  // End final safety resolution.
