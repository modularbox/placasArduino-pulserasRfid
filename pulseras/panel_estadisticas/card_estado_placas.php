<?php
/**
 * Monitor de nodos: ultima vez que se ha tenido noticia de cada uno.
 * Para poder detectar en remoto un nodo que lleva tiempo sin responder,
 * sin tener que ir a verlo en persona.
 *
 * SEPTIEMBRE 2026: el "sigo vivo" ya no se cuela como una lectura falsa
 * en rfid_pulseras_lecturas (rfid='HEARTBEAT') - tiene su propia tabla
 * dedicada, rfid_estado (ver MIGRACION 4 de esquema_bd.sql y
 * control_acceso_rfid.ino). Un nodo cuenta como "con noticias recientes"
 * si ha mandado CUALQUIERA de las dos cosas: un heartbeat (rfid_estado)
 * o una lectura real (rfid_pulseras_lecturas) - se coge la mas reciente
 * de las dos por nodo.
 *
 * El nombre a mostrar se resuelve via safey_nodos.id (la clave
 * primaria - safey_nodos SÍ tiene una columna llamada "idNodo", pero
 * esa no existe en producción, solo en una copia local; se usa el id
 * de verdad), igual que en el resto de tablas de este proyecto.
 *
 * LIMITACION: solo puede avisar de nodos que YA han mandado algo alguna
 * vez. Un nodo que nunca ha llegado a conectar ni una sola vez (por
 * ejemplo, mal configurado desde el primer dia) no aparecera aqui en
 * absoluto - no hay ningun registro central de "que nodos deberian
 * existir" para poder avisar de esos.
 */

$nodosPorId = array_column(
  $db->query("SELECT id, nombre FROM safey_nodos;"),
  'nombre', 'id'
);

$nodos = $db->query("SELECT idNodo, MAX(ultimo) AS ultimo_contacto FROM (
    SELECT idNodo, MAX(recibido_en) AS ultimo FROM rfid_estado GROUP BY idNodo
    UNION ALL
    SELECT idNodo, MAX(fecha_evento) AS ultimo FROM rfid_pulseras_lecturas GROUP BY idNodo
  ) combinado
  GROUP BY idNodo
  ORDER BY ultimo_contacto DESC;");

function estadoNodo($ultimoContacto) {
  $minutos = (strtotime('now') - strtotime($ultimoContacto)) / 60;
  if ($minutos <= 30) return ['label' => 'OK', 'class' => 'success'];
  if ($minutos <= 120) return ['label' => 'Sin novedades hace un rato', 'class' => 'warning'];
  return ['label' => 'SIN CONTACTO - revisar', 'class' => 'danger'];
}
?>
<div class="card card-custom gutter-b" data-card="true">
  <div class="card-header">
    <div class="card-title">
      <h3 class="card-title align-items-start flex-column">
        <span class="card-label font-weight-bolder text-dark">Estado de los Nodos</span>
        <span class="text-muted mt-3 font-weight-bold font-size-sm">
          Última vez que se ha tenido noticia de cada nodo (lectura real o señal de "sigo viva" cada 15 min)
        </span>
      </h3>
    </div>
  </div>
  <div class="card-body">
    <?php if (empty($nodos)): ?>
      <div class="text-muted">Todavía no hay ningún nodo registrado.</div>
    <?php else: ?>
      <div class="table-responsive">
        <table class="table table-head-custom table-vertical-center">
          <thead>
            <tr>
              <th>Nodo</th>
              <th>Último contacto</th>
              <th>Estado</th>
            </tr>
          </thead>
          <tbody>
            <?php foreach ($nodos as $n) :
              $estado = estadoNodo($n['ultimo_contacto']);
              $nombreNodo = $nodosPorId[(int)$n['idNodo']] ?? ("Nodo #" . (int)$n['idNodo'] . " (sin nombre en safey_nodos)");
            ?>
              <tr>
                <td><?= htmlspecialchars($nombreNodo) ?></td>
                <td><?= $n['ultimo_contacto'] ?></td>
                <td><span class="label label-lg label-light-<?= $estado['class'] ?> label-inline"><?= $estado['label'] ?></span></td>
              </tr>
            <?php endforeach; ?>
          </tbody>
        </table>
      </div>
    <?php endif; ?>
  </div>
</div>
