import {
    apiRequest,
    tienePermiso,
    esPersonalAcademico
} from './api.js';

import { inicializarSesion } from './sesion.js';
import { renderSidebar } from './sidebar.js';


// ======================================================
// CONFIGURACIÓN
// ======================================================

const ENDPOINT_CARRERAS = '/carreras';
const ENDPOINT_MALLAS = '/mallas';
const ENDPOINT_ASIGNATURAS = '/asignaturas';

const TIPOS_RAMO = [
    'Obligatorio',
    'Electivo',
    'Optativo'
];


// ======================================================
// FUNCIONES AUXILIARES
// ======================================================

function elemento(id) {

    const resultado = document.getElementById(id);

    if (!resultado) {
        throw new Error(`No se encontró el elemento ${id}.`);
    }

    return resultado;
}


function normalizarTexto(valor) {

    return String(valor ?? '')
        .normalize('NFD')
        .replace(/[\u0300-\u036f]/g, '')
        .trim()
        .toLowerCase();
}


function identificador(valor) {

    const resultado = String(valor ?? '').trim();

    if (!/^[1-9]\d*$/.test(resultado)) {
        throw new Error('Identificador inválido.');
    }

    return resultado;
}


function entero(valor, minimo, maximo) {

    if (
        valor === null ||
        valor === undefined ||
        String(valor).trim() === ''
    ) {
        throw new Error('Debe ingresar un número entero.');
    }

    const numero = Number(valor);

    if (
        !Number.isSafeInteger(numero) ||
        numero < minimo ||
        numero > maximo
    ) {
        throw new Error(
            `El valor debe ser un entero entre ${minimo} y ${maximo}.`
        );
    }

    return numero;
}


function estadoBooleano(valor) {

    if (
        valor === true ||
        valor === 'true' ||
        valor === 1 ||
        valor === '1'
    ) {
        return true;
    }

    if (
        valor === false ||
        valor === 'false' ||
        valor === 0 ||
        valor === '0'
    ) {
        return false;
    }

    throw new Error('Estado recibido inválido.');
}


function textoObligatorio(valor) {

    if (
        typeof valor !== 'string' ||
        !valor.trim()
    ) {
        throw new Error('Se recibió un texto inválido.');
    }

    return valor.trim();
}


function validarLista(lista, nombre) {

    if (!Array.isArray(lista)) {
        throw new Error(
            `La respuesta de ${nombre} no es válida.`
        );
    }

    return lista;
}


function validarUnicos(lista, campo) {

    const valores = new Set();

    for (const registro of lista) {

        if (valores.has(registro[campo])) {
            throw new Error(
                `Se encontraron valores duplicados en ${campo}.`
            );
        }

        valores.add(registro[campo]);
    }

    return lista;
}


function mostrarMensaje(panel, texto, exito = true) {

    panel.querySelectorAll('.mensaje-api')
        .forEach(mensaje => mensaje.remove());

    const mensaje = document.createElement('p');

    mensaje.className = exito
        ? 'mensaje-api'
        : 'mensaje-api mensaje-error';

    mensaje.setAttribute(
        'role',
        exito ? 'status' : 'alert'
    );

    mensaje.textContent = texto;

    panel.prepend(mensaje);
}


function limpiarMensaje(panel) {

    panel.querySelectorAll('.mensaje-api')
        .forEach(mensaje => mensaje.remove());
}


function agregarCelda(fila, valor) {

    const celda = document.createElement('td');

    celda.textContent = String(valor ?? '');

    fila.appendChild(celda);

    return celda;
}


function mostrarFilaVacia(tabla, mensaje) {

    tabla.replaceChildren();

    const fila = document.createElement('tr');

    const celda = agregarCelda(fila, mensaje);

    celda.colSpan = 7;

    tabla.appendChild(fila);
}


function cargarOpciones(
    selector,
    registros,
    obtenerValor,
    obtenerTexto,
    placeholder
) {

    selector.replaceChildren(
        new Option(placeholder, '')
    );

    for (const registro of registros) {

        selector.add(
            new Option(
                obtenerTexto(registro),
                obtenerValor(registro)
            )
        );
    }
}


