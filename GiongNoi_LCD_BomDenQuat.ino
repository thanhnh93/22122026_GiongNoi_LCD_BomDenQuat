/*
   22122026_LCD_Den_Quat_Bom
   BẢNG ĐIỀU KHIỂN V3---> ESP32 DevKit V1

   Relay đèn  -> GPIO26
   Relay quạt -> GPIO27
   Relay bơm  -> GPIO25 (mặc định kích HIGH)
   GPIO18 ưu tiên IN3. Muốn dùng servo, đổi SERVO_PIN sang chân riêng.

   LCD I2C
   SDA -> GPIO21
   SCL -> GPIO22

   Voice Control by Web Speech API
*/

#include <WiFi.h>
#include <driver/gpio.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include <Preferences.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>


//---WIFI
const char* ssid = "A34";
const char* password = "12345678";

//---DINH NGHIA CHAN 
#define LED_RELAY 26
#define FAN_RELAY 27
#define PUMP_RELAY 25
#define PUMP_ON_LEVEL HIGH  // Đổi thành LOW nếu module relay kích mức thấp.
#define SERVO_PIN 18

#define SDA_PIN 21
#define SCL_PIN 22

#define IN1 4
#define IN2 5
#define IN3 18
#define IN4 19

//---LCD 16X2
LiquidCrystal_I2C lcd(0x27, 16, 2);

//--- WEB SERVER
WebServer server(80);

Preferences prefs;

Servo doorServo;


//---TRANG THAI
bool ledState = false;
bool fanState = false;
bool doorState = false;
bool pumpState = false;
bool prefsReady = false;
// Bit 0 = đèn, bit 1 = quạt, bit 2 = bơm. Chỉ lưu ẩn/hiện.
uint8_t visibleMask = 7;
const uint8_t LIGHT_BIT = 1, FAN_BIT = 2, PUMP_BIT = 4;

void writePump() {
  digitalWrite(PUMP_RELAY, pumpState ? PUMP_ON_LEVEL : !PUMP_ON_LEVEL);
}

bool allowDevice(uint8_t bit) {
  if (visibleMask & bit) return true;
  server.send(403, "text/plain", "HIDDEN");
  return false;
}


//---CÁC CÂU LỆNH LƯU TRONG EEPROM

String cmdLedOn;
String cmdLedOff;

String cmdFanOn;
String cmdFanOff;

String cmdDoorOpen;
String cmdDoorClose;

void hienThiLCD(String dong1, String dong2)
{
  lcd.clear();
  lcd.setCursor(0, 0);  lcd.print(dong1);
  lcd.setCursor(0, 1);  lcd.print(dong2);
}
//---ĐỌC CÁC LỆNH ĐÃ LƯU

void loadCommands()
{
  if (!prefsReady) return;

  cmdLedOn =      prefs.getString("ledOn", "Bật đèn");

  cmdLedOff =     prefs.getString("ledOff", "Tắt đèn");

  cmdFanOn =      prefs.getString("fanOn", "Bật quạt");

  cmdFanOff =     prefs.getString("fanOff", "Tắt quạt");

  cmdDoorOpen =   prefs.getString("doorOn", "Mở cửa");

  cmdDoorClose =  prefs.getString("doorOff", "Đóng cửa");
}


//---CẬP NHẬT OUTPUT

void updateOutputs()
{
  digitalWrite(LED_RELAY, ledState);// Relay đèn

  digitalWrite(FAN_RELAY, fanState);// Relay quạt

  writePump();
#if SERVO_PIN != IN3
  // Servo cửa
  if (doorState)  {
    doorServo.write(90);
  }
  else  {
    doorServo.write(0);
  }
#endif
  //L298N
  digitalWrite(IN1,ledState);digitalWrite(IN2,0); // den
  digitalWrite(IN3,fanState);digitalWrite(IN4,0); // quat

  // Serial
  Serial.println();
  Serial.println("==============================");

  Serial.print("DEN  : ");
  Serial.println(ledState ? "BAT" : "TAT");

  Serial.print("QUAT : ");
  Serial.println(fanState ? "BAT" : "TAT");

  Serial.print("BOM  : ");
  Serial.println(pumpState ? "BAT" : "TAT");
  Serial.print("CUA  : ");
  Serial.println(doorState ? "MO" : "DONG");

  Serial.println("==============================");
}
//---GIAO DIỆN WEB

