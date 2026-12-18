# Registro de pulseras (web pública)

Web pública para que las personas se registren ellas mismas antes de que el
personal les asigne una pulsera RFID. Es una app React (Vite + TypeScript),
totalmente independiente del panel de administración.

## Cómo funciona

El formulario pide: nombre, apellidos, edad, género y si está actualmente en
la residencia/centro — los mismos campos que ya usa el panel para dar de alta
personas a mano. Al enviarlo, llama directamente a la API que ya existe en
`server_panel` (`POST /pulseras-panel/personas/nueva`, el mismo endpoint que
usa `card_alta_personas.php`). No hace falta tocar nada más en `server_panel`
para esto — si esa ruta ya está montada, esta web ya funciona.

Como inserta directamente en la tabla `personas_pulseras`, cualquiera que se
registre aquí aparece automáticamente en la lista "Personas registradas" del
panel, listo para que el personal le asigne una pulsera con un clic — sin
tener que crearlo a mano.

## Probar en local

```bash
npm install
npm run dev
```

Abre la URL que te indique la terminal (normalmente `http://localhost:5173`).
El formulario, aunque lo estés probando en tu ordenador, llama de verdad al
servidor real (`panel2.modularbox.com`) - el CORS ya está abierto ahí, así
que funciona sin nada más. Si rellenas el formulario de prueba, la persona
se creará de verdad en la base de datos real - bórrala luego desde el panel
si era solo una prueba.

## Configuración

La URL de la API está en `.env` (`VITE_API_BASE`). Por defecto apunta a
producción (`https://panel2.modularbox.com/pulseras-panel`). Si algún día
hace falta apuntar a otro sitio (por ejemplo un `server_panel` corriendo en
local), cambia esa variable y reinicia `npm run dev`.

## Subir al servidor

```bash
npm run build
```

Esto genera la carpeta `dist/` con los archivos estáticos (HTML/CSS/JS) listos
para subir a cualquier hosting web (el mismo servidor de `panel.modularbox.com`
u otro aparte) - no necesita Node.js corriendo del lado del servidor, solo
servir esos archivos estáticos tal cual.
