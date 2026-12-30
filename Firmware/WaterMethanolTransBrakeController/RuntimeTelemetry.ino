// Coherent runtime telemetry.
// Control and web tasks run on different cores; publish one complete report to avoid mixing passes.

// Publish a completed control pass.
static void publishRuntimeTelemetrySnapshot(const RuntimeConfigSnapshot &cfg,  // Prepare a completed control-pass report using the settings snapshot supplied by the caller.
  uint32_t nowMs, float nozzleDpPsiNow, bool degradedLinearSprayModeNow){  // Accept the pass time in milliseconds, Nozzle Differential Pressure in psi, and effective Degraded Linear Spray Mode flag.
  RuntimeTelemetrySnapshot next = {};  // Start with a zero-filled local report, built before locking the shared published copy.
  next.config = cfg;  // Include the configuration that this control pass used.
  next.config.degradedLinearSprayMode = degradedLinearSprayModeNow;  // Report Degraded Linear Spray Mode after automatic sensor-fault or recovery changes made during this pass.
  next.controlPassMs = nowMs;  // Record the time associated with this control pass in milliseconds.
  next.mapKpa = mapKpa;  // Copy display-filtered MAP in absolute kPa, including an active Test force.
  next.mapKpaRaw = mapKpaRaw;  // Copy unfiltered MAP in absolute kPa after Test forcing.
  next.mapKpaControl = mapKpaControl;  // Copy the faster control-filtered MAP in absolute kPa after Test forcing.
  next.mapKpaMeasured = mapKpaMeasured;  // Copy display-filtered physical MAP in absolute kPa, independent of Force MAP.
  next.mapKpaMeasuredRaw = mapKpaMeasuredRaw;  // Copy unfiltered physical MAP in absolute kPa, independent of Force MAP.
  next.mapKpaMeasuredControl = mapKpaMeasuredControl;  // Copy control-filtered physical MAP in absolute kPa for pressure modelling.
  next.linePsi = linePsi;  // Copy display-filtered line pressure in psi, including Test substitutions.
  next.linePsiRaw = linePsiRaw;  // Copy unfiltered line pressure in psi after Test substitutions.
  next.linePsiControl = linePsiControl;  // Copy the faster control-filtered line pressure in psi.
  next.baroKpa = baroKpa;  // Copy the boot-captured barometric reference in absolute kPa.
  next.nozzleDpPsi = nozzleDpPsiNow;  // Copy the resolved Nozzle Differential Pressure for this pass in psi.
  next.cmdDuty = cmdDuty;  // Copy the final pump duty command as a percentage.
  next.mapAdcPinVoltsRawNow = mapAdcPinVoltsRawNow;  // Capture the core-calibrated MAP pin voltage from this completed sample pass.
  next.lineAdcPinVoltsRawNow = lineAdcPinVoltsRawNow;  // Capture the core-calibrated line pin voltage from this completed sample pass.
  next.mapAdcPinVoltsCorrectedNow = mapAdcPinVoltsCorrectedNow;  // Preserve the corresponding MAP value after saved correction.
  next.lineAdcPinVoltsCorrectedNow = lineAdcPinVoltsCorrectedNow;  // Preserve the corresponding line value after saved correction.
  next.flowControlTrimScale = flowControlTrimScaleNow;  // Copy this pass's applied bounded fine-correction rate.
  next.pumpTrimLearnedCells = 0;  // Relay mode neither loads nor learns duty corrections.
  next.feedbackPumpDutyPct = feedbackPumpDutyPctNow;  // Copy the pressure-feedback controller's pump duty percentage.
  next.pumpDemandDutyFloorPct = pumpDemandDutyFloorPctNow;  // Copy the minimum pump duty percentage permitted by the current automatic demand.
  next.curvePctLive = curvePctLive;  // Copy the current spray-curve flow-target percentage.
  next.targetFlowGph = targetFlowGph;  // Copy requested nozzle flow in US gallons per hour.
  next.modeledFlowGph = modeledFlowGph;  // Copy calculated full-open nozzle capacity in US gallons per hour; this is not flow-meter data or pump-duty-scaled delivery.
  next.mixtureDensityGPerCc = mixtureDensityGPerCc;  // Copy the modelled mixture density in grams per cubic centimetre.
  next.correctedNozzleFlowGph = correctedNozzleFlowGph;  // Copy the density-corrected nozzle reference flow in US gallons per hour.
  next.mapSensorVoltsNow = mapSensorVoltsNow;  // Copy corrected MAP sensor-side voltage before any pressure-value force.
  next.lineSensorVoltsNow = lineSensorVoltsNow;  // Copy corrected line sensor-side voltage before any pressure-value force.
  next.nozzleDpMinSeenPsiNow = nozzleDpMinSeenPsiNow;  // Copy the minimum tracked Nozzle Differential Pressure in psi.
  next.nozzleDpMaxSeenPsiNow = nozzleDpMaxSeenPsiNow;  // Copy the maximum tracked Nozzle Differential Pressure in psi.
  next.nozzleRestrictionAvailableRatio = nozzleRestrictionAvailableRatio;  // Copy the ratio of modelled available flow to requested flow used by the restriction warning.
  next.nozzleRestrictionStartDpPsi = nozzleRestrictionStartDpPsi;  // Copy Nozzle Differential Pressure at the start of restriction qualification in psi.
  next.nozzleRestrictionDpDecayPsi = nozzleRestrictionDpDecayPsi;  // Copy the pressure fall during restriction qualification in psi.
  next.deliveryShortfallSince = deliveryShortfallSince;  // Copy the delivery-shortfall start timestamp in milliseconds; zero means inactive.
  next.deliveryShortfallForMsNow = deliveryShortfallForMsNow;  // Copy the currently tracked delivery-shortfall duration in milliseconds.
  next.nozzleMonitorSettleRemainingMsNow = nozzleMonitorSettleRemainingMsNow;  // Copy how many milliseconds remain before delivery monitoring finishes settling.
  next.nozzleRestrictionPendingMs = nozzleRestrictionPendingMs;  // Copy elapsed restriction-warning qualification time in milliseconds.
  next.baroCaptureValidSamples = baroCaptureValidSamples;  // Copy the number of boot MAP samples accepted for barometric capture.
  next.modeNow = (uint8_t)modeNow;  // Store the current safety mode as a byte for reporting.
  next.sprayControlStateNow = sprayControlStateNow;  // Copy the current automatic spray-control phase.
  next.nozzlePressureStateNow = nozzlePressureStateNow;  // Copy the current nozzle-delivery monitor state.
  next.nozzlePressureLastRealFaultPath = nozzlePressureLastRealFaultPath;  // Copy which real nozzle-delivery fault path last triggered.
  next.tbOutputModeNow = tbOutputModeNow;  // Copy the current trans-brake output mode.
  next.baroCaptureUsedFallback = baroCaptureUsedFallback;  // Record whether barometric capture used the defined fallback.
  next.flowModelValid = flowModelValid;  // Record whether the pressure-derived flow estimate is currently usable.
  next.pumpOn = pumpOn;  // Copy whether the final pump command is on, without claiming pump movement.
  next.pumpPwmBoostCutRetention = pumpPwmBoostCutRetention;  // Copy the retained boost cut associated with a pump application failure.
  copyPumpPwmTelemetry(next);  // Add timer, duty, authorization, and GPIO details using the pump's telemetry helper.
  next.solenoidOpen = solenoidOpen;  // Copy the Snow solenoid open command, without claiming valve movement.
  next.solenoidPinLevel = gpio_get_level((gpio_num_t)PIN_SOLENOID_DRIVER) != 0;  // Sample the Snow solenoid controller pin; this cannot establish valve position or fluid flow.
  next.sprayRequestedNow = sprayRequestedNow;  // Copy the current automatic spray-request flag.
  next.sprayRequestOnPending = sprayRequestOnPending;  // Copy whether spray-request start qualification is still pending.
  next.sprayReentryHoldActive = sprayReentryHoldActive;  // Copy whether automatic spray is held off by re-entry timing.
  next.redLedOn = redLedOn;  // Copy the red LED command, including any critical MAP fault indication.
  next.blueLedOn = blueLedOn;  // Copy the external blue low-level LED command.
  next.yellowLedOn = yellowLedOn;  // Copy the yellow boost-cut LED command.
  next.greenLedOn = greenLedOn;  // Copy the green spray-status or degraded-mode reminder command.
  next.redLedPinLevel = gpio_get_level((gpio_num_t)PIN_RED_LED) != 0;  // Sample the red LED controller pin; its level does not prove the lamp is illuminated.
  next.blueLedPinLevel = gpio_get_level((gpio_num_t)PIN_BLUE_LED) != 0;  // Sample the external blue LED controller pin, separately from its command.
  next.yellowLedPinLevel = gpio_get_level((gpio_num_t)PIN_YELLOW_LED) != 0;  // Sample the yellow LED controller pin, separately from its command.
  next.greenLedPinLevel = gpio_get_level((gpio_num_t)PIN_GREEN_LED) != 0;  // Sample the green LED controller pin, separately from its command.
  next.boostCutOn = boostCutOn;  // Copy the final boost-cut command.
  next.timingCutOn = timingCutOn;  // Copy the final timing-cut command.
  next.levelLowState = levelLowState;  // Copy the debounced physical low-level state before Test forcing.
  next.levelRawLast = levelRawLast;  // Copy the last raw switch state after applying the configured level polarity.
  next.levelLowTimingCutLatched = levelLowTimingCutLatched;  // Copy the low-level timing-cut latch.
  next.levelLowBoostCutRetention = levelLowBoostCutRetention;  // Copy the boost-cut retention caused by low fluid during spray.
  next.faultLatched = faultLatched;  // Copy the nozzle-delivery fault latch.
  next.pressureReadyFaultLatched = pressureReadyFaultLatched;  // Copy the spray-response timeout fault latch.
  next.nozzlePressureBoostCutRetention = nozzlePressureBoostCutRetention;  // Copy boost-cut retention caused by a nozzle-delivery fault.
  next.pressureReadyBoostCutRetention = pressureReadyBoostCutRetention;  // Copy boost-cut retention caused by a spray-response timeout.
  next.mapSensorElectricalFault = mapSensorElectricalFault;  // Copy the confirmed raw MAP electrical fault, regardless of safety bypasses.
  next.lineSensorElectricalFault = lineSensorElectricalFault;  // Copy the confirmed raw line-pressure electrical fault, regardless of safety bypasses.
  next.mapSensorBoostCutRetention = mapSensorBoostCutRetention;  // Copy boost-cut retention caused by a MAP electrical fault.
  next.lineSensorBoostCutRetention = lineSensorBoostCutRetention;  // Copy boost-cut retention caused by a line-pressure electrical fault.
  next.nozzleRestrictionSuspected = nozzleRestrictionSuspected;  // Copy the suspected nozzle-restriction warning state.
  next.nozzleRestrictionPending = nozzleRestrictionPending;  // Copy whether restriction-warning qualification is pending.
  next.nozzleMonitorArmedNow = nozzleMonitorArmedNow;  // Copy whether the nozzle-delivery monitor is currently armed.
  next.pressureReady = pressureReady;  // Copy the one-shot pressure-ready latch for this spray request.
  next.pressureBuildActive = pressureBuildActive;  // Copy whether the controller is building pressure before normal spray.
  next.degradedLineSensorSprayActive = degradedLineSensorSprayActive;  // Copy whether the degraded pump ramp and open Snow solenoid are commanded together.
  next.tbBrakeInputOn = tbBrakeInputOn;  // Copy the effective trans-brake brake-input state.
  next.tbBrakeAuxOn = tbBrakeAuxOn;  // Copy the armed brake auxiliary output command.
  next.tbBumpInputOn = tbBumpInputOn;  // Copy the effective trans-brake bump-input state.
  next.tbArmInputOn = tbArmInputOn;  // Copy the effective trans-brake arm-input state.
  next.tbModeInputPressed = tbModeInputPressed;  // Copy whether the trans-brake mode input is treated as pressed.
  next.tbArmedEffective = tbArmedEffective;  // Copy the resolved trans-brake armed state.
  next.tbBumpActive = tbBumpActive;  // Copy whether a trans-brake bump is currently active.
  next.tbOutputInterlock = tbOutputInterlock;  // Copy whether the trans-brake output interlock is active.
  next.tbOutputOn = tbOutputOn;  // Copy the main trans-brake output command, without claiming solenoid movement.

  portENTER_CRITICAL(&runtimeTelemetryMux);  // Lock the shared report only for the copy, keeping serial and network work outside the lock.
  runtimeTelemetry = next;  // Publish the completed report in one protected assignment so web readers cannot see a partial copy.
  portEXIT_CRITICAL(&runtimeTelemetryMux);  // Release the telemetry lock after publication.
}  // Finish preparing and publishing this control-pass report.

// Read the published report.
void copyRuntimeTelemetrySnapshot(RuntimeTelemetrySnapshot &snapshot){  // Copy the last complete published report into the caller's destination.
  portENTER_CRITICAL(&runtimeTelemetryMux);  // Lock the published report against replacement while copying it.
  snapshot = runtimeTelemetry;  // Copy the report as a whole so HTTP and WebSocket readers receive one published pass.
  portEXIT_CRITICAL(&runtimeTelemetryMux);  // Release the lock before the caller formats JSON or sends network data.
}  // Finish the telemetry reader.
