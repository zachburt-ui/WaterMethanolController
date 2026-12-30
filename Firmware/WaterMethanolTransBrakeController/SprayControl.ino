// Methanol Spray Curve And Fluid Model
//
// This tab converts manifold pressure into a requested percentage and converts
// that percentage into a target nozzle flow. It does not decide whether safety
// permits the pump or Snow solenoid to operate; ControlLoop.ino applies those
// interlocks after calculating the request.
//
// The normal v3.7 curve is percentage based. A curve value is a percentage of the
// density-corrected configured nozzle rating, not pump electrical duty. The pump
// feedback controller later changes duty as needed to make modelled delivery
// approach this requested flow.
//
// Snow lists the SPN1600 as a nominal 1000 ml/min / 16.0 GPH at 100 PSI pump
// pressure. This controller treats the entered water GPH as the reference at 100
// PSI Nozzle Differential Pressure so manifold boost is removed from the pressure
// which actually drives flow through the open downstream path.
//
// Mixture-density correction converts that water reference for the saved
// methanol percentage. The shipping mixture is M100, but this mathematical
// setting is not a hardware material-compatibility approval.

// Spray request hysteresis rejects small MAP noise around zero target. A fresh
// request must remain present briefly, but loss of real demand closes both fluid
// outputs immediately. The former 800 ms OFF debounce is now an explicit
// re-entry hold: output stays off while useful pressure-ready and feedback state
// may be retained for a quick return to boost.
static bool sprayDemandHeld = false;  // Declares sprayDemandHeld for use by the controller.
static bool sprayRequestActive = false;  // Declares sprayRequestActive for use by the controller.
// This internal gate starts false after reset so a high or unsettled first MAP
// conversion cannot be mistaken for a legitimate new spray request.
static bool automaticSprayArmed = false;  // Declares automaticSprayArmed for use by the controller.
static uint32_t sprayRequestOnStartedMs = 0;  // Declares sprayRequestOnStartedMs for use by the controller.
static uint32_t sprayReentryHoldStartedMs = 0;  // Declares sprayReentryHoldStartedMs for use by the controller.
static uint32_t automaticSprayArmStartedMs = 0;  // Declares automaticSprayArmStartedMs for use by the controller.
static const float SPRAY_REQUEST_ON_THRESHOLD_PCT = 0.5f;  // Declares SPRAY_REQUEST_ON_THRESHOLD_PCT for use by the controller.
static const float SPRAY_REQUEST_OFF_THRESHOLD_PCT = 0.2f;  // Declares SPRAY_REQUEST_OFF_THRESHOLD_PCT for use by the controller.
static const uint32_t SPRAY_REQUEST_ON_CONFIRM_MS = 50;  // Declares SPRAY_REQUEST_ON_CONFIRM_MS for use by the controller.
static const uint32_t SPRAY_REENTRY_HOLD_MS = 800;  // Declares SPRAY_REENTRY_HOLD_MS for use by the controller.

