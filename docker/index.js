const net = require('net');
const http = require('http');
const fs = require('fs');
const path = require('path');

// ---------------------------------------------------------------------------
// Puente DTWONDER -> API (varias placas, base de datos por numero de serie)
//
// Todas las placas fisicas (DTWONDER) se conectan, como cliente TCP, al
// MISMO puerto RS485_PORT de este servicio. Como es el DTWONDER el que
// inicia la conexion hacia el servidor, ninguna ubicacion necesita abrir
// ni redirigir ningun puerto en su router.
//
// Cada placa se identifica por su numero de serie (estable, no cambia
// nunca), guardado en una pequeña base de datos (fichero JSON en DB_PATH)
// junto con su nombre y su ultima IP conocida. Esa base de datos se
// alimenta mediante el endpoint HTTP POST /registrar (puerto ADMIN_PORT),
// que usa el script configurar_dtwonder.sh automaticamente al dar de
// alta o reconfigurar una placa - no hace falta editarla a mano.
//
// Cuando llega una conexion por RS485_PORT, se busca su IP de origen en
// la base de datos para saber que placa es. Si la placa cambia de IP,
// basta con volver a ejecutar configurar_dtwonder.sh (algo que de todas
// formas hay que hacer si cambia de red) para que se actualice sola.
// ---------------------------------------------------------------------------

const RS485_PORT = process.env.RS485_PORT || 5000;
const ADMIN_PORT = process.env.ADMIN_PORT || 5001;
const ADMIN_TOKEN = process.env.ADMIN_TOKEN || '';
const API_URL = process.env.API_URL || 'https://panel2.modularbox.com/safey-panel/save-rfid-access';
const DB_PATH = process.env.DB_PATH || '/data/placas_db.json';

const START_BYTE = 0xa6;
const RFID_FRAME_LENGTH = 14;

// ============================= BASE DE DATOS ==============================
// Estructura: { [numero_de_serie]: { nombre, ip, actualizado } }

function cargarDB() {
  try {
    return JSON.parse(fs.readFileSync(DB_PATH, 'utf8'));
  } catch {
    return {};
  }
}

function guardarDB(db) {
  fs.mkdirSync(path.dirname(DB_PATH), { recursive: true });
  fs.writeFileSync(DB_PATH, JSON.stringify(db, null, 2));
}

let db = cargarDB();

function buscarPorIp(ip) {
  const entrada = Object.entries(db).find(([, registro]) => registro.ip === ip);
  return entrada ? { sn: entrada[0], ...entrada[1] } : null;
}

// Quita el prefijo "::ffff:" que node antepone a las IPv4 sobre un socket IPv6
function normalizarIp(ip) {
  return ip.replace(/^::ffff:/, '');
}

// ===================== SERVIDOR HTTP DE ADMINISTRACION =====================
// POST /registrar { sn, nombre, ip } -> da de alta o actualiza una placa
// GET  /placas                        -> lista las placas registradas

function leerCuerpo(req) {
  return new Promise((resolve, reject) => {
    let body = '';
    req.on('data', (chunk) => { body += chunk; });
    req.on('end', () => resolve(body));
    req.on('error', reject);
  });
}

const adminServer = http.createServer(async (req, res) => {
  if (ADMIN_TOKEN && req.headers['x-admin-token'] !== ADMIN_TOKEN) {
    res.writeHead(401, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify({ error: 'No autorizado' }));
    return;
  }

  if (req.method === 'POST' && req.url === '/registrar') {
    let datos;
    try {
      datos = JSON.parse(await leerCuerpo(req));
    } catch {
      res.writeHead(400, { 'Content-Type': 'application/json' });
      res.end(JSON.stringify({ error: 'JSON invalido' }));
      return;
    }

    const { sn, nombre, ip } = datos;
    if (!sn || !nombre || !ip) {
      res.writeHead(400, { 'Content-Type': 'application/json' });
      res.end(JSON.stringify({ error: 'Faltan campos sn/nombre/ip' }));
      return;
    }

    db[sn] = { nombre, ip, actualizado: new Date().toISOString() };
    guardarDB(db);

    console.log(`[REGISTRO] sn=${sn} nombre="${nombre}" ip=${ip}`);
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify({ ok: true }));
    return;
  }

  if (req.method === 'GET' && req.url === '/placas') {
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify(db, null, 2));
    return;
  }

  res.writeHead(404, { 'Content-Type': 'application/json' });
  res.end(JSON.stringify({ error: 'No encontrado' }));
});

