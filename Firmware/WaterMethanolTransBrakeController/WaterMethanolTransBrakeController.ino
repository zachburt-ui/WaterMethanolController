// Water Methanol & Trans-Brake Controller firmware.
// This build reads MAP and line pressure.
// It turns a ten-point percent curve into a density-corrected nozzle-flow target.
// It captures barometric pressure at boot for nozzle differential-pressure math.
// The Test Section can temporarily override barometric pressure for bench work.
// A normal request first primes with the Snow solenoid closed, then opens it only
// after the saved line-pressure gate; the relay remains fully ON for the request.
// Safety watches modelled M100 delivery, nozzle differential pressure, and tank level.
// Low level before spray causes boost cut only.
// Low level during spray causes timing cut, boost cut, and low-level boost-cut retention.
// Nozzle-delivery and spray-response boost-cut retention stay latched until reboot unless their own bypass is on.
// Timing-cut latches can auto-clear when that setting is enabled.
// Blue LED means low level only.
// Yellow LED means boost cut only.
// Red LED means timing cut only.
// Green LED means the active spray request reached its ready latch.
// Pump PWM uses the same software-timed pulse method as the proven trans-brake output.
// The web task runs on core 0 for network stability.
// The control task runs on core 1 for math, safety, and outputs.
// The user interface is the web UI with live status, curve editing, settings, and bench tools.

#include <Arduino.h>  // Includes the library needed by this firmware section.
// B-167: the DA profile lets Wi-Fi take GPIO25 (DAC) and GPIO2 (status LED).
// Load Arduino's board definitions before rejecting that incompatible profile.
#if defined(ARDUINO_ESP32_WROOM_DA) || defined(BOARD_HAS_DUAL_ANTENNA)  // Selects whether this compile-time branch is included.
#error "GPIO25 DAC conflicts with DA Wi-Fi antenna switching. Select ESP32 Dev Module with Min SPIFFS OTA partitions, not ESP32-WROOM-DA."  /* Stops compilation with the board-selection warning shown here. */  // Keeps the board-selection error visible without changing its diagnostic text.
#endif  // Selects whether this compile-time branch is included.

#include <WiFi.h>  // Includes the library needed by this firmware section.
#include <WebServer.h>  // Includes the library needed by this firmware section.
#include <WebSocketsServer.h>  // Includes the library needed by this firmware section.
#include <Update.h>  // Provides ESP32 inactive-slot application updates from the local web page.
#include <ESPmDNS.h>  // Includes the library needed by this firmware section.
#include <DNSServer.h>  // Includes the library needed by this firmware section.
#include <Preferences.h>  // Includes the library needed by this firmware section.
#include <ArduinoJson.h>  // Includes the library needed by this firmware section.
#include "freertos/FreeRTOS.h"  // Includes the library needed by this firmware section.
#include "freertos/semphr.h"  // Includes the library needed by this firmware section.
#include "freertos/task.h"  // Includes the library needed by this firmware section.
#include "driver/gpio.h"  // Includes the library needed by this firmware section.
#include "driver/rtc_io.h"  // Includes the library needed by this firmware section.
#include "esp_timer.h"  // Includes the library needed by this firmware section.
#include "esp_system.h"  // Includes the library needed by this firmware section.
#include <math.h>  // Includes the library needed by this firmware section.
// Forward declaration for the embedded web interface markup (defined in WebUI.ino).
extern const char INDEX_HTML[];  // Declares INDEX_HTML for use by the controller.
// Firmware version is used for boot logs and the one-time default-load build tag.
#define FIRMWARE_REVISION "v4.1.3"  // New relay release; earlier revision numbers remain reserved for their original builds.
#define FIRMWARE_BUILD_DATE __DATE__  // Defines a named compile-time value used by the firmware.
#define FIRMWARE_BUILD_TIME __TIME__  // Defines a named compile-time value used by the firmware.
const char* FIRMWARE_VERSION = "WaterMethanol_" FIRMWARE_REVISION "_" FIRMWARE_BUILD_DATE "_" FIRMWARE_BUILD_TIME;  // Declares FIRMWARE_VERSION for use by the controller.

// User Config (Top).

// Pins (Edit Here).
static const int PIN_SOLENOID_DRIVER = 16;  // MOSFET board channel 3: active high opens the normally closed Snow 40060 / SP30105 solenoid.
static const int PIN_PUMP_DRIVER    = 26;  // Temporary active-HIGH pump relay using the owner's v4.0.5 pin map.
static const int PIN_RED_LED        = 33;  // Red LED output: solid means timing cut; slow flashing means a critical raw MAP fault.
static const int PIN_BLUE_LED       = 22;  // Blue LED output: active high means low level.
static const int PIN_YELLOW_LED     = 17;  // Active-HIGH boost-cut LED using the owner's v4.0.5 pin map.
static const int PIN_GREEN_LED      = 4;  // Green LED output: solid for spray; an idle double pulse means failed-line degraded mode.
static const int PIN_PUMP_DUTY_DAC = 25;  // True analog output: 0 to 3.3 V represents 0 to 100 percent final pump duty.
static const int PIN_TIMING_CUT_DRIVER = 32;  // MOSFET board channel 1: active low commands the timing-cut relay path.
static const int PIN_BOOST_CUT_DRIVER  = 23;  // MOSFET board channel 2: active high allows boost and LOW commands boost cut.
static const int PIN_WIFI_LED       = 2;  // Onboard Wi-Fi/status LED: active high means STA has a valid IP or AP has a connected client.
static const int PIN_LEVEL_SWITCH   = 27;  // Tank low level switch input (default: high means low level).
static const int PIN_ADC_MAP        = 34;  // Manifold absolute pressure sensor analog input.
static const int PIN_ADC_LINE       = 35;  // Zero-to-three-hundred-psi line pressure sensor analog input.
static const int PIN_TB_OUTPUT      = 18;  // MOSFET board channel 4: active high applies the trans-brake solenoid.
static const int PIN_TB_AUX_OUT     = 5;  // Transbrake auxiliary output: active high means brake is held while armed.
static const int PIN_TB_BRAKE       = 19;  // Transbrake brake input: active low while the brake switch is held.
static const int PIN_TB_BUMP        = 21;  // Transbrake bump input: active low while the bump button is pressed.
static const int PIN_TB_MODE        = 14;  // Transbrake mode input: active low press toggles Single Shot and Continuous.
static const int PIN_TB_ARM         = 13;  // Transbrake arm input: active low means armed.

// Wireless access-point and multicast domain-name-system settings.
// These values can be changed in the web UI and saved in preferences.
static String wifiSsid = "watermeth";  // Access point network name.
static bool   wifiUsePassword = false;  // Blank password keeps the access point open.
static String wifiPass = "";  // Eight or more characters protects the access point; blank leaves it open.
// Firmware Wi-Fi defaults are only first-boot values.
// After the first save, the saved values persist across reboots.
static const uint8_t FW_WIFI_MODE = 1;  // First-boot default is station mode with the preset credentials below.
#include "StationCredentials.h"  // Read the network profile from a local file excluded from Git.

static const int   AP_CH     = 1;  // Access point channel.
static const bool  AP_HIDDEN = false;  // Access point visibility flag.
static const int   AP_MAX    = 4;  // Maximum clients allowed on the access point.
// Wi-Fi mode values are listed below.
// 0 = access point only.
// 1 = station only.
// Legacy saved value 2 is migrated to station only during load/apply.
static uint8_t wifi_mode = FW_WIFI_MODE;  // Declares wifi_mode for use by the controller.
static String  sta_ssid  = FW_STA_SSID;  // Default station network name, overridden by saved preferences.
static String  sta_pass  = FW_STA_PASS;  // Default station password, overridden by saved preferences.
// Network status line shown in the user interface status endpoint.
static String netLine = "";  // Declares netLine for use by the controller.
// Station diagnostics are updated by the Wi-Fi event task and read by the web task.
static const uint32_t WIFI_STA_RETRY_INTERVAL_MS = 15000U;  // Declares WIFI_STA_RETRY_INTERVAL_MS for use by the controller.
static volatile uint32_t wifiStaLastAttemptMs = 0;  // Declares wifiStaLastAttemptMs for use by the controller.
static volatile uint32_t wifiStaLastEventMs = 0;  // Declares wifiStaLastEventMs for use by the controller.
static volatile uint32_t wifiStaAttemptCount = 0;  // Declares wifiStaAttemptCount for use by the controller.
static volatile uint32_t wifiStaDisconnectCount = 0;  // Declares wifiStaDisconnectCount for use by the controller.
static volatile uint8_t wifiStaLastDisconnectReason = 0;  // Declares wifiStaLastDisconnectReason for use by the controller.
static volatile bool wifiStaAssociated = false;  // Declares wifiStaAssociated for use by the controller.
static volatile bool wifiStaHasIp = false;  // Declares wifiStaHasIp for use by the controller.
static volatile uint8_t wifiApClientCount = 0;  // Declares wifiApClientCount for use by the controller.
// Captive portal domain name system server (matches Bumpbox behavior).
DNSServer dnsServer;  // Declares dnsServer for use by the controller.
// Analog-to-digital conversion and sensor scaling.
// Divider ratios are applied first.
// Sensor slope and offset are applied after that.
static const int   ADC_BITS = 12;  // Declares ADC_BITS for use by the controller.
static const float ADC_VREF = 3.30f;  // Declares ADC_VREF for use by the controller.
// Divider ratios are ADC volts divided by sensor volts.
// Example: a 5 V sensor into a 3.3 V ADC uses about 0.66.
static float map_div_ratio  = 0.66f;  // Declares map_div_ratio for use by the controller.
static float line_div_ratio = 0.66f;  // Declares line_div_ratio for use by the controller.
// ADC correction is separate from the sensor manufacturer calibration.
// Gain and offset are applied to the measured ADC pin voltage before divider math.
// This lets the sensor slope and offset stay in their own layer.
// One shared correction pair is used because MAP and line pressure use the same ADC front end.
// Neutral defaults keep a new flash portable until user trim is added.
static float adc_input_gain = 1.0000f;  // Declares adc_input_gain for use by the controller.
static float adc_input_offset_v = 0.000f;  // Declares adc_input_offset_v for use by the controller.
// This is the shared multi-point ADC correction curve in pin-voltage space.
// Input breakpoints stay fixed.
// Output values can be tuned to flatten board-specific midrange bow.
static const uint8_t ADC_CURVE_PTS = 8;  // Declares ADC_CURVE_PTS for use by the controller.
static const float adc_curve_in_v[ADC_CURVE_PTS] = {0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.3f};  // Declares adc_curve_in_v for use by the controller.
static float adc_curve_out_v[ADC_CURVE_PTS] = {0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.3f};  // Declares adc_curve_out_v for use by the controller.
// The web task and control task both use the ADC curve.
// This spinlock keeps those cross-core curve reads and writes coherent.
portMUX_TYPE adcCurveMux = portMUX_INITIALIZER_UNLOCKED;  // Declares adcCurveMux for use by the controller.
// Sensor conversion follows slope * volts + offset.
// MAP uses total span over 0-5 V plus an offset at 0 V.
static float map_kpa_linear_hpt  = 312.5f;  // Default General Motors three bar (LSA and LS9).
static float map_kpa_offset_hpt  = -11.25f;  // Declares map_kpa_offset_hpt for use by the controller.
static float map_kpa_per_v       = map_kpa_linear_hpt / 5.0f;  // Derived slope used internally.
static const float MAP_SIGNAL_LOW_VOLTS = 0.5f;  // Normal low electrical endpoint for the supported MAP presets.
static const float MAP_SIGNAL_HIGH_VOLTS = 4.5f;  // Normal high electrical endpoint for the supported MAP presets.

static float line_low_volts = 0.5f;  // Given-spec low electrical endpoint for the line pressure sensor.
static float line_low_psi = 0.0f;  // Given-spec pressure at the low electrical endpoint.
static float line_high_volts = 4.5f;  // Given-spec high electrical endpoint for the line pressure sensor.
static float line_high_psi = 300.0f;  // Given-spec pressure at the high electrical endpoint.
static float line_psi_per_v  = 75.0f;  // Derived line pressure slope.
static float line_psi_offset = -37.5f;  // Derived line pressure offset.

// Configurable Snow nozzle and water/methanol mixture model.
static float nozzle_rated_gph_at_100psi = 16.0f;  // Declares nozzle_rated_gph_at_100psi for use by the controller.
static float methanol_pct_vol = 100.0f;  // Declares methanol_pct_vol for use by the controller.
static const float NOZZLE_REFERENCE_DP_PSI = 100.0f;  // Declares NOZZLE_REFERENCE_DP_PSI for use by the controller.
// These measured 20 C pure-fluid endpoints convert a pre-mix volume fraction
// into mass fraction before the experimental solution-density fit is evaluated.
static const float MODEL_WATER_DENSITY_G_PER_ML = 0.9982f;  // Declares MODEL_WATER_DENSITY_G_PER_ML for use by the controller.
static const float MODEL_METHANOL_DENSITY_G_PER_ML = 0.7912f;  // Declares MODEL_METHANOL_DENSITY_G_PER_ML for use by the controller.

