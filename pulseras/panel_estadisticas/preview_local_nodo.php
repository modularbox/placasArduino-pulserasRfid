<?php
/**
 * Igual que preview_local.php pero para probar card_estadisticas_nodo.php
 * (version de un solo nodo fijo) - SOLO para local, no es parte del
 * entregable. Uso: php -S localhost:8091, luego
 * http://localhost:8091/preview_local_nodo.php?idNodo=206
 */
require __DIR__ . '/preview_local_db.php';
$config = require __DIR__ . '/preview_local_config.php';
$db = new DbPreviewLocal($config['host'], $config['user'], $config['pass'], $config['db'], $config['port']);

$idNodo = (int)($_GET['idNodo'] ?? 206);
$nameUser = 'Preview Local';
?>
<!doctype html>
<html lang="es">
<head>
  <meta charset="utf-8">
  <title>Preview local - Estadísticas de un nodo</title>
  <link rel="stylesheet" href="https://cdnjs.cloudflare.com/ajax/libs/bootstrap/4.6.2/css/bootstrap.min.css">
  <style>body { padding: 24px; background: #f3f6f9; } .card { margin-bottom: 1.5rem; }</style>
</head>
<body>
  <div class="container-fluid">
    <h4 class="mb-4">Preview local (nodo fijo) — idNodo=<?= $idNodo ?></h4>
    <?php include __DIR__ . '/card_estadisticas_nodo.php'; ?>
  </div>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/jquery/3.7.1/jquery.min.js"></script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/popper.js/1.16.1/umd/popper.min.js"></script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/bootstrap/4.6.2/js/bootstrap.min.js"></script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/apexcharts/3.45.2/apexcharts.min.js"></script>
  <script>function loadTable() {}</script>
  <script src="https://cdnjs.cloudflare.com/ajax/libs/alpinejs/3.13.5/cdn.min.js" defer></script>
</body>
</html>
