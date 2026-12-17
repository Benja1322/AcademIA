import {
    apiRequest,
    tienePermiso,
    esAdministrador
} from './api.js';

import {
    inicializarSesion
} from './sesion.js';

import {
    renderSidebar
} from './sidebar.js';


// ==========================================
// CONFIGURACIÓN DEL MÓDULO
// ==========================================

const CAMPOS_ESTUDIANTE = [
    'rut',
    'nombres',
    'apellido_paterno',
    'apellido_materno',
    'fecha_nacimiento',
    'genero',
    'correo_institucional',
    'telefono'
];

const CONFIGURACION_PAGINAS = {
    'registrar.html': {
        permisos: ['estudiantes:crear'],
        roles: ['Administrador']
    },

    'buscar.html': {
        permisos: ['estudiantes:ver'],
        roles: ['Administrador']
    },

    'modificar.html': {
        permisos: ['estudiantes:editar'],
        roles: ['Administrador']
    },

    'estado.html': {
        permisos: ['estudiantes:editar'],
        roles: ['Administrador']
    },

    'ficha.html': {
        permisos: ['trayectoria:ver'],
        roles: ['Administrador', 'Estudiante']
    },

    'historial.html': {
        permisos: ['estudiantes:ver'],
        roles: ['Administrador']
    }
};


// ==========================================
// FUNCIONES AUXILIARES
// ==========================================

function mostrarAviso(contenedor, mensaje, correcto = true) {

    if (!contenedor) {
        return;
    }

    const anterior = contenedor.querySelector('.mensaje-api');

    if (anterior) {
        anterior.remove();
    }

    const parrafo = document.createElement('p');

    parrafo.className = correcto
        ? 'mensaje-api mensaje-ok'
        : 'mensaje-api mensaje-error';

    parrafo.setAttribute(
        'role',
        correcto ? 'status' : 'alert'
    );

    parrafo.textContent = mensaje;

    contenedor.prepend(parrafo);
}


function limpiarAviso(contenedor) {

    contenedor
        ?.querySelector('.mensaje-api')
        ?.remove();
}


function obtenerCampo(formulario, nombre) {

    return formulario
        ?.elements
        ?.namedItem(nombre)
        ?.value
        ?.trim() || '';
}


function asignarCampo(formulario, nombre, valor) {

    const campo = formulario
        ?.elements
        ?.namedItem(nombre);

    if (campo) {
        campo.value = valor ?? '';
    }
}


function obtenerDatosEstudiante(formulario, rut = null) {

    return {
        rut: rut || obtenerCampo(formulario, 'rut'),

        nombres: obtenerCampo(formulario, 'nombres'),

        apellido_paterno:
            obtenerCampo(formulario, 'apellido_paterno'),

        apellido_materno:
            obtenerCampo(formulario, 'apellido_materno') || null,

        fecha_nacimiento:
            obtenerCampo(formulario, 'fecha_nacimiento'),

        genero:
            obtenerCampo(formulario, 'genero') || null,

        correo_institucional:
            obtenerCampo(formulario, 'correo_institucional'),

        telefono:
            obtenerCampo(formulario, 'telefono') || null
    };
}


function nombreCompleto(estudiante) {

    return [
        estudiante.nombres,
        estudiante.apellido_paterno,
        estudiante.apellido_materno
    ]
        .filter(Boolean)
        .join(' ');
}


function rutaEstudiante(rut) {

    if (typeof rut !== 'string' || !rut.trim()) {
        throw new Error('Debes proporcionar un RUT.');
    }

    return '/estudiantes/' +
        encodeURIComponent(rut.trim());
}


function estadoBooleano(valor) {

    if (
        valor === true ||
        valor === 'true' ||
        valor === 'Activo' ||
        valor === 'activo' ||
        valor === '1'
    ) {
        return true;
    }

    if (
        valor === false ||
        valor === 'false' ||
        valor === 'Inactivo' ||
        valor === 'inactivo' ||
        valor === '0'
    ) {
        return false;
    }

    throw new Error('Estado del estudiante no válido.');
}


function textoEstado(valor) {

    try {

        return estadoBooleano(valor)
            ? 'Activo'
            : 'Inactivo';

    } catch {

        return 'Desconocido';
    }
}


