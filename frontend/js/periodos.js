
import {
    apiRequest,
    tienePermiso,
    esPersonalAcademico
} from './api.js';

import { inicializarSesion } from './sesion.js';
import { renderSidebar } from './sidebar.js';


// ======================================================
// CONFIGURACIÓN
// ======================================================

const ENDPOINT = '/periodos';

const PERMISO_LECTURA = 'periodos:ver';
const PERMISO_ESCRITURA = 'periodos:gestionar';

const ANIO_MINIMO = 1900;
const ANIO_MAXIMO = 2200;

const $ = (id) => document.getElementById(id);

let periodos = [];
let periodoSeleccionado = null;
let operacionEnCurso = false;
let informacionDisponible = false;


// ======================================================
// SEGURIDAD Y PERMISOS
// ======================================================

function puedeGestionar() {

    return (
        esPersonalAcademico() &&
        tienePermiso(PERMISO_ESCRITURA)
    );

}


// ======================================================
// MENSAJES
// ======================================================

function mostrarMensaje(mensaje, correcto = true) {

    const elemento = $('per-mensaje');

    elemento.textContent = mensaje;

    elemento.className = correcto
        ? 'mensaje-api'
        : 'mensaje-api mensaje-error';

    elemento.hidden = false;

}


function limpiarMensaje() {

    const elemento = $('per-mensaje');

    elemento.textContent = '';
    elemento.hidden = true;

}


// ======================================================
// VALIDACIONES
// ======================================================

function identificadorValido(valor) {

    return (
        ['string', 'number'].includes(typeof valor) &&
        /^[1-9]\d*$/.test(String(valor))
    );

}


function fechaValida(fecha) {

    if (
        typeof fecha !== 'string' ||
        !/^\d{4}-\d{2}-\d{2}$/.test(fecha)
    ) {
        return false;
    }

    const anio = Number(fecha.slice(0, 4));

    if (
        anio < ANIO_MINIMO ||
        anio > ANIO_MAXIMO
    ) {
        return false;
    }

    const objetoFecha = new Date(
        fecha + 'T00:00:00Z'
    );

    if (Number.isNaN(objetoFecha.getTime())) {
        return false;
    }

    return (
        objetoFecha.toISOString().slice(0, 10) === fecha
    );

}


function semestreValido(semestre) {

    return (
        semestre === 1 ||
        semestre === 2 ||
        semestre === '1' ||
        semestre === '2'
    );

}


function validarPeriodo(periodo) {

    if (
        !periodo ||
        typeof periodo !== 'object' ||
        Array.isArray(periodo)
    ) {
        throw new Error(
            'El servidor devolvió un período inválido.'
        );
    }

    if (!identificadorValido(periodo.id_periodo)) {

        throw new Error(
            'El identificador del período no es válido.'
        );

    }

    if (!fechaValida(periodo.fecha_inicio)) {

        throw new Error(
            'La fecha de inicio recibida no es válida.'
        );

    }

    if (!semestreValido(periodo.semestre)) {

        throw new Error(
            'El semestre recibido no es válido.'
        );

    }

    return {

        id_periodo: String(periodo.id_periodo),

        fecha_inicio: periodo.fecha_inicio,

        semestre: Number(periodo.semestre)

    };

}


function validarListado(datos) {

    if (!Array.isArray(datos)) {

        throw new Error(
            'El servidor no devolvió un listado de períodos.'
        );

    }

    const identificadores = new Set();
    const codigos = new Set();

    return datos.map((registro) => {

        const periodo = validarPeriodo(registro);

        const codigo = obtenerCodigo(periodo);

        if (identificadores.has(periodo.id_periodo)) {

            throw new Error(
                'Se detectaron identificadores duplicados.'
            );

        }

        if (codigos.has(codigo)) {

            throw new Error(
                'Se detectaron períodos académicos duplicados.'
            );

        }

        identificadores.add(periodo.id_periodo);
        codigos.add(codigo);

        return periodo;

    });

}


// ======================================================
// FORMATO DE INFORMACIÓN
// ======================================================

function obtenerAnio(fecha) {

    return fecha.slice(0, 4);

}


function obtenerCodigo(periodo) {

    return (
        obtenerAnio(periodo.fecha_inicio) +
        '-' +
        periodo.semestre
    );

}


function formatearFecha(fecha) {

    if (!fechaValida(fecha)) {
        return '—';
    }

    const [anio, mes, dia] = fecha.split('-');

    return `${dia}/${mes}/${anio}`;

}


