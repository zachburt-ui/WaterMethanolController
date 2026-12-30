// Physical outputs and the four external indicators.
// GPIO26 commands the temporary pump relay; GPIO25 separately reports nominal demand.
// All external LED writes share one driver; GPIO2 remains the Wi-Fi task's LED.
// Startup off bias here begins only after firmware runs and cannot define reset-time hardware levels.

// Boot pin ownership.
static bool claimOutputPinSafeLow(int pin){  // Claim an output pin and report whether its LOW command and setup checks succeed.
  const esp_err_t resetResult = gpio_reset_pin((gpio_num_t)pin);  // Reset this ordinary output pad to GPIO control before configuring its off state.

  const esp_err_t pulldownResult = gpio_pulldown_en((gpio_num_t)pin);  // Enable the internal pull-down to bias this active-high output toward off.
  const esp_err_t pullupResult = gpio_pullup_dis((gpio_num_t)pin);  // Remove the internal pull-up so it does not bias the output toward on.

  const esp_err_t preloadResult = gpio_set_level((gpio_num_t)pin, 0);  // Load LOW into the output latch before enabling the driver to reduce switching glitches.
  const esp_err_t directionResult = gpio_set_direction((gpio_num_t)pin, GPIO_MODE_OUTPUT);  // Enable digital output drive and retain the API result for the success check.
  const esp_err_t inputResult = gpio_input_enable((gpio_num_t)pin);  // Enable input sensing so diagnostics can read the driven controller pin.

  const esp_err_t finalLevelResult = gpio_set_level((gpio_num_t)pin, 0);  // Reassert LOW after changing direction to leave an explicit off command.
  const bool pinLow = gpio_get_level((gpio_num_t)pin) == 0;  // Read whether the controller pin is LOW; this does not measure the connected load.
  return resetResult == ESP_OK && pulldownResult == ESP_OK &&  // Require both the GPIO reset and pull-down setup to have succeeded.
    pullupResult == ESP_OK && preloadResult == ESP_OK &&  // Also require removal of the pull-up and preloading of LOW to have succeeded.
    directionResult == ESP_OK && inputResult == ESP_OK &&  // Also require output drive and input sensing to have been enabled successfully.
    finalLevelResult == ESP_OK && pinLow;  // Return success only if the final LOW write succeeded and pin readback is LOW.
}  // End claimOutputPinSafeLow.

static bool claimPumpDriverPinSafeLow(){  // Claim the active-HIGH GPIO26 relay LOW and report controller-side success.
  const gpio_num_t pin = (gpio_num_t)PIN_PUMP_DRIVER;  // Use the pump pin constant in the GPIO API's pin-number type.

  const esp_err_t preloadResult = gpio_set_level(pin, 0);  // Preload pump off without gpio_reset_pin, whose reset pull-up would bias this command HIGH.

  pinMode(PIN_PUMP_DRIVER, OUTPUT);  // Reclaim Arduino GPIO ownership so an earlier peripheral assignment cannot retain the pad.

  const esp_err_t inputResult = gpio_input_enable(pin);  // Add input sensing while retaining output drive so readback can detect either LOW or HIGH.

  const esp_err_t pullupResult = gpio_pullup_dis(pin);  // Remove the pull-up that would bias the pump command toward on.
  const esp_err_t pulldownResult = gpio_pulldown_en(pin);  // Enable the internal pull-down to bias the pump command toward off.

  const esp_err_t finalLevelResult = gpio_set_level(pin, 0);  // Reassert the LOW pump command after ownership and input sensing are configured.
  const bool pinLow = gpio_get_level(pin) == 0;  // Check whether GPIO26 reads LOW without treating it as proof of relay movement.

  return preloadResult == ESP_OK && inputResult == ESP_OK && pullupResult == ESP_OK &&  // Require the initial LOW write, input sensing, and pull-up removal to succeed.
    pulldownResult == ESP_OK && finalLevelResult == ESP_OK && pinLow;  // Return success only if pull-down setup, the final LOW write, and LOW readback also succeed.
}  // End claimPumpDriverPinSafeLow.

