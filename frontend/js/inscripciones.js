
import {
    apiRequest,
    tienePermiso,
    esPersonalAcademico
} from "./api.js";

import { inicializarSesion } from "./sesion.js";
import { renderSidebar } from "./sidebar.js";

import {
    conCarrera,
    montarFiltroCarrera
} from "./filtro-carrera.js";


// ==================================================
// CONFIGURACIÓN
// ==================================================

const ENDPOINT = "/inscripciones";

const PERMISOS = {
    ver: "inscripciones:ver",
    gestionar: "inscripciones:gestionar"
};

const RESULTADOS = [
    "Aprobado",
    "Reprobado",
    "Retirado"
];

const estado = {
    inscripciones: [],
    cursos: [],
    estudiantes: [],
    estudianteSeleccionado: null,
    trayectoria: null,
    retiroSeleccionado: null,
    cargando: false,
    buscando: false,
    seleccionando: false,
    guardando: false,
    datosDisponibles: false
};

const elementos = {};


// ==================================================
// REFERENCIAS HTML
// ==================================================

function obtenerElementos() {

    const ids = [
        "ins-mensaje",
        "ins-panel-lista",
        "ins-filtro",
        "ins-filtro-periodo",
        "ins-filtro-curso",
        "ins-filtro-resultado",
        "ins-limpiar",
        "ins-actualizar",
        "ins-resultados",
        "ins-lista",

        "ins-panel-busqueda",
        "ins-form-busqueda",
        "ins-buscar-rut",
        "ins-buscar-nombre",
        "ins-limpiar-busqueda",
        "ins-buscar",
        "ins-resultados-estudiantes",
        "ins-lista-estudiantes",

        "ins-panel-registro",
        "ins-descripcion-registro",
        "ins-form-registro",
        "ins-id",
        "ins-rut",
        "ins-estudiante",
        "ins-trayectoria",
        "ins-curso",
        "ins-periodo",
        "ins-docente",
        "ins-creditos",
        "ins-intentos",
        "ins-fecha",
        "ins-resultado",
        "ins-nuevo",
        "ins-guardar",

        "ins-panel-retiro",
        "ins-form-retiro",
        "ins-ret-id",
        "ins-ret-rut",
        "ins-ret-estudiante",
        "ins-ret-curso",
        "ins-ret-fecha-inscripcion",
        "ins-ret-fecha",
        "ins-ret-cancelar",
        "ins-ret-confirmar"
    ];

    for (const id of ids) {

        const elemento = document.getElementById(id);

        if (!elemento) {
            throw new Error(
                `No se encontró el elemento ${id}.`
            );
        }

        elementos[id] = elemento;
    }
}

function el(id) {
    return elementos[id];
}


// ==================================================
// PERMISOS
// ==================================================

function puedeConsultar() {

    return esPersonalAcademico() &&
        tienePermiso(PERMISOS.ver);
}

function puedeGestionar() {

    return esPersonalAcademico() &&
        tienePermiso(PERMISOS.gestionar);
}

function puedeRegistrar() {

    return puedeGestionar() &&
        tienePermiso("estudiantes:ver") &&
        tienePermiso("trayectoria:ver");
}

function ocupado() {

    return estado.cargando ||
        estado.buscando ||
        estado.seleccionando ||
        estado.guardando;
}


// ==================================================
// FUNCIONES AUXILIARES
// ==================================================

function normalizarTexto(valor) {

    return String(valor ?? "")
        .normalize("NFD")
        .replace(/[\u0300-\u036f]/g, "")
        .trim()
        .toLowerCase();
}

function textoValido(valor) {

    return typeof valor === "string" &&
        valor.trim().length > 0;
}

function identificadorValido(valor) {

    const texto = String(valor ?? "");

    return /^[1-9]\d*$/.test(texto) &&
        Number.isSafeInteger(Number(texto)) &&
        Number(texto) <= 2147483647;
}

function rutValido(valor) {

    return typeof valor === "string" &&
        /^\d{7,8}-[\dKk]$/.test(valor);
}

function enteroValido(valor, minimo, maximo) {

    return Number.isInteger(valor) &&
        valor >= minimo &&
        valor <= maximo;
}

function fechaValida(valor) {

    if (
        typeof valor !== "string" ||
        !/^\d{4}-\d{2}-\d{2}$/.test(valor)
    ) {
        return false;
    }

    const fecha = new Date(
        `${valor}T00:00:00Z`
    );

    return !Number.isNaN(fecha.getTime()) &&
        fecha.toISOString().slice(0, 10) === valor;
}

function fechaActual() {

    const fecha = new Date();

    const anio = fecha.getFullYear();

    const mes = String(
        fecha.getMonth() + 1
    ).padStart(2, "0");

    const dia = String(
        fecha.getDate()
    ).padStart(2, "0");

    return `${anio}-${mes}-${dia}`;
}

function formatearFecha(valor) {

    if (!valor) {
        return "—";
    }

    const [anio, mes, dia] = valor.split("-");

    return `${dia}/${mes}/${anio}`;
}

function convertirEstado(valor) {

    if (valor === true || valor === "true") {
        return true;
    }

    if (valor === false || valor === "false") {
        return false;
    }

    throw new Error(
        "Se recibió un estado inválido."
    );
}

function mensajeError(error) {

    return error?.message ||
        "Ocurrió un error inesperado.";
}

