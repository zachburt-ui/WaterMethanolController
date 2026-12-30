// Nozzle Differential Pressure protection uses modelled flow; no flow meter is fitted.
static float lastArmedRequestedFlowGph = 0.0f;  // Remember the requested flow in GPH that established the current delivery-monitor settling window.

static uint32_t nozzleRestrictionCandidateSinceMs = 0;  // Store the restriction-candidate start time in milliseconds; zero means no candidate is being timed.

// Reset the pending restriction measurements.
static void resetNozzleRestrictionCandidate(){  // Clear temporary restriction measurements without changing the confirmed warning; takes no inputs.
  nozzleRestrictionCandidateSinceMs = 0;  // Cancel the current restriction confirmation timer.
  nozzleRestrictionPending = false;  // Remove the pending-warning indication.
  nozzleRestrictionPendingMs = 0;  // Reset the displayed candidate age in milliseconds.
  nozzleRestrictionAvailableRatio = 0.0f;  // Clear the last modelled-flow-to-request ratio.
  nozzleRestrictionStartDpPsi = -1.0f;  // Mark the starting Nozzle Differential Pressure as unknown using a negative PSI sentinel.
  nozzleRestrictionDpDecayPsi = 0.0f;  // Clear the recorded pressure drop in PSI.
}  // End the restriction-candidate reset helper.

