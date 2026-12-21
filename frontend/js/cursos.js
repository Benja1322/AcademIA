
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

const ENDPOINT = "/cursos";

const PERMISOS = {
    ver: "cursos:ver",
    crear: "cursos:crear",
    editar: "cursos:editar",
    cerrar: "cursos:cerrar"
};

const estado = {
    cursos: [],
    periodos: [],
    asignaturas: [],
    docentes: [],
    cursoSeleccionado: null,
    cargando: false,
    guardando: false,
    datosDisponibles: false
};

const elementos = {};


// ==================================================
// REFERENCIAS HTML
// ==================================================

function obtenerElementos() {

    const ids = [
        "cur-mensaje",
        "cur-panel-lista",
        "cur-filtro",
        "cur-filtro-periodo",
        "cur-filtro-asignatura",
        "cur-filtro-docente",
        "cur-filtro-estado",
        "cur-limpiar",
        "cur-actualizar",
        "cur-resultados",
        "cur-lista",
        "cur-panel-editor",
        "cur-titulo",
        "cur-descripcion",
        "cur-form",
        "cur-id",
        "cur-asignatura",
        "cur-periodo",
        "cur-paralelo",
        "cur-docente",
        "cur-estado",
        "cur-nuevo",
        "cur-guardar"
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

function puedeCrear() {

    return esPersonalAcademico() &&
        tienePermiso(PERMISOS.crear);
}

function puedeEditar() {

    return esPersonalAcademico() &&
        tienePermiso(PERMISOS.editar);
}

function puedeCerrar() {

    return esPersonalAcademico() &&
        tienePermiso(PERMISOS.cerrar);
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

function convertirEstado(valor) {

    if (valor === true || valor === "true") {
        return true;
    }

    if (valor === false || valor === "false") {
        return false;
    }

    throw new Error(
        "Se recibió un estado de curso inválido."
    );
}

function paraleloValido(valor) {

    return Number.isInteger(valor) &&
        valor >= 1 &&
        valor <= 32767;
}

function rutValido(valor) {

    return typeof valor === "string" &&
        /^\d{7,8}-[\dKk]$/.test(valor);
}

function codigoPeriodo(fecha, semestre) {

    return `${fecha.slice(0, 4)}-${semestre}`;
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


// ==================================================
// VALIDACIÓN DE RESPUESTAS DEL BACKEND
// ==================================================

function validarPeriodos(datos) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de períodos no es válida."
        );
    }

    const periodos = datos.map(periodo => {

        if (!periodo || typeof periodo !== "object") {
            throw new Error("Período inválido.");
        }

        const semestre = Number(periodo.semestre);

        if (
            !identificadorValido(periodo.id_periodo) ||
            !fechaValida(periodo.fecha_inicio) ||
            ![1, 2].includes(semestre)
        ) {
            throw new Error(
                "Se recibió un período académico inválido."
            );
        }

        return {
            id_periodo: String(periodo.id_periodo),
            fecha_inicio: periodo.fecha_inicio,
            semestre
        };
    });

    validarUnicidad(periodos, "id_periodo");

    return periodos;
}


function validarAsignaturas(datos) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de asignaturas no es válida."
        );
    }

    const asignaturas = datos.map(asignatura => {

        if (
            !asignatura ||
            !textoValido(asignatura.id_asignatura) ||
            !textoValido(asignatura.nombre)
        ) {
            throw new Error(
                "Se recibió una asignatura inválida."
            );
        }

        return {
            id_asignatura: asignatura.id_asignatura,
            nombre: asignatura.nombre
        };
    });

    validarUnicidad(
        asignaturas,
        "id_asignatura"
    );

    return asignaturas;
}


