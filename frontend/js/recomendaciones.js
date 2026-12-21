"use strict";

import {
    apiRequest,
    esPersonalAcademico
} from "./api.js";

import { inicializarSesion } from "./sesion.js";
import { renderSidebar } from "./sidebar.js";


// ==================================================
// CONFIGURACIÓN
// ==================================================

const ENDPOINT = "/recomendaciones";

const NOMBRES_RESPONSABLE = {
    estudiante: "Estudiante",
    docente: "Docente",
    jefatura: "Jefatura de carrera"
};

const NOMBRES_PRIORIDAD = {
    alta: "Prioridad alta",
    media: "Prioridad media",
    baja: "Prioridad baja"
};

const estado = {
    personal: false,
    cursos: [],
    generando: false
};


// ==================================================
// FUNCIONES GENERALES
// ==================================================

function el(id) {
    return document.getElementById(id);
}

function mostrar(id, visible = true) {

    const elemento = el(id);

    if (!elemento) {
        return;
    }

    elemento.hidden = !visible;

    if (visible) {
        elemento.style.removeProperty("display");
    } else {
        elemento.style.display = "none";
    }
}

function mensajeError(error) {
    return error?.message || "Ocurrió un error inesperado.";
}

function mostrarMensaje(mensaje, correcto = true) {

    const elemento = el("rec-mensaje");

    elemento.className = correcto
        ? "mensaje-api"
        : "mensaje-api mensaje-error";

    elemento.setAttribute("role", correcto ? "status" : "alert");

    elemento.textContent = mensaje;

    mostrar("rec-mensaje");
}

function limpiarMensaje() {
    el("rec-mensaje").textContent = "";
    mostrar("rec-mensaje", false);
}

function reiniciarSelector(id, etiqueta) {

    const selector = el(id);

    selector.replaceChildren();

    agregarOpcion(selector, "", etiqueta);

    selector.value = "";
}

function agregarOpcion(selector, valor, etiqueta) {

    const opcion = document.createElement("option");

    opcion.value = String(valor);

    opcion.textContent = etiqueta;

    selector.appendChild(opcion);
}

function cursoActivo(curso) {
    return [true, "true", "t", 1, "1"].includes(curso?.estado);
}

// Inscripción en curso: sin resultado definitivo ni retiro.
function inscripcionPendiente(inscripcion) {
    return (
        inscripcion &&
        inscripcion.resultado_academico == null &&
        !inscripcion.fecha_retiro
    );
}

function formatearPorcentaje(valor) {

    if (typeof valor !== "number" || !Number.isFinite(valor)) {
        return "—";
    }

    return `${valor.toLocaleString("es-CL", {
        minimumFractionDigits: 1,
        maximumFractionDigits: 1
    })} %`;
}

function formatearNota(valor) {

    if (typeof valor !== "number" || !Number.isFinite(valor)) {
        return "Sin notas";
    }

    return valor.toLocaleString("es-CL", {
        minimumFractionDigits: 1,
        maximumFractionDigits: 1
    });
}

function idSeleccionado() {

    const id = estado.personal
        ? el("rec-estudiante").value
        : el("rec-mi-inscripcion").value;

    return /^[1-9]\d*$/.test(id) ? id : "";
}

function actualizarBoton() {

    el("rec-generar").disabled =
        estado.generando || !idSeleccionado();

    el("rec-generar").textContent = estado.generando
        ? "Generando..."
        : "Generar recomendaciones";
}


// ==================================================
// CARGA DE CATÁLOGOS (PERSONAL ACADÉMICO)
// ==================================================

async function cargarCursos() {

    const selector = el("rec-curso");

    try {

        const datos = await apiRequest("/cursos");

        estado.cursos = Array.isArray(datos)
            ? datos.filter(cursoActivo)
            : [];

        reiniciarSelector(
            "rec-curso",
            estado.cursos.length
                ? "Seleccionar curso"
                : "No hay cursos activos"
        );

        estado.cursos.forEach(curso => {

            agregarOpcion(
                selector,
                curso.id_curso,
                `${curso.id_asignatura} - ${curso.nombre_asignatura} | Paralelo ${curso.paralelo}`
            );
        });

        selector.disabled = estado.cursos.length === 0;

    } catch (error) {

        reiniciarSelector("rec-curso", "No disponible");

        mostrarMensaje(
            `No fue posible cargar los cursos: ${mensajeError(error)}`,
            false
        );
    }
}

