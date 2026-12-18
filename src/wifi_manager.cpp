#include "wifi_manager.h"

#ifndef NATIVE_TEST
#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <ImprovWiFiLibrary.h>
#include <Preferences.h>
#include <SD.h>
#include "boot_upload.h"
#include <ArduinoJson.h>
#include "config/config.h"
#include "version.h"
#include "screenshot_manager.h"
#include "lvgl_manager.h"
#include "settings_pin.h"
#include "touch_handler.h"
extern TouchHandler touchHandler;
#include "dashboard_html.h"
#include "albums.h"
#include "albums_html.h"
#include "settings_html.h"
#include "hardware_logic.h"
#include <Update.h>
#include "ota_html.h"

#if defined(ST7796_DRIVER)
    #define DEVICE_NAME "ESP32-3248S035C"
#elif defined(ILI9341_DRIVER)
    #define DEVICE_NAME "ESP32-2432S028R"
#else
    #define DEVICE_NAME "Unknown CYD Device"
#endif

static void configureStaticIP() {
#ifndef NATIVE_TEST
#ifdef STATIC_IP
    IPAddress local_ip;
    if (local_ip.fromString(STATIC_IP)) {
        IPAddress gateway_ip;
        IPAddress subnet_ip;
        IPAddress dns_ip;

        #ifdef STATIC_GATEWAY
        gateway_ip.fromString(STATIC_GATEWAY);
        #endif
        #ifdef STATIC_SUBNET
        subnet_ip.fromString(STATIC_SUBNET);
        #endif
        #ifdef STATIC_DNS
        dns_ip.fromString(STATIC_DNS);
        #endif

        if (WiFi.config(local_ip, gateway_ip, subnet_ip, dns_ip)) {
            Serial.println("[WiFi] Static IP configured successfully.");
        } else {
            Serial.println("[WiFi] Failed to configure Static IP.");
        }
    }
#endif
#endif
}

WifiManager::WifiManager(const std::string& ssid, const std::string& password)
    : _ssid(ssid), _password(password), _state(WIFI_STATE_DISCONNECTED), _lastReconnectAttempt(0), _connectionStartTime(0) {}

void WifiManager::begin() {
    Serial.println("[WiFi] Starting Wi-Fi Manager...");
#ifndef NATIVE_TEST
    WiFi.setAutoReconnect(true);
    WiFi.setTxPower(WIFI_POWER_11dBm);

    ImprovWiFi* improv = new ImprovWiFi(&Serial);
    improv->setDeviceInfo(ImprovTypes::ChipFamily::CF_ESP32, "CYD-Photo-Frame", "1.0", "CYD Photo Frame", "http://{LOCAL_IPV4}");
    
    improv->setCustomConnectWiFi([](const char *ssid, const char *password) {
        Serial.printf("\n[WiFi] Improv connecting to %s...\n", ssid);
        // Turn off AP mode to speed up STA connection and avoid channel conflicts
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        WiFi.disconnect();
        delay(100);
        
        WiFi.begin(ssid, password);
        int attempts = 0;
        // Wait up to 8 seconds (16 * 500ms) to prevent browser RPC timeout (usually 10s)
        while (WiFi.status() != WL_CONNECTED && attempts < 16) { 
            delay(500);
            attempts++;
        }
        return WiFi.status() == WL_CONNECTED;
    });

    improv->onImprovConnected([](const char *ssid, const char *password) {
        Serial.printf("\n[WiFi] Improv provisioned: %s\n", ssid);
        Preferences prefs;
        prefs.begin("settings", false);
        prefs.putString("wifi_ssid", ssid);
        prefs.putString("wifi_pass", password);
        prefs.putBool("wifi_on", true);
        prefs.end();
        delay(500);
        ESP.restart();
    });
    _improv = improv;
#endif
    WiFi.mode(WIFI_STA);
    
    if (_ssid.empty()) {
        Serial.println("[WiFi] No credentials configured. Launching AP mode directly...");
        startAPMode();
    } else {
        configureStaticIP();
        WiFi.begin(_ssid.c_str(), _password.c_str());
        _state = WIFI_STATE_CONNECTING;
        _connectionStartTime = millis();
        Serial.printf("[WiFi] Connecting to SSID: %s...\n", _ssid.c_str());
    }
}

void WifiManager::stop() {
    _state = WIFI_STATE_STOPPED;
    if (_dnsServer) {
        ((DNSServer*)_dnsServer)->stop();
    }
    if (_webServer) {
        ((WebServer*)_webServer)->stop();
    }
    stopScreenshotServer();
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    Serial.println("[WiFi] Wi-Fi stopped.");
}

void WifiManager::update() {
#ifndef NATIVE_TEST
    if (_improv) {
        ((ImprovWiFi*)_improv)->handleSerial();
    }
#endif
    wl_status_t status = WiFi.status();

    switch (_state) {
        case WIFI_STATE_DISCONNECTED:
            if (millis() - _lastReconnectAttempt > _reconnectInterval) {
                _lastReconnectAttempt = millis();
                Serial.println("[WiFi] Reconnecting...");
                configureStaticIP();
                WiFi.begin(_ssid.c_str(), _password.c_str());
                _state = WIFI_STATE_CONNECTING;
                _connectionStartTime = millis();
            }
            break;

        case WIFI_STATE_STOPPED:
            // Do nothing when stopped
            break;

        case WIFI_STATE_CONNECTING:
            if (status == WL_CONNECTED) {
                _state = WIFI_STATE_CONNECTED;
                Serial.print("[WiFi] Connected! IP address: ");
                Serial.println(WiFi.localIP());
                startScreenshotServer();
            } else if (status == WL_CONNECT_FAILED || status == WL_NO_SSID_AVAIL || (millis() - _connectionStartTime > _connectionTimeout)) {
                Serial.println("[WiFi] Connection failed or timed out. Transitioning to AP Mode...");
                startAPMode();
            }
            break;

        case WIFI_STATE_CONNECTED:
            if (status != WL_CONNECTED) {
                _state = WIFI_STATE_DISCONNECTED;
                _lastReconnectAttempt = millis();
                Serial.println("[WiFi] Connection lost.");
                stopScreenshotServer();
            } else if (_webServer) {
                ((WebServer*)_webServer)->handleClient();
            }
            break;

        case WIFI_STATE_AP_MODE:
            if (WiFi.status() == WL_CONNECTED) {
                Serial.println("[WiFi] Wi-Fi connected in background. Stopping AP Mode...");
                if (_dnsServer) {
                    ((DNSServer*)_dnsServer)->stop();
                    delete (DNSServer*)_dnsServer;
                    _dnsServer = nullptr;
                }
                if (_webServer) {
                    ((WebServer*)_webServer)->stop();
                    delete (WebServer*)_webServer;
                    _webServer = nullptr;
                }
                WiFi.softAPdisconnect(true);
                WiFi.mode(WIFI_STA);
                _state = WIFI_STATE_CONNECTED;
                Serial.print("[WiFi] Connected! IP address: ");
                Serial.println(WiFi.localIP());
                startScreenshotServer();
            } else {
                updateScan();
                if (_dnsServer) ((DNSServer*)_dnsServer)->processNextRequest();
                if (_webServer) ((WebServer*)_webServer)->handleClient();
            }
            break;
    }
}

WifiState WifiManager::getState() const {
    return _state;
}

std::string WifiManager::getIPAddress() const {
    if (_state == WIFI_STATE_CONNECTED) {
        return WiFi.localIP().toString().c_str();
    } else if (_state == WIFI_STATE_AP_MODE) {
        return "192.168.4.1";
    }
    return "0.0.0.0";
}

