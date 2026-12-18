<?php
/**
 * Envoltorio mínimo de mysqli que imita la única parte de la API real
 * de $db que usan estos archivos: $db->query($sql) devolviendo un array
 * de arrays asociativos. Solo para preview_local.php - el panel real
 * usa su propia clase $db, esto NO es una implementación de referencia
 * para copiar allí.
 */
class DbPreviewLocal
{
  private mysqli $conexion;

  public function __construct(string $host, string $user, string $pass, string $db, int $port)
  {
    mysqli_report(MYSQLI_REPORT_OFF);
    $this->conexion = new mysqli($host, $user, $pass, $db, $port);
    if ($this->conexion->connect_error) {
      die('No se pudo conectar a la BD local (' . $host . '): ' . $this->conexion->connect_error);
    }
    $this->conexion->set_charset('utf8mb4');
  }

  public function query(string $sql): array
  {
    $resultado = $this->conexion->query($sql);
    if ($resultado === false) {
      die('<pre>Error SQL: ' . htmlspecialchars($this->conexion->error) . "\n\nConsulta:\n" . htmlspecialchars($sql) . '</pre>');
    }
    if ($resultado === true) {
      return []; // consultas sin resultado (no se usa aqui, pero por si acaso)
    }
    $filas = $resultado->fetch_all(MYSQLI_ASSOC);

    // SOLO PREVIEW LOCAL: tu BD local no tiene nodos todavía, así que se
    // añaden 2 de mentira aquí (no en la BD, no en card_estadisticas_personas.php)
    // solo para poder ver cómo se vería el selector/comparativa de nodos
    // con datos. Usan 2 nombres reales de nodos_mapas.php a propósito,
    // para poder probar el popup de mapa a la vez.
    if (str_contains($sql, 'DISTINCT placa AS nodo')) {
      $filas[] = ['nodo' => 'Albergue'];
      $filas[] = ['nodo' => 'Ayuntamiento'];
    }

    return $filas;
  }
}
