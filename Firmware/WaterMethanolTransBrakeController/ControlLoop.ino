// Main 10 ms Controller Orchestration
//
// This tab shows the complete order of one methanol control pass. Detailed work
// is delegated to the tab which owns that subject:
//
// 1. Copy one settings/Test Section snapshot.
// 2. Read pressure and low-level sensors.
// 3. Service the independent trans-brake.
// 4. Calculate nozzle flow references and the automatic spray request.
// 5. Apply pre-delivery safety and the pressure-ready sequence.
// 6. Choose the binary relay command from the qualified request and safety result.
// 7. Run delivery and restriction monitors.
// 8. Finalize safety, apply physical outputs, and publish diagnostics.
//
// The order is intentional. In particular, raw sensor electrical health is known
// before Test value forces, safety is known before the Snow solenoid opens, and a
// delivery fault which latches this pass is included before final outputs.

#if PUMP_VARIABLE_CONTROL_ENABLED  // Preserve the former motor-driver learning implementation for a future explicit PWM restoration.
// The feedback controller uses bounded rates instead of claiming a measured AEM
// duty-to-flow curve. A target-based electrical floor gets the pump command ahead
// of rapidly rising demand, while pressure feedback remains the authority which
// adds command for a real delivery shortfall and trims real overdelivery.
static float flowAutoTuneScale = 1.0f;  // Scale ordinary correction speeds from one tenth to the existing maximum without changing emergency recovery.
static float flowAutoTuneTargetGph = 0.0f;  // Remember the fixed requested flow used to judge repeated over/undershoot.
static uint32_t flowAutoTuneTargetSinceMs = 0;  // Require a stable target before learning from pressure response.
static int8_t flowAutoTuneLastSide = 0;  // Remember the last confirmed below-target or above-target flow excursion.
static int8_t flowAutoTunePendingSide = 0;  // Track a possible excursion until it lasts long enough to exclude brief noise.
static uint32_t flowAutoTunePendingSinceMs = 0;  // Time the current out-of-band observation.
static uint32_t flowAutoTuneLastReversalMs = 0;  // Limit oscillation learning to repeated corrections close together in time.
static uint8_t flowAutoTuneReversals = 0;  // Count confirmed reversals at the same requested operating point.
static uint32_t flowAutoTuneInBandSinceMs = 0;  // Time sustained quiet operation before slowly restoring correction speed.
static uint32_t flowAutoTuneLastRecoveryMs = 0;  // Limit quiet-operation recovery to one small increase per second.

// Adapt ordinary correction speed from normal measured response without issuing test pulses or changing safety thresholds.
static float updateFlowAutoTuneScale(float requestedGph, float deliveredGph, float deadbandGph, bool eligible, uint32_t nowMs){  // Return the bounded correction-speed multiplier for this control pass.
  if(!eligible || !isfinite(requestedGph) || requestedGph <= 0.0f || !isfinite(deliveredGph) || deliveredGph < 0.0f){  // Reject idle, prime, forces, degraded operation and invalid measurement paths.
    flowAutoTuneTargetGph = 0.0f;  // Require fresh target qualification after the excluded condition ends.
    flowAutoTuneLastSide = 0;  // Do not carry an apparent oscillation across an invalid measurement interval.
    flowAutoTunePendingSide = 0;  // Discard an unconfirmed excursion.
    flowAutoTuneReversals = 0;  // Discard the incomplete oscillation count.
    flowAutoTuneInBandSinceMs = 0;  // Do not count idle time as stable delivery.
    return 1.0f;  // Preserve the existing correction behavior outside eligible normal feedback.
  }  // End excluded-operation handling.
  if(flowAutoTuneTargetGph <= 0.0f || fabsf(requestedGph - flowAutoTuneTargetGph) > flowAutoTuneTargetGph * 0.01f){  // Treat a requested-flow change above one percent as a new operating point.
    flowAutoTuneTargetGph = requestedGph;  // Associate new observations with the current request.
    flowAutoTuneTargetSinceMs = nowMs;  // Begin the half-second stable-target qualification interval.
    flowAutoTuneLastSide = 0;  // A demand change is not evidence of control oscillation.
    flowAutoTunePendingSide = 0;  // Start a fresh excursion observation for this request.
    flowAutoTuneLastReversalMs = 0;  // Discard reversal timing from the previous operating point.
    flowAutoTuneReversals = 0;  // Discard any partial cycle from the previous request.
    flowAutoTuneInBandSinceMs = 0;  // Require newly observed quiet operation before increasing speed.
    return 1.0f;  // Use full existing correction rates immediately when demand changes; never wait for learning before responding.
  }  // End operating-point qualification.
  if(elapsedMs(flowAutoTuneTargetSinceMs, nowMs) < 500U) return 1.0f;  // Keep full correction speed during the first half-second of a new or moving target.
  const int8_t side = deliveredGph < requestedGph - deadbandGph ? -1 : (deliveredGph > requestedGph + deadbandGph ? 1 : 0);  // Classify only errors outside the existing flow deadband.
  if(side == 0){  // Recover aggressiveness only from continuously quiet normal delivery.
    flowAutoTunePendingSide = 0;  // A return to the acceptable band cancels a brief excursion.
    if(flowAutoTuneInBandSinceMs == 0) flowAutoTuneInBandSinceMs = nowMs;  // Start the quiet-operation clock.
    if(elapsedMs(flowAutoTuneInBandSinceMs, nowMs) >= 10000U && elapsedMs(flowAutoTuneLastRecoveryMs, nowMs) >= 1000U){  // Require ten quiet seconds, then allow at most one small recovery step per second.
      flowAutoTuneScale = min(1.0f, flowAutoTuneScale + 0.02f);  // Slowly return toward the original maximum correction rates without exceeding them.
      flowAutoTuneLastRecoveryMs = nowMs;  // Record this recovery step so control-loop frequency cannot speed it up.
    }  // End quiet-operation recovery.
    return flowAutoTuneScale;  // Keep duty inside the existing deadband without injecting a tuning movement.
  }  // End acceptable-flow handling.
  flowAutoTuneInBandSinceMs = 0;  // Stop counting quiet time while flow is outside the acceptable band.
  if(side != flowAutoTunePendingSide){  // Start a new noise-qualified observation when the error side changes.
    flowAutoTunePendingSide = side;  // Remember which side is currently being confirmed.
    flowAutoTunePendingSinceMs = nowMs;  // Require this excursion to last one hundred milliseconds.
  }else if(elapsedMs(flowAutoTunePendingSinceMs, nowMs) >= 100U && side != flowAutoTuneLastSide){  // Accept a correction reversal only after a sustained excursion.
    if(flowAutoTuneLastSide != 0){  // The first observed error establishes direction rather than proving oscillation.
      flowAutoTuneReversals = flowAutoTuneLastReversalMs != 0 && elapsedMs(flowAutoTuneLastReversalMs, nowMs) <= 4000U ? flowAutoTuneReversals + 1U : 1U;  // Count repeated reversals within four seconds as one hunting sequence.
      flowAutoTuneLastReversalMs = nowMs;  // Record this confirmed reversal for the next comparison.
      if(flowAutoTuneReversals >= 2U){  // Require both an overshoot and a correction back before reducing aggressiveness.
        flowAutoTuneScale = max(0.10f, flowAutoTuneScale * 0.5f);  // Halve fine correction speeds while preserving a minimum tenth of their original rates.
        flowAutoTuneReversals = 0;  // Require another complete observed cycle before reducing speed again.
      }  // End repeated-overshoot damping.
    }  // End the established-direction requirement.
    flowAutoTuneLastSide = side;  // Retain this confirmed side so remaining on one side cannot repeatedly damp the controller.
  }  // End excursion confirmation.
  return flowAutoTuneScale;  // Supply the learned bounded correction multiplier for this pass.
}  // End automatic feedback damping.