std::string WifiManager::getAPSSID() const {
    String mac = WiFi.macAddress();
    std::string cleanMac = "";
    for (size_t i = 0; i < mac.length(); i++) {
        if (mac[i] != ':') {
            cleanMac += mac[i];
        }
    }
    std::string suffix = "";
    if (cleanMac.length() >= 4) {
        suffix = cleanMac.substr(cleanMac.length() - 4);
    } else {
        suffix = "ESP32";
    }
    for (size_t i = 0; i < suffix.length(); i++) {
        suffix[i] = toupper(suffix[i]);
    }
    return "cyd-photo-frame-" + suffix;
}

void WifiManager::startAPMode() {
    _state = WIFI_STATE_AP_MODE;
    std::string apSSID = getAPSSID();
    Serial.printf("[WiFi] Entering AP Mode. SSID: %s\n", apSSID.c_str());

    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
    delay(200);

    WiFi.mode(WIFI_AP_STA);
    WiFi.setTxPower(WIFI_POWER_11dBm);
    delay(100);

    IPAddress apIP(192, 168, 4, 1);
    WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
    delay(100);
    
    Preferences prefs;
    prefs.begin("settings", true);
    String apPasswordStr = prefs.getString("ap_pass", "");
    prefs.end();
    
    _openAP = apPasswordStr.length() < 8;
    if (!_openAP) {
        WiFi.softAP(apSSID.c_str(), apPasswordStr.c_str());
    } else {
        WiFi.softAP(apSSID.c_str(), nullptr);
    }
    delay(200);

    _cachedNetworksHTML.clear();
    _scan.begin(millis());

    DNSServer* dns = new DNSServer();
    dns->setErrorReplyCode(DNSReplyCode::NoError);
    dns->start(53, "*", apIP);
    _dnsServer = dns;

    WebServer* server = new WebServer(80);
    server->on("/", [this]() { handleRoot(); });
    server->on("/save", [this]() { handleSave(); });
    server->on("/scan", [this]() {
        _scan.begin(millis());
        auto s = (WebServer*)_webServer;
        s->sendHeader("Location", "/");
        s->send(303);
    });
    server->on("/networks", HTTP_GET, [this]() {
        auto s = (WebServer*)_webServer;
        s->sendHeader("Cache-Control", "no-store");
        if (_scan.busy()) s->send(202, "text/plain", "Scanning");
        else s->send(200, "text/html", _cachedNetworksHTML.c_str());
    });
    server->onNotFound([this]() { handleNotFound(); });
    server->begin();
    _webServer = server;

    Serial.println("[WiFi] AP Mode Web Server and DNS Server started.");
}

void WifiManager::updateScan() {
    int count = 0;
    if (!_scan.poll(WiFi, millis(), count)) return;
    Serial.printf("[WiFi] Portal scan %u: %d networks\n", _scan.attempt(), count);
    if (count > 0) {
        _cachedNetworksHTML.clear();
        for (int i = 0; i < count; ++i) {
            String name = WiFi.SSID(i);
            name.replace("&", "&amp;");
            name.replace("<", "&lt;");
            name.replace(">", "&gt;");
            _cachedNetworksHTML += "<div class='net-item' onclick='selectSSID(this.firstElementChild.textContent)'><span>";
            _cachedNetworksHTML += name.c_str();
            _cachedNetworksHTML += "</span><span style='color: #a6adc8; font-size: 12px;'>" + std::to_string(WiFi.RSSI(i)) + " dBm</span></div>";
        }
    } else if (_cachedNetworksHTML.empty()) {
        _cachedNetworksHTML = count < 0 ? "Scan failed. Try Refresh List." : "No networks found";
    }
    WiFi.scanDelete();
}

void WifiManager::handleRoot() {
    WebServer* server = (WebServer*)_webServer;
    server->sendHeader("Cache-Control", "no-store");
    String html = "<!DOCTYPE html><html><head><meta charset=\"UTF-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">";
    html += "<title>CYD Photo Frame WiFi Setup</title>";
    html += "<style>";
    html += "body { font-family: 'Inter', system-ui, sans-serif; background: #1e1e2e; color: #cdd6f4; margin: 0; padding: 20px; display: flex; justify-content: center; align-items: center; min-height: 100vh; box-sizing: border-box; }";
    html += ".card { background: #181825; border-radius: 12px; padding: 30px; width: 100%; max-width: 400px; box-shadow: 0 8px 30px rgba(0,0,0,0.3); border: 1px solid #313244; }";
    html += "h2 { color: #f5c2e7; margin-top: 0; margin-bottom: 20px; font-weight: 600; text-align: center; }";
    html += "label { display: block; margin-bottom: 8px; color: #a6adc8; font-size: 14px; }";
    html += "select, input[type='text'], input[type='password'] { width: 100%; padding: 12px; margin-bottom: 20px; border-radius: 6px; border: 1px solid #45475a; background: #313244; color: #cdd6f4; font-size: 16px; box-sizing: border-box; }";
    html += "select:focus, input:focus { outline: none; border-color: #f5c2e7; }";
    html += "button { width: 100%; padding: 12px; background: #cba6f7; border: none; border-radius: 6px; color: #11111b; font-size: 16px; font-weight: bold; cursor: pointer; transition: background 0.2s; }";
    html += "button:hover { background: #f5c2e7; }";
    html += ".net-list { margin-bottom: 20px; max-height: 150px; overflow-y: auto; border: 1px solid #313244; border-radius: 6px; padding: 10px; background: #11111b; }";
    html += ".net-item { display: flex; justify-content: space-between; padding: 8px; cursor: pointer; border-bottom: 1px solid #1e1e2e; }";
    html += ".net-item:last-child { border-bottom: none; }";
    html += ".net-item:hover { background: #313244; color: #f5c2e7; }";
    html += "</style>";
    html += "<script>";
    html += "function selectSSID(ssid) { document.getElementById('ssid').value = ssid; }";
    html += "</script>";
    html += "</head><body>";
    html += "<div class='card'>";
    html += "<h2>Wi-Fi Configuration</h2>";
    html += "<form method='POST' action='/save'>";
    
    html += "<div style='display: flex; justify-content: space-between; align-items: center;'>";
    html += "<label style='margin-bottom: 0;'>Select Network</label>";
    html += "<a href='/scan' style='color: #cba6f7; font-size: 12px; text-decoration: none;'>🔄 Refresh List</a>";
    html += "</div>";
    html += "<div style='height: 8px;'></div>";
    
    html += "<div class='net-list'>";
    if (_scan.busy()) {
        html += R"html(Scanning 2.4 GHz...
<script>
async function pollNetworks() {
    try {
        const response = await fetch('/networks', {cache:'no-store'});
        if (response.status === 200) {
            document.querySelector('.net-list').innerHTML = await response.text();
            return;
        }
    } catch (e) {}
    setTimeout(pollNetworks, 1000);
}
setTimeout(pollNetworks, 1000);
</script>)html";
    } else html += _cachedNetworksHTML.c_str();
    html += "</div>";
    
    html += "<label for='ssid'>SSID</label>";
    html += "<input type='text' id='ssid' name='ssid' placeholder='SSID name' required>";
    
    html += "<label for='pass'>Password</label>";
    html += "<input type='password' id='pass' name='pass' placeholder='Password'>";
    html += R"html(<label><input type="checkbox" autocomplete="off" onchange="document.getElementById('pass').type=this.checked?'text':'password'"> Show password</label>)html";
    
    html += "<button type='submit'>Save & Connect</button>";
    html += "</form>";
    html += "</div>";
    html += "</body></html>";

    server->send(200, "text/html", html);
}

