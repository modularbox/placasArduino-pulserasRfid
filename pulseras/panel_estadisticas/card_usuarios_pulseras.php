<?php
/**
 * Nivel 1 de "Asignación pulseras": elegir el usuario. Al elegirlo en el desplegable
 * (se puede escribir) o pulsarlo en la tabla se abre asignacionpulseras/<id> (card_alta_personas.php) con sus personas y pulseras.
 *
 * @var DB $db
 * @var int $permission
 */
require_once 'views/partials/pulseras/texto_buscable.php';
$table = 'table_usuarios_pulseras';
$filtroUsuarios = '(u.permisos = 1 OR u.permisos = 2)';
if ($permission != 1) {
  $idsUsers = getIdsUsersFromAdminOrSubAdmin($db, $permission, intval($_SESSION['idUser']));
  $filtroUsuarios = 'u.id IN (' . ($idsUsers != '' ? $idsUsers : intval($_SESSION['idUser'])) . ')';
}
$usuariosPulseras = $db->query("SELECT u.id, u.nombre,
    COALESCE(per.total, 0) AS totalPersonas,
    COALESCE(pul.total, 0) AS totalPulseras
  FROM usuarios u
  LEFT JOIN (
    SELECT idusuario, COUNT(*) AS total FROM safey_accesos
    WHERE borrado = 'n' AND guardado = 's' GROUP BY idusuario
  ) per ON per.idusuario = u.id
  LEFT JOIN (
    SELECT p.idusuario, COUNT(*) AS total
    FROM rfid_pulseras_asignaciones asg
    JOIN safey_accesos p ON p.id = asg.id_persona
    WHERE asg.fecha_hasta IS NULL GROUP BY p.idusuario
  ) pul ON pul.idusuario = u.id
  WHERE u.borrado = 'n' AND u.guardado = 's' AND $filtroUsuarios
  ORDER BY u.nombre;");
?>
<script>
  const storeUsuariosPulseras = {
    iniciarTabla() {
      // Primero los usuarios que ya tienen pulseras
      loadTable('<?= $table ?>', [null, 45, 15, 20, 20], [[3, 'desc'], [1, 'asc']], 50, true);
      // Al volver con la flecha del navegador, el desplegable no debe quedarse con el usuario anterior
      window.addEventListener('pageshow', () => $('#usuario<?= $table ?>').selectpicker('val', ''));
    },

    abrirUsuario(idUsuario) {
      if (idUsuario) cargaLocation('index.php?path=asignacionpulseras/' + idUsuario);
    }
  };
</script>
<div class="card card-custom gutter-b" data-card="true" x-data="storeUsuariosPulseras" x-init="$nextTick(() => iniciarTabla())">
  <div class="card-header">
    <div class="card-title">
      <h3 class="card-title align-items-start flex-column">
        <span class="card-label font-weight-bolder text-dark">Asignación de Pulseras</span>
        <span class="text-muted mt-3 font-weight-bold font-size-sm">Elige el usuario para ver y asignar sus pulseras</span>
      </h3>
    </div>
  </div>
  <div class="card-body">
    <div class="bg-light-primary px-3 rounded-xl border border-light row align-items-end">
      <div class="col-12 col-md-6 col-lg-3 my-2">
        <label class="font-weight-bolder text-dark-75 mb-1">Usuario:</label>
        <select class="form-control border-0 shadow-sm selectpicker" id="usuario<?= $table ?>" data-size="8"
          data-live-search="true" data-live-search-normalize="true" data-none-results-text="Ningún usuario con {0}"
          @change="abrirUsuario($event.target.value)">
          <option value="">Escribe o elige un usuario...</option>
          <?php foreach ($usuariosPulseras as $fila) : ?>
            <option value="<?= (int)$fila['id'] ?>"><?= htmlspecialchars((string)$fila['nombre']) ?></option>
          <?php endforeach; ?>
        </select>
      </div>
    </div>

    <div class="table-responsive">
      <div class="blockUI blockMsg blockElement cargadorBloque">
        <div class="blockui" id="cargando<?= $table ?>">
          <span>Cargando...</span>
          <span class="spinner spinner-loader spinner-primary ml-2"></span>
        </div>
      </div>
      <table class="table table-head-custom table-vertical-center" id="<?= $table ?>" style="visibility: hidden; width: 100%">
        <thead>
          <tr>
            <?php foreach (['', 'Usuario', 'Personas', 'Pulseras asignadas', 'Acciones'] as $th) : ?>
              <th><?= $th ?></th>
            <?php endforeach; ?>
          </tr>
        </thead>
        <tbody>
          <?php foreach ($usuariosPulseras as $fila) :
            $href = 'index.php?path=asignacionpulseras/' . (int)$fila['id'];
            $clic = "class='clickable' onclick='cargaLocation(\"$href\");'";
            $nombreOrden = htmlspecialchars(textoBuscable($fila['nombre']), ENT_QUOTES);
          ?>
            <tr>
              <td></td>
              <td <?= $clic ?> data-order="<?= $nombreOrden ?>"><a href="<?= $href ?>"><?= htmlspecialchars((string)$fila['nombre']) ?></a></td>
              <td <?= $clic ?>><?= (int)$fila['totalPersonas'] ?></td>
              <td <?= $clic ?> data-order="<?= (int)$fila['totalPulseras'] ?>">
                <?php if ($fila['totalPulseras'] > 0) : ?>
                  <span class="label label-lg label-light-primary label-inline font-weight-bolder"><?= (int)$fila['totalPulseras'] ?></span>
                <?php else : ?>
                  0
                <?php endif; ?>
              </td>
              <td>
                <a class="btn btn-sm btn-light-primary font-weight-bolder" href="<?= $href ?>">Ver pulseras</a>
              </td>
            </tr>
          <?php endforeach; ?>
        </tbody>
      </table>
    </div>
  </div>
</div>
