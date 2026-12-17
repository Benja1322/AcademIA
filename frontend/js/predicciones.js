
"use strict";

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

const ENDPOINT = "/predictivo";

const PERMISOS = [
    "predicciones:ver",
    "predicciones:generar",
    "cursos:ver",
    "inscripciones:ver"
];

const NOMBRES_VARIABLES = {
    promedio_dia_60: "Promedio al día 60",
    evaluaciones_entregadas: "Evaluaciones entregadas",
    calificaciones_conocidas: "Calificaciones conocidas",
    calificaciones_desconocidas: "Calificaciones desconocidas",
    ponderacion_entregada: "Ponderación entregada",
    num_of_prev_attempts: "Intentos previos"
};

const estado = {
    cursos: [],
    inscripciones: [],
    cursoSeleccionado: null,
    inscripcionSeleccionada: null,
    modelo: null,
    servicioDisponible: false,
    catalogosDisponibles: false,
    inscripcionesDisponibles: false,
    cargando: false,
    generando: false
};


// ==================================================
// FUNCIONES GENERALES
// ==================================================

function el(id) {

    return document.getElementById(id);
}

function texto(id, valor) {

    el(id).textContent = valor ?? "—";
}

function campo(id, valor) {

    el(id).value = valor ?? "";
}

function mostrar(id, visible = true) {

    const elemento = el(id);

    elemento.hidden = !visible;

    // Evitar que una clase CSS con display:flex
    // o display:grid anule el atributo hidden.

    elemento.style.display = visible
        ? ""
        : "none";
}

function deshabilitar(id, valor) {

    el(id).disabled = valor;
}

function identificadorValido(valor) {

    return /^[1-9]\d*$/.test(String(valor)) &&
        Number.isSafeInteger(Number(valor)) &&
        Number(valor) <= 2147483647;
}

function numeroValido(valor) {

    return typeof valor === "number" &&
        Number.isFinite(valor);
}

function formatearNumero(valor, decimales = 2) {

    if (!numeroValido(valor)) {
        return "—";
    }

    return valor.toLocaleString("es-CL", {
        minimumFractionDigits: decimales,
        maximumFractionDigits: decimales
    });
}

function formatearPorcentaje(valor) {

    return numeroValido(valor)
        ? `${formatearNumero(valor)} %`
        : "No disponible";
}

function formatearFecha(valor) {

    if (
        typeof valor !== "string" ||
        !/^\d{4}-\d{2}-\d{2}$/.test(valor)
    ) {
        return "—";
    }

    const [anio, mes, dia] = valor.split("-");

    return `${dia}/${mes}/${anio}`;
}

function normalizarTexto(valor) {

    return String(valor ?? "")
        .normalize("NFD")
        .replace(/[\u0300-\u036f]/g, "")
        .toLowerCase()
        .trim();
}

function codigoPeriodo(curso) {

    return `${curso.fecha_inicio_periodo.slice(0, 4)}-${curso.semestre_periodo}`;
}

function nombreCurso(curso) {

    return `${curso.id_asignatura} - ${curso.nombre_asignatura} | ${codigoPeriodo(curso)} | Paralelo ${curso.paralelo}`;
}

function nombreEstudiante(inscripcion) {

    return `${inscripcion.nombre_estudiante} (${inscripcion.rut_estudiante})`;
}

function mensajeError(error) {

    return error?.message ||
        "Ocurrió un error inesperado.";
}

function mostrarMensaje(mensaje, correcto = true) {

    const elemento = el("pred-mensaje");

    elemento.className = correcto
        ? "mensaje-api"
        : "mensaje-api mensaje-error";

    elemento.setAttribute(
        "role",
        correcto ? "status" : "alert"
    );

    elemento.textContent = mensaje;

    mostrar("pred-mensaje");
}

function limpiarMensaje() {

    texto("pred-mensaje", "");

    mostrar("pred-mensaje", false);
}

function establecerBadge(id, mensaje, tipo = "") {

    const elemento = el(id);

    elemento.className = "badge-estado";

    if (tipo === "activo") {

        elemento.classList.add("badge-activo");

    } else if (tipo === "inactivo") {

        elemento.classList.add("badge-inactivo");
    }

    elemento.textContent = mensaje;
}

function agregarOpcion(selector, valor, etiqueta) {

    const opcion = document.createElement("option");

    opcion.value = String(valor);

    opcion.textContent = etiqueta;

    selector.appendChild(opcion);
}

function reiniciarSelector(id, etiqueta) {

    const selector = el(id);

    selector.replaceChildren();

    agregarOpcion(selector, "", etiqueta);

    selector.value = "";
}


// ==================================================
// SEGURIDAD
// ==================================================

