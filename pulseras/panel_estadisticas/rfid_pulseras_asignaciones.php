<?php
/**
 * Vista optimizada y paginada para la tabla rfid_pulseras_asignaciones.
 * Implementa Alpine.js para la interactividad de edición por fila y 
 * paginación en PHP para evitar que colapse el navegador (DOM overload).
 */

// Si no está definido el $db, asumimos que viene del panel padre (como en los otros cards).
// Paginación segura y rápida
$page = (int)($_GET['page'] ?? 1);
if ($page < 1) $page = 1;
$limit = 50; // Límite de 50 registros por página para que sea ultrarrápido
$offset = ($page - 1) * $limit;

// Obtener los clientes para los select
$clientesQuery = $db->query("SELECT id, nombre, apellidos FROM safey_accesos ORDER BY nombre ASC");
$clientes = [];
foreach ($clientesQuery as $c) {
    $clientes[] = $c;
}

// Obtener el total para la paginación
$totalQuery = $db->query("SELECT COUNT(*) as total FROM rfid_pulseras_asignaciones");
$total = (int)($totalQuery[0]['total'] ?? 0);
$totalPages = ceil($total / $limit);

// Obtener las credenciales ordenadas por Cliente (primero "Sin asignar", luego alfabético)
$sql = "SELECT a.*, sa.nombre as persona_nombre, sa.apellidos as persona_apellidos 
        FROM rfid_pulseras_asignaciones a 
        LEFT JOIN safey_accesos sa ON a.id_persona = sa.id 
        ORDER BY 
          (CASE WHEN sa.nombre IS NULL THEN 0 ELSE 1 END) ASC, 
          sa.nombre ASC, 
          sa.apellidos ASC, 
          a.id DESC
        LIMIT $offset, $limit";
$asignaciones = $db->query($sql);

