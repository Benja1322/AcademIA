
import {
    apiRequest,
    tienePermiso,
    esPersonalAcademico
} from './api.js';

import {
    inicializarSesion
} from './sesion.js';

import {
    renderSidebar
} from './sidebar.js';


// ======================================================
// 1. CONFIGURACIÓN DEL MÓDULO
// ======================================================

const ENDPOINTS = {
    carreras: '/carreras',
    mallas: '/mallas'
};

const PERMISOS = {
    consultar: [
        'carreras:ver',
        'mallas:ver',
        'ramos:ver'
    ],
    gestionar: 'ramos:gestionar'
};


// ======================================================
// 2. ESTADO DEL MÓDULO
// ======================================================

let carreras = [];
let mallas = [];
let ramos = [];
let prerrequisitos = [];

let mallaSeleccionada = null;

let operacionEnCurso = false;
let catalogosDisponibles = false;


// ======================================================
// 3. FUNCIONES AUXILIARES
// ======================================================

function elemento(id) {
    return document.getElementById(id);
}


function normalizarTexto(valor) {

    return String(valor ?? '')
        .normalize('NFD')
        .replace(/[\u0300-\u036f]/g, '')
        .toLowerCase()
        .trim();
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
        throw new Error('Valor numérico obligatorio.');
    }

    const numero = Number(valor);

    if (
        !Number.isInteger(numero) ||
        numero < minimo ||
        numero > maximo
    ) {
        throw new Error('Valor numérico inválido.');
    }

    return numero;
}


function textoObligatorio(valor) {

    if (
        typeof valor !== 'string' ||
        !valor.trim()
    ) {
        throw new Error('Texto obligatorio inválido.');
    }

    return valor.trim();
}


function convertirEstado(valor) {

    if (
        valor === true ||
        valor === 'true' ||
        valor === 't' ||
        valor === 1 ||
        valor === '1'
    ) {
        return true;
    }

    if (
        valor === false ||
        valor === 'false' ||
        valor === 'f' ||
        valor === 0 ||
        valor === '0'
    ) {
        return false;
    }

    throw new Error('Estado inválido.');
}


function validarArreglo(datos, nombre) {

    if (!Array.isArray(datos)) {

        throw new Error(
            `La respuesta de ${nombre} no es válida.`
        );
    }

    return datos;
}


function validarUnicos(datos, obtenerClave) {

    const claves = new Set();

    for (const registro of datos) {

        const clave = obtenerClave(registro);

        if (claves.has(clave)) {

            throw new Error(
                'Se recibieron registros duplicados.'
            );
        }

        claves.add(clave);
    }

    return datos;
}


function crearOpcion(valor, descripcion) {

    const opcion = document.createElement('option');

    opcion.value = valor;
    opcion.textContent = descripcion;

    return opcion;
}


function reiniciarSelector(selector, descripcion) {

    selector.replaceChildren(
        crearOpcion('', descripcion)
    );
}


function crearCelda(valor) {

    const celda = document.createElement('td');

    celda.textContent = String(valor ?? '');

    return celda;
}


function mostrarMensaje(mensaje, tipo = 'info') {

    const contenedor = elemento('pre-mensaje');

    contenedor.textContent = mensaje;
    contenedor.className = 'tip-bar';

    contenedor.dataset.tipo = tipo;

    contenedor.hidden = false;

    if (tipo === 'error') {

        contenedor.setAttribute('role', 'alert');

    } else {

        contenedor.setAttribute('role', 'status');
    }
}


function ocultarMensaje() {

    const contenedor = elemento('pre-mensaje');

    contenedor.textContent = '';
    contenedor.hidden = true;
}


function obtenerMensajeError(error) {

    if (
        error &&
        typeof error.message === 'string' &&
        error.message.trim()
    ) {
        return error.message;
    }

    return 'No fue posible completar la operación.';
}


// ======================================================
// 4. AUTORIZACIÓN
// ======================================================

function puedeGestionar() {

    return (
        esPersonalAcademico() &&
        tienePermiso(PERMISOS.gestionar)
    );
}


function puedeModificarMalla() {

    if (
        !puedeGestionar() ||
        !mallaSeleccionada ||
        !mallaSeleccionada.estado
    ) {
        return false;
    }

    const carrera = carreras.find(
        registro =>
            registro.id_carrera ===
            mallaSeleccionada.id_carrera
    );

    return Boolean(carrera?.estado);
}


