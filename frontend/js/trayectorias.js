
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
// 1. CONFIGURACIÓN
// ==========================================

const ESTADOS_ABIERTOS = [
    'Activo',
    'Suspendido'
];

const ESTADOS_CERRADOS = [
    'Retirado',
    'Egresado',
    'Transferido'
];

const ESTADOS_TRAYECTORIA = [
    ...ESTADOS_ABIERTOS,
    ...ESTADOS_CERRADOS
];

const $ = id => document.getElementById(id);


// ==========================================
// 2. ESTADO DEL MÓDULO
// ==========================================

let estudiantes = [];
let carreras = [];
let mallas = [];

let estudianteSeleccionado = null;
let trayectoriaActual = null;
let historial = [];

let operacionEnCurso = false;
let catalogosDisponibles = false;
let informacionDisponible = false;


// ==========================================
// 3. FUNCIONES AUXILIARES
// ==========================================

function texto(valor) {
    return String(valor ?? '').trim();
}

function normalizar(valor) {

    return texto(valor)
        .normalize('NFD')
        .replace(/[\u0300-\u036f]/g, '')
        .toLowerCase();

}

function identificador(valor) {

    const id = texto(valor);

    if (!/^[1-9]\d*$/.test(id)) {
        throw new Error('Identificador inválido.');
    }

    return id;

}

function validarTexto(valor, campo) {

    const resultado = texto(valor);

    if (!resultado) {
        throw new Error(`Campo inválido: ${campo}.`);
    }

    return resultado;

}

function validarBooleano(valor) {

    if (valor === true || valor === 'true') {
        return true;
    }

    if (valor === false || valor === 'false') {
        return false;
    }

    throw new Error('Estado booleano inválido.');

}

function validarArreglo(datos, nombre) {

    if (!Array.isArray(datos)) {

        throw new Error(
            `Respuesta inválida del servidor: ${nombre}.`
        );

    }

    return datos;

}

function validarFecha(valor) {

    const fecha = texto(valor);

    if (!/^\d{4}-\d{2}-\d{2}$/.test(fecha)) {
        throw new Error('La fecha ingresada no es válida.');
    }

    const objeto = new Date(`${fecha}T00:00:00Z`);

    if (
        Number.isNaN(objeto.getTime()) ||
        objeto.toISOString().slice(0, 10) !== fecha
    ) {
        throw new Error('La fecha ingresada no existe.');
    }

    return fecha;

}

function fechaActual() {

    const fecha = new Date();

    const anio = fecha.getFullYear();

    const mes = String(
        fecha.getMonth() + 1
    ).padStart(2, '0');

    const dia = String(
        fecha.getDate()
    ).padStart(2, '0');

    return `${anio}-${mes}-${dia}`;

}