static const char PAGE[] PROGMEM = R"WEB(<!doctype html>
<html lang="vi"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>BẢNG ĐIỀU KHIỂN</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:#f2f6fb;color:#132743;font:16px/1.4 -apple-system,BlinkMacSystemFont,"Segoe UI",Arial,sans-serif;padding:env(safe-area-inset-top) env(safe-area-inset-right) env(safe-area-inset-bottom) env(safe-area-inset-left)}
main{max-width:570px;margin:auto;padding:clamp(14px,4vw,24px)}
header,.line,label,.title{display:flex;align-items:center;justify-content:space-between}
h1,h2,p{margin:0}h1{font-size:clamp(19px,5.5vw,26px);letter-spacing:-.45px}h2{font-size:17px;margin:23px 0 12px}
button,label{cursor:pointer;touch-action:manipulation}button{font:inherit;color:inherit;border:0;background:white;min-height:46px;border-radius:15px;display:flex;align-items:center;justify-content:center;gap:10px;font-weight:650}
button:active{transform:scale(.98)}button:focus-visible,input:focus-visible{outline:3px solid #e98e14}
svg{width:24px;height:24px;fill:none;stroke:currentColor;stroke-width:1.9;stroke-linecap:round;stroke-linejoin:round}
#gear,.card,.panel{box-shadow:0 3px 10px #14335407;border:1px solid #dce5ef;background:white}
#gear,#close{width:46px}
#devices{display:grid;grid-auto-columns:1fr;grid-auto-flow:column;gap:clamp(7px,2.5vw,14px)}
.card{flex-direction:column;padding:16px 4px;gap:10px;border-radius:19px;font-size:17px}
.icon{display:grid;place-items:center;width:49px;height:49px;border-radius:16px;color:var(--ink);background:var(--bg)}
.icon svg{width:31px;height:31px;stroke-width:1.65}
.track{flex-shrink:0;background:#c1ccda;border-radius:30px;width:49px;padding:3px}
.track:before{display:block;content:"";width:21px;height:21px;border-radius:50%;background:white;box-shadow:0 1px 3px #17375a33;transition:transform .16s}
[aria-checked=true] .track{background:#078361}
[aria-checked=true] .track:before{transform:translateX(22px)}
.card[aria-checked=true]{border-color:#63c4a7;background:#f8fffc}
#voice,#save{width:100%;color:white;background:#195bd6}
#voice{background:linear-gradient(110deg,#134fc9,#2874f3);min-height:62px;box-shadow:0 5px 12px #195bd622;gap:13px;letter-spacing:.35px}
#voice:disabled{background:#087e71}
.wave{width:14%;height:30px;opacity:.55;stroke-width:3}
#feedback,footer,.note{font-size:14px;color:#53667e;text-align:center;margin:11px 0 19px;overflow-wrap:anywhere}
.panel{border-radius:18px;overflow:hidden}
table{border-collapse:collapse;width:100%;text-align:left;font-size:clamp(14px,3.8vw,16px)}
th,td{padding:14px clamp(9px,3.6vw,20px)}
th{background:#e4edf9;color:#27476d;font-size:15px}
td{border-top:1px solid #e6ecf3}
th+th,td+td{text-align:center;white-space:nowrap;width:32%;padding-inline:7px;border-left:1px solid #e1e9f2}
td b{display:block;margin-bottom:2px;font-size:16px}
.cmd{color:#475c75}
.state{display:inline-flex;align-items:center;gap:6px;font-weight:600;font-size:clamp(13px,3.5vw,15px);border-radius:20px;padding:6px 9px;background:#eff3f8;color:#506179}
.state:before,footer:before{content:"";width:7px;height:7px;border-radius:50%;background:currentColor}
.on{color:#056e51;background:#dcf7ec}
footer{display:flex;gap:7px;align-items:center;justify-content:center;font-size:13px;margin:17px 0 0}
footer:before{background:#db8b14}
dialog{width:min(90%,385px);padding:16px 21px 22px;border:none;border-radius:23px;color:inherit}
dialog::backdrop{background:#0d20385c}
.title h2{margin:0;font-size:21px}
.note{text-align:left;margin:5px 0 13px}
label{min-height:60px;border-top:1px solid #e6ecf3;font-weight:600}
label span{display:flex;align-items:center;gap:12px}
header{display:grid;grid-template-columns:46px 1fr 46px}
h1{grid-column:2}
h1,section h2,#empty{text-align:center}
label{position:relative}
input{position:absolute;right:0;width:110px;height:46px;margin:0;opacity:0;cursor:pointer;z-index:1}
.visibility{pointer-events:none;font-size:14px;color:#53667e;gap:9px}
.visibility::before{content:"Ẩn"}
input:checked+.visibility{color:#1458c7}
input:checked+.visibility::before{content:"Hiện"}
input:checked+.visibility .track{background:#195bd6}
input:checked+.visibility .track::before{transform:translateX(22px)}
input:focus-visible+.visibility{outline:3px solid #e98e14;border-radius:12px}
#save:disabled{background:#4369ae}
#error{color:#a12a22;text-align:center;margin-top:10px;font-size:14px}
#toast{position:fixed;bottom:calc(18px + env(safe-area-inset-bottom));left:50%;transform:translateX(-50%);background:#066848;color:white;border-radius:20px;padding:10px 20px;font-weight:600;white-space:nowrap;pointer-events:none}
#toast:empty,#error:empty{display:none}
@media(max-width:350px){h1{font-size:17px}}
@media(max-height:450px){dialog{padding-block:6px 10px}.note{margin:0 0 5px}label{min-height:46px}#save{min-height:45px;margin-top:6px}}
#save{margin-top:14px;min-height:50px}
[hidden]{display:none!important}
@media(max-height:740px){main{padding-block:10px}h2{margin:13px 0 8px}.card{padding:10px 3px;gap:6px}.icon{width:42px;height:42px}#voice{min-height:52px}#feedback{margin:8px 0 12px}th,td{padding-block:9px}footer{margin-top:10px}}
@media(orientation:landscape) and (min-width:640px) and (max-height:550px){main{max-width:940px;display:grid;grid-template-columns:1fr 1fr;gap:8px 18px;padding:10px 16px}header,footer{grid-column:1/-1}.panel{align-self:center}h2{margin-top:5px}footer{margin:0}#feedback{margin-bottom:0}#devices{gap:7px}}
@media(max-height:620px) and (orientation:portrait){main{padding-block:5px}.card{padding:6px 2px;gap:4px}h2{margin:7px 0 5px;font-size:16px}th,td{padding-block:5px}footer{margin-top:6px}#feedback{margin:6px 0}#voice{min-height:48px}}button{-webkit-tap-highlight-color:transparent}
footer.ok:before{background:#078361}button:disabled{opacity:.65}</style>
<main>
<header><h1>BẢNG ĐIỀU KHIỂN</h1><button id="gear" aria-label="Cài đặt" aria-haspopup="dialog"><svg viewBox="0 0 24 24"><path d="M10 2h4l.6 2.5 2.2 1.3 2.5-.7 2 3.5-1.9 1.8v3.2l1.9 1.8-2 3.5-2.5-.7-2.2 1.3L14 22h-4l-.6-2.5-2.2-1.3-2.5.7-2-3.5 1.9-1.8v-3.2L2.7 8.6l2-3.5 2.5.7 2.2-1.3z"/><circle cx="12" cy="12" r="3.5"/></svg></button></header>
<section><h2>Điều khiển thủ công</h2><div id="devices"></div><p id="empty" hidden>Mở Cài đặt để hiện thiết bị.</p>
<h2>Điều khiển bằng giọng nói</h2>
<button id="voice"><svg class="wave" viewBox="0 0 60 32"><path id="bars" d="M3 14v4m7-8v12m7-15v18m7-12v6m7-14v22m7-17v12m7-20v28m7-21v14m6-10v6"/></svg><svg viewBox="0 0 24 24"><rect x="9" y="2" width="6" height="13" rx="3"/><path d="M5 10v2a7 7 0 0 0 14 0v-2M12 19v3m-4 0h8"/></svg><span id="caption">BẮT ĐẦU NÓI</span><svg class="wave" viewBox="0 0 60 32"><use href="#bars" transform="translate(60 0) scale(-1 1)"/></svg></button>
<p id="feedback" role="status">Nhấn nút rồi nói lệnh</p></section>
<div class="panel"><table><thead><tr><th>Lệnh giọng nói</th><th>Trạng thái</th></tr></thead><tbody></tbody></table></div>
<footer>Đang kết nối ESP32…</footer>
</main>
<dialog aria-labelledby="settings"><div class="title"><h2 id="settings">Cài đặt</h2><button id="close" aria-label="Đóng"><svg viewBox="0 0 24 24"><path d="M6 6l12 12M6 18L18 6"/></svg></button></div>
<p class="note">Chọn thiết bị mà bạn muốn điều khiển.</p>
<form><div id="choices"></div><p id="error" role="alert"></p><button id="save" aria-live="polite">Lưu</button></form></dialog><div id="toast" role="status"></div>
<script>
const $=q=>document.querySelector(q), modal=$('dialog'), feedback=$('#feedback'), voice=$('#voice');
const names=['Đèn','Quạt','Bơm'], state=[false,false,false],ids=['led','fan','pump'];
const icons=[
'<path d="M9 17c0-3-4-4-4-9a7 7 0 0 1 14 0c0 5-4 6-4 9zM9 20h6m-5 2h4M12 17v-6l-2-2m2 2 2-2"/>',
'<circle cx="12" cy="12" r="2"/>'+[0,120,240].map(a=>'<path transform="rotate('+a+' 12 12)" d="M10 11C7 6 10 1 15 2c4 1 5 6 1 6q-3 0-3 2"/>').join(''),
'<path d="M12 2C10 6 4.5 11 4.5 15a7.5 7.5 0 0 0 15 0C19.5 11 14 6 12 2zM8 15q0 3 3 4"/>'
].map(s=>'<svg aria-hidden="true" viewBox="0 0 24 24">'+s+'</svg>');
let show=[false,false,false], online=false, busy=false, polling=false, listening=false, epoch=0;
names.forEach((name,i)=>{
 const n=name.toLowerCase(), color=['#ab6200;--bg:#fff2cf','#6545c8;--bg:#eeeaff','#096dcc;--bg:#e0f2ff'][i];
 $('#devices').insertAdjacentHTML('beforeend','<button role="switch" class="card" id="d'+i+'"><span class="icon" style="--ink:'+color+'">'+icons[i]+'</span>'+name+'<span class="track"></span></button>');
 $('tbody').insertAdjacentHTML('beforeend','<tr id="r'+i+'"><td><b>'+name+'</b><span class="cmd">“Bật '+n+', tắt '+n+'”</span></td><td><span class="state"></span></td></tr>');
 $('#choices').insertAdjacentHTML('beforeend','<label><span>'+icons[i]+name+'</span><input type="checkbox" role="switch" aria-label="Hiển thị '+name+'" id="c'+i+'"><span class="visibility" aria-hidden="true"><i class="track"></i></span></label>');
 $('#d'+i).onclick=()=>command(i,'/toggle?dev='+ids[i]);
});
function controls(){
 const blocked=busy||!online||listening;
 $('#gear').disabled=blocked;
 ids.forEach((id,i)=>$('#d'+i).disabled=blocked);
 voice.disabled=blocked||!show.some(Boolean);
 $('footer').classList.toggle('ok',online);
 $('footer').textContent=online?'Đã kết nối ESP32':'Đang kết nối lại ESP32…';
}
async function request(path,post=false){
 const c=new AbortController(), timeout=setTimeout(()=>c.abort(),6500);
 try{
  const r=await fetch(path,{method:post?'POST':'GET',cache:'no-store',signal:c.signal});
  if(!r.ok)throw Error(r.status===403?'Thiết bị đang ẩn.':r.status===500?'ESP32 không lưu được cài đặt.':'ESP32 từ chối yêu cầu.');
  return await r.text();
 }finally{clearTimeout(timeout)}
}
function applyStatus(data){
 const a=JSON.parse(data);
 if(!Number.isInteger(a.mask)||a.mask<0||a.mask>7||ids.some(k=>typeof a[k]!=='boolean'))throw Error('Dữ liệu không hợp lệ');
 ids.forEach((k,i)=>{show[i]=!!(a.mask&(1<<i));state[i]=a[k]});
 online=true;render();
}
async function sync(){
 if(busy||polling||document.hidden)return;
 const token=epoch;polling=true;
 try{const data=await request('/status');if(epoch===token)applyStatus(data)}
 catch{if(epoch===token)online=false}
 finally{polling=false;controls()}
}
async function command(i,path){
 if(busy||!online||!show[i])return;
 busy=true;epoch++;controls();
 try{
  await request(path,true);
  applyStatus(await request('/status'));
  feedback.textContent=names[i]+(state[i]?' đang bật':' đang tắt');
 }catch(e){online=false;feedback.textContent='Chưa xác nhận được lệnh. Hãy kiểm tra trạng thái.'}
 finally{busy=false;controls()}
}
function render(){
 names.forEach((_,i)=>{
 let d=$('#d'+i),r=$('#r'+i),s=r.querySelector('.state');
 d.hidden=r.hidden=!show[i];d.setAttribute('aria-checked',String(state[i]));
 s.classList.toggle('on',state[i]);s.textContent=state[i]?'Đang bật':'Đang tắt';
 });
 $('.panel').hidden=!show.some(Boolean);$('#empty').hidden=show.some(Boolean);
}
render();controls();sync();
setInterval(sync,3000);
document.addEventListener('visibilitychange',sync);
const save=$('#save'),toast=$('#toast');
let timer;
$('#gear').onclick=()=>{
 clearTimeout(timer); toast.textContent=''; $('#error').textContent='';
 show.forEach((v,i)=>$('#c'+i).checked=v);modal.showModal()
};
$('#close').onclick=()=>modal.close();
modal.oncancel=e=>{if(save.disabled)e.preventDefault()};
$('form').onsubmit=async e=>{
 e.preventDefault();
 if(save.disabled)return;
 const next=names.map((_,i)=>$('#c'+i).checked);
 const lock=v=>{modal.querySelectorAll('button,input').forEach(el=>el.disabled=v)};
 lock(true);save.textContent='Đang lưu…';$('#error').textContent='';
 busy=true;epoch++;controls();
 try{
  const mask=next.reduce((m,v,i)=>v?m|(1<<i):m,0);
  applyStatus(await request('/visibility?mask='+mask,true));
  if(show.some((v,i)=>v!==next[i]))throw Error('Sai cài đặt');
  modal.close();feedback.textContent='Nhấn nút rồi nói lệnh';
  toast.textContent='✓ Lưu thành công';
  timer=setTimeout(()=>toast.textContent='',2400);
 }catch(e){
  $('#error').textContent='Chưa xác nhận lưu. Kiểm tra kết nối ESP32 và thử lại.';
 }finally{busy=false;controls();lock(false);save.textContent='Lưu'}
};
const norm=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/đ/g,'d');
function processVoice(text){
 const cmd=norm(text);
 for(let i=0;i<3;i++)for(let v of [true,false]){
 if(cmd.includes((v?'bat ':'tat ')+norm(names[i]))){if(!show[i]){feedback.textContent=names[i]+' đang ẩn. Hãy bật hiển thị trong Cài đặt.';return}command(i,'/voice?cmd='+encodeURIComponent((v?'bat ':'tat ')+norm(names[i])));feedback.textContent='Bạn nói “'+text+'”';return}}
 feedback.textContent='Chưa nhận ra lệnh “'+text+'”';
}
voice.onclick=async ()=>{
 const Speech=window.SpeechRecognition||window.webkitSpeechRecognition;
 if(!Speech){feedback.textContent='Trình duyệt này chưa hỗ trợ nhận giọng nói.';return}
 function end(){listening=false;controls();$('#caption').textContent='BẮT ĐẦU NÓI'}
 try{
 listening=true;controls();
 if(navigator.mediaDevices && navigator.mediaDevices.getUserMedia){
  feedback.textContent='Vui lòng cho phép sử dụng micro';
  const stream=await navigator.mediaDevices.getUserMedia({audio:true});
  stream.getTracks().forEach(track=>track.stop());
 }
 const rec=new Speech();rec.lang='vi-VN';rec.interimResults=false;rec.continuous=false;
 $('#caption').textContent='ĐANG NGHE';feedback.textContent='Hãy nói một lệnh trong bảng';
 rec.onresult=e=>processVoice(e.results[0][0].transcript.trim());
 rec.onerror=e=>{feedback.textContent=e.error==='not-allowed'?'Không có quyền dùng micro. Hãy kiểm tra quyền truy cập.':e.error==='network'?'Lỗi kết nối dịch vụ giọng nói.':'Chưa nghe rõ. Hãy thử lại.';end()};
 rec.onend=end;rec.start();
 }catch{end();feedback.textContent='Không thể mở micro. Hãy kiểm tra quyền truy cập micro của trình duyệt.'}
};
</script></html>
)WEB";

void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "text/html; charset=utf-8", PAGE);
}

//---NÚT THỦ CÔNG

void handleToggle(){

  String dev =    server.arg("dev");
  if (dev == "led")
  {

    if (!allowDevice(LIGHT_BIT)) return;
    ledState = !ledState;

    Serial.println("NUT NHAN: DEN" );

  }
  else if (dev == "fan")
  {

    if (!allowDevice(FAN_BIT)) return;
    fanState = !fanState;

    Serial.println("NUT NHAN: QUAT" );

  }


  else if (dev == "pump") {
    if (!allowDevice(PUMP_BIT)) return;
    pumpState = !pumpState;
    Serial.println("NUT NHAN: BOM");
  }
  else if (dev == "door")
  {

    doorState = !doorState;

    Serial.println("NUT NHAN: CUA" );

  }
  updateOutputs();
  server.send(    200,    "text/plain",    "OK"  );
}


// =====================================================
// CHUẨN HÓA CHUỖI NHẬN ĐƯỢC
// =====================================================

String normalizeString(String str)
{

  str.trim();

  str.toLowerCase();
  // Xóa một số dấu câu

  str.replace(".", "");
  str.replace(",", "");
  str.replace("!", "");
  str.replace("?", "");
  str.replace("\"", "");
  str.replace("'", "");
  return str;
}


// =====================================================
// XỬ LÝ GIỌNG NÓI
// =====================================================

void handleVoice()
{

  if (!server.hasArg("cmd"))
  {

    server.send(   400,      "text/plain",      "NO COMMAND"    );

    return;
  }


  String rawCmd =    server.arg("cmd");
  String cmd =    normalizeString(rawCmd);
  Serial.println();
  Serial.println("----------------------------------");

  Serial.print(    "GIONG NOI GOC : "  );
  Serial.println(rawCmd);

  Serial.print(    "LENH NHAN DUOC: "  );

  Serial.println(cmd);
  bool recognized = false;
  // BẬT ĐÈN

  if (
    cmd.indexOf("bật đèn") != -1 ||
    cmd.indexOf("bat den") != -1
  )
  {

    if (!allowDevice(LIGHT_BIT)) return;
    ledState = true;

    recognized = true;

    Serial.println("-> LENH: BAT DEN" );

  }
  // TẮT ĐÈN

  else if (
    cmd.indexOf("tắt đèn") != -1 ||
    cmd.indexOf("tat den") != -1
  )
  {

    if (!allowDevice(LIGHT_BIT)) return;
    ledState = false;

    recognized = true;

    Serial.println("-> LENH: TAT DEN"  );

  }

  // BẬT QUẠT

  else if (
    cmd.indexOf("bật quạt") != -1 ||
    cmd.indexOf("bat quat") != -1
  )
  {

    if (!allowDevice(FAN_BIT)) return;
    fanState = true;

    recognized = true;

    Serial.println(   "-> LENH: BAT QUAT"   );

  }
  // TẮT QUẠT

  else if (
    cmd.indexOf("tắt quạt") != -1 ||
    cmd.indexOf("tat quat") != -1
  )
  {

    if (!allowDevice(FAN_BIT)) return;
    fanState = false;

    recognized = true;

    Serial.println( "-> LENH: TAT QUAT" );

  }

  else if (cmd.indexOf("bật bơm") != -1 || cmd.indexOf("bat bom") != -1) {
    if (!allowDevice(PUMP_BIT)) return;
    pumpState = true;
    recognized = true;
  }
  else if (cmd.indexOf("tắt bơm") != -1 || cmd.indexOf("tat bom") != -1) {
    if (!allowDevice(PUMP_BIT)) return;
    pumpState = false;
    recognized = true;
  }
  // MỞ CỬA

  else if (
    cmd.indexOf("mở cửa") != -1 ||
    cmd.indexOf("mo cua") != -1
  )
  {

    doorState = true;

    recognized = true;

    Serial.println( "-> LENH: MO CUA"  );
  }

  // ĐÓNG CỬA

  else if (
    cmd.indexOf("đóng cửa") != -1 ||
    cmd.indexOf("dong cua") != -1
  )
  {

    doorState = false;

    recognized = true;

    Serial.println( "-> LENH: DONG CUA"    );

  }


  // =================================================
  // CẬP NHẬT OUTPUT
  // =================================================

  if (recognized)  {
    updateOutputs();
    server.send(      200,      "text/plain",      "VOICE OK"    );
  }

  else  {

    Serial.println( "-> KHONG NHAN DIEN LENH"    );
    server.send(      400,      "text/plain",      "UNKNOWN COMMAND"    );
  }
}
// =====================================================
// TRẠNG THÁI
// =====================================================

void handleStatus()
{

  char json[128];
  snprintf(json, sizeof(json),
    "{\"led\":%s,\"fan\":%s,\"pump\":%s,\"door\":%s,\"mask\":%u}",
    ledState ? "true":"false", fanState ? "true":"false",
    pumpState ? "true":"false", doorState ? "true":"false", (unsigned)visibleMask);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void handleVisibility() {
  String value = server.arg("mask");
  if (value.length()!=1 || value[0]<'0' || value[0]>'7') {
    server.send(400, "text/plain", "BAD MASK");
    return;
  }
  uint8_t next = value[0]-'0';
  if (!prefsReady ||
      (prefs.getUChar("visible", 255)!=next && prefs.putUChar("visible", next)!=1) ||
      prefs.getUChar("visible", 255)!=next) {
    server.send(500, "text/plain", "NVS ERROR");
    return;
  }
  // Chỉ thiết bị hiện cả trước và sau khi lưu mới được giữ trạng thái.
  uint8_t keep = visibleMask & next;
  if (!(keep & LIGHT_BIT)) ledState = false;
  if (!(keep & FAN_BIT)) fanState = false;
  if (!(keep & PUMP_BIT)) pumpState = false;
  updateOutputs();
  visibleMask = next;
  handleStatus();
}

// =====================================================
// LƯU LỆNH
// =====================================================

void handleSave()
{

  if (server.hasArg("ledOn"))  {
    prefs.putString(      "ledOn",      server.arg("ledOn")    );
  }


  if (server.hasArg("ledOff"))  {
    prefs.putString(      "ledOff",      server.arg("ledOff")    );
  }


  if (server.hasArg("fanOn"))  {
    prefs.putString(      "fanOn",      server.arg("fanOn")    );
  }


  if (server.hasArg("fanOff"))  {
    prefs.putString(      "fanOff",      server.arg("fanOff")    );
  }


  if (server.hasArg("doorOn"))  {
    prefs.putString(      "doorOn",      server.arg("doorOn")    );
  }


  if (server.hasArg("doorOff"))  {
    prefs.putString(      "doorOff",      server.arg("doorOff")    );
  }


  loadCommands();
  Serial.println(    "DA LUU LENH MOI"  );
  server.send(    200,    "text/plain",    "Saved"  );
}


//--SETUP
void setup()
{

  gpio_set_level((gpio_num_t)PUMP_RELAY, !PUMP_ON_LEVEL);
  pinMode(PUMP_RELAY, OUTPUT);
  writePump();
  Serial.begin(115200);
  //---LCD

  Wire.begin(SDA_PIN, SCL_PIN  );
  lcd.init();
  lcd.backlight();
  hienThiLCD("ESP32",  "Khoi dong..." );
  delay(1000);
  //---GPIO
  pinMode(LED_RELAY, OUTPUT );
  pinMode(FAN_RELAY, OUTPUT );
  //----L298
  pinMode(IN1, OUTPUT);pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);pinMode(IN4, OUTPUT);

  //---SERVO
#if SERVO_PIN != IN3
  doorServo.attach(SERVO_PIN);
#else
  Serial.println("GPIO18: L298N IN3, servo disabled");
#endif

  prefsReady = prefs.begin("voice", false);
  visibleMask = prefsReady ? prefs.getUChar("visible", 7) : 0;
  if (visibleMask > 7) visibleMask = 0;
  //--- LOAD COMMAND
  loadCommands();

  //---TRANG THAI BAN DAU
  updateOutputs();

  //---WIFI
  hienThiLCD( "WIFI",  "Dang ket noi..."  );
  Serial.println(  "Dang ket noi WiFi..." );
  WiFi.begin(    ssid,    password  );

  while (    WiFi.status() != WL_CONNECTED  )  {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.println("WiFi Connected" );
  Serial.print( "IP: " );
  Serial.println( WiFi.localIP() );

  //---LCD HIEN THI IP
  lcd.clear();
  lcd.setCursor( 0, 0);  lcd.print( "WIFI: OK" );
  lcd.setCursor( 0, 1);  lcd.print( WiFi.localIP()  );

  // WEB SERVER
  server.on( "/",handleRoot  );
  server.on(    "/toggle",    handleToggle  );
  server.on(    "/voice",    handleVoice  );
  server.on(    "/status",    handleStatus  );
  server.on(    "/save",    handleSave  );

  server.on("/visibility", HTTP_POST, handleVisibility);
  server.begin();
  Serial.println( "Web Server Started" );
}

void loop(){
  server.handleClient();
}