// Host name for mDNS.
static String mdnsHost = "watermeth";  // Declares mdnsHost for use by the controller.
static bool mdnsRunning = false;  // Declares mdnsRunning for use by the controller.
// Temporary binary relay replacing the failed pump motor driver.
#define PUMP_VARIABLE_CONTROL_ENABLED 0  // Temporary relay mode excludes speed feedback and learned duty corrections.
static const bool pump_relay_active_high = true;  // GPIO26 HIGH energizes the relay; LOW releases it.
static float tb_pwm_hz = 20.0f;  // Transbrake bump PWM frequency in hertz.
static float tb_duty_pct = 65.0f;  // Transbrake bump PWM duty in percent.
static uint32_t tb_bump_time_ms = 150;  // Transbrake single-shot bump length in milliseconds.
static uint32_t tb_brake_debounce_ms = 30;  // Transbrake brake debounce time in milliseconds.
static bool tb_ramp_enabled = false;  // Transbrake bump ramp enable.
static uint32_t tb_ramp_time_ms = 30;  // Transbrake bump ramp duration in milliseconds.
static uint8_t tb_mode = 0;  // Transbrake mode: 0 = Single Shot, 1 = Continuous.
static uint32_t tb_safety_max_on_ms = 2000;  // Transbrake maximum allowed bump on-time.

// Safety and state values.
// Nozzle differential pressure is line gauge pressure plus active barometric reference minus manifold absolute pressure.
// These compile-time defaults also act as the recovery baseline if saved values are invalid.
static const uint32_t DEFAULT_DELIVERY_FAULT_DELAY_MS = 3000;  // Declares DEFAULT_DELIVERY_FAULT_DELAY_MS for use by the controller.
static const uint32_t DEFAULT_TIMING_CUT_AUTO_CLEAR_MS = 4000;  // Declares DEFAULT_TIMING_CUT_AUTO_CLEAR_MS for use by the controller.
static const float DEFAULT_NOZZLE_MONITOR_ARM_TARGET_PCT = 5.0f;  // Declares DEFAULT_NOZZLE_MONITOR_ARM_TARGET_PCT for use by the controller.
static const uint32_t DEFAULT_DELIVERY_READY_DWELL_MS = 100;  // Declares DEFAULT_DELIVERY_READY_DWELL_MS for use by the controller.
static const float DEFAULT_DELIVERY_FAST_RATIO = 0.50f;  // Declares DEFAULT_DELIVERY_FAST_RATIO for use by the controller.
static const uint32_t DEFAULT_DELIVERY_FAST_MS = 150;  // Declares DEFAULT_DELIVERY_FAST_MS for use by the controller.
static const float DEFAULT_DELIVERY_NORMAL_RATIO = 0.90f;  // Declares DEFAULT_DELIVERY_NORMAL_RATIO for use by the controller.
static const uint32_t DEFAULT_NOZZLE_MONITOR_SETTLE_MS = 500;  // Declares DEFAULT_NOZZLE_MONITOR_SETTLE_MS for use by the controller.
static const uint32_t DEFAULT_LEVEL_DEBOUNCE_MS = 300;  // Declares DEFAULT_LEVEL_DEBOUNCE_MS for use by the controller.
static const uint32_t DEFAULT_PRESSURE_READY_TIMEOUT_MS = 3000;  // Declares DEFAULT_PRESSURE_READY_TIMEOUT_MS for use by the controller.
static const float DEFAULT_SPRAY_ENABLE_LINE_TARGET_PSI = 170.0f;  // Declares DEFAULT_SPRAY_ENABLE_LINE_TARGET_PSI for use by the controller.
static const float SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS = 0.10f;  // Declares SENSOR_ELECTRICAL_FAULT_MARGIN_VOLTS for use by the controller.
static const uint32_t SENSOR_ELECTRICAL_FAULT_CONFIRM_MS = 100;  // Declares SENSOR_ELECTRICAL_FAULT_CONFIRM_MS for use by the controller.
static const uint32_t SENSOR_ELECTRICAL_FAULT_RECOVERY_MS = 500;  // Declares SENSOR_ELECTRICAL_FAULT_RECOVERY_MS for use by the controller.
// A critical raw MAP fault owns a deliberately slow red warning pattern. One
// second lit followed by one second dark makes flashing red visibly different
// from the solid red which continues to mean timing cut in normal operation.
static const uint32_t MAP_FAULT_RED_LED_PHASE_MS = 1000;  // Declares MAP_FAULT_RED_LED_PHASE_MS for use by the controller.
// A recoverable line-pressure failure uses green because green already belongs
// to the methanol system. Two quarter-second pulses begin each five-second idle
// degraded-mode cycle; active degraded spraying still holds green solid.
static const uint32_t DEGRADED_GREEN_REMINDER_PERIOD_MS = 5000;  // Declares DEGRADED_GREEN_REMINDER_PERIOD_MS for use by the controller.
static const uint32_t DEGRADED_GREEN_REMINDER_PULSE_MS = 250;  // Declares DEGRADED_GREEN_REMINDER_PULSE_MS for use by the controller.
static const float RESTRICTION_ARM_TARGET_PCT = 75.0f;  // Declares RESTRICTION_ARM_TARGET_PCT for use by the controller.
// Base warning threshold; the monitor uses the higher of this and the existing
// feedback duty floor so its low-command condition remains reachable.
static const float RESTRICTION_MAX_PUMP_DUTY_PCT = 5.0f;  // Declares RESTRICTION_MAX_PUMP_DUTY_PCT for use by the controller.
static const float RESTRICTION_MIN_AVAILABLE_RATIO = 1.25f;  // Declares RESTRICTION_MIN_AVAILABLE_RATIO for use by the controller.
static const float RESTRICTION_MAX_DP_DECAY_PSI = 10.0f;  // Declares RESTRICTION_MAX_DP_DECAY_PSI for use by the controller.
static const uint32_t RESTRICTION_CONFIRM_MS = 2000;  // Declares RESTRICTION_CONFIRM_MS for use by the controller.
// Flow-feedback tuning is shared by the controller and the full-function
// serial configuration record, so keep one definition ahead of both users.
static const float FLOW_CONTROL_DEADBAND_MIN_GPH = 0.10f;  // Declares FLOW_CONTROL_DEADBAND_MIN_GPH for use by the controller.
static const float FLOW_CONTROL_DEADBAND_RATIO = 0.05f;  // Declares FLOW_CONTROL_DEADBAND_RATIO for use by the controller.
static const float FLOW_CONTROL_MIN_ACTIVE_DUTY_PCT = 20.0f;  // Declares FLOW_CONTROL_MIN_ACTIVE_DUTY_PCT for use by the controller.
static const float FLOW_CONTROL_FAST_ATTACK_RATIO = 0.75f;  // Declares FLOW_CONTROL_FAST_ATTACK_RATIO for use by the controller.
static const float FLOW_CONTROL_DUTY_FAST_RISE_PCT_PER_SEC = 400.0f;  // Declares FLOW_CONTROL_DUTY_FAST_RISE_PCT_PER_SEC for use by the controller.
static const float FLOW_CONTROL_DUTY_FINE_RISE_PCT_PER_SEC = 150.0f;  // Declares FLOW_CONTROL_DUTY_FINE_RISE_PCT_PER_SEC for use by the controller.
static const float FLOW_CONTROL_DUTY_FALL_PCT_PER_SEC = 50.0f;  // Declares FLOW_CONTROL_DUTY_FALL_PCT_PER_SEC for use by the controller.
static const uint32_t FLOW_CONTROL_MAX_DT_MS = 100;  // Declares FLOW_CONTROL_MAX_DT_MS for use by the controller.
static const float REENTRY_READY_RELEASE_HYSTERESIS_PSI = 5.0f;  // Declares REENTRY_READY_RELEASE_HYSTERESIS_PSI for use by the controller.
static uint32_t delivery_fault_delay_ms = DEFAULT_DELIVERY_FAULT_DELAY_MS;  // Declares delivery_fault_delay_ms for use by the controller.
static uint32_t timing_cut_auto_clear_ms = DEFAULT_TIMING_CUT_AUTO_CLEAR_MS;  // Timing cut auto clear delay in milliseconds. Zero disables auto clear.
static float nozzle_monitor_arm_target_pct = DEFAULT_NOZZLE_MONITOR_ARM_TARGET_PCT;  // Declares nozzle_monitor_arm_target_pct for use by the controller.
static uint32_t nozzle_monitor_settle_ms = DEFAULT_NOZZLE_MONITOR_SETTLE_MS;  // Declares nozzle_monitor_settle_ms for use by the controller.
static uint32_t level_debounce_ms    = DEFAULT_LEVEL_DEBOUNCE_MS;  // Debounce time for the float switch.
static uint32_t pressure_ready_timeout_ms = DEFAULT_PRESSURE_READY_TIMEOUT_MS;  // Maximum time allowed to reach target line pressure before latching a pressure-ready fault.
static float spray_enable_line_target_psi = DEFAULT_SPRAY_ENABLE_LINE_TARGET_PSI;  // Pump-prime target. The Snow solenoid stays closed until this line pressure is reached.

// Level switch wiring is fixed.
// Pull-up input means grounded = level OK and open = low level.
static const bool level_active_high = true;  // A high logic level means low level.
static const bool boost_cut_driver_active_high = true;  // Active high permits boost; LOW commands the channel-2 boost-cut relay path.
static const bool timing_cut_driver_active_high = false;  // Active low: LOW commands the channel-1 timing-cut relay path; healthy state stays HIGH.
static const bool wifi_led_active_high = true;  // Active high turns the onboard Wi-Fi/status LED on.

// Forced latch states are bench-test tools.
// Every Test Section change is runtime-only until the operator presses Test Save.
static bool force_boost_cut = false;  // Declares force_boost_cut for use by the controller.
static bool force_timing_cut = false;  // Declares force_timing_cut for use by the controller.
static bool force_nozzle_delivery_fault = false;  // Declares force_nozzle_delivery_fault for use by the controller.
static bool force_spray_response_fault = false;  // Declares force_spray_response_fault for use by the controller.
static bool force_nozzle_restriction_warning = false;  // Declares force_nozzle_restriction_warning for use by the controller.
static bool force_map_sensor_electrical_fault = false;  // Bench-force the MAP electrical-fault safety path without changing the physical sensor reading.
static bool force_line_sensor_electrical_fault = false;  // Bench-force the line-pressure electrical-fault safety path without changing the physical sensor reading.
static bool nozzle_delivery_bypass = false;  // Declares nozzle_delivery_bypass for use by the controller.
static bool spray_response_bypass = false;  // Declares spray_response_bypass for use by the controller.
static bool low_level_safety_bypass = false;  // Declares low_level_safety_bypass for use by the controller.
static bool map_sensor_monitor_bypass = false;  // Declares map_sensor_monitor_bypass for use by the controller.
static bool line_sensor_monitor_bypass = false;  // Declares line_sensor_monitor_bypass for use by the controller.
static bool sensor_fault_safety_bypass = false;  // Declares sensor_fault_safety_bypass for use by the controller.
static bool degraded_linear_spray_mode = false;  // Declares the Degraded Linear Spray Mode setting for use by the controller.
static bool nozzle_restriction_monitor_bypass = false;  // Declares nozzle_restriction_monitor_bypass for use by the controller.
static uint8_t force_tb_brake_mode = 0;  // Transbrake brake force mode: 0 normal, 1 released, 2 held.
static uint8_t force_tb_bump_mode = 0;  // Transbrake bump force mode: 0 normal, 1 released, 2 pressed.
static uint8_t force_tb_arm_mode = 0;  // Transbrake arm force mode: 0 normal, 1 disarmed, 2 armed.
static uint8_t force_tb_mode_override = 0;  // Transbrake mode force: 0 normal, 1 Single Shot, 2 Continuous.
static uint8_t force_tb_output_mode = 0;  // Transbrake output force: 0 normal, 1 forced off, 2 forced on.
static float force_tb_duty_pct = -1.0f;  // Transbrake forced PWM duty for bench testing. Negative means use the saved duty setting.
static bool tb_session_armed = false;  // Touch and API session arm state. This clears on reboot.
// Spray curve with 10 points.
// The controller linearly interpolates between these points.
static const int CURVE_PTS = 10;  // Declares CURVE_PTS for use by the controller.
// The default curve starts around 3 psi boost.
// It reaches full spray request around 12 psi boost at sea-level barometric pressure.
// These kPa values are 120, 127, 134, 142, 149, 156, 163, 171, 178, and 185.
static float curve_kpa[CURVE_PTS]  = {120, 127, 134, 142, 149, 156, 163, 171, 178, 185};  // Declares curve_kpa for use by the controller.
static float curve_target_pct[CURVE_PTS] = {  6,   8,  16,  29,  45,  61,  76,  89,  98, 100};  // Declares curve_target_pct for use by the controller.
portMUX_TYPE sprayCurveMux = portMUX_INITIALIZER_UNLOCKED;  // Keeps spray-curve updates coherent across both cores.
// Target clamp is the hard ceiling on the percent-based flow request.
static float target_clamp_pct = 100.0f;  // Declares target_clamp_pct for use by the controller.
// Serial output behavior.
static const uint32_t SERIAL_BAUD_RATE = 115200UL;  // Use the standard monitor speed for the compact diagnostic stream.
static const uint32_t DEFAULT_SERIAL_STATUS_PERIOD_MS = 1000;  // Declares DEFAULT_SERIAL_STATUS_PERIOD_MS for use by the controller.
static bool serial_debug_enable = false;  // Keep serial diagnostics disabled by default; the UI/API can enable them for a focused bench session.
static uint32_t serial_status_period_ms = DEFAULT_SERIAL_STATUS_PERIOD_MS;  // Declares serial_status_period_ms for use by the controller.
static uint32_t serial_print_heartbeat_ms = 1000;  // Heartbeat interval.
static const bool SERIAL_SPECIALTY_DIAGNOSTICS = false;  // Keep the normal stream basic; enable this only for a focused bench investigation.
// Fault history stores the last non-clear safety or fault reason.

