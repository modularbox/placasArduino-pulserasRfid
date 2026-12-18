# Alta de credenciales nuevas

Placa de oficina (Kincony + lector RFID, solo Ethernet) para dar de
alta una pulsera/tarjeta nueva en `rfid_pulseras_asignaciones` con solo
pasarla por el lector, sin teclear el número de serie a mano en el
Almacén de Credenciales.

## Archivos

- `alta_credencial/alta_credencial.ino` — firmware ESP32. Al detectar
  una tarjeta (mismo lector dual antiguo/R35 que `control_acceso_rfid.ino`,
  reaprovechado tal cual) hace un POST directo a la API con
  `{ "llavepinserial": "<rfid>" }` y muestra el resultado por el
  Monitor Serie. **Sin cola en flash ni reintentos**: si un envío
  falla, basta con volver a pasar la misma pulsera (placa de oficina
  con Ethernet fiable y alguien delante viéndolo).
- `server_panel_snippet_alta_credencial.ts` — código para pegar en
  `server_panel/src/routes/safey_panel.ts` (nueva ruta
  `POST /save-credencial-nueva`). **No lo he tocado yo directamente**,
  hay que pegarlo a mano según lo acordado.

## Qué hace la ruta nueva

1. Comprueba si `llavepinserial` ya existe en `rfid_pulseras_asignaciones`.
   - Si existe → no inserta nada, responde `{ ok: true, yaExistia: true }`.
   - Si no existe → inserta una fila nueva con solo `llavepinserial`
     (el resto de campos se quedan a NULL/valor por defecto) y responde
     `{ ok: true, yaExistia: false }`.
2. No hace falta ninguna migración de base de datos: usa la tabla tal
   cual ya existe.

## Antes de subir el firmware

- Cambiar `servidorHost`/`servidorPuerto` si hiciera falta (por
  defecto usa el mismo host que el resto de placas de pulseras).
- Los pines del lector (`READER_RX_PIN 35`, `READER_TX_PIN 12`) y del
  PHY Ethernet son los mismos que en `control_acceso_rfid.ino` — si
  esta placa de oficina es un modelo distinto de Kincony, revisar que
  coincidan.

## Notas

- Deliberadamente NO hay feedback físico (LED/buzzer), solo Monitor
  Serie — si luego se quiere feedback visual sin depender de un
  portátil conectado, se puede añadir usando algún relé/salida de la
  propia Kincony.
- Igual que en el resto de rutas de `safey_panel.ts`, la comprobación
  de duplicados se hace con un `SELECT` seguido de un `INSERT` (dos
  consultas) en vez de `INSERT ... ON DUPLICATE KEY` porque
  `llavepinserial` no tiene por qué tener un índice único definido en
  la tabla real — si lo tuviera, se podría simplificar.