function mostrarFecha(valor) {

    if (!valor) {
        return '—';
    }

    const partes = texto(valor).split('-');

    if (partes.length !== 3) {
        return texto(valor);
    }

    return `${partes[2]}/${partes[1]}/${partes[0]}`;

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

function mostrarMensaje(mensaje, error = false) {

    const elemento = $('tra-mensaje');

    elemento.textContent = mensaje;

    elemento.className = error
        ? 'mensaje-api mensaje-error'
        : 'mensaje-api';

    elemento.hidden = false;

}

function limpiarMensaje() {

    $('tra-mensaje').textContent = '';
    $('tra-mensaje').hidden = true;

}

function mensajeError(error) {

    return error instanceof Error
        ? error.message
        : 'Ocurrió un error inesperado.';

}

function filaVacia(tabla, columnas, mensaje) {

    tabla.replaceChildren();

    const fila = document.createElement('tr');
    const celda = document.createElement('td');

    celda.colSpan = columnas;
    celda.textContent = mensaje;

    fila.append(celda);
    tabla.append(fila);

}

function agregarCelda(fila, valor) {

    const celda = document.createElement('td');

    celda.textContent = texto(valor) || '—';

    fila.append(celda);

    return celda;

}

function cargarOpciones(
    selector,
    opciones,
    placeholder
) {

    selector.replaceChildren(
        new Option(placeholder, '')
    );

    opciones.forEach(opcion => {

        selector.add(
            new Option(
                opcion.nombre,
                opcion.valor
            )
        );

    });

}

function puedeGestionar() {

    return (
        esPersonalAcademico() &&
        tienePermiso('trayectoria:gestionar')
    );

}

function trayectoriaAbierta() {

    return (
        trayectoriaActual !== null &&
        ESTADOS_ABIERTOS.includes(
            trayectoriaActual.estado
        )
    );

}

function puedeRegistrar() {

    return (
        puedeGestionar() &&
        informacionDisponible &&
        catalogosDisponibles &&
        estudianteSeleccionado !== null &&
        estudianteSeleccionado.estado === true &&
        !trayectoriaAbierta()
    );

}

function puedeCambiarEstado() {

    return (
        puedeGestionar() &&
        informacionDisponible &&
        estudianteSeleccionado !== null &&
        trayectoriaAbierta()
    );

}


// ==========================================
// 4. VALIDACIÓN DE RESPUESTAS
// ==========================================

function validarEstudiante(datos) {

    if (!datos || typeof datos !== 'object') {
        throw new Error('Estudiante inválido.');
    }

    return {

        rut: validarTexto(datos.rut, 'RUT'),

        nombres: validarTexto(
            datos.nombres,
            'nombres'
        ),

        apellido_paterno: validarTexto(
            datos.apellido_paterno,
            'apellido paterno'
        ),

        apellido_materno: texto(
            datos.apellido_materno
        ),

        correo_institucional: validarTexto(
            datos.correo_institucional,
            'correo institucional'
        ),

        estado: validarBooleano(datos.estado)

    };

}

function validarCarrera(datos) {

    return {

        id_carrera: identificador(
            datos.id_carrera
        ),

        nombre: validarTexto(
            datos.nombre,
            'nombre de carrera'
        ),

        estado: validarBooleano(datos.estado)

    };

}

function validarMalla(datos) {

    const semestres = Number(
        datos.cantidad_semestres
    );

    if (
        !Number.isInteger(semestres) ||
        semestres < 1
    ) {
        throw new Error(
            'Cantidad de semestres inválida.'
        );
    }

    return {

        id_malla: identificador(datos.id_malla),

        id_carrera: identificador(
            datos.id_carrera
        ),

        nombre: validarTexto(
            datos.nombre,
            'nombre de malla'
        ),

        cantidad_semestres: semestres,

        estado: validarBooleano(datos.estado)

    };

}

function validarTrayectoria(datos, rut) {

    if (!datos || typeof datos !== 'object') {
        throw new Error('Trayectoria inválida.');
    }

    const estado = validarTexto(
        datos.estado,
        'estado de trayectoria'
    );

    if (!ESTADOS_TRAYECTORIA.includes(estado)) {
        throw new Error(
            'Estado de trayectoria desconocido.'
        );
    }

    const rutEstudiante = validarTexto(
        datos.rut_estudiante,
        'RUT del estudiante'
    );

    if (rutEstudiante !== rut) {
        throw new Error(
            'La trayectoria pertenece a otro estudiante.'
        );
    }

    const ingreso = validarFecha(
        datos.fecha_ingreso
    );

    const termino = datos.fecha_termino == null
        ? null
        : validarFecha(datos.fecha_termino);

    if (
        ESTADOS_ABIERTOS.includes(estado) &&
        termino !== null
    ) {
        throw new Error(
            'Una trayectoria abierta no debe tener fecha de término.'
        );
    }

    if (
        ESTADOS_CERRADOS.includes(estado) &&
        termino === null
    ) {
        throw new Error(
            'Una trayectoria cerrada requiere fecha de término.'
        );
    }

    if (termino && termino < ingreso) {
        throw new Error(
            'Las fechas de trayectoria son inconsistentes.'
        );
    }

    return {

        id_estudiante_malla: identificador(
            datos.id_estudiante_malla
        ),

        rut_estudiante: rutEstudiante,

        id_malla: identificador(datos.id_malla),

        id_carrera: identificador(
            datos.id_carrera
        ),

        nombre_malla: validarTexto(
            datos.nombre_malla,
            'nombre de malla'
        ),

        nombre_carrera: validarTexto(
            datos.nombre_carrera,
            'nombre de carrera'
        ),

        fecha_ingreso: ingreso,

        fecha_termino: termino,

        estado

    };

}

function validarIdentificadoresUnicos(
    lista,
    campo
) {

    const ids = new Set();

    lista.forEach(elemento => {

        const id = elemento[campo];

        if (ids.has(id)) {

            throw new Error(
                `Registro duplicado: ${campo} ${id}.`
            );

        }

        ids.add(id);

    });

}


// ==========================================
// 5. CONTROL DE OPERACIONES
// ==========================================

function actualizarControles() {

    const ocupado = operacionEnCurso;

    $('tra-buscar').disabled = ocupado;
    $('tra-limpiar').disabled = ocupado;

    $('tra-buscar-rut').disabled = ocupado;
    $('tra-buscar-nombre').disabled = ocupado;

    $('tra-actualizar').disabled =
        ocupado || !estudianteSeleccionado;

    document
        .querySelectorAll('[data-seleccionar-estudiante]')
        .forEach(boton => {
            boton.disabled = ocupado;
        });

    const registroPermitido = puedeRegistrar();

    $('tra-carrera').disabled =
        ocupado || !registroPermitido;

    $('tra-malla').disabled =
        ocupado ||
        !registroPermitido ||
        !$('tra-carrera').value ||
        $('tra-malla').options.length <= 1;

    $('tra-fecha-ingreso').disabled =
        ocupado || !registroPermitido;

    $('tra-nuevo').disabled =
        ocupado || !registroPermitido;

    $('tra-guardar').disabled =
        ocupado ||
        !registroPermitido ||
        !$('tra-carrera').value ||
        !$('tra-malla').value ||
        !$('tra-fecha-ingreso').value;

    const estadoPermitido = puedeCambiarEstado();

    $('tra-estado-nuevo').disabled =
        ocupado || !estadoPermitido;

    const nuevoEstado = $('tra-estado-nuevo').value;

    const requiereTermino =
        ESTADOS_CERRADOS.includes(nuevoEstado);

    $('tra-fecha-termino').disabled =
        ocupado ||
        !estadoPermitido ||
        !requiereTermino;

    $('tra-fecha-termino').required =
        estadoPermitido && requiereTermino;

    $('tra-guardar-estado').disabled =
        ocupado ||
        !estadoPermitido ||
        !nuevoEstado ||
        (
            requiereTermino &&
            !$('tra-fecha-termino').value
        );

}

async function ejecutarOperacion(funcion) {

    if (operacionEnCurso) {
        return;
    }

    operacionEnCurso = true;

    limpiarMensaje();
    actualizarControles();

    try {

        await funcion();

    } catch (error) {

        mostrarMensaje(
            mensajeError(error),
            true
        );

    } finally {

        operacionEnCurso = false;
        actualizarControles();

    }

}


// ==========================================
// 6. LIMPIEZA DE INFORMACIÓN
// ==========================================

function limpiarRegistro() {

    $('tra-form-registro').reset();

    $('tra-fecha-ingreso').value = fechaActual();

    $('tra-semestres').value = '';

    cargarOpciones(
        $('tra-malla'),
        [],
        'Seleccionar primero una carrera'
    );

}

function limpiarEstado() {

    $('tra-form-estado').reset();

    $('tra-fecha-termino').value = '';

    $('tra-fecha-termino').required = false;

    $('tra-fecha-termino').removeAttribute('min');

}

function limpiarEstudianteSeleccionado() {

    estudianteSeleccionado = null;
    trayectoriaActual = null;
    historial = [];

    informacionDisponible = false;

    const campos = [

        'tra-rut',
        'tra-nombre',
        'tra-correo',
        'tra-estado-estudiante',
        'tra-id',
        'tra-carrera-actual',
        'tra-malla-actual',
        'tra-estado-actual',
        'tra-ingreso-actual',
        'tra-termino-actual'

    ];

    campos.forEach(id => {
        $(id).value = '';
    });

    const paneles = [

        'tra-panel-estudiante',
        'tra-panel-actual',
        'tra-panel-registro',
        'tra-panel-estado',
        'tra-panel-historial'

    ];

    paneles.forEach(id => {
        $(id).hidden = true;
    });

    $('tra-enlace-ficha').hidden = true;

    $('tra-enlace-ficha').href = '/ficha.html';

    $('tra-filtro').value = '';
    $('tra-filtro-estado').value = '';

    $('tra-total-historial').textContent =
        'Sin trayectorias registradas.';

    filaVacia(
        $('tra-lista-historial'),
        6,
        'Sin trayectorias registradas.'
    );

    limpiarRegistro();
    limpiarEstado();

    actualizarControles();

}

function limpiarBusqueda() {

    estudiantes = [];

    $('tra-form-busqueda').reset();

    $('tra-resultados').textContent =
        'Realiza una búsqueda para consultar estudiantes.';

    filaVacia(
        $('tra-lista-estudiantes'),
        5,
        'Sin resultados de búsqueda.'
    );

    limpiarEstudianteSeleccionado();
    limpiarMensaje();

}


// ==========================================
// 7. CARGA DE CATÁLOGOS
// ==========================================

async function cargarCatalogos() {

    catalogosDisponibles = false;

    carreras = [];
    mallas = [];

    try {

        const [
            respuestaCarreras,
            respuestaMallas
        ] = await Promise.all([

            apiRequest('/carreras'),
            apiRequest('/mallas')

        ]);

        const nuevasCarreras = validarArreglo(
            respuestaCarreras,
            'carreras'
        ).map(validarCarrera);

        const nuevasMallas = validarArreglo(
            respuestaMallas,
            'mallas'
        ).map(validarMalla);

        validarIdentificadoresUnicos(
            nuevasCarreras,
            'id_carrera'
        );

        validarIdentificadoresUnicos(
            nuevasMallas,
            'id_malla'
        );

        nuevasMallas.forEach(malla => {

            const existe = nuevasCarreras.some(
                carrera =>
                    carrera.id_carrera ===
                    malla.id_carrera
            );

            if (!existe) {
                throw new Error(
                    'Una malla tiene una carrera desconocida.'
                );
            }

        });

        carreras = nuevasCarreras;
        mallas = nuevasMallas;

        catalogosDisponibles = true;

        renderizarCarreras();

    } catch (error) {

        carreras = [];
        mallas = [];

        cargarOpciones(
            $('tra-carrera'),
            [],
            'Catálogo no disponible'
        );

        cargarOpciones(
            $('tra-malla'),
            [],
            'Catálogo no disponible'
        );

        throw error;

    }

}

function renderizarCarreras() {

    const opciones = carreras

        .filter(carrera => carrera.estado)

        .sort((a, b) =>
            a.nombre.localeCompare(b.nombre, 'es')
        )

        .map(carrera => ({

            valor: carrera.id_carrera,
            nombre: carrera.nombre

        }));

    cargarOpciones(
        $('tra-carrera'),
        opciones,
        'Seleccionar carrera'
    );

}

function renderizarMallas() {

    const idCarrera = $('tra-carrera').value;

    const opciones = mallas

        .filter(malla =>
            malla.estado &&
            malla.id_carrera === idCarrera
        )

        .sort((a, b) =>
            a.nombre.localeCompare(b.nombre, 'es')
        )

        .map(malla => ({

            valor: malla.id_malla,
            nombre: malla.nombre

        }));

    cargarOpciones(

        $('tra-malla'),

        opciones,

        !idCarrera
            ? 'Seleccionar primero una carrera'
            : opciones.length
                ? 'Seleccionar malla curricular'
                : 'Sin mallas activas'

    );

    $('tra-semestres').value = '';

    actualizarControles();

}

function mostrarSemestres() {

    const malla = mallas.find(
        elemento =>
            elemento.id_malla ===
            $('tra-malla').value
    );

    $('tra-semestres').value = malla
        ? malla.cantidad_semestres
        : '';

    actualizarControles();

}


// ==========================================
// 8. BÚSQUEDA DE ESTUDIANTES
// ==========================================

async function buscarEstudiantes() {

    limpiarEstudianteSeleccionado();

    estudiantes = [];

    filaVacia(
        $('tra-lista-estudiantes'),
        5,
        'Consultando estudiantes...'
    );

    $('tra-resultados').textContent =
        'Consultando estudiantes...';

    try {

        const parametros = new URLSearchParams();

        const rut = texto(
            $('tra-buscar-rut').value
        ).toUpperCase();

        const nombre = texto(
            $('tra-buscar-nombre').value
        );

        if (!rut && !nombre) {

            throw new Error(
                'Ingresa un RUT o nombre para buscar.'
            );

        }

        if (rut) {
            parametros.set('rut', rut);
        }

        if (nombre) {
            parametros.set('nombre', nombre);
        }

        const respuesta = await apiRequest(
            `/estudiantes?${parametros.toString()}`
        );

        estudiantes = validarArreglo(
            respuesta,
            'estudiantes'
        ).map(validarEstudiante);

        validarIdentificadoresUnicos(
            estudiantes,
            'rut'
        );

        renderizarEstudiantes();

        mostrarMensaje(
            'Búsqueda realizada correctamente.'
        );

    } catch (error) {

        estudiantes = [];

        filaVacia(
            $('tra-lista-estudiantes'),
            5,
            'No fue posible realizar la búsqueda.'
        );

        $('tra-resultados').textContent =
            'Búsqueda no disponible.';

        throw error;

    }

}

function renderizarEstudiantes() {

    const tabla = $('tra-lista-estudiantes');

    tabla.replaceChildren();

    $('tra-resultados').textContent =
        `Estudiantes encontrados: ${estudiantes.length}`;

    if (!estudiantes.length) {

        filaVacia(
            tabla,
            5,
            'No se encontraron estudiantes.'
        );

        return;

    }

    estudiantes.forEach(estudiante => {

        const fila = document.createElement('tr');

        agregarCelda(fila, estudiante.rut);

        agregarCelda(
            fila,
            nombreCompleto(estudiante)
        );

        agregarCelda(
            fila,
            estudiante.correo_institucional
        );

        agregarCelda(
            fila,
            estudiante.estado
                ? 'Activo'
                : 'Inactivo'
        );

        const celdaAcciones =
            document.createElement('td');

        const boton =
            document.createElement('button');

        boton.type = 'button';

        boton.className = 'table-link';

        boton.textContent = 'Seleccionar';

        boton.dataset.seleccionarEstudiante =
            estudiante.rut;

        boton.addEventListener('click', () => {

            ejecutarOperacion(async () => {

                await consultarEstudiante(
                    estudiante.rut
                );

                mostrarMensaje(
                    'Trayectoria consultada correctamente.'
                );

            });

        });

        celdaAcciones.append(boton);
        fila.append(celdaAcciones);

        tabla.append(fila);

    });

    actualizarControles();

}


// ==========================================
// 9. CONSULTA DE TRAYECTORIA
// ==========================================

async function consultarEstudiante(rut) {

    limpiarEstudianteSeleccionado();

    const ruta = `/estudiantes/${encodeURIComponent(rut)}`;

    try {

        const [
            respuestaEstudiante,
            respuestaHistorial
        ] = await Promise.all([

            apiRequest(ruta),

            apiRequest(
                `${ruta}/trayectoria/historial`
            )

        ]);

        const estudiante = validarEstudiante(
            respuestaEstudiante
        );

        if (estudiante.rut !== rut) {
            throw new Error(
                'El estudiante recibido no coincide con la consulta.'
            );
        }

        const nuevoHistorial = validarArreglo(
            respuestaHistorial,
            'historial de trayectorias'
        ).map(
            registro =>
                validarTrayectoria(registro, rut)
        );

        validarIdentificadoresUnicos(
            nuevoHistorial,
            'id_estudiante_malla'
        );

        const abiertas = nuevoHistorial.filter(
            registro =>
                ESTADOS_ABIERTOS.includes(
                    registro.estado
                )
        );

        if (abiertas.length > 1) {

            throw new Error(
                'El estudiante tiene múltiples trayectorias abiertas.'
            );

        }

        let actual = null;

        if (abiertas.length === 1) {

            const respuestaActual = await apiRequest(
                `${ruta}/trayectoria`
            );

            actual = validarTrayectoria(
                respuestaActual,
                rut
            );

            const registro = abiertas[0];

            if (

                actual.id_estudiante_malla !==
                    registro.id_estudiante_malla ||

                actual.id_malla !== registro.id_malla ||

                actual.id_carrera !== registro.id_carrera ||

                actual.estado !== registro.estado ||

                actual.fecha_ingreso !==
                    registro.fecha_ingreso ||

                actual.fecha_termino !==
                    registro.fecha_termino

            ) {

                throw new Error(
                    'La trayectoria actual no coincide con el historial.'
                );

            }

        }

        estudianteSeleccionado = estudiante;

        trayectoriaActual = actual;

        historial = nuevoHistorial;

        informacionDisponible = true;

        renderizarEstudiante();
        renderizarTrayectoria();
        renderizarHistorial();
        prepararRegistro();
        prepararCambioEstado();

    } catch (error) {

        limpiarEstudianteSeleccionado();

        throw error;

    }

}

function renderizarEstudiante() {

    const estudiante = estudianteSeleccionado;

    $('tra-rut').value = estudiante.rut;

    $('tra-nombre').value =
        nombreCompleto(estudiante);

    $('tra-correo').value =
        estudiante.correo_institucional;

    $('tra-estado-estudiante').value =
        estudiante.estado
            ? 'Activo'
            : 'Inactivo';

    $('tra-enlace-ficha').href =
        `/ficha.html?rut=${encodeURIComponent(estudiante.rut)}`;

    $('tra-enlace-ficha').hidden = false;

    $('tra-panel-estudiante').hidden = false;

}

function renderizarTrayectoria() {

    $('tra-panel-actual').hidden = false;

    if (!trayectoriaActual) {

        $('tra-resumen-actual').textContent =
            'El estudiante no tiene una trayectoria académica abierta.';

        const campos = [

            'tra-id',
            'tra-carrera-actual',
            'tra-malla-actual',
            'tra-estado-actual',
            'tra-ingreso-actual',
            'tra-termino-actual'

        ];

        campos.forEach(id => {
            $(id).value = '—';
        });

        return;

    }

    const actual = trayectoriaActual;

    $('tra-resumen-actual').textContent =
        'Trayectoria académica abierta del estudiante.';

    $('tra-id').value =
        actual.id_estudiante_malla;

    $('tra-carrera-actual').value =
        actual.nombre_carrera;

    $('tra-malla-actual').value =
        actual.nombre_malla;

    $('tra-estado-actual').value =
        actual.estado;

    $('tra-ingreso-actual').value =
        mostrarFecha(actual.fecha_ingreso);

    $('tra-termino-actual').value =
        mostrarFecha(actual.fecha_termino);

}


// ==========================================
// 10. HISTORIAL DE TRAYECTORIAS
// ==========================================

function renderizarHistorial() {

    if (!informacionDisponible) {
        return;
    }

    $('tra-panel-historial').hidden = false;

    const tabla = $('tra-lista-historial');

    const filtro = normalizar(
        $('tra-filtro').value
    );

    const estado = $('tra-filtro-estado').value;

    const resultados = historial

        .filter(registro => {

            const contenido = normalizar(

                `${registro.nombre_carrera} ` +
                `${registro.nombre_malla} ` +
                `${registro.id_estudiante_malla}`

            );

            const coincideTexto =
                !filtro ||
                contenido.includes(filtro);

            const coincideEstado =
                !estado ||
                registro.estado === estado;

            return coincideTexto && coincideEstado;

        })

        .sort((a, b) =>

            b.fecha_ingreso.localeCompare(
                a.fecha_ingreso
            ) ||

            Number(b.id_estudiante_malla) -
            Number(a.id_estudiante_malla)

        );

    $('tra-total-historial').textContent =

        `Mostrando ${resultados.length} de ` +
        `${historial.length} trayectorias.`;

    tabla.replaceChildren();

    if (!resultados.length) {

        filaVacia(

            tabla,

            6,

            historial.length
                ? 'No existen coincidencias.'
                : 'Sin trayectorias registradas.'

        );

        return;

    }

    resultados.forEach(registro => {

        const fila = document.createElement('tr');

        agregarCelda(
            fila,
            registro.id_estudiante_malla
        );

        agregarCelda(
            fila,
            registro.nombre_carrera
        );

        agregarCelda(
            fila,
            registro.nombre_malla
        );

        agregarCelda(
            fila,
            mostrarFecha(registro.fecha_ingreso)
        );

        agregarCelda(
            fila,
            mostrarFecha(registro.fecha_termino)
        );

        agregarCelda(
            fila,
            registro.estado
        );

        tabla.append(fila);

    });

}


// ==========================================
// 11. REGISTRO DE TRAYECTORIA
// ==========================================

function prepararRegistro() {

    $('tra-panel-registro').hidden =
        !puedeGestionar();

    limpiarRegistro();

    renderizarCarreras();

    const descripcion =
        $('tra-descripcion-registro');

    if (!catalogosDisponibles) {

        descripcion.textContent =
            'Los catálogos académicos no están disponibles.';

    } else if (!estudianteSeleccionado.estado) {

        descripcion.textContent =
            'No se pueden registrar trayectorias para estudiantes inactivos.';

    } else if (trayectoriaAbierta()) {

        descripcion.textContent =
            'El estudiante ya tiene una trayectoria abierta.';

    } else {

        descripcion.textContent =
            'Selecciona una carrera, una malla activa y la fecha de ingreso.';

    }

    actualizarControles();

}

async function registrarTrayectoria() {

    if (!puedeRegistrar()) {

        throw new Error(
            'No se permite registrar una nueva trayectoria.'
        );

    }

    const idCarrera = identificador(
        $('tra-carrera').value
    );

    const idMalla = identificador(
        $('tra-malla').value
    );

    const fechaIngreso = validarFecha(
        $('tra-fecha-ingreso').value
    );

    const carrera = carreras.find(
        elemento =>
            elemento.id_carrera === idCarrera
    );

    const malla = mallas.find(
        elemento =>
            elemento.id_malla === idMalla
    );

    if (!carrera || !carrera.estado) {

        throw new Error(
            'La carrera seleccionada no está activa.'
        );

    }

    if (
        !malla ||
        !malla.estado ||
        malla.id_carrera !== idCarrera
    ) {

        throw new Error(
            'La malla seleccionada no es válida.'
        );

    }

    if (fechaIngreso > fechaActual()) {

        throw new Error(
            'La fecha de ingreso no puede ser futura.'
        );

    }

    const existeSuperposicion = historial.some(
        registro =>

            registro.fecha_termino === null ||

            fechaIngreso <= registro.fecha_termino

    );

    if (existeSuperposicion) {

        throw new Error(
            'La fecha de ingreso debe ser posterior al término de las trayectorias anteriores.'
        );

    }

    const estudiante = estudianteSeleccionado;

    const confirmado = window.confirm(

        `¿Registrar una nueva trayectoria para ` +
        `${nombreCompleto(estudiante)}?\n\n` +

        `Carrera: ${carrera.nombre}\n` +

        `Malla: ${malla.nombre}\n` +

        `Fecha de ingreso: ${mostrarFecha(fechaIngreso)}`

    );

    if (!confirmado) {
        return;
    }

    await apiRequest(

        `/estudiantes/${encodeURIComponent(estudiante.rut)}/trayectoria`,

        'POST',

        {
            id_malla: idMalla,
            fecha_ingreso: fechaIngreso
        }

    );

    await actualizarDespuesDeGuardar(

        estudiante.rut,

        'Trayectoria académica registrada correctamente.'

    );

}


// ==========================================
// 12. CAMBIO DE ESTADO
// ==========================================

function estadosPermitidos() {

    if (!trayectoriaAbierta()) {
        return [];
    }

    const estados = ESTADOS_TRAYECTORIA.filter(
        estado =>
            estado !== trayectoriaActual.estado
    );

    return estados.filter(estado => {

        if (estado === 'Activo') {

            return (
                estudianteSeleccionado.estado &&
                trayectoriaActual.estado === 'Suspendido'
            );

        }

        return true;

    });

}

function prepararCambioEstado() {

    limpiarEstado();

    $('tra-panel-estado').hidden =
        !puedeGestionar() ||
        !trayectoriaAbierta();

    if (!trayectoriaAbierta()) {

        actualizarControles();

        return;

    }

    const opciones = estadosPermitidos().map(
        estado => ({
            valor: estado,
            nombre: estado
        })
    );

    cargarOpciones(

        $('tra-estado-nuevo'),

        opciones,

        'Seleccionar estado'

    );

    $('tra-descripcion-estado').textContent =

        `Estado actual: ${trayectoriaActual.estado}. ` +

        'Selecciona el nuevo estado de la trayectoria.';

    $('tra-fecha-termino').min =
        trayectoriaActual.fecha_ingreso;

    $('tra-fecha-termino').max =
        fechaActual();

    actualizarCamposEstado();

}

function actualizarCamposEstado() {

    const estado = $('tra-estado-nuevo').value;

    const requiereTermino =
        ESTADOS_CERRADOS.includes(estado);

    if (requiereTermino) {

        if (!$('tra-fecha-termino').value) {

            $('tra-fecha-termino').value =
                fechaActual();

        }

        $('tra-ayuda-estado').textContent =

            'Este estado finaliza la trayectoria y requiere una fecha de término.';

    } else {

        $('tra-fecha-termino').value = '';

        $('tra-ayuda-estado').textContent =

            'Los estados Activo y Suspendido mantienen abierta la trayectoria.';

    }

    actualizarControles();

}

async function cambiarEstadoTrayectoria() {

    if (!puedeCambiarEstado()) {

        throw new Error(
            'No se permite modificar esta trayectoria.'
        );

    }

    const estado = $('tra-estado-nuevo').value;

    if (!estadosPermitidos().includes(estado)) {

        throw new Error(
            'El cambio de estado seleccionado no está permitido.'
        );

    }

    const actual = trayectoriaActual;

    const estudiante = estudianteSeleccionado;

    let fechaTermino = null;

    if (ESTADOS_CERRADOS.includes(estado)) {

        fechaTermino = validarFecha(
            $('tra-fecha-termino').value
        );

        if (fechaTermino < actual.fecha_ingreso) {

            throw new Error(
                'La fecha de término no puede ser anterior al ingreso.'
            );

        }

        if (fechaTermino > fechaActual()) {

            throw new Error(
                'La fecha de término no puede ser futura.'
            );

        }

    }

    const confirmado = window.confirm(

        `¿Modificar la trayectoria de ` +
        `${nombreCompleto(estudiante)}?\n\n` +

        `Estado actual: ${actual.estado}\n` +

        `Nuevo estado: ${estado}` +

        (
            fechaTermino

                ? `\nFecha de término: ${mostrarFecha(fechaTermino)}` +
                  '\n\nEsta operación finalizará la trayectoria.'

                : ''
        )

    );

    if (!confirmado) {
        return;
    }

    const datos = { estado };

    if (fechaTermino !== null) {

        datos.fecha_termino = fechaTermino;

    }

    await apiRequest(

        `/trayectorias/${encodeURIComponent(actual.id_estudiante_malla)}/estado`,

        'PATCH',

        datos

    );

    await actualizarDespuesDeGuardar(

        estudiante.rut,

        'Estado de trayectoria actualizado correctamente.'

    );

}


// ==========================================
// 13. ACTUALIZACIÓN POSTERIOR A ESCRITURA
// ==========================================

async function actualizarDespuesDeGuardar(
    rut,
    mensaje
) {

    try {

        await consultarEstudiante(rut);

        mostrarMensaje(mensaje);

    } catch (error) {

        limpiarEstudianteSeleccionado();

        mostrarMensaje(

            'La operación fue aceptada por el servidor, ' +

            'pero no fue posible actualizar la información. ' +

            'Consulta nuevamente al estudiante antes de repetir la operación. ' +

            mensajeError(error),

            true

        );

    }

}


// ==========================================
// 14. EVENTOS DE LA INTERFAZ
// ==========================================

function registrarEventos() {

    $('tra-form-busqueda').addEventListener(

        'submit',

        evento => {

            evento.preventDefault();

            ejecutarOperacion(buscarEstudiantes);

        }

    );

    $('tra-limpiar').addEventListener(
        'click',
        limpiarBusqueda
    );

    $('tra-actualizar').addEventListener(

        'click',

        () => {

            if (!estudianteSeleccionado) {
                return;
            }

            const rut = estudianteSeleccionado.rut;

            ejecutarOperacion(async () => {

                await consultarEstudiante(rut);

                mostrarMensaje(
                    'Información actualizada correctamente.'
                );

            });

        }

    );

    $('tra-carrera').addEventListener(
        'change',
        renderizarMallas
    );

    $('tra-malla').addEventListener(
        'change',
        mostrarSemestres
    );

    $('tra-fecha-ingreso').addEventListener(
        'input',
        actualizarControles
    );

    $('tra-nuevo').addEventListener(

        'click',

        () => {

            limpiarRegistro();
            renderizarCarreras();
            actualizarControles();

        }

    );

    $('tra-form-registro').addEventListener(

        'submit',

        evento => {

            evento.preventDefault();

            ejecutarOperacion(
                registrarTrayectoria
            );

        }

    );

    $('tra-estado-nuevo').addEventListener(
        'change',
        actualizarCamposEstado
    );

    $('tra-fecha-termino').addEventListener(
        'input',
        actualizarControles
    );

    $('tra-form-estado').addEventListener(

        'submit',

        evento => {

            evento.preventDefault();

            ejecutarOperacion(
                cambiarEstadoTrayectoria
            );

        }

    );

    $('tra-filtro').addEventListener(
        'input',
        renderizarHistorial
    );

    $('tra-filtro-estado').addEventListener(
        'change',
        renderizarHistorial
    );

    [

        'tra-buscar-rut',
        'tra-buscar-nombre'

    ].forEach(id => {

        $(id).addEventListener('input', () => {

            if (!operacionEnCurso) {

                estudiantes = [];

                limpiarEstudianteSeleccionado();

                filaVacia(

                    $('tra-lista-estudiantes'),

                    5,

                    'Realiza una nueva búsqueda.'

                );

                $('tra-resultados').textContent =
                    'Filtros de búsqueda modificados.';

                limpiarMensaje();

            }

        });

    });

}


// ==========================================
// 15. ESTADO DE CONEXIÓN
// ==========================================

async function verificarConexion() {

    const indicador = document.querySelector(
        '.environment-note small'
    );

    try {

        await apiRequest('/estado');

        if (indicador) {

            indicador.textContent =
                'Conexión disponible';

        }

    } catch (error) {

        if (indicador) {

            indicador.textContent =
                'Sin conexión';

        }

    }

}


// ==========================================
// 16. INICIALIZACIÓN
// ==========================================

async function iniciarModulo() {

    const sesion = await inicializarSesion({

        roles: [
            'Personal'
        ],

        permisos: [

            'estudiantes:ver',
            'trayectoria:ver',
            'carreras:ver',
            'mallas:ver'

        ]

    });

    if (!sesion) {
        return;
    }

    renderSidebar();

    registrarEventos();

    limpiarBusqueda();

    $('tra-fecha-ingreso').max =
        fechaActual();

    await verificarConexion();

    await ejecutarOperacion(async () => {

        await cargarCatalogos();

        const parametros = new URLSearchParams(
            window.location.search
        );

        const rut = texto(
            parametros.get('rut')
        ).toUpperCase();

        if (rut) {

            $('tra-buscar-rut').value = rut;

            await buscarEstudiantes();

            const coincidencia = estudiantes.find(
                estudiante =>
                    estudiante.rut === rut
            );

            if (coincidencia) {

                await consultarEstudiante(rut);

                mostrarMensaje(
                    'Trayectoria consultada correctamente.'
                );

            }

        }

    });

}

document.addEventListener(

    'DOMContentLoaded',

    () => {

        iniciarModulo().catch(error => {

            mostrarMensaje(

                'No fue posible inicializar el módulo: ' +

                mensajeError(error),

                true

            );

        });

    }

);