// Learn bounded starting-duty corrections from healthy spray; feedback and safety remain authoritative.
static bool pumpTrimEventBad = true;  // Do not accept learning until a new normal spray event starts.
static bool pumpTrimEventChanged = false;  // Save only events that actually changed learning.
static uint32_t pumpTrimStableSinceMs = 0;  // Time a continuous stable delivery observation.
static float pumpTrimStableFlow = 0.0f;  // Anchor the requested flow throughout one learning window.
static float pumpTrimStableMap = 0.0f;  // Anchor actual manifold pressure throughout one learning window.
static float pumpTrimDutyMin = 0.0f;  // Reject a window whose duty is still moving substantially.
static float pumpTrimDutyMax = 0.0f;  // Track the upper duty bound over that same window.
static float pumpTrimDutySum = 0.0f;  // Average accepted duty observations instead of taking one noisy endpoint.
static uint32_t pumpTrimDutyCount = 0;  // Count samples in the current stable window.
static float pumpTrimSeedTargetGph = 0.0f;  // Detect target changes without delaying immediate feedback.

// Fingerprint only settings that change the relationship between sensed pressure, requested flow and pump command.
static uint32_t pumpTrimConfigSignature(const RuntimeConfigSnapshot &cfg){  // Build the same signature at boot and during operation.
  const float values[] = {cfg.nozzleRatedGphAt100Psi, cfg.methanolPctVol, cfg.mapDivRatio, cfg.lineDivRatio,  // Include nozzle, mixture and both electrical dividers.
    cfg.mapKpaPerV, cfg.mapKpaOffsetHpt, cfg.linePsiPerV, cfg.linePsiOffset, cfg.lineLowVolts, cfg.lineHighVolts,  // Include both sensor conversion equations and validity endpoints.
    cfg.lineMinPsi, cfg.lineMaxPsi, cfg.adcInputGain, cfg.adcInputOffsetV};  // Invalidate learning after pressure calibration changes.
  float adcCurve[ADC_CURVE_PTS];  // Include the retained optional board-correction curve in learning's calibration identity.
  copyAdcCurveOutSnapshot(adcCurve);  // Copy one coherent curve without holding its lock during hashing.
  uint32_t hash = 2166136261U;  // Start the deterministic FNV-1a fingerprint.
  const uint8_t *bytes = reinterpret_cast<const uint8_t *>(values);  // Read initialized float bytes without hashing structure padding.
  for(size_t i = 0; i < sizeof(values); ++i) hash = (hash ^ bytes[i]) * 16777619U;  // Fold every setting byte into the configuration identity.
  const uint8_t *curveBytes = reinterpret_cast<const uint8_t *>(adcCurve);  // Include all optional ADC correction points.
  for(size_t i = 0; i < sizeof(adcCurve); ++i) hash = (hash ^ curveBytes[i]) * 16777619U;  // Discard learned duty corrections if board calibration changes.
  return hash;  // Spray-curve edits need no invalidation because every cell also verifies actual requested GPH and MAP.
}  // End trim configuration fingerprinting.

static bool pumpTrimInputsNormal(const RuntimeConfigSnapshot &cfg){  // Never apply or train learned corrections through a test substitution or a disabled monitor.
  return cfg.forceLevelMode == 0 && cfg.forcePumpMode == 0 && cfg.forceSolenoidMode == 0 &&  // Require real level and automatically controlled spray outputs.
    cfg.forceMapKpa < 0.0f && cfg.forceLinePsi < 0.0f && cfg.forceNozzleDpPsi < 0.0f && cfg.forceBaroKpa < 0.0f &&  // Require actual pressure measurements and the normal barometric reference.
    !cfg.forceBoostCut && !cfg.forceTimingCut && !cfg.forceNozzleDeliveryFault && !cfg.forceSprayResponseFault &&  // Exclude deliberately commanded cut or delivery faults.
    !cfg.forceNozzleRestrictionWarning && !cfg.forceMapSensorElectricalFault && !cfg.forceLineSensorElectricalFault &&  // Exclude all manually generated monitor faults.
    !cfg.lowLevelSafetyBypass && !cfg.sprayResponseBypass && !cfg.nozzleDeliveryBypass && !cfg.mapSensorMonitorBypass &&  // Require normal level, response, delivery and MAP protection.
    !cfg.lineSensorMonitorBypass && !cfg.sensorFaultSafetyBypass && !cfg.nozzleRestrictionMonitorBypass && !cfg.degradedLinearSprayMode;  // Require the remaining pressure monitors and normal feedback mode.
}  // End normal-input qualification.

static void publishPumpTrimSave(){  // Hand off a complete accepted table or explicit empty reset.
  portENTER_CRITICAL(&pumpTrimMux);  // Exclude the web writer while copying the small record.
  pumpTrimPendingSave = pumpTrimGoodState;  // Queue only the accepted table, never a partially learned event.
  pumpTrimPrefsDirty = true;  // Request one deferred Preferences write.
  portEXIT_CRITICAL(&pumpTrimMux);  // Never write flash while holding this lock.
}  // End accepted-table publication.

void requestPumpTrimReset(){  // Called by the web API; the control task performs the actual reset.
  portENTER_CRITICAL(&pumpTrimMux);  // Synchronize the one-shot command with the control task.
  pumpTrimResetRequested = true;  // Queue one deliberate reset.
  portEXIT_CRITICAL(&pumpTrimMux);  // Release the short handoff lock.
}  // End the reset request.

