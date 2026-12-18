-- Esquema para la sección de estadísticas de pulseras (personas: vale
-- tanto para mayores como para niños, no solo residencia de mayores).
-- Esto NO se ejecuta automáticamente - lo crea/ejecuta el usuario
-- manualmente en la base de datos de producción cuando lo tenga revisado.

-- ============================================================
-- MIGRACION 1 (histórico): abuelos_pulseras* -> personas_pulseras*
-- ============================================================
-- Si ya tenías las tablas antiguas "abuelos_pulseras*" creadas con datos
-- reales dentro, NO las borres y las vuelvas a crear - renómbralas para
-- conservar los datos:
--   RENAME TABLE abuelos_pulseras TO personas_pulseras;
--   RENAME TABLE abuelos_pulseras_asignaciones TO personas_pulseras_asignaciones;
--   RENAME TABLE abuelos_pulseras_lecturas TO personas_pulseras_lecturas;
-- Y después añade las columnas nuevas con:
--   ALTER TABLE personas_pulseras
--     ADD COLUMN edad INT NULL,
--     ADD COLUMN genero VARCHAR(20) NULL,
--     ADD COLUMN en_residencia TINYINT(1) DEFAULT 1;
-- (si la tabla es nueva, ya sale creada así directamente, sin ALTER)

-- ============================================================
-- MIGRACION 2 (agosto 2026): fusión con las tablas legacy
-- `safey_accesos` / `safey_credenciales_llaves`, y renombrado de
-- las 3 tablas personas_pulseras* a rfid_pulseras*.
-- Esto NO se ejecuta automáticamente - revísalo y ejecútalo tú
-- mismo en la base de datos de producción (panel_bd_prod).
-- ============================================================

-- 1) personas_pulseras queda EN DESUSO a partir de ahora: las personas
--    se crean y se buscan en `safey_accesos` (tabla legacy ya existente,
--    ver safey_accesos.sql) en el momento de asignar un rfid. Se
--    renombra igualmente para mantener la familia "rfid_pulseras_"
--    consistente, pero deja de recibir escrituras nuevas.
RENAME TABLE personas_pulseras TO rfid_pulseras;

-- 2) personas_pulseras_asignaciones se fusiona con
--    safey_credenciales_llaves: se añaden sus columnas y se renombra
--    `rfid` a `llavepinserial` para que casen los nombres. La FK de
--    id_persona pasa a apuntar a safey_accesos (ya no a rfid_pulseras).
--
--    Nombre real de la FK confirmado (information_schema.KEY_COLUMN_USAGE):
--    personas_pulseras_asignaciones_ibfk_1 (id_persona -> personas_pulseras.id)
ALTER TABLE personas_pulseras_asignaciones
  DROP FOREIGN KEY personas_pulseras_asignaciones_ibfk_1;

ALTER TABLE personas_pulseras_asignaciones
  CHANGE COLUMN rfid llavepinserial VARCHAR(255) NOT NULL,
  MODIFY COLUMN id_persona INT(11) NULL,
  ADD COLUMN idusuario INT(11) DEFAULT NULL,
  ADD COLUMN descripcion VARCHAR(255) DEFAULT NULL,
  ADD COLUMN llaveserie VARCHAR(255) DEFAULT NULL,
  ADD COLUMN tipo INT(11) DEFAULT NULL,
  ADD COLUMN frecuencia DECIMAL(6,2) DEFAULT NULL,
  ADD COLUMN color VARCHAR(20) DEFAULT NULL,
  ADD COLUMN fechaalta DATE DEFAULT NULL;
-- id_persona pasa a admitir NULL: no todas las credenciales de la tabla
-- vieja estaban asignadas a alguien (ver MIGRACION 3, filas con
-- idacceso=0) - NULL representa "sin asignar", sin inventar ningun
-- valor magico ni tocar la tabla compartida safey_accesos. Un FK normal
-- ya permite NULL sin configuracion extra (solo se valida cuando el
-- valor NO es NULL).

-- De safey_credenciales_llaves se descartan a propósito:
--   idacceso      -> ya lo teníamos como id_persona, no se duplica
--   idllavealmacen -> se prescinde, no se añade
--   borrado        -> se prescinde, no se añade

