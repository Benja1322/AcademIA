
import {
    apiRequest,
    tienePermiso,
    esPersonalAcademico
} from "./api.js";

import { inicializarSesion } from "./sesion.js";
import { renderSidebar } from "./sidebar.js";


// ==================================================
// CONFIGURACIÓN
// ==================================================

const ENDPOINT = "/evaluaciones";

const PERMISOS = {
    ver: "evaluaciones:ver",
    crear: "evaluaciones:crear",
    editar: "evaluaciones:editar",
    eliminar: "evaluaciones:eliminar"
};

const estado = {
    cursos: [],
    evaluaciones: [],
    cursoSeleccionado: null,
    evaluacionSeleccionada: null,
    cargando: false,
    guardando: false,
    catalogosDisponibles: false,
    evaluacionesDisponibles: false
};

const elementos = {};


// ==================================================
// REFERENCIAS HTML
// ==================================================

function obtenerElementos() {

    const ids = [
        "eva-mensaje",
        "eva-panel-curso",
        "eva-filtro-periodo",
        "eva-filtro-estado",
        "eva-curso",
        "eva-docente",
        "eva-periodo",
        "eva-estado-curso",
        "eva-limpiar-curso",
        "eva-actualizar",

        "eva-panel-resumen",
        "eva-total",
        "eva-ponderacion-total",
        "eva-ponderacion-disponible",
        "eva-distribucion",
        "eva-barra-ponderacion",

        "eva-panel-lista",
        "eva-filtro",
        "eva-filtro-tipo",
        "eva-limpiar-filtros",
        "eva-resultados",
        "eva-lista",

        "eva-panel-editor",
        "eva-titulo",
        "eva-descripcion",
        "eva-form",
        "eva-id",
        "eva-nombre",
        "eva-tipo",
        "eva-ponderacion",
        "eva-ayuda-ponderacion",
        "eva-fecha-inicio",
        "eva-fecha-fin",
        "eva-nuevo",
        "eva-guardar"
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

function puedeEliminar() {

    return esPersonalAcademico() &&
        tienePermiso(PERMISOS.eliminar);
}

function ocupado() {

    return estado.cargando ||
        estado.guardando;
}

function cursoEditable() {

    return estado.catalogosDisponibles &&
        estado.evaluacionesDisponibles &&
        estado.cursoSeleccionado?.estado === true;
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
                `Se recibió un identificador duplicado: ${valor}.`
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


// ==================================================
// PONDERACIONES
// ==================================================

// Se trabaja con centésimas enteras para evitar
// errores de precisión de los números decimales.
//
// Ejemplo:
// 30.25 % = 3025 centésimas.
// 100 %   = 10000 centésimas.

function convertirPonderacion(valor) {

    const texto = String(valor ?? "").trim();

    if (!/^\d{1,3}(\.\d{1,2})?$/.test(texto)) {

        throw new Error(
            "La ponderación debe contener hasta dos decimales."
        );
    }

    const [entero, decimal = ""] =
        texto.split(".");

    const unidades =

        Number(entero) * 100 +

        Number(decimal.padEnd(2, "0"));

    if (
        !Number.isInteger(unidades) ||
        unidades < 0 ||
        unidades > 10000
    ) {

        throw new Error(
            "La ponderación debe estar entre 0 y 100."
        );
    }

    return unidades;
}

function decimalPonderacion(unidades) {

    return (unidades / 100).toFixed(2);
}

function formatearPonderacion(unidades) {

    return `${decimalPonderacion(unidades)} %`;
}

function ponderacionAcumulada() {

    return estado.evaluaciones.reduce(

        (total, evaluacion) =>

            total + evaluacion.ponderacionUnidades,

        0
    );
}

function ponderacionDisponible(idExcluir = null) {

    const acumulada = estado.evaluaciones

        .filter(evaluacion =>

            evaluacion.id_evaluacion !== idExcluir
        )

        .reduce(

            (total, evaluacion) =>

                total + evaluacion.ponderacionUnidades,

            0
        );

    return 10000 - acumulada;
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

            throw new Error(
                "Se recibió un curso inválido."
            );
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
            !Number.isInteger(paralelo) ||
            paralelo < 1 ||
            paralelo > 32767
        ) {

            throw new Error(
                "Se recibió un curso académico inválido."
            );
        }

        return {
            id_curso: String(curso.id_curso),

            id_periodo: String(curso.id_periodo),

            id_asignatura: curso.id_asignatura,

            nombre_asignatura:
                curso.nombre_asignatura,

            nombre_docente:
                curso.nombre_docente,

            fecha_inicio_periodo:
                curso.fecha_inicio_periodo,

            semestre_periodo: semestre,

            paralelo,

            estado: convertirEstado(curso.estado)
        };
    });

    validarUnicidad(cursos, "id_curso");

    return cursos;
}


