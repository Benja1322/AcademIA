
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

const ENDPOINT = "/calificaciones";

const PERMISOS = {
    ver: "calificaciones:ver",
    registrar: "calificaciones:registrar",
    editar: "calificaciones:editar",
    eliminar: "calificaciones:eliminar"
};

const estado = {
    cursos: [],
    evaluaciones: [],
    inscripciones: [],
    calificaciones: [],
    cursoSeleccionado: null,
    evaluacionSeleccionada: null,
    estudianteSeleccionado: null,
    cargando: false,
    guardando: false,
    catalogosDisponibles: false,
    datosDisponibles: false
};

const elementos = {};


// ==================================================
// REFERENCIAS HTML
// ==================================================

function obtenerElementos() {

    const ids = [
        "cal-mensaje",
        "cal-filtro-periodo",
        "cal-filtro-estado",
        "cal-curso",
        "cal-evaluacion",
        "cal-docente",
        "cal-periodo",
        "cal-estado-curso",
        "cal-tipo-evaluacion",
        "cal-ponderacion",
        "cal-fecha-inicio",
        "cal-fecha-fin",
        "cal-limpiar-seleccion",
        "cal-actualizar",

        "cal-total-inscritos",
        "cal-total-calificados",
        "cal-total-pendientes",
        "cal-promedio",
        "cal-total-aprobados",
        "cal-total-reprobados",
        "cal-total-retirados",
        "cal-nota-maxima",
        "cal-nota-minima",
        "cal-porcentaje-aprobacion",
        "cal-barra-avance",

        "cal-filtro",
        "cal-filtro-resultado",
        "cal-filtro-transferida",
        "cal-limpiar-filtros",
        "cal-resultados",
        "cal-lista",

        "cal-panel-editor",
        "cal-titulo",
        "cal-descripcion",
        "cal-form",
        "cal-id-inscripcion",
        "cal-id-evaluacion",
        "cal-rut",
        "cal-estudiante",
        "cal-nombre-curso",
        "cal-nombre-evaluacion",
        "cal-nota",
        "cal-dia-entrega",
        "cal-transferida",
        "cal-resultado",
        "cal-cancelar",
        "cal-guardar"
    ];

    for (const id of ids) {

        const elemento =
            document.getElementById(id);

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

function autorizado(permiso) {

    return esPersonalAcademico() &&
        tienePermiso(permiso);
}

function ocupado() {

    return estado.cargando ||
        estado.guardando;
}

function puedeGestionar(inscripcion) {

    return estado.catalogosDisponibles &&
        estado.datosDisponibles &&
        estado.cursoSeleccionado?.estado === true &&
        estado.evaluacionSeleccionada !== null &&
        inscripcion.resultado_academico === null;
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

    const fecha =
        new Date(`${valor}T00:00:00Z`);

    return !Number.isNaN(fecha.getTime()) &&
        fecha.toISOString().slice(0, 10) === valor;
}

function formatearFecha(valor) {

    if (!valor) {
        return "—";
    }

    const [anio, mes, dia] =
        valor.split("-");

    return `${dia}/${mes}/${anio}`;
}

function convertirBooleano(valor) {

    if (valor === true || valor === "true") {
        return true;
    }

    if (valor === false || valor === "false") {
        return false;
    }

    throw new Error(
        "Se recibió un valor booleano inválido."
    );
}

function mensajeError(error) {

    return error?.message ||
        "Ocurrió un error inesperado.";
}

function validarUnicidad(lista, obtenerClave) {

    const claves = new Set();

    for (const registro of lista) {

        const clave = obtenerClave(registro);

        if (claves.has(clave)) {

            throw new Error(
                `Se recibió un registro duplicado: ${clave}.`
            );
        }

        claves.add(clave);
    }
}

function codigoPeriodo(curso) {

    return `${curso.fecha_inicio_periodo.slice(0, 4)}-${curso.semestre_periodo}`;
}

function nombreCurso(curso) {

    return `${curso.id_asignatura} - ${curso.nombre_asignatura} | ${codigoPeriodo(curso)} | Paralelo ${curso.paralelo}`;
}

function formatearNumero(valor) {

    return Number(valor).toLocaleString(
        "es-CL",
        {
            minimumFractionDigits: 2,
            maximumFractionDigits: 2
        }
    );
}

function formatearNota(valor) {

    return valor === null

        ? "—"

        : formatearNumero(valor);
}


// ==================================================
// VALIDACIÓN DE NOTAS
// ==================================================

function convertirNota(valor) {

    if (valor === null || valor === "") {
        return null;
    }

    const texto =
        String(valor).trim();

    if (!/^\d(\.\d{1,2})?$/.test(texto)) {

        throw new Error(
            "La nota debe contener hasta dos decimales."
        );
    }

    const numero = Number(texto);

    if (
        !Number.isFinite(numero) ||
        numero < 1 ||
        numero > 7
    ) {

        throw new Error(
            "La calificación debe estar entre 1,00 y 7,00."
        );
    }

    return numero;
}

function convertirDiaEntrega(valor) {

    if (valor === null || valor === "") {
        return null;
    }

    const texto =
        String(valor).trim();

    if (!/^\d+$/.test(texto)) {

        throw new Error(
            "El día de entrega debe ser un número entero."
        );
    }

    const numero = Number(texto);

    if (
        !Number.isInteger(numero) ||
        numero < 0 ||
        numero > 32767
    ) {

        throw new Error(
            "El día de entrega debe estar entre 0 y 32767."
        );
    }

    return numero;
}

function convertirPonderacion(valor) {

    const texto =
        String(valor ?? "").trim();

    if (!/^\d{1,3}(\.\d{1,2})?$/.test(texto)) {

        throw new Error(
            "Se recibió una ponderación inválida."
        );
    }

    const numero = Number(texto);

    if (numero < 0 || numero > 100) {

        throw new Error(
            "La ponderación debe estar entre 0 y 100."
        );
    }

    return numero;
}

function resultadoNota(nota) {

    if (nota === null) {
        return "Pendiente";
    }

    return nota >= 4

        ? "Aprobado"

        : "Reprobado";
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

        const paralelo =
            Number(curso.paralelo);

        const semestre =
            Number(curso.semestre_periodo);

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
            ...curso,

            id_curso: String(curso.id_curso),

            id_periodo: String(curso.id_periodo),

            paralelo,

            semestre_periodo: semestre,

            estado: convertirBooleano(curso.estado)
        };
    });

    validarUnicidad(
        cursos,
        curso => curso.id_curso
    );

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
            typeof evaluacion !== "object" ||
            !identificadorValido(evaluacion.id_evaluacion) ||
            String(evaluacion.id_curso) !== curso.id_curso ||
            evaluacion.id_asignatura !== curso.id_asignatura ||
            !textoValido(evaluacion.nombre) ||
            !textoValido(evaluacion.tipo_evaluacion) ||
            !fechaValida(evaluacion.fecha_inicio) ||
            !fechaValida(evaluacion.fecha_fin) ||
            evaluacion.fecha_inicio < curso.fecha_inicio_periodo ||
            evaluacion.fecha_fin < evaluacion.fecha_inicio
        ) {

            throw new Error(
                "Se recibió una evaluación inválida."
            );
        }

        return {
            ...evaluacion,

            id_evaluacion:
                String(evaluacion.id_evaluacion),

            id_curso:
                String(evaluacion.id_curso),

            ponderacion:
                convertirPonderacion(
                    evaluacion.ponderacion
                )
        };
    });

    validarUnicidad(
        evaluaciones,
        evaluacion => evaluacion.id_evaluacion
    );

    const total = evaluaciones.reduce(

        (suma, evaluacion) =>

            suma + Math.round(
                evaluacion.ponderacion * 100
            ),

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
// VALIDACIÓN DE INSCRIPCIONES
// ==================================================

function validarInscripciones(datos, curso) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de inscripciones no es válida."
        );
    }

    const resultadosPermitidos = [
        null,
        "Aprobado",
        "Reprobado",
        "Retirado"
    ];

    const inscripciones = datos.map(inscripcion => {

        if (
            !inscripcion ||
            typeof inscripcion !== "object" ||
            !identificadorValido(inscripcion.id_inscripcion) ||
            String(inscripcion.id_curso) !== curso.id_curso ||
            inscripcion.id_asignatura !== curso.id_asignatura ||
            !textoValido(inscripcion.rut_estudiante) ||
            !textoValido(inscripcion.nombre_estudiante) ||
            !fechaValida(inscripcion.fecha_inscripcion) ||
            !resultadosPermitidos.includes(
                inscripcion.resultado_academico
            )
        ) {

            throw new Error(
                "Se recibió una inscripción inválida."
            );
        }

        if (
            inscripcion.resultado_academico === "Retirado"
        ) {

            if (
                !fechaValida(inscripcion.fecha_retiro) ||
                inscripcion.fecha_retiro <
                    inscripcion.fecha_inscripcion
            ) {

                throw new Error(
                    "Se recibió una fecha de retiro inválida."
                );
            }

        } else if (inscripcion.fecha_retiro !== null) {

            throw new Error(
                "La inscripción contiene un retiro inconsistente."
            );
        }

        return {
            ...inscripcion,

            id_inscripcion:
                String(inscripcion.id_inscripcion),

            id_curso:
                String(inscripcion.id_curso)
        };
    });

    validarUnicidad(
        inscripciones,
        inscripcion => inscripcion.id_inscripcion
    );

    validarUnicidad(
        inscripciones,
        inscripcion => inscripcion.rut_estudiante
    );

    return inscripciones;
}


