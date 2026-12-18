<?php
/**
 * Nivel 2 de "Asignación pulseras": asignar, buscar y quitar las pulseras de UN usuario.
 * El usuario se elige antes en card_usuarios_pulseras.php y el router (index.php) ya
 * ha comprobado que la sesión puede verlo.
 *
 * El formulario y la tabla están en contenido_asignacion_pulseras.php, que se
 * vuelve a pedir (adminajax 234) cada vez que se asigna o se quita una pulsera.
 *
 * Asignar/quitar van por fetch() contra la API de server_panel
 * (/pulseras-panel): este archivo se incluye dentro de la plantilla del
 * panel, que ya ha mandado cabeceras HTTP, asi que no puede redirigir.
 *
 * @var DB $db
 * @var int $idUsuarioPulseras
 * @var ?string $nombreUsuarioPulseras sin valor si la sesión solo puede ver un usuario
 */

$idUser = $idUsuarioPulseras;
$filter = [
  'idUser' => $idUser,
  'routeTable' => 'views/partials/pulseras/contenido_asignacion_pulseras',
];
?>
<script>
  const storeAltaPersonas = {
    filter: <?= json_encode($filter) ?>,
    idPersona: '',
    numeroPrecinto: '',
    rfidSeleccionado: '',
    mostrar: 'con',
    enviando: false,

    iniciarTabla() {
      this.ponerMostrar(this.mostrar);
      this.montarTabla();
      this.filtrarTabla();
    },

    // Las filas sin pulsera pueden ser más de mil: esperan en un <template> hasta que se piden
    montarTabla() {
      const idTabla = 'table_asignacion_pulseras';
      const filasSinPulsera = document.getElementById('filas_sin_pulsera');
      if (filasSinPulsera && this.mostrar !== 'con') {
        destruirTablaDinamica(idTabla);
        document.querySelector(`#${idTabla} tbody`).append(filasSinPulsera.content);
        filasSinPulsera.remove();
      }
      const columnas = [...document.querySelectorAll(`#${idTabla} thead th`)];
      const buscarColumna = (nombre) => columnas.findIndex((th) => th.dataset.columna === nombre);
      loadTable(idTabla, columnas.map(() => null), [buscarColumna('nombre'), 'asc'], 50, true);
    },

    ponerMostrar(valor) {
      this.mostrar = valor;
      $('#mostrar_asignacion_pulseras').selectpicker('val', valor);
    },

    // La primera columna (vacía) lleva en data-search «con-<id>» o «sin-<id>» de la persona
    filtrarTabla() {
      if (this.mostrar !== 'con' && document.getElementById('filas_sin_pulsera')) this.montarTabla();
      const idPersona = document.getElementById('persona_asignacion_pulseras').value;
      const porPulsera = this.mostrar === 'todas' ? '' : `^${this.mostrar}-`;
      const tabla = $('#table_asignacion_pulseras').DataTable();
      const idioma = tabla.settings()[0].oLanguage;
      idioma.sZeroRecords = idioma.sEmptyTable = {
        con: 'Nadie lleva pulsera todavía',
        sin: 'Todas las personas llevan pulsera',
        todas: 'No hay personas registradas'
      } [this.mostrar];
      tabla.column(0).search(idPersona ? `-${idPersona}$` : porPulsera, true, false).draw();
    },

    onMostrarChange(valor) {
      this.mostrar = valor;
      $('#persona_asignacion_pulseras').selectpicker('val', '');
      this.filtrarTabla();
    },

    // Si la persona elegida no es de las que se están mostrando, «Mostrar» cambia con ella
    onBuscadorChange(select) {
      const pulsera = select.selectedOptions[0]?.dataset.pulsera;
      if (pulsera && this.mostrar !== 'todas') this.ponerMostrar(pulsera);
      this.filtrarTabla();
    },

    // Botón de la tabla: deja la persona puesta en el formulario y abre los precintos
    elegirPrecintoPara(idPersona) {
      this.idPersona = String(idPersona);
      $('#persona_a_asignar').selectpicker('val', this.idPersona);
      document.getElementById('persona_a_asignar').closest('form').scrollIntoView({ block: 'center' });
      // Fuera de este clic: si no, Bootstrap cierra el desplegable nada más abrirlo
      setTimeout(() => $('#precinto_a_asignar').selectpicker('toggle'), 0);
    },

    async recargar() {
      const contenedor = document.getElementById('contenido_asignacion_pulseras');
      mostrarRecargarTabla('table_asignacion_pulseras');
      const html = await postadmin(234, this.filter, contenedor.id, true);
      if (!html || html === 'n') {
        alert('No se han podido cargar las pulseras. Recarga la página.');
        return;
      }
      this.idPersona = '';
      this.numeroPrecinto = '';
      this.rfidSeleccionado = '';
      destruirTablaDinamica('table_asignacion_pulseras');
      contenedor.innerHTML = html;
      $(contenedor).find('.selectpicker').selectpicker();
      this.iniciarTabla();
    },

    // Se lee el valor del propio select: el orden en que se ejecutan
    // x-model y @change no esta garantizado.
    onPrecintoChange(select) {
      this.rfidSeleccionado = select.selectedOptions[0]?.dataset.rfid || '';
    },

    async llamarApi(ruta, datos) {
      this.enviando = true;
      try {
        const resp = await fetch(`${_serverApisPanel}/pulseras-panel${ruta}`, {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify(datos)
        });
        const data = await resp.json().catch(() => ({}));
        if (!resp.ok) {
          alert(data.error || 'Error desconocido (' + resp.status + ')');
          return;
        }
        await this.recargar();
      } catch (err) {
        alert('Error de red al conectar con el servidor: ' + err.message);
      } finally {
        this.enviando = false;
      }
    },

    async asignarPulsera() {
      if (!this.idPersona || !this.rfidSeleccionado) {
        alert('Elige la persona y el número de precinto.');
        return;
      }
      await this.llamarApi('/personas/asignar-rfid', {
        idPersona: parseInt(this.idPersona, 10),
        rfid: this.rfidSeleccionado
      });
    },

    async quitarPulsera(idPersona) {
      if (!confirm('¿Quitar la pulsera a esta persona?')) return;
      await this.llamarApi('/personas/quitar-rfid', { idPersona });
    }
  };
