#include <WiFi.h>
#include <HTTPClient.h>         // ESP32核心自带,无需装库
const char* AP_SSID = "CarDistance";   // 必须与前节点一致
const char* AP_PASS = "12345678";
const char* URL = "http://192.168.4.1/blindspot";
struct Sensor {                 // 一只TFmini Plus的解析状态
  HardwareSerial* port; uint8_t f[9]; int n = 0;
  uint16_t buf[5] = {0,0,0,0,0}; int bi = 0;
  uint16_t dist = 0, strength = 0; uint32_t last = 0; };
Sensor L{&Serial1}, R{&Serial2};   // 左/右盲点
HardwareSerial Radar(0);        // LD2451:UART0重映射GPIO4/5
int rearM=-1, rearKmh=0, rearAng=0, rearN=0;  // 后方最近来车
uint32_t radarAt=0;             // 最近一帧雷达数据时间
uint16_t median5(uint16_t* buf) { uint16_t t[5]; memcpy(t, buf, 10);
  for (int i=0;i<5;i++) for (int j=i+1;j<5;j++)
    if (t[j]<t[i]) { uint16_t x=t[i]; t[i]=t[j]; t[j]=x; }
  return t[2]; }
void feed(Sensor& s) {          // 与前节点相同的9字节帧解析
  while (s.port->available()) {
    uint8_t b = s.port->read();
    if (s.n == 0 && b != 0x59) continue;
    if (s.n == 1 && b != 0x59) { s.n = 0; continue; }
    s.f[s.n++] = b;
    if (s.n == 9) { s.n = 0;
      uint8_t sum = 0; for (int i=0;i<8;i++) sum += s.f[i];
      if (sum != s.f[8]) continue;              // 校验失败丢弃
      uint16_t d = s.f[2] | (s.f[3]<<8);        // cm
      uint16_t st = s.f[4] | (s.f[5]<<8);       // 信号强度
      if (st < 100 || d < 10 || d > 1200) continue;  // 量程12m
      s.buf[s.bi++ % 5] = d;                    // 5点中值滤波
      s.dist = median5(s.buf); s.strength = st; s.last = millis();
    } } }
void feedRadar() {              // 解析LD2451帧,挑最近的接近目标
  static uint8_t f[64]; static int n = 0, need = 0;
  while (Radar.available()) {
    uint8_t b = Radar.read();
    if (n < 4) {                // 同步帧头 F4 F3 F2 F1
      if (b == (uint8_t)(0xF4 - n)) f[n++] = b; else n = (b == 0xF4) ? 1 : 0, f[0] = 0xF4;
      continue; }
    f[n++] = b;
    if (n == 6) { need = 6 + (f[4] | (f[5] << 8)) + 4;
      if (need > 64) n = 0; }   // 长度异常,重新同步
    if (need && n == need) {
      int len = need; n = 0; need = 0;
      if (f[len-4] != 0xF8) continue;           // 帧尾不对丢弃
      radarAt = millis();
      int cnt = (len > 10) ? f[6] : 0;          // 目标数(空帧为0)
      rearN = cnt; rearM = 0; rearKmh = 0; rearAng = 0;
      for (int i = 0; i < cnt && i < 5; i++) {
        uint8_t* p = &f[8 + i * 5];             // 角度,距离,方向,速度,SNR
        if (p[2] != 0x01 || p[1] == 0) continue; // 只看接近的目标
        if (!rearM || p[1] < rearM) {           // 取最近的一个
          rearM = p[1]; rearKmh = p[3];
          rearAng = (int)p[0] - 0x80; } } } } }
void setup() {
  Serial.begin(115200);
  Serial1.begin(115200, SERIAL_8N1, 16, 17);  // 左:RX16 TX17
  Serial2.begin(115200, SERIAL_8N1, 18, 21);  // 右:RX18 TX21
  Radar.begin(115200, SERIAL_8N1, 4, 5);      // LD2451:RX4 TX5
  WiFi.mode(WIFI_STA); WiFi.begin(AP_SSID, AP_PASS);  // 连前节点热点
}
void loop() {
  feed(L); feed(R); feedRadar();              // 先解析,不丢帧
  static uint32_t lastPost = 0, lastTry = 0;
  if (WiFi.status() != WL_CONNECTED) {        // 断线自动重连
    if (millis() - lastTry > 3000) { lastTry = millis();
      WiFi.disconnect(); WiFi.begin(AP_SSID, AP_PASS); }
    return; }
  if (millis() - lastPost < 100) return;      // 10Hz上报
  lastPost = millis();
  uint32_t now = millis();
  String j = "{\"left_cm\":";
  j += (now - L.last < 500) ? L.dist : 0;     // 无目标报0
  j += ",\"right_cm\":";
  j += (now - R.last < 500) ? R.dist : 0;
  j += ",\"left_strength\":";  j += L.strength;
  j += ",\"right_strength\":"; j += R.strength;
  j += ",\"rear_m\":"; j += (now - radarAt < 3000) ? rearM : -1;
  j += ",\"rear_kmh\":"; j += rearKmh;
  j += ",\"rear_ang\":"; j += rearAng;
  j += ",\"rear_n\":"; j += rearN; j += "}";
  HTTPClient http; http.setTimeout(300); http.begin(URL);
  http.addHeader("Content-Type", "application/json");
  http.POST(j); http.end();
}