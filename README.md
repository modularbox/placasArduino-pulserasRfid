# Pulseras — registro de accesos (solo estadísticas)

Cada placa lee la pulsera/tarjeta de su lector y envía el dato a una
API real, para llevar estadística de accesos. **Esto no abre puertas
ni valida nada** — solo registra qué pulsera pasó y cuándo.

## Hardware

- **Kincony KC868-A2** (ESP32-S), una placa por ubicación.
- Lector conectado al terminal **A+/B-** (RS485) de la placa. Tras el
  transceptor RS485 (MAX13487) de la propia KC868-A2, el dato llega en
  digital normal por **GPIO35**.
- Conexión a internet por **Ethernet nativo** (LAN8720 por RMII) — no
  por WiFi ni SIM/4G.

## Historia rápida (por qué está montado así)

Se probó primero un diseño con módulos DTWONDER (relés IoT
comerciales, no programables) reenviando el RS485 en crudo a un puente
Docker (carpeta `../docker/`, en la raíz del repo). Se abandonó: el
problema de identificar de forma fiable qué DTWONDER físico mandaba
cada trama (sin depender de IP, que puede repetirse entre ubicaciones)
no tenía solución sin más hardware. La carpeta `../docker/` se queda
en el repo pero no está en uso.

**El diseño activo es este**: cada Kincony corre su propio firmware
ESP32, que ya sabe su propio nombre (variable `nombrePlaca`) y lo
manda en cada envío — así que, a diferencia del diseño con DTWONDER,
**no hace falta identificar la placa por IP en ningún sitio**. Cada
placa se basta a sí misma.

## Carpeta `firmware/`

- **`control_acceso_rfid/`** — el firmware de producción. Esto es lo
  que se sube a cada Kincony.
- **`test_lector_serie/`**, **`test_lector_mqtt/`**, **`test_pin_digital/`**
  — sketches de diagnóstico usados para localizar el pin real de datos
  del lector (GPIO35) y confirmar el formato de la trama. No hace falta
  tocarlos para dar de alta una placa nueva; se quedan como referencia
  por si algún día hay que depurar un lector que no responde.

## Los dos lectores soportados

Una misma ubicación tiene **uno u otro, nunca los dos a la vez** — pero
el firmware no necesita saber de antemano cuál es: lo detecta solo,
mirando el primer byte de cada mensaje que llega. Así que si algún día
cambian el lector físico de una ubicación, no hace falta volver a
programar la placa.

### Lector antiguo (ingeniería inversa, no documentado)

No tiene manual — el formato de trama se sacó capturando bytes reales,
no de una hoja de especificaciones. Lo confirmado hasta ahora:

- Trama de **longitud fija: 14 bytes**.
- Empieza siempre con el byte `0xA6`.
- Los primeros 7 bytes (`a6 00 0c 01 40 01 04`) son **siempre iguales**
  pase lo que pase la pulsera que se lea — es cabecera/protocolo fijo,
  no identifican a la pulsera.
- Los últimos 7 bytes sí cambian según la pulsera.

El firmware coge **la trama completa de 14 bytes tal cual** (cabecera
incluida) y la manda como `rfid` en hexadecimal — no separa la cabecera
del identificador real. Si en el futuro hace falta comparar este valor
contra otro sistema/base de datos, tenlo en cuenta: puede que haga
falta quedarse solo con una parte de esos 14 bytes en vez del bloque
entero.

### Lector R35 (QR + RFID)

Manual del fabricante en mano (viene impreso con la unidad). Solo se
usa la parte RFID — este lector también sabe leer códigos QR, pero eso
no nos interesa para este proyecto y se descarta sin guardar ni enviar
nada.

- Manda **texto plano** terminado en `\r\n`, no una trama binaria.
- Una tarjeta leída llega como su UID en hexadecimal (ej. `6A1ADC66`,
  8 caracteres). El firmware acepta como lectura válida únicamente
  cadenas de exactamente 8 caracteres hexadecimales — cualquier otra
  cosa (contenido de un QR, etc.) se descarta.
- **Antes de conectarlo la primera vez, hay que escanear con el propio
  lector (enseñándole el QR impreso en su manual, como si fuera una
  tarjeta más) estos dos códigos:**
  - `R_CMD_OUTPUT_RS485-PLAIN` — activa la salida por RS485 en texto
    plano. De fábrica el R35 sale en modo USB, no RS485 — sin este
    paso no manda nada por el cable. Ojo con el nombre exacto: es
    "-PLAIN", no "-PLUS" (fácil de confundir a simple vista en el
    manual).
  - `R_CMD_BAUD_9600` — baja el baudrate a 9600 (de fábrica viene a
    115200). Imprescindible para que la detección automática
    funcione: los dos lectores tienen que hablar al mismo baudrate,
    porque el UART de la placa solo puede escuchar a una velocidad
    fija a la vez.
  **Después de escanear estos dos códigos, apaga y vuelve a encender
  la placa (corte de corriente completo, no solo un reset por
  software/Monitor Serie)** — se ha visto más de una vez que, tras
  reconfigurar el lector, la placa se queda sin detectar nada hasta
  que se le corta la corriente del todo.