</script>

<style>
  /* El tema pone a bootstrap-select un padding menor con !important
     y el desplegable queda 5px mas bajo que el boton Asignar */
  #contenido_asignacion_pulseras form .bootstrap-select > .dropdown-toggle.btn {
    padding: 0.65rem 1rem !important;
  }
</style>

<div class="card card-custom gutter-b card-asignacion-pulseras" data-card="true" x-data="storeAltaPersonas" x-init="$nextTick(() => iniciarTabla())">
  <div class="card-header">
    <div class="card-title">
      <h3 class="card-title align-items-start flex-column">
        <span class="card-label font-weight-bolder text-dark">Asignación de Pulseras</span>
        <span class="text-muted mt-3 font-weight-bold font-size-sm"><?= htmlspecialchars($nombreUsuarioPulseras ?? 'Elige la persona y el número de precinto de su pulsera') ?></span>
      </h3>
    </div>
    <?php if (isset($nombreUsuarioPulseras)) : ?>
      <div class="card-toolbar">
        <a class="btn btn-sm btn-light-primary font-weight-bolder d-inline-flex align-items-center" href="index.php?path=asignacionpulseras">
          <i class="flaticon2-back icon-nm"></i> Volver
        </a>
      </div>
    <?php endif; ?>
  </div>
  <div class="card-body">
    <div id="contenido_asignacion_pulseras">
      <?php include $filter['routeTable'] . '.php'; ?>
    </div>
  </div>
</div>
