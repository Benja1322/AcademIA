"use strict";

import { apiRequest } from "./api.js";
import { inicializarSesion } from "./sesion.js";
import { renderSidebar } from "./sidebar.js";
import { conCarrera, montarFiltroCarrera } from "./filtro-carrera.js";

import {
    contar,
    el,
    esNumero,
    MUESTRA_MINIMA,
    mostrarMensaje,
    numero,
    porcentaje,
    sinDato,
    tabla,
    tarjetaKpi,
    tarjetaSinDatos
} from "./panel-componentes.js";


// ==================================================
// CONFIGURACIÓN DE CADA PANEL
// ==================================================
//
// La misma vista sirve a los dos roles. El servidor decide qué
// carreras incluye cada ruta; aquí solo se elige cuál consultar.

const PANELES = {
    institucional: {
        id: "dashboard-admin",
        ruta: "/indicadores/institucional",
        rol: "Administrador"
    },
    carrera: {
        id: "dashboard-jefatura",
        ruta: "/indicadores/carrera",
        rol: "Jefe de Carrera"
    }
};

const panel = PANELES[document.querySelector("main").dataset.panel];

// Descarta respuestas de un filtro que ya cambió.
let consulta = 0;


// ==================================================
// INDICADORES
// ==================================================

// Conteo seguro: un campo ausente cuenta como 0.
const cantidad = valor => esNumero(valor) ? Number(valor) : 0;

function tarjetaTasa(rendimiento) {

    const aprobados = cantidad(rendimiento.aprobados);
    const terminadas = aprobados + cantidad(rendimiento.reprobados);

    if (!terminadas || !esNumero(rendimiento.tasa_aprobacion)) {

        return tarjetaSinDatos(
            "Tasa de aprobación",
            "Aún no hay resultados finales (aprobado o reprobado)."
        );
    }

    const detalle =
        `${numero(aprobados)} de ${contar(terminadas, "resultado final", "resultados finales")}`;

    return tarjetaKpi(
        "Tasa de aprobación",
        porcentaje(rendimiento.tasa_aprobacion),
        terminadas < MUESTRA_MINIMA
            ? `${detalle}. Muestra pequeña: la cifra puede cambiar mucho.`
            : detalle
    );
}

function tarjetaPromedio(rendimiento) {

    if (!esNumero(rendimiento.promedio)) {

        return tarjetaSinDatos(
            "Promedio general",
            "Aún no hay notas registradas."
        );
    }

    return tarjetaKpi(
        "Promedio general",
        numero(rendimiento.promedio, 1),
        "Escala de 1,0 a 7,0"
    );
}

function tarjetaRiesgo(riesgo) {

    const conNotas = cantidad(riesgo.con_notas);
    const sinNotas = cantidad(riesgo.sin_notas);

    if (!conNotas) {

        return tarjetaSinDatos(
            "Bajo 4,0 en curso",
            sinNotas
                ? `${contar(sinNotas, "inscripción", "inscripciones")} en curso, todavía sin notas.`
                : "No hay inscripciones en curso."
        );
    }

    return tarjetaKpi(
        "Bajo 4,0 en curso",
        numero(riesgo.en_riesgo),
        `De ${contar(conNotas, "inscripción", "inscripciones")} con notas; ${numero(sinNotas)} sin notas`
    );
}