void WifiManager::handleSave() {
    WebServer* server = (WebServer*)_webServer;
    String ssid = server->arg("ssid");
    String pass = server->arg("pass");

    Serial.printf("[WiFi] Saved new credentials via captive portal: %s\n", ssid.c_str());

    String html = "<!DOCTYPE html><html><head><meta charset=\"UTF-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">";
    html += "<title>Credentials Saved</title>";
    html += "<style>";
    html += "body { font-family: 'Inter', system-ui, sans-serif; background: #1e1e2e; color: #cdd6f4; margin: 0; padding: 20px; display: flex; justify-content: center; align-items: center; min-height: 100vh; box-sizing: border-box; }";
    html += ".card { background: #181825; border-radius: 12px; padding: 30px; width: 100%; max-width: 400px; box-shadow: 0 8px 30px rgba(0,0,0,0.3); border: 1px solid #313244; text-align: center; }";
    html += "h2 { color: #a6e3a1; margin-top: 0; margin-bottom: 20px; }";
    html += "p { color: #cdd6f4; margin-bottom: 20px; line-height: 1.5; }";
    html += "</style></head><body>";
    html += "<div class='card'>";
    html += "<h2>Configuration Saved</h2>";
    html += "<p>Connecting to <strong>" + ssid + "</strong>...</p>";
    html += "<p>The device will now reboot to apply the new settings. You can close this page.</p>";
    html += "</div>";
    html += "</body></html>";

    server->send(200, "text/html", html);
    delay(2000);

    Preferences prefs;
    prefs.begin("settings", false);
    prefs.putString("wifi_ssid", ssid);
    prefs.putString("wifi_pass", pass);
    prefs.putBool("wifi_on", true); // Keep WiFi enabled
    prefs.end();

    ESP.restart();
}

void WifiManager::handleNotFound() {
    WebServer* server = (WebServer*)_webServer;
    server->sendHeader("Location", "http://192.168.4.1/", true);
    server->send(302, "text/plain", "");
}

extern void photoUploaded(size_t bytes);
static File _uploadFile;
static bool _uploadOk = false;
static std::string _destination, _temporary;
static size_t _uploadExpectedSize = 0;

