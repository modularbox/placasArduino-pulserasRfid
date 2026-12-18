<?php

/**
 * @var int $idNodo
 * @var string $nameUser
 * @var bool $ocultarFiltroNodo  SEPTIEMBRE 2026 - true cuando se incluye
 *   este archivo desde card_estadisticas_nodo.php (la version "un solo
 *   nodo fijo", para el apartado separado por ubicación). Con esto en
 *   true, el nodo viene fijado por $idNodo (ya inyectado por la
 *   plantilla del panel) en vez de por el filtro de la URL, y el
 *   selector de Nodo(s) se oculta - no tiene sentido elegir otro aquí.
 *   Si no se pasa (apartado general, todos los nodos), se comporta
 *   exactamente igual que siempre.
 */
$ocultarFiltroNodo = $ocultarFiltroNodo ?? false;
$title = "Estadísticas de Pulseras";
$description = "Pasos por persona, por ubicación, hora punta y tiempo entre puntos";
$table = 'table_estadisticas_listado';

// IMPORTANTE (corregido agosto 2026): el filtro de fechas antes NO hacia
// nada de verdad - dependia de una funcion "postadmin" con un id de ruta
// de relleno (nunca llegue a saber el id real), asi que cambiar la fecha
// en el desplegable no recargaba ningun dato, siempre se veia el rango
// por defecto (ultimos 7 dias). Ahora el filtro va por la URL (parametros
// ?dateStart=...&dateEnd=...) y recarga la pagina entera - mas simple,
// pero garantizado que funciona sin depender de nada del panel que no
// controlo.
require __DIR__ . '/nodo_helpers.php';
$mapaNodos = require __DIR__ . '/nodos_mapas.php';

// SEPTIEMBRE 2026 - rfid_pulseras_lecturas pasa a guardar `idNodo`
// (entero) en vez de `placa` (texto libre) - el nombre se resuelve
// buscando en safey_nodos.id (la clave primaria - CORREGIDO: safey_nodos
// tiene tambien una columna llamada "idNodo", pero esa NO existe en
// producción, solo estaba en la copia local - el id de verdad, el que
// hay que usar, es la PK de toda la vida). Se resuelve UNA sola vez
// aqui, en PHP, y se pasa ya resuelto a las 5 tablas de detalle via
// $filter - mas simple que repetir el JOIN a safey_nodos en cada
// consulta (algunas, como el transito, usan subconsultas donde ese
// JOIN se complica mucho mas de lo que aporta).
$nodosPorId = array_column(
  $db->query("SELECT id, nombre FROM safey_nodos;"),
  'nombre', 'id'
);
function nombreDeNodo(int $idNodo, array $nodosPorId): string
{
  return $nodosPorId[$idNodo] ?? ("Nodo #$idNodo (sin nombre en safey_nodos)");
}

if ($ocultarFiltroNodo) {
  $title = "Estadísticas de " . nombreDeNodo((int)$idNodo, $nodosPorId);
}

// Tambien SEPTIEMBRE 2026: como el heartbeat ("sigo vivo") ya no se
// manda como una lectura falsa con rfid='HEARTBEAT' (ahora va a la
// tabla rfid_estado, aparte - ver card_estado_placas.php), ya NO hace
// falta el filtro "AND rfid <> 'HEARTBEAT'" en ninguna consulta de este
// archivo ni de las 5 tablas de detalle - se ha quitado de todas.

$dateStartDefault = date('Y-m-d', strtotime('-7 days'));
$dateEndDefault = date('Y-m-d');
$dateStartGet = $_GET['dateStart'] ?? $dateStartDefault;
$dateEndGet = $_GET['dateEnd'] ?? $dateEndDefault;
if (!preg_match('/^\d{4}-\d{2}-\d{2}$/', $dateStartGet)) { $dateStartGet = $dateStartDefault; }
if (!preg_match('/^\d{4}-\d{2}-\d{2}$/', $dateEndGet)) { $dateEndGet = $dateEndDefault; }