// It is informational history only.
// It does not mean a latch is active by itself.
static const size_t FAULT_HISTORY_TEXT_LEN = 96;  // Declares FAULT_HISTORY_TEXT_LEN for use by the controller.
static char fault_history_text[FAULT_HISTORY_TEXT_LEN] = "None";  // Declares fault_history_text for use by the controller.
static volatile bool faultHistoryDirty = false;  // Defers flash writes out of the control path while keeping the latest reason pending for persistence.
portMUX_TYPE faultHistoryMux = portMUX_INITIALIZER_UNLOCKED;  // Keeps fault-history text updates short and non-blocking across both cores.
portMUX_TYPE runtimeConfigMux = portMUX_INITIALIZER_UNLOCKED;  // Keeps live control settings and bench overrides coherent while the web task applies updates.

struct RuntimeConfigSnapshot {  // Starts the control block that follows this statement.
  float adcInputGain;  // Declares adcInputGain for use by the controller.
  float adcInputOffsetV;  // Declares adcInputOffsetV for use by the controller.
  float mapDivRatio;  // Declares mapDivRatio for use by the controller.
  float lineDivRatio;  // Declares lineDivRatio for use by the controller.
  float mapKpaPerV;  // Declares mapKpaPerV for use by the controller.
  float mapKpaOffsetHpt;  // Declares mapKpaOffsetHpt for use by the controller.
  float linePsiPerV;  // Declares linePsiPerV for use by the controller.
  float linePsiOffset;  // Declares linePsiOffset for use by the controller.
  float lineMinPsi;  // Declares lineMinPsi for use by the controller.
  float lineMaxPsi;  // Declares lineMaxPsi for use by the controller.
  float lineLowVolts;  // Declares lineLowVolts for use by the controller.
  float lineHighVolts;  // Declares lineHighVolts for use by the controller.
  uint32_t levelDebounceMs;  // Declares levelDebounceMs for use by the controller.
  uint8_t forceLevelMode;  // Declares forceLevelMode for use by the controller.
  float forceMapKpa;  // Declares forceMapKpa for use by the controller.
  float forceLinePsi;  // Declares forceLinePsi for use by the controller.
  float forceNozzleDpPsi;  // Declares forceNozzleDpPsi for use by the controller.
  float forceBaroKpa;  // Declares forceBaroKpa for use by the controller.
  uint8_t forceSolenoidMode;  // Declares forceSolenoidMode for use by the controller.
  float targetClampPct;  // Declares targetClampPct for use by the controller.
  bool sprayResponseBypass;  // Declares sprayResponseBypass for use by the controller.
  uint32_t pressureReadyTimeoutMs;  // Declares pressureReadyTimeoutMs for use by the controller.
  float sprayEnableLineTargetPsi;  // Declares sprayEnableLineTargetPsi for use by the controller.
  bool lowLevelSafetyBypass;  // Declares lowLevelSafetyBypass for use by the controller.
  bool nozzleDeliveryBypass;  // Declares nozzleDeliveryBypass for use by the controller.
  bool mapSensorMonitorBypass;  // Declares mapSensorMonitorBypass for use by the controller.
  bool lineSensorMonitorBypass;  // Declares lineSensorMonitorBypass for use by the controller.
  bool sensorFaultSafetyBypass;  // Declares sensorFaultSafetyBypass for use by the controller.
  bool degradedLinearSprayMode;  // Declares Degraded Linear Spray Mode for use by the controller.
  bool nozzleRestrictionMonitorBypass;  // Declares nozzleRestrictionMonitorBypass for use by the controller.
  bool forceBoostCut;  // Declares forceBoostCut for use by the controller.
  bool forceTimingCut;  // Declares forceTimingCut for use by the controller.
  bool forceNozzleDeliveryFault;  // Declares forceNozzleDeliveryFault for use by the controller.
  bool forceSprayResponseFault;  // Declares forceSprayResponseFault for use by the controller.
  bool forceNozzleRestrictionWarning;  // Declares forceNozzleRestrictionWarning for use by the controller.
  bool forceMapSensorElectricalFault;  // Declares forceMapSensorElectricalFault for use by the controller.
  bool forceLineSensorElectricalFault;  // Declares forceLineSensorElectricalFault for use by the controller.
  uint32_t timingCutAutoClearMs;  // Declares timingCutAutoClearMs for use by the controller.
  uint8_t forcePumpMode;  // Declares forcePumpMode for use by the controller.
  float nozzleRatedGphAt100Psi;  // Declares nozzleRatedGphAt100Psi for use by the controller.
  float methanolPctVol;  // Declares methanolPctVol for use by the controller.
  float tbPwmHz;  // Declares tbPwmHz for use by the controller.
  float tbDutyPct;  // Declares tbDutyPct for use by the controller.
  uint32_t tbBumpTimeMs;  // Declares tbBumpTimeMs for use by the controller.
  uint32_t tbBrakeDebounceMs;  // Declares tbBrakeDebounceMs for use by the controller.
  bool tbRampEnabled;  // Declares tbRampEnabled for use by the controller.
  uint32_t tbRampTimeMs;  // Declares tbRampTimeMs for use by the controller.
  uint8_t tbMode;  // Declares tbMode for use by the controller.
  uint32_t tbSafetyMaxOnMs;  // Declares tbSafetyMaxOnMs for use by the controller.
  uint8_t forceTbBrakeMode;  // Declares forceTbBrakeMode for use by the controller.
  uint8_t forceTbBumpMode;  // Declares forceTbBumpMode for use by the controller.
  uint8_t forceTbArmMode;  // Declares forceTbArmMode for use by the controller.
  uint8_t forceTbModeOverride;  // Declares forceTbModeOverride for use by the controller.
  uint8_t forceTbOutputMode;  // Declares forceTbOutputMode for use by the controller.
  float forceTbDutyPct;  // Declares forceTbDutyPct for use by the controller.
  bool tbSessionArmed;  // Declares tbSessionArmed for use by the controller.
  bool serialDebugEnable;  // Declares serialDebugEnable for use by the controller.
  uint32_t serialStatusPeriodMs;  // Declares serialStatusPeriodMs for use by the controller.
  uint32_t deliveryFaultDelayMs;  // Declares deliveryFaultDelayMs for use by the controller.
  float nozzleMonitorArmTargetPct;  // Declares nozzleMonitorArmTargetPct for use by the controller.
  uint32_t nozzleMonitorSettleMs;  // Declares nozzleMonitorSettleMs for use by the controller.
};  // Closes the current code block or declaration.

#if PUMP_VARIABLE_CONTROL_ENABLED  // Retain PWM learning types only for a future explicit motor-driver restoration.
static constexpr uint8_t PUMP_TRIM_CELLS = 11;  // Provide hidden operating-point bins at zero through one hundred percent in ten-percent steps.
struct PumpTrimCell {  // Keep the actual observed operating point beside its learned duty correction.
  float flowGph;  // Requested pressure-modelled flow in US gallons per hour during learning.
  float mapKpa;  // Physical manifold absolute pressure in kPa during learning.
  float offsetPct;  // Additional pump duty above the existing floor, limited to twenty percentage points.
  uint32_t samples;  // Number of accepted two-second stable observations; zero means unlearned.
};  // End one hidden trim cell.
struct PumpTrimSavedState {  // Store one complete versioned table instead of separately saved dependent keys.
  uint32_t version;  // Identify the saved layout so incompatible records are rejected.
  uint32_t configSignature;  // Associate learning with the nozzle, mixture, PWM and sensor calibration.
  float correctionScale;  // Retain the bounded fine-correction damping multiplier across reboot.
  PumpTrimCell cells[PUMP_TRIM_CELLS];  // Keep default zero corrections until each operating point has valid observations.
};  // End the persisted pump-trim table.
PumpTrimSavedState pumpTrimState = {};  // Control task owns the current event's working table.
PumpTrimSavedState pumpTrimGoodState = {};  // Keep the most recent accepted event for rollback after an invalid event.
PumpTrimSavedState pumpTrimPendingSave = {};  // Publish an immutable copy to the web task for deferred flash writing.
portMUX_TYPE pumpTrimMux = portMUX_INITIALIZER_UNLOCKED;  // Protect only brief reset and save handoffs between cores.
bool pumpTrimPrefsDirty = false;  // Indicate that a complete table is waiting for the web task to save.
bool pumpTrimResetRequested = false;  // Queue the UI reset without letting the web task edit control-owned learning.
void requestPumpTrimReset();  // Declare the one-shot reset entry point used by the API.
#endif  // Relay mode allocates no pump-learning table or learning handoff state.
void persistPumpTrimsIfDirty(bool beforeReboot = false);  // Declare deferred table persistence outside the control loop.

