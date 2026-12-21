"use strict";

import {
    apiRequest,
    esPersonalAcademico,
    tienePermiso
} from "./api.js";

import { inicializarSesion } from "./sesion.js";
import { renderSidebar } from "./sidebar.js";

import {
    conCarrera,
    montarFiltroCarrera
} from "./filtro-carrera.js";


// ==================================================
// ESTADO
// ==================================================

const estado = {
    personal: false,
    resumen: null,
    detalle: null,
    miReporte: null,
    solicitudResumen: 0,
    solicitudDetalle: 0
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

    const elemento = el("rep-mensaje");

    elemento.className = correcto
        ? "mensaje-api"
        : "mensaje-api mensaje-error";

    elemento.setAttribute("role", correcto ? "status" : "alert");

    elemento.textContent = mensaje;

    mostrar("rep-mensaje");
}

function limpiarMensaje() {
    el("rep-mensaje").textContent = "";
    mostrar("rep-mensaje", false);
}

function esNumero(valor) {
    return typeof valor === "number" && Number.isFinite(valor);
}

function decimal(valor, decimales = 1) {

    if (!esNumero(valor)) {
        return "—";
    }

    return valor.toLocaleString("es-CL", {
        minimumFractionDigits: decimales,
        maximumFractionDigits: decimales
    });
}

function porcentaje(valor) {
    return esNumero(valor) ? `${decimal(valor)} %` : "—";
}

function nota(valor) {
    return esNumero(valor) ? decimal(valor) : "—";
}

function entero(valor) {
    return esNumero(valor) ? String(valor) : "—";
}

function periodoTexto(fechaInicio, semestre) {

    if (typeof fechaInicio !== "string" || fechaInicio.length < 4) {
        return "—";
    }

    return `${fechaInicio.slice(0, 4)}-${semestre}`;
}

function celda(texto, clase = "") {

    const td = document.createElement("td");

    if (clase) {
        td.className = clase;
    }

    td.textContent = texto;

    return td;
}

function celdaNota(valor, enCurso = true) {

    const td = celda(nota(valor), "rep-num");

    if (enCurso && esNumero(valor) && valor < 4) {
        td.classList.add("rep-nota-baja");
    }

    return td;
}

function celdaEstado(estadoInscripcion) {

    const td = document.createElement("td");

    const chip = document.createElement("span");

    const clase = String(estadoInscripcion || "")
        .toLowerCase()
        .replace(" ", "-");

    chip.className = `rep-estado ${clase}`;

    chip.textContent = estadoInscripcion || "—";

    td.append(chip);

    return td;
}


// ==================================================
// EXPORTACIÓN CSV
// ==================================================

// Separador ";" y coma decimal: formato que Excel
// abre correctamente con configuración regional chilena.