function validarUnicidad(lista, propiedad) {

    const valores = new Set();

    for (const registro of lista) {

        const valor = registro[propiedad];

        if (valores.has(valor)) {

            throw new Error(
                `Se recibió un registro duplicado: ${valor}.`
            );
        }

        valores.add(valor);
    }
}

function obtenerCurso(idCurso) {

    return estado.cursos.find(
        curso => curso.id_curso === String(idCurso)
    );
}

function codigoPeriodo(curso) {

    return `${curso.fecha_inicio_periodo.slice(0, 4)}-${curso.semestre_periodo}`;
}

function nombreCurso(curso) {

    return `${curso.id_asignatura} - ${curso.nombre_asignatura} | ${codigoPeriodo(curso)} | Paralelo ${curso.paralelo}`;
}

function resultadoInscripcion(inscripcion) {

    return inscripcion.resultado_academico ??
        "Pendiente";
}


// ==================================================
// VALIDACIÓN DE CURSOS
// ==================================================

function validarCursos(datos) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de cursos no es válida."
        );
    }

    const cursos = datos.map(curso => {

        if (!curso || typeof curso !== "object") {
            throw new Error("Curso inválido.");
        }

        const paralelo = Number(curso.paralelo);

        const semestre = Number(
            curso.semestre_periodo
        );

        if (
            !identificadorValido(curso.id_curso) ||
            !identificadorValido(curso.id_periodo) ||
            !textoValido(curso.id_asignatura) ||
            !textoValido(curso.nombre_asignatura) ||
            !textoValido(curso.nombre_docente) ||
            !fechaValida(curso.fecha_inicio_periodo) ||
            ![1, 2].includes(semestre) ||
            !enteroValido(paralelo, 1, 32767)
        ) {

            throw new Error(
                "Se recibió un curso académico inválido."
            );
        }

        return {
            id_curso: String(curso.id_curso),
            id_periodo: String(curso.id_periodo),
            id_asignatura: curso.id_asignatura,
            nombre_asignatura: curso.nombre_asignatura,
            nombre_docente: curso.nombre_docente,
            fecha_inicio_periodo: curso.fecha_inicio_periodo,
            semestre_periodo: semestre,
            paralelo,
            estado: convertirEstado(curso.estado)
        };
    });

    validarUnicidad(cursos, "id_curso");

    return cursos;
}


// ==================================================
// VALIDACIÓN DE INSCRIPCIONES
// ==================================================

function validarInscripciones(datos, cursos) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de inscripciones no es válida."
        );
    }

    const mapaCursos = new Map(
        cursos.map(curso => [
            curso.id_curso,
            curso
        ])
    );

    const inscripciones = datos.map(inscripcion => {

        if (
            !inscripcion ||
            typeof inscripcion !== "object"
        ) {
            throw new Error("Inscripción inválida.");
        }

        const creditos = Number(
            inscripcion.creditos_cursados
        );

        const intentos = Number(
            inscripcion.intentos_previos
        );

        const resultado =
            inscripcion.resultado_academico;

        const fechaRetiro =
            inscripcion.fecha_retiro;

        if (
            !identificadorValido(inscripcion.id_inscripcion) ||
            !identificadorValido(inscripcion.id_curso) ||
            !rutValido(inscripcion.rut_estudiante) ||
            !textoValido(inscripcion.nombre_estudiante) ||
            !textoValido(inscripcion.id_asignatura) ||
            !textoValido(inscripcion.nombre_asignatura) ||
            !enteroValido(creditos, 1, 32767) ||
            !enteroValido(intentos, 0, 32767) ||
            !fechaValida(inscripcion.fecha_inscripcion) ||
            (
                resultado !== null &&
                !RESULTADOS.includes(resultado)
            )
        ) {

            throw new Error(
                "Se recibió una inscripción académica inválida."
            );
        }

        if (resultado === "Retirado") {

            if (
                !fechaValida(fechaRetiro) ||
                fechaRetiro < inscripcion.fecha_inscripcion
            ) {

                throw new Error(
                    "Se recibió una fecha de retiro inválida."
                );
            }

        } else if (fechaRetiro !== null) {

            throw new Error(
                "La fecha de retiro no coincide con el resultado académico."
            );
        }

        const curso = mapaCursos.get(
            String(inscripcion.id_curso)
        );

        if (
            !curso ||
            curso.id_asignatura !== inscripcion.id_asignatura
        ) {

            throw new Error(
                "La inscripción no corresponde a un curso válido."
            );
        }

        return {
            id_inscripcion: String(inscripcion.id_inscripcion),
            id_curso: String(inscripcion.id_curso),
            rut_estudiante: inscripcion.rut_estudiante.toUpperCase(),
            nombre_estudiante: inscripcion.nombre_estudiante,
            id_asignatura: inscripcion.id_asignatura,
            nombre_asignatura: inscripcion.nombre_asignatura,
            creditos_cursados: creditos,
            intentos_previos: intentos,
            fecha_inscripcion: inscripcion.fecha_inscripcion,
            resultado_academico: resultado,
            fecha_retiro: fechaRetiro
        };
    });

    validarUnicidad(
        inscripciones,
        "id_inscripcion"
    );

    return inscripciones;
}


// ==================================================
// VALIDACIÓN DE ESTUDIANTES
// ==================================================