static bool isVisibleIndicatorPin(int pin){  // Check whether a pin belongs to the four external indicators.
  return pin == PIN_RED_LED ||  // Accept the red timing-cut indicator pin as a member of the group.
         pin == PIN_BLUE_LED ||  // Also accept the blue low-level indicator pin.
         pin == PIN_YELLOW_LED ||  // Also accept the yellow boost-cut indicator pin.
         pin == PIN_GREEN_LED;  // Also accept the green spray-status indicator pin; all other pins are rejected.
}  // End isVisibleIndicatorPin.

static void claimVisibleIndicatorPinSafeLow(int pin){  // Claim one external indicator LOW using the same startup path for all four colours.
  if(!isVisibleIndicatorPin(pin)) return;  // Leave unrelated pins alone, including GPIO2 and the GPIO27 level input.

  gpio_pullup_dis((gpio_num_t)pin);  // Remove the pull-up so the active-high LED is not biased toward on.
  gpio_pulldown_en((gpio_num_t)pin);  // Enable the internal pull-down to bias this LED toward dark.

  gpio_set_level((gpio_num_t)pin, 0);  // Preload the dark LOW level before reclaiming output ownership.
  pinMode(pin, OUTPUT);  // Reclaim Arduino GPIO ownership, which clears any previous peripheral assignment.
  gpio_set_direction((gpio_num_t)pin, GPIO_MODE_OUTPUT);  // Reassert digital output mode for the selected external LED.
  gpio_input_enable((gpio_num_t)pin);  // Enable controller-pin input sensing for diagnostic readback.
  gpio_set_level((gpio_num_t)pin, 0);  // Finish startup claiming with this LED explicitly commanded LOW and dark.
}  // End claimVisibleIndicatorPinSafeLow.

static void driveVisibleIndicatorPin(int pin, bool on){  // Drive an external LED with HIGH for lit and LOW for dark through the shared runtime path.
  if(!isVisibleIndicatorPin(pin)) return;  // Reject every pin outside the four external indicators.

  pinMode(pin, OUTPUT);  // Reclaim Arduino GPIO ownership on each write to preserve the shared lamp-check and runtime path.
  gpio_set_direction((gpio_num_t)pin, GPIO_MODE_OUTPUT);  // Reassert output mode so the pad can drive the requested LED level.
  gpio_input_enable((gpio_num_t)pin);  // Enable input sensing so diagnostics can read the driven pad.

  gpio_set_level((gpio_num_t)pin, on ? 1 : 0);  // Drive HIGH when on is true and LOW otherwise for this active-high LED.
}  // End driveVisibleIndicatorPin.

static void writePumpDutyAnalog(float dutyPct){  // Convert final pump duty in percent into the separate GPIO25 analog report.
  const float clampedDuty = clampf(dutyPct, 0.0f, 100.0f);  // Limit the reported duty to the DAC's zero-to-100-percent range.

  const uint8_t dacLevel = (uint8_t)((clampedDuty * 255.0f / 100.0f) + 0.5f);  // Scale percent to the eight-bit range 0 to 255 and add half a step to round to nearest.

  dacWrite(PIN_PUMP_DUTY_DAC, dacLevel);  // Command the DAC level for nominal zero-to-3.3-volt reporting; this is not a voltage measurement.
  pumpDutyDacLevel = dacLevel;  // Store the DAC command code for status and diagnostics.
}  // End writePumpDutyAnalog.