ALTER TABLE personas_pulseras_asignaciones
  ADD CONSTRAINT fk_rfid_pulseras_asignaciones_persona
    FOREIGN KEY (id_persona) REFERENCES safey_accesos(id);
-- Requiere que safey_accesos.id sea PRIMARY KEY / UNIQUE en tu
-- producción real - la copia de safey_accesos.sql que me pasaste no
-- trae los índices, solo la definición de columnas.

RENAME TABLE personas_pulseras_asignaciones TO rfid_pulseras_asignaciones;

-- 3) personas_pulseras_lecturas: sin cambios de columnas, solo se
--    renombra.
RENAME TABLE personas_pulseras_lecturas TO rfid_pulseras_lecturas;

-- ============================================================
-- MIGRACION 3 (agosto 2026): rellenar rfid_pulseras_asignaciones
-- con los datos de la tabla antigua safey_credenciales_llaves_copy
-- (de la que os vais a deshacer). Esto NO se ejecuta automáticamente
-- - revísalo y ejecútalo tú mismo. Va dentro de una transacción para
-- que puedas revisar el resultado ANTES de confirmarlo de verdad.
--
-- IMPORTANTE (visto al ejecutarlo en local): la mayoría de filas de la
-- tabla vieja tienen idacceso=0, que es el valor centinela que usaba el
-- sistema viejo para "credencial sin asignar todavía" (no una persona
-- real con id=0). Esas filas SÍ se migran, pero con id_persona = NULL
-- - por eso la ALTER de la MIGRACION 2 ya deja esa columna en NULL.
--
-- SUPUESTOS que hago aquí, revísalos antes de lanzar:
--   1) safey_credenciales_llaves_copy está en la MISMA base de datos
--      que rfid_pulseras_asignaciones (panel_bd_prod) - si estuviera
--      en un servidor/BD distinto, este INSERT...SELECT no vale tal
--      cual, habría que exportar/importar aparte.
--   2) La columna `borrado` de la tabla vieja usa 'n'/'s' (no/sí),
--      igual que en safey_accesos y el resto de tablas de este
--      proyecto - solo se migran las filas NO borradas ('n').
--   3) safey_credenciales_llaves_copy tiene la misma estructura que
--      safey_credenciales_llaves que me pasaste (id, idusuario,
--      descripcion, idacceso, llaveserie, llavepinserial, tipo,
--      frecuencia, color, idllavealmacen, borrado, fechaalta).
-- ============================================================

START TRANSACTION;

-- Paso 0 (opcional pero recomendado): antes de insertar nada, mira
-- cuántas filas se van a migrar (con persona / sin asignar) y cuántas
-- se van a descartar y por qué motivo, para pillar sorpresas ANTES de
-- tocar la tabla nueva.
SELECT
  COUNT(*) AS total_filas_tabla_vieja,
  SUM(v.borrado = 's') AS descartadas_por_borrado,
  SUM(v.borrado <> 's' AND (v.idacceso = 0 OR v.idacceso IS NULL)) AS se_migrarian_sin_asignar,
  SUM(v.borrado <> 's' AND v.idacceso <> 0 AND v.idacceso IS NOT NULL AND sa.id IS NULL) AS descartadas_idacceso_huerfano,
  SUM(v.borrado <> 's' AND v.idacceso <> 0 AND v.idacceso IS NOT NULL AND sa.id IS NOT NULL) AS se_migrarian_con_persona
FROM safey_credenciales_llaves_copy v
LEFT JOIN safey_accesos sa ON sa.id = v.idacceso;

