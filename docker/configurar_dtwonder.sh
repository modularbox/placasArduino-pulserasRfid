#!/bin/bash
# ---------------------------------------------------------------------------
# Configura un modulo DTWONDER para que reenvie (transparent_transmission)
# los datos del lector RS485 hacia el bridge Docker, y lo registra
# automaticamente en la base de datos del bridge (por numero de serie).
#
# Uso:
#   ./configurar_dtwonder.sh <IP_DEL_DTWONDER> <SERVIDOR> <PUERTO_RS485> <NOMBRE_PLACA> [IP_PUBLICA] [ADMIN_PORT] [ADMIN_TOKEN] [usuario] [contraseña]
#
# IP_PUBLICA: si no se indica, se detecta automaticamente con
# "curl ifconfig.me" - solo funciona bien si este script se ejecuta
# desde la MISMA red que el DTWONDER (por ejemplo, in situ en esa
# ubicacion). Si lo ejecutas desde otro sitio, pasala explicitamente.
#
# Ejemplo (placa del ayuntamiento, servidor en 203.0.113.10, puerto RS485 5000):
#   ./configurar_dtwonder.sh 192.168.1.100 203.0.113.10 5000 ayuntamiento
#
# Ejemplo indicando la IP publica a mano y el token de administracion:
#   ./configurar_dtwonder.sh 192.168.1.100 203.0.113.10 5000 ayuntamiento 203.0.113.5 5001 miToken
# ---------------------------------------------------------------------------

set -e

DTWONDER_IP="$1"
SERVIDOR="$2"
PUERTO="$3"
NOMBRE_PLACA="$4"
IP_PUBLICA="$5"
ADMIN_PORT="${6:-5001}"
ADMIN_TOKEN="$7"
USUARIO="${8:-admin}"
PASSWORD="${9:-admin}"

if [ -z "$DTWONDER_IP" ] || [ -z "$SERVIDOR" ] || [ -z "$PUERTO" ] || [ -z "$NOMBRE_PLACA" ]; then
  echo "Uso: $0 <IP_DEL_DTWONDER> <SERVIDOR> <PUERTO_RS485> <NOMBRE_PLACA> [IP_PUBLICA] [ADMIN_PORT] [ADMIN_TOKEN] [usuario] [contraseña]"
  exit 1
fi

echo "== Leyendo configuracion actual de $DTWONDER_IP =="
CONFIG_ACTUAL=$(curl -sf -u "$USUARIO:$PASSWORD" --max-time 10 "http://$DTWONDER_IP/api/v2/config.cgi")

if [ -z "$CONFIG_ACTUAL" ]; then
  echo "ERROR: no se pudo leer la configuracion. Revisa la IP, usuario y contraseña."
  exit 1
fi

SN=$(echo "$CONFIG_ACTUAL" | jq -r '.network.sn')
echo "Numero de serie detectado: $SN"

echo "== Preparando nueva configuracion =="
echo "   RS485: 9600 baudios, protocolo binario"
echo "   Reenvio transparente -> $SERVIDOR:$PUERTO"

CONFIG_NUEVA=$(echo "$CONFIG_ACTUAL" | jq -c \
  --arg servidor "$SERVIDOR" \
  --argjson puerto "$PUERTO" \
  '.relay_connect.rs485.b = 9600
   | .relay_connect.rs485.p = 1
   | .relay_connect.tcpc.s = $servidor
   | .relay_connect.tcpc.pt = $puerto
   | .transparent_transmission.en[0] = 1
   | .transparent_transmission.src_chan[0] = 3
   | .transparent_transmission.dst_chan[0] = 0')

echo "== Enviando nueva configuracion =="
RESPUESTA=$(curl -sf -u "$USUARIO:$PASSWORD" --max-time 10 -X POST \
  -H "Content-Type: application/json" \
  --data-binary "$CONFIG_NUEVA" \
  "http://$DTWONDER_IP/api/v2/config_set.cgi")

echo "Respuesta: $RESPUESTA"

echo "== Verificando =="
sleep 1
CONFIG_VERIFICADA=$(curl -sf -u "$USUARIO:$PASSWORD" --max-time 10 "http://$DTWONDER_IP/api/v2/config.cgi")
echo "$CONFIG_VERIFICADA" | jq '{rs485: .relay_connect.rs485, tcpc: .relay_connect.tcpc, transparent_transmission: .transparent_transmission}'

if [ -z "$IP_PUBLICA" ]; then
  echo "== Detectando IP publica de esta red (asumiendo que este script corre en la misma red que el DTWONDER) =="
  IP_PUBLICA=$(curl -sf --max-time 5 ifconfig.me)
  echo "IP publica detectada: $IP_PUBLICA"
fi

echo "== Registrando la placa en el bridge ($SERVIDOR:$ADMIN_PORT) =="
CABECERA_TOKEN=()
if [ -n "$ADMIN_TOKEN" ]; then
  CABECERA_TOKEN=(-H "X-Admin-Token: $ADMIN_TOKEN")
fi

curl -sf -X POST "${CABECERA_TOKEN[@]}" \
  -H "Content-Type: application/json" \
  -d "{\"sn\":\"$SN\",\"nombre\":\"$NOMBRE_PLACA\",\"ip\":\"$IP_PUBLICA\"}" \
  "http://$SERVIDOR:$ADMIN_PORT/registrar"
echo

echo
echo "Listo. La placa \"$NOMBRE_PLACA\" (sn=$SN, ip=$IP_PUBLICA) ya esta"
echo "registrada en el bridge y lista para recibir lecturas."
