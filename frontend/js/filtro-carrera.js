"use strict";

import {
    apiRequest,
    tienePermiso,
    tieneRol
} from "./api.js";


// ==================================================
// FILTRO POR CARRERA
// ==================================================
//
// Se muestra al Administrador y al Jefe de Carrera. El
// servidor limita los datos del jefe a sus carreras aunque
// este filtro no se use.

let selector = null;


// Agrega id_carrera a una ruta de la API.
export function conCarrera(ruta) {

    if (!selector?.value) {
        return ruta;
    }

    const separador = ruta.includes("?") ? "&" : "?";

    return `${ruta}${separador}id_carrera=` +
        encodeURIComponent(selector.value);
}


// "contenedor" es el grupo de filtros de la página.
export async function montarFiltroCarrera(contenedor, alCambiar) {

    const jefe = tieneRol("Jefe de Carrera");

    if (
        !contenedor ||
        !tienePermiso("carreras:ver") ||
        (!jefe && !tieneRol("Administrador"))
    ) {
        return;
    }

    let carreras;

    try {

        carreras = await apiRequest("/carreras");

    } catch {

        // Sin el catálogo, la página funciona sin filtro.
        return;
    }

    if (!Array.isArray(carreras) || carreras.length === 0) {
        return;
    }

    const campo = document.createElement("div");
    campo.className = "field";

    const etiqueta = document.createElement("label");
    etiqueta.htmlFor = "filtro-carrera";
    etiqueta.textContent = "Carrera";

    selector = document.createElement("select");
    selector.id = "filtro-carrera";

    // Con una sola carrera a cargo no hay nada que elegir.
    if (jefe && carreras.length === 1) {

        selector.add(new Option(carreras[0].nombre, ""));
        selector.disabled = true;

    } else {

        selector.add(new Option(
            jefe ? "Todas mis carreras" : "Todas las carreras",
            ""
        ));

        for (const carrera of carreras) {

            selector.add(new Option(
                carrera.nombre,
                carrera.id_carrera
            ));
        }

        selector.addEventListener("change", alCambiar);
    }

    campo.append(etiqueta, selector);

    contenedor.prepend(campo);
}
