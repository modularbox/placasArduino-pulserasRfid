# Puente DTWONDER -> API (pulseras)

Recibe por TCP los bytes en crudo que los módulos de relés DTWONDER
reenvían (reenvío transparente) desde sus lectores de pulseras por
RS485, interpreta la trama (byte de inicio `0xA6`, 14 bytes de
longitud) y hace un POST directo a la API con el resultado.

**Un solo contenedor y un solo puerto sirven para todas las placas**,
tengas 2 o 200. Cada placa se identifica por su **IP pública de
origen** — no hace falta abrir/redirigir ningún puerto en la ubicación
de cada placa, porque es el DTWONDER quien inicia la conexión hacia el
servidor (no al revés). Solo el servidor abre un puerto, una vez, para
siempre.

Probado en local: DTWONDER real conectando por IP conocida ->
identificado y enviado correctamente; conexión desde una IP no
registrada -> ignorada (para no mezclar datos con la placa
equivocada). Pendiente confirmar igual en el servidor Plesk definitivo.

**¿Vas a dar de alta una placa nueva (otra ubicación)?** Sigue
[GUIA_NUEVA_PLACA.md](GUIA_NUEVA_PLACA.md).

## Variables de entorno

| Variable  | Valor de ejemplo                                            | Qué es |
|-----------|----------------------------------------------------------------|--------|
| `PORT`    | `5000`                                                          | Único puerto que hay que publicar/abrir en el servidor. |
| `API_URL` | `https://panel2.modularbox.com/safey-panel/save-rfid-access`   | Endpoint al que se hace el POST con cada lectura. |
| `PLACAS`  | `203.0.113.5:ayuntamiento,203.0.113.9:casa-de-la-cultura`      | Lista `ip:nombre` separada por comas — la IP pública de cada ubicación. |

Cada registro se envía como:
```json
{ "placa": "ayuntamiento", "rfid": "a6000c...", "timestamp": 1785900000 }
```

## Cómo levantarlo

```bash
docker build -t pulseras-bridge .
docker run -d --name pulseras-bridge -p 5000:5000 \
  -e PORT=5000 \
  -e API_URL=https://panel2.modularbox.com/safey-panel/save-rfid-access \
  -e PLACAS="203.0.113.5:ayuntamiento,203.0.113.9:casa-de-la-cultura" \
  pulseras-bridge
```

## Cómo comprobar que funciona

```bash
docker logs -f pulseras-bridge
```

Al pasar una pulsera en cualquiera de las placas debería aparecer (con
el nombre de esa placa concreta delante):
```
[ayuntamiento] Conexion entrante desde <ip_publica>:<puerto>
[ayuntamiento] [RFID DETECTADO] rfid: ...
[ayuntamiento] POST https://panel2.modularbox.com/safey-panel/save-rfid-access -> status 200
```

Si una placa no está dada de alta en `PLACAS`, o se conecta con una IP
distinta a la registrada, se verá:
```
[IP DESCONOCIDA] Conexion desde <ip>:<puerto> no esta en PLACAS, se ignora.
```

## Configuración correspondiente en cada DTWONDER

Todos los DTWONDER apuntan al **mismo servidor y mismo puerto**. Usa el
script `configurar_dtwonder.sh` (ver
[GUIA_NUEVA_PLACA.md](GUIA_NUEVA_PLACA.md)), que ajusta en el DTWONDER
(`relay_connect` en `/api/v2/config.cgi`):

- `rs485.b`: `9600` (velocidad real del lector)
- `rs485.p`: `1` (Dingtian Binary)
- `tcpc.s`: IP o dominio del servidor Plesk donde corre este contenedor
- `tcpc.pt`: el mismo `PORT` de arriba, igual para todas las placas
- `transparent_transmission.en[0]`: `1`
- `transparent_transmission.src_chan[0]`: `3` (TCP-Client)
- `transparent_transmission.dst_chan[0]`: `0` (RS485)

## Importante: IP pública estable por ubicación

Este diseño asume que la IP pública de cada ubicación es estable (no
cambia). La mayoría de conexiones de edificios municipales/institucionales
la tienen. Si alguna ubicación tiene IP dinámica y cambia, hay que
actualizar su entrada en `PLACAS` con la IP nueva — si no, esa placa
dejará de identificarse (aparecerá como "IP DESCONOCIDA" en los logs,
no se mezclará con otra placa).

## Pendiente / a valorar

- Qué pasa si la API no responde (sin conexión, caída, etc.): ahora
  mismo el registro se pierde, solo queda el error en el log. Si hace
  falta que no se pierda ningún registro, se puede añadir una cola en
  disco (similar a la que hicimos en el firmware del ESP32) que
  reintente el envío más adelante.