// Detect suspected restriction without commanding cuts; a high duty floor can produce the same clue.
static void updateNozzleRestrictionMonitor(  // Update the warning-only restriction monitor from pressure, flow, pump command and request state.
  float nozzleDpPsiNow,  // Accept current Nozzle Differential Pressure in PSI.
  float modeledAvailableFlowNow,  // Accept pressure-modelled full-open capacity in GPH; this is not a flow-meter reading.
  float requestedFlowNow,  // Accept the requested delivery in GPH for comparison with modelled capacity.
  float finalPumpDutyPct,  // Accept the final pump command as a percentage after safety and Test overrides.
  float minimumPumpDutyPct,  // Accept the feedback controller's minimum permitted pump duty in percent.
  bool armCondition,  // Accept whether normal, unforced spray satisfies every restriction-monitor arming condition.
  bool sprayRequested,  // Accept whether an automatic spray request is currently active.
  uint32_t nowMs,  // Accept the current uptime in milliseconds for continuous confirmation timing.
  const RuntimeConfigSnapshot &cfg  // Read the same settings and Test Section snapshot used by this control pass.
){  // Begin restriction evaluation with the supplied inputs.
  if(!PUMP_VARIABLE_CONTROL_ENABLED){  // Fixed-speed relay operation cannot supply the low-duty restriction clue.
    nozzleRestrictionSuspected = false;  // Suppress automatic warnings based on an unavailable control feature.
    resetNozzleRestrictionCandidate();  // Discard pending samples so they cannot mature after a mode change.
    return;  // The separate manual warning remains available through its existing Test control.
  }
  if(cfg.nozzleRestrictionMonitorBypass){  // Let the dedicated restriction bypass clear this warning path only.
    nozzleRestrictionSuspected = false;  // Clear the confirmed suspected-restriction warning while bypassed.
    resetNozzleRestrictionCandidate();  // Discard the pending restriction timer and pressure measurements.
    return;  // Finish this update without evaluating a bypassed warning.
  }  // End the restriction-bypass reset.
  if(!sprayRequested){  // Clear this request's warning when automatic spray is no longer requested.
    nozzleRestrictionSuspected = false;  // Release the confirmed restriction warning at the end of the request.
    resetNozzleRestrictionCandidate();  // Discard measurements that must not carry into a later spray request.
    return;  // Finish this update while spray is not requested.
  }  // End the no-request reset.
  if(nozzleRestrictionSuspected) return;  // Keep a confirmed warning latched until the request ends or its bypass is enabled.

  if(!armCondition || requestedFlowNow <= 0.0f){  // Require valid arming conditions and positive requested GPH before evaluating a ratio.
    resetNozzleRestrictionCandidate();  // Discard the candidate if the monitor cannot legitimately evaluate delivery.
    return;  // Finish this update without dividing by a nonpositive request.
  }  // End the invalid-arming or nonpositive-request check.

  const float availableRatio = modeledAvailableFlowNow / requestedFlowNow;  // Divide modelled capacity by requested GPH; 1.0 means the model exactly meets demand.
  nozzleRestrictionAvailableRatio = availableRatio;  // Publish the capacity-to-request ratio for diagnostics.
  const float candidateDutyCeilingPct = max(RESTRICTION_MAX_PUMP_DUTY_PCT, minimumPumpDutyPct);  // Use the higher of 5% or the allowed feedback minimum so the warning remains reachable without changing pump control.
  const bool candidate = finalPumpDutyPct <= candidateDutyCeilingPct &&  // Require the final pump command to be at or below that minimum-command ceiling.
    availableRatio >= RESTRICTION_MIN_AVAILABLE_RATIO;  // Also require modelled capacity to be at least 125% of requested flow.
  if(!candidate){  // Restart confirmation whenever either required restriction clue disappears.
    resetNozzleRestrictionCandidate();  // Clear the candidate instead of accumulating disconnected qualifying samples.
    return;  // Finish this update because the restriction clues are not all present.
  }  // End the rejected-candidate check.

  if(nozzleRestrictionCandidateSinceMs == 0){  // Start timing only on the first qualifying pass of a new candidate.
    nozzleRestrictionCandidateSinceMs = nowMs;  // Remember when the continuous restriction clues began, in milliseconds.
    nozzleRestrictionStartDpPsi = nozzleDpPsiNow;  // Capture the candidate's initial Nozzle Differential Pressure in PSI.
  }  // End initial candidate capture.
  nozzleRestrictionDpDecayPsi = max(0.0f, nozzleRestrictionStartDpPsi - nozzleDpPsiNow);  // Measure the pressure drop since candidate start in PSI; pressure increases count as zero drop.
  if(nozzleRestrictionDpDecayPsi > RESTRICTION_MAX_DP_DECAY_PSI){  // Reject a candidate if pressure has fallen by more than the allowed 10 PSI.
    resetNozzleRestrictionCandidate();  // Discard the timer because the pressure-stability requirement was broken.
    return;  // Finish this update without confirming a restriction warning.
  }  // End the excessive-pressure-drop check.

  nozzleRestrictionPending = true;  // Show that a possible restriction is being timed.
  nozzleRestrictionPendingMs = elapsedMs(nozzleRestrictionCandidateSinceMs, nowMs);  // Publish the continuous candidate age in milliseconds using wrap-safe elapsed time.
  if(nozzleRestrictionPendingMs >= RESTRICTION_CONFIRM_MS){  // Confirm only after the restriction clues persist for the full 2000 ms.
    nozzleRestrictionSuspected = true;  // Latch a suspected-restriction warning for the active request; this does not command cuts.
    nozzleRestrictionPending = false;  // Stop displaying the warning as merely pending.
    recordFaultHistory("Suspected Nozzle Restriction");  // Record the warning in Fault History without claiming that pressure proves a clog.
  }  // End restriction-warning confirmation.
}  // End the restriction-monitor update.

// Report a delivery fault that is still being timed.
static bool nozzlePressurePendingActive(bool nozzleDeliveryFaultNow){  // Return whether delivery timing is pending; the input says whether a delivery fault is already active.
  return (deliveryShortfallSince > 0 || nozzleCriticalSince > 0) &&  // Require at least one running normal-shortfall or severe-shortfall timer.
         !nozzleDeliveryFaultNow &&  // Suppress the pending label once a delivery fault is active.
         nozzleMonitorArmedNow;  // Also require the monitor's settling period to have completed.
}  // End the pending-delivery status helper.