// ==================================================
// VALIDACIÓN DE CALIFICACIONES
// ==================================================

function validarCalificaciones(
    datos,
    curso,
    evaluaciones,
    inscripciones
) {

    if (!Array.isArray(datos)) {

        throw new Error(
            "La respuesta de calificaciones no es válida."
        );
    }

    const mapaEvaluaciones = new Map(

        evaluaciones.map(evaluacion => [

            evaluacion.id_evaluacion,

            evaluacion
        ])
    );

    const mapaInscripciones = new Map(

        inscripciones.map(inscripcion => [

            inscripcion.id_inscripcion,

            inscripcion
        ])
    );

    const calificaciones = datos.map(calificacion => {

        if (
            !calificacion ||
            typeof calificacion !== "object" ||
            !identificadorValido(calificacion.id_inscripcion) ||
            !identificadorValido(calificacion.id_evaluacion) ||
            String(calificacion.id_curso) !== curso.id_curso
        ) {

            throw new Error(
                "Se recibió una calificación inválida."
            );
        }

        const idInscripcion =
            String(calificacion.id_inscripcion);

        const idEvaluacion =
            String(calificacion.id_evaluacion);

        const inscripcion =
            mapaInscripciones.get(idInscripcion);

        const evaluacion =
            mapaEvaluaciones.get(idEvaluacion);

        if (!inscripcion || !evaluacion) {

            throw new Error(
                "La calificación no corresponde al curso seleccionado."
            );
        }

        if (
            calificacion.rut_estudiante !==
                inscripcion.rut_estudiante ||

            convertirPonderacion(calificacion.ponderacion) !==
                evaluacion.ponderacion
        ) {

            throw new Error(
                "Se recibió una calificación inconsistente."
            );
        }

        if (
            calificacion.calificacion === undefined ||
            calificacion.dia_entrega === undefined
        ) {

            throw new Error(
                "La calificación contiene campos faltantes."
            );
        }

        const nota =
            convertirNota(calificacion.calificacion);

        const dia =
            convertirDiaEntrega(calificacion.dia_entrega);

        const transferida =
            convertirBooleano(
                calificacion.calificacion_transferida
            );

        if (transferida && nota === null) {

            throw new Error(
                "Una calificación transferida no puede carecer de nota."
            );
        }

        return {
            id_inscripcion: idInscripcion,

            id_evaluacion: idEvaluacion,

            id_curso: curso.id_curso,

            calificacion: nota,

            dia_entrega: dia,

            calificacion_transferida: transferida
        };
    });

    validarUnicidad(

        calificaciones,

        calificacion =>

            `${calificacion.id_inscripcion}:${calificacion.id_evaluacion}`
    );

    return calificaciones;
}


