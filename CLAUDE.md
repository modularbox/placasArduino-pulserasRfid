# Pulseras RFID de Pescueza: instalación en producción

Este repositorio es para el portátil que se lleva a Pescueza el día de la instalación. Lo preparó Claude en el PC de la oficina el 18/12/2026. En el portátil no hay memoria de las conversaciones anteriores: todo lo que hace falta está aquí y en los archivos que se citan.

Tu papel: ayudar al usuario sobre el terreno. Si pega un log del Monitor Serie o una captura de Arduino Cloud o del panel, dile qué ves y si está bien, y si no, qué hacer. Usa las tablas de «Cómo leer el Monitor Serie» y «Si algo no sale».

## Reglas con este usuario (obligatorias)

- **Idioma y fechas:** responde siempre en español. Fechas en DD/MM/AAAA.
- **Cómo explicar:** en llano, con ejemplos y cifras, y con una recomendación clara en lugar de una lista de opciones.
- **Base de datos y panel, nunca:** no se tocan la base de datos, `server_panel`, `panel_modularbox` ni `web-services-react`. Si hace falta algo, das el SQL o el cambio y lo ejecuta el usuario (el SQL, en phpMyAdmin). Para comprobar, solo `SELECT`. Un `DELETE` o `UPDATE` va siempre precedido del `SELECT` que enseña qué filas toca.
- **Claves:**
  - No muestres, copies ni guardes la Secret Key de Arduino Cloud, contraseñas ni tokens.
  - Los `arduino_secrets.h` no están en el repo y no se suben nunca (`.gitignore`).
  - Si hace falta uno, lo rellena el usuario a mano desde el PDF de esa placa: tú no abras los PDF.
- **Git:** ni commit ni push salvo que el usuario lo pida.
- **Alcance:** haz solo lo que pida. Si ves un fallo antiguo, como mucho una línea.
- **Firmware:** el que se sube es `pulseras/firmware/control_acceso_rfid_v2/control_acceso_rfid_v2.ino`. No lo cambies salvo que el usuario lo pida: lo que se sube por Arduino Cloud va directo a una placa en producción.
- **Datos de prueba en producción:** nada de usuarios de prueba. Si hay que crear algo, que se llame «PRUEBA …» y se deja a la vista.

## Qué es el sistema

```
Lector RFID ──RS485 (A+/B−)──> Kincony KC868-A2 (ESP32)
                                  │ cable Ethernet + router con internet
                                  ├─> POST https://panel2.modularbox.com/safey-panel/save-rfid-access {idNodo, rfid, timestamp}
                                  ├─> POST https://panel2.modularbox.com/safey-panel/save-estado-nodo {idNodo}   ("sigo viva", cada 15 min)
                                  └─> Arduino Cloud (ver la placa en remoto y actualizarla por internet)
                                          ↓
                tablas rfid_pulseras_lecturas / nodo_estado  →  panel: Traking
```

- Solo registra quién pasa por cada sitio y cuándo. No abre puertas.
- Cada persona lleva una pulsera con una pegatina numerada del 001 al 150 (el «precinto»).
- Pescueza es el usuario 187 del panel, servicio 39 (Traking), nodos 201 a 210.

## Estado a 18/12/2026

- **Placas de Pescueza:**
  - Las 10 están instaladas, pero sin internet.
  - Seguramente llevan el código viejo (`pulseras/firmware/control_acceso_rfid_cloud_ota`), que pierde pasos cuando el router no tiene internet, cuando pasa un grupo seguido y tras un corte de luz.
  - Solo se pueden actualizar por Arduino Cloud, cuando tengan internet.
- **Firmware v2:** arregla todo eso. Probado el 18/12/2026 en la oficina con una placa igual:
  - Por USB: pasos normales, pulsera repetida, cable quitado (los pasos llegan después con la hora a la que pasaron) y cortes de luz. Todo bien.
  - Por Arduino Cloud, con la Thing del Consultorio médico:
    - compila (81 %) y la actualización llega;
    - la placa dice «Version recien actualizada» y 7 s después «Version nueva confirmada».
  - Sin probar en placa:
    - router encendido sin internet (solo en un simulador: el código viejo perdió 55 de 60 pasos, la v2 ninguno);
    - la vuelta atrás automática.