// Reset the delivery measurement window while preserving confirmed fault latches.
static void resetNozzlePressureMonitorWindow(){  // Reset temporary delivery-monitor measurements; takes no inputs and preserves confirmed fault retention.
  nozzleMonitorArmSinceMs = 0;  // Cancel the continuous arming and settling start time.
  nozzleMonitorArmedNow = false;  // Mark delivery evaluation as not armed.
  nozzleMonitorSettleRemainingMsNow = 0;  // Clear the displayed settling time remaining in milliseconds.
  deliveryShortfallSince = 0;  // Cancel the normal delivery-shortfall timer.
  nozzleCriticalSince = 0;  // Cancel the fast severe-shortfall timer.
  deliveryShortfallForMsNow = 0;  // Clear the displayed normal-shortfall duration in milliseconds.
  nozzleDpMinSeenPsiNow = -1.0f;  // Mark this window's minimum Nozzle Differential Pressure as unmeasured.
  nozzleDpMaxSeenPsiNow = -1.0f;  // Mark this window's maximum Nozzle Differential Pressure as unmeasured.
}  // End the delivery measurement-window reset.

// Allow pressure to settle before evaluating delivery.
static void updateNozzleMonitorArmState(bool armCondition, uint32_t nowMs, const RuntimeConfigSnapshot &cfg){  // Update arming from the required-condition flag, current uptime in milliseconds and this pass's saved settling delay.
  if(!armCondition){  // Discard partial timing as soon as any required arming condition is lost.
    resetNozzlePressureMonitorWindow();  // Reset settling, shortfall timers and pressure extrema for this window.
    return;  // Finish this update without arming delivery protection.
  }  // End the lost-arming-condition check.
  if(nozzleMonitorArmSinceMs == 0) nozzleMonitorArmSinceMs = nowMs;  // Start the settling clock on the first continuously qualifying control pass.
  const uint32_t elapsed = elapsedMs(nozzleMonitorArmSinceMs, nowMs);  // Calculate how many milliseconds the arming conditions have remained true.
  if(elapsed >= cfg.nozzleMonitorSettleMs){  // Allow evaluation once the configured settling interval has fully elapsed.
    nozzleMonitorArmedNow = true;  // Mark the delivery monitor ready to judge flow ratios.
    nozzleMonitorSettleRemainingMsNow = 0;  // Show no settling delay remaining.
  }else{  // Otherwise keep waiting for the configured settling interval.
    nozzleMonitorArmedNow = false;  // Keep delivery evaluation disarmed during settling.
    nozzleMonitorSettleRemainingMsNow = cfg.nozzleMonitorSettleMs - elapsed;  // Publish the remaining settling delay in milliseconds.
  }  // End the armed-versus-settling decision.
}  // End the delivery-monitor arming update.