-- Paso 1a: filas que SÍ tenían una persona real asignada (idacceso
-- distinto de 0 y que existe en safey_accesos). Se excluyen las
-- borradas y las de idacceso "huérfano" (un idacceso que ya no existe
-- en safey_accesos - probablemente una persona borrada hace tiempo; no
-- se pueden migrar con persona real ni tampoco tiene sentido marcarlas
-- como "sin asignar", porque sí lo estaban - revísalas a mano si te
-- importan, son pocas).
-- El `id` de la tabla vieja NO se copia (se deja que el AUTO_INCREMENT
-- de la tabla nueva genere uno propio) porque rfid_pulseras_asignaciones
-- YA tiene filas reales creadas desde el panel (asignaciones hechas a
-- mano tras la migración 2) - copiar los id viejos tal cual podría
-- chocar con esos id ya existentes.
-- fecha_desde se rellena con fechaalta (aproximacion razonable a "desde
-- cuando existe esta credencial", que es lo mas parecido que hay en la
-- tabla vieja) y, si fechaalta es NULL, con el momento de la migracion.
-- fecha_hasta se deja NULL (asignacion vigente) en todos los casos.
INSERT INTO rfid_pulseras_asignaciones
  (id_persona, idusuario, descripcion, llavepinserial, llaveserie, tipo, frecuencia, color, fecha_desde, fecha_hasta, fechaalta)
SELECT
  v.idacceso,
  v.idusuario,
  v.descripcion,
  v.llavepinserial,
  v.llaveserie,
  v.tipo,
  v.frecuencia,
  v.color,
  COALESCE(v.fechaalta, CURRENT_TIMESTAMP()),
  NULL,
  v.fechaalta
FROM safey_credenciales_llaves_copy v
INNER JOIN safey_accesos sa ON sa.id = v.idacceso
WHERE v.borrado <> 's' AND v.idacceso <> 0;

-- Paso 1b: filas SIN asignar (idacceso = 0 o NULL en la tabla vieja).
-- Se migran igual, pero con id_persona = NULL - siguen apareciendo como
-- "sin asignar" en el panel (las vistas ya usan LEFT JOIN y muestran
-- "(sin asignar)" cuando no hay persona, no hace falta tocar nada de
-- las vistas PHP para que esto funcione).
INSERT INTO rfid_pulseras_asignaciones
  (id_persona, idusuario, descripcion, llavepinserial, llaveserie, tipo, frecuencia, color, fecha_desde, fecha_hasta, fechaalta)
SELECT
  NULL,
  v.idusuario,
  v.descripcion,
  v.llavepinserial,
  v.llaveserie,
  v.tipo,
  v.frecuencia,
  v.color,
  COALESCE(v.fechaalta, CURRENT_TIMESTAMP()),
  NULL,
  v.fechaalta
FROM safey_credenciales_llaves_copy v
WHERE v.borrado <> 's' AND (v.idacceso = 0 OR v.idacceso IS NULL);

-- Paso 2: revisa el resultado ANTES de confirmar. Mira que el numero de
-- filas insertadas entre 1a+1b coincide con "se_migrarian_con_persona"
-- + "se_migrarian_sin_asignar" del Paso 0, y sobre todo, que ningun
-- llavepinserial haya quedado con MAS DE UNA fila vigente CON PERSONA
-- (fecha_hasta IS NULL AND id_persona IS NOT NULL) - eso pasaria si una
-- pulsera que ya estaba asignada a mano desde el panel (tras la
-- migracion 2) tambien aparecia como vigente en la tabla vieja. Si sale
-- algo aqui, decide a mano cual de las dos filas es la buena antes de
-- hacer COMMIT. (Las filas sin asignar, id_persona NULL, sí pueden
-- repetirse en llavepinserial sin problema - no representan un
-- conflicto real.)
SELECT llavepinserial, COUNT(*) AS asignaciones_vigentes_con_persona
FROM rfid_pulseras_asignaciones
WHERE fecha_hasta IS NULL AND id_persona IS NOT NULL
GROUP BY llavepinserial
HAVING COUNT(*) > 1;

-- Si todo pinta bien (el Paso 2 no devuelve filas, y los recuentos del
-- Paso 1a/1b cuadran con el Paso 0):
--   COMMIT;
-- Si algo no cuadra:
--   ROLLBACK;

