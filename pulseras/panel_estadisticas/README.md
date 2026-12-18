# Estadísticas de pulseras — entregable para el panel

Diseño completo de la sección de estadísticas (qué persona pasó por dónde,
cuántas, hora punta, tiempo entre puntos, rutas) para el panel de
administración. Vale tanto para residencias de mayores como para niños u
otros colectivos - por eso todo se llama "personas", no "abuelos". Sigue
el mismo patrón que ya usa "Historial de Matrículas" (PHP + Bootstrap +
Metronic + Alpine.js, consulta directa a la BD desde PHP). Desde
septiembre 2026 (migración de `placa` a `idNodo`, ver más abajo) **sí
hace falta tocar `server_panel`** - el código está en
`server_panel_snippets/`, para pegar tú mismo.

## Estadísticas de un solo nodo (septiembre 2026)

`card_estadisticas_nodo.php` — para el apartado "separado por ubicación"
del panel (aparte del general, donde se ven todos los nodos con su
filtro). No duplica nada: fija `$ocultarFiltroNodo = true` e incluye el
mismo `card_estadisticas_personas.php` de siempre. Con eso, el nodo
queda fijado por `$idNodo` (variable que ya tenía que inyectar la
plantilla del panel - estaba prevista desde el principio en su
docblock) en vez de por el filtro de la URL, y el selector de Nodo(s) se
oculta. El filtro de fecha y de Persona(s) siguen funcionando igual
dentro de ese nodo. Ids reales confirmados por el usuario: Consultorio
médico=201, Casa de Cultura=202, Ayuntamiento=203, Iglesia=204, Sala
Velatorio=205, Cementerio=206, Parque de la Laguna=207, Pistas
Deportivas=208, Parque del Puente=209, Albergue=210.

## Cambio grande: `placa` (texto) → `idNodo` (septiembre 2026)

Las lecturas y el "sigo vivo" de las placas ya no mandan el nombre de la
ubicación como texto libre - mandan `idNodo` (un número), que se resuelve
buscando en `safey_nodos.id` (la clave primaria de siempre).
**CORREGIDO**: al principio pensé que había que usar una columna
llamada literalmente `idNodo` dentro de `safey_nodos` - existe en la
copia local, pero el usuario confirmó que **no existe en producción**,
así que se descartó. Se usa el `id` normal de esa tabla. Además, el
"sigo vivo" ya no se cuela como una lectura falsa (`rfid='HEARTBEAT'`) -
tiene tabla y endpoint propios: `rfid_estado`.

**Antes de desplegar esto hace falta, en este orden:**
1. Para cada placa física, confirmar cuál es su fila en `safey_nodos`
   (crearla si no existe) y apuntar su `id` (la clave primaria, no hay
   que rellenar ninguna columna nueva).
2. Ejecutar la MIGRACION 4 de `esquema_bd.sql` (crea `rfid_estado`,
   cambia `placa` por `idNodo` en `rfid_pulseras_lecturas`).
3. Pegar el código de `server_panel_snippets/safey_panel_rutas_idNodo.ts`
   en `server_panel/src/routes/safey_panel.ts` (sustituye el bloque
   actual de `/save-rfid-access` y añade `/save-estado-nodo` nueva).
4. En `control_acceso_rfid.ino` (ya modificado), poner el `ID_NODO`
   real de cada placa (línea ~112) antes de flashear - **hay que
   reflashear TODAS las placas**, el formato del payload cambió
   (`idNodo` en vez de `placa`), una placa vieja sin actualizar dejaría
   de guardar lecturas en cuanto se aplique el paso 2.

Si el orden se rompe (por ejemplo, despliegas el server_panel nuevo
antes de ejecutar la migración de BD), los INSERT fallarán porque la
columna `idNodo` todavía no existe - no hay pérdida de datos, solo
lecturas rechazadas hasta que se corrija el orden.

## Archivos