function asignarEstado(campo, valor) {

    if (!campo) {
        return;
    }

    const activo = estadoBooleano(valor);

    if (campo.tagName === 'SELECT') {

        const opcion = Array.from(campo.options)
            .find(elemento => {

                try {

                    return estadoBooleano(elemento.value) === activo;

                } catch {

                    return false;
                }
            });

        if (opcion) {
            campo.value = opcion.value;
        }

        return;
    }

    campo.value = textoEstado(activo);
}


function formatearFecha(valor) {

    if (
        valor === null ||
        valor === undefined ||
        valor === ''
    ) {
        return 'Sin información';
    }

    let fecha;

    if (
        typeof valor === 'number' ||
        /^\d{10,13}$/.test(String(valor))
    ) {

        const numero = Number(valor);

        fecha = new Date(
            numero < 1000000000000
                ? numero * 1000
                : numero
        );

    } else {

        const texto = String(valor);

        if (/^\d{4}-\d{2}-\d{2}$/.test(texto)) {

            const [anio, mes, dia] = texto.split('-');

            return `${dia}/${mes}/${anio}`;
        }

        fecha = new Date(texto);
    }

    if (Number.isNaN(fecha.getTime())) {
        return String(valor);
    }

    return fecha.toLocaleString('es-CL');
}


function crearCelda(fila, contenido) {

    const celda = document.createElement('td');

    celda.textContent =
        contenido ?? 'Sin información';

    fila.append(celda);

    return celda;
}


function crearEtiquetaEstado(valor) {

    const etiqueta = document.createElement('span');

    etiqueta.className = 'status-badge';

    etiqueta.textContent = textoEstado(valor);

    return etiqueta;
}


function crearEnlace(texto, destino) {

    const enlace = document.createElement('a');

    enlace.className = 'table-link';

    enlace.textContent = texto;

    enlace.href = destino;

    return enlace;
}


function prepararBotonEnvio(formulario) {

    if (!formulario) {
        return;
    }

    const boton =
        formulario.querySelector('button[type="submit"]') ||
        formulario.querySelector('.form-actions button') ||
        formulario.querySelector('button[type="button"]');

    if (boton) {
        boton.type = 'submit';
    }
}


function mensajeTabla(tabla, mensaje, columnas = 5) {

    if (!tabla) {
        return;
    }

    tabla.replaceChildren();

    const fila = document.createElement('tr');

    const celda = document.createElement('td');

    celda.colSpan = columnas;

    celda.textContent = mensaje;

    fila.append(celda);

    tabla.append(fila);
}


// ==========================================
// CONSULTA DE CARRERAS
// ==========================================

async function cargarCarreras() {

    const selectores = document.querySelectorAll(
        'select[name="carrera"]'
    );

    if (!selectores.length) {
        return;
    }

    const carreras = await apiRequest('/carreras');

    if (!Array.isArray(carreras)) {

        throw new Error(
            'Respuesta de carreras no válida.'
        );
    }

    selectores.forEach(selector => {

        const valorAnterior = selector.value;

        selector.replaceChildren(
            new Option('Todas las carreras', '')
        );

        carreras.forEach(carrera => {

            selector.add(
                new Option(
                    carrera.nombre,
                    carrera.id_carrera
                )
            );
        });

        selector.value = valorAnterior;
    });
}


// ==========================================
// REGISTRO DE ESTUDIANTES
// ==========================================

function iniciarRegistro() {

    const formulario = document.querySelector(
        'form[aria-label="Formulario para registrar estudiantes"]'
    );

    if (!formulario) {
        return;
    }

    prepararBotonEnvio(formulario);

    const estado =
        formulario.elements.namedItem('estado');

    if (estado) {

        asignarEstado(estado, true);

        estado.disabled = true;
    }

    formulario.addEventListener('submit', async evento => {

        evento.preventDefault();

        limpiarAviso(formulario);

        if (
            !esAdministrador() ||
            !tienePermiso('estudiantes:crear')
        ) {

            mostrarAviso(
                formulario,
                'No tienes permisos para registrar estudiantes.',
                false
            );

            return;
        }

        if (!formulario.reportValidity()) {
            return;
        }

        const datos = obtenerDatosEstudiante(formulario);

        try {

            const respuesta = await apiRequest(
                '/estudiantes',
                'POST',
                datos
            );

            formulario.reset();

            if (estado) {
                asignarEstado(estado, true);
            }

            mostrarAviso(
                formulario,
                respuesta?.mensaje ||
                `Estudiante registrado correctamente. RUT: ${datos.rut}`
            );

        } catch (error) {

            mostrarAviso(
                formulario,
                error.message,
                false
            );
        }
    });
}