// One complete, read-only report of a finished 10 ms control pass.
// The web core copies this record before building JSON so a status packet cannot
// mix pump, solenoid, LED, sensor, and safety values from different passes.
struct RuntimeTelemetrySnapshot {  // Starts the control block that follows this statement.
  RuntimeConfigSnapshot config;  // Declares config for use by the controller.
  uint32_t controlPassMs;  // Declares controlPassMs for use by the controller.
  float mapKpa;  // Declares mapKpa for use by the controller.
  float mapKpaRaw;  // Declares mapKpaRaw for use by the controller.
  float mapKpaControl;  // Declares mapKpaControl for use by the controller.
  float mapKpaMeasured;  // Declares mapKpaMeasured for use by the controller.
  float mapKpaMeasuredRaw;  // Declares mapKpaMeasuredRaw for use by the controller.
  float mapKpaMeasuredControl;  // Declares mapKpaMeasuredControl for use by the controller.
  float linePsi;  // Declares linePsi for use by the controller.
  float linePsiRaw;  // Declares linePsiRaw for use by the controller.
  float linePsiControl;  // Declares linePsiControl for use by the controller.
  float baroKpa;  // Declares baroKpa for use by the controller.
  float nozzleDpPsi;  // Declares nozzleDpPsi for use by the controller.
  float cmdDuty;  // Declares cmdDuty for use by the controller.
  float feedbackPumpDutyPct;  // Declares feedbackPumpDutyPct for use by the controller.
  float mapAdcPinVoltsRawNow;  // Retain the MAP core-calibrated pin voltage before optional board correction.
  float lineAdcPinVoltsRawNow;  // Retain the line core-calibrated pin voltage before optional board correction.
  float mapAdcPinVoltsCorrectedNow;  // Retain MAP pin voltage after optional board correction and before the divider conversion.
  float lineAdcPinVoltsCorrectedNow;  // Retain line pin voltage after optional board correction and before the divider conversion.
  uint8_t pumpTrimLearnedCells;  // Count operating-point bins with valid observations for hidden engineering telemetry.
  float flowControlTrimScale;  // Report the bounded automatic fine-correction multiplier for engineering logs, without exposing a tuning control.
  float pumpDemandDutyFloorPct;  // Declares pumpDemandDutyFloorPct for use by the controller.
  float curvePctLive;  // Declares curvePctLive for use by the controller.
  float targetFlowGph;  // Declares targetFlowGph for use by the controller.
  float modeledFlowGph;  // Declares modeledFlowGph for use by the controller.
  float mixtureDensityGPerCc;  // Declares mixtureDensityGPerCc for use by the controller.
  float correctedNozzleFlowGph;  // Declares correctedNozzleFlowGph for use by the controller.
  float mapSensorVoltsNow;  // Declares mapSensorVoltsNow for use by the controller.
  float lineSensorVoltsNow;  // Declares lineSensorVoltsNow for use by the controller.
  float nozzleDpMinSeenPsiNow;  // Declares nozzleDpMinSeenPsiNow for use by the controller.
  float nozzleDpMaxSeenPsiNow;  // Declares nozzleDpMaxSeenPsiNow for use by the controller.
  float nozzleRestrictionAvailableRatio;  // Declares nozzleRestrictionAvailableRatio for use by the controller.
  float nozzleRestrictionStartDpPsi;  // Declares nozzleRestrictionStartDpPsi for use by the controller.
  float nozzleRestrictionDpDecayPsi;  // Declares nozzleRestrictionDpDecayPsi for use by the controller.
  float pumpPwmAppliedDutyPct;  // Declares pumpPwmAppliedDutyPct for use by the controller.
  uint32_t pumpPwmScheduledHz;  // Declares pumpPwmScheduledHz for use by the controller.
  uint32_t pumpPwmAppliedOnUs;  // Declares pumpPwmAppliedOnUs for use by the controller.
  uint32_t pumpPwmAppliedOffUs;  // Declares pumpPwmAppliedOffUs for use by the controller.
  uint32_t pumpPwmEdgeCount;  // Declares pumpPwmEdgeCount for use by the controller.
  uint32_t pumpPwmLastEdgeAgeUs;  // Declares pumpPwmLastEdgeAgeUs for use by the controller.
  uint32_t deliveryShortfallSince;  // Declares deliveryShortfallSince for use by the controller.
  uint32_t deliveryShortfallForMsNow;  // Declares deliveryShortfallForMsNow for use by the controller.
  uint32_t nozzleMonitorSettleRemainingMsNow;  // Declares nozzleMonitorSettleRemainingMsNow for use by the controller.
  uint32_t nozzleRestrictionPendingMs;  // Declares nozzleRestrictionPendingMs for use by the controller.
  uint8_t baroCaptureValidSamples;  // Declares baroCaptureValidSamples for use by the controller.
  uint8_t modeNow;  // Declares modeNow for use by the controller.
  uint8_t sprayControlStateNow;  // Declares sprayControlStateNow for use by the controller.
  uint8_t nozzlePressureStateNow;  // Declares nozzlePressureStateNow for use by the controller.
  uint8_t nozzlePressureLastRealFaultPath;  // Declares nozzlePressureLastRealFaultPath for use by the controller.
  uint8_t tbOutputModeNow;  // Declares tbOutputModeNow for use by the controller.
  bool baroCaptureUsedFallback;  // Declares baroCaptureUsedFallback for use by the controller.
  bool flowModelValid;  // Declares flowModelValid for use by the controller.
  bool pumpOn;  // Declares pumpOn for use by the controller.
  bool pumpPwmWriteOk;  // Declares pumpPwmWriteOk for use by the controller.
  bool pumpPwmApplicationFaultLatched;  // Declares pumpPwmApplicationFaultLatched for use by the controller.
  bool pumpPwmBoostCutRetention;  // Declares pumpPwmBoostCutRetention for use by the controller.
  bool pumpPwmTimerReady;  // Declares pumpPwmTimerReady for use by the controller.
  bool pumpPwmOutputAuthorized;  // Declares pumpPwmOutputAuthorized for use by the controller.
  bool pumpPinLevel;  // Declares pumpPinLevel for use by the controller.
  bool solenoidOpen;  // Declares solenoidOpen for use by the controller.
  bool solenoidPinLevel;  // Declares solenoidPinLevel for use by the controller.
  bool sprayRequestedNow;  // Declares sprayRequestedNow for use by the controller.
  bool sprayRequestOnPending;  // Declares sprayRequestOnPending for use by the controller.
  bool sprayReentryHoldActive;  // Declares sprayReentryHoldActive for use by the controller.
  bool redLedOn;  // Declares redLedOn for use by the controller.
  bool blueLedOn;  // Declares blueLedOn for use by the controller.
  bool yellowLedOn;  // Declares yellowLedOn for use by the controller.
  bool greenLedOn;  // Declares greenLedOn for use by the controller.
  bool redLedPinLevel;  // Declares redLedPinLevel for use by the controller.
  bool blueLedPinLevel;  // Declares blueLedPinLevel for use by the controller.
  bool yellowLedPinLevel;  // Declares yellowLedPinLevel for use by the controller.
  bool greenLedPinLevel;  // Declares greenLedPinLevel for use by the controller.
  bool boostCutOn;  // Declares boostCutOn for use by the controller.
  bool timingCutOn;  // Declares timingCutOn for use by the controller.
  bool levelLowState;  // Declares levelLowState for use by the controller.
  bool levelRawLast;  // Declares levelRawLast for use by the controller.
  bool levelLowTimingCutLatched;  // Declares levelLowTimingCutLatched for use by the controller.
  bool levelLowBoostCutRetention;  // Declares levelLowBoostCutRetention for use by the controller.
  bool faultLatched;  // Declares faultLatched for use by the controller.
  bool pressureReadyFaultLatched;  // Declares pressureReadyFaultLatched for use by the controller.
  bool nozzlePressureBoostCutRetention;  // Declares nozzlePressureBoostCutRetention for use by the controller.
  bool pressureReadyBoostCutRetention;  // Declares pressureReadyBoostCutRetention for use by the controller.
  bool mapSensorElectricalFault;  // Declares mapSensorElectricalFault for use by the controller.
  bool lineSensorElectricalFault;  // Declares lineSensorElectricalFault for use by the controller.
  bool mapSensorBoostCutRetention;  // Declares mapSensorBoostCutRetention for use by the controller.
  bool lineSensorBoostCutRetention;  // Declares lineSensorBoostCutRetention for use by the controller.
  bool nozzleRestrictionSuspected;  // Declares nozzleRestrictionSuspected for use by the controller.
  bool nozzleRestrictionPending;  // Declares nozzleRestrictionPending for use by the controller.
  bool nozzleMonitorArmedNow;  // Declares nozzleMonitorArmedNow for use by the controller.
  bool pressureReady;  // Declares pressureReady for use by the controller.
  bool pressureBuildActive;  // Declares pressureBuildActive for use by the controller.
  bool degradedLineSensorSprayActive;  // Declares degradedLineSensorSprayActive for use by the controller.
  bool tbBrakeInputOn;  // Declares tbBrakeInputOn for use by the controller.
  bool tbBrakeAuxOn;  // Declares tbBrakeAuxOn for use by the controller.
  bool tbBumpInputOn;  // Declares tbBumpInputOn for use by the controller.
  bool tbArmInputOn;  // Declares tbArmInputOn for use by the controller.
  bool tbModeInputPressed;  // Declares tbModeInputPressed for use by the controller.
  bool tbArmedEffective;  // Declares tbArmedEffective for use by the controller.
  bool tbBumpActive;  // Declares tbBumpActive for use by the controller.
  bool tbOutputInterlock;  // Declares tbOutputInterlock for use by the controller.
  bool tbOutputOn;  // Declares tbOutputOn for use by the controller.
};  // Closes the current code block or declaration.

portMUX_TYPE runtimeTelemetryMux = portMUX_INITIALIZER_UNLOCKED;  // Declares runtimeTelemetryMux for use by the controller.
RuntimeTelemetrySnapshot runtimeTelemetry = {};  // Declares runtimeTelemetry for use by the controller.

// Internal State.
// Everything below is runtime state.
// These values change as the controller runs and are used by the user interface.

// Web server and preference storage.
WebServer server(80);  // Declares server for use by the controller.
Preferences prefs;  // Handles the related saved-setting, network, or web-interface operation.
// Operating mode: normal operation or timing cut active.
enum Mode : uint8_t { MODE_NORMAL = 0, MODE_IAT_CUT = 1 };  // Updates MODE_NORMAL for the next controller pass.
// Spray-control phases are public diagnostics only. The underlying booleans and
// safety latches remain the authority for output decisions.
enum SprayControlState : uint8_t {  // Starts the control block that follows this statement.
  SPRAY_CONTROL_IDLE = 0,  // Updates SPRAY_CONTROL_IDLE for the next controller pass.
  SPRAY_CONTROL_ON_CONFIRM = 1,  // Updates SPRAY_CONTROL_ON_CONFIRM for the next controller pass.
  SPRAY_CONTROL_PRIME = 2,  // Updates SPRAY_CONTROL_PRIME for the next controller pass.
  SPRAY_CONTROL_REGULATING = 3,  // Updates SPRAY_CONTROL_REGULATING for the next controller pass.
  SPRAY_CONTROL_REENTRY_HOLD = 4,  // Updates SPRAY_CONTROL_REENTRY_HOLD for the next controller pass.
  SPRAY_CONTROL_DEGRADED = 5,  // Updates SPRAY_CONTROL_DEGRADED for the next controller pass.
  SPRAY_CONTROL_FAULT = 6  // Updates SPRAY_CONTROL_FAULT for the next controller pass.
};  // Closes the current code block or declaration.
volatile Mode modeNow = MODE_NORMAL;  // Declares modeNow for use by the controller.
// Nozzle-pressure monitor state for live status and diagnostics.
enum NozzlePressureMonitorState : uint8_t {  // Starts the control block that follows this statement.
  NOZZLE_PRESSURE_STATE_IDLE = 0,  // Updates NOZZLE_PRESSURE_STATE_IDLE for the next controller pass.
  NOZZLE_PRESSURE_STATE_ARMED = 1,  // Updates NOZZLE_PRESSURE_STATE_ARMED for the next controller pass.
  NOZZLE_PRESSURE_STATE_PENDING = 2,  // Updates NOZZLE_PRESSURE_STATE_PENDING for the next controller pass.
  NOZZLE_PRESSURE_STATE_TIMING_CUT = 3,  // Updates NOZZLE_PRESSURE_STATE_TIMING_CUT for the next controller pass.
  NOZZLE_PRESSURE_STATE_BOOST_CUT_RETENTION = 4,  // Updates NOZZLE_PRESSURE_STATE_BOOST_CUT_RETENTION for the next controller pass.
  NOZZLE_PRESSURE_STATE_OVERRIDE = 5  // Updates NOZZLE_PRESSURE_STATE_OVERRIDE for the next controller pass.
};  // Closes the current code block or declaration.
// Real-fault path classification keeps delivery shortfall and critical pressure distinct.
enum NozzlePressureFaultPath : uint8_t {  // Starts the control block that follows this statement.
  NOZZLE_PRESSURE_PATH_NONE = 0,  // Updates NOZZLE_PRESSURE_PATH_NONE for the next controller pass.
  NOZZLE_PRESSURE_PATH_DELIVERY_SHORTFALL = 1,  // Updates NOZZLE_PRESSURE_PATH_DELIVERY_SHORTFALL for the next controller pass.
  NOZZLE_PRESSURE_PATH_CRITICAL_LOW = 2  // Updates NOZZLE_PRESSURE_PATH_CRITICAL_LOW for the next controller pass.
};  // Closes the current code block or declaration.

// Pump-application failures are kept separate so the serial log can identify
// the exact low-level operation which caused the reboot-latched safety stop.
enum PumpPwmFailureReason : uint8_t {  // Starts the control block that follows this statement.
  PUMP_PWM_FAILURE_NONE = 0,  // Updates PUMP_PWM_FAILURE_NONE for the next controller pass.
  PUMP_PWM_FAILURE_BOOT_GPIO = 1,  // Updates PUMP_PWM_FAILURE_BOOT_GPIO for the next controller pass.
  PUMP_PWM_FAILURE_NONFINITE_COMMAND = 2,  // Updates PUMP_PWM_FAILURE_NONFINITE_COMMAND for the next controller pass.
  PUMP_PWM_FAILURE_POSITIVE_WITHOUT_AUTHORIZATION = 3,  // Updates PUMP_PWM_FAILURE_POSITIVE_WITHOUT_AUTHORIZATION for the next controller pass.
  PUMP_PWM_FAILURE_GPIO_LOW_APPLY = 4,  // Updates PUMP_PWM_FAILURE_GPIO_LOW_APPLY for the next controller pass.
  PUMP_PWM_FAILURE_TIMER_STOP_LOW = 5,  // Updates PUMP_PWM_FAILURE_TIMER_STOP_LOW for the next controller pass.
  PUMP_PWM_FAILURE_GPIO_HIGH_APPLY = 6,  // Updates PUMP_PWM_FAILURE_GPIO_HIGH_APPLY for the next controller pass.
  PUMP_PWM_FAILURE_TIMER_STOP_HIGH = 7,  // Updates PUMP_PWM_FAILURE_TIMER_STOP_HIGH for the next controller pass.
  PUMP_PWM_FAILURE_TIMER_UNAVAILABLE = 8,  // Updates PUMP_PWM_FAILURE_TIMER_UNAVAILABLE for the next controller pass.
  PUMP_PWM_FAILURE_PARTIAL_DUTY_BOUNDARY = 9,  // Updates PUMP_PWM_FAILURE_PARTIAL_DUTY_BOUNDARY for the next controller pass.
  PUMP_PWM_FAILURE_PARTIAL_PERIOD_LIMIT = 10,  // Updates PUMP_PWM_FAILURE_PARTIAL_PERIOD_LIMIT for the next controller pass.
  PUMP_PWM_FAILURE_EDGE_PIN_READBACK = 11,  // Updates PUMP_PWM_FAILURE_EDGE_PIN_READBACK for the next controller pass.
  PUMP_PWM_FAILURE_EDGE_LIVENESS = 12,  // Updates PUMP_PWM_FAILURE_EDGE_LIVENESS for the next controller pass.
  PUMP_PWM_FAILURE_GPIO_TRANSITION_LOW = 13,  // Updates PUMP_PWM_FAILURE_GPIO_TRANSITION_LOW for the next controller pass.
  PUMP_PWM_FAILURE_TIMER_STOP_TRANSITION = 14,  // Updates PUMP_PWM_FAILURE_TIMER_STOP_TRANSITION for the next controller pass.
  PUMP_PWM_FAILURE_GPIO_PARTIAL_START = 15,  // Updates PUMP_PWM_FAILURE_GPIO_PARTIAL_START for the next controller pass.
  PUMP_PWM_FAILURE_TIMER_START = 16,  // Updates PUMP_PWM_FAILURE_TIMER_START for the next controller pass.
  PUMP_PWM_FAILURE_GPIO_EDGE_APPLY = 17,  // Updates PUMP_PWM_FAILURE_GPIO_EDGE_APPLY for the next controller pass.
  PUMP_PWM_FAILURE_TIMER_EDGE_SCHEDULE = 18,  // Updates PUMP_PWM_FAILURE_TIMER_EDGE_SCHEDULE for the next controller pass.
  PUMP_PWM_FAILURE_TIMER_CREATE = 19  // Updates PUMP_PWM_FAILURE_TIMER_CREATE for the next controller pass.
};  // Closes the current code block or declaration.