- `esquema_bd.sql` — las 3 tablas: `rfid_pulseras` (en desuso, ver más
  abajo), `rfid_pulseras_asignaciones`, y `rfid_pulseras_lecturas`
  (histórico de lecturas - a propósito NO es la tabla `lecturas_rfid` que
  ya existía). El archivo tiene el histórico completo de migraciones:
  `abuelos_pulseras*` → `personas_pulseras*` → `rfid_pulseras*`, esta
  última fusionada con las tablas legacy `safey_accesos` /
  `safey_credenciales_llaves` (agosto 2026, ver punto 6 y 7 de "cosas que
  adaptar"). Si ya tenías tablas de una ronda anterior con datos reales,
  el archivo indica cómo renombrarlas/migrarlas sin perder nada.
- `card_estadisticas_personas.php` — la tarjeta principal: filtros arriba
  (fecha + persona(s) + nodo(s), ver "Filtros y comparativa" más abajo),
  KPIs de resumen o comparativa, 2 gráficos (hora punta, pasos por día) y
  5 pestañas con tablas (listado completo, por persona, por ubicación,
  tiempo entre puntos, rutas) - todas respetando ya los mismos filtros.
- `table_estadisticas_listado.php` — tabla: cada lectura con la persona ya
  resuelta.
- `table_estadisticas_personas.php` — tabla: pasos por persona y ubicación.
- `table_estadisticas_placas.php` — tabla: pasos y personas distintas por
  ubicación.
- `table_estadisticas_transito.php` — tabla: tiempo entre un punto y el
  siguiente para cada persona.
- `table_estadisticas_rutas.php` — la secuencia de placas por las que ha
  pasado cada persona (ej. "Entrada → Comedor → Habitación"), y qué rutas
  completas se repiten más entre todo el mundo. El cálculo de la secuencia
  se hace en PHP (no con SQL de ventanas tipo `LAG`), para que funcione
  igual sea cual sea la versión real de MySQL/MariaDB en producción.
- `card_alta_personas.php.deprecado` — **YA NO forma parte del
  entregable** (septiembre 2026): la asignación/quitado de pulsera se va
  a hacer desde otro sitio, no desde este panel de estadísticas. Se deja
  el archivo (renombrado con `.deprecado`, no borrado) solo por si hace
  falta recuperar algo de su lógica más adelante - no se incluye en
  ningún sitio del entregable activo. `server_panel_pulseras_panel.ts`
  (los endpoints `/personas/buscar`, `/personas/asignar-rfid`,
  `/personas/quitar-rfid`) se ha dejado tal cual, sin tocar, por si el
  "otro sitio" los sigue usando - si ya no hace falta, decídmelo y lo
  quito también.
- `card_estado_placas.php` — monitor de placas: última vez que se ha
  tenido noticia de cada una (lectura real o señal de "sigo viva"), para
  detectar en remoto una placa que lleva tiempo sin responder sin tener
  que ir a verla en persona. Ver "Fiabilidad en producción" más abajo.

## De dónde salen las personas ahora (cambio de agosto 2026)

Las personas ya NO se crean ni se editan desde este panel. Viven en
`safey_accesos`, una tabla legacy compartida con otros servicios (Gym,
Padel, Piscina, Residencia Universitaria...) que ya tenía su propio
sistema de alta (Safey).

La **asignación/quitado de pulsera** tampoco se hace ya desde aquí
(cambio de septiembre 2026, ver `card_alta_personas.php.deprecado` en el
listado de archivos) - se hace "desde otro sitio". Este entregable ahora
es solo de **lectura/estadísticas**: todas las consultas siguen
resolviendo la persona a partir de `rfid_pulseras_asignaciones` (quien
sea que haga la asignación desde ese otro sitio, mientras escriba en esa
misma tabla, las estadísticas lo reflejan sin cambios).

## Filtros y comparativa (septiembre 2026)

`card_estadisticas_personas.php` tenía antes solo el filtro de fechas
arriba y las tablas de detalle abajo, cada una con su propio criterio
(por persona, por ubicación...) fijo. Ahora arriba hay TRES filtros
juntos, todos combinables:

- **Fecha** (como antes).
- **Persona(s)** - buscador con autocompletado (igual de concepto que el
  que tenía `card_alta_personas.php.deprecado`, pero aquí es solo para
  filtrar, no para asignar), fuente: `safey_accesos` cruzado con
  `rfid_pulseras_asignaciones` (solo aparecen personas con alguna
  asignación real, no las 3000+ de todo `safey_accesos`).
- **Nodo(s)** - igual, fuente: `SELECT DISTINCT placa FROM rfid_pulseras_lecturas`.

Los tres van en la URL (`?dateStart=...&dateEnd=...&personas[]=12&personas[]=45&nodos[]=Entrada`)
y recargan la página entera, mismo patrón de siempre - nada de AJAX.

**Modo comparación**: si eliges 2 o más personas (o 2 o más nodos), los
KPIs de arriba y los dos gráficos dejan de mostrar un único número/serie
agregado y pasan a mostrar uno por cada persona/nodo elegido (una fila en
la tabla comparativa, una serie más en cada gráfico de ApexCharts). Con 0
o 1 seleccionados se comporta como antes (agregado normal). Si se
seleccionan 2+ personas Y 2+ nodos a la vez, se compara por persona (cada
fila/serie ya viene acotada también a esos nodos) - comparar por las dos
dimensiones en la misma vista se dejó fuera por complejidad, no hacía
falta para lo que se pidió.

Las 5 pestañas de tablas de detalle (`table_estadisticas_*.php`) también
respetan estos dos filtros nuevos además de la fecha - se les pasa
`$sqlFiltroPersonas`/`$sqlFiltroNodos` (fragmentos de SQL ya listos con
`AND asg.id_persona IN (...)` / `AND l.placa IN (...)`, vacíos si no hay
selección) dentro de `$filter`, igual que ya recibían `$dateStart`/`$dateEnd`.

## Añadir una placa nueva

No hace falta tocar el panel ni la base de datos para nada - `placa` es
solo el texto libre que manda cada placa (constante `nombrePlaca` en el
firmware). En cuanto una placa nueva mande su primera lectura o su primer
heartbeat, aparece sola en todas las estadísticas, en el monitor de
placas, y en el buscador de nodos del filtro nuevo - las placas nunca
requieren alta manual.

## Por qué dos tablas para las personas, no una

Una pulsera (RFID) se reutiliza con distintas personas a lo largo del
tiempo. Si se guardara el rfid directo en la tabla de personas, al
reasignar una pulsera las lecturas ANTIGUAS quedarían atribuidas a la
persona nueva (mal). Por eso la persona (`safey_accesos`, desde agosto
2026) y `rfid_pulseras_asignaciones` (qué rfid llevó y durante qué
fechas) están separadas — todas las consultas cruzan por rfid + rango de
fechas vigente en el momento de cada lectura, no por la asignación
actual.

## Bugs corregidos (26-27 agosto 2026)

Todo lo de esta sección ya está arreglado en el código actual, se explica
para que se entienda qué cambió y por qué.

### 1. El filtro de fechas no funcionaba de verdad

El desplegable de fechas cambiaba de valor pero la tabla/gráficos seguían
mostrando siempre el rango por defecto (últimos 7 días) - por eso al
elegir "hoy" no salían los registros de hoy, y "pasos por hora del día"
mezclaba datos de otros días. La causa: el refresco dependía de una
función `postadmin(ID_RUTA, ...)` con un id de ruta de relleno (nunca
llegué a saber el id real de esta sección en el panel), así que esa
llamada no hacía nada de verdad.

**Arreglado**: el filtro ahora va por parámetros en la URL
(`?dateStart=...&dateEnd=...`) y recarga la página entera - el propio PHP
(que ya hacía bien el filtrado en el SQL) se encarga de todo, sin
depender de ninguna función del panel que no controlamos. Es un poco
menos "moderno" (recarga de página en vez de AJAX) pero garantizado que
funciona.

### 2. Hora sin corregir a España (contribuía al bug anterior)

El firmware guardaba la hora en UTC, no en hora local de España -
corregido en `control_acceso_rfid.ino` (`configTzTime` con el huso
horario de España, que además gestiona sola el cambio de horario
verano/invierno). Si tenías datos ya guardados en UTC de antes de este
arreglo, esos registros concretos seguirán con 1-2 horas de desfase
(no hay forma de corregirlos retroactivamente sin saber a qué hora se
grabaron de verdad).

### 3. Al crear una persona nueva, se duplicaba al recargar la página

Al recargar la página después de rellenar el formulario, el navegador
avisaba de "reenviar formulario" y, si se aceptaba, se creaba otra
persona idéntica - y así cada vez que se recargaba. Es un problema
clásico de formularios que responden con la misma página en vez de
redirigir.

**Primer intento (Post/Redirect/Get) NO valió en el panel real**: probé a
redirigir con `header("Location: ...")` tras procesar el formulario, pero
esta pantalla se incluye dentro de la plantilla general del panel, que ya
manda cabeceras HTTP antes de llegar a este archivo - el error real fue
`Warning: Cannot modify header information - headers already sent`.

**Arreglado de verdad, con API en `server_panel`** (a petición del
usuario, y porque el redirect no era viable aquí): las 3 acciones (dar de
alta, asignar pulsera, quitar pulsera) ahora se mandan por `fetch()` a una
API nueva, en vez de con `<form method="post">` a este mismo PHP. Esto
evita el problema de las cabeceras por completo (no hace falta redirigir
nada) y de paso quita el aviso de "reenviar formulario" (el `fetch` no
dejar ningún POST en el historial del navegador).

**Archivos**:
- `server_panel_pulseras_panel.ts` (en esta misma carpeta) — el código
  para pegar en `server_panel/src/routes/pulseras_panel.ts`. Usa la clase
  `BD` real de `bd_pool.ts` (prepared statements con `?`, `bd.insertInto()`)
  - no es código adivinado, está escrito mirando directamente esa clase.
- Hay que montarlo en `server_panel/src/server.ts`, junto a los demás
  `app.use`:
  ```ts
  import pulserasPanel from './routes/pulseras_panel';
  // ...
  app.use('/pulseras-panel', pulserasPanel(bd));
  ```
- El PHP (`card_alta_personas.php`) llama a
  `https://panel2.modularbox.com/pulseras-panel/...` (URL completa,
  porque el panel visual vive en un dominio distinto -
  `panel.modularbox.com` - al de la API). El CORS de `server_panel` ya
  está abierto (`cors()` sin restricciones, o `origin: '*'` si
  `DIP_BADAJOZ=1`), así que no debería hacer falta tocar nada más de
  configuración para que esto funcione entre dominios.

**Nota (agosto 2026)**: el formulario de "dar de alta persona" que
motivó este arreglo ya no existe — se quitó al pasar a usar `safey_accesos`
(ver "De dónde salen las personas ahora"). Se deja la explicación porque
la lección (no usar Post/Redirect/Get en vistas incluidas de este panel)
sigue aplicando a cualquier mutación futura.

### 4. Se podía reasignar una pulsera que ya estaba en uso por otra persona

Antes, al asignar un rfid que ya tenía puesto OTRA persona, se
reasignaba sin más (silenciosamente le quitaba la pulsera al anterior).

**Arreglado**: ahora, si el rfid está en uso vigente por otra persona
distinta, se bloquea la asignación y sale un aviso: *"Esta pulsera ya la
está usando: [nombre]. Quítasela primero..."*. Solo se puede reasignar
después de darle a "Quitar pulsera" a quien la tenía.

## Cosas que hay que adaptar al integrarlo (marcadas en el código)

1. **API real de la clase `$db`**: no tengo acceso al código fuente del
   panel, así que no sé si `$db` soporta prepared statements/placeholders.
   Todas las consultas aquí validan a mano el formato de las fechas antes
   de interpolarlas (por seguridad mínima), igual que hace
   `table_matriculas.php`. Si `$db` tiene un método de escape o
   placeholders, mejor usarlo.
2. **Librería de gráficos**: asumo ApexCharts (viene con Metronic de
   fábrica en casi todas sus versiones) - si el panel usa otra, hay que
   adaptar el bloque `<script>` de los dos gráficos, el resto no cambia.
3. **Versión de MySQL/MariaDB**: `table_estadisticas_transito.php` usa una
   subconsulta correlacionada (compatible con cualquier versión). Si la
   base de datos es MySQL 8+ / MariaDB 10.2+, se puede simplificar con
   `LAG()` sobre una ventana - más simple y más rápido en tablas grandes.
4. **Excel**: no está implementado - si se quiere, seguiría el patrón de
   `generateExcel` que sí pasa por `server_panel` (biblioteca `exceljs`),
   fuera del alcance de este diseño ya que no se debía tocar ese
   directorio.
5. **Menú del panel**: hay que añadir la entrada de menú para esta sección
   (no sé dónde se define el sidebar en el panel real).
6. **IMPORTANTE - de dónde salen los datos de `rfid_pulseras_lecturas`**:
   el endpoint `POST /safey-panel/save-rfid-access` (en `server_panel`,
   `src/routes/safey_panel.ts` línea ~1671) inserta en la tabla con el
   nombre de la ronda anterior (`personas_pulseras_lecturas` o
   `abuelos_pulseras_lecturas`, según cuándo se copió). Con el renombrado
   de esta ronda, **hay que volver a cambiar esa línea** a
   `rfid_pulseras_lecturas` (o renombrar solo la tabla en la BD y dejar el
   código igual - cualquiera de las dos vale, con que coincidan). Este
   archivo está dentro de `server_panel`, así que este cambio concreto
   solo lo puede aplicar el usuario, aquí no se toca.
7. ~~`$idUser` en `card_alta_personas.php`~~ - ya no aplica, ese archivo
   está deprecado (ver "Filtros y comparativa"). El buscador de personas
   del filtro nuevo NO filtra por `idusuario` - lista cualquier persona
   con alguna fila en `rfid_pulseras_asignaciones`, sea quien sea el
   `idusuario` que la asignó. Si hacen falta las estadísticas separadas
   por servicio/`idusuario`, decídmelo y añado ese filtro también.
8. **Migración 2 de `esquema_bd.sql`**: ya resuelto - la FK real es
   `personas_pulseras_asignaciones_ibfk_1` (id_persona → personas_pulseras.id),
   ya puesta en el `DROP FOREIGN KEY`. Solo falta que `safey_accesos.id`
   sea `PRIMARY KEY`/`UNIQUE` en la BD real para poder crear la nueva FK
   contra ella.

## Si una lectura no aparece en ninguna estadística

Comprobar primero si ya existe la persona en `safey_accesos` y la
asignación de ese rfid en `rfid_pulseras_asignaciones` - sin eso, no
hay forma de saber de quién es la lectura.

Aparte, las tablas/consultas que solo necesitan el conteo (no el nombre de
la persona) usan `LEFT JOIN` en vez de `JOIN` contra las asignaciones
(`table_estadisticas_placas.php`, los KPIs de `card_estadisticas_personas.php`,
y el listado completo) - así, una lectura de un rfid todavía sin asignar
SIGUE contando en los totales y aparece en el listado como
"(sin asignar)", en vez de desaparecer sin más. Solo `table_estadisticas_personas.php`,
`table_estadisticas_transito.php` y `table_estadisticas_rutas.php`
necesitan la persona sí o sí (no tiene sentido "pasos por persona" sin
persona), esas sí usan `JOIN` normal.

## Fiabilidad en producción (importante, agosto 2026)

El módem SIM de estas placas se ha visto fallar/reiniciarse solo en
pruebas (no solo con una placa concreta - pasó con varias placas físicas
distintas, y también con routers 4G externos). Como estas placas pueden
estar desplegadas lejos y sin nadie que pueda ir a resetearlas a mano, el
firmware (`control_acceso_rfid.ino`) ahora:

1. Se reinicia sola si no consigue conectar de ninguna forma (ni Ethernet
   ni SIM) - no se queda parada para siempre necesitando una visita física.
2. Tiene un watchdog de 6 minutos - si cualquier otra cosa se cuelga más
   de lo normal, fuerza un reinicio limpio en vez de quedarse congelada.
3. Garantía dura: si pasan más de 45 minutos sin conseguir mandar nada con
   éxito (ni una lectura ni un heartbeat), se reinicia sola sin más, sea
   cual sea la causa.
4. Manda una señal de "sigo viva" cada 15 minutos (y al arrancar) al mismo
   endpoint de siempre, con un rfid reservado `HEARTBEAT` que nunca puede
   coincidir con una pulsera real.
5. El envío por red va todo en un único paquete (no trocitos separados) -
   se vio que algunos routers 4G domésticos "pierden" la conexión entre
   trocitos separados.

**Por eso todas las consultas de estadísticas excluyen expresamente
`rfid = 'HEARTBEAT'`** (si añades una consulta nueva contra
`rfid_pulseras_lecturas`, no olvides este filtro, o las cifras de
tránsito real saldrán infladas). El único sitio que SÍ lo usa a propósito
es `card_estado_placas.php`.

## Cómo verlo en local (septiembre 2026)

```bash
cd pulseras/panel_estadisticas
php -S localhost:8091
```

Y abre `http://localhost:8091/preview_local.php` en el navegador. Usa tu
BD local (`127.0.0.1`, `panel_bd_prod`) con datos reales - no es una
maqueta con datos inventados.

**Qué es y qué no es esto**: es un arnés (`preview_local.php` +
`preview_local_db.php` + `preview_local_config.php`) que simula lo
mínimo que hace la plantilla real del panel (`$db`, `$idNodo`,
`$nameUser`) e incluye `card_estadisticas_personas.php` sin tocarlo, con
Bootstrap 4 + jQuery + Popper (para las pestañas) + Alpine.js +
ApexCharts por CDN. **No vas a ver el diseño exacto de Metronic**
(iconos, colores, tipografía del panel real) porque ese CSS no está
aquí - esto es para probar que la lógica funciona (filtros, comparativa,
consultas SQL contra datos reales), no para ver el resultado visual
final. Estos 3 archivos `preview_local*` **no son parte del entregable**
para `server_panel` - no los copies a ningún sitio.

`preview_local_config.php` tiene la contraseña de tu BD local en texto
plano - ya está en `.gitignore` de esta carpeta, pero si mueves/copias
esta carpeta entera a otro sitio, no te lleves ese archivo.

## Antes de desplegar

- Ejecutar la migración correspondiente de `esquema_bd.sql` en la base de
  datos real (rellenando antes el placeholder de la FK - ver punto 8 de
  "cosas que adaptar").
- Confirmar que el endpoint `save-rfid-access` en `server_panel` inserta
  en `rfid_pulseras_lecturas` (ver punto 6 de "cosas que adaptar").
- Decidir si `server_panel_pulseras_panel.ts` (asignar/quitar/buscar
  pulsera) sigue haciendo falta ahora que la asignación se hace "desde
  otro sitio" - si no, se puede desmontar de `server.ts` y borrar.