// ==========================================
// BÚSQUEDA DE ESTUDIANTES
// ==========================================

function iniciarBusqueda() {

    const formulario = document.querySelector(
        'form[aria-label="Formulario de búsqueda de estudiantes"]'
    );

    if (!formulario) {
        return;
    }

    prepararBotonEnvio(formulario);

    const tabla = document.querySelector(
        '.data-table tbody'
    );

    const panel =
        document.querySelector('.results-panel') ||
        formulario;

    const resumen = document.querySelector(
        '.results-heading p'
    );

    if (!tabla) {

        mostrarAviso(
            formulario,
            'No se encontró la tabla de estudiantes.',
            false
        );

        return;
    }

    let numeroConsulta = 0;

    async function buscar(evento) {

        evento?.preventDefault();

        const consultaActual = ++numeroConsulta;

        limpiarAviso(panel);

        const parametros = new URLSearchParams();

        const filtros = [
            'rut',
            'nombre',
            'apellido_paterno',
            'apellido_materno',
            'carrera'
        ];

        filtros.forEach(filtro => {

            const valor = obtenerCampo(
                formulario,
                filtro
            );

            if (valor) {
                parametros.set(filtro, valor);
            }
        });

        const estado = obtenerCampo(
            formulario,
            'estado'
        );

        try {

            // ======================================
            // FILTRO DE ESTADO CORREGIDO
            // ======================================

            if (estado) {

                parametros.set(
                    'estado',
                    estadoBooleano(estado)
                        ? 'Activo'
                        : 'Inactivo'
                );
            }

            mensajeTabla(
                tabla,
                'Consultando estudiantes...'
            );

            if (resumen) {
                resumen.textContent =
                    'Consultando estudiantes...';
            }

            const consulta = parametros.toString();

            const estudiantes = await apiRequest(
                '/estudiantes' +
                (consulta ? '?' + consulta : '')
            );

            if (consultaActual !== numeroConsulta) {
                return;
            }

            if (!Array.isArray(estudiantes)) {

                throw new Error(
                    'Respuesta de estudiantes no válida.'
                );
            }

            tabla.replaceChildren();

            estudiantes.forEach(estudiante => {

                const fila = document.createElement('tr');


                // RUT.

                crearCelda(
                    fila,
                    estudiante.rut
                );


                // Nombre completo y correo.

                const celdaNombre = crearCelda(
                    fila,
                    nombreCompleto(estudiante)
                );

                const correo =
                    document.createElement('small');

                correo.textContent =
                    estudiante.correo_institucional || '';

                celdaNombre.append(correo);


                // Carrera académica.

                crearCelda(
                    fila,
                    estudiante.nombre_carrera ||
                    estudiante.carrera ||
                    'No informada'
                );


                // Estado.

                const celdaEstado =
                    document.createElement('td');

                celdaEstado.append(
                    crearEtiquetaEstado(estudiante.estado)
                );

                fila.append(celdaEstado);


                // Acciones disponibles.

                const acciones =
                    document.createElement('td');

                const rut =
                    encodeURIComponent(estudiante.rut);

                if (tienePermiso('estudiantes:editar')) {

                    acciones.append(
                        crearEnlace(
                            'Editar',
                            '/modificar.html?rut=' + rut
                        )
                    );
                }

                if (tienePermiso('trayectoria:ver')) {

                    acciones.append(
                        document.createTextNode(' '),

                        crearEnlace(
                            'Ficha',
                            '/ficha.html?rut=' + rut
                        )
                    );
                }

                fila.append(acciones);

                tabla.append(fila);
            });

            if (resumen) {

                resumen.textContent =
                    `${estudiantes.length} estudiante(s) encontrado(s).`;
            }

            if (!estudiantes.length) {

                mensajeTabla(
                    tabla,
                    'No se encontraron estudiantes.'
                );
            }

        } catch (error) {

            if (consultaActual !== numeroConsulta) {
                return;
            }

            mensajeTabla(
                tabla,
                'No fue posible cargar los estudiantes.'
            );

            if (resumen) {
                resumen.textContent =
                    'No fue posible completar la búsqueda.';
            }

            mostrarAviso(
                panel,
                error.message,
                false
            );
        }
    }

    formulario.addEventListener(
        'submit',
        buscar
    );

    formulario.addEventListener('reset', () => {

        window.setTimeout(buscar, 0);
    });

    buscar();
}