- **Consultorio médico (201):** su sketch de Arduino Cloud ya tiene la v2 con `ID_NODO = 201`. Cuando la placa salga ONLINE, basta con darle a subir.
- **Las otras 9:** su sketch de Arduino Cloud tiene todavía el código viejo. Hay que pegar la v2 y poner su número.
- **Placa de la oficina:** entra en Arduino Cloud con las claves del Consultorio. Tiene que estar **desenchufada**; si no, se pelea con la del Consultorio de Pescueza.
- **Panel:** los parches 6 y 7 (`pulseras/puesta_en_produccion/panel_traking_6.patch` y `panel_traking_7.patch`) no estaban en producción el 18/12. Los sube el usuario desde la oficina, no desde aquí. Lo que cambian está en `pulseras/puesta_en_produccion/LEEME.md`. Lo que más confunde sobre el terreno:
  - **Sin el parche 6**, el panel marca una placa «Online» solo 5 min después de su última señal, y la señal llega cada 15 min.
  - Así que una placa que funciona puede salir «Offline» en el panel.
  - Para saber la verdad: Arduino Cloud o la consulta 2 de `comprobar_produccion.sql`.

## Archivos

| Ruta | Qué es |
|---|---|
| `pulseras/firmware/control_acceso_rfid_v2/control_acceso_rfid_v2.ino` | **El firmware que se sube.** Vale para el editor web de Arduino Cloud y para el IDE por USB |
| `pulseras/firmware/control_acceso_rfid_v2/thingProperties.h`, `KinconyEthConnectionHandler.*` | Solo para grabar por USB. En Arduino Cloud cada Thing tiene los suyos |
| `pulseras/firmware/control_acceso_rfid_cloud_ota/` | Código viejo, el que seguramente llevan las placas. Solo de referencia |
| `pulseras/firmware/control_acceso_rfid/` | Original con SIM. No se usa en Pescueza |
| `pulseras/firmware/test_lector_serie/` | Enseña en hexadecimal cada byte que manda un lector. Para un lector que no lee |
| `pulseras/firmware/alta_pulseras_precinto/` | Sketch con el que se dieron de alta las 150 pulseras. No hace falta en la instalación |
| `pulseras/puesta_en_produccion/LEEME.md` | Guía corta del 18/12 (lo mismo que aquí, resumido) |
| `pulseras/puesta_en_produccion/comprobar_produccion.sql` | Consultas de comprobación, solo lectura |
| `pulseras/pegatinas/lista_precintos.csv` | Número de pegatina ↔ código de pulsera de las 150 (`precinto;rfid`) |
| `README.md` | Hardware y protocolo de los lectores en detalle |
| `pulseras/panel_estadisticas/`, `pulseras/registro_web/` | Historia del panel y web de autorregistro. No hacen falta para instalar |
| `api_lector/` | Placa de oficina para dar de alta pulseras pasándolas por el lector. No hace falta para instalar |
| `docker/` | Puente para los módulos DTWONDER, que se probaron y se abandonaron. No se usa |

El albergue es otro proyecto y no está en este repositorio.

## Las 10 placas

| ID_NODO | Sitio | Device en Arduino Cloud | PDF de claves |
|---|---|---|---|
| 201 | Consultorio médico | rfid_pescueza_consultorio_medico | pescueza cosultorio medico.pdf |
| 202 | Casa de la Cultura | rfid_pescueza_casa_cultura | pescueza casa cultura.pdf |
| 203 | Ayuntamiento | rfid_pescueza_ayuntamiento | pescueza ayuntamiento.pdf |
| 204 | Iglesia | rfid_pescueza_iglesia | pescueza iglesia.pdf |
| 205 | Sala Velatorio | (no se vio en la captura; buscar «velatorio») | pescueza sala velatorio.pdf |
| 206 | Cementerio | rfid_pescueza_cementerio | pescueza cementerio.pdf |
| 207 | Parque de la Laguna | **Pescueza Parque de la Laguna** (nombre distinto a las demás) | pescueza parque de la laguna.pdf |
| 208 | Pistas deportivas | rfid_pescueza_pistas_deportivas | pescueza pistas deportivas.pdf |
| 209 | Parque del Puente | rfid_pescueza_parque_del_puente | pescueza parque del puente.pdf |
| 210 | Albergue | rfid_pescueza_albergue | pescueza albergue.pdf |

- **200** = «TRAKING PESCUEZA», solo para pruebas sin placa. Nunca en una placa de Pescueza.
- **«placa kincony kc868 a4s pruebas»** es otro dispositivo de pruebas, no es de Pescueza.
- **Pistas deportivas (208)** se llama «PISTAS DE PORTIVAS» en la base de datos y por eso no sale en el mapa. Solo es el nombre.
- **Los PDF** no están en el repo: los lleva el usuario aparte. Solo hacen falta para grabar por USB.

## El día de la instalación

