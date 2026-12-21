"use strict";

// Historial de cambios de la matriz de roles y permisos
// (GET /api/roles/auditoria). Solo lectura.

import { apiRequest } from "./api.js";
import { crear, el } from "./panel-componentes.js";


const POR_PAGINA = 25;

const estado = {
    desplazamiento: 0,
    total: 0,
    consulta: 0,
    montado: false
};


// ==================================================
// FORMATO
// ==================================================

function formatearFecha(iso) {

    const fecha = new Date(iso);

    if (Number.isNaN(fecha.getTime())) {
        return iso || "—";
    }

    return fecha.toLocaleString("es-CL", {
        dateStyle: "short",
        timeStyle: "short"
    });
}

function mostrarAviso(texto, correcto = true) {

    const aviso = el("hist-mensaje");

    aviso.textContent = texto;
    aviso.classList.toggle("mensaje-error", !correcto);
    aviso.setAttribute("role", correcto ? "status" : "alert");
    aviso.hidden = !texto;
}

function filtrosActivos() {

    const formulario = new FormData(el("hist-filtros"));

    const filtros = {};

    for (const [clave, valor] of formulario.entries()) {

        const texto = String(valor).trim();

        if (texto) {
            filtros[clave] = texto;
        }
    }

    return filtros;
}


// ==================================================
// TABLA
// ==================================================

function mostrarRegistros(registros, hayFiltros) {

    const contenedor = el("hist-tabla");

    if (!registros.length) {

        contenedor.replaceChildren(crear(
            "p",
            "panel-vacio",
            hayFiltros
                ? "Ningún cambio coincide con los filtros."
                : "Todavía no se han modificado permisos desde esta pantalla."
        ));

        return;
    }

    const cabecera = crear("tr");

    ["Fecha", "Rol", "Cambio", "Permiso", "Realizado por"].forEach(titulo => {

        const celda = crear("th", "", titulo);
        celda.scope = "col";
        cabecera.append(celda);
    });

    const cuerpo = crear("tbody");

    registros.forEach(registro => {

        const fila = crear("tr");

        const permiso = crear("td");
        permiso.append(crear("strong", "", registro.nombre_permiso || registro.codigo_permiso));
        permiso.append(crear(
            "small",
            "mono",
            registro.nombre_permiso
                ? registro.codigo_permiso
                : "Permiso que ya no existe"
        ));

        const usuario = crear("td", "", registro.nombre_usuario);

        if (registro.cuenta_eliminada) {
            usuario.append(crear("small", "", "Cuenta eliminada"));
        }

        // Símbolo y texto: la acción no depende del color.
        const accion = registro.accion === "Agregado"
            ? "+ Agregado"
            : "− Quitado";

        fila.append(
            crear("td", "hist-fecha", formatearFecha(registro.fecha)),
            crear("td", "", registro.rol),
            crear("td", `hist-accion ${registro.accion === "Agregado" ? "agregado" : "quitado"}`, accion),
            permiso,
            usuario
        );

        cuerpo.append(fila);
    });

    const encabezado = crear("thead");
    encabezado.append(cabecera);

    const tabla = crear("table", "data-table tabla-panel hist-tabla");
    tabla.append(encabezado, cuerpo);

    const marco = crear("div", "table-scroll");
    marco.append(tabla);

    contenedor.replaceChildren(marco);
}

function mostrarPaginacion(cantidad) {

    const desde = cantidad ? estado.desplazamiento + 1 : 0;
    const hasta = estado.desplazamiento + cantidad;

    el("hist-rango").textContent = estado.total
        ? `${desde}–${hasta} de ${estado.total}`
        : "";

    el("hist-anterior").disabled = estado.desplazamiento === 0;
    el("hist-siguiente").disabled = hasta >= estado.total;

    el("hist-paginacion").hidden = estado.total <= POR_PAGINA;
}


// ==================================================
// CONSULTA
// ==================================================

export async function recargarHistorial() {

    if (!estado.montado) {
        return;
    }

    const actual = ++estado.consulta;

    const filtros = filtrosActivos();

    const parametros = new URLSearchParams({
        ...filtros,
        limite: String(POR_PAGINA),
        desplazamiento: String(estado.desplazamiento)
    });

    mostrarAviso("Cargando historial...");

    try {

        const datos = await apiRequest(`/roles/auditoria?${parametros}`);

        if (actual !== estado.consulta) {
            return;
        }

        if (!datos.disponible) {

            el("hist-tabla").replaceChildren();
            el("hist-paginacion").hidden = true;

            mostrarAviso(
                "El historial no está disponible: falta ejecutar " +
                "sql/academico_rbac.sql en la base de datos.",
                false
            );

            return;
        }

        estado.total = datos.total;

        // Se borró el último registro de la página (otra pestaña).
        if (!datos.registros.length && estado.desplazamiento > 0) {

            estado.desplazamiento = 0;

            await recargarHistorial();

            return;
        }

        mostrarRegistros(datos.registros, Object.keys(filtros).length > 0);
        mostrarPaginacion(datos.registros.length);

        mostrarAviso("");

    } catch (error) {

        if (actual !== estado.consulta) {
            return;
        }

        el("hist-tabla").replaceChildren();
        el("hist-paginacion").hidden = true;

        mostrarAviso(
            error.estado === 403
                ? "No tienes permiso para consultar el historial de permisos."
                : `No fue posible cargar el historial: ${error.message}`,
            false
        );
    }
}


// ==================================================
// MONTAJE
// ==================================================

// roles: [{ id_rol, rol }] de la matriz ya cargada.
export function montarHistorialPermisos(roles) {

    const selector = el("hist-rol");

    selector.replaceChildren(
        crear("option", "", "Todos los roles"),
        ...roles.map(rol => {

            const opcion = crear("option", "", rol.rol);
            opcion.value = String(rol.id_rol);

            return opcion;
        })
    );

    selector.options[0].value = "";

    if (estado.montado) {
        return recargarHistorial();
    }

    estado.montado = true;

    el("hist-panel").hidden = false;

    el("hist-filtros").addEventListener("submit", evento => {

        evento.preventDefault();

        estado.desplazamiento = 0;

        recargarHistorial();
    });

    el("hist-filtros").addEventListener("reset", () => {

        estado.desplazamiento = 0;

        // El formulario se vacía después de este evento.
        setTimeout(recargarHistorial);
    });

    el("hist-anterior").addEventListener("click", () => {

        estado.desplazamiento = Math.max(0, estado.desplazamiento - POR_PAGINA);

        recargarHistorial();
    });

    el("hist-siguiente").addEventListener("click", () => {

        estado.desplazamiento += POR_PAGINA;

        recargarHistorial();
    });

    return recargarHistorial();
}