// ==========================================
// MODIFICACIÓN DE ESTUDIANTES
// ==========================================

function iniciarModificacion() {

    const formularioBusqueda = document.querySelector(
        'form[aria-label="Buscar estudiante a modificar"]'
    );

    const formulario = document.querySelector(
        'form[aria-label="Formulario para actualizar estudiantes"]'
    );

    if (!formularioBusqueda || !formulario) {
        return;
    }

    prepararBotonEnvio(formularioBusqueda);

    prepararBotonEnvio(formulario);

    const estadoActual =
        document.getElementById('mod-estado') ||
        formulario.elements.namedItem('estado');

    if (estadoActual) {
        estadoActual.disabled = true;
    }

    const campoRut =
        formulario.elements.namedItem('rut');

    if (campoRut) {
        campoRut.readOnly = true;
    }

    let estudianteCargado = null;

    let numeroConsulta = 0;

    async function cargarEstudiante(evento) {

        evento?.preventDefault();

        const consultaActual = ++numeroConsulta;

        estudianteCargado = null;

        formulario.reset();

        limpiarAviso(formulario);

        const rut = obtenerCampo(
            formularioBusqueda,
            'rut'
        );

        if (!rut) {

            mostrarAviso(
                formularioBusqueda,
                'Debes ingresar el RUT del estudiante.',
                false
            );

            return;
        }

        try {

            const estudiante = await apiRequest(
                rutaEstudiante(rut)
            );

            if (consultaActual !== numeroConsulta) {
                return;
            }

            if (!estudiante?.rut) {

                throw new Error(
                    'Respuesta del estudiante no válida.'
                );
            }

            estudianteCargado = estudiante;

            CAMPOS_ESTUDIANTE.forEach(campo => {

                asignarCampo(
                    formulario,
                    campo,
                    estudiante[campo]
                );
            });

            asignarEstado(
                estadoActual,
                estudiante.estado
            );

            const nuevoEstado =
                document.getElementById('nuevo-estado');

            asignarEstado(
                nuevoEstado,
                estudiante.estado
            );

            mostrarAviso(
                formulario,
                `Datos cargados: ${nombreCompleto(estudiante)}.`
            );

        } catch (error) {

            if (consultaActual !== numeroConsulta) {
                return;
            }

            estudianteCargado = null;

            mostrarAviso(
                formulario,
                error.message,
                false
            );
        }
    }

    formularioBusqueda.addEventListener(
        'submit',
        cargarEstudiante
    );

    formulario.addEventListener('submit', async evento => {

        evento.preventDefault();

        if (!estudianteCargado) {

            mostrarAviso(
                formulario,
                'Primero debes cargar un estudiante.',
                false
            );

            return;
        }

        if (!formulario.reportValidity()) {
            return;
        }

        const datos = obtenerDatosEstudiante(
            formulario,
            estudianteCargado.rut
        );

        try {

            const respuesta = await apiRequest(
                rutaEstudiante(estudianteCargado.rut),
                'PUT',
                datos
            );

            estudianteCargado = {
                ...estudianteCargado,
                ...datos
            };

            mostrarAviso(
                formulario,
                respuesta?.mensaje ||
                'Estudiante actualizado correctamente.'
            );

        } catch (error) {

            mostrarAviso(
                formulario,
                error.message,
                false
            );
        }
    });

    const formularioEstado =
        document.getElementById('form-cambiar-estado');

    if (formularioEstado) {

        configurarCambioEstado(
            formularioEstado,

            () => estudianteCargado,

            estudiante => {

                estudianteCargado = estudiante;

                asignarEstado(
                    estadoActual,
                    estudiante.estado
                );
            }
        );
    }

    const rutURL = new URLSearchParams(
        window.location.search
    ).get('rut');

    if (rutURL) {

        asignarCampo(
            formularioBusqueda,
            'rut',
            rutURL
        );

        cargarEstudiante();
    }
}