function valorCsv(valor) {

    if (valor === null || valor === undefined) {
        return "";
    }

    if (typeof valor === "number") {
        return String(valor).replace(".", ",");
    }

    let texto = String(valor);

    // Evitar que Excel interprete el texto como fórmula.
    if (/^[=+\-@\t\r]/.test(texto)) {
        texto = `'${texto}`;
    }

    if (/[";\n\r]/.test(texto)) {
        texto = `"${texto.replace(/"/g, '""')}"`;
    }

    return texto;
}

function descargarCsv(nombreArchivo, encabezados, filas) {

    const lineas = [
        encabezados.map(valorCsv).join(";"),
        ...filas.map(fila => fila.map(valorCsv).join(";"))
    ];

    const contenido = "﻿" + lineas.join("\r\n");

    const blob = new Blob([contenido], {
        type: "text/csv;charset=utf-8"
    });

    const url = URL.createObjectURL(blob);

    const enlace = document.createElement("a");

    enlace.href = url;

    enlace.download = nombreArchivo;

    document.body.append(enlace);

    enlace.click();

    enlace.remove();

    URL.revokeObjectURL(url);
}

function fechaArchivo() {
    return new Date().toISOString().slice(0, 10);
}


// ==================================================
// VISTA DEL PERSONAL: RESUMEN
// ==================================================

function llenarPeriodos(periodos) {

    const selector = el("rep-periodo");

    const seleccionado = selector.value;

    selector.replaceChildren();

    const todos = document.createElement("option");

    todos.value = "";

    todos.textContent = "Todos los períodos";

    selector.append(todos);

    for (const periodo of periodos || []) {

        const opcion = document.createElement("option");

        opcion.value = String(periodo.id_periodo);

        opcion.textContent =
            `${periodoTexto(periodo.fecha_inicio, periodo.semestre)} (inicio ${periodo.fecha_inicio})`;

        selector.append(opcion);
    }

    selector.value = seleccionado;

    selector.disabled = false;
}

function mostrarTotales(totales, alcance) {

    el("rep-t-cursos").textContent = entero(totales.cursos);
    el("rep-t-inscritos").textContent = entero(totales.inscritos);
    el("rep-t-tasa").textContent = porcentaje(totales.tasa_aprobacion);
    el("rep-t-promedio").textContent = nota(totales.promedio);
    el("rep-t-en-curso").textContent = entero(totales.en_curso);
    el("rep-t-riesgo").textContent = entero(totales.en_riesgo);
    el("rep-t-resultados").textContent =
        `${entero(totales.aprobados)} / ${entero(totales.reprobados)}`;
    el("rep-t-retirados").textContent = entero(totales.retirados);

    el("rep-titulo-cursos").textContent =
        alcance === "docente"
            ? "Indicadores de mis cursos"
            : "Indicadores por curso";
}

function mostrarCursos(cursos) {

    const cuerpo = el("rep-cursos");

    cuerpo.replaceChildren();

    for (const curso of cursos) {

        const fila = document.createElement("tr");

        const asignatura = document.createElement("td");

        const nombre = document.createElement("strong");

        nombre.textContent = curso.nombre_asignatura;

        const detalle = document.createElement("small");

        detalle.textContent =
            `${curso.id_asignatura} · Paralelo ${curso.paralelo}` +
            (curso.curso_activo ? "" : " · Cerrado");

        asignatura.append(nombre, detalle);

        const accion = document.createElement("td");

        const boton = document.createElement("button");

        boton.type = "button";

        boton.className = "table-link";

        boton.textContent = "Ver detalle";

        boton.addEventListener("click", () => cargarDetalle(curso.id_curso));

        accion.append(boton);

        fila.append(
            asignatura,
            celda(periodoTexto(curso.fecha_inicio_periodo, curso.semestre)),
            celda(curso.nombre_docente || "—"),
            celda(entero(curso.inscritos), "rep-num"),
            celda(entero(curso.aprobados), "rep-num"),
            celda(entero(curso.reprobados), "rep-num"),
            celda(entero(curso.retirados), "rep-num"),
            celda(entero(curso.en_curso), "rep-num"),
            celda(porcentaje(curso.tasa_aprobacion), "rep-num"),
            celdaNota(curso.promedio),
            celda(entero(curso.en_riesgo), "rep-num"),
            accion
        );

        cuerpo.append(fila);
    }

    mostrar("rep-cursos-vacio", cursos.length === 0);
}

async function cargarResumen() {

    const solicitud = ++estado.solicitudResumen;

    const idPeriodo = el("rep-periodo").value;

    el("rep-exportar-resumen").disabled = true;

    mostrar("rep-detalle", false);

    estado.detalle = null;

    try {

        const consulta = idPeriodo
            ? `?id_periodo=${encodeURIComponent(idPeriodo)}`
            : "";

        const datos = await apiRequest(
            conCarrera(`/reportes/resumen${consulta}`)
        );

        if (solicitud !== estado.solicitudResumen) {
            return;
        }

        if (!datos || !Array.isArray(datos.cursos) || !datos.totales) {
            throw new Error("La respuesta del reporte no es válida.");
        }

        estado.resumen = datos;

        llenarPeriodos(datos.periodos);

        mostrarTotales(datos.totales, datos.alcance);

        mostrarCursos(datos.cursos);

        el("rep-exportar-resumen").disabled = false;

        limpiarMensaje();

    } catch (error) {

        if (solicitud !== estado.solicitudResumen) {
            return;
        }

        mostrarMensaje(
            `No fue posible cargar el reporte: ${mensajeError(error)}`,
            false
        );
    }
}

function exportarResumen() {

    const datos = estado.resumen;

    if (!datos || !tienePermiso("reportes:exportar")) {
        return;
    }

    const periodo = el("rep-periodo");

    const sufijo = periodo.value
        ? periodo.selectedOptions[0].textContent.slice(0, 6)
        : "todos";

    descargarCsv(
        `reporte_cursos_${sufijo}_${fechaArchivo()}.csv`,
        [
            "Código asignatura", "Asignatura", "Período", "Paralelo",
            "Docente", "Curso activo", "Inscritos", "Aprobados",
            "Reprobados", "Retirados", "En curso",
            "Tasa de aprobación (%)", "Promedio", "En curso bajo 4,0"
        ],
        datos.cursos.map(c => [
            c.id_asignatura,
            c.nombre_asignatura,
            periodoTexto(c.fecha_inicio_periodo, c.semestre),
            c.paralelo,
            c.nombre_docente,
            c.curso_activo ? "Sí" : "No",
            c.inscritos,
            c.aprobados,
            c.reprobados,
            c.retirados,
            c.en_curso,
            c.tasa_aprobacion,
            c.promedio,
            c.en_riesgo
        ])
    );
}


// ==================================================
// VISTA DEL PERSONAL: DETALLE DE CURSO
// ==================================================

function mostrarDetalle(datos) {

    const curso = datos.curso;

    el("rep-detalle-titulo").textContent =
        `${curso.nombre_asignatura} · Paralelo ${curso.paralelo}`;

    el("rep-detalle-info").textContent =
        `${curso.id_asignatura} · Período ${periodoTexto(curso.fecha_inicio_periodo, curso.semestre)}` +
        ` · Docente: ${curso.nombre_docente || "—"}` +
        ` · ${curso.curso_activo ? "Curso activo" : "Curso cerrado"}` +
        ` · Promedio del curso: ${nota(curso.promedio)}` +
        ` · Tasa de aprobación: ${porcentaje(curso.tasa_aprobacion)}`;


    // Evaluaciones.

    const evaluaciones = el("rep-evaluaciones");

    evaluaciones.replaceChildren();

    for (const ev of datos.evaluaciones) {

        const fila = document.createElement("tr");

        fila.append(
            celda(ev.nombre),
            celda(ev.tipo_evaluacion || "—"),
            celda(ev.fecha_fin || "—"),
            celda(porcentaje(ev.ponderacion), "rep-num"),
            celda(entero(ev.calificadas), "rep-num"),
            celdaNota(ev.promedio),
            celda(nota(ev.nota_minima), "rep-num"),
            celda(nota(ev.nota_maxima), "rep-num"),
            celda(entero(ev.bajo_cuatro), "rep-num")
        );

        evaluaciones.append(fila);
    }

    mostrar("rep-evaluaciones-vacio", datos.evaluaciones.length === 0);


    // Estudiantes.

    const estudiantes = el("rep-estudiantes");

    estudiantes.replaceChildren();

    for (const est of datos.estudiantes) {

        const fila = document.createElement("tr");

        fila.append(
            celda(est.nombre_estudiante),
            celda(est.rut_estudiante, "mono"),
            celdaEstado(est.estado_inscripcion),
            celdaNota(est.promedio, est.estado_inscripcion === "En curso"),
            celda(porcentaje(est.ponderacion_evaluada), "rep-num"),
            celda(entero(est.evaluaciones_calificadas), "rep-num"),
            celda(entero(est.intentos_previos), "rep-num")
        );

        estudiantes.append(fila);
    }

    mostrar("rep-estudiantes-vacio", datos.estudiantes.length === 0);

    mostrar("rep-detalle");

    el("rep-detalle").scrollIntoView({
        behavior: "smooth",
        block: "start"
    });
}

async function cargarDetalle(idCurso) {

    const solicitud = ++estado.solicitudDetalle;

    try {

        const datos = await apiRequest(
            `/reportes/cursos/${encodeURIComponent(idCurso)}`
        );

        if (solicitud !== estado.solicitudDetalle) {
            return;
        }

        if (
            !datos?.curso ||
            !Array.isArray(datos.evaluaciones) ||
            !Array.isArray(datos.estudiantes)
        ) {
            throw new Error("La respuesta del curso no es válida.");
        }

        estado.detalle = datos;

        mostrarDetalle(datos);

    } catch (error) {

        if (solicitud !== estado.solicitudDetalle) {
            return;
        }

        mostrarMensaje(
            `No fue posible cargar el detalle del curso: ${mensajeError(error)}`,
            false
        );
    }
}

function exportarCurso() {

    const datos = estado.detalle;

    if (!datos || !tienePermiso("reportes:exportar")) {
        return;
    }

    const curso = datos.curso;

    descargarCsv(
        `reporte_curso_${curso.id_asignatura}_p${curso.paralelo}_${fechaArchivo()}.csv`,
        [
            "RUT", "Estudiante", "Estado", "Promedio",
            "Ponderación evaluada (%)", "Notas registradas",
            "Intentos previos"
        ],
        datos.estudiantes.map(e => [
            e.rut_estudiante,
            e.nombre_estudiante,
            e.estado_inscripcion,
            e.promedio,
            e.ponderacion_evaluada,
            e.evaluaciones_calificadas,
            e.intentos_previos
        ])
    );
}


// ==================================================
// VISTA DEL ESTUDIANTE
// ==================================================

function mostrarMiReporte(datos) {

    const resumen = datos.resumen;

    el("rep-e-promedio").textContent = nota(resumen.promedio_general);
    el("rep-e-aprobadas").textContent = entero(resumen.aprobadas);
    el("rep-e-en-curso").textContent = entero(resumen.en_curso);
    el("rep-e-creditos").textContent = entero(resumen.creditos_aprobados);

    const cuerpo = el("rep-mis-asignaturas");

    cuerpo.replaceChildren();

    for (const a of datos.asignaturas) {

        const fila = document.createElement("tr");

        const asignatura = document.createElement("td");

        const nombre = document.createElement("strong");

        nombre.textContent = a.nombre_asignatura;

        const detalle = document.createElement("small");

        detalle.textContent = `${a.id_asignatura} · Paralelo ${a.paralelo}`;

        asignatura.append(nombre, detalle);

        fila.append(
            asignatura,
            celda(periodoTexto(a.fecha_inicio_periodo, a.semestre)),
            celda(a.nombre_docente || "—"),
            celda(entero(a.creditos), "rep-num"),
            celdaEstado(a.estado_inscripcion),
            celdaNota(a.promedio, a.estado_inscripcion === "En curso"),
            celda(porcentaje(a.ponderacion_evaluada), "rep-num"),
            celda(
                `${entero(a.evaluaciones_calificadas)} de ${entero(a.total_evaluaciones)}`,
                "rep-num"
            )
        );

        cuerpo.append(fila);
    }

    mostrar("rep-mis-vacio", datos.asignaturas.length === 0);
}

async function cargarMiReporte() {

    try {

        const datos = await apiRequest("/reportes/mi-reporte");

        if (!datos?.resumen || !Array.isArray(datos.asignaturas)) {
            throw new Error("La respuesta del reporte no es válida.");
        }

        estado.miReporte = datos;

        mostrarMiReporte(datos);

        el("rep-exportar-mio").disabled = false;

    } catch (error) {

        mostrarMensaje(
            `No fue posible cargar tu reporte: ${mensajeError(error)}`,
            false
        );
    }
}

function exportarMiReporte() {

    const datos = estado.miReporte;

    if (!datos || !tienePermiso("reportes:exportar")) {
        return;
    }

    descargarCsv(
        `mi_reporte_academico_${fechaArchivo()}.csv`,
        [
            "Código asignatura", "Asignatura", "Período", "Paralelo",
            "Docente", "Créditos", "Estado", "Promedio",
            "Ponderación evaluada (%)", "Notas registradas",
            "Evaluaciones del curso"
        ],
        datos.asignaturas.map(a => [
            a.id_asignatura,
            a.nombre_asignatura,
            periodoTexto(a.fecha_inicio_periodo, a.semestre),
            a.paralelo,
            a.nombre_docente,
            a.creditos,
            a.estado_inscripcion,
            a.promedio,
            a.ponderacion_evaluada,
            a.evaluaciones_calificadas,
            a.total_evaluaciones
        ])
    );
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
        permisos: ["reportes:ver"]
    });

    if (!sesion) {
        return;
    }

    estado.personal = esPersonalAcademico();

    if (!renderSidebar("reportes")) {
        return;
    }

    mostrar("rep-vista-personal", estado.personal);

    mostrar("rep-vista-estudiante", !estado.personal);

    el("rep-periodo").addEventListener("change", cargarResumen);

    el("rep-exportar-resumen").addEventListener("click", exportarResumen);

    el("rep-exportar-curso").addEventListener("click", exportarCurso);

    el("rep-exportar-mio").addEventListener("click", exportarMiReporte);

    if (!estado.personal) {

        el("rep-descripcion").textContent =
            "Tu situación académica: promedios, asignaturas " +
            "aprobadas, en curso y créditos obtenidos.";
    }

    mostrar("contenido");

    document.body.hidden = false;

    verificarConexion();

    if (estado.personal) {

        montarFiltroCarrera(
            el("rep-periodo").closest(".rep-toolbar"),
            cargarResumen
        );

        await cargarResumen();
    } else {
        await cargarMiReporte();
    }
}

iniciarModulo().catch(error => {

    console.error("Error al inicializar los reportes:", error);

    mostrarMensaje(
        `No fue posible inicializar los reportes: ${mensajeError(error)}`,
        false
    );
});
