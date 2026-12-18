<?php
// Tiempo que tarda cada persona entre pasar por un punto y el siguiente
// (solo cuando cambia de nodo - dos lecturas seguidas en el mismo sitio
// no cuentan como "transito").
//
// Usa una subconsulta correlacionada (compatible con cualquier version de
// MySQL/MariaDB). Si la base de datos es MySQL 8+ / MariaDB 10.2+, se
// puede reescribir con LAG() sobre una ventana - mas simple y mas rapido
// en tablas grandes. Decidme si es el caso y os paso esa version.
$titles = ['Nombre', 'Apellidos', 'De', 'A', 'Fecha/hora salida', 'Fecha/hora llegada', 'Minutos'];
?>
<thead>
  <tr>
    <?php foreach ($titles as $title) : ?>
      <th><?= $title ?></th>
    <?php endforeach; ?>
  </tr>
</thead>
<tbody>
  <?php
  /**
   * @var string $dateStart
   * @var string $dateEnd
   * @var string $sqlFiltroPersonas
   * @var string $sqlFiltroNodos
   * @var array $mapaNodos
   * @var array $nodosPorId
   */
  if (!preg_match('/^\d{4}-\d{2}-\d{2}$/', $dateStart) || !preg_match('/^\d{4}-\d{2}-\d{2}$/', $dateEnd)) {
    die('Fechas de filtro invalidas');
  }

  $sql = "SELECT
      a.nombre,
      a.apellidos,
      l.idNodo AS idNodo_actual,
      l.fecha_evento AS fecha_actual,
      (SELECT l2.idNodo FROM rfid_pulseras_lecturas l2
        JOIN rfid_pulseras_asignaciones asg2 ON asg2.llavepinserial = l2.rfid
          AND l2.fecha_evento >= asg2.fecha_desde
          AND (asg2.fecha_hasta IS NULL OR l2.fecha_evento < asg2.fecha_hasta)
        WHERE asg2.id_persona = a.id AND l2.fecha_evento < l.fecha_evento
        ORDER BY l2.fecha_evento DESC LIMIT 1) AS idNodo_anterior,
      (SELECT l2.fecha_evento FROM rfid_pulseras_lecturas l2
        JOIN rfid_pulseras_asignaciones asg2 ON asg2.llavepinserial = l2.rfid
          AND l2.fecha_evento >= asg2.fecha_desde
          AND (asg2.fecha_hasta IS NULL OR l2.fecha_evento < asg2.fecha_hasta)
        WHERE asg2.id_persona = a.id AND l2.fecha_evento < l.fecha_evento
        ORDER BY l2.fecha_evento DESC LIMIT 1) AS fecha_anterior
    FROM rfid_pulseras_lecturas l
    JOIN rfid_pulseras_asignaciones asg
      ON asg.llavepinserial = l.rfid
      AND l.fecha_evento >= asg.fecha_desde
      AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
    JOIN safey_accesos a ON a.id = asg.id_persona
    WHERE l.fecha_evento BETWEEN '$dateStart 00:00:00' AND '$dateEnd 23:59:59'
      $sqlFiltroPersonas
      $sqlFiltroNodos
    ORDER BY a.nombre, l.fecha_evento;";

  $rows = $db->query($sql);
  $filas = 0;

  foreach ($rows as $row) {
    // Descartar: sin lectura anterior, o la anterior fue en el mismo nodo
    // (no hubo transito real, solo repitio lectura en el mismo sitio).
    // Comparacion por idNodo (entero), mas fiable que por nombre resuelto.
    if (empty($row['idNodo_anterior']) || (int)$row['idNodo_anterior'] === (int)$row['idNodo_actual']) {
      continue;
    }
    $minutos = (strtotime($row['fecha_actual']) - strtotime($row['fecha_anterior'])) / 60;
    $filas++;
    ?>
    <tr>
      <td><?= htmlspecialchars($row['nombre']) ?></td>
      <td><?= htmlspecialchars($row['apellidos'] ?? '-') ?></td>
      <td><?= nodoConMapa(nombreDeNodo((int)$row['idNodo_anterior'], $nodosPorId), $mapaNodos) ?></td>
      <td><?= nodoConMapa(nombreDeNodo((int)$row['idNodo_actual'], $nodosPorId), $mapaNodos) ?></td>
      <td><?= $row['fecha_anterior'] ?></td>
      <td><?= $row['fecha_actual'] ?></td>
      <td><?= round($minutos, 1) ?></td>
    </tr>
  <?php } ?>
</tbody>
