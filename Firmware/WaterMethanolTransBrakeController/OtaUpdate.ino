// Local browser-based application update for ESP32 OTA partition layouts.
// Partition-table, bootloader, and filesystem uploads are intentionally not accepted here.

static bool otaUploadStarted = false;
static bool otaUploadRejected = false;
static bool otaUploadCommitted = false;
static int otaHttpFailureCode = 400;
static String otaFailureReason;

static const char OTA_PAGE_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="dark">
<title>Firmware Update</title>
<style>
:root{color-scheme:dark;--bg:#090c10;--panel:#111820;--line:#293542;--text:#edf2f6;--muted:#a7b4c0;--accent:#57c7a2;--warn:#ffd28a}
*{box-sizing:border-box}body{margin:0;padding:24px;background:var(--bg);color:var(--text);font:16px/1.5 system-ui,-apple-system,"Segoe UI",sans-serif}
main{max-width:640px;margin:7vh auto;padding:24px;border:1px solid var(--line);border-radius:16px;background:linear-gradient(160deg,#17212a,var(--panel) 60%);box-shadow:0 18px 56px #0008}
h1{margin:0 0 6px;font-size:24px}p{color:var(--muted)}.version{color:var(--text);overflow-wrap:anywhere}
.warning{padding:12px 14px;border:1px solid #705b35;border-radius:10px;background:#211b10;color:var(--warn)}
label{display:block;margin:18px 0 8px;font-weight:700}input[type=file]{display:block;width:100%;padding:12px;border:1px solid var(--line);border-radius:10px;background:#080b0f;color:var(--text)}
button{width:100%;margin-top:14px;padding:12px 16px;border:0;border-radius:10px;background:var(--accent);color:#07130f;font:700 16px system-ui;cursor:pointer}button:disabled{opacity:.55;cursor:wait}
#progress{display:none;margin-top:14px}progress{width:100%;height:16px}#message{min-height:1.5em;margin-top:10px;color:var(--muted)}a{color:var(--accent)}
</style>
</head>
<body><main>
<h1>Firmware update</h1>
<p>Installed firmware: <span class="version">@VERSION@</span></p>
<p class="warning">Service condition required: engine off, trans-brake released, pump and Snow solenoid inactive, and stable power. Keep the controller powered until it reboots.</p>
<form id="uploadForm" method="post" action="/update" enctype="multipart/form-data">
<label for="firmware">Controller application file (.ino.bin)</label>
<input id="firmware" name="update" type="file" accept=".bin,application/octet-stream" required>
<button id="uploadButton" type="submit">Upload firmware</button>
</form>
<div id="progress"><progress id="progressBar" max="100" value="0"></progress><div id="message">Preparing upload...</div></div>
<p><a href="/">Return to controller</a></p>
</main>
<script>
const form=document.getElementById('uploadForm'),fileInput=document.getElementById('firmware'),button=document.getElementById('uploadButton'),progressBox=document.getElementById('progress'),progressBar=document.getElementById('progressBar'),message=document.getElementById('message');
form.addEventListener('submit',event=>{event.preventDefault();if(!fileInput.files.length)return;button.disabled=true;progressBox.style.display='block';const data=new FormData(form),request=new XMLHttpRequest();request.open('POST','/update');request.upload.onprogress=e=>{if(e.lengthComputable){progressBar.value=Math.round(e.loaded*100/e.total);message.textContent='Uploading '+progressBar.value+'%';}};request.onload=()=>{document.open();document.write(request.responseText);document.close();};request.onerror=()=>{message.textContent='Connection lost. Wait for the controller to restart, then reopen this page to check the installed version.';button.disabled=false;};request.send(data);});
</script>
</body></html>
)rawliteral";

static bool otaOutputsAreIdle(){
  RuntimeTelemetrySnapshot rt = {};
  copyRuntimeTelemetrySnapshot(rt);

  // Check the published control pass and physical command pins. OTA is refused
  // while injection or trans-brake activity is present or can be forced on.
  if(rt.sprayRequestedNow || rt.sprayRequestOnPending || rt.sprayReentryHoldActive ||
     rt.pumpOn || rt.pumpPinLevel || rt.pumpPwmAppliedDutyPct > 0.01f ||
     rt.solenoidOpen || rt.solenoidPinLevel ||
     rt.tbOutputModeNow != 0U || rt.tbOutputOn || rt.tbBrakeAuxOn ||
     rt.tbBumpActive || rt.tbArmedEffective ||
     rt.config.forcePumpMode == 2U || rt.config.forceSolenoidMode == 2U){
    return false;
  }

  if(gpio_get_level((gpio_num_t)PIN_PUMP_DRIVER) != 0 ||
     gpio_get_level((gpio_num_t)PIN_SOLENOID_DRIVER) != 0 ||
     gpio_get_level((gpio_num_t)PIN_TB_OUTPUT) != 0 ||
     gpio_get_level((gpio_num_t)PIN_TB_AUX_OUT) != 0){
    return false;
  }
  return true;
}

static void otaReject(const String &reason, int httpCode){
  if(otaUploadStarted){
    Update.abort();
    otaUploadStarted = false;
  }
  otaUploadRejected = true;
  otaUploadCommitted = false;
  otaHttpFailureCode = httpCode;
  otaFailureReason = reason;
}

void handleOtaPage(){
  sendNoCacheHeaders();
  String page = String(FPSTR(OTA_PAGE_HTML));
  page.replace("@VERSION@", FIRMWARE_VERSION);
  server.send(200, "text/html; charset=utf-8", page);
}

void handleOtaUpload(){
  HTTPUpload &upload = server.upload();

  if(upload.status == UPLOAD_FILE_START){
    otaUploadStarted = false;
    otaUploadRejected = false;
    otaUploadCommitted = false;
    otaHttpFailureCode = 400;
    otaFailureReason = "";

    if(!otaOutputsAreIdle()){
      otaReject("Update refused while pump, solenoid, or trans-brake activity is present. Stop all outputs and retry.", 409);
      return;
    }

    String filename = upload.filename;
    filename.toLowerCase();
    if(!filename.endsWith(".bin")){
      otaReject("Choose the controller application .bin file.", 400);
      return;
    }

    if(!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)){
      const char *detail = Update.errorString();
      otaReject(String("Could not start the OTA write: ") + (detail ? detail : "no OTA application slot is available"), 409);
      return;
    }
    otaUploadStarted = true;
  }else if(upload.status == UPLOAD_FILE_WRITE){
    if(otaUploadRejected || !otaUploadStarted) return;
    if(!otaOutputsAreIdle()){
      otaReject("Update stopped because an output became active. Return to the service condition and retry.", 409);
      return;
    }
    const size_t written = Update.write(upload.buf, upload.currentSize);
    if(written != upload.currentSize){
      const char *detail = Update.errorString();
      otaReject(String("Firmware write failed: ") + (detail ? detail : "incomplete flash write"), 500);
    }
  }else if(upload.status == UPLOAD_FILE_END){
    if(otaUploadRejected || !otaUploadStarted) return;
    if(!otaOutputsAreIdle()){
      otaReject("Update stopped because an output became active. Return to the service condition and retry.", 409);
      return;
    }
    if(!Update.end(true)){
      const char *detail = Update.errorString();
      otaReject(String("Firmware image was rejected: ") + (detail ? detail : "image validation failed"), 400);
      return;
    }
    otaUploadStarted = false;
    otaUploadCommitted = true;
  }else if(upload.status == UPLOAD_FILE_ABORTED){
    otaReject("The browser cancelled the firmware upload.", 400);
  }
}

void handleOtaPostComplete(){
  if(otaUploadRejected || !otaUploadCommitted){
    const String reason = otaFailureReason.length() ? otaFailureReason : "No valid firmware file was received.";
    const String page = String("<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'><title>Update failed</title><body style='font:16px system-ui;max-width:620px;margin:10vh auto;padding:20px;background:#090c10;color:#edf2f6'><h1>Update failed</h1><p>") + reason + "</p><p><a style='color:#57c7a2' href='/update'>Return to firmware update</a></p></body>";
    server.send(otaHttpFailureCode, "text/html; charset=utf-8", page);
    return;
  }

  const String page = "<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'><title>Update complete</title><body style='font:16px system-ui;max-width:620px;margin:10vh auto;padding:20px;background:#090c10;color:#edf2f6'><h1>Firmware accepted</h1><p>The image passed validation. The controller is restarting now. Reopen <a style='color:#57c7a2' href='/update'>the update page</a> after Wi-Fi reconnects to confirm the installed version.</p></body>";
  server.send(200, "text/html; charset=utf-8", page);
  delay(800);
  ESP.restart();
}