static void beginPumpTrimPass(const RuntimeConfigSnapshot &cfg){  // Apply resets and configuration invalidation before any learned correction can be used.
  bool reset = false;  // Begin with no consumed reset command.
  portENTER_CRITICAL(&pumpTrimMux);  // Read and clear the command as one operation.
  reset = pumpTrimResetRequested;  // Copy the API's one-shot request.
  pumpTrimResetRequested = false;  // Consume this request without losing a later one.
  portEXIT_CRITICAL(&pumpTrimMux);  // Release the handoff before control calculations.
  const uint32_t signature = pumpTrimConfigSignature(cfg);  // Match learning against the current coherent configuration.
  if(reset || pumpTrimState.version != 1U || pumpTrimState.configSignature != signature){  // Discard absent, incompatible or explicitly reset learning.
    pumpTrimState = {};  // Populate every hidden bin with an unlearned zero correction.
    pumpTrimState.version = 1U;  // Mark the current saved layout.
    pumpTrimState.configSignature = signature;  // Associate future learning with the current setup.
    pumpTrimState.correctionScale = 1.0f;  // Restore the original fine-correction rates.
    pumpTrimGoodState = pumpTrimState;  // Erase previously accepted learning as well as this event's work.
    flowAutoTuneScale = 1.0f;  // Apply the original rates immediately.
    flowAutoTuneTargetGph = 0.0f;  // Require fresh oscillation qualification after a reset.
    pumpTrimEventBad = true;  // Wait for a new event instead of relearning the reset event.
    pumpTrimEventChanged = false;  // Do not save discarded observations.
    pumpTrimStableSinceMs = 0;  // Discard any incomplete stable window.
    pumpTrimSeedTargetGph = 0.0f;  // Do not carry an old operating point into lookup.
    publishPumpTrimSave();  // Persist an empty versioned table so old learning cannot return after reboot.
  }  // End reset and configuration invalidation.
}  // End pre-control trim maintenance.

static uint8_t pumpTrimCellIndex(float targetPct){  // Choose the nearest ten-percent demand bin.
  return (uint8_t)clampf(floorf(targetPct / 10.0f + 0.5f), 0.0f, 10.0f);  // Bound the index at both ends of the fixed table.
}  // End operating-point indexing.

static float learnedPumpDuty(float targetPct, float requestedGph, float mapKpa, float floorPct){  // Return a bounded starting command, never a new persistent duty floor.
  const PumpTrimCell &cell = pumpTrimState.cells[pumpTrimCellIndex(targetPct)];  // Read the nearest previously observed operating point.
  if(cell.samples == 0U || fabsf(cell.flowGph - requestedGph) > requestedGph * 0.05f || fabsf(cell.mapKpa - mapKpa) > 5.0f) return floorPct;  // Use normal control when this flow or manifold pressure has not been learned nearby.
  return clampf(floorPct + cell.offsetPct, floorPct, 100.0f);  // Add at most the saved twenty-point correction, bounded by full output.
}  // End conservative learned starting-duty lookup.

static void finishPumpTrimPass(bool started, bool ended, bool requested, bool healthy, bool eligible, float targetPct,  // Receive final event and safety decisions rather than trusting pre-monitor state.
  float requestedGph, float deliveredGph, float deadbandGph, float mapKpa, float dutyPct, float floorPct, uint32_t nowMs){  // Use the ESP32's local measured pressure model and applied pump command.
  if(started){  // Begin a new spray event with the last accepted table.
    pumpTrimState = pumpTrimGoodState;  // Ensure rejected observations from earlier events cannot leak into this event.
    flowAutoTuneScale = pumpTrimState.correctionScale;  // Restore the accepted bounded damping multiplier.
    pumpTrimEventBad = false;  // Allow learning unless this event later encounters a fault or test condition.
    pumpTrimEventChanged = false;  // Require a real learning change before saving.
    pumpTrimStableSinceMs = 0;  // Prime time is not a stable open-nozzle learning window.
  }  // End event initialization.
  if((requested || ended) && !healthy) pumpTrimEventBad = true;  // Reject the whole event if its measurements, safety or controls become invalid.
  if(ended){  // Commit only after the event has completed normally.
    if(!pumpTrimEventBad && pumpTrimEventChanged){  // Keep incomplete or faulted runs out of the persisted table.
      pumpTrimState.correctionScale = flowAutoTuneScale;  // Save the accepted event's fine-correction damping.
      pumpTrimGoodState = pumpTrimState;  // Promote all observations together as one good run.
      publishPumpTrimSave();  // Let the web task write flash after the event.
    }else{  // Discard an unqualified or unchanged event.
      pumpTrimState = pumpTrimGoodState;  // Restore previously accepted operating-point cells.
      flowAutoTuneScale = pumpTrimState.correctionScale;  // Do not retain damping learned from a bad event.
    }  // End event acceptance.
    pumpTrimStableSinceMs = 0;  // Start any future event with a fresh stability observation.
    return;  // Do not learn from an event-ending idle sample.
  }  // End completed-event handling.
  if(!requested || !eligible || pumpTrimEventBad || !isfinite(mapKpa) || !isfinite(dutyPct) || fabsf(deliveredGph - requestedGph) > deadbandGph){  // Train only while valid local feedback is steadily meeting the requested flow.
    pumpTrimStableSinceMs = 0;  // Require a new uninterrupted stable window after an exclusion or delivery error.
    return;  // Leave the accepted table untouched.
  }  // End learning exclusions.
  if(flowAutoTuneScale != pumpTrimState.correctionScale) pumpTrimEventChanged = true;  // Retain valid damping changes when this event completes.
  if(pumpTrimStableSinceMs == 0 || fabsf(requestedGph - pumpTrimStableFlow) > requestedGph * 0.01f || fabsf(mapKpa - pumpTrimStableMap) > 2.0f){  // Anchor each learning window to a steady target and actual manifold pressure.
    pumpTrimStableSinceMs = nowMs;  // Start a two-second observation without holding up normal control.
    pumpTrimStableFlow = requestedGph;  // Record the target associated with these observations.
    pumpTrimStableMap = mapKpa;  // Record physical manifold pressure, not a forced request.
    pumpTrimDutyMin = dutyPct;  // Begin the observed duty range.
    pumpTrimDutyMax = dutyPct;  // Initialize the upper duty bound.
    pumpTrimDutySum = 0.0f;  // Begin a fresh mean-duty calculation.
    pumpTrimDutyCount = 0;  // Discard samples from the previous operating point.
  }  // End stable-window initialization.
  pumpTrimDutyMin = min(pumpTrimDutyMin, dutyPct);  // Track downward duty movement.
  pumpTrimDutyMax = max(pumpTrimDutyMax, dutyPct);  // Track upward duty movement.
  if(pumpTrimDutyMax - pumpTrimDutyMin > 2.0f){  // Do not learn while the controller is still adjusting by more than two duty points.
    pumpTrimStableSinceMs = 0;  // Restart qualification on the next eligible pass.
    return;  // Leave learning unchanged.
  }  // End duty-stability rejection.
  pumpTrimDutySum += dutyPct;  // Add this applied command to the mean.
  ++pumpTrimDutyCount;  // Count one qualified observation.
  if(elapsedMs(pumpTrimStableSinceMs, nowMs) < 2000U) return;  // Require two full stable seconds before updating a cell.
  PumpTrimCell &cell = pumpTrimState.cells[pumpTrimCellIndex(targetPct)];  // Update only the operating point actually visited.
  const float observedOffset = clampf(pumpTrimDutySum / pumpTrimDutyCount - floorPct, 0.0f, 20.0f);  // Learn a bounded correction above the unchanged electrical floor.
  const bool samePoint = cell.samples > 0U && fabsf(cell.flowGph - requestedGph) <= requestedGph * 0.05f && fabsf(cell.mapKpa - mapKpa) <= 5.0f;  // Do not mix observations from materially different flow or boost.
  const float oldOffset = samePoint ? cell.offsetPct : 0.0f;  // Begin a new local operating point from zero correction.
  cell.offsetPct = clampf(oldOffset + clampf((observedOffset - oldOffset) * 0.25f, -2.0f, 2.0f), 0.0f, 20.0f);  // Learn gradually with a two-point maximum step per accepted window.
  cell.flowGph = requestedGph;  // Retain the actual requested flow for future lookup qualification.
  cell.mapKpa = mapKpa;  // Retain actual manifold pressure to prevent atmospheric-to-boost confusion.
  cell.samples = samePoint ? min(cell.samples + 1U, (uint32_t)1000000U) : 1U;  // Mark observed cells while bounding their sample counter.
  pumpTrimEventChanged = true;  // Save these observations only if the complete event stays healthy.
  pumpTrimStableSinceMs = 0;  // Begin a fresh two-second window for any later adjustment.
}  // End hidden learned pump-trim processing.
#endif  // Relay builds do not compile or execute pump-duty learning.