### Antes de salir de la oficina
1. Desenchufar la placa de la oficina.
2. Copiar los 10 PDF de claves al portátil, fuera del repo, o llevarlos en un USB.
3. En el portátil, dejar listo el plan B por USB y compilar una vez la v2:
   - Arduino IDE 2 con la placa **esp32 de Espressif 3.3.10** (la probada por USB).
   - Librerías **ArduinoIoTCloud 2.10.0**, **Arduino_ConnectionHandler 1.3.0** y **ArduinoJson 6.21.6**. ArduinoJson tiene que ser 6.x, no 7.
   - Placa: «ESP32 Dev Module».
4. Entrar en Arduino Cloud y en el panel desde el navegador del portátil.
5. **Si los pasos de prueba del 18/12 siguen en el Consultorio (201),** se pueden borrar antes de que empiece la gente. Primero que el usuario mire qué hay:
   ```sql
   SELECT id, rfid, fecha_evento, recibido_en FROM rfid_pulseras_lecturas
   WHERE idNodo = 201 AND fecha_evento >= '2026-12-18' AND fecha_evento < '2026-12-19';
   ```
   Si todo es de la prueba de la oficina:
   ```sql
   DELETE FROM rfid_pulseras_lecturas
   WHERE idNodo = 201 AND fecha_evento BETWEEN '2026-12-18 11:39:00' AND '2026-12-18 11:50:00';
   ```
   Si salen filas fuera de esa franja, ajustarla antes con el usuario.

### En cada sitio
1. Router con internet y cable de red a la placa. Para saber si el router tiene internet: conectar el móvil a su wifi y abrir una web.
2. En Arduino Cloud → Devices, la placa tiene que salir **ONLINE** en uno o dos minutos.
3. En su Thing, mirar la variable `estadoConexion`:
   - «Ethernet OK» a secas = código viejo.
   - «207 PARQUE DE LA LAGUNA - Ethernet OK» (su número y su sitio) = ya lleva la v2.
4. Actualizar:
   - **Consultorio:** abrir su Thing → Sketch y darle a subir. Ya tiene la v2 con el 201.
   - **Las demás:**
     1. Thing → Sketch.
     2. Borrar **todo** el `.ino` y pegar entero `control_acceso_rfid_v2.ino`.
     3. Cambiar `ID_NODO` por el de la tabla y dejar `CON_SIM` en 0.
     4. No tocar las otras pestañas.
     5. Subir **por internet** (no por puerto USB).
5. En la consola del editor tiene que salir «Over-The-Air update successfully completed».
6. **Durante el primer minuto tras actualizar:**
   - No desenchufar la placa ni pulsar reset.
   - No abrir el Monitor Serie: al abrirlo la placa se reinicia.
   - Si se reinicia antes de «Version nueva confirmada», vuelve sola a la versión anterior. No es grave: se vuelve a subir.
   - Para ver el log, abrir el Monitor Serie por USB **antes** de subir.
7. En uno o dos minutos, `estadoConexion` tiene que decir su número y su sitio. Si dice otro, el `ID_NODO` está mal: corregirlo y volver a subir.
8. Pasar una pulsera **asignada**. En Traking → Estadísticas (recargar con F5) tienen que salir el sitio, la persona y la hora correctos.

**Orden:** primero un sitio entero. Después, esperar al menos 30 minutos: en ese tiempo pasa una señal de «sigo viva» y se cierra el plazo de vuelta atrás. Comprobar que sigue mandando y luego hacer el resto. En la oficina se recomendó esperar un día entre la primera y las demás; estando allí, esto es lo razonable.

### Al terminar
- **Asignar las pulseras antes de que la gente pase** (Traking → Asignación pulseras). Los pasos de antes salen «(sin asignar)».
- **Pasar `comprobar_produccion.sql` en phpMyAdmin** (solo lee):

  | Consulta | Qué tiene que salir |
  |---|---|
  | 1 | 150 |
  | 2 | «minutos» por debajo de 16 en cada placa conectada |
  | 3 | la columna «aviso» vacía |
  | 4 | nada |

## Lectores y cables

- **Cableado:** el lector va al terminal **A+ / B−** de la placa. Si la placa está «Online» pero no lee, lo primero es cambiar A y B entre sí.
- **Teclado de pruebas de la oficina** (no es el de producción): blanco «4R+» → A+, verde «4R−» → B−, rojo 9-16 V, negro GND de la misma fuente.
- **R35 nuevo o reseteado**, antes de nada:
  1. Que lea con su propia cámara los QR de su manual `R_CMD_OUTPUT_RS485-PLAIN` (es PLAIN, no PLUS) y `R_CMD_BAUD_9600`.
  2. **Cortar la corriente del todo** y volver a encender.