// ======================================================
// 5. VALIDACIÓN DE RESPUESTAS DEL BACKEND
// ======================================================

function validarCarreras(datos) {

    const registros = validarArreglo(
        datos,
        'carreras'
    ).map(registro => ({

        id_carrera: identificador(
            registro.id_carrera
        ),

        nombre: textoObligatorio(
            registro.nombre
        ),

        estado: convertirEstado(
            registro.estado
        )

    }));

    return validarUnicos(
        registros,
        registro => registro.id_carrera
    );
}


function validarMalla(registro) {

    return {

        id_malla: identificador(
            registro.id_malla
        ),

        id_carrera: identificador(
            registro.id_carrera
        ),

        nombre: textoObligatorio(
            registro.nombre
        ),

        anio_vigencia: entero(
            registro.anio_vigencia,
            1,
            32767
        ),

        cantidad_semestres: entero(
            registro.cantidad_semestres,
            1,
            32767
        ),

        estado: convertirEstado(
            registro.estado
        )
    };
}


function validarMallas(datos) {

    const registros = validarArreglo(
        datos,
        'mallas curriculares'
    ).map(validarMalla);

    return validarUnicos(
        registros,
        registro => registro.id_malla
    );
}


function validarRamos(datos, malla) {

    const registros = validarArreglo(
        datos,
        'asignaturas de la malla'
    ).map(registro => ({

        id_ramo: identificador(
            registro.id_ramo
        ),

        id_malla: identificador(
            registro.id_malla
        ),

        id_asignatura: textoObligatorio(
            registro.id_asignatura
        ),

        nombre: textoObligatorio(
            registro.nombre
        ),

        numero_semestre: entero(
            registro.numero_semestre,
            1,
            malla.cantidad_semestres
        ),

        tipo_ramo: textoObligatorio(
            registro.tipo_ramo
        ),

        creditos: entero(
            registro.creditos,
            1,
            32767
        )

    }));

    for (const ramo of registros) {

        if (ramo.id_malla !== malla.id_malla) {

            throw new Error(
                'Se recibió una asignatura de otra malla.'
            );
        }
    }

    validarUnicos(
        registros,
        registro => registro.id_asignatura
    );

    return validarUnicos(
        registros,
        registro => registro.id_ramo
    );
}


function validarPrerrequisitos(datos, ramosMalla) {

    const mapaRamos = new Map(
        ramosMalla.map(
            ramo => [ramo.id_ramo, ramo]
        )
    );

    const registros = validarArreglo(
        datos,
        'prerrequisitos'
    ).map(registro => ({

        id_ramo: identificador(
            registro.id_ramo
        ),

        id_ramo_requerido: identificador(
            registro.id_ramo_requerido
        )

    }));

    for (const relacion of registros) {

        const ramo = mapaRamos.get(
            relacion.id_ramo
        );

        const requerido = mapaRamos.get(
            relacion.id_ramo_requerido
        );

        if (!ramo || !requerido) {

            throw new Error(
                'Existe un prerrequisito fuera de la malla.'
            );
        }

        if (ramo.id_ramo === requerido.id_ramo) {

            throw new Error(
                'Existe una autorreferencia académica.'
            );
        }

        if (
            requerido.numero_semestre >=
            ramo.numero_semestre
        ) {

            throw new Error(
                'Existe un prerrequisito con semestre inválido.'
            );
        }
    }

    return validarUnicos(

        registros,

        registro =>
            `${registro.id_ramo}:${registro.id_ramo_requerido}`
    );
}


// ======================================================
// 6. CONTROL DE LA INTERFAZ
// ======================================================