function autorizado() {

    return esPersonalAcademico() &&
        PERMISOS.every(permiso => tienePermiso(permiso));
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

    const identificadores = new Set();

    return datos.map(curso => {

        if (
            !curso ||
            !identificadorValido(curso.id_curso) ||
            !identificadorValido(curso.id_periodo) ||
            typeof curso.id_asignatura !== "string" ||
            typeof curso.nombre_asignatura !== "string" ||
            typeof curso.nombre_docente !== "string" ||
            typeof curso.fecha_inicio_periodo !== "string" ||
            !/^\d{4}-\d{2}-\d{2}$/.test(
                curso.fecha_inicio_periodo
            ) ||
            ![1, 2].includes(
                Number(curso.semestre_periodo)
            ) ||
            !Number.isInteger(Number(curso.paralelo)) ||
            Number(curso.paralelo) < 1
        ) {

            throw new Error(
                "Se recibió un curso académico inválido."
            );
        }

        const id = String(curso.id_curso);

        if (identificadores.has(id)) {

            throw new Error(
                "Existen cursos duplicados."
            );
        }

        identificadores.add(id);

        let activo;

        if (
            curso.estado === true ||
            curso.estado === "true" ||
            curso.estado === "t" ||
            curso.estado === 1 ||
            curso.estado === "1"
        ) {

            activo = true;

        } else if (
            curso.estado === false ||
            curso.estado === "false" ||
            curso.estado === "f" ||
            curso.estado === 0 ||
            curso.estado === "0"
        ) {

            activo = false;

        } else {

            throw new Error(
                "Estado de curso académico inválido."
            );
        }

        return {
            ...curso,
            id_curso: id,
            id_periodo: String(curso.id_periodo),
            estado: activo
        };
    });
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

    const identificadores = new Set();

    return datos.map(inscripcion => {

        if (
            !inscripcion ||
            !identificadorValido(
                inscripcion.id_inscripcion
            ) ||
            String(inscripcion.id_curso) !==
                curso.id_curso ||
            inscripcion.id_asignatura !==
                curso.id_asignatura ||
            typeof inscripcion.nombre_estudiante !==
                "string" ||
            typeof inscripcion.rut_estudiante !==
                "string" ||
            typeof inscripcion.fecha_inscripcion !==
                "string" ||
            !/^\d{4}-\d{2}-\d{2}$/.test(
                inscripcion.fecha_inscripcion
            ) ||
            ![
                null,
                "Aprobado",
                "Reprobado",
                "Retirado"
            ].includes(inscripcion.resultado_academico)
        ) {

            throw new Error(
                "Se recibió una inscripción inválida."
            );
        }

        const id = String(
            inscripcion.id_inscripcion
        );

        if (identificadores.has(id)) {

            throw new Error(
                "Existen inscripciones duplicadas."
            );
        }

        identificadores.add(id);

        return {
            ...inscripcion,
            id_inscripcion: id,
            id_curso: String(inscripcion.id_curso)
        };
    });
}

function inscripcionPendiente(inscripcion) {

    return inscripcion.resultado_academico === null &&
        inscripcion.fecha_retiro === null;
}


// ==================================================
// VALIDACIÓN DEL MODELO
// ==================================================

function validarModelo(modelo) {

    const variables = Object.keys(
        NOMBRES_VARIABLES
    );

    if (
        !modelo ||
        typeof modelo.version !== "string" ||
        modelo.version.length === 0 ||
        modelo.algoritmo !== "LogisticRegression" ||
        modelo.dataset !== "OULAD" ||
        modelo.estado !== "experimental" ||
        modelo.dia_corte !== 60 ||
        !numeroValido(modelo.umbral) ||
        modelo.umbral <= 0 ||
        modelo.umbral >= 1 ||
        modelo.validado_con_datos_chilenos !== false ||
        modelo.evaluacion_final_realizada !== true ||
        !Array.isArray(modelo.variables_predictivas) ||
        modelo.variables_predictivas.length !==
            variables.length ||
        !variables.every(
            (variable, indice) =>
                modelo.variables_predictivas[indice] ===
                variable
        )
    ) {

        throw new Error(
            "La información del modelo predictivo no es válida."
        );
    }

    return modelo;
}


// ==================================================
// ESTADO DE LOS CONTROLES
// ==================================================

function actualizarInterfaz() {

    const ocupado =
        estado.cargando || estado.generando;

    const permiso = autorizado();

    const cursoDisponible =
        estado.cursoSeleccionado !== null;

    const inscripcionDisponible =
        estado.inscripcionSeleccionada !== null;

    deshabilitar(
        "pred-actualizar-servicio",
        ocupado || !permiso
    );

    deshabilitar(
        "pred-actualizar-catalogos",
        ocupado || !permiso
    );

    deshabilitar(
        "pred-filtro-periodo",
        ocupado ||
        !permiso ||
        !estado.catalogosDisponibles
    );

    deshabilitar(
        "pred-curso",
        ocupado ||
        !permiso ||
        !estado.catalogosDisponibles
    );

    deshabilitar(
        "pred-buscar-estudiante",
        ocupado ||
        !permiso ||
        !cursoDisponible ||
        !estado.inscripcionesDisponibles
    );

    deshabilitar(
        "pred-estudiante",
        ocupado ||
        !permiso ||
        !cursoDisponible ||
        !estado.inscripcionesDisponibles
    );

    deshabilitar(
        "pred-limpiar-seleccion",
        ocupado || !permiso
    );

    deshabilitar(
        "pred-generar",
        ocupado ||
        !permiso ||
        !estado.servicioDisponible ||
        !estado.modelo ||
        !cursoDisponible ||
        !inscripcionDisponible ||
        !estado.inscripcionesDisponibles
    );

    texto(
        "pred-generar",
        estado.generando
            ? "Generando predicción..."
            : "Generar predicción"
    );
}


