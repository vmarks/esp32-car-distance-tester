#include <WiFi.h>
#include <WebServer.h>          // ESP32核心自带
#include <Adafruit_NeoPixel.h>  // 需在库管理器安装 Adafruit NeoPixel

const char* AP_SSID = "CarDistance";
const char* AP_PASS = "12345678"; // 改成你自己的密码(至少8位)
const int OFFSET_CM = 15;         // 传感器比保险杠前端靠后多少cm
// ---- 左右LED灯带(WS2812B,装A柱内侧,余光告警) ----
// 左灯带数据线->GPIO4,右灯带->GPIO5,各串330Ω;5V/GND接buck输出
// 注意:核心自带neopixelWrite()只能驱动单颗灯珠,整条灯带必须用库
const int LED_L_PIN = 4, LED_R_PIN = 5;
const int LED_N = 10;             // 每条灯带灯珠数(8-12均可,改这里)
const uint8_t LED_BRIGHT = 100;   // 亮度上限0-255,限流防buck过载
Adafruit_NeoPixel stripL(LED_N, LED_L_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel stripR(LED_N, LED_R_PIN, NEO_GRB + NEO_KHZ800);

WebServer server(80);
volatile uint16_t dist_cm = 0, strength = 0;
volatile uint32_t lastFrame = 0;  // 最近一帧有效数据的时间
uint16_t buf[5] = {0,0,0,0,0}; int bi = 0;
uint16_t median5() { uint16_t t[5]; memcpy(t, buf, 10);
  for (int i=0;i<5;i++) for (int j=i+1;j<5;j++)
    if (t[j]<t[i]) { uint16_t x=t[i]; t[i]=t[j]; t[j]=x; }
  return t[2]; }
// ---- 盲点数据:后节点POST进来,这里只存最新值+到达时间 ----
volatile uint16_t bsL=0, bsR=0, bsLs=0, bsRs=0;
volatile int16_t rearM=-1, rearKmh=0, rearAng=0, rearN=0; // 后方来车
volatile uint32_t bsAt = 0;       // 最近一次盲点上报时间
int jsonInt(const String& b, const char* key) {  // 无库解析整数
  int i = b.indexOf(key); if (i < 0) return 0;
  i = b.indexOf(':', i); if (i < 0) return 0;
  return b.substring(i + 1).toInt(); }
// ---- 平板仪表盘网页(嵌在固件里,平板浏览器打开) ----
const char PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html><html lang="zh"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>车距</title><style>
body{margin:0;background:#0d1b33;color:#fff;font-family:sans-serif;
 text-align:center;user-select:none}
#wrap{display:flex;height:73vh}
.side{flex:1;display:flex;flex-direction:column;justify-content:center;
 border-radius:3vw;margin:2vh 1vw;background:#13263f}
.side .lab{font-size:6.5vw;color:#9fb3c8}
.side .val{font-size:11vw;font-weight:700;line-height:1.1}
.side .st{font-size:4.5vw;color:#9fb3c8;min-height:6vw}
.side.yellow{background:#4a3d10}.side.red{background:#5a1710}
#mid{flex:1.7;display:flex;flex-direction:column;justify-content:center}
#dist{font-size:25vw;font-weight:700;line-height:1.05}
#unit{font-size:7vw;color:#9fb3c8}
#sub{font-size:6vw;color:#cfe0f0;min-height:8vw}
#bar{position:fixed;left:0;right:0;bottom:0;display:flex}
#snd{flex:1.4;padding:3vh;background:#f28c28;color:#16233a;
 font-size:5.5vw;font-weight:700}
#mute{flex:1;padding:3vh;background:#2c4a6b;color:#fff;
 font-size:5.5vw;font-weight:700}
#rear{margin:1vh 1vw;padding:1.6vh;border-radius:3vw;background:#13263f;
 font-size:6vw;font-weight:700;color:#9fb3c8}
#rear.yellow{background:#4a3d10;color:#f1c40f}
#rear.red{background:#5a1710;color:#e74c3c}
.green{color:#2ecc71}.yellow{color:#f1c40f}
.red{color:#e74c3c}.grey{color:#7a8799}
</style></head><body>
<div id="wrap">
<div class="side" id="L"><div class="lab">左盲点</div>
<div class="val grey">--</div><div class="st">无数据</div></div>
<div id="mid"><div id="dist" class="grey">--</div>
<div><span id="unit">米</span></div><div id="sub">连接中…</div></div>
<div class="side" id="R"><div class="lab">右盲点</div>
<div class="val grey">--</div><div class="st">无数据</div></div></div>
<div id="rear">后方来车:无数据</div>
<div id="bar"><div id="snd">点这里开启声音提醒</div>
<div id="mute">后方/盲点提醒:开</div></div>
<script>
let lastOk=0,lastPoll=0,prevM=-1,prevT=0,closing=0;
let actx=null,lastBeep=0,lastBs=0,bsMute=false;
const D=document.getElementById('dist'),S=document.getElementById('sub');
const L=document.getElementById('L'),R=document.getElementById('R');
document.getElementById('snd').onclick=e=>{
  actx=new (window.AudioContext||window.webkitAudioContext)();
  e.target.style.display='none'; beep(880,120); };
document.getElementById('mute').onclick=e=>{
  bsMute=!bsMute; e.target.textContent='后方/盲点提醒:'+(bsMute?'关':'开'); };
function beep(f,ms){ if(!actx)return;
  const o=actx.createOscillator(),g=actx.createGain();
  o.frequency.value=f; o.connect(g); g.connect(actx.destination);
  g.gain.value=0.15; o.start(); o.stop(actx.currentTime+ms/1000); }
async function poll(){
  try{ const r=await fetch('/data',{cache:'no-store'});
    const j=await r.json(); lastPoll=Date.now();
    if(j.dist_cm>0){ lastOk=Date.now(); show(j.dist_cm/100); }
    showSide(L,j.left_cm,j.bs_age_ms);
    showSide(R,j.right_cm,j.bs_age_ms);
    showRear(j.rear_m,j.rear_kmh,j.rear_ang,j.bs_age_ms);
  }catch(e){ /* 断线靠超时变灰,这里继续重试 */ } }
function showSide(el,cm,age){       // 盲点面板:灰/黄<3m/红<1.5m
  const v=el.querySelector('.val'),st=el.querySelector('.st');
  el.className='side';
  if(age===undefined||age<0||age>1000){ v.textContent='--';
    v.className='val grey'; st.textContent='后节点无数据'; return; }
  if(!cm){ v.textContent='--'; v.className='val grey';
    st.textContent='无车'; return; }
  const m=cm/100; v.textContent=m.toFixed(1);
  if(m<1.5){ el.className='side red'; v.className='val red';
    st.textContent='盲点有车!';
    if(!bsMute&&Date.now()-lastBs>700){lastBs=Date.now();beep(1560,180);} }
  else if(m<3){ el.className='side yellow'; v.className='val yellow';
    st.textContent='有车接近'; }
  else{ v.className='val grey'; st.textContent='无车'; } }
let lastRear=0;
function showRear(m,kmh,ang,age){  // 后方来车预警条
  const el=document.getElementById('rear'); el.className='';
  if(age===undefined||age<0||age>1000){ el.textContent='后方来车:后节点无数据'; return; }
  if(m===undefined||m<0){ el.textContent='后方来车:雷达无数据'; return; }
  if(!m){ el.textContent='后方无来车'; return; }
  const side=ang<-5?'左后':(ang>5?'右后':'正后');
  el.textContent='后方来车 '+side+' '+m+'m · 接近 '+kmh+' km/h';
  const ttc=kmh>3?m/(kmh/3.6):99;   // 后车追上你的时间(秒)
  if(m<15||ttc<3){ el.className='red';
    if(!bsMute&&Date.now()-lastRear>900){lastRear=Date.now();beep(1180,200);} }
  else if(m<40) el.className='yellow'; }
function show(m){ const now=Date.now();   // 前方大数字(与v1相同)
  if(prevM>0 && now-prevT>=200){
    closing=0.7*closing+0.3*(prevM-m)*1000/(now-prevT);
    prevM=m; prevT=now;
  } else if(prevM<0){ prevM=m; prevT=now; }
  const ttc=closing>0.5?m/closing:99;
  D.textContent=m.toFixed(1);
  D.className=(m<3||ttc<2.5)?'red':(m<8?'yellow':'green');
  S.textContent=closing>0.5?'接近 '+closing.toFixed(1)+' m/s':'';
  if(m<2&&closing>1&&now-lastBeep>500){lastBeep=now;beep(1320,150);} }
setInterval(poll,100);            // 10Hz轮询
setInterval(()=>{ const now=Date.now();
  if(now-lastOk>1000){ D.textContent='--'; D.className='grey';
    S.textContent='NO LINK 无数据'; prevM=-1; closing=0; }
  if(now-lastPoll>1000){ showSide(L,0,-1); showSide(R,0,-1); showRear(0,0,0,-1); }
},200);
</script></body></html>
)HTML";

// ---- LED灯带颜色逻辑(与平板仪表盘同步) ----
// 盲点<1.5m红常亮,<3m黄常亮;后方来车快速接近对应侧红闪;
// 前方<2m且接近中两条同闪红;无数据/无车熄灭
void setStrip(Adafruit_NeoPixel& strip, uint8_t r, uint8_t g, uint8_t b) {
  r = (uint16_t)r * LED_BRIGHT / 255;
  g = (uint16_t)g * LED_BRIGHT / 255;
  b = (uint16_t)b * LED_BRIGHT / 255;
  for (int i = 0; i < LED_N; i++) strip.setPixelColor(i, r, g, b);
  strip.show();
}
void updateLeds() {
  static uint32_t last = 0;
  if (millis() - last < 100) return;   // 10Hz刷新
  last = millis();
  bool blink = (millis() / 250) % 2;   // 红闪相位(2Hz)
  bool bsFresh = bsAt && (millis() - bsAt < 1000);
  // 后方来车:距离<15m或追上时间<3s为紧急,按角度分左右
  float ttc = rearKmh > 3 ? (float)rearM / (rearKmh / 3.6f) : 99;
  bool rearUrgent = bsFresh && rearM > 0 && (rearM < 15 || ttc < 3);
  bool rearL = rearUrgent && rearAng <= 5;
  bool rearR = rearUrgent && rearAng >= -5;
  // 前方紧急:距离<2m
  bool frontUrgent = (millis() - lastFrame < 500) && dist_cm > 0 && dist_cm < 200;
  auto sideColor = [&](uint16_t cm, bool rearSide, Adafruit_NeoPixel& strip) {
    if (frontUrgent) {                 // 两条同闪红
      if (blink) setStrip(strip, 255, 0, 0); else setStrip(strip, 0, 0, 0);
    } else if (bsFresh && cm > 0 && cm < 150) {
      setStrip(strip, 255, 0, 0);      // 盲点有车:红常亮
    } else if (rearSide) {             // 后方快速接近:红闪
      if (blink) setStrip(strip, 255, 0, 0); else setStrip(strip, 0, 0, 0);
    } else if (bsFresh && cm >= 150 && cm < 300) {
      setStrip(strip, 255, 160, 0);    // 有车接近:黄常亮
    } else {
      setStrip(strip, 0, 0, 0);        // 无车/无数据:熄灭
    }
  };
  sideColor(bsL, rearL, stripL);
  sideColor(bsR, rearR, stripR);
}

void setup() {
  stripL.begin(); stripR.begin();
  stripL.show(); stripR.show();       // 上电先熄灭
  Serial.begin(115200);
  Serial1.begin(115200, SERIAL_8N1, 20, 21);  // RX=20 TX=21 (C3)
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);              // 开热点
  server.on("/", [](){ server.send_P(200, "text/html", PAGE); });
  server.on("/blindspot", HTTP_POST, [](){    // 后节点10Hz上报
    String b = server.arg("plain");
    bsL = jsonInt(b, "\"left_cm\"");  bsR = jsonInt(b, "\"right_cm\"");
    bsLs = jsonInt(b, "\"left_strength\"");
    bsRs = jsonInt(b, "\"right_strength\"");
    rearM = jsonInt(b, "\"rear_m\""); rearKmh = jsonInt(b, "\"rear_kmh\"");
    rearAng = jsonInt(b, "\"rear_ang\""); rearN = jsonInt(b, "\"rear_n\"");
    bsAt = millis();
    server.send(200, "application/json", "{\"ok\":1}"); });
  server.on("/data", [](){                    // 平板10Hz轮询
    bool fresh = (millis() - lastFrame < 500) && dist_cm > 0;
    long age = bsAt ? (long)(millis() - bsAt) : -1;
    String j = "{\"dist_cm\":";
    j += fresh ? dist_cm : 0;
    j += ",\"strength\":"; j += strength;
    j += ",\"left_cm\":"; j += bsL;
    j += ",\"right_cm\":"; j += bsR;
    j += ",\"left_strength\":"; j += bsLs;
    j += ",\"right_strength\":"; j += bsRs;
    j += ",\"rear_m\":"; j += rearM;
    j += ",\"rear_kmh\":"; j += rearKmh;
    j += ",\"rear_ang\":"; j += rearAng;
    j += ",\"rear_n\":"; j += rearN;
    j += ",\"bs_age_ms\":";      j += age; j += "}";
    server.send(200, "application/json", j); });
  server.begin();
  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());
}

void loop() {
  server.handleClient();                      // 处理平板/后节点请求
  updateLeds();                               // 左右LED灯带告警
  static uint8_t f[9]; static int n = 0;
  while (Serial1.available()) {               // 解析TF02-Pro帧
    uint8_t b = Serial1.read();
    if (n == 0 && b != 0x59) continue;
    if (n == 1 && b != 0x59) { n = 0; continue; }
    f[n++] = b;
    if (n == 9) {
      n = 0;
      uint8_t sum = 0; for (int i=0;i<8;i++) sum += f[i];
      if (sum != f[8]) continue;              // 校验失败丢弃
      uint16_t d = f[2] | (f[3]<<8);          // cm
      uint16_t s = f[4] | (f[5]<<8);          // 信号强度
      if (s < 100 || d < 10 || d > 4000) continue;
      buf[bi++ % 5] = d;                     // 5点中值滤波
      dist_cm = median5() + OFFSET_CM;
      strength = s; lastFrame = millis();
    }
  }
}