function validarEstudiante(estudiante) {

    if (
        !estudiante ||
        !rutValido(estudiante.rut) ||
        !textoValido(estudiante.nombres) ||
        !textoValido(estudiante.apellido_paterno) ||
        !textoValido(estudiante.correo_institucional)
    ) {

        throw new Error(
            "Se recibió un estudiante inválido."
        );
    }

    return {
        rut: estudiante.rut.toUpperCase(),

        nombre: [
            estudiante.nombres,
            estudiante.apellido_paterno,
            estudiante.apellido_materno
        ].filter(Boolean).join(" "),

        correo_institucional:
            estudiante.correo_institucional,

        estado: convertirEstado(estudiante.estado)
    };
}

function validarEstudiantes(datos) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de estudiantes no es válida."
        );
    }

    const estudiantes = datos.map(
        validarEstudiante
    );

    validarUnicidad(estudiantes, "rut");

    return estudiantes;
}


// ==================================================
// VALIDACIÓN DE TRAYECTORIA
// ==================================================

function validarTrayectoria(datos, rut) {

    if (
        !datos ||
        !identificadorValido(datos.id_estudiante_malla) ||
        !identificadorValido(datos.id_malla) ||
        !identificadorValido(datos.id_carrera) ||
        !textoValido(datos.nombre_malla) ||
        !textoValido(datos.nombre_carrera) ||
        !fechaValida(datos.fecha_ingreso) ||
        datos.rut_estudiante?.toUpperCase() !== rut ||
        !["Activo", "Suspendido"].includes(datos.estado) ||
        datos.fecha_termino !== null
    ) {

        throw new Error(
            "Se recibió una trayectoria académica inválida."
        );
    }

    return {
        id_estudiante_malla:
            String(datos.id_estudiante_malla),

        id_malla: String(datos.id_malla),

        id_carrera: String(datos.id_carrera),

        nombre_malla: datos.nombre_malla,

        nombre_carrera: datos.nombre_carrera,

        fecha_ingreso: datos.fecha_ingreso,

        estado: datos.estado
    };
}


// ==================================================
// MENSAJES
// ==================================================

function mostrarMensaje(mensaje, tipo = "info") {

    const contenedor = el("ins-mensaje");

    contenedor.textContent = mensaje;

    contenedor.className =
        `mensaje-api ${tipo}`;

    contenedor.hidden = false;

    contenedor.setAttribute(
        "role",
        tipo === "error" ? "alert" : "status"
    );
}

function limpiarMensaje() {

    const contenedor = el("ins-mensaje");

    contenedor.textContent = "";

    contenedor.className = "mensaje-api";

    contenedor.hidden = true;
}


// ==================================================
// CONEXIÓN CON POSTGRESQL
// ==================================================

async function verificarConexion() {

    const indicador = document.querySelector(
        ".environment-note small"
    );

    if (!indicador) {
        return;
    }

    try {

        await apiRequest("/estado");

        indicador.textContent =
            "Conexión disponible";

    } catch {

        indicador.textContent =
            "Conexión no disponible";
    }
}


// ==================================================
// FUNCIONES DE TABLAS
// ==================================================

function crearCelda(fila, contenido) {

    const celda = document.createElement("td");

    celda.textContent = String(contenido ?? "");

    fila.appendChild(celda);

    return celda;
}

function mostrarFilaInformativa(
    idTabla,
    columnas,
    mensaje
) {

    const tbody = el(idTabla);

    tbody.replaceChildren();

    const fila = document.createElement("tr");

    const celda = crearCelda(
        fila,
        mensaje
    );

    celda.colSpan = columnas;

    tbody.appendChild(fila);
}

function crearBoton(texto, accion) {

    const boton = document.createElement("button");

    boton.type = "button";

    boton.className = "btn btn-outline btn-sm";

    boton.textContent = texto;

    boton.disabled = ocupado();

    boton.addEventListener("click", accion);

    return boton;
}


// ==================================================
// CATÁLOGOS
// ==================================================

function agregarOpcion(select, valor, texto) {

    const opcion = document.createElement("option");

    opcion.value = String(valor);

    opcion.textContent = texto;

    select.appendChild(opcion);
}

function llenarSelect(
    select,
    lista,
    obtenerValor,
    obtenerTexto,
    textoInicial
) {

    const anterior = select.value;

    select.replaceChildren();

    agregarOpcion(
        select,
        "",
        textoInicial
    );

    for (const registro of lista) {

        agregarOpcion(
            select,
            obtenerValor(registro),
            obtenerTexto(registro)
        );
    }

    select.value = Array.from(
        select.options
    ).some(opcion => opcion.value === anterior)

        ? anterior
        : "";
}

function actualizarCatalogos() {

    const cursos = [...estado.cursos].sort(
        (a, b) =>

            b.fecha_inicio_periodo.localeCompare(
                a.fecha_inicio_periodo
            ) ||

            a.nombre_asignatura.localeCompare(
                b.nombre_asignatura,
                "es"
            ) ||

            a.paralelo - b.paralelo
    );

    const periodos = new Map();

    for (const curso of cursos) {

        periodos.set(
            curso.id_periodo,
            codigoPeriodo(curso)
        );
    }

    llenarSelect(

        el("ins-filtro-periodo"),

        Array.from(periodos.entries()),

        periodo => periodo[0],

        periodo => periodo[1],

        "Todos los períodos"
    );

    llenarSelect(

        el("ins-filtro-curso"),

        cursos,

        curso => curso.id_curso,

        nombreCurso,

        "Todos los cursos"
    );

    llenarSelect(

        el("ins-curso"),

        cursos.filter(curso => curso.estado),

        curso => curso.id_curso,

        nombreCurso,

        "Seleccionar curso académico"
    );
}


