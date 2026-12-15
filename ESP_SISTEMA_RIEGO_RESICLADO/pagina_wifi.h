// Pagina web del portal (se guarda en la flash con PROGMEM).
// Va en un archivo aparte para que el preprocesador de Arduino
// no confunda el JavaScript con C++.
#pragma once
#include <Arduino.h>

const char PAGINA[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Riego · Wi-Fi</title>
<style>
:root{--bg:#0f1418;--card:#172027;--line:#25313b;--ink:#e8eef3;--mut:#8fa1b0;--ok:#2fbf71;--err:#ff6b5e;--warn:#f2b84b;--acc:#3d8bfd}
*{box-sizing:border-box}
[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:1180px;margin:0 auto;padding:16px}
.grid{display:grid;grid-template-columns:1fr;gap:0 18px;align-items:start}
@media(min-width:900px){.grid{grid-template-columns:minmax(0,3fr) minmax(0,2fr)}}
.col{min-width:0}
#rayita{display:block;width:40px;height:6px;margin:26px auto 10px;border-radius:3px;background:#25313b;cursor:pointer;border:0;padding:0;min-height:0}
#rayita:hover{background:#3a4753}
.simtag{display:inline-block;margin-left:8px;padding:2px 10px;border-radius:999px;background:var(--warn);color:#2b1d00;font-size:13px;font-weight:700;vertical-align:middle}
select{width:100%;font:inherit;padding:11px 12px;margin:6px 0;border-radius:10px;border:1px solid var(--line);background:#0f1418;color:var(--ink)}
h1{font-size:24px;margin:6px 0 14px}
h2{font-size:17px;margin:0 0 10px}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px;margin-bottom:14px}
button,.btn{font:inherit;font-weight:600;border:0;border-radius:10px;padding:11px 16px;min-height:44px;background:var(--acc);color:#fff;cursor:pointer;text-decoration:none;display:inline-block;text-align:center}
button:disabled{opacity:.5}
.sec{background:#2a3642}
.peligro{background:#6b2b2b}
input{width:100%;font-size:16px;padding:11px 12px;margin:6px 0;border-radius:10px;border:1px solid var(--line);background:#0f1418;color:var(--ink)}
input[type=checkbox]{width:auto;margin:0 6px 0 0}
.pill{display:inline-block;padding:6px 12px;border-radius:999px;font-weight:700;background:#2a3642}
.pill.ok{background:var(--ok);color:#06210f}
.pill.err{background:var(--err);color:#2b0703}
.pill.wait{background:var(--warn);color:#2b1d00}
.mut{color:var(--mut);font-size:14px;margin:8px 0}
.fila{display:flex;flex-wrap:wrap;gap:8px;margin-top:8px}
.red{display:flex;align-items:center;gap:10px;padding:12px 8px;border-bottom:1px solid var(--line);cursor:pointer}
.red:last-child{border-bottom:0}
.red .nom{flex:1;overflow-wrap:anywhere}
.barras{display:inline-flex;align-items:flex-end;gap:2px;height:16px}
.barras i{display:block;width:4px;background:#3a4753;border-radius:1px}
.barras i.on{background:var(--ok)}
.form{padding:8px 8px 14px;border-bottom:1px solid var(--line)}
.hum{display:flex;align-items:baseline;gap:10px}
.hum .num{font-size:56px;font-weight:800;line-height:1}
.barra{position:relative;height:14px;border-radius:7px;background:#2a3642;margin:12px 0 4px;overflow:hidden}
.barra i{position:absolute;left:0;top:0;bottom:0;background:#3d8bfd;border-radius:7px}
.barra b{position:absolute;top:-2px;bottom:-2px;width:3px;background:var(--warn)}
#regar{flex:1}
.sw{display:flex;align-items:center;gap:8px;margin:12px 0 0;font-weight:600}
.sw input{width:22px;height:22px}
label.campo{display:block;margin-top:10px;font-size:14px;color:var(--mut)}
.stats{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-bottom:10px}
.stats div{background:#0f1418;border-radius:10px;padding:10px}
.stats b{display:block;font-size:20px}
.tabla{overflow-x:auto}
table{width:100%;border-collapse:collapse;font-size:14px}
th,td{text-align:left;padding:7px 6px;border-bottom:1px solid var(--line);white-space:nowrap}
th{color:var(--mut);font-weight:600}
td.n{text-align:right}
.aviso{font-size:14px;color:var(--warn);margin:12px 0 0}
details{margin-top:12px}
summary{cursor:pointer;color:var(--mut)}
</style>
</head>
<body>
<main>
<h1><span id="titulo">Sistema de riego</span><span id="simTag" class="simtag" hidden>SIMULACIÓN</span></h1>
<p class="mut" id="equipo"></p>

<div class="grid">
<div class="col">
<section class="card">
  <h2>Riego automático</h2>
  <div class="hum"><span class="num"><span id="hum">--</span>%</span><span class="mut">humedad de la tierra</span></div>
  <div class="barra"><i id="humBar" style="width:0"></i><b id="umbralMark" style="left:35%"></b></div>
  <p id="riegoTxt" class="mut"></p>
  <div class="fila"><button id="regar">Regar ahora</button><button id="detener" class="peligro" hidden>Detener</button></div>
  <label class="sw"><input type="checkbox" id="auto">Regar solo cuando la tierra esté seca</label>
  <details>
    <summary>Ajustes y calibración</summary>
    <label class="campo">Nombre de la planta<input type="text" id="planta" maxlength="32" placeholder="Ej. Tomates"></label>
    <label class="campo">Regar cuando la humedad baje de <b id="umbralVal">35</b>%<input type="range" id="umbral" min="5" max="90" value="35"></label>
    <label class="campo">Tiempo de cada riego (segundos)<input type="number" id="duracion" min="1" max="300" inputmode="numeric"></label>
    <label class="campo">Esperar entre riegos (minutos)<input type="number" id="espera" min="1" max="1440" inputmode="numeric"></label>
    <label class="campo">Caudal de la bomba (ml por minuto)<input type="number" id="caudal" min="0" max="20000" inputmode="numeric"></label>
    <button id="guardar">Guardar ajustes</button>
    <p class="mut">Calibrar el sensor: sácalo al aire y pulsa "Seco"; luego mételo en un vaso con agua (sin mojar el circuito) y pulsa "Mojado".</p>
    <div class="fila"><button id="calSeco" class="sec">Seco</button><button id="calMojado" class="sec">Mojado</button></div>
    <p class="mut" id="calTxt"></p>
  </details>
</section>

<section class="card">
  <h2>Reporte de riegos</h2>
  <div class="stats">
    <div><span class="mut">Hoy</span><b id="hoyR">0 riegos</b><span class="mut" id="hoyD"></span></div>
    <div><span class="mut">Total</span><b id="totR">0 riegos</b><span class="mut" id="totD"></span></div>
  </div>
  <div class="tabla"><table>
    <thead><tr><th>Fecha</th><th>Tipo</th><th>Seg</th><th>Agua</th><th>Humedad</th></tr></thead>
    <tbody id="filas"><tr><td colspan="5" class="mut">Todavía no hay riegos.</td></tr></tbody>
  </table></div>
  <div class="fila"><a class="btn sec" href="/reporte.csv" download="reporte_riego.csv">Descargar reporte (CSV)</a><button id="borrarRep" class="peligro">Borrar reporte</button></div>
</section>
</div>

<div class="col">

<section class="card">
  <h2>Conexión Wi-Fi</h2>
  <span id="estado" class="pill">Cargando...</span>
  <p id="detalle" class="mut"></p>
  <div id="enlaces" class="fila"></div>
</section>

<section class="card">
  <h2>Red guardada</h2>
  <p id="guardada" class="mut">Ninguna</p>
  <button id="olvidar" class="peligro" hidden>Olvidar</button>
</section>

<section class="card">
  <h2>Redes disponibles</h2>
  <button id="buscar">Buscar redes</button>
  <p id="scanTxt" class="mut"></p>
  <div id="lista"></div>
  <details>
    <summary>Red oculta o escribir a mano</summary>
    <input id="ocSsid" placeholder="Nombre de la red" maxlength="32" autocapitalize="off" autocorrect="off">
    <input id="ocPass" type="password" placeholder="Contraseña (vacía si es abierta)" maxlength="64">
    <button id="ocBtn">Conectar</button>
  </details>
  <p class="aviso">Al conectarse a tu red, el ESP puede cambiar de canal y tu celular se desconectará unos segundos de <b class="apn">la red del ESP</b>. Si no se reconecta solo, vuelve a conectarte a esa red.</p>
</section>
</div>
</div>

<button id="rayita" title="" aria-label="Opciones ocultas"></button>
<section class="card" id="panelSim" hidden>
  <h2>Simulación</h2>
  <p class="mut">Carga datos de prueba en este ESP8266: 3 días de riegos y una humedad que cambia sola. La bomba real no se enciende mientras simula.</p>
  <select id="escenario">
    <option value="0">Escenario al azar</option>
    <option value="1">🟢 Normal</option>
    <option value="2">🟡 Tierra seca (va a regar)</option>
    <option value="3">🔴 Depósito vacío</option>
    <option value="4">🔴 Sensor desconectado</option>
    <option value="5">🟡 Muchos riegos (posible fuga)</option>
  </select>
  <div class="fila"><button id="simular">Simular datos</button><button id="quitarSim" class="sec" hidden>Quitar simulación</button></div>
  <p class="mut" id="simTxt"></p>
  <h2 style="margin-top:18px">Historial</h2>
  <p class="mut">Borra todos los riegos guardados en este ESP8266 (también los simulados). No se puede deshacer.</p>
  <button id="borrarHist" class="peligro">Borrar historial</button>
  <p class="mut" id="histTxt"></p>
</section>
</main>

<script>
const $ = id => document.getElementById(id);
const CANDADO = '<svg width="14" height="16" viewBox="0 0 14 16" aria-label="con contraseña"><rect x="1" y="7" width="12" height="9" rx="2" fill="#8fa1b0"/><path d="M4 7V5a3 3 0 0 1 6 0v2" stroke="#8fa1b0" stroke-width="2" fill="none"/></svg>';
let estadoActual = '';
let apNombre = 'la red riego-eco del ESP';

const TEXTOS = {
  sin_config:   ['Sin configurar', 'Elige tu red Wi-Fi en la lista de abajo.', ''],
  conectando:   ['Conectando…', 'Probando la red "%s". Puede tardar hasta 15 segundos.', 'wait'],
  conectado:    ['Conectado', 'Conectado a "%s". El router le dio la IP %ip.', 'ok'],
  error_pass:   ['Contraseña incorrecta', 'La contraseña de "%s" no es correcta. Revísala e inténtalo de nuevo.', 'err'],
  error_no_red: ['Red no encontrada', 'No encuentro "%s". ¿Es de 5 GHz? El ESP8266 solo ve redes de 2.4 GHz.', 'err'],
  error_tiempo: ['Tiempo agotado', '"%s" no respondió en 15 segundos. Acércate al router e inténtalo de nuevo.', 'err']
};

async function pedir(url, datos) {
  const op = datos ? { method: 'POST', body: new URLSearchParams(datos) } : {};
  const r = await fetch(url, op);
  return r.json();
}

function enlace(url) {
  const a = document.createElement('a');
  a.className = 'btn sec';
  a.href = url;
  a.textContent = url;
  return a;
}

function pintarEstado(d) {
  estadoActual = d.estado;
  const t = TEXTOS[d.estado] || TEXTOS.sin_config;
  $('estado').textContent = t[0];
  $('estado').className = 'pill ' + t[2];
  $('detalle').textContent = t[1].replace('%s', d.ssid).replace('%ip', d.ip);
  const en = $('enlaces');
  en.innerHTML = '';
  if (d.estado === 'conectado') {
    en.appendChild(enlace('http://' + d.ip + '/'));
    en.appendChild(enlace('http://' + d.mdns + '/'));
    const p = document.createElement('p');
    p.className = 'mut';
    p.textContent = 'Para usar estas direcciones, tu celular debe estar en la misma red que el ESP. Esta página seguirá en http://' + d.apIp + '/';
    en.appendChild(p);
  }
  $('guardada').textContent = d.guardada ? d.guardada : 'Ninguna';
  $('olvidar').hidden = !d.guardada;
}

async function revisarEstado() {
  try {
    pintarEstado(await pedir('/estadoRed'));
  } catch (e) {
    $('estado').textContent = 'Sin conexión con el ESP';
    $('estado').className = 'pill err';
    $('detalle').textContent = 'Tu celular pudo desconectarse un momento por el cambio de canal. Vuelve a conectarte a ' + apNombre + '.';
  }
  setTimeout(revisarEstado, estadoActual === 'conectando' ? 1000 : 3000);
}

function barras(rssi) {
  const n = rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : 1;
  const s = document.createElement('span');
  s.className = 'barras';
  s.title = rssi + ' dBm';
  for (let i = 1; i <= 4; i++) {
    const b = document.createElement('i');
    b.style.height = (i * 4) + 'px';
    if (i <= n) b.className = 'on';
    s.appendChild(b);
  }
  return s;
}

// Formulario de contraseña que se mueve debajo de la red elegida
const form = document.createElement('div');
form.className = 'form';
form.innerHTML = '<input id="pass" type="password" placeholder="Contraseña" maxlength="64">' +
  '<label class="mut"><input type="checkbox" id="ver">Mostrar contraseña</label>' +
  '<div class="fila"><button id="conBtn">Conectar</button><button id="canBtn" class="sec">Cancelar</button></div>';
let elegida = null;

function elegir(red, fila) {
  elegida = red;
  fila.after(form);
  $('pass').value = '';
  $('pass').hidden = !red.segura;
  $('ver').parentNode.hidden = !red.segura;
  if (red.segura) $('pass').focus();
}

function pintarLista(redes) {
  const l = $('lista');
  l.innerHTML = '';
  form.remove();
  redes.forEach(r => {
    const f = document.createElement('div');
    f.className = 'red';
    f.appendChild(barras(r.rssi));
    const n = document.createElement('span');
    n.className = 'nom';
    n.textContent = r.ssid;
    f.appendChild(n);
    if (r.segura) f.insertAdjacentHTML('beforeend', CANDADO);
    f.onclick = () => elegir(r, f);
    l.appendChild(f);
  });
}

async function buscar() {
  $('buscar').disabled = true;
  $('scanTxt').textContent = 'Buscando redes…';
  let listo = false;
  for (let i = 0; i < 20 && !listo; i++) {
    let d = null;
    try { d = await pedir('/redes' + (i === 0 ? '?nuevo=1' : '')); } catch (e) {}
    if (d && d.estado === 'listo') {
      pintarLista(d.redes);
      $('scanTxt').textContent = d.redes.length ? d.redes.length + ' redes encontradas. Toca una para conectarte.' : 'No encontré redes. Inténtalo de nuevo.';
      listo = true;
    } else {
      if (d && d.estado === 'ocupado') $('scanTxt').textContent = 'Espera, está intentando conectarse…';
      await new Promise(r => setTimeout(r, 1000));
    }
  }
  if (!listo) $('scanTxt').textContent = 'La búsqueda tardó demasiado. Inténtalo de nuevo.';
  $('buscar').disabled = false;
}

async function conectar(ssid, pass) {
  if (pass && pass.length < 8) {
    alertaTxt('La contraseña debe tener al menos 8 caracteres.');
    return;
  }
  try {
    const d = await pedir('/conectar', { ssid: ssid, pass: pass });
    if (!d.ok) { alertaTxt(d.error || 'No se pudo conectar.'); return; }
    form.remove();
    estadoActual = 'conectando';
    pintarEstado({ estado: 'conectando', ssid: ssid, ip: '', guardada: $('guardada').textContent === 'Ninguna' ? '' : $('guardada').textContent });
  } catch (e) {
    alertaTxt('No hubo respuesta del ESP. Revisa que sigas conectado a ' + apNombre + '.');
  }
}

function alertaTxt(t) {
  $('detalle').textContent = t;
  $('estado').textContent = 'Revisa';
  $('estado').className = 'pill err';
}

function litros(ml) { return ml >= 1000 ? (ml / 1000).toFixed(1) + ' L' : ml + ' ml'; }
function minSeg(s) { return s >= 60 ? Math.floor(s / 60) + ' min ' + (s % 60) + ' s' : s + ' s'; }
let ajustesCargados = false, estabaRegando = false;

function pintarRiego(d) {
  $('hum').textContent = d.sensorOk ? d.hum : '--';
  $('humBar').style.width = (d.sensorOk ? d.hum : 0) + '%';
  $('umbralMark').style.left = d.umbral + '%';
  $('regar').hidden = d.regando;
  $('detener').hidden = !d.regando;
  $('auto').checked = d.auto;
  let t;
  if (!d.sensorOk) t = 'Revisa el sensor de humedad (lectura ' + d.crudo + '). Sin sensor no riega solo.';
  else if (d.regando) t = 'Regando (' + (d.tipo === 'A' ? 'automático' : 'manual') + ')… faltan ' + d.restante + ' s.';
  else if (!d.auto) t = 'Riego automático apagado.';
  else if (d.proximo > 0) t = 'Esperando a que el agua se absorba: puede volver a regar en ' + minSeg(d.proximo) + '.';
  else if (d.hum < d.umbral) t = 'La tierra está seca: va a regar.';
  else t = 'Todo bien. Regará solo cuando la humedad baje de ' + d.umbral + '%.';
  if (d.hora) t += ' Hora: ' + d.hora + '.';
  $('riegoTxt').textContent = t;
  $('simTag').hidden = !d.sim;
  $('quitarSim').hidden = !d.sim;
  $('simTxt').textContent = d.sim ? 'Simulando escenario: ' + d.esc + '.' : '';
  if (d.planta) { $('titulo').textContent = '🌱 ' + d.planta; document.title = d.planta + ' · Riego'; }
  if (d.nombre) { apNombre = d.nombre; document.querySelectorAll('.apn').forEach(e => e.textContent = d.nombre); }
  if (d.nombre) $('equipo').innerHTML = 'Equipo <b>' + d.nombre + '</b> · reporte para IA: <a href="/api/reporte.json">/api/reporte.json</a>';
  $('calTxt').textContent = 'Lectura actual: ' + d.crudo + ' · Seco = ' + d.seco + ' · Mojado = ' + d.mojado;
  if (!ajustesCargados) {
    ajustesCargados = true;
    $('umbral').value = d.umbral; $('umbralVal').textContent = d.umbral;
    $('duracion').value = d.duracion;
    $('espera').value = Math.round(d.espera / 60);
    $('caudal').value = d.caudal;
    $('planta').value = d.planta || '';
  }
  if (estabaRegando && !d.regando) cargarReporte();
  estabaRegando = d.regando;
}

async function riego(url, datos) {
  try { pintarRiego(await pedir(url, datos)); }
  catch (e) { $('riegoTxt').textContent = 'Sin conexión con el ESP.'; }
}

async function cicloRiego() { await riego('/riego'); setTimeout(cicloRiego, 2000); }

async function cargarReporte() {
  try {
    const d = await pedir('/reporte');
    $('hoyR').textContent = d.hoy.riegos + (d.hoy.riegos === 1 ? ' riego' : ' riegos');
    $('hoyD').textContent = d.horaValida ? minSeg(d.hoy.seg) + ' · ' + litros(d.hoy.ml) : 'sin hora de internet';
    $('totR').textContent = d.total.riegos + (d.total.riegos === 1 ? ' riego' : ' riegos');
    $('totD').textContent = minSeg(d.total.seg) + ' · ' + litros(d.total.ml);
    const tb = $('filas');
    tb.innerHTML = '';
    if (!d.ultimos.length) { tb.innerHTML = '<tr><td colspan="5" class="mut">Todavía no hay riegos.</td></tr>'; return; }
    d.ultimos.forEach(r => {
      const tr = document.createElement('tr');
      [r.f, r.t === 'A' ? 'Auto' : 'Manual', r.s, litros(r.ml), r.a + '% → ' + r.d + '%'].forEach((v, i) => {
        const td = document.createElement('td');
        td.textContent = v;
        if (i === 2 || i === 3) td.className = 'n';
        tr.appendChild(td);
      });
      tb.appendChild(tr);
    });
  } catch (e) {}
}

$('regar').onclick = () => riego('/regar', { accion: 'iniciar' });
$('detener').onclick = () => riego('/regar', { accion: 'detener' });
$('auto').onchange = () => riego('/ajustes', { auto: $('auto').checked ? '1' : '0' });
$('umbral').oninput = () => { $('umbralVal').textContent = $('umbral').value; };
$('guardar').onclick = () => riego('/ajustes', {
  planta: $('planta').value, umbral: $('umbral').value, duracion: $('duracion').value,
  espera: Math.max(1, parseInt($('espera').value || '10', 10)) * 60, caudal: $('caudal').value
});
$('calSeco').onclick = () => riego('/calibrar', { tipo: 'seco' });
$('calMojado').onclick = () => riego('/calibrar', { tipo: 'mojado' });
$('rayita').onclick = () => { $('panelSim').hidden = !$('panelSim').hidden; if (!$('panelSim').hidden) $('panelSim').scrollIntoView({ behavior: 'smooth' }); };
$('simular').onclick = async () => {
  await riego('/simular', { accion: 'on', escenario: $('escenario').value });
  ajustesCargados = false;
  cargarReporte();
};
$('borrarHist').onclick = async () => {
  const b = $('borrarHist');
  if (b.textContent !== 'Toca otra vez para confirmar') {
    b.textContent = 'Toca otra vez para confirmar';
    setTimeout(() => { b.textContent = 'Borrar historial'; }, 3000);
    return;
  }
  b.textContent = 'Borrar historial';
  try { await pedir('/borrarReporte', {}); $('histTxt').textContent = 'Historial borrado.'; }
  catch (e) { $('histTxt').textContent = 'Sin conexión con el ESP.'; }
  cargarReporte();
};
$('quitarSim').onclick = () => riego('/simular', { accion: 'off' });
$('borrarRep').onclick = async () => {
  if ($('borrarRep').textContent !== '¿Seguro?') { $('borrarRep').textContent = '¿Seguro?'; setTimeout(() => $('borrarRep').textContent = 'Borrar reporte', 3000); return; }
  $('borrarRep').textContent = 'Borrar reporte';
  try { await pedir('/borrarReporte', {}); } catch (e) {}
  cargarReporte();
};

$('buscar').onclick = buscar;
$('olvidar').onclick = async () => {
  try { await pedir('/olvidar', {}); } catch (e) {}
  revisarEstadoUnaVez();
};
$('ocBtn').onclick = () => {
  const s = $('ocSsid').value;
  if (!s) { alertaTxt('Escribe el nombre de la red.'); return; }
  conectar(s, $('ocPass').value);
};
form.addEventListener('click', e => {
  if (e.target.id === 'conBtn' && elegida) conectar(elegida.ssid, elegida.segura ? $('pass').value : '');
  if (e.target.id === 'canBtn') form.remove();
  if (e.target.id === 'ver') $('pass').type = e.target.checked ? 'text' : 'password';
});

async function revisarEstadoUnaVez() {
  try { pintarEstado(await pedir('/estadoRed')); } catch (e) {}
}

revisarEstado();
cicloRiego();
cargarReporte();
setInterval(cargarReporte, 30000);
buscar();
</script>
</body>
</html>
)HTML";