adminServer.listen(ADMIN_PORT, () => {
  console.log(`[ADMIN] Escuchando en el puerto ${ADMIN_PORT} (POST /registrar, GET /placas)`);
});

// ========================= ENVIO A LA API REAL =============================

async function enviarRegistro(nombrePlaca, rfid) {
  const payload = {
    placa: nombrePlaca,
    rfid,
    timestamp: Math.floor(Date.now() / 1000),
  };

  try {
    const respuesta = await fetch(API_URL, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload),
    });

    console.log(`[${nombrePlaca}] POST ${API_URL} -> status ${respuesta.status}`);
    if (!respuesta.ok) {
      const texto = await respuesta.text();
      console.error(`[${nombrePlaca}] Respuesta con error: ${texto}`);
    }
  } catch (err) {
    console.error(`[${nombrePlaca}] Error al enviar el registro:`, err.message);
  }
}

// Cada conexion (cada placa) tiene su propio buffer de acumulacion,
// independiente de las demas.
function crearProcesadorDeBytes(nombrePlaca) {
  let buffer = Buffer.alloc(0);

  return (chunk) => {
    buffer = Buffer.concat([buffer, chunk]);

    while (buffer.length >= RFID_FRAME_LENGTH) {
      const startIndex = buffer.indexOf(START_BYTE);

      if (startIndex === -1) {
        // Sin byte de inicio en lo que llevamos acumulado: basura, limpiar
        buffer = Buffer.alloc(0);
        break;
      }

      if (startIndex > 0) {
        // Descartar todo lo anterior al byte de inicio
        buffer = buffer.subarray(startIndex);
        continue;
      }

      if (buffer.length < RFID_FRAME_LENGTH) {
        // Aun no ha llegado la trama completa, esperar mas datos
        break;
      }

      const frame = buffer.subarray(0, RFID_FRAME_LENGTH);
      buffer = buffer.subarray(RFID_FRAME_LENGTH);

      const rfid = frame.toString('hex');
      console.log(`[${nombrePlaca}] [RFID DETECTADO] rfid: ${rfid}`);

      enviarRegistro(nombrePlaca, rfid);
    }
  };
}

// ===================== SERVIDOR TCP DEL REENVIO RS485 =======================

const server = net.createServer((socket) => {
  const ip = normalizarIp(socket.remoteAddress);
  const registro = buscarPorIp(ip);

  if (!registro) {
    console.error(`[IP DESCONOCIDA] Conexion desde ${ip}:${socket.remotePort} no esta registrada (ver GET /placas), se ignora.`);
    socket.destroy();
    return;
  }

  console.log(`[${registro.nombre}] Conexion entrante desde ${ip}:${socket.remotePort} (sn=${registro.sn})`);

  const procesarBytes = crearProcesadorDeBytes(registro.nombre);
  socket.on('data', procesarBytes);

  socket.on('error', (err) => {
    console.error(`[${registro.nombre}] Error en el socket:`, err.message);
  });

  socket.on('close', () => {
    console.log(`[${registro.nombre}] Conexion cerrada`);
  });
});

server.listen(RS485_PORT, () => {
  console.log(`[RS485] Escuchando en el puerto ${RS485_PORT}. Placas registradas: ${Object.keys(db).length}`);
});