// ==================================================
// MENSAJES
// ==================================================

function mostrarMensaje(mensaje, tipo = "info") {

    const contenedor = el("cal-mensaje");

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

    const contenedor = el("cal-mensaje");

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
// SELECTORES
// ==================================================

function agregarOpcion(select, valor, texto) {

    const opcion =
        document.createElement("option");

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

function actualizarPeriodos() {

    const periodos = new Map();

    const cursos = [...estado.cursos].sort(

        (a, b) =>

            b.fecha_inicio_periodo.localeCompare(
                a.fecha_inicio_periodo
            )
    );

    for (const curso of cursos) {

        periodos.set(

            curso.id_periodo,

            codigoPeriodo(curso)
        );
    }

    llenarSelect(

        el("cal-filtro-periodo"),

        Array.from(periodos.entries()),

        periodo => periodo[0],

        periodo => periodo[1],

        "Todos los períodos"
    );
}

function actualizarSelectorCursos() {

    const periodo =
        el("cal-filtro-periodo").value;

    const estadoCurso =
        el("cal-filtro-estado").value;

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

        el("cal-curso"),

        cursos,

        curso => curso.id_curso,

        curso =>

            `${nombreCurso(curso)} | ${curso.estado ? "Activo" : "Cerrado"}`,

        "Seleccionar curso"
    );
}

function actualizarSelectorEvaluaciones() {

    const evaluaciones = [...estado.evaluaciones]

        .sort(

            (a, b) =>

                a.fecha_inicio.localeCompare(
                    b.fecha_inicio
                ) ||

                Number(a.id_evaluacion) -
                    Number(b.id_evaluacion)
        );

    llenarSelect(

        el("cal-evaluacion"),

        evaluaciones,

        evaluacion => evaluacion.id_evaluacion,

        evaluacion =>

            `${evaluacion.nombre} | ${formatearNumero(evaluacion.ponderacion)} %`,

        "Seleccionar evaluación"
    );
}


// ==================================================
// INFORMACIÓN DEL CURSO Y EVALUACIÓN
// ==================================================

function mostrarDatosSeleccion() {

    const curso =
        estado.cursoSeleccionado;

    const evaluacion =
        estado.evaluacionSeleccionada;

    el("cal-docente").value =
        curso?.nombre_docente ?? "";

    el("cal-periodo").value =

        curso ? codigoPeriodo(curso) : "";

    el("cal-estado-curso").value =

        curso

            ? curso.estado
                ? "Activo"
                : "Cerrado"

            : "";

    el("cal-tipo-evaluacion").value =

        evaluacion?.tipo_evaluacion ?? "";

    el("cal-ponderacion").value =

        evaluacion

            ? `${formatearNumero(evaluacion.ponderacion)} %`

            : "";

    el("cal-fecha-inicio").value =

        evaluacion

            ? formatearFecha(
                evaluacion.fecha_inicio
            )

            : "";

    el("cal-fecha-fin").value =

        evaluacion

            ? formatearFecha(
                evaluacion.fecha_fin
            )

            : "";
}


// ==================================================
// RELACIÓN ENTRE INSCRIPCIONES Y CALIFICACIONES
// ==================================================

function obtenerFilas() {

    if (
        !estado.evaluacionSeleccionada ||
        !estado.datosDisponibles
    ) {
        return [];
    }

    const idEvaluacion =

        estado.evaluacionSeleccionada.id_evaluacion;

    const mapaCalificaciones = new Map(

        estado.calificaciones

            .filter(calificacion =>

                calificacion.id_evaluacion ===
                    idEvaluacion
            )

            .map(calificacion => [

                calificacion.id_inscripcion,

                calificacion
            ])
    );

    return estado.inscripciones.map(inscripcion => {

        const calificacion =

            mapaCalificaciones.get(
                inscripcion.id_inscripcion
            ) ?? null;

        const nota =

            calificacion?.calificacion ?? null;

        const retirado =

            inscripcion.resultado_academico ===
                "Retirado";

        return {

            inscripcion,

            calificacion,

            nota,

            retirado,

            resultado: retirado

                ? "Retirado"

                : resultadoNota(nota)
        };
    });
}


// ==================================================
// INDICADORES DE RENDIMIENTO
// ==================================================

function actualizarResumen() {

    const ids = [
        "cal-total-inscritos",
        "cal-total-calificados",
        "cal-total-pendientes",
        "cal-promedio",
        "cal-total-aprobados",
        "cal-total-reprobados",
        "cal-total-retirados",
        "cal-nota-maxima",
        "cal-nota-minima",
        "cal-porcentaje-aprobacion"
    ];

    if (
        !estado.evaluacionSeleccionada ||
        !estado.datosDisponibles
    ) {

        for (const id of ids) {

            el(id).value = "—";
        }

        el("cal-barra-avance").value = 0;

        el("cal-barra-avance").textContent = "0 %";

        return;
    }

    const filas = obtenerFilas();

    const retirados = filas.filter(
        fila => fila.retirado
    );

    const inscritos = filas.filter(
        fila => !fila.retirado
    );

    const calificados = inscritos.filter(
        fila => fila.nota !== null
    );

    const pendientes = inscritos.filter(
        fila => fila.nota === null
    );

    const aprobados = calificados.filter(
        fila => fila.nota >= 4
    );

    const reprobados = calificados.filter(
        fila => fila.nota < 4
    );

    const notas = calificados.map(
        fila => fila.nota
    );

    const promedio = notas.length

        ? notas.reduce(
            (suma, nota) => suma + nota,
            0
        ) / notas.length

        : null;

    const porcentajeAprobacion = calificados.length

        ? aprobados.length /
            calificados.length * 100

        : null;

    const avance = inscritos.length

        ? calificados.length /
            inscritos.length * 100

        : 0;

    el("cal-total-inscritos").value =
        inscritos.length;

    el("cal-total-calificados").value =
        calificados.length;

    el("cal-total-pendientes").value =
        pendientes.length;

    el("cal-total-aprobados").value =
        aprobados.length;

    el("cal-total-reprobados").value =
        reprobados.length;

    el("cal-total-retirados").value =
        retirados.length;

    el("cal-promedio").value =
        formatearNota(promedio);

    el("cal-nota-maxima").value =

        notas.length

            ? formatearNota(
                notas.reduce(
                    (maximo, nota) =>
                        Math.max(maximo, nota)
                )
            )

            : "—";

    el("cal-nota-minima").value =

        notas.length

            ? formatearNota(
                notas.reduce(
                    (minimo, nota) =>
                        Math.min(minimo, nota)
                )
            )

            : "—";

    el("cal-porcentaje-aprobacion").value =

        porcentajeAprobacion === null

            ? "—"

            : `${formatearNumero(porcentajeAprobacion)} %`;

    el("cal-barra-avance").value = avance;

    el("cal-barra-avance").textContent =

        `${formatearNumero(avance)} %`;
}


// ==================================================
// FILTROS
// ==================================================

function obtenerFilasFiltradas() {

    const busqueda = normalizarTexto(
        el("cal-filtro").value
    ).replace(/\./g, "");

    const resultado =
        el("cal-filtro-resultado").value;

    const transferida =
        el("cal-filtro-transferida").value;

    return obtenerFilas()

        .filter(fila => {

            const texto = normalizarTexto([

                fila.inscripcion.id_inscripcion,

                fila.inscripcion.rut_estudiante,

                fila.inscripcion.nombre_estudiante

            ].join(" ")).replace(/\./g, "");

            const coincideBusqueda =

                !busqueda ||

                texto.includes(busqueda);

            const coincideResultado =

                !resultado ||

                fila.resultado === resultado;

            const coincideTransferida =

                !transferida ||

                (
                    fila.calificacion !== null &&

                    String(
                        fila.calificacion.calificacion_transferida
                    ) === transferida
                );

            return coincideBusqueda &&
                coincideResultado &&
                coincideTransferida;
        })

        .sort(

            (a, b) =>

                a.inscripcion.nombre_estudiante.localeCompare(

                    b.inscripcion.nombre_estudiante,

                    "es"
                )
        );
}

function limpiarFiltros() {

    el("cal-filtro").value = "";

    el("cal-filtro-resultado").value = "";

    el("cal-filtro-transferida").value = "";

    renderizarListado();
}


// ==================================================
// CONSTRUCCIÓN DE TABLA
// ==================================================

function crearCelda(fila, contenido) {

    const celda =
        document.createElement("td");

    celda.textContent =
        String(contenido ?? "");

    fila.appendChild(celda);

    return celda;
}

function mostrarFilaInformativa(mensaje) {

    const tbody = el("cal-lista");

    tbody.replaceChildren();

    const fila =
        document.createElement("tr");

    const celda =
        crearCelda(fila, mensaje);

    celda.colSpan = 9;

    tbody.appendChild(fila);
}

function crearBoton(texto, accion) {

    const boton =
        document.createElement("button");

    boton.type = "button";

    boton.className =
        "btn btn-outline btn-sm";

    boton.textContent = texto;

    boton.disabled = ocupado();

    boton.addEventListener(
        "click",
        accion
    );

    return boton;
}

function renderizarListado() {

    const tbody = el("cal-lista");

    if (!estado.cursoSeleccionado) {

        mostrarFilaInformativa(
            "No hay un curso seleccionado."
        );

        el("cal-resultados").textContent =
            "Selecciona un curso académico.";

        return;
    }

    if (!estado.datosDisponibles) {

        mostrarFilaInformativa(

            estado.cargando

                ? "Consultando información académica..."

                : "Información no disponible."
        );

        el("cal-resultados").textContent =
            "Listado no disponible.";

        return;
    }

    if (!estado.evaluacionSeleccionada) {

        mostrarFilaInformativa(

            estado.evaluaciones.length

                ? "Selecciona una evaluación."

                : "El curso no tiene evaluaciones registradas."
        );

        el("cal-resultados").textContent =
            "No hay una evaluación seleccionada.";

        return;
    }

    const filas = obtenerFilasFiltradas();

    tbody.replaceChildren();

    el("cal-resultados").textContent =

        `Mostrando ${filas.length} de ${estado.inscripciones.length} estudiantes inscritos.`;

    if (!filas.length) {

        mostrarFilaInformativa(
            "No se encontraron estudiantes."
        );

        return;
    }

    for (const registro of filas) {

        const inscripcion =
            registro.inscripcion;

        const calificacion =
            registro.calificacion;

        const fila =
            document.createElement("tr");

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

            inscripcion.resultado_academico ??
                "En curso"
        );

        crearCelda(

            fila,

            formatearNota(registro.nota)
        );

        crearCelda(

            fila,

            calificacion?.dia_entrega ?? "—"
        );

        crearCelda(

            fila,

            calificacion === null

                ? "—"

                : calificacion.calificacion_transferida

                    ? "Sí"

                    : "No"
        );

        crearCelda(

            fila,

            registro.resultado
        );

        const acciones =
            crearCelda(fila, "");

        if (puedeGestionar(inscripcion)) {

            if (
                calificacion === null &&
                autorizado(PERMISOS.registrar)
            ) {

                acciones.appendChild(

                    crearBoton(

                        "Registrar",

                        () => seleccionarEstudiante(
                            inscripcion.id_inscripcion
                        )
                    )
                );
            }

            if (
                calificacion !== null &&
                autorizado(PERMISOS.editar)
            ) {

                acciones.appendChild(

                    crearBoton(

                        "Modificar",

                        () => seleccionarEstudiante(
                            inscripcion.id_inscripcion
                        )
                    )
                );
            }

            if (
                calificacion !== null &&
                autorizado(PERMISOS.eliminar)
            ) {

                acciones.appendChild(

                    crearBoton(

                        "Eliminar",

                        () => eliminarCalificacion(
                            inscripcion.id_inscripcion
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
// CONTROLES DE INTERFAZ
// ==================================================

function actualizarControles() {

    const consultar =

        autorizado(PERMISOS.ver) &&
        !ocupado();

    const catalogos =

        consultar &&
        estado.catalogosDisponibles;

    const listado =

        consultar &&
        estado.datosDisponibles &&
        estado.evaluacionSeleccionada !== null;

    const controlesCurso = [
        "cal-filtro-periodo",
        "cal-filtro-estado",
        "cal-curso",
        "cal-limpiar-seleccion"
    ];

    for (const id of controlesCurso) {

        el(id).disabled = !catalogos;
    }

    el("cal-actualizar").disabled =
        !consultar;

    el("cal-evaluacion").disabled =

        !catalogos ||

        !estado.datosDisponibles ||

        !estado.cursoSeleccionado ||

        estado.evaluaciones.length === 0;

    const controlesListado = [
        "cal-filtro",
        "cal-filtro-resultado",
        "cal-filtro-transferida",
        "cal-limpiar-filtros"
    ];

    for (const id of controlesListado) {

        el(id).disabled = !listado;
    }

    const seleccionado =
        estado.estudianteSeleccionado;

    const permiso =

        seleccionado?.calificacion !== null

            ? PERMISOS.editar

            : PERMISOS.registrar;

    const editorHabilitado =

        seleccionado !== null &&

        puedeGestionar(
            seleccionado.inscripcion
        ) &&

        autorizado(permiso) &&

        !ocupado();

    const camposEditor = [
        "cal-nota",
        "cal-dia-entrega",
        "cal-transferida",
        "cal-guardar"
    ];

    for (const id of camposEditor) {

        el(id).disabled =
            !editorHabilitado;
    }

    el("cal-cancelar").disabled =
        ocupado();

    el("cal-panel-editor").hidden =

        seleccionado === null ||

        !autorizado(permiso);
}

function actualizarInterfaz() {

    mostrarDatosSeleccion();

    actualizarResumen();

    actualizarControles();

    renderizarListado();
}


// ==================================================
// FORMULARIO
// ==================================================

function limpiarEditor() {

    estado.estudianteSeleccionado = null;

    el("cal-form").reset();

    const campos = [
        "cal-id-inscripcion",
        "cal-id-evaluacion",
        "cal-rut",
        "cal-estudiante",
        "cal-nombre-curso",
        "cal-nombre-evaluacion",
        "cal-nota",
        "cal-dia-entrega"
    ];

    for (const id of campos) {

        el(id).value = "";
    }

    el("cal-transferida").value = "false";

    el("cal-resultado").value = "Pendiente";

    el("cal-panel-editor").hidden = true;

    actualizarControles();
}

function actualizarResultadoFormulario() {

    try {

        const nota =
            convertirNota(
                el("cal-nota").value
            );

        el("cal-resultado").value =
            resultadoNota(nota);

    } catch {

        el("cal-resultado").value =
            "Nota inválida";
    }
}

function seleccionarEstudiante(idInscripcion) {

    if (ocupado()) {
        return;
    }

    limpiarMensaje();

    const fila = obtenerFilas().find(

        registro =>

            registro.inscripcion.id_inscripcion ===
                idInscripcion
    );

    if (
        !fila ||
        !puedeGestionar(fila.inscripcion)
    ) {

        mostrarMensaje(
            "El estudiante no está disponible para esta operación.",
            "error"
        );

        return;
    }

    const editando =
        fila.calificacion !== null;

    if (
        editando &&
        !autorizado(PERMISOS.editar)
    ) {
        return;
    }

    if (
        !editando &&
        !autorizado(PERMISOS.registrar)
    ) {
        return;
    }

    estado.estudianteSeleccionado = fila;

    const inscripcion =
        fila.inscripcion;

    const calificacion =
        fila.calificacion;

    el("cal-id-inscripcion").value =
        inscripcion.id_inscripcion;

    el("cal-id-evaluacion").value =

        estado.evaluacionSeleccionada.id_evaluacion;

    el("cal-rut").value =
        inscripcion.rut_estudiante;

    el("cal-estudiante").value =
        inscripcion.nombre_estudiante;

    el("cal-nombre-curso").value =

        nombreCurso(
            estado.cursoSeleccionado
        );

    el("cal-nombre-evaluacion").value =

        estado.evaluacionSeleccionada.nombre;

    el("cal-nota").value =

        fila.nota === null

            ? ""

            : fila.nota.toFixed(2);

    el("cal-dia-entrega").value =

        calificacion?.dia_entrega ?? "";

    el("cal-transferida").value =

        String(
            calificacion?.calificacion_transferida ??
                false
        );

    el("cal-titulo").textContent =

        editando

            ? "Modificar calificación"

            : "Registrar calificación";

    el("cal-descripcion").textContent =

        `Estudiante: ${inscripcion.nombre_estudiante}.`;

    el("cal-guardar").textContent =

        editando

            ? "Guardar modificaciones"

            : "Registrar calificación";

    actualizarResultadoFormulario();

    actualizarControles();

    el("cal-panel-editor").scrollIntoView({

        behavior: "smooth",

        block: "start"
    });
}


// ==================================================
// VALIDACIÓN DEL FORMULARIO
// ==================================================

function obtenerDatosFormulario() {

    const seleccionado =
        estado.estudianteSeleccionado;

    if (
        !seleccionado ||
        !puedeGestionar(
            seleccionado.inscripcion
        )
    ) {

        throw new Error(
            "La operación no está disponible."
        );
    }

    const nota = convertirNota(
        el("cal-nota").value
    );

    const dia = convertirDiaEntrega(
        el("cal-dia-entrega").value
    );

    const transferida = convertirBooleano(
        el("cal-transferida").value
    );

    if (transferida && nota === null) {

        throw new Error(
            "Una calificación transferida debe contener una nota."
        );
    }

    if (
        nota === null &&
        dia === null
    ) {

        throw new Error(
            "Ingresa una nota o un día de entrega."
        );
    }

    return {

        calificacion: nota,

        dia_entrega: dia,

        calificacion_transferida: transferida
    };
}

function existenCambios(datos) {

    const anterior =

        estado.estudianteSeleccionado
            ?.calificacion;

    if (!anterior) {
        return true;
    }

    return (

        anterior.calificacion !==
            datos.calificacion ||

        anterior.dia_entrega !==
            datos.dia_entrega ||

        anterior.calificacion_transferida !==
            datos.calificacion_transferida
    );
}

function construirCuerpo(datos) {

    const cuerpo = {

        calificacion_transferida:
            datos.calificacion_transferida
    };

    if (datos.calificacion !== null) {

        cuerpo.calificacion =
            datos.calificacion.toFixed(2);
    }

    if (datos.dia_entrega !== null) {

        cuerpo.dia_entrega =
            datos.dia_entrega;
    }

    return cuerpo;
}


// ==================================================
// REGISTRAR Y MODIFICAR CALIFICACIONES
// ==================================================

async function guardarCalificacion(evento) {

    evento.preventDefault();

    if (
        ocupado() ||
        !estado.estudianteSeleccionado
    ) {
        return;
    }

    limpiarMensaje();

    const seleccionado =
        estado.estudianteSeleccionado;

    const editando =
        seleccionado.calificacion !== null;

    if (
        !puedeGestionar(seleccionado.inscripcion) ||

        (
            editando &&
            !autorizado(PERMISOS.editar)
        ) ||

        (
            !editando &&
            !autorizado(PERMISOS.registrar)
        )
    ) {
        return;
    }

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

    const idInscripcion =

        seleccionado.inscripcion.id_inscripcion;

    const idEvaluacion =

        estado.evaluacionSeleccionada.id_evaluacion;

    const idCurso =

        estado.cursoSeleccionado.id_curso;

    const operacion = editando

        ? "modificación"

        : "registro";

    const confirmacion = window.confirm(

        `¿Confirmas la ${operacion} de la calificación?\n\n` +

        `Estudiante: ${seleccionado.inscripcion.nombre_estudiante}\n` +

        `Evaluación: ${estado.evaluacionSeleccionada.nombre}\n` +

        `Nota: ${formatearNota(datos.calificacion)}\n` +

        `Día de entrega: ${datos.dia_entrega ?? "Sin registro"}\n` +

        `Transferida: ${datos.calificacion_transferida ? "Sí" : "No"}`
    );

    if (!confirmacion) {
        return;
    }

    const cuerpo = construirCuerpo(datos);

    let ruta = ENDPOINT;

    let metodo = "POST";

    if (editando) {

        ruta =

            `${ENDPOINT}/${encodeURIComponent(idInscripcion)}/${encodeURIComponent(idEvaluacion)}`;

        metodo = "PUT";

    } else {

        cuerpo.id_inscripcion =
            idInscripcion;

        cuerpo.id_evaluacion =
            idEvaluacion;
    }

    estado.guardando = true;

    actualizarInterfaz();

    try {

        await apiRequest(
            ruta,
            metodo,
            cuerpo
        );

        limpiarEditor();

        const actualizado =

            await cargarCursos(
                idCurso,
                idEvaluacion
            );

        if (actualizado) {

            mostrarMensaje(

                editando

                    ? "Calificación modificada correctamente."

                    : "Calificación registrada correctamente.",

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

            `No fue posible guardar la calificación: ${mensajeError(error)}`,

            "error"
        );

    } finally {

        estado.guardando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// ELIMINAR CALIFICACIONES
// ==================================================

async function eliminarCalificacion(idInscripcion) {

    if (
        ocupado() ||
        !autorizado(PERMISOS.eliminar)
    ) {
        return;
    }

    limpiarMensaje();

    const fila = obtenerFilas().find(

        registro =>

            registro.inscripcion.id_inscripcion ===
                idInscripcion
    );

    if (
        !fila ||
        !fila.calificacion ||
        !puedeGestionar(fila.inscripcion)
    ) {

        mostrarMensaje(
            "La calificación no puede eliminarse.",
            "error"
        );

        return;
    }

    const idEvaluacion =

        estado.evaluacionSeleccionada.id_evaluacion;

    const idCurso =

        estado.cursoSeleccionado.id_curso;

    const confirmacion = window.confirm(

        "¿Confirmas la eliminación de esta calificación?\n\n" +

        `Estudiante: ${fila.inscripcion.nombre_estudiante}\n` +

        `Evaluación: ${estado.evaluacionSeleccionada.nombre}\n` +

        `Nota: ${formatearNota(fila.nota)}\n\n` +

        "Esta operación no puede revertirse."
    );

    if (!confirmacion) {
        return;
    }

    estado.guardando = true;

    actualizarInterfaz();

    try {

        await apiRequest(

            `${ENDPOINT}/${encodeURIComponent(idInscripcion)}/${encodeURIComponent(idEvaluacion)}`,

            "DELETE"
        );

        limpiarEditor();

        const actualizado =

            await cargarCursos(
                idCurso,
                idEvaluacion
            );

        if (actualizado) {

            mostrarMensaje(
                "Calificación eliminada correctamente.",
                "success"
            );

        } else {

            mostrarMensaje(
                "La calificación fue eliminada, pero no se pudo actualizar el listado.",
                "error"
            );
        }

    } catch (error) {

        mostrarMensaje(

            `No fue posible eliminar la calificación: ${mensajeError(error)}`,

            "error"
        );

    } finally {

        estado.guardando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// LIMPIAR SELECCIONES
// ==================================================

function limpiarDatosCurso() {

    estado.evaluaciones = [];

    estado.inscripciones = [];

    estado.calificaciones = [];

    estado.evaluacionSeleccionada = null;

    estado.datosDisponibles = false;

    actualizarSelectorEvaluaciones();

    el("cal-evaluacion").value = "";

    limpiarEditor();

    limpiarFiltros();
}

function limpiarSeleccion() {

    estado.cursoSeleccionado = null;

    el("cal-curso").value = "";

    limpiarDatosCurso();

    actualizarInterfaz();
}


// ==================================================
// CONSULTAR INFORMACIÓN DEL CURSO
// ==================================================

async function consultarCurso(
    curso,
    idEvaluacionConservar = null
) {

    estado.cursoSeleccionado = curso;

    limpiarDatosCurso();

    actualizarInterfaz();

    const parametros = new URLSearchParams({

        id_curso: curso.id_curso
    });

    const consulta =
        parametros.toString();

    const [
        datosEvaluaciones,
        datosInscripciones,
        datosCalificaciones
    ] = await Promise.all([

        apiRequest(
            `/evaluaciones?${consulta}`
        ),

        apiRequest(
            `/inscripciones?${consulta}`
        ),

        apiRequest(
            `/calificaciones?${consulta}`
        )
    ]);

    const evaluaciones =

        validarEvaluaciones(
            datosEvaluaciones,
            curso
        );

    const inscripciones =

        validarInscripciones(
            datosInscripciones,
            curso
        );

    const calificaciones =

        validarCalificaciones(

            datosCalificaciones,

            curso,

            evaluaciones,

            inscripciones
        );

    estado.evaluaciones =
        evaluaciones;

    estado.inscripciones =
        inscripciones;

    estado.calificaciones =
        calificaciones;

    estado.datosDisponibles = true;

    actualizarSelectorEvaluaciones();

    if (idEvaluacionConservar) {

        const evaluacion = evaluaciones.find(

            registro =>

                registro.id_evaluacion ===
                    idEvaluacionConservar
        );

        if (evaluacion) {

            estado.evaluacionSeleccionada =
                evaluacion;

            el("cal-evaluacion").value =
                evaluacion.id_evaluacion;
        }
    }

    actualizarInterfaz();
}


// ==================================================
// SELECCIONAR CURSO
// ==================================================

async function seleccionarCurso() {

    if (
        ocupado() ||
        !estado.catalogosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    const idCurso =
        el("cal-curso").value;

    if (!idCurso) {

        limpiarSeleccion();

        return;
    }

    const curso = estado.cursos.find(

        registro =>

            registro.id_curso === idCurso
    );

    if (!curso) {

        limpiarSeleccion();

        mostrarMensaje(
            "El curso seleccionado no está disponible.",
            "error"
        );

        return;
    }

    estado.cargando = true;

    actualizarInterfaz();

    try {

        await consultarCurso(curso);

        mostrarMensaje(

            estado.evaluaciones.length

                ? "Información del curso cargada. Selecciona una evaluación."

                : "El curso no tiene evaluaciones registradas.",

            "success"
        );

    } catch (error) {

        limpiarDatosCurso();

        mostrarMensaje(

            `No fue posible consultar el curso: ${mensajeError(error)}`,

            "error"
        );

    } finally {

        estado.cargando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// SELECCIONAR EVALUACIÓN
// ==================================================

function seleccionarEvaluacion() {

    if (
        ocupado() ||
        !estado.datosDisponibles
    ) {
        return;
    }

    limpiarMensaje();

    limpiarEditor();

    const idEvaluacion =
        el("cal-evaluacion").value;

    estado.evaluacionSeleccionada =

        estado.evaluaciones.find(

            evaluacion =>

                evaluacion.id_evaluacion ===
                    idEvaluacion

        ) ?? null;

    limpiarFiltros();

    actualizarInterfaz();
}


// ==================================================
// CARGAR CATÁLOGOS
// ==================================================

async function cargarCursos(
    idCursoConservar = null,
    idEvaluacionConservar = null
) {

    if (estado.cargando) {
        return false;
    }

    estado.cargando = true;

    estado.catalogosDisponibles = false;

    estado.datosDisponibles = false;

    actualizarInterfaz();

    try {

        const datos =
            await apiRequest("/cursos");

        estado.cursos =
            validarCursos(datos);

        estado.catalogosDisponibles = true;

        actualizarPeriodos();

        actualizarSelectorCursos();

        const curso = estado.cursos.find(

            registro =>

                registro.id_curso ===
                    idCursoConservar
        );

        if (curso) {

            const visible = Array.from(

                el("cal-curso").options

            ).some(

                opcion =>

                    opcion.value === curso.id_curso
            );

            if (!visible) {

                el("cal-filtro-periodo").value = "";

                el("cal-filtro-estado").value = "";

                actualizarSelectorCursos();
            }

            el("cal-curso").value =
                curso.id_curso;

            await consultarCurso(

                curso,

                idEvaluacionConservar
            );

            if (
                idEvaluacionConservar &&
                !estado.evaluacionSeleccionada
            ) {

                mostrarMensaje(
                    "La evaluación seleccionada ya no está disponible.",
                    "error"
                );

                return false;
            }

        } else {

            limpiarSeleccion();

            if (idCursoConservar) {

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
        "cal-filtro-periodo",
        "cal-filtro-estado"
    ];

    for (const id of filtrosCurso) {

        el(id).addEventListener(

            "change",

            () => {

                limpiarMensaje();

                actualizarSelectorCursos();

                if (

                    estado.cursoSeleccionado &&

                    el("cal-curso").value !==

                        estado.cursoSeleccionado.id_curso

                ) {

                    limpiarSeleccion();
                }
            }
        );
    }

    el("cal-curso").addEventListener(

        "change",

        seleccionarCurso
    );

    el("cal-evaluacion").addEventListener(

        "change",

        seleccionarEvaluacion
    );

    el("cal-limpiar-seleccion").addEventListener(

        "click",

        () => {

            limpiarMensaje();

            el("cal-filtro-periodo").value = "";

            el("cal-filtro-estado").value = "";

            actualizarSelectorCursos();

            limpiarSeleccion();
        }
    );

    el("cal-actualizar").addEventListener(

        "click",

        async () => {

            if (ocupado()) {
                return;
            }

            limpiarMensaje();

            const idCurso =

                estado.cursoSeleccionado
                    ?.id_curso ?? null;

            const idEvaluacion =

                estado.evaluacionSeleccionada
                    ?.id_evaluacion ?? null;

            const actualizado =

                await cargarCursos(

                    idCurso,

                    idEvaluacion
                );

            if (actualizado) {

                mostrarMensaje(
                    "Información actualizada correctamente.",
                    "success"
                );
            }
        }
    );

    el("cal-filtro").addEventListener(

        "input",

        renderizarListado
    );

    el("cal-filtro-resultado").addEventListener(

        "change",

        renderizarListado
    );

    el("cal-filtro-transferida").addEventListener(

        "change",

        renderizarListado
    );

    el("cal-limpiar-filtros").addEventListener(

        "click",

        limpiarFiltros
    );

    el("cal-nota").addEventListener(

        "input",

        actualizarResultadoFormulario
    );

    el("cal-cancelar").addEventListener(

        "click",

        () => {

            limpiarMensaje();

            limpiarEditor();
        }
    );

    el("cal-form").addEventListener(

        "submit",

        guardarCalificacion
    );
}


// ==================================================
// INICIALIZACIÓN
// ==================================================

async function iniciarModulo() {

    const sesion = await inicializarSesion({

        permisos: [
            "calificaciones:ver",
            "cursos:ver",
            "evaluaciones:ver",
            "inscripciones:ver"
        ],

        roles: [
            "Personal"
        ]
    });

    if (!sesion) {
        return;
    }

    renderSidebar("calificaciones");

    obtenerElementos();

    registrarEventos();

    actualizarInterfaz();

    verificarConexion();

    const cargado =
        await cargarCursos();

    if (cargado) {

        mostrarMensaje(
            "Cursos académicos cargados correctamente. Selecciona un curso.",
            "success"
        );
    }
}

iniciarModulo().catch(error => {

    console.error(
        "Error al inicializar calificaciones:",
        error
    );

    const contenedor =
        document.getElementById("cal-mensaje");

    if (contenedor) {

        contenedor.textContent =

            `No fue posible iniciar el módulo: ${mensajeError(error)}`;

        contenedor.className =
            "mensaje-api error";

        contenedor.hidden = false;
    }
});
s