- **Corte de corriente completo:** se ha visto varias veces que la placa deja de leer hasta que se le corta la corriente del todo. Un reset no basta.
- **Frecuencia:** el R35 solo lee pulseras de 13,56 MHz.
- **Formato del código:** el firmware detecta solo si el lector es el antiguo (trama binaria de 14 bytes que empieza por 0xA6) o el R35 (texto). En los dos casos el `rfid` que se envía es el mismo, 28 caracteres hexadecimales:
  - `a6000c01400104` + UID al revés (8) + `0000` + checksum XOR (2);
  - por ejemplo, `a6000c014001049e5ddca6000057` es la pegatina 001.
- **Para saber qué pegatina es un código del log:** buscarlo en `pulseras/pegatinas/lista_precintos.csv`.

## Cómo leer el Monitor Serie (115200 baudios)

| Mensaje | Qué significa |
|---|---|
| `Razon del ultimo reinicio: POWERON` | Encendido normal. `SW` = reinicio por software (también tras actualizar). `TASK_WDT` = algo se colgó y saltó el watchdog. `BROWNOUT` = alimentación floja. `PANIC` = fallo del firmware |
| `>>> ESTA PLACA ES: 201 - CONSULTORIO MEDICO` | El `ID_NODO` que lleva. Comprobar que es el del sitio |
| `Version recien actualizada: se dara por buena al conectar con Arduino Cloud` | Primer arranque tras actualizar por internet |
| `Version nueva confirmada` | La versión nueva se queda. Todo bien |
| `La version nueva no conecta con Arduino Cloud: se vuelve a la anterior` | En 30 min no conectó: vuelve sola a la anterior |
| `Comprobando si hay cable Ethernet...` → `Cable detectado, esperando IP por DHCP...` | Arranque. Espera al router hasta 90 s; el lector ya lee mientras |
| `No se detecta cable Ethernet.` → `ERROR: sin Ethernet. Reiniciando en 60s para reintentar...` | Sin cable o sin router. Si el cable vuelve en esos 60 s, sigue sin reiniciarse |
| `IP asignada: …` / `=== Modo ETHERNET ===` / `Listo. Esperando lector...` | Conectada y lista |
| `[RFID DETECTADO] rfid: a6000c…` | Ha leído una pulsera |
| `(la misma pulsera otra vez seguida: es el mismo paso, no se apunta)` | Normal: la misma pulsera en el mismo lector antes de 30 s cuenta una vez |
| `[DESCARTADO, no es una tarjeta] …` | Un QR o ruido del cable. Si sale todo el rato, revisar el cableado |
| `HTTP status: 200 (…)` | Enviado bien (un paso o la señal de «sigo viva») |
| `HTTP status: 400` + `La API no admite esta lectura, se descarta` | La API rechaza ese dato |
| `enviarRegistro: FALLO al conectar tras …ms` | Sin internet. Los pasos se quedan guardados y se reintentan cada 10 s |
| `Connected to Arduino IoT Cloud` / `Thing ID: …` | Conectada a Arduino Cloud |
| `TimeServiceClass::getRemoteTime cannot get time…`, `handle_SyncTime could not get valid time. Retrying now.` | Lo dice la librería de Arduino Cloud cuando se va internet. No pasa nada: el lector sigue leyendo y los pasos se guardan |
| `ERROR GRAVE: demasiado tiempo sin conseguir mandar nada con exito. Reiniciando...` | 45 min sin poder enviar nada: se reinicia sola. Normal si el router no tiene internet |
| `>>> Reinicio solicitado desde Arduino Cloud...` | Alguien puso `reiniciar` a true en Arduino Cloud |
| `AVISO: cola de lecturas llena` | No debería salir nunca: avisar |

## Si algo no sale

