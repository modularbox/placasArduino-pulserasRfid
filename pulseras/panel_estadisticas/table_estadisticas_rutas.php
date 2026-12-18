<?php
// Ruta de cada persona (por que nodos ha pasado, en orden) y cuales son
// las rutas mas repetidas entre todo el mundo. El procesado de la
// secuencia se hace en PHP, no en SQL - asi no depende de si la base de
// datos soporta funciones de ventana (LAG) o no, funciona igual en
// cualquier version de MySQL/MariaDB.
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
    a.id AS id_persona,
    a.nombre,
    a.apellidos,
    l.idNodo,
    l.fecha_evento
  FROM rfid_pulseras_lecturas l
  JOIN rfid_pulseras_asignaciones asg
    ON asg.llavepinserial = l.rfid
    AND l.fecha_evento >= asg.fecha_desde
    AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
  JOIN safey_accesos a ON a.id = asg.id_persona
  WHERE l.fecha_evento BETWEEN '$dateStart 00:00:00' AND '$dateEnd 23:59:59'
    $sqlFiltroPersonas
    $sqlFiltroNodos
  ORDER BY a.id, l.fecha_evento;";

$rows = $db->query($sql);

// Construir la ruta (secuencia de nodos, sin repetir dos veces seguido
// el mismo) de cada persona. Se resuelve idNodo -> nombre aqui, antes de
// construir la secuencia.
$rutasPorPersona = [];
foreach ($rows as $row) {
  $id = $row['id_persona'];
  if (!isset($rutasPorPersona[$id])) {
    $rutasPorPersona[$id] = [
      'nombre' => $row['nombre'],
      'apellidos' => $row['apellidos'],
      'paradas' => [],
    ];
  }
  $nombreNodo = nombreDeNodo((int)$row['idNodo'], $nodosPorId);
  $paradas = &$rutasPorPersona[$id]['paradas'];
  if (empty($paradas) || end($paradas) !== $nombreNodo) {
    $paradas[] = $nombreNodo;
  }
  unset($paradas);
}

// Contar cuantas personas comparten exactamente la misma ruta completa.
// ruta_texto = version en texto plano (clave de agrupacion y para
// comparar rutas iguales). ruta_html = misma ruta pero con cada nodo
// como enlace clicable al mapa (nodoConMapa(), de nodo_helpers.php,
// requerido desde card_estadisticas_personas.php).
$conteoRutas = [];
$rutaTextoAHtml = [];
foreach ($rutasPorPersona as $id => $info) {
  $rutaTexto = implode(' → ', $info['paradas']);
  $rutasPorPersona[$id]['ruta_texto'] = $rutaTexto;
  $rutasPorPersona[$id]['ruta_html'] = implode(
    ' → ',
    array_map(fn($nodo) => nodoConMapa($nodo, $mapaNodos), $info['paradas'])
  );
  $rutaTextoAHtml[$rutaTexto] = $rutasPorPersona[$id]['ruta_html'];
  if (!isset($conteoRutas[$rutaTexto])) $conteoRutas[$rutaTexto] = 0;
  $conteoRutas[$rutaTexto]++;
}
arsort($conteoRutas); // de la mas repetida a la menos
?>
<h5 class="font-weight-bolder text-dark mb-3">Rutas más repetidas</h5>
<div class="table-responsive mb-5">
  <table class="table table-head-custom table-vertical-center">
    <thead>
      <tr>
        <th>Ruta</th>
        <th>Personas que la siguieron</th>
      </tr>
    </thead>
    <tbody>
      <?php if (empty($conteoRutas)): ?>
        <tr><td colspan="2" class="text-muted">Sin datos en este rango de fechas.</td></tr>
      <?php else: foreach ($conteoRutas as $ruta => $total) : ?>
        <tr>
          <td><?= $rutaTextoAHtml[$ruta] ?? htmlspecialchars($ruta) ?></td>
          <td><?= (int)$total ?></td>
        </tr>
      <?php endforeach; endif; ?>
    </tbody>
  </table>
</div>

<h5 class="font-weight-bolder text-dark mb-3">Ruta de cada persona</h5>
<div class="table-responsive">
  <table class="table table-head-custom table-vertical-center">
    <thead>
      <tr>
        <th>Nombre</th>
        <th>Apellidos</th>
        <th>Ruta seguida</th>
        <th>Nº de paradas</th>
      </tr>
    </thead>
    <tbody>
      <?php if (empty($rutasPorPersona)): ?>
        <tr><td colspan="4" class="text-muted">Sin datos en este rango de fechas.</td></tr>
      <?php else: foreach ($rutasPorPersona as $info) : ?>
        <tr>
          <td><?= htmlspecialchars($info['nombre']) ?></td>
          <td><?= htmlspecialchars($info['apellidos'] ?? '-') ?></td>
          <td><?= $info['ruta_html'] ?></td>
          <td><?= count($info['paradas']) ?></td>
        </tr>
      <?php endforeach; endif; ?>
    </tbody>
  </table>
</div>
