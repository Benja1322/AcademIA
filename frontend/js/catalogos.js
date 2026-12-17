
import {
    apiRequest,
    tienePermiso,
    esPersonalAcademico
} from './api.js';

import {
    inicializarSesion
} from './sesion.js';

import {
    renderSidebar
} from './sidebar.js';


// ============================================================
// CONFIGURACIÓN DE PÁGINAS
// ============================================================

const CONFIGURACION_PAGINAS = {

    'facultades.html': {
        permisos: ['facultades:ver'],
        roles: ['Personal']
    },

    'carreras.html': {
        permisos: ['carreras:ver'],
        roles: ['Personal']
    }

};


// ============================================================
// CONFIGURACIÓN DE CATÁLOGOS
// ============================================================

const CONFIGURACION_CATALOGOS = {

    facultades: {

        prefijo: 'fac',
        endpoint: '/facultades',
        identificador: 'id_facultad',
        singular: 'facultad',
        plural: 'facultades',
        permiso: 'facultades:gestionar',
        columnas: 4,
        requiereFacultad: false

    },

    carreras: {

        prefijo: 'car',
        endpoint: '/carreras',
        identificador: 'id_carrera',
        singular: 'carrera',
        plural: 'carreras',
        permiso: 'carreras:gestionar',
        columnas: 5,
        requiereFacultad: true

    }

};


// ============================================================
// FUNCIONES GENERALES
// ============================================================

function mostrarAviso(contenedor, mensaje, correcto = true) {

    if (!contenedor) {
        return;
    }

    limpiarAviso(contenedor);

    const aviso = document.createElement('p');

    aviso.className = correcto
        ? 'mensaje-api mensaje-ok'
        : 'mensaje-api mensaje-error';

    aviso.setAttribute(
        'role',
        correcto ? 'status' : 'alert'
    );

    aviso.textContent = mensaje;

    contenedor.prepend(aviso);

}


function limpiarAviso(contenedor) {

    if (!contenedor) {
        return;
    }

    contenedor
        .querySelectorAll(':scope > .mensaje-api')
        .forEach(aviso => aviso.remove());

}


function crearCelda(fila, contenido) {

    const celda = document.createElement('td');

    celda.textContent = String(contenido ?? '—');

    fila.appendChild(celda);

    return celda;

}


function crearBoton(texto, accion) {

    const boton = document.createElement('button');

    boton.type = 'button';

    boton.className = 'table-link';

    boton.textContent = texto;

    boton.style.marginRight = '12px';

    boton.addEventListener('click', accion);

    return boton;

}


function estadoBooleano(valor) {

    if (valor === true || valor === 1) {
        return true;
    }

    if (valor === false || valor === 0) {
        return false;
    }

    if (typeof valor === 'string') {

        const estado = valor.trim().toLowerCase();

        if (['true', 'activo', '1'].includes(estado)) {
            return true;
        }

        if (['false', 'inactivo', '0'].includes(estado)) {
            return false;
        }

    }

    throw new Error('Estado institucional no reconocido.');

}


function textoEstado(valor) {

    return estadoBooleano(valor)
        ? 'Activo'
        : 'Inactivo';

}


function crearEtiquetaEstado(valor) {

    const activo = estadoBooleano(valor);

    const etiqueta = document.createElement('span');

    etiqueta.className = activo
        ? 'status-badge active'
        : 'status-badge inactive';

    etiqueta.textContent = activo
        ? 'Activo'
        : 'Inactivo';

    return etiqueta;

}


function mensajeTabla(tabla, mensaje, columnas) {

    tabla.replaceChildren();

    const fila = document.createElement('tr');

    const celda = document.createElement('td');

    celda.colSpan = columnas;

    celda.textContent = mensaje;

    fila.appendChild(celda);

    tabla.appendChild(fila);

}


function normalizarTexto(valor) {

    return String(valor ?? '')
        .trim()
        .toLowerCase()
        .normalize('NFD')
        .replace(/[\u0300-\u036f]/g, '');

}