static const char* pumpPwmFailureReasonName(uint8_t reason){  // Defines pumpPwmFailureReasonName and starts its implementation block.
  switch(reason){  // Chooses one handling path from the value being examined.
    case PUMP_PWM_FAILURE_BOOT_GPIO: return "BOOT_GPIO";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_NONFINITE_COMMAND: return "NONFINITE_COMMAND";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_POSITIVE_WITHOUT_AUTHORIZATION: return "POSITIVE_WITHOUT_AUTHORIZATION";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_GPIO_LOW_APPLY: return "GPIO_LOW_APPLY";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_TIMER_STOP_LOW: return "TIMER_STOP_LOW";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_GPIO_HIGH_APPLY: return "GPIO_HIGH_APPLY";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_TIMER_STOP_HIGH: return "TIMER_STOP_HIGH";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_TIMER_UNAVAILABLE: return "TIMER_UNAVAILABLE";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_PARTIAL_DUTY_BOUNDARY: return "PARTIAL_DUTY_BOUNDARY";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_PARTIAL_PERIOD_LIMIT: return "PARTIAL_PERIOD_LIMIT";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_EDGE_PIN_READBACK: return "EDGE_PIN_READBACK";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_EDGE_LIVENESS: return "EDGE_LIVENESS";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_GPIO_TRANSITION_LOW: return "GPIO_TRANSITION_LOW";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_TIMER_STOP_TRANSITION: return "TIMER_STOP_TRANSITION";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_GPIO_PARTIAL_START: return "GPIO_PARTIAL_START";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_TIMER_START: return "TIMER_START";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_GPIO_EDGE_APPLY: return "GPIO_EDGE_APPLY";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_TIMER_EDGE_SCHEDULE: return "TIMER_EDGE_SCHEDULE";  // Selects this branch of the surrounding switch statement.
    case PUMP_PWM_FAILURE_TIMER_CREATE: return "TIMER_CREATE";  // Selects this branch of the surrounding switch statement.
    default: return "NONE";  // Selects this branch of the surrounding switch statement.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// These legacy diagnostic names remain shared with the safety and telemetry
// tabs. The relay implementation uses no pump PWM timer or edge scheduler.
volatile bool pumpPwmTimerReady = false;  // Declares pumpPwmTimerReady for use by the controller.
volatile bool pumpPwmWriteOk = false;  // Declares pumpPwmWriteOk for use by the controller.
volatile bool pumpPwmApplicationFaultLatched = false;  // Controller-side relay GPIO application failure; clears only on reboot.
volatile bool pumpPwmBootPinFaultLatched = false;  // Retain a failed safe-LOW GPIO26 startup check through pumpRelayInit().
volatile bool pumpPwmTimingCutLatched = false;  // Automatic-spray timing-cut pulse caused by a known pump command failure.
volatile bool pumpPwmBoostCutRetention = false;  // Automatic-spray boost cut retained after a known pump command failure.
volatile bool pumpPwmOutputAuthorized = false;  // True only for a current automatic spray request or explicit Pump Output Force ON.
volatile uint32_t pumpPwmTimingCutAtMs = 0;  // Declares pumpPwmTimingCutAtMs for use by the controller.
volatile uint32_t pumpPwmScheduledHz = 0;  // Declares pumpPwmScheduledHz for use by the controller.
volatile uint32_t pumpPwmAppliedOnUs = 0;  // Declares pumpPwmAppliedOnUs for use by the controller.
volatile uint32_t pumpPwmAppliedOffUs = 0;  // Declares pumpPwmAppliedOffUs for use by the controller.
volatile uint32_t pumpPwmEdgeCount = 0;  // Declares pumpPwmEdgeCount for use by the controller.
volatile uint32_t pumpPwmLastEdgeAgeUs = 0;  // Declares pumpPwmLastEdgeAgeUs for use by the controller.
volatile float pumpPwmAppliedDutyPct = 0.0f;  // Declares pumpPwmAppliedDutyPct for use by the controller.
// The last low-level pump command and its first-failure snapshot are serial
// diagnostics only. The first failure is preserved because fail-safe LOW may
// legitimately overwrite the live GPIO/timer result on the next line.
volatile float pumpPwmLastRequestedDutyPct = 0.0f;  // Declares pumpPwmLastRequestedDutyPct for use by the controller.
volatile float pumpPwmLastRequestedHz = 0.0f;  // Declares pumpPwmLastRequestedHz for use by the controller.
volatile bool pumpPwmLastRequestedAuthorized = false;  // Declares pumpPwmLastRequestedAuthorized for use by the controller.
volatile uint8_t pumpPwmLastGpioApplyMask = 0U;  // Declares pumpPwmLastGpioApplyMask for use by the controller.
volatile bool pumpPwmLastGpioRequestedHigh = false;  // Declares pumpPwmLastGpioRequestedHigh for use by the controller.
volatile int32_t pumpPwmLastGpioReadbackLevel = 0;  // Declares pumpPwmLastGpioReadbackLevel for use by the controller.
volatile int32_t pumpPwmLastGpioPreloadResult = 0;  // Declares pumpPwmLastGpioPreloadResult for use by the controller.
volatile int32_t pumpPwmLastGpioDirectionResult = 0;  // Declares pumpPwmLastGpioDirectionResult for use by the controller.
volatile int32_t pumpPwmLastGpioFinalLevelResult = 0;  // Declares pumpPwmLastGpioFinalLevelResult for use by the controller.
volatile int32_t pumpPwmLastGpioReadbackResult = 0;  // Declares pumpPwmLastGpioReadbackResult for use by the controller.
volatile bool pumpPwmLastTimerWasActive = false;  // Declares pumpPwmLastTimerWasActive for use by the controller.
volatile int32_t pumpPwmLastTimerStopResult = 0;  // Declares pumpPwmLastTimerStopResult for use by the controller.
volatile int32_t pumpPwmLastTimerStartResult = 0;  // Declares pumpPwmLastTimerStartResult for use by the controller.
volatile uint32_t pumpPwmLastLivenessLimitUs = 0U;  // Declares pumpPwmLastLivenessLimitUs for use by the controller.
volatile uint32_t pumpPwmFailureCount = 0U;  // Declares pumpPwmFailureCount for use by the controller.
volatile uint8_t pumpPwmFailureReasonCode = PUMP_PWM_FAILURE_NONE;  // Declares pumpPwmFailureReasonCode for use by the controller.
volatile int32_t pumpPwmFailureDetail = 0;  // Declares pumpPwmFailureDetail for use by the controller.
volatile uint32_t pumpPwmFailureAtMs = 0U;  // Declares pumpPwmFailureAtMs for use by the controller.
volatile float pumpPwmFailureRequestedDutyPct = 0.0f;  // Declares pumpPwmFailureRequestedDutyPct for use by the controller.
volatile float pumpPwmFailureRequestedHz = 0.0f;  // Declares pumpPwmFailureRequestedHz for use by the controller.
volatile bool pumpPwmFailureRequestedAuthorized = false;  // Declares pumpPwmFailureRequestedAuthorized for use by the controller.
volatile float pumpPwmFailureAppliedDutyPct = 0.0f;  // Declares pumpPwmFailureAppliedDutyPct for use by the controller.
volatile uint32_t pumpPwmFailureScheduledHz = 0U;  // Declares pumpPwmFailureScheduledHz for use by the controller.
volatile uint32_t pumpPwmFailureAppliedOnUs = 0U;  // Declares pumpPwmFailureAppliedOnUs for use by the controller.
volatile uint32_t pumpPwmFailureAppliedOffUs = 0U;  // Declares pumpPwmFailureAppliedOffUs for use by the controller.
volatile uint8_t pumpPwmFailureGpioApplyMask = 0U;  // Declares pumpPwmFailureGpioApplyMask for use by the controller.
volatile bool pumpPwmFailureGpioRequestedHigh = false;  // Declares pumpPwmFailureGpioRequestedHigh for use by the controller.
volatile int32_t pumpPwmFailureGpioReadbackLevel = 0;  // Declares pumpPwmFailureGpioReadbackLevel for use by the controller.
volatile int32_t pumpPwmFailureGpioPreloadResult = 0;  // Declares pumpPwmFailureGpioPreloadResult for use by the controller.
volatile int32_t pumpPwmFailureGpioDirectionResult = 0;  // Declares pumpPwmFailureGpioDirectionResult for use by the controller.
volatile int32_t pumpPwmFailureGpioFinalLevelResult = 0;  // Declares pumpPwmFailureGpioFinalLevelResult for use by the controller.
volatile int32_t pumpPwmFailureGpioReadbackResult = 0;  // Declares pumpPwmFailureGpioReadbackResult for use by the controller.
volatile bool pumpPwmFailureTimerWasActive = false;  // Declares pumpPwmFailureTimerWasActive for use by the controller.
volatile int32_t pumpPwmFailureTimerStopResult = 0;  // Declares pumpPwmFailureTimerStopResult for use by the controller.
volatile int32_t pumpPwmFailureTimerStartResult = 0;  // Declares pumpPwmFailureTimerStartResult for use by the controller.
volatile uint32_t pumpPwmFailureEdgeAgeUs = 0U;  // Declares pumpPwmFailureEdgeAgeUs for use by the controller.
volatile uint32_t pumpPwmFailureLivenessLimitUs = 0U;  // Declares pumpPwmFailureLivenessLimitUs for use by the controller.
// Control-loop timing health is diagnostic only. It shows whether the nominal
// 10 ms service pass or the serial diagnostic stream is taking too long.
volatile uint32_t controlLoopGapMs = 0U;  // Declares controlLoopGapMs for use by the controller.
volatile uint32_t controlPassDurationUs = 0U;  // Declares controlPassDurationUs for use by the controller.
volatile uint32_t controlPassMaxDurationUs = 0U;  // Declares controlPassMaxDurationUs for use by the controller.
volatile uint32_t controlLoopLateCount = 0U;  // Declares controlLoopLateCount for use by the controller.
// Live values shared between control loop and status or user interface.
volatile float mapKpa    = 0.0f;  // Declares mapKpa for use by the controller.
volatile float linePsi   = 0.0f;  // Declares linePsi for use by the controller.
volatile float baroKpa   = 101.325f;  // Boot-captured barometric reference in kilopascal absolute.
volatile float baroPsi   = 14.6959f;  // Boot-captured barometric reference in pounds per square inch absolute.
volatile bool baroCaptureUsedFallback = false;  // True when boot capture fell back to standard atmosphere because too few valid samples were present.
volatile uint8_t baroCaptureValidSamples = 0;  // Number of valid boot-capture MAP samples used to determine the barometric reference.
volatile float cmdDuty   = 0.0f;  // Declares cmdDuty for use by the controller.
volatile uint8_t pumpDutyDacLevel = 0U;  // Last GPIO25 DAC command; there is no ADC loopback on this output.
volatile float feedbackPumpDutyPctNow = 0.0f;  // Internal pressure-feedback command before final safety/Test forcing.
volatile float flowControlTrimScaleNow = 1.0f;  // Publish the multiplier actually used this pass; moving targets retain full response speed.
volatile float pumpDemandDutyFloorPctNow = 0.0f;  // Conservative active-demand floor, not a claimed pump flow calibration.
volatile float curvePctLive = 0.0f;  // Raw curve duty (zero to one hundred) before clamp and test overrides.
volatile float mapKpaRaw = 0.0f;  // Converted manifold absolute pressure after an explicit Test force when present, before smoothing.
volatile float mapKpaFilt = 0.0f;  // Filtered manifold absolute pressure for duty smoothing.
volatile float linePsiFilt = 0.0f;  // Filtered line pressure for smoother control.
volatile float mapKpaControl = 0.0f;  // Faster filtered MAP used by request and spray-curve control.
volatile float mapKpaMeasured = 0.0f;  // Filtered physical MAP before any Test force; used for boost display.
volatile float mapKpaMeasuredRaw = 0.0f;  // Calibrated physical MAP before any Test force.
volatile float mapKpaMeasuredControl = 0.0f;  // Faster filtered physical MAP used by nozzle-flow differential pressure.
volatile float linePsiRaw = 0.0f;  // Converted line pressure before smoothing, after an explicit Test force when present.
volatile float linePsiControl = 0.0f;  // Faster filtered line pressure used by ready and delivery control.
volatile float targetFlowGph = 0.0f;  // Declares targetFlowGph for use by the controller.
volatile float modeledFlowGph = 0.0f;  // Declares modeledFlowGph for use by the controller.
volatile bool flowModelValid = false;  // Declares flowModelValid for use by the controller.
volatile float mixtureDensityGPerCc = MODEL_METHANOL_DENSITY_G_PER_ML;  // Declares mixtureDensityGPerCc for use by the controller.
volatile float correctedNozzleFlowGph = 0.0f;  // Declares correctedNozzleFlowGph for use by the controller.
volatile bool pumpOn      = false;  // Declares pumpOn for use by the controller.
volatile bool redLedOn    = false;  // Red is solid for timing cut and slow-flashing for a critical raw MAP fault.
// Live flags updated in the control loop.
volatile bool blueLedOn   = false;  // Blue LED indicates low level only.
volatile bool yellowLedOn = false;  // Yellow LED indicates boost cut only.
volatile bool greenLedOn  = false;  // Green is solid for spray; an idle double pulse identifies failed-line degraded mode.
volatile bool solenoidOpen = false;  // Declares solenoidOpen for use by the controller.
volatile bool sprayRequestedNow = false;  // Declares sprayRequestedNow for use by the controller.
volatile bool sprayRequestOnPending = false;  // True only while a fresh demand is completing ON confirmation.
volatile bool sprayReentryHoldActive = false;  // Outputs are off while useful ready/duty state is retained briefly.
volatile uint8_t sprayControlStateNow = SPRAY_CONTROL_IDLE;  // Declares sprayControlStateNow for use by the controller.
volatile float mapAdcPinVoltsRawNow = 0.0f;  // Declares mapAdcPinVoltsRawNow for use by the controller.
volatile float lineAdcPinVoltsRawNow = 0.0f;  // Declares lineAdcPinVoltsRawNow for use by the controller.
volatile float mapAdcPinVoltsCorrectedNow = 0.0f;  // Declares mapAdcPinVoltsCorrectedNow for use by the controller.
volatile float lineAdcPinVoltsCorrectedNow = 0.0f;  // Declares lineAdcPinVoltsCorrectedNow for use by the controller.
volatile float mapSensorVoltsNow = 0.0f;  // Declares mapSensorVoltsNow for use by the controller.
volatile float lineSensorVoltsNow = 0.0f;  // Declares lineSensorVoltsNow for use by the controller.
volatile bool mapSensorElectricalFault = false;  // Declares mapSensorElectricalFault for use by the controller.
volatile bool lineSensorElectricalFault = false;  // Declares lineSensorElectricalFault for use by the controller.
volatile bool nozzleRestrictionSuspected = false;  // Declares nozzleRestrictionSuspected for use by the controller.
volatile bool nozzleRestrictionPending = false;  // Declares nozzleRestrictionPending for use by the controller.
volatile uint32_t nozzleRestrictionPendingMs = 0;  // Declares nozzleRestrictionPendingMs for use by the controller.
volatile float nozzleRestrictionAvailableRatio = 0.0f;  // Declares nozzleRestrictionAvailableRatio for use by the controller.
volatile float nozzleRestrictionStartDpPsi = -1.0f;  // Declares nozzleRestrictionStartDpPsi for use by the controller.
volatile float nozzleRestrictionDpDecayPsi = 0.0f;  // Declares nozzleRestrictionDpDecayPsi for use by the controller.
volatile bool levelLowState = false;  // Debounced level switch state.
volatile bool boostCutOn  = false;  // Boost cut active.
volatile bool timingCutOn = false;  // Timing cut active (differential pressure fault or low level while spraying).
volatile bool tbBrakeInputOn = false;  // Debounced transbrake brake input after test overrides.
volatile bool tbBumpInputOn = false;  // Effective transbrake bump request after test overrides.
volatile bool tbArmInputOn = false;  // Effective transbrake arm input after test overrides.
volatile bool tbModeInputPressed = false;  // Effective transbrake mode-button press after test overrides.
volatile bool tbArmedEffective = false;  // Effective transbrake armed state after hardware, session, and test overrides.
volatile bool tbBrakeAuxOn = false;  // True while the armed brake auxiliary output pin is high.
  volatile bool tbBumpActive = false;  // True while the transbrake output is actively bumping under PWM.
  volatile bool tbOutputInterlock = false;  // True after the maximum-on-time interlock stops a long bump until bump input is released.
  volatile bool tbOutputOn = false;  // True while the physical transbrake output pin is high.
  volatile uint8_t tbOutputModeNow = 0;  // 0 = OFF, 1 = BRAKE HOLD, 2 = BUMP PWM, 3 = FORCED ON.
// Trans-brake pulse-engine internals are mirrored for the full-function serial
// record. They are diagnostics only; the private state machine remains the
// authority for timing and output decisions.
volatile uint8_t tbPwmModeNow = 0U;  // Declares tbPwmModeNow for use by the controller.
volatile bool tbPwmLevelHighNow = false;  // Declares tbPwmLevelHighNow for use by the controller.
volatile uint32_t tbCyclesRemainingNow = 0U;  // Declares tbCyclesRemainingNow for use by the controller.
volatile bool tbBumpLatchPending = false;  // Declares tbBumpLatchPending for use by the controller.
volatile bool tbBumpRearmReadyNow = true;  // Declares tbBumpRearmReadyNow for use by the controller.
volatile uint32_t tbBumpSafetyEndUs = 0U;  // Declares tbBumpSafetyEndUs for use by the controller.
  volatile uint32_t tbPwmTimerCallbackCount = 0U;  // Declares tbPwmTimerCallbackCount for use by the controller.
  volatile uint32_t tbPwmLastDelayUs = 0U;  // Declares tbPwmLastDelayUs for use by the controller.
  volatile int32_t tbPwmTimerCreateResult = 0;  // Declares tbPwmTimerCreateResult for use by the controller.
volatile int32_t tbPwmTimerStopResult = 0;  // Declares tbPwmTimerStopResult for use by the controller.
volatile int32_t tbPwmTimerStartResult = 0;  // Declares tbPwmTimerStartResult for use by the controller.
volatile bool tbPwmTimerCreated = false;  // Declares tbPwmTimerCreated for use by the controller.
static uint32_t levelLastChangeMs = 0;  // Declares levelLastChangeMs for use by the controller.
volatile bool levelRawLast = false;  // Raw level input is also reported by the status API, so keep it visible across both cores.
volatile int32_t levelPinDirectionResult = 0;  // Last GPIO27 direction API result for full-function diagnostics.
volatile int32_t levelPinPullResult = 0;  // Last GPIO27 pull-mode API result for full-function diagnostics.
volatile int32_t levelPinInputEnableResult = 0;  // Last GPIO27 input-buffer API result for full-function diagnostics.
volatile uint32_t levelInputReassertCount = 0U;  // Number of explicit GPIO27 ownership reclaims.
volatile uint32_t levelInputConfigErrorCount = 0U;  // Count of non-OK GPIO27 configuration API results.
volatile bool pressureReady = false;  // Pressure-ready is consumed by the status API on the web core and updated on the control core.
volatile bool pressureBuildActive = false;  // True only while a valid spray request is waiting for line pressure to reach target.
volatile bool degradedLineSensorSprayActive = false;  // True while the failed-line-sensor linear pump ramp and open Snow solenoid are both commanded.
volatile uint32_t pressureReadySinceMs = 0;  // Pressure-ready timer is owned by the control loop but kept volatile for cross-core visibility.
volatile uint32_t sprayResponseWindowAgeMsNow = 0;  // Diagnostic-only age of the current normal pressure-build response window.
volatile bool levelLowTimingCutLatched = false;  // Real low-level timing-cut latch that sets only if low level happens during active spray.
volatile bool levelLowBoostCutRetention = false;  // Low-level boost cut retention that clears when level returns OK or on reboot.
volatile bool faultLatched = false;  // Timing-cut latch from modelled delivery or critical nozzle-pressure fault.
volatile uint32_t nozzleDeliveryFaultAtMs = 0;  // Declares nozzleDeliveryFaultAtMs for use by the controller.
volatile uint32_t sprayResponseFaultAtMs = 0;  // Declares sprayResponseFaultAtMs for use by the controller.
volatile uint32_t levelLowTimingCutAtMs = 0;  // Declares levelLowTimingCutAtMs for use by the controller.
volatile bool mapSensorTimingCutLatched = false;  // Declares mapSensorTimingCutLatched for use by the controller.
volatile bool lineSensorTimingCutLatched = false;  // Declares lineSensorTimingCutLatched for use by the controller.
volatile bool mapSensorBoostCutRetention = false;  // Declares mapSensorBoostCutRetention for use by the controller.
volatile bool lineSensorBoostCutRetention = false;  // Declares lineSensorBoostCutRetention for use by the controller.
volatile uint32_t mapSensorTimingCutAtMs = 0;  // Declares mapSensorTimingCutAtMs for use by the controller.
volatile uint32_t lineSensorTimingCutAtMs = 0;  // Declares lineSensorTimingCutAtMs for use by the controller.
volatile bool nozzlePressureBoostCutRetention = false;  // Boost cut latch set by real nozzle-pressure faults and held until power cycle.
volatile bool pressureReadyFaultLatched = false;  // Timing cut latch set by a real pressure-ready timeout fault and released by shared timing-cut auto-clear when enabled.
volatile bool pressureReadyBoostCutRetention = false;  // Boost cut latch set by real pressure-ready timeout faults and held until power cycle.
volatile uint8_t nozzlePressureStateNow = NOZZLE_PRESSURE_STATE_IDLE;  // Live nozzle-pressure monitor state.
volatile uint8_t nozzlePressureLastRealFaultPath = NOZZLE_PRESSURE_PATH_NONE;  // Declares nozzlePressureLastRealFaultPath for use by the controller.
volatile uint32_t deliveryShortfallForMsNow = 0;  // Time spent below the normal differential pressure threshold while armed.
volatile float nozzleDpMinSeenPsiNow = -1.0f;  // Lowest observed differential pressure while armed.
volatile float nozzleDpMaxSeenPsiNow = -1.0f;  // Highest observed differential pressure while armed.
volatile bool nozzleMonitorArmedNow = false;  // Differential pressure monitor arm status after settle delay.
volatile uint32_t nozzleMonitorSettleRemainingMsNow = 0;  // Remaining arm settle delay before differential pressure checks start.
volatile uint32_t deliveryShortfallSince = 0;  // Timer for low differential pressure detection, also read by the status API.
volatile uint32_t nozzleCriticalSince = 0;  // Timer for critical low differential pressure detection.
volatile uint32_t nozzleMonitorArmSinceMs = 0;  // Timer for differential pressure arm settle delay, also read indirectly by status telemetry.

// Forward declaration for mDNS host sanitization.
void sanitizeMdnsHost();  // Declares sanitizeMdnsHost for use by the controller.
void recordFaultHistory(const char* reason);  // Declares recordFaultHistory for use by the controller.
void copyRuntimeConfigSnapshot(RuntimeConfigSnapshot &cfg);  // Declares copyRuntimeConfigSnapshot for use by the controller.
void copyRuntimeTelemetrySnapshot(RuntimeTelemetrySnapshot &snapshot);  // Declares copyRuntimeTelemetrySnapshot for use by the controller.
void handleOtaPage();  // Declares the local application firmware upload page.
void handleOtaPostComplete();  // Declares the HTTP response after a firmware upload.
void handleOtaUpload();  // Declares the multipart application image receiver.
static void copyPumpPwmTelemetry(RuntimeTelemetrySnapshot &snapshot);  // Declares copyPumpPwmTelemetry for use by the controller.
static void publishRuntimeTelemetrySnapshot(const RuntimeConfigSnapshot &cfg,  // Continues the parameter list for publishRuntimeTelemetrySnapshot.
  uint32_t nowMs, float nozzleDpPsiNow, bool degradedLinearSprayModeNow);  // Continues the expression from the preceding line.
static const char* sprayControlStateName(uint8_t stateValue);  // Declares sprayControlStateName for use by the controller.
// Forward declaration for boot-time barometric reference capture.
static void captureBaroReferenceAtBoot();  // Declares captureBaroReferenceAtBoot for use by the controller.
static void configureBootIoSafeStates();  // Declares configureBootIoSafeStates for use by the controller.
static bool claimOutputPinSafeLow(int pin);  // Declares claimOutputPinSafeLow for use by the controller.
static bool isVisibleIndicatorPin(int pin);  // Declares isVisibleIndicatorPin for use by the controller.
static void claimVisibleIndicatorPinSafeLow(int pin);  // Declares claimVisibleIndicatorPinSafeLow for use by the controller.
static void driveVisibleIndicatorPin(int pin, bool on);  // Declares driveVisibleIndicatorPin for use by the controller.
static void driveVisibleIndicatorStates(bool redOn, bool blueOn, bool yellowOn, bool greenOn);  // Declares driveVisibleIndicatorStates for use by the controller.
static void writePumpDutyAnalog(float dutyPct);  // Declares writePumpDutyAnalog for use by the controller.
static void setOnlyVisibleIndicatorLed(int pin, bool on);  // Declares setOnlyVisibleIndicatorLed for use by the controller.
static void pwmIndicatorLed(int pin, uint8_t duty255, uint8_t cycles, uint16_t periodUs);  // Declares pwmIndicatorLed for use by the controller.
static void crossfadeIndicatorLeds(int fromPin, int toPin, uint8_t steps, uint8_t cyclesPerStep, uint16_t periodUs);  // Declares crossfadeIndicatorLeds for use by the controller.
static void runBootLedLampCheck();  // Declares runBootLedLampCheck for use by the controller.

// Start mDNS once Wi-Fi is up.
void startMdnsOnce(){  // Defines startMdnsOnce and starts its implementation block.
  if(mdnsRunning) return;  // Checks this condition before allowing the following operation.
  // Ensure the host name is valid before starting mDNS.
  sanitizeMdnsHost();  // Calls sanitizeMdnsHost to perform this controller operation.
  const char* host = mdnsHost.c_str();  // Declares host for use by the controller.
  if(MDNS.begin(host)){  // Checks this condition before allowing the following operation.
    MDNS.addService("http", "tcp", 80);  // Handles the related saved-setting, network, or web-interface operation.
    mdnsRunning = true;  // Updates mdnsRunning for the next controller pass.
    if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[MDNS] nowMs=%lu Started: %s.local\n", (unsigned long)millis(), host);  // Print detailed mDNS startup only when specialty diagnostics are enabled.
  }else{  // Starts the control block that follows this statement.
    if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[MDNS] nowMs=%lu Start failed.\n", (unsigned long)millis());  // Print detailed mDNS failure only when specialty diagnostics are enabled.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.
// Clean up the mDNS host name.
void sanitizeMdnsHost(){  // Defines sanitizeMdnsHost and starts its implementation block.
  mdnsHost.trim();  // Calls trim to perform this controller operation.
  if(mdnsHost.length() == 0) mdnsHost = "watermeth";  // Checks this condition before allowing the following operation.
  if(mdnsHost.endsWith(".local")) mdnsHost = mdnsHost.substring(0, mdnsHost.length() - 6);  // Checks this condition before allowing the following operation.
  mdnsHost.toLowerCase();  // Calls toLowerCase to perform this controller operation.
  String clean;  // Declares clean for use by the controller.
  for(size_t i=0;i<mdnsHost.length();i++){  // Repeats the following work while this loop condition allows it.
    char c = mdnsHost[i];  // Declares c for use by the controller.
    if((c>='a' && c<='z') || (c>='0' && c<='9') || c=='-'){  // Checks this condition before allowing the following operation.
      clean += c;  // Continues the expression from the preceding line.
    }else if(c=='_' || c==' '){  // Defines if and starts its implementation block.
      clean += '-';  // Continues the expression from the preceding line.
    }  // Closes the current code block or declaration.
  }  // Closes the current code block or declaration.
  if(clean.length() == 0) clean = "watermeth";  // Checks this condition before allowing the following operation.
  mdnsHost = clean;  // Updates mdnsHost for the next controller pass.
}  // Closes the current code block or declaration.

// Convert the most recent station disconnect code into the ESP32 core's readable name.
static const char* wifiStaDisconnectReasonName(uint8_t reason){  // Defines wifiStaDisconnectReasonName and starts its implementation block.
  if(reason == 0U) return "NONE";  // Checks this condition before allowing the following operation.
  return WiFi.STA.disconnectReasonName((wifi_err_reason_t)reason);  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Record station link events so a failed connection can be separated from a board or router problem.
static void handleWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info){  // Defines handleWifiEvent and starts its implementation block.
  const uint32_t eventMs = millis();  // Performs the timing or task operation needed by this controller step.
  wifiStaLastEventMs = eventMs;  // Updates wifiStaLastEventMs for the next controller pass.
  switch(event){  // Chooses one handling path from the value being examined.
    case ARDUINO_EVENT_WIFI_STA_START:  // Selects this branch of the surrounding switch statement.
      wifiStaAssociated = false;  // Updates wifiStaAssociated for the next controller pass.
      wifiStaHasIp = false;  // Updates wifiStaHasIp for the next controller pass.
      if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] nowMs=%lu EVENT STA_START\n", (unsigned long)eventMs);  // Print detailed Wi-Fi events only when specialty diagnostics are enabled.
      break;  // Leaves the current switch case or loop immediately.
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:  // Selects this branch of the surrounding switch statement.
      wifiStaAssociated = true;  // Updates wifiStaAssociated for the next controller pass.
      wifiStaHasIp = false;  // Updates wifiStaHasIp for the next controller pass.
      if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] nowMs=%lu EVENT STA_CONNECTED waiting_for_ip=1\n", (unsigned long)eventMs);  // Print detailed Wi-Fi events only when specialty diagnostics are enabled.
      break;  // Leaves the current switch case or loop immediately.
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:  // Selects this branch of the surrounding switch statement.
      wifiStaAssociated = true;  // Updates wifiStaAssociated for the next controller pass.
      wifiStaHasIp = true;  // Updates wifiStaHasIp for the next controller pass.
      if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print detailed Wi-Fi events only when specialty diagnostics are enabled.
        Serial.printf("[WIFI] nowMs=%lu EVENT STA_GOT_IP ip=%s gateway=%s rssi=%ld\n",  // Writes the diagnostic message used to understand this controller step.
          (unsigned long)eventMs,  // Continues the expression or argument list from the preceding line.
          WiFi.localIP().toString().c_str(), WiFi.gatewayIP().toString().c_str(), (long)WiFi.RSSI());  // Handles the related saved-setting, network, or web-interface operation.
      }  // Closes the current code block or declaration.
      break;  // Leaves the current switch case or loop immediately.
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:{  // Selects this branch of the surrounding switch statement.
      const uint8_t reason = info.wifi_sta_disconnected.reason;  // Declares reason for use by the controller.
      wifiStaAssociated = false;  // Updates wifiStaAssociated for the next controller pass.
      wifiStaHasIp = false;  // Updates wifiStaHasIp for the next controller pass.
      wifiStaLastDisconnectReason = reason;  // Updates wifiStaLastDisconnectReason for the next controller pass.
      wifiStaDisconnectCount = wifiStaDisconnectCount + 1U;  // Updates wifiStaDisconnectCount for the next controller pass.
      if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print detailed Wi-Fi events only when specialty diagnostics are enabled.
        Serial.printf("[WIFI] nowMs=%lu EVENT STA_DISCONNECTED reason=%u name=%s count=%lu\n",  // Writes the diagnostic message used to understand this controller step.
          (unsigned long)eventMs, (unsigned)reason, wifiStaDisconnectReasonName(reason), (unsigned long)wifiStaDisconnectCount);  // Continues the expression or argument list from the preceding line.
      }  // Closes the current code block or declaration.
      break;  // Leaves the current switch case or loop immediately.
    }  // Closes the current code block or declaration.
    case ARDUINO_EVENT_WIFI_STA_LOST_IP:  // Selects this branch of the surrounding switch statement.
      wifiStaHasIp = false;  // Updates wifiStaHasIp for the next controller pass.
      if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] nowMs=%lu EVENT STA_LOST_IP\n", (unsigned long)eventMs);  // Print detailed Wi-Fi events only when specialty diagnostics are enabled.
      break;  // Leaves the current switch case or loop immediately.
    case ARDUINO_EVENT_WIFI_STA_STOP:  // Selects this branch of the surrounding switch statement.
      wifiStaAssociated = false;  // Updates wifiStaAssociated for the next controller pass.
      wifiStaHasIp = false;  // Updates wifiStaHasIp for the next controller pass.
      if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] nowMs=%lu EVENT STA_STOP\n", (unsigned long)eventMs);  // Print detailed Wi-Fi events only when specialty diagnostics are enabled.
      break;  // Leaves the current switch case or loop immediately.
    default:  // Selects this branch of the surrounding switch statement.
      break;  // Leaves the current switch case or loop immediately.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Start one credentialed station attempt. The firmware owns retry timing so reconnect commands never overlap.