function actualizarControles() {

    const ocupado = operacionEnCurso;

    const carreraSeleccionada =
        elemento('pre-carrera').value;

    const planSeleccionado =
        elemento('pre-plan').value;

    const ramoSeleccionado =
        elemento('pre-ramo').value;

    const requisitoSeleccionado =
        elemento('pre-requisito').value;

    const permitirEdicion =
        puedeModificarMalla();

    elemento('pre-carrera').disabled =
        ocupado || !catalogosDisponibles;

    elemento('pre-plan').disabled =
        ocupado ||
        !catalogosDisponibles ||
        !carreraSeleccionada;

    elemento('pre-cargar').disabled =
        ocupado ||
        !catalogosDisponibles ||
        !planSeleccionado;

    elemento('pre-actualizar').disabled =
        ocupado;

    elemento('pre-limpiar').disabled =
        ocupado;

    elemento('pre-filtro').disabled =
        ocupado || !mallaSeleccionada;

    elemento('pre-filtro-semestre').disabled =
        ocupado || !mallaSeleccionada;

    elemento('pre-ramo').disabled =
        ocupado ||
        !permitirEdicion ||
        ramos.length === 0;

    elemento('pre-requisito').disabled =
        ocupado ||
        !permitirEdicion ||
        !ramoSeleccionado ||
        elemento('pre-requisito').options.length <= 1;

    elemento('pre-guardar').disabled =
        ocupado ||
        !permitirEdicion ||
        !ramoSeleccionado ||
        !requisitoSeleccionado;

    elemento('pre-nuevo').disabled =
        ocupado || !permitirEdicion;

    document.querySelectorAll(
        '#pre-lista button'
    ).forEach(boton => {

        boton.disabled =
            ocupado || !permitirEdicion;
    });

    elemento('pre-form').setAttribute(
        'aria-busy',
        String(ocupado)
    );

    elemento('pre-form-selector').setAttribute(
        'aria-busy',
        String(ocupado)
    );
}


function establecerOperacion(estado) {

    operacionEnCurso = estado;

    actualizarControles();
}


function limpiarFormulario() {

    elemento('pre-ramo').value = '';

    elemento('pre-ramo-semestre').value = '';

    elemento('pre-requisito-semestre').value = '';

    reiniciarSelector(

        elemento('pre-requisito'),

        'Seleccionar prerrequisito'
    );

    elemento('pre-descripcion').textContent =
        'Selecciona una asignatura y el ramo que debe aprobarse previamente.';

    actualizarControles();
}


function limpiarConsulta() {

    mallaSeleccionada = null;

    ramos = [];
    prerrequisitos = [];

    elemento('pre-panel-informacion').hidden = true;
    elemento('pre-panel-lista').hidden = true;
    elemento('pre-panel-editor').hidden = true;

    const campos = [

        'pre-malla-id',
        'pre-malla-nombre',
        'pre-malla-semestres',
        'pre-malla-estado',
        'pre-total-asignaturas',
        'pre-total-prerrequisitos'
    ];

    for (const campo of campos) {

        elemento(campo).value = '';
    }

    elemento('pre-filtro').value = '';

    reiniciarSelector(

        elemento('pre-filtro-semestre'),

        'Todos los semestres'
    );

    reiniciarSelector(

        elemento('pre-ramo'),

        'Seleccionar asignatura'
    );

    elemento('pre-lista').replaceChildren();

    elemento('pre-resultados').textContent =
        '0 prerrequisitos encontrados.';

    limpiarFormulario();

    actualizarControles();
}


// ======================================================
// 7. CARGA DE CARRERAS Y MALLAS
// ======================================================

function cargarSelectorCarreras() {

    const selector = elemento('pre-carrera');

    reiniciarSelector(
        selector,
        'Seleccionar carrera'
    );

    const registros = [...carreras].sort(

        (a, b) =>
            a.nombre.localeCompare(b.nombre, 'es')
    );

    for (const carrera of registros) {

        const estado = carrera.estado
            ? ''
            : ' — Inactiva';

        selector.appendChild(

            crearOpcion(

                carrera.id_carrera,

                `${carrera.nombre}${estado}`
            )
        );
    }
}


function cargarSelectorMallas() {

    const selector = elemento('pre-plan');

    const idCarrera =
        elemento('pre-carrera').value;

    reiniciarSelector(

        selector,

        'Seleccionar malla curricular'
    );

    const registros = mallas

        .filter(
            malla => malla.id_carrera === idCarrera
        )

        .sort(
            (a, b) =>
                b.anio_vigencia - a.anio_vigencia ||
                a.nombre.localeCompare(b.nombre, 'es')
        );

    for (const malla of registros) {

        const estado = malla.estado
            ? ''
            : ' — Inactiva';

        selector.appendChild(

            crearOpcion(

                malla.id_malla,

                `${malla.nombre}${estado}`
            )
        );
    }

    actualizarControles();
}


