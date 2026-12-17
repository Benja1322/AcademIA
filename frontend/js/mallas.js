
import {
    apiRequest,
    tienePermiso,
    esPersonalAcademico
} from './api.js';

import { inicializarSesion } from './sesion.js';
import { renderSidebar } from './sidebar.js';


/* =========================================================
   CONFIGURACIÓN
   ========================================================= */

const ENDPOINT_MALLAS = '/mallas';
const ENDPOINT_CARRERAS = '/carreras';

const ANIO_MINIMO = 1900;
const ANIO_MAXIMO = 2200;

const SEMESTRES_MINIMO = 1;
const SEMESTRES_MAXIMO = 32767;

const $ = selector => document.querySelector(selector);


/* =========================================================
   FUNCIONES AUXILIARES
   ========================================================= */

function mostrarMensaje(contenedor, mensaje, exito = true) {

    const anterior = contenedor.querySelector('.mensaje-api');

    if (anterior) {
        anterior.remove();
    }

    const elemento = document.createElement('p');

    elemento.className = exito
        ? 'mensaje-api'
        : 'mensaje-api mensaje-error';

    elemento.setAttribute(
        'role',
        exito ? 'status' : 'alert'
    );

    elemento.textContent = mensaje;

    contenedor.prepend(elemento);
}


function limpiarMensaje(contenedor) {

    contenedor
        .querySelector('.mensaje-api')
        ?.remove();
}


function normalizarTexto(valor) {

    return String(valor ?? '')
        .normalize('NFD')
        .replace(/[\u0300-\u036f]/g, '')
        .toLowerCase()
        .trim();
}


function convertirEstado(valor) {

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

    throw new Error(
        'El servidor entregó un estado inválido.'
    );
}


function validarIdentificador(valor) {

    const id = String(valor ?? '').trim();

    if (
        !/^[1-9]\d*$/.test(id) ||
        !Number.isSafeInteger(Number(id))
    ) {
        throw new Error(
            'Se recibió un identificador inválido.'
        );
    }

    return id;
}


function validarNombre(valor) {

    const nombre = String(valor ?? '').trim();

    if (!nombre || nombre.length > 150) {

        throw new Error(
            'El nombre debe contener entre 1 y 150 caracteres.'
        );
    }

    return nombre;
}


function validarEntero(valor, minimo, maximo, campo) {

    if (
        valor === null ||
        valor === undefined ||
        String(valor).trim() === ''
    ) {
        throw new Error(
            `Debes ingresar ${campo}.`
        );
    }

    const numero = Number(valor);

    if (
        !Number.isInteger(numero) ||
        numero < minimo ||
        numero > maximo
    ) {
        throw new Error(
            `${campo} debe ser un número entero entre ` +
            `${minimo} y ${maximo}.`
        );
    }

    return numero;
}


function crearCelda(fila, contenido) {

    const celda = document.createElement('td');

    celda.textContent = String(contenido ?? '');

    fila.append(celda);

    return celda;
}


function crearBoton(texto, accion) {

    const boton = document.createElement('button');

    boton.type = 'button';
    boton.className = 'table-link';
    boton.textContent = texto;

    boton.addEventListener('click', accion);

    return boton;
}


function mostrarTablaVacia(tabla, columnas, mensaje) {

    tabla.replaceChildren();

    const fila = document.createElement('tr');

    const celda = crearCelda(fila, mensaje);

    celda.colSpan = columnas;

    tabla.append(fila);
}


function cargarOpciones(
    selector,
    registros,
    obtenerValor,
    obtenerTexto,
    placeholder,
    conservarSeleccion = true
) {

    const anterior = conservarSeleccion
        ? selector.value
        : '';

    selector.replaceChildren(
        new Option(placeholder, '')
    );

    registros.forEach(registro => {

        selector.add(
            new Option(
                obtenerTexto(registro),
                obtenerValor(registro)
            )
        );

    });

    if (
        Array.from(selector.options)
            .some(opcion => opcion.value === anterior)
    ) {
        selector.value = anterior;
    }
}


function comprobarElementos(elementos) {

    for (const [nombre, elemento] of Object.entries(elementos)) {

        if (!elemento) {

            throw new Error(
                `No se encontró el elemento requerido: ${nombre}.`
            );
        }
    }
}


/* =========================================================
   VALIDACIÓN DE RESPUESTAS DEL BACKEND
   ========================================================= */

function validarCarreras(respuesta) {

    if (!Array.isArray(respuesta)) {

        throw new Error(
            'La respuesta de carreras no es válida.'
        );
    }

    const identificadores = new Set();

    return respuesta.map(carrera => {

        const id = validarIdentificador(
            carrera.id_carrera
        );

        if (identificadores.has(id)) {

            throw new Error(
                'El servidor entregó carreras duplicadas.'
            );
        }

        identificadores.add(id);

        return {
            id_carrera: id,
            nombre: validarNombre(carrera.nombre),
            estado: convertirEstado(carrera.estado)
        };

    });
}