// ==========================================
// CAMBIO DE ESTADO
// ==========================================

function configurarCambioEstado(
    formulario,
    obtenerEstudiante,
    actualizarEstudiante
) {

    prepararBotonEnvio(formulario);

    formulario.addEventListener('submit', async evento => {

        evento.preventDefault();

        if (!formulario.reportValidity()) {
            return;
        }

        const estudiante = obtenerEstudiante();

        if (!estudiante?.rut) {

            mostrarAviso(
                formulario,
                'Primero debes consultar un estudiante.',
                false
            );

            return;
        }

        try {

            const estado = estadoBooleano(
                obtenerCampo(formulario, 'estado')
            );

            const motivo = obtenerCampo(
                formulario,
                'motivo'
            );

            if (!motivo) {

                throw new Error(
                    'Debes indicar el motivo del cambio de estado.'
                );
            }

            if (motivo.length > 500) {

                throw new Error(
                    'El motivo no puede superar los 500 caracteres.'
                );
            }

            if (
                estado === estadoBooleano(estudiante.estado)
            ) {

                throw new Error(
                    'El estudiante ya posee el estado seleccionado.'
                );
            }

            const confirmado = window.confirm(
                `¿Confirmas el cambio de estado de ` +
                `${nombreCompleto(estudiante)} a ` +
                `${textoEstado(estado)}?`
            );

            if (!confirmado) {
                return;
            }

            const respuesta = await apiRequest(
                rutaEstudiante(estudiante.rut) + '/estado',
                'POST',
                {
                    estado,
                    motivo
                }
            );

            actualizarEstudiante({
                ...estudiante,
                estado
            });

            asignarCampo(
                formulario,
                'motivo',
                ''
            );

            mostrarAviso(
                formulario,
                respuesta?.mensaje ||
                'Estado actualizado correctamente.'
            );

        } catch (error) {

            mostrarAviso(
                formulario,
                error.message,
                false
            );
        }
    });
}


function iniciarEstado() {

    const formularioBusqueda =
        document.getElementById('form-buscar-estado');

    const formularioEstado =
        document.getElementById('form-cambiar-estado');

    if (!formularioBusqueda || !formularioEstado) {
        return;
    }

    prepararBotonEnvio(formularioBusqueda);

    let estudianteCargado = null;

    const nombre =
        document.getElementById('estado-nombre');

    const estado =
        document.getElementById('estado-actual');

    function actualizarInterfaz(estudiante) {

        estudianteCargado = estudiante;

        if (nombre) {

            nombre.textContent =
                nombreCompleto(estudiante);
        }

        if (estado) {

            estado.textContent =
                textoEstado(estudiante.estado);
        }

        asignarEstado(
            formularioEstado.elements.namedItem('estado'),
            estudiante.estado
        );
    }

    formularioBusqueda.addEventListener(
        'submit',
        async evento => {

            evento.preventDefault();

            estudianteCargado = null;

            if (nombre) {
                nombre.textContent = '';
            }

            if (estado) {
                estado.textContent = '';
            }

            const rut = obtenerCampo(
                formularioBusqueda,
                'rut'
            );

            try {

                const estudiante = await apiRequest(
                    rutaEstudiante(rut)
                );

                if (!estudiante?.rut) {

                    throw new Error(
                        'Respuesta del estudiante no válida.'
                    );
                }

                actualizarInterfaz(estudiante);

                mostrarAviso(
                    formularioBusqueda,
                    'Estudiante encontrado correctamente.'
                );

            } catch (error) {

                mostrarAviso(
                    formularioBusqueda,
                    error.message,
                    false
                );
            }
        }
    );

    configurarCambioEstado(
        formularioEstado,
        () => estudianteCargado,
        actualizarInterfaz
    );
}


// ==========================================
// FICHA ACADÉMICA
// ==========================================