static void configureBootIoSafeStates(){  // Establish startup I/O states before normal control; setup repeats this after the lamp check.
  if(!claimPumpDriverPinSafeLow()) pumpPwmBootPinFaultLatched = true;  // Claim GPIO26 LOW first and retain any failed boot check for later pump shutdown handling.

  claimVisibleIndicatorPinSafeLow(PIN_BLUE_LED);  // Claim the external blue low-level LED dark through the common startup helper.
  claimVisibleIndicatorPinSafeLow(PIN_YELLOW_LED);  // Claim the external yellow boost-cut LED dark through the common startup helper.
  claimVisibleIndicatorPinSafeLow(PIN_RED_LED);  // Claim the external red timing-cut LED dark through the common startup helper.
  claimVisibleIndicatorPinSafeLow(PIN_GREEN_LED);  // Claim the external green spray-status LED dark through the common startup helper.

  claimOutputPinSafeLow(PIN_WIFI_LED);  // Claim the separately owned GPIO2 Wi-Fi LED LOW for its startup disconnected state.

  claimOutputPinSafeLow(PIN_SOLENOID_DRIVER);  // Command GPIO16 LOW so the normally closed Snow solenoid is not energized at startup.

  claimOutputPinSafeLow(PIN_TB_OUTPUT);  // Command the active-high GPIO18 main trans-brake output LOW at startup.
  claimOutputPinSafeLow(PIN_TB_AUX_OUT);  // Command the active-high GPIO5 trans-brake auxiliary output LOW at startup.

  writePumpDutyAnalog(0.0f);  // Report zero pump duty on GPIO25 while the controller starts.

  gpio_set_level((gpio_num_t)PIN_TIMING_CUT_DRIVER, timing_cut_driver_active_high ? 0 : 1);  // Preload the timing relay's healthy level, which is HIGH with the maintained active-low cut polarity.
  gpio_set_direction((gpio_num_t)PIN_TIMING_CUT_DRIVER, GPIO_MODE_OUTPUT);  // Enable output drive on GPIO32 for the timing-cut relay path.
  gpio_input_enable((gpio_num_t)PIN_TIMING_CUT_DRIVER);  // Enable controller-pin readback on the timing-cut output.
  gpio_set_level((gpio_num_t)PIN_TIMING_CUT_DRIVER, timing_cut_driver_active_high ? 0 : 1);  // Reassert the healthy timing-relay level after enabling output drive.

  gpio_set_level((gpio_num_t)PIN_BOOST_CUT_DRIVER, boost_cut_driver_active_high ? 1 : 0);  // Preload the boost relay's permission level, which is HIGH with the maintained polarity.
  gpio_set_direction((gpio_num_t)PIN_BOOST_CUT_DRIVER, GPIO_MODE_OUTPUT);  // Enable output drive on GPIO23 for the boost-cut relay path.
  gpio_input_enable((gpio_num_t)PIN_BOOST_CUT_DRIVER);  // Enable controller-pin readback on the boost-cut output.
  gpio_set_level((gpio_num_t)PIN_BOOST_CUT_DRIVER, boost_cut_driver_active_high ? 1 : 0);  // Reassert the healthy boost-permission level after enabling output drive.

  const gpio_num_t levelPin = (gpio_num_t)PIN_LEVEL_SWITCH;  // Use the GPIO27 level-switch constant in the GPIO API's pin-number type.
  pinMode(PIN_LEVEL_SWITCH, INPUT_PULLUP);  // Reclaim the level input with a pull-up so open means low fluid and grounded means fluid OK.
  const esp_err_t levelDirectionResult = gpio_set_direction(levelPin, GPIO_MODE_INPUT);  // Explicitly keep GPIO27 input-only and retain the direction API result.
  const esp_err_t levelPullResult = gpio_set_pull_mode(levelPin, GPIO_PULLUP_ONLY);  // Select only the internal pull-up to preserve the open-HIGH low-level wiring.
  const esp_err_t levelInputEnableResult = gpio_input_enable(levelPin);  // Enable the physical level input buffer and retain its API result.
  levelPinDirectionResult = (int32_t)levelDirectionResult;  // Publish the level-input direction result as a signed diagnostic value.
  levelPinPullResult = (int32_t)levelPullResult;  // Publish the level-input pull configuration result for diagnostics.
  levelPinInputEnableResult = (int32_t)levelInputEnableResult;  // Publish the level-input buffer enable result for diagnostics.
  levelInputReassertCount = levelInputReassertCount + 1U;  // Count this reassertion of the level switch's input configuration.
  if(levelDirectionResult != ESP_OK || levelPullResult != ESP_OK || levelInputEnableResult != ESP_OK){  // Check whether any direction, pull, or input-buffer setup operation failed.
    levelInputConfigErrorCount = levelInputConfigErrorCount + 1U;  // Count a level-input configuration failure without changing the input's meaning.
  }  // End the level-input configuration error check.

  pinMode(PIN_TB_BRAKE, INPUT_PULLUP);  // Configure the GPIO19 brake switch to idle HIGH and become active when grounded.
  pinMode(PIN_TB_BUMP, INPUT_PULLUP);  // Configure the GPIO21 bump switch to idle HIGH and become active when grounded.
  pinMode(PIN_TB_MODE, INPUT_PULLUP);  // Configure the GPIO14 mode switch to idle HIGH and become active when grounded.
  pinMode(PIN_TB_ARM, INPUT_PULLUP);  // Configure the GPIO13 arm switch to idle HIGH and become active when grounded.

  tbBrakeAuxOn = false;  // Match the public auxiliary-output command to its startup LOW state.

  driveVisibleIndicatorStates(false, false, false, false);  // Send all four dark LED states through the common runtime driver.

  gpio_pulldown_en((gpio_num_t)PIN_PUMP_DRIVER);  // Reassert the pump command's internal off bias after the other startup work.
  gpio_pullup_dis((gpio_num_t)PIN_PUMP_DRIVER);  // Remove any pump-command pull-up after the other startup work.
  gpio_pulldown_en((gpio_num_t)PIN_TB_OUTPUT);  // Reassert the main trans-brake output's internal LOW bias.
  gpio_pullup_dis((gpio_num_t)PIN_TB_OUTPUT);  // Remove the main trans-brake output's internal HIGH bias.
  gpio_pulldown_en((gpio_num_t)PIN_TB_AUX_OUT);  // Reassert the auxiliary trans-brake output's internal LOW bias.
  gpio_pullup_dis((gpio_num_t)PIN_TB_AUX_OUT);  // Remove the auxiliary trans-brake output's internal HIGH bias.
}  // End configureBootIoSafeStates.

