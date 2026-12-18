<?php
// Que nodo/ubicacion tiene mas transito: total de pasos y personas
// distintas que han pasado por ahi en el rango de fechas.
$titles = ['Nodo', 'Total pasos', 'Personas distintas'];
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
      l.idNodo,
      COUNT(*) AS total_pasos,
      COUNT(DISTINCT asg.id_persona) AS personas_distintas
    FROM rfid_pulseras_lecturas l
    LEFT JOIN rfid_pulseras_asignaciones asg
      ON asg.llavepinserial = l.rfid
      AND l.fecha_evento >= asg.fecha_desde
      AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
    WHERE l.fecha_evento BETWEEN '$dateStart 00:00:00' AND '$dateEnd 23:59:59'
      $sqlFiltroPersonas
      $sqlFiltroNodos
    GROUP BY l.idNodo
    ORDER BY total_pasos DESC;";

  $rows = $db->query($sql);

  if (count($rows) > 0) {
    foreach ($rows as $row) : ?>
      <tr>
        <td><?= nodoConMapa(nombreDeNodo((int)$row['idNodo'], $nodosPorId), $mapaNodos) ?></td>
        <td><?= (int)$row['total_pasos'] ?></td>
        <td><?= (int)$row['personas_distintas'] ?></td>
      </tr>
    <?php endforeach;
  } ?>
</tbody>