// Detect continuous delivery shortfalls after spray-ready.
static void updateNozzleDeliveryMonitor(  // Update fast and normal delivery-fault timers from the pressure-derived flow estimate.
  float nozzleDpPsiNow,  // Accept current Nozzle Differential Pressure in PSI for diagnostic extrema.
  float modeledFlowNow,  // Accept modelled delivery in GPH, not measured nozzle flow.
  float requestedFlowNow,  // Accept requested delivery in GPH as the shortfall comparison reference.
  bool armCondition,  // Accept whether normal spray and valid model inputs permit monitoring.
  uint32_t nowMs,  // Accept the current uptime in milliseconds for settling and fault timing.
  bool &faultBefore,  // Return the entry fault state through this reference so a newly latched fault can be recognized.
  bool &latchedByFastPath,  // Return through this reference whether the severe-shortfall timer created the new fault.
  const RuntimeConfigSnapshot &cfg  // Read this control pass's delivery bypass, settling time and normal-shortfall delay.
){  // Begin delivery evaluation with the supplied inputs and output references.
  faultBefore = faultLatched;  // Save the fault state from before this update.
  latchedByFastPath = false;  // Start with no new fast-path fault attributed to this pass.
  if(cfg.nozzleDeliveryBypass){  // Apply the dedicated full-path delivery bypass before evaluating any pressure-derived fault.
    faultLatched = false;  // Clear the automatic delivery-fault timing-cut latch.
    nozzlePressureBoostCutRetention = false;  // Clear retained boost cut belonging to the delivery monitor.
    nozzleDeliveryFaultAtMs = 0;  // Clear the delivery fault's timing-cut start timestamp.
    resetNozzlePressureMonitorWindow();  // Discard settling time, shortfall timers and diagnostic pressure extrema.
    lastArmedRequestedFlowGph = 0.0f;  // Forget the request associated with the discarded monitoring window.
    return;  // Finish this update while the delivery monitor is bypassed.
  }  // End the delivery-bypass reset.

  if(!armCondition){  // Forget the previous request whenever the monitoring conditions are absent.
    lastArmedRequestedFlowGph = 0.0f;  // Reset the remembered request in GPH so a later armed window starts fresh.
  }else if(lastArmedRequestedFlowGph > 0.0f){  // Otherwise compare a positive remembered request with current demand.
    const float retargetThreshold = max(0.10f, lastArmedRequestedFlowGph * 0.05f);  // Require a demand rise exceeding the larger of 0.10 GPH or 5% before restarting settling.
    if(requestedFlowNow > lastArmedRequestedFlowGph + retargetThreshold){  // Detect an upward demand step large enough to need a new response allowance.
      resetNozzlePressureMonitorWindow();  // Restart settling and shortfall timing while retaining any already-confirmed fault.
      lastArmedRequestedFlowGph = requestedFlowNow;  // Remember the higher request in GPH for subsequent demand-step comparisons.
    }  // End the upward-demand-step reset.
  }  // End the request-history update.
  if(armCondition && lastArmedRequestedFlowGph <= 0.0f) lastArmedRequestedFlowGph = requestedFlowNow;  // Capture the first requested GPH when a new armed-condition window begins.

  updateNozzleMonitorArmState(armCondition, nowMs, cfg);  // Update the continuous settling gate before judging delivery.
  if(!nozzleMonitorArmedNow || requestedFlowNow <= 0.0f) return;  // Skip ratio calculations until settled and requested GPH is positive.

  if(nozzleDpMinSeenPsiNow < -0.5f || nozzleDpPsiNow < nozzleDpMinSeenPsiNow) nozzleDpMinSeenPsiNow = nozzleDpPsiNow;  // Record the first or lowest Nozzle Differential Pressure in PSI seen in this armed window.
  if(nozzleDpMaxSeenPsiNow < -0.5f || nozzleDpPsiNow > nozzleDpMaxSeenPsiNow) nozzleDpMaxSeenPsiNow = nozzleDpPsiNow;  // Record the first or highest Nozzle Differential Pressure in PSI seen in this armed window.

  const float deliveryRatio = modeledFlowNow / requestedFlowNow;  // Calculate modelled delivery as a fraction of requested flow; 1.0 means full demand is met.

  if(deliveryRatio < DEFAULT_DELIVERY_FAST_RATIO){  // Start the severe-shortfall path when modelled delivery is below 50% of demand.
    if(nozzleCriticalSince == 0) nozzleCriticalSince = nowMs;  // Remember the first millisecond of the current continuous severe shortfall.
    if(!faultLatched && elapsedMs(nozzleCriticalSince, nowMs) >= DEFAULT_DELIVERY_FAST_MS){  // Latch a new severe-shortfall fault only after 150 ms continuously below the fast threshold.
      faultLatched = true;  // Set the delivery fault that contributes timing cut through final safety resolution.
      latchedByFastPath = true;  // Identify the fast path as the source of this newly latched fault.
    }  // End the fast-fault confirmation.
  }else{  // Otherwise the severe shortfall has recovered.
    nozzleCriticalSince = 0;  // Reset its pending timer without clearing a confirmed fault.
  }  // End the fast delivery-shortfall path.

  if(deliveryRatio < DEFAULT_DELIVERY_NORMAL_RATIO){  // Start the normal shortfall path when modelled delivery is below 90% of demand.
    if(deliveryShortfallSince == 0) deliveryShortfallSince = nowMs;  // Remember the first millisecond of the current continuous normal shortfall.
    deliveryShortfallForMsNow = elapsedMs(deliveryShortfallSince, nowMs);  // Publish how long normal delivery has remained short, in milliseconds.
    if(!faultLatched && deliveryShortfallForMsNow >= cfg.deliveryFaultDelayMs) faultLatched = true;  // Latch a new delivery fault once the configured continuous-shortfall delay has elapsed.
  }else{  // Otherwise modelled delivery has recovered to at least the normal threshold.
    deliveryShortfallSince = 0;  // Cancel the pending normal-shortfall timer.
    deliveryShortfallForMsNow = 0;  // Clear the displayed normal-shortfall age.
  }  // End the normal delivery-shortfall path.

  if(!faultBefore && faultLatched){  // Record fault details only on the transition from clear to latched.
    nozzlePressureLastRealFaultPath = latchedByFastPath  // Select the recorded fault reason according to which shortfall timer won.
      ? NOZZLE_PRESSURE_PATH_CRITICAL_LOW  // Use the severe-shortfall reason when the fast timer latched the fault.
      : NOZZLE_PRESSURE_PATH_DELIVERY_SHORTFALL;  // Otherwise use the normal delivery-shortfall reason.
    nozzleDeliveryFaultAtMs = nowMs;  // Start the delivery fault's timing-cut pulse clock in milliseconds.
    nozzlePressureBoostCutRetention = true;  // Retain delivery-related boost cut until reboot or the dedicated bypass clears it.
    recordFaultHistory(latchedByFastPath ? "Nozzle Delivery Fault (Fast Shortfall)" : "Nozzle Delivery Fault (Shortfall)");  // Add the appropriate fast or normal shortfall description to Fault History once.
  }  // End newly latched delivery-fault recording.
}  // End the delivery-monitor update.

