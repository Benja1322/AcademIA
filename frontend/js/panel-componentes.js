"use strict";

// Piezas compartidas por los paneles de indicadores y la simulación.
// Todo el texto se escribe con textContent: nunca se interpreta HTML.


export const el = id => document.getElementById(id);

export function crear(etiqueta, clase = "", texto = null) {

    const nodo = document.createElement(etiqueta);

    if (clase) {
        nodo.className = clase;
    }

    if (texto !== null && texto !== undefined) {
        nodo.textContent = String(texto);
    }

    return nodo;
}

export function numero(valor, decimales = 0) {

    if (valor === null || valor === undefined || !Number.isFinite(Number(valor))) {
        return "—";
    }

    return Number(valor).toLocaleString("es-CL", {
        minimumFractionDigits: decimales,
        maximumFractionDigits: decimales
    });
}

export function porcentaje(valor) {

    const texto = numero(valor, 1);

    return texto === "—" ? texto : `${texto} %`;
}

// "1 asignatura", "3 asignaturas".
export function contar(cantidad, singular, plural = `${singular}s`) {

    return `${numero(cantidad)} ${Number(cantidad) === 1 ? singular : plural}`;
}

export function mostrarMensaje(id, texto, correcto = true) {

    const mensaje = el(id);

    mensaje.textContent = texto;
    mensaje.classList.toggle("mensaje-error", !correcto);
    mensaje.setAttribute("role", correcto ? "status" : "alert");
    mensaje.hidden = !texto;
}

// ==================================================
// DATOS INSUFICIENTES
// ==================================================
//
// Un valor que no se puede calcular nunca se muestra como 0,
// NaN o vacío: se muestra "Sin datos" con el motivo.

export const MUESTRA_MINIMA = 5;

// Valor de celda para tabla(): texto corto y motivo al pasar el cursor.
export function sinDato(motivo, texto = "Sin datos") {
    return { sinDato: true, texto, motivo };
}

export function esNumero(valor) {
    return valor !== null && valor !== undefined && valor !== "" &&
        Number.isFinite(Number(valor));
}

export function tarjetaSinDatos(titulo, motivo) {

    const tarjeta = crear("div", "kpi-card kpi-sin-datos");

    tarjeta.append(
        crear("small", "", titulo),
        crear("strong", "", "Sin datos"),
        crear("p", "", motivo)
    );

    return tarjeta;
}

export function tarjetaKpi(titulo, valor, nota = "") {

    const tarjeta = crear("div", "kpi-card");

    tarjeta.append(
        crear("small", "", titulo),
        crear("strong", "", valor)
    );

    if (nota) {
        tarjeta.append(crear("p", "", nota));
    }

    return tarjeta;
}


// ==================================================
// TABLA CON BARRAS
// ==================================================
//
// columnas: [{ titulo, valor(fila), numerica?, barra?(fila), maximo? }]
// "barra" devuelve la magnitud; todas las barras de una columna comparten
// escala: "maximo" (100 para porcentajes) o el mayor valor de las filas.

export function tabla(contenedor, filas, columnas, vacio) {

    if (!filas.length) {

        contenedor.replaceChildren(crear("p", "panel-vacio", vacio));

        return;
    }

    const cabecera = crear("tr");

    columnas.forEach(columna => {

        const clase = columna.barra
            ? "celda-barra"
            : columna.numerica ? "num" : "";

        const celda = crear("th", clase, columna.titulo);

        celda.scope = "col";

        cabecera.append(celda);
    });

    const maximos = columnas.map(columna =>
        columna.barra
            ? columna.maximo ||
              Math.max(...filas.map(fila => Number(columna.barra(fila)) || 0))
            : 0
    );

    const cuerpo = crear("tbody");

    filas.forEach(fila => {

        const registro = crear("tr");

        columnas.forEach((columna, indice) => {

            if (!columna.barra) {

                const valor = columna.valor(fila);

                if (valor && valor.sinDato) {

                    const celda = crear(
                        "td",
                        `${columna.numerica ? "num " : ""}celda-sin-dato`,
                        valor.texto
                    );

                    celda.title = valor.motivo;

                    registro.append(celda);

                    return;
                }

                registro.append(crear(
                    "td",
                    columna.numerica ? "num" : "",
                    valor
                ));

                return;
            }

            const celda = crear("td", "celda-barra");
            const magnitud = Number(columna.barra(fila)) || 0;

            if (magnitud > 0 && maximos[indice] > 0) {

                const barra = crear("span", "barra");

                barra.style.width =
                    `${Math.min(100, 100 * magnitud / maximos[indice])}%`;

                // El valor está escrito en la celda vecina.
                barra.setAttribute("aria-hidden", "true");

                celda.append(barra);
            }

            registro.append(celda);
        });

        cuerpo.append(registro);
    });

    const encabezado = crear("thead");
    encabezado.append(cabecera);

    const resultado = crear("table", "data-table tabla-panel");
    resultado.append(encabezado, cuerpo);

    const marco = crear("div", "table-scroll");
    marco.append(resultado);

    contenedor.replaceChildren(marco);
}