// Convert the compact public phase value into stable API and serial wording.
static const char* sprayControlStateName(uint8_t stateValue){  // Defines sprayControlStateName and starts its implementation block.
  switch(stateValue){  // Chooses one handling path from the value being examined.
    case SPRAY_CONTROL_ON_CONFIRM: return "ON_CONFIRM";  // Selects this branch of the surrounding switch statement.
    case SPRAY_CONTROL_PRIME: return "PRIME";  // Selects this branch of the surrounding switch statement.
    case SPRAY_CONTROL_REGULATING: return "SPRAYING";  // Selects this branch of the surrounding switch statement.
    case SPRAY_CONTROL_REENTRY_HOLD: return "REENTRY_HOLD";  // Selects this branch of the surrounding switch statement.
    case SPRAY_CONTROL_DEGRADED: return "DEGRADED";  // Selects this branch of the surrounding switch statement.
    case SPRAY_CONTROL_FAULT: return "FAULT";  // Selects this branch of the surrounding switch statement.
    default: return "IDLE";  // Selects this branch of the surrounding switch statement.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Return mixture density in grams per millilitre at 20 degrees Celsius.
//
// The UI setting means component volumes before mixing, which is how a garage
// 50/50 mix is normally prepared. The primary density measurements are indexed
// by methanol mass fraction, not volume fraction. First convert the two starting
// volumes to their masses with the measured pure-fluid densities. Then evaluate
// the fifth-order density fit published for experimental methanol/water samples
// at 293.15 K. Keeping that conversion explicit prevents the old mistake of
// applying weight-percent density rows directly to a volume-percent setting.
static float mixtureDensityForMethanolPct(float pctVol){  // Defines mixtureDensityForMethanolPct and starts its implementation block.
  const float methanolVolumeFraction = clampf(pctVol, 0.0f, 100.0f) * 0.01f;  // Declares methanolVolumeFraction for use by the controller.
  if(methanolVolumeFraction <= 0.0f) return MODEL_WATER_DENSITY_G_PER_ML;  // Checks this condition before allowing the following operation.
  if(methanolVolumeFraction >= 1.0f) return MODEL_METHANOL_DENSITY_G_PER_ML;  // Checks this condition before allowing the following operation.

  const float methanolMass = methanolVolumeFraction * MODEL_METHANOL_DENSITY_G_PER_ML;  // Declares methanolMass for use by the controller.
  const float waterMass = (1.0f - methanolVolumeFraction) * MODEL_WATER_DENSITY_G_PER_ML;  // Declares waterMass for use by the controller.
  const float methanolMassFraction = methanolMass / (methanolMass + waterMass);  // Declares methanolMassFraction for use by the controller.
  const float w2 = methanolMassFraction * methanolMassFraction;  // Declares w2 for use by the controller.
  const float w3 = w2 * methanolMassFraction;  // Declares w3 for use by the controller.
  const float w4 = w3 * methanolMassFraction;  // Declares w4 for use by the controller.
  const float w5 = w4 * methanolMassFraction;  // Declares w5 for use by the controller.

  const float density =  // Declares density for use by the controller.
    -0.1861f * w5 +  // Continues the expression from the preceding line.
     0.5675f * w4 -  // Continues the expression from the preceding line.
     0.6493f * w3 +  // Continues the expression from the preceding line.
     0.2476f * w2 -  // Continues the expression from the preceding line.
     0.1867f * methanolMassFraction +  // Continues the expression from the preceding line.
     0.9981f;  // Continues the expression from the preceding line.
  return clampf(density, MODEL_METHANOL_DENSITY_G_PER_ML, MODEL_WATER_DENSITY_G_PER_ML);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Correct a nozzle's water-rated GPH for the selected mixture density. The
// square-root density relationship means lower-density methanol models more GPH
// than water through the same nozzle at the same differential pressure.
static float correctedNozzleReferenceGph(float ratedGph, float density){  // Defines correctedNozzleReferenceGph and starts its implementation block.
  if(!isfinite(ratedGph) || ratedGph <= 0.0f || !isfinite(density) || density <= 0.0f) return 0.0f;  // Checks this condition before allowing the following operation.
  return ratedGph * sqrtf(MODEL_WATER_DENSITY_G_PER_ML / density);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Estimate full-open downstream flow from Nozzle Differential Pressure. The
// reference is defined at 100 PSI, and incompressible restriction flow follows
// the square root of the pressure ratio. Because the line sensor is upstream of
// the Snow solenoid, a captured-volume calibration of the entered water-equivalent
// GPH gives the best installed result by including the open valve, filter, nozzle,
// and connecting line at the calibration point. This remains modelled flow, not
// a flow-meter measurement.
static float fullOpenModeledFlowGph(float nozzleDpPsi, float referenceGph){  // Defines fullOpenModeledFlowGph and starts its implementation block.
  if(!isfinite(nozzleDpPsi) || nozzleDpPsi <= 0.0f) return 0.0f;  // Checks this condition before allowing the following operation.
  return referenceGph * sqrtf(nozzleDpPsi / NOZZLE_REFERENCE_DP_PSI);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Convert the curve's percentage into requested GPH using the density-corrected
// nozzle reference. This percentage is deliberately not treated as pump duty.
static float targetFlowForPercent(float targetPct, float referenceGph){  // Defines targetFlowForPercent and starts its implementation block.
  return referenceGph * (clampf(targetPct, 0.0f, 100.0f) / 100.0f);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Interpolate the saved ten-point spray curve at the current manifold absolute
// pressure. The curve lock prevents the web task from replacing points halfway
// through this calculation.
static float curveLookupTargetPct(float kpa){  // Defines curveLookupTargetPct and starts its implementation block.
  portENTER_CRITICAL(&sprayCurveMux);  // Calls portENTER_CRITICAL to perform this controller operation.

  // Above the final point, retain the last configured target. Below the first
  // point, request zero so low or missing MAP cannot start spray.
  float targetPct = curve_target_pct[CURVE_PTS - 1];  // Declares targetPct for use by the controller.
  if(kpa < curve_kpa[0]){  // Checks this condition before allowing the following operation.
    targetPct = 0.0f;  // Updates targetPct for the next controller pass.
  }else{  // Starts the control block that follows this statement.
    for(int i = 0; i < CURVE_PTS - 1; ++i){  // Repeats the following work while this loop condition allows it.
      const float x0 = curve_kpa[i];  // Declares x0 for use by the controller.
      const float x1 = curve_kpa[i + 1];  // Declares x1 for use by the controller.
      if(kpa <= x1){  // Checks this condition before allowing the following operation.
        const float y0 = curve_target_pct[i];  // Declares y0 for use by the controller.
        const float y1 = curve_target_pct[i + 1];  // Declares y1 for use by the controller.

        // Sanitization requires increasing kPa points. Keep this zero-width guard
        // as a final defence against corrupted runtime data.
        if((x1 - x0) <= 0.0f){  // Checks this condition before allowing the following operation.
          targetPct = y1;  // Updates targetPct for the next controller pass.
        }else{  // Starts the control block that follows this statement.
          const float t = (kpa - x0) / (x1 - x0);  // Declares t for use by the controller.
          targetPct = y0 + t * (y1 - y0);  // Updates targetPct for the next controller pass.
        }  // Closes the current code block or declaration.
        break;  // Leaves the current switch case or loop immediately.
      }  // Closes the current code block or declaration.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.

  portEXIT_CRITICAL(&sprayCurveMux);  // Calls portEXIT_CRITICAL to perform this controller operation.
  return targetPct;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// The failed-line fallback retains its existing start threshold and safety
// qualification. The temporary relay gives full ON above that threshold;
// no linear motor-speed ramp is available.
static float degradedPumpDutyForMapKpa(float kpa){
  portENTER_CRITICAL(&sprayCurveMux);  // Read the existing degraded-mode start point coherently.
  const float startKpa = curve_kpa[0];  // Keep the established MAP start threshold.
  portEXIT_CRITICAL(&sprayCurveMux);  // Release the curve lock before evaluating the request.
  return kpa >= startKpa ? 100.0f : 0.0f;  // Failed-line fallback is binary relay ON above start, never a speed ramp.
}  // Closes the current code block or declaration.

// Update the automatic spray request from the normal percentage curve or the
// failed-line-sensor relay threshold.
//
// Direct Pump Output and Solenoid Output forces are deliberately absent from this
// function. They control only their own physical output and can never manufacture
// an automatic spray request, pressure prime, ready latch, or green LED state.
static bool updateSprayRequestState(  // Continues the parameter list for updateSprayRequestState.
  bool degradedLineSensorMode,  // Continues the parameter list for the helper declared above.
  float degradedPumpDutyPct,  // Continues the parameter list for the helper declared above.
  float automaticTargetPct,  // Continues the parameter list for the helper declared above.
  bool mapRequestInputUsable,  // Continues the parameter list for the helper declared above.
  bool mapFaultConfirmedForRequest,  // Continues the parameter list for the helper declared above.
  bool mapRequestQualificationBypassed,  // Continues the parameter list for the helper declared above.
  uint32_t nowMs,  // Continues the expression from the preceding line.
  bool &eventStarted,  // Continues the parameter list for the helper declared above.
  bool &eventEnded,  // Continues the parameter list for the helper declared above.
  bool &reentered  // Continues the parameter list for the helper declared above.
){  // Starts the control block that follows this statement.
  eventStarted = false;  // Updates eventStarted for the next controller pass.
  eventEnded = false;  // Updates eventEnded for the next controller pass.
  reentered = false;  // Updates reentered for the next controller pass.

  // Decide what "no spray demand" means for the active control mode. Normal
  // control uses the lower hysteresis threshold. Failed-line-sensor mode uses a
  // literal zero pump command below the first saved curve point.
  const bool automaticDemandReleased = degradedLineSensorMode  // Declares automaticDemandReleased for use by the controller.
    ? degradedPumpDutyPct <= 0.0f  // Continues the conditional expression from the preceding line.
    : automaticTargetPct < SPRAY_REQUEST_OFF_THRESHOLD_PCT;  // Continues the conditional expression from the preceding line.

  // A confirmed, unforced, non-bypassed MAP electrical fault ends the automatic event
  // and revokes startup arming. This is evaluated before target percentage so an
  // invalid conversion can never preserve or manufacture spray authorization.
  if(mapFaultConfirmedForRequest){  // Checks this condition before allowing the following operation.
    eventEnded = sprayRequestActive || sprayReentryHoldActive;  // Updates eventEnded for the next controller pass.
    automaticSprayArmed = false;  // Updates automaticSprayArmed for the next controller pass.
    automaticSprayArmStartedMs = 0;  // Updates automaticSprayArmStartedMs for the next controller pass.
    sprayDemandHeld = false;  // Updates sprayDemandHeld for the next controller pass.
    sprayRequestActive = false;  // Updates sprayRequestActive for the next controller pass.
    sprayRequestOnPending = false;  // Updates sprayRequestOnPending for the next controller pass.
    sprayRequestOnStartedMs = 0;  // Updates sprayRequestOnStartedMs for the next controller pass.
    sprayReentryHoldActive = false;  // Updates sprayReentryHoldActive for the next controller pass.
    sprayReentryHoldStartedMs = 0;  // Updates sprayReentryHoldStartedMs for the next controller pass.
    return false;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.

  // GPIO26 must not become eligible merely because the first converted MAP
  // sample happens to be high. After every reset, require a usable MAP path to
  // remain below the spray start for the full electrical-fault confirmation
  // interval. Only then may the ordinary 50 ms request scheduler operate. A
  // controller powered or flashed while already above the start point therefore
  // stays inhibited until MAP genuinely falls below start.
  if(!automaticSprayArmed){  // Checks this condition before allowing the following operation.
    sprayDemandHeld = false;  // Updates sprayDemandHeld for the next controller pass.
    sprayRequestActive = false;  // Updates sprayRequestActive for the next controller pass.
    sprayRequestOnPending = false;  // Updates sprayRequestOnPending for the next controller pass.
    sprayRequestOnStartedMs = 0;  // Updates sprayRequestOnStartedMs for the next controller pass.
    sprayReentryHoldActive = false;  // Updates sprayReentryHoldActive for the next controller pass.
    sprayReentryHoldStartedMs = 0;  // Updates sprayReentryHoldStartedMs for the next controller pass.

    // Deliberate saved Test MAP forcing and the two explicit MAP/sensor bypasses
    // retain their established authority. They are intentional operator actions,
    // not an unqualified physical MAP input at startup.
    if(mapRequestQualificationBypassed){  // Checks this condition before allowing the following operation.
      automaticSprayArmed = true;  // Updates automaticSprayArmed for the next controller pass.
      automaticSprayArmStartedMs = 0;  // Updates automaticSprayArmStartedMs for the next controller pass.
    }else if(mapRequestInputUsable && automaticDemandReleased){  // Defines if and starts its implementation block.
      if(automaticSprayArmStartedMs == 0) automaticSprayArmStartedMs = nowMs;  // Checks this condition before allowing the following operation.
      if(elapsedMs(automaticSprayArmStartedMs, nowMs) >= SENSOR_ELECTRICAL_FAULT_CONFIRM_MS){  // Checks this condition before allowing the following operation.
        automaticSprayArmed = true;  // Updates automaticSprayArmed for the next controller pass.
        automaticSprayArmStartedMs = 0;  // Updates automaticSprayArmStartedMs for the next controller pass.
      }  // Closes the current code block or declaration.
    }else{  // Starts the control block that follows this statement.
      automaticSprayArmStartedMs = 0;  // Updates automaticSprayArmStartedMs for the next controller pass.
    }  // Closes the current code block or declaration.
    if(!automaticSprayArmed) return false;  // Checks this condition before allowing the following operation.
  }  // Closes the current code block or declaration.

  // While idle or waiting in re-entry hold, an immediately unusable raw MAP
  // signal revokes arming before a fresh request can start. An already active
  // spray retains the established 100 ms fault confirmation; the confirmed-fault
  // branch above then ends it and requires another stable low-MAP arm.
  if(!sprayRequestActive && !mapRequestInputUsable){  // Checks this condition before allowing the following operation.
    eventEnded = sprayReentryHoldActive;  // Updates eventEnded for the next controller pass.
    automaticSprayArmed = false;  // Updates automaticSprayArmed for the next controller pass.
    automaticSprayArmStartedMs = 0;  // Updates automaticSprayArmStartedMs for the next controller pass.
    sprayDemandHeld = false;  // Updates sprayDemandHeld for the next controller pass.
    sprayRequestOnPending = false;  // Updates sprayRequestOnPending for the next controller pass.
    sprayRequestOnStartedMs = 0;  // Updates sprayRequestOnStartedMs for the next controller pass.
    sprayReentryHoldActive = false;  // Updates sprayReentryHoldActive for the next controller pass.
    sprayReentryHoldStartedMs = 0;  // Updates sprayReentryHoldStartedMs for the next controller pass.
    return false;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.

  if(degradedLineSensorMode){  // Checks this condition before allowing the following operation.
    // The degraded ramp requests spray at and above the first saved curve kPa.
    sprayDemandHeld = degradedPumpDutyPct > 0.0f;  // Updates sprayDemandHeld for the next controller pass.
  }else{  // Starts the control block that follows this statement.
    // Hysteresis holds the prior state between 0.2 and 0.5 percent.
    if(automaticTargetPct > SPRAY_REQUEST_ON_THRESHOLD_PCT){  // Checks this condition before allowing the following operation.
      sprayDemandHeld = true;  // Updates sprayDemandHeld for the next controller pass.
    }else if(automaticTargetPct < SPRAY_REQUEST_OFF_THRESHOLD_PCT){  // Defines if and starts its implementation block.
      sprayDemandHeld = false;  // Updates sprayDemandHeld for the next controller pass.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.

  // An active spray request ends immediately when actual demand disappears.
  // Entering the hold closes the valve and pump in this same control pass.
  if(sprayRequestActive && !sprayDemandHeld){  // Checks this condition before allowing the following operation.
    sprayRequestActive = false;  // Updates sprayRequestActive for the next controller pass.
    sprayRequestOnPending = false;  // Updates sprayRequestOnPending for the next controller pass.
    sprayRequestOnStartedMs = 0;  // Updates sprayRequestOnStartedMs for the next controller pass.
    sprayReentryHoldActive = true;  // Updates sprayReentryHoldActive for the next controller pass.
    sprayReentryHoldStartedMs = nowMs;  // Updates sprayReentryHoldStartedMs for the next controller pass.
    return false;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.

  // Demand returning inside the grace interval resumes immediately. The control
  // loop separately decides whether retained line pressure permits reopening or
  // whether a new full-output closed-solenoid prime is required.
  if(sprayReentryHoldActive){  // Checks this condition before allowing the following operation.
    if(sprayDemandHeld){  // Checks this condition before allowing the following operation.
      sprayReentryHoldActive = false;  // Updates sprayReentryHoldActive for the next controller pass.
      sprayReentryHoldStartedMs = 0;  // Updates sprayReentryHoldStartedMs for the next controller pass.
      sprayRequestActive = true;  // Updates sprayRequestActive for the next controller pass.
      reentered = true;  // Updates reentered for the next controller pass.
      return true;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
    if(elapsedMs(sprayReentryHoldStartedMs, nowMs) >= SPRAY_REENTRY_HOLD_MS){  // Checks this condition before allowing the following operation.
      sprayReentryHoldActive = false;  // Updates sprayReentryHoldActive for the next controller pass.
      sprayReentryHoldStartedMs = 0;  // Updates sprayReentryHoldStartedMs for the next controller pass.
      eventEnded = true;  // Updates eventEnded for the next controller pass.
    }  // Closes the current code block or declaration.
    return false;  // Returns this result to the function that called the current helper.
  }  // Closes the current code block or declaration.

  if(sprayRequestActive) return true;  // Checks this condition before allowing the following operation.

  // A genuinely new event must remain above the ON threshold for 50 ms. The
  // eight-sample ADC average, faster control filter, and request hysteresis all
  // remain in front of this confirmation, so one noisy sample cannot open spray.
  if(sprayDemandHeld){  // Checks this condition before allowing the following operation.
    sprayRequestOnPending = true;  // Updates sprayRequestOnPending for the next controller pass.
    if(sprayRequestOnStartedMs == 0) sprayRequestOnStartedMs = nowMs;  // Checks this condition before allowing the following operation.
    if(elapsedMs(sprayRequestOnStartedMs, nowMs) >= SPRAY_REQUEST_ON_CONFIRM_MS){  // Checks this condition before allowing the following operation.
      sprayRequestActive = true;  // Updates sprayRequestActive for the next controller pass.
      sprayRequestOnPending = false;  // Updates sprayRequestOnPending for the next controller pass.
      sprayRequestOnStartedMs = 0;  // Updates sprayRequestOnStartedMs for the next controller pass.
      eventStarted = true;  // Updates eventStarted for the next controller pass.
      return true;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
  }else{  // Starts the control block that follows this statement.
    sprayRequestOnPending = false;  // Updates sprayRequestOnPending for the next controller pass.
    sprayRequestOnStartedMs = 0;  // Updates sprayRequestOnStartedMs for the next controller pass.
  }  // Closes the current code block or declaration.

  return false;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Resolve the Snow solenoid command at the current point in the control pass.
//
// Normal operation requires an automatic spray request, one of the approved gate
// permissions, and no automatic safety stop. The Spray Response Monitor bypass
// and Degraded Linear Spray Mode may skip the normal pressure-ready gate without
// falsely setting pressureReady. Absolute Test forces are applied last.
static bool resolveFinalSolenoidCommand(  // Continues the parameter list for resolveFinalSolenoidCommand.
  const RuntimeConfigSnapshot &cfg,  // Continues the expression from the preceding line.
  bool sprayRequested,  // Continues the parameter list for the helper declared above.
  bool degradedLineSensorMode,  // Continues the parameter list for the helper declared above.
  bool automaticSafetyStop  // Continues the parameter list for the helper declared above.
){  // Starts the control block that follows this statement.
  bool solenoidShouldOpen = sprayRequested &&  // Declares solenoidShouldOpen for use by the controller.
    (pressureReady || cfg.sprayResponseBypass || degradedLineSensorMode) &&  // Continues the expression or argument list from the preceding line.
    !automaticSafetyStop;  // Continues the expression from the preceding line.

  if(cfg.forceSolenoidMode == 2) solenoidShouldOpen = true;  // Checks this condition before allowing the following operation.
  if(cfg.forceSolenoidMode == 1) solenoidShouldOpen = false;  // Checks this condition before allowing the following operation.
  return solenoidShouldOpen;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Restore the shipping ten-point request curve after an explicit reset or when a
// saved/API-provided curve fails validation.
void restoreDefaultSprayCurve(){  // Defines restoreDefaultSprayCurve and starts its implementation block.
  const float defaultCurveKpa[CURVE_PTS] = {120, 127, 134, 142, 149, 156, 163, 171, 178, 185};  // Declares defaultCurveKpa for use by the controller.
  const float defaultCurveTargetPct[CURVE_PTS] = {6, 8, 16, 29, 45, 61, 76, 89, 98, 100};  // Declares defaultCurveTargetPct for use by the controller.

  for(int i = 0; i < CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    curve_kpa[i] = defaultCurveKpa[i];  // Stores the calculated value for the next controller pass.
    curve_target_pct[i] = defaultCurveTargetPct[i];  // Stores the calculated value for the next controller pass.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Confirm that every curve value is finite and every kPa point is strictly
// greater than the one before it. Target percentages are range-clamped when
// settings are applied; this function protects the interpolation geometry.
bool validateSprayCurveMonotonicity(const float *kpaValues, const float *dutyValues){  // Defines validateSprayCurveMonotonicity and starts its implementation block.
  if(!isfinite(kpaValues[0]) || !isfinite(dutyValues[0])) return false;  // Checks this condition before allowing the following operation.

  for(int i = 1; i < CURVE_PTS; ++i){  // Repeats the following work while this loop condition allows it.
    if(!isfinite(kpaValues[i]) || !isfinite(dutyValues[i])) return false;  // Checks this condition before allowing the following operation.
    if(kpaValues[i] <= kpaValues[i - 1]) return false;  // Checks this condition before allowing the following operation.
  }  // Closes the current code block or declaration.

  return true;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Validate the current live curve using the same function used for proposed API
// and preference data.
bool validateSprayCurveMonotonicity(){  // Defines validateSprayCurveMonotonicity and starts its implementation block.
  return validateSprayCurveMonotonicity(curve_kpa, curve_target_pct);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.