// ==================================================
// VALIDACIÓN DE EVALUACIONES
// ==================================================

function validarEvaluaciones(datos, curso) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de evaluaciones no es válida."
        );
    }

    const evaluaciones = datos.map(evaluacion => {

        if (
            !evaluacion ||
            typeof evaluacion !== "object"
        ) {

            throw new Error(
                "Se recibió una evaluación inválida."
            );
        }

        if (
            !identificadorValido(
                evaluacion.id_evaluacion
            ) ||

            String(evaluacion.id_curso) !==
                curso.id_curso ||

            evaluacion.id_asignatura !==
                curso.id_asignatura ||

            !textoValido(
                evaluacion.nombre_asignatura
            ) ||

            !textoValido(evaluacion.nombre) ||

            !textoValido(
                evaluacion.tipo_evaluacion
            ) ||

            !fechaValida(
                evaluacion.fecha_inicio
            ) ||

            !fechaValida(
                evaluacion.fecha_fin
            ) ||

            evaluacion.fecha_inicio <
                curso.fecha_inicio_periodo ||

            evaluacion.fecha_fin <
                evaluacion.fecha_inicio
        ) {

            throw new Error(
                "Se recibió una evaluación académica inválida."
            );
        }

        return {
            id_evaluacion:
                String(evaluacion.id_evaluacion),

            id_curso:
                String(evaluacion.id_curso),

            nombre: evaluacion.nombre,

            tipo_evaluacion:
                evaluacion.tipo_evaluacion,

            fecha_inicio:
                evaluacion.fecha_inicio,

            fecha_fin:
                evaluacion.fecha_fin,

            ponderacionUnidades:
                convertirPonderacion(
                    evaluacion.ponderacion
                )
        };
    });

    validarUnicidad(
        evaluaciones,
        "id_evaluacion"
    );

    const total = evaluaciones.reduce(

        (suma, evaluacion) =>

            suma + evaluacion.ponderacionUnidades,

        0
    );

    if (total > 10000) {

        throw new Error(
            "Las ponderaciones del curso superan el 100 %."
        );
    }

    return evaluaciones;
}


// ==================================================
// MENSAJES
// ==================================================