function crearBoton(texto, accion) {

    const boton = document.createElement('button');

    boton.type = 'button';
    boton.className = 'table-link';
    boton.textContent = texto;
    boton.style.marginRight = '10px';

    boton.addEventListener('click', accion);

    return boton;
}


// ======================================================
// VALIDACIÓN DE RESPUESTAS DEL BACKEND
// ======================================================

function validarCarreras(respuesta) {

    const lista = validarLista(
        respuesta,
        'carreras'
    ).map(carrera => ({

        id_carrera: identificador(
            carrera.id_carrera
        ),

        nombre: textoObligatorio(
            carrera.nombre
        ),

        estado: estadoBooleano(
            carrera.estado
        )

    }));

    return validarUnicos(
        lista,
        'id_carrera'
    );
}


function validarMalla(malla) {

    return {

        id_malla: identificador(
            malla.id_malla
        ),

        id_carrera: identificador(
            malla.id_carrera
        ),

        nombre: textoObligatorio(
            malla.nombre
        ),

        anio_vigencia: entero(
            malla.anio_vigencia,
            1,
            32767
        ),

        cantidad_semestres: entero(
            malla.cantidad_semestres,
            1,
            32767
        ),

        estado: estadoBooleano(
            malla.estado
        )

    };
}


function validarMallas(respuesta) {

    const lista = validarLista(
        respuesta,
        'mallas curriculares'
    ).map(validarMalla);

    return validarUnicos(
        lista,
        'id_malla'
    );
}


function validarAsignaturas(respuesta) {

    const lista = validarLista(
        respuesta,
        'asignaturas'
    ).map(asignatura => ({

        id_asignatura: textoObligatorio(
            asignatura.id_asignatura
        ),

        nombre: textoObligatorio(
            asignatura.nombre
        ),

        creditos: entero(
            asignatura.creditos,
            1,
            32767
        )

    }));

    return validarUnicos(
        lista,
        'id_asignatura'
    );
}


function validarRamos(respuesta, malla) {

    const lista = validarLista(
        respuesta,
        'asignaturas asociadas'
    ).map(ramo => {

        const registro = {

            id_ramo: identificador(
                ramo.id_ramo
            ),

            id_malla: identificador(
                ramo.id_malla
            ),

            id_asignatura: textoObligatorio(
                ramo.id_asignatura
            ),

            nombre: textoObligatorio(
                ramo.nombre
            ),

            numero_semestre: entero(
                ramo.numero_semestre,
                1,
                malla.cantidad_semestres
            ),

            tipo_ramo: textoObligatorio(
                ramo.tipo_ramo
            ),

            creditos: entero(
                ramo.creditos,
                1,
                32767
            )

        };

        if (registro.id_malla !== malla.id_malla) {

            throw new Error(
                'Se recibió una asociación de otra malla.'
            );

        }

        return registro;

    });

    validarUnicos(lista, 'id_ramo');
    validarUnicos(lista, 'id_asignatura');

    return lista;
}


// ======================================================
// MÓDULO DE ASOCIACIÓN DE ASIGNATURAS
// ======================================================