function nombreSemestre(semestre) {

    return Number(semestre) === 1
        ? 'Primer semestre'
        : 'Segundo semestre';

}


// ======================================================
// CONTROL DE INTERFAZ
// ======================================================

function actualizarControles() {

    const escrituraHabilitada = (
        puedeGestionar() &&
        informacionDisponible &&
        !operacionEnCurso
    );

    $('per-panel-editor').hidden = !puedeGestionar();

    $('per-filtro').disabled =
        operacionEnCurso || !informacionDisponible;

    $('per-filtro-semestre').disabled =
        operacionEnCurso || !informacionDisponible;

    $('per-limpiar').disabled =
        operacionEnCurso || !informacionDisponible;

    $('per-actualizar').disabled =
        operacionEnCurso;

    $('per-fecha').disabled =
        !escrituraHabilitada;

    $('per-semestre').disabled =
        !escrituraHabilitada;

    $('per-guardar').disabled =
        !escrituraHabilitada;

    $('per-nuevo').disabled =
        !escrituraHabilitada;

    document
        .querySelectorAll('#per-lista button')
        .forEach((boton) => {

            boton.disabled = !escrituraHabilitada;

        });

}


function establecerOperacion(estado) {

    operacionEnCurso = estado;

    actualizarControles();

}


// ======================================================
// CONSTRUCCIÓN SEGURA DE TABLAS
// ======================================================

function crearCelda(valor) {

    const celda = document.createElement('td');

    celda.textContent = String(valor ?? '—');

    return celda;

}


function mostrarTablaVacia(mensaje) {

    const tabla = $('per-lista');

    tabla.replaceChildren();

    const fila = document.createElement('tr');

    const celda = document.createElement('td');

    celda.colSpan = 6;
    celda.textContent = mensaje;

    fila.appendChild(celda);

    tabla.appendChild(fila);

}


function crearFila(periodo) {

    const fila = document.createElement('tr');

    fila.appendChild(
        crearCelda(periodo.id_periodo)
    );

    fila.appendChild(
        crearCelda(obtenerCodigo(periodo))
    );

    fila.appendChild(
        crearCelda(obtenerAnio(periodo.fecha_inicio))
    );

    fila.appendChild(
        crearCelda(nombreSemestre(periodo.semestre))
    );

    fila.appendChild(
        crearCelda(formatearFecha(periodo.fecha_inicio))
    );

    const acciones = document.createElement('td');

    if (puedeGestionar()) {

        const botonEditar = document.createElement('button');

        botonEditar.type = 'button';

        botonEditar.className = 'table-link';

        botonEditar.textContent = 'Modificar';

        botonEditar.disabled = (
            operacionEnCurso ||
            !informacionDisponible
        );

        botonEditar.addEventListener('click', () => {

            seleccionarPeriodo(periodo);

        });

        acciones.appendChild(botonEditar);

    } else {

        acciones.textContent = 'Solo consulta';

    }

    fila.appendChild(acciones);

    return fila;

}


// ======================================================
// BÚSQUEDA Y FILTROS
// ======================================================

function obtenerPeriodosFiltrados() {

    const busqueda = $('per-filtro')
        .value
        .trim()
        .toLowerCase();

    const semestre = $('per-filtro-semestre').value;

    return periodos

        .filter((periodo) => {

            const anio = obtenerAnio(
                periodo.fecha_inicio
            );

            const codigo = obtenerCodigo(periodo);

            const coincideBusqueda = (

                !busqueda ||

                periodo.id_periodo.includes(busqueda) ||

                anio.includes(busqueda) ||

                codigo.includes(busqueda)

            );

            const coincideSemestre = (

                !semestre ||

                String(periodo.semestre) === semestre

            );

            return (
                coincideBusqueda &&
                coincideSemestre
            );

        })

        .sort((a, b) => {

            const diferenciaAnio =

                Number(obtenerAnio(b.fecha_inicio)) -

                Number(obtenerAnio(a.fecha_inicio));

            if (diferenciaAnio !== 0) {

                return diferenciaAnio;

            }

            return b.semestre - a.semestre;

        });

}


