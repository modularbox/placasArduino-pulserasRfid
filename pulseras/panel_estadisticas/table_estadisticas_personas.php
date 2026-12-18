<?php
// Cuantas veces ha pasado cada persona, y por que nodo/ubicacion.
// @var bool $ocultarFiltroNodo - un solo nodo fijo, la columna Nodo sobra.
$titles = $ocultarFiltroNodo
  ? ['Nombre', 'Apellidos', 'Total pasos']
  : ['Nombre', 'Apellidos', 'Nodo', 'Total pasos'];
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
      l.idNodo,
      COUNT(*) AS total_pasos
    FROM rfid_pulseras_lecturas l
    JOIN rfid_pulseras_asignaciones asg
      ON asg.llavepinserial = l.rfid
      AND l.fecha_evento >= asg.fecha_desde
      AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
    JOIN safey_accesos a ON a.id = asg.id_persona
    WHERE l.fecha_evento BETWEEN '$dateStart 00:00:00' AND '$dateEnd 23:59:59'
      $sqlFiltroPersonas
      $sqlFiltroNodos
    GROUP BY a.id, l.idNodo
    ORDER BY a.nombre, total_pasos DESC;";

  $rows = $db->query($sql);

  if (count($rows) > 0) {
    foreach ($rows as $row) : ?>
      <tr>
        <td><?= htmlspecialchars($row['nombre']) ?></td>
        <td><?= htmlspecialchars($row['apellidos'] ?? '-') ?></td>
        <?php if (!$ocultarFiltroNodo): ?><td><?= nodoConMapa(nombreDeNodo((int)$row['idNodo'], $nodosPorId), $mapaNodos) ?></td><?php endif; ?>
        <td><?= (int)$row['total_pasos'] ?></td>
      </tr>
    <?php endforeach;
  } ?>
</tbody>
