// Core 0 web task: Wi-Fi observation, mDNS discovery, HTTP, WebSockets, and deferred fault-history saves.
// A station drop alone does not tear down the responder; the health check handles failures and hostname mismatches.

void startMdnsOnce();  // Declare the helper that starts mDNS name discovery when a station address is available.
void sanitizeMdnsHost();  // Declare the helper that normalizes the configured mDNS hostname.
extern bool mdnsRunning;  // Refer to the shared flag that records whether the mDNS responder is running.

static void webTask(void*){  // Run the web-service task; its unnamed pointer argument is supplied by the task scheduler.
  uint32_t lastBeat = 0;  // Start the last serial-heartbeat timestamp at zero milliseconds since boot.
  uint32_t lastMdnsHealthCheckMs = 0;  // Start the last mDNS health-check timestamp at zero milliseconds since boot.
  uint32_t lastMdnsAnnounceMs = 0;  // Start the last IPv4 mDNS announcement timestamp at zero milliseconds since boot.
  bool staWasConnected = false;  // Remember whether the previous pass had a valid station connection to detect reconnection.
  IPAddress lastStaIp(0,0,0,0);  // Start the remembered station IPv4 address at all zeros so a new address can be detected.
  for(;;){  // Repeat network and web servicing for the lifetime of this task.
    if(wifi_mode == 1 && sta_ssid.length() > 0 && !WiFi.isConnected()){  // Retry only in station-only mode with a nonempty configured network name while Wi-Fi is disconnected.
      uint32_t now = millis();  // Read milliseconds since boot for the station retry interval.
      if(elapsedMs((uint32_t)wifiStaLastAttemptMs, now) >= WIFI_STA_RETRY_INTERVAL_MS){  // Allow another credentialed connection attempt only after the configured retry interval has elapsed.
        if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print station retry details only for specialty diagnostics.
          Serial.printf("[WIFI] nowMs=%lu STA_RETRY status=%d lastReason=%u/%s ssid=%s\n",  // Begin the retry diagnostic message containing time, connection status, disconnect reason, and network name.
            (unsigned long)now, (int)WiFi.status(), (unsigned)wifiStaLastDisconnectReason,  // Supply the retry time, numeric Wi-Fi status, and numeric last-disconnect reason to the diagnostic message.
            wifiStaDisconnectReasonName(wifiStaLastDisconnectReason), sta_ssid.c_str());  // Finish the retry message with the readable disconnect reason and configured station network name.
        }  // Finish the optional station retry diagnostic.
        beginConfiguredStaConnection("retry");  // Start one connection attempt using the configured station credentials and label it as a retry.
      }  // Finish the station retry interval gate.
    }  // Finish the disconnected station-only retry branch.
    const bool staConnected = (WiFi.status() == WL_CONNECTED) && (WiFi.localIP()[0] != 0);  // Require both an associated station link and a nonzero first IPv4 octet before considering the station online.
    const IPAddress staIp = staConnected ? WiFi.localIP() : IPAddress(0,0,0,0);  // Keep the station's current IPv4 address when online, or an all-zero address when offline.
    if(!staConnected && mdnsRunning){  // Stop the responder when the station link no longer has a valid address so the next connection starts cleanly.
      MDNS.end();  // Release the responder that is bound to the disconnected station interface.
      mdnsRunning = false;  // Mark mDNS stopped so the next valid station address triggers a fresh startup.
    }  // Finish the disconnected-station mDNS cleanup branch.
    bool mdnsJustStarted = false;  // Clear the per-pass flag used to request an announcement after successful mDNS startup.
    if(staConnected && !mdnsRunning){  // Start mDNS only when the station has a valid address and the responder is not marked running.
      startMdnsOnce();  // Ask the existing startup helper to register the configured hostname and HTTP service.
      mdnsJustStarted = mdnsRunning;  // Record whether startup succeeded so this pass can immediately announce the service.
    }  // Finish the initial mDNS startup check.
    if(staConnected && mdnsRunning){  // Check responder health only while station connectivity and the running flag are both present.
      uint32_t now = millis();  // Read milliseconds since boot for the mDNS health-check interval.
      if(elapsedMs(lastMdnsHealthCheckMs, now) > 2000){  // Probe responder health only after more than 2000 milliseconds since the previous check.
        lastMdnsHealthCheckMs = now;  // Record this health-check time before reading responder state.
        char runtimeHost[MDNS_NAME_BUF_LEN] = {0};  // Allocate and zero a character buffer for the hostname currently registered in mDNS.
        esp_err_t hostReadErr = mdns_hostname_get(runtimeHost);  // Read the responder hostname into that buffer and keep the returned success or error code.
        if(hostReadErr != ESP_OK){  // Recover when the mDNS stack cannot return a hostname.
          if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print the hostname-read failure only for specialty diagnostics.
            Serial.printf("[MDNS] nowMs=%lu Health check failed (err=%d). Restarting responder.\n",  // Begin a diagnostic reporting the failed responder health check and planned restart.
              (unsigned long)now, (int)hostReadErr);  // Finish that diagnostic with the check time in milliseconds and returned error code.
          }  // Finish the optional hostname-read failure diagnostic.
          MDNS.end();  // Release the failed responder before asking the stack to initialize it again.
          mdnsRunning = false;  // Clear the running flag so the standard startup helper can initialize the responder again.
          startMdnsOnce();  // Attempt to restore the configured mDNS hostname and HTTP service.
        }else if(String(runtimeHost) != mdnsHost){  // Otherwise recover when the running responder's hostname differs from the configured hostname.
          if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print the hostname mismatch only for specialty diagnostics.
            Serial.printf("[MDNS] nowMs=%lu Host mismatch runtime=%s configured=%s. Restarting responder.\n",  // Begin a diagnostic reporting the differing runtime and configured hostnames.
              (unsigned long)now, runtimeHost, mdnsHost.c_str());  // Finish the mismatch diagnostic with the check time and both hostnames.
          }  // Finish the optional hostname mismatch diagnostic.
          MDNS.end();  // Stop the responder before replacing its mismatched hostname.
          mdnsRunning = false;  // Clear the running flag before requesting mDNS startup again.
          startMdnsOnce();  // Restart mDNS through the helper that uses the configured hostname.
        }  // Finish the mDNS read-failure or hostname-mismatch recovery branches.
      }  // Finish the timed mDNS health check.
    }  // Finish the connected-station responder-health branch.
    bool shouldAnnounce = staConnected && mdnsRunning && (mdnsJustStarted || !staWasConnected || (staIp != lastStaIp));  // Request an announcement when mDNS is running and the station has just connected, changed address, or started mDNS.
    if(staConnected && mdnsRunning && !shouldAnnounce){  // Check the periodic announcement timer only when online with mDNS running and no immediate announcement pending.
      uint32_t now = millis();  // Read milliseconds since boot for the periodic announcement interval.
      if(elapsedMs(lastMdnsAnnounceMs, now) > 15000){  // Request a refresh only after more than 15000 milliseconds since the previous announcement attempt.
        shouldAnnounce = true;  // Mark this pass to send the periodic mDNS announcement.
      }  // Finish the fifteen-second announcement interval check.
    }  // Finish the periodic-announcement scheduling branch.
    if(shouldAnnounce){  // Send a multicast announcement when this pass has requested one.
      const uint32_t announceNow = millis();  // Capture one millisecond timestamp to use consistently for this announcement attempt.
      esp_netif_t* staNetif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");  // Look up the ESP32 network-interface handle for the default Wi-Fi station.
      if(staNetif){  // Attempt the announcement only if the station interface handle exists.
        esp_err_t announceErr = mdns_netif_action(staNetif, MDNS_EVENT_ANNOUNCE_IP4);  // Ask mDNS to announce the station's IPv4 address and retain the returned result code.
        lastMdnsAnnounceMs = announceNow;  // Record the announcement attempt time even if the stack returns an error.
        if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Print the announcement result only for specialty diagnostics.
          if(announceErr == ESP_OK){  // Choose the success diagnostic when the stack accepted the announcement action.
            Serial.printf("[MDNS] nowMs=%lu Announced %s.local at %s\n",  // Begin a diagnostic identifying the announced local hostname and station address.
              (unsigned long)announceNow, mdnsHost.c_str(), staIp.toString().c_str());  // Finish the success diagnostic with this attempt's time, configured hostname, and station IPv4 address.
          }else{  // Otherwise choose the failed-announcement diagnostic.
            Serial.printf("[MDNS] nowMs=%lu Announce failed (err=%d)\n",  // Begin a diagnostic for the rejected announcement action.
              (unsigned long)announceNow, (int)announceErr);  // Finish the failure diagnostic with this attempt's time and returned error code.
          }  // Finish selecting the announcement success or failure diagnostic.
        }  // Finish the optional announcement-result diagnostics.
      }else if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS){  // Report a missing station interface only for specialty diagnostics.
        Serial.printf("[MDNS] nowMs=%lu Station network interface handle unavailable for announcement.\n",  // Begin a diagnostic explaining that no station-interface handle was available for the announcement.
          (unsigned long)announceNow);  // Finish the missing-interface diagnostic with this attempt's time in milliseconds.
      }  // Finish the station-interface availability branches.
    }  // Finish this requested mDNS announcement attempt.
    staWasConnected = staConnected;  // Remember current station connectivity for next pass's reconnect detection.
    lastStaIp = staIp;  // Remember the current station IPv4 address for next pass's address-change detection.
    bool apClientConnected = false;  // Begin with no access-point client detected for this pass.
    if(WiFi.getMode() == WIFI_AP){  // Read access-point client state only in access-point-only mode.
      wifiApClientCount = (uint8_t)WiFi.softAPgetStationNum();  // Store the current number of stations connected to this controller's access point.
      apClientConnected = wifiApClientCount > 0U;  // Treat the access point as in use when at least one client is connected.
    }else{  // Otherwise clear the access-point count outside access-point-only mode.
      wifiApClientCount = 0U;  // Publish zero connected access-point clients when this mode is inactive.
    }  // Finish refreshing the access-point client state.
    const bool wifiLinkActive = staConnected || apClientConnected;  // Request the connectivity light when the station has an address or the access point has a client.
    gpioFast(PIN_WIFI_LED, wifi_led_active_high ? wifiLinkActive : !wifiLinkActive);  // Drive the onboard Wi-Fi/status LED according to the configured active-high or active-low polarity.
    if(WiFi.getMode() == WIFI_AP){  // Service captive-portal DNS only in access-point-only mode.
      dnsServer.processNextRequest();  // Process the next pending domain-name request from an access-point client.
    }  // Finish the access-point DNS service gate.
    server.handleClient();  // Let the HTTP server handle a pending browser request using its registered route handler.
    wsLoopTick();  // Service WebSocket events and any due live-status broadcast.
    persistFaultHistoryIfDirty();  // Write changed fault history to flash here so the real-time control path avoids flash operations.
    persistPumpTrimsIfDirty();  // Save completed valid learning only while idle; keep all flash work off the control task.
    uint32_t now = millis();  // Read milliseconds since boot for the web-task serial-heartbeat timer.
    if(serial_debug_enable && SERIAL_SPECIALTY_DIAGNOSTICS && elapsedMs(lastBeat, now) > serial_print_heartbeat_ms){  // Keep the web heartbeat out of the normal stream.
      lastBeat = now;  // Record the heartbeat time before printing the task's liveness message.
      const String ip = WiFi.isConnected() ? WiFi.localIP().toString() : WiFi.softAPIP().toString();  // Choose the station address when associated, otherwise the access-point address, for this diagnostic.
      Serial.printf("[WEB] nowMs=%lu alive heap=%u ip=%s mdns=%s\n",  // Begin a heartbeat reporting task liveness, free heap memory, selected IP address, and mDNS state.
        (unsigned long)now, (unsigned)ESP.getFreeHeap(), ip.c_str(), mdnsRunning ? "ON" : "OFF");  // Finish the heartbeat with time, free bytes, address text, and the responder's running flag.
    }  // Finish the optional timed web-task heartbeat.
    vTaskDelay(pdMS_TO_TICKS(2));  // Yield this task for the scheduler's two-millisecond tick conversion so other tasks can run.
  }  // Finish one web-task service pass and repeat the infinite loop.
}  // Finish the webTask function that contains the lifetime service loop.