// ==================================================
// FILTROS DE INSCRIPCIONES
// ==================================================

function obtenerInscripcionesFiltradas() {

    const busqueda = normalizarTexto(
        el("ins-filtro").value
    );

    const periodo =
        el("ins-filtro-periodo").value;

    const idCurso =
        el("ins-filtro-curso").value;

    const resultado =
        el("ins-filtro-resultado").value;

    return estado.inscripciones.filter(
        inscripcion => {

            const curso = obtenerCurso(
                inscripcion.id_curso
            );

            const texto = normalizarTexto([

                inscripcion.id_inscripcion,

                inscripcion.rut_estudiante,

                inscripcion.nombre_estudiante,

                inscripcion.id_asignatura,

                inscripcion.nombre_asignatura,

                nombreCurso(curso)

            ].join(" "));

            return (

                (!busqueda || texto.includes(busqueda)) &&

                (!periodo || curso.id_periodo === periodo) &&

                (!idCurso || curso.id_curso === idCurso) &&

                (
                    !resultado ||
                    resultadoInscripcion(inscripcion) === resultado
                )
            );
        }
    );
}

function limpiarFiltros() {

    el("ins-filtro").value = "";

    el("ins-filtro-periodo").value = "";

    el("ins-filtro-curso").value = "";

    el("ins-filtro-resultado").value = "";

    renderizarInscripciones();
}


// ==================================================
// LISTADO DE INSCRIPCIONES
// ==================================================

function renderizarInscripciones() {

    const tbody = el("ins-lista");

    if (!estado.datosDisponibles) {

        mostrarFilaInformativa(
            "ins-lista",
            11,
            "No hay datos disponibles."
        );

        el("ins-resultados").textContent =
            "Listado no disponible.";

        return;
    }

    const inscripciones =
        obtenerInscripcionesFiltradas().sort(
            (a, b) =>

                b.fecha_inscripcion.localeCompare(
                    a.fecha_inscripcion
                ) ||

                Number(b.id_inscripcion) -
                    Number(a.id_inscripcion)
        );

    tbody.replaceChildren();

    el("ins-resultados").textContent =
        `Mostrando ${inscripciones.length} de ${estado.inscripciones.length} inscripciones.`;

    if (!inscripciones.length) {

        mostrarFilaInformativa(
            "ins-lista",
            11,
            "No se encontraron inscripciones."
        );

        return;
    }

    for (const inscripcion of inscripciones) {

        const curso = obtenerCurso(
            inscripcion.id_curso
        );

        const fila = document.createElement("tr");

        crearCelda(
            fila,
            inscripcion.id_inscripcion
        );

        crearCelda(
            fila,
            inscripcion.rut_estudiante
        );

        crearCelda(
            fila,
            inscripcion.nombre_estudiante
        );

        crearCelda(
            fila,
            `${inscripcion.id_asignatura} - ${inscripcion.nombre_asignatura} | Paralelo ${curso.paralelo}`
        );

        crearCelda(
            fila,
            codigoPeriodo(curso)
        );

        crearCelda(
            fila,
            inscripcion.creditos_cursados
        );

        crearCelda(
            fila,
            inscripcion.intentos_previos
        );

        crearCelda(
            fila,
            formatearFecha(
                inscripcion.fecha_inscripcion
            )
        );

        crearCelda(
            fila,
            resultadoInscripcion(inscripcion)
        );

        crearCelda(
            fila,
            formatearFecha(
                inscripcion.fecha_retiro
            )
        );

        const acciones = crearCelda(
            fila,
            ""
        );

        if (
            puedeGestionar() &&
            curso.estado &&
            inscripcion.resultado_academico === null &&
            inscripcion.fecha_retiro === null
        ) {

            acciones.appendChild(

                crearBoton(

                    "Retirar",

                    () => seleccionarRetiro(
                        inscripcion.id_inscripcion
                    )
                )
            );

        } else {

            acciones.textContent = "Sin acciones";
        }

        tbody.appendChild(fila);
    }
}


// ==================================================
// CONTROLES DE LA INTERFAZ
// ==================================================

function actualizarControles() {

    const disponible =
        estado.datosDisponibles &&
        !ocupado();

    const consultar =
        disponible &&
        puedeConsultar();

    const registrar =
        disponible &&
        puedeRegistrar();

    const filtros = [
        "ins-filtro",
        "ins-filtro-periodo",
        "ins-filtro-curso",
        "ins-filtro-resultado",
        "ins-limpiar"
    ];

    for (const id of filtros) {

        el(id).disabled = !consultar;
    }

    el("ins-actualizar").disabled =
        ocupado() || !puedeConsultar();

    el("ins-panel-busqueda").hidden =
        !puedeRegistrar();

    el("ins-panel-registro").hidden =
        !puedeRegistrar();

    const controlesBusqueda = [
        "ins-buscar-rut",
        "ins-buscar-nombre",
        "ins-buscar",
        "ins-limpiar-busqueda",
        "ins-nuevo"
    ];

    for (const id of controlesBusqueda) {

        el(id).disabled = !registrar;
    }

    const habilitarRegistro =

        registrar &&

        estado.estudianteSeleccionado?.estado === true &&

        estado.trayectoria?.estado === "Activo" &&

        estado.cursos.some(curso => curso.estado);

    const camposRegistro = [
        "ins-curso",
        "ins-creditos",
        "ins-intentos",
        "ins-fecha",
        "ins-guardar"
    ];

    for (const id of camposRegistro) {

        el(id).disabled = !habilitarRegistro;
    }

    const habilitarRetiro =

        disponible &&

        puedeGestionar() &&

        estado.retiroSeleccionado !== null;

    el("ins-panel-retiro").hidden =
        !puedeGestionar() ||
        estado.retiroSeleccionado === null;

    el("ins-ret-fecha").disabled =
        !habilitarRetiro;

    el("ins-ret-confirmar").disabled =
        !habilitarRetiro;

    el("ins-ret-cancelar").disabled =
        ocupado();
}

