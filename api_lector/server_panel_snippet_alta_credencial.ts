/**
 * ENTREGABLE PARA SERVER_PANEL - NO se ha copiado directamente al repo,
 * el usuario lo pega él mismo en `server_panel/src/routes/safey_panel.ts`
 * (justo antes de `export default router;`, junto a las otras rutas
 * `/save-rfid-access` y `/save-estado-nodo`).
 *
 * Ruta nueva: /save-credencial-nueva
 *
 * La usa la placa de "alta" (api_lector/alta_credencial/alta_credencial.ino)
 * para dar de alta una credencial (pulsera/tarjeta) nueva en
 * rfid_pulseras_asignaciones con solo el número de serie
 * (`llavepinserial`) - sin cliente, tipo, color ni nombre todavía, para
 * que luego sea fácil rellenar el resto desde el Almacén de
 * Credenciales sin tener que teclear el serial a mano.
 *
 * Comprueba antes si ese `llavepinserial` YA existe - si es así, NO
 * inserta una fila duplicada, solo avisa con `yaExistia: true` (decisión
 * del usuario: pasar dos veces la misma pulsera por el lector de alta
 * no debe crear registros repetidos).
 *
 * No hace falta ninguna migración de BD para esto - usa
 * rfid_pulseras_asignaciones tal cual ya existe, solo con
 * `llavepinserial` relleno (el resto de columnas nullable se quedan a
 * NULL, `fecha_desde` coge su DEFAULT CURRENT_TIMESTAMP de siempre).
 */

router.post('/save-credencial-nueva', async (req, res) => {
  console.log(new Date().toISOString() + ' /save-credencial-nueva');
  console.log(req.body, 'save-credencial-nueva');

  const {llavepinserial} = req.body;

  if (!llavepinserial) {
    res.status(400).json({error: 'Falta llavepinserial'});
    return;
  }

  try {
    const existentes = await bd.query(
      `SELECT id FROM rfid_pulseras_asignaciones WHERE llavepinserial = ? LIMIT 1`,
      [llavepinserial]
    );

    if (existentes && existentes.length > 0) {
      // Ya estaba dada de alta - no se crea una fila duplicada.
      res.status(200).json({ok: true, yaExistia: true});
      return;
    }

    await bd.query(
      `INSERT INTO rfid_pulseras_asignaciones (llavepinserial) VALUES (?)`,
      [llavepinserial]
    );

    res.status(200).json({ok: true, yaExistia: false});
  } catch (error) {
    console.error('Error al dar de alta credencial:', error);
    res.status(500).json({error: 'Error al insertar en base de datos'});
  }
});