function renderizarPeriodos() {

    const tabla = $('per-lista');

    tabla.replaceChildren();

    if (!informacionDisponible) {

        mostrarTablaVacia(
            'La información no está disponible.'
        );

        $('per-resultados').textContent =
            'No se pudieron consultar los períodos.';

        return;

    }

    const filtrados = obtenerPeriodosFiltrados();

    $('per-resultados').textContent =

        `Mostrando ${filtrados.length} de ` +

        `${periodos.length} períodos académicos.`;

    if (filtrados.length === 0) {

        mostrarTablaVacia(
            'No se encontraron períodos académicos.'
        );

        return;

    }

    filtrados.forEach((periodo) => {

        tabla.appendChild(crearFila(periodo));

    });

}


function limpiarFiltros() {

    if (operacionEnCurso) {
        return;
    }

    $('per-filtro').value = '';

    $('per-filtro-semestre').value = '';

    renderizarPeriodos();

}


// ======================================================
// CONSULTA AL BACKEND
// ======================================================

async function cargarPeriodos() {

    informacionDisponible = false;

    periodos = [];

    actualizarControles();

    mostrarTablaVacia(
        'Consultando períodos académicos...'
    );

    $('per-resultados').textContent =
        'Cargando información...';

    try {

        const respuesta = await apiRequest(ENDPOINT);

        periodos = validarListado(respuesta);

        informacionDisponible = true;

        renderizarPeriodos();

    } catch (error) {

        periodos = [];

        informacionDisponible = false;

        renderizarPeriodos();

        throw error;

    } finally {

        actualizarControles();

    }

}


// ======================================================
// FORMULARIO
// ======================================================

function actualizarCamposCalculados() {

    const fecha = $('per-fecha').value;

    const semestre = $('per-semestre').value;

    const anio = fechaValida(fecha)
        ? obtenerAnio(fecha)
        : '';

    $('per-anio').value = anio;

    $('per-codigo').value = (

        anio && semestreValido(semestre)

    ) ? `${anio}-${semestre}` : '';

}


function limpiarFormulario() {

    periodoSeleccionado = null;

    $('per-form').reset();

    $('per-id').value = '';

    $('per-anio').value = '';

    $('per-codigo').value = '';

    $('per-titulo').textContent =
        'Registrar período académico';

    $('per-descripcion').textContent =
        'Completa los datos para registrar un nuevo período académico.';

    $('per-guardar').textContent =
        'Registrar período';

    actualizarCamposCalculados();

    actualizarControles();

}


function seleccionarPeriodo(periodo) {

    if (
        !puedeGestionar() ||
        operacionEnCurso ||
        !informacionDisponible
    ) {
        return;
    }

    limpiarMensaje();

    periodoSeleccionado = { ...periodo };

    $('per-id').value =
        periodo.id_periodo;

    $('per-fecha').value =
        periodo.fecha_inicio;

    $('per-semestre').value =
        String(periodo.semestre);

    $('per-titulo').textContent =
        'Modificar período académico';

    $('per-descripcion').textContent =

        `Modificando el período ${obtenerCodigo(periodo)}. ` +

        'Los cambios pueden afectar a los cursos asociados.';

    $('per-guardar').textContent =
        'Guardar modificaciones';

    actualizarCamposCalculados();

    actualizarControles();

    $('per-panel-editor').scrollIntoView({

        behavior: 'smooth',

        block: 'start'

    });

}


// ======================================================
// VALIDACIÓN DEL FORMULARIO
// ======================================================

function obtenerDatosFormulario() {

    const fecha = $('per-fecha').value;

    const semestre = $('per-semestre').value;

    if (!fechaValida(fecha)) {

        throw new Error(
            `Ingresa una fecha válida entre los años ` +
            `${ANIO_MINIMO} y ${ANIO_MAXIMO}.`
        );

    }

    if (!semestreValido(semestre)) {

        throw new Error(
            'Selecciona el primer o segundo semestre.'
        );

    }

    const datos = {

        fecha_inicio: fecha,

        semestre: Number(semestre)

    };

    const codigo = obtenerCodigo(datos);

    const duplicado = periodos.some((periodo) => {

        const mismoPeriodo = (

            periodoSeleccionado !== null &&

            periodo.id_periodo ===
                periodoSeleccionado.id_periodo

        );

        return (

            !mismoPeriodo &&

            obtenerCodigo(periodo) === codigo

        );

    });

    if (duplicado) {

        throw new Error(
            `El período académico ${codigo} ya existe.`
        );

    }

    if (periodoSeleccionado) {

        const sinCambios = (

            periodoSeleccionado.fecha_inicio ===
                datos.fecha_inicio &&

            periodoSeleccionado.semestre ===
                datos.semestre

        );

        if (sinCambios) {

            throw new Error(
                'No se han realizado modificaciones.'
            );

        }

    }

    return datos;

}


