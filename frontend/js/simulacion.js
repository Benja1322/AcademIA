"use strict";

import { apiRequest, esPersonalAcademico } from "./api.js";
import { inicializarSesion } from "./sesion.js";
import { renderSidebar } from "./sidebar.js";

import {
    contar,
    crear,
    el,
    mostrarMensaje,
    numero,
    porcentaje,
    tarjetaKpi
} from "./panel-componentes.js";


// Símbolo y nombre: el estado no depende solo del color.
const ESTADOS = {
    aprobado: "✓ Aprobada",
    en_curso: "▶ En curso",
    disponible: "○ Puede inscribirse",
    condicionado: "◔ Si aprueba lo que cursa",
    bloqueado: "✕ Faltan prerrequisitos"
};

const estado = {
    rut: "",
    consulta: 0
};


// ==================================================
// MALLA Y AVANCE
// ==================================================

function mostrarResumen({ resumen }) {

    el("sim-kpi").replaceChildren(

        tarjetaKpi(
            "Avance en créditos",
            porcentaje(resumen.porcentaje_avance),
            `${numero(resumen.creditos_aprobados)} de ${contar(resumen.creditos_totales, "crédito")}`
        ),

        tarjetaKpi(
            "Aprobadas",
            numero(resumen.aprobados),
            `De ${contar(resumen.total, "asignatura")}`
        ),

        tarjetaKpi("En curso", numero(resumen.en_curso)),

        tarjetaKpi(
            "Puede inscribir",
            numero(resumen.disponibles),
            resumen.condicionados
                ? `${numero(resumen.condicionados)} más si aprueba lo que cursa`
                : ""
        ),

        tarjetaKpi(
            "Bloqueadas",
            numero(resumen.bloqueados),
            "Les faltan prerrequisitos"
        )
    );
}

function mostrarMalla({ malla, ramos }) {

    el("sim-malla-titulo").textContent = malla.nombre;
    el("sim-malla-nota").textContent =
        `${malla.nombre_carrera}. Trayectoria: ${malla.estado_trayectoria}.`;

    const nombres = new Map(ramos.map(ramo => [ramo.id_ramo, ramo.nombre]));

    const semestres = new Map();

    ramos.forEach(ramo => {

        if (!semestres.has(ramo.numero_semestre)) {
            semestres.set(ramo.numero_semestre, []);
        }

        semestres.get(ramo.numero_semestre).push(ramo);
    });

    el("sim-malla").replaceChildren(
        ...[...semestres.keys()].sort((a, b) => a - b).map(semestre => {

            const bloque = crear("section", "semester");

            bloque.append(crear("h3", "", `Semestre ${semestre}`));

            semestres.get(semestre).forEach(ramo => {

                const tarjeta = crear("div", `malla-ramo sim-ramo ${ramo.estado}`);

                tarjeta.append(
                    crear("strong", "", ramo.nombre),
                    crear("span", "sim-estado", ESTADOS[ramo.estado] || ramo.estado),
                    crear(
                        "small",
                        "",
                        `${ramo.id_asignatura} · ${contar(ramo.creditos, "crédito")}`
                    )
                );

                if (ramo.requisitos.length) {

                    tarjeta.append(crear(
                        "small",
                        "",
                        `Requiere: ${ramo.requisitos.map(id => nombres.get(id)).join(", ")}`
                    ));
                }

                if (ramo.reprobaciones) {

                    tarjeta.append(crear(
                        "small",
                        "",
                        `Reprobada ${ramo.reprobaciones === 1 ? "1 vez" : `${ramo.reprobaciones} veces`}`
                    ));
                }

                bloque.append(tarjeta);
            });

            return bloque;
        })
    );
}

function mostrarLista(id, textos) {

    el(id).replaceChildren(
        ...textos.map(texto => crear("li", "", texto))
    );
}