function validarDocentes(datos) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de docentes no es válida."
        );
    }

    const docentes = datos.map(docente => {

        if (
            !docente ||
            !rutValido(docente.rut) ||
            !textoValido(docente.nombre_docente)
        ) {
            throw new Error(
                "Se recibió un docente inválido."
            );
        }

        return {
            rut: docente.rut.toUpperCase(),
            nombre_docente: docente.nombre_docente
        };
    });

    validarUnicidad(docentes, "rut");

    return docentes;
}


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
            !rutValido(curso.rut_funcionario) ||
            !textoValido(curso.nombre_docente) ||
            !fechaValida(curso.fecha_inicio_periodo) ||
            ![1, 2].includes(semestre) ||
            !paraleloValido(paralelo)
        ) {
            throw new Error(
                "Se recibió un curso académico inválido."
            );
        }

        return {
            id_curso: String(curso.id_curso),
            id_asignatura: curso.id_asignatura,
            nombre_asignatura: curso.nombre_asignatura,
            id_periodo: String(curso.id_periodo),
            fecha_inicio_periodo: curso.fecha_inicio_periodo,
            semestre_periodo: semestre,
            paralelo,
            rut_funcionario: curso.rut_funcionario.toUpperCase(),
            nombre_docente: curso.nombre_docente,
            estado: convertirEstado(curso.estado)
        };
    });

    validarUnicidad(cursos, "id_curso");

    return cursos;
}


// ==================================================
// MENSAJES DE INTERFAZ
// ==================================================

function mostrarMensaje(mensaje, tipo = "info") {

    const contenedor = el("cur-mensaje");

    contenedor.textContent = mensaje;

    contenedor.className = `mensaje-api ${tipo}`;

    contenedor.hidden = false;

    contenedor.setAttribute(
        "role",
        tipo === "error" ? "alert" : "status"
    );
}

function limpiarMensaje() {

    const contenedor = el("cur-mensaje");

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

        indicador.textContent = "Conexión disponible";

    } catch {

        indicador.textContent = "Conexión no disponible";
    }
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

    const valorAnterior = select.value;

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

    const existe = Array.from(
        select.options
    ).some(opcion => {

        return opcion.value === valorAnterior;
    });

    select.value = existe
        ? valorAnterior
        : "";
}


function actualizarCatalogos() {

    const periodos = [...estado.periodos].sort(
        (a, b) => {

            return b.fecha_inicio.localeCompare(
                a.fecha_inicio
            ) || b.semestre - a.semestre;
        }
    );

    const asignaturas = [...estado.asignaturas].sort(
        (a, b) => {

            return a.nombre.localeCompare(
                b.nombre,
                "es"
            );
        }
    );

    const docentes = [...estado.docentes].sort(
        (a, b) => {

            return a.nombre_docente.localeCompare(
                b.nombre_docente,
                "es"
            );
        }
    );

    const textoPeriodo = periodo => {

        return codigoPeriodo(
            periodo.fecha_inicio,
            periodo.semestre
        );
    };

    const textoAsignatura = asignatura => {

        return `${asignatura.id_asignatura} - ${asignatura.nombre}`;
    };

    const textoDocente = docente => {

        return `${docente.nombre_docente} (${docente.rut})`;
    };


    // Catálogos del formulario.

    llenarSelect(
        el("cur-periodo"),
        periodos,
        periodo => periodo.id_periodo,
        textoPeriodo,
        "Seleccionar período académico"
    );

    llenarSelect(
        el("cur-asignatura"),
        asignaturas,
        asignatura => asignatura.id_asignatura,
        textoAsignatura,
        "Seleccionar asignatura"
    );

    llenarSelect(
        el("cur-docente"),
        docentes,
        docente => docente.rut,
        textoDocente,
        "Seleccionar docente"
    );


    // Catálogos de filtros.

    llenarSelect(
        el("cur-filtro-periodo"),
        periodos,
        periodo => periodo.id_periodo,
        textoPeriodo,
        "Todos los períodos"
    );

    llenarSelect(
        el("cur-filtro-asignatura"),
        asignaturas,
        asignatura => asignatura.id_asignatura,
        textoAsignatura,
        "Todas las asignaturas"
    );


    // Incluye docentes históricos para consultar
    // cursos cerrados o docentes inactivos.

    const docentesFiltro = new Map();

    for (const docente of docentes) {

        docentesFiltro.set(
            docente.rut,
            docente
        );
    }

    for (const curso of estado.cursos) {

        if (!docentesFiltro.has(curso.rut_funcionario)) {

            docentesFiltro.set(
                curso.rut_funcionario,
                {
                    rut: curso.rut_funcionario,
                    nombre_docente: curso.nombre_docente
                }
            );
        }
    }

    const docentesHistoricos = Array.from(
        docentesFiltro.values()
    ).sort((a, b) => {

        return a.nombre_docente.localeCompare(
            b.nombre_docente,
            "es"
        );
    });

    llenarSelect(
        el("cur-filtro-docente"),
        docentesHistoricos,
        docente => docente.rut,
        textoDocente,
        "Todos los docentes"
    );
}