function mostrarKpi(datos) {

    const totales = datos.totales || {};
    const rendimiento = datos.rendimiento || {};
    const riesgo = datos.riesgo || {};

    let notaSinMalla = esNumero(totales.estudiantes_sin_malla)
        ? `${contar(totales.estudiantes_sin_malla, "estudiante")} sin malla asignada`
        : "";

    // Solo en el panel del jefe: los que esperan malla en la institución.
    if (esNumero(totales.estudiantes_sin_malla_institucion)) {

        const pendientes = Number(totales.estudiantes_sin_malla_institucion);

        notaSinMalla +=
            `${notaSinMalla ? " en la carrera; " : ""}` +
            `${numero(pendientes)} en la institución ${pendientes === 1 ? "espera" : "esperan"} malla`;
    }

    el("dash-kpi").replaceChildren(

        tarjetaKpi(
            "Estudiantes activos",
            numero(totales.estudiantes_activos),
            notaSinMalla
        ),

        tarjetaKpi(
            "Cursos activos",
            numero(totales.cursos_activos),
            esNumero(totales.docentes) ? contar(totales.docentes, "docente") : ""
        ),

        tarjetaTasa(rendimiento),
        tarjetaPromedio(rendimiento),
        tarjetaRiesgo(riesgo)
    );

    const criterios = [];

    if (riesgo.criterio) {
        criterios.push(`Bajo 4,0: ${riesgo.criterio}`);
    }

    if (datos.criterios?.estudiantes_sin_malla) {
        criterios.push(`Sin malla: ${datos.criterios.estudiantes_sin_malla}`);
    }

    el("dash-criterio").textContent = criterios.join(" ");
}


// ==================================================
// CELDAS CON DATOS INSUFICIENTES
// ==================================================

// Inscripciones de una fila agregada (periodo o carrera).
const inscripciones = fila =>
    cantidad(fila.aprobados) + cantidad(fila.reprobados) +
    cantidad(fila.retirados) + cantidad(fila.en_curso);

function celdaTasa(fila) {

    if (!esNumero(fila.tasa_aprobacion)) {

        return inscripciones(fila)
            ? sinDato("Aún no hay resultados finales (aprobado o reprobado).", "Sin resultados")
            : sinDato("No hay inscripciones registradas.", "Sin inscripciones");
    }

    const terminadas = cantidad(fila.aprobados) + cantidad(fila.reprobados);

    return terminadas < MUESTRA_MINIMA
        ? `${porcentaje(fila.tasa_aprobacion)} (n=${terminadas})`
        : porcentaje(fila.tasa_aprobacion);
}

function celdaPromedio(fila) {

    return esNumero(fila.promedio)
        ? numero(fila.promedio, 1)
        : sinDato("Aún no hay notas registradas.", "Sin notas");
}

// "Bajo 4,0" solo tiene sentido si hay inscripciones en curso con notas.
function celdaRiesgo(fila) {

    const enCurso = cantidad(fila.en_curso);

    if (!enCurso) {
        return sinDato("No hay inscripciones en curso.", "—");
    }

    if (enCurso - cantidad(fila.en_curso_sin_notas) <= 0) {
        return sinDato("Las inscripciones en curso aún no tienen notas.", "Sin notas");
    }

    return numero(fila.en_riesgo);
}