async function seleccionarCurso() {

    const idCurso = el("rec-curso").value;

    const selector = el("rec-estudiante");

    reiniciarSelector(
        "rec-estudiante",
        idCurso ? "Cargando estudiantes..." : "Selecciona primero un curso"
    );

    selector.disabled = true;

    limpiarResultado();

    actualizarBoton();

    if (!idCurso) {
        return;
    }

    try {

        const datos = await apiRequest(
            `/inscripciones?id_curso=${encodeURIComponent(idCurso)}`
        );

        // Ignorar respuestas de un curso ya no seleccionado.
        if (el("rec-curso").value !== idCurso) {
            return;
        }

        const pendientes = Array.isArray(datos)
            ? datos.filter(inscripcionPendiente)
            : [];

        reiniciarSelector(
            "rec-estudiante",
            pendientes.length
                ? "Seleccionar estudiante"
                : "No hay estudiantes con la asignatura en curso"
        );

        pendientes.forEach(inscripcion => {

            agregarOpcion(
                selector,
                inscripcion.id_inscripcion,
                `${inscripcion.nombre_estudiante} (${inscripcion.rut_estudiante})`
            );
        });

        selector.disabled = pendientes.length === 0;

    } catch (error) {

        reiniciarSelector("rec-estudiante", "No disponible");

        mostrarMensaje(
            `No fue posible cargar los estudiantes: ${mensajeError(error)}`,
            false
        );
    }

    actualizarBoton();
}


// ==================================================
// CARGA DE INSCRIPCIONES PROPIAS (ESTUDIANTE)
// ==================================================

async function cargarMisInscripciones() {

    const selector = el("rec-mi-inscripcion");

    try {

        // El backend limita la consulta al estudiante autenticado.
        const datos = await apiRequest("/inscripciones");

        const pendientes = Array.isArray(datos)
            ? datos.filter(inscripcionPendiente)
            : [];

        reiniciarSelector(
            "rec-mi-inscripcion",
            pendientes.length
                ? "Seleccionar asignatura"
                : "No tienes asignaturas en curso"
        );

        pendientes.forEach(inscripcion => {

            agregarOpcion(
                selector,
                inscripcion.id_inscripcion,
                `${inscripcion.id_asignatura} - ${inscripcion.nombre_asignatura}`
            );
        });

        selector.disabled = pendientes.length === 0;

    } catch (error) {

        reiniciarSelector("rec-mi-inscripcion", "No disponible");

        mostrarMensaje(
            `No fue posible cargar tus asignaturas: ${mensajeError(error)}`,
            false
        );
    }
}


// ==================================================
// RESULTADO
// ==================================================

function limpiarResultado() {

    mostrar("rec-resultado", false);

    el("rec-lista").replaceChildren();

    el("rec-advertencias").replaceChildren();
}

function crearChip(textoChip, clase = "") {

    const chip = document.createElement("span");

    chip.className = `rec-chip ${clase}`.trim();

    chip.textContent = textoChip;

    return chip;
}

function crearTarjeta(recomendacion, indice) {

    const tarjeta = document.createElement("article");

    tarjeta.className = "rec-card";

    const cabecera = document.createElement("div");

    cabecera.className = "rec-card-head";

    const titulo = document.createElement("h3");

    titulo.textContent = `${indice + 1}. ${recomendacion.titulo}`;

    const chips = document.createElement("div");

    chips.className = "rec-chips";

    chips.append(
        crearChip(
            NOMBRES_PRIORIDAD[recomendacion.prioridad] || recomendacion.prioridad,
            `prioridad-${recomendacion.prioridad}`
        )
    );

    if (estado.personal) {

        chips.append(
            crearChip(
                NOMBRES_RESPONSABLE[recomendacion.responsable] ||
                    recomendacion.responsable
            )
        );
    }

    cabecera.append(titulo, chips);

    const descripcion = document.createElement("p");

    descripcion.textContent = recomendacion.descripcion;

    tarjeta.append(cabecera, descripcion);

    return tarjeta;
}

