# Pulseras de Pescueza: panel y actualización de las placas

Actualizado el 18/12/2026.

## Dónde estamos

- **Panel:** el parche 6 ya está aplicado. Falta el 7.
- **Placas:** están instaladas en Pescueza, pero ahora mismo sin internet. Lo más probable es que lleven la copia de Arduino Cloud de septiembre (`firmware/control_acceso_rfid_cloud_ota`). Esa copia pierde pasos cuando el router no tiene internet, cuando pasa un grupo seguido y tras un corte de luz.
- **Firmware nuevo:** `firmware/control_acceso_rfid_v2/control_acceso_rfid_v2.ino` arregla todo eso. Compila con los dos núcleos: el 2.0.17 del editor web de Arduino Cloud y el 3.3.10 del IDE local. Probado el 18/12/2026 en la oficina con una placa igual y el teclado de pruebas:
  - Por USB: pasos normales, pulsera repetida, cable quitado y cortes de luz, todo bien.
  - Por Arduino Cloud, con la Thing del Consultorio médico: compila (81 %), la actualización llega y la placa dice «Version nueva confirmada».
  - Sin probar en placa: router encendido sin internet (solo en el simulador) y la vuelta atrás automática.
- **Consultorio médico (201):** su sketch de Arduino Cloud ya tiene la versión 2 con `ID_NODO = 201`. Cuando la placa de Pescueza salga ONLINE, basta con darle a subir. Antes, desenchufar la placa de la oficina: entra con las mismas claves.
- **Las otras 9:** sus sketches de Arduino Cloud tendrán todavía el código viejo; hay que hacer el punto 2 en cada una.

## 1. Panel

```
cd /home/modularbox/Escritorio/panel_modularbox && git apply "/home/modularbox/Escritorio/placas arduino/pulseras/puesta_en_produccion/panel_traking_7.patch"
```

| Parche | Dónde se ve | Qué cambia |
|---|---|---|
| 6 | Traking → Nodos | Una placa sale «Online» hasta 35 min después de su última señal (antes, 5 min). Solo se nota cuando las placas estén conectadas. |
| 6 | Traking → Estadísticas → «Aplicar filtros» | Se queda en Estadísticas (antes te mandaba a Inicio). También desde la ficha de un nodo. |
| 6 | Estadísticas → Listado | Se ve la columna Fecha (DD/MM/AAAA) y ordena bien. |
| 7 | Estadísticas → gráfica «por día» | Salen todos los días del rango, con 0 los que no tienen pasos, y en DD/MM/AAAA. Al comparar personas o nodos, cada paso cae en su día; antes se podía pintar en otro día. |
| 7 | Estadísticas → Tránsito | Fechas en DD/MM/AAAA. |
| 7 | Traking → Nodos → ficha de un nodo | Sus estadísticas son solo de ese nodo, mientras no elijas otros en el filtro. Antes salía todo el pueblo. |

## 2. Cuando las placas tengan internet: actualizarlas por Arduino Cloud

Cada placa tiene su propia Thing en Arduino Cloud, con sus propias claves (los 10 PDF de `arduino cloud/pulseras rfid/pescueza`).

1. **Empezar por una sola placa.**
2. En Arduino Cloud, abrir el sketch de la Thing de esa placa.
3. Sustituir **todo** el contenido del `.ino` por el de `control_acceso_rfid_v2.ino`.
4. Cambiar `ID_NODO` por el número de esa placa (tabla del punto 3). Dejar `CON_SIM` en 0.
5. No tocar los otros archivos del sketch: `thingProperties.h`, `KinconyEthConnectionHandler` y la pestaña Secret.
6. Subir.
7. En uno o dos minutos la placa tiene que volver a salir conectada. La variable `estadoConexion` tiene que decir el número y el sitio correctos, por ejemplo `207 PARQUE DE LA LAGUNA - Ethernet OK`.
8. Pasar una pulsera asignada y verla en Estadísticas (recargar con F5).
9. Si va bien, esperar un día y hacer lo mismo con las otras nueve.

**Si la placa no vuelve a conectar,** esperar 30 minutos. La versión nueva solo se da por buena cuando consigue conectar con Arduino Cloud. Si no lo consigue, o se reinicia antes, la placa vuelve sola a la versión anterior. No hace falta ir.

## 3. Número de cada placa

| ID_NODO | Sitio | ID_NODO | Sitio |
|---|---|---|---|
| 201 | Consultorio médico | 206 | Cementerio |
| 202 | Casa de la Cultura | 207 | Parque de la Laguna |
| 203 | Ayuntamiento | 208 | Pistas deportivas |
| 204 | Iglesia | 209 | Parque del Puente |
| 205 | Sala Velatorio | 210 | Albergue |

## 4. Comprobar en producción

- **Antes de que la gente pase pulseras:** asignarlas en Traking → Asignación pulseras. Lo que pase antes se queda como «(sin asignar)».
- **Con pasos ya apuntados:** pasar `comprobar_produccion.sql` por phpMyAdmin (solo lee). La consulta 1 tiene que dar 150, la 4 nada, y la columna «aviso» de la 3 tiene que salir vacía.

## 5. Si hay que ir a un sitio (lector nuevo o sin conexión)

1. Lector R35 nuevo: leer sus dos códigos, `R_CMD_OUTPUT_RS485-PLAIN` y `R_CMD_BAUD_9600`, y cortar la corriente del todo.
2. Encender el router, esperar a que tenga internet y encender la placa.
3. Pasar una pulsera asignada. En Estadísticas tiene que salir **el sitio, la persona y la hora** correctos, y en Nodos el sitio «Online».

## 6. Si algo no sale

| Qué se ve | Qué es |
|---|---|
| Sale en otro sitio | `ID_NODO` equivocado. `estadoConexion` lo dice: volver a subir con el número bueno |
| «(sin asignar)» | Pulsera sin asignar, o lector que da el código al revés. Lo dice la consulta 3 |
| «Offline» y no llega nada | Sin cable o router sin internet |
| «Online» pero no salen pasos | Lector sin configurar (RS485-PLAIN y 9600) o cables A+/B− cambiados. Cortar la corriente del todo |
| No vuelve a Arduino Cloud tras actualizar | Esperar 30 min: vuelve sola a la versión anterior |
