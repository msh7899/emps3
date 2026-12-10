/*
  eleXify Music Player  —  ESP32-S3 (N8R2) + PCM5102A
  Firmware v2.0.0
  Powered by eleXify  |  Instagram: @elexify.co

  صفحات وب در فایل‌های جداگانه قرار دارند:
    pages.h    -> CSS_PAGE
    player.h   -> PLAYER_PAGE
    settings.h -> SETTINGS_PAGE

  این جداسازی باعث می‌شود کامپایلر C++ هرگز محتوای HTML/JS را
  به‌عنوان کد C++ تفسیر نکند و خطای
  "'function' does not name a type" رخ ندهد.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <SD.h>
#include <SPI.h>
#include <Audio.h>
#include <Preferences.h>
#include <esp_system.h>
#include <strings.h>
#include <vector>
#include <algorithm>
#include <math.h>

#include "pages.h"
#include "player.h"
#include "settings.h"

#define FW_VERSION "2.0.0"

// ================= شبکه (پیش‌فرض کارخانه) =================
const char* DEFAULT_AP_SSID = "MusicPlayer";
const char* DEFAULT_AP_PASS = "12345678";
#define AP_CHANNEL      1
#define AP_MAX_CLIENTS  4

// ================= پایه‌های SD (SPI) =================
#define SD_CS   10
#define SD_MOSI 11
#define SD_MISO 13
#define SD_SCK  12

// ================= پایه‌های I2S برای PCM5102A =================
#define I2S_BCK  4
#define I2S_WS   5
#define I2S_DATA 6

// ================= دکمه‌های فیزیکی (بین پایه و GND) =================
#define BTN_PREV_PIN 15
#define BTN_PLAY_PIN 16
#define BTN_NEXT_PIN 17
#define BTN_DEBOUNCE_MS   40
#define BTN_LONG_PRESS_MS 1000

// ================= ریست هات‌اسپات با روشن/خاموش کردن =================
#define BOOT_RESET_COUNT      5
#define BOOT_RESET_WINDOW_MS  8000

// ================= سایر تنظیمات =================
#define MAX_TRACKS       500
#define UPLOAD_TMP_PATH  "/_upload.tmp"
#define UPLOAD_RESUME_DELAY_MS 1500

// ================= اشیای اصلی =================
WebServer server(80);
Audio audio;
Preferences prefs;
Preferences sysPrefs;
File uploadFile;

String currentPlaying = "";
String lastTrack = "";
bool isPlaying = false;
bool isPaused = false;
bool sdReady = false;
bool wasRunning = false;

// ---- شبکه ----
String apSsid, apPass;
uint32_t restartAt = 0;
bool bootCounterPending = false;

// ---- لیست آهنگ‌ها (کش RAM) ----
struct Track { String name; uint32_t size; };
std::vector<Track> tracks;
uint32_t listVer = 1;
uint64_t sdTotalBytes = 0, sdUsedBytes = 0;

// ---- آپلود ----
bool uploadActive = false;
bool uploadFailed = false;
const char* uploadError = "";
String uploadFinal = "";
bool pausedByUpload = false;
uint32_t resumeAt = 0;
static uint8_t upBuf[4096];
static size_t upLen = 0;

// ================= تنظیمات صوتی =================
uint8_t volumeLevel = 55;
float bassGain = 2.0f;
float midGain = 0.0f;
float trebleGain = 0.0f;
float balanceLevel = 0.0f;
bool audioMuted = false;

const char* allowedExt[] = { ".mp3", ".wav", ".flac", ".aac", ".m4a", ".ogg", ".opus" };
const int extCount = sizeof(allowedExt) / sizeof(allowedExt[0]);

// ================= دکمه‌های فیزیکی =================
struct Button {
  uint8_t pin;
  bool state;
  bool raw;
  uint32_t t;
  uint32_t downAt;
  bool longDone;
};
Button bPrev = { BTN_PREV_PIN, false, false, 0, 0, false };
Button bPlay = { BTN_PLAY_PIN, false, false, 0, 0, false };
Button bNext = { BTN_NEXT_PIN, false, false, 0, 0, false };

int btnUpdate(Button& b) {
  bool r = (digitalRead(b.pin) == LOW);
  uint32_t now = millis();
  int ev = 0;
  if (r != b.raw) { b.raw = r; b.t = now; }
  if ((now - b.t) >= BTN_DEBOUNCE_MS && r != b.state) {
    b.state = r;
    if (r) { b.downAt = now; b.longDone = false; ev = 1; }
    else if (!b.longDone) ev = 2;
  }
  if (b.state && !b.longDone && (now - b.downAt) >= BTN_LONG_PRESS_MS) {
    b.longDone = true;
    ev = 3;
  }
  return ev;
}

// ================= forward declarations =================
void actionStop();
void actionNext();
void actionPrev();
void actionToggle();

// ================= توابع کمکی =================
bool isAudioFile(String name) {
  name.toLowerCase();
  for (int i = 0; i < extCount; i++) {
    if (name.endsWith(allowedExt[i])) return true;
  }
  return false;
}

String jsonEscape(const String& input) {
  String out;
  out.reserve(input.length() + 8);
  for (size_t i = 0; i < input.length(); i++) {
    char c = input[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else if ((uint8_t)c < 0x20) out += ' ';
    else out += c;
  }
  return out;
}

String cleanFileName(String name) {
  name.replace("\\", "/");
  int slash = name.lastIndexOf('/');
  if (slash >= 0) name = name.substring(slash + 1);
  name.trim();
  return name;
}

bool isValidAudioName(const String& n) {
  if (n.length() == 0 || n.length() > 120) return false;
  if (n[0] == '.') return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if ((uint8_t)c < 0x20 || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || c == ':') return false;
  }
  return isAudioFile(n);
}

String urlEncode(const String& s) {
  String o;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
}

String asciiFallback(const String& s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    o += (c >= 32 && c < 127 && c != '"' && c != '\\') ? (char)c : '_';
  }
  return o;
}

// ================= تنظیمات صدا =================
void applyAudioSettings(bool saveToFlash) {
  if (volumeLevel > 100) volumeLevel = 100;
  bassGain = constrain(bassGain, -12.0f, 12.0f);
  midGain = constrain(midGain, -12.0f, 12.0f);
  trebleGain = constrain(trebleGain, -12.0f, 12.0f);
  balanceLevel = constrain(balanceLevel, -16.0f, 16.0f);

  audio.setVolume(volumeLevel);
  audio.setTone(bassGain, midGain, trebleGain);
  audio.setBalance(balanceLevel);
  audio.setMute(audioMuted);

  if (saveToFlash) {
    prefs.putUChar("volume", volumeLevel);
    prefs.putFloat("bass", bassGain);
    prefs.putFloat("mid", midGain);
    prefs.putFloat("treble", trebleGain);
    prefs.putFloat("balance", balanceLevel);
    prefs.putBool("mute", audioMuted);
  }
}

void loadAudioSettings() {
  volumeLevel = prefs.getUChar("volume", 55);
  bassGain = prefs.getFloat("bass", 2.0f);
  midGain = prefs.getFloat("mid", 0.0f);
  trebleGain = prefs.getFloat("treble", 0.0f);
  balanceLevel = prefs.getFloat("balance", 0.0f);
  audioMuted = prefs.getBool("mute", false);
  applyAudioSettings(false);
}

// ================= تنظیمات شبکه =================
bool validSsid(const String& s) { return s.length() >= 1 && s.length() <= 32; }

bool validPass(const String& p) {
  if (p.length() < 8 || p.length() > 63) return false;
  for (size_t i = 0; i < p.length(); i++) {
    uint8_t c = (uint8_t)p[i];
    if (c < 32 || c > 126) return false;
  }
  return true;
}

void loadNetworkSettings() {
  Preferences np;
  np.begin("music-net", false);
  apSsid = np.getString("ssid", DEFAULT_AP_SSID);
  apPass = np.getString("pass", DEFAULT_AP_PASS);
  np.end();
  if (!validSsid(apSsid) || !validPass(apPass)) {
    apSsid = DEFAULT_AP_SSID;
    apPass = DEFAULT_AP_PASS;
  }
}

void saveNetworkSettings() {
  Preferences np;
  np.begin("music-net", false);
  np.putString("ssid", apSsid);
  np.putString("pass", apPass);
  np.end();
}

void resetNetworkToDefault() {
  Preferences np;
  np.begin("music-net", false);
  np.remove("ssid");
  np.remove("pass");
  np.end();
}

void handleBootCounter() {
  esp_reset_reason_t r = esp_reset_reason();
  bool counts = !(r == ESP_RST_SW || r == ESP_RST_PANIC || r == ESP_RST_INT_WDT ||
                  r == ESP_RST_TASK_WDT || r == ESP_RST_WDT || r == ESP_RST_DEEPSLEEP);
  sysPrefs.begin("music-sys", false);
  uint8_t n = sysPrefs.getUChar("boots", 0);
  if (!counts) { bootCounterPending = (n > 0); return; }
  n++;
  if (n >= BOOT_RESET_COUNT) {
    resetNetworkToDefault();
    sysPrefs.putUChar("boots", 0);
    bootCounterPending = false;
    Serial.println("*** 5x power cycle detected: hotspot name/password reset ***");
  } else {
    sysPrefs.putUChar("boots", n);
    bootCounterPending = true;
    Serial.printf("Boot counter: %u/%u\n", n, BOOT_RESET_COUNT);
  }
}

// ================= حافظه و لیست =================
void refreshStorage() {
  if (!sdReady) { sdTotalBytes = 0; sdUsedBytes = 0; return; }
  sdTotalBytes = SD.totalBytes();
  sdUsedBytes = SD.usedBytes();
}

bool trackLess(const Track& a, const Track& b) {
  return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
}

void rebuildPlaylist() {
  tracks.clear();
  if (sdReady) {
    File root = SD.open("/");
    if (root) {
      while (true) {
        File e = root.openNextFile();
        if (!e) break;
        if (!e.isDirectory()) {
          String n = cleanFileName(String(e.name()));
          if (n.length() && n[0] != '.' && isAudioFile(n) && tracks.size() < MAX_TRACKS) {
            Track t;
            t.name = n;
            t.size = (uint32_t)e.size();
            tracks.push_back(t);
          }
        }
        e.close();
        yield();
      }
      root.close();
    }
    std::sort(tracks.begin(), tracks.end(), trackLess);
  }
  refreshStorage();
  listVer++;
}

// ================= مدیریت پخش =================
void stopAudio() {
  audio.stopSong();
  isPlaying = false;
  isPaused = false;
  yield();
}

bool playFile(String name) {
  name = cleanFileName(name);
  if (!sdReady || !isAudioFile(name)) return false;
  String path = "/" + name;
  if (!SD.exists(path)) return false;
  stopAudio();
  delay(5);
  Serial.printf("Heap before play: %u\n", ESP.getFreeHeap());
  if (audio.connecttoFS(SD, path.c_str())) {
    currentPlaying = name;
    lastTrack = name;
    isPlaying = true;
    isPaused = false;
    wasRunning = audio.isRunning();
    Serial.printf("Playing: %s | Heap: %u\n", currentPlaying.c_str(), ESP.getFreeHeap());
    return true;
  }
  currentPlaying = "";
  Serial.println("Could not start audio file");
  return false;
}

String neighborTrack(bool forward) {
  if (tracks.empty()) return "";
  String anchor = currentPlaying.length() ? currentPlaying : lastTrack;
  int n = (int)tracks.size();
  int idx = -1;
  for (int i = 0; i < n; i++) {
    if (tracks[i].name == anchor) { idx = i; break; }
  }
  if (idx < 0) return forward ? tracks[0].name : tracks[n - 1].name;
  int j = forward ? (idx + 1) % n : (idx - 1 + n) % n;
  return tracks[j].name;
}

void actionStop() {
  pausedByUpload = false;
  stopAudio();
  currentPlaying = "";
}

void actionNext() {
  pausedByUpload = false;
  String n = neighborTrack(true);
  if (n.length()) playFile(n);
}

void actionPrev() {
  pausedByUpload = false;
  String n = neighborTrack(false);
  if (n.length()) playFile(n);
}

void actionToggle() {
  pausedByUpload = false;
  if (isPlaying) {
    audio.pauseResume();
    isPaused = true;
    isPlaying = false;
  } else if (isPaused) {
    audio.pauseResume();
    isPaused = false;
    isPlaying = true;
  } else {
    String n = lastTrack;
    bool found = false;
    for (size_t i = 0; i < tracks.size(); i++) if (tracks[i].name == n) { found = true; break; }
    if (!found) n = tracks.empty() ? String("") : tracks[0].name;
    if (n.length()) playFile(n);
  }
}

void handleButtons() {
  if (btnUpdate(bPrev) == 1) actionPrev();
  if (btnUpdate(bNext) == 1) actionNext();
  int e = btnUpdate(bPlay);
  if (e == 2) actionToggle();
  else if (e == 3) actionStop();
}

// ================= هندلرهای وب =================
void sendJson(int code, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

bool requireSd() {
  if (sdReady) return true;
  server.send(503, "text/plain", "SD_NOT_READY");
  return false;
}

void handleRoot() {
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html; charset=utf-8", PLAYER_PAGE);
}

void handleSettingsPage() {
  server.sendHeader("Cache-Control", "no-cache");
  server.send_P(200, "text/html; charset=utf-8", SETTINGS_PAGE);
}

void handleCss() {
  server.sendHeader("Cache-Control", "public, max-age=86400");
  server.send_P(200, "text/css; charset=utf-8", CSS_PAGE);
}

void handleStatus() {
  const char* st = isPlaying ? "playing" : (isPaused ? "paused" : "stopped");
  uint32_t pos = 0, dur = 0;
  if (isPlaying || isPaused) {
    pos = audio.getAudioCurrentTime();
    dur = audio.getAudioFileDuration();
  }
  String j;
  j.reserve(200);
  j += "{\"st\":\""; j += st;
  j += "\",\"cur\":\""; j += jsonEscape(currentPlaying);
  j += "\",\"pos\":"; j += String(pos);
  j += ",\"dur\":"; j += String(dur);
  j += ",\"ver\":"; j += String(listVer);
  j += ",\"hold\":"; j += (pausedByUpload ? "true" : "false");
  j += ",\"sd\":"; j += (sdReady ? "true" : "false");
  j += "}";
  sendJson(200, j);
}

void handleList() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "");
  String buf;
  buf.reserve(1300);
  buf = "{\"files\":[";
  for (size_t i = 0; i < tracks.size(); i++) {
    if (i) buf += ",";
    buf += "{\"name\":\"" + jsonEscape(tracks[i].name) + "\",\"size\":" + String(tracks[i].size) + "}";
    if (buf.length() > 1000) { server.sendContent(buf); buf = ""; }
  }
  buf += "],\"count\":" + String((unsigned)tracks.size());
  buf += ",\"total\":" + String((double)sdTotalBytes, 0);
  buf += ",\"used\":" + String((double)sdUsedBytes, 0);
  buf += ",\"ver\":" + String(listVer) + "}";
  server.sendContent(buf);
  server.sendContent("");
}

void parseAudioArgs() {
  if (server.hasArg("volume")) volumeLevel = (uint8_t)constrain(server.arg("volume").toInt(), 0, 100);
  if (server.hasArg("bass")) bassGain = constrain(server.arg("bass").toFloat(), -12.0f, 12.0f);
  if (server.hasArg("mid")) midGain = constrain(server.arg("mid").toFloat(), -12.0f, 12.0f);
  if (server.hasArg("treble")) trebleGain = constrain(server.arg("treble").toFloat(), -12.0f, 12.0f);
  if (server.hasArg("balance")) balanceLevel = constrain(server.arg("balance").toFloat(), -16.0f, 16.0f);
  if (server.hasArg("mute")) audioMuted = (server.arg("mute") == "1" || server.arg("mute") == "true");
}

void handleApiSettingsGet() {
  String json = "{\"volume\":" + String(volumeLevel) +
                ",\"bass\":" + String(bassGain, 1) +
                ",\"mid\":" + String(midGain, 1) +
                ",\"treble\":" + String(trebleGain, 1) +
                ",\"balance\":" + String(balanceLevel, 1) +
                ",\"mute\":" + String(audioMuted ? "true" : "false") +
                ",\"ssid\":\"" + jsonEscape(apSsid) + "\"}";
  sendJson(200, json);
}

void handleApiPreview() {
  parseAudioArgs();
  applyAudioSettings(false);
  sendJson(200, "{\"ok\":true}");
}

void handleApiRevert() {
  loadAudioSettings();
  sendJson(200, "{\"ok\":true}");
}

void handleApiSave() {
  String newSsid = server.hasArg("ssid") ? server.arg("ssid") : apSsid;
  newSsid.trim();
  String newPass = server.hasArg("pass") ? server.arg("pass") : String("");

  if (!validSsid(newSsid)) { sendJson(400, "{\"ok\":false,\"err\":\"ssid\"}"); return; }
  if (newPass.length() && !validPass(newPass)) { sendJson(400, "{\"ok\":false,\"err\":\"pass\"}"); return; }

  parseAudioArgs();
  applyAudioSettings(true);

  bool changed = false;
  if (newSsid != apSsid) { apSsid = newSsid; changed = true; }
  if (newPass.length() && newPass != apPass) { apPass = newPass; changed = true; }
  if (changed) {
    saveNetworkSettings();
    restartAt = millis() + 1500;
    if (restartAt == 0) restartAt = 1;
  }
  sendJson(200, String("{\"ok\":true,\"restart\":") + (changed ? "true" : "false") + "}");
}

// ---- آپلود ----
void failUpload(const char* err) {
  uploadFailed = true;
  if (!uploadError[0]) uploadError = err;
}

bool flushUploadBuf() {
  if (!upLen) return true;
  bool ok = uploadFile && (uploadFile.write(upBuf, upLen) == upLen);
  upLen = 0;
  return ok;
}

void handleUploadData() {
  HTTPUpload& upload = server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    uploadActive = true;
    uploadFailed = false;
    uploadError = "";
    uploadFinal = "";
    upLen = 0;

    if (!sdReady) { failUpload("sd"); return; }
    String filename = cleanFileName(upload.filename);
    if (!isValidAudioName(filename)) { failUpload("type"); return; }

    if (server.hasArg("size")) {
      uint64_t need = strtoull(server.arg("size").c_str(), NULL, 10);
      uint64_t freeB = (sdTotalBytes > sdUsedBytes) ? (sdTotalBytes - sdUsedBytes) : 0;
      for (size_t i = 0; i < tracks.size(); i++) {
        if (tracks[i].name.equalsIgnoreCase(filename)) { freeB += tracks[i].size; break; }
      }
      if (need + 65536ULL > freeB) { failUpload("space"); return; }
    }

    if (currentPlaying.length() && currentPlaying.equalsIgnoreCase(filename)) {
      stopAudio();
      currentPlaying = "";
      pausedByUpload = false;
    } else if (isPlaying) {
      audio.pauseResume();
      isPaused = true;
      isPlaying = false;
      pausedByUpload = true;
    }

    if (SD.exists(UPLOAD_TMP_PATH)) SD.remove(UPLOAD_TMP_PATH);
    uploadFile = SD.open(UPLOAD_TMP_PATH, FILE_WRITE);
    if (!uploadFile) { failUpload("sd"); return; }
    uploadFinal = filename;
    Serial.printf("Upload start: %s\n", filename.c_str());

  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (uploadActive && !uploadFailed && uploadFile) {
      const uint8_t* p = upload.buf;
      size_t left = upload.currentSize;
      while (left) {
        size_t room = sizeof(upBuf) - upLen;
        size_t n = (left < room) ? left : room;
        memcpy(upBuf + upLen, p, n);
        upLen += n; p += n; left -= n;
        if (upLen == sizeof(upBuf)) {
          if (!flushUploadBuf()) { failUpload("write"); break; }
        }
      }
    }

  } else if (upload.status == UPLOAD_FILE_END) {
    if (uploadFile && !uploadFailed) {
      if (!flushUploadBuf()) failUpload("write");
    }
    if (uploadFile) { uploadFile.close(); uploadFile = File(); }
    if (!uploadFailed && upload.totalSize == 0) failUpload("empty");
    if (!uploadFailed) {
      String finalPath = "/" + uploadFinal;
      if (SD.exists(finalPath)) SD.remove(finalPath);
      if (!SD.rename(UPLOAD_TMP_PATH, finalPath)) failUpload("write");
    }
    if (uploadFailed && sdReady && SD.exists(UPLOAD_TMP_PATH)) SD.remove(UPLOAD_TMP_PATH);
    uploadActive = false;
    resumeAt = millis() + UPLOAD_RESUME_DELAY_MS;
    Serial.printf("Upload end: %u bytes (%s)\n", (unsigned)upload.totalSize, uploadFailed ? uploadError : "OK");

  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) { uploadFile.close(); uploadFile = File(); }
    if (sdReady && SD.exists(UPLOAD_TMP_PATH)) SD.remove(UPLOAD_TMP_PATH);
    upLen = 0;
    failUpload("net");
    uploadActive = false;
    resumeAt = millis() + UPLOAD_RESUME_DELAY_MS;
    Serial.println("Upload aborted");
  }
}

void handleUploadComplete() {
  if (uploadFailed) {
    int code = 500;
    String e = uploadError;
    if (e == "space") code = 507;
    else if (e == "type") code = 415;
    else if (e == "sd") code = 503;
    server.send(code, "text/plain", e.length() ? e : String("write"));
  } else {
    rebuildPlaylist();
    server.send(200, "text/plain", "OK");
  }
  uploadFailed = false;
  uploadError = "";
}

// ---- دانلود ----
void handleDownload() {
  if (!requireSd()) return;
  if (!server.hasArg("file")) { server.send(400, "text/plain", "file required"); return; }
  String name = cleanFileName(server.arg("file"));
  if (!isAudioFile(name)) { server.send(403, "text/plain", "forbidden"); return; }
  File f = SD.open("/" + name, FILE_READ);
  if (!f || f.isDirectory()) { server.send(404, "text/plain", "not found"); return; }

  String ext = name.substring(name.lastIndexOf('.') + 1);
  ext.toLowerCase();
  String mime = "application/octet-stream";
  if (ext == "mp3") mime = "audio/mpeg";
  else if (ext == "wav") mime = "audio/wav";
  else if (ext == "ogg") mime = "audio/ogg";
  else if (ext == "flac") mime = "audio/flac";
  else if (ext == "m4a" || ext == "aac") mime = "audio/mp4";
  else if (ext == "opus") mime = "audio/opus";

  size_t total = f.size();
  server.setContentLength(total);
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + asciiFallback(name) + "\"; filename*=UTF-8''" + urlEncode(name));
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, mime, "");

  auto& client = server.client();
  static uint8_t dbuf[2048];
  size_t sent = 0;
  while (sent < total && client.connected()) {
    size_t n = f.read(dbuf, sizeof(dbuf));
    if (!n) break;
    if (client.write(dbuf, n) != n) break;
    sent += n;
    audio.loop();
    yield();
  }
  f.close();
}

void handleDelete() {
  if (!requireSd()) return;
  if (!server.hasArg("file")) { server.send(400, "text/plain", "file required"); return; }
  String name = cleanFileName(server.arg("file"));
  if (!isAudioFile(name)) { server.send(403, "text/plain", "forbidden"); return; }
  if (currentPlaying == name) { actionStop(); }
  if (SD.remove("/" + name)) {
    rebuildPlaylist();
    server.send(200, "text/plain", "OK");
  } else {
    server.send(500, "text/plain", "FAIL");
  }
}

// ---- کنترل پخش ----
void handlePlay() {
  if (!requireSd()) return;
  if (!server.hasArg("file")) { server.send(400, "text/plain", "file required"); return; }
  String name = cleanFileName(server.arg("file"));
  if (!isAudioFile(name) || !SD.exists("/" + name)) { server.send(404, "text/plain", "not found or unsupported"); return; }
  pausedByUpload = false;
  playFile(name);
  server.send(200, "text/plain", "OK");
}

void handleToggle() { if (!requireSd()) return; actionToggle(); server.send(200, "text/plain", "OK"); }
void handleStop()   { actionStop(); server.send(200, "text/plain", "OK"); }
void handleNext()   { if (!requireSd()) return; actionNext(); server.send(200, "text/plain", "OK"); }
void handlePrev()   { if (!requireSd()) return; actionPrev(); server.send(200, "text/plain", "OK"); }

void handleNotFound() { server.send(404, "text/plain", "Not found"); }

// ================= راه‌اندازی =================
void startAccessPoint() {
  WiFi.mode(WIFI_AP);
  bool ok = WiFi.softAP(apSsid.c_str(), apPass.c_str(), AP_CHANNEL, 0, AP_MAX_CLIENTS);
  if (!ok) {
    Serial.println("softAP failed with saved credentials -> using defaults");
    apSsid = DEFAULT_AP_SSID;
    apPass = DEFAULT_AP_PASS;
    WiFi.softAP(apSsid.c_str(), apPass.c_str(), AP_CHANNEL, 0, AP_MAX_CLIENTS);
  }
  Serial.print("AP SSID: "); Serial.println(apSsid);
  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== eleXify ESP32-S3 Music Player v" FW_VERSION " ===");
  Serial.printf("Free heap: %u bytes\n", ESP.getFreeHeap());

  pinMode(BTN_PREV_PIN, INPUT_PULLUP);
  pinMode(BTN_PLAY_PIN, INPUT_PULLUP);
  pinMode(BTN_NEXT_PIN, INPUT_PULLUP);

  handleBootCounter();

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  sdReady = SD.begin(SD_CS, SPI, 4000000);
  if (sdReady) {
    Serial.println("SD OK");
    if (SD.exists(UPLOAD_TMP_PATH)) SD.remove(UPLOAD_TMP_PATH);
  } else {
    Serial.println("SD init failed! (will retry in background)");
  }

  audio.setPinout(I2S_BCK, I2S_WS, I2S_DATA);
  audio.setVolumeSteps(100);

  prefs.begin("music-audio", false);
  loadAudioSettings();
  Serial.printf("Audio library version: %s\n", audio.getVersion());

  loadNetworkSettings();
  startAccessPoint();

  rebuildPlaylist();
  Serial.printf("Tracks: %u | SD: %llu / %llu bytes used\n", (unsigned)tracks.size(),
                (unsigned long long)sdUsedBytes, (unsigned long long)sdTotalBytes);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/settings", HTTP_GET, handleSettingsPage);
  server.on("/style.css", HTTP_GET, handleCss);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/list", HTTP_GET, handleList);
  server.on("/api/settings", HTTP_GET, handleApiSettingsGet);
  server.on("/api/preview", HTTP_POST, handleApiPreview);
  server.on("/api/revert", HTTP_POST, handleApiRevert);
  server.on("/api/save", HTTP_POST, handleApiSave);
  server.on("/upload", HTTP_POST, handleUploadComplete, handleUploadData);
  server.on("/download", HTTP_GET, handleDownload);
  server.on("/delete", HTTP_POST, handleDelete);
  server.on("/play", HTTP_POST, handlePlay);
  server.on("/toggle", HTTP_POST, handleToggle);
  server.on("/pause", HTTP_POST, handleToggle);
  server.on("/stop", HTTP_POST, handleStop);
  server.on("/next", HTTP_POST, handleNext);
  server.on("/prev", HTTP_POST, handlePrev);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("Web server ready. Open http://192.168.4.1");
}

void loop() {
  server.handleClient();
  audio.loop();
  handleButtons();
  yield();

  bool runningNow = audio.isRunning();
  if (wasRunning && !runningNow && !isPaused && currentPlaying.length()) {
    String finished = currentPlaying;
    Serial.println("Track ended -> next");
    stopAudio();
    currentPlaying = finished;
    String n = neighborTrack(true);
    if (n.length() && n != finished) playFile(n);
    else currentPlaying = "";
  }
  wasRunning = audio.isRunning();

  if (pausedByUpload && !uploadActive && (int32_t)(millis() - resumeAt) >= 0) {
    pausedByUpload = false;
    if (isPaused && currentPlaying.length()) {
      audio.pauseResume();
      isPaused = false;
      isPlaying = true;
      wasRunning = audio.isRunning();
    }
  }

  static uint32_t lastSdTry = 0;
  if (!sdReady && millis() - lastSdTry > 5000) {
    lastSdTry = millis();
    if (SD.begin(SD_CS, SPI, 4000000)) {
      sdReady = true;
      Serial.println("SD mounted");
      if (SD.exists(UPLOAD_TMP_PATH)) SD.remove(UPLOAD_TMP_PATH);
      rebuildPlaylist();
    }
  }

  if (bootCounterPending && millis() > BOOT_RESET_WINDOW_MS) {
    sysPrefs.putUChar("boots", 0);
    bootCounterPending = false;
  }

  if (restartAt && (int32_t)(millis() - restartAt) >= 0) {
    stopAudio();
    delay(100);
    ESP.restart();
  }

  static uint32_t lastHeap = 0;
  if (millis() - lastHeap > 30000) {
    lastHeap = millis();
    Serial.printf("Free heap: %u bytes\n", ESP.getFreeHeap());
  }
}

void audio_eof_mp3(const char *info) { Serial.printf("EOF MP3: %s\n", info); }