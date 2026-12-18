<?php
/**
 * Estadísticas de un ÚNICO nodo (para el apartado separado por
 * ubicación, aparte del apartado general donde se ven todos los nodos
 * juntos con su propio filtro - ese es card_estadisticas_personas.php).
 *
 * No duplica nada: reutiliza el mismo card_estadisticas_personas.php de
 * siempre, solo que le fija el nodo y le dice que oculte su selector de
 * Nodo(s) (no tiene sentido elegir otro aquí). El filtro de fecha y de
 * Persona(s) siguen funcionando igual (para ver, dentro de este nodo,
 * quién ha pasado y comparar entre personas).
 *
 * @var int $idNodo El id (safey_nodos.id) del nodo que se está viendo -
 *   lo tiene que inyectar la plantilla/router del panel al entrar en la
 *   sección de este nodo en concreto (es la misma variable que ya
 *   estaba prevista en el docblock de card_estadisticas_personas.php).
 *
 * Ids reales confirmados por el usuario (septiembre 2026), por si hace
 * falta para montar el menú/las URLs de cada nodo en el panel:
 *   Consultorio médico  = 201
 *   Casa de Cultura      = 202
 *   Ayuntamiento         = 203
 *   Iglesia              = 204
 *   Sala Velatorio       = 205
 *   Cementerio           = 206
 *   Parque de la Laguna  = 207
 *   Pistas Deportivas    = 208
 *   Parque del Puente    = 209
 *   Albergue             = 210
 */

$ocultarFiltroNodo = true;
include __DIR__ . '/card_estadisticas_personas.php';