// Mapa de tipos (según la imagen)
$tiposDisponibles = [
    1 => 'Pegatina',
    2 => 'Pulsera',
    3 => 'Llaveros',
    4 => 'Tarjeta',
    5 => 'Etiqueta'
];
?>
<div class="card card-custom gutter-b" x-data="almacenCredenciales()">
  <div class="card-header flex-wrap border-0 pt-6 pb-0">
    <div class="card-title">
      <h3 class="card-label">Almacén Credenciales</h3>
    </div>
    <div class="card-toolbar">
      <!-- Barra superior de la imagen (Filtro/Asignación masiva) -->
      <div class="d-flex align-items-center bg-light-primary rounded p-3">
        <label class="mr-2 mb-0 font-weight-bolder text-dark-75">Cantidad:</label>
        <input type="number" class="form-control form-control-sm w-75px mr-4 bg-white" x-model="cantidadAsignar" min="1">
        
        <label class="mr-2 mb-0 font-weight-bolder text-dark-75">Cliente:</label>
        <select class="form-control form-control-sm w-200px mr-4 bg-white" x-model="clienteAsignar">
          <option value="">Cliente (Sin Asig...)</option>
          <?php foreach ($clientes as $c): ?>
            <option value="<?= $c['id'] ?>"><?= htmlspecialchars(trim($c['nombre'] . ' ' . $c['apellidos'])) ?></option>
          <?php endforeach; ?>
        </select>
        
        <button type="button" class="btn btn-primary btn-sm font-weight-bolder px-5" @click="asignarMasivo()">Asignar</button>
      </div>
    </div>
  </div>

  <div class="card-body">
    <div class="table-responsive">
      <table class="table table-head-custom table-vertical-center" style="min-width: 1100px;">
        <thead>
          <tr class="text-uppercase text-muted font-weight-bolder">
            <th style="width: 80px;">ID LLAVE</th>
            <th style="width: 150px;">NOMBRE</th>
            <th style="width: 150px;">LLAVE SERIE</th>
            <th style="width: 250px;">LLAVE SERIAL</th>
            <th style="width: 120px;">TIPO</th>
            <th style="width: 80px;" class="text-center">COLOR</th>
            <th style="width: 120px;" class="text-center">FRECUENCIA</th>
            <th style="width: 200px;">CLIENTE</th>
            <th style="width: 100px;" class="text-right">ACCIONES</th>
          </tr>
        </thead>
        <tbody>
          <?php 
          $currentGroup = null;
          foreach ($asignaciones as $row): 
              $grupoNombre = $row['id_persona'] ? trim($row['persona_nombre'] . ' ' . $row['persona_apellidos']) : 'Sin asignar';
              
              if ($currentGroup !== $grupoNombre): 
                  $currentGroup = $grupoNombre;
          ?>
              <!-- Fila separadora del grupo -->
              <tr class="bg-light">
                <td colspan="9" class="text-center font-weight-bolder text-dark py-3" style="font-size: 1.1rem;">
                  <?= htmlspecialchars($currentGroup) ?>
                </td>
              </tr>
          <?php endif; ?>
          
          <tr x-data="filaCredencial(<?= htmlspecialchars(json_encode([
              'id' => $row['id'],
              'descripcion' => $row['descripcion'] ?? '',
              'llaveserie' => $row['llaveserie'] ?? '',
              'llavepinserial' => $row['llavepinserial'] ?? '',
              'tipo' => $row['tipo'] ?? 1,
              'color' => $row['color'] ?? '#ffffff',
              'id_persona' => $row['id_persona'] ?? ''
          ])) ?>)">
            <td>
              <span class="text-dark font-weight-bolder d-block font-size-lg pl-3"><?= $row['id'] ?></span>
            </td>
            <td>
              <input type="text" class="form-control form-control-sm form-control-solid" x-model="data.descripcion">
            </td>
            <td>
              <input type="text" class="form-control form-control-sm form-control-solid" x-model="data.llaveserie">
            </td>
            <td>
              <input type="text" class="form-control form-control-sm form-control-solid" x-model="data.llavepinserial">
            </td>
            <td>
              <select class="form-control form-control-sm form-control-solid" x-model="data.tipo">
                <?php foreach ($tiposDisponibles as $val => $label): ?>
                  <option value="<?= $val ?>"><?= $label ?></option>
                <?php endforeach; ?>
              </select>
            </td>
            <td class="text-center align-middle">
              <!-- Selector de color como en la imagen -->
              <div class="d-inline-block rounded border shadow-sm" style="overflow: hidden; width: 30px; height: 30px;">
                <input type="color" class="border-0 p-0 m-0 w-100 h-100" style="cursor: pointer;" x-model="data.color" title="Elegir color">
              </div>
            </td>
            <td class="text-center">
              <span class="text-muted font-weight-bold d-block"><?= $row['frecuencia'] ?? '13.56' ?> Khz</span>
            </td>
            <td>
              <select class="form-control form-control-sm form-control-solid" x-model="data.id_persona">
                <option value="">Cliente (Sin Asig...)</option>
                <?php foreach ($clientes as $c): ?>
                  <option value="<?= $c['id'] ?>"><?= htmlspecialchars(trim($c['nombre'] . ' ' . $c['apellidos'])) ?></option>
                <?php endforeach; ?>
              </select>
            </td>
            <td class="text-right pr-0">
              <button class="btn btn-icon btn-light-success btn-sm mr-1 shadow-sm" @click="guardar()" title="Guardar">
                <i class="ki ki-check icon-sm font-weight-bolder"></i>
              </button>
              <button class="btn btn-icon btn-light-danger btn-sm shadow-sm" @click="eliminar()" title="Eliminar">
                <i class="ki ki-trash icon-sm font-weight-bolder"></i>
              </button>
            </td>
          </tr>
          <?php endforeach; ?>
          
          <?php if (count($asignaciones) === 0): ?>
          <tr>
            <td colspan="9" class="text-center py-5 text-muted font-weight-bold">No hay credenciales registradas.</td>
          </tr>
          <?php endif; ?>
        </tbody>
      </table>
    </div>
    
    <!-- Controles de Paginación -->
    <?php if ($totalPages > 1): ?>
    <div class="d-flex justify-content-between align-items-center flex-wrap mt-5">
      <div class="text-muted font-weight-bold mb-2">
        Mostrando página <span class="text-primary font-weight-bolder"><?= $page ?></span> de <?= $totalPages ?> (Total: <?= $total ?> credenciales)
      </div>
      <div class="d-flex flex-wrap mb-2">
        <?php
          // Generar URL para paginación manteniendo parámetros GET si los hubiera
          $params = $_GET;
          $urlPaginacion = function($p) use ($params) {
              $params['page'] = $p;
              return '?' . http_build_query($params);
          };
        ?>
        <a href="<?= $urlPaginacion($page - 1) ?>" class="btn btn-icon btn-sm btn-light-primary mr-2 my-1 <?= ($page <= 1) ? 'disabled' : '' ?>">
          <i class="ki ki-bold-arrow-back icon-xs"></i>
        </a>
        
        <?php for ($i = max(1, $page - 2); $i <= min($totalPages, $page + 2); $i++): ?>
          <a href="<?= $urlPaginacion($i) ?>" class="btn btn-icon btn-sm border-0 mr-2 my-1 <?= ($i === $page) ? 'btn-primary font-weight-bold shadow-sm' : 'btn-light-primary' ?>">
            <?= $i ?>
          </a>
        <?php endfor; ?>
        
        <a href="<?= $urlPaginacion($page + 1) ?>" class="btn btn-icon btn-sm btn-light-primary mr-2 my-1 <?= ($page >= $totalPages) ? 'disabled' : '' ?>">
          <i class="ki ki-bold-arrow-next icon-xs"></i>
        </a>
      </div>
    </div>
    <?php endif; ?>
  </div>
</div>

<script>
function almacenCredenciales() {
  return {
    cantidadAsignar: 1,
    clienteAsignar: '',
    asignarMasivo() {
      if (!this.clienteAsignar) {
        alert("Por favor, selecciona un cliente para la asignación masiva.");
        return;
      }
      // Aquí el código para hacer la petición AJAX al backend
      alert("Listo para asignar " + this.cantidadAsignar + " credencial(es) al cliente seleccionado. (Falta conectar backend)");
    }
  }
}

function filaCredencial(datosIniciales) {
  return {
    data: datosIniciales,
    guardar() {
      // Petición AJAX (fetch) para actualizar este registro.
      // fetch('save_credencial.php', { method: 'POST', body: JSON.stringify(this.data) })...
      console.log("Guardando ID:", this.data.id, "Datos:", this.data);
      
      // Feedback visual temporal
      const btn = this.$event.currentTarget;
      const oldClass = btn.className;
      btn.className = "btn btn-icon btn-success btn-sm mr-1 shadow-sm";
      setTimeout(() => { btn.className = oldClass; }, 1000);
    },
    eliminar() {
      if (confirm("¿Estás seguro de que deseas eliminar la credencial con ID " + this.data.id + "?")) {
        // Petición AJAX (fetch) para eliminar
        console.log("Eliminando ID:", this.data.id);
        
        // Simular borrado visual en local
        const row = this.$event.currentTarget.closest('tr');
        row.style.transition = 'all 0.3s ease';
        row.style.opacity = '0';
        setTimeout(() => { row.remove(); }, 300);
      }
    }
  }
}
</script>
