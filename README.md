# Water Methanol & Trans-Brake Controller

ESP32 firmware v4.1.3 for a water-methanol injection controller with a trans-brake output. The controller reads manifold and line pressure, drives the pump relay and solenoid, and serves a local dashboard for settings and live readings.

## Preview the dashboard

Download the project and open [UI Preview/ui_preview.html](UI%20Preview/ui_preview.html) locally. Keep the background image beside the HTML file. The preview uses example readings.

## Prepare the source

1. Open the [sketch folder](Firmware/WaterMethanolTransBrakeController). Use the Arduino ESP32 core for a classic ESP32-WROOM board, ArduinoJson and WebSockets by Links2004. The dual-antenna WROOM-DA profile conflicts with the pin assignments.
2. Copy StationCredentials.h.example to StationCredentials.h in the same folder. Edit the copy with your network name and password. Git ignores that file. Compiled firmware contains those values, so keep binaries private.
3. Open WaterMethanolTransBrakeController.ino in the Arduino IDE. Review the board profile, pin assignments and configuration for your hardware before building.

On first use of the v4.1.3 Wi-Fi migration, the controller writes the local station profile to its saved settings. Later starts use the saved settings. The default access point is open. Use an isolated network and keep the control interface private.

## Check the source

From the sketch folder with Node.js installed, run

    node tests/relay-release.test.js
    node tests/wifi-provisioning.test.js

These checks cover simulated control decisions, script syntax and saved Wi-Fi settings. They cannot verify vehicle wiring, calibration or physical interlocks. This source distribution has no preconfigured network or vehicle-specific commissioning record.
