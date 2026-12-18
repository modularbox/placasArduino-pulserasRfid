<?php
// Listado detallado: cada lectura con la persona ya resuelta (cruzando por
// rfid + la asignacion vigente en ese momento, para que una lectura vieja
// no quede mal atribuida si la pulsera se reasigno despues a otra persona).
//
// @var bool $ocultarFiltroNodo - si viene de card_estadisticas_nodo.php
// (un solo nodo fijo), la columna Nodo sobra: seria siempre el mismo
// valor en todas las filas.
$titles = $ocultarFiltroNodo
  ? ['Fecha', 'Hora', 'Nombre', 'Apellidos']
  : ['Fecha', 'Hora', 'Nodo', 'Nombre', 'Apellidos'];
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

  // ADAPTAR: no conozco la API exacta de la clase $db de este panel (si
  // soporta prepared statements o placeholders) - table_matriculas.php
  // interpola directamente, asi que sigo ese mismo patron por
  // consistencia, pero validando a mano el formato de fecha antes de
  // interpolar, como minimo para evitar inyeccion por ahi. Si $db tiene
  // un metodo de escape o placeholders, mejor usarlo en su lugar.
  if (!preg_match('/^\d{4}-\d{2}-\d{2}$/', $dateStart) || !preg_match('/^\d{4}-\d{2}-\d{2}$/', $dateEnd)) {
    die('Fechas de filtro invalidas');
  }

  $sql = "SELECT
      l.idNodo,
      DATE_FORMAT(l.fecha_evento, '%d/%m/%Y') AS fechaConvert,
      DATE_FORMAT(l.fecha_evento, '%H:%i:%s') AS hora,
      a.nombre,
      a.apellidos
    FROM rfid_pulseras_lecturas l
    LEFT JOIN rfid_pulseras_asignaciones asg
      ON asg.llavepinserial = l.rfid
      AND l.fecha_evento >= asg.fecha_desde
      AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
    LEFT JOIN safey_accesos a ON a.id = asg.id_persona
    WHERE l.fecha_evento BETWEEN '$dateStart 00:00:00' AND '$dateEnd 23:59:59'
      $sqlFiltroPersonas
      $sqlFiltroNodos
    ORDER BY l.fecha_evento DESC;";

  $rows = $db->query($sql);

  if (count($rows) > 0) {
    foreach ($rows as $row) : ?>
      <tr>
        <td><?= $row['fechaConvert'] ?></td>
        <td><?= $row['hora'] ?></td>
        <?php if (!$ocultarFiltroNodo): ?><td><?= nodoConMapa(nombreDeNodo((int)$row['idNodo'], $nodosPorId), $mapaNodos) ?></td><?php endif; ?>
        <td><?= $row['nombre'] ? htmlspecialchars($row['nombre']) : '<span class="text-danger">(sin asignar)</span>' ?></td>
        <td><?= htmlspecialchars($row['apellidos'] ?? '-') ?></td>
      </tr>
    <?php endforeach;
  } ?>
</tbody>
