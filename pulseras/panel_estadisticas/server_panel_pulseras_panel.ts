/**
 * ENTREGABLE PARA SERVER_PANEL - NO se ha copiado directamente al repo,
 * el usuario lo pega el mismo en:
 *   server_panel/src/routes/pulseras_panel.ts
 *
 * Y añade estas dos líneas en server_panel/src/server.ts:
 *   import pulserasPanel from './routes/pulseras_panel';
 *   ... (junto a los demas app.use)
 *   app.use('/pulseras-panel', pulserasPanel(bd));
 *
 * Usa la clase BD real (src/bd/bd_pool.ts) tal cual - mismo patron que
 * matricula.ts (factory function que recibe bd, prepared statements con
 * "?", bd.insertInto() para el alta simple). CORS ya esta abierto en
 * server.ts (cors() sin restricciones, o origin:'*' si DIP_BADAJOZ=1),
 * asi que llamar a esto desde panel.modularbox.com (dominio distinto de
 * panel2.modularbox.com) deberia funcionar sin configuracion extra.
 *
 * CAMBIO (agosto 2026): las personas ya NO se crean aqui. Ahora viven en
 * `safey_accesos` (tabla legacy compartida con otros servicios: Gym,
 * Padel, Piscina...), y se crean en el sistema Safey ya existente, no en
 * este panel. Este router pasa a tener un buscador sobre esa tabla en
 * vez de un alta.
 */
import {Router, type Request, type Response} from 'express';
import BD from '../bd/bd_pool';

export default function pulserasPanel(bd: BD) {
  const router = Router();

  // Buscar personas ya existentes en safey_accesos (por nombre o
  // apellidos) para asignarles una pulsera. Se limita a las personas del
  // usuario/servicio de este panel via idusuario (mandado por el PHP como
  // query param - viene de $idUser, variable de entorno del panel), para
  // no mezclar con las de otros servicios (gym, padel, etc.) que
  // comparten la misma tabla.
  router.get('/personas/buscar', async (req: Request, res: Response) => {
    const q = String(req.query.q || '').trim();
    const idUser = parseInt(String(req.query.idUser || ''), 10);
    if (!idUser) {
      res.status(400).json({error: 'Falta idUser'});
      return;
    }
    if (q.length < 2) {
      res.status(200).json({personas: []});
      return;
    }
    try {
      const like = `%${q}%`;
      const personas = await bd.query(
        `SELECT id, nombre, apellidos, dni
         FROM safey_accesos
         WHERE idusuario = ? AND borrado = 'n'
           AND (nombre LIKE ? OR apellidos LIKE ? OR dni LIKE ?)
         ORDER BY nombre
         LIMIT 20`,
        [idUser, like, like, like]
      );
      res.status(200).json({personas});
    } catch (error: any) {
      console.error('Error al buscar personas:', error);
      res.status(500).json({error: 'Error al consultar base de datos'});
    }
  });

  // Asignar (o reasignar) un rfid a una persona. Bloquea si esa pulsera
  // la tiene puesta AHORA MISMO otra persona distinta - hay que quitarla
  // primero (ver /personas/quitar-rfid) antes de poder reasignarla.
  router.post('/personas/asignar-rfid', async (req: Request, res: Response) => {
    const {idPersona, rfid} = req.body;
    if (!idPersona || !rfid) {
      res.status(400).json({error: 'Falta elegir persona o rfid'});
      return;
    }
    try {
      const enUso = await bd.query(
        `SELECT p.nombre, p.apellidos
         FROM rfid_pulseras_asignaciones asg
         JOIN safey_accesos p ON p.id = asg.id_persona
         WHERE asg.llavepinserial = ? AND asg.fecha_hasta IS NULL AND asg.id_persona <> ?
         LIMIT 1`,
        [rfid, idPersona]
      );
      if (enUso && enUso.length > 0) {
        const nombreActual = `${enUso[0].nombre} ${enUso[0].apellidos || ''}`.trim();
        res.status(409).json({error: `Esta pulsera ya la está usando: ${nombreActual}. Quítasela primero.`});
        return;
      }

      await bd.query(
        `UPDATE rfid_pulseras_asignaciones SET fecha_hasta = NOW()
         WHERE fecha_hasta IS NULL AND id_persona = ?`,
        [idPersona]
      );
      await bd.query(
        `INSERT INTO rfid_pulseras_asignaciones (id_persona, llavepinserial, fecha_desde)
         VALUES (?, ?, NOW())`,
        [idPersona, rfid]
      );
      res.status(200).json({ok: true});
    } catch (error: any) {
      console.error('Error al asignar rfid:', error);
      res.status(500).json({error: 'Error al actualizar base de datos'});
    }
  });

  // Quitar la pulsera a una persona (sin asignarle otra)
  router.post('/personas/quitar-rfid', async (req: Request, res: Response) => {
    const {idPersona} = req.body;
    if (!idPersona) {
      res.status(400).json({error: 'Falta el id de la persona'});
      return;
    }
    try {
      await bd.query(
        `UPDATE rfid_pulseras_asignaciones SET fecha_hasta = NOW()
         WHERE fecha_hasta IS NULL AND id_persona = ?`,
        [idPersona]
      );
      res.status(200).json({ok: true});
    } catch (error: any) {
      console.error('Error al quitar rfid:', error);
      res.status(500).json({error: 'Error al actualizar base de datos'});
    }
  });

  return router;
}