function validarMalla(malla) {

    if (
        !malla ||
        typeof malla !== 'object' ||
        Array.isArray(malla)
    ) {
        throw new Error(
            'La información de la malla no es válida.'
        );
    }

    return {

        id_malla: validarIdentificador(
            malla.id_malla
        ),

        id_carrera: validarIdentificador(
            malla.id_carrera
        ),

        nombre: validarNombre(
            malla.nombre
        ),

        anio_vigencia: validarEntero(
            malla.anio_vigencia,
            ANIO_MINIMO,
            ANIO_MAXIMO,
            'El año de vigencia'
        ),

        cantidad_semestres: validarEntero(
            malla.cantidad_semestres,
            SEMESTRES_MINIMO,
            SEMESTRES_MAXIMO,
            'La cantidad de semestres'
        ),

        estado: convertirEstado(
            malla.estado
        )

    };
}


function validarMallas(respuesta) {

    if (!Array.isArray(respuesta)) {

        throw new Error(
            'La respuesta de mallas curriculares no es válida.'
        );
    }

    const identificadores = new Set();

    return respuesta.map(registro => {

        const malla = validarMalla(registro);

        if (identificadores.has(malla.id_malla)) {

            throw new Error(
                'El servidor entregó mallas duplicadas.'
            );
        }

        identificadores.add(malla.id_malla);

        return malla;

    });
}


function validarRamos(respuesta, malla) {

    if (!Array.isArray(respuesta)) {

        throw new Error(
            'La respuesta de asignaturas asociadas no es válida.'
        );
    }

    const identificadores = new Set();

    return respuesta.map(ramo => {

        const idRamo = validarIdentificador(
            ramo.id_ramo
        );

        const idMalla = validarIdentificador(
            ramo.id_malla
        );

        if (idMalla !== malla.id_malla) {

            throw new Error(
                'Se recibió una asignatura de otra malla.'
            );
        }

        if (identificadores.has(idRamo)) {

            throw new Error(
                'Se recibieron asociaciones duplicadas.'
            );
        }

        identificadores.add(idRamo);

        const codigo = String(
            ramo.id_asignatura ?? ''
        ).trim();

        if (!codigo || codigo.length > 30) {

            throw new Error(
                'Se recibió un código de asignatura inválido.'
            );
        }

        const tipo = String(
            ramo.tipo_ramo ?? ''
        ).trim();

        if (!tipo || tipo.length > 30) {

            throw new Error(
                'Se recibió un tipo de ramo inválido.'
            );
        }

        return {

            id_ramo: idRamo,

            id_malla: idMalla,

            id_asignatura: codigo,

            nombre: validarNombre(
                ramo.nombre
            ),

            numero_semestre: validarEntero(
                ramo.numero_semestre,
                1,
                malla.cantidad_semestres,
                'El número de semestre'
            ),

            tipo_ramo: tipo,

            creditos: validarEntero(
                ramo.creditos,
                1,
                32767,
                'Los créditos'
            )

        };

    });
}


/* =========================================================
   GESTIÓN DE MALLAS CURRICULARES
   ARCHIVO: planes.html
   ========================================================= */