async function cargarCatalogos() {

    if (operacionEnCurso) {
        return;
    }

    ocultarMensaje();

    catalogosDisponibles = false;

    carreras = [];
    mallas = [];

    limpiarConsulta();

    reiniciarSelector(

        elemento('pre-carrera'),

        'Seleccionar carrera'
    );

    reiniciarSelector(

        elemento('pre-plan'),

        'Seleccionar malla curricular'
    );

    establecerOperacion(true);

    try {

        const [
            respuestaCarreras,
            respuestaMallas
        ] = await Promise.all([

            apiRequest(ENDPOINTS.carreras),

            apiRequest(ENDPOINTS.mallas)
        ]);

        const nuevasCarreras =
            validarCarreras(respuestaCarreras);

        const nuevasMallas =
            validarMallas(respuestaMallas);

        const idsCarreras = new Set(

            nuevasCarreras.map(
                carrera => carrera.id_carrera
            )
        );

        for (const malla of nuevasMallas) {

            if (!idsCarreras.has(malla.id_carrera)) {

                throw new Error(
                    'Existe una malla sin carrera válida.'
                );
            }
        }

        carreras = nuevasCarreras;
        mallas = nuevasMallas;

        catalogosDisponibles = true;

        cargarSelectorCarreras();

        mostrarMensaje(
            'Selecciona una carrera y una malla curricular.'
        );

    } catch (error) {

        carreras = [];
        mallas = [];

        catalogosDisponibles = false;

        mostrarMensaje(
            obtenerMensajeError(error),
            'error'
        );

    } finally {

        establecerOperacion(false);
    }
}


// ======================================================
// 8. CONSULTA DE PRERREQUISITOS
// ======================================================

async function obtenerDatosMalla(idMalla) {

    const id = identificador(idMalla);

    const ruta =
        `${ENDPOINTS.mallas}/${encodeURIComponent(id)}`;

    const [
        respuestaMalla,
        respuestaRamos,
        respuestaPrerrequisitos
    ] = await Promise.all([

        apiRequest(ruta),

        apiRequest(`${ruta}/ramos`),

        apiRequest(`${ruta}/prerrequisitos`)
    ]);

    const malla = validarMalla(
        respuestaMalla
    );

    if (
        malla.id_malla !== id ||
        malla.id_carrera !==
            elemento('pre-carrera').value
    ) {

        throw new Error(
            'La malla recibida no corresponde a la selección.'
        );
    }

    const nuevosRamos = validarRamos(

        respuestaRamos,

        malla
    );

    const nuevosPrerrequisitos =
        validarPrerrequisitos(

            respuestaPrerrequisitos,

            nuevosRamos
        );

    return {

        malla,

        ramos: nuevosRamos,

        prerrequisitos: nuevosPrerrequisitos
    };
}


function aplicarDatosMalla(datos) {

    mallaSeleccionada = datos.malla;

    ramos = datos.ramos;

    prerrequisitos = datos.prerrequisitos;

    mostrarInformacionMalla();

    cargarFiltroSemestres();

    cargarSelectorRamos();

    renderizarPrerrequisitos();

    limpiarFormulario();

    elemento('pre-panel-informacion').hidden =
        false;

    elemento('pre-panel-lista').hidden =
        false;

    elemento('pre-panel-editor').hidden =
        !puedeModificarMalla();

    actualizarControles();
}


async function consultarMalla(evento) {

    evento?.preventDefault();

    if (operacionEnCurso) {
        return;
    }

    ocultarMensaje();

    if (
        !elemento('pre-form-selector').reportValidity()
    ) {
        return;
    }

    const idMalla = elemento('pre-plan').value;

    limpiarConsulta();

    establecerOperacion(true);

    try {

        const datos =
            await obtenerDatosMalla(idMalla);

        aplicarDatosMalla(datos);

        if (!puedeModificarMalla()) {

            mostrarMensaje(
                'Malla disponible únicamente para consulta.'
            );

        } else {

            mostrarMensaje(
                'Prerrequisitos consultados correctamente.',
                'success'
            );
        }

    } catch (error) {

        limpiarConsulta();

        mostrarMensaje(
            obtenerMensajeError(error),
            'error'
        );

    } finally {

        establecerOperacion(false);
    }
}


