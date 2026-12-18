<?php
/**
 * Arnés de previsualización SOLO para local - Almacén de Credenciales
 * Simula lo mínimo que hace la plantilla real del panel para que
 * rfid_pulseras_asignaciones.php funcione tal cual, sin tocarlo.
 *
 * Uso:
 *   php -S localhost:8000
 *   abrir http://localhost:8000/preview_almacen.php
 */

require __DIR__ . '/preview_local_db.php';
$config = require __DIR__ . '/preview_local_config.php';
$db = new DbPreviewLocal($config['host'], $config['user'], $config['pass'], $config['db'], $config['port']);

?>
<!doctype html>
<html lang="es">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Preview local - Almacén Credenciales</title>
  <link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/bootstrap/4.6.2/css/bootstrap.min.css">
  
  <!-- Iconos de Metronic (simulación básica para que se vean las flechas/checks) -->
  <link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/font-awesome/5.15.4/css/all.min.css">
  
  <style>
    body { padding: 24px; background: #f3f6f9; }
    [x-cloak] { display: none !important; }
    .card { margin-bottom: 1.5rem; background: #ffffff; border-radius: 0.42rem; border: 0; box-shadow: 0 0px 10px 0 rgba(82,63,105,0.05); }
    .table-head-custom th { text-transform: uppercase; font-size: 0.9rem; font-weight: 600; color: #B5B5C3; padding-top: 1.5rem; padding-bottom: 1.5rem; }
    .table-vertical-center td, .table-vertical-center th { vertical-align: middle; }
    .btn-icon { height: 35px; width: 35px; display: inline-flex; align-items: center; justify-content: center; padding: 0; }
    
    /* Mapeo de algunos iconos .ki a FontAwesome para que los veas en local sin el CSS real de Metronic */
    .ki-check::before { content: "\f00c"; font-family: "Font Awesome 5 Free"; font-weight: 900; }
    .ki-trash::before { content: "\f2ed"; font-family: "Font Awesome 5 Free"; font-weight: 900; }
    .ki-arrow-down::before { content: "\f078"; font-family: "Font Awesome 5 Free"; font-weight: 900; }
    .ki-bold-arrow-back::before { content: "\f060"; font-family: "Font Awesome 5 Free"; font-weight: 900; }
    .ki-bold-arrow-next::before { content: "\f061"; font-family: "Font Awesome 5 Free"; font-weight: 900; }
  </style>
</head>
<body>
  <div class="container-fluid">
    <?php include __DIR__ . '/rfid_pulseras_asignaciones.php'; ?>
  </div>

  <script src="https://cdnjs.cloudflare.com/ajax/libs/jquery/3.7.1/jquery.min.js"></script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/bootstrap/4.6.2/js/bootstrap.min.js"></script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/alpinejs/3.13.5/cdn.min.js" defer></script>
</body>
</html>