function actualizarInterfaz() {

    actualizarControles();

    renderizarInscripciones();

    renderizarEstudiantes();
}


// ==================================================
// BÚSQUEDA DE ESTUDIANTES
// ==================================================

function renderizarEstudiantes() {

    const tbody = el("ins-lista-estudiantes");

    tbody.replaceChildren();

    if (estado.buscando) {

        mostrarFilaInformativa(
            "ins-lista-estudiantes",
            5,
            "Buscando estudiantes..."
        );

        return;
    }

    if (!estado.estudiantes.length) {

        mostrarFilaInformativa(
            "ins-lista-estudiantes",
            5,
            "No hay estudiantes para mostrar."
        );

        return;
    }

    for (const estudiante of estado.estudiantes) {

        const fila = document.createElement("tr");

        crearCelda(
            fila,
            estudiante.rut
        );

        crearCelda(
            fila,
            estudiante.nombre
        );

        crearCelda(
            fila,
            estudiante.correo_institucional
        );

        crearCelda(
            fila,
            estudiante.estado ? "Activo" : "Inactivo"
        );

        const acciones = crearCelda(
            fila,
            ""
        );

        if (
            estudiante.estado &&
            puedeRegistrar()
        ) {

            acciones.appendChild(

                crearBoton(

                    "Seleccionar",

                    () => seleccionarEstudiante(
                        estudiante.rut
                    )
                )
            );

        } else {

            acciones.textContent = "No disponible";
        }

        tbody.appendChild(fila);
    }
}