static bool nozzlePressurePendingActive(bool nozzleDeliveryFaultNow);  // Declares nozzlePressurePendingActive for use by the controller.
static void updateNozzleDeliveryMonitor(float nozzleDpPsiNow, float modeledFlowNow, float requestedFlowNow,  // Continues the parameter list for updateNozzleDeliveryMonitor.
  bool armCondition, uint32_t nowMs, bool &faultBefore, bool &latchedByFastPath,  // Continues the parameter list for the helper declared above.
  const RuntimeConfigSnapshot &cfg);  // Continues the expression from the preceding line.


// Select automatic relay demand independently from pressure-model error or stored PWM trims.
static float automaticPumpRelayDemand(bool sprayRequested, bool automaticSafetyStop){  // Return the single ON level only for a qualified request with no automatic stop.
  return sprayRequested && !automaticSafetyStop ? 100.0f : 0.0f;  // Never represent a partial pump command.
}

static void controlTask(void*){  // Defines controlTask and starts its implementation block.
  // State which belongs to one continuous automatic spray request.
  uint32_t lastControlMs = millis();  // Performs the timing or task operation needed by this controller step.
  uint32_t sprayResponseStartedMs = 0;  // Declares sprayResponseStartedMs for use by the controller.
  uint32_t readyDwellStartedMs = 0;  // Declares readyDwellStartedMs for use by the controller.
  float feedbackPumpDutyPct = 0.0f;  // Declares feedbackPumpDutyPct for use by the controller.

  for(;;){  // Repeats the following work while this loop condition allows it.
    // Include the complete control pass, including serial diagnostics, in the
    // timing record so a stalled UART or another task cannot hide in the log.
    const uint32_t passStartUs = micros();  // Performs the timing or task operation needed by this controller step.
    // Use one coherent settings snapshot for this complete pass. Web/API changes
    // therefore become visible together on the following pass.
    RuntimeConfigSnapshot cfg;  // Declares cfg for use by the controller.
    copyRuntimeConfigSnapshot(cfg);

    // Measure the control-service interval for latency diagnostics. Unsigned subtraction is
    // wrap safe, and a minimum of 1 ms avoids a zero-time update.
    const uint32_t now = millis();  // Performs the timing or task operation needed by this controller step.
    const uint32_t dtMs = max(1UL, elapsedMs(lastControlMs, now));  // Declares dtMs for use by the controller.
    lastControlMs = now;  // Updates lastControlMs for the next controller pass.
    controlLoopGapMs = dtMs;  // Updates controlLoopGapMs for the next controller pass.
    if(dtMs > 20U) controlLoopLateCount = controlLoopLateCount + 1U;  // Checks this condition before allowing the following operation.

    // Read both pressure channels. The helper returns raw electrical validity,
    // the active barometric reference in PSI, and the runtime failed-line mode.
    float baroPsiRef = 0.0f;  // Declares baroPsiRef for use by the controller.
    bool mapElectricalOutOfRange = false;  // Declares mapElectricalOutOfRange for use by the controller.
    bool lineElectricalOutOfRange = false;  // Declares lineElectricalOutOfRange for use by the controller.
    bool degradedLinearSprayModeNow = false;  // Declares Degraded Linear Spray Mode for use by the controller.
    updatePressureSensorInputs(cfg, now, baroPsiRef, mapElectricalOutOfRange,  // Calls updatePressureSensorInputs to perform this controller operation.
      lineElectricalOutOfRange, degradedLinearSprayModeNow);  // Continues the expression from the preceding line.
    const bool mapSensorFaultForSafety = mapSensorElectricalFault || cfg.forceMapSensorElectricalFault;  // Include the physical MAP fault or its explicit Test trigger in this pass.
    const bool lineSensorFaultForSafety = lineSensorElectricalFault || cfg.forceLineSensorElectricalFault;  // Include the physical line fault or its explicit Test trigger in this pass.

    // Read the independent low-fluid switch and its Test Section force.
    const bool levelLow = updateFluidLevelInput(cfg, now);  // Declares levelLow for use by the controller.

    // The trans-brake is independent but shares this deterministic 10 ms service
    // task. Its GPIO18 pulse timing runs from its own esp_timer callbacks.
    transbrakeService(cfg, now, micros());  // Performs the timing or task operation needed by this controller step.

    // Nozzle Differential Pressure is line gauge pressure plus ambient absolute
    // pressure minus manifold absolute pressure, with all terms converted to PSI.
    // An explicit Force MAP is a deliberate Test Section replacement for the
    // control-side manifold value, so the same forced value must participate in
    // bench differential-pressure and flow-model calculations. It still remains
    // separate from the physical MAP value used by the real Boost gauge.
    const float mapKpaForNozzleDp = (cfg.forceNozzleDpPsi >= 0.0f || cfg.forceMapKpa >= 0.0f)  // Declares mapKpaForNozzleDp for use by the controller.
      ? mapKpaControl : mapKpaMeasuredControl;  // Continues the conditional expression from the preceding line.
    const float nozzleDpPsiNow = (linePsiControl + baroPsiRef) - mapKpaForNozzleDp * 0.1450377377f;  // Declares nozzleDpPsiNow for use by the controller.

    // Correct the user-entered water GPH nozzle rating for mixture density before
    // calculating target and pressure-modelled available flow.
    const float densityNow = mixtureDensityForMethanolPct(cfg.methanolPctVol);  // Declares densityNow for use by the controller.
    const float correctedReferenceNow = correctedNozzleReferenceGph(cfg.nozzleRatedGphAt100Psi, densityNow);  // Declares correctedReferenceNow for use by the controller.
    // Model validity uses immediate raw electrical health unless that exact
    // pressure value has been deliberately replaced by a Test Section force.
    // A forced sensor value is valid for a bench runtime simulation, while an
    // explicit sensor-fault trigger still invalidates the model as expected.
    // Direct output forces and failed-line mode continue to make delivery
    // modelling unavailable.
    const bool mapModelInputValid = !cfg.forceMapSensorElectricalFault &&  // Require the explicit MAP fault trigger to remain absent.
      (cfg.forceNozzleDpPsi >= 0.0f || cfg.forceMapKpa >= 0.0f || !mapElectricalOutOfRange);  // Accept a direct DP, MAP force, or healthy physical MAP input.
    const bool lineModelInputValid = !cfg.forceLineSensorElectricalFault &&  // Require the explicit line-pressure fault trigger to remain absent.
      (cfg.forceNozzleDpPsi >= 0.0f || cfg.forceLinePsi >= 0.0f || !lineElectricalOutOfRange);  // Accept a direct DP, line force, or healthy physical line input.
    const bool pressureModelInputsValid = mapModelInputValid && lineModelInputValid;  // Require both pressure terms unless a direct DP force supplies the full model input.
    const bool degradedLineSensorMode = degradedLinearSprayModeNow && lineSensorFaultForSafety && !mapSensorFaultForSafety;  // Allow Degraded Linear Spray Mode to run only with a failed line signal and healthy MAP.
    const bool flowModelValidNow = pressureModelInputsValid && !degradedLineSensorMode && cfg.forcePumpMode == 0 && cfg.forceSolenoidMode == 0;  // Declares flowModelValidNow for use by the controller.
    const float modeledFullOpenNow = flowModelValidNow ? fullOpenModeledFlowGph(nozzleDpPsiNow, correctedReferenceNow) : 0.0f;  // Declares modeledFullOpenNow for use by the controller.
    mixtureDensityGPerCc = densityNow;  // Updates mixtureDensityGPerCc for the next controller pass.
    correctedNozzleFlowGph = correctedReferenceNow;  // Updates correctedNozzleFlowGph for the next controller pass.

    // Convert filtered MAP into the normal percentage curve, apply the optional
    // target ceiling, and translate the result into requested GPH.
    const float rawCurve = curveLookupTargetPct(mapKpaControl);  // Declares rawCurve for use by the controller.
    const float curvePctNow = clampf(rawCurve, 0.0f, 100.0f);  // Declares curvePctNow for use by the controller.
    const float automaticTargetPct = clampf(curvePctNow, 0.0f, cfg.targetClampPct);  // Declares automaticTargetPct for use by the controller.
    const float requestedFlowNow = targetFlowForPercent(automaticTargetPct, correctedReferenceNow);  // Declares requestedFlowNow for use by the controller.
    const float degradedPumpDutyPct = degradedPumpDutyForMapKpa(mapKpaControl);  // Declares degradedPumpDutyPct for use by the controller.
    curvePctLive = curvePctNow;  // Updates curvePctLive for the next controller pass.
    targetFlowGph = requestedFlowNow;  // Updates targetFlowGph for the next controller pass.

    // Cache absolute Snow-solenoid force meanings for the safety and final-output
    // stages. These forces do not create sprayRequested.
    const bool solenoidForcedOff = cfg.forceSolenoidMode == 1;  // Declares solenoidForcedOff for use by the controller.
    const bool solenoidForcedOn = cfg.forceSolenoidMode == 2;  // Declares solenoidForcedOn for use by the controller.
    // Direct output forces never manufacture an automatic spray request.
    bool sprayEventStarted = false;  // Declares sprayEventStarted for use by the controller.
    bool sprayEventEnded = false;  // Declares sprayEventEnded for use by the controller.
    bool sprayReentered = false;  // Declares sprayReentered for use by the controller.
    // A Test MAP force is an intentional replacement value. Otherwise, startup
    // arming and every fresh request require an immediately usable raw MAP signal.
    // A confirmed, non-bypassed MAP fault additionally revokes an established arm.
    const bool mapRequestQualificationBypassed = cfg.forceMapKpa >= 0.0f ||  // Declares mapRequestQualificationBypassed for use by the controller.
      cfg.mapSensorMonitorBypass || cfg.sensorFaultSafetyBypass;  // Continues the condition being evaluated by the surrounding controller logic.
    const bool mapRequestInputUsable = mapRequestQualificationBypassed || (!mapElectricalOutOfRange && !cfg.forceMapSensorElectricalFault);  // Require a healthy physical or explicitly bypassed MAP path.
    const bool mapFaultConfirmedForRequest = cfg.forceMapKpa < 0.0f &&  // Declares mapFaultConfirmedForRequest for use by the controller.
      mapSensorFaultForSafety && !cfg.mapSensorMonitorBypass && !cfg.sensorFaultSafetyBypass;  // Continues the condition being evaluated by the surrounding controller logic.
    // Remember the spray/prime context before a confirmed MAP fault tears down
    // the request and ready latch. Electrical safety still owes that active
    // event its timing-cut pulse even though its fluid outputs are now stopped.
    const bool sensorFaultSprayContextBeforeRequestUpdate =  // Declares sensorFaultSprayContextBeforeRequestUpdate for use by the controller.
      sprayRequestedNow || pressureBuildActive || pressureReady;  // Continues the condition being evaluated by the surrounding controller logic.
    const bool sprayRequested = updateSprayRequestState(degradedLineSensorMode,  // Continues the parameter list for sprayRequested.
      degradedPumpDutyPct, automaticTargetPct, mapRequestInputUsable,  // Continues the expression from the preceding line.
      mapFaultConfirmedForRequest, mapRequestQualificationBypassed, now, sprayEventStarted,  // Continues the expression from the preceding line.
      sprayEventEnded, sprayReentered);  // Continues the expression from the preceding line.
    sprayRequestedNow = sprayRequested;  // Updates sprayRequestedNow for the next controller pass.

    // A new normal request begins with full pump command so line pressure can be
    // built while the normally closed Snow solenoid remains shut. Failed-line
    // mode begins directly at its calculated open-loop duty instead.
    if(sprayEventStarted){  // Checks this condition before allowing the following operation.
      feedbackPumpDutyPct = 100.0f;  // Updates feedbackPumpDutyPct for the next controller pass.
      sprayResponseStartedMs = now;  // Updates sprayResponseStartedMs for the next controller pass.
      readyDwellStartedMs = 0;  // Updates readyDwellStartedMs for the next controller pass.
      pressureReady = false;  // Updates pressureReady for the next controller pass.
    }  // Closes the current code block or declaration.
    // A short re-entry hold preserves useful state while both fluid outputs are
    // physically off. Only expiry of that hold ends the continuous event.
    if(sprayEventEnded){  // Checks this condition before allowing the following operation.
      feedbackPumpDutyPct = 0.0f;  // Updates feedbackPumpDutyPct for the next controller pass.
      sprayResponseStartedMs = 0;  // Updates sprayResponseStartedMs for the next controller pass.
      readyDwellStartedMs = 0;  // Updates readyDwellStartedMs for the next controller pass.
      pressureReady = false;  // Updates pressureReady for the next controller pass.
    }  // Closes the current code block or declaration.

    // Retained pressure-ready is useful only while line pressure remains close
    // to the saved proof threshold. Check both the output-off hold and the exact
    // pass which returns from it; a pressure drop arriving with the new MAP
    // sample must not slip through and reopen the solenoid without a fresh prime.
    if((sprayReentryHoldActive || sprayReentered) && pressureReady && !degradedLineSensorMode){  // Checks this condition before allowing the following operation.
      const float releasePsi = max(0.0f,  // Continues the parameter list for releasePsi.
        cfg.sprayEnableLineTargetPsi - REENTRY_READY_RELEASE_HYSTERESIS_PSI);  // Continues the expression from the preceding line.
      if(linePsiControl < releasePsi){  // Checks this condition before allowing the following operation.
        pressureReady = false;  // Updates pressureReady for the next controller pass.
        readyDwellStartedMs = 0;  // Updates readyDwellStartedMs for the next controller pass.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.

    // Re-entry with lost pressure starts a fresh response window and full prime.
    // If readiness survived, feedback state is retained and the demand floor
    // below advances it immediately to the new requested level.
    if(sprayReentered){  // Checks this condition before allowing the following operation.
      if(degradedLineSensorMode){  // Checks this condition before allowing the following operation.
        feedbackPumpDutyPct = 100.0f;  // Updates feedbackPumpDutyPct for the next controller pass.
      }else if(!pressureReady){  // Defines if and starts its implementation block.
        feedbackPumpDutyPct = 100.0f;  // Updates feedbackPumpDutyPct for the next controller pass.
        sprayResponseStartedMs = now;  // Updates sprayResponseStartedMs for the next controller pass.
        readyDwellStartedMs = 0;  // Updates readyDwellStartedMs for the next controller pass.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.

    // Resolve bypasses, electrical faults, low level, auto-clear timers, and
    // retained cuts before pressure-ready or delivery control may proceed.
    bool mapSensorFaultEffective = false;  // Declares mapSensorFaultEffective for use by the controller.
    bool lineSensorFaultEffective = false;  // Declares lineSensorFaultEffective for use by the controller.
    bool lowLevelEffective = false;  // Declares lowLevelEffective for use by the controller.
    bool automaticSafetyStop = updateSafetyBeforeDeliveryMonitor(cfg, now,  // Continues the parameter list for automaticSafetyStop.
      degradedLinearSprayModeNow, degradedLineSensorMode, sprayRequested,  // Continues the expression from the preceding line.
      sensorFaultSprayContextBeforeRequestUpdate, solenoidForcedOn, levelLow,  // Continues the expression from the preceding line.
      readyDwellStartedMs, mapSensorFaultEffective,  // Continues the expression from the preceding line.
      lineSensorFaultEffective, lowLevelEffective);  // Continues the expression from the preceding line.

    // Resolve a preliminary solenoid state for the current model calculation.
    // It is resolved again after the ready latch below because readiness can
    // legitimately change during this same pass.
    bool finalSolenoidOpen = resolveFinalSolenoidCommand(cfg, sprayRequested,  // Continues the parameter list for finalSolenoidOpen.
      degradedLineSensorMode, automaticSafetyStop);  // Continues the expression from the preceding line.

    // The model reports delivered flow only when its inputs are valid and the
    // final binary Snow solenoid command is open.
    float modeledDeliveryNow = (flowModelValidNow && finalSolenoidOpen) ? modeledFullOpenNow : 0.0f;  // Declares modeledDeliveryNow for use by the controller.

    // A safety stop, a released request, a failed-line degraded path, or the
    // response bypass makes the old pressure-build timer inapplicable. Clear it
    // while that condition is active. If the same automatic request later
    // recovers from a temporary safety stop, the first healthy pass below starts
    // a genuinely fresh response window instead of timing the whole interrupted
    // interval. This prevents low-level recovery from immediately inheriting a
    // stale Spray Response Timeout Fault.
    const bool normalPressureResponseWindow = sprayRequested && !pressureReady &&  // Declares normalPressureResponseWindow for use by the controller.
      !cfg.sprayResponseBypass && !degradedLineSensorMode && !automaticSafetyStop;  // Continues the condition being evaluated by the surrounding controller logic.
    if(normalPressureResponseWindow){  // Checks this condition before allowing the following operation.
      if(sprayResponseStartedMs == 0U) sprayResponseStartedMs = now;  // Checks this condition before allowing the following operation.
    }else if(!sprayRequested || cfg.sprayResponseBypass || degradedLineSensorMode || automaticSafetyStop){  // Defines if and starts its implementation block.
      sprayResponseStartedMs = 0;  // Updates sprayResponseStartedMs for the next controller pass.
    }  // Closes the current code block or declaration.

    // Current locked normal ready sequence: run the pump at full output with the
    // Snow solenoid closed, hold the saved line-pressure target for 100 ms, then
    // latch pressureReady for this continuous request. B-116 tracks the stale
    // contradictory maintainer sentence; this code retains the established gate.
    bool pressureReadyLatchedThisPass = false;  // Declares pressureReadyLatchedThisPass for use by the controller.
    if(normalPressureResponseWindow){  // Checks this condition before allowing the following operation.
      const bool atReadyPressure = linePsiControl >= cfg.sprayEnableLineTargetPsi;  // Declares atReadyPressure for use by the controller.
      if(atReadyPressure){  // Checks this condition before allowing the following operation.
        if(readyDwellStartedMs == 0) readyDwellStartedMs = now;  // Checks this condition before allowing the following operation.
        if(elapsedMs(readyDwellStartedMs, now) >= DEFAULT_DELIVERY_READY_DWELL_MS){  // Checks this condition before allowing the following operation.
          pressureReady = true;  // Updates pressureReady for the next controller pass.
          pressureReadySinceMs = now;  // Updates pressureReadySinceMs for the next controller pass.
          readyDwellStartedMs = 0;  // Updates readyDwellStartedMs for the next controller pass.
          pressureReadyLatchedThisPass = true;  // Updates pressureReadyLatchedThisPass for the next controller pass.
        }  // Closes the current code block or declaration.
      }else{  // Starts the control block that follows this statement.
        readyDwellStartedMs = 0;  // Updates readyDwellStartedMs for the next controller pass.
      }  // Closes the current code block or declaration.
      // Failure to reach the target inside the response window latches the
      // response fault and boost-cut retention.
      if(!pressureReady && cfg.pressureReadyTimeoutMs > 0 && sprayResponseStartedMs > 0 &&  // Checks this condition before allowing the following operation.
         elapsedMs(sprayResponseStartedMs, now) >= cfg.pressureReadyTimeoutMs){  // Calls elapsedMs to perform this controller operation.
        pressureReadyFaultLatched = true;  // Updates pressureReadyFaultLatched for the next controller pass.
        sprayResponseFaultAtMs = now;  // Updates sprayResponseFaultAtMs for the next controller pass.
        pressureReadyBoostCutRetention = true;  // Updates pressureReadyBoostCutRetention for the next controller pass.
        recordFaultHistory("Spray Response Timeout Fault");  // Calls recordFaultHistory to perform this controller operation.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.
    // Once the ready proof succeeds, the response timer has completed its job.
    // Keep its diagnostic age at zero until a later normal pressure-build window
    // is actually opened.
    if(pressureReadyLatchedThisPass) sprayResponseStartedMs = 0;  // Checks this condition before allowing the following operation.
    // Publish whether the normal closed-solenoid pressure-build stage remains
    // active after this pass's ready/timeout decision.
    pressureBuildActive = sprayRequested && !pressureReady && !cfg.sprayResponseBypass && !degradedLineSensorMode && !automaticSafetyStop;  // Updates pressureBuildActive for the next controller pass.

    // In normal operation, the Snow solenoid receives the ready permission in the same pass as the green LED.
    // The response bypass and failed-line-sensor fallback may skip this gate without faking pressure-ready.
    finalSolenoidOpen = resolveFinalSolenoidCommand(cfg, sprayRequested,  // Updates finalSolenoidOpen for the next controller pass.
      degradedLineSensorMode, automaticSafetyStop);  // Continues the expression from the preceding line.
    modeledDeliveryNow = (flowModelValidNow && finalSolenoidOpen) ? modeledFullOpenNow : 0.0f;  // Updates modeledDeliveryNow for the next controller pass.
    modeledFlowGph = modeledDeliveryNow;  // Updates modeledFlowGph for the next controller pass.
    flowModelValid = flowModelValidNow;  // Updates flowModelValid for the next controller pass.

    // A relay has one energized state. Pressure measurements remain useful to
    // the existing delivery monitors, but cannot trim pump speed.
    feedbackPumpDutyPct = automaticPumpRelayDemand(sprayRequested, automaticSafetyStop);  // Qualified automatic demand is exactly 0 or 100 percent.
    feedbackPumpDutyPctNow = feedbackPumpDutyPct;  // Publish the binary automatic command.
    flowControlTrimScaleNow = 1.0f;  // Report neutral legacy scaling; no adaptation runs.
    const float demandDutyFloorPct = 0.0f;  // The PWM-dependent restriction heuristic is disabled in relay builds.
    pumpDemandDutyFloorPctNow = 0.0f;  // No variable-duty floor is applied.

    // Arm delivery safety only during a valid normal ready spray with the Snow
    // solenoid open and the target above its saved monitoring threshold.
    bool faultBefore = faultLatched;  // Declares faultBefore for use by the controller.
    bool latchedByFastPath = false;  // Declares latchedByFastPath for use by the controller.
    const bool deliveryArm = flowModelValidNow && sprayRequested && pressureReady && finalSolenoidOpen && !automaticSafetyStop &&  // Declares deliveryArm for use by the controller.
      automaticTargetPct > cfg.nozzleMonitorArmTargetPct;  // Continues the expression from the preceding line.
    updateNozzleDeliveryMonitor(nozzleDpPsiNow, modeledDeliveryNow, requestedFlowNow, deliveryArm,  // Calls updateNozzleDeliveryMonitor to perform this controller operation.
      now, faultBefore, latchedByFastPath, cfg);  // Continues the expression from the preceding line.

    // Include a delivery fault which may have latched immediately above, then
    // publish final timing-cut and boost-cut meanings.
    automaticSafetyStop = finalizeSafetyAfterDeliveryMonitor(cfg, lowLevelEffective,  // Updates automaticSafetyStop for the next controller pass.
      mapSensorFaultEffective, lineSensorFaultEffective);  // Continues the expression from the preceding line.

    // Automatic safety closes the solenoid unless an absolute bench force owns
    // it. Force OFF remains the final authority when both checks are evaluated.
    if(automaticSafetyStop && !solenoidForcedOn) finalSolenoidOpen = false;  // Checks this condition before allowing the following operation.
    if(solenoidForcedOn) finalSolenoidOpen = true;  // Checks this condition before allowing the following operation.
    if(solenoidForcedOff) finalSolenoidOpen = false;  // Checks this condition before allowing the following operation.

    // Automatic pump output follows feedback only when safety permits it. Direct
    // Test forcing is applied afterward and is independent from sprayRequested.
    float finalPumpDuty = automaticSafetyStop ? 0.0f : feedbackPumpDutyPct;  // Declares finalPumpDuty for use by the controller.
    if(cfg.forcePumpMode == 2) finalPumpDuty = 100.0f;  // A relay has no duty setting; Force ON is a full binary command.
    else if(cfg.forcePumpMode == 1) finalPumpDuty = 0.0f;  // Runs the alternate path when the preceding condition was false.
    if(!sprayRequested && cfg.forcePumpMode == 0) finalPumpDuty = 0.0f;  // Checks this condition before allowing the following operation.

    // GPIO26 has an independent energize permit in addition to the numerical
    // duty. Normal operation requires a current qualified spray request with no
    // automatic safety stop. The only exception is the explicit absolute Test
    // Section Pump Output Force ON command. Force OFF and idle can never permit a
    // HIGH edge, even if an upstream stale duty were accidentally non-zero.
    bool pumpOutputAuthorized = cfg.forcePumpMode == 2 ||  // Declares pumpOutputAuthorized for use by the controller.
      (cfg.forcePumpMode == 0 && sprayRequested && !automaticSafetyStop);  // Updates forcePumpMode for the next controller pass.

    // The warning-only restriction heuristic requires a completely normal,
    // unforced, electrically healthy pressure/model path.
    const bool restrictionInputsNormal = cfg.forcePumpMode == 0 && cfg.forceSolenoidMode == 0 &&  // Declares restrictionInputsNormal for use by the controller.
      cfg.forceMapKpa < 0.0f && cfg.forceLinePsi < 0.0f && cfg.forceNozzleDpPsi < 0.0f && cfg.forceBaroKpa < 0.0f &&  // Continues the condition being evaluated by the surrounding controller logic.
      !mapSensorFaultForSafety && !lineSensorFaultForSafety;  // Keep the warning heuristic disabled while either electrical-fault path is forced or real.
    const bool restrictionArm = flowModelValidNow && sprayRequested && pressureReady && finalSolenoidOpen && !automaticSafetyStop &&  // Declares restrictionArm for use by the controller.
      automaticTargetPct >= RESTRICTION_ARM_TARGET_PCT && restrictionInputsNormal;  // Continues the condition being evaluated by the surrounding controller logic.
    updateNozzleRestrictionMonitor(nozzleDpPsiNow, modeledFullOpenNow, requestedFlowNow,  // Calls updateNozzleRestrictionMonitor to perform this controller operation.
      finalPumpDuty, demandDutyFloorPct, restrictionArm, sprayRequested, now, cfg);  // Continues the expression from the preceding line.

    // Apply GPIO16, GPIO26, and GPIO25 through their owning output tabs.
    const float hz = applyFinalFluidOutputs(cfg, finalSolenoidOpen, finalPumpDuty,  // Continues the parameter list for hz.
      pumpOutputAuthorized);  // Continues the expression from the preceding line.

    // pumpRelayWrite() can discover a GPIO application/readback failure while
    // applying this pass's command. Resolve that new failure immediately instead
    // of leaving the automatic solenoid, DAC report, or cut outputs stale until
    // the next 10 ms pass.
    if(!automaticSafetyStop && latchPumpPwmApplicationSafety(cfg, now,  // Checks this condition before allowing the following operation.
      sprayRequested, readyDwellStartedMs)){  // Starts the control block that follows this statement.
      automaticSafetyStop = finalizeSafetyAfterDeliveryMonitor(cfg,  // Updates automaticSafetyStop for the next controller pass.
        lowLevelEffective, mapSensorFaultEffective, lineSensorFaultEffective);  // Continues the expression from the preceding line.
      finalPumpDuty = 0.0f;  // Updates finalPumpDuty for the next controller pass.
      feedbackPumpDutyPct = 0.0f;  // Updates feedbackPumpDutyPct for the next controller pass.
      pressureBuildActive = false;  // Updates pressureBuildActive for the next controller pass.
      finalSolenoidOpen = solenoidForcedOn;  // Updates finalSolenoidOpen for the next controller pass.
      if(solenoidForcedOff) finalSolenoidOpen = false;  // Checks this condition before allowing the following operation.
      modeledFlowGph = 0.0f;  // Updates modeledFlowGph for the next controller pass.
      pumpOutputAuthorized = cfg.forcePumpMode == 2;  // Updates pumpOutputAuthorized for the next controller pass.
      applyFinalFluidOutputs(cfg, finalSolenoidOpen, finalPumpDuty,  // Calls applyFinalFluidOutputs to perform this controller operation.
        pumpOutputAuthorized);  // Continues the expression from the preceding line.
    }  // Closes the current code block or declaration.

    // A stopped automatic event cannot carry pressure-ready into a later pass.
    if(automaticSafetyStop && !solenoidForcedOn){  // Checks this condition before allowing the following operation.
      pressureReady = false;  // Updates pressureReady for the next controller pass.
      readyDwellStartedMs = 0;  // Updates readyDwellStartedMs for the next controller pass.
    }  // Closes the current code block or declaration.
    if(automaticSafetyStop){  // Checks this condition before allowing the following operation.
      sprayResponseStartedMs = 0;  // Updates sprayResponseStartedMs for the next controller pass.
    }  // Closes the current code block or declaration.
    sprayResponseWindowAgeMsNow = sprayResponseStartedMs == 0U  // Updates sprayResponseWindowAgeMsNow for the next controller pass.
      ? 0U : elapsedMs(sprayResponseStartedMs, now);  // Continues the expression or argument list from the preceding line.
    applyFinalSafetyAndIndicatorOutputs(cfg, now, degradedLineSensorMode, sprayRequested,  // Calls applyFinalSafetyAndIndicatorOutputs to perform this controller operation.
      levelLow, finalSolenoidOpen, finalPumpDuty);  // Continues the expression from the preceding line.

    // Publish one concise phase after every output and safety result is final.
    // Direct Test forces remain IDLE because they do not manufacture an
    // automatic spray request or pressure-ready state.
    if(automaticSafetyStop){  // Checks this condition before allowing the following operation.
      sprayControlStateNow = SPRAY_CONTROL_FAULT;  // Updates sprayControlStateNow for the next controller pass.
    }else if(sprayReentryHoldActive){  // Defines if and starts its implementation block.
      sprayControlStateNow = SPRAY_CONTROL_REENTRY_HOLD;  // Updates sprayControlStateNow for the next controller pass.
    }else if(sprayRequestOnPending){  // Defines if and starts its implementation block.
      sprayControlStateNow = SPRAY_CONTROL_ON_CONFIRM;  // Updates sprayControlStateNow for the next controller pass.
    }else if(degradedLineSensorSprayActive){  // Defines if and starts its implementation block.
      sprayControlStateNow = SPRAY_CONTROL_DEGRADED;  // Updates sprayControlStateNow for the next controller pass.
    }else if(pressureBuildActive){  // Defines if and starts its implementation block.
      sprayControlStateNow = SPRAY_CONTROL_PRIME;  // Updates sprayControlStateNow for the next controller pass.
    }else if(sprayRequested && pressureReady){  // Defines if and starts its implementation block.
      sprayControlStateNow = SPRAY_CONTROL_REGULATING;  // Updates sprayControlStateNow for the next controller pass.
    }else{  // Starts the control block that follows this statement.
      sprayControlStateNow = SPRAY_CONTROL_IDLE;  // Updates sprayControlStateNow for the next controller pass.
    }  // Closes the current code block or declaration.
    feedbackPumpDutyPctNow = feedbackPumpDutyPct;  // Updates feedbackPumpDutyPctNow for the next controller pass.

    // Update public nozzle-safety status after all latches and outputs are known.
    updateNozzlePressureStateMachine(faultLatched || cfg.forceNozzleDeliveryFault,  // Calls updateNozzlePressureStateMachine to perform this controller operation.
      nozzlePressureBoostCutRetention, cfg.nozzleDeliveryBypass);  // Continues the expression from the preceding line.

    // Publish one coherent record after every state and physical output has been
    // finalized. HTTP and WebSocket clients consume this record, never a mixture
    // of individual globals changing during the next pass.
    // No learned-duty update or persistence request is generated in relay mode.
    publishRuntimeTelemetrySnapshot(cfg, now, nozzleDpPsiNow, degradedLinearSprayModeNow);  // Calls publishRuntimeTelemetrySnapshot to perform this controller operation.

    // Serial diagnostics are deliberately last so they describe this pass's final state.
    publishControlSerialDiagnostics(cfg, now, nozzleDpPsiNow, finalPumpDuty, hz,  // Calls publishControlSerialDiagnostics to perform this controller operation.
      sprayRequested, restrictionArm, degradedLinearSprayModeNow, levelLow);  // Continues the expression from the preceding line.
    const uint32_t passDurationUs = micros() - passStartUs;  // Performs the timing or task operation needed by this controller step.
    controlPassDurationUs = passDurationUs;  // Updates controlPassDurationUs for the next controller pass.
    if(passDurationUs > controlPassMaxDurationUs) controlPassMaxDurationUs = passDurationUs;  // Checks this condition before allowing the following operation.
    // Yield until the next nominal 10 ms service period.
    vTaskDelay(pdMS_TO_TICKS(10));  // Calls vTaskDelay to perform this controller operation.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.