-- ============================================================
-- MIGRACION 4 (septiembre 2026): tabla dedicada rfid_estado para los
-- "sigo vivo" del firmware (deja de reutilizarse rfid_pulseras_lecturas
-- con rfid='HEARTBEAT' para esto - se manda a un endpoint nuevo en vez
-- de a save-rfid-access). Y rfid_pulseras_lecturas pasa a guardar
-- idNodo (entero) en vez de placa (texto libre) - el nombre a mostrar
-- se resuelve buscando ese idNodo en safey_nodos.id (la clave primaria
-- de siempre - CORREGIDO: safey_nodos SÍ tiene una columna llamada
-- "idNodo", pero esa no existe en producción, solo estaba en una copia
-- local - no se usa para nada de esto).
-- Esto NO se ejecuta automáticamente - revísalo y ejecútalo tú mismo.
-- ============================================================

-- 1) Tabla nueva para las señales de "sigo vivo" - una fila por cada
--    heartbeat recibido, ya no tiene nada que ver con las lecturas
--    reales.
CREATE TABLE rfid_estado (
  id INT PRIMARY KEY AUTO_INCREMENT,
  idNodo INT NOT NULL,
  recibido_en DATETIME DEFAULT CURRENT_TIMESTAMP,
  INDEX idx_idnodo_recibido (idNodo, recibido_en)
);

-- 2) rfid_pulseras_lecturas: quitar `placa` (texto libre), meter
--    `idNodo` (se resuelve el nombre buscando en safey_nodos.id).
--
--    IMPORTANTE si esta tabla YA tiene datos reales en el entorno
--    donde lo vayas a ejecutar (en local, a día de hoy, está vacía - 0
--    filas, así que ahí puedes ir directa al ALTER de abajo): el
--    `placa` de cada fila existente se perdería sin más al hacer DROP
--    COLUMN, porque no hay ninguna forma automática de saber a qué
--    idNodo corresponde cada nombre de texto viejo - esa
--    correspondencia solo la tienes tú. Si hace falta conservar el
--    histórico en un entorno con datos, hazlo en varios pasos en vez
--    de uno:
--      a) ALTER TABLE rfid_pulseras_lecturas ADD COLUMN idNodo INT NULL AFTER id;
--         (sin quitar placa todavía)
--      b) Rellena idNodo a mano según tu propio mapeo placa->idNodo:
--         UPDATE rfid_pulseras_lecturas SET idNodo = ... WHERE placa = '...';
--         (una sentencia por cada nombre de placa distinto que hubiera)
--      c) Cuando esté todo relleno, entonces sí:
--         ALTER TABLE rfid_pulseras_lecturas
--           DROP INDEX idx_placa_fecha, DROP COLUMN placa,
--           MODIFY idNodo INT NOT NULL,
--           ADD INDEX idx_idnodo_fecha (idNodo, fecha_evento);
--    Si la tabla está vacía donde lo ejecutes, todo eso sobra, ve
--    directa a este ALTER:
ALTER TABLE rfid_pulseras_lecturas
  DROP INDEX idx_placa_fecha,
  DROP COLUMN placa,
  ADD COLUMN idNodo INT NOT NULL AFTER id,
  ADD INDEX idx_idnodo_fecha (idNodo, fecha_evento);

-- 3) Ya no hace falta el heartbeat con rfid='HEARTBEAT' colado en esta
--    tabla (ahora va a rfid_estado aparte) - si quieres limpiar los que
--    ya hubiera de antes de este cambio (opcional, bórralo de aquí si
--    prefieres conservarlos como histórico):
-- DELETE FROM rfid_pulseras_lecturas WHERE rfid = 'HEARTBEAT';

-- ============================================================
-- ESTADO FINAL (para instalaciones nuevas, sin datos previos que
-- migrar): si vas a crear el esquema desde cero, usa directamente
-- estas CREATE TABLE en vez de todo lo de arriba.
-- ============================================================

-- Señales de "sigo vivo" del firmware, cada 15 min y al arrancar - ver
-- rfid_estado en la MIGRACION 4 más arriba.
CREATE TABLE rfid_estado (
  id INT PRIMARY KEY AUTO_INCREMENT,
  idNodo INT NOT NULL,
  recibido_en DATETIME DEFAULT CURRENT_TIMESTAMP,
  INDEX idx_idnodo_recibido (idNodo, recibido_en)
);

