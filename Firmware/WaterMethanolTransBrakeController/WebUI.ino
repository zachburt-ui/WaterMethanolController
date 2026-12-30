// Web interface source: the complete HTML, CSS, and JavaScript payload is kept in one raw string so the ESP32 can serve it without filesystem storage.

const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>Water Methanol &amp; Trans-Brake Controller</title>
<style>
:root{--bg:#000;--bg2:#050608;--panel:#101216;--panel2:#151920;--border:#262b33;--accent:#89fa59;--accent2:#efffd2;--text:#c9d2cd;--dim:#8e9b96;--danger:#ff5252;--warn:#ffb300;}
*{box-sizing:border-box;font-family:system-ui,-apple-system,Segoe UI,Roboto,Arial}
body{margin:0;color:var(--text);background:radial-gradient(circle at top,#1b2833 0%,#000 55%);}
a{color:var(--accent2)}
.wrap{max-width:980px;margin:0 auto;padding:16px}
.top{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:10px}
.h1{font-size:20px;font-weight:800;letter-spacing:.4px}
.card .h1{cursor:pointer}
.sub{color:var(--dim);font-size:12px}
.status-layout{display:grid;grid-template-columns:repeat(auto-fit,minmax(280px,1fr));gap:12px;margin-top:8px}
.status-panel{position:relative;overflow:hidden;display:flex;flex-direction:column;border:1px solid var(--border);border-radius:12px;padding:12px;background:linear-gradient(180deg,#0d0d0e,#060607);box-shadow:0 0 0 1px rgba(255,255,255,0.02) inset}
.status-panel::before{content:"";position:absolute;left:0;top:0;bottom:0;width:4px;background:var(--status-panel-strip,#6d6f76)}
.status-panel.full{grid-column:1/-1}
.status-panel.flow{--status-panel-strip:#4f8a5a;border-color:#2f4734;background:linear-gradient(180deg,#0f1510,#090d09)}
.status-panel.safety{--status-panel-strip:#b24a4a;border-color:#4c3030;background:linear-gradient(180deg,#171012,#0d0a0b)}
.status-panel.hardware{--status-panel-strip:#4d85ad;border-color:#2a3f50;background:linear-gradient(180deg,#0f1011,#070809)}
.status-panel.tune{--status-panel-strip:#d08a46;border-color:#5a4028;background:linear-gradient(180deg,#17140f,#0d0b09)}
.status-panel.diag{--status-panel-strip:#4aa7b0;border-color:#2f4f55;background:linear-gradient(180deg,#0f1011,#070809)}
.status-panel.system{--status-panel-strip:#6d7682;border-color:#3a4049;background:linear-gradient(180deg,#111316,#090b0d)}
.status-panel.aux{--status-panel-strip:#8b63d9;border-color:#47346c;background:linear-gradient(180deg,#14101a,#0b0910)}
.status-panel.status-slot-8{--status-panel-strip:#d4873b;border-color:#5b3b24;background:linear-gradient(180deg,#17120e,#0d0a08)}
.status-head{display:flex;align-items:flex-start;gap:10px;margin-bottom:8px;padding-left:6px}
.status-copy{display:flex;flex-direction:column;gap:2px;max-width:360px}
.status-title{font-size:13px;font-weight:900;letter-spacing:.3px}
.status-help{font-size:11px;color:var(--dim)}
.status-help-spacer{visibility:hidden;user-select:none}
.status-grid{display:grid;grid-template-columns:1fr;gap:8px;align-content:start}
.status-grid.compact{grid-template-columns:repeat(auto-fit,minmax(220px,1fr))}
.status-item{position:relative;overflow:hidden;display:flex;align-items:center;justify-content:space-between;gap:10px;background:#0b0d10;border:1px solid var(--border);border-radius:10px;padding:6px 8px 6px 12px}
.status-item::before{content:"";position:absolute;left:0;top:0;bottom:0;width:4px;background:var(--status-strip,#4a5564)}
.status-item.flow{--status-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.status-item.safety{--status-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.status-item.diag{--status-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.status-item.system{--status-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.status-item.full{grid-column:1/-1}
.status-k{color:var(--dim);font-size:12px}
.status-v{font-weight:800;font-size:12px}
.card{background:linear-gradient(180deg,var(--panel),var(--panel2));border:1px solid var(--border);border-radius:14px;padding:14px;margin:10px 0}
.card{position:relative}
.card.collapsed > *{display:none}
.card.collapsed > .h1{display:block}
.card.collapsed::before{display:none}
.row{display:flex;flex-wrap:wrap;gap:10px;align-items:flex-end}
.settings-intro{display:flex;flex-wrap:wrap;gap:8px;margin-top:8px}
.settings-intro.test-pill-row{flex-wrap:nowrap;overflow-x:auto;padding-bottom:0;scrollbar-width:none;-ms-overflow-style:none}
.settings-intro.test-pill-row::-webkit-scrollbar{display:none}
.settings-intro.test-pill-row .settings-pill{flex:0 0 auto;white-space:nowrap}
.settings-pill{display:inline-flex;align-items:center;gap:6px;padding:4px 10px;border-radius:999px;border:1px solid var(--border);font-size:11px;font-weight:800;letter-spacing:.2px;background:#0b0d10;color:var(--dim)}
.settings-pill.safety{border-color:#7a3a3a;color:#ffd6d6;background:#170f10}
.settings-pill.flow{border-color:#37523d;color:#c9f5cf;background:#0f1410}
.settings-pill.hardware{border-color:#35546a;color:#cde8ff;background:#0d1217}
.settings-pill.tune{border-color:#8b5a2b;color:#ffe0bf;background:#17120d}
.settings-pill.diag{border-color:#2f6e73;color:#c7f4f8;background:#0b1416}
.settings-pill.system{border-color:#545d68;color:#d8dde4;background:#101317}
.settings-pill.aux{border-color:#5a4590;color:#e6dbff;background:#120f18}
.settings-pill.status-slot-8{border-color:#8a5a2e;color:#ffe9d2;background:#17100b}
.settings-layout{display:grid;gap:12px;margin-top:10px}
.settings-group{position:relative;overflow:hidden;border:1px solid var(--border);border-radius:12px;padding:12px;background:#0b0d10;box-shadow:0 0 0 1px rgba(255,255,255,0.02) inset}
.settings-group::before{content:"";position:absolute;left:0;top:0;bottom:0;width:4px;background:var(--group-strip,#4a5564)}
.settings-group.safety{--group-strip:#b24a4a;border-color:#4c3030;background:linear-gradient(180deg,#171012,#0d0a0b)}
.settings-group.flow{--group-strip:#4f8a5a;border-color:#2f4734;background:linear-gradient(180deg,#0f1510,#090d09)}
.settings-group.hardware{--group-strip:#4d85ad;border-color:#2a3f50;background:linear-gradient(180deg,#0d1418,#090d10)}
.settings-group.tune{--group-strip:#d08a46;border-color:#5a4028;background:linear-gradient(180deg,#17140f,#0d0b09)}
.settings-group.diag{--group-strip:#4aa7b0;border-color:#2f4f55;background:linear-gradient(180deg,#0d1719,#091011)}
.settings-group.system{--group-strip:#6d7682;border-color:#3a4049;background:linear-gradient(180deg,#111316,#090b0d)}
.settings-head{display:flex;align-items:flex-start;justify-content:space-between;gap:10px;flex-wrap:wrap;margin-bottom:8px;padding-left:6px}
.settings-step{font-size:10px;color:var(--dim);font-weight:800;letter-spacing:.9px;text-transform:uppercase}
.settings-title{font-size:13px;font-weight:900;letter-spacing:.3px}
.settings-help{font-size:11px;color:var(--dim);max-width:380px}
.settings-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:10px}
.settings-field{min-width:0}
.settings-group label{min-height:0;margin:0 0 4px}
.settings-group .sub{line-height:1.25}
@media(min-width:930px){.settings-layout{grid-template-columns:repeat(2,minmax(0,1fr))}.settings-group.full{grid-column:1/-1}}
.cal-layout{display:grid;gap:12px;margin-top:10px}
.cal-group{position:relative;overflow:hidden;border:1px solid var(--border);border-radius:12px;padding:12px;background:#0b0d10;box-shadow:0 0 0 1px rgba(255,255,255,0.02) inset}
.cal-group::before{content:"";position:absolute;left:0;top:0;bottom:0;width:4px;background:var(--cal-strip,#4a5564)}
.cal-group.flow{--cal-strip:#4f8a5a;border-color:#2f4734;background:linear-gradient(180deg,#0f1510,#090d09)}
.cal-group.hardware{--cal-strip:#4d85ad;border-color:#2a3f50;background:linear-gradient(180deg,#0d1418,#090d10)}
.cal-group.safety{--cal-strip:#b24a4a;border-color:#4c3030;background:linear-gradient(180deg,#171012,#0d0a0b)}
.cal-group.tune{--cal-strip:#d08a46;border-color:#5a4028;background:linear-gradient(180deg,#17140f,#0d0b09)}
.cal-head{display:flex;align-items:flex-start;justify-content:space-between;gap:10px;flex-wrap:wrap;margin-bottom:8px;padding-left:6px}
.cal-step{font-size:10px;color:var(--dim);font-weight:800;letter-spacing:.9px;text-transform:uppercase}
.cal-title{font-size:13px;font-weight:900;letter-spacing:.3px}
.cal-help{font-size:11px;color:var(--dim);max-width:420px}
.cal-group .row{margin-top:8px}
.cal-group .row:first-of-type{margin-top:0}
.cal-group .row > div{min-width:0}
.cal-group input + input{margin-top:8px}
.adc-cal-wrap{
  margin-top:8px;
  border:1px solid var(--border);
  border-radius:10px;
  overflow:auto;
  background:
    linear-gradient(180deg, rgba(255,255,255,0.03), rgba(255,255,255,0.008)),
    linear-gradient(180deg, rgba(9,10,11,0.96), rgba(3,4,5,0.94));
}
.adc-cal-table{width:100%;border-collapse:collapse;min-width:780px}
.adc-cal-table th,.adc-cal-table td{border-bottom:1px solid var(--border);padding:6px 8px;text-align:left;font-size:12px}
.adc-cal-table th{
  color:var(--dim);
  font-weight:800;
  background:
    linear-gradient(180deg, rgba(255,255,255,0.04), rgba(255,255,255,0.01)),
    linear-gradient(180deg, rgba(10,11,12,0.96), rgba(3,4,5,0.94));
}
.adc-cal-table td{
  background:
    linear-gradient(180deg, rgba(255,255,255,0.025), rgba(255,255,255,0.006)),
    linear-gradient(180deg, rgba(8,9,10,0.95), rgba(2,3,4,0.93));
}
.adc-cal-table tbody tr:nth-child(even) td{
  background:
    linear-gradient(180deg, rgba(255,255,255,0.018), rgba(255,255,255,0.004)),
    linear-gradient(180deg, rgba(6,7,8,0.95), rgba(1,2,3,0.93));
}
.adc-cal-table tr:last-child td{border-bottom:none}
.adc-cal-table input{padding:7px 8px;border-radius:8px}
.flow-test-table{min-width:0;width:100%;table-layout:fixed}
.flow-test-table th,.flow-test-table td{min-width:0;overflow-wrap:anywhere}
.flow-test-table input{min-width:0;width:100%;box-sizing:border-box}
.flow-test-table td:first-child{white-space:nowrap;font-weight:800}
.flow-test-table td small{font-size:10px}
@media (max-width:900px){
  .flow-test-table{min-width:0;width:100%;table-layout:auto}
  .flow-test-table thead{display:none}
  .flow-test-table,.flow-test-table tbody,.flow-test-table tr,.flow-test-table td{display:block;width:100%}
  .flow-test-table tr{margin-bottom:10px;border:1px solid var(--border);border-radius:10px;overflow:hidden}
  .flow-test-table td{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:8px;align-items:center;padding:7px 8px;box-sizing:border-box}
  .flow-test-table td::before{content:attr(data-label);font-size:11px;color:var(--dim);font-weight:800}
  .flow-test-table td:first-child{display:block;white-space:nowrap}
  .flow-test-table td:first-child::before{display:none}
  .flow-test-table td > input,.flow-test-table td > span,.flow-test-table td > small{width:100%;min-width:0}
}
.flow-test-number{font-variant-numeric:tabular-nums;white-space:nowrap}
.cal-table-title{margin-top:28px;margin-bottom:6px;font-size:13px;font-weight:900;letter-spacing:.3px;color:#c9d4cf;line-height:1.3}
.curve-layout{display:grid;gap:12px;margin-top:10px}
.curve-group{position:relative;overflow:hidden;border:1px solid var(--border);border-radius:12px;padding:12px;background:#0b0d10;box-shadow:0 0 0 1px rgba(255,255,255,0.02) inset}
.curve-group::before{content:"";position:absolute;left:0;top:0;bottom:0;width:4px;background:var(--curve-strip,#4a5564)}
.curve-group.hardware{--curve-strip:#4d85ad;border-color:#2a3f50;background:linear-gradient(180deg,#0d1418,#090d10)}
.curve-group.flow{--curve-strip:#4f8a5a;border-color:#2f4734;background:linear-gradient(180deg,#0f1510,#090d09)}
.curve-group.safety{--curve-strip:#b24a4a;border-color:#4c3030;background:linear-gradient(180deg,#171012,#0d0a0b)}
.curve-head{display:flex;align-items:flex-start;justify-content:space-between;gap:10px;flex-wrap:wrap;margin-bottom:8px;padding-left:6px}
.curve-step{font-size:10px;color:var(--dim);font-weight:800;letter-spacing:.9px;text-transform:uppercase}
.curve-title{font-size:13px;font-weight:900;letter-spacing:.3px}
.curve-help{font-size:11px;color:var(--dim);max-width:420px}
.curve-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:10px}
.curve-field{min-width:0}
.curve-field-note{display:block;min-height:18px;margin:0 0 6px;color:var(--dim);line-height:1.35}
.curve-field-spacer{visibility:hidden;user-select:none}
.curve-inline-metric{margin-top:6px;color:#a8b7b0;font-size:12px;line-height:1.35;font-variant-numeric:tabular-nums}
.curve-group label{display:block;min-height:0;margin:0 0 4px}
.curve-group .sub{line-height:1.25}
.curve-group .row{margin-top:8px}
.test-layout{display:grid;gap:12px;margin-top:10px}
.test-group{position:relative;overflow:hidden;border:1px solid var(--border);border-radius:12px;padding:12px;background:#0b0d10;box-shadow:0 0 0 1px rgba(255,255,255,0.02) inset}
.test-group::before{content:"";position:absolute;left:0;top:0;bottom:0;width:4px;background:var(--test-strip,#4a5564)}
.test-group.flow{--test-strip:#4f8a5a;border-color:#2f4734;background:linear-gradient(180deg,#0f1510,#090d09)}
.test-group.hardware{--test-strip:#4d85ad;border-color:#2a3f50;background:linear-gradient(180deg,#0d1418,#090d10)}
.test-group.safety{--test-strip:#b24a4a;border-color:#4c3030;background:linear-gradient(180deg,#171012,#0d0a0b)}
.test-group.tune{--test-strip:#d08a46;border-color:#5a4028;background:linear-gradient(180deg,#17140f,#0d0b09)}
.test-group.diag{--test-strip:#4aa7b0;border-color:#2f4f55;background:linear-gradient(180deg,#0d1719,#091011)}
.test-group.system{--test-strip:#6d7682;border-color:#3a4049;background:linear-gradient(180deg,#111316,#090b0d)}
.test-head{display:flex;align-items:flex-start;justify-content:space-between;gap:10px;flex-wrap:wrap;margin-bottom:8px;padding-left:6px}
.test-step{font-size:10px;color:var(--dim);font-weight:800;letter-spacing:.9px;text-transform:uppercase}
.test-title{font-size:13px;font-weight:900;letter-spacing:.3px}
.test-help{font-size:11px;color:var(--dim);max-width:420px}
.test-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:10px}
.test-field{min-width:0;display:flex;flex-direction:column;justify-content:flex-end}
.test-stack{display:grid;gap:10px}
.test-subhead{margin:4px 4px 0;font-size:11px;font-weight:800;letter-spacing:.08em;text-transform:uppercase;color:#9fb9ad}
.force-row{display:grid;grid-template-columns:minmax(0,1.2fr) minmax(260px,1fr);gap:10px;align-items:end;padding:10px 12px;border:1px solid var(--border);border-radius:12px;background:linear-gradient(180deg,rgba(255,255,255,0.025),rgba(255,255,255,0.006)),linear-gradient(180deg,#0d0f10,#050607)}
.force-row.active{border-color:#466e4f;box-shadow:0 0 0 1px rgba(79,138,90,0.45) inset}
.force-row.pending{border-color:#6f5d2f;box-shadow:0 0 0 1px rgba(208,138,70,0.40) inset}
.force-copy{min-width:0}
.force-label{font-size:12px;font-weight:800;color:var(--text);line-height:1.3}
.force-help{margin-top:3px;color:var(--dim);font-size:11px;line-height:1.35}
.force-controls{display:grid;grid-template-columns:120px minmax(0,1fr);gap:8px}
.force-controls.single{grid-template-columns:1fr}
.force-value[disabled]{opacity:.45;cursor:not-allowed}
@media(max-width:760px){.force-row{grid-template-columns:1fr}.force-controls{grid-template-columns:1fr}}
.test-group label{min-height:38px;margin:0 0 4px}
.test-group .sub{line-height:1.25}
.kv{flex:1 1 180px;background:#0b0d10;border:1px solid var(--border);border-radius:12px;padding:10px}
.kv .k{color:var(--dim);font-size:12px}
.kv .v{font-size:18px;font-weight:800;margin-top:4px}
.live-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px}
.live-grid-main{display:flex;flex-wrap:wrap;gap:10px}
.live-grid-main .kv.live-kv{flex:1 1 calc(25% - 10px);min-width:170px}
.live-grid-main .kv.live-fault{flex:1 1 100%;min-width:100%}
.live-panel{position:relative;overflow:hidden;border:1px solid rgba(255,255,255,0.11);border-radius:18px;padding:12px;background:linear-gradient(180deg,rgba(10,11,12,0.90),rgba(4,5,6,0.86));box-shadow:inset 0 1px 0 rgba(255,255,255,0.04)}
.live-panel::before{content:"";position:absolute;left:0;top:0;bottom:0;width:3px;background:var(--live-panel-strip,#4a5564)}
.live-panel.gauges{--live-panel-strip:var(--bright-green);border-color:rgba(var(--olive-rgb),0.36);background:radial-gradient(circle at 100% 0%, rgba(var(--lime-rgb),0.16), rgba(var(--lime-rgb),0) 34%),linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90))}
.live-head{display:flex;align-items:flex-start;justify-content:space-between;gap:10px;flex-wrap:wrap;margin-bottom:10px;padding-left:8px}
.live-title{font-size:14px;font-weight:800;letter-spacing:-0.015em}
.live-help{font-size:11px;color:var(--dim);line-height:1.45;max-width:420px}
.cal-gauge-row{
  margin-top:8px;
  padding:0;
  border:0;
  border-radius:0;
  background:none;
  box-shadow:none;
  overflow:visible;
  position:static;
}
.cal-gauge-row::before{
  display:none;
}
.cal-gauge-row.single{grid-template-columns:1fr}
.cal-gauge-row.dual{grid-template-columns:repeat(2,minmax(170px,1fr))}
.kv.live-kv{position:relative;overflow:hidden;padding-left:12px}
.kv.live-kv::before{display:none}
.kv.live-map{--live-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.kv.live-spray{--live-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.kv.live-line{--live-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.kv.live-dp{--live-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.kv.live-fault{--live-strip:#6d6f76;border-color:#343841;background:linear-gradient(180deg,#0d0f10,#050607)}
.hr{height:1px;background:var(--border);margin:12px 0}
label{display:block;color:var(--dim);font-size:12px;margin:10px 0 4px;min-height:30px}
input,select{width:100%;padding:10px 10px;border-radius:10px;border:1px solid var(--border);background:#0b0d10;color:var(--text);outline:none}
small{display:block;color:var(--dim);margin-top:4px;line-height:1.2}
summary{cursor:pointer}
details summary{list-style:none}
details summary::-webkit-details-marker{display:none}
details summary{display:inline-flex;align-items:center;gap:8px;padding:8px 12px;border:1px solid var(--border);border-radius:999px;background:#0b0d10;color:var(--dim);font-weight:800;font-size:12px}
details[open] summary{color:var(--accent2);border-color:var(--accent)}
details summary::after{content:"-";font-size:10px;color:var(--dim)}
details[open] summary::after{content:"-";color:var(--accent2)}
.cal-slider{width:100%;padding:0;height:30px;accent-color:var(--accent2);cursor:pointer}
.cal-slider::-webkit-slider-runnable-track{height:8px;border-radius:999px;background:#1b2430;border:1px solid #2c3748}
.cal-slider::-webkit-slider-thumb{-webkit-appearance:none;appearance:none;width:20px;height:20px;border-radius:50%;background:var(--accent2);border:2px solid #0b0d10;box-shadow:0 0 0 1px #0b0d10;margin-top:-7px}
.cal-slider::-moz-range-track{height:8px;border-radius:999px;background:#1b2430;border:1px solid #2c3748}
.cal-slider::-moz-range-thumb{width:20px;height:20px;border-radius:50%;background:var(--accent2);border:2px solid #0b0d10;box-shadow:0 0 0 1px #0b0d10}
.cal-slider-scale{position:relative;height:12px;margin-top:2px}
.cal-slider-scale::before{content:"";position:absolute;left:0;right:0;top:5px;height:2px;background:#273243}
.cal-slider-scale .tick{position:absolute;top:1px;width:2px;height:10px;background:#5f6f85;transform:translateX(-1px)}
.cal-slider-labels{display:flex;justify-content:space-between;gap:8px;color:var(--dim);font-size:11px;font-weight:700;letter-spacing:.2px}
.btns{display:flex;gap:10px;flex-wrap:wrap;margin-top:10px}
button{border:1px solid var(--border);background:#0b0d10;color:var(--text);padding:10px 12px;border-radius:12px;font-weight:800;cursor:pointer}
button.primary{border-color:var(--accent);box-shadow:0 0 0 1px var(--accent) inset;background:#07140d}
.btn-success{border-color:#00c853;background:#0b140e;color:#e6ffe9;box-shadow:0 0 0 1px #00c853 inset;border-radius:14px}
.btn-danger{border-color:#ff5252;background:#1a0b0b;color:#ffeaea;box-shadow:0 0 0 1px #ff5252 inset;border-radius:14px}
.btn-info{border-color:#42a5f5;background:#0d1a29;color:#e8f3ff;box-shadow:0 0 0 1px #42a5f5 inset,0 0 6px rgba(66,165,245,0.45);border-radius:14px}
.btn-warn{border-color:var(--warn);background:#1b1405;color:#fff3d6;box-shadow:0 0 0 1px var(--warn) inset;border-radius:14px}
.ghost{border-color:var(--border);color:var(--dim);box-shadow:none}
.btn-latch{min-width:0;padding:9px 11px;border-radius:10px;font-size:12px;letter-spacing:.1px}
.btn-danger.btn-latch{background:#0f1218;border-color:#2f3b4e;color:#d6e3f5;box-shadow:0 0 0 1px #2f3b4e inset}
.btn-danger.btn-latch.active{background:#2a1010;border-color:#ff5252;color:#ffeaea;box-shadow:0 0 0 1px #ff5252 inset}
.fault-controls{display:grid;gap:12px;margin-top:12px}
.fault-block{display:grid;gap:8px}
.fault-block-title{font-size:11px;font-weight:900;letter-spacing:.35px;color:#ccd6d1;text-transform:uppercase}
.fault-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(190px,1fr));gap:8px}
.badge{display:inline-block;padding:4px 8px;border-radius:999px;border:1px solid var(--border);font-size:12px;color:var(--dim)}
.badge.ok{border-color:var(--accent);color:var(--accent2)}
.badge.warn{border-color:var(--warn);color:var(--warn)}
.badge.bad{border-color:var(--danger);color:var(--danger)}
.net-pill{display:inline-flex;align-items:center;gap:8px;border:1px solid var(--border);border-radius:999px;padding:6px 10px;background:#0b0d10}
pre{white-space:pre-wrap;margin:0}
canvas{width:100%;height:240px;border:1px solid var(--border);border-radius:12px;background:#07090c}

canvas#curve{display:block;width:100%;height:360px;margin-bottom:12px;border:1px solid var(--border);border-radius:14px;background:linear-gradient(180deg,#090b0a,#020403);touch-action:none;}

:root{
  --bright-green:#89fa59;
  --bright-green-soft:#efffd2;
  --lime-rgb:137,250,89;
  --olive-green:#5c843c;
  --olive-rgb:137,250,89;
  --focus-accent:#89fa59;
  --bright-yellow:#ffbf1f;
  --bright-blue:#2596ff;
  --bright-red:#ff5a5f;
  --bright-cyan:#12d3ee;
  --glass-bg:rgba(8,11,16,0.78);
  --glass-panel:rgba(9,11,12,0.74);
  --glass-panel-strong:rgba(5,7,8,0.88);
  --glass-border:rgba(255,255,255,0.11);
  --glass-border-strong:rgba(255,255,255,0.18);
  --glass-highlight:rgba(255,255,255,0.09);
  --shadow-soft:0 14px 32px rgba(0,0,0,0.24);
  --shadow-deep:0 24px 60px rgba(0,0,0,0.40);
  --focus-ring:rgba(206,255,184,0.34);
}
*{-webkit-tap-highlight-color:transparent}
html{background:#030406}
body{
  min-height:100vh;
  overflow-x:hidden;
  line-height:1.45;
  text-rendering:optimizeLegibility;
  background:
    radial-gradient(circle at 18% 18%, rgba(var(--lime-rgb),0.12) 0%, rgba(var(--lime-rgb),0) 26%),
    radial-gradient(circle at 76% 12%, rgba(255,255,255,0.05) 0%, rgba(255,255,255,0) 24%),
    linear-gradient(145deg, rgba(255,255,255,0.04) 0%, rgba(255,255,255,0) 28%),
    linear-gradient(180deg, rgba(9,11,12,0.97) 0%, rgba(3,4,5,0.99) 48%, #010203 100%);
}
body::before,
body::after{
  content:"";
  position:fixed;
  pointer-events:none;
  z-index:0;
  inset:0;
}
body::before{
  background:url("/ui/background.webp?v=20260422b") center bottom / 100% auto no-repeat;
  opacity:.88;
  mix-blend-mode:normal;
  filter:saturate(96%) contrast(102%);
}
body::after{
  background:
    linear-gradient(112deg, rgba(255,255,255,0.08) 0%, rgba(255,255,255,0.015) 14%, rgba(255,255,255,0) 34%),
    radial-gradient(circle at 24% 76%, rgba(var(--lime-rgb),0.10) 0%, rgba(var(--lime-rgb),0) 24%),
    linear-gradient(180deg, rgba(5,7,10,0.00) 0%, rgba(5,7,10,0.16) 48%, rgba(2,3,4,0.68) 100%);
  opacity:.72;
}
::selection{background:rgba(var(--lime-rgb),0.26);color:#fff}
a{text-decoration:none}
a:hover{text-decoration:underline}
.wrap{
  position:relative;
  z-index:1;
  padding:24px 16px 18px;
}
.wrap::after{
  content:"";
  display:block;
  min-height:76vh;
  pointer-events:none;
}
@media (max-width: 720px){
  .wrap::after{min-height:62vh}
}
.top,
.card,
.status-panel,
.settings-group,
.cal-group,
.curve-group,
.test-group,
.kv,
.net-pill{
  backdrop-filter:blur(18px) saturate(150%);
  -webkit-backdrop-filter:blur(18px) saturate(150%);
}
.top{
  position:relative;
  width:min(100%, 1100px);
  margin:12px auto 18px;
  padding:12px 18px;
  border:1px solid rgba(176,255,213,0.10);
  border-radius:22px;
  background:
    radial-gradient(980px 340px at 100% 0%, rgba(var(--lime-rgb),0.12) 0%, rgba(var(--lime-rgb),0.035) 48%, rgba(var(--lime-rgb),0) 76%),
    linear-gradient(180deg, rgba(220,255,236,0.04), rgba(220,255,236,0.009)),
    linear-gradient(180deg, rgba(8,12,12,0.32), rgba(2,5,5,0.14));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.10), inset 0 -1px 0 rgba(255,255,255,0.015), 0 16px 34px rgba(0,0,0,0.15);
  backdrop-filter:blur(7px) saturate(128%);
  -webkit-backdrop-filter:blur(7px) saturate(128%);
}
.top::before{
  content:"";
  position:absolute;
  left:18px;
  right:18px;
  top:0;
  height:1px;
  background:linear-gradient(90deg, rgba(176,255,213,0), rgba(176,255,213,0.20), rgba(176,255,213,0));
}
.topbar{
  position:relative;
  display:flex;
  align-items:center;
  justify-content:flex-start;
  gap:18px;
  min-height:60px;
  width:100%;
  padding-right:112px;
}
.topbar-title{
  flex:1 1 auto;
  min-width:0;
}
.topbar-title-text{
  margin:0;
  color:#d4ddd8;
  font-size:clamp(24px, 4vw, 34px);
  font-weight:780;
  letter-spacing:-0.035em;
  line-height:1.02;
  text-wrap:balance;
}
.topbar-pill{
  position:absolute;
  right:0;
  top:50%;
  display:flex;
  align-items:center;
  justify-content:flex-end;
  transform:translateY(-50%);
}
.sr-only{
  position:absolute;
  width:1px;
  height:1px;
  padding:0;
  margin:-1px;
  overflow:hidden;
  clip:rect(0,0,0,0);
  white-space:nowrap;
  border:0;
}
.card{
  border:1px solid rgba(176,255,213,0.10);
  border-radius:22px;
  padding:16px 16px 14px;
  margin:12px 0;
  background:
    radial-gradient(980px 340px at 100% 0%, rgba(var(--lime-rgb),0.14) 0%, rgba(var(--lime-rgb),0.04) 46%, rgba(var(--lime-rgb),0) 74%),
    linear-gradient(180deg, rgba(220,255,236,0.045), rgba(220,255,236,0.010)),
    linear-gradient(180deg, rgba(8,10,10,0.54), rgba(2,4,4,0.26));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.10), inset 0 -1px 0 rgba(255,255,255,0.015), 0 16px 34px rgba(0,0,0,0.15);
  backdrop-filter:blur(7px) saturate(128%);
  -webkit-backdrop-filter:blur(7px) saturate(128%);
}
.card::before{
  content:"";
  position:absolute;
  left:18px;
  right:18px;
  top:0;
  height:1px;
  background:linear-gradient(90deg, rgba(176,255,213,0), rgba(176,255,213,0.20), rgba(176,255,213,0));
}
.card > .h1{
  display:flex;
  align-items:center;
  justify-content:space-between;
  gap:14px;
  padding:2px 0 10px;
  font-size:17px !important;
  font-weight:760;
  color:#909c97;
  letter-spacing:-0.02em;
  transition:color .18s ease;
}
.card > .h1::after{
  content:"";
  flex:0 0 auto;
  width:10px;
  height:10px;
  border-right:1.5px solid currentColor;
  border-bottom:1.5px solid currentColor;
  transform:rotate(45deg);
  opacity:.74;
  transition:transform .18s ease, opacity .18s ease;
}
.card:not(.collapsed) > .h1::after{transform:rotate(225deg) translate(-1px,-1px);opacity:1}
.card > .h1:hover{color:#c3cdc8}
.card.collapsed{
  background:
    radial-gradient(980px 340px at 100% 0%, rgba(var(--lime-rgb),0.12) 0%, rgba(var(--lime-rgb),0.035) 48%, rgba(var(--lime-rgb),0) 76%),
    linear-gradient(180deg, rgba(220,255,236,0.04), rgba(220,255,236,0.009)),
    linear-gradient(180deg, rgba(8,12,12,0.32), rgba(2,5,5,0.14));
  border-color:rgba(176,255,213,0.08);
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.09), 0 10px 22px rgba(0,0,0,0.12);
  backdrop-filter:blur(6px) saturate(122%);
  -webkit-backdrop-filter:blur(6px) saturate(122%);
}
.card.collapsed > .h1{
  display:flex;
  padding:2px 0;
}
.card.collapsed::before{display:block;opacity:.34}
.sub{line-height:1.5}
.row{gap:12px}
.status-layout,
.settings-layout,
.cal-layout,
.curve-layout,
.test-layout{
  gap:14px;
  margin-top:12px;
}
@media(min-width:900px){
  .status-layout > .status-panel:not(.full){
    min-height:296px;
  }
}
.status-panel,
.settings-group,
.cal-group,
.curve-group,
.test-group{
  --chip-fg:#dbe5df;
  --chip-bg:rgba(255,255,255,0.05);
  --chip-border:rgba(255,255,255,0.10);
  padding:14px;
  border:1px solid var(--glass-border);
  border-radius:18px;
  background:
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.12), inset 0 -1px 0 rgba(255,255,255,0.02), 0 16px 34px rgba(0,0,0,0.24);
}
.status-panel::before,
.settings-group::before,
.cal-group::before,
.curve-group::before,
.test-group::before{
  width:3px;
  opacity:1;
}
.status-panel.flow,
.settings-group.flow,
.curve-group.flow,
.cal-group.flow,
.test-group.flow,
.live-panel.gauges{
  --status-panel-strip:var(--bright-green);
  --group-strip:var(--bright-green);
  --cal-strip:var(--bright-green);
  --curve-strip:var(--bright-green);
  --test-strip:var(--bright-green);
  --fault-strip:var(--bright-green);
  --chip-fg:var(--bright-green-soft);
  --chip-bg:rgba(10,10,10,0.88);
  --chip-border:rgba(var(--lime-rgb),0.34);
  border-color:rgba(var(--lime-rgb),0.24);
  background:
    radial-gradient(circle at 100% 0%, rgba(var(--lime-rgb),0.16), rgba(var(--lime-rgb),0) 34%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
}
.status-panel.hardware,
.settings-group.hardware,
.curve-group.hardware,
.cal-group.hardware,
.test-group.hardware{
  --status-panel-strip:var(--bright-blue);
  --group-strip:var(--bright-blue);
  --cal-strip:var(--bright-blue);
  --curve-strip:var(--bright-blue);
  --test-strip:var(--bright-blue);
  --fault-strip:var(--bright-blue);
  --chip-fg:#e7f2ff;
  --chip-bg:rgba(10,10,10,0.88);
  --chip-border:rgba(37,150,255,0.24);
  border-color:rgba(37,150,255,0.18);
  background:
    radial-gradient(circle at 100% 0%, rgba(37,150,255,0.08), rgba(37,150,255,0) 34%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
}
.status-panel.safety,
.settings-group.safety,
.curve-group.safety,
.cal-group.safety,
.test-group.safety{
  --status-panel-strip:var(--bright-red);
  --group-strip:var(--bright-red);
  --cal-strip:var(--bright-red);
  --curve-strip:var(--bright-red);
  --test-strip:var(--bright-red);
  --fault-strip:var(--bright-red);
  --chip-fg:#fff0f1;
  --chip-bg:rgba(10,10,10,0.88);
  --chip-border:rgba(255,90,95,0.24);
  border-color:rgba(255,90,95,0.18);
  background:
    radial-gradient(circle at 100% 0%, rgba(255,90,95,0.09), rgba(255,90,95,0) 34%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
}
.status-panel.tune,
.settings-group.tune,
.cal-group.tune,
.test-group.tune{
  --status-panel-strip:var(--bright-yellow);
  --group-strip:var(--bright-yellow);
  --cal-strip:var(--bright-yellow);
  --test-strip:var(--bright-yellow);
  --chip-fg:#fff3cf;
  --chip-bg:rgba(10,10,10,0.88);
  --chip-border:rgba(255,191,31,0.24);
  border-color:rgba(255,191,31,0.20);
  background:
    radial-gradient(circle at 100% 0%, rgba(255,191,31,0.10), rgba(255,191,31,0) 34%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
}
.status-panel.diag,
.settings-group.diag,
.test-group.diag{
  --status-panel-strip:var(--bright-cyan);
  --group-strip:var(--bright-cyan);
  --test-strip:var(--bright-cyan);
  --chip-fg:#e7fcff;
  --chip-bg:rgba(10,10,10,0.88);
  --chip-border:rgba(18,211,238,0.24);
  border-color:rgba(18,211,238,0.18);
  background:
    radial-gradient(circle at 100% 0%, rgba(18,211,238,0.08), rgba(18,211,238,0) 34%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
}
.status-panel.system,
.settings-group.system,
.test-group.system{
  --status-panel-strip:#6d7682;
  --group-strip:#6d7682;
  --test-strip:#6d7682;
  --chip-fg:#e3e8ef;
  --chip-bg:rgba(10,10,10,0.88);
  --chip-border:rgba(109,118,130,0.26);
  border-color:rgba(109,118,130,0.20);
  background:
    radial-gradient(circle at 100% 0%, rgba(109,118,130,0.10), rgba(109,118,130,0) 34%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
}
.status-panel.aux,
.settings-group.aux,
.test-group.aux{
  --status-panel-strip:#8b63d9;
  --group-strip:#8b63d9;
  --test-strip:#8b63d9;
  --chip-fg:#efe4ff;
  --chip-bg:rgba(10,10,10,0.88);
  --chip-border:rgba(139,99,217,0.28);
  border-color:rgba(139,99,217,0.20);
  background:
    radial-gradient(circle at 100% 0%, rgba(139,99,217,0.11), rgba(139,99,217,0) 34%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
}
.status-panel.status-slot-8{
  --status-panel-strip:#ff9f43;
  --chip-fg:#fff0dc;
  --chip-bg:rgba(10,10,10,0.88);
  --chip-border:rgba(255,159,67,0.28);
  border-color:rgba(255,159,67,0.20);
  background:
    radial-gradient(circle at 100% 0%, rgba(255,159,67,0.11), rgba(255,159,67,0) 34%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(8,10,9,0.94), rgba(2,4,3,0.90));
}
.status-head,
.settings-head,
.cal-head,
.curve-head,
.test-head{
  margin-bottom:10px;
  padding-left:8px;
}
.status-title,
.settings-title,
.cal-title,
.curve-title,
.test-title{
  font-size:14px;
  font-weight:800;
  letter-spacing:-0.015em;
  color:#c2ccc7;
}
.status-help,
.settings-help,
.cal-help,
.curve-help,
.test-help{
  line-height:1.45;
}
.settings-step,
.cal-step,
.curve-step,
.test-step{
  color:#a9b6b0;
  letter-spacing:.12em;
}
.settings-pill{
  border-color:var(--glass-border);
  padding:6px 10px;
  background:rgba(255,255,255,0.04);
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.04);
}
.settings-pill.flow{
  border-color:rgba(var(--lime-rgb),0.44);
  color:var(--bright-green-soft);
  background:rgba(10,22,12,0.90);
}
.settings-pill.hardware{
  border-color:rgba(37,150,255,0.28);
  color:#e1f0ff;
  background:rgba(7,19,34,0.78);
}
.settings-pill.safety{
  border-color:rgba(255,90,95,0.28);
  color:#ffe4e5;
  background:rgba(35,9,13,0.78);
}
.settings-pill.tune{
  border-color:rgba(255,191,31,0.30);
  color:#ffeab7;
  background:rgba(37,25,4,0.78);
}
.settings-pill.diag{
  border-color:rgba(18,211,238,0.28);
  color:#defbff;
  background:rgba(5,24,29,0.78);
}
.settings-pill.system{
  border-color:rgba(109,118,130,0.30);
  color:#e3e8ef;
  background:rgba(14,17,21,0.82);
}
.settings-pill.aux{
  border-color:rgba(139,99,217,0.30);
  color:#efe4ff;
  background:rgba(18,13,26,0.82);
}
.settings-pill.status-slot-8{
  border-color:rgba(255,159,67,0.30);
  color:#fff0dc;
  background:rgba(37,18,4,0.82);
}
.status-grid{gap:10px}
.status-item{
  gap:12px;
  padding:10px 12px 10px 14px;
  border:1px solid rgba(255,255,255,0.11);
  border-radius:16px;
  background:
    linear-gradient(180deg, rgba(255,255,255,0.045), rgba(255,255,255,0.010)),
    linear-gradient(180deg, rgba(9,10,10,0.92), rgba(3,4,4,0.88));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.06), inset 0 -1px 0 rgba(255,255,255,0.015);
}
.status-item::before{
  width:3px;
  opacity:.88;
}
.status-panel.flow .status-item,
.status-item.flow{
  --status-strip:var(--bright-green);
  border-color:rgba(var(--lime-rgb),0.20);
}
.status-panel.hardware .status-item,
.status-item.hardware{
  --status-strip:var(--bright-blue);
  border-color:rgba(37,150,255,0.18);
}
.status-panel.system .status-item,
.status-item.system{
  --status-strip:#6d7682;
  border-color:rgba(109,118,130,0.18);
}
.status-panel.safety .status-item,
.status-item.safety{
  --status-strip:var(--bright-red);
  border-color:rgba(255,90,95,0.18);
}
.status-panel.tune .status-item,
.status-item.tune{
  --status-strip:var(--bright-yellow);
  border-color:rgba(255,191,31,0.18);
}
.status-panel.diag .status-item,
.status-item.diag{
  --status-strip:var(--bright-cyan);
  border-color:rgba(18,211,238,0.18);
}
.status-panel.aux .status-item,
.status-item.aux{
  --status-strip:#8b63d9;
  border-color:rgba(139,99,217,0.20);
}
.status-panel.status-slot-8 .status-item,
.status-item.status-slot-8{
  --status-strip:#ff9f43;
  border-color:rgba(255,159,67,0.20);
}
.status-k{
  color:#aebbb5;
  font-size:11px;
  font-weight:700;
  letter-spacing:.08em;
  text-transform:uppercase;
  line-height:1.3;
}
.status-v{
  display:flex;
  align-items:center;
  justify-content:flex-end;
  gap:6px;
  flex-wrap:wrap;
  text-align:right;
  color:#cfd8d3;
  font-weight:700;
  font-variant-numeric:tabular-nums;
}
.state-chip{
  display:inline-flex;
  align-items:center;
  justify-content:center;
  max-width:100%;
  min-height:28px;
  padding:0 12px;
  border-radius:999px;
  border:1px solid rgba(255,255,255,0.12);
  background:rgba(255,255,255,0.05);
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.08);
  font-size:11px;
  font-weight:800;
  letter-spacing:.08em;
  line-height:1.2;
  text-align:center;
  text-transform:uppercase;
  color:var(--chip-fg);
  background:var(--chip-bg);
  border-color:var(--chip-border);
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.10), 0 8px 18px rgba(0,0,0,0.18);
}
.state-chip.tone-neutral{color:#dbe5df;background:rgba(20,20,20,0.94);border-color:rgba(255,255,255,0.14)}
.state-chip.tone-ok{color:#e7ffef;background:rgba(14,20,14,0.95);border-color:rgba(34,227,123,0.44)}
.state-chip.tone-live{color:#f2fff6;background:rgba(13,24,14,0.96);border-color:rgba(34,227,123,0.54);box-shadow:inset 0 1px 0 rgba(255,255,255,0.08), 0 0 0 1px rgba(34,227,123,0.14), 0 8px 18px rgba(0,0,0,0.20)}
.state-chip.tone-warn{color:#ffe9b0;background:rgba(22,18,10,0.95);border-color:rgba(255,191,31,0.48)}
.state-chip.tone-bad{color:#ffdada;background:rgba(22,11,11,0.95);border-color:rgba(255,90,95,0.46)}
.state-chip.tone-info{color:#dff8ff;background:rgba(12,17,18,0.95);border-color:rgba(18,211,238,0.46)}
.tone-neutral{color:#dbe5df}
.tone-ok{color:#e7ffef}
.tone-live{color:#f2fff6}
.tone-warn{color:#ffe9b0}
.tone-bad{color:#ffdada}
.tone-info{color:#dff8ff}
.kv{
  border:1px solid rgba(255,255,255,0.11);
  border-radius:20px;
  padding:12px;
  background:
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.012)),
    linear-gradient(180deg, rgba(6,6,6,0.96), rgba(1,1,1,0.92));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.08), 0 14px 28px rgba(0,0,0,0.22);
}
.kv .k{
  color:#aebbb5;
  font-size:11px;
  font-weight:700;
  letter-spacing:.08em;
  text-transform:uppercase;
}
.kv .v{
  margin-top:6px;
  font-size:22px;
  font-weight:760;
  letter-spacing:-0.03em;
  line-height:1.25;
  font-variant-numeric:tabular-nums;
  word-break:break-word;
}
.kv.live-fault .v{font-size:18px;line-height:1.35}
.hr{background:rgba(255,255,255,0.08)}
label{
  color:#bcc8c3;
  font-size:12px;
  font-weight:700;
  letter-spacing:-0.01em;
  margin:10px 0 6px;
}
input,
select{
  padding:11px 12px;
  border-radius:16px;
  border:1px solid rgba(255,255,255,0.12);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.016)),
    linear-gradient(180deg, rgba(8,8,8,0.96), rgba(2,2,2,0.94));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.08), 0 0 0 1px rgba(255,255,255,0.01);
  color-scheme:dark;
  transition:border-color .18s ease, box-shadow .18s ease, background .18s ease, transform .18s ease;
  font-variant-numeric:tabular-nums;
}
select{
  appearance:none;
  -webkit-appearance:none;
  padding-right:36px;
  background:
    linear-gradient(45deg, transparent 50%, rgba(199,212,205,0.72) 50%),
    linear-gradient(135deg, rgba(199,212,205,0.72) 50%, transparent 50%),
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.016)),
    linear-gradient(180deg, rgba(8,8,8,0.96), rgba(2,2,2,0.94));
  background-position:
    calc(100% - 18px) calc(50% - 2px),
    calc(100% - 12px) calc(50% - 2px),
    0 0,
    0 0;
  background-size:6px 6px,6px 6px,100% 100%,100% 100%;
  background-repeat:no-repeat;
}
select option,
select optgroup{
  background:#07090a;
  color:var(--text);
}
input:hover,
select:hover{border-color:var(--glass-border-strong)}
input:focus,
select:focus{
  border-color:rgba(var(--lime-rgb),0.94);
  box-shadow:0 0 0 4px rgba(var(--lime-rgb),0.20), 0 0 0 1px rgba(var(--lime-rgb),0.42), inset 0 1px 0 rgba(255,255,255,0.06);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.075), rgba(255,255,255,0.025)),
    linear-gradient(180deg, rgba(9,9,9,0.97), rgba(2,2,2,0.95));
}
input[readonly]{opacity:.84}
small{line-height:1.4}
details summary{
  min-height:40px;
  padding:8px 14px;
  border:1px solid rgba(255,255,255,0.10);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.015)),
    linear-gradient(180deg, rgba(14,18,25,0.92), rgba(9,12,18,0.88));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.04);
}
details summary::after{
  content:"";
  width:8px;
  height:8px;
  border-right:1.5px solid currentColor;
  border-bottom:1.5px solid currentColor;
  transform:rotate(45deg) translateY(-1px);
  opacity:.62;
}
details[open] summary::after{transform:rotate(225deg) translate(-1px,-1px);opacity:1}
.btns{gap:12px;margin-top:12px}
button{
  min-height:42px;
  padding:10px 14px;
  border:1px solid rgba(255,255,255,0.12);
  border-radius:16px;
  background:
    linear-gradient(180deg, rgba(255,255,255,0.08), rgba(255,255,255,0.018)),
    linear-gradient(180deg, rgba(17,22,30,0.92), rgba(10,14,20,0.90));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.10), 0 12px 22px rgba(0,0,0,0.20);
  letter-spacing:-0.01em;
  transition:transform .16s ease, box-shadow .18s ease, border-color .18s ease, background .18s ease;
}
button:hover{
  transform:translateY(-1px);
  border-color:var(--glass-border-strong);
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.12), 0 16px 28px rgba(0,0,0,0.24);
}
button:active{transform:translateY(0) scale(0.99)}
button:focus-visible{
  outline:none;
  box-shadow:0 0 0 4px var(--focus-ring), inset 0 1px 0 rgba(255,255,255,0.10), 0 14px 26px rgba(0,0,0,0.22);
}
button.primary{
  border-color:rgba(var(--lime-rgb),0.46);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.08), rgba(255,255,255,0.02)),
    linear-gradient(180deg, rgba(24,54,16,0.92), rgba(8,18,6,0.92));
}
.btn-success{
  border-color:rgba(var(--lime-rgb),0.38);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.07), rgba(255,255,255,0.02)),
    linear-gradient(180deg, rgba(21,43,14,0.92), rgba(8,18,6,0.92));
}
.btn-danger{
  border-color:rgba(255,90,95,0.34);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.07), rgba(255,255,255,0.02)),
    linear-gradient(180deg, rgba(52,16,20,0.92), rgba(24,9,11,0.92));
}
.btn-info{
  border-color:rgba(37,150,255,0.34);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.07), rgba(255,255,255,0.02)),
    linear-gradient(180deg, rgba(12,33,58,0.92), rgba(8,18,31,0.92));
}
.btn-warn{
  border-color:rgba(255,191,31,0.36);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.07), rgba(255,255,255,0.02)),
    linear-gradient(180deg, rgba(58,39,8,0.92), rgba(24,17,5,0.92));
}
.ghost{color:#b7c4be}
.btn-latch{
  min-height:44px;
  padding:10px 12px;
  border-radius:13px;
  font-size:12px;
  line-height:1.3;
}
.btn-danger.btn-latch{
  border-color:rgba(255,255,255,0.11);
  border-radius:20px;
  background:
    linear-gradient(180deg, rgba(255,255,255,0.05), rgba(255,255,255,0.012)),
    linear-gradient(180deg, rgba(6,6,6,0.96), rgba(1,1,1,0.92));
  color:#dbe5df;
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.08), 0 14px 28px rgba(0,0,0,0.22);
}
.btn-danger.btn-latch.active{
  border-color:rgba(255,90,95,0.50);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.02)),
    linear-gradient(180deg, rgba(59,17,22,0.94), rgba(26,10,13,0.94));
  color:#fff1f1;
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.04), 0 0 0 1px rgba(255,90,95,0.08), 0 14px 26px rgba(0,0,0,0.24);
}
.fault-grid{gap:10px}
.monitor-bypass-grid{
  grid-template-columns:repeat(auto-fit,minmax(min(100%,260px),1fr));
  align-items:stretch;
}
.monitor-bypass-grid .test-subhead,
.monitor-bypass-grid .test-help{grid-column:1/-1}
.monitor-bypass-grid > button{
  width:100%;
  min-height:52px;
  height:52px;
  display:flex;
  align-items:center;
  justify-content:center;
  text-align:center;
}
.badge{
  display:inline-flex;
  align-items:center;
  justify-content:center;
  min-height:28px;
  padding:0 10px;
  border-radius:999px;
  border:1px solid rgba(255,255,255,0.11);
  background:rgba(255,255,255,0.05);
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.04);
  font-size:11px;
  font-weight:800;
  letter-spacing:.08em;
  text-transform:uppercase;
}
.badge.ok{border-color:rgba(var(--lime-rgb),0.40);color:var(--bright-green-soft)}
.badge.warn{border-color:rgba(255,191,31,0.40);color:#ffe9b0}
.badge.bad{border-color:rgba(255,90,95,0.40);color:#ffdada}
.net-pill{
  gap:10px;
  padding:8px 12px;
  border:1px solid rgba(var(--lime-rgb),0.20);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.02)),
    linear-gradient(180deg, rgba(10,11,12,0.88), rgba(4,5,6,0.84));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.04), 0 0 0 1px rgba(var(--lime-rgb),0.08);
}
canvas{
  border-color:rgba(255,255,255,0.12);
  border-radius:18px;
  background:
    radial-gradient(circle at top, rgba(39,66,27,0.24) 0%, rgba(8,10,11,0.98) 44%, #030405 100%);
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.05), 0 12px 26px rgba(0,0,0,0.24);
}
#hoverLine{
  margin-top:12px;
  padding:10px 12px;
  border-radius:15px;
  border:1px solid rgba(255,255,255,0.10);
  background:
    linear-gradient(180deg, rgba(255,255,255,0.06), rgba(255,255,255,0.02)),
    linear-gradient(180deg, rgba(17,22,30,0.88), rgba(11,15,21,0.84));
  box-shadow:inset 0 1px 0 rgba(255,255,255,0.04);
  font-variant-numeric:tabular-nums;
}
#curveTable{width:100%;margin-top:0;font-variant-numeric:tabular-nums}
#curveTable tbody tr:hover td{background:rgba(255,255,255,0.025)}
#curveTable tbody tr.active td{
  background:
    linear-gradient(180deg, rgba(var(--lime-rgb),0.40), rgba(var(--lime-rgb),0.20)),
    linear-gradient(180deg, rgba(8,8,8,0.95), rgba(2,2,2,0.91));
  color:#fbfffd
}
#curveTable tbody td{transition:none}
@media(max-width:720px){
  .wrap{padding:16px 12px 32px}
  .topbar{
    align-items:flex-start;
    flex-direction:column;
    padding-right:0;
  }
  .topbar-pill{
    position:static;
    justify-content:flex-start;
    transform:none;
  }
  .card{padding:14px}
  .status-item{
    align-items:flex-start;
    flex-direction:column;
  }
  .status-v{
    justify-content:flex-start;
    text-align:left;
  }
}
</style>
</head>
<body>
<div class="wrap">
  <div class="top">
    <div class="topbar">
      <div class="topbar-title">
        <h1 class="topbar-title-text">Water Methanol &amp; Trans-Brake Controller</h1>
      </div>
      <div class="topbar-pill">
        <span id="netLine" class="sr-only">...</span>
        <span class="badge net-pill" id="wsBadge">Disconnected</span>
      </div>
    </div>
  </div>

  <div class="card collapsed" data-title="Setup Quickstart">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Setup Quickstart</div>
    <div class="sub">Defaults: See each card below for the shipping values.</div>
    <div class="sub">
      1. Power up and connect to the controller Wi-Fi or your configured STA network.<br>
      2. Set MAP preset (or Linear/Offset + divider ratio) and verify idle MAP reads reasonable for your engine and altitude.<br>
      3. Set MAP and line-pressure sensor calibration; verify line pressure and nozzle differential pressure build correctly when spray is requested.<br>
      4. Set curve start/max and shape; verify Spray Command follows MAP in the curve preview.<br>
      5. Set target clamp, pressure fault threshold, pressure fault delay, target line pressure, and pressure-ready timeout.<br>
      6. Confirm the saved nozzle GPH and methanol percentage, then bench-check modelled flow against captured volume.<br>
      7. Use the manual fault buttons to test safety behavior.<br>
      8. Save, then power cycle to confirm settings persist.
    </div>
  </div>

  <div class="card collapsed" data-title="Status">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Status</div>
    <div class="sub">Live status values</div>
    <div class="sub">Green = OK or clear. Red = active problem. Amber = building or pending. Cyan = override or bypass. Neutral = inactive.</div>
    <div class="sub">Where shown, <b>state / GPIO# HIGH|LOW</b> means the requested controller state plus the raw ESP32 pin level. <b>PIN FAILURE</b> means the requested state was not present at that ESP32 pin; check the controller pin and driver path.</div>
    <div class="settings-intro">
      <span class="settings-pill flow">Outputs</span>
      <span class="settings-pill hardware">LED Outputs</span>
      <span class="settings-pill safety">Safety</span>
      <span class="settings-pill tune">Trans-Brake</span>
      <span class="settings-pill diag">Nozzle Differential Pressure</span>
      <span class="settings-pill system">Learned Data</span>
      <span class="settings-pill aux">System</span>
      <span class="settings-pill status-slot-8">Fault Tracking</span>
    </div>
    <div class="status-layout">
      <div class="status-panel full flow">
        <div class="status-head">
          <div class="status-copy">
            <div class="status-title">Outputs</div>
            <div class="status-help">Pump and solenoid command plus controller-pin state. This does not prove driver current, motor movement, or fluid flow.</div>
            <div class="status-help status-help-spacer" aria-hidden="true">&nbsp;</div>
          </div>
        </div>
        <div class="status-grid">
          <div class="status-item flow"><span class="status-k">Pump</span><span class="status-v" id="stPump">?</span></div>
          <div class="status-item flow"><span class="status-k">Solenoid</span><span class="status-v" id="stSolenoid">?</span></div>
        </div>
      </div>
      <div class="status-panel full hardware">
        <div class="status-head">
          <div class="status-copy">
            <div class="status-title">LED Outputs</div>
            <div class="status-help">All four indicator LEDs grouped together.</div>
            <div class="status-help status-help-spacer" aria-hidden="true">&nbsp;</div>
          </div>
        </div>
        <div class="status-grid">
          <div class="status-item hardware"><span class="status-k">Blue LED</span><span class="status-v" id="stBlueLed">?</span></div>
          <div class="status-item hardware"><span class="status-k">Yellow LED</span><span class="status-v" id="stYellowLed">?</span></div>
          <div class="status-item hardware"><span class="status-k">Red LED</span><span class="status-v" id="stRedLed">?</span></div>
          <div class="status-item hardware"><span class="status-k">Green LED</span><span class="status-v" id="stGreenLed">?</span></div>
        </div>
      </div>
      <div class="status-panel full safety">
        <div class="status-head">
          <div class="status-copy">
            <div class="status-title">Safety</div>
            <div class="status-help">Primary cut states, level fault state, and level switch input with controller-pin readback.</div>
          </div>
        </div>
        <div class="status-grid">
          <div class="status-item safety"><span class="status-k">Boost Cut</span><span class="status-v" id="stBoostCut">?</span></div>
          <div class="status-item safety"><span class="status-k">Timing Cut</span><span class="status-v" id="stTimingCut">?</span></div>
          <div class="status-item safety"><span class="status-k">Level</span><span class="status-v" id="stLevel">?</span></div>
          <div class="status-item safety"><span class="status-k">MAP Sensor Electrical Fault</span><span class="status-v" id="stMapSensorFault">?</span></div>
          <div class="status-item safety"><span class="status-k">Line-Pressure Sensor Electrical Fault</span><span class="status-v" id="stLineSensorFault">?</span></div>
          <div class="status-item safety"><span class="status-k">Pump Output Application Fault</span><span class="status-v" id="stPumpOutputFault">?</span></div>
          <div class="status-item safety"><span class="status-k">Trans-Brake Output Interlock</span><span class="status-v" id="stTbOutputInterlock">?</span></div>
        </div>
      </div>
      <div class="status-panel full tune">
        <div class="status-head">
          <div class="status-copy">
            <div class="status-title">Trans-Brake</div>
            <div class="status-help">Arming, inputs, armed brake aux state, and output state for the trans-brake path.</div>
          </div>
        </div>
        <div class="status-grid">
          <div class="status-item tune"><span class="status-k">Arm Switch Input</span><span class="status-v" id="stTbArmed">?</span></div>
          <div class="status-item tune"><span class="status-k">Mode Select Button Input</span><span class="status-v" id="stTbMode">?</span></div>
          <div class="status-item tune"><span class="status-k">Brake Button Input</span><span class="status-v" id="stTbBrake">?</span></div>
          <div class="status-item tune"><span class="status-k">Bump Button Input</span><span class="status-v" id="stTbBump">?</span></div>
          <div class="status-item tune"><span class="status-k">Trans-Brake Mode</span><span class="status-v" id="stTbModeStatus">?</span></div>
          <div class="status-item tune"><span class="status-k">Trans-Brake Auxiliary Relay Output (2-Step Trigger)</span><span class="status-v" id="stTbBrakeAux">?</span></div>
          <div class="status-item tune"><span class="status-k">Trans-Brake Solenoid Output</span><span class="status-v" id="stTbOutput">?</span></div>
        </div>
      </div>
      <div class="status-panel full diag">
        <div class="status-head">
          <div class="status-copy">
            <div class="status-title">Nozzle Differential Pressure</div>
            <div class="status-help">Pressure readiness plus differential-pressure fault, state, and timing detail.</div>
          </div>
        </div>
        <div class="status-grid">
          <div class="status-item diag"><span class="status-k">Automatic Spray State</span><span class="status-v" id="stAutomaticSprayState">IDLE</span></div>
          <div class="status-item diag"><span class="status-k">Spray Ready</span><span class="status-v" id="stPressureReady">?</span></div>
          <div class="status-item diag"><span class="status-k">Baro Capture</span><span class="status-v"><span id="stBaroCapture">?</span> <span class="status-k" style="margin-left:6px">valid</span> <span id="stBaroValid">?</span></span></div>
          <div class="status-item diag"><span class="status-k">Spray Response Fault</span><span class="status-v" id="stPressureReadyFault">CLEAR</span></div>
          <div class="status-item diag"><span class="status-k">Nozzle Delivery Fault</span><span class="status-v" id="stNozzlePressureFault">CLEAR</span></div>
          <div class="status-item diag"><span class="status-k">Nozzle Restriction Warning</span><span class="status-v" id="stNozzleRestriction">CLEAR</span></div>
          <div class="status-item diag"><span class="status-k">Nozzle Differential Pressure State Detail</span><span class="status-v" id="stNozzlePressureFaultType">NONE</span></div>
          <div class="status-item diag"><span class="status-k">Nozzle Differential Pressure Armed</span><span class="status-v" id="stNozzleMonitorArmed">NOT ARMED</span></div>
        </div>
      </div>
      <div class="status-panel full system">
        <div class="status-head">
          <div class="status-copy">
            <div class="status-title">Learned Data</div>
            <div class="status-help">Pump-duty learning is disabled during temporary relay operation. Saved motor-driver learning is retained.</div>
          </div>
        </div>
        <div class="status-grid">
          <div class="status-item system"><span class="status-k">Learned Pump Trims</span><span class="status-v" id="stPumpTrimLearning">DISABLED (RELAY)</span></div>
        </div>
      </div>
      <div class="status-panel full aux">
        <div class="status-head">
          <div class="status-copy">
            <div class="status-title">System</div>
            <div class="status-help">Network reachability summary only.</div>
          </div>
        </div>
        <div class="status-grid compact">
          <div class="status-item aux"><span class="status-k">Network</span><span class="status-v" id="stNetLine">?</span></div>
          <div class="status-item aux"><span class="status-k">Wi-Fi LED</span><span class="status-v" id="stWifiLed">?</span></div>
        </div>
      </div>
      <div class="status-panel full status-slot-8">
        <div class="status-head">
          <div class="status-copy">
            <div class="status-title">Fault Tracking</div>
            <div class="status-help">Persistent last fault plus the active fault right now.</div>
          </div>
        </div>
        <div class="status-grid">
          <div class="status-item status-slot-8"><span class="status-k">Fault History</span><span class="status-v" id="stReason">?</span></div>
          <div class="status-item status-slot-8"><span class="status-k">Current Fault Status</span><span class="status-v" id="stCurrentFault">?</span></div>
        </div>
      </div>
    </div>
  </div>

  <div class="card collapsed" data-title="Methanol Spray Live Data">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Methanol Spray Live Data</div>
    <div class="live-head" style="margin-top:8px">
      <div>
        <div class="live-title">Live Data Gauges</div>
      </div>
    </div>
      <div class="live-grid live-grid-main">
        <div class="kv live-kv live-map"><div class="k">MAP (kPa abs)</div><div class="v" id="mapKpa">0</div></div>
        <div class="kv live-kv live-map"><div class="k">MAP (psia)</div><div class="v" id="mapPsi">0.0</div></div>
        <div class="kv live-kv live-map"><div class="k">Baro (kPa abs)</div><div class="v" id="baroKpa">101.3</div></div>
        <div class="kv live-kv live-spray"><div class="k">Pump Relay</div><div class="v" id="pumpDutyPct">OFF</div></div>
        <div class="kv live-kv live-dp"><div class="k">Nozzle Differential Pressure (psi)</div><div class="v" id="nozzleDpPsi">0.0</div></div>
        <div class="kv live-kv live-map"><div class="k">Boost (psi)</div><div class="v" id="boostPsiKv">0.0</div></div>
        <div class="kv live-kv live-line"><div class="k">Line Pressure (psig)</div><div class="v" id="linePsi">0.0</div></div>
        <div class="kv live-kv live-fault"><div class="k">On-Board Diagnostics</div><div class="v" id="obdKv">OK</div></div>
      </div>
    <div class="btns" style="margin-top:6px">
      <button class="primary" onclick="saveCard('live')">Save</button>
      <button class="btn-info" onclick="loadCfg()">Refresh</button>
      <button class="btn-info" onclick="controllerReset()">Controller Reset</button>
    </div>
  </div>

  <div class="card collapsed" data-title="Methanol Spray Curve">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Methanol Spray Curve</div>
    <div class="sub">Defaults: Curve spans ~120-185 kPa and reaches 100%; Target Clamp 100%; 16 GPH Snow nozzle; 100% methanol by volume.</div>
    <div class="sub">Estimated flow starts at 180 psi nozzle differential pressure, then follows the live pressure measured during spraying. The curve percentage sets the request and minimum-flow requirement. Any active relay command supplies full pump power.</div>
    <div class="sub">10 points. The controller interpolates between points to compute <b>Spray Command %</b>. Below Curve Start, Spray Command is 0%. Use start/max to set X-axis range like AEM.</div>
    <div class="settings-intro">
      <span class="settings-pill flow">Curve Axis and Ceiling</span>
      <span class="settings-pill hardware">Curve Preview and Table</span>
    </div>
    <div class="curve-layout">
      <div class="curve-group flow">
        <div class="curve-head">
          <div>
            <div class="curve-step">Section 1</div>
            <div class="curve-title">Curve Axis and Ceiling</div>
          </div>
          <div class="curve-help">Set the start and max kilopascal range first. The curve auto-spreads with the current eased shape, then target clamp limits the requested percentage.</div>
        </div>
        <div class="curve-grid">
          <div class="curve-field">
            <label>Curve Start kPa</label>
            <small class="curve-field-note curve-field-spacer" aria-hidden="true">&nbsp;</small>
            <input id="curveStart" type="number" step="1">
          </div>
          <div class="curve-field">
            <label>Curve Max kPa</label>
            <small class="curve-field-note curve-field-spacer" aria-hidden="true">&nbsp;</small>
            <input id="curveMax" type="number" step="1">
          </div>
          <div class="curve-field">
            <label>Target Clamp (%)</label>
            <small class="curve-field-note">Limits the request and minimum-flow requirement; relay ON still gives full pump power.</small>
            <input id="targetClampPct" type="number" min="0" max="100" step="1">
            <div class="curve-inline-metric" id="targetClampPctFlow">...</div>
          </div>
        </div>
      </div>
      <div class="curve-group hardware">
        <div class="curve-head">
          <div>
            <div class="curve-step">Section 2</div>
            <div class="curve-title">Curve Preview and Table</div>
          </div>
          <div class="curve-help" id="curveModeHelp">Drag points on the graph or edit table values. The curve interpolation drives spray command from live MAP.</div>
        </div>
        <canvas id="curve"></canvas>
        <table id="curveTable" style="width:100%;border-collapse:collapse;font-size:12px">
          <thead><tr><th style="text-align:left;padding:6px;border-bottom:1px solid var(--border)">kPa</th><th id="curveValueHeader" style="text-align:left;padding:6px;border-bottom:1px solid var(--border)">Target %</th><th id="curveFlowHeader" style="text-align:left;padding:6px;border-bottom:1px solid var(--border)">Estimated Flow (GPH)</th></tr></thead>
          <tbody></tbody>
        </table>
      </div>
    </div>
    <div class="row" style="margin-top:14px">
      <div class="kv"><div class="k">Current MAP</div><div class="v"><span id="mapKpa2">0</span> kPa</div></div>
      <div class="kv"><div class="k" id="curvePctLabel">Curve Target @ MAP</div><div class="v"><span id="curvePct">0</span> %</div></div>
      <div class="kv"><div class="k" id="curveClampLabel">Target Clamp (max)</div><div class="v"><span id="clampPct">0</span><span id="clampPctUnit"> %</span></div></div>
    </div>
    <div class="btns">
      <button class="primary" onclick="saveCard('curve')">Save</button>
      <button class="btn-info" onclick="loadCfg()">Refresh</button>
    </div>
  </div>

  <div class="card collapsed" data-title="Methanol Spray Settings">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Methanol Spray Settings</div>
    <div class="sub">Defaults: 16 GPH nozzle; 100% methanol by volume; binary active-HIGH pump relay on GPIO26; spray response timeout 3000 ms; delivery fault delay 3000 ms; monitor arm 5%; settle 500 ms; timing-cut duration 4000 ms.</div>
    <div class="sub">New setup shortcut: apply Default Settings, then review MAP and line-pressure sensor calibration and hit Save.</div>
    <div class="sub">Tune in this order: low level fault inputs, nozzle differential pressure fault settings, pressure-ready fault settings, flow model, then signal and diagnostics.</div>
    <div class="settings-intro">
      <span class="settings-pill flow">Low Level Fault Inputs</span>
      <span class="settings-pill hardware">Nozzle Delivery Fault Settings</span>
      <span class="settings-pill safety">Spray Response Fault Settings</span>
      <span class="settings-pill tune">Flow and Spray Model Settings</span>
      <span class="settings-pill diag">Serial Monitor Settings</span>
    </div>
    <div class="settings-layout">
      <div class="settings-group flow full">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 1</div>
            <div class="settings-title">Low Level Fault Inputs</div>
          </div>
          <div class="settings-help">This section controls low-level input filtering before low-level safety behavior is applied.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Level Debounce (ms)</label>
            <input id="lvlDebounce" type="number" min="0" step="1">
            <small>Level switch state must remain stable for this long before the controller accepts the change.</small>
          </div>
        </div>
      </div>

      <div class="settings-group hardware">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 2</div>
            <div class="settings-title">Nozzle Delivery Fault Settings</div>
          </div>
          <div class="settings-help">This section controls nozzle differential pressure fault thresholds, arming behavior, recovery behavior, and timing-cut handling.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Relative Delivery Checks</label>
            <div class="curve-inline-metric">Fast: below 50% for 150 ms. Normal: below 90% for the saved delay.</div>
            <small>Both compare modelled nozzle flow with requested flow after spray-ready.</small>
          </div>
          <div class="settings-field">
            <label>Delivery Fault Delay (ms)</label>
            <input id="deliveryFaultMs" type="number" min="0" step="100">
            <small>Modelled nozzle flow must remain below 90% of requested flow for this long before the normal fault latches.</small>
          </div>
          <div class="settings-field">
            <label>Nozzle Monitor Arm Target (%)</label>
            <input id="nozzleMonitorArmTargetPct" type="number" min="0" step="0.5">
            <small>Monitoring starts once the percent flow target exceeds this value and pressure-ready has completed.</small>
          </div>
          <div class="settings-field">
            <label>Nozzle Monitor Settle Delay (ms)</label>
            <input id="nozzleMonitorSettleMs" type="number" min="0" step="10">
            <small>After arm conditions are true, differential-pressure monitoring waits this delay before fault timers can run.</small>
          </div>
          <div class="settings-field">
            <label>Timing Cut Auto-Clear (ms)</label>
            <input id="timingCutAutoMs" type="number" min="0" step="100">
            <small>Set to zero to disable auto-clear and require manual timing cut reset.</small>
          </div>
        </div>
      </div>

      <div class="settings-group safety">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 3</div>
            <div class="settings-title">Spray Response Fault Settings</div>
          </div>
          <div class="settings-help">This section controls pressure-ready targeting and timeout fault behavior before spray is allowed.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Spray-Enable Line Pressure (psi)</label>
            <input id="sprayEnableLineTargetPsi" type="number" min="0" max="1000" step="1">
            <small>Default 170 PSI: above the observed ~150 PSI retained pressure, but below the confirmed ~200 PSI full-pump capability. The Snow solenoid stays closed until this proof target is held. Use a lower target with a 100 or 150 PSI sensor preset.</small>
          </div>
          <div class="settings-field">
            <label>Spray Response Timeout (ms)</label>
            <input id="pressureReadyTimeoutMs" type="number" min="0" step="10">
            <small>Line pressure must reach the spray-enable target within this window or the response fault latches.</small>
          </div>
        </div>
      </div>

      <div class="settings-group tune">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 4</div>
            <div class="settings-title">Flow and Spray Model Settings</div>
          </div>
          <div class="settings-help">Set the nozzle water rating and methanol percentage. The temporary pump relay is fixed to binary active-HIGH control on GPIO26.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Nozzle Rating (GPH at 100 psi, water)</label>
            <input id="nozzleRatedGphAt100Psi" type="number" min="0.1" max="100" step="0.1" list="snowNozzleSizes">
            <datalist id="snowNozzleSizes"><option value="0.5"><option value="0.75"><option value="1"><option value="2"><option value="3"><option value="4"><option value="6"><option value="8"><option value="10"><option value="12"><option value="16"></datalist>
            <small>Snow nominal water size at 100 psi. For best accuracy, enter the catch-tested water-equivalent GPH of the complete open solenoid/filter/nozzle path.</small>
          </div>
          <div class="settings-field">
            <label>Methanol (% by volume)</label>
            <input id="methanolPctVol" type="number" min="0" max="100" step="1">
            <small>Component volumes before mixing. Default is 100%. Firmware converts volume fraction to mass fraction and applies the measured 20 C solution-density fit.</small>
          </div>
        </div>
      </div>

      <div class="settings-group diag">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 5</div>
            <div class="settings-title">Serial Monitor Settings</div>
          </div>
          <div class="settings-help">Basic sensor and state monitoring over USB at 115200 baud.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Serial Debug</label>
            <select id="serialDebug">
              <option value="1">Enabled</option>
              <option value="0">Disabled</option>
            </select>
            <small>Enable basic sensor/state lines and fault transitions. Normally disabled.</small>
          </div>
          <div class="settings-field">
            <label>Serial Status Period (ms)</label>
            <input id="serialPeriod" type="number" min="0" step="10">
            <small>How often recurring status lines are printed when serial debug is enabled. Set 0 to disable recurring status prints.</small>
          </div>
        </div>
      </div>
    </div>
  <div class="btns">
      <button class="btn-warn" onclick="applyDefaultSettings()">Apply Default Settings</button>
      <button class="primary" onclick="saveCard('settings')">Save</button>
      <button class="btn-info" onclick="loadCfg()">Refresh</button>
    </div>
  </div>

  <div class="card collapsed" data-title="Learned Data Resets">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Learned Data Resets</div>
    <div class="sub">Pump-duty learning and resets are disabled during temporary relay operation.</div>
    <div class="sub">Saved motor-driver trims are retained for a future return to PWM.</div>
    <div class="settings-intro">
      <span class="settings-pill flow">Learned Pump Trims</span>
    </div>
    <div class="settings-layout">
      <div class="settings-group flow">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 1</div>
            <div class="settings-title">Learned Pump Trims</div>
          </div>
          <div class="settings-help">No duty corrections are learned, applied, or saved while the pump uses a relay.</div>
        </div>
        <button class="btn-warn" id="btnResetPumpTrims" disabled title="Unavailable while the pump uses a relay" onclick="resetPumpTrims()">Pump Learning Disabled (Relay)</button>
      </div>
    </div>
    <div class="sub">Relay mode preserves the saved PWM learning table and sensor calibration.</div>
    <div class="btns">
      <button class="btn-info" onclick="loadCfg()">Refresh</button>
    </div>
  </div>

  <div class="card collapsed" data-title="Trans-Brake Settings">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Trans-Brake Settings</div>
    <div class="sub">Defaults: 20 Hz; 65% duty; 150 ms single-shot time; brake debounce 30 ms; ramp OFF; ramp time 30 ms; mode Single Shot; safety max 2000 ms.</div>
    <div class="sub">This card configures the trans-brake hold and bump path only. Arming is always required. The controller uses the external Arm and Mode inputs; Test Section forces can simulate them during bench testing.</div>
    <div class="settings-intro">
      <span class="settings-pill flow">Hardware Inputs</span>
      <span class="settings-pill hardware">Core Bump Settings</span>
      <span class="settings-pill safety">Ramp and Safety</span>
    </div>
    <div class="settings-layout">
      <div class="settings-group flow full">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 1</div>
            <div class="settings-title">Hardware Inputs</div>
          </div>
          <div class="settings-help">Brake interlock is mandatory. These settings only tune input handling; they do not bypass arming.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Brake Debounce (ms)</label>
            <input id="tbBrakeDebounceMs" type="number" min="0" step="1">
            <small>Brake input must stay stable this long before the trans-brake logic accepts the state change.</small>
          </div>
        </div>
      </div>
      <div class="settings-group hardware">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 2</div>
            <div class="settings-title">Core Bump Settings</div>
          </div>
          <div class="settings-help">Set the trans-brake bump frequency, duty, pulse time, and default mode.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Bump PWM Frequency (Hz)</label>
            <input id="tbPwmHz" type="number" min="1" step="1">
            <small>Higher values shorten each PWM cycle. Keep this in the proven bumpbox range.</small>
          </div>
          <div class="settings-field">
            <label>Bump PWM Duty (%)</label>
            <input id="tbDutyPct" type="number" min="0" max="100" step="1">
            <small>Higher duty makes the bump hit harder. Lower duty softens the bump.</small>
          </div>
          <div class="settings-field">
            <label>Bump Time (ms)</label>
            <input id="tbBumpTimeMs" type="number" min="1" step="1">
            <small>Single Shot mode uses this full pulse time once a bump starts.</small>
          </div>
          <div class="settings-field">
            <label>Default Mode</label>
            <select id="tbMode">
              <option value="0">Single Shot</option>
              <option value="1">Continuous</option>
            </select>
            <small>The external Mode input switches between these two modes. The Test Section can force the mode during bench testing.</small>
          </div>
        </div>
      </div>
      <div class="settings-group safety">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 3</div>
            <div class="settings-title">Ramp and Safety</div>
          </div>
          <div class="settings-help">Ramp softens the first hit. Safety Max prevents a long stuck bump from staying on.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Bump Ramp</label>
            <select id="tbRampEnabled">
              <option value="0">Off</option>
              <option value="1">On</option>
            </select>
            <small>Ramp fades duty from zero up to the target during the start of a bump.</small>
          </div>
          <div class="settings-field">
            <label>Bump Ramp Time (ms)</label>
            <input id="tbRampTimeMs" type="number" min="0" step="1">
            <small>Ramp duration used only when Ramp is enabled.</small>
          </div>
          <div class="settings-field">
            <label>Bump Safety Max (ms)</label>
            <input id="tbSafetyMaxOnMs" type="number" min="1" step="1">
            <small>Hard cap on trans-brake bump on-time in either mode.</small>
          </div>
        </div>
      </div>
    </div>
    <div class="btns">
      <button class="primary" onclick="saveCard('transbrake')">Save</button>
      <button class="btn-info" onclick="loadCfg()">Refresh</button>
    </div>
  </div>

  <div class="card collapsed" data-title="Sensor Calibration">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Sensor Calibration</div>
    <div class="sub">Defaults: MAP preset GM 3-bar (312.5 / -11.25); Line sensor 0-300 psi, 0.5-4.5 V (75.0 / -37.5); MAP/Line divider 0.66.</div>
    <div class="sub">Calibration order: choose sensor presets first, then verify custom sensor equations and divider ratios when needed.</div>
    <div class="settings-intro">
      <span class="settings-pill flow">Sensor Preset Selection</span>
      <span class="settings-pill hardware">Custom Voltage Divider Calibration</span>
      <span class="settings-pill safety">Custom Sensor Calibration</span>
      <span class="settings-pill tune">Flow Test</span>
    </div>
    <div class="cal-layout">
      <div class="cal-group flow">
        <div class="cal-head">
          <div>
            <div class="cal-step">Section 1</div>
            <div class="cal-title">Sensor Preset Selection</div>
          </div>
          <div class="cal-help">Start from known MAP and line-pressure sensor presets, then use custom values only if your sensor requires it.</div>
        </div>
        <div class="row">
          <div style="flex:1 1 260px">
            <label>MAP Preset</label>
            <select id="mapPreset" onchange="presetChange(this.value)">
              <option value="">Custom / Manual</option>
              <option value="200,-10.33">GM 2-bar - LNF/LHU Cobalt/HHR - 200 / -10.33</option>
              <option value="256,-3.2">GM 2.5-bar - 05-07 LS2/LS7 - 256 / -3.2</option>
              <option value="305,10.33">EFIsource 3-bar - Aftermarket - 305 / 10.33</option>
              <option value="312.5,-11.25" selected>GM 3-bar - LSA/LS9/TBSS - 312.5 / -11.25</option>
              <option value="350,-22">GM 3.5-bar - ZL1/CTS-V - 350 / -22</option>
              <option value="400,-20">GM 4-bar - LT4/Late Gen5 - 400 / -20</option>
            </select>
          </div>
          <div style="flex:1 1 260px">
            <label>Line Pressure Sensor Preset</label>
            <select id="linePreset" onchange="presetLine(this.value)">
              <option value="">Custom / Manual</option>
              <option value="0.5,0,4.5,100">Generic Stainless - 0-100 PSI (0.5-4.5 V)</option>
              <option value="0.5,0,4.5,130">GM Gen III LS Oil Pressure - 0-130 PSI (0.5-4.5 V)</option>
              <option value="0.5,0,4.5,150">Generic Stainless - 0-150 PSI (0.5-4.5 V)</option>
              <option value="0.5,0,4.5,200">Generic Stainless - 0-200 PSI (0.5-4.5 V)</option>
              <option value="0.5,0,4.5,300" selected>Generic Stainless - 0-300 PSI (0.5-4.5 V)</option>
              <option value="0.5,0,4.5,500">Generic Stainless - 0-500 PSI (0.5-4.5 V)</option>
              <option value="0.5,0,4.5,1000">Generic Stainless - 0-1000 PSI (0.5-4.5 V)</option>
            </select>
          </div>
        </div>
        <div class="sub">MAP preset ranges (kPa abs): 2-bar ~0-200 (~0-15 psig), 2.5-bar ~0-255 (~0-22 psig), 3-bar ~0-312 (~0-29 psig), 3.5-bar ~0-350 (~0-36 psig), 4-bar ~0-400 (~0-43 psig). Line presets use their stated 0.5-4.5 V endpoints; verify the installed sensor label before use.</div>
      </div>
      <div class="cal-group hardware">
        <div class="cal-head">
          <div>
            <div class="cal-step">Section 2</div>
            <div class="cal-title">Custom Voltage Divider Calibration</div>
          </div>
          <div class="cal-help">Set the actual MAP and line-pressure sensor divider ratios used by this controller wiring.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>MAP Divider Ratio</label>
            <input id="mapDivRatio" type="number" step="0.001">
            <small>ADC volts equals sensor volts multiplied by this ratio. Common harnesses are around 0.66.</small>
          </div>
          <div class="settings-field">
            <label>Line-Pressure Divider Ratio</label>
            <input id="lineDivRatio" type="number" step="0.001">
            <small>ADC volts equals sensor volts multiplied by this ratio. Common harnesses are around 0.66.</small>
          </div>
        </div>
        <div class="sub">Save these ratios with Sensor Calibration. A 0.66 ratio maps a 0.5-4.5 V sensor signal to approximately 0.33-2.97 V at the ESP32 ADC pin.</div>
      </div>
      <div class="cal-group safety">
        <div class="cal-head">
          <div>
            <div class="cal-step">Section 3</div>
            <div class="cal-title">Custom Sensor Calibration</div>
          </div>
          <div class="cal-help">MAP keeps span plus offset. Line pressure uses the sensor's four given-spec endpoints.</div>
        </div>
        <div class="sub">Fit and verify custom sensor calibration values here when the installed sensor is not covered by a preset.</div>
        <div class="sub">Use measured, stable voltages. A connected PSU with its output OFF is not a verified 0 V reference. Leave unmeasured rows blank; enter 0 only when actually measured. These tables use sensor-side volts: when testing directly at an ADC pin, divide the measured pin voltage by that sensor\'s divider ratio.</div>
        <div class="row">
          <div style="flex:1 1 260px">
            <label>MAP Span (kPa over 0-5V)</label>
            <input id="mapLin" type="number" step="0.001" value="312.5">
            <small>MAP equation: kPa = (Span * (Volts/5)) + Offset.</small>
          </div>
          <div style="flex:1 1 260px">
            <label>MAP Offset (kPa)</label>
            <input id="mapOff" type="number" step="0.001" value="-11.25">
            <small>MAP offset at 0 V sensor output.</small>
          </div>
        </div>
        <div class="row">
          <div style="flex:1 1 260px">
            <label>Line Low Voltage (V)</label>
            <input id="lineLowVolts" type="number" step="0.001" value="0.5">
            <small>Sensor voltage at the low pressure endpoint.</small>
          </div>
          <div style="flex:1 1 260px">
            <label>Line Low Pressure (psig)</label>
            <input id="lineLowPsi" type="number" step="0.1" value="0">
            <small>Pressure specified at the low voltage endpoint.</small>
          </div>
          <div style="flex:1 1 260px">
            <label>Line High Voltage (V)</label>
            <input id="lineHighVolts" type="number" step="0.001" value="4.5">
            <small>Sensor voltage at the high pressure endpoint.</small>
          </div>
          <div style="flex:1 1 260px">
            <label>Line High Pressure (psig)</label>
            <input id="lineHighPsi" type="number" step="0.1" value="300">
            <small>Pressure specified at the high voltage endpoint.</small>
          </div>
        </div>
        <div class="cal-table-title">Custom Sensor Calibration MAP Fit</div>
        <div class="sub">Sensor-side volts (0.5-4.5V). Enter voltage and MAP kPa points, then click Fit MAP Span/Offset. Expected kPa uses the current MAP equation values.</div>
        <div class="live-grid cal-gauge-row single">
          <div class="kv live-kv live-map"><div class="k">MAP (kPa abs)</div><div class="v"><span class="calMapKpa2dCopy">0.00</span></div></div>
        </div>
        <div class="adc-cal-wrap">
          <table class="adc-cal-table">
            <thead>
              <tr>
                <th>MAP Sensor V</th>
                <th>MAP kPa</th>
                <th>Expected kPa</th>
              </tr>
            </thead>
            <tbody id="mapFitBody"></tbody>
          </table>
        </div>
        <div class="btns" style="margin-top:8px">
          <button class="btn-success" onclick="fitMapFromTable()">Fit MAP Span/Offset</button>
          <button class="btn-warn" onclick="clearMapFitTable()">Clear MAP Table</button>
        </div>
        <div class="sub" id="mapFitMsg">Enter at least two MAP points to fit.</div>
        <div class="cal-table-title">Custom Sensor Calibration Line Fit</div>
        <div class="sub">Sensor-side volts (0.5-4.5V). Enter voltage and line psig points, then click Fit Line Slope/Offset. Expected psig uses the current line equation values.</div>
        <div class="live-grid cal-gauge-row single">
          <div class="kv live-kv live-line"><div class="k">Line Pressure (psig)</div><div class="v"><span class="calLinePsi2dCopy">0.00</span></div></div>
        </div>
        <div class="adc-cal-wrap">
          <table class="adc-cal-table">
            <thead>
              <tr>
                <th>Line Sensor V</th>
                <th>Line psig</th>
                <th>Expected psig</th>
              </tr>
            </thead>
            <tbody id="lineFitBody"></tbody>
          </table>
        </div>
        <div class="btns" style="margin-top:8px">
          <button class="btn-success" onclick="fitLineFromTable()">Fit Line Slope/Offset</button>
          <button class="btn-warn" onclick="clearLineFitTable()">Clear Line Table</button>
        </div>
        <div class="sub" id="lineFitMsg">Enter at least two line points to fit.</div>
        <div class="cal-table-title">Custom Sensor Calibration MAP Quick Check</div>
        <div class="sub">Sensor-side volts (0.5-4.5V). Enter measured MAP, then compare expected MAP and % error against the current MAP equation.</div>
        <div class="live-grid cal-gauge-row single">
          <div class="kv live-kv live-map"><div class="k">MAP (kPa abs)</div><div class="v"><span class="calMapKpa2dCopy">0.00</span></div></div>
        </div>
        <div class="adc-cal-wrap">
          <table class="adc-cal-table">
            <thead>
              <tr>
                <th>Check V (eq)</th>
                <th>MAP Measured (kPa)</th>
                <th>MAP Expected (kPa)</th>
                <th>MAP Error (%)</th>
              </tr>
            </thead>
            <tbody id="sensorQuickCheckMapBody"></tbody>
          </table>
        </div>
        <div class="cal-table-title">Custom Sensor Calibration Line Quick Check</div>
        <div class="sub">Sensor-side volts (0.5-4.5V). Enter measured line, then compare expected line and % error against the current line equation.</div>
        <div class="live-grid cal-gauge-row single">
          <div class="kv live-kv live-line"><div class="k">Line Pressure (psig)</div><div class="v"><span class="calLinePsi2dCopy">0.00</span></div></div>
        </div>
        <div class="adc-cal-wrap">
          <table class="adc-cal-table">
            <thead>
              <tr>
                <th>Check V (eq)</th>
                <th>Line Measured (psig)</th>
                <th>Line Expected (psig)</th>
                <th>Line Error (%)</th>
              </tr>
            </thead>
            <tbody id="sensorQuickCheckLineBody"></tbody>
          </table>
        </div>
      </div>
      <div class="cal-group tune">
        <div class="cal-head">
          <div>
            <div class="cal-step">Section 4</div>
            <div class="cal-title">Flow Test</div>
          </div>
          <div class="cal-help">Run one full-power relay ON catch test and record the actual flow.</div>
        </div>
        <div class="sub">Keep MAP at ambient. In Test Section, select Force ON for Pump Output and Snow Solenoid Output, collect the spray, then return both outputs to Normal.</div>
        <div class="sub">Enter actual Nozzle DP, collected mL, and exact seconds for the full-power ON test. Enter 0 mL if no fluid is collected. There are no partial-speed test points.</div>
        <div class="adc-cal-wrap">
          <table class="adc-cal-table flow-test-table">
            <thead>
              <tr>
                <th>Pump Relay</th>
                <th>Nozzle DP (psi)</th>
                <th>Collected (mL)</th>
                <th>Time (sec)</th>
                <th>Measured Flow (GPH)</th>
                <th>Pressure Model @ DP</th>
              </tr>
            </thead>
            <tbody id="flowTestBody"></tbody>
          </table>
        </div>
        <div class="live-grid cal-gauge-row">
          <div class="kv live-kv live-spray"><div class="k">Rows Recorded</div><div class="v" id="flowTestRowsRecorded">0 / 1</div></div>
          <div class="kv live-kv live-dp"><div class="k">Relay ON Measured Flow</div><div class="v" id="flowTestFullDutyGph">--</div></div>
        </div>
        <div class="sub" id="flowTestMsg">Enter the measured values for the relay ON catch test. Calculate first, then apply the flow calibration if desired.</div>
        <div class="btns" style="margin-top:8px">
          <button class="btn-success" onclick="calculateFlowTest()">Calculate Flow Test</button>
          <button class="primary" onclick="applyFlowTestRating()">Apply Relay ON Flow Calibration</button>
          <button class="btn-warn" onclick="clearFlowTest()">Clear Flow Test</button>
        </div>
      </div>
    </div>
    <div class="btns">
      <button class="primary" onclick="saveCard('calibration')">Save</button>
      <button class="btn-info" onclick="loadCfg()">Refresh</button>
    </div>
  </div>

  <div class="card collapsed" data-title="Wi-Fi Settings">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Wi-Fi Settings</div>
    <div class="sub">Defaults: Mode STA; STA network from your local profile; AP SSID watermeth (open); mDNS watermeth.</div>
    <div class="sub">Set mode first, then mDNS identity, then station credentials, then access point credentials.</div>
    <div class="settings-intro">
      <span class="settings-pill flow">Wi-Fi Mode</span>
      <span class="settings-pill hardware">mDNS Identity</span>
      <span class="settings-pill safety">Station Credentials</span>
      <span class="settings-pill tune">Access Point Mode Credentials</span>
    </div>
    <div class="settings-layout">
      <div class="settings-group flow">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 1</div>
            <div class="settings-title">Wi-Fi Mode</div>
          </div>
          <div class="settings-help">Choose access point or station mode. Legacy AP + STA settings now migrate to STA only.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>Wi-Fi Mode</label>
            <select id="wifiMode">
              <option value="0">AP only (uses AP SSID below)</option>
              <option value="1">STA only (connect to home Wi-Fi)</option>
            </select>
          </div>
        </div>
      </div>
      <div class="settings-group hardware">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 2</div>
            <div class="settings-title">mDNS Identity</div>
          </div>
          <div class="settings-help">mDNS host name is user editable and saved. Changes apply after reboot.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>mDNS Hostname</label>
            <input id="mdnsHost" type="text" maxlength="32">
          </div>
        </div>
      </div>
      <div class="settings-group safety">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 3</div>
            <div class="settings-title">Station Credentials</div>
          </div>
          <div class="settings-help">Enter station credentials only when using station mode. Leave station password blank when not required.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>STA SSID</label>
            <input id="staSsid" type="text" maxlength="32">
          </div>
          <div class="settings-field">
            <label>STA Password <span class="sub" style="display:inline">Leave blank unless using STA mode.</span></label>
            <input id="staPass" type="password" maxlength="63">
          </div>
        </div>
      </div>
      <div class="settings-group tune">
        <div class="settings-head">
          <div>
            <div class="settings-step">Section 4</div>
            <div class="settings-title">Access Point Mode Credentials</div>
          </div>
          <div class="settings-help">Access point SSID and optional access point password are saved here. Leave AP password blank for an open access point.</div>
        </div>
        <div class="settings-grid">
          <div class="settings-field">
            <label>AP SSID</label>
            <input id="apSsid" type="text" maxlength="32">
          </div>
          <div class="settings-field">
            <label>AP Password <span class="sub" style="display:inline">Leave blank for open AP. Use 8 to 63 characters to protect it.</span></label>
            <input id="apPass" type="password" maxlength="63">
          </div>
        </div>
      </div>
    </div>
    <div class="btns">
      <button class="primary" onclick="saveCard('wifi')">Save</button>
      <button class="btn-info" onclick="loadCfg()">Refresh</button>
    </div>
  </div>

  <div class="card collapsed" data-title="Test Section">
    <div class="h1" style="font-size:16px" onclick="toggleCard(this)">Test Section</div>
    <div class="sub">Bench testing tools. Force commands directly command values or outputs, trigger commands assert one fault path, and bypass commands suppress one automatic safety response.</div>
    <div class="sub">Defaults: All force values blank or Normal; all triggers and bypasses OFF.</div>
    <div class="settings-intro test-pill-row">
      <span class="settings-pill flow">Sensor Forces</span>
      <span class="settings-pill hardware">Hardware Forces</span>
      <span class="settings-pill safety">Manual Triggers</span>
      <span class="settings-pill tune">Manual Fault Triggers</span>
      <span class="settings-pill diag">Bypasses</span>
    </div>
    <div class="test-layout">
      <div class="test-group flow">
        <div class="test-head">
          <div>
            <div class="test-step">Section 1</div>
            <div class="test-title">Sensor Forces</div>
          </div>
          <div class="test-help">Simulate the controller's sensor world for bench testing without changing the physical signals.</div>
        </div>
        <div class="test-stack">
          <div class="force-row" id="rowForceLevel">
            <div class="force-copy">
              <div class="force-label">Level Input</div>
              <div class="force-help">Simulate the level switch directly without touching the real hardware input.</div>
            </div>
            <div class="force-controls single">
              <select id="forceLevel">
                <option value="0">Normal</option>
                <option value="2">Force OK</option>
                <option value="1">Force LOW</option>
              </select>
            </div>
          </div>
          <div class="force-row" id="rowForceMap">
            <div class="force-copy">
              <div class="force-label">MAP (kPa)</div>
              <div class="force-help">Use a forced manifold pressure value instead of the live MAP sensor.</div>
            </div>
            <div class="force-controls">
              <select id="forceMapMode">
                <option value="0">Normal</option>
                <option value="1">Force</option>
              </select>
              <input class="force-value" id="forceMapKpa" type="number" step="0.1" placeholder="enter kPa">
            </div>
          </div>
          <div class="force-row" id="rowForceLine">
            <div class="force-copy">
              <div class="force-label">Line Pressure (psig)</div>
              <div class="force-help">Use a forced line pressure value instead of the live line pressure sensor.</div>
            </div>
            <div class="force-controls">
              <select id="forceLineMode">
                <option value="0">Normal</option>
                <option value="1">Force</option>
              </select>
              <input class="force-value" id="forceLinePsi" type="number" step="0.1" placeholder="enter psi">
            </div>
          </div>
          <div class="force-row" id="rowForceNozzleDp">
            <div class="force-copy">
              <div class="force-label">Nozzle Differential Pressure (psi)</div>
              <div class="force-help">Force the derived solenoid differential-pressure math for bench checks.</div>
            </div>
            <div class="force-controls">
              <select id="forceNozzleDpMode">
                <option value="0">Normal</option>
                <option value="1">Force</option>
              </select>
              <input class="force-value" id="forceNozzleDpPsi" type="number" step="0.1" placeholder="enter psi">
            </div>
          </div>
          <div class="force-row" id="rowForceBaro">
            <div class="force-copy">
              <div class="force-label">Baro Reference (kPa abs)</div>
              <div class="force-help">Use the boot capture normally, or force a barometric reference for bench math checks.</div>
            </div>
            <div class="force-controls">
              <select id="forceBaroMode">
                <option value="0">Boot Capture</option>
                <option value="1">Force</option>
              </select>
              <input class="force-value" id="forceBaroKpa" type="number" step="0.1" placeholder="enter kPa abs">
            </div>
          </div>
        </div>
      </div>

      <div class="test-group hardware">
        <div class="test-head">
          <div>
            <div class="test-step">Section 2</div>
            <div class="test-title">Hardware Forces</div>
          </div>
          <div class="test-help">Force hardware inputs and outputs directly for bench testing. Methanol outputs and trans-brake controls share this section, but stay visually separated.</div>
        </div>
        <div class="test-stack">
          <div class="test-subhead">Methanol Outputs</div>
          <div class="force-row" id="rowForcePump">
            <div class="force-copy">
              <div class="force-label">Pump Output</div>
              <div class="force-help">Force the pump output directly. Force ON and Force OFF are absolute output commands.</div>
            </div>
            <div class="force-controls single">
              <select id="forcePumpMode">
                <option value="0">Normal</option>
                <option value="1">Force OFF</option>
                <option value="2">Force ON</option>
              </select>
            </div>
          </div>
          <div class="force-row" id="rowForceSolenoid">
            <div class="force-copy">
              <div class="force-label">Snow Solenoid Output</div>
              <div class="force-help">Force only the binary Snow solenoid output. This does not start the pump or fake spray-ready.</div>
            </div>
            <div class="force-controls single">
              <select id="forceSolenoidMode">
                <option value="0">Normal</option>
                <option value="1">Force OFF</option>
                <option value="2">Force ON</option>
              </select>
            </div>
          </div>
          <div class="test-subhead">Trans-Brake Inputs / Outputs</div>
          <div class="force-row" id="rowForceTbBrake">
            <div class="force-copy">
              <div class="force-label">Force Brake Input</div>
              <div class="force-help">Bench-force the brake button input seen by the trans-brake logic.</div>
            </div>
            <div class="force-controls single">
              <select id="forceTbBrake">
                <option value="0">Normal</option>
                <option value="1">Force Released</option>
                <option value="2">Force Held</option>
              </select>
            </div>
          </div>
          <div class="force-row" id="rowForceTbBump">
            <div class="force-copy">
              <div class="force-label">Force Bump Input</div>
              <div class="force-help">Bench-force the bump button input without touching the physical switch.</div>
            </div>
            <div class="force-controls single">
              <select id="forceTbBump">
                <option value="0">Normal</option>
                <option value="1">Force Released</option>
                <option value="2">Force Pressed</option>
              </select>
            </div>
          </div>
          <div class="force-row" id="rowForceTbArm">
            <div class="force-copy">
              <div class="force-label">Force Arm Input</div>
              <div class="force-help">Bench-force the arm-switch input seen by the trans-brake control path.</div>
            </div>
            <div class="force-controls single">
              <select id="forceTbArm">
                <option value="0">Normal</option>
                <option value="1">Force Disarmed</option>
                <option value="2">Force Armed</option>
              </select>
            </div>
          </div>
          <div class="force-row" id="rowForceTbMode">
            <div class="force-copy">
              <div class="force-label">Force Mode Select</div>
              <div class="force-help">Force the trans-brake mode path to Single Shot or Continuous for bench checks.</div>
            </div>
            <div class="force-controls single">
              <select id="forceTbMode">
                <option value="0">Normal</option>
                <option value="1">Single Shot</option>
                <option value="2">Continuous</option>
              </select>
            </div>
          </div>
          <div class="force-row" id="rowForceTbOutput">
            <div class="force-copy">
              <div class="force-label">Force Trans-Brake Output</div>
              <div class="force-help">Absolute bench command for the trans-brake solenoid output.</div>
            </div>
            <div class="force-controls single">
              <select id="forceTbOutput">
                <option value="0">Normal</option>
                <option value="1">Force OFF</option>
                <option value="2">Force ON</option>
              </select>
            </div>
          </div>
          <div class="force-row" id="rowForceTbDuty">
            <div class="force-copy">
              <div class="force-label">Forced Trans-Brake Duty (%)</div>
              <div class="force-help">Leave blank or negative to use the saved trans-brake duty during forced-output bench checks.</div>
            </div>
            <div class="force-controls single">
              <input class="force-value" id="forceTbDutyPct" type="number" min="-1" max="100" step="1" placeholder="enter duty percent">
            </div>
          </div>
        </div>
      </div>

      <div class="test-group safety">
        <div class="test-head">
          <div>
            <div class="test-step">Section 3</div>
            <div class="test-title">Manual Triggers</div>
          </div>
          <div class="test-help">Use these controls to command one direct safety cut during bench testing.</div>
        </div>
        <div class="fault-grid">
          <button class="btn-danger btn-latch" id="btnBoostCut" onclick="toggleBoostCut()">Manual Boost Cut: OFF</button>
          <button class="btn-danger btn-latch" id="btnTimingCut" onclick="toggleTimingCut()">Manual Timing Cut: OFF</button>
        </div>
      </div>
      <div class="test-group tune">
        <div class="test-head">
          <div>
            <div class="test-step">Section 4</div>
            <div class="test-title">Manual Fault Triggers</div>
          </div>
          <div class="test-help">Use these controls only when you need to trigger one exact monitor fault path during bench testing.</div>
        </div>
        <div class="fault-grid">
          <button class="btn-danger btn-latch" id="btnNozzleDeliveryFault" onclick="toggleNozzleDeliveryFault()">Nozzle Delivery Fault: OFF</button>
          <button class="btn-danger btn-latch" id="btnSprayResponseFault" onclick="toggleSprayResponseFault()">Spray Response Fault: OFF</button>
          <button class="btn-danger btn-latch" id="btnNozzleRestrictionWarning" onclick="toggleNozzleRestrictionWarning()">Nozzle Restriction Warning: OFF</button>
          <button class="btn-danger btn-latch" id="btnMapSensorElectricalFault" onclick="toggleMapSensorElectricalFault()">MAP Sensor Electrical Fault: OFF</button>
          <button class="btn-danger btn-latch" id="btnLineSensorElectricalFault" onclick="toggleLineSensorElectricalFault()">Line-Pressure Sensor Electrical Fault: OFF</button>
        </div>
      </div>
      <div class="test-group diag">
        <div class="test-head">
          <div>
            <div class="test-step">Section 5</div>
            <div class="test-title">Bypasses</div>
          </div>
          <div class="test-help">These controls are grouped by the safety path they affect. A bypass suppresses that automatic safety response; it does not make a bad sensor healthy.</div>
        </div>
        <div class="fault-grid monitor-bypass-grid">
          <div class="test-subhead">Safety Bypasses</div>
          <button class="btn-danger btn-latch" id="btnLowLevelSafetyBypass" onclick="toggleLowLevelSafetyBypass()">Low Level Safety: OFF</button>
          <button class="btn-danger btn-latch" id="btnSprayResponseBypass" onclick="toggleSprayResponseBypass()">Spray Response Safety Bypass: OFF</button>
          <button class="btn-danger btn-latch" id="btnNozzleDeliveryBypass" onclick="toggleNozzleDeliveryBypass()">Nozzle Delivery Safety Bypass: OFF</button>
          <button class="btn-danger btn-latch" id="btnMapSensorMonitorBypass" onclick="toggleMapSensorMonitorBypass()">MAP Sensor Safety Bypass: OFF</button>
          <button class="btn-danger btn-latch" id="btnLineSensorMonitorBypass" onclick="toggleLineSensorMonitorBypass()">Line-Pressure Sensor Safety Bypass: OFF</button>
          <button class="btn-danger btn-latch" id="btnSensorFaultSafetyBypass" onclick="toggleSensorFaultSafetyBypass()">Combined Sensor-Fault Bypass: OFF</button>
          <button class="btn-danger btn-latch" id="btnNozzleRestrictionMonitorBypass" disabled title="Automatic restriction detection requires variable pump speed" onclick="toggleNozzleRestrictionMonitorBypass()">Automatic Restriction Monitor Disabled (Relay)</button>
          <div class="test-subhead">Degraded Relay Spray Mode</div>
          <button class="btn-danger btn-latch" id="btnDegradedLinearSprayMode" onclick="toggleDegradedLinearSprayMode()">Degraded Relay Spray Mode: OFF</button>
          <div class="test-help">Use this only when the line-pressure sensor is unavailable. It turns the pump fully ON above Curve Start without pressure proof; the normal spray curve is unchanged. Pump and trans-brake integrity stops remain active.</div>
        </div>
      </div>
    </div>
    <div class="test-help" style="margin-top:10px">Test changes apply immediately but remain temporary until you press Save.</div>
    <div class="btns" style="margin-top:10px">
      <button class="primary" onclick="saveCard('test')">Save</button>
      <button class="btn-danger" onclick="resetTestSection()">Reset Test Section</button>
      <button class="btn-danger" onclick="factoryReset()">Factory Reset</button>
      <button class="btn-info" onclick="controllerReset()">Controller Reset</button>
    </div>
  </div>
</div>

<script>
const $=id=>document.getElementById(id);
const setText=(id, v)=>{ const el=$(id); if(el) el.textContent=v; };
const setTextByClass=(cls, v)=>{ document.querySelectorAll(`.${cls}`).forEach(el=>{ el.textContent=v; }); };
const TONE_CLASSES = ["state-chip","tone-neutral","tone-ok","tone-live","tone-warn","tone-bad","tone-info"];
function applyTone(el, tone="neutral", chip=true){
  if(!el) return;
  TONE_CLASSES.forEach(cls=>el.classList.remove(cls));
  if(chip) el.classList.add("state-chip");
  el.classList.add(`tone-${tone}`);
}
function setStateChip(id, value, tone="neutral"){
  setText(id, value);
  applyTone($(id), tone, true);
}
const MAP_SENSOR_CAL_POINTS = [0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5];
const LINE_SENSOR_CAL_POINTS = [0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5];
const SENSOR_QUICK_CHECK_POINTS = [0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5];
const DEFAULTS = {
  nozzle_monitor_arm_target_pct: 5.0,
  nozzle_monitor_settle_ms: 500,
  timing_cut_auto_clear_ms: 4000,
  pressure_ready_timeout_ms: 3000,
  spray_enable_line_target_psi: 170.0,
  level_debounce_ms: 300,
  map_div_ratio: 0.66,
  line_div_ratio: 0.66,
  serial_status_period_ms: 1000,
  serial_debug_enable: false
};
const DEFAULT_SETTINGS_PRESET = {
  nozzleRatedGphAt100Psi: 16,
  methanolPctVol: 100,
  targetClampPct: 100,
  deliveryFaultMs: 3000,
  nozzleMonitorArmTargetPct: DEFAULTS.nozzle_monitor_arm_target_pct,
  nozzleMonitorSettleMs: DEFAULTS.nozzle_monitor_settle_ms,
  timingCutAutoMs: DEFAULTS.timing_cut_auto_clear_ms,
  pressureReadyTimeoutMs: DEFAULTS.pressure_ready_timeout_ms,
  sprayEnableLineTargetPsi: DEFAULTS.spray_enable_line_target_psi,
  lvlDebounce: DEFAULTS.level_debounce_ms,
  mapLin: 312.5,
  mapOff: -11.25,
  lineLowVolts: 0.5,
  lineLowPsi: 0,
  lineHighVolts: 4.5,
  lineHighPsi: 300,
  mapDiv: DEFAULTS.map_div_ratio,
  lineDiv: DEFAULTS.line_div_ratio,
  sdbg: DEFAULTS.serial_debug_enable,
  sper: DEFAULTS.serial_status_period_ms,
  curve: [
    {kpa:120, pct:6},
    {kpa:127, pct:8},
    {kpa:134, pct:16},
    {kpa:142, pct:29},
    {kpa:149, pct:45},
    {kpa:156, pct:61},
    {kpa:163, pct:76},
    {kpa:171, pct:89},
    {kpa:178, pct:98},
    {kpa:185, pct:100}
  ]
};

function fmt(n,d=1){return (Number(n)||0).toFixed(d);}
function renderMapFitTable(){
  const tb = $("mapFitBody");
  if(!tb || tb.dataset.init === "1") return;
  tb.innerHTML = "";
  MAP_SENSOR_CAL_POINTS.forEach((v, i)=>{
    const tr = document.createElement("tr");
    tr.innerHTML = `<td><input id="mapFitV${i}" type="number" step="0.01" value="${v.toFixed(2)}"></td>
      <td><input id="mapFitK${i}" type="number" step="0.01"></td>
      <td><span id="mapFitExp${i}">-</span></td>`;
    tb.appendChild(tr);
    const vEl = $(`mapFitV${i}`);
    if(vEl) vEl.addEventListener("input", ()=>updateMapFitExpectedRow(i));
  });
  tb.dataset.init = "1";
  updateMapFitExpectedTable();
}

function renderLineFitTable(){
  const tb = $("lineFitBody");
  if(!tb || tb.dataset.init === "1") return;
  tb.innerHTML = "";
  LINE_SENSOR_CAL_POINTS.forEach((v, i)=>{
    const tr = document.createElement("tr");
    tr.innerHTML = `<td><input id="lineFitV${i}" type="number" step="0.01" value="${v.toFixed(2)}"></td>
      <td><input id="lineFitP${i}" type="number" step="0.01"></td>
      <td><span id="lineFitExp${i}">-</span></td>`;
    tb.appendChild(tr);
    const vEl = $(`lineFitV${i}`);
    if(vEl) vEl.addEventListener("input", ()=>updateLineFitExpectedRow(i));
  });
  tb.dataset.init = "1";
  updateLineFitExpectedTable();
}

function renderSensorQuickCheckTable(){
  const mapTb = $("sensorQuickCheckMapBody");
  if(mapTb && mapTb.dataset.init !== "1"){
    mapTb.innerHTML = "";
    SENSOR_QUICK_CHECK_POINTS.forEach((v, i)=>{
      const tr = document.createElement("tr");
      tr.innerHTML = `<td>${v.toFixed(2)}</td>
        <td><input id="quickMap${i}" type="number" step="0.01"></td>
        <td><span id="quickMapExp${i}">-</span></td>
        <td><span id="quickMapErr${i}">-</span></td>`;
      mapTb.appendChild(tr);
      const mapEl = $(`quickMap${i}`);
      if(mapEl) mapEl.addEventListener("input", ()=>updateSensorQuickCheckMapRow(i));
    });
    mapTb.dataset.init = "1";
  }
  const lineTb = $("sensorQuickCheckLineBody");
  if(lineTb && lineTb.dataset.init !== "1"){
    lineTb.innerHTML = "";
    SENSOR_QUICK_CHECK_POINTS.forEach((v, i)=>{
      const tr = document.createElement("tr");
      tr.innerHTML = `<td>${v.toFixed(2)}</td>
        <td><input id="quickLine${i}" type="number" step="0.01"></td>
        <td><span id="quickLineExp${i}">-</span></td>
        <td><span id="quickLineErr${i}">-</span></td>`;
      lineTb.appendChild(tr);
      const lineEl = $(`quickLine${i}`);
      if(lineEl) lineEl.addEventListener("input", ()=>updateSensorQuickCheckLineRow(i));
    });
    lineTb.dataset.init = "1";
  }
  updateSensorQuickCheckTable();
}

function mapExpectedFromSensorVolts(v){
  const mapLin = Number($("mapLin").value);
  const mapOff = Number($("mapOff").value);
  if(!isFinite(v) || !isFinite(mapLin) || !isFinite(mapOff)) return null;
  return ((mapLin / 5.0) * v) + mapOff;
}

function lineExpectedFromSensorVolts(v){
  const lowV=Number($("lineLowVolts").value), lowPsi=Number($("lineLowPsi").value);
  const highV=Number($("lineHighVolts").value), highPsi=Number($("lineHighPsi").value);
  const linePsiPerV=(highPsi-lowPsi)/(highV-lowV), linePsiOffset=lowPsi-(linePsiPerV*lowV);
  if(!isFinite(v) || !isFinite(linePsiPerV) || !isFinite(linePsiOffset)) return null;
  return (linePsiPerV * v) + linePsiOffset;
}

function updateMapFitExpectedRow(i){
  const v = Number($(`mapFitV${i}`)?.value);
  const expected = mapExpectedFromSensorVolts(v);
  setText(`mapFitExp${i}`, isFinite(expected) ? expected.toFixed(2) : "-");
}

function updateLineFitExpectedRow(i){
  const v = Number($(`lineFitV${i}`)?.value);
  const expected = lineExpectedFromSensorVolts(v);
  setText(`lineFitExp${i}`, isFinite(expected) ? expected.toFixed(2) : "-");
}

function updateMapFitExpectedTable(){
  for(let i = 0; i < MAP_SENSOR_CAL_POINTS.length; i++) updateMapFitExpectedRow(i);
}

function updateLineFitExpectedTable(){
  for(let i = 0; i < LINE_SENSOR_CAL_POINTS.length; i++) updateLineFitExpectedRow(i);
}

function updateFitExpectedTables(){
  updateMapFitExpectedTable();
  updateLineFitExpectedTable();
}

function percentError(measured, expected, fallbackDen){
  if(!Number.isFinite(measured) || !Number.isFinite(expected)) return null;
  let denom = Math.abs(expected);
  if(denom < 1e-6 && Number.isFinite(fallbackDen) && Math.abs(fallbackDen) >= 1e-6){
    denom = Math.abs(fallbackDen);
  }
  if(denom < 1e-6){
    return Math.abs(measured - expected) < 1e-6 ? 0.0 : null;
  }
  return ((measured - expected) / denom) * 100.0;
}

function updateSensorQuickCheckMapRow(i){
  const v = SENSOR_QUICK_CHECK_POINTS[i];
  const mapExpected = mapExpectedFromSensorVolts(v);
  const mapFs = (mapExpectedFromSensorVolts(4.5) ?? NaN) - (mapExpectedFromSensorVolts(0.5) ?? NaN);
  const mapMeasured = Number($(`quickMap${i}`)?.value);
  const mapErrPct = percentError(mapMeasured, mapExpected, mapFs);
  setText(`quickMapExp${i}`, Number.isFinite(mapExpected) ? mapExpected.toFixed(2) : "-");
  setText(`quickMapErr${i}`, Number.isFinite(mapErrPct) ? `${mapErrPct.toFixed(2)}%` : "-");
}

function updateSensorQuickCheckLineRow(i){
  const v = SENSOR_QUICK_CHECK_POINTS[i];
  const lineExpected = lineExpectedFromSensorVolts(v);
  const lineFs = (lineExpectedFromSensorVolts(4.5) ?? NaN) - (lineExpectedFromSensorVolts(0.5) ?? NaN);
  const lineMeasured = Number($(`quickLine${i}`)?.value);
  const lineErrPct = percentError(lineMeasured, lineExpected, lineFs);
  setText(`quickLineExp${i}`, Number.isFinite(lineExpected) ? lineExpected.toFixed(2) : "-");
  setText(`quickLineErr${i}`, Number.isFinite(lineErrPct) ? `${lineErrPct.toFixed(2)}%` : "-");
}

function updateSensorQuickCheckTable(){
  for(let i = 0; i < SENSOR_QUICK_CHECK_POINTS.length; i++){
    updateSensorQuickCheckMapRow(i);
    updateSensorQuickCheckLineRow(i);
  }
}

const FLOW_TEST_ML_PER_US_GALLON = 3785.411784;
const FLOW_TEST_DUTIES = [100];
function flowTestNumber(id){
  const el = $(id);
  return el && el.value !== "" ? Number(el.value) : NaN;
}
function renderFlowTestRows(){
  const body = $("flowTestBody");
  if(!body || body.dataset.rendered === "1") return;
  body.innerHTML = FLOW_TEST_DUTIES.map(duty => `
    <tr>
      <td><span class="flow-test-number">ON</span><small>full pump power</small></td>
      <td data-label="Nozzle DP (psi)"><input id="flowTestDp${duty}" type="number" min="0.1" step="0.1" placeholder="actual"></td>
      <td data-label="Collected (mL)"><input id="flowTestVolume${duty}" type="number" min="0" step="1" placeholder="mL"></td>
      <td data-label="Time (sec)"><input id="flowTestDuration${duty}" type="number" min="0.1" step="0.1" placeholder="seconds"></td>
      <td data-label="Measured Flow (GPH)"><span class="flow-test-number" id="flowTestMeasured${duty}">--</span></td>
      <td data-label="Pressure Model @ DP"><span class="flow-test-number" id="flowTestModel${duty}">--</span></td>
    </tr>`).join("");
  body.dataset.rendered = "1";
}
function calculateFlowTestRow(duty){
  const dpPsi = flowTestNumber(`flowTestDp${duty}`);
  const volumeMl = flowTestNumber(`flowTestVolume${duty}`);
  const durationSec = flowTestNumber(`flowTestDuration${duty}`);
  const measuredValid = Number.isFinite(volumeMl) && volumeMl >= 0 &&
    Number.isFinite(durationSec) && durationSec > 0;
  const measuredGph = measuredValid ? (volumeMl / FLOW_TEST_ML_PER_US_GALLON) * (3600.0 / durationSec) : NaN;
  const model = Number.isFinite(dpPsi) && dpPsi > 0 ? calculateFlowModel(100, dpPsi) : null;
  const modelGph = model && Number.isFinite(model.pressureScaledGph) ? model.pressureScaledGph : NaN;
  const errorPct = Number.isFinite(measuredGph) && Number.isFinite(modelGph) ? percentError(measuredGph, modelGph, modelGph) : NaN;
  return {duty, dpPsi, volumeMl, durationSec, measuredGph, modelGph, errorPct};
}
function calculateFlowTest(){
  renderFlowTestRows();
  const rows = FLOW_TEST_DUTIES.map(calculateFlowTestRow);
  rows.forEach(row=>{
    setText(`flowTestMeasured${row.duty}`, Number.isFinite(row.measuredGph) ? `${fmt(row.measuredGph,2)} GPH` : "--");
    setText(`flowTestModel${row.duty}`, Number.isFinite(row.modelGph) ? `${fmt(row.modelGph,2)} GPH` : "--");
  });
  const measuredRows = rows.filter(row=>Number.isFinite(row.measuredGph));
  const fullDuty = rows.find(row=>row.duty === 100);
  setText("flowTestRowsRecorded", `${measuredRows.length} / ${FLOW_TEST_DUTIES.length}`);
  setText("flowTestFullDutyGph", fullDuty && Number.isFinite(fullDuty.measuredGph) ? `${fmt(fullDuty.measuredGph,2)} GPH` : "--");
  if(!measuredRows.length){
    setText("flowTestMsg", "Force Pump Output and Snow Solenoid Output ON, enter measured DP, mL, and seconds, then return both outputs to Normal.");
  }else{
    setText("flowTestMsg", `Recorded ${measuredRows.length} of ${FLOW_TEST_DUTIES.length} relay ON test. The measured GPH column is the real catch-test result; the pressure-model column is only the full-open nozzle estimate at that row's measured DP.`);
  }
  return {valid:measuredRows.length > 0, rows, measuredRows, fullDuty};
}
async function applyFlowTestRating(){
  const result = calculateFlowTest();
  const fullDuty = result.fullDuty;
  if(!fullDuty || !Number.isFinite(fullDuty.measuredGph) || !Number.isFinite(fullDuty.dpPsi) || fullDuty.dpPsi <= 0){
    setText("flowTestMsg", "Enter a valid relay ON row with measured Nozzle DP, collected mL, and seconds before applying calibration.");
    return;
  }
  if(fullDuty.measuredGph <= 0){
    setText("flowTestMsg", "The relay ON row must contain a positive collected volume before applying calibration. The saved nozzle setting is unchanged.");
    return;
  }
  const mixtureDensity = mixtureDensityGml($("methanolPctVol").value);
  const derivedWaterRating = fullDuty.measuredGph / Math.sqrt(fullDuty.dpPsi / NOZZLE_REFERENCE_DP_PSI) *
    Math.sqrt(mixtureDensity / MODEL_WATER_DENSITY_G_ML);
  if(!Number.isFinite(derivedWaterRating) || derivedWaterRating <= 0){
    setText("flowTestMsg", "The relay ON row did not produce a usable calibration value. The saved nozzle setting is unchanged.");
    return;
  }
  const rating = Math.max(0.1, Math.min(100.0, derivedWaterRating));
  $("nozzleRatedGphAt100Psi").value = rating.toFixed(2);
  updateTargetClampFlow();
  renderTable();
  drawCurve();
  try{
    await apiPost("/api/config", {nozzleRatedGphAt100Psi:rating});
    if(cfg) cfg.nozzleRatedGphAt100Psi = rating;
    setText("flowTestMsg", "The relay ON measured flow calibration was applied and saved. The chart will use the updated nozzle calibration.");
  }catch(e){
    setText("flowTestMsg", "The relay ON calibration was calculated, but saving failed. Restore the connection and try again.");
  }
}
function clearFlowTest(){
  renderFlowTestRows();
  FLOW_TEST_DUTIES.forEach(duty=>{
    $("flowTestDp" + duty).value = "";
    $("flowTestVolume" + duty).value = "";
    $("flowTestDuration" + duty).value = "";
  });
  calculateFlowTest();
}
function initFlowTest(){
  renderFlowTestRows();
  const body = $("flowTestBody");
  if(body && body.dataset.listeners !== "1"){
    body.querySelectorAll("input").forEach(el=>{
      el.addEventListener("input", calculateFlowTest);
      el.addEventListener("change", calculateFlowTest);
    });
    body.dataset.listeners = "1";
  }
  calculateFlowTest();
}

function collectFitPoints(xPrefix, yPrefix, xPoints){
  const points = [];
  for(let i = 0; i < xPoints.length; i++){
    const xText = String($(`${xPrefix}${i}`)?.value ?? "").trim();
    const yText = String($(`${yPrefix}${i}`)?.value ?? "").trim();
    if(xText === "" || yText === "") continue; // An empty field is missing evidence, never a measured zero.
    const x = Number(xText);
    const y = Number(yText);
    if(Number.isFinite(x) && Number.isFinite(y)) points.push({x, y});
  }
  return points;
}

function fitLine(points){
  if(!Array.isArray(points) || points.length < 2) return null;
  if(points.length === 2){
    const dx = points[1].x - points[0].x;
    if(Math.abs(dx) < 1e-9) return null;
    const m = (points[1].y - points[0].y) / dx;
    const b = points[0].y - (m * points[0].x);
    return {m, b, n:2};
  }
  let sumX = 0;
  let sumY = 0;
  let sumXX = 0;
  let sumXY = 0;
  const n = points.length;
  points.forEach(p=>{
    sumX += p.x;
    sumY += p.y;
    sumXX += p.x * p.x;
    sumXY += p.x * p.y;
  });
  const denom = (n * sumXX) - (sumX * sumX);
  if(Math.abs(denom) < 1e-9) return null;
  const m = ((n * sumXY) - (sumX * sumY)) / denom;
  const b = (sumY - (m * sumX)) / n;
  return {m, b, n};
}

function fitMapFromTable(){
  const fit = fitLine(collectFitPoints("mapFitV", "mapFitK", MAP_SENSOR_CAL_POINTS));
  if(!fit || !Number.isFinite(fit.m) || !Number.isFinite(fit.b) || fit.m <= 0){
    setText("mapFitMsg", "Enter at least two measured MAP points at different voltages, with pressure increasing as voltage rises. Blank rows are ignored.");
    return;
  }
  const mapLin = fit.m * 5.0;
  const mapOff = fit.b;
  $("mapLin").value = mapLin.toFixed(3);
  $("mapOff").value = mapOff.toFixed(3);
  syncMapPresetSelection();
  updateMapFitExpectedTable();
  updateSensorQuickCheckTable();
  setText("mapFitMsg", `MAP fit applied from ${fit.n} points. Span ${mapLin.toFixed(3)}, Offset ${mapOff.toFixed(3)}.`);
}

function fitLineFromTable(){
  const fit = fitLine(collectFitPoints("lineFitV", "lineFitP", LINE_SENSOR_CAL_POINTS));
  if(!fit || !Number.isFinite(fit.m) || !Number.isFinite(fit.b) || fit.m <= 0){
    setText("lineFitMsg", "Enter at least two measured line-pressure points at different voltages, with pressure increasing as voltage rises. Blank rows are ignored.");
    return;
  }
  $("lineLowVolts").value = "0.500";
  $("lineLowPsi").value = (fit.m*0.5+fit.b).toFixed(2);
  $("lineHighVolts").value = "4.500";
  $("lineHighPsi").value = (fit.m*4.5+fit.b).toFixed(2);
  syncLinePresetSelection();
  updateLineFitExpectedTable();
  updateSensorQuickCheckTable();
  setText("lineFitMsg", `Line fit applied from ${fit.n} points as 0.5 V and 4.5 V pressure endpoints.`);
}

function clearMapFitTable(){
  for(let i = 0; i < MAP_SENSOR_CAL_POINTS.length; i++){
    const y = $(`mapFitK${i}`);
    if(y) y.value = "";
  }
  setText("mapFitMsg", "MAP table cleared.");
}

function clearLineFitTable(){
  for(let i = 0; i < LINE_SENSOR_CAL_POINTS.length; i++){
    const y = $(`lineFitP${i}`);
    if(y) y.value = "";
  }
  setText("lineFitMsg", "Line table cleared.");
}

const NOZZLE_REFERENCE_DP_PSI = 100.0;
const FLOW_DISPLAY_STARTUP_DP_PSI = 180.0;
const MODEL_WATER_DENSITY_G_ML = 0.9982;
const MODEL_METHANOL_DENSITY_G_ML = 0.7912;
let lastSprayFlowDisplayDpPsi = NaN;
function mixtureDensityGml(methanolPct){
  const volumeFraction=Math.max(0,Math.min(100,Number(methanolPct)||0))/100;
  if(volumeFraction<=0) return MODEL_WATER_DENSITY_G_ML;
  if(volumeFraction>=1) return MODEL_METHANOL_DENSITY_G_ML;
  const methanolMass=volumeFraction*MODEL_METHANOL_DENSITY_G_ML;
  const waterMass=(1-volumeFraction)*MODEL_WATER_DENSITY_G_ML;
  const w=methanolMass/(methanolMass+waterMass);
  const w2=w*w, w3=w2*w, w4=w3*w, w5=w4*w;
  const density=(-0.1861*w5)+(0.5675*w4)-(0.6493*w3)+(0.2476*w2)-(0.1867*w)+0.9981;
  return Math.max(MODEL_METHANOL_DENSITY_G_ML,Math.min(MODEL_WATER_DENSITY_G_ML,density));
}
function correctedNozzleReferenceGph(){
  const rated=Math.max(0.1,Number($("nozzleRatedGphAt100Psi").value)||16);
  return rated*Math.sqrt(MODEL_WATER_DENSITY_G_ML/mixtureDensityGml($("methanolPctVol").value));
}

// Supply the chart with a useful number immediately, then replace that
// startup estimate with live Nozzle Differential Pressure during spraying.
// The last valid spray pressure remains available after the event so the table
// never flashes blank while the controller is idle between tests.
function flowDisplayPressureContext(){
  const activeSpray = !!(status && status.sprayActive === true);
  const liveDp = status ? Number(status.nozzleDpPsi) : NaN;
  const liveModelValid = !status || status.flowModelValid !== false;
  if(activeSpray){
    if(!liveModelValid || !Number.isFinite(liveDp) || liveDp < 0) return {valid:false, dpPsi:NaN, live:false, source:"invalid"};
    lastSprayFlowDisplayDpPsi = liveDp;
    return {valid:true, dpPsi:liveDp, live:true, source:"live"};
  }
  if(Number.isFinite(lastSprayFlowDisplayDpPsi) && lastSprayFlowDisplayDpPsi >= 0){
    return {valid:true, dpPsi:lastSprayFlowDisplayDpPsi, live:false, source:"last"};
  }
  return {valid:true, dpPsi:FLOW_DISPLAY_STARTUP_DP_PSI, live:false, source:"startup"};
}
function flowDisplayPressureLabel(pressure){
  if(!pressure || !pressure.valid) return "pressure unavailable";
  if(pressure.source === "live") return "live spray pressure";
  if(pressure.source === "last") return "last spray pressure";
  return "startup estimate";
}

function cloneCurvePoints(points){
  return points.map(p => ({kpa:Number(p.kpa)||0, pct:Number(p.pct)||0}));
}

// The dropdown describes the two active MAP calibration values; it is not a
// separate setting. Match both numbers so a loaded or manually edited equation
// can never be shown as a different named sensor merely because that option was
// selected in the HTML.
function syncMapPresetSelection(){
  const select = $("mapPreset");
  if(!select) return;
  const active = ["mapLin","mapOff"].map(id => Number($(id).value));
  if(!active.every(Number.isFinite)){
    select.value = "";
    return;
  }
  const tolerance = [0.0005, 0.05];
  let match = "";
  for(const option of select.options){
    if(!option.value) continue;
    const preset = option.value.split(",").map(Number);
    if(preset.length === 2 && preset.every(Number.isFinite) &&
       preset.every((value,index) => Math.abs(value-active[index]) <= tolerance[index])){
      match = option.value;
      break;
    }
  }
  select.value = match;
}

// The dropdown describes the four active endpoint fields; it is not a separate
// setting. Match all four numbers so a saved/custom equation can never be shown
// as the default 300 PSI sensor merely because that option was selected in HTML.
function syncLinePresetSelection(){
  const select = $("linePreset");
  if(!select) return;
  const active = ["lineLowVolts","lineLowPsi","lineHighVolts","lineHighPsi"]
    .map(id => Number($(id).value));
  if(!active.every(Number.isFinite)){
    select.value = "";
    return;
  }
  const tolerance = [0.0005, 0.05, 0.0005, 0.05];
  let match = "";
  for(const option of select.options){
    if(!option.value) continue;
    const preset = option.value.split(",").map(Number);
    if(preset.length === 4 && preset.every(Number.isFinite) &&
       preset.every((value,index) => Math.abs(value-active[index]) <= tolerance[index])){
      match = option.value;
      break;
    }
  }
  select.value = match;
}

function applyDefaultSettings(){
  if(!cfg) return;
  pendingDefaultSettingsSave = true;
  cfg.nozzleRatedGphAt100Psi = DEFAULT_SETTINGS_PRESET.nozzleRatedGphAt100Psi;
  cfg.methanolPctVol = DEFAULT_SETTINGS_PRESET.methanolPctVol;
  cfg.targetClampPct = DEFAULT_SETTINGS_PRESET.targetClampPct;
  cfg.deliveryFaultMs = DEFAULT_SETTINGS_PRESET.deliveryFaultMs;
  cfg.nozzleMonitorArmTargetPct = DEFAULT_SETTINGS_PRESET.nozzleMonitorArmTargetPct;
  cfg.nozzleMonitorSettleMs = DEFAULT_SETTINGS_PRESET.nozzleMonitorSettleMs;
  cfg.timingCutAutoMs = DEFAULT_SETTINGS_PRESET.timingCutAutoMs;
  cfg.pressureReadyTimeoutMs = DEFAULT_SETTINGS_PRESET.pressureReadyTimeoutMs;
  cfg.sprayEnableLineTargetPsi = DEFAULT_SETTINGS_PRESET.sprayEnableLineTargetPsi;
  cfg.lvlDebounce = DEFAULT_SETTINGS_PRESET.lvlDebounce;
  cfg.mapLin = DEFAULT_SETTINGS_PRESET.mapLin;
  cfg.mapOff = DEFAULT_SETTINGS_PRESET.mapOff;
  cfg.lineLowVolts = DEFAULT_SETTINGS_PRESET.lineLowVolts;
  cfg.lineLowPsi = DEFAULT_SETTINGS_PRESET.lineLowPsi;
  cfg.lineHighVolts = DEFAULT_SETTINGS_PRESET.lineHighVolts;
  cfg.lineHighPsi = DEFAULT_SETTINGS_PRESET.lineHighPsi;
  cfg.mapDiv = DEFAULT_SETTINGS_PRESET.mapDiv;
  cfg.lineDiv = DEFAULT_SETTINGS_PRESET.lineDiv;
  cfg.sdbg = DEFAULT_SETTINGS_PRESET.sdbg;
  cfg.sper = DEFAULT_SETTINGS_PRESET.sper;
  cfg.curve = cloneCurvePoints(DEFAULT_SETTINGS_PRESET.curve);
  $("mapPreset").value = `${DEFAULT_SETTINGS_PRESET.mapLin},${DEFAULT_SETTINGS_PRESET.mapOff}`;
  $("linePreset").value = `${DEFAULT_SETTINGS_PRESET.lineLowVolts},${DEFAULT_SETTINGS_PRESET.lineLowPsi},${DEFAULT_SETTINGS_PRESET.lineHighVolts},${DEFAULT_SETTINGS_PRESET.lineHighPsi}`;
  populateCfg();
  renderTable();
  drawCurve();
  updateCurveTableLiveState();
  updateTargetClampFlow();
}

function calculateFlowModel(targetPct, nozzleDpPsi){
  const pct = Math.max(0, Math.min(100, Number(targetPct)||0));
  const dp = Math.max(0, Number(nozzleDpPsi)||0);
  const referenceGph = correctedNozzleReferenceGph();
  const targetGph = referenceGph * (pct / 100.0);
  const availableGph = dp > 0 ? referenceGph * Math.sqrt(dp / NOZZLE_REFERENCE_DP_PSI) : 0;
  const pressureScaledGph = availableGph * (pct / 100.0);
  return {targetGph, availableGph, pressureScaledGph};
}
function updateTargetClampFlow(){
  const targetPct = Number($("targetClampPct").value)||0;
  const pressure = flowDisplayPressureContext();
  $("targetClampPctFlow").textContent = pressure.valid
    ? `Estimated flow: ${fmt(calculateFlowModel(targetPct, pressure.dpPsi).pressureScaledGph,2)} GPH at ${fmt(pressure.dpPsi,0)} psi nozzle DP (${flowDisplayPressureLabel(pressure)}), ${fmt(targetPct,0)}% target`
    : "Flow estimate unavailable while the active pressure model is invalid";
}

async function apiGet(p){const r=await fetch(p,{cache:"no-store"}); if(!r.ok) throw new Error(await r.text()); return await r.json();}
async function apiPost(p,obj){const r=await fetch(p,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(obj)}); if(!r.ok) throw new Error(await r.text()); return await r.json();}
async function controllerReset(){
  try{ await apiPost("/api/reset", {}); }catch(e){}
  setTimeout(()=>location.reload(), 1400);
}

function populateCfg(){
  if(!cfg) return;
  $("nozzleRatedGphAt100Psi").value=cfg.nozzleRatedGphAt100Psi;
  $("methanolPctVol").value=cfg.methanolPctVol;
  $("targetClampPct").value=cfg.targetClampPct;
  $("deliveryFaultMs").value=cfg.deliveryFaultMs;
  $("nozzleMonitorArmTargetPct").value = cfg.nozzleMonitorArmTargetPct ?? DEFAULTS.nozzle_monitor_arm_target_pct;
  $("nozzleMonitorSettleMs").value = cfg.nozzleMonitorSettleMs ?? DEFAULTS.nozzle_monitor_settle_ms;
  $("timingCutAutoMs").value = cfg.timingCutAutoMs ?? DEFAULTS.timing_cut_auto_clear_ms;
  $("pressureReadyTimeoutMs").value = cfg.pressureReadyTimeoutMs ?? DEFAULTS.pressure_ready_timeout_ms;
  $("sprayEnableLineTargetPsi").value = cfg.sprayEnableLineTargetPsi ?? DEFAULTS.spray_enable_line_target_psi;
  $("lvlDebounce").value = cfg.lvlDebounce ?? DEFAULTS.level_debounce_ms;
  $("curveStart").value = cfg.curve[0]?.kpa ?? "";
  $("curveMax").value = cfg.curve[cfg.curve.length-1]?.kpa ?? "";

  $("tbPwmHz").value = cfg.tbPwmHz ?? 20;
  $("tbDutyPct").value = cfg.tbDutyPct ?? 65;
  $("tbBumpTimeMs").value = cfg.tbBumpTimeMs ?? 150;
  $("tbBrakeDebounceMs").value = cfg.tbBrakeDebounceMs ?? 30;
  $("tbRampEnabled").value = (cfg.tbRampEnabled ? "1" : "0");
  $("tbRampTimeMs").value = cfg.tbRampTimeMs ?? 30;
  $("tbMode").value = cfg.tbMode ?? 0;
  $("tbSafetyMaxOnMs").value = cfg.tbSafetyMaxOnMs ?? 2000;

  $("mapLin").value=cfg.mapLin;
  $("mapOff").value=cfg.mapOff;
  syncMapPresetSelection();
  $("lineLowVolts").value=cfg.lineLowVolts;
  $("lineLowPsi").value=cfg.lineLowPsi;
  $("lineHighVolts").value=cfg.lineHighVolts;
  $("lineHighPsi").value=cfg.lineHighPsi;
  syncLinePresetSelection();

  $("wifiMode").value = Math.min(1, Math.max(0, Number(cfg.wifiMode) || 0));
  $("apSsid").value=cfg.apSsid||"";
  $("apPass").value=cfg.apPass||"";
  $("mdnsHost").value=cfg.mdnsHost||"";
  $("staSsid").value=cfg.staSsid||"";
  $("staPass").value=cfg.staPass||"";

  $("forcePumpMode").value=cfg.forcePumpMode;
  $("forceSolenoidMode").value=cfg.forceSolenoidMode;
  $("forceMapKpa").value = (cfg.forceMapKpa>=0) ? cfg.forceMapKpa : "";
  $("forceLinePsi").value = (cfg.forceLinePsi>=0) ? cfg.forceLinePsi : "";
  $("forceBaroKpa").value = (cfg.forceBaroKpa>=0) ? cfg.forceBaroKpa : "";
  $("forceNozzleDpPsi").value = (cfg.forceNozzleDpPsi>=0) ? cfg.forceNozzleDpPsi : "";
  $("forceLevel").value = cfg.forceLevel ?? 0;
  setSensorForceMode("forceMapMode", cfg.forceMapKpa);
  setSensorForceMode("forceLineMode", cfg.forceLinePsi);
  setSensorForceMode("forceBaroMode", cfg.forceBaroKpa);
  setSensorForceMode("forceNozzleDpMode", cfg.forceNozzleDpPsi);
  $("forceTbBrake").value = cfg.forceTbBrake ?? 0;
  $("forceTbBump").value = cfg.forceTbBump ?? 0;
  $("forceTbArm").value = cfg.forceTbArm ?? 0;
  $("forceTbMode").value = cfg.forceTbMode ?? 0;
  $("forceTbOutput").value = cfg.forceTbOutput ?? 0;
  $("forceTbDutyPct").value = ((cfg.forceTbDutyPct ?? -1) >= 0) ? cfg.forceTbDutyPct : "";
  forceBoostCut = !!cfg.forceBoostCut;
  forceTimingCut = !!cfg.forceTimingCut;
  forceNozzleDeliveryFault = !!cfg.forceNozzleDeliveryFault;
  forceSprayResponseFault = !!cfg.forceSprayResponseFault;
  forceNozzleRestrictionWarning = !!cfg.forceNozzleRestrictionWarning;
  forceMapSensorElectricalFault = !!cfg.forceMapSensorElectricalFault;
  forceLineSensorElectricalFault = !!cfg.forceLineSensorElectricalFault;
  forceNozzleDeliveryBypass = !!cfg.nozzleDeliveryBypass;
  forceSprayResponseBypass = !!cfg.sprayResponseBypass;
  forceLowLevelSafetyBypass = !!cfg.lowLevelSafetyBypass;
  forceMapSensorMonitorBypass = !!cfg.mapSensorMonitorBypass;
  forceLineSensorMonitorBypass = !!cfg.lineSensorMonitorBypass;
  forceDegradedLinearSprayMode = !!cfg.degradedLinearSprayMode;
  forceSensorFaultSafetyBypass = !!cfg.sensorFaultSafetyBypass;
  forceNozzleRestrictionMonitorBypass = !!cfg.nozzleRestrictionMonitorBypass;
  updateLatchButtons();
  refreshTestForceRows();

  $("mapDivRatio").value = cfg.mapDiv ?? DEFAULTS.map_div_ratio;
  $("lineDivRatio").value = cfg.lineDiv ?? DEFAULTS.line_div_ratio;
  updateFitExpectedTables();
  updateSensorQuickCheckTable();
  $("serialDebug").value = (cfg.sdbg ?? DEFAULTS.serial_debug_enable) ? "1" : "0";
  $("serialPeriod").value = cfg.sper ?? DEFAULTS.serial_status_period_ms;
}

function readCurveAt(kpa){
  const pts=cfg.curve;
  if(kpa < pts[0].kpa) return 0;
  for(let i=0;i<pts.length-1;i++){
    const a=pts[i], b=pts[i+1];
    if(kpa<=b.kpa){
      const t=(kpa-a.kpa)/Math.max(1e-6,(b.kpa-a.kpa));
      return a.pct + t*(b.pct-a.pct);
    }
  }
  return pts[pts.length-1].pct;
}

// Return true only while the controller can actually use Degraded Relay Spray Mode.
// The saved switch by itself is not enough: line pressure must be in a confirmed
// electrical fault and MAP must remain healthy.
function degradedCurveDisplayActive(){
  return !!(status && status.degradedLinearSprayMode && status.lineSensorElectricalFault && !status.mapSensorElectricalFault);
}

// Mirror the firmware's degraded binary relay command. This is
// display-only and never writes these values into the saved ten-point curve.
function degradedCurveDutyAt(kpa){
  if(!cfg || !Array.isArray(cfg.curve) || cfg.curve.length < 1) return 0;
  const startKpa = Number(cfg.curve[0].kpa);
  const mapKpa = Number(kpa);
  return Number.isFinite(startKpa) && Number.isFinite(mapKpa) && mapKpa >= startKpa ? 100 : 0;
}

// Keep the graph, table, and summary gauges honest about which spray mode the
// controller is currently using. Normal wording returns automatically when the
// isolated line-sensor degraded mode is no longer effective.
function updateCurveModeLabels(degraded){
  setText("curveModeHelp", degraded
    ? "Degraded Relay Spray Mode: pump OFF below Curve Start and fully ON above it. No pressure proof or speed ramp is available."
    : "The curve sets the spray request and minimum-flow requirement. Relay ON always supplies full pump power; the percentage does not regulate speed.");
  setText("curveValueHeader", degraded ? "Relay Command (%)" : "Minimum Flow (%)");
  setText("curveFlowHeader", degraded ? "Flow Estimate Unavailable" : "Minimum Flow (GPH)");
  setText("curvePctLabel", degraded ? "Relay Command @ MAP" : "Flow Requirement @ MAP");
  setText("curveClampLabel", degraded ? "Target Clamp (ignored)" : "Flow Requirement Clamp");
  setText("clampPctUnit", degraded ? "" : " %");
}

function renderTable(){
  if(!cfg) return;
  const tb=$("curveTable").querySelector("tbody");
  tb.innerHTML="";
  cfg.curve.forEach((p,i)=>{
    const tr=document.createElement("tr");
    tr.dataset.index = String(i);
    tr.innerHTML=`<td class="curve-kpa" style="padding:4px 6px;border-bottom:1px solid var(--border)">${p.kpa}</td>
                  <td class="curve-duty" style="padding:4px 6px;border-bottom:1px solid var(--border)"></td>
                  <td class="curve-flow" style="padding:4px 6px;border-bottom:1px solid var(--border)"></td>`;
    tb.appendChild(tr);
  });
  updateCurveTableLiveState();
}

function getCurveTableReferenceKpa(){
  if(hoverKpa !== undefined) return hoverKpa;
  const liveKpa = status && isFinite(Number(status.mapKpa)) ? Number(status.mapKpa) : NaN;
  return liveKpa;
}

function updateCurveTableLiveState(){
  if(!cfg) return;
  const tb = $("curveTable")?.querySelector("tbody");
  if(!tb) return;
  const degraded = degradedCurveDisplayActive();
  updateCurveModeLabels(degraded);
  const pressure = flowDisplayPressureContext();
  const clamp = readPersistentNumber("targetClampPct", 100);
  const refKpa = getCurveTableReferenceKpa();
  let activeIndex = -1;
  let activeDist = Infinity;
  if(isFinite(refKpa)){
    cfg.curve.forEach((p,i)=>{
      const dist = Math.abs(p.kpa - refKpa);
      if(dist < activeDist){
        activeDist = dist;
        activeIndex = i;
      }
    });
  }
  Array.from(tb.querySelectorAll("tr")).forEach((tr, i)=>{
    const p = cfg.curve[i];
    if(!p) return;
    const isClamped = !degraded && p.pct > clamp;
    const duty = degraded ? degradedCurveDutyAt(p.kpa) : Math.min(p.pct, clamp);
    const f = degraded || !pressure.valid ? null : calculateFlowModel(duty, pressure.dpPsi);
    const dutyCell = tr.querySelector(".curve-duty");
    const flowCell = tr.querySelector(".curve-flow");
    if(dutyCell){
      dutyCell.innerHTML = degraded
        ? fmt(duty,1)
        : `${p.pct}${isClamped ? '<span class="badge warn" style="margin-left:6px">CLAMP</span>' : ''}`;
    }
    if(flowCell) flowCell.textContent = degraded || !f ? "--" : fmt(f.pressureScaledGph,2);
    tr.classList.toggle("active", i === activeIndex);
  });
}

function applyCurveRangeFromInputs(){
  if(!cfg) return false;
  const cStart = Number($("curveStart").value);
  const cMax = Number($("curveMax").value);
  if(!isFinite(cStart) || !isFinite(cMax) || cMax <= cStart) return false;
  const pts = cfg.curve;
  const span = cMax - cStart;
  const y0 = pts[0].pct;
  const yN = pts[pts.length-1].pct;
  for(let i=0;i<pts.length;i++){
    const t = i/(pts.length-1);
    const eased = 0.5 - 0.5 * Math.cos(Math.PI * t);
    pts[i].kpa = Math.round(cStart + (span * t));
    pts[i].pct = Math.round(y0 + (yN - y0) * eased);
  }
  return true;
}

let cfg=null, status=null;
let pollBusy=false;
const testForceDraftFields=new Set();
let dragPt=-1;
let dragMinX=0, dragMaxX=0;
let hoverKpa=undefined;
let forceBoostCut=false;
let forceTimingCut=false;
let forceNozzleDeliveryFault=false;
let forceSprayResponseFault=false;
let forceNozzleRestrictionWarning=false;
let forceMapSensorElectricalFault=false;
let forceLineSensorElectricalFault=false;
let forceNozzleDeliveryBypass=false;
let forceSprayResponseBypass=false;
let forceLowLevelSafetyBypass=false;
let forceMapSensorMonitorBypass=false;
let forceLineSensorMonitorBypass=false;
let forceDegradedLinearSprayMode=false;
let forceSensorFaultSafetyBypass=false;
let forceNozzleRestrictionMonitorBypass=false;
let pendingDefaultSettingsSave=false;
let ws=null;
let wsConnected=false;
let wsRetryMs=500;
let lastWsMsgMs=0;
let calGaugeMapFilt=null;
let calGaugeLineFilt=null;
let calGaugeLastMs=0;
const CAL_GAUGE_TAU_MS = 350;
const wsBadgeOn = ()=>{ const b=$("wsBadge"); if(b){ b.textContent="Connected"; b.className="badge net-pill ok"; } };
const wsBadgeOff = ()=>{ const b=$("wsBadge"); if(b){ b.textContent="Disconnected"; b.className="badge net-pill bad"; } };
const wsBadgeStale = ()=>{ const b=$("wsBadge"); if(b){ b.textContent="Disconnected"; b.className="badge net-pill bad"; } };
const WS_STALE_MS = 2000;
const WS_OFF_MS = 8000;
function updateWsBadge(){
  if(!wsConnected){
    wsBadgeOff();
    return;
  }
  const age = Date.now() - (lastWsMsgMs || 0);
  if(age > WS_OFF_MS){
    wsConnected = false;
    wsBadgeOff();
    try{ if(ws) ws.close(); }catch(e){}
    ws = null;
    return;
  }
  if(age > WS_STALE_MS){
    wsBadgeStale();
  }else{
    wsBadgeOn();
  }
}

function updateLatchButtons(){
  const bBoost = $("btnBoostCut");
  const bTiming = $("btnTimingCut");
  const bNozzleDeliveryFault = $("btnNozzleDeliveryFault");
  const bSprayResponseFault = $("btnSprayResponseFault");
  const bNozzleRestrictionWarning = $("btnNozzleRestrictionWarning");
  const bMapSensorElectricalFault = $("btnMapSensorElectricalFault");
  const bLineSensorElectricalFault = $("btnLineSensorElectricalFault");
  const bNozzleDeliveryBypass = $("btnNozzleDeliveryBypass");
  const bSprayResponseBypass = $("btnSprayResponseBypass");
  const bLowLevelSafetyBypass = $("btnLowLevelSafetyBypass");
  const bMapSensorMonitorBypass = $("btnMapSensorMonitorBypass");
  const bLineSensorMonitorBypass = $("btnLineSensorMonitorBypass");
  const bDegradedLinearSprayMode = $("btnDegradedLinearSprayMode");
  const bSensorFaultSafetyBypass = $("btnSensorFaultSafetyBypass");
  const bNozzleRestrictionMonitorBypass = $("btnNozzleRestrictionMonitorBypass");
  const boostActive = !!forceBoostCut;
  const timingActive = !!forceTimingCut;
  const nozzleDeliveryFaultActive = !!forceNozzleDeliveryFault;
  const sprayResponseFaultActive = !!forceSprayResponseFault;
  const nozzleRestrictionWarningActive = !!forceNozzleRestrictionWarning;
  const mapSensorElectricalFaultActive = !!forceMapSensorElectricalFault;
  const lineSensorElectricalFaultActive = !!forceLineSensorElectricalFault;
  const nozzleDeliveryBypassActive = !!(forceNozzleDeliveryBypass || (status && status.nozzleDeliveryBypass));
  const sprayResponseBypassActive = !!(forceSprayResponseBypass || (status && status.sprayResponseBypass));
  const lowLevelSafetyBypassActive = !!(forceLowLevelSafetyBypass || (status && status.lowLevelSafetyBypass));
  const mapSensorMonitorBypassActive = !!(forceMapSensorMonitorBypass || (status && status.mapSensorMonitorBypass));
  const lineSensorMonitorBypassActive = !!(forceLineSensorMonitorBypass || (status && status.lineSensorMonitorBypass));
  const degradedLinearSprayModeActive = !!(forceDegradedLinearSprayMode || (status && status.degradedLinearSprayMode));
  const sensorFaultSafetyBypassActive = !!(forceSensorFaultSafetyBypass || (status && status.sensorFaultSafetyBypass));
  const nozzleRestrictionMonitorBypassActive = !!(forceNozzleRestrictionMonitorBypass || (status && status.nozzleRestrictionMonitorBypass));
  if(bBoost){
    bBoost.classList.toggle("active", !!boostActive);
    bBoost.textContent = `Manual Boost Cut: ${boostActive ? "ON" : "OFF"}`;
  }
  if(bTiming){
    bTiming.classList.toggle("active", !!timingActive);
    bTiming.textContent = `Manual Timing Cut: ${timingActive ? "ON" : "OFF"}`;
  }
  if(bNozzleDeliveryFault){
    bNozzleDeliveryFault.classList.toggle("active", nozzleDeliveryFaultActive);
    bNozzleDeliveryFault.textContent = `Nozzle Delivery Fault: ${nozzleDeliveryFaultActive ? "ON" : "OFF"}`;
  }
  if(bSprayResponseFault){
    bSprayResponseFault.classList.toggle("active", sprayResponseFaultActive);
    bSprayResponseFault.textContent = `Spray Response Fault: ${sprayResponseFaultActive ? "ON" : "OFF"}`;
  }
  if(bNozzleRestrictionWarning){
    bNozzleRestrictionWarning.classList.toggle("active", nozzleRestrictionWarningActive);
    bNozzleRestrictionWarning.textContent = `Nozzle Restriction Warning: ${nozzleRestrictionWarningActive ? "ON" : "OFF"}`;
  }
  if(bMapSensorElectricalFault){
    bMapSensorElectricalFault.classList.toggle("active", mapSensorElectricalFaultActive);
    bMapSensorElectricalFault.textContent = `MAP Sensor Electrical Fault: ${mapSensorElectricalFaultActive ? "ON" : "OFF"}`;
  }
  if(bLineSensorElectricalFault){
    bLineSensorElectricalFault.classList.toggle("active", lineSensorElectricalFaultActive);
    bLineSensorElectricalFault.textContent = `Line-Pressure Sensor Electrical Fault: ${lineSensorElectricalFaultActive ? "ON" : "OFF"}`;
  }
  if(bNozzleDeliveryBypass){
    bNozzleDeliveryBypass.classList.toggle("active", nozzleDeliveryBypassActive);
    bNozzleDeliveryBypass.textContent = `Nozzle Delivery Safety Bypass: ${nozzleDeliveryBypassActive ? "ON" : "OFF"}`;
  }
  if(bSprayResponseBypass){
    bSprayResponseBypass.classList.toggle("active", sprayResponseBypassActive);
    bSprayResponseBypass.textContent = `Spray Response Safety Bypass: ${sprayResponseBypassActive ? "ON" : "OFF"}`;
  }
  if(bLowLevelSafetyBypass){
    bLowLevelSafetyBypass.classList.toggle("active", lowLevelSafetyBypassActive);
    bLowLevelSafetyBypass.textContent = `Low Level Safety: ${lowLevelSafetyBypassActive ? "ON" : "OFF"}`;
  }
  if(bMapSensorMonitorBypass){
    bMapSensorMonitorBypass.classList.toggle("active", mapSensorMonitorBypassActive);
    bMapSensorMonitorBypass.textContent = `MAP Sensor Safety Bypass: ${mapSensorMonitorBypassActive ? "ON" : "OFF"}`;
  }
  if(bLineSensorMonitorBypass){
    bLineSensorMonitorBypass.classList.toggle("active", lineSensorMonitorBypassActive);
    bLineSensorMonitorBypass.textContent = `Line-Pressure Sensor Safety Bypass: ${lineSensorMonitorBypassActive ? "ON" : "OFF"}`;
  }
  if(bDegradedLinearSprayMode){
    bDegradedLinearSprayMode.classList.toggle("active", degradedLinearSprayModeActive);
    bDegradedLinearSprayMode.textContent = `Degraded Relay Spray Mode: ${degradedLinearSprayModeActive ? "ON" : "OFF"}`;
  }
  if(bSensorFaultSafetyBypass){
    bSensorFaultSafetyBypass.classList.toggle("active", sensorFaultSafetyBypassActive);
    bSensorFaultSafetyBypass.textContent = `Combined Sensor-Fault Bypass: ${sensorFaultSafetyBypassActive ? "ON" : "OFF"}`;
  }
  if(bNozzleRestrictionMonitorBypass){
    bNozzleRestrictionMonitorBypass.classList.toggle("active", nozzleRestrictionMonitorBypassActive);
    bNozzleRestrictionMonitorBypass.textContent = "Automatic Restriction Monitor: DISABLED (RELAY)";
  }
}

async function toggleBoostCut(){
  forceBoostCut = !forceBoostCut;
  await apiPost("/api/config", {forceBoostCut});
  if(cfg){ cfg.forceBoostCut = forceBoostCut; }
  updateLatchButtons();
  await poll();
}
async function toggleTimingCut(){
  forceTimingCut = !forceTimingCut;
  await apiPost("/api/config", {forceTimingCut});
  if(cfg){ cfg.forceTimingCut = forceTimingCut; }
  updateLatchButtons();
  await poll();
}
async function toggleNozzleDeliveryFault(){
  forceNozzleDeliveryFault = !forceNozzleDeliveryFault;
  await apiPost("/api/config", {forceNozzleDeliveryFault});
  if(cfg){ cfg.forceNozzleDeliveryFault = forceNozzleDeliveryFault; }
  updateLatchButtons();
  await poll();
}
async function toggleSprayResponseFault(){
  forceSprayResponseFault = !forceSprayResponseFault;
  await apiPost("/api/config", {forceSprayResponseFault});
  if(cfg){ cfg.forceSprayResponseFault = forceSprayResponseFault; }
  updateLatchButtons();
  await poll();
}
async function toggleNozzleRestrictionWarning(){
  forceNozzleRestrictionWarning = !forceNozzleRestrictionWarning;
  await apiPost("/api/config", {forceNozzleRestrictionWarning});
  if(cfg){ cfg.forceNozzleRestrictionWarning = forceNozzleRestrictionWarning; }
  updateLatchButtons();
  await poll();
}
async function toggleMapSensorElectricalFault(){
  forceMapSensorElectricalFault = !forceMapSensorElectricalFault;
  await apiPost("/api/config", {forceMapSensorElectricalFault});
  if(cfg){ cfg.forceMapSensorElectricalFault = forceMapSensorElectricalFault; }
  updateLatchButtons();
  await poll();
}
async function toggleLineSensorElectricalFault(){
  forceLineSensorElectricalFault = !forceLineSensorElectricalFault;
  await apiPost("/api/config", {forceLineSensorElectricalFault});
  if(cfg){ cfg.forceLineSensorElectricalFault = forceLineSensorElectricalFault; }
  updateLatchButtons();
  await poll();
}
async function toggleNozzleDeliveryBypass(){
  forceNozzleDeliveryBypass = !forceNozzleDeliveryBypass;
  updateLatchButtons();
  await apiPost("/api/config", {nozzleDeliveryBypass: forceNozzleDeliveryBypass});
  if(cfg){ cfg.nozzleDeliveryBypass = forceNozzleDeliveryBypass; }
  updateLatchButtons();
  await poll();
}
async function toggleSprayResponseBypass(){
  forceSprayResponseBypass = !forceSprayResponseBypass;
  updateLatchButtons();
  await apiPost("/api/config", {sprayResponseBypass: forceSprayResponseBypass});
  if(cfg){ cfg.sprayResponseBypass = forceSprayResponseBypass; }
  updateLatchButtons();
  await poll();
}
async function toggleLowLevelSafetyBypass(){
  forceLowLevelSafetyBypass = !forceLowLevelSafetyBypass;
  updateLatchButtons();
  await apiPost("/api/config", {lowLevelSafetyBypass: forceLowLevelSafetyBypass});
  if(cfg){ cfg.lowLevelSafetyBypass = forceLowLevelSafetyBypass; }
  updateLatchButtons();
  await poll();
}
async function toggleMapSensorMonitorBypass(){
  forceMapSensorMonitorBypass = !forceMapSensorMonitorBypass;
  updateLatchButtons();
  await apiPost("/api/config", {mapSensorMonitorBypass: forceMapSensorMonitorBypass});
  if(cfg){ cfg.mapSensorMonitorBypass = forceMapSensorMonitorBypass; }
  updateLatchButtons();
  await poll();
}
async function toggleLineSensorMonitorBypass(){
  forceLineSensorMonitorBypass = !forceLineSensorMonitorBypass;
  updateLatchButtons();
  await apiPost("/api/config", {lineSensorMonitorBypass: forceLineSensorMonitorBypass});
  if(cfg){ cfg.lineSensorMonitorBypass = forceLineSensorMonitorBypass; }
  updateLatchButtons();
  await poll();
}
async function toggleSensorFaultSafetyBypass(){
  forceSensorFaultSafetyBypass = !forceSensorFaultSafetyBypass;
  updateLatchButtons();
  await apiPost("/api/config", {sensorFaultSafetyBypass: forceSensorFaultSafetyBypass});
  if(cfg){ cfg.sensorFaultSafetyBypass = forceSensorFaultSafetyBypass; }
  updateLatchButtons();
  await poll();
}
async function toggleDegradedLinearSprayMode(){
  forceDegradedLinearSprayMode = !forceDegradedLinearSprayMode;
  updateLatchButtons();
  await apiPost("/api/config", {degradedLinearSprayMode: forceDegradedLinearSprayMode});
  if(cfg){ cfg.degradedLinearSprayMode = forceDegradedLinearSprayMode; }
  updateLatchButtons();
  await poll();
}
async function toggleNozzleRestrictionMonitorBypass(){
  forceNozzleRestrictionMonitorBypass = !forceNozzleRestrictionMonitorBypass;
  updateLatchButtons();
  await apiPost("/api/config", {nozzleRestrictionMonitorBypass: forceNozzleRestrictionMonitorBypass});
  if(cfg){ cfg.nozzleRestrictionMonitorBypass = forceNozzleRestrictionMonitorBypass; }
  updateLatchButtons();
  await poll();
}
async function factoryReset(){
  if(!confirm("ARE YOU SURE? Factory Reset erases ALL controller settings, sensor calibration, saved tests, fault history, learned pump trims and Wi-Fi settings, then restarts. Continue?")) return;
  try {
    await apiPost("/api/factory-reset", {confirm:"RESET"});
    alert("Factory reset accepted. The controller is restarting with factory settings. Reconnect using its factory Wi-Fi configuration.");
  } catch(error) { alert("Factory reset was not confirmed: " + error.message); }
}
async function resetPumpTrims(){
  alert("Pump learning and trim resets are disabled in relay mode. Saved motor-driver trims are retained.");
}

function drawCurve(){
  const c=$("curve");
  const ctx=c.getContext("2d");
  const w=c.width=c.clientWidth*2;
  const h=c.height=c.clientHeight*2;
  const degraded = degradedCurveDisplayActive();
  updateCurveModeLabels(degraded);

  ctx.clearRect(0,0,w,h);
  ctx.lineWidth=3;

  const pad=70;
  ctx.strokeStyle="#262b33";
  ctx.beginPath();
  ctx.moveTo(pad,h-pad); ctx.lineTo(w-pad,h-pad); // x
  ctx.moveTo(pad,h-pad); ctx.lineTo(pad,pad);     // y
  ctx.stroke();

  ctx.fillStyle="#9aa1ae";
  ctx.font="24px system-ui";
  ctx.fillText("MAP kPa", w/2-50, h-18);
  ctx.save();
  ctx.translate(22,h/2+50);
  ctx.rotate(-Math.PI/2);
  ctx.fillText(degraded ? "Pump Duty %" : "Estimated Flow (GPH)",0,0);
  ctx.restore();

  if(!cfg) return;
  const pts=cfg.curve;

  const minX=pts[0].kpa, maxX=pts[pts.length-1].kpa;
  const clampVal = readPersistentNumber("targetClampPct", 100);
  const minY=0, maxY=100;
  const pressure = flowDisplayPressureContext();
  const maxFlowGph = pressure.valid ? calculateFlowModel(100, pressure.dpPsi).availableGph : 0;

  function x(kpa){return pad + (kpa-minX)/(maxX-minX||1)*(w-2*pad);}
  function y(pct){return (h-pad) - (pct-minY)/(maxY-minY||1)*(h-2*pad);}

  ctx.lineWidth=1;
  ctx.strokeStyle="#171b22";
  for(let i=0;i<=5;i++){
    const yy=pad + i*(h-2*pad)/5;
    ctx.beginPath(); ctx.moveTo(pad,yy); ctx.lineTo(w-pad,yy); ctx.stroke();
    const pctVal = Math.round(100 - i*20);
    const val = degraded ? pctVal.toString() : (pressure.valid ? fmt(maxFlowGph * pctVal / 100.0,1) : "--");
    ctx.fillStyle="#55606e"; ctx.font="18px system-ui";
    ctx.fillText(val.toString(), pad-42, yy+6);
  }
  for(let i=0;i<=5;i++){
    const xx=pad + i*(w-2*pad)/5;
    ctx.beginPath(); ctx.moveTo(xx,pad); ctx.lineTo(xx,h-pad); ctx.stroke();
    const val = Math.round((minX + (maxX-minX)*(i/5)) * 10) / 10;
    ctx.fillStyle="#55606e"; ctx.font="18px system-ui";
    ctx.fillText(val.toString(), xx-14, h-pad+32);
  }

  if(!degraded){
    ctx.fillStyle = pressure.valid && pressure.live ? "#00e676" : "#9aa1ae";
    ctx.font="18px system-ui";
    const scaleText = pressure.valid
      ? `Estimated max ${fmt(maxFlowGph,2)} GPH @ ${fmt(pressure.dpPsi,0)} psi nozzle DP (${flowDisplayPressureLabel(pressure)})`
      : "Flow estimate unavailable";
    ctx.fillText(scaleText, pad, pad-16);
  }

  if(!degraded){
    const clampY = y(Math.min(100, Math.max(0, clampVal)));
    ctx.strokeStyle="#ffb300"; ctx.setLineDash([8,6]); ctx.lineWidth=2;
    ctx.beginPath(); ctx.moveTo(pad, clampY); ctx.lineTo(w-pad, clampY); ctx.stroke();
    ctx.setLineDash([]);
    ctx.fillStyle="#ffb300"; ctx.font="18px system-ui";
    ctx.fillText(`Clamp ${Math.round(clampVal)}%`, w-pad-120, clampY-6);
  }

  ctx.lineWidth=4;
  ctx.strokeStyle="#00e676";
  ctx.beginPath();
  if(degraded){
    ctx.moveTo(x(pts[0].kpa),y(20));
    ctx.lineTo(x(pts[pts.length-1].kpa),y(100));
  }else{
    ctx.moveTo(x(pts[0].kpa),y(Math.min(pts[0].pct, clampVal)));
    for(let i=1;i<pts.length;i++) ctx.lineTo(x(pts[i].kpa),y(Math.min(pts[i].pct, clampVal)));
  }
  ctx.stroke();

  const visiblePointIndexes = degraded ? [0, pts.length-1] : pts.map((_,i)=>i);
  visiblePointIndexes.forEach(i=>{
    ctx.fillStyle="#00c853";
    const pointPct = degraded ? degradedCurveDutyAt(pts[i].kpa) : Math.min(pts[i].pct, clampVal);
    ctx.beginPath(); ctx.arc(x(pts[i].kpa),y(pointPct),10,0,Math.PI*2); ctx.fill();
    ctx.strokeStyle="#0b0d10"; ctx.lineWidth=3;
    ctx.stroke();
  });

  if(status){
    const mkpa = (status.mapKpa!==undefined && status.mapKpa !== null) ? status.mapKpa : (status.mapKpaRaw||0);
    const cp=degraded ? degradedCurveDutyAt(mkpa) : Math.min(readCurveAt(mkpa), clampVal);
    ctx.strokeStyle="#ffb300"; ctx.lineWidth=3;
    ctx.beginPath(); ctx.arc(x(mkpa),y(cp),12,0,Math.PI*2); ctx.stroke();
  }

  if(hoverKpa!==undefined){
    const hk=hoverKpa;
    const hv=degraded ? degradedCurveDutyAt(hk) : Math.min(readCurveAt(hk), clampVal);
    ctx.strokeStyle="#00c853"; ctx.lineWidth=2;
    ctx.beginPath(); ctx.moveTo(x(hk),pad); ctx.lineTo(x(hk),h-pad); ctx.stroke();
    ctx.beginPath(); ctx.arc(x(hk),y(hv),10,0,Math.PI*2); ctx.stroke();
    const text = degraded
      ? `${fmt(hk,1)} kPa | ${fmt(hv,1)} % relay command (degraded)`
      : pressure.valid
        ? `${fmt(hk,1)} kPa | ${fmt(maxFlowGph * hv / 100.0,2)} GPH estimated (${fmt(hv,1)}% target @ ${fmt(pressure.dpPsi,0)} psi nozzle DP)`
        : `${fmt(hk,1)} kPa | flow estimate unavailable`;
    ctx.font="20px system-ui";
    const tw = ctx.measureText(text).width;
    const padBox = 8;
    const bx = x(hk) - tw/2 - padBox;
    const by = y(hv) - 34;
    const bw = tw + padBox*2;
    const bh = 26 + padBox;
    ctx.fillStyle="rgba(0,0,0,0.8)";
    ctx.strokeStyle="#00c853";
    ctx.lineWidth=2;
    roundRect(ctx, bx, by, bw, bh, 8, true, true);
    ctx.fillStyle="#00e676";
    ctx.fillText(text, bx+padBox, by+padBox+16);
  }
}

function roundRect(ctx, x, y, w, h, r, fill, stroke){
  if(w<2*r) r=w/2;
  if(h<2*r) r=h/2;
  ctx.beginPath();
  ctx.moveTo(x+r, y);
  ctx.arcTo(x+w, y,   x+w, y+h, r);
  ctx.arcTo(x+w, y+h, x,   y+h, r);
  ctx.arcTo(x,   y+h, x,   y,   r);
  ctx.arcTo(x,   y,   x+w, y,   r);
  ctx.closePath();
  if(fill) ctx.fill();
  if(stroke) ctx.stroke();
}

function canvasToPoint(ev){
  const c=$("curve"); const r=c.getBoundingClientRect();
  const px=(ev.clientX-r.left)/r.width;
  const py=(ev.clientY-r.top)/r.height;
  return {px,py};
}

function hitTest(ev){
  const c=$("curve"); const r=c.getBoundingClientRect();
  const pts=cfg.curve;
  const minX=pts[0].kpa, maxX=pts[pts.length-1].kpa;

  const w=r.width*2, h=r.height*2;
  const pad=70;

  const mx=((ev.clientX-r.left)/r.width)*w;
  const my=((ev.clientY-r.top)/r.height)*h;

  const clampVal = readPersistentNumber("targetClampPct", 100);
  function px(kpa){return pad + (kpa-minX)/(maxX-minX||1)*(w-2*pad);}
  function py(pct){return (h-pad) - (pct/100)*(h-2*pad);}

  let bestI=-1, bestD2=1e18;
  for(let i=0;i<pts.length;i++){
    const dx=px(pts[i].kpa)-mx;
    const dy=py(Math.min(pts[i].pct, clampVal))-my;
    const d2=dx*dx + dy*dy;
    if(d2<bestD2){bestD2=d2; bestI=i;}
  }

  const hitR=28; // internal px (canvas is 2x)
  return (bestD2 < hitR*hitR) ? bestI : -1;
}

function onDown(ev){
  // The degraded graph is a temporary calculated view. Prevent its two visible
  // endpoints from being mistaken for editable normal-curve percentage points.
  if(!cfg || degradedCurveDisplayActive()) return;
  const i=hitTest(ev);
  if(i>=0){
    dragPt=i;
    dragMinX=cfg.curve[0].kpa;
    dragMaxX=cfg.curve[cfg.curve.length-1].kpa;
    try { $("curve").setPointerCapture(ev.pointerId); } catch(e){}
    ev.preventDefault();
  }
}
function onMove(ev){
  if(dragPt<0||!cfg) return;
  if(degradedCurveDisplayActive()){
    dragPt=-1;
    return;
  }
  const c=$("curve"); const r=c.getBoundingClientRect();
  const w=r.width*2, h=r.height*2;
  const pad=70;

  const mx=((ev.clientX-r.left)/r.width)*w;
  const my=((ev.clientY-r.top)/r.height)*h;

  let pct=((h-pad)-my)/(h-2*pad||1)*100;
  pct=Math.max(0,Math.min(100,pct));

  let kpa=dragMinX + ((mx-pad)/(w-2*pad||1))*(dragMaxX-dragMinX);
  kpa=Math.max(dragMinX,Math.min(dragMaxX,kpa));

  const pts=cfg.curve;
  const minSpacing=1;
  const prevK = (dragPt>0) ? (pts[dragPt-1].kpa + minSpacing) : -1e9;
  const nextK = (dragPt<pts.length-1) ? (pts[dragPt+1].kpa - minSpacing) : 1e9;
  kpa=Math.max(prevK,Math.min(nextK,kpa));

  pts[dragPt].kpa=Math.round(kpa);
  pts[dragPt].pct=Math.round(pct);
  $("curveStart").value = pts[0].kpa;
  $("curveMax").value = pts[pts.length-1].kpa;
  drawCurve();
  renderTable();
  ev.preventDefault();
}
function onUp(ev){
  if(dragPt>=0){
    try { $("curve").releasePointerCapture(ev.pointerId); } catch(e){}
  }
  dragPt=-1;
  clearHover();
}

function onHover(ev){
  if(!cfg) return;
  const c=$("curve"); const r=c.getBoundingClientRect();
  const w=r.width*2, h=r.height*2, pad=70;
  const mx=((ev.clientX-r.left)/r.width)*w;
  const pts=cfg.curve;
  const minX=pts[0].kpa, maxX=pts[pts.length-1].kpa;
  const kpa=minX + (Math.max(0,Math.min(w-2*pad,mx-pad))/(w-2*pad||1))*(maxX-minX||1);
  hoverKpa=kpa;
  drawCurve();
  updateCurveTableLiveState();
}

function clearHover(){
  hoverKpa=undefined;
  drawCurve();
  updateCurveTableLiveState();
}

async function loadCfg(){
  cfg=await apiGet("/api/config");
  pendingDefaultSettingsSave = false;
  populateCfg();
  renderTable();
  drawCurve();
  updateCurveTableLiveState();
}

function smoothCalGauge(prev, raw, alpha){
  if(prev===null || !isFinite(prev) || !isFinite(raw)) return raw;
  return prev + ((raw - prev) * alpha);
}

function syncTestForceInputFromStatus(id, value, blankWhenNegative=false){
  if(value === undefined || value === null) return;
  if(cfg){ cfg[id] = value; }
  const el = $(id);
  if(!el || document.activeElement === el || testForceDraftFields.has(id)) return;
  const num = Number(value);
  el.value = (blankWhenNegative && isFinite(num) && num < 0) ? "" : String(value);
}

function syncTestForceInputsFromStatus(s){
  syncTestForceInputFromStatus("forcePumpMode", s.forcePumpMode);
  syncTestForceInputFromStatus("forceSolenoidMode", s.forceSolenoidMode);
  syncTestForceInputFromStatus("forceLevel", s.forceLevel);
  syncTestForceInputFromStatus("forceMapKpa", s.forceMapKpa, true);
  syncTestForceInputFromStatus("forceLinePsi", s.forceLinePsi, true);
  syncTestForceInputFromStatus("forceBaroKpa", s.forceBaroKpa, true);
  syncTestForceInputFromStatus("forceNozzleDpPsi", s.forceNozzleDpPsi, true);
  setSensorForceMode("forceMapMode", s.forceMapKpa);
  setSensorForceMode("forceLineMode", s.forceLinePsi);
  setSensorForceMode("forceBaroMode", s.forceBaroKpa);
  setSensorForceMode("forceNozzleDpMode", s.forceNozzleDpPsi);
  syncTestForceInputFromStatus("forceTbBrake", s.forceTbBrake);
  syncTestForceInputFromStatus("forceTbBump", s.forceTbBump);
  syncTestForceInputFromStatus("forceTbArm", s.forceTbArm);
  syncTestForceInputFromStatus("forceTbMode", s.forceTbMode);
  syncTestForceInputFromStatus("forceTbOutput", s.forceTbOutput);
  syncTestForceInputFromStatus("forceTbDutyPct", s.forceTbDutyPct, true);
  refreshTestForceRows();
}

function applyStatus(s){
  if(!s) return;
  status = s;
  syncTestForceInputsFromStatus(status);
  forceBoostCut = !!status.forceBoostCut;
  forceTimingCut = !!status.forceTimingCut;
  forceNozzleDeliveryFault = !!status.forceNozzleDeliveryFault;
  forceSprayResponseFault = !!status.forceSprayResponseFault;
  forceNozzleRestrictionWarning = !!status.forceNozzleRestrictionWarning;
  forceMapSensorElectricalFault = !!status.forceMapSensorElectricalFault;
  forceLineSensorElectricalFault = !!status.forceLineSensorElectricalFault;
  forceNozzleDeliveryBypass = !!status.nozzleDeliveryBypass;
  forceSprayResponseBypass = !!status.sprayResponseBypass;
  forceLowLevelSafetyBypass = !!status.lowLevelSafetyBypass;
  forceMapSensorMonitorBypass = !!status.mapSensorMonitorBypass;
  forceLineSensorMonitorBypass = !!status.lineSensorMonitorBypass;
  forceDegradedLinearSprayMode = !!status.degradedLinearSprayMode;
  forceSensorFaultSafetyBypass = !!status.sensorFaultSafetyBypass;
  forceNozzleRestrictionMonitorBypass = !!status.nozzleRestrictionMonitorBypass;
  const mapDisp = (status.mapKpa!==undefined && status.mapKpa !== null) ? status.mapKpa : (status.mapKpaRaw||0);
  const mapPsiNow = (Number(mapDisp)||0) * 0.1450377377;
  // The MAP gauge may show a deliberate spray-curve force; Boost must remain
  // tied to the measured physical MAP field instead.
  const boostPsiMeasured = Number(status.boostPsi);
  const boostDisplayValid = status.boostPsiValid !== false && Number.isFinite(boostPsiMeasured);
  setText("mapKpa", Math.round(mapDisp));
  setText("mapPsi", fmt(mapPsiNow,1));
  setText("baroKpa", fmt((Number(status.baroKpa)||101.325),1));
  setText("boostPsiKv", boostDisplayValid ? fmt(boostPsiMeasured,1) : "--");
  setText("mapKpa2", Math.round(mapDisp));
  // Keep the converted line-pressure number visible while the separate Status and OBD areas report any sensor fault.
  setText("linePsi", fmt(status.linePsi,1));
  setText("nozzleDpPsi", fmt(status.nozzleDpPsi,1));
  setText("pumpDutyPct", status.pumpOn === true ? "ON" : "OFF");
  const degradedCurveDisplay = degradedCurveDisplayActive();
  setText("curvePct", degradedCurveDisplay ? fmt(degradedCurveDutyAt(mapDisp),1) : Math.round(status.curvePct||0));
  setText("clampPct", degradedCurveDisplay ? "--" : Math.round(status.targetClampPct||0));
  updateCurveModeLabels(degradedCurveDisplay);
  const nowMs = Date.now();
  const dtMs = (calGaugeLastMs > 0) ? Math.min(2000, Math.max(1, nowMs - calGaugeLastMs)) : 0;
  calGaugeLastMs = nowMs;
  const alpha = (dtMs > 0) ? (1.0 - Math.exp(-dtMs / CAL_GAUGE_TAU_MS)) : 1.0;
  const calMapRaw = Number(mapDisp);
  calGaugeMapFilt = smoothCalGauge(calGaugeMapFilt, calMapRaw, alpha);
  setTextByClass("calMapKpa2dCopy", fmt(calGaugeMapFilt,2));
  // Keep the calibration card's line-pressure readout numeric for the same bench-diagnostic reason.
  calGaugeLineFilt = smoothCalGauge(calGaugeLineFilt, Number(status.linePsi), alpha);
  setTextByClass("calLinePsi2dCopy", fmt(calGaugeLineFilt,2));
  updateTargetClampFlow();
  updateLatchButtons();
  const currentFault = (status.currentFaultStatus && status.currentFaultStatus !== "None")
    ? status.currentFaultStatus
    : ((status.faultReason && status.faultReason !== "None")
      ? status.faultReason
      : ((status.safetyReason && status.safetyReason !== "none") ? status.safetyReason : "None"));
  const currentFaultTextBase = currentFault === "None" ? "NONE" : currentFault;
  const faultHistoryText = (status.faultHistory && status.faultHistory !== "None") ? status.faultHistory : "NONE";

  const pinStateText = (stateText, pinLevel, pinName) => {
    if(pinLevel === undefined) return stateText;
    return `${stateText} / ${pinName} ${pinLevel ? "HIGH" : "LOW"}`;
  };
  const ledPinFailure = (commandOn, pinLevel) => pinLevel !== undefined && !!commandOn !== !!pinLevel;
  const pumpOn = status.pumpOn === true;
  const pumpPinFailure = status.pumpDriverPinLevel !== undefined && !!status.pumpDriverPinLevel !== pumpOn;
  const pumpOutputFailure = status.pumpRelayApplicationFault === true;
  const pumpStatusText = pumpOutputFailure ? pinStateText("OUTPUT FAILURE", status.pumpDriverPinLevel, "GPIO26") :
    pumpPinFailure ? pinStateText("PIN FAILURE", status.pumpDriverPinLevel, "GPIO26") :
    pinStateText(pumpOn ? "ON" : "OFF", status.pumpDriverPinLevel, "GPIO26");
  setStateChip("stPump", pumpStatusText, (pumpOutputFailure || pumpPinFailure) ? "bad" : (pumpOn ? "live" : "neutral"));
  const solenoidCommandOpen = status.solenoidOpen === true;
  const solenoidPinHigh = status.solenoidPinLevel === undefined ? undefined : !!status.solenoidPinLevel;
  const solenoidPinFailure = solenoidPinHigh !== undefined && solenoidPinHigh !== solenoidCommandOpen;
  const solenoidStatusText = solenoidPinFailure ? pinStateText("PIN FAILURE", solenoidPinHigh, "GPIO16") : pinStateText(solenoidCommandOpen ? "OPEN" : "CLOSED", solenoidPinHigh, "GPIO16");
  setStateChip("stSolenoid", solenoidStatusText, solenoidPinFailure ? "bad" : (solenoidCommandOpen ? "live" : "neutral"));
  const levelHardwareLow = status.levelDebounced !== undefined ? !!status.levelDebounced : !!status.levelRaw;
  const levelPinHigh = status.levelRaw !== undefined ? !!status.levelRaw : undefined;
  const levelForceActive = Number(status.forceLevel) !== 0;
  const levelBypassActive = status.lowLevelSafetyBypass === true;
  const levelStatusSuffix = `${levelForceActive ? " / FORCED" : ""}${levelBypassActive ? " / BYPASSED" : ""}`;
  const levelPinText = levelPinHigh === undefined ? "GPIO27 ?" : `GPIO27 ${levelPinHigh ? "HIGH" : "LOW"}`;
  const levelStatusText = `${status.levelOk ? "OK" : "LOW"} / ${levelPinText}${levelStatusSuffix}`;
  setStateChip("stLevel", levelStatusText, status.levelOk ? ((levelHardwareLow || levelForceActive) ? "warn" : "ok") : "bad");
  const redLedFailure = ledPinFailure(status.redLedOn, status.redLedPinLevel);
  const blueLedFailure = ledPinFailure(status.blueLedOn, status.blueLedPinLevel);
  const yellowLedFailure = ledPinFailure(status.yellowLedOn, status.yellowLedPinLevel);
  const greenLedFailure = ledPinFailure(status.greenLedOn, status.greenLedPinLevel);
  setStateChip("stRedLed", pinStateText(status.redLedOn ? "ON" : "OFF", status.redLedPinLevel, "GPIO33"), redLedFailure ? "bad" : (status.redLedOn ? "bad" : "neutral"));
  setStateChip("stBlueLed", pinStateText(status.blueLedOn ? "ON" : "OFF", status.blueLedPinLevel, "GPIO22"), blueLedFailure ? "bad" : (status.blueLedOn ? "bad" : "neutral"));
  setStateChip("stYellowLed", pinStateText(status.yellowLedOn ? "ON" : "OFF", status.yellowLedPinLevel, "GPIO17"), yellowLedFailure ? "bad" : (status.yellowLedOn ? "bad" : "neutral"));
  setStateChip("stGreenLed", pinStateText(status.greenLedOn ? "ON" : "OFF", status.greenLedPinLevel, "GPIO4"), greenLedFailure ? "bad" : (status.greenLedOn ? "live" : "neutral"));
  const boostCutStatusText = status.boostCutPinFailure === true ? pinStateText("PIN FAILURE", status.boostCutPinLevel, "GPIO23") : pinStateText(status.boostCutOn ? "ON" : "OFF", status.boostCutPinLevel, "GPIO23");
  const timingCutStatusText = status.timingCutPinFailure === true ? pinStateText("PIN FAILURE", status.timingCutPinLevel, "GPIO32") : pinStateText(status.timingCutOn ? "ON" : "OFF", status.timingCutPinLevel, "GPIO32");
  setStateChip("stBoostCut", boostCutStatusText, status.boostCutPinFailure === true ? "bad" : (status.boostCutOn ? "bad" : "neutral"));
  setStateChip("stTimingCut", timingCutStatusText, status.timingCutPinFailure === true ? "bad" : (status.timingCutOn ? "bad" : "neutral"));
  setStateChip("stTbArmed", pinStateText(status.tbArmInput ? "ON" : "OFF", status.tbArmPinLevel, "GPIO13"), status.tbArmInput ? "ok" : "neutral");
  setStateChip("stTbMode", pinStateText(status.tbModeInput ? "PRESSED" : "RELEASED", status.tbModePinLevel, "GPIO14"), status.tbModeInput ? "info" : "neutral");
  setStateChip("stTbBrake", pinStateText(status.tbBrakeInput ? "HELD" : "RELEASED", status.tbBrakePinLevel, "GPIO19"), status.tbBrakeInput ? "ok" : "neutral");
  setStateChip("stTbBump", pinStateText(status.tbBumpInput ? "PRESSED" : "RELEASED", status.tbBumpPinLevel, "GPIO21"), status.tbBumpInput ? "live" : "neutral");
  setStateChip("stTbModeStatus", status.tbModeName || "Unknown", "neutral");
  const tbAuxStatusText = status.tbAuxPinFailure === true ? pinStateText("PIN FAILURE", status.tbAuxPinLevel, "GPIO5") : pinStateText(status.tbBrakeAuxOn ? "ON" : "OFF", status.tbAuxPinLevel, "GPIO5");
  const tbOutputStatusText = status.tbOutputPinFailure === true ? pinStateText("PIN FAILURE", status.tbOutputPinLevel, "GPIO18") : pinStateText(status.tbOutputState || "OFF", status.tbOutputPinLevel, "GPIO18");
  setStateChip("stTbBrakeAux", tbAuxStatusText, status.tbAuxPinFailure === true ? "bad" : (status.tbBrakeAuxOn ? "live" : "neutral"));
  setStateChip("stTbOutput", tbOutputStatusText, status.tbOutputPinFailure === true ? "bad" : (status.tbOutputOn ? "live" : "neutral"));
  const wifiPinLevel = status.wifiLedPinLevel === undefined || status.wifiLedPinLevel === null ? undefined : !!Number(status.wifiLedPinLevel);
  const pinFailureNames = [];
  const addPinFailure = (active, label) => {
    if(active && !pinFailureNames.includes(label)) pinFailureNames.push(label);
  };
  addPinFailure(status.pumpPinFailure === true || pumpPinFailure, "Pump GPIO26");
  addPinFailure(status.solenoidPinFailure === true || solenoidPinFailure, "Solenoid GPIO16");
  addPinFailure(status.redLedPinFailure === true || redLedFailure, "Red LED GPIO33");
  addPinFailure(status.blueLedPinFailure === true || blueLedFailure, "Blue LED GPIO22");
  addPinFailure(status.yellowLedPinFailure === true || yellowLedFailure, "Yellow LED GPIO17");
  addPinFailure(status.greenLedPinFailure === true || greenLedFailure, "Green LED GPIO4");
  addPinFailure(status.boostCutPinFailure === true, "Boost Cut GPIO23");
  addPinFailure(status.timingCutPinFailure === true, "Timing Cut GPIO32");
  addPinFailure(status.tbAuxPinFailure === true, "Trans-Brake Auxiliary GPIO5");
  addPinFailure(status.tbOutputPinFailure === true, "Trans-Brake Output GPIO18");
  addPinFailure(status.wifiLedPinFailure === true, "Wi-Fi LED GPIO2");
  if(typeof status.pinFailureSummary === "string" && status.pinFailureSummary.trim()){
    status.pinFailureSummary.split(",").map(label => label.trim()).filter(Boolean).forEach(label => addPinFailure(true, label));
  }
  const pinFailureSummaryText = pinFailureNames.length ? `PIN FAILURE: ${pinFailureNames.join(", ")}` : "";
  const activeFaultParts = [];
  const addActiveFault = (active, label) => {
    if(!active || !label) return;
    if(activeFaultParts.some(existing => existing === label || existing.includes(label) || label.includes(existing))) return;
    activeFaultParts.push(label);
  };
  addActiveFault(currentFaultTextBase !== "NONE", currentFaultTextBase);
  addActiveFault(status.mapSensorFaultEffective === true, "MAP Sensor Electrical Fault");
  addActiveFault(status.lineSensorFaultEffective === true, "Line Pressure Sensor Electrical Fault");
  addActiveFault(status.levelFault === true || status.levelOk === false, "Low Level");
  addActiveFault(status.pumpRelayApplicationFault === true, "Pump Relay Output Application Fault");
  addActiveFault(status.tbOutputInterlock === true, "Trans-Brake Output Interlock - Release Bump Button");
  addActiveFault(status.sprayResponseFault === true, "Spray Response Fault");
  addActiveFault(status.nozzleDeliveryFault === true, "Nozzle Delivery Fault");
  addActiveFault(status.nozzleRestrictionSuspected === true, "Nozzle Restriction Warning");
  addActiveFault(status.mapSensorBoostCutRetention === true, "MAP Sensor Boost Cut Retention");
  addActiveFault(status.lineSensorBoostCutRetention === true, "Line Pressure Sensor Boost Cut Retention");
  addActiveFault(status.levelBoostCutRetention === true, "Low Level Boost Cut Retention");
  addActiveFault(status.nozzleDeliveryBoostCutRetention === true, "Nozzle Delivery Boost Cut Retention");
  addActiveFault(status.sprayResponseBoostCutRetention === true, "Spray Response Boost Cut Retention");
  addActiveFault(pinFailureSummaryText !== "", pinFailureSummaryText);
  const currentFaultText = activeFaultParts.length ? activeFaultParts.join(" | ") : "NONE";
  setText("obdKv", currentFaultText);
  const mapFaultText = status.mapSensorFaultEffective ? "ACTIVE" : (status.mapSensorFaultForced ? "TEST FORCED / BYPASSED" : (status.mapSensorElectricalFault ? "RAW FAULT / BYPASSED" : "CLEAR"));
  const lineFaultText = status.lineSensorFaultEffective ? "ACTIVE" : (status.lineSensorFaultForced ? "TEST FORCED / BYPASSED" : (status.lineSensorElectricalFault ? "RAW FAULT / BYPASSED" : "CLEAR"));
  setStateChip("stMapSensorFault", mapFaultText, status.mapSensorFaultEffective ? "bad" : ((status.mapSensorElectricalFault || status.mapSensorFaultForced) ? "warn" : "ok"));
  setStateChip("stLineSensorFault", lineFaultText, status.lineSensorFaultEffective ? "bad" : ((status.lineSensorElectricalFault || status.lineSensorFaultForced) ? "warn" : "ok"));
  setStateChip("stPumpOutputFault", status.pumpRelayApplicationFault ? "LATCHED - REBOOT REQUIRED" : "CLEAR", status.pumpRelayApplicationFault ? "bad" : "ok");
  setStateChip("stTbOutputInterlock", status.tbOutputInterlock ? "ACTIVE - RELEASE BUMP BUTTON" : "CLEAR", status.tbOutputInterlock ? "bad" : "ok");
  const sprayPhase = status.sprayControlState || "IDLE";
  const sprayPhaseTone = sprayPhase === "FAULT" ? "bad" : (sprayPhase === "SPRAYING" ? "live" : (sprayPhase === "DEGRADED" ? "info" : ((sprayPhase === "PRIME" || sprayPhase === "ON_CONFIRM" || sprayPhase === "REENTRY_HOLD") ? "warn" : "neutral")));
  setStateChip("stAutomaticSprayState", sprayPhase, sprayPhaseTone);
  const pressureReadyText = status.degradedLineSensorSprayActive ? "DEGRADED" : (status.sprayReady ? "READY" : (status.sprayResponseActive ? "BUILDING" : "IDLE"));
  const pressureReadyTone = status.degradedLineSensorSprayActive ? "warn" : (status.sprayReady ? "ok" : (status.sprayResponseActive ? "warn" : "neutral"));
  setStateChip("stPressureReady", pressureReadyText, pressureReadyTone);
  setStateChip("stBaroCapture", status.baroCaptureFallback ? "DEFAULT" : "CAPTURED", status.baroCaptureFallback ? "warn" : "ok");
  setText("stBaroValid", `${Math.round(status.baroCaptureValidSamples||0)}/12`);
  setStateChip("stNozzlePressureFault", status.nozzleDeliveryFault ? "ACTIVE" : "CLEAR", status.nozzleDeliveryFault ? "bad" : "ok");
  setStateChip("stPumpTrimLearning", "DISABLED (RELAY)", "neutral");
  setStateChip("stNozzlePressureFaultType", status.nozzleDeliveryStateDetail || "NONE", (()=>{ const d=status.nozzleDeliveryStateDetail || "NONE"; return d==="NONE" ? "ok" : (d.includes("FAULT") ? "bad" : "warn"); })());
  setStateChip("stPressureReadyFault", status.sprayResponseFault ? "ACTIVE" : "CLEAR", status.sprayResponseFault ? "bad" : "ok");
  setStateChip("stNozzleRestriction", status.nozzleRestrictionSuspected ? "MANUAL TEST WARNING" : "AUTO DISABLED (RELAY)", status.nozzleRestrictionSuspected ? "warn" : "neutral");
  setStateChip("stNozzleMonitorArmed", status.nozzleMonitorArmed ? "ARMED" : "NOT ARMED", status.nozzleMonitorArmed ? "ok" : "neutral");
  setStateChip("stReason", faultHistoryText, faultHistoryText==="NONE" ? "ok" : "warn");
  setStateChip("stCurrentFault", currentFaultText, currentFaultText==="NONE" ? "ok" : "bad");
  setStateChip("stNetLine", status.netLine || "UNKNOWN", "neutral");
  setStateChip("stWifiLed", pinStateText(status.wifiLedCommandOn ? "ON" : "OFF", wifiPinLevel, "GPIO2"), status.wifiLedCommandOn ? "live" : "neutral");

  setText("netLine", status.netLine || "");

  drawCurve();
  updateCurveTableLiveState();
}
async function poll(){
  if(pollBusy) return;
  updateWsBadge();
  if(wsConnected && (Date.now() - lastWsMsgMs) < 1000) return;
  pollBusy=true;
  try{
    const s=await apiGet("/api/status");
    applyStatus(s);
  } catch(e){
  } finally {
    pollBusy=false;
  }
}

function wsConnect(){
  try{
    const host = location.hostname;
    ws = new WebSocket(`ws://${host}:81/`);
  } catch(e){
    ws = null;
    wsConnected = false;
    wsBadgeOff();
    setTimeout(wsConnect, wsRetryMs);
    return;
  }
  ws.onopen = ()=>{
    wsConnected = true;
    wsRetryMs = 500;
    lastWsMsgMs = Date.now();
    updateWsBadge();
  };
  ws.onmessage = (ev)=>{
    try{
      const s = JSON.parse(ev.data);
      lastWsMsgMs = Date.now();
      updateWsBadge();
      applyStatus(s);
    } catch(e){
    }
  };
  ws.onclose = ()=>{
    wsConnected = false;
    ws = null;
    lastWsMsgMs = 0;
    wsRetryMs = Math.min(5000, wsRetryMs * 2);
    wsBadgeOff();
    setTimeout(wsConnect, wsRetryMs);
  };
  ws.onerror = ()=>{
    try{ ws.close(); }catch(e){}
  };
}

function readPersistentNumber(id, currentValue){
  const el = $(id);
  if(!el) return currentValue;
  const raw = String(el.value ?? "").trim();
  if(raw === "") return currentValue;
  const value = Number(raw);
  return isFinite(value) ? value : currentValue;
}
function readPersistentNonNegativeNumber(id, currentValue){
  const value = readPersistentNumber(id, currentValue);
  return isFinite(value) ? Math.max(0, value) : currentValue;
}

function buildCurveSavePayload(){
  cfg.targetClampPct = readPersistentNumber("targetClampPct", cfg.targetClampPct);
  return {
    targetClampPct: cfg.targetClampPct,
    curve: cfg.curve
  };
}
function buildSettingsSavePayload(){
  cfg.nozzleRatedGphAt100Psi = readPersistentNumber("nozzleRatedGphAt100Psi", cfg.nozzleRatedGphAt100Psi);
  cfg.methanolPctVol = readPersistentNumber("methanolPctVol", cfg.methanolPctVol);
  cfg.deliveryFaultMs = readPersistentNonNegativeNumber("deliveryFaultMs", cfg.deliveryFaultMs);
  cfg.nozzleMonitorArmTargetPct = readPersistentNonNegativeNumber("nozzleMonitorArmTargetPct", cfg.nozzleMonitorArmTargetPct);
  cfg.nozzleMonitorSettleMs = readPersistentNonNegativeNumber("nozzleMonitorSettleMs", cfg.nozzleMonitorSettleMs);
  cfg.timingCutAutoMs = readPersistentNonNegativeNumber("timingCutAutoMs", cfg.timingCutAutoMs);
  cfg.pressureReadyTimeoutMs = readPersistentNonNegativeNumber("pressureReadyTimeoutMs", cfg.pressureReadyTimeoutMs);
  cfg.sprayEnableLineTargetPsi = readPersistentNonNegativeNumber("sprayEnableLineTargetPsi", cfg.sprayEnableLineTargetPsi ?? DEFAULTS.spray_enable_line_target_psi);
  cfg.lvlDebounce = readPersistentNonNegativeNumber("lvlDebounce", cfg.lvlDebounce);
  cfg.sdbg = ($("serialDebug").value === "1");
  cfg.sper = Math.round(readPersistentNonNegativeNumber("serialPeriod", cfg.sper));
  return {
    nozzleRatedGphAt100Psi: cfg.nozzleRatedGphAt100Psi,
    methanolPctVol: cfg.methanolPctVol,
    deliveryFaultMs: cfg.deliveryFaultMs,
    nozzleMonitorArmTargetPct: cfg.nozzleMonitorArmTargetPct,
    nozzleMonitorSettleMs: cfg.nozzleMonitorSettleMs,
    timingCutAutoMs: cfg.timingCutAutoMs,
    pressureReadyTimeoutMs: cfg.pressureReadyTimeoutMs,
    sprayEnableLineTargetPsi: cfg.sprayEnableLineTargetPsi,
    lvlDebounce: cfg.lvlDebounce,
    sdbg: cfg.sdbg,
    sper: cfg.sper
  };
}
function buildTransbrakeSavePayload(){
  cfg.tbPwmHz = readPersistentNumber("tbPwmHz", cfg.tbPwmHz ?? 20);
  cfg.tbDutyPct = readPersistentNumber("tbDutyPct", cfg.tbDutyPct ?? 65);
  cfg.tbBumpTimeMs = readPersistentNonNegativeNumber("tbBumpTimeMs", cfg.tbBumpTimeMs ?? 150);
  cfg.tbBrakeDebounceMs = readPersistentNonNegativeNumber("tbBrakeDebounceMs", cfg.tbBrakeDebounceMs ?? 30);
  cfg.tbRampEnabled = ($("tbRampEnabled").value === "1");
  cfg.tbRampTimeMs = readPersistentNonNegativeNumber("tbRampTimeMs", cfg.tbRampTimeMs ?? 30);
  cfg.tbMode = Number($("tbMode").value) || 0;
  cfg.tbSafetyMaxOnMs = readPersistentNonNegativeNumber("tbSafetyMaxOnMs", cfg.tbSafetyMaxOnMs ?? 2000);
  return {
    tbPwmHz: cfg.tbPwmHz,
    tbDutyPct: cfg.tbDutyPct,
    tbBumpTimeMs: cfg.tbBumpTimeMs,
    tbBrakeDebounceMs: cfg.tbBrakeDebounceMs,
    tbRampEnabled: cfg.tbRampEnabled,
    tbRampTimeMs: cfg.tbRampTimeMs,
    tbMode: cfg.tbMode,
    tbSafetyMaxOnMs: cfg.tbSafetyMaxOnMs
  };
}
function buildCalibrationSavePayload(){
  cfg.mapDiv = readPersistentNumber("mapDivRatio", cfg.mapDiv);
  cfg.lineDiv = readPersistentNumber("lineDivRatio", cfg.lineDiv);
  cfg.mapLin = readPersistentNumber("mapLin", cfg.mapLin);
  cfg.mapOff = readPersistentNumber("mapOff", cfg.mapOff);
  cfg.lineLowVolts = readPersistentNumber("lineLowVolts", cfg.lineLowVolts);
  cfg.lineLowPsi = readPersistentNumber("lineLowPsi", cfg.lineLowPsi);
  cfg.lineHighVolts = readPersistentNumber("lineHighVolts", cfg.lineHighVolts);
  cfg.lineHighPsi = readPersistentNumber("lineHighPsi", cfg.lineHighPsi);
  return {
    mapLin: cfg.mapLin,
    mapOff: cfg.mapOff,
    mapDiv: cfg.mapDiv,
    lineDiv: cfg.lineDiv,
    lineLowVolts: cfg.lineLowVolts,
    lineLowPsi: cfg.lineLowPsi,
    lineHighVolts: cfg.lineHighVolts,
    lineHighPsi: cfg.lineHighPsi,
  };
}
function buildWifiSavePayload(){
  const wifiModeVal = Number($("wifiMode").value);
  cfg.wifiMode = isFinite(wifiModeVal) ? Math.min(1, Math.max(0, wifiModeVal)) : 0;
  cfg.apSsid = $("apSsid").value||"";
  cfg.apPass = $("apPass").value||"";
  cfg.mdnsHost = $("mdnsHost").value||"";
  cfg.staSsid = $("staSsid").value||"";
  cfg.staPass = $("staPass").value||"";
  return {
    wifiMode: cfg.wifiMode,
    apSsid: cfg.apSsid,
    apPass: cfg.apPass,
    mdnsHost: cfg.mdnsHost,
    staSsid: cfg.staSsid,
    staPass: cfg.staPass
  };
}
function buildPersistentSavePayload(scope){
  switch(scope){
    case "curve": return buildCurveSavePayload();
    case "settings": return buildSettingsSavePayload();
    case "transbrake": return buildTransbrakeSavePayload();
    case "calibration": return buildCalibrationSavePayload();
    case "wifi": return buildWifiSavePayload();
    case "live":
    case "test": return buildTestSavePayload();
    default: return {};
  }
}
async function saveCard(scope){
  const payload = buildPersistentSavePayload(scope);
  if(scope === "settings" && pendingDefaultSettingsSave){
    Object.assign(payload, buildCalibrationSavePayload(), buildCurveSavePayload());
  }
  if(Object.keys(payload).length){
    await apiPost("/api/config", payload);
  }
  pendingDefaultSettingsSave = false;
  await loadCfg();
}

function buildSingleTestForcePayload(id){
  switch(id){
    case "forcePumpMode": return { forcePumpMode: Number($("forcePumpMode").value) || 0 };
    case "forceSolenoidMode": return { forceSolenoidMode: Number($("forceSolenoidMode").value) || 0 };
    case "forceLevel": return { forceLevel: Number($("forceLevel").value) || 0 };
    case "forceMapKpa": {
      if(Number($("forceMapMode").value) !== 1) return { forceMapKpa: -1 };
      const v = $("forceMapKpa").value;
      return { forceMapKpa: v === "" ? -1 : Number(v) };
    }
    case "forceLinePsi": {
      if(Number($("forceLineMode").value) !== 1) return { forceLinePsi: -1 };
      const v = $("forceLinePsi").value;
      return { forceLinePsi: v === "" ? -1 : Number(v) };
    }
    case "forceBaroKpa": {
      if(Number($("forceBaroMode").value) !== 1) return { forceBaroKpa: -1 };
      const v = $("forceBaroKpa").value;
      return { forceBaroKpa: v === "" ? -1 : Number(v) };
    }
    case "forceNozzleDpPsi": {
      if(Number($("forceNozzleDpMode").value) !== 1) return { forceNozzleDpPsi: -1 };
      const v = $("forceNozzleDpPsi").value;
      return { forceNozzleDpPsi: v === "" ? -1 : Number(v) };
    }
    case "forceTbBrake": return { forceTbBrake: Number($("forceTbBrake").value) || 0 };
    case "forceTbBump": return { forceTbBump: Number($("forceTbBump").value) || 0 };
    case "forceTbArm": return { forceTbArm: Number($("forceTbArm").value) || 0 };
    case "forceTbMode": return { forceTbMode: Number($("forceTbMode").value) || 0 };
    case "forceTbOutput": return { forceTbOutput: Number($("forceTbOutput").value) || 0 };
    case "forceTbDutyPct": {
      const v = $("forceTbDutyPct").value;
      return { forceTbDutyPct: v === "" ? -1 : Number(v) };
    }
    default: return null;
  }
}

function buildTestSavePayload(){
  const payload={persistTest:true};
  ["forcePumpMode","forceSolenoidMode","forceLevel","forceMapKpa","forceLinePsi","forceBaroKpa","forceNozzleDpPsi","forceTbBrake","forceTbBump","forceTbArm","forceTbMode","forceTbOutput","forceTbDutyPct"].forEach(id=>{
    const part=buildSingleTestForcePayload(id);
    if(part) Object.assign(payload,part);
  });
  Object.assign(payload,{forceBoostCut,forceTimingCut,forceNozzleDeliveryFault,forceSprayResponseFault,forceNozzleRestrictionWarning,forceMapSensorElectricalFault,forceLineSensorElectricalFault,nozzleDeliveryBypass:forceNozzleDeliveryBypass,sprayResponseBypass:forceSprayResponseBypass,lowLevelSafetyBypass:forceLowLevelSafetyBypass,mapSensorMonitorBypass:forceMapSensorMonitorBypass,lineSensorMonitorBypass:forceLineSensorMonitorBypass,degradedLinearSprayMode:forceDegradedLinearSprayMode,sensorFaultSafetyBypass:forceSensorFaultSafetyBypass,nozzleRestrictionMonitorBypass:forceNozzleRestrictionMonitorBypass});
  return payload;
}
async function resetTestSection(){
  await apiPost("/api/config",{resetTest:true});
  await loadCfg();
  await poll();
}

function applyLocalTestForcePayload(payload){
  if(!cfg || !payload) return;
  Object.keys(payload).forEach((key)=>{
    cfg[key] = payload[key];
  });
}

function setSensorForceMode(modeId, value){
  const el = $(modeId);
  const fieldId = {forceMapMode:"forceMapKpa",forceLineMode:"forceLinePsi",forceBaroMode:"forceBaroKpa",forceNozzleDpMode:"forceNozzleDpPsi"}[modeId];
  if(!el || document.activeElement === el || (fieldId && testForceDraftFields.has(fieldId))) return;
  el.value = (isFinite(Number(value)) && Number(value) >= 0) ? "1" : "0";
}

function refreshTestForceRows(){
  [
    ["rowForceMap","forceMapMode","forceMapKpa"],
    ["rowForceLine","forceLineMode","forceLinePsi"],
    ["rowForceNozzleDp","forceNozzleDpMode","forceNozzleDpPsi"],
    ["rowForceBaro","forceBaroMode","forceBaroKpa"]
  ].forEach(([rowId, modeId, inputId])=>{
    const rowEl = $(rowId), modeEl = $(modeId), inputEl = $(inputId);
    if(!rowEl || !modeEl || !inputEl) return;
    const forcing = Number(modeEl.value) === 1;
    const valueNum = Number(inputEl.value);
    const hasValue = inputEl.value !== "" && isFinite(valueNum) && valueNum >= 0;
    inputEl.disabled = !forcing;
    rowEl.classList.toggle("active", forcing && hasValue);
    rowEl.classList.toggle("pending", forcing && !hasValue);
  });
  const levelEl = $("forceLevel"), levelRow = $("rowForceLevel");
  if(levelEl && levelRow){
    levelRow.classList.toggle("active", Number(levelEl.value) !== 0);
    levelRow.classList.remove("pending");
  }
  const pumpEl = $("forcePumpMode"), pumpRow = $("rowForcePump");
  if(pumpEl && pumpRow){
    pumpRow.classList.toggle("active", Number(pumpEl.value) !== 0);
    pumpRow.classList.remove("pending");
  }
  const solenoidEl = $("forceSolenoidMode"), injRow = $("rowForceSolenoid");
  if(solenoidEl && injRow){
    injRow.classList.toggle("active", Number(solenoidEl.value) !== 0);
    injRow.classList.remove("pending");
  }
}

async function applyTestForceField(id){
  const payload = buildSingleTestForcePayload(id);
  if(!payload) return;
  applyLocalTestForcePayload(payload);
  try{ await apiPost("/api/config", payload); }catch(e){}
  await poll();
}

function wireSliderKeyboard(id, valueId, decimals){
  const slider = $(id);
  if(!slider) return;
  slider.addEventListener("click", ()=>slider.focus());
  slider.addEventListener("keydown", (ev)=>{
    const step = Number(slider.step) || 1;
    const min = Number(slider.min);
    const max = Number(slider.max);
    const hasMin = isFinite(min);
    const hasMax = isFinite(max);
    let delta = 0;
    if(ev.key === "ArrowRight" || ev.key === "ArrowUp") delta = step;
    else if(ev.key === "ArrowLeft" || ev.key === "ArrowDown") delta = -step;
    else if(ev.key === "PageUp") delta = step * 10.0;
    else if(ev.key === "PageDown") delta = -step * 10.0;
    else if(ev.key === "Home" && hasMin){
      slider.value = String(min);
      if($(valueId)) $(valueId).textContent = Number(slider.value).toFixed(decimals);
      ev.preventDefault();
      return;
    }else if(ev.key === "End" && hasMax){
      slider.value = String(max);
      if($(valueId)) $(valueId).textContent = Number(slider.value).toFixed(decimals);
      ev.preventDefault();
      return;
    }else{
      return;
    }
    ev.preventDefault();
    let next = (Number(slider.value) || 0) + delta;
    if(hasMin) next = Math.max(min, next);
    if(hasMax) next = Math.min(max, next);
    slider.value = String(next);
    if($(valueId)) $(valueId).textContent = Number(slider.value).toFixed(decimals);
  });
}

["curveStart","curveMax"].forEach(id=>{
  const el = $(id);
  if(!el) return;
  el.addEventListener("input", ()=>{
    if(applyCurveRangeFromInputs()){
      drawCurve();
      renderTable();
      updateTargetClampFlow();
    }
  });
});
["mapLin","mapOff"].forEach(id=>{
  const el = $(id);
  if(el) el.addEventListener("input", ()=>{ syncMapPresetSelection(); updateMapFitExpectedTable(); updateSensorQuickCheckTable(); });
});
["lineLowVolts","lineLowPsi","lineHighVolts","lineHighPsi"].forEach(id=>{
  const el = $(id);
  if(el) el.addEventListener("input", ()=>{ syncLinePresetSelection(); updateLineFitExpectedTable(); updateSensorQuickCheckTable(); });
});
["forcePumpMode","forceSolenoidMode","forceMapKpa","forceLinePsi","forceBaroKpa","forceNozzleDpPsi","forceLevel","forceTbBrake","forceTbBump","forceTbArm","forceTbMode","forceTbOutput","forceTbDutyPct"].forEach(id=>{
  const el = $(id);
  if(!el) return;
  el.addEventListener("input", ()=>{ refreshTestForceRows(); applyTestForceField(id); });
  el.addEventListener("change", ()=>{ refreshTestForceRows(); applyTestForceField(id); });
});
[
  ["forceMapMode","forceMapKpa"],
  ["forceLineMode","forceLinePsi"],
  ["forceBaroMode","forceBaroKpa"],
  ["forceNozzleDpMode","forceNozzleDpPsi"]
].forEach(([modeId, fieldId])=>{
  const el = $(modeId);
  if(!el) return;
  el.addEventListener("change", ()=>{
    if(Number(el.value) === 1 && $(fieldId).value === ""){
      testForceDraftFields.add(fieldId);
      refreshTestForceRows();
      $(fieldId).focus();
      return;
    }
    testForceDraftFields.delete(fieldId);
    refreshTestForceRows();
    applyTestForceField(fieldId);
  });
  const field = $(fieldId);
  if(field){
    field.addEventListener("focus", ()=>testForceDraftFields.add(fieldId));
    field.addEventListener("blur", ()=>testForceDraftFields.delete(fieldId));
  }
});
function setMapPreset(mapLinear, mapOffset){
  $("mapLin").value = mapLinear.toFixed(3);
  $("mapOff").value = mapOffset;
  syncMapPresetSelection();
  updateMapFitExpectedTable();
  updateSensorQuickCheckTable();
}
function presetChange(v){
  if(!v) return;
  const parts = v.split(",");
  if(parts.length===2){
    const lin=parseFloat(parts[0]);
    const off=parseFloat(parts[1]);
    if(isFinite(lin) && isFinite(off)){
      setMapPreset(lin, off);
    }
  }
}
function presetLine(v){
  if(!v) return;
  const parts=v.split(",");
  if(parts.length===4){
    const lowV=parseFloat(parts[0]), lowPsi=parseFloat(parts[1]), highV=parseFloat(parts[2]), highPsi=parseFloat(parts[3]);
    if([lowV,lowPsi,highV,highPsi].every(isFinite)){
      $("lineLowVolts").value = lowV;
      $("lineLowPsi").value = lowPsi;
      $("lineHighVolts").value = highV;
      $("lineHighPsi").value = highPsi;
      syncLinePresetSelection();
      updateLineFitExpectedTable();
      updateSensorQuickCheckTable();
    }
  }
}
$("targetClampPct").addEventListener("input", ()=>{ updateTargetClampFlow(); drawCurve(); updateCurveTableLiveState(); });
["nozzleRatedGphAt100Psi","methanolPctVol"].forEach(id=>$(id).addEventListener("input",()=>{updateTargetClampFlow();renderTable();calculateFlowTest();}));
$("curve").style.touchAction="none";
$("curve").addEventListener("pointerdown", onDown, {passive:false});
$("curve").addEventListener("pointermove", onHover, {passive:true});
$("curve").addEventListener("pointerleave", clearHover, {passive:true});
window.addEventListener("pointermove", onMove, {passive:false});
window.addEventListener("pointerup", onUp, {passive:false});
window.addEventListener("pointercancel", onUp, {passive:false});

function toggleCard(el){
  const card = el && el.closest && el.closest(".card");
  if(card) card.classList.toggle("collapsed");
}

// Collapse every card when the user double-clicks the page background.
function collapseAllCards(){
  document.querySelectorAll(".card").forEach(card=>card.classList.add("collapsed"));
}

// Keep double-clicks inside cards available for their controls and headers.
document.addEventListener("dblclick", event=>{
  if(event.target.closest && event.target.closest(".card")) return;
  event.preventDefault();
  collapseAllCards();
});

function reorderMainCards(){
  const calibrationCard = document.querySelector('.card[data-title="Sensor Calibration"]');
  const wifiCard = document.querySelector('.card[data-title="Wi-Fi Settings"]');
  if(calibrationCard && wifiCard && calibrationCard.previousElementSibling !== wifiCard){
    calibrationCard.parentNode.insertBefore(wifiCard, calibrationCard);
  }
}

function initCardToggles(){
  document.querySelectorAll(".card").forEach((card, idx)=>{
    if(!card.dataset.title){
      const titleEl = card.querySelector(".h1");
      if(titleEl) card.dataset.title = titleEl.textContent.replace(/\s+/g," ").trim();
      else if(idx === 0) card.dataset.title = "Status";
    }
    card.classList.add("collapsed");
  });
}

(async ()=>{
  reorderMainCards();
  initCardToggles();
  renderMapFitTable();
  renderLineFitTable();
  renderSensorQuickCheckTable();
  initFlowTest();
  await loadCfg();
  calculateFlowTest();
  await poll();
  wsBadgeOff();
  wsConnect();
  setInterval(()=>poll().catch(()=>{}), 100);
  setInterval(updateWsBadge, 500);
})();

</script>

</body>
</html>

)HTML";  // Ends the embedded web interface payload.