// Publish nozzle-safety status in fault, retention, bypass and monitoring order.
static void updateNozzlePressureStateMachine(bool nozzleDeliveryFaultNow, bool boostRetentionNow, bool monitorBypassNow){  // Choose nozzle safety status from the active delivery fault, retained boost cut and monitor-bypass flags.
  if(nozzleDeliveryFaultNow) nozzlePressureStateNow = NOZZLE_PRESSURE_STATE_TIMING_CUT;  // Give an active delivery fault the highest status priority as timing cut.
  else if(boostRetentionNow) nozzlePressureStateNow = NOZZLE_PRESSURE_STATE_BOOST_CUT_RETENTION;  // Otherwise show boost-cut retention if the delivery fault's pulse has cleared but retention remains.
  else if(monitorBypassNow) nozzlePressureStateNow = NOZZLE_PRESSURE_STATE_OVERRIDE;  // Otherwise show the monitor override when its bypass is enabled.
  else if(nozzlePressurePendingActive(nozzleDeliveryFaultNow)) nozzlePressureStateNow = NOZZLE_PRESSURE_STATE_PENDING;  // Otherwise show pending while a settled monitor is timing a shortfall.
  else if(nozzleMonitorArmedNow) nozzlePressureStateNow = NOZZLE_PRESSURE_STATE_ARMED;  // Otherwise show armed when the monitor is settled and ready to evaluate delivery.
  else nozzlePressureStateNow = NOZZLE_PRESSURE_STATE_IDLE;  // Show idle when no higher-priority nozzle-monitor state applies.
}  // End nozzle-pressure safety status selection.