const char uploadHtml[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>CYD Photo Frame Upload</title>
<style>
body { font-family: 'Inter', system-ui, sans-serif; background: #1e1e2e; color: #cdd6f4; margin: 0; padding: 20px; display: flex; justify-content: center; align-items: center; min-height: 100vh; box-sizing: border-box; flex-direction: column; }
.header { margin-bottom: 20px; text-align: center; }
.header h1 { color: #f5c2e7; margin: 0; font-weight: 700; font-size: 28px; }
.card { background: #181825; border-radius: 12px; padding: 30px; width: 100%; max-width: 500px; box-shadow: 0 8px 30px rgba(0,0,0,0.3); border: 1px solid #313244; }
h2 { color: #cdd6f4; margin-top: 0; margin-bottom: 20px; font-weight: 600; text-align: center; font-size: 20px; }
.drop-zone { border: 2px dashed #45475a; border-radius: 8px; padding: 40px 20px; cursor: pointer; transition: all 0.2s; background: #11111b; margin-bottom: 20px; text-align: center; }
.drop-zone.dragover { border-color: #cba6f7; background: #313244; }
.drop-zone p { color: #a6adc8; margin: 0; pointer-events: none; font-size: 16px; line-height: 1.5; }
.progress-list { margin-bottom: 15px; max-height: 250px; overflow-y: auto; }
.file-item { display: flex; justify-content: space-between; align-items: center; margin-bottom: 8px; font-size: 14px; background: #313244; padding: 12px; border-radius: 6px; }
.file-info { display: flex; justify-content: space-between; width: 100%; align-items: center; }
.file-name { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; max-width: 60%; }
.file-status { color: #a6adc8; font-weight: bold; font-size: 13px; }
.remove-btn { background: #f38ba8; color: #11111b; border: none; border-radius: 4px; padding: 4px 10px; cursor: pointer; font-size: 12px; font-weight: bold; margin-left: 10px; transition: background 0.2s; }
.remove-btn:hover { background: #e78284; }
.remove-btn:disabled { background: #45475a; cursor: not-allowed; color: #a6adc8; }
.success { color: #a6e3a1; }
.error { color: #f38ba8; }
input[type="file"] { display: none; }
.upload-btn { width: 100%; padding: 12px; background: #cba6f7; border: none; border-radius: 6px; color: #11111b; font-size: 16px; font-weight: bold; cursor: pointer; transition: background 0.2s; display: none; }
.upload-btn:hover { background: #f5c2e7; }
.upload-btn:disabled { background: #45475a; cursor: not-allowed; color: #a6adc8; }
.restart-btn { width: 100%; padding: 12px; background: #f38ba8; border: none; border-radius: 6px; color: #11111b; font-size: 16px; font-weight: bold; cursor: pointer; transition: background 0.2s; display: none; margin-top: 10px; }
.restart-btn:hover { background: #e78284; }
.btn-back { display: block; margin-top: 15px; color: #a6adc8; text-decoration: none; font-size: 14px; text-align: center; transition: color 0.2s; }
.btn-back:hover { color: #cdd6f4; }
.version { color: #a6adc8; font-size: 14px; margin-top: 5px; margin-bottom: 0; }
</style>
</head>
<body>
<div class="card">
<div class="header">
    <h1>CYD Photo Frame</h1>
    <p class="version">Version %APP_VERSION%</p>
</div>
    <p style="color: #a6adc8; font-size: 14px; margin-bottom: 20px; text-align: center;">Upload JPEG photos to <strong id="destination"></strong>.<br><a style="color:#89b4fa" href="/albums">Manage albums</a></p>
<div class="drop-zone" id="dropZone">
    <p>Drag & Drop images here<br>or click to browse</p>
</div>
<input type="file" id="fileInput" multiple accept=".jpg,.jpeg">
<div class="progress-list" id="progressList"></div>
<button id="uploadBtn" class="upload-btn">Upload All</button>
<button id="restartBtn" class="restart-btn">Restart Device</button>
<a href="/" class="btn-back">&larr; Back to Dashboard</a>
<p style="margin-top: 25px; margin-bottom: 0; font-size: 13px; color: #6c7086; text-align: center;">Built for %DEVICE_NAME% | <a href="https://github.com/nicholaswilde/cyd-photo-frame" target="_blank" style="color: #89b4fa; text-decoration: none;">GitHub</a></p>
</div>
<script>
const album = new URLSearchParams(location.search).get("album") || "";
document.getElementById("destination").textContent = album || "SD root";
const dropZone = document.getElementById('dropZone');
const fileInput = document.getElementById('fileInput');
const progressList = document.getElementById('progressList');
const uploadBtn = document.getElementById('uploadBtn');
const restartBtn = document.getElementById('restartBtn');
let filesQueue = [];
let isUploading = false;

dropZone.addEventListener('click', () => { if (!isUploading) fileInput.click(); });
dropZone.addEventListener('dragover', (e) => { e.preventDefault(); if(!isUploading) dropZone.classList.add('dragover'); });
dropZone.addEventListener('dragleave', () => dropZone.classList.remove('dragover'));
dropZone.addEventListener('drop', (e) => {
    e.preventDefault();
    dropZone.classList.remove('dragover');
    if(!isUploading) handleFiles(e.dataTransfer.files);
});
fileInput.addEventListener('change', (e) => handleFiles(e.target.files));
uploadBtn.addEventListener('click', () => {
    if (filesQueue.length > 0) {
        isUploading = true;
        uploadBtn.disabled = true;
        dropZone.style.opacity = '0.5';
        dropZone.style.cursor = 'not-allowed';
        document.querySelectorAll('.remove-btn').forEach(b => b.disabled = true);
        processQueue();
    }
});

function handleFiles(files) {
    if(isUploading) return;
    for (let f of files) {
        let id = 'file-' + Math.random().toString(36).substr(2, 9);
        let el = document.createElement('div');
        el.className = 'file-item';
        el.id = 'item-' + id;
        el.innerHTML = `
            <div class="file-info">
                <span class="file-name"></span>
                <div>
                    <span class='file-status' id='${id}'>Queued</span>
                    <button class="remove-btn" onclick="removeFile('${id}')">X</button>
                </div>
            </div>`;
        el.querySelector(".file-name").textContent = f.name;
        progressList.appendChild(el);
        filesQueue.push({file: f, id: id});
    }
    updateUploadButton();
}

window.removeFile = function(id) {
    if(isUploading) return;
    filesQueue = filesQueue.filter(item => item.id !== id);
    document.getElementById('item-' + id).remove();
    updateUploadButton();
}

function updateUploadButton() {
    let pending = filesQueue.filter(i => document.getElementById(i.id).textContent === 'Queued').length;
    if (pending > 0 && !isUploading) {
        uploadBtn.style.display = 'block';
        uploadBtn.disabled = false;
        uploadBtn.textContent = `Upload All (${pending})`;
    } else if (!isUploading) {
        uploadBtn.style.display = 'none';
    }
}

async function processQueue() {
    let item = filesQueue.find(i => document.getElementById(i.id).textContent === 'Queued');
    if (!item) {
        isUploading = false;
        dropZone.style.opacity = '1';
        dropZone.style.cursor = 'pointer';
        uploadBtn.textContent = 'Upload Complete!';
        restartBtn.style.display = 'block';
        setTimeout(() => {
            updateUploadButton();
        }, 2000);
        return;
    }
    
    let statusEl = document.getElementById(item.id);
    let removeBtn = document.querySelector(`#item-${item.id} .remove-btn`);
    if(removeBtn) removeBtn.style.display = 'none';
    
    statusEl.textContent = 'Uploading...';
    
    let formData = new FormData();
    formData.append('f', item.file);
    
    try {
        let res = await fetch('/upload?size=' + item.file.size + "&album=" + encodeURIComponent(album), { method: 'POST', body: formData });
        if (res.ok) {
            statusEl.textContent = 'Done';
            statusEl.className = 'file-status success';
        } else {
            statusEl.textContent = await res.text();
            statusEl.className = 'file-status error';
        }
    } catch(e) {
        statusEl.textContent = 'Failed';
        statusEl.className = 'file-status error';
    }
    processQueue();
}

restartBtn.addEventListener('click', async () => {
    restartBtn.textContent = 'Restarting...';
    restartBtn.disabled = true;
    try {
        await fetch('/restart', { method: 'POST' });
    } catch(e) {}
    setTimeout(() => {
        window.location.reload();
    }, 4000);
});
</script>
</body>
</html>
)rawliteral";

void WifiManager::startScreenshotServer() {
    if (_webServer) {
        stopScreenshotServer();
    }
    WebServer* server = new WebServer(80);
    Albums::routes(server);
    server->on("/albums", HTTP_GET, [server]() { server->send_P(200, "text/html", albumsHtml); });
    server->on("/screenshot", [this]() { handleScreenshot(); });
    server->on("/api/orientation", HTTP_POST, [this]() { handleOrientation(); });
    server->on("/api/screen", HTTP_POST, [this]() { handleScreen(); });

    server->on("/", HTTP_GET, [this]() { handleDashboard(); });
    BootUpload::routes(server);
    server->on("/settings", HTTP_GET, [this]() { handleSettings(); });
    server->on("/settings/save", HTTP_POST, [this]() { handleSettingsSave(); });
    server->on("/api/config", HTTP_GET, [this]() { handleApiConfigGet(); });
    server->on("/api/config", HTTP_POST, [this]() { handleApiConfigPost(); });

    server->on("/update", HTTP_GET, [this]() {
        WebServer* s = (WebServer*)_webServer;
        String html = String(ota_html);
        html.replace("%DEVICE_NAME%", DEVICE_NAME);
        html.replace("%APP_VERSION%", APP_VERSION);
        s->send(200, "text/html", html);
    });

    server->on("/update", HTTP_POST, [this]() {
        WebServer* s = (WebServer*)_webServer;
        s->sendHeader("Connection", "close");
        if (Update.hasError()) {
            s->send(500, "text/plain", String(Update.errorString()));
        } else {
            s->send(200, "text/plain", "OK");
            delay(1000);
            ESP.restart();
        }
    }, [this]() {
        WebServer* s = (WebServer*)_webServer;
        HTTPUpload& upload = s->upload();
        if (upload.status == UPLOAD_FILE_START) {
            Serial.printf("Update start: %s\n", upload.filename.c_str());
            if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
                Update.printError(Serial);
            }
        } else if (upload.status == UPLOAD_FILE_WRITE) {
            if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
                Update.printError(Serial);
            }
        } else if (upload.status == UPLOAD_FILE_END) {
            if (Update.end(true)) {
                Serial.printf("Update Success: %u bytes\nRebooting...\n", upload.totalSize);
            } else {
                Update.printError(Serial);
            }
        }
    });

    server->on("/upload", HTTP_GET, [this]() {
        WebServer* s = (WebServer*)_webServer;
        String html = String(uploadHtml);
        html.replace("%DEVICE_NAME%", DEVICE_NAME);
        html.replace("%APP_VERSION%", APP_VERSION);
        s->send(200, "text/html", html);
    });

    server->on("/restart", HTTP_POST, [this]() {
        WebServer* s = (WebServer*)_webServer;
        s->send(200, "text/plain", "Restarting...");
        delay(500);
        ESP.restart();
    });

    server->on("/upload", HTTP_POST, [server]() {
        server->send(_uploadOk ? 200 : 400, "text/plain", _uploadOk ? "OK" : "Upload failed. Check filename, space and duplicates.");
        _uploadOk = false;
    }, [server]() {
        auto &upload = server->upload();
        if (upload.status == UPLOAD_FILE_START) {
            _uploadOk = false;
            _uploadExpectedSize = server->arg("size").toInt();
            std::string id = server->arg("album").c_str();
            auto name = upload.filename;
            if (name.startsWith("/")) name.remove(0, 1);
            _destination = Albums::photo(id, name.c_str());
            if (_destination.empty() || !Albums::exists(id) || SD.exists(_destination.c_str())) return;
            _temporary = _destination + ".part";
            if (SD.exists(_temporary.c_str())) return;
            _uploadFile = SD.open(_temporary.c_str(), FILE_WRITE);
        } else if (_uploadFile && upload.status == UPLOAD_FILE_WRITE) {
            if (_uploadFile.write(upload.buf, upload.currentSize) != upload.currentSize) {
                _uploadFile.close();
                SD.remove(_temporary.c_str());
            } else if (_uploadExpectedSize) {
                LVGLManager::updateUploadProgress(upload.totalSize, _uploadExpectedSize);
            }
        } else if (_uploadFile && (upload.status == UPLOAD_FILE_END || upload.status == UPLOAD_FILE_ABORTED)) {
            _uploadFile.close();
            _uploadOk = upload.status == UPLOAD_FILE_END && upload.totalSize > 0 &&
                (!_uploadExpectedSize || upload.totalSize == _uploadExpectedSize) &&
                !SD.exists(_destination.c_str()) && SD.rename(_temporary.c_str(), _destination.c_str());
            if (_uploadOk) {
                Albums::invalidate(_destination);
                photoUploaded(upload.totalSize);
            }
            else SD.remove(_temporary.c_str());
        }
    });

    server->begin();
    _webServer = server;
    Serial.println("[WiFi] Screenshot server started on port 80.");
}

void WifiManager::stopScreenshotServer() {
    if (_webServer) {
        ((WebServer*)_webServer)->stop();
        delete (WebServer*)_webServer;
        _webServer = nullptr;
        Serial.println("[WiFi] Screenshot server stopped.");
    }
}

void WifiManager::handleScreenshot() {
    WebServer* server = (WebServer*)_webServer;
    const char* tmpPath = "/~scr_tmp.bmp";

    if (!ScreenshotManager::captureToSD(tmpPath)) {
        server->send(500, "text/plain", "Error: Screenshot capture failed");
        return;
    }

    File f = SD.open(tmpPath, FILE_READ);
    if (!f) {
        server->send(500, "text/plain", "Error: Cannot open temp screenshot file");
        SD.remove(tmpPath);
        return;
    }

    const uint32_t totalSize = f.size();
    server->setContentLength(totalSize);
    server->send(200, "image/bmp", "");

    WiFiClient client = server->client();
    uint8_t xferBuf[512];
    while (f.available()) {
        size_t n = f.read(xferBuf, sizeof(xferBuf));
        if (n > 0) {
            client.write(xferBuf, n);
        }
    }

    f.close();
    SD.remove(tmpPath);
    Serial.println("[WiFi] Screenshot streamed to remote client.");
}

void WifiManager::handleOrientation() {
    WebServer* server = (WebServer*)_webServer;
    
    Preferences prefs;
    prefs.begin("settings", true);
    bool apiServerEnabled = prefs.getBool("api_srv", DEFAULT_API_SERVER_ENABLED);
    prefs.end();
    
    if (!apiServerEnabled) {
        server->send(403, "text/plain", "Forbidden: API server disabled in settings");
        return;
    }
    
    if (server->hasArg("val")) {
        int rot = server->arg("val").toInt();
        Preferences prefs;
        prefs.begin("settings", false);
        prefs.putInt("orientation", rot);
        prefs.putInt("cached_rot", rot);
        prefs.end();
        server->send(200, "text/plain", "Orientation set. Rebooting...");
        delay(1000);
        ESP.restart();
    } else {
        server->send(400, "text/plain", "Missing 'val' argument");
    }
}

void WifiManager::handleScreen() {
    WebServer* server = (WebServer*)_webServer;
    
    Preferences prefs;
    prefs.begin("settings", true);
    bool apiServerEnabled = prefs.getBool("api_srv", DEFAULT_API_SERVER_ENABLED);
    prefs.end();
    
    if (!apiServerEnabled) {
        server->send(403, "text/plain", "Forbidden: API server disabled in settings");
        return;
    }
    
    if (server->hasArg("index")) {
        String tab = server->arg("index");
        if (tab == "settings" && SettingsPin::enabled()) {
            server->send(403, "text/plain", "Unlock settings on the device");
            return;
        }
        if (tab == "settings") LVGLManager::showSettings();
        else if (tab == "sd_error") LVGLManager::showSDError();
        else if (tab == "warn") LVGLManager::showNoPhotosWarning();
        else if (tab == "opt") LVGLManager::showOptimizationScreen();
        else if (tab == "ap") LVGLManager::showAPModeScreen("TEST_AP", "192.168.4.1");
        else if (tab == "clear_cache") LVGLManager::showClearCacheScreen();
        else if (tab == "loading") LVGLManager::showLoadingSlideshowScreen("Loading slideshow...", false);
        else if (tab == "resuming") LVGLManager::showLoadingSlideshowScreen("Resuming slideshow...", false);
        server->send(200, "text/plain", "Screen switched.");
    } else {
        server->send(400, "text/plain", "Missing 'index' argument");
    }
}

void WifiManager::handleDashboard() {
    WebServer* server = (WebServer*)_webServer;
    
    Preferences prefs;
    prefs.begin("settings", true);
    bool apiServerEnabled = prefs.getBool("api_srv", DEFAULT_API_SERVER_ENABLED);
    prefs.end();
    
    if (!apiServerEnabled) {
        server->send(403, "text/plain", "Forbidden: API server disabled in settings");
        return;
    }
    
    String html = String(dashboard_html);
    html.replace("%APP_VERSION%", APP_VERSION);
    html.replace("%DEVICE_NAME%", DEVICE_NAME);
    server->send(200, "text/html", html);
}

void WifiManager::handleSettings() {
    WebServer* server = (WebServer*)_webServer;
    Preferences prefs;
    prefs.begin("settings", true);
    
    int brightness = DEFAULT_BRIGHTNESS;
    bool autoBright = DEFAULT_AUTO_BRIGHTNESS;
    unsigned long delayMs = DEFAULT_SLIDESHOW_INTERVAL_MS;
    bool randomMode = DEFAULT_RANDOM_MODE;
    bool showFilename = DEFAULT_SHOW_FILENAME;
    bool inactivitySleep = DEFAULT_INACTIVITY_SLEEP;
    int themeFlavor = DEFAULT_THEME_FLAVOR;
    int screenOrientation = DEFAULT_SCREEN_ORIENTATION;
    int ledBrightness = DEFAULT_LED_BRIGHTNESS;
    bool isLedEnabled = DEFAULT_LED_ENABLED;
    bool isWifiEnabled = true;
    bool isMqttEnabled = false;
    std::string wifiSSID = DEFAULT_WIFI_SSID;
    std::string wifiPassword = DEFAULT_WIFI_PASSWORD;
    bool bypassOptimization = DEFAULT_BYPASS_OPTIMIZATION;
    bool bootFromCache = false;
    
    HardwareLogic::loadSettings(prefs, brightness, autoBright, delayMs, randomMode, showFilename, inactivitySleep, themeFlavor, screenOrientation, ledBrightness, isLedEnabled, isWifiEnabled, isMqttEnabled, wifiSSID, wifiPassword, bypassOptimization, bootFromCache);
    
    String mqttServer = prefs.getString("mqtt_server", "");
    int mqttPort = prefs.getInt("mqtt_port", 1883);
    String mqttUser = prefs.getString("mqtt_user", "");
    String mqttPassword = prefs.getString("mqtt_pass", "");
    String apPassword = prefs.getString("ap_pass", "");
    String mqttBaseTopic = prefs.getString("mqtt_topic", DEFAULT_MQTT_BASE_TOPIC);
    
    bool isStaticIpEnabled = prefs.getBool("static_ip_en", false);
    String staticIp = prefs.getString("static_ip", "");
    if (staticIp.isEmpty() && WiFi.status() == WL_CONNECTED) staticIp = WiFi.localIP().toString();
    
    String staticGw = prefs.getString("static_gw", "");
    if (staticGw.isEmpty() && WiFi.status() == WL_CONNECTED) staticGw = WiFi.gatewayIP().toString();
    
    String staticSn = prefs.getString("static_sn", "");
    if (staticSn.isEmpty() && WiFi.status() == WL_CONNECTED) staticSn = WiFi.subnetMask().toString();
    
    String staticDns = prefs.getString("static_dns", "");
    if (staticDns.isEmpty() && WiFi.status() == WL_CONNECTED) staticDns = WiFi.dnsIP().toString();
    
    prefs.end();

    String html = String(settings_html);
    html.replace("%APP_VERSION%", APP_VERSION);
    
    html.replace("%THEME_MOCHA%", themeFlavor == 0 ? "selected" : "");
    html.replace("%THEME_MACCHIATO%", themeFlavor == 1 ? "selected" : "");
    html.replace("%THEME_FRAPPE%", themeFlavor == 2 ? "selected" : "");
    html.replace("%THEME_LATTE%", themeFlavor == 3 ? "selected" : "");
    
    for (unsigned i = 0; i < MenuHold::count; ++i) {
        html.replace(String("%HOLD_") + i + "%", touchHandler.menuHoldMs() == MenuHold::durations[i] ? "selected" : "");
    }
    html.replace("%ORIENT_0%", screenOrientation == 0 ? "selected" : "");
    html.replace("%ORIENT_1%", screenOrientation == 1 ? "selected" : "");
    html.replace("%ORIENT_2%", screenOrientation == 2 ? "selected" : "");
    html.replace("%ORIENT_3%", screenOrientation == 3 ? "selected" : "");
    
    html.replace("%BRIGHTNESS%", String((brightness * 100) / 255));
    html.replace("%AUTO_BRIGHTNESS%", autoBright ? "checked" : "");
    html.replace("%INACTIVITY_SLEEP%", inactivitySleep ? "checked" : "");
    
    html.replace("%DELAY_2%", delayMs == 2000 ? "selected" : "");
    html.replace("%DELAY_5%", delayMs == 5000 ? "selected" : "");
    html.replace("%DELAY_10%", delayMs == 10000 ? "selected" : "");
    html.replace("%DELAY_15%", delayMs == 15000 ? "selected" : "");
    html.replace("%DELAY_30%", delayMs == 30000 ? "selected" : "");
    html.replace("%DELAY_60%", delayMs == 60000 ? "selected" : "");
    html.replace("%RANDOM_MODE%", randomMode ? "checked" : "");
    html.replace("%SHOW_FILENAME%", showFilename ? "checked" : "");
    html.replace("%BYPASS_OPT%", bypassOptimization ? "checked" : "");
    for (int i = 0; i < 3; ++i)
        html.replace(String("%MODE_") + i + "%", Startup::mode() == i ? "selected" : "");
    html.replace("%PHOTO_STATUS%", Startup::photo.empty() ? "selected" : "");
    html.replace("%PHOTO_FOLDER%", Startup::photo == "Folder" ? "selected" : "");
    html.replace("%PHOTO_KEEP%", Startup::validPhoto(Startup::photo) ? "selected" : "");
    
    html.replace("%LED_ENABLED%", isLedEnabled ? "checked" : "");
    html.replace("%LED_BRIGHTNESS%", String((ledBrightness * 100) / 255));
    html.replace("%WIFI_ENABLED%", isWifiEnabled ? "checked" : "");
    
    bool apiServerEnabled = prefs.getBool("api_srv", DEFAULT_API_SERVER_ENABLED);
    html.replace("%API_SERVER_ENABLED%", apiServerEnabled ? "checked" : "");
    
    html.replace("%MQTT_ENABLED%", isMqttEnabled ? "checked" : "");
    
    html.replace("%MQTT_SERVER%", mqttServer);
    html.replace("%MQTT_PORT%", String(mqttPort));
    html.replace("%MQTT_USER%", mqttUser);
    html.replace("%MQTT_PASSWORD%", mqttPassword);
    html.replace("%AP_PASSWORD%", apPassword);
    html.replace("%MQTT_BASE_TOPIC%", mqttBaseTopic);
    
    html.replace("%STATIC_IP_ENABLED%", isStaticIpEnabled ? "checked" : "");
    html.replace("%STATIC_IP%", staticIp);
    html.replace("%STATIC_GW%", staticGw);
    html.replace("%STATIC_SN%", staticSn);
    html.replace("%STATIC_DNS%", staticDns);
    
    html.replace("%DEVICE_NAME%", DEVICE_NAME);

    server->send(200, "text/html", html);
}

void WifiManager::handleSettingsSave() {
    WebServer* server = (WebServer*)_webServer;
    if (server->hasArg("album") && !Albums::select(server->arg("album").c_str())) {
        server->send(400, "text/plain", "Cannot select album");
        return;
    }
    Preferences prefs;
    prefs.begin("settings", false);
    
    int brightness = DEFAULT_BRIGHTNESS;
    bool autoBright = DEFAULT_AUTO_BRIGHTNESS;
    unsigned long delayMs = DEFAULT_SLIDESHOW_INTERVAL_MS;
    bool randomMode = DEFAULT_RANDOM_MODE;
    bool showFilename = DEFAULT_SHOW_FILENAME;
    bool inactivitySleep = DEFAULT_INACTIVITY_SLEEP;
    int themeFlavor = DEFAULT_THEME_FLAVOR;
    int screenOrientation = DEFAULT_SCREEN_ORIENTATION;
    int ledBrightness = DEFAULT_LED_BRIGHTNESS;
    bool isLedEnabled = DEFAULT_LED_ENABLED;
    bool isWifiEnabled = true;
    bool isMqttEnabled = false;
    std::string wifiSSID = DEFAULT_WIFI_SSID;
    std::string wifiPassword = DEFAULT_WIFI_PASSWORD;
    bool bypassOptimization = DEFAULT_BYPASS_OPTIMIZATION;
    bool bootFromCache = false;
    
    HardwareLogic::loadSettings(prefs, brightness, autoBright, delayMs, randomMode, showFilename, inactivitySleep, themeFlavor, screenOrientation, ledBrightness, isLedEnabled, isWifiEnabled, isMqttEnabled, wifiSSID, wifiPassword, bypassOptimization, bootFromCache);
    
    if (server->hasArg("theme_flavor")) themeFlavor = server->arg("theme_flavor").toInt();
    if (server->hasArg("menu_hold_ms")) {
        String value = server->arg("menu_hold_ms");
        for (auto ms : MenuHold::durations) {
            if (value == String(ms)) prefs.putUInt("menu_hold_ms", ms);
        }
    }
    if (server->hasArg("screen_orientation")) screenOrientation = server->arg("screen_orientation").toInt();
    if (server->hasArg("brightness")) brightness = (server->arg("brightness").toInt() * 255) / 100;
    
    autoBright = server->hasArg("auto_brightness");
    inactivitySleep = server->hasArg("inactivity_sleep");
    
    if (server->hasArg("slideshow_interval")) delayMs = server->arg("slideshow_interval").toInt() * 1000;
    
    randomMode = server->hasArg("random_mode");
    showFilename = server->hasArg("show_filename");
    bypassOptimization = server->hasArg("bypass_opt");
    int mode = Startup::parse(server->arg("boot_mode").c_str());
    String photo = server->arg("boot_photo");
    if (mode < 0 || (photo != "Keep" && !Startup::choose(photo.c_str()))) {
        server->send(400, "text/plain", "Invalid boot mode or photo unavailable");
        return;
    }
    bootFromCache = mode == Startup::Cache;
    prefs.putBool("smart_boot", mode == Startup::Smart);
    prefs.putString("boot_photo", Startup::photo.c_str());
    
    isLedEnabled = server->hasArg("led_enabled");
    if (server->hasArg("led_brightness")) ledBrightness = (server->arg("led_brightness").toInt() * 255) / 100;
    
    isWifiEnabled = server->hasArg("wifi_enabled");
    prefs.putBool("api_srv", server->hasArg("api_server_enabled"));
    isMqttEnabled = server->hasArg("mqtt_enabled");
    
    if (server->hasArg("mqtt_server")) prefs.putString("mqtt_server", server->arg("mqtt_server"));
    if (server->hasArg("mqtt_port")) prefs.putInt("mqtt_port", server->arg("mqtt_port").toInt());
    if (server->hasArg("mqtt_user")) prefs.putString("mqtt_user", server->arg("mqtt_user"));
    if (server->hasArg("mqtt_password")) prefs.putString("mqtt_pass", server->arg("mqtt_password"));
    if (server->hasArg("ap_password")) prefs.putString("ap_pass", server->arg("ap_password"));
    if (server->hasArg("mqtt_base_topic")) {
        String topic = server->arg("mqtt_base_topic");
        if (topic.length() > 0 && !topic.endsWith("/")) {
            topic += "/";
        }
        prefs.putString("mqtt_topic", topic);
    }

    bool staticIpEnabled = server->hasArg("static_ip_enabled");
    prefs.putBool("static_ip_en", staticIpEnabled);
    if (server->hasArg("static_ip")) prefs.putString("static_ip", server->arg("static_ip"));
    if (server->hasArg("static_gw")) prefs.putString("static_gw", server->arg("static_gw"));
    if (server->hasArg("static_sn")) prefs.putString("static_sn", server->arg("static_sn"));
    if (server->hasArg("static_dns")) prefs.putString("static_dns", server->arg("static_dns"));
    
    HardwareLogic::saveSettings(prefs, brightness, autoBright, delayMs, randomMode, showFilename, inactivitySleep, themeFlavor, screenOrientation, ledBrightness, isLedEnabled, isWifiEnabled, isMqttEnabled, wifiSSID, wifiPassword, bypassOptimization, bootFromCache);
    
    prefs.end();
    
    server->sendHeader("Location", "/", true);
    server->send(302, "text/plain", "Settings saved. Rebooting...");
    
    delay(1000);
    ESP.restart();
}

void WifiManager::handleApiConfigGet() {
    WebServer* server = (WebServer*)_webServer;
    Preferences prefs;
    prefs.begin("settings", true);
    
    bool apiServerEnabled = prefs.getBool("api_srv", DEFAULT_API_SERVER_ENABLED);
    if (!apiServerEnabled) {
        prefs.end();
        server->send(403, "text/plain", "Forbidden: API server disabled in settings");
        return;
    }
    
    int brightness = DEFAULT_BRIGHTNESS;
    bool autoBright = DEFAULT_AUTO_BRIGHTNESS;
    unsigned long delayMs = DEFAULT_SLIDESHOW_INTERVAL_MS;
    bool randomMode = DEFAULT_RANDOM_MODE;
    bool showFilename = DEFAULT_SHOW_FILENAME;
    bool inactivitySleep = DEFAULT_INACTIVITY_SLEEP;
    int themeFlavor = DEFAULT_THEME_FLAVOR;
    int screenOrientation = DEFAULT_SCREEN_ORIENTATION;
    int ledBrightness = DEFAULT_LED_BRIGHTNESS;
    bool isLedEnabled = DEFAULT_LED_ENABLED;
    bool isWifiEnabled = true;
    bool isMqttEnabled = false;
    std::string wifiSSID = DEFAULT_WIFI_SSID;
    std::string wifiPassword = DEFAULT_WIFI_PASSWORD;
    bool bypassOptimization = DEFAULT_BYPASS_OPTIMIZATION;
    bool bootFromCache = false;
    
    HardwareLogic::loadSettings(prefs, brightness, autoBright, delayMs, randomMode, showFilename, inactivitySleep, themeFlavor, screenOrientation, ledBrightness, isLedEnabled, isWifiEnabled, isMqttEnabled, wifiSSID, wifiPassword, bypassOptimization, bootFromCache);
    
    JsonDocument doc;
    
    doc["brightness"] = (brightness * 100) / 255;
    doc["auto_brightness"] = autoBright;
    doc["slideshow_interval"] = delayMs / 1000;
    doc["random_mode"] = randomMode;
    doc["show_filename"] = showFilename;
    doc["inactivity_sleep"] = inactivitySleep;
    doc["theme_flavor"] = themeFlavor;
    doc["api_server_enabled"] = apiServerEnabled;
    doc["album"] = Albums::active.c_str();
    doc["menu_hold_ms"] = touchHandler.menuHoldMs();
    doc["screen_orientation"] = screenOrientation;
    doc["led_brightness"] = (ledBrightness * 100) / 255;
    doc["led_enabled"] = isLedEnabled;
    doc["wifi_enabled"] = isWifiEnabled;
    doc["mqtt_enabled"] = isMqttEnabled;
    doc["wifi_ssid"] = wifiSSID;
    doc["wifi_password"] = wifiPassword;
    doc["bypass_opt"] = bypassOptimization;
    doc["boot_cache"] = bootFromCache;
    doc["boot_mode"] = Startup::names[Startup::mode()];
    doc["boot_photo"] = Startup::photo.empty() ? "Status" : Startup::photo.c_str();
    
    doc["mqtt_server"] = prefs.getString("mqtt_server", "");
    doc["mqtt_port"] = prefs.getInt("mqtt_port", 1883);
    doc["mqtt_user"] = prefs.getString("mqtt_user", "");
    doc["mqtt_password"] = prefs.getString("mqtt_pass", "");
    doc["ap_password"] = prefs.getString("ap_pass", "");
    doc["mqtt_base_topic"] = prefs.getString("mqtt_topic", DEFAULT_MQTT_BASE_TOPIC);
    
    doc["static_ip_enabled"] = prefs.getBool("static_ip_en", false);
    
    String staticIp = prefs.getString("static_ip", "");
    if (staticIp.isEmpty() && WiFi.status() == WL_CONNECTED) staticIp = WiFi.localIP().toString();
    doc["static_ip"] = staticIp;
    
    String staticGw = prefs.getString("static_gw", "");
    if (staticGw.isEmpty() && WiFi.status() == WL_CONNECTED) staticGw = WiFi.gatewayIP().toString();
    doc["static_gateway"] = staticGw;
    
    String staticSn = prefs.getString("static_sn", "");
    if (staticSn.isEmpty() && WiFi.status() == WL_CONNECTED) staticSn = WiFi.subnetMask().toString();
    doc["static_subnet"] = staticSn;
    
    String staticDns = prefs.getString("static_dns", "");
    if (staticDns.isEmpty() && WiFi.status() == WL_CONNECTED) staticDns = WiFi.dnsIP().toString();
    doc["static_dns"] = staticDns;
    
    prefs.end();
    
    String response;
    serializeJson(doc, response);
    server->send(200, "application/json", response);
}

void WifiManager::handleApiConfigPost() {
    WebServer* server = (WebServer*)_webServer;
    
    Preferences apiPrefs;
    apiPrefs.begin("settings", true);
    bool apiServerEnabled = apiPrefs.getBool("api_srv", DEFAULT_API_SERVER_ENABLED);
    apiPrefs.end();
    
    if (!apiServerEnabled) {
        server->send(403, "text/plain", "Forbidden: API server disabled in settings");
        return;
    }
    
    if (!server->hasArg("plain")) {
        server->send(400, "text/plain", "Body not received");
        return;
    }
    
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, server->arg("plain"));
    if (error) {
        server->send(400, "text/plain", "Invalid JSON");
        return;
    }

    if (!doc["menu_hold_ms"].isNull() && (!doc["menu_hold_ms"].is<unsigned>() ||
        MenuHold::index(doc["menu_hold_ms"].as<unsigned>()) < 0)) {
        server->send(400, "text/plain", "Invalid menu_hold_ms");
        return;
    }
    bool changeAlbum = false;
    if (!doc["album"].isNull()) {
        if (!doc["album"].is<const char*>() || !Albums::select(doc["album"].as<const char*>())) {
            server->send(400, "text/plain", "Invalid album");
            return;
        }
        changeAlbum = Albums::active != doc["album"].as<const char*>();
    }
    Preferences prefs;
    prefs.begin("settings", false);
    
    int brightness = DEFAULT_BRIGHTNESS;
    bool autoBright = DEFAULT_AUTO_BRIGHTNESS;
    unsigned long delayMs = DEFAULT_SLIDESHOW_INTERVAL_MS;
    bool randomMode = DEFAULT_RANDOM_MODE;
    bool showFilename = DEFAULT_SHOW_FILENAME;
    bool inactivitySleep = DEFAULT_INACTIVITY_SLEEP;
    int themeFlavor = DEFAULT_THEME_FLAVOR;
    int screenOrientation = DEFAULT_SCREEN_ORIENTATION;
    int ledBrightness = DEFAULT_LED_BRIGHTNESS;
    bool isLedEnabled = DEFAULT_LED_ENABLED;
    bool isWifiEnabled = true;
    bool isMqttEnabled = false;
    std::string wifiSSID = DEFAULT_WIFI_SSID;
    std::string wifiPassword = DEFAULT_WIFI_PASSWORD;
    bool bypassOptimization = DEFAULT_BYPASS_OPTIMIZATION;
    bool bootFromCache = false;
    
    HardwareLogic::loadSettings(prefs, brightness, autoBright, delayMs, randomMode, showFilename, inactivitySleep, themeFlavor, screenOrientation, ledBrightness, isLedEnabled, isWifiEnabled, isMqttEnabled, wifiSSID, wifiPassword, bypassOptimization, bootFromCache);
    
    if (!doc["theme_flavor"].isNull()) themeFlavor = doc["theme_flavor"];
    if (!doc["screen_orientation"].isNull()) screenOrientation = doc["screen_orientation"];
    if (!doc["brightness"].isNull()) {
        int pct = doc["brightness"];
        brightness = (pct * 255) / 100;
    }
    if (!doc["auto_brightness"].isNull()) autoBright = doc["auto_brightness"];
    if (!doc["inactivity_sleep"].isNull()) inactivitySleep = doc["inactivity_sleep"];
    if (!doc["slideshow_interval"].isNull()) delayMs = doc["slideshow_interval"].as<unsigned long>() * 1000;
    if (!doc["random_mode"].isNull()) randomMode = doc["random_mode"];
    if (!doc["show_filename"].isNull()) showFilename = doc["show_filename"];
    if (!doc["bypass_opt"].isNull()) bypassOptimization = doc["bypass_opt"];
    int nextMode = Startup::mode();
    if (!doc["boot_mode"].isNull()) nextMode = Startup::parse(doc["boot_mode"].as<const char*>());
    else if (!doc["boot_cache"].isNull()) nextMode = doc["boot_cache"].as<bool>() ? Startup::Cache : Startup::Normal;
    if (nextMode < 0 || (!doc["boot_photo"].isNull() && (!doc["boot_photo"].is<const char*>() ||
            !Startup::choose(doc["boot_photo"].as<const char*>())))) {
        server->send(400, "text/plain", "Invalid startup configuration");
        return;
    }
    bool bootRestart = nextMode != Startup::mode();
    bootFromCache = nextMode == Startup::Cache;
    prefs.putBool("smart_boot", nextMode == Startup::Smart);
    prefs.putString("boot_photo", Startup::photo.c_str());
    
    if (!doc["led_enabled"].isNull()) isLedEnabled = doc["led_enabled"];
    if (!doc["led_brightness"].isNull()) {
        int pct = doc["led_brightness"];
        ledBrightness = (pct * 255) / 100;
    }
    
    if (!doc["wifi_enabled"].isNull()) isWifiEnabled = doc["wifi_enabled"];
    if (!doc["api_server_enabled"].isNull()) prefs.putBool("api_srv", doc["api_server_enabled"]);
    if (!doc["mqtt_enabled"].isNull()) isMqttEnabled = doc["mqtt_enabled"];
    
    if (!doc["mqtt_server"].isNull()) prefs.putString("mqtt_server", doc["mqtt_server"].as<String>());
    if (!doc["mqtt_port"].isNull()) prefs.putInt("mqtt_port", doc["mqtt_port"]);
    if (!doc["mqtt_user"].isNull()) prefs.putString("mqtt_user", doc["mqtt_user"].as<String>());
    if (!doc["mqtt_password"].isNull()) prefs.putString("mqtt_pass", doc["mqtt_password"].as<String>());
    if (!doc["ap_password"].isNull()) prefs.putString("ap_pass", doc["ap_password"].as<String>());
    if (!doc["mqtt_base_topic"].isNull()) {
        String topic = doc["mqtt_base_topic"].as<String>();
        if (topic.length() > 0 && !topic.endsWith("/")) {
            topic += "/";
        }
        prefs.putString("mqtt_topic", topic);
    }

    if (!doc["static_ip_enabled"].isNull()) prefs.putBool("static_ip_en", doc["static_ip_enabled"]);
    if (!doc["static_ip"].isNull()) prefs.putString("static_ip", doc["static_ip"].as<String>());
    if (!doc["static_gateway"].isNull()) prefs.putString("static_gw", doc["static_gateway"].as<String>());
    if (!doc["static_subnet"].isNull()) prefs.putString("static_sn", doc["static_subnet"].as<String>());
    if (!doc["static_dns"].isNull()) prefs.putString("static_dns", doc["static_dns"].as<String>());
    
    if (!doc["menu_hold_ms"].isNull()) {
        touchHandler.setMenuHoldMs(doc["menu_hold_ms"].as<unsigned>());
        prefs.putUInt("menu_hold_ms", touchHandler.menuHoldMs());
    }
    HardwareLogic::saveSettings(prefs, brightness, autoBright, delayMs, randomMode, showFilename, inactivitySleep, themeFlavor, screenOrientation, ledBrightness, isLedEnabled, isWifiEnabled, isMqttEnabled, wifiSSID, wifiPassword, bypassOptimization, bootFromCache);
    
    prefs.end();
    
    server->send(200, "application/json", "{\"status\":\"ok\"}");
    if (changeAlbum || bootRestart) { delay(400); ESP.restart(); }
}

#else
// Mock implementation for host-native tests
#include <string>

WifiManager::WifiManager(const std::string& ssid, const std::string& password)
    : _ssid(ssid), _password(password), _state(WIFI_STATE_DISCONNECTED), _lastReconnectAttempt(0), _connectionStartTime(0) {}

void WifiManager::begin() {
    _state = WIFI_STATE_CONNECTED;
}

void WifiManager::stop() {
    _state = WIFI_STATE_STOPPED;
}

void WifiManager::update() {}

WifiState WifiManager::getState() const {
    return _state;
}

std::string WifiManager::getIPAddress() const {
    return "127.0.0.1";
}

std::string WifiManager::getAPSSID() const {
    return "cyd-photo-frame-mock";
}

void WifiManager::startAPMode() {}
void WifiManager::handleRoot() {}
void WifiManager::handleSave() {}
void WifiManager::handleNotFound() {}
void WifiManager::startScreenshotServer() {}
void WifiManager::stopScreenshotServer() {}
void WifiManager::handleScreenshot() {}
void WifiManager::handleOrientation() {}
void WifiManager::handleScreen() {}
void WifiManager::handleDashboard() {}
void WifiManager::handleSettings() {}
void WifiManager::handleSettingsSave() {}
void WifiManager::handleApiConfigGet() {}
void WifiManager::handleApiConfigPost() {}
#endif