// ==================================================
// FILTROS
// ==================================================

function obtenerCursosFiltrados() {

    const busqueda = normalizarTexto(
        el("cur-filtro").value
    );

    const periodo = el(
        "cur-filtro-periodo"
    ).value;

    const asignatura = el(
        "cur-filtro-asignatura"
    ).value;

    const docente = el(
        "cur-filtro-docente"
    ).value;

    const estadoFiltro = el(
        "cur-filtro-estado"
    ).value;

    return estado.cursos.filter(curso => {

        const texto = normalizarTexto([

            curso.id_curso,
            curso.id_asignatura,
            curso.nombre_asignatura,
            curso.nombre_docente,
            curso.rut_funcionario,

            codigoPeriodo(
                curso.fecha_inicio_periodo,
                curso.semestre_periodo
            ),

            `Paralelo ${curso.paralelo}`

        ].join(" "));

        const coincideBusqueda =
            !busqueda ||
            texto.includes(busqueda);

        const coincidePeriodo =
            !periodo ||
            curso.id_periodo === periodo;

        const coincideAsignatura =
            !asignatura ||
            curso.id_asignatura === asignatura;

        const coincideDocente =
            !docente ||
            curso.rut_funcionario === docente;

        const coincideEstado =
            !estadoFiltro ||
            String(curso.estado) === estadoFiltro;

        return coincideBusqueda &&
            coincidePeriodo &&
            coincideAsignatura &&
            coincideDocente &&
            coincideEstado;
    });
}


function limpiarFiltros() {

    el("cur-filtro").value = "";

    el("cur-filtro-periodo").value = "";

    el("cur-filtro-asignatura").value = "";

    el("cur-filtro-docente").value = "";

    el("cur-filtro-estado").value = "";

    renderizarCursos();
}


// ==================================================
// TABLA DE CURSOS
// ==================================================

function crearCelda(fila, contenido) {

    const celda = document.createElement("td");

    celda.textContent = String(contenido ?? "");

    fila.appendChild(celda);

    return celda;
}


function mostrarFilaInformativa(mensaje) {

    const tbody = el("cur-lista");

    tbody.replaceChildren();

    const fila = document.createElement("tr");

    const celda = document.createElement("td");

    celda.colSpan = 7;

    celda.textContent = mensaje;

    fila.appendChild(celda);

    tbody.appendChild(fila);
}


function crearBotonAccion(
    texto,
    clase,
    accion
) {

    const boton = document.createElement("button");

    boton.type = "button";

    boton.className = `btn btn-sm ${clase}`;

    boton.textContent = texto;

    boton.disabled =
        estado.cargando ||
        estado.guardando ||
        !estado.datosDisponibles;

    boton.addEventListener(
        "click",
        accion
    );

    return boton;
}