function mostrarTablas(datos) {

    tabla(
        el("dash-periodos"),
        datos.por_periodo || [],
        [
            {
                titulo: "Periodo",
                valor: p => `${String(p.fecha_inicio || "").slice(0, 4) || "?"}-${p.semestre ?? "?"}`
            },
            {
                titulo: "Aprobación",
                barra: p => p.tasa_aprobacion,
                maximo: 100
            },
            {
                titulo: "Tasa",
                numerica: true,
                valor: celdaTasa
            },
            {
                titulo: "Promedio",
                numerica: true,
                valor: celdaPromedio
            },
            {
                titulo: "En curso",
                numerica: true,
                valor: p => numero(p.en_curso)
            }
        ],
        "No hay inscripciones registradas."
    );

    tabla(
        el("dash-trayectorias"),
        datos.trayectorias || [],
        [
            { titulo: "Estado", valor: t => t.estado },
            { titulo: "Cantidad", barra: t => t.cantidad },
            {
                titulo: "Total",
                numerica: true,
                valor: t => numero(t.cantidad)
            }
        ],
        "No hay trayectorias registradas."
    );

    tabla(
        el("dash-asignaturas"),
        datos.asignaturas_criticas || [],
        [
            {
                titulo: "Asignatura",
                valor: a => `${a.id_asignatura} - ${a.nombre}`
            },
            { titulo: "Casos", barra: a => a.casos },
            {
                titulo: "Total",
                numerica: true,
                valor: a => numero(a.casos)
            },
            {
                titulo: "Reprobados",
                numerica: true,
                valor: a => numero(a.reprobados)
            },
            {
                titulo: "Bajo 4,0",
                numerica: true,
                valor: a => numero(a.en_riesgo)
            },
            {
                titulo: "Promedio",
                numerica: true,
                valor: celdaPromedio
            }
        ],
        "Ninguna asignatura tiene reprobaciones ni promedios bajo 4,0."
    );

    if (el("dash-carreras")) {

        tabla(
            el("dash-carreras"),
            datos.por_carrera || [],
            [
                {
                    titulo: "Carrera",
                    valor: c => c.activa ? c.nombre : `${c.nombre} (inactiva)`
                },
                {
                    titulo: "Estudiantes activos",
                    barra: c => c.estudiantes_activos
                },
                {
                    titulo: "Total",
                    numerica: true,
                    valor: c => numero(c.estudiantes_activos)
                },
                {
                    titulo: "Aprobación",
                    numerica: true,
                    valor: celdaTasa
                },
                {
                    titulo: "Promedio",
                    numerica: true,
                    valor: celdaPromedio
                },
                {
                    titulo: "Bajo 4,0",
                    numerica: true,
                    valor: celdaRiesgo
                }
            ],
            "No hay carreras registradas."
        );
    }
}

async function cargarIndicadores() {

    const actual = ++consulta;

    mostrarMensaje("dash-mensaje", "Cargando indicadores...");

    try {

        const datos = await apiRequest(conCarrera(panel.ruta));

        if (actual !== consulta) {
            return;
        }

        mostrarKpi(datos);
        mostrarTablas(datos);

        el("dash-contenido").hidden = false;

        mostrarMensaje("dash-mensaje", "");

    } catch (error) {

        if (actual !== consulta) {
            return;
        }

        // No dejar a la vista los datos de otra carrera.
        el("dash-contenido").hidden = true;

        mostrarMensaje("dash-mensaje", error.message, false);
    }
}


// ==================================================
// CUENTAS DE USUARIO (SOLO ADMINISTRADOR)
// ==================================================

async function cargarUsuarios() {

    const contenedor = el("dash-usuarios");

    if (!contenedor) {
        return;
    }

    try {

        const resumen = await apiRequest("/admin/resumen");

        const filas = [...resumen.por_rol];

        if (resumen.sin_rol) {
            filas.push({ rol: "Sin rol", total: resumen.sin_rol, activos: null });
        }

        filas.push({
            rol: "Total",
            total: resumen.total,
            activos: resumen.activos,
            suma: true
        });

        tabla(
            contenedor,
            filas,
            [
                { titulo: "Rol", valor: r => r.rol },
                { titulo: "Cuentas", barra: r => r.suma ? 0 : r.total },
                {
                    titulo: "Total",
                    numerica: true,
                    valor: r => numero(r.total)
                },
                {
                    titulo: "Activas",
                    numerica: true,
                    valor: r => numero(r.activos)
                }
            ],
            "No hay cuentas registradas."
        );

    } catch (error) {

        contenedor.textContent =
            `No fue posible cargar las cuentas: ${error.message}`;
    }
}


// ==================================================
// INICIO
// ==================================================

async function iniciar() {

    const autorizado = inicializarSesion({
        permisos: ["reportes:ver"],
        roles: [panel.rol]
    });

    if (!autorizado || !renderSidebar(panel.id)) {
        return;
    }

    await montarFiltroCarrera(el("dash-filtros"), cargarIndicadores);

    await Promise.all([cargarIndicadores(), cargarUsuarios()]);
}

iniciar();