async function iniciarGestionMallas() {

    const elementos = {

        panelLista: $('#pla-panel-lista'),
        panelEditor: $('#pla-panel-editor'),

        formulario: $('#pla-form'),
        tabla: $('#pla-lista'),

        filtro: $('#pla-filtro'),
        filtroCarrera: $('#pla-filtro-carrera'),
        filtroAnio: $('#pla-filtro-anio'),
        filtroEstado: $('#pla-filtro-estado'),

        resultados: $('#pla-resultados'),

        actualizar: $('#pla-actualizar'),
        guardar: $('#pla-guardar'),
        nuevo: $('#pla-nuevo'),

        titulo: $('#pla-titulo'),
        descripcion: $('#pla-descripcion'),

        id: $('#pla-id'),
        carrera: $('#pla-carrera'),
        nombre: $('#pla-nombre'),
        anio: $('#pla-anio'),
        semestres: $('#pla-semestres'),
        estado: $('#pla-estado')

    };

    comprobarElementos(elementos);

    const puedeGestionar =
        esPersonalAcademico() &&
        tienePermiso('mallas:gestionar');

    let carreras = [];
    let mallas = [];

    let idEditado = null;

    let operacionEnCurso = false;
    let datosDisponibles = false;

    elementos.panelEditor.hidden = !puedeGestionar;


    /* -----------------------------------------------------
       Consultar carrera
       ----------------------------------------------------- */

    function obtenerCarrera(idCarrera) {

        return carreras.find(
            carrera => carrera.id_carrera === idCarrera
        );
    }


    function nombreCarrera(idCarrera) {

        return obtenerCarrera(idCarrera)?.nombre
            ?? `Carrera ${idCarrera}`;
    }


    /* -----------------------------------------------------
       Control de disponibilidad de los elementos
       ----------------------------------------------------- */

    function actualizarControles() {

        const editorBloqueado =
            operacionEnCurso ||
            !datosDisponibles ||
            !puedeGestionar;

        const existenCarrerasActivas = carreras.some(
            carrera => carrera.estado
        );

        elementos.actualizar.disabled = operacionEnCurso;

        elementos.filtro.disabled = operacionEnCurso;
        elementos.filtroCarrera.disabled = operacionEnCurso;
        elementos.filtroAnio.disabled = operacionEnCurso;
        elementos.filtroEstado.disabled = operacionEnCurso;

        elementos.nuevo.disabled = editorBloqueado;

        elementos.nombre.disabled = editorBloqueado;
        elementos.anio.disabled = editorBloqueado;
        elementos.semestres.disabled = editorBloqueado;

        elementos.carrera.disabled =
            editorBloqueado ||
            idEditado !== null ||
            !existenCarrerasActivas;

        elementos.estado.disabled =
            editorBloqueado ||
            idEditado === null;

        elementos.guardar.disabled =
            editorBloqueado ||
            (
                idEditado === null &&
                !existenCarrerasActivas
            );

        elementos.tabla
            .querySelectorAll('button')
            .forEach(boton => {

                boton.disabled =
                    operacionEnCurso ||
                    !datosDisponibles ||
                    !puedeGestionar;

            });

        elementos.panelLista.setAttribute(
            'aria-busy',
            String(operacionEnCurso)
        );

        elementos.panelEditor.setAttribute(
            'aria-busy',
            String(operacionEnCurso)
        );
    }


    function establecerOcupado(valor) {

        operacionEnCurso = valor;

        actualizarControles();
    }


    /* -----------------------------------------------------
       Actualizar selectores
       ----------------------------------------------------- */

    function actualizarSelectores() {

        cargarOpciones(
            elementos.filtroCarrera,
            carreras,
            carrera => carrera.id_carrera,
            carrera => carrera.nombre,
            'Todas las carreras'
        );

        const anios = Array.from(
            new Set(
                mallas.map(malla => malla.anio_vigencia)
            )
        ).sort((a, b) => b - a);

        cargarOpciones(
            elementos.filtroAnio,
            anios,
            anio => String(anio),
            anio => String(anio),
            'Todos los años'
        );

        cargarOpciones(
            elementos.carrera,
            carreras.filter(carrera => carrera.estado),
            carrera => carrera.id_carrera,
            carrera => carrera.nombre,
            'Seleccionar carrera'
        );
    }


    /* -----------------------------------------------------
       Limpiar formulario
       ----------------------------------------------------- */

    function limpiarFormulario() {

        idEditado = null;

        elementos.formulario.reset();

        elementos.id.value = '';

        cargarOpciones(
            elementos.carrera,
            carreras.filter(carrera => carrera.estado),
            carrera => carrera.id_carrera,
            carrera => carrera.nombre,
            'Seleccionar carrera',
            false
        );

        elementos.nombre.value = '';
        elementos.anio.value = new Date().getFullYear();
        elementos.semestres.value = 10;
        elementos.estado.value = 'true';

        elementos.titulo.textContent =
            'Registrar malla curricular';

        elementos.descripcion.textContent =
            'Completa los datos para registrar una nueva malla.';

        elementos.guardar.textContent =
            'Registrar malla';

        actualizarControles();
    }


    /* -----------------------------------------------------
       Preparar modificación
       ----------------------------------------------------- */

    function prepararEdicion(malla, desplazar = true) {

        if (!puedeGestionar) {
            return;
        }

        idEditado = malla.id_malla;

        elementos.id.value = malla.id_malla;

        const carrerasDisponibles = carreras.filter(
            carrera =>
                carrera.estado ||
                carrera.id_carrera === malla.id_carrera
        );

        cargarOpciones(
            elementos.carrera,
            carrerasDisponibles,
            carrera => carrera.id_carrera,
            carrera => carrera.estado
                ? carrera.nombre
                : `${carrera.nombre} (Inactiva)`,
            'Seleccionar carrera',
            false
        );

        elementos.carrera.value = malla.id_carrera;
        elementos.nombre.value = malla.nombre;
        elementos.anio.value = malla.anio_vigencia;
        elementos.semestres.value = malla.cantidad_semestres;
        elementos.estado.value = String(malla.estado);

        elementos.titulo.textContent =
            'Modificar malla curricular';

        elementos.descripcion.textContent =
            'Modifica los datos de la malla seleccionada. ' +
            'Su identificador y carrera no pueden cambiarse.';

        elementos.guardar.textContent =
            'Guardar cambios';

        actualizarControles();

        if (desplazar) {

            limpiarMensaje(elementos.panelEditor);

            elementos.panelEditor.scrollIntoView({
                behavior: 'smooth',
                block: 'start'
            });

            elementos.nombre.focus();
        }
    }


    /* -----------------------------------------------------
       Renderizar tabla
       ----------------------------------------------------- */

    function renderizarTabla() {

        const busqueda = normalizarTexto(
            elementos.filtro.value
        );

        const carrera = elementos.filtroCarrera.value;
        const anio = elementos.filtroAnio.value;
        const estado = elementos.filtroEstado.value;

        const filtradas = mallas.filter(malla => {

            const coincideTexto =
                !busqueda ||
                normalizarTexto(malla.nombre)
                    .includes(busqueda) ||
                malla.id_malla.includes(busqueda);

            const coincideCarrera =
                !carrera ||
                malla.id_carrera === carrera;

            const coincideAnio =
                !anio ||
                String(malla.anio_vigencia) === anio;

            const coincideEstado =
                !estado ||
                String(malla.estado) === estado;

            return (
                coincideTexto &&
                coincideCarrera &&
                coincideAnio &&
                coincideEstado
            );

        });

        elementos.resultados.textContent =
            `Mostrando ${filtradas.length} de ` +
            `${mallas.length} mallas curriculares.`;

        elementos.tabla.replaceChildren();

        if (!filtradas.length) {

            mostrarTablaVacia(
                elementos.tabla,
                7,
                'No se encontraron mallas curriculares.'
            );

            return;
        }

        filtradas.forEach(malla => {

            const fila = document.createElement('tr');

            crearCelda(fila, malla.id_malla);
            crearCelda(fila, malla.nombre);

            crearCelda(
                fila,
                nombreCarrera(malla.id_carrera)
            );

            crearCelda(fila, malla.anio_vigencia);
            crearCelda(fila, malla.cantidad_semestres);

            crearCelda(
                fila,
                malla.estado ? 'Activa' : 'Inactiva'
            );

            const acciones = crearCelda(fila, '');

            if (puedeGestionar) {

                const editar = crearBoton(
                    'Editar',
                    () => prepararEdicion(malla)
                );

                acciones.append(editar);

            } else {

                acciones.textContent = 'Solo lectura';

            }

            elementos.tabla.append(fila);

        });

        actualizarControles();
    }


    /* -----------------------------------------------------
       Cargar datos desde el backend
       ----------------------------------------------------- */

    async function cargarRegistros() {

        try {

            const [
                respuestaCarreras,
                respuestaMallas
            ] = await Promise.all([

                apiRequest(ENDPOINT_CARRERAS),

                apiRequest(ENDPOINT_MALLAS)

            ]);

            const nuevasCarreras = validarCarreras(
                respuestaCarreras
            );

            const nuevasMallas = validarMallas(
                respuestaMallas
            );

            const idsCarreras = new Set(
                nuevasCarreras.map(
                    carrera => carrera.id_carrera
                )
            );

            if (
                nuevasMallas.some(
                    malla => !idsCarreras.has(malla.id_carrera)
                )
            ) {
                throw new Error(
                    'Existen mallas cuya carrera no pudo consultarse.'
                );
            }

            carreras = nuevasCarreras;
            mallas = nuevasMallas;

            datosDisponibles = true;

            actualizarSelectores();
            renderizarTabla();

        } catch (error) {

            datosDisponibles = false;

            carreras = [];
            mallas = [];

            actualizarSelectores();
            limpiarFormulario();

            mostrarTablaVacia(
                elementos.tabla,
                7,
                'No fue posible cargar las mallas.'
            );

            elementos.resultados.textContent =
                'Listado no disponible.';

            throw error;

        } finally {

            actualizarControles();

        }
    }


    /* -----------------------------------------------------
       Filtros
       ----------------------------------------------------- */

    elementos.filtro.addEventListener(
        'input',
        renderizarTabla
    );

    elementos.filtroCarrera.addEventListener(
        'change',
        renderizarTabla
    );

    elementos.filtroAnio.addEventListener(
        'change',
        renderizarTabla
    );

    elementos.filtroEstado.addEventListener(
        'change',
        renderizarTabla
    );


    /* -----------------------------------------------------
       Nueva malla
       ----------------------------------------------------- */

    elementos.nuevo.addEventListener('click', () => {

        if (operacionEnCurso || !puedeGestionar) {
            return;
        }

        limpiarMensaje(elementos.panelEditor);
        limpiarFormulario();

        elementos.carrera.focus();
    });


    /* -----------------------------------------------------
       Actualizar listado
       ----------------------------------------------------- */

    elementos.actualizar.addEventListener(
        'click',
        async () => {

            if (operacionEnCurso) {
                return;
            }

            establecerOcupado(true);

            limpiarMensaje(elementos.panelLista);
            limpiarMensaje(elementos.panelEditor);

            try {

                await cargarRegistros();

                if (idEditado !== null) {

                    const actual = mallas.find(
                        malla => malla.id_malla === idEditado
                    );

                    if (actual) {

                        prepararEdicion(actual, false);

                    } else {

                        limpiarFormulario();

                    }
                }

                mostrarMensaje(
                    elementos.panelLista,
                    'Listado actualizado correctamente.'
                );

            } catch (error) {

                mostrarMensaje(
                    elementos.panelLista,
                    error.message,
                    false
                );

            } finally {

                establecerOcupado(false);

            }
        }
    );


    /* -----------------------------------------------------
       Registrar o modificar malla
       ----------------------------------------------------- */

    elementos.formulario.addEventListener(
        'submit',
        async evento => {

            evento.preventDefault();

            if (
                operacionEnCurso ||
                !datosDisponibles ||
                !puedeGestionar
            ) {
                return;
            }

            limpiarMensaje(elementos.panelEditor);

            if (!elementos.formulario.reportValidity()) {
                return;
            }

            let escrituraExitosa = false;

            try {

                const nombre = validarNombre(
                    elementos.nombre.value
                );

                const anio = validarEntero(
                    elementos.anio.value,
                    ANIO_MINIMO,
                    ANIO_MAXIMO,
                    'El año de vigencia'
                );

                const semestres = validarEntero(
                    elementos.semestres.value,
                    SEMESTRES_MINIMO,
                    SEMESTRES_MAXIMO,
                    'La cantidad de semestres'
                );

                const editando = idEditado !== null;

                const datos = {

                    nombre,

                    anio_vigencia: anio,

                    cantidad_semestres: semestres

                };

                let endpoint = ENDPOINT_MALLAS;
                let metodo = 'POST';

                if (editando) {

                    const original = mallas.find(
                        malla => malla.id_malla === idEditado
                    );

                    if (!original) {

                        throw new Error(
                            'La malla seleccionada ya no está disponible.'
                        );
                    }

                    datos.estado = convertirEstado(
                        elementos.estado.value
                    );

                    if (
                        datos.estado &&
                        !obtenerCarrera(original.id_carrera)?.estado
                    ) {
                        throw new Error(
                            'No se puede mantener activa una malla ' +
                            'perteneciente a una carrera inactiva.'
                        );
                    }

                    if (datos.estado !== original.estado) {

                        const accion = datos.estado
                            ? 'activar'
                            : 'desactivar';

                        const confirmado = window.confirm(
                            `¿Deseas ${accion} la malla ` +
                            `"${original.nombre}"?`
                        );

                        if (!confirmado) {
                            return;
                        }
                    }

                    if (
                        semestres < original.cantidad_semestres
                    ) {

                        const confirmado = window.confirm(
                            'Estás reduciendo la cantidad de semestres. ' +
                            'El backend verificará si existen ' +
                            'asignaturas incompatibles. ¿Continuar?'
                        );

                        if (!confirmado) {
                            return;
                        }
                    }

                    endpoint += '/' + encodeURIComponent(
                        idEditado
                    );

                    metodo = 'PUT';

                } else {

                    const idCarrera = validarIdentificador(
                        elementos.carrera.value
                    );

                    const carrera = obtenerCarrera(idCarrera);

                    if (!carrera || !carrera.estado) {

                        throw new Error(
                            'Debes seleccionar una carrera activa.'
                        );
                    }

                    datos.id_carrera = idCarrera;

                }

                establecerOcupado(true);

                await apiRequest(
                    endpoint,
                    metodo,
                    datos
                );

                escrituraExitosa = true;

                limpiarFormulario();

                await cargarRegistros();

                mostrarMensaje(
                    elementos.panelEditor,
                    editando
                        ? 'Malla curricular modificada correctamente.'
                        : 'Malla curricular registrada correctamente.'
                );

            } catch (error) {

                mostrarMensaje(
                    elementos.panelEditor,
                    escrituraExitosa
                        ? 'Los cambios se guardaron, pero no fue ' +
                          'posible actualizar el listado. ' +
                          error.message
                        : error.message,
                    false
                );

            } finally {

                establecerOcupado(false);

            }
        }
    );


    /* -----------------------------------------------------
       Carga inicial
       ----------------------------------------------------- */

    establecerOcupado(true);

    try {

        await cargarRegistros();

        limpiarFormulario();

    } catch (error) {

        mostrarMensaje(
            elementos.panelLista,
            error.message,
            false
        );

    } finally {

        establecerOcupado(false);

    }
}