// ======================================================
// REGISTRO Y MODIFICACIÓN
// ======================================================

async function guardarPeriodo(evento) {

    evento.preventDefault();

    if (operacionEnCurso) {
        return;
    }

    limpiarMensaje();

    if (!puedeGestionar()) {

        mostrarMensaje(
            'No tienes permisos para gestionar períodos.',
            false
        );

        return;

    }

    if (!informacionDisponible) {

        mostrarMensaje(
            'Actualiza el listado antes de realizar cambios.',
            false
        );

        return;

    }

    let datos;

    try {

        datos = obtenerDatosFormulario();

    } catch (error) {

        mostrarMensaje(error.message, false);

        return;

    }

    const editando = periodoSeleccionado !== null;

    const codigo = obtenerCodigo(datos);

    const endpoint = editando

        ? `${ENDPOINT}/${encodeURIComponent(
            periodoSeleccionado.id_periodo
        )}`

        : ENDPOINT;

    const metodo = editando ? 'PUT' : 'POST';

    const confirmacion = editando

        ? `¿Confirmas la modificación del período ` +
          `${obtenerCodigo(periodoSeleccionado)} a ${codigo}? ` +
          `Los cambios pueden afectar a los cursos asociados.`

        : `¿Confirmas el registro del período ${codigo}?`;

    if (!window.confirm(confirmacion)) {
        return;
    }

    establecerOperacion(true);

    try {

        await apiRequest(
            endpoint,
            metodo,
            datos
        );

    } catch (error) {

        mostrarMensaje(
            error.message || 'No se pudo guardar el período.',
            false
        );

        establecerOperacion(false);

        return;

    }

    try {

        limpiarFormulario();

        await cargarPeriodos();

        mostrarMensaje(

            editando

                ? 'Período académico modificado correctamente.'

                : 'Período académico registrado correctamente.'

        );

    } catch (error) {

        mostrarMensaje(

            'El servidor aceptó la operación, pero no se pudo ' +

            'actualizar el listado. No repitas la operación. ' +

            'Presiona Actualizar listado. ' +

            (error.message || ''),

            false

        );

    } finally {

        establecerOperacion(false);

    }

}


// ======================================================
// ACTUALIZACIÓN MANUAL
// ======================================================

async function actualizarListado() {

    if (operacionEnCurso) {
        return;
    }

    limpiarMensaje();

    establecerOperacion(true);

    limpiarFormulario();

    try {

        await cargarPeriodos();

        mostrarMensaje(
            'Listado de períodos actualizado correctamente.'
        );

    } catch (error) {

        mostrarMensaje(
            error.message ||
            'No se pudo actualizar el listado.',
            false
        );

    } finally {

        establecerOperacion(false);

    }

}


// ======================================================
// EVENTOS
// ======================================================

function configurarEventos() {

    $('per-filtro').addEventListener(
        'input',
        renderizarPeriodos
    );

    $('per-filtro-semestre').addEventListener(
        'change',
        renderizarPeriodos
    );

    $('per-limpiar').addEventListener(
        'click',
        limpiarFiltros
    );

    $('per-actualizar').addEventListener(
        'click',
        actualizarListado
    );

    $('per-fecha').addEventListener(
        'input',
        actualizarCamposCalculados
    );

    $('per-semestre').addEventListener(
        'change',
        actualizarCamposCalculados
    );

    $('per-nuevo').addEventListener('click', () => {

        if (operacionEnCurso) {
            return;
        }

        limpiarMensaje();

        limpiarFormulario();

    });

    $('per-form').addEventListener(
        'submit',
        guardarPeriodo
    );

}


// ======================================================
// INICIALIZACIÓN DEL MÓDULO
// ======================================================

async function iniciarModulo() {

    const sesionValida = await inicializarSesion({

        permisos: [PERMISO_LECTURA],

        roles: ['Personal']

    });

    if (!sesionValida) {
        return;
    }

    renderSidebar('periodos');

    configurarEventos();

    limpiarFormulario();

    establecerOperacion(true);

    try {

        await apiRequest('/estado');

        await cargarPeriodos();

        mostrarMensaje(
            'Períodos académicos consultados correctamente.'
        );

    } catch (error) {

        mostrarMensaje(

            'No se pudo inicializar el módulo: ' +

            (error.message || 'Error desconocido.'),

            false

        );

    } finally {

        establecerOperacion(false);

    }

}


document.addEventListener('DOMContentLoaded', iniciarModulo);