async function iniciarAsociaciones() {

    const panelSelector = elemento(
        'aa-panel-selector'
    );

    const panelInformacion = elemento(
        'aa-panel-informacion'
    );

    const panelLista = elemento(
        'aa-panel-lista'
    );

    const panelEditor = elemento(
        'aa-panel-editor'
    );

    const formSelector = elemento(
        'aa-form-selector'
    );

    const formEditor = elemento(
        'aa-form'
    );

    const selectorCarrera = elemento(
        'aa-carrera'
    );

    const selectorMalla = elemento(
        'aa-plan'
    );

    const selectorAsignatura = elemento(
        'aa-ramo'
    );

    const selectorTipo = elemento(
        'aa-tipo'
    );

    const inputSemestre = elemento(
        'aa-semestre'
    );

    const inputCreditos = elemento(
        'aa-creditos'
    );

    const inputId = elemento(
        'aa-id'
    );

    const tabla = elemento(
        'aa-lista'
    );

    const filtroTexto = elemento(
        'aa-filtro'
    );

    const filtroSemestre = elemento(
        'aa-filtro-semestre'
    );

    const filtroTipo = elemento(
        'aa-filtro-tipo'
    );

    const btnConsultar = elemento(
        'aa-cargar'
    );

    const btnActualizar = elemento(
        'aa-actualizar'
    );

    const btnLimpiar = elemento(
        'aa-limpiar'
    );

    const btnGuardar = elemento(
        'aa-guardar'
    );

    const btnNuevo = elemento(
        'aa-nuevo'
    );


    // --------------------------------------------------
    // ESTADO INTERNO
    // --------------------------------------------------

    let carreras = [];

    let mallas = [];

    let asignaturas = [];

    let ramos = [];

    let mallaSeleccionada = null;

    let ramoEditado = null;

    let operacionEnCurso = false;

    let catalogosDisponibles = false;


    // --------------------------------------------------
    // AUTORIZACIÓN
    // --------------------------------------------------

    function puedeGestionar() {

        return (
            esPersonalAcademico() &&
            tienePermiso('ramos:gestionar')
        );

    }


    function mallaEditable() {

        if (!mallaSeleccionada) {
            return false;
        }

        const carrera = carreras.find(
            registro =>
                registro.id_carrera ===
                mallaSeleccionada.id_carrera
        );

        return Boolean(
            mallaSeleccionada.estado &&
            carrera?.estado
        );

    }


    // --------------------------------------------------
    // CONTROL DE INTERFAZ
    // --------------------------------------------------

    function actualizarControles() {

        const lecturaDisponible = (
            catalogosDisponibles &&
            !operacionEnCurso
        );

        const edicionDisponible = (
            lecturaDisponible &&
            puedeGestionar() &&
            mallaEditable()
        );

        selectorCarrera.disabled =
            !lecturaDisponible;

        selectorMalla.disabled =
            !lecturaDisponible ||
            !selectorCarrera.value;

        btnConsultar.disabled =
            !lecturaDisponible ||
            !selectorMalla.value;

        btnActualizar.disabled =
            operacionEnCurso;

        btnLimpiar.disabled =
            operacionEnCurso ||
            !catalogosDisponibles;

        selectorAsignatura.disabled =
            !edicionDisponible ||
            ramoEditado !== null;

        inputSemestre.disabled =
            !edicionDisponible;

        selectorTipo.disabled =
            !edicionDisponible;

        btnGuardar.disabled =
            !edicionDisponible ||
            !selectorAsignatura.value;

        btnNuevo.disabled =
            !edicionDisponible;

        filtroTexto.disabled =
            operacionEnCurso;

        filtroSemestre.disabled =
            operacionEnCurso;

        filtroTipo.disabled =
            operacionEnCurso;

        panelEditor.hidden = !(
            puedeGestionar() &&
            mallaEditable()
        );

        tabla.querySelectorAll('button')
            .forEach(boton => {

                boton.disabled =
                    !edicionDisponible;

            });

    }


    function establecerOcupado(valor) {

        operacionEnCurso = valor;

        panelSelector.setAttribute(
            'aria-busy',
            String(valor)
        );

        panelLista.setAttribute(
            'aria-busy',
            String(valor)
        );

        panelEditor.setAttribute(
            'aria-busy',
            String(valor)
        );

        actualizarControles();

    }


    // --------------------------------------------------
    // LIMPIEZA DEL EDITOR
    // --------------------------------------------------

    function actualizarCreditos() {

        const asignatura = asignaturas.find(
            registro =>
                registro.id_asignatura ===
                selectorAsignatura.value
        );

        inputCreditos.value =
            asignatura ? asignatura.creditos : '';

        actualizarControles();

    }


    function cargarAsignaturasDisponibles() {

        const codigosAsociados = new Set(
            ramos.map(ramo => ramo.id_asignatura)
        );

        const disponibles = asignaturas.filter(
            asignatura =>
                !codigosAsociados.has(
                    asignatura.id_asignatura
                )
        );

        cargarOpciones(
            selectorAsignatura,
            disponibles,
            asignatura => asignatura.id_asignatura,
            asignatura =>
                `${asignatura.id_asignatura} · ` +
                asignatura.nombre,
            'Seleccionar asignatura'
        );

    }


    function limpiarEditor() {

        ramoEditado = null;

        inputId.value = '';

        inputCreditos.value = '';

        inputSemestre.value = '1';

        inputSemestre.max = String(
            mallaSeleccionada
                ? mallaSeleccionada.cantidad_semestres
                : 32767
        );

        selectorTipo.replaceChildren();

        for (const tipo of TIPOS_RAMO) {

            selectorTipo.add(
                new Option(tipo, tipo)
            );

        }

        selectorTipo.value = 'Obligatorio';

        cargarAsignaturasDisponibles();

        elemento('aa-titulo').textContent =
            'Asociar asignatura a la malla';

        elemento('aa-descripcion').textContent =
            'Selecciona una asignatura existente ' +
            'y define su ubicación curricular.';

        btnGuardar.textContent =
            'Asociar asignatura';

        actualizarControles();

    }


    function limpiarMalla() {

        mallaSeleccionada = null;

        ramos = [];

        panelInformacion.hidden = true;

        panelLista.hidden = true;

        panelEditor.hidden = true;

        filtroTexto.value = '';

        filtroTipo.value = '';

        filtroSemestre.replaceChildren(
            new Option(
                'Todos los semestres',
                ''
            )
        );

        elemento('aa-malla-id').value = '';

        elemento('aa-malla-nombre').value = '';

        elemento('aa-malla-semestres').value = '';

        elemento('aa-malla-estado').value = '';

        elemento('aa-total-asignaturas').value = '0';

        elemento('aa-total-creditos').value = '0';

        elemento('aa-resultados').textContent =
            'Selecciona una malla curricular.';

        mostrarFilaVacia(
            tabla,
            'No hay una malla seleccionada.'
        );

        limpiarMensaje(panelLista);

        limpiarMensaje(panelEditor);

        limpiarEditor();

    }


    // --------------------------------------------------
    // CATÁLOGOS
    // --------------------------------------------------

    function cargarSelectorCarreras() {

        cargarOpciones(
            selectorCarrera,
            carreras,
            carrera => carrera.id_carrera,
            carrera =>
                carrera.nombre +
                (carrera.estado ? '' : ' (Inactiva)'),
            'Seleccionar carrera'
        );

    }


    function cargarSelectorMallas() {

        const disponibles = mallas.filter(
            malla =>
                malla.id_carrera ===
                selectorCarrera.value
        );

        cargarOpciones(
            selectorMalla,
            disponibles,
            malla => malla.id_malla,
            malla =>
                `${malla.nombre} (${malla.anio_vigencia})` +
                (malla.estado ? '' : ' · Inactiva'),
            'Seleccionar malla curricular'
        );

        actualizarControles();

    }


    async function cargarCatalogos() {

        if (operacionEnCurso) {
            return;
        }

        limpiarMensaje(panelSelector);

        catalogosDisponibles = false;

        establecerOcupado(true);

        limpiarMalla();

        selectorCarrera.replaceChildren(
            new Option('Seleccionar carrera', '')
        );

        selectorMalla.replaceChildren(
            new Option(
                'Seleccionar malla curricular',
                ''
            )
        );

        try {

            const [
                respuestaCarreras,
                respuestaMallas,
                respuestaAsignaturas
            ] = await Promise.all([

                apiRequest(ENDPOINT_CARRERAS),

                apiRequest(ENDPOINT_MALLAS),

                apiRequest(ENDPOINT_ASIGNATURAS)

            ]);

            const nuevasCarreras =
                validarCarreras(respuestaCarreras);

            const nuevasMallas =
                validarMallas(respuestaMallas);

            const nuevasAsignaturas =
                validarAsignaturas(respuestaAsignaturas);

            const idsCarreras = new Set(
                nuevasCarreras.map(
                    carrera => carrera.id_carrera
                )
            );

            for (const malla of nuevasMallas) {

                if (!idsCarreras.has(malla.id_carrera)) {

                    throw new Error(
                        'Existe una malla cuya carrera ' +
                        'no está disponible.'
                    );

                }

            }

            carreras = nuevasCarreras;

            mallas = nuevasMallas;

            asignaturas = nuevasAsignaturas;

            catalogosDisponibles = true;

            cargarSelectorCarreras();

            cargarSelectorMallas();

            mostrarMensaje(
                panelSelector,
                'Catálogos cargados correctamente.'
            );

        } catch (error) {

            carreras = [];

            mallas = [];

            asignaturas = [];

            catalogosDisponibles = false;

            mostrarMensaje(
                panelSelector,
                `No se pudieron cargar los catálogos: ${error.message}`,
                false
            );

        } finally {

            establecerOcupado(false);

        }

    }


    // --------------------------------------------------
    // FILTROS Y LISTADO
    // --------------------------------------------------

    function renderizarTabla() {

        if (!mallaSeleccionada) {

            mostrarFilaVacia(
                tabla,
                'No hay una malla seleccionada.'
            );

            return;

        }

        const texto = normalizarTexto(
            filtroTexto.value
        );

        const semestre = filtroSemestre.value;

        const tipo = filtroTipo.value;

        const resultados = ramos.filter(ramo => {

            const coincideTexto = (
                !texto ||
                normalizarTexto(
                    ramo.id_asignatura
                ).includes(texto) ||
                normalizarTexto(
                    ramo.nombre
                ).includes(texto)
            );

            const coincideSemestre = (
                !semestre ||
                String(ramo.numero_semestre) === semestre
            );

            const coincideTipo = (
                !tipo ||
                ramo.tipo_ramo === tipo
            );

            return (
                coincideTexto &&
                coincideSemestre &&
                coincideTipo
            );

        }).sort((a, b) => {

            return (
                a.numero_semestre -
                b.numero_semestre
            ) || a.id_asignatura.localeCompare(
                b.id_asignatura,
                'es'
            );

        });

        tabla.replaceChildren();

        elemento('aa-resultados').textContent =
            `Mostrando ${resultados.length} de ` +
            `${ramos.length} asignaturas asociadas.`;

        if (!resultados.length) {

            mostrarFilaVacia(
                tabla,
                ramos.length
                    ? 'No se encontraron coincidencias.'
                    : 'Esta malla no tiene asignaturas asociadas.'
            );

            return;

        }

        for (const ramo of resultados) {

            const fila = document.createElement('tr');

            agregarCelda(fila, ramo.id_ramo);

            agregarCelda(fila, ramo.id_asignatura);

            agregarCelda(fila, ramo.nombre);

            agregarCelda(fila, ramo.numero_semestre);

            agregarCelda(fila, ramo.tipo_ramo);

            agregarCelda(fila, ramo.creditos);

            const acciones = document.createElement('td');

            if (
                puedeGestionar() &&
                mallaEditable()
            ) {

                acciones.appendChild(
                    crearBoton(
                        'Editar',
                        () => editarRamo(ramo.id_ramo)
                    )
                );

                acciones.appendChild(
                    crearBoton(
                        'Quitar',
                        () => eliminarRamo(ramo.id_ramo)
                    )
                );

            } else {

                acciones.textContent =
                    'Solo lectura';

            }

            fila.appendChild(acciones);

            tabla.appendChild(fila);

        }

        actualizarControles();

    }


    // --------------------------------------------------
    // INFORMACIÓN DE LA MALLA
    // --------------------------------------------------

    function renderizarInformacion() {

        elemento('aa-malla-id').value =
            mallaSeleccionada.id_malla;

        elemento('aa-malla-nombre').value =
            mallaSeleccionada.nombre;

        elemento('aa-malla-semestres').value =
            mallaSeleccionada.cantidad_semestres;

        elemento('aa-malla-estado').value =
            mallaSeleccionada.estado
                ? 'Activa'
                : 'Inactiva';

        elemento('aa-total-asignaturas').value =
            ramos.length;

        elemento('aa-total-creditos').value =
            ramos.reduce(
                (total, ramo) => total + ramo.creditos,
                0
            );

        filtroSemestre.replaceChildren(
            new Option(
                'Todos los semestres',
                ''
            )
        );

        const semestres = [
            ...new Set(
                ramos.map(ramo => ramo.numero_semestre)
            )
        ].sort((a, b) => a - b);

        for (const semestre of semestres) {

            filtroSemestre.add(
                new Option(
                    `Semestre ${semestre}`,
                    String(semestre)
                )
            );

        }

        filtroTipo.replaceChildren(
            new Option('Todos los tipos', '')
        );

        const tipos = new Set([
            ...TIPOS_RAMO,
            ...ramos.map(ramo => ramo.tipo_ramo)
        ]);

        for (const tipo of tipos) {

            filtroTipo.add(
                new Option(tipo, tipo)
            );

        }

        panelInformacion.hidden = false;

        panelLista.hidden = false;

        panelEditor.hidden = !(
            puedeGestionar() &&
            mallaEditable()
        );

        limpiarEditor();

        renderizarTabla();

    }


    // --------------------------------------------------
    // CONSULTA DE ASIGNATURAS ASOCIADAS
    // --------------------------------------------------

    async function obtenerMallaYRamos(idMalla) {

        const ruta =
            `${ENDPOINT_MALLAS}/` +
            encodeURIComponent(idMalla);

        const [
            respuestaMalla,
            respuestaRamos
        ] = await Promise.all([

            apiRequest(ruta),

            apiRequest(`${ruta}/ramos`)

        ]);

        const malla = validarMalla(
            respuestaMalla
        );

        if (
            malla.id_malla !== idMalla ||
            malla.id_carrera !== selectorCarrera.value
        ) {

            throw new Error(
                'La malla recuperada no coincide ' +
                'con la selección.'
            );

        }

        const nuevosRamos = validarRamos(
            respuestaRamos,
            malla
        );

        const codigosAsignaturas = new Set(
            asignaturas.map(
                asignatura => asignatura.id_asignatura
            )
        );

        for (const ramo of nuevosRamos) {

            if (
                !codigosAsignaturas.has(
                    ramo.id_asignatura
                )
            ) {

                throw new Error(
                    'Existe una asignatura asociada ' +
                    'que no está disponible en el catálogo. ' +
                    'Actualiza los catálogos.'
                );

            }

        }

        mallaSeleccionada = malla;

        ramos = nuevosRamos;

        filtroTexto.value = '';

        renderizarInformacion();

    }


    async function consultarMalla() {

        if (
            operacionEnCurso ||
            !catalogosDisponibles
        ) {
            return;
        }

        if (!selectorMalla.value) {

            mostrarMensaje(
                panelSelector,
                'Selecciona una malla curricular.',
                false
            );

            return;

        }

        const idMalla = selectorMalla.value;

        limpiarMensaje(panelSelector);

        establecerOcupado(true);

        limpiarMalla();

        try {

            await obtenerMallaYRamos(idMalla);

            mostrarMensaje(
                panelSelector,
                'Malla curricular consultada correctamente.'
            );

        } catch (error) {

            limpiarMalla();

            mostrarMensaje(
                panelSelector,
                `No se pudo consultar la malla: ${error.message}`,
                false
            );

        } finally {

            establecerOcupado(false);

        }

    }


    // --------------------------------------------------
    // EDICIÓN DE UNA ASOCIACIÓN
    // --------------------------------------------------

    function editarRamo(idRamo) {

        if (
            operacionEnCurso ||
            !puedeGestionar() ||
            !mallaEditable()
        ) {
            return;
        }

        const ramo = ramos.find(
            registro =>
                registro.id_ramo === idRamo
        );

        if (!ramo) {

            mostrarMensaje(
                panelLista,
                'No se encontró la asociación.',
                false
            );

            return;

        }

        limpiarMensaje(panelEditor);

        ramoEditado = ramo;

        inputId.value = ramo.id_ramo;

        selectorAsignatura.replaceChildren(

            new Option(
                `${ramo.id_asignatura} · ${ramo.nombre}`,
                ramo.id_asignatura
            )

        );

        selectorAsignatura.value =
            ramo.id_asignatura;

        inputCreditos.value =
            ramo.creditos;

        inputSemestre.max = String(
            mallaSeleccionada.cantidad_semestres
        );

        inputSemestre.value =
            ramo.numero_semestre;

        if (
            !Array.from(selectorTipo.options)
                .some(
                    opcion =>
                        opcion.value === ramo.tipo_ramo
                )
        ) {

            selectorTipo.add(
                new Option(
                    ramo.tipo_ramo,
                    ramo.tipo_ramo
                )
            );

        }

        selectorTipo.value =
            ramo.tipo_ramo;

        elemento('aa-titulo').textContent =
            'Modificar asociación';

        elemento('aa-descripcion').textContent =
            'Puedes modificar el semestre y el tipo de ramo. ' +
            'La asignatura y el identificador no se pueden cambiar.';

        btnGuardar.textContent =
            'Guardar cambios';

        actualizarControles();

        panelEditor.scrollIntoView({
            behavior: 'smooth'
        });

        inputSemestre.focus();

    }


    // --------------------------------------------------
    // REGISTRO Y MODIFICACIÓN
    // --------------------------------------------------

    async function guardarAsociacion(evento) {

        evento.preventDefault();

        if (
            operacionEnCurso ||
            !puedeGestionar() ||
            !mallaEditable()
        ) {
            return;
        }

        limpiarMensaje(panelEditor);

        if (!formEditor.reportValidity()) {
            return;
        }

        let datos;

        let ruta;

        let metodo;

        const idMalla =
            mallaSeleccionada.id_malla;

        const editando =
            ramoEditado !== null;

        try {

            const semestre = entero(
                inputSemestre.value,
                1,
                mallaSeleccionada.cantidad_semestres
            );

            const tipo = selectorTipo.value;

            const tipoValido = (
                TIPOS_RAMO.includes(tipo) ||
                (
                    editando &&
                    tipo === ramoEditado.tipo_ramo
                )
            );

            if (!tipoValido) {

                throw new Error(
                    'Selecciona un tipo de ramo válido.'
                );

            }

            datos = {

                numero_semestre: semestre,

                tipo_ramo: tipo

            };

            ruta =
                `${ENDPOINT_MALLAS}/` +
                `${encodeURIComponent(idMalla)}/ramos`;

            if (editando) {

                if (
                    semestre === ramoEditado.numero_semestre &&
                    tipo === ramoEditado.tipo_ramo
                ) {

                    throw new Error(
                        'No se han realizado modificaciones.'
                    );

                }

                ruta +=
                    '/' +
                    encodeURIComponent(
                        ramoEditado.id_ramo
                    );

                metodo = 'PUT';

            } else {

                const codigo =
                    selectorAsignatura.value;

                const asignatura = asignaturas.find(
                    registro =>
                        registro.id_asignatura === codigo
                );

                if (!asignatura) {

                    throw new Error(
                        'Selecciona una asignatura válida.'
                    );

                }

                const duplicada = ramos.some(
                    ramo =>
                        ramo.id_asignatura === codigo
                );

                if (duplicada) {

                    throw new Error(
                        'La asignatura ya está asociada ' +
                        'a esta malla curricular.'
                    );

                }

                datos.id_asignatura = codigo;

                metodo = 'POST';

            }

        } catch (error) {

            mostrarMensaje(
                panelEditor,
                error.message,
                false
            );

            return;

        }

        establecerOcupado(true);

        let guardado = false;

        try {

            await apiRequest(
                ruta,
                metodo,
                datos
            );

            guardado = true;

            await obtenerMallaYRamos(idMalla);

            mostrarMensaje(
                panelEditor,
                editando
                    ? 'Asociación modificada correctamente.'
                    : 'Asignatura asociada correctamente.'
            );

        } catch (error) {

            if (guardado) {

                limpiarMalla();

                mostrarMensaje(
                    panelSelector,
                    'La operación se guardó, pero no se pudo ' +
                    'actualizar el listado. Consulta nuevamente ' +
                    'la malla antes de continuar.',
                    false
                );

            } else {

                mostrarMensaje(
                    panelEditor,
                    `No se pudo guardar la asociación: ${error.message}`,
                    false
                );

            }

        } finally {

            establecerOcupado(false);

        }

    }


    // --------------------------------------------------
    // ELIMINACIÓN DE UNA ASOCIACIÓN
    // --------------------------------------------------

    async function eliminarRamo(idRamo) {

        if (
            operacionEnCurso ||
            !puedeGestionar() ||
            !mallaEditable()
        ) {
            return;
        }

        const ramo = ramos.find(
            registro =>
                registro.id_ramo === idRamo
        );

        if (!ramo) {

            mostrarMensaje(
                panelLista,
                'No se encontró la asociación.',
                false
            );

            return;

        }

        const confirmado = window.confirm(

            `¿Deseas quitar "${ramo.nombre}" ` +
            `de la malla "${mallaSeleccionada.nombre}"?\n\n` +

            'La asignatura permanecerá en el catálogo. ' +

            'La operación estará sujeta a las restricciones ' +
            'de integridad académica.'

        );

        if (!confirmado) {
            return;
        }

        const idMalla =
            mallaSeleccionada.id_malla;

        const ruta =
            `${ENDPOINT_MALLAS}/` +
            `${encodeURIComponent(idMalla)}/ramos/` +
            encodeURIComponent(idRamo);

        limpiarMensaje(panelLista);

        establecerOcupado(true);

        let eliminado = false;

        try {

            await apiRequest(
                ruta,
                'DELETE'
            );

            eliminado = true;

            await obtenerMallaYRamos(idMalla);

            mostrarMensaje(
                panelLista,
                'Asignatura retirada de la malla correctamente.'
            );

        } catch (error) {

            if (eliminado) {

                limpiarMalla();

                mostrarMensaje(
                    panelSelector,
                    'La asociación fue eliminada, pero no se ' +
                    'pudo actualizar el listado. Consulta ' +
                    'nuevamente la malla.',
                    false
                );

            } else {

                mostrarMensaje(
                    panelLista,
                    `No se pudo eliminar la asociación: ${error.message}`,
                    false
                );

            }

        } finally {

            establecerOcupado(false);

        }

    }


    // --------------------------------------------------
    // EVENTOS
    // --------------------------------------------------

    selectorCarrera.addEventListener(
        'change',
        () => {

            limpiarMensaje(panelSelector);

            limpiarMalla();

            cargarSelectorMallas();

        }
    );


    selectorMalla.addEventListener(
        'change',
        () => {

            limpiarMensaje(panelSelector);

            limpiarMalla();

            actualizarControles();

        }
    );


    formSelector.addEventListener(
        'submit',
        evento => {

            evento.preventDefault();

            if (!formSelector.reportValidity()) {
                return;
            }

            consultarMalla();

        }
    );


    btnActualizar.addEventListener(
        'click',
        cargarCatalogos
    );


    btnLimpiar.addEventListener(
        'click',
        () => {

            if (operacionEnCurso) {
                return;
            }

            selectorCarrera.value = '';

            limpiarMensaje(panelSelector);

            limpiarMalla();

            cargarSelectorMallas();

        }
    );


    selectorAsignatura.addEventListener(
        'change',
        actualizarCreditos
    );


    filtroTexto.addEventListener(
        'input',
        renderizarTabla
    );


    filtroSemestre.addEventListener(
        'change',
        renderizarTabla
    );


    filtroTipo.addEventListener(
        'change',
        renderizarTabla
    );


    btnNuevo.addEventListener(
        'click',
        () => {

            if (operacionEnCurso) {
                return;
            }

            limpiarMensaje(panelEditor);

            limpiarEditor();

        }
    );


    formEditor.addEventListener(
        'submit',
        guardarAsociacion
    );


    // --------------------------------------------------
    // CARGA INICIAL
    // --------------------------------------------------

    limpiarMalla();

    actualizarControles();

    await cargarCatalogos();

}