// Shared LED states and startup animation.
static void driveVisibleIndicatorStates(bool redOn, bool blueOn, bool yellowOn, bool greenOn){  // Apply the four external LED commands in the fixed red, blue, yellow, green order.
  driveVisibleIndicatorPin(PIN_RED_LED, redOn);  // Send the selected timing-cut or MAP-flash state to the shared red LED driver.

  driveVisibleIndicatorPin(PIN_BLUE_LED, blueOn);  // Send the selected low-level state to the shared blue LED driver.

  driveVisibleIndicatorPin(PIN_YELLOW_LED, yellowOn);  // Send the selected boost-cut state to the shared yellow LED driver.

  driveVisibleIndicatorPin(PIN_GREEN_LED, greenOn);  // Send the selected ready, degraded-spray, or reminder state to the shared green LED driver.
}  // End driveVisibleIndicatorStates.

static void setOnlyVisibleIndicatorLed(int pin, bool on){  // Set a lamp-check slice to all dark or to one selected external LED.
  driveVisibleIndicatorStates(false, false, false, false);  // Clear all four external LEDs before selecting a single colour.

  if(!on) return;  // Finish with every LED dark when the requested on state is false.

  driveVisibleIndicatorPin(pin, true);  // Light the selected colour through the shared driver, which rejects unrelated pins.
}  // End setOnlyVisibleIndicatorLed.

static void pwmIndicatorLed(int pin, uint8_t duty255, uint8_t cycles, uint16_t periodUs){  // Generate boot-animation brightness from a zero-to-255 duty, cycle count, and period in microseconds.
  const uint32_t onUs = ((uint32_t)periodUs * (uint32_t)duty255) / 255U;  // Convert the brightness fraction into LED on-time in microseconds.

  const uint32_t offUs = (periodUs > onUs) ? (periodUs - onUs) : 0U;  // Use the nonnegative remainder of the period as LED off-time in microseconds.

  for(uint8_t cycle = 0; cycle < cycles; ++cycle){  // Repeat the requested number of complete brightness cycles.
    if(onUs > 0U){  // Handle the lit portion only when its calculated duration is positive.
      setOnlyVisibleIndicatorLed(pin, true);  // Light only the chosen LED for this cycle's on portion.
      delayMicroseconds(onUs);  // Keep that LED commanded on for the calculated number of microseconds.
    }  // End the LED PWM on-time branch.

    if(offUs > 0U){  // Handle the dark portion only when its calculated duration is positive.
      setOnlyVisibleIndicatorLed(pin, false);  // Turn all external LEDs off for this cycle's dark portion.
      delayMicroseconds(offUs);  // Keep the LEDs dark for the calculated number of microseconds.
    }  // End the LED PWM off-time branch.
  }  // End the repeated LED brightness-cycle loop.
}  // End pwmIndicatorLed.

