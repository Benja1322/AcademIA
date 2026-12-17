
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
// CONFIGURACIÓN GENERAL
// ============================================================

const CONFIGURACION_PAGINAS = {

    'asignaturas.html': {
        permisos: ['ramos:ver'],
        roles: ['Personal']
    },

    'creditos.html': {
        permisos: ['ramos:ver'],
        roles: ['Personal']
    }

};

const ENDPOINT = '/asignaturas';

const CREDITOS_MINIMOS = 1;

const CREDITOS_MAXIMOS = 100;


// ============================================================
// FUNCIONES GENERALES
// ============================================================

function puedeGestionar() {

    return esPersonalAcademico()
        && tienePermiso('ramos:gestionar');

}


function limpiarAviso(contenedor) {

    if (!contenedor) {
        return;
    }

    contenedor
        .querySelectorAll(':scope > .mensaje-api')
        .forEach(aviso => aviso.remove());

}


function mostrarAviso(
    contenedor,
    mensaje,
    correcto = true
) {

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

    boton.addEventListener('click', accion);

    return boton;

}


function mensajeTabla(tabla, mensaje) {

    tabla.replaceChildren();

    const fila = document.createElement('tr');

    const celda = document.createElement('td');

    celda.colSpan = 4;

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


function obtenerElemento(id) {

    const elemento = document.getElementById(id);

    if (!elemento) {

        throw new Error(
            `No se encontró el elemento ${id}.`
        );

    }

    return elemento;

}


// ============================================================
// VALIDACIÓN DE DATOS
// ============================================================

function validarCodigo(valor) {

    const codigo = String(valor ?? '').trim();

    if (!codigo) {

        throw new Error(
            'Debes ingresar el código de la asignatura.'
        );

    }

    if (codigo.length > 30) {

        throw new Error(
            'El código no puede superar los 30 caracteres.'
        );

    }

    if (!/^[A-Za-z0-9_-]+$/.test(codigo)) {

        throw new Error(
            'El código solo puede contener letras, '
            + 'números, guiones y guiones bajos.'
        );

    }

    return codigo;

}


function validarNombre(valor) {

    const nombre = String(valor ?? '').trim();

    if (!nombre) {

        throw new Error(
            'Debes ingresar el nombre de la asignatura.'
        );

    }

    if (nombre.length > 150) {

        throw new Error(
            'El nombre no puede superar los 150 caracteres.'
        );

    }

    return nombre;

}


function validarCreditos(valor) {

    if (
        valor === null
        || valor === undefined
        || String(valor).trim() === ''
    ) {

        throw new Error(
            'Debes ingresar la cantidad de créditos.'
        );

    }

    const creditos = Number(valor);

    if (
        !Number.isInteger(creditos)
        || creditos < CREDITOS_MINIMOS
        || creditos > CREDITOS_MAXIMOS
    ) {

        throw new Error(
            `Los créditos deben ser un número entero entre `
            + `${CREDITOS_MINIMOS} y ${CREDITOS_MAXIMOS}.`
        );

    }

    return creditos;

}


function validarRespuestaAsignaturas(respuesta) {

    if (!Array.isArray(respuesta)) {

        throw new Error(
            'La respuesta del listado de asignaturas no es válida.'
        );

    }

    const codigos = new Set();

    return respuesta.map(registro => {

        if (!registro || typeof registro !== 'object') {

            throw new Error(
                'Se recibió una asignatura inválida.'
            );

        }

        const codigo = validarCodigo(
            registro.id_asignatura
        );

        const nombre = validarNombre(
            registro.nombre
        );

        const creditos = validarCreditos(
            registro.creditos
        );

        if (codigos.has(codigo)) {

            throw new Error(
                'Se recibieron códigos de asignaturas duplicados.'
            );

        }

        codigos.add(codigo);

        return {

            id_asignatura: codigo,

            nombre: nombre,

            creditos: creditos

        };

    });

}


function rutaAsignatura(codigo) {

    return ENDPOINT + '/'
        + encodeURIComponent(validarCodigo(codigo));

}


// ============================================================
// GESTIÓN DE ASIGNATURAS Y CRÉDITOS
// ============================================================

async function iniciarModulo(modoCreditos = false) {

    const prefijo = modoCreditos ? 'cre' : 'asi';

    const elemento = sufijo => {

        return obtenerElemento(
            `${prefijo}-${sufijo}`
        );

    };


    // --------------------------------------------------------
    // ELEMENTOS COMPARTIDOS
    // --------------------------------------------------------

    const panelLista = elemento('panel-lista');

    const panelEditor = elemento('panel-editor');

    const formulario = elemento('form');

    const tabla = elemento('lista');

    const filtro = elemento('filtro');

    const resultados = elemento('resultados');

    const botonActualizar = elemento('actualizar');

    const botonGuardar = elemento('guardar');

    const campoId = elemento('id');

    const campoNombre = elemento('nombre');

    const descripcion = elemento('descripcion');


    // --------------------------------------------------------
    // ELEMENTOS ESPECÍFICOS
    // --------------------------------------------------------

    const campoCreditos = modoCreditos
        ? elemento('valor')
        : elemento('creditos');

    const campoCreditosActuales = modoCreditos
        ? elemento('actual')
        : null;

    const botonLimpiar = modoCreditos
        ? elemento('limpiar')
        : elemento('nueva');

    const titulo = modoCreditos
        ? null
        : elemento('titulo');


    // --------------------------------------------------------
    // ESTADO INTERNO
    // --------------------------------------------------------

    let asignaturas = [];

    let codigoSeleccionado = null;

    let operacionEnCurso = false;

    let datosDisponibles = false;


    // --------------------------------------------------------
    // CONTROL DE PERMISOS
    // --------------------------------------------------------

    if (!puedeGestionar()) {

        panelEditor.hidden = true;

    }


    // --------------------------------------------------------
    // BLOQUEO DE OPERACIONES SIMULTÁNEAS
    // --------------------------------------------------------

    function establecerOcupado(ocupado) {

        operacionEnCurso = ocupado;

        botonActualizar.disabled = ocupado;

        botonLimpiar.disabled = ocupado;

        filtro.disabled = ocupado;

        campoId.disabled = ocupado;

        campoNombre.disabled = ocupado;

        campoCreditos.disabled =
            ocupado
            || !datosDisponibles
            || !puedeGestionar()
            || (
                modoCreditos
                && codigoSeleccionado === null
            );

        botonGuardar.disabled =
            ocupado
            || !datosDisponibles
            || !puedeGestionar()
            || (
                modoCreditos
                && codigoSeleccionado === null
            );

        tabla.querySelectorAll('button')
            .forEach(boton => {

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
    // BUSCAR ASIGNATURA POR CÓDIGO
    // --------------------------------------------------------

    function buscarAsignatura(codigo) {

        return asignaturas.find(asignatura => {

            return asignatura.id_asignatura === codigo;

        });

    }


    // --------------------------------------------------------
    // LIMPIAR FORMULARIO
    // --------------------------------------------------------

    function limpiarFormulario() {

        codigoSeleccionado = null;

        formulario.reset();

        campoId.value = '';

        campoNombre.value = '';

        limpiarAviso(panelEditor);

        if (modoCreditos) {

            campoId.readOnly = true;

            campoNombre.readOnly = true;

            campoCreditosActuales.value = '';

            campoCreditos.value = '';

            descripcion.textContent =
                'Selecciona una asignatura del listado '
                + 'para modificar sus créditos.';

            botonGuardar.textContent =
                'Guardar créditos';

        } else {

            campoId.readOnly = false;

            campoNombre.readOnly = false;

            campoCreditos.value = '6';

            titulo.textContent =
                'Registrar asignatura';

            descripcion.textContent =
                'Ingresa los datos de la nueva asignatura.';

            botonGuardar.textContent =
                'Registrar asignatura';

            botonLimpiar.textContent =
                'Limpiar formulario';

        }

        establecerOcupado(operacionEnCurso);

    }


    // --------------------------------------------------------
    // SELECCIONAR ASIGNATURA
    // --------------------------------------------------------

    function seleccionarAsignatura(
        asignatura,
        desplazar = true
    ) {

        if (!puedeGestionar()) {
            return;
        }

        limpiarAviso(panelEditor);

        codigoSeleccionado =
            asignatura.id_asignatura;

        campoId.value =
            asignatura.id_asignatura;

        campoId.readOnly = true;

        campoNombre.value =
            asignatura.nombre;

        campoCreditos.value =
            String(asignatura.creditos);

        if (modoCreditos) {

            campoNombre.readOnly = true;

            campoCreditosActuales.value =
                String(asignatura.creditos);

            descripcion.textContent =
                'Actualiza exclusivamente los créditos '
                + 'de la asignatura seleccionada.';

        } else {

            campoNombre.readOnly = false;

            titulo.textContent =
                'Modificar asignatura';

            descripcion.textContent =
                'Actualiza el nombre y los créditos. '
                + 'El código institucional no se puede modificar.';

            botonGuardar.textContent =
                'Guardar cambios';

            botonLimpiar.textContent =
                'Cancelar edición';

        }

        establecerOcupado(operacionEnCurso);

        if (desplazar) {

            panelEditor.scrollIntoView({

                behavior: 'smooth',

                block: 'start'

            });

            if (modoCreditos) {

                campoCreditos.focus({

                    preventScroll: true

                });

            } else {

                campoNombre.focus({

                    preventScroll: true

                });

            }

        }

    }


    // --------------------------------------------------------
    // FILTRAR ASIGNATURAS
    // --------------------------------------------------------

    function obtenerAsignaturasFiltradas() {

        const busqueda = normalizarTexto(
            filtro.value
        );

        if (!busqueda) {

            return asignaturas;

        }

        return asignaturas.filter(asignatura => {

            const codigo = normalizarTexto(
                asignatura.id_asignatura
            );

            const nombre = normalizarTexto(
                asignatura.nombre
            );

            return codigo.includes(busqueda)
                || nombre.includes(busqueda);

        });

    }


    // --------------------------------------------------------
    // RENDERIZAR TABLA
    // --------------------------------------------------------

    function renderizarAsignaturas() {

        if (!datosDisponibles) {
            return;
        }

        tabla.replaceChildren();

        const lista =
            obtenerAsignaturasFiltradas();

        resultados.textContent =
            `${lista.length} de ${asignaturas.length} `
            + 'asignaturas registradas.';

        if (!lista.length) {

            mensajeTabla(
                tabla,
                'No se encontraron asignaturas.'
            );

            return;

        }

        for (const asignatura of lista) {

            const fila = document.createElement('tr');

            crearCelda(
                fila,
                asignatura.id_asignatura
            );

            crearCelda(
                fila,
                asignatura.nombre
            );

            crearCelda(
                fila,
                asignatura.creditos
            );

            const acciones =
                document.createElement('td');

            if (puedeGestionar()) {

                const boton = crearBoton(

                    modoCreditos
                        ? 'Seleccionar'
                        : 'Editar',

                    () => {

                        if (
                            operacionEnCurso
                            || !datosDisponibles
                        ) {

                            return;

                        }

                        seleccionarAsignatura(
                            asignatura
                        );

                    }

                );

                boton.disabled =
                    operacionEnCurso;

                acciones.appendChild(boton);

            } else {

                acciones.textContent =
                    'Solo consulta';

            }

            fila.appendChild(acciones);

            tabla.appendChild(fila);

        }

    }


    // --------------------------------------------------------
    // CONSULTAR ASIGNATURAS
    // --------------------------------------------------------

    async function cargarAsignaturas() {

        datosDisponibles = false;

        resultados.textContent =
            'Consultando asignaturas...';

        mensajeTabla(
            tabla,
            'Cargando asignaturas...'
        );

        try {

            const respuesta = await apiRequest(
                ENDPOINT
            );

            asignaturas =
                validarRespuestaAsignaturas(
                    respuesta
                );

            datosDisponibles = true;

            renderizarAsignaturas();

        } catch (error) {

            asignaturas = [];

            datosDisponibles = false;

            limpiarFormulario();

            resultados.textContent =
                'No se pudo consultar el listado.';

            mensajeTabla(
                tabla,
                'No fue posible cargar las asignaturas.'
            );

            throw error;

        }

    }


    // --------------------------------------------------------
    // SINCRONIZAR FORMULARIO CON EL BACKEND
    // --------------------------------------------------------

    function sincronizarSeleccion() {

        if (codigoSeleccionado === null) {
            return;
        }

        const asignatura = buscarAsignatura(
            codigoSeleccionado
        );

        if (!asignatura) {

            limpiarFormulario();

            return;

        }

        seleccionarAsignatura(
            asignatura,
            false
        );

    }


    // --------------------------------------------------------
    // REGISTRAR O MODIFICAR ASIGNATURA
    // --------------------------------------------------------

    async function guardarAsignatura() {

        const editando =
            codigoSeleccionado !== null;

        const codigo = editando
            ? codigoSeleccionado
            : validarCodigo(campoId.value);

        const nombre = validarNombre(
            campoNombre.value
        );

        const creditos = validarCreditos(
            campoCreditos.value
        );

        if (
            !editando
            && buscarAsignatura(codigo)
        ) {

            throw new Error(
                'Ya existe una asignatura con ese código.'
            );

        }

        const datos = {

            nombre: nombre,

            creditos: creditos

        };

        if (!editando) {

            datos.id_asignatura = codigo;

        }

        const respuesta = await apiRequest(

            editando
                ? rutaAsignatura(codigo)
                : ENDPOINT,

            editando ? 'PUT' : 'POST',

            datos

        );

        return {

            codigo: codigo,

            mensaje: respuesta?.mensaje || (

                editando

                    ? 'Asignatura modificada correctamente.'

                    : 'Asignatura registrada correctamente.'

            )

        };

    }


    // --------------------------------------------------------
    // MODIFICAR EXCLUSIVAMENTE LOS CRÉDITOS
    // --------------------------------------------------------

    async function guardarCreditos() {

        if (codigoSeleccionado === null) {

            throw new Error(
                'Debes seleccionar una asignatura.'
            );

        }

        const asignatura = buscarAsignatura(
            codigoSeleccionado
        );

        if (!asignatura) {

            throw new Error(
                'La asignatura seleccionada no está disponible.'
            );

        }

        const nuevosCreditos = validarCreditos(
            campoCreditos.value
        );

        if (
            nuevosCreditos === asignatura.creditos
        ) {

            throw new Error(
                'La cantidad de créditos no ha cambiado.'
            );

        }

        const confirmado = window.confirm(

            `¿Deseas modificar los créditos de `
            + `"${asignatura.nombre}" de `
            + `${asignatura.creditos} a `
            + `${nuevosCreditos}?`

        );

        if (!confirmado) {

            return null;

        }

        const respuesta = await apiRequest(

            rutaAsignatura(
                codigoSeleccionado
            ) + '/creditos',

            'PATCH',

            {

                creditos: nuevosCreditos

            }

        );

        return {

            codigo: codigoSeleccionado,

            mensaje: respuesta?.mensaje
                || 'Créditos actualizados correctamente.'

        };

    }


    // --------------------------------------------------------
    // EVENTO DE GUARDADO
    // --------------------------------------------------------

    formulario.addEventListener(
        'submit',
        async evento => {

            evento.preventDefault();

            if (
                operacionEnCurso
                || !datosDisponibles
            ) {

                return;

            }

            limpiarAviso(panelEditor);

            if (!puedeGestionar()) {

                mostrarAviso(

                    panelEditor,

                    'No tienes permisos para realizar '
                    + 'esta operación.',

                    false

                );

                return;

            }

            if (!formulario.reportValidity()) {
                return;
            }

            establecerOcupado(true);

            let guardado = false;

            let resultado = null;

            try {

                resultado = modoCreditos

                    ? await guardarCreditos()

                    : await guardarAsignatura();

                if (!resultado) {

                    return;

                }

                guardado = true;

                limpiarAviso(panelLista);

                if (!modoCreditos) {

                    limpiarFormulario();

                }

                await cargarAsignaturas();

                if (modoCreditos) {

                    const actualizada =
                        buscarAsignatura(
                            resultado.codigo
                        );

                    if (actualizada) {

                        seleccionarAsignatura(
                            actualizada,
                            false
                        );

                    } else {

                        limpiarFormulario();

                    }

                }

                mostrarAviso(

                    panelEditor,

                    resultado.mensaje

                );

            } catch (error) {

                if (guardado) {

                    mostrarAviso(

                        panelLista,

                        'La operación fue realizada, '
                        + 'pero no se pudo actualizar '
                        + 'el listado. '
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

        }

    );


    // --------------------------------------------------------
    // EVENTO DE BÚSQUEDA
    // --------------------------------------------------------

    filtro.addEventListener(

        'input',

        renderizarAsignaturas

    );


    // --------------------------------------------------------
    // EVENTO DE LIMPIEZA
    // --------------------------------------------------------

    botonLimpiar.addEventListener(
        'click',
        () => {

            if (operacionEnCurso) {
                return;
            }

            limpiarFormulario();

        }
    );


    // --------------------------------------------------------
    // EVENTO DE ACTUALIZACIÓN
    // --------------------------------------------------------

    botonActualizar.addEventListener(
        'click',
        async () => {

            if (operacionEnCurso) {
                return;
            }

            limpiarAviso(panelLista);

            establecerOcupado(true);

            try {

                await cargarAsignaturas();

                sincronizarSeleccion();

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

    );


    // --------------------------------------------------------
    // CARGA INICIAL
    // --------------------------------------------------------

    limpiarFormulario();

    establecerOcupado(true);

    try {

        await cargarAsignaturas();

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
// ESTADO DE CONEXIÓN CON POSTGRESQL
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

    const configuracion =
        CONFIGURACION_PAGINAS[pagina];

    if (!configuracion) {
        return;
    }

    try {

        const sesionValida =
            await inicializarSesion(
                configuracion
            );

        if (!sesionValida) {
            return;
        }

        renderSidebar(pagina);

        switch (pagina) {

            case 'asignaturas.html':

                await iniciarModulo(false);

                break;

            case 'creditos.html':

                await iniciarModulo(true);

                break;

        }

        await mostrarEstadoBD();

    } catch (error) {

        mostrarAviso(

            document.getElementById('contenido'),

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