-- EN DESUSO tras esta migración: las personas se crean/buscan en
-- `safey_accesos`, no aquí. Se mantiene solo por continuidad de
-- nombres y como referencia histórica.
CREATE TABLE rfid_pulseras (
  id INT PRIMARY KEY AUTO_INCREMENT,
  nombre VARCHAR(255) NOT NULL,
  apellidos VARCHAR(255),
  edad INT,
  genero VARCHAR(20),
  en_residencia TINYINT(1) DEFAULT 1,
  creado_en DATETIME DEFAULT CURRENT_TIMESTAMP
);

-- Histórico de qué credencial (rfid/llave) ha llevado cada persona y
-- durante qué periodo. fecha_hasta = NULL significa que la asignación
-- está vigente ahora mismo. fecha_desde/fecha_hasta se mantienen sin
-- usar por ahora, tal como estaban antes de esta migración.
CREATE TABLE rfid_pulseras_asignaciones (
  id INT PRIMARY KEY AUTO_INCREMENT,
  id_persona INT NULL,                   -- FK -> safey_accesos.id; NULL = credencial sin asignar a nadie
  idusuario INT(11) DEFAULT NULL,        -- de safey_credenciales_llaves
  descripcion VARCHAR(255) DEFAULT NULL, -- de safey_credenciales_llaves
  llavepinserial VARCHAR(255) NOT NULL,  -- antes "rfid"
  llaveserie VARCHAR(255) DEFAULT NULL,  -- de safey_credenciales_llaves
  tipo INT(11) DEFAULT NULL,             -- de safey_credenciales_llaves
  frecuencia DECIMAL(6,2) DEFAULT NULL,  -- de safey_credenciales_llaves
  color VARCHAR(20) DEFAULT NULL,        -- de safey_credenciales_llaves
  fecha_desde DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP, -- sin uso por ahora
  fecha_hasta DATETIME NULL,                                -- sin uso por ahora
  fechaalta DATE DEFAULT NULL,           -- de safey_credenciales_llaves
  FOREIGN KEY (id_persona) REFERENCES safey_accesos(id),
  INDEX idx_llavepinserial_vigencia (llavepinserial, fecha_desde, fecha_hasta)
);

-- Historial de lecturas (NO es la tabla antigua "lecturas_rfid").
-- fecha_evento = el momento real de la lectura (el timestamp que manda
-- la placa, en hora LOCAL de España desde el arreglo de zona horaria
-- del firmware - agosto 2026, ver control_acceso_rfid.ino). recibido_en
-- = cuando llegó de verdad al servidor.
CREATE TABLE rfid_pulseras_lecturas (
  id INT PRIMARY KEY AUTO_INCREMENT,
  placa VARCHAR(255) NOT NULL,
  rfid VARCHAR(64) NOT NULL,
  fecha_evento DATETIME NOT NULL,
  recibido_en DATETIME DEFAULT CURRENT_TIMESTAMP,
  INDEX idx_rfid_fecha (rfid, fecha_evento),
  INDEX idx_placa_fecha (placa, fecha_evento)
);

-- Catalogo de pulseras con su numero de precinto (la pegatina numerada
-- que lleva pegada). Una fila = una pulsera fisica. Va aparte de
-- rfid_pulseras_lecturas para no meter "lecturas" falsas en las
-- estadisticas. Los UNIQUE hacen que el alta masiva falle entera si se
-- cuela un precinto o un rfid repetido, en vez de guardarlo mal.
-- Sin CHARSET/COLLATE a proposito: hereda el de la BD, igual que
-- rfid_pulseras_asignaciones. Forzar una colacion distinta rompe el JOIN
-- de la card ("Illegal mix of collations"), y la BD local no sirve de
-- referencia: el volcado cambia colaciones que no conoce por general_ci.
-- (noviembre 2026, alta de las 150 pulseras definitivas)
CREATE TABLE IF NOT EXISTS rfid_pulseras_precintos (
  id INT NOT NULL AUTO_INCREMENT,
  numero_precinto INT NOT NULL,
  rfid VARCHAR(64) NOT NULL,           -- mismo formato que rfid_pulseras_lecturas.rfid
  fecha_alta DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (id),
  UNIQUE KEY uq_numero_precinto (numero_precinto),
  UNIQUE KEY uq_rfid (rfid)
) ENGINE=InnoDB;