// ==================================================
// LIMPIEZA DE RESULTADOS
// ==================================================

function limpiarResultado() {

    const paneles = [
        "pred-panel-resultado",
        "pred-panel-variables",
        "pred-panel-fuera-rango",
        "pred-panel-advertencias",
        "pred-contenedor-barra"
    ];

    paneles.forEach(
        id => mostrar(id, false)
    );

    const campos = [
        "pred-promedio",
        "pred-entregadas",
        "pred-conocidas",
        "pred-desconocidas",
        "pred-ponderacion",
        "pred-intentos"
    ];

    campos.forEach(
        id => campo(id, "")
    );

    const textos = [
        "pred-resumen-resultado",
        "pred-probabilidad",
        "pred-clasificacion",
        "pred-alerta",
        "pred-estado-resultado",
        "pred-texto-umbral",
        "pred-resultado-estudiante",
        "pred-resultado-asignatura",
        "pred-resultado-curso",
        "pred-resultado-inscripcion",
        "pred-inicio-periodo",
        "pred-fecha-corte",
        "pred-dias-transcurridos",
        "pred-version-resultado"
    ];

    textos.forEach(
        id => texto(id, "—")
    );

    el("pred-barra-probabilidad").value = 0;

    el("pred-lista-advertencias")
        .replaceChildren();

    el("pred-lista-fuera-rango")
        .replaceChildren();

    mostrar("pred-panel-vacio");
}


// ==================================================
// LIMPIEZA DE SELECCIONES
// ==================================================

function limpiarEstudiante() {

    estado.inscripcionSeleccionada = null;

    campo("pred-estudiante", "");
    campo("pred-id-inscripcion", "");
    campo("pred-fecha-inscripcion", "");

    limpiarResultado();
}

function limpiarCurso() {

    estado.cursoSeleccionado = null;

    estado.inscripciones = [];

    estado.inscripcionesDisponibles = false;

    campo("pred-curso", "");
    campo("pred-docente", "");
    campo("pred-periodo", "");
    campo("pred-buscar-estudiante", "");

    reiniciarSelector(
        "pred-estudiante",
        "Seleccionar estudiante"
    );

    limpiarEstudiante();

    texto(
        "pred-estado-seleccion",
        "Selecciona un curso académico."
    );
}

function limpiarSeleccion() {

    campo("pred-filtro-periodo", "");

    limpiarCurso();

    actualizarSelectorCursos();

    limpiarMensaje();

    actualizarInterfaz();
}


// ==================================================
// DISPONIBILIDAD DEL SERVICIO
// ==================================================

function limpiarModelo() {

    estado.modelo = null;

    estado.servicioDisponible = false;

    texto("pred-version", "—");
    texto("pred-dia-corte", "—");
    texto("pred-umbral", "—");

    campo("pred-algoritmo", "");
    campo("pred-dataset", "");
    campo("pred-estado-modelo", "");
    campo("pred-validacion-chile", "");
}

async function consultarServicio() {

    limpiarModelo();

    establecerBadge(
        "pred-estado-servicio",
        "Verificando..."
    );

    try {

        const salud = await apiRequest(
            `${ENDPOINT}/salud`
        );

        if (
            salud?.estado !== "disponible" ||
            salud?.servicio !== "ia_predictiva"
        ) {

            throw new Error(
                "El servicio predictivo no está disponible."
            );
        }

        const datosModelo = await apiRequest(
            `${ENDPOINT}/modelo`
        );

        estado.modelo = validarModelo(
            datosModelo
        );

        estado.servicioDisponible = true;

        establecerBadge(
            "pred-estado-servicio",
            "Disponible",
            "activo"
        );

        texto(
            "pred-version",
            estado.modelo.version
        );

        texto(
            "pred-dia-corte",
            estado.modelo.dia_corte
        );

        texto(
            "pred-umbral",
            formatearPorcentaje(
                estado.modelo.umbral * 100
            )
        );

        campo(
            "pred-algoritmo",
            "Regresión logística"
        );

        campo(
            "pred-dataset",
            estado.modelo.dataset
        );

        campo(
            "pred-estado-modelo",
            "Experimental"
        );

        campo(
            "pred-validacion-chile",
            "No"
        );

        return true;

    } catch (error) {

        limpiarModelo();

        establecerBadge(
            "pred-estado-servicio",
            "No disponible",
            "inactivo"
        );

        mostrarMensaje(
            `No fue posible consultar el servicio predictivo: ${mensajeError(error)}`,
            false
        );

        return false;
    }
}


