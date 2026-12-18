/**
 * ENTREGABLE PARA SERVER_PANEL - NO se ha copiado directamente al repo,
 * el usuario lo pega él mismo en `server_panel/src/routes/safey_panel.ts`,
 * sustituyendo el bloque actual de las líneas ~1657-1687 (la ruta
 * `/save-rfid-access` tal como está hoy, más el stub sin terminar de
 * `/state-albergue/:id` que ya estaba ahí - ese no se toca, se deja
 * igual, solo se pega ESTO justo antes de `export default router;`).
 *
 * Cambios respecto a la version actual:
 *  1) /save-rfid-access ahora espera `idNodo` (numero) en vez de `placa`
 *     (texto) en el body, y lo guarda en la columna `idNodo` de
 *     rfid_pulseras_lecturas (ver MIGRACION 4 de esquema_bd.sql - hay
 *     que ejecutar esa migración de BD ANTES de desplegar este cambio,
 *     si no, el INSERT fallará porque la columna `placa` seguiria
 *     siendo NOT NULL y ya no se estaria mandando).
 *  2) Ruta NUEVA /save-estado-nodo: recibe solo `idNodo` y hace INSERT
 *     en la tabla nueva `rfid_estado` (también de la MIGRACION 4). Ya
 *     no se manda mas el heartbeat como una lectura falsa con
 *     rfid='HEARTBEAT' a /save-rfid-access - por eso esa ruta ya no
 *     necesita seguir aceptando eso, ha quedado mas simple.
 */

router.post('/save-rfid-access', async (req, res) => {
  console.log(new Date().toISOString() + ' /save-rfid-access');
  console.log(req.body, 'save-rfid-access');

  const {idNodo, rfid, timestamp} = req.body;

  if (!idNodo || !rfid || !timestamp) {
    res.status(400).json({error: 'Faltan parámetros requeridos'});
    return;
  }

  try {
    const fechaEvento = new Date(timestamp * 1000);

    await bd.query(`INSERT INTO rfid_pulseras_lecturas (idNodo, rfid, fecha_evento) VALUES (?, ?, ?)`, [idNodo, rfid, fechaEvento]);

    res.status(200).send('OK');
  } catch (error) {
    console.error('Error al guardar lectura RFID:', error);
    res.status(500).json({error: 'Error al insertar en base de datos'});
  }
});


router.post('/save-estado-nodo', async (req, res) => {
  console.log(new Date().toISOString() + ' /save-estado-nodo');
  console.log(req.body, 'save-estado-nodo');

  const {idNodo} = req.body;

  if (!idNodo) {
    res.status(400).json({error: 'Falta idNodo'});
    return;
  }

  try {
    await bd.query(`INSERT INTO rfid_estado (idNodo) VALUES (?)`, [idNodo]);
    res.status(200).send('OK');
  } catch (error) {
    console.error('Error al guardar estado de nodo:', error);
    res.status(500).json({error: 'Error al insertar en base de datos'});
  }
});

router.get('/state-albergue/:id', async (req, res) => {
  console.log('/state-albergue/:id');
  const idNodo = req.params.id;
  console.log(idNodo);
  // Return a random boolean value
  const randomState = Math.random() < 0.5;
  res.send(randomState);
});