function validarIdentificador(valor) {

    const identificador = String(valor ?? '').trim();

    if (!/^[1-9]\d*$/.test(identificador)) {

        throw new Error(
            'El identificador institucional no es válido.'
        );

    }

    return identificador;

}


function capitalizar(texto) {

    return texto.charAt(0).toUpperCase()
        + texto.slice(1);

}


function puedeGestionar(permiso) {

    return esPersonalAcademico()
        && tienePermiso(permiso);

}


function rutaRegistro(endpoint, identificador) {

    return endpoint + '/' + encodeURIComponent(
        validarIdentificador(identificador)
    );

}


// ============================================================
// VALIDACIÓN DE RESPUESTAS DEL BACKEND
// ============================================================

function validarCatalogo(
    respuesta,
    campoIdentificador,
    requiereFacultad = false
) {

    if (!Array.isArray(respuesta)) {

        throw new Error(
            'La respuesta del catálogo no es válida.'
        );

    }

    const identificadores = new Set();

    for (const registro of respuesta) {

        if (!registro || typeof registro !== 'object') {

            throw new Error(
                'Se recibió un registro institucional inválido.'
            );

        }

        const identificador = validarIdentificador(
            registro[campoIdentificador]
        );

        if (
            typeof registro.nombre !== 'string'
            || !registro.nombre.trim()
        ) {

            throw new Error(
                'Se recibió un registro sin nombre válido.'
            );

        }

        if (identificadores.has(identificador)) {

            throw new Error(
                'Se recibieron identificadores duplicados.'
            );

        }

        identificadores.add(identificador);

        estadoBooleano(registro.estado);

        if (requiereFacultad) {

            validarIdentificador(
                registro.id_facultad
            );

        }

    }

    return respuesta;

}


// ============================================================
// GESTIÓN DE CATÁLOGOS INSTITUCIONALES
// ============================================================