function renderizarCursos() {

    const tbody = el("cur-lista");

    if (!estado.datosDisponibles) {

        mostrarFilaInformativa(
            "No hay datos disponibles para consultar."
        );

        el("cur-resultados").textContent =
            "Listado no disponible.";

        return;
    }

    const cursos = obtenerCursosFiltrados().sort(
        (a, b) => {

            return b.fecha_inicio_periodo.localeCompare(
                a.fecha_inicio_periodo
            ) ||

            a.nombre_asignatura.localeCompare(
                b.nombre_asignatura,
                "es"
            ) ||

            a.paralelo - b.paralelo ||

            Number(a.id_curso) - Number(b.id_curso);
        }
    );

    tbody.replaceChildren();

    el("cur-resultados").textContent =
        `Mostrando ${cursos.length} de ${estado.cursos.length} cursos.`;

    if (cursos.length === 0) {

        mostrarFilaInformativa(
            "No se encontraron cursos con los filtros seleccionados."
        );

        return;
    }

    for (const curso of cursos) {

        const fila = document.createElement("tr");

        crearCelda(
            fila,
            curso.id_curso
        );

        crearCelda(
            fila,
            `${curso.id_asignatura} - ${curso.nombre_asignatura}`
        );

        crearCelda(
            fila,
            codigoPeriodo(
                curso.fecha_inicio_periodo,
                curso.semestre_periodo
            )
        );

        crearCelda(
            fila,
            curso.paralelo
        );

        crearCelda(
            fila,
            curso.nombre_docente
        );

        crearCelda(
            fila,
            curso.estado ? "Activo" : "Cerrado"
        );

        const acciones = document.createElement("td");

        const contenedor = document.createElement("div");

        contenedor.className = "form-actions";

        if (curso.estado) {

            if (puedeEditar()) {

                contenedor.appendChild(

                    crearBotonAccion(
                        "Modificar",
                        "btn-outline",
                        () => seleccionarCurso(
                            curso.id_curso
                        )
                    )
                );
            }

            if (puedeCerrar()) {

                contenedor.appendChild(

                    crearBotonAccion(
                        "Cerrar curso",
                        "btn-outline",
                        () => cerrarCurso(
                            curso.id_curso
                        )
                    )
                );
            }
        }

        if (!contenedor.childElementCount) {

            contenedor.textContent = "Sin acciones";
        }

        acciones.appendChild(contenedor);

        fila.appendChild(acciones);

        tbody.appendChild(fila);
    }
}


// ==================================================
// ESTADO DE CONTROLES
// ==================================================

function catalogosDisponibles() {

    return estado.periodos.length > 0 &&
        estado.asignaturas.length > 0 &&
        estado.docentes.length > 0;
}


function actualizarControles() {

    const ocupado =
        estado.cargando ||
        estado.guardando;

    const consultar =
        puedeConsultar() &&
        estado.datosDisponibles &&
        !ocupado;

    const filtros = [
        "cur-filtro",
        "cur-filtro-periodo",
        "cur-filtro-asignatura",
        "cur-filtro-docente",
        "cur-filtro-estado",
        "cur-limpiar"
    ];

    for (const id of filtros) {

        el(id).disabled = !consultar;
    }

    el("cur-actualizar").disabled =
        ocupado || !puedeConsultar();

    const seleccionado = estado.cursoSeleccionado;

    const mostrarEditor =
        puedeCrear() || puedeEditar();

    el("cur-panel-editor").hidden =
        !mostrarEditor;

    const permisoEdicion = seleccionado
        ? puedeEditar() && seleccionado.estado
        : puedeCrear();

    const habilitarFormulario =
        !ocupado &&
        estado.datosDisponibles &&
        catalogosDisponibles() &&
        permisoEdicion;

    const campos = [
        "cur-asignatura",
        "cur-periodo",
        "cur-paralelo",
        "cur-docente",
        "cur-guardar"
    ];

    for (const id of campos) {

        el(id).disabled =
            !habilitarFormulario;
    }

    el("cur-nuevo").disabled =
        ocupado ||
        !estado.datosDisponibles ||
        !puedeCrear();
}


// ==================================================
// FORMULARIO
// ==================================================

function limpiarFormulario() {

    estado.cursoSeleccionado = null;

    el("cur-form").reset();

    el("cur-id").value = "";

    el("cur-asignatura").value = "";

    el("cur-periodo").value = "";

    el("cur-paralelo").value = "1";

    el("cur-docente").value = "";

    el("cur-estado").value = "Activo";

    el("cur-titulo").textContent =
        "Registrar curso académico";

    el("cur-descripcion").textContent =
        "Completa los datos para registrar un nuevo curso académico.";

    el("cur-guardar").textContent =
        "Registrar curso";

    actualizarControles();
}