// ==================================================
// SELECTOR DE PERÍODOS
// ==================================================

function actualizarSelectorPeriodos() {

    reiniciarSelector(
        "pred-filtro-periodo",
        "Todos los períodos"
    );

    const periodos = new Map();

    estado.cursos
        .filter(curso => curso.estado)
        .forEach(curso => {

            periodos.set(
                curso.id_periodo,
                codigoPeriodo(curso)
            );
        });

    const ordenados = [...periodos.entries()]
        .sort(
            (a, b) => b[1].localeCompare(a[1])
        );

    const selector = el(
        "pred-filtro-periodo"
    );

    ordenados.forEach(([id, codigo]) => {

        agregarOpcion(
            selector,
            id,
            codigo
        );
    });
}


// ==================================================
// SELECTOR DE CURSOS
// ==================================================

function actualizarSelectorCursos() {

    reiniciarSelector(
        "pred-curso",
        "Seleccionar curso"
    );

    const periodo = el(
        "pred-filtro-periodo"
    ).value;

    const cursos = estado.cursos.filter(
        curso =>
            curso.estado &&
            (
                !periodo ||
                curso.id_periodo === periodo
            )
    );

    cursos.sort(
        (a, b) =>
            nombreCurso(a).localeCompare(
                nombreCurso(b),
                "es"
            )
    );

    const selector = el("pred-curso");

    cursos.forEach(curso => {

        agregarOpcion(
            selector,
            curso.id_curso,
            nombreCurso(curso)
        );
    });

    texto(
        "pred-estado-seleccion",
        cursos.length > 0
            ? `${cursos.length} curso(s) activo(s) disponible(s).`
            : "No existen cursos activos para el período seleccionado."
    );
}


// ==================================================
// CARGA DE CATÁLOGOS
// ==================================================

async function cargarCursos() {

    estado.catalogosDisponibles = false;

    estado.cursos = [];

    limpiarCurso();

    actualizarSelectorPeriodos();

    actualizarSelectorCursos();

    try {

        const datos = await apiRequest(
            "/cursos"
        );

        estado.cursos = validarCursos(
            datos
        );

        estado.catalogosDisponibles = true;

        actualizarSelectorPeriodos();

        actualizarSelectorCursos();

        return true;

    } catch (error) {

        mostrarMensaje(
            `No fue posible cargar los cursos: ${mensajeError(error)}`,
            false
        );

        return false;
    }
}


// ==================================================
// SELECTOR DE ESTUDIANTES
// ==================================================

function actualizarSelectorEstudiantes() {

    reiniciarSelector(
        "pred-estudiante",
        "Seleccionar estudiante"
    );

    const filtro = normalizarTexto(
        el("pred-buscar-estudiante").value
    );

    const inscripciones =
        estado.inscripciones.filter(inscripcion => {

            if (!inscripcionPendiente(inscripcion)) {
                return false;
            }

            const informacion = normalizarTexto(
                nombreEstudiante(inscripcion)
            );

            const rut = normalizarTexto(
                inscripcion.rut_estudiante
            ).replace(/[.\-\s]/g, "");

            const filtroRut = filtro.replace(
                /[.\-\s]/g,
                ""
            );

            return !filtro ||
                informacion.includes(filtro) ||
                (
                    filtroRut.length > 0 &&
                    rut.includes(filtroRut)
                );
        });

    inscripciones.sort(
        (a, b) =>
            a.nombre_estudiante.localeCompare(
                b.nombre_estudiante,
                "es"
            )
    );

    const selector = el(
        "pred-estudiante"
    );

    inscripciones.forEach(inscripcion => {

        agregarOpcion(
            selector,
            inscripcion.id_inscripcion,
            nombreEstudiante(inscripcion)
        );
    });

    texto(
        "pred-estado-seleccion",
        inscripciones.length > 0
            ? `${inscripciones.length} inscripción(es) pendiente(s) encontrada(s).`
            : "No existen inscripciones pendientes que coincidan con la selección."
    );
}


// ==================================================
// SELECCIONAR CURSO
// ==================================================