static wl_status_t beginConfiguredStaConnection(const char* source){  // Defines beginConfiguredStaConnection and starts its implementation block.
  sanitizeMdnsHost();  // Calls sanitizeMdnsHost to perform this controller operation.
  WiFi.setHostname(mdnsHost.c_str());  // Handles the related saved-setting, network, or web-interface operation.
  wifiStaLastAttemptMs = millis();  // Performs the timing or task operation needed by this controller step.
  const uint32_t attemptMs = wifiStaLastAttemptMs;  // Declares attemptMs for use by the controller.
  const uint32_t attempt = wifiStaAttemptCount + 1U;  // Declares attempt for use by the controller.
  wifiStaAttemptCount = attempt;  // Updates wifiStaAttemptCount for the next controller pass.
  const wl_status_t beginStatus = WiFi.begin(sta_ssid.c_str(), sta_pass.c_str());  // Handles the related saved-setting, network, or web-interface operation.
  if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print detailed station-attempt data only when specialty diagnostics are enabled.
    Serial.printf("[WIFI] nowMs=%lu STA_BEGIN source=%s attempt=%lu status=%d ssid=%s password=%s\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)attemptMs, source, (unsigned long)attempt, (int)beginStatus,  // Continues the expression or argument list from the preceding line.
      sta_ssid.c_str(), sta_pass.length() > 0 ? "set" : "blank");  // Calls c_str to perform this controller operation.
  }  // Closes the current code block or declaration.
  return beginStatus;  // Returns this result to the function that called the current helper.
}  // Closes the current code block or declaration.

