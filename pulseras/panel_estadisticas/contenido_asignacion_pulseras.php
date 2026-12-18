<?php
/**
 * Formulario de asignar y tabla de las personas del usuario elegido, con y sin pulsera.
 * Lo incluye card_alta_personas.php y lo vuelve a pedir por adminajax 234.
 *
 * Las personas son las mismas que se dan de alta en "Gestión accesos"
 * (safey_accesos). La pulsera se elige por su numero de precinto
 * (la pegatina, tabla rfid_pulseras_precintos).
 *
 * @var DB $db
 * @var int $idUser comprobado por el router (index.php) o por sanearPost234() (adminajax)
 */
require_once 'views/partials/pulseras/texto_buscable.php';
$idUser = intval($idUser);

$nombreCompleto = fn ($fila) => mb_convert_case(mb_strtolower(trim($fila['nombre'] . ' ' . ($fila['apellidos'] ?? '')), 'UTF-8'), MB_CASE_TITLE, 'UTF-8');
$tresCifras = fn ($numero) => str_pad((string)$numero, 3, '0', STR_PAD_LEFT);
$e = fn ($texto) => htmlspecialchars((string)$texto, ENT_QUOTES);

$asignacionesActivas = $db->query("SELECT
    asg.id_persona, asg.llavepinserial, asg.fecha_desde,
    p.nombre, p.apellidos,
    pr.numero_precinto
  FROM rfid_pulseras_asignaciones asg
  JOIN safey_accesos p ON p.id = asg.id_persona
  LEFT JOIN rfid_pulseras_precintos pr ON pr.rfid = asg.llavepinserial
  WHERE asg.fecha_hasta IS NULL AND p.idusuario = $idUser
  ORDER BY p.nombre;");

$titularPorRfid = [];
$precintoPorPersona = [];
foreach ($asignacionesActivas as $a) {
  $titularPorRfid[$a['llavepinserial']] = 'la lleva ' . $nombreCompleto($a);
  if ($a['numero_precinto'] !== null) {
    $precintoPorPersona[(int)$a['id_persona']] = $tresCifras($a['numero_precinto']);
  }
}
// Pulseras que lleva alguien de otro usuario: se avisa sin decir quién
$enUso = $db->query("SELECT asg.llavepinserial FROM rfid_pulseras_asignaciones asg WHERE asg.fecha_hasta IS NULL AND asg.id_persona IS NOT NULL;");
foreach ($enUso as $u) {
  $titularPorRfid[$u['llavepinserial']] ??= 'en uso en otro usuario';
}
$precintos = $db->query("SELECT numero_precinto, rfid FROM rfid_pulseras_precintos ORDER BY numero_precinto;");
$personas = $db->query("SELECT p.id, p.nombre, p.apellidos, p.dni
  FROM safey_accesos p
  WHERE p.borrado = 'n' AND p.guardado = 's' AND p.idusuario = $idUser
  ORDER BY p.nombre, p.apellidos;");

// Buscador: las personas del usuario y, si alguna de la tabla ya está borrada, también
$personasBuscador = array_map($nombreCompleto, array_column($personas, null, 'id'));
foreach ($asignacionesActivas as $a) {
  $personasBuscador[$a['id_persona']] ??= $nombreCompleto($a);
}

$conPulsera = array_column($asignacionesActivas, 'llavepinserial', 'id_persona');
$personasSinPulsera = array_filter($personas, fn ($p) => !isset($conPulsera[$p['id']]));
$opcionesMostrar = [
  'con' => 'Con pulsera (' . count($conPulsera) . ')',
  'sin' => 'Sin pulsera (' . count($personasSinPulsera) . ')',
  'todas' => 'Todas (' . count($personasBuscador) . ')',
];
?>

<form @submit.prevent="asignarPulsera()">
  <div class="row align-items-end">
    <div class="col-md-5 form-group">
      <label class="font-weight-bold">Persona:</label>
      <select class="form-control selectpicker" id="persona_a_asignar" data-live-search="true" data-live-search-normalize="true"
        data-size="8" x-model="idPersona">
        <option value="">Escribe o elige una persona...</option>
        <?php foreach ($personas as $p) :
          $textoPersona = $nombreCompleto($p);
          if (!empty($p['dni'])) {
            $textoPersona .= ' · ' . $p['dni'];
          }
          $precintoActual = $precintoPorPersona[(int)$p['id']] ?? '';
        ?>
          <option value="<?= (int)$p['id'] ?>" <?= $precintoActual !== '' ? 'data-subtext="(ya lleva la ' . $precintoActual . ')"' : '' ?>><?= $e($textoPersona) ?></option>
        <?php endforeach; ?>
      </select>
    </div>
    <div class="col-md-3 form-group">
      <label class="font-weight-bold">Nº de precinto (pegatina):</label>
      <select class="form-control selectpicker" id="precinto_a_asignar" data-live-search="true" data-size="8"
        x-model="numeroPrecinto" @change="onPrecintoChange($event.target)">
        <option value="">Escribe o elige...</option>
        <?php foreach ($precintos as $pr) :
          $titular = $titularPorRfid[$pr['rfid']] ?? '';
        ?>
          <option value="<?= (int)$pr['numero_precinto'] ?>" data-rfid="<?= $e($pr['rfid']) ?>" <?= $titular !== '' ? 'data-subtext="(' . $e($titular) . ')"' : '' ?>><?= $tresCifras($pr['numero_precinto']) ?></option>
        <?php endforeach; ?>
      </select>
    </div>
    <div class="col-md-2 form-group">
      <button type="submit" class="btn btn-success w-100" :disabled="enviando || !idPersona || !rfidSeleccionado">Asignar</button>
    </div>
  </div>
  <div class="text-muted font-size-sm" x-show="rfidSeleccionado" x-cloak>
    Código de la pulsera: <span x-text="rfidSeleccionado"></span>
  </div>
</form>

<hr>

<h5 class="font-weight-bolder text-dark mt-6 mb-4" x-text="{con: 'Asignaciones activas', sin: 'Personas sin pulsera', todas: 'Todas las personas'}[mostrar]">Asignaciones activas</h5>
<div class="bg-light-primary px-3 rounded-xl border border-light row align-items-end">
  <div class="col-12 col-md-6 col-lg-4 my-2">
    <label class="font-weight-bolder text-dark-75 mb-1">Buscador:</label>
    <select class="form-control border-0 shadow-sm selectpicker" id="persona_asignacion_pulseras" autocomplete="off" data-size="8"
      data-live-search="true" data-live-search-normalize="true" data-none-results-text="Ninguna persona con {0}"
      @change="onBuscadorChange($event.target)">
      <option value="">Todas</option>
      <?php foreach ($personasBuscador as $idPersona => $nombrePersona) : ?>
        <option value="<?= (int)$idPersona ?>" data-pulsera="<?= isset($conPulsera[$idPersona]) ? 'con' : 'sin' ?>" <?= isset($precintoPorPersona[$idPersona]) ? 'data-subtext="(' . $precintoPorPersona[$idPersona] . ')"' : '' ?>><?= $e($nombrePersona) ?></option>
      <?php endforeach; ?>
    </select>
  </div>
  <div class="col-12 col-md-4 col-lg-2 my-2">
    <label class="font-weight-bolder text-dark-75 mb-1">Mostrar:</label>
    <select class="form-control border-0 shadow-sm selectpicker" id="mostrar_asignacion_pulseras" autocomplete="off"
      @change="onMostrarChange($event.target.value)">
      <?php foreach ($opcionesMostrar as $valor => $texto) : ?>
        <option value="<?= $valor ?>"><?= $texto ?></option>
      <?php endforeach; ?>
    </select>
  </div>
</div>
<?php // Un solo @click para «Asignar pulsera»: puede haber más de mil personas sin pulsera ?>
<div class="table-responsive" @click="$event.target.dataset.asignar && elegirPrecintoPara($event.target.dataset.asignar)">
  <div class="blockUI blockMsg blockElement cargadorBloque">
    <div class="blockui" id="cargandotable_asignacion_pulseras">
      <span>Cargando...</span>
      <span class="spinner spinner-loader spinner-primary ml-2"></span>
    </div>
  </div>
  <table class="table table-head-custom table-vertical-center" id="table_asignacion_pulseras" style="visibility: hidden; width: 100%">
    <thead>
      <tr>
        <th></th>
        <th data-columna="nombre">Nombre</th>
        <th data-columna="apellidos">Apellidos</th>
        <th data-columna="precinto">Precinto</th>
        <th data-columna="pulsera">Pulsera actual</th>
        <th data-columna="desde">Desde</th>
        <th data-columna="acciones">Acciones</th>
      </tr>
    </thead>
    <tbody>
      <?php foreach ($asignacionesActivas as $a) :
        $precinto = $a['numero_precinto'] !== null ? $tresCifras($a['numero_precinto']) : '-';
        $desde = date('d/m/Y H:i', strtotime($a['fecha_desde']));
      ?>
        <tr>
          <td data-search="con-<?= (int)$a['id_persona'] ?>"></td>
          <td data-order="<?= $e(textoBuscable($a['nombre'])) ?>"><?= $e($a['nombre']) ?></td>
          <td data-order="<?= $e(textoBuscable($a['apellidos'])) ?>"><?= $e($a['apellidos'] ?? '-') ?></td>
          <td class="font-weight-bolder" data-order="<?= (int)($a['numero_precinto'] ?? 99999) ?>"><?= $precinto ?></td>
          <td><?= $e($a['llavepinserial']) ?></td>
          <td data-order="<?= $e($a['fecha_desde']) ?>"><?= $desde ?></td>
          <td>
            <button type="button" class="btn btn-sm btn-light-danger" @click="quitarPulsera(<?= (int)$a['id_persona'] ?>)" :disabled="enviando">Quitar pulsera</button>
          </td>
        </tr>
      <?php endforeach; ?>
    </tbody>
  </table>
</div>
<template id="filas_sin_pulsera">
  <?php foreach ($personasSinPulsera as $p) : ?>
    <tr>
      <td data-search="sin-<?= (int)$p['id'] ?>"></td>
      <td data-order="<?= $e(textoBuscable($p['nombre'])) ?>"><?= $e($p['nombre']) ?></td>
      <td data-order="<?= $e(textoBuscable($p['apellidos'])) ?>"><?= $e($p['apellidos'] ?? '-') ?></td>
      <td data-order="99999">-</td>
      <td><span class="label label-lg label-light-warning label-inline font-weight-bolder">Sin pulsera</span></td>
      <td data-order="">-</td>
      <td>
        <button type="button" class="btn btn-sm btn-light-success" data-asignar="<?= (int)$p['id'] ?>">Asignar pulsera</button>
      </td>
    </tr>
  <?php endforeach; ?>
</template>