async function consultarMalla(rut) {

    const actual = ++estado.consulta;

    estado.rut = "";

    el("sim-contenido").hidden = true;
    el("sim-resultado").hidden = true;

    mostrarMensaje("sim-mensaje", "Cargando la malla...");

    try {

        const datos = await apiRequest(
            `/simulacion/${encodeURIComponent(rut)}/malla`
        );

        if (actual !== estado.consulta) {
            return;
        }

        estado.rut = rut;

        mostrarResumen(datos);
        mostrarMalla(datos);

        mostrarLista("sim-advertencias", datos.advertencias);
        el("sim-avisos").hidden = !datos.advertencias.length;

        el("sim-contenido").hidden = false;

        mostrarMensaje("sim-mensaje", "");

    } catch (error) {

        if (actual === estado.consulta) {
            mostrarMensaje("sim-mensaje", error.message, false);
        }
    }
}


// ==================================================
// PROYECCIÓN
// ==================================================

function listaRamos(ramos) {
    return ramos.map(ramo => ramo.nombre).join(", ");
}

// Período del que se tomó la oferta, o null si se supuso completa.
function periodoOferta(oferta) {
    return oferta?.fuente === "periodo" ? oferta.periodo : null;
}

function tarjetaEscenario(escenario, oferta) {

    const tarjeta = crear("article", "sim-escenario");

    const postergados = escenario.postergados_por_oferta || [];
    const periodo = periodoOferta(oferta);

    // Etiquetas con texto: no dependen solo del color.
    const etiquetas = crear("div", "sim-etiquetas");

    etiquetas.append(crear("span", "sim-etiqueta", "Estimación"));

    if (!escenario.completa) {
        etiquetas.append(crear("span", "sim-etiqueta alerta", "⚠ Incompleta"));
    }

    if (postergados.length) {
        etiquetas.append(crear("span", "sim-etiqueta alerta", `⚠ Oferta ${periodo || ""}`.trim()));
    }

    let total;

    if (escenario.semestres_restantes === null) {
        total = "No se puede completar";
    } else if (escenario.semestres_restantes === 0) {
        total = "Termina con lo que cursa";
    } else {
        total = contar(escenario.semestres_restantes, "semestre más", "semestres más");
    }

    tarjeta.append(
        etiquetas,
        crear("h3", "", escenario.nombre),
        crear(
            "p",
            "",
            `${escenario.descripcion} Hasta ${contar(escenario.max_creditos, "crédito")} por semestre.`
        ),
        crear("strong", "sim-total", total)
    );

    if (escenario.plan.length) {

        const plan = crear("ol");

        escenario.plan.forEach(semestre => {

            // Semestre sin ramos: lo que podía cursar no se dicta.
            if (!semestre.ramos.length) {

                plan.append(crear(
                    "li",
                    "sim-semestre-vacio",
                    periodo
                        ? `Sin asignaturas: lo que podría cursar no tiene curso en ${periodo}.`
                        : "Sin asignaturas que pueda cursar."
                ));

                return;
            }

            plan.append(crear(
                "li",
                "",
                `${listaRamos(semestre.ramos)} (${contar(semestre.creditos, "crédito")})`
            ));
        });

        tarjeta.append(plan);
    }

    if (postergados.length) {

        const lista = crear("ul");

        postergados.forEach(ramo => {
            lista.append(crear("li", "", ramo.nombre));
        });

        tarjeta.append(
            crear("h4", "", `Sin curso en ${periodo || "el próximo período"} (se mueven al semestre siguiente)`),
            lista
        );
    }

    if (escenario.bloqueados.length) {

        const bloqueados = crear("ul");

        escenario.bloqueados.forEach(ramo => {
            bloqueados.append(crear("li", "", `${ramo.nombre}: ${ramo.motivo}`));
        });

        tarjeta.append(
            crear("h4", "", "Asignaturas que no se pudieron ubicar"),
            bloqueados
        );
    }

    return tarjeta;
}

// ==================================================
// ADVERTENCIAS DE LA PROYECCIÓN
// ==================================================
//
// Siempre visible: la proyección es una estimación. Se destaca
// más cuando depende de datos faltantes o no se pudo completar.