function mostrarDatosFicha(contenedor, datos) {

    contenedor.replaceChildren();

    const titulo = document.createElement('h2');

    titulo.textContent =
        'Información del estudiante';

    contenedor.append(titulo);

    const lista = document.createElement('dl');

    const campos = [
        ['RUT', datos.rut],

        ['Nombre completo', nombreCompleto(datos)],

        ['Correo institucional', datos.correo_institucional],

        ['Teléfono', datos.telefono],

        [
            'Fecha de nacimiento',
            formatearFecha(datos.fecha_nacimiento)
        ],

        ['Género', datos.genero],

        ['Estado', textoEstado(datos.estado)]
    ];

    campos.forEach(([etiqueta, valor]) => {

        const termino =
            document.createElement('dt');

        termino.textContent = etiqueta;

        const descripcion =
            document.createElement('dd');

        descripcion.textContent =
            valor || 'Sin información';

        lista.append(
            termino,
            descripcion
        );
    });

    contenedor.append(lista);
}


async function iniciarFicha() {

    const formulario =
        document.getElementById('form-buscar-ficha');

    const contenedor =
        document.getElementById('ficha-estudiante');

    if (!contenedor) {
        return;
    }

    prepararBotonEnvio(formulario);

    async function cargarFicha(rut) {

        contenedor.replaceChildren();

        try {

            const respuesta = await apiRequest(
                rutaEstudiante(rut) + '/ficha'
            );

            const estudiante =
                respuesta?.estudiante || respuesta;

            if (!estudiante?.rut) {

                throw new Error(
                    'La estructura de la ficha académica no es válida.'
                );
            }

            mostrarDatosFicha(
                contenedor,
                estudiante
            );

        } catch (error) {

            mostrarAviso(
                contenedor,
                error.message,
                false
            );
        }
    }

    if (esAdministrador()) {

        formulario?.addEventListener(
            'submit',
            evento => {

                evento.preventDefault();

                cargarFicha(
                    obtenerCampo(formulario, 'rut')
                );
            }
        );

        const rutURL = new URLSearchParams(
            window.location.search
        ).get('rut');

        if (rutURL) {

            asignarCampo(
                formulario,
                'rut',
                rutURL
            );

            await cargarFicha(rutURL);
        }

    } else {

        if (formulario) {
            formulario.hidden = true;
        }

        try {

            const perfil = await apiRequest(
                '/mi-perfil'
            );

            const rut = perfil?.rut;

            if (!rut) {

                throw new Error(
                    'No se pudo identificar el RUT del estudiante.'
                );
            }

            await cargarFicha(rut);

        } catch (error) {

            mostrarAviso(
                contenedor,
                error.message,
                false
            );
        }
    }
}


// ==========================================
// HISTORIAL DE ESTADOS
// VERSIÓN CORREGIDA
// ==========================================