// ======================================================
// 9. INFORMACIÓN GENERAL
// ======================================================

function mostrarInformacionMalla() {

    if (!mallaSeleccionada) {
        return;
    }

    elemento('pre-malla-id').value =
        mallaSeleccionada.id_malla;

    elemento('pre-malla-nombre').value =
        mallaSeleccionada.nombre;

    elemento('pre-malla-semestres').value =
        mallaSeleccionada.cantidad_semestres;

    elemento('pre-malla-estado').value =
        mallaSeleccionada.estado
            ? 'Activa'
            : 'Inactiva';

    elemento('pre-total-asignaturas').value =
        ramos.length;

    elemento('pre-total-prerrequisitos').value =
        prerrequisitos.length;
}


// ======================================================
// 10. FILTROS
// ======================================================

function cargarFiltroSemestres() {

    const selector =
        elemento('pre-filtro-semestre');

    const valorAnterior = selector.value;

    reiniciarSelector(

        selector,

        'Todos los semestres'
    );

    const semestres = [

        ...new Set(

            ramos.map(
                ramo => ramo.numero_semestre
            )
        )

    ].sort((a, b) => a - b);

    for (const semestre of semestres) {

        selector.appendChild(

            crearOpcion(

                String(semestre),

                `Semestre ${semestre}`
            )
        );
    }

    if (
        Array.from(selector.options).some(
            opcion => opcion.value === valorAnterior
        )
    ) {

        selector.value = valorAnterior;
    }
}


function obtenerRamo(idRamo) {

    return ramos.find(

        ramo => ramo.id_ramo === idRamo
    );
}


function obtenerPrerrequisitosFiltrados() {

    const busqueda = normalizarTexto(

        elemento('pre-filtro').value
    );

    const semestre =
        elemento('pre-filtro-semestre').value;

    return prerrequisitos

        .map(relacion => ({

            ...relacion,

            ramo: obtenerRamo(
                relacion.id_ramo
            ),

            requerido: obtenerRamo(
                relacion.id_ramo_requerido
            )

        }))

        .filter(relacion => {

            const texto = normalizarTexto([

                relacion.ramo.id_asignatura,

                relacion.ramo.nombre,

                relacion.requerido.id_asignatura,

                relacion.requerido.nombre

            ].join(' '));

            const coincideBusqueda =
                !busqueda ||
                texto.includes(busqueda);

            const coincideSemestre =
                !semestre ||
                String(
                    relacion.ramo.numero_semestre
                ) === semestre;

            return (
                coincideBusqueda &&
                coincideSemestre
            );
        })

        .sort((a, b) =>

            a.ramo.numero_semestre -
                b.ramo.numero_semestre ||

            a.ramo.id_asignatura.localeCompare(
                b.ramo.id_asignatura,
                'es'
            ) ||

            a.requerido.id_asignatura.localeCompare(
                b.requerido.id_asignatura,
                'es'
            )
        );
}


// ======================================================
// 11. RENDERIZACIÓN DEL LISTADO
// ======================================================

function renderizarPrerrequisitos() {

    const cuerpo = elemento('pre-lista');

    cuerpo.replaceChildren();

    const registros =
        obtenerPrerrequisitosFiltrados();

    elemento('pre-resultados').textContent =

        `${registros.length} de ` +
        `${prerrequisitos.length} prerrequisitos.`;

    if (registros.length === 0) {

        const fila = document.createElement('tr');

        const celda = document.createElement('td');

        celda.colSpan = 7;

        celda.textContent =
            prerrequisitos.length === 0

                ? 'Esta malla no tiene prerrequisitos registrados.'

                : 'No se encontraron coincidencias.';

        fila.appendChild(celda);

        cuerpo.appendChild(fila);

        return;
    }

    for (const relacion of registros) {

        const fila = document.createElement('tr');

        fila.appendChild(

            crearCelda(
                relacion.ramo.id_asignatura
            )
        );

        fila.appendChild(

            crearCelda(
                relacion.ramo.nombre
            )
        );

        fila.appendChild(

            crearCelda(
                relacion.ramo.numero_semestre
            )
        );

        fila.appendChild(

            crearCelda(
                relacion.requerido.id_asignatura
            )
        );

        fila.appendChild(

            crearCelda(
                relacion.requerido.nombre
            )
        );

        fila.appendChild(

            crearCelda(
                relacion.requerido.numero_semestre
            )
        );

        const acciones =
            document.createElement('td');

        if (puedeModificarMalla()) {

            const boton =
                document.createElement('button');

            boton.type = 'button';

            boton.className = 'btn btn-outline';

            boton.textContent = 'Quitar';

            boton.disabled = operacionEnCurso;

            boton.addEventListener(

                'click',

                () => eliminarPrerrequisito(

                    relacion.id_ramo,

                    relacion.id_ramo_requerido
                )
            );

            acciones.appendChild(boton);

        } else {

            acciones.textContent = 'Solo lectura';
        }

        fila.appendChild(acciones);

        cuerpo.appendChild(fila);
    }
}