static void crossfadeIndicatorLeds(int fromPin, int toPin, uint8_t steps, uint8_t cyclesPerStep, uint16_t periodUs){  // Fade between two LED pins using brightness steps and repeated periods measured in microseconds.
  for(uint8_t step = 0; step <= steps; ++step){  // Include both endpoints as the incoming colour progresses from dark to fully bright.
    const uint8_t toDuty = (uint8_t)(((uint16_t)step * 255U) / steps);  // Scale this step to the incoming LED's zero-to-255 brightness.

    const uint8_t fromDuty = (uint8_t)(255U - toDuty);  // Give the outgoing LED the complementary brightness so the pair totals 255.

    const uint32_t fromOnUs = ((uint32_t)periodUs * (uint32_t)fromDuty) / 255U;  // Convert the outgoing brightness to its share of the period in microseconds.
    const uint32_t toOnUs = ((uint32_t)periodUs * (uint32_t)toDuty) / 255U;  // Convert the incoming brightness to its share of the period in microseconds.

    const uint32_t offUs = (periodUs > (fromOnUs + toOnUs))  // Check whether rounding left any unused time in this PWM period.
      ? (periodUs - fromOnUs - toOnUs)  // Use the remaining microseconds as an all-dark interval when time remains.
      : 0U;  // Otherwise assign no dark interval to this crossfade period.

    for(uint8_t cycle = 0; cycle < cyclesPerStep; ++cycle){  // Repeat this brightness pair for the configured number of cycles per step.
      if(fromOnUs > 0U){  // Display the outgoing colour only if its time share is positive.
        setOnlyVisibleIndicatorLed(fromPin, true);  // Light only the outgoing LED through the shared lamp helper.
        delayMicroseconds(fromOnUs);  // Hold the outgoing colour for its calculated microsecond share.
      }  // End the outgoing-colour time-share branch.

      if(toOnUs > 0U){  // Display the incoming colour only if its time share is positive.
        setOnlyVisibleIndicatorLed(toPin, true);  // Light only the incoming LED through the shared lamp helper.
        delayMicroseconds(toOnUs);  // Hold the incoming colour for its calculated microsecond share.
      }  // End the incoming-colour time-share branch.

      if(offUs > 0U){  // Handle any time left over after both colour shares.
        driveVisibleIndicatorStates(false, false, false, false);  // Command all four LEDs dark during the rounding remainder.
        delayMicroseconds(offUs);  // Wait out the remaining microseconds of this crossfade period.
      }  // End the crossfade rounding-remainder branch.
    }  // End the repeated cycles for this crossfade step.
  }  // End the crossfade brightness-step loop.
}  // End crossfadeIndicatorLeds.