function iniciarHistorial() {

    const formulario = document.querySelector(
        'form[aria-label="Filtro de historial del estudiante"]'
    );

    if (!formulario) {
        return;
    }

    prepararBotonEnvio(formulario);

    const panel =
        document.querySelector('.history-container') ||
        document.getElementById('historial-estudiante');

    if (!panel) {
        return;
    }


    // Evitar inicializar el formulario más de una vez.

    if (formulario.dataset.historialInicializado === 'true') {
        return;
    }

    formulario.dataset.historialInicializado = 'true';

    const boton = formulario.querySelector(
        'button[type="submit"]'
    );

    const resumen = panel.querySelector(
        '.results-heading p'
    );

    const vacio = panel.querySelector(
        '.empty-state'
    );

    let numeroConsulta = 0;


    // Eliminar todas las tablas anteriores.

    function eliminarTablas() {

        panel.querySelectorAll('.history-table-live')
            .forEach(tabla => tabla.remove());
    }


    // Consultar historial.

    formulario.addEventListener('submit', async evento => {

        evento.preventDefault();

        if (!formulario.reportValidity()) {
            return;
        }

        const consultaActual = ++numeroConsulta;

        limpiarAviso(panel);

        eliminarTablas();

        const rut = obtenerCampo(
            formulario,
            'rut'
        );

        if (vacio) {
            vacio.hidden = true;
        }

        if (boton) {
            boton.disabled = true;
        }

        if (resumen) {
            resumen.textContent =
                'Consultando historial del estudiante...';
        }

        panel.setAttribute('aria-busy', 'true');

        try {

            const eventos = await apiRequest(
                rutaEstudiante(rut) + '/historial'
            );


            // Descartar respuestas de consultas anteriores.

            if (consultaActual !== numeroConsulta) {
                return;
            }

            if (!Array.isArray(eventos)) {

                throw new Error(
                    'Respuesta del historial no válida.'
                );
            }


            // Crear tabla de resultados.

            const tabla = document.createElement('table');

            tabla.className =
                'data-table history-table-live';

            const cabecera =
                document.createElement('thead');

            const filaCabecera =
                document.createElement('tr');

            [
                'Fecha',
                'Estado anterior',
                'Estado nuevo',
                'Motivo',
                'Responsable'
            ].forEach(texto => {

                const columna =
                    document.createElement('th');

                columna.textContent = texto;

                columna.scope = 'col';

                filaCabecera.append(columna);
            });

            cabecera.append(filaCabecera);

            tabla.append(cabecera);


            // Crear cuerpo de la tabla.

            const cuerpo =
                document.createElement('tbody');

            eventos.forEach(registro => {

                const fila =
                    document.createElement('tr');


                // Fecha del cambio.

                crearCelda(
                    fila,
                    formatearFecha(registro.fecha_cambio)
                );


                // Estado anterior.

                crearCelda(
                    fila,
                    textoEstado(registro.estado_anterior)
                );


                // Estado nuevo.

                crearCelda(
                    fila,
                    textoEstado(registro.estado_nuevo)
                );


                // Motivo.

                crearCelda(
                    fila,
                    registro.motivo ||
                    'Sin motivo registrado'
                );


                // Usuario responsable.

                crearCelda(
                    fila,
                    registro.usuario_responsable ||
                    registro.nombre_usuario ||
                    registro.id_usuario ||
                    'Sin responsable registrado'
                );

                cuerpo.append(fila);
            });


            // Historial sin registros.

            if (!eventos.length) {

                mensajeTabla(
                    cuerpo,
                    'No hay cambios de estado registrados.',
                    5
                );
            }

            tabla.append(cuerpo);


            // Garantizar que solamente exista una tabla.

            eliminarTablas();

            panel.append(tabla);


            // Actualizar resumen.

            if (resumen) {

                resumen.textContent =
                    `${eventos.length} cambio(s) de estado para el RUT ${rut}.`;
            }

        } catch (error) {

            if (consultaActual !== numeroConsulta) {
                return;
            }

            eliminarTablas();

            if (resumen) {

                resumen.textContent =
                    'No fue posible consultar el historial.';
            }

            mostrarAviso(
                panel,
                error.message,
                false
            );

        } finally {

            if (consultaActual === numeroConsulta) {

                if (boton) {
                    boton.disabled = false;
                }

                panel.setAttribute('aria-busy', 'false');
            }
        }
    });
}


// ==========================================
// ESTADO DE LA BASE DE DATOS
// ==========================================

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


// ==========================================
// INICIALIZACIÓN DEL MÓDULO
// ==========================================

async function iniciarPagina() {

    const pagina = window.location.pathname
        .split('/')
        .pop();

    const configuracion =
        CONFIGURACION_PAGINAS[pagina];

    if (!configuracion) {
        return;
    }

    if (!inicializarSesion(configuracion)) {
        return;
    }

    renderSidebar(pagina);

    try {

        switch (pagina) {

            case 'registrar.html':

                iniciarRegistro();

                break;

            case 'buscar.html':

                await cargarCarreras();

                iniciarBusqueda();

                break;

            case 'modificar.html':

                iniciarModificacion();

                break;

            case 'estado.html':

                iniciarEstado();

                break;

            case 'ficha.html':

                await iniciarFicha();

                break;

            case 'historial.html':

                iniciarHistorial();

                break;
        }

    } catch (error) {

        const contenedor =
            document.querySelector('.main-content') ||
            document.querySelector('main') ||
            document.body;

        mostrarAviso(
            contenedor,
            error.message,
            false
        );
    }

    mostrarEstadoBD();
}


document.addEventListener(
    'DOMContentLoaded',
    iniciarPagina
);