// ======================================================
// 12. SELECTORES DE ASIGNATURAS
// ======================================================

function descripcionRamo(ramo) {

    return (

        `${ramo.id_asignatura} — ` +

        `${ramo.nombre} ` +

        `(Semestre ${ramo.numero_semestre})`
    );
}


function cargarSelectorRamos() {

    const selector = elemento('pre-ramo');

    reiniciarSelector(

        selector,

        'Seleccionar asignatura'
    );

    const registros = [...ramos].sort(

        (a, b) =>

            a.numero_semestre -
                b.numero_semestre ||

            a.id_asignatura.localeCompare(
                b.id_asignatura,
                'es'
            )
    );

    for (const ramo of registros) {

        selector.appendChild(

            crearOpcion(

                ramo.id_ramo,

                descripcionRamo(ramo)
            )
        );
    }
}


function existePrerrequisito(
    idRamo,
    idRequerido
) {

    return prerrequisitos.some(

        relacion =>

            relacion.id_ramo === idRamo &&

            relacion.id_ramo_requerido ===
                idRequerido
    );
}


function obtenerRequisitosDisponibles(ramo) {

    return ramos

        .filter(requerido =>

            requerido.id_ramo !== ramo.id_ramo &&

            requerido.numero_semestre <
                ramo.numero_semestre &&

            !existePrerrequisito(

                ramo.id_ramo,

                requerido.id_ramo
            )
        )

        .sort((a, b) =>

            a.numero_semestre -
                b.numero_semestre ||

            a.id_asignatura.localeCompare(
                b.id_asignatura,
                'es'
            )
        );
}


function actualizarSelectorRequisitos() {

    const idRamo =
        elemento('pre-ramo').value;

    const ramo = obtenerRamo(idRamo);

    const selector =
        elemento('pre-requisito');

    reiniciarSelector(

        selector,

        'Seleccionar prerrequisito'
    );

    elemento('pre-ramo-semestre').value =
        ramo?.numero_semestre ?? '';

    elemento('pre-requisito-semestre').value =
        '';

    if (!ramo) {

        elemento('pre-descripcion').textContent =
            'Selecciona una asignatura.';

        actualizarControles();

        return;
    }

    const disponibles =
        obtenerRequisitosDisponibles(ramo);

    for (const requerido of disponibles) {

        selector.appendChild(

            crearOpcion(

                requerido.id_ramo,

                descripcionRamo(requerido)
            )
        );
    }

    elemento('pre-descripcion').textContent =

        disponibles.length === 0

            ? 'Esta asignatura no tiene nuevos prerrequisitos disponibles.'

            : 'Selecciona una asignatura de un semestre anterior.';

    actualizarControles();
}


function actualizarSemestreRequisito() {

    const requerido = obtenerRamo(

        elemento('pre-requisito').value
    );

    elemento('pre-requisito-semestre').value =
        requerido?.numero_semestre ?? '';

    actualizarControles();
}


// ======================================================
// 13. VALIDACIÓN DE DEPENDENCIAS CIRCULARES
// ======================================================

function generaCiclo(idRamo, idRequerido) {

    const pendientes = [idRequerido];

    const visitados = new Set();

    while (pendientes.length > 0) {

        const actual = pendientes.pop();

        if (actual === idRamo) {

            return true;
        }

        if (visitados.has(actual)) {

            continue;
        }

        visitados.add(actual);

        for (const relacion of prerrequisitos) {

            if (relacion.id_ramo === actual) {

                pendientes.push(
                    relacion.id_ramo_requerido
                );
            }
        }
    }

    return false;
}


