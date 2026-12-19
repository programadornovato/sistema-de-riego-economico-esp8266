# 🌱 Sistema de riego económico con ESP8266

Sistema de **riego automático por unos 3 USD por maceta (3.25 USD)** (comprando piezas para 10 sistemas por mayoreo), hecho con un **ESP8266 NodeMCU**, que es la placa con Wi-Fi más barata para este proyecto.

- Un **sensor de humedad** detecta cuando la tierra se seca, prende la **bomba** y riega sola.
- Guarda un **historial de cada riego** y la **humedad promedio de cada día**.
- Se configura **desde el celular**, sin programar nada.
- Puedes tener **varios en la misma red**: cada uno tiene su propio nombre (`riego-eco-XXXX`).
- Publica un **reporte en JSON** para que una **IA (Claude, DeepSeek o ChatGPT)** encuentre todos los equipos de tu red y te dé un reporte del invernadero con gráficas.

## 🎥 Video del proyecto

[![Ver el video en YouTube](https://img.youtube.com/vi/2r4nsCpmMqE/hqdefault.jpg)](https://www.youtube.com/watch?v=2r4nsCpmMqE)

👉 **[Ver el video en YouTube](https://www.youtube.com/watch?v=2r4nsCpmMqE)**

## 🔌 Diagrama de conexión

[![Diagrama de conexión](docs/diagrama.png)](https://programadornovato.github.io/sistema-de-riego-economico-esp8266/)

👉 **[Ver el diagrama interactivo con la lista de material y los pasos de armado](https://programadornovato.github.io/sistema-de-riego-economico-esp8266/)** (también está en [`docs/index.html`](docs/index.html)).

| Pieza | Conexión |
|---|---|
| Sensor de humedad resistivo de 4 patas (módulo LM393 + horquilla) | **AO → A0**, VCC → **3V3**, GND → **GND**, **D0 sin conectar** |
| Resistencia 1 kΩ | **D1** → base (B) del TIP122 |
| Transistor TIP122 | B ← resistencia, **C → bomba −**, **E → GND** |
| Mini bomba sumergible 3.3 V | + → **Vin**, − → colector (C) del TIP122 |
| Diodo 1N4007 + capacitor 100 nF | En paralelo con la bomba (franja del diodo hacia +) |
| Capacitor 470 µF 16 V | Entre **Vin** (+) y **GND** (−) |
| Capacitor 10 µF | Entre 3V3 (+) y GND (−) |

**No necesita fuente aparte:** todo se alimenta por el USB de la NodeMCU y la bomba toma los 5 V del pin **Vin** (en la NodeMCU V3 también sirve **VU**). Usa un cargador de celular de 1 A o más; el USB de una PC puede no alcanzar.

## 💾 Subir el programa sin instalar nada (archivo .bin)

1. Descarga [`bin/riego-eco_esp8266_4MB.bin`](bin/riego-eco_esp8266_4MB.bin).
2. Abre **https://esptool.spacehuhn.com/** en **Chrome o Edge** de computadora.
3. Conecta la NodeMCU con un cable USB **de datos**, pulsa **Connect** y elige el puerto (CP210x o CH340).
4. La primera vez, pulsa **Erase** para borrar la memoria (opcional).
5. En la dirección (offset) deja `0x0`, elige el `.bin` y pulsa **Program**.
6. Al terminar, pulsa el botón **RST** de la placa.

> Si no aparece el puerto, instala el driver **CP210x** o **CH340** según el chip USB de tu placa.

### O compilarlo con Arduino IDE

- Abre `ESP_SISTEMA_RIEGO_RESICLADO/ESP_SISTEMA_RIEGO_RESICLADO.ino`.
- Placa: **NodeMCU 1.0 (ESP-12E Module)**, core **esp8266 3.1.2**. No usa librerías externas.

## 📱 Primer uso

1. Con el celular, conéctate a la red **`riego-eco-XXXX`** (clave `12345678`). La página se abre sola, o entra a `http://192.168.4.1`.
2. Elige el Wi-Fi de tu casa y escribe la contraseña.
3. Ya conectado, entra desde cualquier dispositivo de tu casa a **`http://riego-eco-XXXX.local`**.
4. En **Ajustes y calibración**:
   - Ponle nombre a tu planta.
   - Calibra el sensor: horquilla al aire → **Seco**; horquilla en un vaso con agua → **Mojado**.
5. Activa **Regar solo cuando la tierra esté seca**.

`XXXX` son los últimos 4 caracteres del número de chip, así que cada placa tiene su propia red y su propia URL.

**Botón FLASH 5 segundos** = borra el Wi-Fi guardado y reinicia.

## 🤖 Reporte del invernadero con IA

Cada equipo publica su estado en `http://riego-eco-XXXX.local/api/reporte.json`:
- humedad;
- riegos de hoy y totales;
- agua usada;
- humedad promedio por día;
- alertas: depósito vacío, sensor desconectado, demasiados riegos, humedad muy baja.

Abre **Claude Code** (o un agente de terminal con DeepSeek o ChatGPT) en una computadora conectada al mismo Wi-Fi y pega el prompt de [`PROMPT_IA.md`](PROMPT_IA.md). La IA:
1. escanea tu red y encuentra todos los `riego-eco`;
2. te da una tabla con el estado de cada planta (🟢🟡🔴), alertas y recomendaciones;
3. genera una **gráfica de humedad por día**, con un color diferente por planta.

> El chat web de las IAs no sirve para esto: no puede ver tu red local. Tiene que ser una IA con acceso a la terminal de tu computadora.

### Modo simulación

Al final de la página hay una **rayita gris oculta**. Al tocarla aparecen:
- **Simular datos:** carga 3 días de riegos y 7 días de humedad con escenarios normal, tierra seca, depósito vacío, sensor desconectado o muchos riegos. Mientras simula, la bomba real no se enciende.
- **Borrar historial.**

## 📂 Archivos

| Archivo | Qué es |
|---|---|
| `ESP_SISTEMA_RIEGO_RESICLADO/ESP_SISTEMA_RIEGO_RESICLADO.ino` | Programa principal: portal Wi-Fi, riego automático, reporte, API |
| `ESP_SISTEMA_RIEGO_RESICLADO/pagina_wifi.h` | Página web del equipo (guardada en la flash) |
| `bin/riego-eco_esp8266_4MB.bin` | Binario listo para subir en la dirección `0x0` (NodeMCU 4 MB) |
| `docs/index.html` | Diagrama de conexión interactivo |
| `PROMPT_IA.md` | Prompt para que la IA genere el reporte del invernadero |
| `Riego_ESP8266_10_sistemas_USD.xlsx` | Presupuesto con productos, precios y links |

## 🧾 Lista de materiales y costos (mayoreo para 10 sistemas)

Comprando las piezas **para 10 sistemas por mayoreo**, cada sistema sale en **3.25 USD**.

| | USD |
|---|---:|
| Total del pedido (10 sistemas) | **32.47** |
| **Costo por sistema** | **3.25** |

| Componente | Compra (pzas.) | Pzas. por sistema | Sobrantes | Lote (USD) | Por sistema (USD) | Link |
|---|---:|---:|---:|---:|---:|---|
| ESP8266 NodeMCU V3 CH340 | 10 | 1 | 0 | 8.20 | 0.82 | [AliExpress](https://www.aliexpress.com/item/3256809096456166.html) |
| Bomba sumergible de 3 a 6 V | 10 | 1 | 0 | 3.60 | 0.36 | [AliExpress](https://www.aliexpress.com/item/3256808823632355.html) |
| Sensor de humedad de suelo | 10 | 1 | 0 | 8.44 | 0.84 | [AliExpress](https://www.aliexpress.com/item/1005012866443659.html) |
| Transistor TIP120 | 10 | 1 | 0 | 1.85 | 0.19 | [AliExpress](https://www.aliexpress.com/item/3256812068998650.html) |
| Capacitor de 10 µF y 50 V | 50 | 1 | 40 | 3.03 | 0.30 | [AliExpress](https://www.aliexpress.com/item/2251832478319241.html) |
| Diodo 1N4007 | 100 | 1 | 90 | 1.58 | 0.16 | [AliExpress](https://www.aliexpress.com/item/3256805880361832.html) |
| Resistencia de 1 kΩ y ¼ W | 100 | 1 | 90 | 1.04 | 0.10 | [AliExpress](https://www.aliexpress.com/item/3256806712416689.html) |
| Cables Dupont de 20 cm | 80 | 6 | 20 | 2.18 | 0.22 | [AliExpress](https://www.aliexpress.com/item/1005006205169394.html) |
| Tarjeta perforada de 7 × 9 cm | 10 | 1 | 0 | 2.55 | 0.26 | [AliExpress](https://www.aliexpress.com/item/1005007047145832.html) |
| **Total** | | | | **32.47** | **3.25** | |

**Cómo se calcula:**
- El costo por sistema reparte el precio de cada paquete completo entre los 10 sistemas, incluidas las piezas que sobran. Por ejemplo, se compran 80 cables y se usan 6 por sistema: para 10 sistemas se necesitan 60 y quedan 20 de repuesto.
- Los precios son estimados a **20 MXN por dólar** y **no incluyen envío ni impuestos**. Confirma en AliExpress las cantidades y las promociones.
- El **TIP120** funciona igual que el TIP122 del diagrama: es el mismo tipo de transistor Darlington, con las mismas patas B-C-E.
- El cargador USB de 5 V y los capacitores de 470 µF y 100 nF del diagrama no vienen en esta lista.

📥 Descarga el presupuesto: [`Riego_ESP8266_10_sistemas_USD.xlsx`](Riego_ESP8266_10_sistemas_USD.xlsx) · [Hoja en Google Sheets](https://docs.google.com/spreadsheets/d/1nsCVSoZKePWI4HP27_eKMIUtKLD_nXAt/edit?gid=670498799#gid=670498799)