/* =========================================================
   VISUALIZACIÓN DE MALLAS CURRICULARES
   ARCHIVO: malla.html
   ========================================================= */

async function iniciarVisualizacionMalla() {

    const elementos = {

        panelSelector: $('#malla-panel-selector'),

        panelInformacion: $('#malla-panel-informacion'),

        panelIndicadores: $('#malla-panel-indicadores'),

        panelMalla: $('#panel-malla'),

        formulario: $('#malla-form'),

        carrera: $('#malla-carrera'),
        plan: $('#malla-plan'),

        visualizar: $('#ver-malla'),
        actualizar: $('#malla-actualizar'),
        limpiar: $('#malla-limpiar'),

        id: $('#malla-id'),
        nombre: $('#malla-nombre'),
        nombreCarrera: $('#malla-nombre-carrera'),
        anio: $('#malla-anio'),
        semestres: $('#malla-semestres'),
        estado: $('#malla-estado'),

        totalAsignaturas: $('#malla-total-asignaturas'),
        totalCreditos: $('#malla-total-creditos'),

        semestresConRamos: $('#malla-semestres-con-ramos'),
        semestresVacios: $('#malla-semestres-vacios'),

        resumen: $('#malla-resumen'),
        cuadricula: $('#malla-cuadricula')

    };

    comprobarElementos(elementos);

    let carreras = [];
    let mallas = [];

    let operacionEnCurso = false;
    let datosDisponibles = false;


    /* -----------------------------------------------------
       Control de elementos
       ----------------------------------------------------- */

    function actualizarControles() {

        elementos.carrera.disabled =
            operacionEnCurso ||
            !datosDisponibles;

        elementos.plan.disabled =
            operacionEnCurso ||
            !datosDisponibles ||
            !elementos.carrera.value ||
            elementos.plan.options.length <= 1;

        elementos.visualizar.disabled =
            operacionEnCurso ||
            !datosDisponibles ||
            !elementos.carrera.value ||
            !elementos.plan.value;

        elementos.actualizar.disabled =
            operacionEnCurso;

        elementos.limpiar.disabled =
            operacionEnCurso;

        elementos.panelSelector.setAttribute(
            'aria-busy',
            String(operacionEnCurso)
        );

        elementos.panelMalla.setAttribute(
            'aria-busy',
            String(operacionEnCurso)
        );
    }


    function establecerOcupado(valor) {

        operacionEnCurso = valor;

        actualizarControles();
    }


    /* -----------------------------------------------------
       Limpiar visualización
       ----------------------------------------------------- */

    function limpiarVisualizacion(
        mensaje = 'Selecciona una malla curricular ' +
                  'para visualizar sus asignaturas.'
    ) {

        elementos.panelInformacion.hidden = true;
        elementos.panelIndicadores.hidden = true;

        elementos.id.value = '';
        elementos.nombre.value = '';
        elementos.nombreCarrera.value = '';
        elementos.anio.value = '';
        elementos.semestres.value = '';
        elementos.estado.value = '';

        elementos.totalAsignaturas.value = 0;
        elementos.totalCreditos.value = 0;
        elementos.semestresConRamos.value = 0;
        elementos.semestresVacios.value = 0;

        elementos.cuadricula.replaceChildren();

        elementos.resumen.textContent = mensaje;

        limpiarMensaje(elementos.panelMalla);
    }


    /* -----------------------------------------------------
       Cargar mallas de una carrera
       ----------------------------------------------------- */

    function cargarMallasCarrera(conservar = false) {

        const idCarrera = elementos.carrera.value;

        const disponibles = mallas.filter(
            malla => malla.id_carrera === idCarrera
        );

        cargarOpciones(
            elementos.plan,
            disponibles,
            malla => malla.id_malla,
            malla =>
                `${malla.nombre} (${malla.anio_vigencia})` +
                (malla.estado ? '' : ' - Inactiva'),
            'Seleccionar malla curricular',
            conservar
        );

        if (idCarrera && !disponibles.length) {

            elementos.resumen.textContent =
                'La carrera seleccionada no posee ' +
                'mallas curriculares registradas.';
        }

        actualizarControles();
    }


    /* -----------------------------------------------------
       Cargar catálogos
       ----------------------------------------------------- */

    async function cargarCatalogos() {

        try {

            const [
                respuestaCarreras,
                respuestaMallas
            ] = await Promise.all([

                apiRequest(ENDPOINT_CARRERAS),

                apiRequest(ENDPOINT_MALLAS)

            ]);

            const nuevasCarreras = validarCarreras(
                respuestaCarreras
            );

            const nuevasMallas = validarMallas(
                respuestaMallas
            );

            const idsCarreras = new Set(
                nuevasCarreras.map(
                    carrera => carrera.id_carrera
                )
            );

            if (
                nuevasMallas.some(
                    malla => !idsCarreras.has(malla.id_carrera)
                )
            ) {
                throw new Error(
                    'No se pudieron identificar todas las carreras.'
                );
            }

            carreras = nuevasCarreras;
            mallas = nuevasMallas;

            datosDisponibles = true;

            cargarOpciones(
                elementos.carrera,
                carreras,
                carrera => carrera.id_carrera,
                carrera => carrera.nombre +
                    (carrera.estado ? '' : ' - Inactiva'),
                'Seleccionar carrera'
            );

            cargarMallasCarrera(true);

        } catch (error) {

            carreras = [];
            mallas = [];

            datosDisponibles = false;

            cargarOpciones(
                elementos.carrera,
                [],
                carrera => carrera.id_carrera,
                carrera => carrera.nombre,
                'Seleccionar carrera',
                false
            );

            cargarMallasCarrera(false);

            limpiarVisualizacion(
                'No fue posible cargar los catálogos.'
            );

            throw error;

        } finally {

            actualizarControles();

        }
    }


    /* -----------------------------------------------------
       Mostrar información general
       ----------------------------------------------------- */

    function mostrarInformacion(malla) {

        const carrera = carreras.find(
            registro =>
                registro.id_carrera === malla.id_carrera
        );

        elementos.id.value = malla.id_malla;
        elementos.nombre.value = malla.nombre;

        elementos.nombreCarrera.value =
            carrera?.nombre ?? malla.id_carrera;

        elementos.anio.value = malla.anio_vigencia;

        elementos.semestres.value =
            malla.cantidad_semestres;

        elementos.estado.value =
            malla.estado ? 'Activa' : 'Inactiva';

        elementos.panelInformacion.hidden = false;
    }


    /* -----------------------------------------------------
       Construir visualización por semestres
       ----------------------------------------------------- */

    function renderizarMalla(malla, ramos) {

        elementos.cuadricula.replaceChildren();

        const agrupados = new Map();

        let totalCreditos = 0;

        ramos.forEach(ramo => {

            const semestre = ramo.numero_semestre;

            if (!agrupados.has(semestre)) {

                agrupados.set(semestre, []);

            }

            agrupados.get(semestre).push(ramo);

            totalCreditos += ramo.creditos;

        });

        const semestresConRamos = agrupados.size;

        const semestresVacios =
            malla.cantidad_semestres - semestresConRamos;

        elementos.totalAsignaturas.value = ramos.length;

        elementos.totalCreditos.value = totalCreditos;

        elementos.semestresConRamos.value =
            semestresConRamos;

        elementos.semestresVacios.value =
            semestresVacios;

        elementos.panelIndicadores.hidden = false;

        const fragmento = document.createDocumentFragment();

        // Evitar una cantidad excesiva de elementos HTML.
        const limiteVisualizacion = 100;

        const cantidadVisible = Math.min(
            malla.cantidad_semestres,
            limiteVisualizacion
        );

        for (
            let semestre = 1;
            semestre <= cantidadVisible;
            semestre++
        ) {

            const asignaturas = agrupados.get(semestre) ?? [];

            const contenedor = document.createElement(
                'article'
            );

            contenedor.className = 'semester';

            const titulo = document.createElement('h3');

            titulo.textContent = `Semestre ${semestre}`;

            contenedor.append(titulo);

            let creditosSemestre = 0;

            if (!asignaturas.length) {

                const vacio = document.createElement('p');

                vacio.className = 'academic-help';

                vacio.textContent =
                    'Sin asignaturas asociadas.';

                contenedor.append(vacio);

            } else {

                asignaturas.sort(
                    (a, b) => a.id_asignatura.localeCompare(
                        b.id_asignatura
                    )
                );

                asignaturas.forEach(ramo => {

                    const item = document.createElement('div');

                    item.className = 'malla-ramo';

                    const nombre = document.createElement(
                        'strong'
                    );

                    nombre.textContent = ramo.nombre;

                    const informacion = document.createElement(
                        'small'
                    );

                    informacion.textContent =
                        `${ramo.id_asignatura} · ` +
                        `${ramo.creditos} créditos`;

                    const tipo = document.createElement(
                        'small'
                    );

                    tipo.textContent = ramo.tipo_ramo;

                    item.append(
                        nombre,
                        informacion,
                        tipo
                    );

                    contenedor.append(item);

                    creditosSemestre += ramo.creditos;

                });
            }

            const resumen = document.createElement('p');

            resumen.className = 'academic-help';

            resumen.textContent =
                `${asignaturas.length} asignaturas · ` +
                `${creditosSemestre} créditos`;

            contenedor.append(resumen);

            fragmento.append(contenedor);
        }

        elementos.cuadricula.append(fragmento);

        elementos.resumen.textContent =
            `${malla.nombre} · ` +
            `${ramos.length} asignaturas · ` +
            `${totalCreditos} créditos · ` +
            `${malla.cantidad_semestres} semestres.`;

        if (
            malla.cantidad_semestres > limiteVisualizacion
        ) {

            mostrarMensaje(
                elementos.panelMalla,
                'Por rendimiento, se visualizan solamente ' +
                `los primeros ${limiteVisualizacion} semestres. ` +
                'Los indicadores consideran toda la malla.'
            );
        }
    }


    /* -----------------------------------------------------
       Cambio de carrera
       ----------------------------------------------------- */

    elementos.carrera.addEventListener(
        'change',
        () => {

            limpiarVisualizacion();

            limpiarMensaje(elementos.panelSelector);

            cargarMallasCarrera(false);

        }
    );


    /* -----------------------------------------------------
       Cambio de malla
       ----------------------------------------------------- */

    elementos.plan.addEventListener(
        'change',
        () => {

            limpiarVisualizacion();

            actualizarControles();

        }
    );


    /* -----------------------------------------------------
       Limpiar selección
       ----------------------------------------------------- */

    elementos.limpiar.addEventListener(
        'click',
        () => {

            if (operacionEnCurso) {
                return;
            }

            elementos.carrera.value = '';

            limpiarMensaje(elementos.panelSelector);

            limpiarVisualizacion();

            cargarMallasCarrera(false);

        }
    );


    /* -----------------------------------------------------
       Actualizar catálogos
       ----------------------------------------------------- */

    elementos.actualizar.addEventListener(
        'click',
        async () => {

            if (operacionEnCurso) {
                return;
            }

            establecerOcupado(true);

            limpiarMensaje(elementos.panelSelector);

            limpiarVisualizacion();

            try {

                await cargarCatalogos();

                mostrarMensaje(
                    elementos.panelSelector,
                    'Catálogos actualizados correctamente.'
                );

            } catch (error) {

                mostrarMensaje(
                    elementos.panelSelector,
                    error.message,
                    false
                );

            } finally {

                establecerOcupado(false);

            }
        }
    );


    /* -----------------------------------------------------
       Consultar y visualizar malla
       ----------------------------------------------------- */

    elementos.formulario.addEventListener(
        'submit',
        async evento => {

            evento.preventDefault();

            if (
                operacionEnCurso ||
                !datosDisponibles
            ) {
                return;
            }

            if (!elementos.formulario.reportValidity()) {
                return;
            }

            establecerOcupado(true);

            limpiarMensaje(elementos.panelSelector);

            limpiarVisualizacion(
                'Cargando malla curricular...'
            );

            try {

                const idMalla = validarIdentificador(
                    elementos.plan.value
                );

                const idCarrera = validarIdentificador(
                    elementos.carrera.value
                );

                const seleccionada = mallas.find(
                    malla =>
                        malla.id_malla === idMalla &&
                        malla.id_carrera === idCarrera
                );

                if (!seleccionada) {

                    throw new Error(
                        'La malla seleccionada no es válida.'
                    );
                }

                const endpoint =
                    ENDPOINT_MALLAS +
                    '/' +
                    encodeURIComponent(idMalla);

                const [
                    respuestaMalla,
                    respuestaRamos
                ] = await Promise.all([

                    apiRequest(endpoint),

                    apiRequest(endpoint + '/ramos')

                ]);

                const malla = validarMalla(
                    respuestaMalla
                );

                if (
                    malla.id_malla !== idMalla ||
                    malla.id_carrera !== idCarrera
                ) {

                    throw new Error(
                        'La malla recibida no corresponde ' +
                        'a la selección realizada.'
                    );
                }

                const ramos = validarRamos(
                    respuestaRamos,
                    malla
                );

                mostrarInformacion(malla);

                renderizarMalla(malla, ramos);

            } catch (error) {

                limpiarVisualizacion(
                    'No fue posible visualizar la malla.'
                );

                mostrarMensaje(
                    elementos.panelMalla,
                    error.message,
                    false
                );

            } finally {

                establecerOcupado(false);

            }
        }
    );


    /* -----------------------------------------------------
       Carga inicial
       ----------------------------------------------------- */

    establecerOcupado(true);

    limpiarVisualizacion();

    try {

        await cargarCatalogos();

    } catch (error) {

        mostrarMensaje(
            elementos.panelSelector,
            error.message,
            false
        );

    } finally {

        establecerOcupado(false);

    }
}


