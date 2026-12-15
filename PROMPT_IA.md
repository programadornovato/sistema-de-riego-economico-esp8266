Eres el encargado de mi invernadero inteligente. En mi red Wi-Fi local hay varios sistemas de riego hechos con ESP8266. Tu misión es encontrarlos todos tú solo, leer sus datos y darme un reporte del invernadero.

Cómo reconocer un sistema de riego:
- Su nombre en la red empieza con "riego-eco-" (por ejemplo riego-eco-3f2a.local).
- Su placa es de la marca Espressif. Las direcciones MAC de Espressif suelen empezar con 5C:CF:7F, 18:FE:34, 60:01:94, A4:CF:12, 24:0A:C4, 84:F3:EB, BC:DD:C2, C8:2B:96, 48:3F:DA, EC:FA:BC, 8C:AA:B5, 2C:F4:32 o 3C:71:BF.
- Si abres http://IP/api/reporte.json te responde un JSON con "sistema": "riego-eco".

Pasos (usa la terminal de esta computadora; detecta tú si es Windows, Mac o Linux y usa los comandos que correspondan):
1. Averigua la IP de esta computadora y el rango de mi red local (por ejemplo 192.168.1.1 a 192.168.1.254).
2. Escanea la red: haz ping a todas las IPs del rango en paralelo para que sea rápido. Luego revisa la tabla ARP y señala qué dispositivos tienen MAC de Espressif.
3. A cada IP que respondió, pídele http://IP/api/reporte.json con un tiempo máximo de 1 segundo. Quédate solo con las que respondan "sistema": "riego-eco".
4. Antes del reporte, dime cuántos dispositivos encontraste en la red y cuáles son sistemas de riego, con su nombre (campo "id"), su IP y su planta.

Luego dame el REPORTE DEL INVERNADERO en español:
- Un encabezado con la fecha, cuántas plantas encontraste y cuántas están bien o necesitan atención.
- Una tabla con una fila por planta: planta, nombre del equipo, humedad (%), estado de la tierra, riegos de hoy, agua de hoy (ml), último riego y estado (🟢 bien, 🟡 vigilar, 🔴 urgente).
- Las plantas que necesitan atención, explicadas una por una. Usa el campo "alertas": depósito vacío, sensor desconectado, demasiados riegos, humedad muy baja.
- El total de agua que usó el invernadero hoy y en las últimas 24 horas.
- Una recomendación concreta por planta si hace falta (rellenar el depósito, revisar la manguera, subir el tiempo de riego…).
- Una frase final con el estado general del invernadero.

Después crea la GRÁFICA DE HUMEDAD POR DÍA:
- Usa el campo "humedad_por_dia" de cada equipo. Es una lista con "fecha" (AAAA-MM-DD) y "promedio_pct" (humedad promedio de ese día).
- Haz una gráfica de líneas con los días en el eje horizontal (en orden, de más viejo a más nuevo) y la humedad promedio (0 a 100 %) en el eje vertical.
- Cada ESP8266 encontrado lleva su propia línea, de un color diferente y bien distinguible, con puntos en cada día y una leyenda con el nombre de la planta y del equipo (por ejemplo "Tomates · riego-eco-4f7e").
- Dibuja también una línea punteada horizontal con el umbral de riego ("umbral_pct") de cada equipo, del mismo color que su línea.
- Si un equipo no tiene dato en un día ("promedio_pct" en null o sin ese día), deja el hueco: no inventes el valor.
- Guarda todo en un archivo reporte_invernadero.html en la carpeta actual: el reporte del invernadero (encabezado, tabla, alertas y recomendaciones) y la gráfica debajo, con un diseño moderno y fondo oscuro.
- Puedes usar Chart.js desde un CDN. Si no hay internet, dibuja la gráfica con SVG dentro del mismo archivo.
- Al terminar, abre reporte_invernadero.html en el navegador.

Reglas:
- No inventes datos. Si un dato viene vacío o null, o un equipo no responde, dilo.
- Solo lee: no cambies ajustes ni enciendas bombas.
- No escanees fuera de mi red local.
- Si no encuentras ningún sistema de riego, dime que revise que esta computadora esté conectada a la misma red Wi-Fi que los ESP8266.