function validarNuevaRelacion(
    idRamo,
    idRequerido
) {

    if (!puedeModificarMalla()) {

        throw new Error(
            'No tienes autorización para modificar esta malla.'
        );
    }

    const ramo = obtenerRamo(idRamo);

    const requerido = obtenerRamo(idRequerido);

    if (!ramo || !requerido) {

        throw new Error(
            'Debes seleccionar ambas asignaturas.'
        );
    }

    if (

        ramo.id_malla !==
            mallaSeleccionada.id_malla ||

        requerido.id_malla !==
            mallaSeleccionada.id_malla
    ) {

        throw new Error(
            'Las asignaturas deben pertenecer a la misma malla.'
        );
    }

    if (idRamo === idRequerido) {

        throw new Error(
            'Una asignatura no puede ser prerrequisito de sí misma.'
        );
    }

    if (

        requerido.numero_semestre >=
        ramo.numero_semestre
    ) {

        throw new Error(
            'El prerrequisito debe pertenecer a un semestre anterior.'
        );
    }

    if (

        existePrerrequisito(
            idRamo,
            idRequerido
        )
    ) {

        throw new Error(
            'El prerrequisito ya se encuentra registrado.'
        );
    }

    if (generaCiclo(idRamo, idRequerido)) {

        throw new Error(
            'La relación generaría una dependencia circular.'
        );
    }
}


// ======================================================
// 14. ACTUALIZACIÓN POSTERIOR A UNA OPERACIÓN
// ======================================================

async function actualizarDespuesDeOperacion(
    idMalla,
    mensaje
) {

    try {

        const datos =
            await obtenerDatosMalla(idMalla);

        aplicarDatosMalla(datos);

        mostrarMensaje(
            mensaje,
            'success'
        );

    } catch (error) {

        limpiarConsulta();

        mostrarMensaje(

            `${mensaje} Sin embargo, no fue posible ` +

            'actualizar la información. Consulta nuevamente ' +

            `la malla. ${obtenerMensajeError(error)}`,

            'error'
        );
    }
}


// ======================================================
// 15. REGISTRO DE PRERREQUISITOS
// ======================================================

async function registrarPrerrequisito(evento) {

    evento.preventDefault();

    if (operacionEnCurso) {
        return;
    }

    ocultarMensaje();

    if (!puedeModificarMalla()) {

        mostrarMensaje(
            'Operación no autorizada.',
            'error'
        );

        return;
    }

    if (!elemento('pre-form').reportValidity()) {

        return;
    }

    const idMalla = mallaSeleccionada.id_malla;

    let idRamo;
    let idRequerido;

    try {

        idRamo = identificador(

            elemento('pre-ramo').value
        );

        idRequerido = identificador(

            elemento('pre-requisito').value
        );

        validarNuevaRelacion(

            idRamo,

            idRequerido
        );

    } catch (error) {

        mostrarMensaje(
            obtenerMensajeError(error),
            'error'
        );

        return;
    }

    establecerOperacion(true);

    try {

        const ruta =

            `${ENDPOINTS.mallas}/` +

            `${encodeURIComponent(idMalla)}/prerrequisitos`;

        await apiRequest(

            ruta,

            'POST',

            {

                id_ramo: idRamo,

                id_ramo_requerido: idRequerido
            }
        );

        await actualizarDespuesDeOperacion(

            idMalla,

            'Prerrequisito registrado correctamente.'
        );

    } catch (error) {

        mostrarMensaje(
            obtenerMensajeError(error),
            'error'
        );

    } finally {

        establecerOperacion(false);
    }
}


// ======================================================
// 16. ELIMINACIÓN DE PRERREQUISITOS
// ======================================================