/* =========================================================
   ESTADO DE POSTGRESQL
   ========================================================= */

async function mostrarEstadoBD() {

    const indicador = $(
        '.environment-note small'
    );

    if (!indicador) {
        return;
    }

    try {

        const respuesta = await apiRequest('/estado');

        indicador.textContent =
            respuesta?.base_de_datos === 'disponible'
                ? 'Conectado'
                : 'No disponible';

    } catch {

        indicador.textContent = 'Desconectado';

    }
}


/* =========================================================
   INICIALIZACIÓN DE LA PÁGINA
   ========================================================= */

async function iniciarPagina() {

    const pagina = window.location.pathname
        .split('/')
        .pop();

    const configuraciones = {

        'planes.html': {

            permisos: [
                'mallas:ver',
                'carreras:ver'
            ],

            roles: [
                'Personal'
            ]

        },

        'malla.html': {

            permisos: [
                'mallas:ver',
                'ramos:ver',
                'carreras:ver'
            ],

            roles: [
                'Personal'
            ]

        }

    };

    const configuracion = configuraciones[pagina];

    if (!configuracion) {
        return;
    }

    try {

        const sesion = await inicializarSesion(
            configuracion
        );

        if (!sesion) {
            return;
        }

        renderSidebar();

        if (pagina === 'planes.html') {

            await iniciarGestionMallas();

        } else if (pagina === 'malla.html') {

            await iniciarVisualizacionMalla();

        }

        await mostrarEstadoBD();

    } catch (error) {

        const contenido = $('#contenido');

        if (contenido) {

            mostrarMensaje(
                contenido,
                'No fue posible inicializar el módulo: ' +
                error.message,
                false
            );
        }

        console.error(error);
    }
}


document.addEventListener(
    'DOMContentLoaded',
    iniciarPagina
);