// Filtros nuevos (agosto/septiembre 2026): persona(s) y nodo(s), ademas
// de la fecha. Mismo patron que la fecha (URL + recarga de pagina
// entera), asi que sigue sin hacer falta AJAX ni ninguna API del panel
// que no controlamos. Cuando se eligen 2 o mas personas (o 2 o mas
// nodos), los KPIs y los graficos cambian de "un numero agregado" a
// "una fila/serie por cada uno seleccionado" - es el modo comparacion.
//
// Los valores que llegan por la URL se validan contra lo que existe de
// verdad en la base de datos (array_intersect) antes de meterlos en el
// SQL - asi no hace falta conocer la API de escape de $db para esto en
// concreto, cualquier valor que no sea uno real desaparece solo. Ahora
// nodos tambien va por id (idNodo), igual que personas - antes iba por
// el texto de `placa`, ya no existe esa columna.
$personasDisponibles = $db->query("SELECT DISTINCT sa.id, sa.nombre, sa.apellidos
  FROM safey_accesos sa
  JOIN rfid_pulseras_asignaciones asg ON asg.id_persona = sa.id
  ORDER BY sa.nombre;");
$personasIdsValidos = array_map(fn($p) => (int)$p['id'], $personasDisponibles);
$personasGet = array_map('intval', (array)($_GET['personas'] ?? []));
$personasSeleccionadas = array_values(array_intersect($personasGet, $personasIdsValidos));

$nodosIdsDisponibles = array_map(
  fn($r) => (int)$r['idNodo'],
  $db->query("SELECT DISTINCT idNodo FROM rfid_pulseras_lecturas ORDER BY idNodo;")
);
if ($ocultarFiltroNodo) {
  // Nodo fijado desde fuera ($idNodo, ya inyectado por el panel) - no
  // pasa por la validacion de "tiene que tener ya lecturas" de abajo,
  // porque un nodo recien dado de alta sin lecturas todavia tambien
  // tiene que poder ver su propia pagina (vacia) sin problema.
  $nodosSeleccionados = [(int)$idNodo];
} else {
  $nodosGet = array_map('intval', (array)($_GET['nodos'] ?? []));
  $nodosSeleccionados = array_values(array_intersect($nodosGet, $nodosIdsDisponibles));
}

$modoComparacionPersonas = count($personasSeleccionadas) >= 2;
$modoComparacionNodos = count($nodosSeleccionados) >= 2;

// Fragmentos de WHERE reutilizados por el propio card y por las 5
// tablas de detalle (se pasan dentro de $filter). `l` = alias de
// rfid_pulseras_lecturas y `asg` = alias de rfid_pulseras_asignaciones
// en TODAS las consultas de este proyecto, por eso vale el mismo
// fragmento en todas partes sin adaptarlo cada vez.
$sqlFiltroPersonas = $personasSeleccionadas
  ? (' AND asg.id_persona IN (' . implode(',', $personasSeleccionadas) . ')')
  : '';
$sqlFiltroNodos = $nodosSeleccionados
  ? (' AND l.idNodo IN (' . implode(',', $nodosSeleccionados) . ')')
  : '';

$filter = [
  'dateStart' => $dateStartGet,
  'dateEnd' => $dateEndGet,
  'personasSeleccionadas' => $personasSeleccionadas,
  'nodosSeleccionados' => $nodosSeleccionados,
  'sqlFiltroPersonas' => $sqlFiltroPersonas,
  'sqlFiltroNodos' => $sqlFiltroNodos,
  'mapaNodos' => $mapaNodos,
  'nodosPorId' => $nodosPorId,
  'ocultarFiltroNodo' => $ocultarFiltroNodo,
  'routeTable' => "views/partials/pulseras/$table",
];

// --- KPIs / graficos: agregado normal (0 o 1 seleccionados) ---
if (!$modoComparacionPersonas && !$modoComparacionNodos) {
  $sqlResumen = "SELECT
      COUNT(*) AS total_pasos,
      COUNT(DISTINCT asg.id_persona) AS personas_distintas,
      COUNT(DISTINCT l.idNodo) AS nodos_distintos
    FROM rfid_pulseras_lecturas l
    LEFT JOIN rfid_pulseras_asignaciones asg
      ON asg.llavepinserial = l.rfid
      AND l.fecha_evento >= asg.fecha_desde
      AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
    WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
      $sqlFiltroPersonas
      $sqlFiltroNodos;";
  $resumenRows = $db->query($sqlResumen);
  $resumen = $resumenRows[0] ?? ['total_pasos' => 0, 'personas_distintas' => 0, 'nodos_distintos' => 0];

  $sqlHoraPunta = "SELECT HOUR(l.fecha_evento) AS hora, COUNT(*) AS total
    FROM rfid_pulseras_lecturas l
    LEFT JOIN rfid_pulseras_asignaciones asg
      ON asg.llavepinserial = l.rfid
      AND l.fecha_evento >= asg.fecha_desde
      AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
    WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
      $sqlFiltroPersonas
      $sqlFiltroNodos
    GROUP BY hora;";
  $horaPuntaRows = $db->query($sqlHoraPunta);
  $horaPuntaDatos = array_fill(0, 24, 0);
  foreach ($horaPuntaRows as $row) {
    $horaPuntaDatos[(int)$row['hora']] = (int)$row['total'];
  }
  $horaMasActiva = array_search(max($horaPuntaDatos), $horaPuntaDatos);
  $seriesHoraPunta = [['name' => 'Pasos', 'data' => array_values($horaPuntaDatos)]];

  $sqlPorDia = "SELECT DATE(l.fecha_evento) AS dia, COUNT(*) AS total
    FROM rfid_pulseras_lecturas l
    LEFT JOIN rfid_pulseras_asignaciones asg
      ON asg.llavepinserial = l.rfid
      AND l.fecha_evento >= asg.fecha_desde
      AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
    WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
      $sqlFiltroPersonas
      $sqlFiltroNodos
    GROUP BY dia ORDER BY dia;";
  $porDiaRows = $db->query($sqlPorDia);
  $porDiaEtiquetas = array_map(fn($r) => $r['dia'], $porDiaRows);
  $seriesPorDia = [['name' => 'Pasos', 'data' => array_map(fn($r) => (int)$r['total'], $porDiaRows)]];
}

// --- Modo comparacion: una fila/serie por cada persona seleccionada Y,
// independientemente, una fila/serie por cada nodo seleccionado - si se
// eligen 2+ de cada, se ven LAS DOS comparativas a la vez (no se
// sustituyen entre si). Cuando ambas estan activas, la comparativa de
// personas se acota ademas a los nodos elegidos ("de estas personas,
// solo lo que paso por estos nodos") y viceversa. Los graficos combinan
// las series de ambas comparativas en el mismo grafico (distinguibles
// por el nombre en la leyenda). ---
$comparativaPersonas = [];
$comparativaNodos = [];
$seriesHoraPuntaComparacion = [];
$seriesPorDiaComparacion = [];
$etiquetasDiaComparacion = [];

if ($modoComparacionPersonas) {
  foreach ($personasDisponibles as $p) {
    if (!in_array((int)$p['id'], $personasSeleccionadas, true)) continue;
    $idP = (int)$p['id'];
    $sqlP = "SELECT COUNT(*) AS total_pasos, COUNT(DISTINCT l.idNodo) AS nodos_distintos
      FROM rfid_pulseras_lecturas l
      JOIN rfid_pulseras_asignaciones asg
        ON asg.llavepinserial = l.rfid
        AND l.fecha_evento >= asg.fecha_desde
        AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
      WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
        AND asg.id_persona = $idP
        $sqlFiltroNodos;";
    $r = $db->query($sqlP)[0] ?? ['total_pasos' => 0, 'nodos_distintos' => 0];
    $comparativaPersonas[] = [
      'nombre' => trim($p['nombre'] . ' ' . ($p['apellidos'] ?? '')),
      'total_pasos' => (int)$r['total_pasos'],
      'nodos_distintos' => (int)$r['nodos_distintos'],
    ];

    $sqlHp = "SELECT HOUR(l.fecha_evento) AS hora, COUNT(*) AS total
      FROM rfid_pulseras_lecturas l
      JOIN rfid_pulseras_asignaciones asg
        ON asg.llavepinserial = l.rfid
        AND l.fecha_evento >= asg.fecha_desde
        AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
      WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
        AND asg.id_persona = $idP
        $sqlFiltroNodos
      GROUP BY hora;";
    $datosHp = array_fill(0, 24, 0);
    foreach ($db->query($sqlHp) as $row) { $datosHp[(int)$row['hora']] = (int)$row['total']; }
    $seriesHoraPuntaComparacion[] = ['name' => trim($p['nombre']), 'data' => array_values($datosHp)];

    $sqlPd = "SELECT DATE(l.fecha_evento) AS dia, COUNT(*) AS total
      FROM rfid_pulseras_lecturas l
      JOIN rfid_pulseras_asignaciones asg
        ON asg.llavepinserial = l.rfid
        AND l.fecha_evento >= asg.fecha_desde
        AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
      WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
        AND asg.id_persona = $idP
        $sqlFiltroNodos
      GROUP BY dia ORDER BY dia;";
    $filasPd = $db->query($sqlPd);
    if (count($filasPd) > count($etiquetasDiaComparacion)) {
      $etiquetasDiaComparacion = array_map(fn($r) => $r['dia'], $filasPd);
    }
    $seriesPorDiaComparacion[] = ['name' => trim($p['nombre']), 'data' => array_map(fn($r) => (int)$r['total'], $filasPd)];
  }
}

if ($modoComparacionNodos) {
  foreach ($nodosSeleccionados as $idNodoSel) {
    $nombreNodoSel = nombreDeNodo($idNodoSel, $nodosPorId);
    $sqlN = "SELECT COUNT(*) AS total_pasos, COUNT(DISTINCT asg.id_persona) AS personas_distintas
      FROM rfid_pulseras_lecturas l
      LEFT JOIN rfid_pulseras_asignaciones asg
        ON asg.llavepinserial = l.rfid
        AND l.fecha_evento >= asg.fecha_desde
        AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
      WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
        AND l.idNodo = $idNodoSel
        $sqlFiltroPersonas;";
    $r = $db->query($sqlN)[0] ?? ['total_pasos' => 0, 'personas_distintas' => 0];
    $comparativaNodos[] = [
      'nodo' => $nombreNodoSel,
      'total_pasos' => (int)$r['total_pasos'],
      'personas_distintas' => (int)$r['personas_distintas'],
    ];

    $sqlHp = "SELECT HOUR(l.fecha_evento) AS hora, COUNT(*) AS total
      FROM rfid_pulseras_lecturas l
      LEFT JOIN rfid_pulseras_asignaciones asg
        ON asg.llavepinserial = l.rfid
        AND l.fecha_evento >= asg.fecha_desde
        AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
      WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
        AND l.idNodo = $idNodoSel
        $sqlFiltroPersonas
      GROUP BY hora;";
    $datosHp = array_fill(0, 24, 0);
    foreach ($db->query($sqlHp) as $row) { $datosHp[(int)$row['hora']] = (int)$row['total']; }
    $seriesHoraPuntaComparacion[] = ['name' => $nombreNodoSel, 'data' => array_values($datosHp)];

    $sqlPd = "SELECT DATE(l.fecha_evento) AS dia, COUNT(*) AS total
      FROM rfid_pulseras_lecturas l
      LEFT JOIN rfid_pulseras_asignaciones asg
        ON asg.llavepinserial = l.rfid
        AND l.fecha_evento >= asg.fecha_desde
        AND (asg.fecha_hasta IS NULL OR l.fecha_evento < asg.fecha_hasta)
      WHERE l.fecha_evento BETWEEN '{$filter['dateStart']} 00:00:00' AND '{$filter['dateEnd']} 23:59:59'
        AND l.idNodo = $idNodoSel
        $sqlFiltroPersonas
      GROUP BY dia ORDER BY dia;";
    $filasPd = $db->query($sqlPd);
    if (count($filasPd) > count($etiquetasDiaComparacion)) {
      $etiquetasDiaComparacion = array_map(fn($r) => $r['dia'], $filasPd);
    }
    $seriesPorDiaComparacion[] = ['name' => $nombreNodoSel, 'data' => array_map(fn($r) => (int)$r['total'], $filasPd)];
  }
}
?>
<script>
  const storeEstadisticasPulseras = {
    filter: <?= json_encode($filter) ?>,
    personasDisponibles: <?= json_encode(array_map(fn($p) => ['id' => (int)$p['id'], 'texto' => trim($p['nombre'] . ' ' . ($p['apellidos'] ?? ''))], $personasDisponibles)) ?>,
    nodosDisponibles: <?= json_encode(array_map(fn($id) => ['id' => $id, 'texto' => nombreDeNodo($id, $nodosPorId)], $nodosIdsDisponibles)) ?>,
    textoBusquedaPersona: '',
    textoBusquedaNodo: '',
    mostrarPersonas: false,
    mostrarNodos: false,

    init() {
      // Recargar tablas visibles (paginacion/orden) con los datos que ya
      // vinieron del servidor - esto NO filtra, solo da formato de tabla.
      loadTable("<?= $table ?>", [10, 8, 15, 12, 12], [0, "desc"], 50, true);
    },

    // Select buscable: al hacer foco/clic se ve la lista completa (como
    // un <select> normal), y escribir la filtra - no hace falta escribir
    // nada para poder desplegarla y elegir.
    resultadosPersona() {
      const q = this.textoBusquedaPersona.trim().toLowerCase();
      return this.personasDisponibles
        .filter(p => !this.filter.personasSeleccionadas.includes(p.id))
        .filter(p => q === '' || p.texto.toLowerCase().includes(q))
        .slice(0, 30);
    },
    agregarPersona(p) {
      this.filter.personasSeleccionadas.push(p.id);
      this.textoBusquedaPersona = '';
    },
    quitarPersona(id) {
      this.filter.personasSeleccionadas = this.filter.personasSeleccionadas.filter(x => x !== id);
    },
    nombrePersona(id) {
      const p = this.personasDisponibles.find(p => p.id === id);
      return p ? p.texto : id;
    },

    // Igual que personas: nodo tambien va por id ahora (antes iba por
    // el texto de `placa`).
    resultadosNodo() {
      const q = this.textoBusquedaNodo.trim().toLowerCase();
      return this.nodosDisponibles
        .filter(n => !this.filter.nodosSeleccionados.includes(n.id))
        .filter(n => q === '' || n.texto.toLowerCase().includes(q))
        .slice(0, 30);
    },
    agregarNodo(n) {
      this.filter.nodosSeleccionados.push(n.id);
      this.textoBusquedaNodo = '';
    },
    quitarNodo(id) {
      this.filter.nodosSeleccionados = this.filter.nodosSeleccionados.filter(x => x !== id);
    },
    nombreNodo(id) {
      const n = this.nodosDisponibles.find(n => n.id === id);
      return n ? n.texto : id;
    },

    // Cambiar cualquier filtro (fecha, personas o nodos) recarga la
    // pagina entera con todo en la URL - asi el propio PHP (que ya
    // funciona bien) hace el filtrado real, sin depender de ninguna
    // funcion de AJAX del panel que no controlamos.
    aplicarFiltros() {
      const params = new URLSearchParams();
      params.set('dateStart', this.filter.dateStart);
      params.set('dateEnd', this.filter.dateEnd);
      this.filter.personasSeleccionadas.forEach(id => params.append('personas[]', id));
      this.filter.nodosSeleccionados.forEach(id => params.append('nodos[]', id));
      window.location.search = params.toString();
    },
    async onExcelEstadisticas() {
      // Excel: si se quiere exportar, seguir el patron de
      // generateExcel/excel-matricula-list pero para esto habria que
      // añadir la ruta correspondiente en server_panel (fuera de mi
      // alcance en este diseño - lo dejo indicado, no implementado).
    }
  };
</script>

<div class="card card-custom gutter-b" data-card="true" x-data="storeEstadisticasPulseras" x-init="init()">
  <div class="card-header">
    <div class="card-title">
      <h3 class="card-title align-items-start flex-column">
        <span class="card-label font-weight-bolder text-dark"><?= $title ?></span>
        <span class="text-muted mt-3 font-weight-bold font-size-sm"><?= $description ?></span>
      </h3>
    </div>
    <div class="card-toolbar">
      <ul class="nav nav-pills nav-pills-sm nav-dark-75">
        <li class="nav-item">
          <a href="#" class="btn btn-icon btn-sm btn-light-primary mr-1 ml-3" data-card-tool="toggle">
            <i class="ki ki-arrow-down icon-nm"></i>
          </a>
        </li>
      </ul>
    </div>
  </div>
  <div class="card-body">
    <!-- Filtros: fecha, persona(s), nodo(s) - todos juntos arriba.
         Seleccionar 2+ personas o 2+ nodos activa la comparativa. -->
    <div class="bg-light-primary px-3 py-3 rounded-xl border border-light">
      <div class="row align-items-start">
        <div class="col-6 col-md-2 my-2">
          <label class="font-weight-bolder text-dark-75 mb-1">Desde:</label>
          <input type="date" class="form-control date-picker" x-model="filter.dateStart">
        </div>
        <div class="col-6 col-md-2 my-2">
          <label class="font-weight-bolder text-dark-75 mb-1">Hasta:</label>
          <input type="date" class="form-control date-picker" x-model="filter.dateEnd">
        </div>

        <div class="col-12 <?= $ocultarFiltroNodo ? 'col-md-8' : 'col-md-4' ?> my-2 position-relative" @click.outside="mostrarPersonas = false">
          <label class="font-weight-bolder text-dark-75 mb-1">Persona(s) <span class="text-muted font-weight-normal">(2+ = comparar)</span>:</label>
          <div class="input-group">
            <input type="text" class="form-control" placeholder="Buscar o seleccionar persona..."
              x-model="textoBusquedaPersona"
              @focus="mostrarPersonas = true"
              @keydown.escape="mostrarPersonas = false">
            <div class="input-group-append">
              <span class="input-group-text bg-white" @click="mostrarPersonas = !mostrarPersonas" style="cursor: pointer;">
                <i class="ki ki-arrow-down icon-sm"></i>
              </span>
            </div>
          </div>
          <div class="list-group position-absolute w-100 shadow" style="z-index: 20; max-height: 250px; overflow-y: auto;" x-show="mostrarPersonas">
            <template x-for="p in resultadosPersona()" :key="p.id">
              <a href="#" class="list-group-item list-group-item-action py-2" @click.prevent="agregarPersona(p); mostrarPersonas = false;" x-text="p.texto"></a>
            </template>
            <div class="list-group-item text-muted py-2" x-show="resultadosPersona().length === 0">No hay más resultados</div>
          </div>
          <div class="mt-3">
            <template x-for="id in filter.personasSeleccionadas" :key="id">
              <div class="border border-primary rounded p-2 d-inline-flex align-items-center bg-light-primary mr-2 mb-2 shadow-sm">
                <span class="font-weight-bold text-dark mr-3" x-text="nombrePersona(id)"></span>
                <a href="#" class="text-danger font-weight-bold" style="font-size: 1.25rem; line-height: 1; text-decoration: none;" @click.prevent="quitarPersona(id)" title="Quitar">&times;</a>
              </div>
            </template>
          </div>
        </div>

        <?php if (!$ocultarFiltroNodo): ?>
        <div class="col-12 col-md-4 my-2 position-relative" @click.outside="mostrarNodos = false">
          <label class="font-weight-bolder text-dark-75 mb-1">Nodo(s) <span class="text-muted font-weight-normal">(2+ = comparar)</span>:</label>
          <div class="input-group">
            <input type="text" class="form-control" placeholder="Buscar o seleccionar nodo..."
              x-model="textoBusquedaNodo"
              @focus="mostrarNodos = true"
              @keydown.escape="mostrarNodos = false">
            <div class="input-group-append">
              <span class="input-group-text bg-white" @click="mostrarNodos = !mostrarNodos" style="cursor: pointer;">
                <i class="ki ki-arrow-down icon-sm"></i>
              </span>
            </div>
          </div>
          <div class="list-group position-absolute w-100 shadow" style="z-index: 20; max-height: 250px; overflow-y: auto;" x-show="mostrarNodos">
            <template x-for="n in resultadosNodo()" :key="n.id">
              <a href="#" class="list-group-item list-group-item-action py-2" @click.prevent="agregarNodo(n); mostrarNodos = false;" x-text="n.texto"></a>
            </template>
            <div class="list-group-item text-muted py-2" x-show="resultadosNodo().length === 0">No hay más resultados</div>
          </div>
          <div class="mt-3">
            <template x-for="id in filter.nodosSeleccionados" :key="id">
              <div class="border border-success rounded p-2 d-inline-flex align-items-center bg-light-success mr-2 mb-2 shadow-sm">
                <span class="font-weight-bold text-dark mr-3" x-text="nombreNodo(id)"></span>
                <a href="#" class="text-danger font-weight-bold" style="font-size: 1.25rem; line-height: 1; text-decoration: none;" @click.prevent="quitarNodo(id)" title="Quitar">&times;</a>
              </div>
            </template>
          </div>
        </div>
        <?php endif; ?>

        <div class="col-12 my-2">
          <button type="button" class="btn btn-primary" @click="aplicarFiltros()">Aplicar filtros</button>
        </div>
      </div>
    </div>

    <?php if (!$modoComparacionPersonas && !$modoComparacionNodos): ?>
      <!-- KPIs de resumen del rango/filtros seleccionados -->
      <div class="row mt-4">
        <div class="col-md-4">
          <div class="card bg-light-primary card-custom text-center p-4">
            <span class="font-size-h1 font-weight-bolder text-primary"><?= (int)$resumen['total_pasos'] ?></span>
            <span class="font-weight-bold text-muted">Pasos totales</span>
          </div>
        </div>
        <div class="col-md-4">
          <div class="card bg-light-success card-custom text-center p-4">
            <span class="font-size-h1 font-weight-bolder text-success"><?= (int)$resumen['personas_distintas'] ?></span>
            <span class="font-weight-bold text-muted">Personas distintas</span>
          </div>
        </div>
        <div class="col-md-4">
          <div class="card bg-light-warning card-custom text-center p-4">
            <span class="font-size-h1 font-weight-bolder text-warning"><?= $horaMasActiva ?>:00h</span>
            <span class="font-weight-bold text-muted">
              <?php if ($ocultarFiltroNodo): ?>
                Hora punta
              <?php else: ?>
                Hora punta (<?= (int)$resumen['nodos_distintos'] ?> ubicaciones distintas)
              <?php endif; ?>
            </span>
          </div>
        </div>
      </div>
    <?php else: ?>
      <!-- Modo comparacion: una fila por persona y/o por nodo en vez de
           un unico numero agregado - las dos comparativas se muestran a
           la vez si ambas estan activas, ninguna sustituye a la otra. -->
      <div class="row mt-4">
        <?php if ($modoComparacionPersonas): ?>
          <div class="col-12 <?= $modoComparacionNodos ? 'col-lg-6' : '' ?> mb-4">
            <h5 class="font-weight-bolder text-dark mb-3">Comparativa por persona</h5>
            <div class="table-responsive">
              <table class="table table-head-custom table-vertical-center">
                <thead>
                  <tr>
                    <th>Persona</th>
                    <th>Pasos totales</th>
                    <?php if (!$ocultarFiltroNodo): ?><th>Ubicaciones distintas</th><?php endif; ?>
                  </tr>
                </thead>
                <tbody>
                  <?php foreach ($comparativaPersonas as $c): ?>
                    <tr>
                      <td><?= htmlspecialchars($c['nombre']) ?></td>
                      <td><?= $c['total_pasos'] ?></td>
                      <?php if (!$ocultarFiltroNodo): ?><td><?= $c['nodos_distintos'] ?></td><?php endif; ?>
                    </tr>
                  <?php endforeach; ?>
                </tbody>
              </table>
            </div>
          </div>
        <?php endif; ?>
        <?php if ($modoComparacionNodos): ?>
          <div class="col-12 <?= $modoComparacionPersonas ? 'col-lg-6' : '' ?> mb-4">
            <h5 class="font-weight-bolder text-dark mb-3">Comparativa por nodo</h5>
            <div class="table-responsive">
              <table class="table table-head-custom table-vertical-center">
                <thead><tr><th>Nodo</th><th>Pasos totales</th><th>Personas distintas</th></tr></thead>
                <tbody>
                  <?php foreach ($comparativaNodos as $c): ?>
                    <tr>
                      <td><?= nodoConMapa($c['nodo'], $mapaNodos) ?></td>
                      <td><?= $c['total_pasos'] ?></td>
                      <td><?= $c['personas_distintas'] ?></td>
                    </tr>
                  <?php endforeach; ?>
                </tbody>
              </table>
            </div>
          </div>
        <?php endif; ?>
      </div>
    <?php endif; ?>

    <!-- Graficos: hora punta y distribucion por dia. En modo
         comparacion, una serie por persona/nodo en vez de una sola. -->
    <div class="row mt-4">
      <div class="col-md-6">
        <h5 class="font-weight-bolder text-dark mb-3">Pasos por hora del día</h5>
        <div id="chart-hora-punta"></div>
      </div>
      <div class="col-md-6">
        <h5 class="font-weight-bolder text-dark mb-3">Pasos por día</h5>
        <div id="chart-por-dia"></div>
      </div>
    </div>

    <script>
      // Requiere ApexCharts (viene de fabrica con Metronic en casi todas
      // las versiones v7/v8) - si el panel usa otra libreria de graficos,
      // adaptar esta parte, el resto (PHP/consultas) no cambia.
      document.addEventListener('DOMContentLoaded', function () {
        new ApexCharts(document.querySelector("#chart-hora-punta"), {
          chart: { type: 'bar', height: 300, stacked: false },
          series: <?= json_encode($modoComparacionPersonas || $modoComparacionNodos ? $seriesHoraPuntaComparacion : $seriesHoraPunta) ?>,
          xaxis: { categories: <?= json_encode(range(0, 23)) ?>, title: { text: 'Hora del día' } },
        }).render();

        new ApexCharts(document.querySelector("#chart-por-dia"), {
          chart: { type: 'line', height: 300 },
          series: <?= json_encode($modoComparacionPersonas || $modoComparacionNodos ? $seriesPorDiaComparacion : $seriesPorDia) ?>,
          xaxis: { categories: <?= json_encode($modoComparacionPersonas || $modoComparacionNodos ? $etiquetasDiaComparacion : $porDiaEtiquetas) ?>, title: { text: 'Fecha' } },
        }).render();
      });
    </script>

    <!-- Tablas detalladas, en pestañas para no saturar la vista. Todas
         respetan ya los filtros de persona(s)/nodo(s) de arriba, ademas
         de la fecha. -->
    <ul class="nav nav-tabs mt-4" role="tablist">
      <li class="nav-item">
        <a class="nav-link active" data-toggle="tab" href="#tab-listado">Listado completo</a>
      </li>
      <li class="nav-item">
        <a class="nav-link" data-toggle="tab" href="#tab-personas">Por persona</a>
      </li>
      <?php if (!$ocultarFiltroNodo): ?>
      <li class="nav-item">
        <a class="nav-link" data-toggle="tab" href="#tab-placas">Por ubicación</a>
      </li>
      <?php endif; ?>
      <li class="nav-item">
        <a class="nav-link" data-toggle="tab" href="#tab-transito">Tiempo entre puntos</a>
      </li>
      <?php if (!$ocultarFiltroNodo): ?>
      <li class="nav-item">
        <a class="nav-link" data-toggle="tab" href="#tab-rutas">Rutas</a>
      </li>
      <?php endif; ?>
    </ul>
    <div class="tab-content mt-3">
      <div class="tab-pane fade show active" id="tab-listado">
        <div class="table-responsive">
          <table class="table table-head-custom table-vertical-center" id="table_estadisticas_listado">
            <?php extract($filter); include "views/partials/pulseras/table_estadisticas_listado.php"; ?>
          </table>
        </div>
      </div>
      <div class="tab-pane fade" id="tab-personas">
        <div class="table-responsive">
          <table class="table table-head-custom table-vertical-center" id="table_estadisticas_personas">
            <?php extract($filter); include "views/partials/pulseras/table_estadisticas_personas.php"; ?>
          </table>
        </div>
      </div>
      <?php if (!$ocultarFiltroNodo): ?>
      <div class="tab-pane fade" id="tab-placas">
        <div class="table-responsive">
          <table class="table table-head-custom table-vertical-center" id="table_estadisticas_placas">
            <?php extract($filter); include "views/partials/pulseras/table_estadisticas_placas.php"; ?>
          </table>
        </div>
      </div>
      <?php endif; ?>
      <div class="tab-pane fade" id="tab-transito">
        <div class="table-responsive">
          <table class="table table-head-custom table-vertical-center" id="table_estadisticas_transito">
            <?php extract($filter); include "views/partials/pulseras/table_estadisticas_transito.php"; ?>
          </table>
        </div>
      </div>
      <?php if (!$ocultarFiltroNodo): ?>
      <div class="tab-pane fade" id="tab-rutas">
        <?php extract($filter); include "views/partials/pulseras/table_estadisticas_rutas.php"; ?>
      </div>
      <?php endif; ?>
    </div>
  </div>
</div>

<!-- Popup de mapa: se abre al pulsar cualquier nombre de nodo (tablas
     de detalle y comparativa) que tenga ubicación conocida en
     nodos_mapas.php. Requiere jQuery + Bootstrap 4 JS (ya hacen falta
     para las pestañas data-toggle="tab" de arriba). -->
<div class="modal fade" id="modalMapaNodo" tabindex="-1" role="dialog" aria-hidden="true">
  <div class="modal-dialog modal-lg" role="document">
    <div class="modal-content">
      <div class="modal-header">
        <h5 class="modal-title" id="modalMapaNodoTitulo">Ubicación</h5>
        <button type="button" class="close" data-dismiss="modal" aria-label="Cerrar"><span aria-hidden="true">&times;</span></button>
      </div>
      <div class="modal-body p-0">
        <iframe id="modalMapaNodoIframe" src="" width="100%" height="450" style="border:0;" allowfullscreen loading="lazy" referrerpolicy="strict-origin-when-cross-origin"></iframe>
      </div>
    </div>
  </div>
</div>
<script>
  // OJO: este script va DESPUES en el HTML de donde carga jQuery/Bootstrap
  // en la plantilla real del panel (normalmente al final del body), asi
  // que hay que esperar a DOMContentLoaded antes de usar $ - si no, $ aun
  // no existe cuando esto se ejecuta y el popup se queda vacio en
  // silencio (paso exactamente esto en la primera version).
  document.addEventListener('DOMContentLoaded', function () {
    // Rellena el iframe del popup con la URL del nodo pulsado, y lo vacía
    // al cerrar (para no dejar el mapa cargando en segundo plano). Delegado
    // en document porque los enlaces de nodo se generan dinámicamente en
    // varias tablas distintas.
    $(document).on('show.bs.modal', '#modalMapaNodo', function (evento) {
      const disparador = $(evento.relatedTarget);
      $('#modalMapaNodoIframe').attr('src', disparador.data('mapa-src'));
      $('#modalMapaNodoTitulo').text(disparador.data('mapa-nombre') || 'Ubicación');
    });
    $(document).on('hidden.bs.modal', '#modalMapaNodo', function () {
      $('#modalMapaNodoIframe').attr('src', '');
    });
  });
</script>