// Test overrides (user interface force modes).
// These override sensors and outputs for troubleshooting only.
// Output force commands are absolute by design for bench testing.
static uint8_t force_pump_mode   = 0;  // 0 normal, 1 force off, 2 force on.
static uint8_t force_solenoid_mode    = 0;  // 0 normal, 1 force off, 2 force on.
static uint8_t force_level_mode  = 0;  // 0 normal, 1 force low, 2 force high.
static float   force_map_kpa     = -1.0f;  // Values below zero use sensor, otherwise overrides.
static float   force_line_psi    = -1.0f;  // Values below zero use sensor, otherwise overrides.
static float   force_nozzle_dp_psi      = -1.0f;  // Values below zero use calculated differential pressure, otherwise overrides.
static float   force_baro_kpa    = -1.0f;  // Values below zero use boot-captured barometric reference, otherwise overrides.

static const char* resetReasonName(int reason){  // Defines resetReasonName and starts its implementation block.
  switch(reason){  // Chooses one handling path from the value being examined.
    case ESP_RST_POWERON: return "POWERON";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_EXT: return "EXTERNAL";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_SW: return "SOFTWARE";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_PANIC: return "PANIC";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_INT_WDT: return "INT_WDT";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_TASK_WDT: return "TASK_WDT";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_WDT: return "WDT";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_BROWNOUT: return "BROWNOUT";  // Selects this branch of the surrounding switch statement.
    case ESP_RST_SDIO: return "SDIO";  // Selects this branch of the surrounding switch statement.
    default: return "UNKNOWN";  // Selects this branch of the surrounding switch statement.
  }  // Closes the current code block or declaration.
}  // Closes the current code block or declaration.

// Setup.

