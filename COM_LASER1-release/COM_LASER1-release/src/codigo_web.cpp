#include "interface_web.h"
#include "interface_comunicacao.h"
#include <WiFi.h>
#include <WebServer.h>

static WebServer server(80);

// ==========================================
// INTERFACE HTML/CSS/JS EMBARCADA (PROGMEM)
// ==========================================
static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>FSO Link v2.1 • Smart City</title>
  <style>
    :root {
      --bg: #070b14; --card: #11192b; --card-alt: #0b111f; --border: #22304a;
      --accent: #38bdf8; --ok: #10b981; --err: #ef4444; --warn: #f59e0b; --purple: #a855f7;
      --text: #f1f5f9; --muted: #94a3b8;
    }
    * { box-sizing: border-box; }
    body { font-family: system-ui, -apple-system, sans-serif; background: var(--bg); color: var(--text); margin: 0; padding: 12px; line-height: 1.4; }
    .container { max-width: 920px; margin: auto; }

    .topbar { display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 10px; background: var(--card); border: 1px solid var(--border); padding: 14px 18px; border-radius: 14px; margin-bottom: 12px; }
    .brand h1 { font-size: 1.18rem; margin: 0; color: var(--accent); }
    .brand p { margin: 3px 0 0; font-size: 0.76rem; color: var(--muted); }
    .top-right { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; }
    .uptime-pill { font-family: monospace; font-size: 0.78rem; color: var(--muted); background: var(--card-alt); border: 1px solid var(--border); padding: 6px 10px; border-radius: 99px; }

    .status-pill { padding: 7px 14px; border-radius: 99px; font-weight: 700; font-size: 0.8rem; display: flex; align-items: center; gap: 8px; }
    .st-ok { background: rgba(16,185,129,0.14); color: var(--ok); border: 1px solid var(--ok); }
    .st-warn { background: rgba(245,158,11,0.16); color: var(--warn); border: 1px solid var(--warn); }
    .st-err { background: rgba(239,68,68,0.18); color: var(--err); border: 1px solid var(--err); animation: blink 1s infinite; }
    .dot { width: 8px; height: 8px; border-radius: 50%; background: currentColor; }
    @keyframes blink { 0%,100% { opacity: 1; } 50% { opacity: 0.3; } }

    .kpi-grid { display: grid; grid-template-columns: repeat(4, 1fr); gap: 10px; margin-bottom: 12px; }
    @media (max-width: 640px) { .kpi-grid { grid-template-columns: repeat(2, 1fr); } }
    .kpi { background: var(--card); border: 1px solid var(--border); border-radius: 12px; padding: 10px 12px; }
    .kpi-label { font-size: 0.7rem; text-transform: uppercase; color: var(--muted); letter-spacing: 0.5px; }
    .kpi-val { font-size: 1.22rem; font-weight: 800; font-family: monospace; margin-top: 2px; }
    .kpi-sub { font-size: 0.72rem; color: var(--muted); font-family: monospace; margin-top: 2px; }

    .grid-2 { display: grid; grid-template-columns: 1.1fr 0.9fr; gap: 12px; margin-bottom: 12px; }
    @media (max-width: 720px) { .grid-2 { grid-template-columns: 1fr; } }
    .card { background: var(--card); border: 1px solid var(--border); border-radius: 14px; padding: 14px 16px; margin-bottom: 12px; }
    .card-header { display: flex; justify-content: space-between; align-items: center; gap: 8px; margin-bottom: 10px; flex-wrap: wrap; }
    .card-header h2 { font-size: 0.82rem; text-transform: uppercase; letter-spacing: 0.6px; color: var(--muted); margin: 0; }

    .live-badge { font-family: monospace; font-size: 0.75rem; font-weight: 700; padding: 4px 10px; border-radius: 99px; background: var(--card-alt); border: 1px solid var(--border); color: var(--muted); }
    .live-badge.active { color: var(--accent); border-color: var(--accent); background: rgba(56,189,248,0.12); }
    .live-badge.ok { color: var(--ok); border-color: var(--ok); background: rgba(16,185,129,0.12); }
    .live-badge.err { color: var(--err); border-color: var(--err); background: rgba(239,68,68,0.14); }

    .bit-strip { display: grid; grid-template-columns: repeat(11, minmax(0, 1fr)); gap: 5px; margin: 10px 0 12px; }
    @media (max-width: 580px) { .bit-strip { gap: 3px; } }
    .bit-cell { background: #05080f; border: 1px solid var(--border); border-radius: 8px; padding: 5px 2px; text-align: center; font-family: monospace; transition: all 0.12s; }
    .bit-cell .b-top, .bit-cell .b-lbl { font-size: 0.62rem; color: var(--muted); display: block; }
    .bit-cell .b-val { font-size: 1.08rem; font-weight: 800; display: block; margin: 2px 0; color: #475569; }
    .bit-cell.rx-1 { border-color: var(--ok); background: rgba(16,185,129,0.14); }
    .bit-cell.rx-1 .b-val { color: var(--ok); }
    .bit-cell.rx-0 { border-color: var(--accent); background: rgba(56,189,248,0.10); }
    .bit-cell.rx-0 .b-val { color: var(--accent); }
    .bit-cell.rx-par { border-color: var(--warn); background: rgba(245,158,11,0.14); }
    .bit-cell.rx-par .b-val { color: var(--warn); }
    .bit-cell.rx-stop { border-color: var(--purple); background: rgba(168,85,247,0.15); }
    .bit-cell.rx-stop .b-val { color: #d8b4fe; }
    .bit-cell.rx-err { border-color: var(--err); background: rgba(239,68,68,0.18); }
    .bit-cell.rx-err .b-val { color: var(--err); }
    .bit-cell.current { box-shadow: 0 0 0 2px #f8fafc; transform: translateY(-2px); }

    .decode-flow { display: grid; grid-template-columns: 1.2fr auto 1fr auto 1fr; align-items: center; gap: 10px; background: #05080f; border: 1px solid var(--border); border-radius: 10px; padding: 10px 14px; }
    @media (max-width: 640px) { .decode-flow { grid-template-columns: 1fr; text-align: center; gap: 6px; } .flow-arrow { transform: rotate(90deg); } }
    .flow-box .f-title { font-size: 0.68rem; text-transform: uppercase; color: var(--muted); letter-spacing: 0.5px; }
    .flow-box .f-val { font-family: monospace; font-size: 1.1rem; font-weight: 800; color: var(--text); margin-top: 2px; }
    .flow-char { font-family: monospace; font-size: 1.75rem; font-weight: 900; color: var(--accent); background: var(--card); border: 1px solid var(--accent); border-radius: 10px; padding: 4px 14px; min-width: 68px; text-align: center; }
    .flow-arrow { color: var(--muted); font-size: 1.2rem; font-weight: 700; text-align: center; }

    canvas#scopeCanvas { width: 100%; height: 112px; background: #05080f; border: 1px solid var(--border); border-radius: 8px; display: block; margin-bottom: 8px; }
    .rssi-track { background: var(--card-alt); height: 11px; border-radius: 6px; overflow: hidden; border: 1px solid var(--border); margin: 6px 0; }
    .rssi-bar { height: 100%; width: 0%; background: var(--ok); transition: width 0.15s, background 0.2s; }
    .sub-metrics { display: flex; justify-content: space-between; font-size: 0.76rem; color: var(--muted); font-family: monospace; flex-wrap: wrap; gap: 6px; }

    input[type="text"] { width: 100%; padding: 10px 12px; border-radius: 8px; border: 1px solid var(--border); background: var(--card-alt); color: white; font-size: 0.94rem; outline: none; }
    input[type="text"]:focus { border-color: var(--accent); }
    .input-row { position: relative; margin-bottom: 8px; }
    .char-cnt { position: absolute; right: 10px; top: 50%; transform: translateY(-50%); font-size: 0.72rem; color: var(--muted); font-family: monospace; pointer-events: none; }

    .presets { display: flex; gap: 6px; flex-wrap: wrap; margin-bottom: 10px; }
    .chip { background: var(--card-alt); border: 1px solid var(--border); color: var(--muted); padding: 4px 9px; border-radius: 6px; font-size: 0.74rem; cursor: pointer; user-select: none; }
    .chip:hover { border-color: var(--accent); color: var(--text); }
    .chip.active { border-color: var(--accent); color: var(--accent); background: rgba(56,189,248,0.1); }

    .btn-group { display: grid; grid-template-columns: 1.3fr 1fr 1fr; gap: 8px; }
    @media (max-width: 560px) { .btn-group { grid-template-columns: 1fr; } }
    .btn-row-2 { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin-top: 8px; }
    button { border: none; padding: 9px 12px; border-radius: 8px; font-weight: 700; cursor: pointer; font-size: 0.82rem; transition: transform 0.1s; display: flex; align-items: center; justify-content: center; gap: 6px; }
    button:active { transform: scale(0.98); }

    .btn-primary { background: var(--accent); color: #070b14; }
    .btn-loop { background: #1e293b; color: var(--text); border: 1px solid var(--border); }
    .btn-loop.active { background: var(--warn); color: #070b14; border-color: var(--warn); }
    .btn-smart { background: #1e293b; color: var(--text); border: 1px solid var(--border); }
    .btn-smart.active { background: var(--purple); color: white; border-color: var(--purple); }
    .btn-stop { background: rgba(239,68,68,0.14); color: var(--err); border: 1px solid var(--err); }
    .btn-stop.active { background: var(--err); color: white; animation: blink 1s infinite; }
    .btn-util { background: var(--card-alt); color: var(--text); border: 1px solid var(--border); font-weight: 600; padding: 7px 11px; font-size: 0.78rem; }
    .btn-util:hover { border-color: var(--accent); }
    .btn-util.active { border-color: var(--warn); color: var(--warn); }

    .slider-wrap { display: flex; align-items: center; gap: 10px; margin: 8px 0; }
    input[type="range"] { flex: 1; accent-color: var(--accent); cursor: pointer; }
    .baud-badge { background: var(--card-alt); border: 1px solid var(--accent); color: var(--accent); padding: 4px 10px; border-radius: 6px; font-family: monospace; font-weight: 700; font-size: 0.85rem; min-width: 120px; text-align: center; }

    .terminal { background: #05080f; font-family: monospace; padding: 12px; border-radius: 8px; min-height: 58px; max-height: 115px; overflow-y: auto; word-break: break-all; border: 1px solid var(--border); color: var(--ok); font-size: 1.05rem; letter-spacing: 0.5px; }
    .table-box { overflow-x: auto; max-height: 290px; overflow-y: auto; border: 1px solid var(--border); border-radius: 8px; background: #05080f; }
    table { width: 100%; border-collapse: collapse; font-family: monospace; font-size: 0.82rem; text-align: left; }
    th { background: var(--card-alt); color: var(--muted); padding: 9px 10px; position: sticky; top: 0; border-bottom: 1px solid var(--border); font-size: 0.74rem; text-transform: uppercase; }
    td { padding: 7px 10px; border-bottom: 1px solid #131b2e; }
    tr.row-err { background: rgba(239,68,68,0.12); }

    .b-st { color: #38bdf8; } .b-dt { color: #f8fafc; font-weight: 700; letter-spacing: 1px; }
    .b-pa { color: #fbbf24; } .b-sp { color: #c084fc; }
    .tag-ok { color: var(--ok); font-weight: 700; } .tag-err { color: var(--err); font-weight: 700; }

    #toast { position: fixed; bottom: 16px; right: 16px; background: #1e293b; color: white; border: 1px solid var(--accent); padding: 10px 16px; border-radius: 10px; font-size: 0.84rem; font-weight: 600; opacity: 0; pointer-events: none; transition: opacity 0.25s; z-index: 99; max-width: 340px; }
    #toast.show { opacity: 1; }
  </style>
</head>
<body>
<div class="container">

  <div class="topbar">
    <div class="brand">
      <h1>📡 Link Óptico a Laser (FSO v2.1)</h1>
      <p>OOK 8-E-1 • Dual-Core FreeRTOS • Decodificador Bit a Bit • Smart City</p>
    </div>
    <div class="top-right">
      <span class="uptime-pill" id="uptimePill">⏱ 00:00</span>
      <div id="linkPill" class="status-pill st-ok"><div class="dot"></div><span id="linkStatusText">LINK ÓPTICO ATIVO</span></div>
    </div>
  </div>

  <div class="kpi-grid">
    <div class="kpi"><div class="kpi-label">Modulação</div><div class="kpi-val" id="kpiBaud" style="color:var(--accent)">50 bps</div><div class="kpi-sub" id="kpiBitMs">20.0 ms/bit</div></div>
    <div class="kpi"><div class="kpi-label">Quadros RX / TX</div><div class="kpi-val" id="kpiTotal">0</div><div class="kpi-sub" id="kpiTx">TX: 0 bytes</div></div>
    <div class="kpi"><div class="kpi-label">Falhas Detectadas</div><div class="kpi-val" id="kpiErr" style="color:var(--err)">0</div><div class="kpi-sub" id="kpiErrDetail">Par: 0 | Stop: 0</div></div>
    <div class="kpi"><div class="kpi-label">Integridade / BER</div><div class="kpi-val" id="kpiHealth" style="color:var(--ok)">100%</div><div class="kpi-sub" id="kpiBert">BERT: Inativo</div></div>
  </div>

  <div class="card">
    <div class="card-header">
      <h2>🔬 Visualizador Bit a Bit em Tempo Real (8-E-1 • Ordem LSB → MSB)</h2>
      <div style="display:flex; gap:8px; align-items:center; flex-wrap:wrap;">
        <span id="livePhaseBadge" class="live-badge">AGUARDANDO START (0)</span>
        <button id="btnDemoSlow" class="btn-util" onclick="toggleDemoSlow()">🐢 Demo 1 bps</button>
      </div>
    </div>
    <div class="bit-strip">
      <div class="bit-cell" id="bcStart"><span class="b-top">START</span><span class="b-val">-</span><span class="b-lbl">0</span></div>
      <div class="bit-cell" id="bc7"><span class="b-top">128</span><span class="b-val">?</span><span class="b-lbl">b7</span></div>
      <div class="bit-cell" id="bc6"><span class="b-top">64</span><span class="b-val">?</span><span class="b-lbl">b6</span></div>
      <div class="bit-cell" id="bc5"><span class="b-top">32</span><span class="b-val">?</span><span class="b-lbl">b5</span></div>
      <div class="bit-cell" id="bc4"><span class="b-top">16</span><span class="b-val">?</span><span class="b-lbl">b4</span></div>
      <div class="bit-cell" id="bc3"><span class="b-top">8</span><span class="b-val">?</span><span class="b-lbl">b3</span></div>
      <div class="bit-cell" id="bc2"><span class="b-top">4</span><span class="b-val">?</span><span class="b-lbl">b2</span></div>
      <div class="bit-cell" id="bc1"><span class="b-top">2</span><span class="b-val">?</span><span class="b-lbl">b1</span></div>
      <div class="bit-cell" id="bc0"><span class="b-top">1</span><span class="b-val">?</span><span class="b-lbl">b0</span></div>
      <div class="bit-cell" id="bcPar"><span class="b-top">PAR</span><span class="b-val">?</span><span class="b-lbl">Par</span></div>
      <div class="bit-cell" id="bcStop"><span class="b-top">STOP</span><span class="b-val">?</span><span class="b-lbl">1</span></div>
    </div>
    <div class="decode-flow">
      <div class="flow-box"><div class="f-title">Binário Montado (b7..b0)</div><div class="f-val" id="flowBin">????????</div></div>
      <div class="flow-arrow">➜</div>
      <div class="flow-box"><div class="f-title">Decimal / Hexadecimal</div><div class="f-val" id="flowDec">0 (0x00)</div></div>
      <div class="flow-arrow">➜</div>
      <div class="flow-box" style="display:flex; align-items:center; justify-content:space-between; gap:10px;">
        <div><div class="f-title">Interpretação Atual</div><div style="font-size:0.74rem; color:var(--muted);" id="flowNote">Portadora ON</div></div>
        <div class="flow-char" id="flowChar">?</div>
      </div>
    </div>
  </div>

  <div class="grid-2">
    <div class="card" style="margin-bottom:0">
      <div class="card-header"><h2>Osciloscópio TIL78 (D34)</h2><span id="rssiPct" style="font-family:monospace; font-weight:bold; color:var(--ok)">0%</span></div>
      <canvas id="scopeCanvas" width="380" height="112"></canvas>
      <div class="rssi-track"><div class="rssi-bar" id="rssiBar"></div></div>
      <div class="sub-metrics">
        <span>ADC: <strong id="adcVal">0</strong></span><span>Piso: <strong id="floorVal">150</strong></span>
        <span>Pico: <strong id="peakVal">3000</strong></span><span>Corte: <strong id="threshVal">1500</strong></span>
      </div>
      <div class="slider-wrap" style="margin-top:8px;">
        <span style="font-size:0.74rem; color:var(--muted);">Corte:</span>
        <input type="range" id="threshSlider" min="100" max="3900" step="20" value="1500" oninput="threshVal.innerText=this.value" onchange="fetch('/setThreshold?val='+this.value)">
      </div>
      <div class="btn-row-2">
        <button class="btn-util" onclick="calibrate()">🎯 Auto-Calibrar (2 Pontos)</button>
        <button id="btnAlign" class="btn-util" onclick="fetch('/toggleAlign')">📐 Alinhar no LCD</button>
      </div>
    </div>

    <div class="card" style="margin-bottom:0; display:flex; flex-direction:column; justify-content:space-between;">
      <div>
        <div class="card-header"><h2>Velocidade e Diagnóstico</h2><span id="txStateBadge" style="font-size:0.74rem; font-family:monospace; color:var(--muted)">IDLE</span></div>
        <div class="slider-wrap">
          <input type="range" id="speedSlider" min="1" max="11" value="6" oninput="previewSpeed(this.value)" onchange="fetch('/setSpeed?lvl='+this.value)">
          <span class="baud-badge" id="speedBadge">Nv.6 • 50 bps</span>
        </div>
        <div class="presets" style="margin-top:6px;">
          <span class="chip" onclick="quickSpeed(1)">1 bps (Demo)</span>
          <span class="chip" onclick="quickSpeed(2)">2 bps (Lento)</span>
          <span class="chip" onclick="quickSpeed(4)">10 bps</span>
          <span class="chip" onclick="quickSpeed(6)">50 bps (Padrão)</span>
          <span class="chip" onclick="quickSpeed(9)">500 bps</span>
          <span class="chip" onclick="quickSpeed(11)">2 kbps</span>
        </div>
      </div>
      <div>
        <div class="card-header" style="margin-top:8px; margin-bottom:6px;"><h2>Intervalo Automático & Stress</h2></div>
        <div class="presets" id="intervalChips">
          <span class="chip" data-ms="500" onclick="setLoopInt(500)">0.5 s</span>
          <span class="chip active" data-ms="1500" onclick="setLoopInt(1500)">1.5 s</span>
          <span class="chip" data-ms="3000" onclick="setLoopInt(3000)">3.0 s</span>
        </div>
        <div class="btn-row-2">
          <button id="btnSmart" class="btn-smart" onclick="fetch('/toggleSmartCity')">🏙️ Telemetria Auto</button>
          <button class="btn-util" onclick="fetch('/startBert').then(()=>showToast('Teste BERT (40x 0x55) iniciado!'))">🧪 Teste BER (0x55)</button>
        </div>
      </div>
    </div>
  </div>

  <div class="card" style="margin-top:12px;">
    <div class="card-header"><h2>Transmissor Óptico e Simulação de Obstrução</h2><span style="font-size:0.74rem; color:var(--muted);">Acentos convertidos para ASCII</span></div>
    <div class="input-row">
      <input type="text" id="msgInput" placeholder="Digite a mensagem para enviar pelo feixe laser..." maxlength="80" value="SMART CITY FSO 2026" oninput="updateCharCnt()">
      <span class="char-cnt" id="charCnt">19/80</span>
    </div>
    <div class="presets">
      <span class="chip" onclick="setPreset('FSO')">FSO (Rápido p/ Demo)</span>
      <span class="chip" onclick="setPreset('SMART CITY FSO 2026')">SMART CITY FSO 2026</span>
      <span class="chip" onclick="setPreset('TELEMETRIA TORRE A->B: OK')">Telemetria Torre</span>
      <span class="chip" onclick="setPreset('01010101 AA BB CC')">Padrão Binário</span>
    </div>
    <div class="btn-group">
      <button class="btn-primary" onclick="sendMsg()">🚀 Enviar Mensagem</button>
      <button id="btnLoop" class="btn-loop" onclick="toggleLoop()">🔁 Loop Texto: OFF</button>
      <button id="btnStop" class="btn-stop" onclick="fetch('/toggleBlock')">🛑 Interromper Feixe</button>
    </div>
  </div>

  <div class="card">
    <div class="card-header">
      <h2>Mensagem Decodificada (RX)</h2>
      <div style="display:flex; gap:6px;">
        <button class="btn-util" onclick="exportCsv()">📥 Exportar CSV</button>
        <button class="btn-util" onclick="fetch('/clear').then(()=>showToast('Histórico limpo.'))">🧹 Limpar Tudo</button>
      </div>
    </div>
    <div class="terminal" id="rxTerminal"></div>
  </div>

  <div class="card">
    <div class="card-header"><h2>Inspetor de Quadros 8-E-1 ([Start] b7..b0 [Paridade] [Stop])</h2><span style="font-size:0.74rem; color:var(--muted);">Últimos 15 bytes</span></div>
    <div class="table-box">
      <table>
        <thead><tr><th>#</th><th>Char</th><th>ASCII / Hex</th><th>Quadro Óptico (11 bits)</th><th>Diagnóstico</th></tr></thead>
        <tbody id="framesBody"><tr><td colspan="5" style="text-align:center; color:var(--muted); padding:16px;">Aguardando transmissão óptica...</td></tr></tbody>
      </table>
    </div>
  </div>

</div>
<div id="toast"></div>

<script>
  const speeds = [0, 1, 2, 5, 10, 25, 50, 100, 250, 500, 1000, 2000];
  let lastFrames = [], currentSpeedLvl = 6;
  const $ = id => document.getElementById(id);

  function showToast(msg) {
    const t = $('toast');
    t.innerText = msg; t.classList.add('show');
    clearTimeout(window._tt);
    window._tt = setTimeout(() => t.classList.remove('show'), 3200);
  }

  const toAscii = s => s.normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^\x20-\x7E]/g, '?');
  const updateCharCnt = () => { $('charCnt').innerText = `${$('msgInput').value.length}/80`; };
  const setPreset = txt => { $('msgInput').value = txt; updateCharCnt(); };
  const previewSpeed = lvl => { $('speedBadge').innerText = `Nv.${lvl} • ${speeds[lvl]} bps`; };

  function quickSpeed(lvl) { $('speedSlider').value = lvl; previewSpeed(lvl); fetch(`/setSpeed?lvl=${lvl}`); }

  function toggleDemoSlow() {
    if (currentSpeedLvl === 1) { quickSpeed(6); showToast('Velocidade restaurada para 50 bps.'); }
    else { quickSpeed(1); showToast('Modo Demo 1 bps ativado! Envie "FSO" para observar bit a bit.'); }
  }

  function setLoopInt(ms) {
    fetch(`/setLoopInterval?ms=${ms}`);
    document.querySelectorAll('#intervalChips .chip').forEach(c => c.classList.toggle('active', Number(c.dataset.ms) === ms));
  }

  function sendMsg() {
    const raw = $('msgInput').value;
    if (!raw) return;
    fetch(`/send?msg=${encodeURIComponent(toAscii(raw))}`).then(r => { if (!r.ok) showToast('Feixe interrompido: religue antes de enviar.'); });
  }

  function toggleLoop() {
    fetch(`/toggleLoop?msg=${encodeURIComponent(toAscii($('msgInput').value || 'SMART CITY FSO'))}`);
  }

  function calibrate() {
    showToast('Calibrando piso ambiente e pico do laser...');
    fetch('/calibrate').then(r => r.json()).then(c => showToast(c.msg)).catch(() => showToast('Erro ao calibrar.'));
  }

  function exportCsv() {
    if (!lastFrames.length) return showToast('Nenhum quadro para exportar.');
    const rows = lastFrames.map(f => `${f.id},"${f.ch.replace(/"/g,'""')}",${f.dec},0x${f.hex},'${f.bits},${f.par},${f.stop},${f.st===0?'OK':(f.st===1?'ERRO_PARIDADE':'ERRO_STOP')}`);
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob(['ID,Char,Dec,Hex,Bits,Paridade,Stop,Status\n' + rows.join('\n')], { type: 'text/csv;charset=utf-8;' }));
    a.download = `fso_frames_${Date.now()}.csv`; a.click();
  }

  function updateLiveDecoder(lv) {
    const phNames = ['AGUARDANDO START (0)', 'DETECTANDO START BIT...', `LENDO DADOS (${lv.bits}/8)`, 'LENDO PARIDADE PAR...', 'LENDO STOP BIT (1)...',
      lv.st === 0 ? 'QUADRO CONCLUÍDO ✔' : (lv.st === 1 ? 'ERRO DE PARIDADE ✖' : 'FALHA STOP / BLOQUEIO ✖')];
    const badge = $('livePhaseBadge');
    badge.innerText = phNames[lv.ph] || 'IDLE';
    badge.className = 'live-badge' + (lv.ph >= 1 && lv.ph <= 4 ? ' active' : (lv.ph === 5 ? (lv.st === 0 ? ' ok' : ' err') : ''));

    const hasStarted = lv.ph >= 1;
    $('bcStart').querySelector('.b-val').innerText = hasStarted ? '0' : '-';
    $('bcStart').className = 'bit-cell' + (hasStarted ? ' rx-0' : '') + (lv.ph === 1 ? ' current' : '');

    let binStr = '';
    for (let i = 7; i >= 0; i--) {
      const cell = $(`bc${i}`), known = (lv.ph >= 2) && (i < lv.bits), isCur = (lv.ph === 2 && i === lv.bits);
      if (known) {
        const bit = (lv.byte >> i) & 1; binStr += bit;
        cell.querySelector('.b-val').innerText = bit;
        cell.className = 'bit-cell ' + (bit ? 'rx-1' : 'rx-0');
      } else {
        binStr += '?';
        cell.querySelector('.b-val').innerText = '?';
        cell.className = 'bit-cell' + (isCur ? ' current' : '');
      }
    }

    const cPar = $('bcPar');
    cPar.querySelector('.b-val').innerText = lv.par >= 0 ? lv.par : '?';
    cPar.className = 'bit-cell ' + (lv.par >= 0 ? (lv.ph === 5 && lv.st === 1 ? 'rx-err' : 'rx-par') : (lv.ph === 3 ? 'current' : ''));

    const cStop = $('bcStop');
    cStop.querySelector('.b-val').innerText = lv.stop >= 0 ? lv.stop : '?';
    cStop.className = 'bit-cell ' + (lv.stop >= 0 ? (lv.stop === 1 ? 'rx-stop' : 'rx-err') : (lv.ph === 4 ? 'current' : ''));

    const hex = lv.byte.toString(16).toUpperCase().padStart(2, '0');
    $('flowBin').innerText = hasStarted ? binStr : '????????';
    $('flowDec').innerText = `${lv.byte} (0x${hex})`;

    const chBox = $('flowChar'), note = $('flowNote');
    if (!hasStarted || lv.bits === 0) {
      chBox.innerText = '?'; chBox.style.borderColor = 'var(--border)'; chBox.style.color = 'var(--muted)';
      note.innerText = `Sinal óptico: ${lv.sig ? '1 (Laser ON)' : '0 (Laser OFF)'}`;
    } else {
      const ch = (lv.byte >= 32 && lv.byte <= 126) ? String.fromCharCode(lv.byte) : '·';
      chBox.innerText = ch === ' ' ? '␣' : ch;
      if (lv.ph === 5 && lv.st !== 0) {
        chBox.style.borderColor = chBox.style.color = 'var(--err)';
        note.innerText = lv.st === 1 ? 'Paridade inválida!' : 'Stop bit falhou!';
      } else if (lv.bits < 8) {
        chBox.style.borderColor = chBox.style.color = 'var(--warn)';
        note.innerText = `Montando bits... (${lv.bits}/8 recebidos)`;
      } else {
        chBox.style.borderColor = chBox.style.color = 'var(--ok)';
        note.innerText = lv.byte < 32 ? `Controle (0x${hex})` : `ASCII '${ch}' decodificado!`;
      }
    }
  }

  function drawScope(samples, floor, peak, thresh) {
    const cvs = $('scopeCanvas'); if (!cvs) return;
    const ctx = cvs.getContext('2d'), w = cvs.width, h = cvs.height;
    ctx.clearRect(0, 0, w, h);
    ctx.strokeStyle = '#141e33'; ctx.lineWidth = 1;
    for (let y = 1; y < 4; y++) { ctx.beginPath(); ctx.moveTo(0, (h/4)*y); ctx.lineTo(w, (h/4)*y); ctx.stroke(); }

    const yOf = v => h - 8 - (Math.max(0, Math.min(4095, v)) / 4095) * (h - 16);
    const refLine = (v, col) => { ctx.strokeStyle = col; ctx.beginPath(); ctx.moveTo(0, yOf(v)); ctx.lineTo(w, yOf(v)); ctx.stroke(); };

    ctx.setLineDash([4, 4]);
    refLine(floor, 'rgba(239,68,68,0.55)');
    refLine(peak, 'rgba(16,185,129,0.55)');
    refLine(thresh, '#f59e0b');
    ctx.setLineDash([]);

    if (samples && samples.length > 1) {
      const step = w / (samples.length - 1);
      ctx.fillStyle = 'rgba(56,189,248,0.12)';
      ctx.beginPath(); ctx.moveTo(0, h);
      samples.forEach((v, i) => ctx.lineTo(i * step, yOf(v)));
      ctx.lineTo(w, h); ctx.closePath(); ctx.fill();

      ctx.strokeStyle = '#38bdf8'; ctx.lineWidth = 2; ctx.beginPath();
      samples.forEach((v, i) => i === 0 ? ctx.moveTo(0, yOf(v)) : ctx.lineTo(i * step, yOf(v)));
      ctx.stroke();
    }
    ctx.fillStyle = '#64748b'; ctx.font = '10px monospace';
    ctx.fillText('4095', 4, 11); ctx.fillText('0', 4, h - 4);
  }

  async function pollStatus() {
    const ctrl = new AbortController(), timer = setTimeout(() => ctrl.abort(), 1500);
    try {
      const d = await (await fetch('/status', { signal: ctrl.signal })).json();
      currentSpeedLvl = d.speedLvl;

      $('uptimePill').innerText = `⏱ ${String(Math.floor(d.uptime/60)).padStart(2,'0')}:${String(d.uptime%60).padStart(2,'0')}`;
      const pill = $('linkPill'), stTxt = $('linkStatusText');
      if (d.forceCut) { pill.className = 'status-pill st-err'; stTxt.innerText = '🛑 FEIXE INTERROMPIDO'; }
      else if (d.obstructed) { pill.className = 'status-pill st-err'; stTxt.innerText = '⚠️ FEIXE OBSTRUÍDO'; }
      else if (d.alignMode) { pill.className = 'status-pill st-warn'; stTxt.innerText = '📐 MODO ALINHAMENTO'; }
      else { pill.className = 'status-pill st-ok'; stTxt.innerText = 'LINK ÓPTICO ATIVO'; }

      const bps = speeds[d.speedLvl], errs = d.parErr + d.stopErr;
      const health = d.total > 0 ? Math.round(((d.total - errs) / d.total) * 100) : 100;
      $('kpiBaud').innerText = `${bps} bps`;
      $('kpiBitMs').innerText = `${(1000/bps).toFixed(bps<=2?0:(bps>=500?2:1))} ms/bit`;
      $('kpiTotal').innerText = d.total;
      $('kpiTx').innerText = `TX: ${d.txTotal} bytes`;
      $('kpiErr').innerText = errs;
      $('kpiErrDetail').innerText = `Par: ${d.parErr} | Stop: ${d.stopErr}`;
      $('kpiHealth').innerText = `${health}%`;
      $('kpiHealth').style.color = health >= 90 ? 'var(--ok)' : (health >= 60 ? 'var(--warn)' : 'var(--err)');
      $('kpiBert').innerText = d.bertBytes > 0 ? `BERT: ${d.bertBytes}/40 | BER ${((d.bertBitErr/(d.bertBytes*8))*100).toFixed(2)}%` : (d.bertActive ? 'BERT: Transmitindo...' : 'BERT: Inativo');

      $('adcVal').innerText = d.adc; $('floorVal').innerText = d.floor; $('peakVal').innerText = d.peak;
      $('rssiPct').innerText = `${d.rssi}%`;
      $('rssiBar').style.width = `${d.rssi}%`;
      $('rssiBar').style.background = d.rssi > 55 ? 'var(--ok)' : (d.rssi > 25 ? 'var(--warn)' : 'var(--err)');

      if (document.activeElement !== $('threshSlider')) { $('threshSlider').value = d.threshold; $('threshVal').innerText = d.threshold; }
      if (document.activeElement !== $('speedSlider')) { $('speedSlider').value = d.speedLvl; previewSpeed(d.speedLvl); }

      $('btnDemoSlow').className = d.speedLvl === 1 ? 'btn-util active' : 'btn-util';
      $('btnDemoSlow').innerText = d.speedLvl === 1 ? '⚡ Voltar 50 bps' : '🐢 Demo 1 bps';

      updateLiveDecoder(d.live);
      drawScope(d.scope, d.floor, d.peak, d.threshold);

      $('btnLoop').className = d.loopMode ? 'btn-loop active' : 'btn-loop';
      $('btnLoop').innerText = d.loopMode ? '🔁 Loop Texto: ON' : '🔁 Loop Texto: OFF';
      $('btnSmart').className = d.smartCity ? 'btn-smart active' : 'btn-smart';
      $('btnSmart').innerText = d.smartCity ? '🏙️ Telemetria: ON' : '🏙️ Telemetria Auto';
      $('btnAlign').className = d.alignMode ? 'btn-util active' : 'btn-util';
      $('btnStop').className = d.forceCut ? 'btn-stop active' : 'btn-stop';
      $('btnStop').innerText = d.forceCut ? '▶️ Religar Feixe' : '🛑 Interromper Feixe';
      $('txStateBadge').innerText = d.forceCut ? 'LASER CORTADO' : (d.txBusy ? 'MODULANDO...' : 'IDLE (Portadora ON)');

      const term = $('rxTerminal'); term.innerText = d.rxText; term.scrollTop = term.scrollHeight;
      lastFrames = d.frames;
      $('framesBody').innerHTML = !d.frames.length
        ? '<tr><td colspan="5" style="text-align:center; color:var(--muted); padding:16px;">Aguardando transmissão óptica...</td></tr>'
        : d.frames.map(f => {
            const diag = f.st === 0 ? '<span class="tag-ok">✔ ÍNTEGRO</span>' : (f.st === 1 ? '<span class="tag-err">✖ ERRO PARIDADE</span>' : '<span class="tag-err">✖ FALHA STOP</span>');
            return `<tr${f.st ? ' class="row-err"' : ''}><td>${f.id}</td><td style="font-size:1rem;font-weight:bold;color:${f.st?'var(--err)':'var(--accent)'}">'${f.ch}'</td><td>${f.dec} <span style="color:var(--muted)">(0x${f.hex})</span></td><td><span class="b-st">[0]</span> <span class="b-dt">${f.bits}</span> <span class="b-pa">[${f.par}]</span> <span class="b-sp">[${f.stop}]</span></td><td>${diag}</td></tr>`;
          }).join('');
    } catch (_) {}
    finally { clearTimeout(timer); setTimeout(pollStatus, 140); }
  }

  updateCharCnt();
  pollStatus();
</script>
</body>
</html>
)rawliteral";

// ==========================================
// SERVIDOR HTTP E API JSON
// ==========================================
static void appendJsonEscaped(String &dst, const char *src) {
  for (size_t i = 0; src[i] != '\0'; i++) {
    char c = src[i];
    if (c == '\\') dst += "\\\\";
    else if (c == '\"') dst += "\\\"";
    else if (c == '\n') dst += "\\n";
    else if (c == '\r') dst += "\\r";
    else if (c == '\t') dst += "\\t";
    else if ((uint8_t)c >= 32) dst += c;
  }
}

static void handleRoot() {
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.sendHeader("Pragma", "no-cache");
  server.send_P(200, "text/html", INDEX_HTML);
}

static void handleStatus() {
  server.sendHeader("Cache-Control", "no-store");

  FsoSnapshot snap;
  fsoGetSnapshot(snap);
  int rssi = fsoComputeRssi(snap.adc, snap.floor, snap.peak);

  String json;
  json.reserve(2800);
  json += "{\"rxText\":\"";
  appendJsonEscaped(json, snap.rxText);
  json += "\",";

  char headBuf[540];
  snprintf(
    headBuf, sizeof(headBuf),
    "\"uptime\":%lu,\"adc\":%u,\"floor\":%u,\"peak\":%u,\"threshold\":%u,\"rssi\":%d,"
    "\"obstructed\":%s,\"forceCut\":%s,\"loopMode\":%s,\"smartCity\":%s,\"alignMode\":%s,"
    "\"txBusy\":%s,\"speedLvl\":%u,\"total\":%lu,\"txTotal\":%lu,\"parErr\":%lu,"
    "\"stopErr\":%lu,\"bertActive\":%s,\"bertBytes\":%lu,\"bertBitErr\":%lu,"
    "\"live\":{\"ph\":%u,\"bits\":%u,\"byte\":%u,\"par\":%d,\"stop\":%d,\"st\":%u,\"sig\":%u},\"scope\":[",
    (unsigned long)(millis() / 1000),
    snap.adc, snap.floor, snap.peak, snap.threshold, rssi,
    snap.obstructed ? "true" : "false",
    snap.forceCut ? "true" : "false",
    snap.loopMode ? "true" : "false",
    snap.smartCity ? "true" : "false",
    snap.alignMode ? "true" : "false",
    snap.txBusy ? "true" : "false",
    snap.speedLvl,
    (unsigned long)snap.totalFrames,
    (unsigned long)snap.txTotalBytes,
    (unsigned long)snap.parityErrors,
    (unsigned long)snap.stopErrors,
    snap.bertActive ? "true" : "false",
    (unsigned long)snap.bertBytes,
    (unsigned long)snap.bertBitErrors,
    snap.live.phase, snap.live.bitsCount, snap.live.byteSoFar,
    (int)snap.live.parityBit, (int)snap.live.stopBit,
    snap.live.frameStatus, snap.live.opticalBit
  );
  json += headBuf;

  char numBuf[12];
  for (uint8_t i = 0; i < SCOPE_LEN; i++) {
    snprintf(numBuf, sizeof(numBuf), i ? ",%u" : "%u", snap.scope[i]);
    json += numBuf;
  }
  json += "],\"frames\":[";

  for (uint8_t i = 0; i < snap.frameCount; i++) {
    const FrameRecord &f = snap.frames[i];
    char chArr[2] = {f.ch, '\0'};
    if (i > 0) json += ",";
    snprintf(numBuf, sizeof(numBuf), "%lu", (unsigned long)f.id);
    json += "{\"id\":";
    json += numBuf;
    json += ",\"ch\":\"";
    appendJsonEscaped(json, chArr);

    char fTail[96];
    snprintf(
      fTail, sizeof(fTail),
      "\",\"dec\":%u,\"hex\":\"%02X\",\"bits\":\"%s\",\"par\":%u,\"stop\":%u,\"st\":%u}",
      f.rawByte, f.rawByte, f.bits, f.parityBit, f.stopBit, f.status
    );
    json += fTail;
  }
  json += "]}";

  server.send(200, "application/json", json);
}

static void handleCalibrate() {
  CalResult c = fsoRunCalibrationBlocking();
  char resp[190];
  snprintf(
    resp, sizeof(resp),
    "{\"ok\":%s,\"floor\":%u,\"peak\":%u,\"threshold\":%u,\"msg\":\"%s (Piso:%u Pico:%u Corte:%u)\"}",
    c.ok ? "true" : "false", c.floor, c.peak, c.threshold,
    c.ok ? "Calibrado!" : "Contraste baixo, alinhe o laser",
    c.floor, c.peak, c.threshold
  );
  server.send(200, "application/json", resp);
}

void webInit() {
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  WiFi.softAP(AP_SSID, AP_PASS);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/calibrate", HTTP_GET, handleCalibrate);

  server.on("/setSpeed", HTTP_GET, []() {
    if (server.hasArg("lvl")) fsoSetSpeed(server.arg("lvl").toInt());
    server.send(200, "text/plain", "OK");
  });

  server.on("/setThreshold", HTTP_GET, []() {
    if (server.hasArg("val")) fsoSetThreshold(server.arg("val").toInt());
    server.send(200, "text/plain", "OK");
  });

  server.on("/setLoopInterval", HTTP_GET, []() {
    if (server.hasArg("ms")) fsoSetLoopInterval(server.arg("ms").toInt());
    server.send(200, "text/plain", "OK");
  });

  server.on("/send", HTTP_GET, []() {
    if (fsoIsBeamCut()) {
      server.send(409, "text/plain", "BLOCKED");
      return;
    }
    if (server.hasArg("msg")) {
      String msg = server.arg("msg");
      fsoEnqueueText(msg.c_str(), msg.length());
    }
    server.send(200, "text/plain", "OK");
  });

  server.on("/toggleLoop", HTTP_GET, []() {
    String msg = server.hasArg("msg") ? server.arg("msg") : "";
    fsoToggleLoop(msg.c_str());
    server.send(200, "text/plain", "OK");
  });

  server.on("/toggleSmartCity", HTTP_GET, []() { fsoToggleSmartCity(); server.send(200, "text/plain", "OK"); });
  server.on("/toggleBlock", HTTP_GET, []()     { fsoToggleBlock();     server.send(200, "text/plain", "OK"); });
  server.on("/toggleAlign", HTTP_GET, []()     { fsoToggleAlign();     server.send(200, "text/plain", "OK"); });
  server.on("/startBert", HTTP_GET, []()       { fsoStartBert();       server.send(200, "text/plain", "OK"); });
  server.on("/clear", HTTP_GET, []()           { fsoClearStats();      server.send(200, "text/plain", "OK"); });

  server.begin();
}

void webHandleClient() {
  server.handleClient();
}