function seleccionarCurso(idCurso) {

    if (
        !puedeEditar() ||
        estado.cargando ||
        estado.guardando ||
        !estado.datosDisponibles
    ) {
        return;
    }

    const curso = estado.cursos.find(
        registro => registro.id_curso === idCurso
    );

    if (!curso || !curso.estado) {

        mostrarMensaje(
            "Solo pueden modificarse cursos activos.",
            "error"
        );

        return;
    }

    limpiarMensaje();

    estado.cursoSeleccionado = curso;

    el("cur-id").value = curso.id_curso;

    el("cur-asignatura").value =
        curso.id_asignatura;

    el("cur-periodo").value =
        curso.id_periodo;

    el("cur-paralelo").value =
        String(curso.paralelo);

    el("cur-docente").value =
        curso.rut_funcionario;

    el("cur-estado").value = "Activo";

    el("cur-titulo").textContent =
        "Modificar curso académico";

    el("cur-descripcion").textContent =
        `Modificando el curso ${curso.id_curso}.`;

    el("cur-guardar").textContent =
        "Guardar modificaciones";

    actualizarControles();

    el("cur-panel-editor").scrollIntoView({
        behavior: "smooth",
        block: "start"
    });

    if (!el("cur-docente").value) {

        mostrarMensaje(
            "El docente actual no está disponible. Selecciona un docente habilitado.",
            "error"
        );
    }
}


// ==================================================
// VALIDACIÓN DEL FORMULARIO
// ==================================================

function obtenerDatosFormulario() {

    const idAsignatura = el(
        "cur-asignatura"
    ).value;

    const idPeriodo = el(
        "cur-periodo"
    ).value;

    const paralelo = Number(
        el("cur-paralelo").value
    );

    const rutDocente = el(
        "cur-docente"
    ).value;

    if (
        !estado.asignaturas.some(
            asignatura =>
                asignatura.id_asignatura === idAsignatura
        )
    ) {

        throw new Error(
            "Selecciona una asignatura válida."
        );
    }

    if (
        !identificadorValido(idPeriodo) ||
        !estado.periodos.some(
            periodo => periodo.id_periodo === idPeriodo
        )
    ) {

        throw new Error(
            "Selecciona un período académico válido."
        );
    }

    if (!paraleloValido(paralelo)) {

        throw new Error(
            "El paralelo debe ser un número entero entre 1 y 32767."
        );
    }

    if (
        !rutValido(rutDocente) ||
        !estado.docentes.some(
            docente => docente.rut === rutDocente
        )
    ) {

        throw new Error(
            "Selecciona un docente disponible."
        );
    }

    const duplicado = estado.cursos.some(curso => {

        return curso.id_curso !==
            estado.cursoSeleccionado?.id_curso &&

            curso.id_asignatura === idAsignatura &&

            curso.id_periodo === idPeriodo &&

            curso.paralelo === paralelo;
    });

    if (duplicado) {

        throw new Error(
            "Ya existe un curso para esta asignatura, período y paralelo."
        );
    }

    return {
        id_asignatura: idAsignatura,
        id_periodo: idPeriodo,
        paralelo,
        rut_funcionario: rutDocente
    };
}


function existenCambios(datos, curso) {

    return datos.id_asignatura !== curso.id_asignatura ||

        datos.id_periodo !== curso.id_periodo ||

        datos.paralelo !== curso.paralelo ||

        datos.rut_funcionario !== curso.rut_funcionario;
}


// ==================================================
// CARGAR INFORMACIÓN
// ==================================================