async function seleccionarCurso() {

    if (
        estado.cargando ||
        estado.generando ||
        !autorizado()
    ) {
        return;
    }

    const idCurso = el(
        "pred-curso"
    ).value;

    limpiarMensaje();

    limpiarCurso();

    if (!idCurso) {

        actualizarInterfaz();

        return;
    }

    const curso = estado.cursos.find(
        registro =>
            registro.id_curso === idCurso &&
            registro.estado
    );

    if (!curso) {

        mostrarMensaje(
            "El curso seleccionado no es válido.",
            false
        );

        actualizarInterfaz();

        return;
    }

    estado.cursoSeleccionado = curso;

    campo("pred-curso", idCurso);

    campo(
        "pred-docente",
        curso.nombre_docente
    );

    campo(
        "pred-periodo",
        codigoPeriodo(curso)
    );

    estado.cargando = true;

    texto(
        "pred-estado-seleccion",
        "Cargando inscripciones..."
    );

    actualizarInterfaz();

    try {

        const datos = await apiRequest(
            `/inscripciones?id_curso=${encodeURIComponent(idCurso)}`
        );

        estado.inscripciones =
            validarInscripciones(
                datos,
                curso
            );

        estado.inscripcionesDisponibles = true;

        actualizarSelectorEstudiantes();

    } catch (error) {

        estado.inscripciones = [];

        estado.inscripcionesDisponibles = false;

        mostrarMensaje(
            `No fue posible cargar las inscripciones: ${mensajeError(error)}`,
            false
        );

        texto(
            "pred-estado-seleccion",
            "No fue posible recuperar las inscripciones."
        );

    } finally {

        estado.cargando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// SELECCIONAR ESTUDIANTE
// ==================================================

function seleccionarEstudiante() {

    if (
        estado.cargando ||
        estado.generando ||
        !autorizado()
    ) {
        return;
    }

    const id = el(
        "pred-estudiante"
    ).value;

    limpiarMensaje();

    limpiarEstudiante();

    if (!id) {

        actualizarInterfaz();

        return;
    }

    const inscripcion = estado.inscripciones.find(
        registro =>
            registro.id_inscripcion === id &&
            inscripcionPendiente(registro)
    );

    if (!inscripcion) {

        mostrarMensaje(
            "La inscripción seleccionada no es válida.",
            false
        );

        actualizarInterfaz();

        return;
    }

    estado.inscripcionSeleccionada =
        inscripcion;

    campo(
        "pred-estudiante",
        inscripcion.id_inscripcion
    );

    campo(
        "pred-id-inscripcion",
        inscripcion.id_inscripcion
    );

    campo(
        "pred-fecha-inscripcion",
        formatearFecha(
            inscripcion.fecha_inscripcion
        )
    );

    texto(
        "pred-estado-seleccion",
        "Inscripción seleccionada. El servidor verificará su elegibilidad al generar la predicción."
    );

    actualizarInterfaz();
}


// ==================================================
// VALIDACIÓN DE LA PREDICCIÓN
// ==================================================

function validarPrediccion(datos, inscripcion, curso) {

    const contexto = datos?.contexto_academico;

    const variables = datos?.variables_predictivas;

    const resultado = datos?.resultado_predictivo;

    if (
        !contexto ||
        !variables ||
        !resultado ||
        String(contexto.id_inscripcion) !==
            inscripcion.id_inscripcion ||
        String(contexto.id_curso) !==
            curso.id_curso ||
        contexto.id_asignatura !==
            curso.id_asignatura ||
        contexto.curso_activo !== true ||
        resultado.version_modelo !==
            estado.modelo.version ||
        resultado.dia_corte !==
            estado.modelo.dia_corte ||
        !numeroValido(resultado.umbral) ||
        Math.abs(
            resultado.umbral - estado.modelo.umbral
        ) > 0.000001 ||
        resultado.modelo_experimental !== true ||
        resultado.validado_con_datos_chilenos !== false ||
        !Array.isArray(resultado.advertencias) ||
        resultado.advertencias.length === 0 ||
        !resultado.advertencias.every(
            aviso =>
                typeof aviso === "string" &&
                aviso.trim().length > 0
        ) ||
        !Array.isArray(
            resultado.variables_fuera_de_rango
        ) ||
        typeof resultado.fuera_rango_entrenamiento !==
            "boolean"
    ) {

        throw new Error(
            "La respuesta predictiva no es válida o no corresponde a la inscripción seleccionada."
        );
    }

    if (
        resultado.fuera_rango_entrenamiento !==
        (
            resultado.variables_fuera_de_rango.length > 0
        )
    ) {

        throw new Error(
            "La información de extrapolación es inconsistente."
        );
    }

    const camposEnteros = [
        "evaluaciones_entregadas",
        "calificaciones_conocidas",
        "calificaciones_desconocidas",
        "num_of_prev_attempts"
    ];

    camposEnteros.forEach(nombre => {

        if (
            !Number.isInteger(variables[nombre]) ||
            variables[nombre] < 0
        ) {

            throw new Error(
                `Variable predictiva inválida: ${nombre}.`
            );
        }
    });

    if (
        variables.calificaciones_conocidas +
        variables.calificaciones_desconocidas !==
        variables.evaluaciones_entregadas ||
        !numeroValido(
            variables.ponderacion_entregada
        ) ||
        variables.ponderacion_entregada < 0 ||
        variables.ponderacion_entregada > 100
    ) {

        throw new Error(
            "Las variables predictivas son inconsistentes."
        );
    }

    if (
        variables.promedio_dia_60 !== null &&
        (
            !numeroValido(
                variables.promedio_dia_60
            ) ||
            variables.promedio_dia_60 < 1 ||
            variables.promedio_dia_60 > 7
        )
    ) {

        throw new Error(
            "El promedio predictivo no es válido."
        );
    }

    if (
        (variables.promedio_dia_60 === null) !==
        (variables.calificaciones_conocidas === 0)
    ) {

        throw new Error(
            "El promedio y las calificaciones conocidas son inconsistentes."
        );
    }

    if (
        variables.evaluaciones_entregadas === 0 &&
        variables.ponderacion_entregada !== 0
    ) {

        throw new Error(
            "La ponderación de las entregas es inconsistente."
        );
    }

    if (
        resultado.estado_prediccion === "abstencion"
    ) {

        if (
            resultado.probabilidad_reprobacion !== null ||
            resultado.porcentaje_reprobacion !== null ||
            resultado.prediccion !== null ||
            resultado.genera_alerta !== false ||
            resultado.fuera_rango_entrenamiento !== true
        ) {

            throw new Error(
                "La respuesta de abstención es inconsistente."
            );
        }

    } else if (
        resultado.estado_prediccion === "disponible"
    ) {

        const probabilidad =
            resultado.probabilidad_reprobacion;

        const porcentaje =
            resultado.porcentaje_reprobacion;

        if (
            !numeroValido(probabilidad) ||
            probabilidad < 0 ||
            probabilidad > 1 ||
            !numeroValido(porcentaje) ||
            porcentaje < 0 ||
            porcentaje > 100 ||
            Math.abs(
                porcentaje - probabilidad * 100
            ) > 0.005001 ||
            resultado.fuera_rango_entrenamiento !== false ||
            typeof resultado.genera_alerta !== "boolean" ||
            resultado.genera_alerta !==
                (probabilidad >= resultado.umbral) ||
            resultado.prediccion !==
                (resultado.genera_alerta ? 1 : 0)
        ) {

            throw new Error(
                "La clasificación predictiva es inconsistente."
            );
        }

    } else {

        throw new Error(
            "Estado de predicción desconocido."
        );
    }

    resultado.variables_fuera_de_rango.forEach(
        registro => {

            if (
                !registro ||
                !Object.hasOwn(
                    NOMBRES_VARIABLES,
                    registro.variable
                ) ||
                !numeroValido(
                    registro.valor_recibido
                ) ||
                !numeroValido(
                    registro.minimo_entrenamiento
                ) ||
                !numeroValido(
                    registro.maximo_entrenamiento
                ) ||
                registro.minimo_entrenamiento >
                    registro.maximo_entrenamiento ||
                (
                    registro.valor_recibido >=
                        registro.minimo_entrenamiento &&
                    registro.valor_recibido <=
                        registro.maximo_entrenamiento
                )
            ) {

                throw new Error(
                    "Se recibió una variable fuera de rango inválida."
                );
            }
        }
    );

    return datos;
}


// ==================================================
// MOSTRAR CONTEXTO ACADÉMICO
// ==================================================

function mostrarContexto(contexto, inscripcion, resultado) {

    texto(
        "pred-resultado-estudiante",
        nombreEstudiante(inscripcion)
    );

    texto(
        "pred-resultado-asignatura",
        `${contexto.id_asignatura} - ${contexto.nombre_asignatura}`
    );

    texto(
        "pred-resultado-curso",
        contexto.id_curso
    );

    texto(
        "pred-resultado-inscripcion",
        contexto.id_inscripcion
    );

    texto(
        "pred-inicio-periodo",
        formatearFecha(
            contexto.fecha_inicio_periodo
        )
    );

    texto(
        "pred-fecha-corte",
        formatearFecha(
            contexto.fecha_corte
        )
    );

    texto(
        "pred-dias-transcurridos",
        contexto.dias_transcurridos
    );

    texto(
        "pred-version-resultado",
        resultado.version_modelo
    );
}


// ==================================================
// MOSTRAR VARIABLES PREDICTIVAS
// ==================================================

function mostrarVariables(variables) {

    campo(
        "pred-promedio",
        variables.promedio_dia_60 === null
            ? "No disponible"
            : formatearNumero(
                variables.promedio_dia_60
            )
    );

    campo(
        "pred-entregadas",
        variables.evaluaciones_entregadas
    );

    campo(
        "pred-conocidas",
        variables.calificaciones_conocidas
    );

    campo(
        "pred-desconocidas",
        variables.calificaciones_desconocidas
    );

    campo(
        "pred-ponderacion",
        formatearPorcentaje(
            variables.ponderacion_entregada
        )
    );

    campo(
        "pred-intentos",
        variables.num_of_prev_attempts
    );

    mostrar("pred-panel-variables");
}


// ==================================================
// MOSTRAR VARIABLES FUERA DEL RANGO
// ==================================================

function mostrarFueraRango(registros) {

    const tbody = el(
        "pred-lista-fuera-rango"
    );

    tbody.replaceChildren();

    registros.forEach(registro => {

        const fila = document.createElement(
            "tr"
        );

        const valores = [
            NOMBRES_VARIABLES[registro.variable],
            formatearNumero(
                registro.valor_recibido
            ),
            formatearNumero(
                registro.minimo_entrenamiento
            ),
            formatearNumero(
                registro.maximo_entrenamiento
            )
        ];

        valores.forEach(valor => {

            const celda = document.createElement(
                "td"
            );

            celda.textContent = valor;

            fila.appendChild(celda);
        });

        tbody.appendChild(fila);
    });

    mostrar(
        "pred-panel-fuera-rango",
        registros.length > 0
    );
}


// ==================================================
// MOSTRAR ADVERTENCIAS
// ==================================================

function mostrarAdvertencias(advertencias) {

    const lista = el(
        "pred-lista-advertencias"
    );

    lista.replaceChildren();

    advertencias.forEach(advertencia => {

        const elemento = document.createElement(
            "li"
        );

        elemento.textContent = advertencia;

        lista.appendChild(elemento);
    });

    mostrar(
        "pred-panel-advertencias",
        advertencias.length > 0
    );
}


// ==================================================
// MOSTRAR RESULTADO PREDICTIVO
// ==================================================

function mostrarPrediccion(datos, inscripcion) {

    const contexto =
        datos.contexto_academico;

    const variables =
        datos.variables_predictivas;

    const resultado =
        datos.resultado_predictivo;

    mostrarContexto(
        contexto,
        inscripcion,
        resultado
    );

    mostrarVariables(variables);

    mostrarFueraRango(
        resultado.variables_fuera_de_rango
    );

    mostrarAdvertencias(
        resultado.advertencias
    );

    if (
        resultado.estado_prediccion === "abstencion"
    ) {

        texto(
            "pred-probabilidad",
            "No disponible"
        );

        establecerBadge(
            "pred-clasificacion",
            "Predicción no concluyente"
        );

        establecerBadge(
            "pred-estado-resultado",
            "Abstención"
        );

        texto(
            "pred-alerta",
            "No evaluable"
        );

        texto(
            "pred-resumen-resultado",
            "El modelo se abstiene de emitir una clasificación. Este resultado no debe interpretarse como ausencia de riesgo."
        );

        mostrar(
            "pred-contenedor-barra",
            false
        );

    } else {

        texto(
            "pred-probabilidad",
            formatearPorcentaje(
                resultado.porcentaje_reprobacion
            )
        );

        establecerBadge(
            "pred-estado-resultado",
            "Disponible",
            "activo"
        );

        if (resultado.genera_alerta) {

            establecerBadge(
                "pred-clasificacion",
                "Riesgo de reprobación",
                "inactivo"
            );

            texto(
                "pred-alerta",
                "Sí"
            );

            texto(
                "pred-resumen-resultado",
                "La estimación alcanza el umbral de alerta. Se recomienda revisar la situación académica del estudiante."
            );

        } else {

            establecerBadge(
                "pred-clasificacion",
                "Sin alerta",
                "activo"
            );

            texto(
                "pred-alerta",
                "No"
            );

            texto(
                "pred-resumen-resultado",
                "La estimación es inferior al umbral de alerta. Esto no garantiza la aprobación de la asignatura."
            );
        }

        el("pred-barra-probabilidad").value =
            resultado.porcentaje_reprobacion;

        texto(
            "pred-texto-umbral",
            `Umbral de alerta: ${formatearPorcentaje(resultado.umbral * 100)}`
        );

        mostrar(
            "pred-contenedor-barra"
        );
    }

    mostrar("pred-panel-vacio", false);

    mostrar("pred-panel-resultado");
}


// ==================================================
// GENERAR PREDICCIÓN
// ==================================================

async function generarPrediccion() {

    if (
        estado.cargando ||
        estado.generando ||
        !autorizado() ||
        !estado.servicioDisponible ||
        !estado.modelo ||
        !estado.inscripcionesDisponibles ||
        !estado.cursoSeleccionado ||
        !estado.inscripcionSeleccionada
    ) {
        return;
    }

    const curso =
        estado.cursoSeleccionado;

    const inscripcion =
        estado.inscripcionSeleccionada;

    const id =
        inscripcion.id_inscripcion;

    if (
        !identificadorValido(id) ||
        !inscripcionPendiente(inscripcion)
    ) {

        mostrarMensaje(
            "La inscripción seleccionada no es válida.",
            false
        );

        return;
    }

    limpiarMensaje();

    limpiarResultado();

    estado.generando = true;

    actualizarInterfaz();

    try {

        const datos = await apiRequest(
            `${ENDPOINT}/prediccion?id_inscripcion=${encodeURIComponent(id)}`
        );

        if (!autorizado()) {

            limpiarResultado();

            return;
        }

        const respuesta = validarPrediccion(
            datos,
            inscripcion,
            curso
        );

        mostrarPrediccion(
            respuesta,
            inscripcion
        );

        if (
            respuesta.resultado_predictivo
                .estado_prediccion === "abstencion"
        ) {

            mostrarMensaje(
                "Consulta completada. El modelo emitió una abstención; revisa las variables fuera de rango."
            );

        } else {

            mostrarMensaje(
                "Predicción generada correctamente."
            );
        }

    } catch (error) {

        limpiarResultado();

        if (
            error?.estado === 503 ||
            error?.estado === 502
        ) {

            limpiarModelo();

            establecerBadge(
                "pred-estado-servicio",
                "No disponible",
                "inactivo"
            );
        }

        if (error?.estado === 409) {

            mostrarMensaje(
                `Inscripción no elegible: ${mensajeError(error)}`,
                false
            );

        } else {

            mostrarMensaje(
                `No fue posible generar la predicción: ${mensajeError(error)}`,
                false
            );
        }

    } finally {

        estado.generando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// ACTUALIZAR SERVICIO
// ==================================================

async function actualizarServicio() {

    if (
        estado.cargando ||
        estado.generando ||
        !autorizado()
    ) {
        return;
    }

    estado.cargando = true;

    limpiarMensaje();

    limpiarResultado();

    actualizarInterfaz();

    try {

        const disponible =
            await consultarServicio();

        if (disponible) {

            mostrarMensaje(
                "Servicio predictivo disponible. Información del modelo actualizada."
            );
        }

    } finally {

        estado.cargando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// ACTUALIZAR CATÁLOGOS
// ==================================================

async function actualizarCatalogos() {

    if (
        estado.cargando ||
        estado.generando ||
        !autorizado()
    ) {
        return;
    }

    estado.cargando = true;

    limpiarMensaje();

    actualizarInterfaz();

    try {

        const cargado = await cargarCursos();

        if (cargado) {

            mostrarMensaje(
                "Información académica actualizada correctamente."
            );
        }

    } finally {

        estado.cargando = false;

        actualizarInterfaz();
    }
}


// ==================================================
// VERIFICAR CONEXIÓN CON POSTGRESQL
// ==================================================

async function verificarConexion() {

    const indicador =
        document.getElementById(
            "estado-bd-sidebar"
        ) ||
        document.querySelector(
            ".environment-note small"
        );

    if (!indicador) {
        return;
    }

    try {

        const datos = await apiRequest(
            "/estado"
        );

        indicador.textContent =
            datos?.base_de_datos === "disponible"
                ? "Conectado"
                : "Verificar conexión";

    } catch {

        indicador.textContent =
            "Desconectado";
    }
}


// ==================================================
// REGISTRO DE EVENTOS
// ==================================================

function registrarEventos() {

    el("pred-filtro-periodo")
        .addEventListener("change", () => {

            limpiarMensaje();

            limpiarCurso();

            actualizarSelectorCursos();

            actualizarInterfaz();
        });

    el("pred-curso")
        .addEventListener(
            "change",
            seleccionarCurso
        );

    el("pred-buscar-estudiante")
        .addEventListener("input", () => {

            limpiarMensaje();

            limpiarEstudiante();

            actualizarSelectorEstudiantes();

            actualizarInterfaz();
        });

    el("pred-estudiante")
        .addEventListener(
            "change",
            seleccionarEstudiante
        );

    el("pred-generar")
        .addEventListener(
            "click",
            generarPrediccion
        );

    el("pred-limpiar-seleccion")
        .addEventListener(
            "click",
            limpiarSeleccion
        );

    el("pred-actualizar-servicio")
        .addEventListener(
            "click",
            actualizarServicio
        );

    el("pred-actualizar-catalogos")
        .addEventListener(
            "click",
            actualizarCatalogos
        );
}


// ==================================================
// INICIALIZACIÓN DEL MÓDULO
// ==================================================

async function iniciarModulo() {

    const sesion = await inicializarSesion({

        permisos: PERMISOS,

        roles: [
            "Personal"
        ]
    });

    if (!sesion || !autorizado()) {
        return;
    }

    if (!renderSidebar("predicciones")) {
        return;
    }

    limpiarMensaje();

    limpiarResultado();

    limpiarCurso();

    registrarEventos();

    estado.cargando = true;

    actualizarInterfaz();

    mostrar("contenido");

    document.body.hidden = false;

    verificarConexion();

    try {

        const servicio =
            await consultarServicio();

        const cursos =
            await cargarCursos();

        if (servicio && cursos) {

            mostrarMensaje(
                "Módulo predictivo disponible. Selecciona un curso académico."
            );
        }

    } finally {

        estado.cargando = false;

        actualizarInterfaz();
    }
}

iniciarModulo().catch(error => {

    console.error(
        "Error al inicializar el módulo predictivo:",
        error
    );

    const mensaje = el("pred-mensaje");

    if (mensaje) {

        mostrarMensaje(
            `No fue posible inicializar el módulo predictivo: ${mensajeError(error)}`,
            false
        );
    }
});