static void runBootLedLampCheck(){  // Run the startup yellow, blue, red, green lamp sequence before normal control begins.
  struct LampCheckStep {  // Define the pin-and-name record used by each lamp-check step.
    int pin;  // Store the symbolic LED's GPIO number in this step.
    const char* name;  // Store the colour text used to identify this step in serial messages.
  };  // End the LampCheckStep record declaration.

  const LampCheckStep ledSteps[] = {  // Define the fixed lamp-check sequence as an array of pin-and-name records.
    {PIN_YELLOW_LED, "yellow"},  // Test yellow first using its pin constant and serial colour name.
    {PIN_BLUE_LED, "blue"},  // Test blue second using its pin constant and serial colour name.
    {PIN_RED_LED, "red"},  // Test red third using its pin constant and serial colour name.
    {PIN_GREEN_LED, "green"}  // Test green last using its pin constant and serial colour name.
  };  // End the ledSteps lamp-sequence array.

  const uint8_t ledCount = (uint8_t)(sizeof(ledSteps) / sizeof(ledSteps[0]));  // Derive the number of lamp steps from the array sizes so the loop matches its entries.

  const uint8_t fadeSteps = 10;  // Use ten brightness steps for each fade.
  const uint8_t pwmCyclesPerStep = 4;  // Repeat each brightness step for four PWM cycles.
  const uint16_t pwmPeriodUs = 1000;  // Make each animation PWM period 1000 microseconds, or one millisecond.

  const uint16_t holdMs = 500;  // Hold each fully lit colour for 500 milliseconds.

  if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS) Serial.println("[BOOTLED] lamp_check_begin");  // Print the lamp-check marker only for specialty diagnostics.

  for(uint8_t ledIndex = 0; ledIndex < ledCount; ++ledIndex){  // Process every colour in the accepted lamp-check order.
    const int currentPin = ledSteps[ledIndex].pin;  // Read this step's LED pin from the sequence.
    const char* currentName = ledSteps[ledIndex].name;  // Read this step's colour name for the hold diagnostics.

    if(ledIndex == 0){  // Fade the first colour up from darkness because no earlier colour is lit.
      for(uint8_t step = 1; step <= fadeSteps; ++step){  // Increase the first colour through the ten nonzero brightness steps.
        const uint8_t duty255 = (uint8_t)(((uint16_t)step * 255U) / fadeSteps);  // Convert the current fade step to a zero-to-255 brightness command.
        pwmIndicatorLed(currentPin, duty255, pwmCyclesPerStep, pwmPeriodUs);  // Display this brightness using the configured cycle count and microsecond period.
      }  // End the first-colour fade-in loop.
    }else{  // End the first-colour branch and crossfade later colours from their predecessor.
      const int previousPin = ledSteps[ledIndex - 1].pin;  // Read the preceding colour's pin from the sequence.
      crossfadeIndicatorLeds(previousPin, currentPin, fadeSteps, pwmCyclesPerStep, pwmPeriodUs);  // Crossfade from that preceding LED into the current LED through the shared driver.
    }  // End the first-colour versus later-colour fade selection.

    setOnlyVisibleIndicatorLed(currentPin, true);  // Command this colour fully HIGH for its hold using the same helper for all colours.

    if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Log the start of this hold only for specialty diagnostics.
      Serial.printf(  // Begin the formatted hold-start diagnostic message.
        "[BOOTLED] %s_hold_begin command=1 readback=%d pin=%d\n",  // Specify the unchanged message fields for colour, HIGH command, pin readback, and pin number.
        currentName,  // Supply the current colour name for the hold-start message.
        gpio_get_level((gpio_num_t)currentPin),  // Read the controller pin's logic level for the hold-start message.
        currentPin  // Supply the selected GPIO number for the hold-start message.
      );  // End the Serial.printf call for the start of this colour's hold.
    }  // End the hold-start diagnostic branch.

    delay(holdMs);  // Keep this colour fully commanded HIGH for the complete 500-millisecond hold.

    if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Log the end of this hold only for specialty diagnostics.
      Serial.printf(  // Begin the formatted hold-end diagnostic message.
        "[BOOTLED] %s_hold_end command=1 readback=%d pin=%d\n",  // Specify the unchanged end-of-hold fields for colour, command, readback, and pin number.
        currentName,  // Supply the current colour name for the hold-end message.
        gpio_get_level((gpio_num_t)currentPin),  // Read the controller pin's logic level again at the end of the hold.
        currentPin  // Supply the selected GPIO number for the hold-end message.
      );  // End the Serial.printf call for the end of this colour's hold.
    }  // End the hold-end diagnostic branch.
  }  // End the loop through all four lamp-check colours.

  const int finalPin = ledSteps[ledCount - 1].pin;  // Select the last colour, green, for the final fade to darkness.
  for(int step = fadeSteps; step >= 1; --step){  // Step downward from full brightness to the smallest nonzero fade level.
    const uint8_t duty255 = (uint8_t)(((uint16_t)step * 255U) / fadeSteps);  // Convert this descending step into the final LED's brightness command.
    pwmIndicatorLed(finalPin, duty255, pwmCyclesPerStep, pwmPeriodUs);  // Display the final LED at this fading brightness for the configured cycles.
  }  // End the final green fade-out loop.

  driveVisibleIndicatorStates(false, false, false, false);  // Explicitly turn every external LED off before normal runtime begins.

  if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS) Serial.println("[BOOTLED] lamp_check_end");  // Print the lamp-check marker only for specialty diagnostics.
}  // End runBootLedLampCheck.

