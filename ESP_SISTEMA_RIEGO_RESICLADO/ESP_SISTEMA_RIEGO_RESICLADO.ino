/*
  SISTEMA DE RIEGO + PORTAL DE CONFIGURACION WI-FI (hecho a mano, sin WiFiManager)
  ------------------------------------------------------------------------------
  Placa: NodeMCU 1.0 (ESP-12E) o Wemos D1 mini. Core esp8266 3.1.2.

  Como funciona:
    - Siempre crea su red "riego-eco-XXXX" (igual que su nombre .local,
      clave 12345678) en 192.168.4.1. Asi cada placa tiene su propia red.
    - Trabaja en AP + STA: aunque ya este conectada a tu casa, 192.168.4.1
      sigue funcionando como respaldo.
    - Portal cautivo: al conectarte desde el celular se abre la pagina sola.
    - Desde la pagina buscas tu red, escribes la clave y se conecta.
      La red se guarda en LittleFS SOLO si la conexion funciono.
    - Ya conectada, tambien la encuentras en la IP que le dio el router
      o en http://riego-eco-XXXX.local (XXXX = ultimos 4 del numero de chip,
      asi varios ESP en la misma red no chocan).
    - Reporte para IA / scripts: http://riego-eco-XXXX.local/api/reporte.json
      Se anuncia en la red como servicio mDNS "_riego._tcp".
    - Boton FLASH (GPIO0) presionado 5 s = borra el Wi-Fi y reinicia.
    - LED integrado (GPIO2, activo en LOW):
        apagado, con un destello corto cada 30 s (senal de que esta vivo)

  Proyecto incluido (seccion "AQUI VA TU PROYECTO"):
    - Riego AUTOMATICO: sensor de humedad en A0 y bomba en D1 (GPIO5) via TIP122.
      Si la tierra esta seca, riega solo; tambien hay boton "Regar ahora".
    - Reporte de cada riego (fecha, segundos, ml, humedad) en la pagina y en CSV.
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <DNSServer.h>
#include <ESP8266mDNS.h>
#include <LittleFS.h>
#include <time.h>
#include <sys/time.h>
#include "pagina_wifi.h"   // La pagina HTML va aparte (PROGMEM)

// =================== CONFIGURACION ===================
const char* AP_PASS      = "12345678";       // minimo 8 caracteres
const char* PREFIJO_MDNS = "riego-eco";      // -> http://riego-eco-XXXX.local (XXXX = numero del chip)
const char* VERSION_FW   = "1.2";
String NOMBRE_MDNS;                          // se arma en setup() con el numero del chip
const char* ARCHIVO_WIFI = "/wifi.txt";      // donde se guarda la red en LittleFS

const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress AP_MASCARA(255, 255, 255, 0);

const uint8_t PIN_LED   = 2;   // LED integrado (GPIO2 = D4), se enciende con LOW
const uint8_t PIN_BOTON = 0;   // Boton FLASH (GPIO0 = D3), LOW al presionar
const uint8_t PIN_BOMBA = 5;   // GPIO5 = D1 -> resistencia -> base del TIP122

const unsigned long TIEMPO_CONEXION    = 15000;  // 15 s para conectar
const unsigned long TIEMPO_BORRADO     = 5000;   // 5 s de boton para borrar
const unsigned long REINTENTO_GUARDADA = 60000;  // reintentar red guardada cada 60 s
// =====================================================

ESP8266WebServer server(80);
DNSServer dns;

// Estados de la conexion a la red de tu casa
enum EstadoRed { SIN_CONFIG, CONECTANDO, CONECTADO, ERROR_PASS, ERROR_NO_RED, ERROR_TIEMPO };
EstadoRed estadoRed = SIN_CONFIG;

String ssidGuardado, passGuardado;   // lo que esta en LittleFS
String ssidIntento,  passIntento;    // lo que se esta probando ahora
bool intentoNuevo = false;           // true = viene del portal (guardar si funciona)
unsigned long inicioIntento = 0;

bool conexionPendiente = false;      // conectar un instante despues de responder al celular
unsigned long momentoPendiente = 0;
unsigned long ultimoReintento = 0;

bool reinicioPendiente = false;
unsigned long momentoReinicio = 0;


// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

// Escapa comillas, barras y caracteres de control para meter texto en un JSON
String escaparJson(const String& s) {
  String r;
  r.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    switch (c) {
      case '"':  r += "\\\""; break;
      case '\\': r += "\\\\"; break;
      case '\n': r += "\\n";  break;
      case '\r': r += "\\r";  break;
      case '\t': r += "\\t";  break;
      default:
        if ((uint8_t)c < 0x20) {
          char b[7];
          snprintf(b, sizeof(b), "\\u%04x", (uint8_t)c);
          r += b;
        } else {
          r += c;
        }
    }
  }
  return r;
}

const char* nombreEstado() {
  switch (estadoRed) {
    case CONECTANDO:   return "conectando";
    case CONECTADO:    return "conectado";
    case ERROR_PASS:   return "error_pass";
    case ERROR_NO_RED: return "error_no_red";
    case ERROR_TIEMPO: return "error_tiempo";
    default:           return "sin_config";
  }
}

bool esIP(const String& s) {
  if (s.length() == 0) return false;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c != '.' && (c < '0' || c > '9')) return false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// Guardado en LittleFS
// ---------------------------------------------------------------------------

bool cargarWifi() {
  if (!LittleFS.exists(ARCHIVO_WIFI)) return false;
  File f = LittleFS.open(ARCHIVO_WIFI, "r");
  if (!f) return false;
  ssidGuardado = f.readStringUntil('\n');
  passGuardado = f.readStringUntil('\n');
  f.close();
  return ssidGuardado.length() > 0;
}

void guardarWifi(const String& ssid, const String& pass) {
  File f = LittleFS.open(ARCHIVO_WIFI, "w");
  if (!f) {
    Serial.println(F("[FS] ERROR: no se pudo guardar la red"));
    return;
  }
  f.print(ssid); f.print('\n');
  f.print(pass); f.print('\n');
  f.close();
  ssidGuardado = ssid;
  passGuardado = pass;
  Serial.printf("[FS] Red \"%s\" guardada\n", ssid.c_str());
}

void borrarWifi() {
  LittleFS.remove(ARCHIVO_WIFI);
  ssidGuardado = "";
  passGuardado = "";
  Serial.println(F("[FS] Red guardada borrada"));
}

// ---------------------------------------------------------------------------
// Conexion a la red de tu casa (STA)
// ---------------------------------------------------------------------------

void iniciarConexion(const String& ssid, const String& pass, bool nueva) {
  ssidIntento  = ssid;
  passIntento  = pass;
  intentoNuevo = nueva;
  Serial.printf("[WiFi] Conectando a \"%s\" (%s)...\n", ssid.c_str(), nueva ? "nueva" : "guardada");
  if (WiFi.status() == WL_CONNECTED) WiFi.disconnect(false);
  WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
  estadoRed = CONECTANDO;
  inicioIntento = millis();
}

void falloConexion(EstadoRed e) {
  estadoRed = e;
  WiFi.disconnect(false);   // deja de buscar para que el AP no salte de canal
  ultimoReintento = millis();
  Serial.printf("[WiFi] Fallo al conectar a \"%s\": %s\n", ssidIntento.c_str(), nombreEstado());
  if (ssidGuardado.length()) {
    Serial.println(F("[WiFi] El AP 192.168.4.1 sigue activo. Se reintentara la red guardada."));
  }
}

void revisarConexion() {
  if (conexionPendiente) return;
  wl_status_t st = WiFi.status();

  if (estadoRed == CONECTANDO) {
    unsigned long t = millis() - inicioIntento;
    if (st == WL_CONNECTED && WiFi.SSID() == ssidIntento) {
      estadoRed = CONECTADO;
      Serial.printf("[WiFi] Conectado a \"%s\"  IP: %s  canal: %d  senal: %d dBm\n",
                    ssidIntento.c_str(), WiFi.localIP().toString().c_str(), WiFi.channel(), WiFi.RSSI());
      Serial.printf("[WiFi] Tambien en http://%s.local\n", NOMBRE_MDNS.c_str());
      if (intentoNuevo) guardarWifi(ssidIntento, passIntento);   // solo si funciono
      intentoNuevo = false;
      return;
    }
    if (st == WL_WRONG_PASSWORD)                 { falloConexion(ERROR_PASS);   return; }
    if (st == WL_NO_SSID_AVAIL  && t > 3000)     { falloConexion(ERROR_NO_RED); return; }
    if (st == WL_CONNECT_FAILED && t > 3000)     { falloConexion(ERROR_PASS);   return; }
    if (t > TIEMPO_CONEXION)                     { falloConexion(ERROR_TIEMPO); return; }
    return;
  }

  if (estadoRed == CONECTADO && st != WL_CONNECTED) {
    Serial.println(F("[WiFi] Se perdio la conexion, reconectando..."));
    estadoRed = CONECTANDO;
    intentoNuevo = false;
    inicioIntento = millis();
    return;
  }

  // Si fallo, reintentar la red guardada de vez en cuando, pero solo si
  // nadie esta usando el portal (cambiar de canal desconectaria al celular).
  bool enError = (estadoRed == ERROR_PASS || estadoRed == ERROR_NO_RED || estadoRed == ERROR_TIEMPO);
  if (enError && ssidGuardado.length() && WiFi.softAPgetStationNum() == 0 &&
      millis() - ultimoReintento > REINTENTO_GUARDADA) {
    ultimoReintento = millis();
    iniciarConexion(ssidGuardado, passGuardado, false);
  }
}

// ---------------------------------------------------------------------------
// LED y boton
// ---------------------------------------------------------------------------

// LED casi siempre apagado: un destello corto (0.1 s) cada 30 s, en cualquier estado
void actualizarLed() {
  digitalWrite(PIN_LED, (millis() % 30000UL) < 100 ? LOW : HIGH);
}

void revisarBoton() {
  static bool presionado = false;
  static bool hecho = false;
  static unsigned long desde = 0;
  if (digitalRead(PIN_BOTON) == LOW) {
    if (!presionado) {
      presionado = true;
      hecho = false;
      desde = millis();
      Serial.println(F("[Boton] Presionado. Mantenlo 5 s para borrar el Wi-Fi."));
    } else if (!hecho && millis() - desde >= TIEMPO_BORRADO) {
      hecho = true;
      Serial.println(F("[Boton] Borrando Wi-Fi guardado y reiniciando..."));
      borrarWifi();
      WiFi.disconnect(false);
      reinicioPendiente = true;
      momentoReinicio = millis();
    }
  } else {
    presionado = false;
  }
}

// ---------------------------------------------------------------------------
// Servidor web: portal cautivo + API JSON
// ---------------------------------------------------------------------------

// true si la peticion viene de una "deteccion de internet" (host que no es nuestro)
bool esPeticionCautiva() {
  String host = server.hostHeader();
  int p = host.indexOf(':');
  if (p >= 0) host = host.substring(0, p);
  return !(esIP(host) || host.equalsIgnoreCase(NOMBRE_MDNS + ".local"));
}

void redirigirPortal() {
  server.sendHeader(F("Location"), F("http://192.168.4.1/"), true);
  server.send(302, F("text/plain"), "");
}

void enviarJson(int codigo, const String& json) {
  server.sendHeader(F("Cache-Control"), F("no-store"));
  server.sendHeader(F("Access-Control-Allow-Origin"), F("*"));   // que cualquier app/IA lo lea
  server.send(codigo, F("application/json"), json);
}

void manejarRaiz() {
  if (esPeticionCautiva()) { redirigirPortal(); return; }
  server.sendHeader(F("Cache-Control"), F("no-store"));
  server.send_P(200, "text/html", PAGINA);
}

// GET /redes   (?nuevo=1 para empezar un escaneo nuevo)
void manejarRedes() {
  if (estadoRed == CONECTANDO || conexionPendiente) {
    enviarJson(200, F("{\"estado\":\"ocupado\"}"));
    return;
  }
  int n = WiFi.scanComplete();
  if (n >= 0 && server.hasArg("nuevo")) {   // habia resultados viejos: empezar de nuevo
    WiFi.scanDelete();
    n = WIFI_SCAN_FAILED;
  }
  if (n == WIFI_SCAN_RUNNING) {
    enviarJson(200, F("{\"estado\":\"buscando\"}"));
    return;
  }
  if (n < 0) {
    Serial.println(F("[Scan] Buscando redes en segundo plano..."));
    WiFi.scanNetworks(true);   // asincrono: no bloquea el servidor
    enviarJson(200, F("{\"estado\":\"buscando\"}"));
    return;
  }

  // Quitar repetidos (misma red en varios routers) y quedarnos con la mejor senal
  const int MAX = 40;
  int idx[MAX];
  int cnt = 0;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;           // redes ocultas: se escriben a mano
    int dup = -1;
    for (int j = 0; j < cnt; j++) {
      if (WiFi.SSID(idx[j]) == s) { dup = j; break; }
    }
    if (dup >= 0) {
      if (WiFi.RSSI(i) > WiFi.RSSI(idx[dup])) idx[dup] = i;
    } else if (cnt < MAX) {
      idx[cnt++] = i;
    }
  }
  // Ordenar por senal (mas fuerte primero)
  for (int a = 1; a < cnt; a++) {
    int k = idx[a];
    int b = a - 1;
    while (b >= 0 && WiFi.RSSI(idx[b]) < WiFi.RSSI(k)) { idx[b + 1] = idx[b]; b--; }
    idx[b + 1] = k;
  }

  String json = F("{\"estado\":\"listo\",\"redes\":[");
  for (int j = 0; j < cnt; j++) {
    int i = idx[j];
    if (j) json += ',';
    json += F("{\"ssid\":\"");
    json += escaparJson(WiFi.SSID(i));
    json += F("\",\"rssi\":");
    json += WiFi.RSSI(i);
    json += F(",\"segura\":");
    json += (WiFi.encryptionType(i) != ENC_TYPE_NONE) ? F("true") : F("false");
    json += F(",\"canal\":");
    json += WiFi.channel(i);
    json += '}';
  }
  json += F("]}");
  Serial.printf("[Scan] %d redes encontradas (%d sin repetir)\n", n, cnt);
  WiFi.scanDelete();
  enviarJson(200, json);
}

// POST /conectar   ssid=...&pass=...
void manejarConectar() {
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  if (ssid.length() == 0 || ssid.length() > 32) {
    enviarJson(400, F("{\"ok\":false,\"error\":\"Nombre de red invalido\"}"));
    return;
  }
  if (pass.length() > 0 && (pass.length() < 8 || pass.length() > 64)) {
    enviarJson(400, F("{\"ok\":false,\"error\":\"La contrasena debe tener de 8 a 63 caracteres\"}"));
    return;
  }
  Serial.printf("[Portal] Pidieron conectar a \"%s\"\n", ssid.c_str());
  ssidIntento = ssid;
  passIntento = pass;
  intentoNuevo = true;
  estadoRed = CONECTANDO;
  inicioIntento = millis();
  conexionPendiente = true;          // se conecta en el loop, despues de responder
  momentoPendiente = millis();
  enviarJson(200, F("{\"ok\":true}"));
}

// GET /estadoRed
void manejarEstadoRed() {
  String json = F("{\"estado\":\"");
  json += nombreEstado();
  json += F("\",\"ssid\":\"");
  json += escaparJson(ssidIntento);
  json += F("\",\"ip\":\"");
  if (estadoRed == CONECTADO) json += WiFi.localIP().toString();
  json += F("\",\"mdns\":\"");
  json += NOMBRE_MDNS;
  json += F(".local\",\"guardada\":\"");
  json += escaparJson(ssidGuardado);
  json += F("\",\"rssi\":");
  json += (estadoRed == CONECTADO) ? WiFi.RSSI() : 0;
  json += F(",\"canal\":");
  json += WiFi.channel();
  json += F(",\"apIp\":\"");
  json += WiFi.softAPIP().toString();
  json += F("\"}");
  enviarJson(200, json);
}

// POST /olvidar
void manejarOlvidar() {
  Serial.println(F("[Portal] Olvidar red"));
  borrarWifi();
  WiFi.disconnect(false);
  ssidIntento = "";
  estadoRed = SIN_CONFIG;
  enviarJson(200, F("{\"ok\":true}"));
}

void manejarNoEncontrado() {
  if (esPeticionCautiva()) { redirigirPortal(); return; }
  server.send(404, F("text/plain"), F("No encontrado"));
}

void configurarServidor() {
  server.on("/", HTTP_GET, manejarRaiz);
  server.on("/redes", HTTP_GET, manejarRedes);
  server.on("/conectar", HTTP_POST, manejarConectar);
  server.on("/estadoRed", HTTP_GET, manejarEstadoRed);
  server.on("/olvidar", HTTP_POST, manejarOlvidar);

  // URLs con las que Android, iPhone y Windows detectan si hay internet:
  // se redirigen al portal para que se abra solo.
  const char* deteccion[] = {
    "/generate_204", "/gen_204",                       // Android
    "/hotspot-detect.html", "/library/test/success.html", // iPhone / Mac
    "/ncsi.txt", "/connecttest.txt", "/redirect",      // Windows
    "/fwlink", "/canonical.html", "/success.txt"       // otros
  };
  for (const char* u : deteccion) server.on(u, redirigirPortal);

  server.onNotFound(manejarNoEncontrado);
}

// ---------------------------------------------------------------------------
// AQUI VA TU PROYECTO: riego automatico con sensor de humedad + reporte
// ---------------------------------------------------------------------------
//  - Sensor de humedad de suelo (capacitivo v1.2 recomendado):
//      VCC -> 3V3, GND -> GND, AOUT -> A0
//  - Bomba: D1 (GPIO5) -> resistencia 1 k -> base del TIP122
//  - Si la humedad baja del umbral, riega X segundos y luego espera un tiempo
//    (para que el agua se absorba) antes de volver a medir y decidir.
//  - Cada riego se guarda en /riegos.csv (LittleFS) con fecha, tipo,
//    segundos, mililitros estimados y humedad antes / al terminar.
//  - La hora se toma de internet (NTP) cuando esta conectado a tu Wi-Fi.

const char* ARCHIVO_CONFIG  = "/config.txt";
const char* ARCHIVO_REPORTE = "/riegos.csv";
const char* ZONA_HORARIA    = "CST6";          // Centro de Mexico (sin horario de verano)
const size_t MAX_REPORTE    = 40000;           // al pasar de ~40 KB se archiva el reporte

struct ConfigRiego {
  int  umbral   = 35;     // % de humedad: si baja de aqui, riega
  int  duracion = 10;     // segundos de cada riego
  int  espera   = 600;    // segundos minimos entre riegos (10 min)
  int  caudal   = 1200;   // ml por minuto de la bomba (para estimar el agua)
  int  seco     = 800;    // lectura de A0 con el sensor al aire
  int  mojado   = 400;    // lectura de A0 con el sensor en agua
  bool autom    = true;   // riego automatico activado
  String planta = "Mi planta";  // nombre para la pagina y el reporte
} cfg;

int  humedad = 0;            // 0-100 %
int  lecturaCruda = 0;       // 0-1023
bool sensorOk = false;
bool regando = false;
char tipoRiego = 'A';        // 'A' automatico, 'M' manual
int  humedadAntes = 0;
unsigned long inicioRiego = 0;
unsigned long duracionRiegoMs = 0;
unsigned long finUltimoRiego = 0;
bool huboRiego = false;

// ---- Modo simulacion (boton oculto de la pagina) ----
// Genera historial falso y una humedad simulada para probar / grabar video
// sin sensor ni bomba. En simulacion la bomba REAL nunca se enciende.
bool  simulando = false;
int   escenario = 0;          // 1 normal, 2 tierra seca, 3 deposito vacio, 4 sensor desconectado, 5 muchos riegos
float humSim = 50;
const time_t SIM_BASE = 1797249600;   // 14-dic-2026 si no hay hora de internet
const char* const NOMBRES_ESC[] = {"", "normal", "tierra seca", "deposito vacio", "sensor desconectado", "muchos riegos"};

bool horaValida() { return time(nullptr) > 1700000000; }

String fechaTexto(time_t t) {
  if (t < 1700000000) return F("sin hora");
  struct tm tmv;
  localtime_r(&t, &tmv);
  char b[20];
  strftime(b, sizeof(b), "%Y-%m-%d %H:%M", &tmv);
  return String(b);
}

// ---- Humedad promedio por dia (para graficas) ----
// Toma una muestra cada 10 min y guarda suma/cuenta de los ultimos 14 dias en /humedad.csv
const char* ARCHIVO_HUMEDAD = "/humedad.csv";
const int   DIAS_HUM = 14;
String diasHum[DIAS_HUM];
long   sumaHum[DIAS_HUM];
long   cuentaHum[DIAS_HUM];
int    nDiasHum = 0;

String fechaDia(time_t t) {
  struct tm tmv;
  localtime_r(&t, &tmv);
  char b[12];
  strftime(b, sizeof(b), "%Y-%m-%d", &tmv);
  return String(b);
}

void guardarHumedad() {
  File f = LittleFS.open(ARCHIVO_HUMEDAD, "w");
  if (!f) return;
  for (int i = 0; i < nDiasHum; i++) f.printf("%s,%ld,%ld\n", diasHum[i].c_str(), sumaHum[i], cuentaHum[i]);
  f.close();
}

void cargarHumedad() {
  nDiasHum = 0;
  File f = LittleFS.open(ARCHIVO_HUMEDAD, "r");
  if (!f) return;
  while (f.available() && nDiasHum < DIAS_HUM) {
    String l = f.readStringUntil('\n');
    int a = l.indexOf(','), b = l.indexOf(',', a + 1);
    if (a < 0 || b < 0) continue;
    diasHum[nDiasHum] = l.substring(0, a);
    sumaHum[nDiasHum] = l.substring(a + 1, b).toInt();
    cuentaHum[nDiasHum] = l.substring(b + 1).toInt();
    nDiasHum++;
  }
  f.close();
}

// Suma 'cuenta' muestras con valor 'valor' al dia 'fecha' (los dias van en orden)
void agregarHumedad(const String& fecha, long valor, long cuenta) {
  if (nDiasHum == 0 || diasHum[nDiasHum - 1] != fecha) {
    if (nDiasHum == DIAS_HUM) {                  // recorrer: se olvida el dia mas viejo
      for (int i = 1; i < DIAS_HUM; i++) { diasHum[i - 1] = diasHum[i]; sumaHum[i - 1] = sumaHum[i]; cuentaHum[i - 1] = cuentaHum[i]; }
      nDiasHum--;
    }
    diasHum[nDiasHum] = fecha; sumaHum[nDiasHum] = 0; cuentaHum[nDiasHum] = 0;
    nDiasHum++;
  }
  sumaHum[nDiasHum - 1] += valor * cuenta;
  cuentaHum[nDiasHum - 1] += cuenta;
}

void borrarHumedad() {
  nDiasHum = 0;
  LittleFS.remove(ARCHIVO_HUMEDAD);
}

void guardarConfig() {
  File f = LittleFS.open(ARCHIVO_CONFIG, "w");
  if (!f) return;
  f.printf("umbral=%d\nduracion=%d\nespera=%d\ncaudal=%d\nseco=%d\nmojado=%d\nauto=%d\n",
           cfg.umbral, cfg.duracion, cfg.espera, cfg.caudal, cfg.seco, cfg.mojado, cfg.autom ? 1 : 0);
  f.printf("planta=%s\n", cfg.planta.c_str());
  f.close();
  Serial.println(F("[Riego] Ajustes guardados"));
}

void cargarConfig() {
  File f = LittleFS.open(ARCHIVO_CONFIG, "r");
  if (!f) return;
  while (f.available()) {
    String l = f.readStringUntil('\n');
    int p = l.indexOf('=');
    if (p < 0) continue;
    String k = l.substring(0, p);
    if (k == "planta") { cfg.planta = l.substring(p + 1); cfg.planta.trim(); continue; }
    int v = l.substring(p + 1).toInt();
    if      (k == "umbral")   cfg.umbral = v;
    else if (k == "duracion") cfg.duracion = v;
    else if (k == "espera")   cfg.espera = v;
    else if (k == "caudal")   cfg.caudal = v;
    else if (k == "seco")     cfg.seco = v;
    else if (k == "mojado")   cfg.mojado = v;
    else if (k == "auto")     cfg.autom = (v != 0);
  }
  f.close();
  Serial.printf("[Riego] Umbral %d%%, riego %d s, espera %d s, auto %s\n",
                cfg.umbral, cfg.duracion, cfg.espera, cfg.autom ? "SI" : "NO");
}

void leerSensor() {
  long suma = 0;
  for (int i = 0; i < 8; i++) suma += analogRead(A0);
  lecturaCruda = suma / 8;
  // Sin sensor, A0 cae a casi 0 (divisor de la NodeMCU): en ese caso no se riega solo.
  // No se pone tope arriba: el sensor resistivo (VCC GND D0 A0) da 1024 cuando esta seco.
  sensorOk = (lecturaCruda > 20) && (cfg.seco != cfg.mojado);
  long h = map(lecturaCruda, cfg.seco, cfg.mojado, 0, 100);
  humedad = constrain(h, 0, 100);
  if (simulando) {
    sensorOk = (escenario != 4);
    humedad = constrain((int)(humSim + 0.5f), 0, 100);
  }
}

void registrarRiegoEn(time_t t, char tipo, int segundos, int ml, int antes, int despues) {
  if (LittleFS.exists(ARCHIVO_REPORTE)) {
    File g = LittleFS.open(ARCHIVO_REPORTE, "r");
    size_t tam = g.size();
    g.close();
    if (tam > MAX_REPORTE) {             // archivar para no llenar la flash
      LittleFS.remove("/riegos_anterior.csv");
      LittleFS.rename(ARCHIVO_REPORTE, "/riegos_anterior.csv");
    }
  }
  bool nuevo = !LittleFS.exists(ARCHIVO_REPORTE);
  File f = LittleFS.open(ARCHIVO_REPORTE, "a");
  if (!f) return;
  if (nuevo) f.println(F("fecha,epoch,tipo,segundos,ml,humedad_antes,humedad_despues"));
  f.printf("%s,%ld,%c,%d,%d,%d,%d\n", fechaTexto(t).c_str(), (long)(t > 1700000000 ? t : 0),
           tipo, segundos, ml, antes, despues);
  f.close();
}

void registrarRiego(char tipo, int segundos, int ml, int antes, int despues) {
  registrarRiegoEn(time(nullptr), tipo, segundos, ml, antes, despues);
}

void iniciarRiego(char tipo, int segundos) {
  if (regando) return;
  regando = true;
  tipoRiego = tipo;
  humedadAntes = humedad;
  inicioRiego = millis();
  duracionRiegoMs = (unsigned long)segundos * 1000UL;
  if (!simulando) digitalWrite(PIN_BOMBA, HIGH);   // en simulacion la bomba no se mueve
  Serial.printf("[Riego] INICIA (%s) %d s, humedad %d%%\n", tipo == 'A' ? "automatico" : "manual", segundos, humedad);
}

void detenerRiego() {
  if (!regando) return;
  digitalWrite(PIN_BOMBA, LOW);
  regando = false;
  int seg = (millis() - inicioRiego + 500) / 1000;
  int ml = (long)cfg.caudal * seg / 60;
  finUltimoRiego = millis();
  huboRiego = true;
  leerSensor();
  registrarRiego(tipoRiego, seg, ml, humedadAntes, humedad);
  Serial.printf("[Riego] TERMINA: %d s, ~%d ml, humedad %d%% -> %d%%\n", seg, ml, humedadAntes, humedad);
}

long segundosParaPermitir() {
  if (!huboRiego) return 0;
  unsigned long pasado = millis() - finUltimoRiego;
  unsigned long espera = (unsigned long)cfg.espera * 1000UL;
  return pasado >= espera ? 0 : (long)((espera - pasado) / 1000);
}

// GET /riego -> estado en vivo
void manejarRiego() {
  String j = F("{\"hum\":");
  j += humedad;
  j += F(",\"crudo\":");      j += lecturaCruda;
  j += F(",\"sensorOk\":");   j += sensorOk ? F("true") : F("false");
  j += F(",\"regando\":");    j += regando ? F("true") : F("false");
  j += F(",\"tipo\":\"");     j += tipoRiego;
  j += F("\",\"restante\":");
  j += regando ? (long)((duracionRiegoMs - min(duracionRiegoMs, millis() - inicioRiego)) / 1000) : 0L;
  j += F(",\"proximo\":");    j += segundosParaPermitir();
  j += F(",\"auto\":");       j += cfg.autom ? F("true") : F("false");
  j += F(",\"umbral\":");     j += cfg.umbral;
  j += F(",\"duracion\":");   j += cfg.duracion;
  j += F(",\"espera\":");     j += cfg.espera;
  j += F(",\"caudal\":");     j += cfg.caudal;
  j += F(",\"seco\":");       j += cfg.seco;
  j += F(",\"mojado\":");     j += cfg.mojado;
  j += F(",\"hora\":\"");     j += horaValida() ? fechaTexto(time(nullptr)) : String();
  j += F("\",\"planta\":\"");   j += escaparJson(cfg.planta);
  j += F("\",\"nombre\":\"");   j += NOMBRE_MDNS;
  j += F("\",\"sim\":");         j += simulando ? F("true") : F("false");
  j += F(",\"esc\":\"");         j += NOMBRES_ESC[simulando ? escenario : 0];
  j += F("\"}");
  enviarJson(200, j);
}

// POST /regar  accion=iniciar|detener
void manejarRegar() {
  String a = server.arg("accion");
  if (a == "iniciar") iniciarRiego('M', cfg.duracion);
  else if (a == "detener") detenerRiego();
  manejarRiego();
}

// POST /ajustes  umbral, duracion, espera (s), caudal, auto
void manejarAjustes() {
  if (server.hasArg("umbral"))   cfg.umbral   = constrain(server.arg("umbral").toInt(), 1, 95);
  if (server.hasArg("duracion")) cfg.duracion = constrain(server.arg("duracion").toInt(), 1, 300);
  if (server.hasArg("espera"))   cfg.espera   = constrain(server.arg("espera").toInt(), 60, 86400);
  if (server.hasArg("caudal"))   cfg.caudal   = constrain(server.arg("caudal").toInt(), 0, 20000);
  if (server.hasArg("auto"))     cfg.autom    = server.arg("auto") == "1";
  if (server.hasArg("planta")) {
    String p = server.arg("planta");
    p.replace("\n", " "); p.replace("\r", " "); p.trim();
    if (p.length() > 32) p = p.substring(0, 32);
    if (p.length()) cfg.planta = p;
  }
  guardarConfig();
  manejarRiego();
}

// POST /calibrar  tipo=seco|mojado  (usa la lectura actual del sensor)
void manejarCalibrar() {
  leerSensor();
  String t = server.arg("tipo");
  if (t == "seco") cfg.seco = lecturaCruda;
  else if (t == "mojado") cfg.mojado = lecturaCruda;
  Serial.printf("[Riego] Calibracion %s = %d\n", t.c_str(), lecturaCruda);
  guardarConfig();
  leerSensor();
  manejarRiego();
}

// GET /reporte -> resumen + ultimos 30 riegos (JSON)
void manejarReporte() {
  const int N = 30;
  String ult[N];
  int cuantos = 0, pos = 0;
  long totR = 0, totS = 0, totMl = 0, hoyR = 0, hoyS = 0, hoyMl = 0;
  time_t ahora = time(nullptr);
  struct tm hoy;
  localtime_r(&ahora, &hoy);
  bool hv = horaValida();

  File f = LittleFS.open(ARCHIVO_REPORTE, "r");
  if (f) {
    f.readStringUntil('\n');   // encabezado
    while (f.available()) {
      String l = f.readStringUntil('\n');
      l.trim();
      if (l.length() < 5) continue;
      // fecha,epoch,tipo,segundos,ml,antes,despues
      int c[6], k = 0;
      for (int i = 0; i < (int)l.length() && k < 6; i++) if (l[i] == ',') c[k++] = i;
      if (k < 6) continue;
      long ep  = l.substring(c[0] + 1, c[1]).toInt();
      long seg = l.substring(c[2] + 1, c[3]).toInt();
      long ml  = l.substring(c[3] + 1, c[4]).toInt();
      totR++; totS += seg; totMl += ml;
      if (hv && ep > 0) {
        time_t te = ep;
        struct tm tr;
        localtime_r(&te, &tr);
        if (tr.tm_year == hoy.tm_year && tr.tm_yday == hoy.tm_yday) { hoyR++; hoyS += seg; hoyMl += ml; }
      }
      String o = F("{\"f\":\"");
      o += escaparJson(l.substring(0, c[0]));
      o += F("\",\"t\":\"");  o += l.substring(c[1] + 1, c[2]);
      o += F("\",\"s\":");    o += seg;
      o += F(",\"ml\":");     o += ml;
      o += F(",\"a\":");      o += l.substring(c[4] + 1, c[5]).toInt();
      o += F(",\"d\":");      o += l.substring(c[5] + 1).toInt();
      o += '}';
      ult[pos] = o;
      pos = (pos + 1) % N;
      if (cuantos < N) cuantos++;
    }
    f.close();
  }

  String j = F("{\"horaValida\":");
  j += hv ? F("true") : F("false");
  j += F(",\"hoy\":{\"riegos\":"); j += hoyR;
  j += F(",\"seg\":");  j += hoyS;
  j += F(",\"ml\":");   j += hoyMl;
  j += F("},\"total\":{\"riegos\":"); j += totR;
  j += F(",\"seg\":");  j += totS;
  j += F(",\"ml\":");   j += totMl;
  j += F("},\"ultimos\":[");
  for (int i = 0; i < cuantos; i++) {               // del mas nuevo al mas viejo
    int idx = (pos - 1 - i + N) % N;
    if (i) j += ',';
    j += ult[idx];
  }
  j += F("]}");
  enviarJson(200, j);
}

// GET /api/reporte.json -> reporte completo pensado para una IA o un script.
// Nombres de campo claros, unidades en el nombre y alertas ya calculadas.
void manejarApiReporte() {
  const int N = 10;
  String ult[N];
  int cuantos = 0, pos = 0;
  long totR = 0, totS = 0, totMl = 0, hoyR = 0, hoyS = 0, hoyMl = 0, r24 = 0, ml24 = 0;
  long ultEp = 0, ultSeg = 0, ultMl = 0, ultA = 0, ultD = 0;
  String ultFecha, ultTipo;
  time_t ahora = time(nullptr);
  bool hv = horaValida();
  struct tm hoy;
  localtime_r(&ahora, &hoy);

  File f = LittleFS.open(ARCHIVO_REPORTE, "r");
  if (f) {
    f.readStringUntil('\n');
    while (f.available()) {
      String l = f.readStringUntil('\n');
      l.trim();
      if (l.length() < 5) continue;
      int c[6], k = 0;
      for (int i = 0; i < (int)l.length() && k < 6; i++) if (l[i] == ',') c[k++] = i;
      if (k < 6) continue;
      long ep  = l.substring(c[0] + 1, c[1]).toInt();
      String tp = l.substring(c[1] + 1, c[2]);
      long seg = l.substring(c[2] + 1, c[3]).toInt();
      long ml  = l.substring(c[3] + 1, c[4]).toInt();
      long a   = l.substring(c[4] + 1, c[5]).toInt();
      long d   = l.substring(c[5] + 1).toInt();
      totR++; totS += seg; totMl += ml;
      if (hv && ep > 0) {
        time_t te = ep;
        struct tm tr;
        localtime_r(&te, &tr);
        if (tr.tm_year == hoy.tm_year && tr.tm_yday == hoy.tm_yday) { hoyR++; hoyS += seg; hoyMl += ml; }
        if (ahora - ep <= 86400) { r24++; ml24 += ml; }
      }
      ultFecha = l.substring(0, c[0]); ultEp = ep; ultTipo = tp;
      ultSeg = seg; ultMl = ml; ultA = a; ultD = d;
      String o = F("{\"fecha\":\"");
      o += escaparJson(ultFecha);
      o += F("\",\"tipo\":\"");             o += (tp == "A") ? F("automatico") : F("manual");
      o += F("\",\"segundos\":");           o += seg;
      o += F(",\"ml\":");                   o += ml;
      o += F(",\"humedad_antes_pct\":");    o += a;
      o += F(",\"humedad_despues_pct\":");  o += d;
      o += '}';
      ult[pos] = o;
      pos = (pos + 1) % N;
      if (cuantos < N) cuantos++;
    }
    f.close();
  }

  // ---- alertas ya interpretadas (para que la IA no tenga que adivinar) ----
  String al;
  auto alerta = [&](const __FlashStringHelper* t) { if (al.length()) al += ','; al += '"'; al += t; al += '"'; };
  if (!sensorOk) alerta(F("Sensor de humedad desconectado o mal calibrado: no puede regar solo"));
  if (sensorOk && humedad < cfg.umbral && !cfg.autom) alerta(F("Tierra seca y el riego automatico esta apagado"));
  if (sensorOk && humedad < cfg.umbral / 2) alerta(F("Humedad muy baja"));
  if (totR > 0 && ultD - ultA < 3) alerta(F("El ultimo riego casi no subio la humedad: revisar deposito vacio, bomba o manguera"));
  if (r24 >= 8) alerta(F("Muchos riegos en 24 h: posible fuga, maceta sin retener agua o sensor mal puesto"));
  if (!hv) alerta(F("Sin hora de internet: las fechas del reporte pueden faltar"));

  String j;
  j.reserve(3500);
  j += F("{\"sistema\":\"riego-eco\",\"version\":\""); j += VERSION_FW;
  j += F("\",\"id\":\"");        j += NOMBRE_MDNS;
  j += F("\",\"planta\":\"");    j += escaparJson(cfg.planta);
  j += F("\",\"url\":\"http://"); j += NOMBRE_MDNS; j += F(".local/");
  j += F("\",\"ip\":\"");        j += (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : String();
  j += F("\",\"hora\":\"");      j += hv ? fechaTexto(ahora) : String();
  j += F("\",\"hora_valida\":"); j += hv ? F("true") : F("false");
  j += F(",\"modo_simulacion\":"); j += simulando ? F("true") : F("false");
  j += F(",\"encendido_hace_min\":"); j += millis() / 60000UL;
  j += F(",\"wifi\":{\"red\":\""); j += escaparJson(WiFi.SSID());
  j += F("\",\"senal_dbm\":");   j += (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0;
  j += F("},\"sensor\":{\"ok\":"); j += sensorOk ? F("true") : F("false");
  j += F(",\"humedad_pct\":");   j += sensorOk ? String(humedad) : String(F("null"));
  j += F(",\"lectura_cruda\":"); j += lecturaCruda;
  j += F(",\"tierra\":\"");
  j += !sensorOk ? F("desconocida") : (humedad < cfg.umbral ? F("seca") : (humedad > 80 ? F("muy mojada") : F("bien")));
  j += F("\"},\"riego\":{\"automatico\":"); j += cfg.autom ? F("true") : F("false");
  j += F(",\"regando_ahora\":");  j += regando ? F("true") : F("false");
  j += F(",\"umbral_pct\":");     j += cfg.umbral;
  j += F(",\"duracion_s\":");     j += cfg.duracion;
  j += F(",\"espera_entre_riegos_s\":"); j += cfg.espera;
  j += F(",\"caudal_ml_min\":");  j += cfg.caudal;
  j += F(",\"puede_regar_en_s\":"); j += segundosParaPermitir();
  j += F("},\"hoy\":{\"riegos\":"); j += hoyR;
  j += F(",\"segundos\":");  j += hoyS;
  j += F(",\"ml\":");        j += hoyMl;
  j += F("},\"ultimas_24h\":{\"riegos\":"); j += r24;
  j += F(",\"ml\":");        j += ml24;
  j += F("},\"total\":{\"riegos\":"); j += totR;
  j += F(",\"segundos\":");  j += totS;
  j += F(",\"ml\":");        j += totMl;
  j += F("},\"ultimo_riego\":");
  if (totR == 0) j += F("null");
  else {
    j += F("{\"fecha\":\"");  j += escaparJson(ultFecha);
    j += F("\",\"hace_min\":");
    j += (hv && ultEp > 0) ? String((long)((ahora - ultEp) / 60)) : String(F("null"));
    j += F(",\"tipo\":\"");   j += (ultTipo == "A") ? F("automatico") : F("manual");
    j += F("\",\"segundos\":"); j += ultSeg;
    j += F(",\"ml\":");       j += ultMl;
    j += F(",\"humedad_antes_pct\":");   j += ultA;
    j += F(",\"humedad_despues_pct\":"); j += ultD;
    j += '}';
  }
  j += F(",\"humedad_por_dia\":[");             // para graficas: promedio diario
  for (int i = 0; i < nDiasHum; i++) {
    if (i) j += ',';
    j += F("{\"fecha\":\"");      j += diasHum[i];
    j += F("\",\"promedio_pct\":"); j += cuentaHum[i] ? String((sumaHum[i] + cuentaHum[i] / 2) / cuentaHum[i]) : String(F("null"));
    j += F(",\"muestras\":");      j += cuentaHum[i];
    j += '}';
  }
  j += ']';
  j += F(",\"ultimos_riegos\":[");
  for (int i = 0; i < cuantos; i++) {
    int idx = (pos - 1 - i + N) % N;
    if (i) j += ',';
    j += ult[idx];
  }
  j += F("],\"alertas\":[");  j += al;
  j += F("]}");
  enviarJson(200, j);
}

// GET /reporte.csv -> descarga del reporte completo
void manejarReporteCsv() {
  File f = LittleFS.open(ARCHIVO_REPORTE, "r");
  if (!f) {
    server.send(200, F("text/csv"), F("fecha,epoch,tipo,segundos,ml,humedad_antes,humedad_despues\n"));
    return;
  }
  server.sendHeader(F("Content-Disposition"), F("attachment; filename=\"reporte_riego.csv\""));
  server.streamFile(f, F("text/csv"));
  f.close();
}

// POST /borrarReporte
void manejarBorrarReporte() {
  LittleFS.remove(ARCHIVO_REPORTE);
  LittleFS.remove("/riegos_anterior.csv");
  borrarHumedad();
  Serial.println(F("[Riego] Reporte borrado"));
  enviarJson(200, F("{\"ok\":true}"));
}

// Llena el reporte con 3 dias de riegos inventados segun el escenario
void generarHistorial() {
  LittleFS.remove(ARCHIVO_REPORTE);
  time_t ahora = time(nullptr);
  int seg = cfg.duracion > 0 ? cfg.duracion : 10;
  int ml = (long)cfg.caudal * seg / 60;
  // riegos "normales": uno cada 6-9 horas en los ultimos 3 dias
  time_t t = ahora - 72L * 3600;
  int ultimos = (escenario == 5) ? 9 : 0;           // muchos riegos al final
  time_t limite = ahora - (ultimos ? 12L * 3600 : 40L * 60);
  while (true) {
    t += (6 + random(0, 4)) * 3600L + random(0, 3600);
    if (t > limite) break;
    int antes = cfg.umbral - random(1, 6);
    registrarRiegoEn(t, random(0, 5) == 0 ? 'M' : 'A', seg, ml, antes, antes + random(15, 31));
  }
  for (int i = ultimos; i > 0; i--) {               // escenario 5: 9 riegos en 12 h
    time_t ti = ahora - i * 75L * 60 + random(0, 600);
    int antes = cfg.umbral - random(1, 4);
    registrarRiegoEn(ti, 'A', seg, ml, antes, antes + random(4, 9));
  }
  // humedad promedio de los ultimos 7 dias (hoy incluido) segun el escenario
  borrarHumedad();
  for (int d = 6; d >= 0; d--) {
    int base;
    switch (escenario) {
      case 2:  base = cfg.umbral + 18 - (6 - d) * 3; break;           // se va secando
      case 3:  base = cfg.umbral + 20 - (6 - d) * 5; break;           // cae fuerte: sin agua
      case 4:  base = cfg.umbral + 15; break;
      case 5:  base = cfg.umbral + 2;  break;                         // siempre al limite
      default: base = cfg.umbral + 18; break;
    }
    if (escenario == 4 && d == 0) continue;                           // sensor muerto hoy: sin datos
    long v = constrain(base + random(-4, 5), 3, 95);
    agregarHumedad(fechaDia(ahora - d * 86400L), v, d == 0 ? 60 : 144);
  }
  guardarHumedad();
  if (escenario == 3) {                             // deposito vacio: riega y no sube
    for (int i = 3; i > 0; i--) {
      int antes = cfg.umbral - random(8, 12);
      registrarRiegoEn(ahora - i * 25L * 60, 'A', seg, ml, antes, antes + random(0, 2));
    }
  }
}

// POST /simular  accion=on|off  escenario=0 (al azar) .. 5
void manejarSimular() {
  if (server.arg("accion") == "off") {
    if (regando) detenerRiego();
    simulando = false;
    Serial.println(F("[Sim] Simulacion apagada"));
    leerSensor();
    manejarRiego();
    return;
  }
  if (regando) detenerRiego();
  randomSeed(micros() ^ ESP.getChipId());
  escenario = server.arg("escenario").toInt();
  if (escenario < 1 || escenario > 5) escenario = random(1, 6);
  if (!horaValida()) {                              // sin internet: poner una hora para el reporte
    struct timeval tv = { SIM_BASE + (time_t)(millis() / 1000), 0 };
    settimeofday(&tv, nullptr);
  }
  if (cfg.planta == "Mi planta") {                  // nombre de ejemplo, distinto en cada ESP
    const char* nombres[] = {"Tomates", "Albahaca", "Chiles", "Lechugas", "Fresas", "Cilantro", "Hierbabuena", "Pepinos"};
    cfg.planta = nombres[(ESP.getChipId() + random(0, 8)) % 8];
    guardarConfig();
  }
  simulando = true;
  generarHistorial();
  switch (escenario) {
    case 2:  humSim = cfg.umbral - 15; break;       // seca: va a regar enseguida
    case 3:  humSim = cfg.umbral - 12; break;
    case 5:  humSim = cfg.umbral + 3;  break;
    default: humSim = cfg.umbral + 25; break;
  }
  humSim = constrain(humSim, 3.0f, 95.0f);
  huboRiego = false;
  Serial.printf("[Sim] Escenario: %s, planta: %s\n", NOMBRES_ESC[escenario], cfg.planta.c_str());
  leerSensor();
  manejarRiego();
}

void proyectoSetup() {
  pinMode(PIN_BOMBA, OUTPUT);
  digitalWrite(PIN_BOMBA, LOW);          // al arrancar, la bomba SIEMPRE apagada
  cargarConfig();
  configTime(ZONA_HORARIA, "pool.ntp.org", "time.google.com");   // hora por internet
  server.on("/riego", HTTP_GET, manejarRiego);
  server.on("/regar", HTTP_POST, manejarRegar);
  server.on("/ajustes", HTTP_POST, manejarAjustes);
  server.on("/calibrar", HTTP_POST, manejarCalibrar);
  server.on("/reporte", HTTP_GET, manejarReporte);
  server.on("/reporte.csv", HTTP_GET, manejarReporteCsv);
  server.on("/borrarReporte", HTTP_POST, manejarBorrarReporte);
  server.on("/api/reporte.json", HTTP_GET, manejarApiReporte);
  server.on("/simular", HTTP_POST, manejarSimular);
  cargarHumedad();
  leerSensor();
}

void proyectoLoop() {
  static unsigned long ultimaLectura = 0;
  static unsigned long ultimaMuestra = 0;
  static bool primeraMuestra = true;
  if (sensorOk && horaValida() && (primeraMuestra || millis() - ultimaMuestra >= 600000UL)) {   // cada 10 min
    primeraMuestra = false;
    ultimaMuestra = millis();
    agregarHumedad(fechaDia(time(nullptr)), humedad, 1);
    guardarHumedad();
  }
  if (millis() - ultimaLectura >= 1000) {        // medir cada segundo
    ultimaLectura = millis();
    if (simulando) {                               // la tierra se seca sola; al regar sube
      if (regando && escenario != 3) humSim = min(90.0f, humSim + 2.5f);
      else if (!regando)             humSim = max(3.0f, humSim - 0.08f);
    }
    leerSensor();
  }

  if (regando) {
    if (millis() - inicioRiego >= duracionRiegoMs) detenerRiego();
    return;
  }

  // Riego automatico: tierra seca + sensor bien + ya paso el tiempo de espera
  if (cfg.autom && sensorOk && millis() > 10000 && humedad < cfg.umbral && segundosParaPermitir() == 0) {
    iniciarRiego('A', cfg.duracion);
  }
}

// ---------------------------------------------------------------------------
// setup y loop
// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println(F("=== Sistema de riego + portal Wi-Fi ==="));

  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);       // apagado
  pinMode(PIN_BOTON, INPUT_PULLUP);

  if (!LittleFS.begin()) {
    Serial.println(F("[FS] Formateando LittleFS..."));
    LittleFS.format();
    LittleFS.begin();
  }

  // Wi-Fi: nosotros guardamos la red; el SDK no escribe en la flash
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.disconnect(false);
  char sufijo[6];
  snprintf(sufijo, sizeof(sufijo), "%04x", (unsigned)(ESP.getChipId() & 0xFFFF));
  NOMBRE_MDNS = String(PREFIJO_MDNS) + "-" + sufijo;
  Serial.printf("[Nombre] %s\n", NOMBRE_MDNS.c_str());
  WiFi.hostname(NOMBRE_MDNS);
  WiFi.softAPConfig(AP_IP, AP_IP, AP_MASCARA);
  WiFi.softAP(NOMBRE_MDNS, AP_PASS);      // la red se llama igual que su URL: riego-eco-XXXX
  Serial.printf("[AP] Red \"%s\" (clave %s) en http://%s\n", NOMBRE_MDNS.c_str(), AP_PASS, WiFi.softAPIP().toString().c_str());

  // Portal cautivo: todas las consultas DNS responden con 192.168.4.1
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", AP_IP);

  // mDNS: http://riego-eco-XXXX.local (se activa solo al conectarse al router)
  // y servicio "_riego._tcp" para que un script / IA encuentre TODOS los equipos
  if (MDNS.begin(NOMBRE_MDNS.c_str())) {
    MDNS.addService("http", "tcp", 80);
    MDNSResponder::hMDNSService srv = MDNS.addService(nullptr, "riego", "tcp", 80);
    if (srv) {
      MDNS.addServiceTxt(srv, "sistema", "riego-eco");
      MDNS.addServiceTxt(srv, "api", "/api/reporte.json");
      MDNS.addServiceTxt(srv, "version", VERSION_FW);
    }
    Serial.printf("[mDNS] http://%s.local\n", NOMBRE_MDNS.c_str());
  }

  configurarServidor();
  proyectoSetup();
  server.begin();
  Serial.println(F("[Web] Servidor listo"));

  if (cargarWifi()) {
    Serial.printf("[FS] Red guardada: \"%s\"\n", ssidGuardado.c_str());
    iniciarConexion(ssidGuardado, passGuardado, false);
  } else {
    Serial.printf("[FS] No hay red guardada. Conectate a %s para configurar.\n", NOMBRE_MDNS.c_str());
    estadoRed = SIN_CONFIG;
  }
}

void loop() {
  dns.processNextRequest();
  server.handleClient();
  MDNS.update();

  // Conexion pedida desde el portal: esperar a que termine la respuesta y el escaneo
  if (conexionPendiente && millis() - momentoPendiente > 300 && WiFi.scanComplete() != WIFI_SCAN_RUNNING) {
    conexionPendiente = false;
    iniciarConexion(ssidIntento, passIntento, true);
  }

  revisarConexion();
  revisarBoton();
  actualizarLed();

  if (reinicioPendiente && millis() - momentoReinicio > 500) {
    ESP.restart();
  }

  // ======================= AQUI VA TU PROYECTO =======================
  proyectoLoop();
  // ===================================================================
}