| Qué se ve | Qué es y qué hacer |
|---|---|
| OFFLINE en Arduino Cloud | Sin corriente, sin cable o router sin internet. Comprobar con el móvil que el router tiene internet y que el puerto de red de la placa tiene luces. Si sigue, USB y Monitor Serie |
| ONLINE en Arduino Cloud pero «Offline» en el panel | Normal sin el parche 6 (ver «Estado»). La consulta 2 dice los minutos desde la última señal |
| ONLINE pero no salen pasos | Lector sin configurar (R35: RS485-PLAIN y 9600), A y B cambiados o falta un corte de corriente completo. En el Monitor Serie: si no sale `[RFID DETECTADO]`, es el lector o el cable |
| Los pasos salen en otro sitio | `ID_NODO` equivocado. `estadoConexion` lo dice. Corregir y volver a subir |
| «(sin asignar)» | Pulsera sin asignar, o lector que da el código al revés. La columna «aviso» de la consulta 3 dice cuál |
| «HORA ADELANTADA» en la consulta 3 | Avisar: con Ethernet no debería pasar |
| No compila en el editor web | Pedir el error completo. Lo más probable es que a la Thing le falte una de las 4 variables (`estadoConexion` texto, `ultimaLecturaOk` texto, `lecturasEnCola` entero, `reiniciar` booleano de lectura y escritura) o que se haya cambiado `CON_SIM` a 1. En el editor web `CON_SIM` tiene que ser 0: allí hay dos librerías con el mismo `SSLClient.h` |
| Actualizada pero no vuelve a salir ONLINE | Esperar 30 min: vuelve sola a la versión anterior. Si sigue OFFLINE, plan B por USB |

## Plan B: grabar por USB

Solo si una placa no se puede actualizar por internet.

1. Abrir `pulseras/firmware/control_acceso_rfid_v2/control_acceso_rfid_v2.ino` en el Arduino IDE. Placa «ESP32 Dev Module», núcleo esp32 3.3.10.
2. Crear `pulseras/firmware/control_acceso_rfid_v2/arduino_secrets.h`. Lo rellena **el usuario** con el Device ID y la Secret Key del PDF de **esa** placa:
   ```cpp
   #define SECRET_DEVICE_LOGIN_NAME "Device ID del PDF"
   #define SECRET_DEVICE_KEY "Secret Key del PDF"
   ```
   Nunca dos placas con las mismas claves: se echan la una a la otra de Arduino Cloud.
3. Poner `ID_NODO` y dejar `CON_SIM` en 0. Subir con el Monitor Serie a 115200.
4. Por USB no hay nada que confirmar: no saldrá «Version recien actualizada». Es normal.
5. **Después,** pegar la v2 con el mismo `ID_NODO` en el sketch de su Thing en Arduino Cloud. Así una subida futura por internet no le devuelve el código viejo: Arduino Cloud no lee lo que lleva la placa, sube lo que tenga en su editor.

## Datos técnicos

- **Tablas:**
  - `rfid_pulseras_lecturas` (`idNodo`, `rfid`, `fecha_evento` = hora del paso, `recibido_en` = hora de llegada);
  - `nodo_estado` (`idNodo`, `recibido_en`), con las señales de «sigo viva»;
  - `rfid_pulseras_precintos` (`numero_precinto`, `rfid`), con las 150;
  - `rfid_pulseras_asignaciones` (`llavepinserial` = rfid, `id_persona`, `fecha_desde`, `fecha_hasta`);
  - `safey_accesos` (personas);
  - `safey_nodos` (`id` = `ID_NODO`, `idService` = 39).
- **Panel:** Traking → Nodos (`nodos/39`), Estadísticas (`estadisticastraking`), Asignación pulseras (`asignacionpulseras`).
- **`timestamp`:** segundos desde 1970 en UTC. La API lo pasa a hora de España.
- **Firmware v2:**
  - Lector por GPIO35 a 9600 baudios. Ethernet LAN8720.
  - Al arrancar espera 5 s a ver si hay cable y hasta 90 s a que el router dé IP. Sin cable, se reinicia a los 60 s.
  - Señal de «sigo viva» cada 15 min. Si pasan 45 min sin enviar nada, se reinicia. Watchdog de 6 min.
  - Filtro de pulsera repetida: 30 s.
  - Cada paso se guarda primero en la flash (`/pendientes.jsonl`) y solo se borra cuando la API lo confirma. Sobrevive a cortes de luz. Envía en tandas de 10 y reintenta cada 10 s.
  - Variables de Arduino Cloud cada 5 s. Plazo de vuelta atrás: 30 min.
- **Editor web de Arduino Cloud:** usa el núcleo esp32 2.0.17. El IDE local, el 3.3.10. El `.ino` lleva `#if ESP_ARDUINO_VERSION_MAJOR` donde cambian (`ETH.begin` y watchdog). En el editor web ocupa 1.070.589 bytes, el 81 % de lo que cabe para actualizar por internet.
- **Vuelta atrás:**
  - `verifyRollbackLater()` devuelve true, así que cada versión nueva llega «pendiente».
  - Se confirma con `esp_ota_mark_app_valid_cancel_rollback()` al conectar con Arduino Cloud.
  - Si no conecta en 30 min, o si se reinicia antes, el arranque del ESP32 vuelve a la versión anterior.