- **La base de datos identifica cada pulsera por el valor de 14 bytes
  del lector antiguo, no por el UID de 4 bytes del R35** — así que el
  firmware no manda el UID del R35 tal cual, lo convierte antes.
  Comparando capturas reales de ambos lectores con las mismas
  tarjetas, se confirmó que la trama del lector antiguo es:
  `cabecera fija (7 bytes) + UID (4 bytes, en orden inverso al que da
  el R35) + 00 00 + 1 byte de checksum (XOR de los 13 bytes
  anteriores)`. La función `reconstruirTramaAntigua()` hace esta
  conversión, así que el valor que llega a la API es idéntico venga
  de la placa que venga.
  - El orden invertido del UID depende del ajuste "card number
    forward/reverse output" del propio R35 — si en el futuro da los
    bytes en el orden "normal" en vez de invertido (p.ej. tras un
    reset de fábrica), habrá que quitar la inversión en esa función.
- **Solo lee tarjetas de 13,56MHz (Mifare) de forma fiable.** Se probó
  con varias unidades y ninguna detectó nunca tarjetas de 125KHz,
  aunque la ficha técnica dice que también las soporta — parece un
  límite real de estas unidades, no un fallo de configuración. Si hay
  pulseras de 125KHz en circulación, no las va a leer este lector.
- Se probaron también el **EP8280-NFC** y el **NETUM NT-EM61** como
  alternativas, pero las unidades que se compraron son variante
  **USB únicamente** (sin salida RS485/RS232/TTL real) — y la Kincony
  no puede hacer de USB Host (el ESP32 que lleva no tiene ese hardware
  en el chip), así que esos dos quedan descartados salvo que se
  consiga pedir a esos mismos vendedores una variante con salida
  RS485/TTL de verdad.

**Caso ya resuelto (2026-08-04):** hubo una temporada en la que el
`rfid` que mandaba una pulsera concreta no coincidía con el que había
guardado en la base de datos propia. Se investigó a fondo (búsqueda de
relación de bits/bytes, bug de parsing, glitch de RS485...) y al final
**no era un bug del lector ni del firmware** — el valor guardado en la
base de datos estaba mal. Si vuelve a pasar algo parecido, empieza por
ahí antes de sospechar del hardware.

## Envío a la API y cola de reintento

- POST a `https://panel2.modularbox.com/safey-panel/save-rfid-access`
  con `{ "placa": nombrePlaca, "rfid": "...", "timestamp": ... }`.
- Si no hay conexión o falla el envío, el registro se guarda en flash
  (LittleFS, `/pendientes.jsonl`) y se reintenta solo cada 10 segundos
  hasta conseguir enviarlo — sobrevive incluso a un corte de luz.
- **Importante:** la conexión HTTPS se cierra explícitamente
  (`httpClient.stop()`) después de cada intento. Sin eso, de vez en
  cuando el siguiente envío intentaba reusar una conexión ya muerta y
  se quedaba colgado hasta expirar (`HTTP status: -3` en el Monitor
  Serie). Si alguna vez vuelves a ver ese `-3` de forma repetida,
  revisa que esa línea siga estando ahí.

## Dar de alta una placa nueva

No hay nada que registrar en ningún sitio externo (a diferencia del
diseño con DTWONDER). Solo:

1. Sube `control_acceso_rfid.ino` a la Kincony (el mismo firmware sirve
   para cualquiera de los dos lectores, no hay que elegir nada al
   compilar).
2. Cambia la variable `nombrePlaca` por el nombre de esa ubicación.
3. Los pines de Ethernet/RS485 son los mismos en todas las KC868-A2 —
   no hace falta tocarlos.
4. Si el lector de esa ubicación es el **R35**, antes de conectarlo
   recuerda escanear con él sus dos QR de configuración (modo RS485 y
   baudrate 9600 — ver sección de arriba) y luego dar un corte de
   corriente completo a la placa — si no, el firmware no va a
   entender nada de lo que mande, o puede que no detecte nada en
   absoluto hasta ese ciclo de corriente.

## Librerías necesarias (Arduino Library Manager)

- **ArduinoHttpClient** (Arduino)
- **ArduinoJson** (bblanchon)

`ETH.h`, `WiFi.h`, `WiFiClientSecure.h` y `LittleFS.h` vienen con el
paquete de placas ESP32.

Placa en el IDE: Herramientas > Placa > ESP32 Arduino > ESP32 Dev Module.

## Notas sueltas

- Al arrancar/resetear, el Monitor Serie muestra un par de líneas de
  caracteres rarísimos (tipo `⸮⸮⸮`) antes de que aparezca el primer
  mensaje del sketch. Es el propio bootloader del ESP32 imprimiendo a
  74880 baudios, antes de que el sketch inicie el puerto a 115200 —
  normal en todas las placas ESP32, no es ningún fallo.
