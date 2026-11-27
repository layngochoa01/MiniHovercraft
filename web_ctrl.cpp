#include "web_ctrl.h"
#include "config.h"
#include "shared.h"
#include "logger.h"
#include <WiFi.h>
#include <WebServer.h>

// Trang "/"     : tay cam (xoay ngang dien thoai) - phim 4 huong + ARM/START + DUNG
//   Nut ARM doi theo trang thai: ARM -> (hieu chuan) -> START -> DISARM
// Trang "/test" : giong "/" + bang cho nhom test (bat/tat PID, he so, ghi du lieu, thong so)
namespace {
  WebServer server(80);

  const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1,user-scalable=no">
<title>Hovercraft</title>
<style>
*{box-sizing:border-box;-webkit-user-select:none;user-select:none;-webkit-touch-callout:none}
body{font-family:sans-serif;margin:0;padding:10px;background:#f4f5f4;color:#222;touch-action:none}
.top{display:flex;justify-content:space-between;align-items:center;gap:8px;font-size:14px}
#stateTxt{padding:4px 10px;border-radius:8px;background:#e4e4e4;min-width:110px;text-align:center}
.main{display:flex;justify-content:space-between;align-items:center;margin-top:10px;gap:6px}
.dp{display:grid;grid-template-columns:repeat(3,72px);grid-template-rows:repeat(3,72px);gap:6px}
.dp button{font-size:30px;border-radius:14px;border:1px solid #999;background:#fff}
.dp button.h{background:#cfe3fa;border-color:#378add}
.mid{display:flex;flex-direction:column;align-items:center;gap:8px}
.bar{width:150px;height:10px;background:#e4e4e4;border-radius:5px;overflow:hidden}#tb{height:100%;width:0;background:#378add}
.btns{display:flex;flex-direction:column;gap:10px;align-items:center}
.btn{width:104px;height:104px;border-radius:50%;font-size:17px;font-weight:bold;border:1px solid #999;background:#fff}
.btn.on{background:#d6f0dc;color:#1e6b34;border-color:#2e9a4b}
.btn.ready{background:#378add;color:#fff;border:none}
.btn.dim{opacity:.4}
.btn.stop{background:#c0392b;color:#fff;border:none}
#rot{display:none;text-align:center;padding:40px;font-size:20px}
@media (orientation:portrait){#app{display:none}#rot{display:block}}
#test{display:none;margin-top:12px;background:#fff;border-radius:10px;padding:10px;font-size:14px}
#test input{width:80px;font-size:15px}#test button{font-size:15px;padding:6px 10px;margin:2px}
#tel{font-family:monospace;white-space:pre;font-size:13px;margin-top:6px}
</style></head><body>
<div id=rot>Xoay ngang điện thoại để điều khiển</div>
<div id=app>
<div class=top><span id=stateTxt>...</span><span id=msg style="flex:1;text-align:center"></span><span id=link>Đang kết nối</span></div>
<div class=main>
 <div class=dp><span></span><button id=up>&#9650;</button><span></span>
  <button id=left>&#9664;</button><span></span><button id=right>&#9654;</button>
  <span></span><button id=down>&#9660;</button><span></span></div>
 <div class=mid>
  <svg viewBox="0 0 120 120" width=110 height=110><circle cx=60 cy=60 r=52 fill=none stroke=#bbb />
   <line id=nset x1=60 y1=60 x2=60 y2=16 stroke=#d85a30 stroke-width=2 stroke-dasharray="4 3"/>
   <line id=npsi x1=60 y1=60 x2=60 y2=20 stroke=#185fa5 stroke-width=3 stroke-linecap=round /><circle cx=60 cy=60 r=4 fill=#777 /></svg>
  <div style="font-size:13px">Ga <b id=tv>0%</b></div><div class=bar><div id=tb></div></div>
 </div>
 <div class=btns>
  <button id=arm class=btn>ARM</button>
  <button id=start class="btn dim">START</button>
  <button id=stop class="btn stop">DỪNG</button>
 </div>
</div>
<div id=test>
 <b>Chế độ test</b> <button id=pidBtn>PID: bật</button>
 Kp <input id=kp type=number step=0.001> Ki <input id=ki type=number step=0.001> Kd <input id=kd type=number step=0.001>
 <button id=setG>Ghi hệ số</button><br>
 <button id=logStart>Bắt đầu ghi</button><button id=logStop>Dừng ghi</button>
 <a href="/log.csv"><button>Tải CSV</button></a>
 <div id=tel></div>
</div>
</div>
<script>
const $=id=>document.getElementById(id), TEST=location.pathname==='/test';
if(TEST)$('test').style.display='block';
let armOn=false, startReq=false, kill=false, xs='IDLE', thr=0, held={}, busy=false, wasActive=false, pidOn=true, gainsLoaded=false;

['up','down','left','right'].forEach(k=>{const b=$(k);
 b.addEventListener('pointerdown',e=>{e.preventDefault();held[k]=true;b.classList.add('h');});
 ['pointerup','pointerleave','pointercancel'].forEach(ev=>b.addEventListener(ev,()=>{held[k]=false;b.classList.remove('h');}));});

function paintBtns(){
 const a=$('arm'); a.textContent=armOn?'DISARM':'ARM'; a.classList.toggle('on',armOn);
 const s=$('start'), ready=(xs==='SAN SANG');
 s.classList.toggle('ready',ready); s.classList.toggle('dim',!ready);
}
$('arm').onclick=()=>{
 kill=false; thr=0; armOn=!armOn; paintBtns();
};
$('start').onclick=()=>{
 if(xs==='SAN SANG'){ startReq=true; $('msg').textContent='Đang gửi START...'; }
 else $('msg').textContent='Chưa sẵn sàng - đợi hiệu chuẩn xong';
};
$('stop').onclick=()=>{ kill=true; armOn=false; startReq=false; thr=0; paintBtns(); send(); };

function needle(id,a){const r=a*Math.PI/180,L=id==='npsi'?40:44;$(id).setAttribute('x2',(60+L*Math.sin(r)).toFixed(1));$(id).setAttribute('y2',(60-L*Math.cos(r)).toFixed(1));}

async function send(){
 if(busy) return; busy=true;
 const y=(held.right?1:0)-(held.left?1:0);
 const s=startReq?1:0; startReq=false;          // xung START: chi gui 1 lan
 const url=`/c?a=${armOn?1:0}&s=${s}&t=${thr.toFixed(3)}&y=${y}&e=${kill?1:0}`;
 try{
  const j=await (await fetch(url)).json();
  xs=j.st; $('stateTxt').textContent=j.st; $('msg').textContent=j.msg; $('link').textContent='Đã kết nối';
  if(['SAN SANG','HIEU CHUAN','NANG','CHAY'].includes(j.st)) wasActive=true;
  if((j.st==='IDLE'||j.st==='DANG DUNG') && wasActive){ armOn=false; wasActive=false; thr=0; }
  paintBtns();
  needle('npsi',j.psi); needle('nset',j.set);
  if(TEST){
    $('tel').textContent=`psi=${j.psi.toFixed(1)} dat=${j.set.toFixed(1)} toc do=${j.rate.toFixed(1)} u=${j.u.toFixed(3)}\ntrai=${(j.dl*100).toFixed(0)}% phai=${(j.dr*100).toFixed(0)}% nang=${(j.lift*100).toFixed(0)}%\nvong lap max=${j.ex}us lo nhip=${j.ov} failsafe=${j.fs} ghi=${j.log} mau`;
    if(!gainsLoaded){ $('kp').value=j.kp; $('ki').value=j.ki; $('kd').value=j.kd; pidOn=j.pid==1; $('pidBtn').textContent=pidOn?'PID: bật':'PID: tắt'; gainsLoaded=true; }
  }
 }catch(e){ $('link').textContent='MẤT KẾT NỐI'; }
 busy=false;
}

setInterval(()=>{
 if(armOn && xs==='CHAY'){ if(held.up)thr=Math.min(1,thr+0.025); if(held.down)thr=Math.max(0,thr-0.04); }
 $('tv').textContent=Math.round(thr*100)+'%'; $('tb').style.width=Math.round(thr*100)+'%';
 send();
},50);

if(TEST){
 $('pidBtn').onclick=()=>{ pidOn=!pidOn; fetch('/p?on='+(pidOn?1:0)); $('pidBtn').textContent=pidOn?'PID: bật':'PID: tắt'; };
 $('setG').onclick=()=>fetch(`/g?kp=${$('kp').value}&ki=${$('ki').value}&kd=${$('kd').value}`);
 $('logStart').onclick=()=>fetch('/log?cmd=start');
 $('logStop').onclick=()=>fetch('/log?cmd=stop');
}
paintBtns();
</script></body></html>)HTML";

  void handleCmd() {
    Command c;
    c.arm      = server.arg("a").toInt() == 1;
    c.throttle = constrain(server.arg("t").toFloat(), 0.0f, 1.0f);
    c.yaw      = constrain(server.arg("y").toFloat(), -1.0f, 1.0f);
    c.start    = server.arg("s").toInt() == 1;
    c.kill     = server.arg("e").toInt() == 1;
    c.lastMs   = millis();
    portENTER_CRITICAL(&gMux); gCmd = c; Telemetry t = gTel; Gains g = gGains; portEXIT_CRITICAL(&gMux);

    char js[560];
    snprintf(js, sizeof(js),
      "{\"st\":\"%s\",\"msg\":\"%s\",\"psi\":%.2f,\"set\":%.2f,\"rate\":%.2f,\"u\":%.4f,"
      "\"dl\":%.3f,\"dr\":%.3f,\"lift\":%.3f,\"ex\":%lu,\"ov\":%lu,\"fs\":%lu,\"log\":%u,"
      "\"kp\":%.4f,\"ki\":%.4f,\"kd\":%.4f,\"pid\":%d}",
      stateName(t.state), t.msg, t.psi, t.psiSet, t.rate, t.u, t.dutyL, t.dutyR, t.dutyLift,
      t.execMaxUs, t.overruns, t.failsafes, (unsigned)logger::count(), g.kp, g.ki, g.kd, gPidOn ? 1 : 0);
    server.send(200, "application/json", js);
  }

  void handleGains() {
    Gains g = {server.arg("kp").toFloat(), server.arg("ki").toFloat(), server.arg("kd").toFloat()};
    if (g.kp < 0 || g.ki < 0 || g.kd < 0) { server.send(400, "text/plain", "he so phai >= 0"); return; }
    portENTER_CRITICAL(&gMux); gGains = g; gGainsChanged = true; portEXIT_CRITICAL(&gMux);
    server.send(200, "text/plain", "ok");
  }

  void handlePid() { gPidOn = server.arg("on").toInt() == 1; server.send(200, "text/plain", "ok"); }

  void handleLog() {
    String c = server.arg("cmd");
    if (c == "start") logger::start(); else if (c == "stop") logger::stop();
    server.send(200, "text/plain", "ok");
  }

  void handleCsv() {
    logger::stop();
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.sendHeader("Content-Disposition", "attachment; filename=hovercraft_log.csv");
    server.send(200, "text/csv", "");
    server.sendContent("ms,psi,psi_set,rate,u,duty_L,duty_R\n");
    char line[96]; String chunk;
    for (size_t i = 0; i < logger::count(); i++) {
      const logger::Rec &r = logger::at(i);
      snprintf(line, sizeof(line), "%lu,%.2f,%.2f,%.2f,%.4f,%.3f,%.3f\n",
               r.ms, r.psi, r.psiSet, r.rate, r.u, r.dL / 1000.0f, r.dR / 1000.0f);
      chunk += line;
      if (chunk.length() > 1200) { server.sendContent(chunk); chunk = ""; }
    }
    if (chunk.length()) server.sendContent(chunk);
    server.sendContent("");
  }

  void webTask(void *) {
    for (;;) {
      server.handleClient();
      vTaskDelay(1);          // nhuong CPU cho Wi-Fi (khong phai cho doi co dinh)
    }
  }
}

namespace web {
  void begin() {
    WiFi.softAP(WIFI_SSID, WIFI_PASS);
    server.on("/",     []() { server.send_P(200, "text/html", PAGE); });
    server.on("/test", []() { server.send_P(200, "text/html", PAGE); });
    server.on("/c", handleCmd);
    server.on("/g", handleGains);
    server.on("/p", handlePid);
    server.on("/log", handleLog);
    server.on("/log.csv", handleCsv);
    server.begin();
    xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 2, nullptr, 0);
  }
}
