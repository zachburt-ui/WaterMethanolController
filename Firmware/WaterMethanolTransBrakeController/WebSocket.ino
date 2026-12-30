// WebSocket status streaming on port 81.
// Browser configuration writes use HTTP; incoming WebSocket text is ignored.

#include <WebSocketsServer.h>  // Include the WebSocket server library so browsers can keep a connection open for live status.

WebSocketsServer ws(81);  // Create the live-status server on TCP port 81.
static uint32_t ws_last_ms = 0;  // Remember the last broadcast time in milliseconds since boot to limit update frequency.
static int ws_clients = 0;  // Keep the connection-event count used to skip broadcasts when no browsers are connected.
void buildStatusJson(JsonDocument& d);  // Declare the shared status builder, which fills the JSON document passed by reference.

void wsSendStatus(uint8_t clientNum){  // Build and send one current status message to the client identified by clientNum.
  JsonDocument d;  // Create a temporary JSON document to hold this client's status snapshot.
  buildStatusJson(d);  // Fill the document with controller status and current network information.
  String out; serializeJson(d, out);  // Create a text buffer and encode the JSON document into it.
  ws.sendTXT(clientNum, out);  // Send the encoded status as a WebSocket text frame to this client.
}  // Finish sending the single-client status snapshot.
void wsBroadcastStatus(){  // Build one status message and send it to every connected WebSocket client.
  if(ws_clients <= 0) return;  // Return immediately when the recorded client count is zero or negative.
  JsonDocument d;  // Create a temporary JSON document shared by this broadcast.
  buildStatusJson(d);  // Fill the broadcast document with controller status and current network information.
  String out; serializeJson(d, out);  // Create a text buffer and encode the broadcast document as JSON.
  ws.broadcastTXT(out);  // Send the same JSON text frame to all connected WebSocket clients.
}  // Finish the all-client status broadcast.
void wsEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length){  // Receive a client number, event type, payload pointer, and payload byte count from the WebSocket library.
  (void)payload; (void)length;  // Mark the payload and length as intentionally unused because this callback does not process control messages.
  if(type == WStype_CONNECTED){  // Handle the event that a browser has opened a WebSocket connection.
    ws_clients++;  // Add the newly connected browser to the count used by the broadcast gate.
    wsSendStatus(num);  // Send that browser a status snapshot immediately without waiting for the periodic broadcast.
  } else if(type == WStype_DISCONNECTED){  // Otherwise handle the event that a browser has disconnected.
    if(ws_clients > 0) ws_clients--;  // Subtract one disconnected client only when the count is positive.
  } else if(type == WStype_TEXT){  // Recognize an incoming text-message event; configuration requests are handled by HTTP.
  }  // Finish the text-message branch without reading or applying its contents.
}  // Finish processing this WebSocket event.
void wsBegin(){  // Start the live-status server and connect its event callback.
  ws.begin();  // Begin listening for WebSocket clients on the configured port.
  ws.onEvent(wsEvent);  // Register wsEvent to receive connection, disconnection, and message events.
}  // Finish WebSocket server initialization.
void wsLoopTick(){  // Service WebSocket traffic and send status at the permitted interval.
  ws.loop();  // Process pending connections, messages, disconnections, and protocol housekeeping.
  if(ws_clients <= 0) return;  // Return before building status when the connection count indicates no clients.
  const uint32_t now = millis();  // Read the current time in milliseconds since boot for the broadcast timer.
  if(elapsedMs(ws_last_ms, now) < 100) return;  // Return until at least 100 milliseconds have elapsed, allowing at most ten periodic broadcasts per second.
  ws_last_ms = now;  // Record this broadcast attempt's time for the next interval check.
  wsBroadcastStatus();  // Build and send the latest status to every connected browser.
}  // Finish this WebSocket service tick.

