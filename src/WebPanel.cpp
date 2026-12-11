#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Preferences.h>
#include "Config.h"
#include "RelayControl.h"
#include "DHTSensor.h"
#include "ACS712.h"
#include "WebPanel.h"
#include "WiFiManager.h"

static WebServer server(80);

// last relay change made from the web (read by the main .ino for buzzer tones)
static bool    eventPending = false;
static uint8_t eventIndex   = 0;
static bool    eventOn      = false;

// Provisioning page HTML
static const char PROVISION_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html dir='rtl'><head><meta charset='UTF-8'>
<meta name='viewport' content='width=device-width, initial-scale=1.0'>
<title>HASS WiFi Setup</title>
<style>
body { font-family: Arial; text-align: center; background: #f4f4f9; margin: 0; padding: 20px; }
h1 { color: #333; }
.card { background: white; padding: 20px; border-radius: 10px; box-shadow: 0 4px 8px rgba(0,0,0,0.1); max-width: 400px; margin: 20px auto; }
.input { width: 100%; padding: 12px; margin: 10px 0; border: 1px solid #ddd; border-radius: 5px; box-sizing: border-box; font-size: 16px; }
.btn { padding: 12px 24px; border: none; border-radius: 5px; cursor: pointer; font-size: 16px; color: white; width: 100%; }
.btn-primary { background: #2196F3; }
.btn-danger { background: #f44336; margin-top: 10px; }
.status { padding: 15px; margin: 15px 0; border-radius: 5px; font-weight: bold; }
.status-connected { background: #E8F5E9; color: #2E7D32; border: 1px solid #81C784; }
.status-ap { background: #E3F2FD; color: #1565C0; border: 1px solid #90CAF9; }
.info { font-size: 13px; color: #666; margin-top: 10px; }
</style></head><body>
<h1>إعداد WiFi - %DEVICE_ID%</h1>
<div class='card'>
<div class='status status-%MODE_CLASS%'>%MODE_TEXT%</div>
<form id='wifiForm'>
<div class='input'><label>اسم الشبكة (SSID)</label><input type='text' id='ssid' name='ssid' required autocomplete='off'></div>
<div class='input'><label>كلمة المرور</label><input type='password' id='pass' name='pass' autocomplete='off'></div>
<button type='submit' class='btn btn-primary'>حفظ واتصال</button>
</form>
%FORGET_BTN%
<hr>
<div class='info'>AP الحالي: %AP_SSID% (%AP_IP%)</div>
%STA_INFO%
</div>
<script>
document.getElementById('wifiForm').addEventListener('submit', async (e) => {
e.preventDefault();
const btn = e.target.querySelector('button');
btn.disabled = true; btn.textContent = 'جاري الاتصال...';
const ssid = document.getElementById('ssid').value;
const pass = document.getElementById('pass').value;
try {
const res = await fetch('/wifi/save', {
method: 'POST',
headers: {'Content-Type': 'application/x-www-form-urlencoded'},
body: 'ssid=' + encodeURIComponent(ssid) + '&pass=' + encodeURIComponent(pass)
});
const data = await res.json();
alert(data.message);
if (data.success) setTimeout(() => location.reload(), 3000);
} catch (err) { alert('خطأ: ' + err.message); }
btn.disabled = false; btn.textContent = 'حفظ واتصال';
});
async function forgetWifi() {
if (!confirm('مسح بيانات WiFi المحفوظة؟')) return;
try {
await fetch('/wifi/forget', {method: 'POST'});
alert('تم المسح. سيتم إعادة التشغيل...');
setTimeout(() => location.reload(), 2000);
} catch (err) { alert('خطأ: ' + err.message); }
}
</script></body></html>
)rawliteral";

static void handleRoot() {
    // ALWAYS show control panel (home page)
    // If not connected, show a banner/button to go to WiFi setup
    String html = "<!DOCTYPE html><html dir='rtl'><head><meta charset='UTF-8'>";
    html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
    html += "<title>HASS</title>";
    html += "<style>";
    html += "body { font-family: Arial; text-align: center; background-color: #f4f4f9; margin: 0; padding: 20px; }";
    html += "h1 { color: #333; }";
    html += "h2 { color: #555; margin-top: 40px; }";
    html += ".container { display: flex; flex-wrap: wrap; justify-content: center; gap: 20px; margin-top: 30px; }";
    html += ".card { background: white; padding: 20px; border-radius: 10px; box-shadow: 0 4px 8px rgba(0,0,0,0.1); width: 150px; }";
    html += ".btn { padding: 10px 20px; border: none; border-radius: 5px; cursor: pointer; font-size: 16px; margin-top: 10px; width: 100%; color: white; }";
    html += ".on { background-color: #4CAF50; } .off { background-color: #f44336; }";
    html += ".btn-wifi { background-color: #2196F3; margin-top: 20px; width: auto; min-width: 200px; }";
    html += "p { font-weight: bold; font-size: 18px; }";
    html += ".val { font-size: 26px; color: #1565c0; font-weight: bold; direction: ltr; }";
    html += ".info { font-size: 13px; color: #666; margin: 10px 0; }";
    html += ".wifi-banner { background: #fff3e0; border: 1px solid #ffb74d; border-radius: 8px; padding: 15px; margin-bottom: 20px; color: #e65100; }";
    html += ".wifi-connected { background: #e8f5e9; border: 1px solid #81c784; color: #2e7d32; }";
    html += "</style></head><body>";
    html += "<h1>لوحة التحكم بالريلايات - ";
    html += wifiGetDeviceId();
    html += "</h1>";

    // WiFi status banner
    if (wifiIsStaConnected()) {
        html += "<div class='wifi-banner wifi-connected'>";
        html += "✓ متصل بالراوتر | IP: ";
        html += wifiGetStaIP();
        html += " | <a href='/wifi' style='color:#2196F3;'>تغيير WiFi</a>";
        html += "</div>";
    } else {
        html += "<div class='wifi-banner'>";
        html += "⚠ غير متصل بالراوتر | AP: ";
        html += wifiGetApSSID();
        html += " (";
        html += wifiGetApIP();
        html += ") | ";
        html += "<a href='/wifi' class='btn btn-wifi'>إعداد WiFi</a>";
        html += "</div>";
    }

    html += "<div class='container'>";

    for (uint8_t i = 0; i < RELAY_COUNT; i++) {
        bool on = relayIsOn(i);
        html += "<div class='card'>";
        html += "<h3>ريلاي ";
        html += String(i + 1);
        html += "</h3>";
        html += "<p>الحالة: <span style='color:";
        html += on ? "#4CAF50" : "#f44336";
        html += ";'>";
        html += on ? "شغال" : "مقفول";
        html += "</span></p>";
        if (on) {
            html += "<button class='btn off' onclick='toggleRelay(";
            html += String(i);
            html += ", false)'>إطفاء</button>";
        } else {
            html += "<button class='btn on' onclick='toggleRelay(";
            html += String(i);
            html += ", true)'>تشغيل</button>";
        }
        html += "</div>";
    }

    html += "</div>";

    // ===== DHT22 =====
    html += "<h2>الحرارة والرطوبة</h2>";
    html += "<div class='container'>";
    html += "<div class='card'><h3>الحرارة</h3><div class='val'><span id='temp'>--</span> &deg;C</div></div>";
    html += "<div class='card'><h3>الرطوبة</h3><div class='val'><span id='hum'>--</span> %</div></div>";
    html += "</div>";

    // ===== ACS712 =====
    html += "<h2>التيار (ACS712)</h2>";
    html += "<div class='container'>";
    for (uint8_t i = 0; i < ACS_COUNT; i++) {
        html += "<div class='card'><h3>قناة ";
        html += String(i + 1);
        html += "</h3><div class='val'><span id='a";
        html += String(i);
        html += "'>--</span> A</div></div>";
    }
    html += "</div>";

    html += "<script>";
    html += "function toggleRelay(id, state) {";
    html += "  fetch('/toggle?id=' + id + '&state=' + state)";
    html += "  .then(response => response.text())";
    html += "  .then(data => { location.reload(); });";
    html += "}";
    html += "function upd() {";
    html += "  fetch('/data').then(r => r.json()).then(d => {";
    html += "    document.getElementById('temp').textContent = d.dhtOk ? d.temp.toFixed(1) : '--';";
    html += "    document.getElementById('hum').textContent  = d.dhtOk ? d.hum.toFixed(0)  : '--';";
    html += "    for (let i = 0; i < d.acs.length; i++) {";
    html += "      document.getElementById('a' + i).textContent = d.acsReady ? d.acs[i].toFixed(2) : '...';";
    html += "    }";
    html += "  }).catch(e => {});";
    html += "}";
    html += "upd(); setInterval(upd, 2000);";
    html += "</script>";
    html += "</body></html>";

    server.send(200, "text/html", html);
}

static void handleWifiPage() {
    // If connected to router, show "change WiFi" page (same as provisioning but with connected status)
    // If not connected, redirect to root
    if (!wifiIsStaConnected()) {
        server.sendHeader("Location", "/");
        server.send(302, "text/plain", "");
        return;
    }

    // Connected - show WiFi change page
    String html = FPSTR(PROVISION_HTML);
    html.replace("%DEVICE_ID%", wifiGetDeviceId());

    html.replace("%MODE_CLASS%", "connected");
    html.replace("%MODE_TEXT%", "متصل بالراوتر ✓ - يمكنك تغيير الشبكة");

    html.replace("%AP_SSID%", wifiGetApSSID());
    html.replace("%AP_IP%", wifiGetApIP());

    String forgetBtn = "<button type='button' class='btn btn-danger' onclick='forgetWifi()'>مسح البيانات المحفوظة</button>";
    String staInfo = "<div class='info'>متصـل بـ: " + wifiGetStaIP() + "</div>";

    html.replace("%FORGET_BTN%", forgetBtn);
    html.replace("%STA_INFO%", staInfo);

    server.send(200, "text/html", html);
}

static void handleWifiSave() {
    if (!server.hasArg("ssid")) {
        server.send(400, "application/json", "{\"success\":false,\"message\":\"SSID مطلوب\"}");
        return;
    }

    String ssid = server.arg("ssid");
    String pass = server.arg("pass");

    saveCredentials(ssid, pass);

    String resp = "{\"success\":true,\"message\":\"تم الحفظ. جاري الاتصال بـ \" + ssid + \"...\"}";
    server.send(200, "application/json", resp);

    // Try to connect after sending response
    delay(100);
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());
}

static void handleWifiForget() {
    clearCredentials();
    server.send(200, "application/json", "{\"success\":true,\"message\":\"تم مسح البيانات. أعد تشغيل الجهاز.\"}");
}

// live sensor readings as JSON (polled by the page every 2 s)
static void handleData() {
    String j = "{";
    j += "\"dhtOk\":";
    j += dhtIsValid() ? "true" : "false";
    j += ",\"temp\":";
    j += String(dhtIsValid() ? getTemperature() : 0.0f, 1);
    j += ",\"hum\":";
    j += String(dhtIsValid() ? getHumidity() : 0.0f, 0);
    j += ",\"acsReady\":";
    j += acsIsReady() ? "true" : "false";
    j += ",\"acs\":[";
    for (uint8_t i = 0; i < ACS_COUNT; i++) {
        if (i > 0) j += ",";
        j += String(acsGetCurrent(i), 2);
    }
    j += "]}";
    server.send(200, "application/json", j);
}

static void handleToggle() {
    if (!server.hasArg("id") || !server.hasArg("state")) {
        server.send(400, "text/plain", "Missing arguments");
        return;
    }

    int id  = server.arg("id").toInt();
    bool on = (server.arg("state") == "true");

    if (id < 0 || id >= RELAY_COUNT) {
        server.send(400, "text/plain", "Bad relay id");
        return;
    }

    relaySet((uint8_t)id, on);     // the ONLY way we touch relays: via RelayControl

    eventPending = true;           // tell the main code (for buzzer tone)
    eventIndex   = (uint8_t)id;
    eventOn      = on;

    server.send(200, "text/plain", "OK");
}

void webPanelInit() {
    server.on("/", handleRoot);
    server.on("/wifi", handleWifiPage);
    server.on("/wifi/save", HTTP_POST, handleWifiSave);
    server.on("/wifi/forget", HTTP_POST, handleWifiForget);
    server.on("/data", handleData);
    server.on("/toggle", handleToggle);
    server.begin();
    Serial.println("Web panel started");
}

void webPanelUpdate() {
    server.handleClient();
}

bool webPanelGetRelayEvent(uint8_t &index, bool &on) {
    if (!eventPending) return false;
    eventPending = false;
    index = eventIndex;
    on    = eventOn;
    return true;
}