async function cargarDatos() {

    if (estado.cargando) {
        return false;
    }

    estado.cargando = true;

    estado.datosDisponibles = false;

    actualizarControles();

    mostrarFilaInformativa(
        "Consultando cursos académicos..."
    );

    el("cur-resultados").textContent =
        "Cargando información...";

    try {

        const [
            cursos,
            periodos,
            asignaturas,
            docentes
        ] = await Promise.all([

            apiRequest(conCarrera("/cursos")),

            apiRequest("/periodos"),

            apiRequest("/asignaturas"),

            apiRequest("/docentes")
        ]);

        const cursosValidados =
            validarCursos(cursos);

        const periodosValidados =
            validarPeriodos(periodos);

        const asignaturasValidadas =
            validarAsignaturas(asignaturas);

        const docentesValidados =
            validarDocentes(docentes);

        estado.cursos = cursosValidados;

        estado.periodos = periodosValidados;

        estado.asignaturas = asignaturasValidadas;

        estado.docentes = docentesValidados;

        estado.datosDisponibles = true;

        actualizarCatalogos();

        limpiarFormulario();

        return true;

    } catch (error) {

        estado.cursos = [];

        estado.periodos = [];

        estado.asignaturas = [];

        estado.docentes = [];

        estado.cursoSeleccionado = null;

        estado.datosDisponibles = false;

        actualizarCatalogos();

        limpiarFormulario();

        mostrarMensaje(
            `No fue posible cargar la información: ${mensajeError(error)}`,
            "error"
        );

        return false;

    } finally {

        estado.cargando = false;

        actualizarControles();

        renderizarCursos();
    }
}


// ==================================================
// REGISTRAR Y MODIFICAR CURSOS
// ==================================================

