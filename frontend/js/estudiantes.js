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
        roles: ['Personal']
    },

    'buscar.html': {
        permisos: ['estudiantes:ver'],
        roles: ['Personal']
    },

    'modificar.html': {
        permisos: ['estudiantes:editar'],
        roles: ['Personal']
    },

    'estado.html': {
        permisos: ['estudiantes:editar'],
        roles: ['Personal']
    },

    'ficha.html': {
        permisos: ['trayectoria:ver'],
        roles: ['Personal', 'Estudiante']
    },

    'historial.html': {
        permisos: ['estudiantes:ver'],
        roles: ['Personal']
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

        throw new Error(
            'Debes proporcionar un RUT.'
        );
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

    throw new Error(
        'Estado del estudiante no válido.'
    );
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
            !esPersonalAcademico() ||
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

                crearCelda(
                    fila,
                    estudiante.rut
                );

                const celdaNombre = crearCelda(
                    fila,
                    nombreCompleto(estudiante)
                );

                const correo =
                    document.createElement('small');

                correo.textContent =
                    estudiante.correo_institucional || '';

                celdaNombre.append(correo);

                crearCelda(
                    fila,
                    estudiante.nombre_carrera ||
                    estudiante.carrera ||
                    'No informada'
                );

                const celdaEstado =
                    document.createElement('td');

                celdaEstado.append(
                    crearEtiquetaEstado(estudiante.estado)
                );

                fila.append(celdaEstado);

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
// FUNCIONES AUXILIARES
// ==========================================

function crearPanelFicha(contenedor, titulo, descripcion = '') {

    const panel = document.createElement('section');

    panel.className = 'surface-panel academic-panel';

    const encabezado = document.createElement('div');

    encabezado.className = 'panel-title-block';

    const h2 = document.createElement('h2');

    h2.textContent = titulo;

    encabezado.append(h2);

    if (descripcion) {

        const parrafo = document.createElement('p');

        parrafo.textContent = descripcion;

        encabezado.append(parrafo);
    }

    panel.append(encabezado);

    contenedor.append(panel);

    return panel;
}


function crearParrafoFicha(contenedor, mensaje) {

    const parrafo = document.createElement('p');

    parrafo.className = 'panel-paragraph';

    parrafo.textContent = mensaje;

    contenedor.append(parrafo);

    return parrafo;
}


function crearCamposFicha(contenedor, campos) {

    const grupo = document.createElement('div');

    grupo.className = 'form-grid cols-2';

    campos.forEach(([etiqueta, valor]) => {

        const campo = document.createElement('div');

        campo.className = 'field';

        const titulo = document.createElement('strong');

        titulo.textContent = etiqueta;

        const contenido = document.createElement('p');

        contenido.textContent =
            valor === null ||
            valor === undefined ||
            valor === ''
                ? 'Sin información'
                : String(valor);

        campo.append(
            titulo,
            contenido
        );

        grupo.append(campo);
    });

    contenedor.append(grupo);

    return grupo;
}


function crearTablaFicha(
    contenedor,
    columnas,
    filas,
    mensajeVacio = 'No existen registros disponibles.'
) {

    const envoltorio = document.createElement('div');

    envoltorio.className = 'table-scroll';

    const tabla = document.createElement('table');

    tabla.className = 'data-table';

    const cabecera = document.createElement('thead');

    const filaCabecera = document.createElement('tr');

    columnas.forEach(nombre => {

        const columna = document.createElement('th');

        columna.scope = 'col';

        columna.textContent = nombre;

        filaCabecera.append(columna);
    });

    cabecera.append(filaCabecera);

    const cuerpo = document.createElement('tbody');

    filas.forEach(valores => {

        const fila = document.createElement('tr');

        valores.forEach(valor => {

            crearCelda(
                fila,
                valor
            );
        });

        cuerpo.append(fila);
    });

    if (!filas.length) {

        mensajeTabla(
            cuerpo,
            mensajeVacio,
            columnas.length
        );
    }

    tabla.append(
        cabecera,
        cuerpo
    );

    envoltorio.append(tabla);

    contenedor.append(envoltorio);

    return tabla;
}


function numeroValido(valor) {

    if (
        valor === null ||
        valor === undefined ||
        valor === ''
    ) {
        return null;
    }

    const numero = Number(valor);

    return Number.isFinite(numero)
        ? numero
        : null;
}


function formatearNumero(valor, decimales = 1) {

    const numero = numeroValido(valor);

    if (numero === null) {
        return 'Sin información';
    }

    return numero.toLocaleString('es-CL', {

        minimumFractionDigits: decimales,

        maximumFractionDigits: decimales
    });
}


function resultadoAcademico(inscripcion) {

    return inscripcion.resultado_academico ||
        'Pendiente';
}


function calcularPromedioPonderado(calificaciones) {

    let sumaPonderada = 0;

    let ponderacionRegistrada = 0;

    let cantidadCalificaciones = 0;

    calificaciones.forEach(registro => {

        const nota = numeroValido(
            registro.calificacion
        );

        const ponderacion = numeroValido(
            registro.ponderacion
        );

        if (
            nota === null ||
            ponderacion === null ||
            nota < 1 ||
            nota > 7 ||
            ponderacion < 0 ||
            ponderacion > 100
        ) {
            return;
        }

        sumaPonderada += nota * ponderacion;

        ponderacionRegistrada += ponderacion;

        cantidadCalificaciones++;
    });

    const promedio =
        ponderacionRegistrada > 0
            ? sumaPonderada / ponderacionRegistrada
            : null;

    return {

        promedio,

        ponderacionRegistrada,

        cantidadCalificaciones,

        completo:
            Math.abs(ponderacionRegistrada - 100) < 0.001
    };
}


// ==========================================
// FICHA: INFORMACIÓN INSTITUCIONAL
// ==========================================

function mostrarDatosFicha(contenedor, datos) {

    const panel = crearPanelFicha(
        contenedor,
        'Información del estudiante',
        'Datos personales e institucionales disponibles.'
    );

    crearCamposFicha(panel, [

        ['RUT', datos.rut],

        ['Nombre completo', nombreCompleto(datos)],

        [
            'Correo institucional',
            datos.correo_institucional
        ],

        [
            'Estado institucional',
            textoEstado(datos.estado)
        ]
    ]);
}


// ==========================================
// FICHA: TRAYECTORIA ACADÉMICA
// ==========================================

function mostrarTrayectoriaFicha(contenedor, ficha) {

    const panel = crearPanelFicha(
        contenedor,
        'Trayectoria académica',
        'Carrera y malla curricular asociadas al estudiante.'
    );

    if (!ficha.id_malla) {

        crearParrafoFicha(
            panel,
            'El estudiante no posee una trayectoria académica asociada.'
        );

        return;
    }

    crearCamposFicha(panel, [

        [
            'Facultad',
            ficha.nombre_facultad
        ],

        [
            'Carrera',
            ficha.nombre_carrera
        ],

        [
            'Malla curricular',
            ficha.nombre_malla
        ],

        [
            'Fecha de ingreso',
            formatearFecha(ficha.fecha_ingreso)
        ],

        [
            'Estado de la trayectoria',
            ficha.estado_trayectoria
        ]
    ]);
}


// ==========================================
// FICHA: INDICADORES ACADÉMICOS
// ==========================================

function mostrarIndicadoresFicha(
    contenedor,
    inscripciones
) {

    const panel = crearPanelFicha(
        contenedor,
        'Indicadores académicos',
        'Resumen de los resultados registrados en las inscripciones.'
    );

    const aprobadas = inscripciones.filter(
        registro =>
            registro.resultado_academico === 'Aprobado'
    ).length;

    const reprobadas = inscripciones.filter(
        registro =>
            registro.resultado_academico === 'Reprobado'
    ).length;

    const retiradas = inscripciones.filter(
        registro =>
            registro.resultado_academico === 'Retirado'
    ).length;

    const pendientes = inscripciones.filter(
        registro =>
            !registro.resultado_academico
    ).length;

    const finalizadas = aprobadas + reprobadas;

    const tasaAprobacion = finalizadas > 0
        ? (aprobadas / finalizadas) * 100
        : null;

    crearCamposFicha(panel, [

        [
            'Inscripciones totales',
            inscripciones.length
        ],

        [
            'Inscripciones aprobadas',
            aprobadas
        ],

        [
            'Inscripciones reprobadas',
            reprobadas
        ],

        [
            'Inscripciones retiradas',
            retiradas
        ],

        [
            'Sin resultado final',
            pendientes
        ],

        [
            'Tasa de aprobación',
            tasaAprobacion === null
                ? 'No disponible'
                : formatearNumero(tasaAprobacion) + '%'
        ]
    ]);

    crearParrafoFicha(
        panel,
        'La tasa de aprobación considera únicamente las inscripciones aprobadas y reprobadas.'
    );
}


// ==========================================
// FICHA: AVANCE CURRICULAR
// ==========================================

function mostrarAvanceCurricular(
    contenedor,
    ramos,
    inscripciones
) {

    const panel = crearPanelFicha(
        contenedor,
        'Avance curricular',
        'Progreso respecto de las asignaturas de la malla asociada.'
    );

    if (!ramos.length) {

        crearParrafoFicha(
            panel,
            'No existe una malla curricular con asignaturas registradas.'
        );

        return;
    }

    // Evitar contabilizar dos veces una asignatura.

    const asignaturasMalla = new Map();

    ramos.forEach(ramo => {

        const codigo = String(ramo.id_asignatura);

        if (!asignaturasMalla.has(codigo)) {

            asignaturasMalla.set(
                codigo,
                ramo
            );
        }
    });

    const asignaturasAprobadas = new Set();

    inscripciones.forEach(inscripcion => {

        if (
            inscripcion.resultado_academico === 'Aprobado'
        ) {

            asignaturasAprobadas.add(
                String(inscripcion.id_asignatura)
            );
        }
    });

    let creditosTotales = 0;

    let creditosAprobados = 0;

    let ramosAprobados = 0;

    let creditosValidos = true;

    asignaturasMalla.forEach((ramo, codigo) => {

        const creditos = numeroValido(ramo.creditos);

        if (creditos === null || creditos < 0) {

            creditosValidos = false;

        } else {

            creditosTotales += creditos;
        }

        if (asignaturasAprobadas.has(codigo)) {

            ramosAprobados++;

            if (creditos !== null && creditos >= 0) {

                creditosAprobados += creditos;
            }
        }
    });

    const porcentaje =
        creditosValidos && creditosTotales > 0
            ? (creditosAprobados / creditosTotales) * 100
            : null;

    crearCamposFicha(panel, [

        [
            'Asignaturas de la malla',
            asignaturasMalla.size
        ],

        [
            'Asignaturas aprobadas de la malla',
            ramosAprobados
        ],

        [
            'Créditos totales registrados',
            creditosValidos
                ? creditosTotales
                : 'No disponible'
        ],

        [
            'Créditos aprobados',
            creditosValidos
                ? creditosAprobados
                : 'No disponible'
        ],

        [
            'Créditos pendientes',
            creditosValidos
                ? creditosTotales - creditosAprobados
                : 'No disponible'
        ],

        [
            'Avance curricular',
            porcentaje === null
                ? 'No disponible'
                : formatearNumero(porcentaje) + '%'
        ]
    ]);

    if (porcentaje !== null) {

        const progreso = document.createElement('progress');

        progreso.max = 100;

        progreso.value = porcentaje;

        progreso.style.width = '100%';

        progreso.setAttribute(
            'aria-label',
            'Porcentaje de avance curricular'
        );

        panel.append(progreso);
    }

    crearParrafoFicha(
        panel,
        'El avance considera los créditos de las asignaturas aprobadas que pertenecen a la malla registrada, sin duplicar asignaturas.'
    );
}


// ==========================================
// FICHA: MALLA CURRICULAR
// ==========================================

function mostrarMallaFicha(
    contenedor,
    ramos,
    inscripciones
) {

    const panel = crearPanelFicha(
        contenedor,
        'Malla curricular',
        'Asignaturas pertenecientes al plan de estudios.'
    );

    const aprobadas = new Set();

    inscripciones.forEach(inscripcion => {

        if (
            inscripcion.resultado_academico === 'Aprobado'
        ) {

            aprobadas.add(
                String(inscripcion.id_asignatura)
            );
        }
    });

    const ramosOrdenados = [...ramos].sort(
        (a, b) =>
            Number(a.numero_semestre) -
            Number(b.numero_semestre)
    );

    const filas = ramosOrdenados.map(ramo => [

        ramo.numero_semestre,

        ramo.id_asignatura,

        ramo.nombre,

        ramo.tipo_ramo,

        ramo.creditos,

        aprobadas.has(String(ramo.id_asignatura))
            ? 'Aprobado'
            : 'No aprobado aún'
    ]);

    crearTablaFicha(

        panel,

        [
            'Semestre',
            'Código',
            'Asignatura',
            'Tipo',
            'Créditos',
            'Resultado'
        ],

        filas,

        'No existen asignaturas asociadas a una malla curricular.'
    );
}


// ==========================================
// FICHA: INSCRIPCIONES ACADÉMICAS
// ==========================================

function mostrarInscripcionesFicha(
    contenedor,
    inscripciones
) {

    const panel = crearPanelFicha(
        contenedor,
        'Inscripciones académicas',
        'Historial de asignaturas inscritas por el estudiante.'
    );

    const filas = inscripciones.map(inscripcion => [

        inscripcion.id_asignatura,

        inscripcion.nombre_asignatura,

        inscripcion.id_curso,

        formatearFecha(
            inscripcion.fecha_inscripcion
        ),

        inscripcion.intentos_previos ?? 0,

        resultadoAcademico(inscripcion)
    ]);

    crearTablaFicha(

        panel,

        [
            'Código',
            'Asignatura',
            'Curso',
            'Fecha de inscripción',
            'Intentos previos',
            'Resultado'
        ],

        filas,

        'El estudiante no posee inscripciones académicas.'
    );
}


// ==========================================
// FICHA: CALIFICACIONES
// ==========================================

function mostrarCalificacionesFicha(
    contenedor,
    inscripciones,
    calificaciones
) {

    const panel = crearPanelFicha(
        contenedor,
        'Calificaciones',
        'Evaluaciones y rendimiento agrupados por inscripción académica.'
    );

    if (!inscripciones.length) {

        crearParrafoFicha(
            panel,
            'No existen inscripciones académicas disponibles.'
        );

        return;
    }

    // Agrupar calificaciones por inscripción.

    const calificacionesAgrupadas = new Map();

    calificaciones.forEach(registro => {

        const id = String(registro.id_inscripcion);

        if (!calificacionesAgrupadas.has(id)) {

            calificacionesAgrupadas.set(
                id,
                []
            );
        }

        calificacionesAgrupadas
            .get(id)
            .push(registro);
    });

    inscripciones.forEach(inscripcion => {

        const id = String(inscripcion.id_inscripcion);

        const registros =
            calificacionesAgrupadas.get(id) || [];

        const bloque = document.createElement('section');

        bloque.className = 'surface-panel academic-panel';

        const titulo = document.createElement('h3');

        titulo.textContent =
            inscripcion.nombre_asignatura ||
            inscripcion.id_asignatura ||
            'Asignatura';

        bloque.append(titulo);

        crearParrafoFicha(

            bloque,

            `Curso: ${inscripcion.id_curso} | ` +
            `Inscripción: ${id} | ` +
            `Resultado: ${resultadoAcademico(inscripcion)}`
        );

        if (!registros.length) {

            crearParrafoFicha(
                bloque,
                'No existen calificaciones registradas para esta inscripción.'
            );

            panel.append(bloque);

            return;
        }

        const filas = registros.map(registro => [

            registro.nombre_evaluacion,

            numeroValido(registro.calificacion) === null
                ? 'Pendiente'
                : formatearNumero(
                    registro.calificacion,
                    2
                ),

            numeroValido(registro.ponderacion) === null
                ? 'Sin información'
                : formatearNumero(
                    registro.ponderacion,
                    2
                ) + '%',

            registro.dia_entrega ?? 'Sin información',

            registro.calificacion_transferida === true
                ? 'Sí'
                : 'No'
        ]);

        crearTablaFicha(

            bloque,

            [
                'Evaluación',
                'Calificación',
                'Ponderación',
                'Día de entrega',
                'Transferida'
            ],

            filas
        );

        const calculo =
            calcularPromedioPonderado(registros);

        const resultadoFinalizado =
            inscripcion.resultado_academico === 'Aprobado' ||
            inscripcion.resultado_academico === 'Reprobado';

        const promedioFinal =
            calculo.completo &&
            resultadoFinalizado;

        crearCamposFicha(bloque, [

            [
                'Evaluaciones con calificación',
                calculo.cantidadCalificaciones
            ],

            [
                'Ponderación con calificación',
                formatearNumero(
                    calculo.ponderacionRegistrada,
                    2
                ) + '%'
            ],

            [
                promedioFinal
                    ? 'Promedio final calculado'
                    : 'Promedio parcial',

                calculo.promedio === null
                    ? 'No disponible'
                    : formatearNumero(
                        calculo.promedio,
                        1
                    )
            ],

            [
                'Resultado académico oficial',
                resultadoAcademico(inscripcion)
            ]
        ]);

        if (!promedioFinal) {

            crearParrafoFicha(
                bloque,
                'El promedio mostrado es informativo y no determina el resultado académico oficial.'
            );
        }

        panel.append(bloque);
    });
}


// ==========================================
// FICHA: CONSULTA DE INFORMACIÓN
// ==========================================

async function iniciarFicha() {

    const formulario =
        document.getElementById('form-buscar-ficha');

    const panelBusqueda =
        document.getElementById('panel-buscar-ficha');

    const contenedor =
        document.getElementById('ficha-estudiante');

    if (!contenedor) {
        return;
    }

    prepararBotonEnvio(formulario);

    const boton = formulario?.querySelector(
        'button[type="submit"]'
    );

    let numeroConsulta = 0;


    // ======================================
    // CARGAR FICHA ACADÉMICA
    // ======================================

    async function cargarFicha(rut) {

        const consultaActual = ++numeroConsulta;

        contenedor.replaceChildren();

        contenedor.setAttribute(
            'aria-busy',
            'true'
        );

        if (boton) {
            boton.disabled = true;
        }

        const panelCarga = crearPanelFicha(
            contenedor,
            'Consultando ficha académica',
            'Recuperando información desde PostgreSQL.'
        );

        crearParrafoFicha(
            panelCarga,
            'Espera mientras se completa la consulta.'
        );

        try {

            const ruta = rutaEstudiante(rut);

            // Obtener primero la ficha autorizada.

            const respuesta = await apiRequest(
                ruta + '/ficha'
            );

            if (consultaActual !== numeroConsulta) {
                return;
            }

            const ficha =
                respuesta?.estudiante || respuesta;

            if (!ficha?.rut) {

                throw new Error(
                    'La estructura de la ficha académica no es válida.'
                );
            }

            const parametros = new URLSearchParams({

                rut_estudiante: ficha.rut
            });

            // Consultar información académica.
            // Los errores no se confunden con listas vacías.

            const consultaInscripciones =
                tienePermiso('inscripciones:ver')

                    ? apiRequest(
                        '/inscripciones?' +
                        parametros.toString()
                    )

                    : Promise.reject(
                        new Error(
                            'No tienes permiso para consultar inscripciones.'
                        )
                    );

            const consultaCalificaciones =
                tienePermiso('calificaciones:ver')

                    ? apiRequest(
                        '/calificaciones?' +
                        parametros.toString()
                    )

                    : Promise.reject(
                        new Error(
                            'No tienes permiso para consultar calificaciones.'
                        )
                    );

            const [
                respuestaInscripciones,
                respuestaCalificaciones
            ] = await Promise.allSettled([

                consultaInscripciones,

                consultaCalificaciones
            ]);

            if (consultaActual !== numeroConsulta) {
                return;
            }

            const ramos = Array.isArray(ficha.ramos_malla)

                ? ficha.ramos_malla

                : null;

            const inscripcionesValidas =
                respuestaInscripciones.status === 'fulfilled' &&
                Array.isArray(respuestaInscripciones.value);

            const calificacionesValidas =
                respuestaCalificaciones.status === 'fulfilled' &&
                Array.isArray(respuestaCalificaciones.value);

            const inscripciones = inscripcionesValidas

                ? respuestaInscripciones.value

                : null;

            const calificaciones = calificacionesValidas

                ? respuestaCalificaciones.value

                : null;


            // ==================================
            // GENERAR INTERFAZ
            // ==================================

            const contenido = document.createDocumentFragment();

            mostrarDatosFicha(
                contenido,
                ficha
            );

            mostrarTrayectoriaFicha(
                contenido,
                ficha
            );

            if (inscripcionesValidas) {

                mostrarIndicadoresFicha(
                    contenido,
                    inscripciones
                );

                if (ramos !== null) {

                    mostrarAvanceCurricular(
                        contenido,
                        ramos,
                        inscripciones
                    );

                    mostrarMallaFicha(
                        contenido,
                        ramos,
                        inscripciones
                    );

                } else {

                    const panelMalla = crearPanelFicha(
                        contenido,
                        'Malla y avance curricular'
                    );

                    mostrarAviso(
                        panelMalla,
                        'La API no devolvió una lista válida de asignaturas de la malla.',
                        false
                    );
                }

                mostrarInscripcionesFicha(
                    contenido,
                    inscripciones
                );

            } else {

                const panelInscripciones = crearPanelFicha(
                    contenido,
                    'Información de inscripciones no disponible'
                );

                mostrarAviso(

                    panelInscripciones,

                    respuestaInscripciones.reason?.message ||
                    'No fue posible recuperar las inscripciones académicas.',

                    false
                );

                if (ramos !== null) {

                    const panelMalla = crearPanelFicha(
                        contenido,
                        'Malla curricular',
                        'El estado de aprobación no está disponible.'
                    );

                    crearTablaFicha(

                        panelMalla,

                        [
                            'Semestre',
                            'Código',
                            'Asignatura',
                            'Tipo',
                            'Créditos'
                        ],

                        ramos.map(ramo => [

                            ramo.numero_semestre,

                            ramo.id_asignatura,

                            ramo.nombre,

                            ramo.tipo_ramo,

                            ramo.creditos
                        ])
                    );
                }
            }

            if (
                inscripcionesValidas &&
                calificacionesValidas
            ) {

                mostrarCalificacionesFicha(

                    contenido,

                    inscripciones,

                    calificaciones
                );

            } else {

                const panelCalificaciones = crearPanelFicha(
                    contenido,
                    'Calificaciones no disponibles'
                );

                mostrarAviso(

                    panelCalificaciones,

                    respuestaCalificaciones.reason?.message ||
                    'No fue posible recuperar o asociar las calificaciones académicas.',

                    false
                );
            }

            contenedor.replaceChildren(contenido);

        } catch (error) {

            if (consultaActual !== numeroConsulta) {
                return;
            }

            contenedor.replaceChildren();

            const panelError = crearPanelFicha(
                contenedor,
                'No fue posible consultar la ficha'
            );

            mostrarAviso(
                panelError,
                error.message,
                false
            );

        } finally {

            if (consultaActual === numeroConsulta) {

                contenedor.setAttribute(
                    'aria-busy',
                    'false'
                );

                if (boton) {
                    boton.disabled = false;
                }
            }
        }
    }


    // ======================================
    // ACCESO COMO ADMINISTRADOR
    // ======================================

    if (esPersonalAcademico()) {

        formulario?.addEventListener(
            'submit',
            evento => {

                evento.preventDefault();

                if (!formulario.reportValidity()) {
                    return;
                }

                cargarFicha(
                    obtenerCampo(
                        formulario,
                        'rut'
                    )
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

        return;
    }


    // ======================================
    // ACCESO COMO ESTUDIANTE
    // ======================================

    if (panelBusqueda) {
        panelBusqueda.hidden = true;
    }

    if (formulario) {
        formulario.hidden = true;
    }

    try {

        // No se utiliza el RUT recibido en la URL.
        // Se consulta la identidad autenticada.

        const perfil = await apiRequest(
            '/mi-perfil'
        );

        const rut = perfil?.rut;

        if (!rut) {

            throw new Error(
                'No se pudo identificar el RUT del estudiante autenticado.'
            );
        }

        await cargarFicha(rut);

    } catch (error) {

        contenedor.replaceChildren();

        const panelError = crearPanelFicha(
            contenedor,
            'No fue posible cargar tu ficha académica'
        );

        mostrarAviso(
            panelError,
            error.message,
            false
        );
    }
}


// ==========================================
// HISTORIAL DE ESTADOS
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

    function eliminarTablas() {

        panel.querySelectorAll('.history-table-live')
            .forEach(tabla => tabla.remove());
    }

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

        panel.setAttribute(
            'aria-busy',
            'true'
        );

        try {

            const eventos = await apiRequest(
                rutaEstudiante(rut) + '/historial'
            );

            if (consultaActual !== numeroConsulta) {
                return;
            }

            if (!Array.isArray(eventos)) {

                throw new Error(
                    'Respuesta del historial no válida.'
                );
            }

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

            const cuerpo =
                document.createElement('tbody');

            eventos.forEach(registro => {

                const fila =
                    document.createElement('tr');

                crearCelda(
                    fila,
                    formatearFecha(registro.fecha_cambio)
                );

                crearCelda(
                    fila,
                    textoEstado(registro.estado_anterior)
                );

                crearCelda(
                    fila,
                    textoEstado(registro.estado_nuevo)
                );

                crearCelda(
                    fila,
                    registro.motivo ||
                    'Sin motivo registrado'
                );

                crearCelda(
                    fila,
                    registro.usuario_responsable ||
                    registro.nombre_usuario ||
                    registro.id_usuario ||
                    'Sin responsable registrado'
                );

                cuerpo.append(fila);
            });

            if (!eventos.length) {

                mensajeTabla(
                    cuerpo,
                    'No hay cambios de estado registrados.',
                    5
                );
            }

            tabla.append(cuerpo);

            eliminarTablas();

            panel.append(tabla);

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

                panel.setAttribute(
                    'aria-busy',
                    'false'
                );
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