// Final fluid, safety, and indicator commands.
static float applyFinalFluidOutputs(  // Apply final fluid-output commands and return zero because the pump output is binary.
  const RuntimeConfigSnapshot &cfg,  // Receive the control pass's settings snapshot.
  bool finalSolenoidOpen,  // Receive the final binary Snow-solenoid command after safety and Test forcing.
  float finalPumpDuty,  // Receive the final pump-duty command as a percentage.
  bool pumpOutputAuthorized  // Receive the independent permission required for any positive pump output.
){  // End the applyFinalFluidOutputs parameter list and begin applying this pass's commands.
  solenoidOpen = finalSolenoidOpen;  // Publish whether the Snow solenoid is commanded open.
  gpioFast(PIN_SOLENOID_DRIVER, solenoidOpen);  // Drive GPIO16 HIGH to energize the normally closed Snow solenoid, or LOW to close it.

  pumpRelayWrite(finalPumpDuty, 0.0f, pumpOutputAuthorized);  // Apply the authorized binary active-HIGH relay command on GPIO26.
  cmdDuty = pumpPwmAppliedDutyPct;  // Report the applied binary command, including a fail-safe OFF after an output fault.
  pumpOn = cmdDuty > 0.0f;  // Report relay ON only while the driver has accepted the ON command.
  writePumpDutyAnalog(cmdDuty);  // GPIO25 follows the applied relay command: 0 V for OFF and nominal 3.3 V for ON.
  return 0.0f;  // There is no pump PWM frequency in the relay revision.
}  // End applyFinalFluidOutputs.

static bool degradedGreenReminderIsOn(  // Calculate whether the idle degraded-mode green reminder should currently be lit.
  bool degradedLineSensorMode,  // Receive whether failed-line-sensor degraded operation is available.
  bool degradedLineSensorSprayActiveNow,  // Receive whether degraded operation currently commands active spray.
  uint32_t nowMs  // Receive the control pass's current millisecond timestamp.
){  // End the degradedGreenReminderIsOn parameter list and begin reminder timing.
  static uint32_t reminderCycleStartedMs = 0;  // Retain the reminder cycle's starting millisecond time between calls; zero means no cycle.
  if(!degradedLineSensorMode || degradedLineSensorSprayActiveNow){  // Suppress the idle reminder when degraded mode is off or degraded spray is commanded.
    reminderCycleStartedMs = 0;  // Forget the old cycle so the next degraded idle period starts with its first pulse.
    return false;  // Return a dark reminder state during these non-idle-reminder conditions.
  }  // End the reminder suppression and cycle-reset branch.

  if(reminderCycleStartedMs == 0){  // Start a reminder cycle when no starting timestamp is stored.
    reminderCycleStartedMs = nowMs;  // Use this pass's millisecond timestamp as the cycle origin.
  }  // End the new reminder-cycle initialization branch.

  uint32_t phaseMs = elapsedMs(reminderCycleStartedMs, nowMs);  // Calculate elapsed cycle time in milliseconds using wrap-safe subtraction.
  if(phaseMs >= DEGRADED_GREEN_REMINDER_PERIOD_MS){  // Start a new cycle once the five-second reminder period has elapsed.
    reminderCycleStartedMs = nowMs;  // Record this pass as the start of the next five-second cycle.
    phaseMs = 0;  // Begin that new cycle at phase zero so the first pulse starts immediately.
  }  // End the reminder-cycle rollover branch.

  const uint32_t secondPulseStartedMs = DEGRADED_GREEN_REMINDER_PULSE_MS * 2U;  // Place the second pulse at 500 milliseconds, after one pulse and one dark gap.
  const uint32_t secondPulseEndedMs = DEGRADED_GREEN_REMINDER_PULSE_MS * 3U;  // End the second pulse at 750 milliseconds, three pulse lengths into the cycle.
  return phaseMs < DEGRADED_GREEN_REMINDER_PULSE_MS ||  // Light the reminder during the first 250 milliseconds of the cycle.
    (phaseMs >= secondPulseStartedMs && phaseMs < secondPulseEndedMs);  // Also light it from 500 through 749 milliseconds and keep it dark at all other phases.
}  // End degradedGreenReminderIsOn.