async function guardarCurso(evento) {

    evento.preventDefault();

    if (
        estado.guardando ||
        estado.cargando ||
        !estado.datosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    const curso = estado.cursoSeleccionado;

    const editando = curso !== null;

    if (
        (editando && !puedeEditar()) ||
        (!editando && !puedeCrear())
    ) {

        mostrarMensaje(
            "No tienes permisos para realizar esta operación.",
            "error"
        );

        return;
    }

    let datos;

    try {

        if (editando && !curso.estado) {

            throw new Error(
                "No se puede modificar un curso cerrado."
            );
        }

        datos = obtenerDatosFormulario();

        if (
            editando &&
            !existenCambios(datos, curso)
        ) {

            throw new Error(
                "No se han realizado modificaciones."
            );
        }

    } catch (error) {

        mostrarMensaje(
            mensajeError(error),
            "error"
        );

        return;
    }

    const confirmacion = editando

        ? `¿Confirmas la modificación del curso ${curso.id_curso}?`

        : "¿Confirmas el registro del nuevo curso académico?";

    if (!window.confirm(confirmacion)) {
        return;
    }

    estado.guardando = true;

    actualizarControles();

    renderizarCursos();

    try {

        if (editando) {

            await apiRequest(

                `${ENDPOINT}/${encodeURIComponent(curso.id_curso)}`,

                "PUT",

                datos
            );

        } else {

            await apiRequest(

                ENDPOINT,

                "POST",

                datos
            );
        }

        const mensaje = editando

            ? "Curso modificado correctamente."

            : "Curso registrado correctamente.";

        const actualizado = await cargarDatos();

        if (actualizado) {

            mostrarMensaje(
                mensaje,
                "success"
            );

        } else {

            mostrarMensaje(
                `${mensaje} No fue posible actualizar el listado. Utiliza el botón Actualizar listado.`,
                "error"
            );
        }

    } catch (error) {

        mostrarMensaje(
            `No fue posible guardar el curso: ${mensajeError(error)}`,
            "error"
        );

    } finally {

        estado.guardando = false;

        actualizarControles();

        renderizarCursos();
    }
}


// ==================================================
// CIERRE DE CURSOS
// ==================================================

async function cerrarCurso(idCurso) {

    if (
        estado.guardando ||
        estado.cargando ||
        !estado.datosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    if (!puedeCerrar()) {

        mostrarMensaje(
            "No tienes permisos para cerrar cursos.",
            "error"
        );

        return;
    }

    const curso = estado.cursos.find(
        registro => registro.id_curso === idCurso
    );

    if (!curso || !curso.estado) {

        mostrarMensaje(
            "El curso no existe o ya se encuentra cerrado.",
            "error"
        );

        return;
    }

    const confirmacion = window.confirm(

        `¿Confirmas el cierre del curso ${curso.id_curso}?\n\n` +

        `Asignatura: ${curso.nombre_asignatura}\n` +

        `Período: ${codigoPeriodo(
            curso.fecha_inicio_periodo,
            curso.semestre_periodo
        )}\n` +

        `Paralelo: ${curso.paralelo}\n\n` +

        "El cierre es irreversible y determinará los resultados académicos de las inscripciones.\n\n" +

        "El backend verificará que se cumplan todas las condiciones académicas."
    );

    if (!confirmacion) {
        return;
    }

    estado.guardando = true;

    actualizarControles();

    renderizarCursos();

    try {

        await apiRequest(

            `${ENDPOINT}/${encodeURIComponent(idCurso)}/cerrar`,

            "PATCH"
        );

        const actualizado = await cargarDatos();

        if (actualizado) {

            mostrarMensaje(
                "Curso cerrado correctamente.",
                "success"
            );

        } else {

            mostrarMensaje(
                "El curso fue cerrado, pero no se pudo actualizar el listado.",
                "error"
            );
        }

    } catch (error) {

        mostrarMensaje(
            `No fue posible cerrar el curso: ${mensajeError(error)}`,
            "error"
        );

    } finally {

        estado.guardando = false;

        actualizarControles();

        renderizarCursos();
    }
}


// ==================================================
// EVENTOS
// ==================================================

function registrarEventos() {

    el("cur-filtro").addEventListener(
        "input",
        renderizarCursos
    );

    const filtros = [
        "cur-filtro-periodo",
        "cur-filtro-asignatura",
        "cur-filtro-docente",
        "cur-filtro-estado"
    ];

    for (const id of filtros) {

        el(id).addEventListener(
            "change",
            renderizarCursos
        );
    }

    el("cur-limpiar").addEventListener(
        "click",
        limpiarFiltros
    );

    el("cur-actualizar").addEventListener(
        "click",
        async () => {

            limpiarMensaje();

            const actualizado = await cargarDatos();

            if (actualizado) {

                mostrarMensaje(
                    "Listado de cursos actualizado correctamente.",
                    "success"
                );
            }
        }
    );

    el("cur-nuevo").addEventListener(
        "click",
        () => {

            limpiarMensaje();

            limpiarFormulario();
        }
    );

    el("cur-form").addEventListener(
        "submit",
        guardarCurso
    );
}


// ==================================================
// INICIALIZACIÓN
// ==================================================

async function iniciarModulo() {

    const sesion = await inicializarSesion({

        permisos: [
            "cursos:ver",
            "periodos:ver",
            "ramos:ver"
        ],

        roles: [
            "Personal"
        ]
    });

    if (!sesion) {
        return;
    }

    renderSidebar("cursos");

    obtenerElementos();

    registrarEventos();

    actualizarControles();

    verificarConexion();

    montarFiltroCarrera(
        el("cur-filtro").closest(".form-grid"),
        cargarDatos
    );

    const cargado = await cargarDatos();

    if (cargado) {

        if (!catalogosDisponibles()) {

            mostrarMensaje(
                "El listado está disponible, pero faltan asignaturas, períodos o docentes para registrar cursos.",
                "info"
            );

        } else {

            mostrarMensaje(
                "Información de cursos cargada correctamente.",
                "success"
            );
        }
    }
}

iniciarModulo().catch(error => {

    console.error(
        "Error al inicializar el módulo de cursos:",
        error
    );

    const contenedor = document.getElementById(
        "cur-mensaje"
    );

    if (contenedor) {

        contenedor.textContent =
            `No fue posible iniciar el módulo: ${mensajeError(error)}`;

        contenedor.className = "mensaje-api error";

        contenedor.hidden = false;
    }
});