function mostrarMensaje(mensaje, tipo = "info") {

    const contenedor = el("eva-mensaje");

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

    const contenedor = el("eva-mensaje");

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
// FUNCIONES DE TABLAS Y SELECTORES
// ==================================================

function crearCelda(fila, contenido) {

    const celda = document.createElement("td");

    celda.textContent = String(contenido ?? "");

    fila.appendChild(celda);

    return celda;
}

function mostrarFilaInformativa(mensaje) {

    const tbody = el("eva-lista");

    tbody.replaceChildren();

    const fila = document.createElement("tr");

    const celda = crearCelda(fila, mensaje);

    celda.colSpan = 7;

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

    agregarOpcion(select, "", textoInicial);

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


// ==================================================
// CATÁLOGO DE CURSOS
// ==================================================

function actualizarPeriodos() {

    const cursos = [...estado.cursos].sort(

        (a, b) =>

            b.fecha_inicio_periodo.localeCompare(
                a.fecha_inicio_periodo
            )
    );

    const periodos = new Map();

    for (const curso of cursos) {

        periodos.set(
            curso.id_periodo,
            codigoPeriodo(curso)
        );
    }

    llenarSelect(

        el("eva-filtro-periodo"),

        Array.from(periodos.entries()),

        periodo => periodo[0],

        periodo => periodo[1],

        "Todos los períodos"
    );
}

function actualizarSelectorCursos() {

    const periodo =
        el("eva-filtro-periodo").value;

    const estadoCurso =
        el("eva-filtro-estado").value;

    const cursos = estado.cursos

        .filter(curso => {

            const coincidePeriodo =

                !periodo ||

                curso.id_periodo === periodo;

            const coincideEstado =

                !estadoCurso ||

                (
                    estadoCurso === "Activo" &&
                    curso.estado
                ) ||

                (
                    estadoCurso === "Cerrado" &&
                    !curso.estado
                );

            return coincidePeriodo &&
                coincideEstado;
        })

        .sort(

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

    llenarSelect(

        el("eva-curso"),

        cursos,

        curso => curso.id_curso,

        curso =>

            `${nombreCurso(curso)} | ${curso.estado ? "Activo" : "Cerrado"}`,

        "Seleccionar curso"
    );
}

function mostrarDatosCurso() {

    const curso = estado.cursoSeleccionado;

    el("eva-docente").value =
        curso?.nombre_docente ?? "";

    el("eva-periodo").value =

        curso ? codigoPeriodo(curso) : "";

    el("eva-estado-curso").value =

        curso

            ? curso.estado
                ? "Activo"
                : "Cerrado"

            : "";
}


// ==================================================
// RESUMEN DE PONDERACIONES
// ==================================================

function actualizarResumen() {

    const disponible =

        estado.cursoSeleccionado !== null &&

        estado.evaluacionesDisponibles;

    const acumulada = disponible

        ? ponderacionAcumulada()

        : 0;

    const restante = 10000 - acumulada;

    el("eva-total").value = disponible

        ? String(estado.evaluaciones.length)

        : "—";

    el("eva-ponderacion-total").value = disponible

        ? formatearPonderacion(acumulada)

        : "—";

    el("eva-ponderacion-disponible").value = disponible

        ? formatearPonderacion(restante)

        : "—";

    el("eva-barra-ponderacion").value =
        acumulada / 100;

    el("eva-barra-ponderacion").textContent =
        formatearPonderacion(acumulada);

    if (!estado.cursoSeleccionado) {

        el("eva-distribucion").value =
            "Sin curso seleccionado";

    } else if (!disponible) {

        el("eva-distribucion").value =
            "Información no disponible";

    } else if (acumulada === 10000) {

        el("eva-distribucion").value =
            "Distribución completa";

    } else {

        el("eva-distribucion").value =
            "Distribución incompleta";
    }
}


// ==================================================
// FILTROS DE EVALUACIONES
// ==================================================

function actualizarTipos() {

    const tipos = [

        ...new Set(

            estado.evaluaciones.map(
                evaluacion =>
                    evaluacion.tipo_evaluacion
            )
        )

    ].sort(
        (a, b) => a.localeCompare(b, "es")
    );

    llenarSelect(

        el("eva-filtro-tipo"),

        tipos,

        tipo => tipo,

        tipo => tipo,

        "Todos los tipos"
    );
}

function obtenerEvaluacionesFiltradas() {

    const busqueda = normalizarTexto(
        el("eva-filtro").value
    );

    const tipo = el("eva-filtro-tipo").value;

    return estado.evaluaciones

        .filter(evaluacion => {

            const texto = normalizarTexto([

                evaluacion.id_evaluacion,

                evaluacion.nombre,

                evaluacion.tipo_evaluacion

            ].join(" "));

            return (

                (!busqueda || texto.includes(busqueda)) &&

                (
                    !tipo ||
                    evaluacion.tipo_evaluacion === tipo
                )
            );
        })

        .sort(

            (a, b) =>

                a.fecha_inicio.localeCompare(
                    b.fecha_inicio
                ) ||

                Number(a.id_evaluacion) -
                    Number(b.id_evaluacion)
        );
}

function limpiarFiltros() {

    el("eva-filtro").value = "";

    el("eva-filtro-tipo").value = "";

    renderizarEvaluaciones();
}


// ==================================================
// LISTADO DE EVALUACIONES
// ==================================================

function renderizarEvaluaciones() {

    const tbody = el("eva-lista");

    if (!estado.cursoSeleccionado) {

        mostrarFilaInformativa(
            "No hay un curso seleccionado."
        );

        el("eva-resultados").textContent =
            "Selecciona un curso académico.";

        return;
    }

    if (!estado.evaluacionesDisponibles) {

        mostrarFilaInformativa(

            estado.cargando

                ? "Consultando evaluaciones..."

                : "No hay información disponible."
        );

        el("eva-resultados").textContent =
            "Listado no disponible.";

        return;
    }

    const evaluaciones =
        obtenerEvaluacionesFiltradas();

    tbody.replaceChildren();

    el("eva-resultados").textContent =

        `Mostrando ${evaluaciones.length} de ${estado.evaluaciones.length} evaluaciones.`;

    if (!evaluaciones.length) {

        mostrarFilaInformativa(
            "No se encontraron evaluaciones."
        );

        return;
    }

    for (const evaluacion of evaluaciones) {

        const fila = document.createElement("tr");

        crearCelda(
            fila,
            evaluacion.id_evaluacion
        );

        crearCelda(
            fila,
            evaluacion.nombre
        );

        crearCelda(
            fila,
            evaluacion.tipo_evaluacion
        );

        crearCelda(
            fila,
            formatearFecha(
                evaluacion.fecha_inicio
            )
        );

        crearCelda(
            fila,
            formatearFecha(
                evaluacion.fecha_fin
            )
        );

        crearCelda(
            fila,
            formatearPonderacion(
                evaluacion.ponderacionUnidades
            )
        );

        const acciones = crearCelda(fila, "");

        if (cursoEditable()) {

            if (puedeEditar()) {

                acciones.appendChild(

                    crearBoton(

                        "Modificar",

                        () => seleccionarEvaluacion(
                            evaluacion.id_evaluacion
                        )
                    )
                );
            }

            if (puedeEliminar()) {

                acciones.appendChild(

                    crearBoton(

                        "Eliminar",

                        () => eliminarEvaluacion(
                            evaluacion.id_evaluacion
                        )
                    )
                );
            }
        }

        if (!acciones.childElementCount) {

            acciones.textContent =
                "Sin acciones";
        }

        tbody.appendChild(fila);
    }
}


// ==================================================
// CONTROLES DE LA INTERFAZ
// ==================================================

function actualizarControles() {

    const catalogosDisponibles =

        estado.catalogosDisponibles &&

        puedeConsultar() &&

        !ocupado();

    const listadoDisponible =

        estado.evaluacionesDisponibles &&

        estado.cursoSeleccionado !== null &&

        puedeConsultar() &&

        !ocupado();

    const controlesCurso = [
        "eva-filtro-periodo",
        "eva-filtro-estado",
        "eva-curso",
        "eva-limpiar-curso"
    ];

    for (const id of controlesCurso) {

        el(id).disabled =
            !catalogosDisponibles;
    }

    el("eva-actualizar").disabled =

        ocupado() ||

        !puedeConsultar();

    const controlesListado = [
        "eva-filtro",
        "eva-filtro-tipo",
        "eva-limpiar-filtros"
    ];

    for (const id of controlesListado) {

        el(id).disabled =
            !listadoDisponible;
    }

    const editando =

        estado.evaluacionSeleccionada !== null;

    const permisoOperacion = editando

        ? puedeEditar()

        : puedeCrear();

    const habilitarEditor =

        cursoEditable() &&

        permisoOperacion &&

        !ocupado();

    const camposEditor = [
        "eva-nombre",
        "eva-tipo",
        "eva-ponderacion",
        "eva-fecha-inicio",
        "eva-fecha-fin",
        "eva-guardar"
    ];

    for (const id of camposEditor) {

        el(id).disabled =
            !habilitarEditor;
    }

    el("eva-nuevo").disabled =

        !cursoEditable() ||

        ocupado() ||

        (!puedeCrear() && !puedeEditar());

    el("eva-panel-editor").hidden =

        !puedeCrear() &&

        !puedeEditar();
}

function actualizarInterfaz() {

    mostrarDatosCurso();

    actualizarResumen();

    actualizarControles();

    renderizarEvaluaciones();
}


// ==================================================
// FORMULARIO DE EVALUACIONES
// ==================================================

function actualizarAyudaPonderacion() {

    const idExcluir =

        estado.evaluacionSeleccionada
            ?.id_evaluacion ?? null;

    const disponible =
        ponderacionDisponible(idExcluir);

    el("eva-ponderacion").max =
        decimalPonderacion(disponible);

    el("eva-ayuda-ponderacion").textContent =

        estado.evaluacionesDisponibles

            ? `Ponderación máxima disponible: ${formatearPonderacion(disponible)}.`

            : "Selecciona un curso académico.";
}

function limpiarEditor() {

    estado.evaluacionSeleccionada = null;

    el("eva-form").reset();

    el("eva-id").value = "";

    el("eva-titulo").textContent =
        "Registrar evaluación";

    el("eva-guardar").textContent =
        "Registrar evaluación";

    const curso = estado.cursoSeleccionado;

    el("eva-fecha-inicio").min =
        curso?.fecha_inicio_periodo ?? "";

    el("eva-fecha-fin").min =
        curso?.fecha_inicio_periodo ?? "";

    if (!curso) {

        el("eva-descripcion").textContent =
            "Selecciona un curso activo para habilitar el formulario.";

    } else if (!curso.estado) {

        el("eva-descripcion").textContent =
            "El curso está cerrado. Solo se permite consultar sus evaluaciones.";

    } else if (!puedeCrear()) {

        el("eva-descripcion").textContent =
            "No tienes permiso para registrar evaluaciones.";

    } else {

        el("eva-descripcion").textContent =

            `Registrando evaluaciones para ${curso.nombre_asignatura}.`;
    }

    actualizarAyudaPonderacion();

    actualizarControles();
}

function actualizarFechaFin() {

    const inicio =
        el("eva-fecha-inicio").value;

    const minimo =

        inicio ||

        estado.cursoSeleccionado
            ?.fecha_inicio_periodo ||

        "";

    el("eva-fecha-fin").min = minimo;

    if (
        inicio &&
        el("eva-fecha-fin").value &&
        el("eva-fecha-fin").value < inicio
    ) {

        el("eva-fecha-fin").value = inicio;
    }
}


// ==================================================
// SELECCIÓN DE EVALUACIÓN
// ==================================================

function seleccionarEvaluacion(idEvaluacion) {

    if (
        ocupado() ||
        !cursoEditable() ||
        !puedeEditar()
    ) {
        return;
    }

    limpiarMensaje();

    const evaluacion = estado.evaluaciones.find(

        registro =>

            registro.id_evaluacion === idEvaluacion
    );

    if (!evaluacion) {

        mostrarMensaje(
            "La evaluación no está disponible.",
            "error"
        );

        return;
    }

    estado.evaluacionSeleccionada = evaluacion;

    el("eva-id").value =
        evaluacion.id_evaluacion;

    el("eva-nombre").value =
        evaluacion.nombre;

    el("eva-tipo").value =
        evaluacion.tipo_evaluacion;

    el("eva-ponderacion").value =
        decimalPonderacion(
            evaluacion.ponderacionUnidades
        );

    el("eva-fecha-inicio").value =
        evaluacion.fecha_inicio;

    el("eva-fecha-fin").value =
        evaluacion.fecha_fin;

    el("eva-fecha-inicio").min =
        estado.cursoSeleccionado.fecha_inicio_periodo;

    el("eva-fecha-fin").min =
        evaluacion.fecha_inicio;

    el("eva-titulo").textContent =
        "Modificar evaluación";

    el("eva-descripcion").textContent =

        `Modificando la evaluación ${evaluacion.id_evaluacion}: ${evaluacion.nombre}.`;

    el("eva-guardar").textContent =
        "Guardar modificaciones";

    actualizarAyudaPonderacion();

    actualizarControles();

    el("eva-panel-editor").scrollIntoView({

        behavior: "smooth",

        block: "start"
    });
}


// ==================================================
// VALIDACIÓN DEL FORMULARIO
// ==================================================

function obtenerDatosFormulario() {

    const curso = estado.cursoSeleccionado;

    if (!curso || !cursoEditable()) {

        throw new Error(
            "Selecciona un curso activo."
        );
    }

    const nombre =
        el("eva-nombre").value.trim();

    const tipo =
        el("eva-tipo").value.trim();

    const inicio =
        el("eva-fecha-inicio").value;

    const fin =
        el("eva-fecha-fin").value;

    const ponderacion =
        convertirPonderacion(
            el("eva-ponderacion").value
        );

    if (!nombre || nombre.length > 150) {

        throw new Error(
            "Ingresa un nombre válido de hasta 150 caracteres."
        );
    }

    if (!tipo || tipo.length > 50) {

        throw new Error(
            "Ingresa un tipo válido de hasta 50 caracteres."
        );
    }

    if (!fechaValida(inicio)) {

        throw new Error(
            "Ingresa una fecha de inicio válida."
        );
    }

    if (!fechaValida(fin)) {

        throw new Error(
            "Ingresa una fecha de término válida."
        );
    }

    if (inicio < curso.fecha_inicio_periodo) {

        throw new Error(
            "La evaluación no puede comenzar antes del período académico."
        );
    }

    if (fin < inicio) {

        throw new Error(
            "La fecha de término no puede ser anterior a la fecha de inicio."
        );
    }

    const idExcluir =

        estado.evaluacionSeleccionada
            ?.id_evaluacion ?? null;

    const disponible =
        ponderacionDisponible(idExcluir);

    if (ponderacion > disponible) {

        throw new Error(

            `La ponderación supera el máximo disponible de ${formatearPonderacion(disponible)}.`
        );
    }

    return {
        nombre,

        tipo_evaluacion: tipo,

        fecha_inicio: inicio,

        fecha_fin: fin,

        ponderacion:
            decimalPonderacion(ponderacion),

        id_curso: curso.id_curso
    };
}

function existenCambios(datos) {

    const anterior =
        estado.evaluacionSeleccionada;

    if (!anterior) {
        return true;
    }

    return (

        anterior.nombre !== datos.nombre ||

        anterior.tipo_evaluacion !==
            datos.tipo_evaluacion ||

        anterior.fecha_inicio !==
            datos.fecha_inicio ||

        anterior.fecha_fin !==
            datos.fecha_fin ||

        anterior.ponderacionUnidades !==

            convertirPonderacion(
                datos.ponderacion
            )
    );
}


// ==================================================
// REGISTRAR O MODIFICAR EVALUACIÓN
// ==================================================

async function guardarEvaluacion(evento) {

    evento.preventDefault();

    if (ocupado() || !cursoEditable()) {
        return;
    }

    const editando =

        estado.evaluacionSeleccionada !== null;

    if (
        (editando && !puedeEditar()) ||
        (!editando && !puedeCrear())
    ) {
        return;
    }

    limpiarMensaje();

    let datos;

    try {

        datos = obtenerDatosFormulario();

        if (editando && !existenCambios(datos)) {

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

    const operacion = editando

        ? "modificación"

        : "registro";

    const confirmacion = window.confirm(

        `¿Confirmas la ${operacion} de la evaluación?\n\n` +

        `Curso: ${nombreCurso(estado.cursoSeleccionado)}\n` +

        `Evaluación: ${datos.nombre}\n` +

        `Tipo: ${datos.tipo_evaluacion}\n` +

        `Inicio: ${formatearFecha(datos.fecha_inicio)}\n` +

        `Término: ${formatearFecha(datos.fecha_fin)}\n` +

        `Ponderación: ${datos.ponderacion} %`
    );

    if (!confirmacion) {
        return;
    }

    const idCurso = datos.id_curso;

    const ruta = editando

        ? `${ENDPOINT}/${encodeURIComponent(estado.evaluacionSeleccionada.id_evaluacion)}`

        : ENDPOINT;

    const metodo = editando ? "PUT" : "POST";

    estado.guardando = true;

    actualizarInterfaz();

    try {

        await apiRequest(
            ruta,
            metodo,
            datos
        );

        const actualizado =
            await cargarCursos(idCurso);

        if (actualizado) {

            mostrarMensaje(

                editando

                    ? "Evaluación modificada correctamente."

                    : "Evaluación registrada correctamente.",

                "success"
            );

        } else {

            mostrarMensaje(
                "La operación fue aceptada, pero no se pudo actualizar el listado.",
                "error"
            );
        }

    } catch (error) {

        mostrarMensaje(

            `No fue posible guardar la evaluación: ${mensajeError(error)}`,

            "error"
        );

    } finally {

        estado.guardando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// ELIMINAR EVALUACIÓN
// ==================================================

async function eliminarEvaluacion(idEvaluacion) {

    if (
        ocupado() ||
        !cursoEditable() ||
        !puedeEliminar()
    ) {
        return;
    }

    limpiarMensaje();

    const evaluacion = estado.evaluaciones.find(

        registro =>

            registro.id_evaluacion === idEvaluacion
    );

    if (!evaluacion) {

        mostrarMensaje(
            "La evaluación no está disponible.",
            "error"
        );

        return;
    }

    const confirmacion = window.confirm(

        "¿Confirmas la eliminación de esta evaluación?\n\n" +

        `Evaluación: ${evaluacion.nombre}\n` +

        `Tipo: ${evaluacion.tipo_evaluacion}\n` +

        `Ponderación: ${formatearPonderacion(evaluacion.ponderacionUnidades)}\n\n` +

        "La operación no puede revertirse. El backend rechazará la eliminación si existen calificaciones asociadas."
    );

    if (!confirmacion) {
        return;
    }

    const idCurso =
        estado.cursoSeleccionado.id_curso;

    estado.guardando = true;

    actualizarInterfaz();

    try {

        await apiRequest(

            `${ENDPOINT}/${encodeURIComponent(idEvaluacion)}`,

            "DELETE"
        );

        const actualizado =
            await cargarCursos(idCurso);

        if (actualizado) {

            mostrarMensaje(
                "Evaluación eliminada correctamente.",
                "success"
            );

        } else {

            mostrarMensaje(
                "La evaluación fue eliminada, pero no se pudo actualizar el listado.",
                "error"
            );
        }

    } catch (error) {

        mostrarMensaje(

            `No fue posible eliminar la evaluación: ${mensajeError(error)}`,

            "error"
        );

    } finally {

        estado.guardando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// LIMPIAR SELECCIÓN
// ==================================================

function limpiarSeleccion() {

    estado.cursoSeleccionado = null;

    estado.evaluaciones = [];

    estado.evaluacionesDisponibles = false;

    el("eva-curso").value = "";

    el("eva-filtro").value = "";

    actualizarTipos();

    limpiarEditor();

    actualizarInterfaz();
}


// ==================================================
// CONSULTAR EVALUACIONES DE UN CURSO
// ==================================================

async function consultarEvaluaciones(curso) {

    estado.cursoSeleccionado = curso;

    estado.evaluaciones = [];

    estado.evaluacionesDisponibles = false;

    limpiarEditor();

    actualizarTipos();

    actualizarInterfaz();

    const parametros = new URLSearchParams({

        id_curso: curso.id_curso
    });

    const datos = await apiRequest(

        `${ENDPOINT}?${parametros.toString()}`
    );

    estado.evaluaciones =
        validarEvaluaciones(datos, curso);

    estado.evaluacionesDisponibles = true;

    actualizarTipos();

    limpiarEditor();
}

async function seleccionarCurso() {

    if (
        ocupado() ||
        !estado.catalogosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    const idCurso = el("eva-curso").value;

    if (!idCurso) {

        limpiarSeleccion();

        return;
    }

    const curso = obtenerCurso(idCurso);

    if (!curso) {

        limpiarSeleccion();

        mostrarMensaje(
            "El curso seleccionado no está disponible.",
            "error"
        );

        return;
    }

    estado.cargando = true;

    el("eva-filtro").value = "";

    el("eva-filtro-tipo").value = "";

    actualizarInterfaz();

    try {

        await consultarEvaluaciones(curso);

        mostrarMensaje(
            "Evaluaciones consultadas correctamente.",
            "success"
        );

    } catch (error) {

        estado.evaluaciones = [];

        estado.evaluacionesDisponibles = false;

        actualizarTipos();

        limpiarEditor();

        mostrarMensaje(

            `No fue posible consultar las evaluaciones: ${mensajeError(error)}`,

            "error"
        );

    } finally {

        estado.cargando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// CARGAR CATÁLOGOS
// ==================================================

async function cargarCursos(idConservar = null) {

    if (estado.cargando) {
        return false;
    }

    estado.cargando = true;

    estado.catalogosDisponibles = false;

    estado.evaluacionesDisponibles = false;

    actualizarInterfaz();

    try {

        const datos = await apiRequest("/cursos");

        estado.cursos = validarCursos(datos);

        estado.catalogosDisponibles = true;

        actualizarPeriodos();

        actualizarSelectorCursos();

        const curso = idConservar

            ? obtenerCurso(idConservar)

            : null;

        if (curso) {

            const visible = Array.from(

                el("eva-curso").options

            ).some(

                opcion =>

                    opcion.value === curso.id_curso
            );

            if (!visible) {

                el("eva-filtro-periodo").value = "";

                el("eva-filtro-estado").value = "";

                actualizarSelectorCursos();
            }

            el("eva-curso").value =
                curso.id_curso;

            await consultarEvaluaciones(curso);

        } else {

            limpiarSeleccion();

            if (idConservar) {

                throw new Error(
                    "El curso seleccionado ya no está disponible."
                );
            }
        }

        return true;

    } catch (error) {

        estado.cursos = [];

        estado.catalogosDisponibles = false;

        actualizarPeriodos();

        actualizarSelectorCursos();

        limpiarSeleccion();

        mostrarMensaje(

            `No fue posible actualizar la información: ${mensajeError(error)}`,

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

    const filtrosCurso = [
        "eva-filtro-periodo",
        "eva-filtro-estado"
    ];

    for (const id of filtrosCurso) {

        el(id).addEventListener(

            "change",

            () => {

                limpiarMensaje();

                actualizarSelectorCursos();

                if (

                    estado.cursoSeleccionado &&

                    el("eva-curso").value !==

                        estado.cursoSeleccionado.id_curso

                ) {

                    limpiarSeleccion();
                }
            }
        );
    }

    el("eva-curso").addEventListener(
        "change",
        seleccionarCurso
    );

    el("eva-limpiar-curso").addEventListener(

        "click",

        () => {

            limpiarMensaje();

            el("eva-filtro-periodo").value = "";

            el("eva-filtro-estado").value = "";

            actualizarSelectorCursos();

            limpiarSeleccion();
        }
    );

    el("eva-actualizar").addEventListener(

        "click",

        async () => {

            if (ocupado()) {
                return;
            }

            limpiarMensaje();

            const idCurso =

                estado.cursoSeleccionado
                    ?.id_curso ?? null;

            const actualizado =
                await cargarCursos(idCurso);

            if (actualizado) {

                mostrarMensaje(
                    "Información actualizada correctamente.",
                    "success"
                );
            }
        }
    );

    el("eva-filtro").addEventListener(
        "input",
        renderizarEvaluaciones
    );

    el("eva-filtro-tipo").addEventListener(
        "change",
        renderizarEvaluaciones
    );

    el("eva-limpiar-filtros").addEventListener(
        "click",
        limpiarFiltros
    );

    el("eva-fecha-inicio").addEventListener(
        "change",
        actualizarFechaFin
    );

    el("eva-nuevo").addEventListener(

        "click",

        () => {

            limpiarMensaje();

            limpiarEditor();
        }
    );

    el("eva-form").addEventListener(
        "submit",
        guardarEvaluacion
    );
}


// ==================================================
// INICIALIZACIÓN
// ==================================================

async function iniciarModulo() {

    const sesion = await inicializarSesion({

        permisos: [
            "evaluaciones:ver",
            "cursos:ver"
        ],

        roles: [
            "Personal"
        ]
    });

    if (!sesion) {
        return;
    }

    renderSidebar("evaluaciones");

    obtenerElementos();

    registrarEventos();

    actualizarInterfaz();

    verificarConexion();

    const cargado = await cargarCursos();

    if (cargado) {

        mostrarMensaje(
            "Cursos académicos cargados correctamente. Selecciona un curso.",
            "success"
        );
    }
}

iniciarModulo().catch(error => {

    console.error(
        "Error al inicializar evaluaciones:",
        error
    );

    const contenedor = document.getElementById(
        "eva-mensaje"
    );

    if (contenedor) {

        contenedor.textContent =

            `No fue posible iniciar el módulo: ${mensajeError(error)}`;

        contenedor.className =
            "mensaje-api error";

        contenedor.hidden = false;
    }
});