static void applyFinalSafetyAndIndicatorOutputs(  // Apply final safety relay commands and the four external LED meanings.
  const RuntimeConfigSnapshot &cfg,  // Receive this control pass's configuration, including the combined sensor-safety bypass.
  uint32_t nowMs,  // Receive the current millisecond timestamp for red flashing and the green reminder.
  bool degradedLineSensorMode,  // Receive whether failed-line-sensor degraded operation is available.
  bool sprayRequested,  // Receive whether the control loop currently requests automatic spray.
  bool levelLow,  // Receive the effective low-fluid state after input and Test-force processing.
  bool finalSolenoidOpen,  // Receive whether the final Snow-solenoid command is open.
  float finalPumpDuty  // Receive the final pump-duty command in percent.
){  // End the applyFinalSafetyAndIndicatorOutputs parameter list and begin state calculation.
  degradedLineSensorSprayActive = degradedLineSensorMode && sprayRequested && finalSolenoidOpen && finalPumpDuty > 0.0f;  // Mark degraded spray commanded only when mode, request, open solenoid, and positive pump duty agree.

  const bool mapFaultRedFlashActive = (mapSensorElectricalFault || cfg.forceMapSensorElectricalFault) &&  // Enable the critical red warning for a physical or forced MAP fault.
    !cfg.mapSensorMonitorBypass && !cfg.sensorFaultSafetyBypass;  // Honor both the individual and combined sensor-safety bypasses.
  const bool mapFaultRedFlashOn = mapFaultRedFlashActive &&  // Require that critical MAP warning to be enabled before lighting its flash phase.
    ((nowMs / MAP_FAULT_RED_LED_PHASE_MS) % 2U == 0U);  // Alternate red between 1000 milliseconds on and 1000 milliseconds off using the clock phase.

  const bool degradedGreenReminderOn = degradedGreenReminderIsOn(  // Ask the reminder helper whether idle degraded operation needs a green pulse.
    degradedLineSensorMode, degradedLineSensorSprayActive, nowMs);  // Supply degraded-mode state, commanded spray state, and current time to the reminder calculation.

  greenLedOn = (sprayRequested && pressureReady) || degradedLineSensorSprayActive || degradedGreenReminderOn;  // Light green for requested pressure-ready spray, commanded degraded spray, or its idle reminder.
  blueLedOn = levelLow;  // Make blue follow the effective low-fluid condition only.
  yellowLedOn = boostCutOn;  // Make yellow follow the final boost-cut state only.
  redLedOn = mapFaultRedFlashActive ? mapFaultRedFlashOn : timingCutOn;  // Show the MAP flash on red when active; otherwise make red follow the timing-cut state.
  driveVisibleIndicatorStates(redLedOn, blueLedOn, yellowLedOn, greenLedOn);  // Send all four chosen states through the one shared external-LED driver.

  gpioFast(PIN_TIMING_CUT_DRIVER, timing_cut_driver_active_high ? timingCutOn : !timingCutOn);  // Drive GPIO32 LOW for timing cut and HIGH for healthy with the maintained active-low polarity.
  gpioFast(PIN_BOOST_CUT_DRIVER, boost_cut_driver_active_high ? !boostCutOn : boostCutOn);  // Drive GPIO23 LOW for boost cut and HIGH for boost permission with the maintained polarity.
}  // End applyFinalSafetyAndIndicatorOutputs.