async function iniciarCatalogo(configuracion) {

    const {
        prefijo,
        endpoint,
        identificador,
        singular,
        plural,
        permiso,
        columnas,
        requiereFacultad
    } = configuracion;


    // --------------------------------------------------------
    // ELEMENTOS DE LA INTERFAZ
    // --------------------------------------------------------

    const elemento = sufijo => {

        return document.getElementById(
            `${prefijo}-${sufijo}`
        );

    };

    const formulario = elemento('form');

    const tabla = elemento('lista');

    const panelLista = elemento('panel-lista');

    const panelEditor = elemento('panel-editor');

    const campoId = elemento('id');

    const campoNombre = elemento('nombre');

    const campoEstado = elemento('estado');

    const titulo = elemento('titulo');

    const descripcion = elemento('descripcion');

    const botonGuardar = elemento('guardar');

    const botonNueva = elemento('nueva');

    const botonActualizar = elemento('actualizar');

    const filtroTexto = elemento('filtro');

    const filtroEstado = elemento('filtro-estado');

    const resultados = elemento('resultados');

    const indicadorTotal = elemento('total');

    const indicadorActivas = elemento('activas');

    const indicadorInactivas = elemento('inactivas');

    const campoFacultad = requiereFacultad
        ? elemento('facultad')
        : null;

    const filtroFacultad = requiereFacultad
        ? elemento('filtro-facultad')
        : null;


    const elementosObligatorios = [

        formulario,
        tabla,
        panelLista,
        panelEditor,
        campoId,
        campoNombre,
        campoEstado,
        titulo,
        descripcion,
        botonGuardar,
        botonNueva,
        botonActualizar,
        filtroTexto,
        filtroEstado,
        resultados,
        indicadorTotal,
        indicadorActivas,
        indicadorInactivas

    ];

    if (requiereFacultad) {

        elementosObligatorios.push(
            campoFacultad,
            filtroFacultad
        );

    }

    if (elementosObligatorios.some(el => !el)) {

        throw new Error(
            `La interfaz de ${plural} está incompleta.`
        );

    }


    // --------------------------------------------------------
    // ESTADO INTERNO
    // --------------------------------------------------------

    let registros = [];

    let facultades = [];

    let registroEditado = null;

    let operacionEnCurso = false;

    let datosDisponibles = false;


    // --------------------------------------------------------
    // CONTROL DE PERMISOS
    // --------------------------------------------------------

    if (!puedeGestionar(permiso)) {

        panelEditor.hidden = true;

    }


    // --------------------------------------------------------
    // CONSULTAR FACULTADES RELACIONADAS
    // --------------------------------------------------------

    function buscarFacultad(idFacultad) {

        return facultades.find(facultad => {

            return String(facultad.id_facultad)
                === String(idFacultad);

        });

    }


    function nombreFacultad(registro) {

        const facultad = buscarFacultad(
            registro.id_facultad
        );

        if (facultad) {

            return facultad.nombre;

        }

        return registro.nombre_facultad
            || `Facultad ${registro.id_facultad}`;

    }


    function existenFacultadesActivas() {

        return facultades.some(facultad => {

            return estadoBooleano(facultad.estado);

        });

    }


    // --------------------------------------------------------
    // BLOQUEO DE OPERACIONES SIMULTÁNEAS
    // --------------------------------------------------------

    function establecerOcupado(ocupado) {

        operacionEnCurso = ocupado;

        botonActualizar.disabled = ocupado;

        botonGuardar.disabled =
            ocupado
            || !datosDisponibles
            || !puedeGestionar(permiso)
            || (
                requiereFacultad
                && !existenFacultadesActivas()
            );

        botonNueva.disabled = ocupado;

        campoNombre.disabled = ocupado;

        filtroTexto.disabled = ocupado;

        filtroEstado.disabled = ocupado;

        if (requiereFacultad) {

            campoFacultad.disabled =
                ocupado || !datosDisponibles;

            filtroFacultad.disabled = ocupado;

        }

        tabla.querySelectorAll('button').forEach(boton => {

            boton.disabled = ocupado;

        });

        panelLista.setAttribute(
            'aria-busy',
            String(ocupado)
        );

        panelEditor.setAttribute(
            'aria-busy',
            String(ocupado)
        );

    }


    // --------------------------------------------------------
    // SELECTOR DE FACULTADES DEL FORMULARIO
    // --------------------------------------------------------

    function actualizarSelectorFacultades(
        seleccionada = ''
    ) {

        if (!requiereFacultad) {
            return;
        }

        campoFacultad.replaceChildren(
            new Option('Seleccionar facultad', '')
        );

        for (const facultad of facultades) {

            if (!estadoBooleano(facultad.estado)) {
                continue;
            }

            const opcion = new Option(

                facultad.nombre,

                String(facultad.id_facultad)

            );

            campoFacultad.add(opcion);

        }

        const valor = String(seleccionada ?? '');

        if (valor) {

            const existe = [...campoFacultad.options]
                .some(opcion => opcion.value === valor);

            if (existe) {

                campoFacultad.value = valor;

            } else {

                const facultad = buscarFacultad(valor);

                if (facultad) {

                    const opcion = new Option(

                        facultad.nombre + ' (Inactiva)',

                        valor

                    );

                    opcion.disabled = true;

                    campoFacultad.add(opcion);

                    campoFacultad.value = valor;

                }

            }

        }

    }


    // --------------------------------------------------------
    // FILTRO DE FACULTADES
    // --------------------------------------------------------

    function actualizarFiltroFacultades() {

        if (!requiereFacultad) {
            return;
        }

        const seleccionAnterior = filtroFacultad.value;

        filtroFacultad.replaceChildren(

            new Option('Todas las facultades', '')

        );

        for (const facultad of facultades) {

            const nombre = facultad.nombre
                + (
                    estadoBooleano(facultad.estado)
                        ? ''
                        : ' (Inactiva)'
                );

            filtroFacultad.add(

                new Option(
                    nombre,
                    String(facultad.id_facultad)
                )

            );

        }

        const existe = [...filtroFacultad.options]
            .some(opcion => {

                return opcion.value === seleccionAnterior;

            });

        if (existe) {

            filtroFacultad.value = seleccionAnterior;

        }

    }


    // --------------------------------------------------------
    // INDICADORES
    // --------------------------------------------------------

    function actualizarIndicadores() {

        const total = registros.length;

        const activas = registros.filter(registro => {

            return estadoBooleano(registro.estado);

        }).length;

        indicadorTotal.textContent = String(total);

        indicadorActivas.textContent = String(activas);

        indicadorInactivas.textContent = String(
            total - activas
        );

    }


    function limpiarIndicadores() {

        indicadorTotal.textContent = '—';

        indicadorActivas.textContent = '—';

        indicadorInactivas.textContent = '—';

    }


    // --------------------------------------------------------
    // LIMPIAR FORMULARIO
    // --------------------------------------------------------

    function limpiarFormulario() {

        registroEditado = null;

        formulario.reset();

        campoId.value = '';

        campoId.readOnly = true;

        campoNombre.value = '';

        campoEstado.value = 'Activo';

        titulo.textContent = `Registrar ${singular}`;

        descripcion.textContent = requiereFacultad

            ? 'Ingresa los datos de la nueva carrera.'

            : 'Ingresa el nombre de la nueva facultad.';

        botonGuardar.textContent =
            `Registrar ${singular}`;

        botonNueva.textContent = 'Limpiar formulario';

        if (requiereFacultad) {

            actualizarSelectorFacultades();

        }

        limpiarAviso(panelEditor);

    }


    // --------------------------------------------------------
    // PREPARAR MODIFICACIÓN
    // --------------------------------------------------------

    function prepararEdicion(registro) {

        if (
            operacionEnCurso
            || !datosDisponibles
            || !puedeGestionar(permiso)
        ) {
            return;
        }

        limpiarAviso(panelEditor);

        registroEditado = validarIdentificador(
            registro[identificador]
        );

        campoId.value = registroEditado;

        campoNombre.value = registro.nombre;

        campoEstado.value = textoEstado(
            registro.estado
        );

        if (requiereFacultad) {

            actualizarSelectorFacultades(
                registro.id_facultad
            );

        }

        titulo.textContent = `Modificar ${singular}`;

        descripcion.textContent = requiereFacultad

            ? 'Actualiza los datos de la carrera seleccionada.'

            : 'Actualiza el nombre de la facultad seleccionada.';

        botonGuardar.textContent = 'Guardar cambios';

        botonNueva.textContent = 'Cancelar edición';

        panelEditor.scrollIntoView({

            behavior: 'smooth',

            block: 'start'

        });

        campoNombre.focus({

            preventScroll: true

        });

    }


    // --------------------------------------------------------
    // FILTRAR REGISTROS
    // --------------------------------------------------------

    function obtenerRegistrosFiltrados() {

        const busqueda = normalizarTexto(
            filtroTexto.value
        );

        const estadoSeleccionado = filtroEstado.value;

        const facultadSeleccionada = requiereFacultad
            ? filtroFacultad.value
            : '';

        return registros.filter(registro => {

            const id = normalizarTexto(
                registro[identificador]
            );

            const nombre = normalizarTexto(
                registro.nombre
            );

            const coincideTexto =
                !busqueda
                || id.includes(busqueda)
                || nombre.includes(busqueda);

            const coincideEstado =
                !estadoSeleccionado
                || String(
                    estadoBooleano(registro.estado)
                ) === estadoSeleccionado;

            const coincideFacultad =
                !requiereFacultad
                || !facultadSeleccionada
                || String(registro.id_facultad)
                    === facultadSeleccionada;

            return coincideTexto
                && coincideEstado
                && coincideFacultad;

        });

    }


    // --------------------------------------------------------
    // RENDERIZAR TABLA
    // --------------------------------------------------------

    function renderizarRegistros() {

        if (!datosDisponibles) {
            return;
        }

        tabla.replaceChildren();

        const lista = obtenerRegistrosFiltrados();

        resultados.textContent =
            `${lista.length} de ${registros.length} `
            + `${plural} registradas.`;

        if (!lista.length) {

            mensajeTabla(

                tabla,

                `No se encontraron ${plural}.`,

                columnas

            );

            return;

        }

        for (const registro of lista) {

            const fila = document.createElement('tr');

            crearCelda(

                fila,

                registro[identificador]

            );

            crearCelda(

                fila,

                registro.nombre

            );

            if (requiereFacultad) {

                crearCelda(

                    fila,

                    nombreFacultad(registro)

                );

            }

            const celdaEstado = document.createElement('td');

            celdaEstado.appendChild(

                crearEtiquetaEstado(registro.estado)

            );

            fila.appendChild(celdaEstado);

            const acciones = document.createElement('td');

            if (puedeGestionar(permiso)) {

                const botonEditar = crearBoton(

                    'Editar',

                    () => prepararEdicion(registro)

                );

                const activo = estadoBooleano(
                    registro.estado
                );

                const botonEstado = crearBoton(

                    activo ? 'Desactivar' : 'Activar',

                    () => cambiarEstadoRegistro(registro)

                );

                botonEditar.disabled = operacionEnCurso;

                botonEstado.disabled = operacionEnCurso;

                acciones.append(

                    botonEditar,

                    botonEstado

                );

            } else {

                acciones.textContent = 'Solo consulta';

            }

            fila.appendChild(acciones);

            tabla.appendChild(fila);

        }

    }


    // --------------------------------------------------------
    // CONSULTAR REGISTROS
    // --------------------------------------------------------

    async function cargarRegistros() {

        datosDisponibles = false;

        resultados.textContent =
            `Consultando ${plural}...`;

        mensajeTabla(

            tabla,

            `Cargando ${plural}...`,

            columnas

        );

        try {

            if (requiereFacultad) {

                const respuestaFacultades = await apiRequest(
                    '/facultades'
                );

                facultades = validarCatalogo(

                    respuestaFacultades,

                    'id_facultad'

                );

            }

            const respuesta = await apiRequest(
                endpoint
            );

            registros = validarCatalogo(

                respuesta,

                identificador,

                requiereFacultad

            );

            if (requiereFacultad) {

                for (const registro of registros) {

                    if (!buscarFacultad(registro.id_facultad)) {

                        throw new Error(

                            'Una carrera hace referencia a una '
                            + 'facultad no disponible.'

                        );

                    }

                }

                const seleccionAnterior =
                    campoFacultad.value;

                actualizarSelectorFacultades(
                    seleccionAnterior
                );

                actualizarFiltroFacultades();

            }

            datosDisponibles = true;

            actualizarIndicadores();

            renderizarRegistros();

        } catch (error) {

            registros = [];

            facultades = [];

            datosDisponibles = false;

            limpiarIndicadores();

            if (requiereFacultad) {

                actualizarSelectorFacultades();

                actualizarFiltroFacultades();

            }

            resultados.textContent =
                'No se pudo consultar el listado.';

            mensajeTabla(

                tabla,

                `No fue posible cargar las ${plural}.`,

                columnas

            );

            throw error;

        }

    }


    // --------------------------------------------------------
    // SINCRONIZAR REGISTRO EDITADO
    // --------------------------------------------------------

    function sincronizarRegistroEditado() {

        if (registroEditado === null) {
            return;
        }

        const actual = registros.find(registro => {

            return String(registro[identificador])
                === registroEditado;

        });

        if (!actual) {

            limpiarFormulario();

            return;

        }

        campoEstado.value = textoEstado(
            actual.estado
        );

    }


    // --------------------------------------------------------
    // REGISTRAR O MODIFICAR
    // --------------------------------------------------------

    formulario.addEventListener('submit', async evento => {

        evento.preventDefault();

        if (operacionEnCurso || !datosDisponibles) {
            return;
        }

        limpiarAviso(panelEditor);

        if (!puedeGestionar(permiso)) {

            mostrarAviso(

                panelEditor,

                `No tienes permisos para gestionar ${plural}.`,

                false

            );

            return;

        }

        if (!formulario.reportValidity()) {
            return;
        }

        const nombre = campoNombre.value.trim();

        if (!nombre) {

            mostrarAviso(

                panelEditor,

                `Debes ingresar el nombre de la ${singular}.`,

                false

            );

            return;

        }

        if (nombre.length > 150) {

            mostrarAviso(

                panelEditor,

                'El nombre no puede superar los 150 caracteres.',

                false

            );

            return;

        }

        const editando = registroEditado !== null;

        const datos = {

            nombre: nombre

        };


        // Validación de la facultad asociada.

        if (requiereFacultad) {

            const idFacultad = campoFacultad.value;

            const facultad = buscarFacultad(idFacultad);

            if (!facultad) {

                mostrarAviso(

                    panelEditor,

                    'Debes seleccionar una facultad válida.',

                    false

                );

                return;

            }

            if (!estadoBooleano(facultad.estado)) {

                mostrarAviso(

                    panelEditor,

                    'Debes seleccionar una facultad activa.',

                    false

                );

                return;

            }

            datos.id_facultad = validarIdentificador(
                idFacultad
            );

        }


        establecerOcupado(true);

        let guardado = false;

        try {

            const respuesta = await apiRequest(

                editando

                    ? rutaRegistro(
                        endpoint,
                        registroEditado
                    )

                    : endpoint,

                editando ? 'PUT' : 'POST',

                datos

            );

            guardado = true;

            limpiarFormulario();

            mostrarAviso(

                panelEditor,

                respuesta?.mensaje || (

                    editando

                        ? `${capitalizar(singular)} modificada correctamente.`

                        : `${capitalizar(singular)} registrada correctamente.`

                )

            );

            limpiarAviso(panelLista);

            await cargarRegistros();

        } catch (error) {

            if (guardado) {

                mostrarAviso(

                    panelLista,

                    'La operación fue realizada, pero no se pudo '
                    + 'actualizar el listado. '
                    + error.message,

                    false

                );

            } else {

                mostrarAviso(

                    panelEditor,

                    error.message,

                    false

                );

            }

        } finally {

            establecerOcupado(false);

        }

    });


    // --------------------------------------------------------
    // ACTIVAR O DESACTIVAR REGISTRO
    // --------------------------------------------------------

    async function cambiarEstadoRegistro(registro) {

        if (
            operacionEnCurso
            || !datosDisponibles
            || !puedeGestionar(permiso)
        ) {
            return;
        }

        limpiarAviso(panelLista);

        const estadoActual = estadoBooleano(
            registro.estado
        );

        const nuevoEstado = !estadoActual;


        // Una carrera no puede activarse si su facultad
        // se encuentra inactiva.

        if (requiereFacultad && nuevoEstado) {

            const facultad = buscarFacultad(
                registro.id_facultad
            );

            if (
                !facultad
                || !estadoBooleano(facultad.estado)
            ) {

                mostrarAviso(

                    panelLista,

                    'No se puede activar la carrera porque '
                    + 'su facultad está inactiva o no disponible.',

                    false

                );

                return;

            }

        }


        const accion = nuevoEstado

            ? 'activar'

            : 'desactivar';

        const confirmado = window.confirm(

            `¿Deseas ${accion} la ${singular} `
            + `"${registro.nombre}"?`

        );

        if (!confirmado) {
            return;
        }

        establecerOcupado(true);

        let estadoModificado = false;

        try {

            const respuesta = await apiRequest(

                rutaRegistro(

                    endpoint,

                    registro[identificador]

                ) + '/estado',

                'PATCH',

                {

                    estado: nuevoEstado

                }

            );

            estadoModificado = true;

            if (
                registroEditado
                === String(registro[identificador])
            ) {

                campoEstado.value = textoEstado(
                    nuevoEstado
                );

            }

            mostrarAviso(

                panelLista,

                respuesta?.mensaje || (

                    nuevoEstado

                        ? `${capitalizar(singular)} activada correctamente.`

                        : `${capitalizar(singular)} desactivada correctamente.`

                )

            );

            await cargarRegistros();

            sincronizarRegistroEditado();

        } catch (error) {

            mostrarAviso(

                panelLista,

                estadoModificado

                    ? 'El estado fue modificado, pero no se pudo '
                        + 'actualizar el listado. '
                        + error.message

                    : error.message,

                false

            );

        } finally {

            establecerOcupado(false);

        }

    }


    // --------------------------------------------------------
    // EVENTOS DE LA INTERFAZ
    // --------------------------------------------------------

    botonNueva.addEventListener('click', () => {

        if (operacionEnCurso) {
            return;
        }

        limpiarFormulario();

    });


    filtroTexto.addEventListener(

        'input',

        renderizarRegistros

    );


    filtroEstado.addEventListener(

        'change',

        renderizarRegistros

    );


    if (requiereFacultad) {

        filtroFacultad.addEventListener(

            'change',

            renderizarRegistros

        );

    }


    botonActualizar.addEventListener('click', async () => {

        if (operacionEnCurso) {
            return;
        }

        limpiarAviso(panelLista);

        establecerOcupado(true);

        try {

            await cargarRegistros();

            sincronizarRegistroEditado();

        } catch (error) {

            mostrarAviso(

                panelLista,

                error.message,

                false

            );

        } finally {

            establecerOcupado(false);

        }

    });


    // --------------------------------------------------------
    // CARGA INICIAL
    // --------------------------------------------------------

    limpiarFormulario();

    establecerOcupado(true);

    try {

        await cargarRegistros();

    } catch (error) {

        mostrarAviso(

            panelLista,

            error.message,

            false

        );

    } finally {

        establecerOcupado(false);

    }

}


