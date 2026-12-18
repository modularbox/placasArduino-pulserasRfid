<?php
/**
 * Arnés de previsualización SOLO para local - NO es parte del
 * entregable para el panel real, no se copia a ningún sitio.
 *
 * Simula lo mínimo que hace la plantilla real del panel para que
 * card_estadisticas_personas.php funcione tal cual, sin tocarlo:
 *   - $db: conexión de verdad a tu BD local (panel_bd_prod, 127.0.0.1)
 *   - $idNodo, $nameUser, $idUser: variables que la plantilla real ya
 *     inyecta, aquí puestas a mano con valores de prueba
 *   - Bootstrap 4 + jQuery + Popper (para que funcionen las pestañas
 *     data-toggle="tab"), Alpine.js y ApexCharts por CDN
 *   - loadTable(): stub vacío - en el panel real la pone Metronic
 *     (orden/paginación de tabla), aquí no hace nada, no afecta al
 *     filtrado real
 *
 * OJO: no vas a ver el tema visual real de Metronic (iconos "ki-*",
 * colores exactos) porque esos vienen del CSS del panel, que no tengo
 * aquí - esto es para probar que la LÓGICA (filtros, comparativa,
 * consultas SQL) funciona bien contra datos reales, no para ver el
 * diseño final pixel a pixel.
 *
 * Uso:
 *   php -S localhost:8000
 *   abrir http://localhost:8000/preview_local.php
 */

require __DIR__ . '/preview_local_db.php';
$config = require __DIR__ . '/preview_local_config.php';
$db = new DbPreviewLocal($config['host'], $config['user'], $config['pass'], $config['db'], $config['port']);

// Variables que en el panel real inyecta la plantilla general - aquí
// con valores de prueba, no afectan a las consultas de estadísticas
// (ya no usan $idUser desde que se quitó card_alta_personas.php).
$idNodo = 1;
$nameUser = 'Preview Local';
$idUser = 1;
?>
<!doctype html>
<html lang="es">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Preview local - Estadísticas de pulseras</title>
  <link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/bootstrap/4.6.2/css/bootstrap.min.css">
  <style>
    body { padding: 24px; background: #f3f6f9; }
    [x-cloak] { display: none !important; }
    .card { margin-bottom: 1.5rem; }
  </style>
</head>
<body>
  <div class="container-fluid">
    <?php include __DIR__ . '/card_estadisticas_personas.php'; ?>
  </div>

  <script src="https://cdnjs.cloudflare.com/ajax/libs/jquery/3.7.1/jquery.min.js"></script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/popper.js/1.16.1/umd/popper.min.js"></script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/bootstrap/4.6.2/js/bootstrap.min.js"></script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/apexcharts/3.45.2/apexcharts.min.js"></script>
  <script>
    // Stub - en el panel real esto lo pone Metronic (orden/paginación
    // de tabla). No afecta al filtrado real, que va todo por SQL/URL.
    function loadTable() {}
  </script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/alpinejs/3.13.5/cdn.min.js" defer></script>
</body>
</html>