async function eliminarPrerrequisito(
    idRamo,
    idRequerido
) {

    if (operacionEnCurso) {
        return;
    }

    ocultarMensaje();

    if (!puedeModificarMalla()) {

        mostrarMensaje(
            'Operación no autorizada.',
            'error'
        );

        return;
    }

    const ramo = obtenerRamo(idRamo);

    const requerido = obtenerRamo(idRequerido);

    if (

        !ramo ||

        !requerido ||

        !existePrerrequisito(
            idRamo,
            idRequerido
        )
    ) {

        mostrarMensaje(
            'El prerrequisito seleccionado no existe.',
            'error'
        );

        return;
    }

    const confirmar = window.confirm(

        `¿Deseas quitar el prerrequisito ` +

        `${requerido.id_asignatura} — ${requerido.nombre} ` +

        `de la asignatura ${ramo.id_asignatura} — ` +

        `${ramo.nombre}?\n\n` +

        'Esta operación elimina únicamente la relación ' +

        'de prerrequisito.'
    );

    if (!confirmar) {
        return;
    }

    const idMalla = mallaSeleccionada.id_malla;

    establecerOperacion(true);

    try {

        const ruta =

            `${ENDPOINTS.mallas}/` +

            `${encodeURIComponent(idMalla)}/` +

            'prerrequisitos/' +

            `${encodeURIComponent(idRamo)}/` +

            `${encodeURIComponent(idRequerido)}`;

        await apiRequest(

            ruta,

            'DELETE'
        );

        await actualizarDespuesDeOperacion(

            idMalla,

            'Prerrequisito eliminado correctamente.'
        );

    } catch (error) {

        mostrarMensaje(
            obtenerMensajeError(error),
            'error'
        );

    } finally {

        establecerOperacion(false);
    }
}


// ======================================================
// 17. LIMPIEZA GENERAL
// ======================================================

function limpiarModulo() {

    if (operacionEnCurso) {
        return;
    }

    ocultarMensaje();

    elemento('pre-carrera').value = '';

    reiniciarSelector(

        elemento('pre-plan'),

        'Seleccionar malla curricular'
    );

    limpiarConsulta();

    mostrarMensaje(
        'Selecciona una carrera y una malla curricular.'
    );

    actualizarControles();
}


// ======================================================
// 18. EVENTOS DE LA INTERFAZ
// ======================================================

function configurarEventos() {

    elemento('pre-carrera').addEventListener(

        'change',

        () => {

            ocultarMensaje();

            limpiarConsulta();

            cargarSelectorMallas();
        }
    );

    elemento('pre-plan').addEventListener(

        'change',

        () => {

            ocultarMensaje();

            limpiarConsulta();
        }
    );

    elemento('pre-form-selector').addEventListener(

        'submit',

        consultarMalla
    );

    elemento('pre-actualizar').addEventListener(

        'click',

        cargarCatalogos
    );

    elemento('pre-limpiar').addEventListener(

        'click',

        limpiarModulo
    );

    elemento('pre-filtro').addEventListener(

        'input',

        renderizarPrerrequisitos
    );

    elemento('pre-filtro-semestre').addEventListener(

        'change',

        renderizarPrerrequisitos
    );

    elemento('pre-ramo').addEventListener(

        'change',

        actualizarSelectorRequisitos
    );

    elemento('pre-requisito').addEventListener(

        'change',

        actualizarSemestreRequisito
    );

    elemento('pre-form').addEventListener(

        'submit',

        registrarPrerrequisito
    );

    elemento('pre-nuevo').addEventListener(

        'click',

        () => {

            ocultarMensaje();

            limpiarFormulario();
        }
    );
}


// ======================================================
// 19. ESTADO DE CONEXIÓN
// ======================================================

async function verificarConexion() {

    const indicador = document.querySelector(

        '.environment-note small'
    );

    try {

        await apiRequest('/estado');

        if (indicador) {

            indicador.textContent =
                'Conexión disponible';
        }

    } catch (error) {

        if (indicador) {

            indicador.textContent =
                'Conexión no disponible';
        }
    }
}


// ======================================================
// 20. INICIALIZACIÓN DEL MÓDULO
// ======================================================

async function iniciarModulo() {

    try {

        const sesionValida =
            await inicializarSesion({

                permisos: PERMISOS.consultar,

                roles: ['Personal']
            });

        if (!sesionValida) {

            return;
        }

        renderSidebar();

        configurarEventos();

        limpiarConsulta();

        actualizarControles();

        await verificarConexion();

        await cargarCatalogos();

    } catch (error) {

        console.error(

            'Error al inicializar prerrequisitos:',

            error
        );

        mostrarMensaje(

            obtenerMensajeError(error),

            'error'
        );
    }
}


document.addEventListener(

    'DOMContentLoaded',

    iniciarModulo
);