function mostrarAlerta(datos) {

    const avisos = [];

    const oferta = datos.oferta;

    if (oferta?.fuente === "periodo") {

        avisos.push(
            `El primer semestre usa los cursos registrados para ${oferta.periodo}; ` +
            "los siguientes suponen que todas las asignaturas se dictan."
        );

    } else {

        avisos.push(
            "No se conoce la oferta de cursos del próximo período: se supone que " +
            "todas las asignaturas se dictan todos los semestres." +
            (oferta?.motivo ? ` (${oferta.motivo})` : "")
        );
    }

    if (!datos.escenarios.every(escenario => escenario.completa)) {

        avisos.push(
            "Algún escenario no logra ubicar todas las asignaturas: " +
            "revisa la lista de asignaturas que no se pudieron ubicar."
        );
    }

    (datos.advertencias || []).forEach(aviso => {
        if (!avisos.includes(aviso)) {
            avisos.push(aviso);
        }
    });

    const incompleta =
        oferta?.fuente !== "periodo" ||
        (datos.advertencias || []).length > 0 ||
        !datos.escenarios.every(escenario => escenario.completa);

    el("sim-alerta").classList.toggle("sim-alerta-fuerte", incompleta);

    el("sim-alerta-titulo").textContent = incompleta
        ? "⚠ Proyección basada en supuestos e información incompleta"
        : "Proyección estimada";

    mostrarLista("sim-alerta-lista", avisos);

    el("sim-alerta").hidden = false;

    // Los supuestos completos quedan a la vista si hay advertencias.
    el("sim-detalle-supuestos").open = incompleta;
}

async function simular(evento) {

    evento.preventDefault();

    const rut = estado.rut;
    const creditos = el("sim-creditos").value;
    const boton = el("sim-simular");

    if (!rut || boton.disabled) {
        return;
    }

    boton.disabled = true;
    boton.textContent = "Simulando...";

    mostrarMensaje("sim-mensaje", "");

    try {

        const datos = await apiRequest(
            `/simulacion/${encodeURIComponent(rut)}/proyeccion`,
            "POST",
            creditos ? { max_creditos: Number(creditos) } : {}
        );

        // Se consultó a otro estudiante mientras se simulaba.
        if (rut !== estado.rut) {
            return;
        }

        el("sim-escenarios").replaceChildren(
            ...datos.escenarios.map(escenario => tarjetaEscenario(escenario, datos.oferta))
        );

        mostrarLista("sim-supuestos", datos.supuestos);

        mostrarAlerta(datos);

        el("sim-resultado").hidden = false;

    } catch (error) {

        el("sim-resultado").hidden = true;

        mostrarMensaje("sim-mensaje", error.message, false);

    } finally {

        boton.disabled = false;
        boton.textContent = "Simular";
    }
}


// ==================================================
// INICIO
// ==================================================

async function iniciar() {

    if (
        !inicializarSesion({ permisos: ["simulacion:ver"] }) ||
        !renderSidebar("simulacion")
    ) {
        return;
    }

    el("sim-proyectar").addEventListener("submit", simular);

    if (!esPersonalAcademico()) {

        el("sim-descripcion").textContent =
            "Revisa qué asignaturas puedes inscribir y cuántos semestres te faltan.";

        try {

            // La sesión guardada no incluye el RUT.
            const perfil = await apiRequest("/mi-perfil");

            await consultarMalla(perfil.rut);

        } catch (error) {

            mostrarMensaje("sim-mensaje", error.message, false);
        }

        return;
    }

    el("sim-descripcion").textContent =
        "Revisa qué asignaturas puede inscribir un estudiante y cuántos semestres le faltan.";

    el("sim-panel-buscar").hidden = false;

    el("sim-buscar").addEventListener("submit", evento => {

        evento.preventDefault();

        consultarMalla(el("sim-rut").value.trim());
    });

    const rut = new URLSearchParams(window.location.search).get("rut");

    if (rut) {

        el("sim-rut").value = rut;

        await consultarMalla(rut);
    }
}

iniciar();