// ======================================================
// ESTADO DE POSTGRESQL
// ======================================================

async function verificarConexion() {

    const indicador = document.querySelector(
        '.environment-note small'
    );

    if (!indicador) {
        return;
    }

    try {

        const respuesta = await apiRequest(
            '/estado'
        );

        indicador.textContent =
            respuesta.base_de_datos === 'disponible'
                ? 'Conectado'
                : 'Desconectado';

    } catch {

        indicador.textContent =
            'Desconectado';

    }

}


// ======================================================
// INICIALIZACIÓN GENERAL
// ======================================================

document.addEventListener(
    'DOMContentLoaded',
    async () => {

        try {

            const sesion = await inicializarSesion({

                permisos: [

                    'carreras:ver',

                    'mallas:ver',

                    'ramos:ver'

                ],

                roles: [
                    'Personal'
                ]

            });

            if (!sesion) {
                return;
            }

            renderSidebar();

            await verificarConexion();

            await iniciarAsociaciones();

        } catch (error) {

            const contenido = document.getElementById(
                'contenido'
            );

            if (contenido) {

                mostrarMensaje(
                    contenido,
                    `No se pudo inicializar el módulo: ${error.message}`,
                    false
                );

            }

            console.error(
                'Error en el módulo de asociaciones:',
                error
            );

        }

    }
);