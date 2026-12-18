<?php
/**
 * Helpers para pintar un nombre de nodo como texto clicable que abre el
 * popup del mapa (#modalMapaNodo, definido en card_estadisticas_personas.php).
 * Se requiere una sola vez desde card_estadisticas_personas.php - al
 * estar en el mismo scope de ejecución que PHP usa para los include,
 * las funciones ya quedan disponibles en las 5 tablas de detalle sin
 * volver a requerirlo ahí.
 */

// Compara nombres de nodo sin distinguir mayúsculas ni acentos, para
// que no haga falta que el valor real de `placa` (lo manda el firmware)
// coincida carácter a carácter con las claves de nodos_mapas.php.
function normalizarNombreNodo(string $s): string
{
  $s = trim(mb_strtolower($s, 'UTF-8'));
  return strtr($s, ['á' => 'a', 'é' => 'e', 'í' => 'i', 'ó' => 'o', 'ú' => 'u', 'ñ' => 'n', 'ü' => 'u']);
}

// Devuelve el HTML para un nombre de nodo: si hay mapa conocido para
// ese nombre, un enlace que abre el popup; si no, el texto escapado sin
// más (nunca falla ni oculta el nombre si no encuentra el mapa).
function nodoConMapa(string $nombreNodo, array $mapaNodos): string
{
  $normalizado = normalizarNombreNodo($nombreNodo);
  $urlMapa = null;
  foreach ($mapaNodos as $nombreMapa => $url) {
    if (normalizarNombreNodo($nombreMapa) === $normalizado) {
      $urlMapa = $url;
      break;
    }
  }

  $textoEscapado = htmlspecialchars($nombreNodo);
  if ($urlMapa === null) {
    return $textoEscapado;
  }

  return '<a href="#" data-toggle="modal" data-target="#modalMapaNodo"'
    . ' data-mapa-src="' . htmlspecialchars($urlMapa, ENT_QUOTES) . '"'
    . ' data-mapa-nombre="' . htmlspecialchars($nombreNodo, ENT_QUOTES) . '">'
    . $textoEscapado . ' 📍</a>';
}
