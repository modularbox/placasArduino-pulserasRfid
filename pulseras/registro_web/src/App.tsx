import { useState, type FormEvent } from 'react'
import './App.css'

const API_BASE = import.meta.env.VITE_API_BASE as string

function App() {
  const [enviando, setEnviando] = useState(false)
  const [error, setError] = useState<string | null>(null)
  const [registrado, setRegistrado] = useState(false)

  async function handleSubmit(evento: FormEvent<HTMLFormElement>) {
    evento.preventDefault()
    setError(null)

    const form = evento.currentTarget
    const nombre = (form.elements.namedItem('nombre') as HTMLInputElement).value.trim()
    const apellidos = (form.elements.namedItem('apellidos') as HTMLInputElement).value.trim()
    const edad = (form.elements.namedItem('edad') as HTMLInputElement).value
    const genero = (form.elements.namedItem('genero') as HTMLSelectElement).value
    const enResidencia = (form.elements.namedItem('en_residencia') as HTMLInputElement).checked

    if (!nombre) {
      setError('El nombre es obligatorio.')
      return
    }

    setEnviando(true)
    try {
      const resp = await fetch(`${API_BASE}/personas/nueva`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          nombre,
          apellidos: apellidos || null,
          edad: edad ? parseInt(edad, 10) : null,
          genero: genero || null,
          enResidencia,
        }),
      })
      const data = await resp.json().catch(() => ({}))
      if (!resp.ok) {
        setError(data.error || `Error desconocido (${resp.status})`)
        setEnviando(false)
        return
      }
      setRegistrado(true)
    } catch (err) {
      setError(`Error de red al conectar con el servidor: ${(err as Error).message}`)
      setEnviando(false)
    }
  }

  if (registrado) {
    return (
      <main className="pagina">
        <div className="tarjeta tarjeta-exito">
          <h1>¡Registro completado!</h1>
          <p>Gracias por registrarte.</p>
        </div>
      </main>
    )
  }

  return (
    <main className="pagina">
      <div className="tarjeta">
        <h1>Registro de pulsera</h1>
        <p className="subtitulo">
          Rellena tus datos para que podamos asignarte una pulsera identificativa.
        </p>

        <form onSubmit={handleSubmit}>
          <label htmlFor="nombre">Nombre *</label>
          <input id="nombre" name="nombre" type="text" required autoComplete="given-name" />

          <label htmlFor="apellidos">Apellidos</label>
          <input id="apellidos" name="apellidos" type="text" autoComplete="family-name" />

          <label htmlFor="edad">Edad</label>
          <input id="edad" name="edad" type="number" min={0} max={120} />

          <label htmlFor="genero">Género</label>
          <select id="genero" name="genero" defaultValue="">
            <option value="">-- Sin especificar --</option>
            <option value="mujer">Mujer</option>
            <option value="hombre">Hombre</option>
            <option value="otro">Otro</option>
          </select>

          <label className="checkbox">
            <input id="en_residencia" name="en_residencia" type="checkbox" defaultChecked />
            Estoy actualmente en la residencia/centro
          </label>

          {error && <p className="error">{error}</p>}

          <button type="submit" disabled={enviando}>
            {enviando ? 'Enviando...' : 'Registrarme'}
          </button>
        </form>
      </div>
    </main>
  )
}

export default App