// ============================================================
// MÓDULO DE FACULTADES
// ============================================================

async function iniciarFacultades() {

    await iniciarCatalogo(
        CONFIGURACION_CATALOGOS.facultades
    );

}


// ============================================================
// MÓDULO DE CARRERAS
// ============================================================

async function iniciarCarreras() {

    await iniciarCatalogo(
        CONFIGURACION_CATALOGOS.carreras
    );

}


// ============================================================
// ESTADO DE CONEXIÓN CON LA BASE DE DATOS
// ============================================================

async function mostrarEstadoBD() {

    const indicador = document.querySelector(
        '.environment-note small'
    );

    if (!indicador) {
        return;
    }

    try {

        await apiRequest('/estado');

        indicador.textContent = 'Conectado';

    } catch {

        indicador.textContent = 'Desconectado';

    }

}


// ============================================================
// INICIALIZACIÓN GENERAL
// ============================================================

async function iniciarPagina() {

    const pagina = window.location.pathname
        .split('/')
        .pop();

    const configuracion = CONFIGURACION_PAGINAS[pagina];

    if (!configuracion) {
        return;
    }

    try {

        const sesionValida = await inicializarSesion(
            configuracion
        );

        if (!sesionValida) {
            return;
        }

        renderSidebar(pagina);

        switch (pagina) {

            case 'facultades.html':

                await iniciarFacultades();

                break;

            case 'carreras.html':

                await iniciarCarreras();

                break;

        }

        await mostrarEstadoBD();

    } catch (error) {

        const contenido = document.getElementById(
            'contenido'
        );

        mostrarAviso(

            contenido,

            'No se pudo inicializar el módulo: '
                + error.message,

            false

        );

    }

}


document.addEventListener(

    'DOMContentLoaded',

    iniciarPagina

);