function mostrarResultado(datos) {

    const rec = datos?.recomendaciones;

    if (
        !rec ||
        typeof rec.resumen !== "string" ||
        !Array.isArray(rec.recomendaciones)
    ) {
        throw new Error("La respuesta de recomendaciones no es válida.");
    }

    const contexto = datos.contexto_academico || {};

    el("rec-titulo-resultado").textContent =
        `Recomendaciones: ${contexto.nombre_asignatura || "asignatura"}`;

    el("rec-contexto").textContent = contexto.fecha_corte
        ? `Basadas en la información registrada hasta el ${contexto.fecha_corte} (día 60 del período).`
        : "";


    // Resumen predictivo: solo para el personal académico.

    const resultado = datos.resultado_predictivo;

    const variables = datos.variables_predictivas;

    if (estado.personal && resultado && variables) {

        el("rec-clasificacion").textContent =
            resultado.clasificacion || "—";

        el("rec-porcentaje").textContent =
            formatearPorcentaje(resultado.porcentaje_reprobacion);

        el("rec-promedio").textContent =
            formatearNota(variables.promedio_dia_60);

        el("rec-ponderacion").textContent =
            formatearPorcentaje(variables.ponderacion_entregada);

        mostrar("rec-prediccion");

    } else {

        mostrar("rec-prediccion", false);
    }

    el("rec-resumen").textContent = rec.resumen;

    el("rec-lista").replaceChildren(
        ...rec.recomendaciones.map(crearTarjeta)
    );

    const advertencias = Array.isArray(rec.advertencias)
        ? rec.advertencias
        : [];

    el("rec-advertencias").replaceChildren(
        ...advertencias.map(textoAdvertencia => {
            const item = document.createElement("li");
            item.textContent = textoAdvertencia;
            return item;
        })
    );

    const origen = rec.generado_por_ia
        ? "IA generativa"
        : "motor de reglas";

    el("rec-meta").textContent = rec.modelo
        ? `Generado por: ${origen} (${rec.modelo}).`
        : "";

    mostrar("rec-resultado");
}


// ==================================================
// GENERAR RECOMENDACIONES
// ==================================================

async function generarRecomendaciones() {

    const id = idSeleccionado();

    if (!id || estado.generando) {
        return;
    }

    estado.generando = true;

    limpiarMensaje();

    limpiarResultado();

    mostrar("rec-cargando");

    actualizarBoton();

    try {

        const datos = await apiRequest(
            `${ENDPOINT}/generar?id_inscripcion=${encodeURIComponent(id)}`
        );

        // Ignorar si la selección cambió mientras se generaba.
        if (idSeleccionado() !== id) {
            return;
        }

        mostrarResultado(datos);

        mostrarMensaje("Recomendaciones generadas correctamente.");

    } catch (error) {

        mostrarMensaje(
            `No fue posible generar las recomendaciones: ${mensajeError(error)}`,
            false
        );

    } finally {

        estado.generando = false;

        mostrar("rec-cargando", false);

        actualizarBoton();
    }
}


// ==================================================
// CONEXIÓN CON POSTGRESQL
// ==================================================

async function verificarConexion() {

    const indicador = el("estado-bd-sidebar");

    if (!indicador) {
        return;
    }

    try {

        const datos = await apiRequest("/estado");

        indicador.textContent =
            datos?.base_de_datos === "disponible"
                ? "Conectado"
                : "Verificar conexión";

    } catch {

        indicador.textContent = "Desconectado";
    }
}


// ==================================================
// INICIALIZACIÓN
// ==================================================

async function iniciarModulo() {

    const sesion = inicializarSesion({
        permisos: ["recomendaciones:ver"]
    });

    if (!sesion) {
        return;
    }

    estado.personal = esPersonalAcademico();

    if (!renderSidebar("recomendaciones")) {
        return;
    }

    el("rec-generar").addEventListener("click", generarRecomendaciones);

    el("rec-curso").addEventListener("change", seleccionarCurso);

    el("rec-estudiante").addEventListener("change", () => {
        limpiarResultado();
        actualizarBoton();
    });

    el("rec-mi-inscripcion").addEventListener("change", () => {
        limpiarResultado();
        actualizarBoton();
    });

    mostrar("rec-panel-personal", estado.personal);

    mostrar("rec-panel-estudiante", !estado.personal);

    if (!estado.personal) {

        el("rec-descripcion").textContent =
            "Recibe recomendaciones personalizadas para mejorar tu " +
            "desempeño en tus asignaturas, a partir de tus notas y entregas.";
    }

    limpiarResultado();

    mostrar("contenido");

    document.body.hidden = false;

    verificarConexion();

    if (estado.personal) {
        await cargarCursos();
    } else {
        await cargarMisInscripciones();
    }

    actualizarBoton();
}

iniciarModulo().catch(error => {

    console.error("Error al inicializar el módulo de recomendaciones:", error);

    mostrarMensaje(
        `No fue posible inicializar el módulo: ${mensajeError(error)}`,
        false
    );
});
