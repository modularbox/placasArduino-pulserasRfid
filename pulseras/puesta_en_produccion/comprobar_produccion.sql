-- Solo lectura: no cambia nada. Pegar en phpMyAdmin de producción.

-- 1) Tienen que salir 150 pulseras
SELECT COUNT(*) AS pulseras_dadas_de_alta FROM rfid_pulseras_precintos;

-- 2) Las 10 placas: última señal y pasos de hoy. «minutos» tiene que ser menor de 16
SELECT n.id, n.nombre,
  (SELECT MAX(e.recibido_en) FROM nodo_estado e WHERE e.idNodo = n.id) AS ultima_senal,
  (SELECT TIMESTAMPDIFF(MINUTE, MAX(e.recibido_en), NOW()) FROM nodo_estado e WHERE e.idNodo = n.id) AS minutos,
  (SELECT COUNT(*) FROM rfid_pulseras_lecturas l WHERE l.idNodo = n.id AND l.recibido_en >= CURDATE()) AS pasos_hoy
FROM safey_nodos n
WHERE n.id BETWEEN 201 AND 210
ORDER BY n.id;

-- 3) Pasos de hoy. «aviso» tiene que salir vacío
SELECT DATE_FORMAT(l.fecha_evento, '%d/%m/%Y %H:%i:%s') AS paso, n.nombre AS sitio, p.numero_precinto AS pulsera,
  CONCAT_WS(' ', a.nombre, a.apellidos) AS persona,
  CONCAT_WS(' / ',
    IF(n.id IS NULL, CONCAT('NODO MAL PUESTO: ', l.idNodo), NULL),
    IF(p.rfid IS NULL AND i.rfid IS NOT NULL, CONCAT('LECTOR AL REVES, es la pulsera ', i.numero_precinto), NULL),
    IF(p.rfid IS NULL AND i.rfid IS NULL, 'pulsera que no es de las 150', NULL),
    IF(p.rfid IS NOT NULL AND a.id IS NULL, 'pulsera sin asignar a nadie', NULL),
    IF(l.fecha_evento > l.recibido_en + INTERVAL 2 MINUTE, 'HORA ADELANTADA', NULL)) AS aviso
FROM rfid_pulseras_lecturas l
LEFT JOIN safey_nodos n ON n.id = l.idNodo AND n.idService = 39
LEFT JOIN rfid_pulseras_precintos p ON BINARY p.rfid = BINARY l.rfid
LEFT JOIN rfid_pulseras_precintos i ON BINARY SUBSTRING(i.rfid, 15, 8) =
  BINARY CONCAT(SUBSTRING(l.rfid, 21, 2), SUBSTRING(l.rfid, 19, 2), SUBSTRING(l.rfid, 17, 2), SUBSTRING(l.rfid, 15, 2))
LEFT JOIN rfid_pulseras_asignaciones s ON BINARY s.llavepinserial = BINARY l.rfid AND l.fecha_evento >= s.fecha_desde
  AND (s.fecha_hasta IS NULL OR l.fecha_evento < s.fecha_hasta) AND s.id_persona IS NOT NULL
LEFT JOIN safey_accesos a ON a.id = s.id_persona
WHERE l.recibido_en >= CURDATE()
ORDER BY l.id DESC
LIMIT 200;

-- 4) No tiene que salir nada: una pulsera puesta a dos personas a la vez
SELECT llavepinserial, COUNT(*) AS personas
FROM rfid_pulseras_asignaciones
WHERE fecha_hasta IS NULL AND id_persona IS NOT NULL
GROUP BY llavepinserial
HAVING COUNT(*) > 1;
