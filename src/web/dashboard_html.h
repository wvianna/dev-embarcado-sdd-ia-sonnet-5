#pragma once

// Dashboard web embutido como literal PROGMEM (sem dependência de CDN/fontes
// externas: o AP é isolado e não tem acesso à internet). FR-UI-001..008.
static const char DASHBOARD_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1">
<title>Painel Térmico ESP8266</title>
<style>
  :root{
    --bg:#e9e6dd; --panel:#f4f2ea; --panel-2:#dcd8cb; --line:#b9b3a1;
    --ink:#2a2822; --ink-dim:#6b6656;
    --accent:#c65a1e; --ok:#2f7d4f; --off:#8a4c4c; --warn:#c9a227; --danger:#b3261e;
    --font-num: ui-monospace,"Cascadia Code","JetBrains Mono","Consolas","Roboto Mono",monospace;
    --font-lbl: Georgia,"Times New Roman",serif;
  }
  *{box-sizing:border-box}
  html,body{height:100%}
  body{
    margin:0; background:
      repeating-linear-gradient(0deg, rgba(0,0,0,.03) 0 1px, transparent 1px 24px),
      repeating-linear-gradient(90deg, rgba(0,0,0,.03) 0 1px, transparent 1px 24px),
      var(--bg);
    color:var(--ink); font-family:var(--font-lbl);
    display:flex; align-items:center; justify-content:center;
    overflow:hidden;
  }
  .rack{
    width:min(96vw,1180px); max-height:96vh;
    border:1px solid var(--line); border-radius:6px;
    background:var(--panel);
    box-shadow:0 1px 0 #fff inset, 0 18px 40px -20px rgba(0,0,0,.4);
    display:flex; flex-direction:column; gap:10px; padding:14px 16px;
  }
  header{display:flex; align-items:center; justify-content:space-between; gap:12px;
    border-bottom:2px solid var(--ink); padding-bottom:8px;}
  h1{font-size:15px; letter-spacing:.14em; text-transform:uppercase; margin:0; font-weight:700;}
  h1 small{display:block; font-size:9px; letter-spacing:.1em; color:var(--ink-dim); font-weight:400; margin-top:2px;}
  .health{display:flex; gap:14px; font-family:var(--font-num); font-size:11px; color:var(--ink-dim);}
  .health b{color:var(--ink); font-weight:600;}
  main{display:grid; grid-template-columns:1.05fr 1fr; gap:12px;}
  .card{background:var(--panel-2); border:1px solid var(--line); border-radius:4px; padding:10px 12px; position:relative;}
  .card>.lbl{font-size:10px; letter-spacing:.12em; text-transform:uppercase; color:var(--ink-dim); margin:0 0 6px;}
  .readout{display:flex; align-items:center; gap:14px;}
  canvas#gauge{display:block}
  .temp-num{font-family:var(--font-num); font-size:40px; font-weight:700; line-height:1;}
  .temp-num span{font-size:16px; font-weight:400; color:var(--ink-dim);}
  .state-badge{display:inline-block; margin-top:6px; padding:3px 8px; border-radius:3px;
    font-family:var(--font-num); font-size:11px; letter-spacing:.08em; text-transform:uppercase;
    background:var(--ink); color:var(--panel);}
  .state-badge.on{background:var(--ok)}
  .state-badge.off{background:var(--off)}
  .state-badge.alarm{background:var(--danger); animation:blink 1s steps(2) infinite}
  @keyframes blink{50%{opacity:.45}}
  canvas#trend{width:100%; height:150px; display:block; background:#f9f8f3; border:1px solid var(--line); border-radius:3px}
  .row{display:flex; gap:10px; align-items:stretch; margin-top:10px}
  .badges{display:flex; gap:8px; flex:1}
  .badge{flex:1; border:1px solid var(--line); border-radius:3px; padding:6px 8px; font-size:10px;
    letter-spacing:.06em; text-transform:uppercase; color:var(--ink-dim); background:#f9f8f3; text-align:center;}
  .badge.active{background:var(--warn); color:#2a2822; border-color:#8a6d0a}
  .badge.active.danger{background:var(--danger); color:#fff}
  button#toggle{
    font-family:var(--font-num); font-size:13px; letter-spacing:.1em; text-transform:uppercase;
    padding:10px 20px; border-radius:4px; border:1px solid var(--line); cursor:pointer;
    background:var(--ok); color:#fff; font-weight:700;
  }
  button#toggle.is-off{background:var(--off)}
  button#toggle:disabled{opacity:.5; cursor:not-allowed}
  [data-tip]{position:relative}
  [data-tip]:hover::after{
    content:attr(data-tip); position:absolute; bottom:calc(100% + 6px); left:0; z-index:5;
    background:var(--ink); color:var(--panel); font-size:10px; font-family:var(--font-lbl);
    padding:4px 7px; border-radius:3px; white-space:nowrap; box-shadow:0 4px 10px rgba(0,0,0,.3);
  }
  footer{font-size:9px; color:var(--ink-dim); text-align:right; letter-spacing:.05em}
  @media (max-width:760px){ main{grid-template-columns:1fr} .rack{max-height:none} }
</style>
</head>
<body>
<div class="rack">
  <header>
    <h1>Painel de Instrumentação Térmica<small id="ssid">ESP8266 &middot; Controle Térmico</small></h1>
    <div class="health">
      <span data-tip="Percentual estimado de tempo ocioso do loop principal">IDLE <b id="hIdle">--%</b></span>
      <span data-tip="Memória heap livre no runtime">RAM <b id="hRam">-- KB</b></span>
      <span data-tip="Ocupação da memória Flash pelo firmware">FLASH <b id="hFlash">--%</b></span>
      <span data-tip="Tempo desde o último boot">UPTIME <b id="hUptime">--</b></span>
    </div>
  </header>
  <main>
    <div class="card" data-tip="Leitura atual do sensor DS18B20 (escala 20-90°C)">
      <p class="lbl">Temperatura</p>
      <div class="readout">
        <canvas id="gauge" width="140" height="90"></canvas>
        <div>
          <div class="temp-num" id="temp">--<span>°C</span></div>
          <span class="state-badge" id="stateBadge">--</span>
        </div>
      </div>
    </div>
    <div class="card">
      <p class="lbl" data-tip="Escala fixa 20-90°C, janela das últimas 120 amostras">Tendência (120 amostras)</p>
      <canvas id="trend" width="520" height="150"></canvas>
    </div>
  </main>
  <div class="row">
    <div class="badges">
      <div class="badge" id="badgeAlarm" data-tip="Ativo quando temperatura ≥ 80°C">Alarme térmico</div>
      <div class="badge" id="badgeFail" data-tip="Ativo quando o sensor falha após 3 leituras inválidas">Falha de sensor</div>
      <div class="badge" id="badgeBuzzer" data-tip="Estado instantâneo do buzzer sonoro">Buzzer</div>
    </div>
    <button id="toggle" data-tip="Liga/desliga a resistência (bloqueado durante alarme ou falha)">LIGAR</button>
  </div>
  <footer>/json &middot; /control &middot; painel industrial offline</footer>
</div>
<script>
const TMIN=20, TMAX=90;
const trendData=[];
const gauge=document.getElementById('gauge').getContext('2d');
const trend=document.getElementById('trend').getContext('2d');
let loadOn=false;

function drawGauge(t){
  const w=140,h=90,cx=70,cy=80,r=64;
  gauge.clearRect(0,0,w,h);
  gauge.lineWidth=10; gauge.strokeStyle='#cfc9b8';
  gauge.beginPath(); gauge.arc(cx,cy,r,Math.PI,2*Math.PI); gauge.stroke();
  const v=Math.max(TMIN,Math.min(TMAX,t));
  const frac=(v-TMIN)/(TMAX-TMIN);
  gauge.strokeStyle= t>=80? '#b3261e' : (t>=60?'#c9a227':'#2f7d4f');
  gauge.beginPath(); gauge.arc(cx,cy,r,Math.PI,Math.PI+frac*Math.PI); gauge.stroke();
  const ang=Math.PI+frac*Math.PI;
  gauge.strokeStyle='#2a2822'; gauge.lineWidth=3;
  gauge.beginPath(); gauge.moveTo(cx,cy);
  gauge.lineTo(cx+Math.cos(ang)*(r-14), cy+Math.sin(ang)*(r-14)); gauge.stroke();
  gauge.fillStyle='#2a2822'; gauge.beginPath(); gauge.arc(cx,cy,4,0,7); gauge.fill();
}

function drawTrend(){
  const w=trend.canvas.width,h=trend.canvas.height;
  trend.clearRect(0,0,w,h);
  trend.strokeStyle='#d8d3c4'; trend.lineWidth=1;
  for(let g=TMIN;g<=TMAX;g+=10){
    const y=h-((g-TMIN)/(TMAX-TMIN))*h;
    trend.beginPath(); trend.moveTo(0,y); trend.lineTo(w,y); trend.stroke();
  }
  trend.strokeStyle='#c65a1e'; trend.lineWidth=2; trend.beginPath();
  trendData.forEach((v,i)=>{
    const x=(i/(119))*w, y=h-((Math.max(TMIN,Math.min(TMAX,v))-TMIN)/(TMAX-TMIN))*h;
    i===0? trend.moveTo(x,y): trend.lineTo(x,y);
  });
  trend.stroke();
}

function setBadge(el,active,danger){
  el.classList.toggle('active',!!active);
  el.classList.toggle('danger',!!(active&&danger));
}

async function poll(){
  try{
    const r=await fetch('/json',{cache:'no-store'});
    const d=await r.json();
    document.getElementById('temp').firstChild.textContent=d.temp.toFixed(1);
    document.getElementById('hIdle').textContent=d.idle+'%';
    document.getElementById('hRam').textContent=Math.round(d.heapFree/1024)+' KB';
    document.getElementById('hFlash').textContent=d.flashUsedPct+'%';
    const u=d.uptime, hh=String(Math.floor(u/3600)).padStart(2,'0'),
          mm=String(Math.floor((u%3600)/60)).padStart(2,'0'), ss=String(u%60).padStart(2,'0');
    document.getElementById('hUptime').textContent=hh+':'+mm+':'+ss;

    const badge=document.getElementById('stateBadge');
    const labels={BOOT_SCAN:'Inicializando',IDLE_SAFE:'Em espera',LOAD_ON:'Aquecendo',
                  ALARM_THERMAL:'Alarme térmico',FAIL_SENSOR:'Falha de sensor'};
    badge.textContent=labels[d.state]||d.state;
    badge.className='state-badge'+(d.state==='LOAD_ON'?' on':d.state==='ALARM_THERMAL'||d.state==='FAIL_SENSOR'?' alarm':' off');

    setBadge(document.getElementById('badgeAlarm'), d.alarm, true);
    setBadge(document.getElementById('badgeFail'), d.state==='FAIL_SENSOR', true);
    setBadge(document.getElementById('badgeBuzzer'), d.buzzer, false);

    loadOn=d.load;
    const btn=document.getElementById('toggle');
    btn.textContent=loadOn?'DESLIGAR':'LIGAR';
    btn.classList.toggle('is-off',!loadOn);
    btn.disabled=(d.state==='ALARM_THERMAL'||d.state==='FAIL_SENSOR'||d.state==='BOOT_SCAN');

    trendData.length=0;
    (d.trend||[]).forEach(v=>trendData.push(v));
    drawGauge(d.temp);
    drawTrend();
  }catch(e){ /* mantém último frame em caso de falha de rede pontual */ }
}

document.getElementById('toggle').addEventListener('click', async ()=>{
  await fetch('/control?on='+(loadOn?'0':'1'), {method:'POST'});
  poll();
});

drawGauge(TMIN); drawTrend();
poll();
setInterval(poll,1000);
</script>
</body>
</html>
)HTML";