void setup(){  // Defines setup and starts its implementation block.
  // Own the output pins before serial startup so indicator lines do not float during boot logging.
  configureBootIoSafeStates();  // Calls configureBootIoSafeStates to perform this controller operation.
  Serial.begin(SERIAL_BAUD_RATE);  // Calls begin to perform this controller operation.
  delay(100);  // Performs the timing or task operation needed by this controller step.
  loadPrefs();  // Load the saved serial-debug choice before deciding whether boot diagnostics are allowed.
  if(serial_debug_enable){  // Keep the complete boot banner behind the explicit serial-debug setting.
    Serial.println();  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("=== Water Methanol & Trans-Brake Controller %s %s %s BOOT ===\n", FIRMWARE_REVISION, FIRMWARE_BUILD_DATE, FIRMWARE_BUILD_TIME);  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("Firmware: %s\n", FIRMWARE_VERSION);  // Writes the diagnostic message used to understand this controller step.
  }  // Closes the optional boot-banner block.
  const int resetReason = (int)esp_reset_reason();  // Declares resetReason for use by the controller.
  if(serial_debug_enable){  // Keep reset, resource, and serial-setting details behind the explicit serial-debug setting.
    Serial.printf("Reset reason: code=%d name=%s\n", resetReason, resetReasonName(resetReason));  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("CPU: %lu MHz | Heap: %lu\n", (unsigned long)ESP.getCpuFreqMHz(), (unsigned long)ESP.getFreeHeap());  // Writes the diagnostic message used to understand this controller step.
    Serial.printf("[SERIAL] baud=%lu statusPeriodMs=%lu heartbeatMs=%lu\n",  // Writes the diagnostic message used to understand this controller step.
      (unsigned long)SERIAL_BAUD_RATE, (unsigned long)serial_status_period_ms,  // Continues the expression or argument list from the preceding line.
      (unsigned long)serial_print_heartbeat_ms);  // Continues the expression or argument list from the preceding line.
  }  // Closes the optional reset/resource diagnostic block.
  // ADC configuration for the manifold absolute pressure and line pressure sensors.
  analogReadResolution(ADC_BITS);  // Calls analogReadResolution to perform this controller operation.
  analogSetPinAttenuation(PIN_ADC_MAP, ADC_11db);  // Calls analogSetPinAttenuation to perform this controller operation.
  analogSetPinAttenuation(PIN_ADC_LINE, ADC_11db);  // Calls analogSetPinAttenuation to perform this controller operation.
  // GPIO34 and GPIO35 have no internal pulls. The installed sensor-divider circuits must pull an unplugged signal low.

  // Capture barometric reference immediately after preferences load and before network startup.
  // This gives differential pressure math a consistent ambient reference from the start of runtime.
  captureBaroReferenceAtBoot();  // Calls captureBaroReferenceAtBoot to perform this controller operation.
  sanitizeMdnsHost();  // Calls sanitizeMdnsHost to perform this controller operation.
  if(wifi_mode > 1U){  // Checks this condition before allowing the following operation.
    wifi_mode = 1U;  // Only AP-only and STA-only remain supported.
  }  // Closes the current code block or declaration.
  // Wi-Fi mode, station credentials, and mDNS host now come from saved preferences.
  // Firmware constants above are used only as first-boot defaults.
  // Serial debug defaults to disabled unless the saved preference explicitly enables it.
  if(mdnsHost.length() == 0) mdnsHost = "watermeth";  // Checks this condition before allowing the following operation.
  // Run the lamp check only after barometric capture so the startup animation does not delay pressure-reference capture.
  if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[BOOTIO] lamp_pins_ready redLedPin=%d blueLedPin=%d yellowLedPin=%d greenLedPin=%d levelPin=%d wifiLedPin=%d tbAuxPin=%d\n",  // Print detailed pin ownership only when specialty diagnostics are enabled.
    PIN_RED_LED, PIN_BLUE_LED, PIN_YELLOW_LED, PIN_GREEN_LED, PIN_LEVEL_SWITCH, PIN_WIFI_LED, PIN_TB_AUX_OUT);  // Continues the expression from the preceding line.
  runBootLedLampCheck();  // Calls runBootLedLampCheck to perform this controller operation.
  // Return all outputs to their safe idle states before Wi-Fi and task startup.
  configureBootIoSafeStates();  // Calls configureBootIoSafeStates to perform this controller operation.
  if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print detailed post-lamp pin state only when specialty diagnostics are enabled.
    Serial.printf("[BOOTIO] post_lamp_safe_states_restored pumpCommand=0 pumpPin=%d pumpBootPinFault=%d\n",  // Writes the diagnostic message used to understand this controller step.
      gpio_get_level((gpio_num_t)PIN_PUMP_DRIVER),  // Calls gpio_get_level to perform this controller operation.
      pumpPwmBootPinFaultLatched ? 1 : 0);  // Continues the expression from the preceding line.
  }  // Closes the current code block or declaration.

  // Wi-Fi and mDNS (always on).
  WiFi.persistent(false);  // Handles the related saved-setting, network, or web-interface operation.
  WiFi.disconnect(false);  // Handles the related saved-setting, network, or web-interface operation.
  delay(50);  // Performs the timing or task operation needed by this controller step.
  WiFi.setSleep(false);  // Handles the related saved-setting, network, or web-interface operation.
  WiFi.onEvent(handleWifiEvent);  // Handles the related saved-setting, network, or web-interface operation.
  if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] Saved config mode=%s(%u) staSsid=%s staPassword=%s\n",  // Print saved network details only when specialty diagnostics are enabled.
    wifi_mode == 0U ? "AP_ONLY" : "STA_ONLY", (unsigned)wifi_mode,  // Updates wifi_mode for the next controller pass.
    sta_ssid.length() > 0 ? sta_ssid.c_str() : "<blank>", sta_pass.length() > 0 ? "set" : "blank");  // Calls length to perform this controller operation.
  // Build helper for access point startup so AP-only setup stays isolated and repeatable.
  auto startAP = [&](){  // Defines startAP and starts its implementation block.
    if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] Starting access point name=%s\n", wifiSsid.c_str());  // Print AP startup details only when specialty diagnostics are enabled.
    if(wifiUsePassword && strlen(wifiPass.c_str()) >= 8){  // Checks this condition before allowing the following operation.
      WiFi.softAP(wifiSsid.c_str(), wifiPass.c_str(), AP_CH, AP_HIDDEN, AP_MAX);  // Handles the related saved-setting, network, or web-interface operation.
  }else{  // Starts the control block that follows this statement.
    WiFi.softAP(wifiSsid.c_str(), nullptr, AP_CH, AP_HIDDEN, AP_MAX);  // Handles the related saved-setting, network, or web-interface operation.
  }  // Closes the current code block or declaration.
  delay(50);  // Performs the timing or task operation needed by this controller step.
  if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] Access point IP address: %s\n", WiFi.softAPIP().toString().c_str());  // Print AP address details only when specialty diagnostics are enabled.
  dnsServer.start(53, "*", WiFi.softAPIP());  // Handles the related saved-setting, network, or web-interface operation.
  };  // Closes the current code block or declaration.
  // Start one station attempt without waiting for association here.
  // The control and trans-brake tasks must start on time even when the router is
  // unavailable. WebTask owns later connection checks, retries, and mDNS startup.
  auto startSTA = [&](){  // Defines startSTA and starts its implementation block.
    if(sta_ssid.length() == 0){  // Checks this condition before allowing the following operation.
      if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.println("[WIFI] Station mode requested but network name is blank (skipping).");  // Print the skipped station detail only when specialty diagnostics are enabled.
      return;  // Returns this result to the function that called the current helper.
    }  // Closes the current code block or declaration.
    if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] Starting station mode network name=%s\n", sta_ssid.c_str());  // Print station startup details only when specialty diagnostics are enabled.
    beginConfiguredStaConnection("boot");  // Calls beginConfiguredStaConnection to perform this controller operation.
    if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[WIFI] Station connection started without blocking control; retry interval=%lu ms.\n",  // Print station retry details only when specialty diagnostics are enabled.
      (unsigned long)WIFI_STA_RETRY_INTERVAL_MS);  // Continues the expression or argument list from the preceding line.
  };  // Closes the current code block or declaration.
  if(wifi_mode == 0){  // Checks this condition before allowing the following operation.
    WiFi.mode(WIFI_AP);  // Handles the related saved-setting, network, or web-interface operation.
    WiFi.setAutoReconnect(true);  // Handles the related saved-setting, network, or web-interface operation.
    startAP();  // Calls startAP to perform this controller operation.
  }else if(wifi_mode == 1){  // Defines if and starts its implementation block.
    WiFi.mode(WIFI_STA);  // Handles the related saved-setting, network, or web-interface operation.
    // The application owns retry timing. Core auto-reconnect stays off so it cannot compete with credentialed retries.
    WiFi.setAutoReconnect(false);  // Handles the related saved-setting, network, or web-interface operation.
    startSTA();  // Calls startSTA to perform this controller operation.
  }  // Closes the current code block or declaration.
  // Register HTTP routes for the user interface, API, and captive portal probes.
  server.on("/", handleRoot);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/ui/background.webp", handleUiBackground);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/api/status", HTTP_GET, handleStatus);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/api/config", HTTP_GET, handleGetConfig);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/api/config", HTTP_POST, handlePostConfig);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/api/factory-reset", HTTP_POST, handleFactoryReset);  // Register the explicit all-settings factory reset separately from reboot.
  server.on("/api/reset", HTTP_POST, handleControllerReset);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/update", HTTP_GET, handleOtaPage);  // Serve the local application firmware upload page.
  server.on("/update", HTTP_POST, handleOtaPostComplete, handleOtaUpload);  // Write a validated image to the inactive OTA application slot.
  // Captive probe endpoints for Android, iOS, and Windows are registered below.
  server.on("/generate_204", handleCaptiveOk);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/gen_204", handleCaptiveOk);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/ncsi.txt", handleCaptiveOk);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/connecttest.txt", handleCaptiveOk);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/hotspot-detect.html", handleCaptiveOk);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/library/test/success.html", handleCaptiveOk);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/success.txt", handleCaptiveOk);  // Handles the related saved-setting, network, or web-interface operation.
  server.on("/fwlink", handleCaptive);  // Handles the related saved-setting, network, or web-interface operation.
  server.onNotFound(handleCaptive);  // Handles the related saved-setting, network, or web-interface operation.
  server.begin();  // Handles the related saved-setting, network, or web-interface operation.
  // mDNS is started when Wi-Fi reports a valid STA connection.
  wsBegin();  // Calls wsBegin to perform this controller operation.
  if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.println("[HTTP] Server started.");  // Print server startup detail only when specialty diagnostics are enabled.
  // Initialize the binary pump relay and the separate trans-brake pulse engine.
  pumpRelayInit();  // Claim the active-HIGH GPIO26 relay LOW before normal control starts.
  if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[RELAY] GPIO26 activeHigh=%d ready=%d authorized=%d appliedOk=%d appFault=%d reason=%s failureCount=%lu pumpCommand=0 pumpPin=%d.\n",  // Report relay startup health.
    pump_relay_active_high ? 1 : 0,  // Report the fixed relay polarity.
    pumpPwmTimerReady ? 1 : 0, pumpPwmOutputAuthorized ? 1 : 0,  // Continues the expression from the preceding line.
    pumpPwmWriteOk ? 1 : 0, pumpPwmApplicationFaultLatched ? 1 : 0,  // Continues the expression from the preceding line.
    pumpPwmFailureReasonName(pumpPwmFailureReasonCode),  // Calls pumpPwmFailureReasonName to perform this controller operation.
    (unsigned long)pumpPwmFailureCount,  // Continues the expression or argument list from the preceding line.
    gpio_get_level((gpio_num_t)PIN_PUMP_DRIVER));  // Calls gpio_get_level to perform this controller operation.
  transbrakeInit();  // Calls transbrakeInit to perform this controller operation.
  if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.println("[TB] Transbrake output engine initialized.");  // Print detailed trans-brake startup only when specialty diagnostics are enabled.
  // Publish a safe boot snapshot before either task can serve a browser. Without
  // this seed, an extremely early HTTP/WebSocket request would see the zero-filled
  // telemetry object instead of the loaded configuration and initialized outputs.
  RuntimeConfigSnapshot bootTelemetryConfig;  // Declares bootTelemetryConfig for use by the controller.
  copyRuntimeConfigSnapshot(bootTelemetryConfig);  // Calls copyRuntimeConfigSnapshot to perform this controller operation.
  const float bootBaroKpa = bootTelemetryConfig.forceBaroKpa >= 0.0f  // Declares bootBaroKpa for use by the controller.
    ? bootTelemetryConfig.forceBaroKpa : baroKpa;  // Continues the conditional expression from the preceding line.
  const float bootNozzleDpPsi = linePsi + (bootBaroKpa * 0.1450377377f) -  // Continues the parameter list for bootNozzleDpPsi.
    (mapKpa * 0.1450377377f);  // Continues the expression or argument list from the preceding line.
  publishRuntimeTelemetrySnapshot(bootTelemetryConfig, millis(), bootNozzleDpPsi,  // Performs the timing or task operation needed by this controller step.
    bootTelemetryConfig.degradedLinearSprayMode);  // Continues the expression from the preceding line.
  // Start tasks.
  // Note: The Wi-Fi stack lives primarily on core 0 in the ESP32 software development framework, so we pin web and domain name system tasks to core 0.
  // Control and math run on core 1 to keep the web server responsive.
  BaseType_t okWeb = xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 2, nullptr, 0);  // Declares okWeb for use by the controller.
  BaseType_t okCtl = xTaskCreatePinnedToCore(controlTask, "ctrl", 8192, nullptr, 1, nullptr, 1);  // Declares okCtl for use by the controller.
  if(SERIAL_SPECIALTY_DIAGNOSTICS) Serial.printf("[TASK] web(core0)=%s ctrl(core1)=%s\n", okWeb==pdPASS?"OK":"FAIL", okCtl==pdPASS?"OK":"FAIL");  // Print detailed task startup only when specialty diagnostics are enabled.
  if(serial_debug_enable) Serial.printf("[READY] web=%d control=%d pumpRelay=%d transbrakeTimer=%d\n", okWeb == pdPASS ? 1 : 0, okCtl == pdPASS ? 1 : 0, pumpPwmTimerReady ? 1 : 0, tbPwmTimerCreated ? 1 : 0);  // Report the four basic startup checks only when serial diagnostics are enabled.
}  // Closes the current code block or declaration.
void loop(){  // Defines loop and starts its implementation block.
  // Nothing here on purpose. The web stack is on the core 0 task (proven working pattern).
  vTaskDelay(pdMS_TO_TICKS(1000));  // Calls vTaskDelay to perform this controller operation.
}  // Closes the current code block or declaration.


