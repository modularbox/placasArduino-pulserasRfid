# Cómo dar de alta una placa (DTWONDER) nueva

Todas las placas comparten **el mismo contenedor Docker y el mismo
puerto** — nunca hay que abrir un puerto nuevo ni levantar un
contenedor nuevo por ubicación. Cada placa se identifica por su **IP
pública**.

## 0. Averigua la IP pública de esa ubicación

Desde cualquier equipo conectado a la red de esa ubicación (o pídeselo
a quien esté allí):

```bash
curl ifconfig.me
```

Apunta esa IP — es la que identificará a esta placa.

## 1. Conecta el DTWONDER a la red de esa ubicación y averigua su IP local

- Conéctalo por Ethernet al router de esa ubicación.
- Por defecto trae la IP fija `192.168.7.1`. Si el router tiene DHCP
  activado y el DTWONDER también, puede que ya tenga una IP local
  distinta asignada — revisa la lista de dispositivos conectados del
  router, o prueba a acceder primero a `192.168.7.1`.

## 2. Configura el DTWONDER con el script

Desde la carpeta `docker/`:

```bash
./configurar_dtwonder.sh <IP_LOCAL_DEL_DTWONDER> <IP_O_DOMINIO_DEL_SERVIDOR_PLESK> <PUERTO>
```

El `<PUERTO>` es siempre el mismo para todas las placas (el `PORT` del
contenedor, por ejemplo `5000`) — no cambia de una placa a otra.

Ejemplo, para una placa nueva en el barrio del ayuntamiento, con el
servidor Plesk en `203.0.113.10`:

```bash
./configurar_dtwonder.sh 192.168.1.100 203.0.113.10 5000
```

El script:
- Lee la configuración actual del DTWONDER.
- Ajusta el RS485 a 9600 baudios (la velocidad real del lector).
- Activa el reenvío transparente RS485 → TCP-Client, apuntando al servidor y puerto indicados.
- Verifica que se aplicó correctamente y te muestra el resultado.

Si el usuario/contraseña del panel del DTWONDER no son los de fábrica (`admin`/`admin`), pásalos como 4º y 5º argumento:
```bash
./configurar_dtwonder.sh 192.168.1.100 203.0.113.10 5000 admin miContraseña
```

## 3. Añade esta placa a la lista del contenedor (en el servidor Plesk)

Solo hay que ampliar la variable `PLACAS` con `,ip_publica:nombre` y
reiniciar el mismo contenedor — no crear uno nuevo, no publicar ningún
puerto nuevo.

```bash
docker rm -f pulseras-bridge

docker run -d --name pulseras-bridge -p 5000:5000 \
  -e PORT=5000 \
  -e API_URL=https://panel2.modularbox.com/safey-panel/save-rfid-access \
  -e PLACAS="203.0.113.5:ayuntamiento,203.0.113.9:casa-de-la-cultura,203.0.113.14:nueva-ubicacion" \
  pulseras-bridge
```

(Si estás usando `docker-compose.yml`, añade la entrada nueva en
`PLACAS` y ejecuta `docker compose up -d --force-recreate`).

## 4. Comprueba que funciona

```bash
docker logs -f pulseras-bridge
```

Pasa una pulsera por el lector de esa ubicación y deberías ver (con el
nombre de esa placa concreta delante de cada línea):
```
[nueva-ubicacion] Conexion entrante desde 203.0.113.14:...
[nueva-ubicacion] [RFID DETECTADO] rfid: ...
[nueva-ubicacion] POST https://panel2.modularbox.com/safey-panel/save-rfid-access -> status 200
```

Si en vez de eso ves `[IP DESCONOCIDA] Conexion desde ...`, la IP
pública real de esa ubicación no coincide con la que pusiste en
`PLACAS` — corrígela y reinicia el contenedor otra vez.

Listo — esa placa ya está dada de alta, usando el mismo contenedor y el
mismo puerto que todas las demás.