async function buscarEstudiantes(evento) {

    evento.preventDefault();

    if (
        ocupado() ||
        !puedeRegistrar() ||
        !estado.datosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    const rut = el("ins-buscar-rut")
        .value
        .trim()
        .replace(/\./g, "")
        .toUpperCase();

    const nombre = el("ins-buscar-nombre")
        .value
        .trim();

    if (!rut && !nombre) {

        mostrarMensaje(
            "Ingresa al menos un criterio de búsqueda.",
            "error"
        );

        return;
    }

    if (rut && !rutValido(rut)) {

        mostrarMensaje(
            "Ingresa el RUT completo, incluyendo el dígito verificador.",
            "error"
        );

        return;
    }

    limpiarRegistro();

    estado.estudiantes = [];

    estado.buscando = true;

    actualizarInterfaz();

    el("ins-resultados-estudiantes").textContent =
        "Consultando estudiantes...";

    try {

        const parametros = new URLSearchParams();

        if (rut) {

            parametros.set("rut", rut);
        }

        if (nombre) {

            parametros.set("nombre", nombre);
        }

        const datos = await apiRequest(

            `/estudiantes?${parametros.toString()}`
        );

        estado.estudiantes =
            validarEstudiantes(datos);

        el("ins-resultados-estudiantes").textContent =
            `Se encontraron ${estado.estudiantes.length} estudiantes en la respuesta.`;

    } catch (error) {

        estado.estudiantes = [];

        el("ins-resultados-estudiantes").textContent =
            "No fue posible realizar la búsqueda.";

        mostrarMensaje(
            mensajeError(error),
            "error"
        );

    } finally {

        estado.buscando = false;

        actualizarInterfaz();
    }
}

function limpiarBusqueda() {

    el("ins-form-busqueda").reset();

    estado.estudiantes = [];

    limpiarRegistro();

    el("ins-resultados-estudiantes").textContent =
        "Ingresa al menos un criterio de búsqueda.";

    actualizarInterfaz();
}


// ==================================================
// SELECCIÓN DE ESTUDIANTE
// ==================================================

async function seleccionarEstudiante(rut) {

    if (
        ocupado() ||
        !puedeRegistrar() ||
        !estado.datosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    limpiarRegistro();

    estado.seleccionando = true;

    actualizarInterfaz();

    try {

        const estudiante = validarEstudiante(

            await apiRequest(
                `/estudiantes/${encodeURIComponent(rut)}`
            )
        );

        if (
            estudiante.rut !== rut ||
            !estudiante.estado
        ) {

            throw new Error(
                "El estudiante no está disponible para inscripciones."
            );
        }

        estado.estudianteSeleccionado = estudiante;

        el("ins-rut").value = estudiante.rut;

        el("ins-estudiante").value = estudiante.nombre;

        let datosTrayectoria;

        try {

            datosTrayectoria = await apiRequest(

                `/estudiantes/${encodeURIComponent(rut)}/trayectoria`
            );

        } catch (error) {

            if (Number(error.estado) === 404) {

                datosTrayectoria = null;

            } else {

                throw error;
            }
        }

        if (datosTrayectoria === null) {

            el("ins-trayectoria").value =
                "Sin trayectoria vigente";

            el("ins-descripcion-registro").textContent =
                "El estudiante no posee una trayectoria académica vigente.";

            mostrarMensaje(
                "No se puede inscribir al estudiante sin una trayectoria activa.",
                "error"
            );

            return;
        }

        estado.trayectoria = validarTrayectoria(
            datosTrayectoria,
            rut
        );

        el("ins-trayectoria").value =

            `${estado.trayectoria.nombre_malla} | ${estado.trayectoria.estado}`;

        if (estado.trayectoria.estado !== "Activo") {

            el("ins-descripcion-registro").textContent =
                "La trayectoria académica no está activa.";

            mostrarMensaje(
                "La trayectoria debe estar activa para registrar inscripciones.",
                "error"
            );

            return;
        }

        el("ins-descripcion-registro").textContent =
            `Registrando inscripción para ${estudiante.nombre}.`;

        el("ins-fecha").value = fechaActual();

        el("ins-fecha").min =
            estado.trayectoria.fecha_ingreso;

        el("ins-fecha").max =
            fechaActual();

        mostrarMensaje(
            "Estudiante seleccionado correctamente.",
            "success"
        );

    } catch (error) {

        limpiarRegistro();

        mostrarMensaje(
            `No fue posible seleccionar al estudiante: ${mensajeError(error)}`,
            "error"
        );

    } finally {

        estado.seleccionando = false;

        actualizarInterfaz();

        el("ins-panel-registro").scrollIntoView({
            behavior: "smooth",
            block: "start"
        });
    }
}


// ==================================================
// FORMULARIO DE REGISTRO
// ==================================================

function limpiarRegistro() {

    estado.estudianteSeleccionado = null;

    estado.trayectoria = null;

    el("ins-form-registro").reset();

    el("ins-id").value = "";

    el("ins-rut").value = "";

    el("ins-estudiante").value = "";

    el("ins-trayectoria").value = "";

    el("ins-curso").value = "";

    el("ins-periodo").value = "";

    el("ins-docente").value = "";

    el("ins-creditos").value = "";

    el("ins-intentos").value = "0";

    el("ins-fecha").value = "";

    el("ins-fecha").removeAttribute("min");

    el("ins-fecha").max = fechaActual();

    el("ins-resultado").value = "Pendiente";

    el("ins-descripcion-registro").textContent =
        "Selecciona un estudiante para habilitar el formulario.";

    actualizarControles();
}

function actualizarCursoSeleccionado() {

    const curso = obtenerCurso(
        el("ins-curso").value
    );

    if (!curso || !curso.estado) {

        el("ins-periodo").value = "";

        el("ins-docente").value = "";

        return;
    }

    el("ins-periodo").value =
        codigoPeriodo(curso);

    el("ins-docente").value =
        curso.nombre_docente;

    const fechaTrayectoria =
        estado.trayectoria?.fecha_ingreso ?? "";

    const fechaMinima = [

        curso.fecha_inicio_periodo,

        fechaTrayectoria

    ].sort().at(-1);

    el("ins-fecha").min = fechaMinima;

    el("ins-fecha").max = fechaActual();

    if (
        !el("ins-fecha").value ||
        el("ins-fecha").value < fechaMinima
    ) {

        el("ins-fecha").value = fechaMinima;
    }
}


// ==================================================
// VALIDACIÓN DEL REGISTRO
// ==================================================

function obtenerDatosRegistro() {

    const estudiante =
        estado.estudianteSeleccionado;

    const trayectoria =
        estado.trayectoria;

    const curso = obtenerCurso(
        el("ins-curso").value
    );

    const creditosTexto =
        el("ins-creditos").value;

    const intentosTexto =
        el("ins-intentos").value;

    const creditos = Number(creditosTexto);

    const intentos = Number(intentosTexto);

    const fecha =
        el("ins-fecha").value;

    if (!estudiante || !estudiante.estado) {

        throw new Error(
            "Selecciona un estudiante activo."
        );
    }

    if (
        !trayectoria ||
        trayectoria.estado !== "Activo"
    ) {

        throw new Error(
            "El estudiante debe poseer una trayectoria activa."
        );
    }

    if (!curso || !curso.estado) {

        throw new Error(
            "Selecciona un curso activo."
        );
    }

    if (
        !creditosTexto ||
        !enteroValido(creditos, 1, 32767)
    ) {

        throw new Error(
            "Los créditos cursados deben ser un entero entre 1 y 32767."
        );
    }

    if (
        !intentosTexto ||
        !enteroValido(intentos, 0, 32767)
    ) {

        throw new Error(
            "Los intentos previos deben ser un entero entre 0 y 32767."
        );
    }

    if (!fechaValida(fecha)) {

        throw new Error(
            "Ingresa una fecha de inscripción válida."
        );
    }

    if (fecha > fechaActual()) {

        throw new Error(
            "La fecha de inscripción no puede ser futura."
        );
    }

    if (fecha < trayectoria.fecha_ingreso) {

        throw new Error(
            "La inscripción no puede ser anterior al ingreso del estudiante."
        );
    }

    if (fecha < curso.fecha_inicio_periodo) {

        throw new Error(
            "La inscripción no puede ser anterior al inicio del período académico."
        );
    }

    const duplicado = estado.inscripciones.some(
        inscripcion => {

            const cursoExistente = obtenerCurso(
                inscripcion.id_curso
            );

            return (

                inscripcion.rut_estudiante === estudiante.rut &&

                cursoExistente.id_asignatura === curso.id_asignatura &&

                cursoExistente.id_periodo === curso.id_periodo
            );
        }
    );

    if (duplicado) {

        throw new Error(
            "El estudiante ya posee una inscripción en esta asignatura durante el mismo período académico."
        );
    }

    return {
        id_curso: curso.id_curso,
        rut_estudiante: estudiante.rut,
        creditos_cursados: creditos,
        intentos_previos: intentos,
        fecha_inscripcion: fecha
    };
}


// ==================================================
// REGISTRAR INSCRIPCIÓN
// ==================================================

async function registrarInscripcion(evento) {

    evento.preventDefault();

    if (
        ocupado() ||
        !estado.datosDisponibles ||
        !puedeRegistrar()
    ) {
        return;
    }

    limpiarMensaje();

    let datos;

    try {

        datos = obtenerDatosRegistro();

    } catch (error) {

        mostrarMensaje(
            mensajeError(error),
            "error"
        );

        return;
    }

    const curso = obtenerCurso(datos.id_curso);

    const confirmacion = window.confirm(

        "¿Confirmas el registro de la inscripción?\n\n" +

        `Estudiante: ${estado.estudianteSeleccionado.nombre}\n` +

        `Curso: ${nombreCurso(curso)}\n` +

        `Créditos cursados: ${datos.creditos_cursados}\n` +

        `Intentos previos: ${datos.intentos_previos}\n` +

        `Fecha: ${formatearFecha(datos.fecha_inscripcion)}`
    );

    if (!confirmacion) {
        return;
    }

    estado.guardando = true;

    actualizarInterfaz();

    try {

        await apiRequest(
            ENDPOINT,
            "POST",
            datos
        );

        const actualizado = await cargarDatos();

        if (actualizado) {

            mostrarMensaje(
                "Inscripción registrada correctamente.",
                "success"
            );

        } else {

            mostrarMensaje(
                "La inscripción fue registrada, pero no se pudo actualizar el listado.",
                "error"
            );
        }

    } catch (error) {

        mostrarMensaje(
            `No fue posible registrar la inscripción: ${mensajeError(error)}`,
            "error"
        );

    } finally {

        estado.guardando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// SELECCIÓN DE RETIRO
// ==================================================

function seleccionarRetiro(idInscripcion) {

    if (
        ocupado() ||
        !puedeGestionar() ||
        !estado.datosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    const inscripcion = estado.inscripciones.find(

        registro =>
            registro.id_inscripcion === idInscripcion
    );

    const curso = obtenerCurso(
        inscripcion?.id_curso
    );

    if (
        !inscripcion ||
        !curso ||
        !curso.estado ||
        inscripcion.resultado_academico !== null ||
        inscripcion.fecha_retiro !== null
    ) {

        mostrarMensaje(
            "La inscripción no se encuentra disponible para retiro.",
            "error"
        );

        return;
    }

    estado.retiroSeleccionado = inscripcion;

    el("ins-ret-id").value =
        inscripcion.id_inscripcion;

    el("ins-ret-rut").value =
        inscripcion.rut_estudiante;

    el("ins-ret-estudiante").value =
        inscripcion.nombre_estudiante;

    el("ins-ret-curso").value =
        nombreCurso(curso);

    el("ins-ret-fecha-inscripcion").value =
        formatearFecha(
            inscripcion.fecha_inscripcion
        );

    el("ins-ret-fecha").min =
        inscripcion.fecha_inscripcion;

    el("ins-ret-fecha").max =
        fechaActual();

    el("ins-ret-fecha").value =
        fechaActual();

    actualizarControles();

    el("ins-panel-retiro").scrollIntoView({
        behavior: "smooth",
        block: "start"
    });
}

function limpiarRetiro() {

    estado.retiroSeleccionado = null;

    el("ins-form-retiro").reset();

    el("ins-ret-fecha").removeAttribute("min");

    el("ins-ret-fecha").max =
        fechaActual();

    actualizarControles();
}


// ==================================================
// CONFIRMAR RETIRO
// ==================================================

async function retirarInscripcion(evento) {

    evento.preventDefault();

    if (
        ocupado() ||
        !puedeGestionar() ||
        !estado.datosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    const inscripcion =
        estado.retiroSeleccionado;

    const fecha =
        el("ins-ret-fecha").value;

    const curso = obtenerCurso(
        inscripcion?.id_curso
    );

    if (
        !inscripcion ||
        !curso ||
        !curso.estado ||
        inscripcion.resultado_academico !== null ||
        inscripcion.fecha_retiro !== null
    ) {

        mostrarMensaje(
            "La inscripción no puede retirarse.",
            "error"
        );

        return;
    }

    if (
        !fechaValida(fecha) ||
        fecha < inscripcion.fecha_inscripcion ||
        fecha > fechaActual()
    ) {

        mostrarMensaje(
            "La fecha de retiro debe estar entre la fecha de inscripción y la fecha actual.",
            "error"
        );

        return;
    }

    const confirmacion = window.confirm(

        "¿Confirmas el retiro de la inscripción?\n\n" +

        `Estudiante: ${inscripcion.nombre_estudiante}\n` +

        `Curso: ${nombreCurso(curso)}\n` +

        `Fecha de retiro: ${formatearFecha(fecha)}\n\n` +

        "El resultado académico cambiará a Retirado. Esta operación no puede revertirse desde este módulo."
    );

    if (!confirmacion) {
        return;
    }

    estado.guardando = true;

    actualizarInterfaz();

    try {

        await apiRequest(

            `${ENDPOINT}/${encodeURIComponent(inscripcion.id_inscripcion)}/retirar`,

            "PATCH",

            {
                fecha_retiro: fecha
            }
        );

        const actualizado = await cargarDatos();

        if (actualizado) {

            mostrarMensaje(
                "Inscripción retirada correctamente.",
                "success"
            );

        } else {

            mostrarMensaje(
                "El retiro fue registrado, pero no se pudo actualizar el listado.",
                "error"
            );
        }

    } catch (error) {

        mostrarMensaje(
            `No fue posible retirar la inscripción: ${mensajeError(error)}`,
            "error"
        );

    } finally {

        estado.guardando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// CARGAR DATOS
// ==================================================

async function cargarDatos() {

    if (estado.cargando) {
        return false;
    }

    estado.cargando = true;

    estado.datosDisponibles = false;

    actualizarControles();

    mostrarFilaInformativa(
        "ins-lista",
        11,
        "Consultando inscripciones académicas..."
    );

    el("ins-resultados").textContent =
        "Cargando información...";

    try {

        const [
            cursos,
            inscripciones
        ] = await Promise.all([

            apiRequest(conCarrera("/cursos")),

            apiRequest(conCarrera("/inscripciones"))
        ]);

        const cursosValidados =
            validarCursos(cursos);

        const inscripcionesValidadas =
            validarInscripciones(
                inscripciones,
                cursosValidados
            );

        estado.cursos = cursosValidados;

        estado.inscripciones =
            inscripcionesValidadas;

        estado.datosDisponibles = true;

        actualizarCatalogos();

        limpiarBusqueda();

        limpiarRetiro();

        return true;

    } catch (error) {

        estado.cursos = [];

        estado.inscripciones = [];

        estado.datosDisponibles = false;

        actualizarCatalogos();

        limpiarBusqueda();

        limpiarRetiro();

        mostrarMensaje(
            `No fue posible cargar las inscripciones: ${mensajeError(error)}`,
            "error"
        );

        return false;

    } finally {

        estado.cargando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// EVENTOS
// ==================================================

function registrarEventos() {

    el("ins-filtro").addEventListener(
        "input",
        renderizarInscripciones
    );

    const filtros = [
        "ins-filtro-periodo",
        "ins-filtro-curso",
        "ins-filtro-resultado"
    ];

    for (const id of filtros) {

        el(id).addEventListener(
            "change",
            renderizarInscripciones
        );
    }

    el("ins-limpiar").addEventListener(
        "click",
        limpiarFiltros
    );

    el("ins-actualizar").addEventListener(
        "click",
        async () => {

            if (ocupado()) {
                return;
            }

            limpiarMensaje();

            const actualizado = await cargarDatos();

            if (actualizado) {

                mostrarMensaje(
                    "Listado actualizado correctamente.",
                    "success"
                );
            }
        }
    );

    el("ins-form-busqueda").addEventListener(
        "submit",
        buscarEstudiantes
    );

    el("ins-limpiar-busqueda").addEventListener(
        "click",
        () => {

            limpiarMensaje();

            limpiarBusqueda();
        }
    );

    el("ins-curso").addEventListener(
        "change",
        actualizarCursoSeleccionado
    );

    el("ins-nuevo").addEventListener(
        "click",
        () => {

            limpiarMensaje();

            limpiarRegistro();

            el("ins-panel-busqueda").scrollIntoView({
                behavior: "smooth",
                block: "start"
            });
        }
    );

    el("ins-form-registro").addEventListener(
        "submit",
        registrarInscripcion
    );

    el("ins-ret-cancelar").addEventListener(
        "click",
        () => {

            limpiarMensaje();

            limpiarRetiro();
        }
    );

    el("ins-form-retiro").addEventListener(
        "submit",
        retirarInscripcion
    );
}


// ==================================================
// INICIALIZACIÓN
// ==================================================

async function iniciarModulo() {

    const sesion = await inicializarSesion({

        permisos: [
            "inscripciones:ver",
            "cursos:ver"
        ],

        roles: [
            "Personal"
        ]
    });

    if (!sesion) {
        return;
    }

    renderSidebar("inscripciones");

    obtenerElementos();

    registrarEventos();

    actualizarControles();

    verificarConexion();

    montarFiltroCarrera(
        el("ins-filtro").closest(".form-grid"),
        cargarDatos
    );

    const cargado = await cargarDatos();

    if (cargado) {

        mostrarMensaje(
            "Información de inscripciones cargada correctamente.",
            "success"
        );
    }
}

iniciarModulo().catch(error => {

    console.error(
        "Error al inicializar el módulo de inscripciones:",
        error
    );

    const contenedor = document.getElementById(
        "ins-mensaje"
    );

    if (contenedor) {

        contenedor.textContent =
            `No fue posible iniciar el módulo: ${mensajeError(error)}`;

        contenedor.className = "mensaje-api error";

        contenedor.hidden = false;
    }
});
