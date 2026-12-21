'use strict';

import {
    apiRequest,
    getToken,
    getUser,
    saveSession
} from './api.js';

import {
    inicializarSesion
} from './sesion.js';

import {
    renderSidebar
} from './sidebar.js';

import {
    montarHistorialPermisos,
    recargarHistorial
} from './historial-permisos.js';

// ==========================================
// ESTADO
// ==========================================

const estado = {
    permisos: [],
    roles: [],
    rol: null,
    seleccion: new Set(),
    guardando: false
};

const el = id => document.getElementById(id);

// ==========================================
// MENSAJES
// ==========================================

function mostrarMensaje(texto, correcto = true) {

    const mensaje = el('perm-mensaje');

    mensaje.textContent = texto;
    mensaje.classList.toggle('mensaje-error', !correcto);
    mensaje.hidden = !texto;
}

// ==========================================
// CAMBIOS PENDIENTES
// ==========================================

function cambiosPendientes() {

    if (!estado.rol) {
        return [];
    }

    const originales = new Set(estado.rol.permisos);

    return estado.permisos
        .map(permiso => permiso.clave)
        .filter(clave =>
            originales.has(clave) !== estado.seleccion.has(clave)
        );
}

function actualizarAcciones() {

    const total = cambiosPendientes().length;

    el('perm-cambios').textContent = total
        ? `${total} ${total === 1 ? 'cambio' : 'cambios'} sin guardar`
        : '';

    const bloqueado = estado.guardando || total === 0;

    el('perm-guardar').disabled = bloqueado;
    el('perm-descartar').disabled = bloqueado;
    el('perm-rol').disabled = estado.guardando || !estado.roles.length;

    el('perm-modulos')
        .querySelectorAll('input')
        .forEach(input => {
            input.disabled =
                estado.guardando || input.dataset.fijo === 'true';
        });
}

// ==========================================
// LISTADO DE PERMISOS
// ==========================================

// Un permiso solo se bloquea en el sentido que el servidor rechaza.

function motivoBloqueo(clave, asignado) {

    if (asignado) {
        return estado.rol.obligatorios.includes(clave)
            ? 'Obligatorio para este rol.'
            : '';
    }

    return estado.rol.no_permitidos[clave] || '';
}

function crearOpcion(permiso) {

    const asignado = estado.rol.permisos.includes(permiso.clave);
    const motivo = motivoBloqueo(permiso.clave, asignado);

    const opcion = document.createElement('label');

    opcion.className = 'perm-opcion';
    opcion.classList.toggle('bloqueado', Boolean(motivo));

    const casilla = document.createElement('input');

    casilla.type = 'checkbox';
    casilla.checked = asignado;
    casilla.disabled = Boolean(motivo);
    casilla.dataset.fijo = String(Boolean(motivo));

    casilla.addEventListener('change', () => {

        if (casilla.checked) {
            estado.seleccion.add(permiso.clave);
        } else {
            estado.seleccion.delete(permiso.clave);
        }

        opcion.classList.toggle(
            'modificado',
            casilla.checked !== asignado
        );

        actualizarAcciones();
    });

    const texto = document.createElement('span');
    const detalle = document.createElement('small');

    texto.textContent = permiso.descripcion;

    detalle.textContent = motivo
        ? `${permiso.clave} · ${motivo}`
        : permiso.clave;

    texto.append(detalle);
    opcion.append(casilla, texto);

    return opcion;
}

function mostrarRol(idRol) {

    estado.rol = estado.roles.find(
        rol => String(rol.id_rol) === String(idRol)
    ) || null;

    estado.seleccion = new Set(estado.rol?.permisos);

    const contenedor = el('perm-modulos');

    contenedor.replaceChildren();

    if (estado.rol) {

        el('perm-rol').value = String(estado.rol.id_rol);

        const modulos = new Map();

        estado.permisos.forEach(permiso => {

            if (!modulos.has(permiso.modulo)) {

                const grupo = document.createElement('fieldset');
                const titulo = document.createElement('legend');

                grupo.className = 'perm-modulo';

                titulo.textContent =
                    permiso.modulo.charAt(0).toUpperCase() +
                    permiso.modulo.slice(1);

                grupo.append(titulo);
                contenedor.append(grupo);
                modulos.set(permiso.modulo, grupo);
            }

            modulos.get(permiso.modulo).append(crearOpcion(permiso));
        });
    }

    actualizarAcciones();
}

// ==========================================
// CARGA Y GUARDADO
// ==========================================

async function cargarMatriz(idRol = null) {

    const datos = await apiRequest('/roles/gestion');

    if (
        !Array.isArray(datos?.roles) ||
        !Array.isArray(datos?.permisos)
    ) {
        throw new Error('Respuesta de roles y permisos inválida.');
    }

    estado.roles = datos.roles;
    estado.permisos = datos.permisos;

    el('perm-rol').replaceChildren(
        ...datos.roles.map(
            rol => new Option(rol.rol, String(rol.id_rol))
        )
    );

    mostrarRol(idRol ?? datos.roles[0]?.id_rol);
}

// Mantener el menú propio al día si cambió el rol de la sesión.

async function actualizarSesionPropia() {

    try {

        const perfil = await apiRequest('/mi-perfil');

        saveSession(getToken(), {
            ...getUser(),
            permisos: perfil.permisos
        });

        renderSidebar('permisos');

    } catch (error) {

        console.warn(
            'No se pudo actualizar la sesión local.',
            error
        );
    }
}

async function guardar(evento) {

    evento.preventDefault();

    const rol = estado.rol;
    const total = cambiosPendientes().length;

    if (!rol || !total || estado.guardando) {
        return;
    }

    if (!window.confirm(
        `Se aplicarán ${total} cambios al rol ${rol.rol}. ` +
        'Afecta a todas sus cuentas. ¿Continuar?'
    )) {
        return;
    }

    estado.guardando = true;
    mostrarMensaje('');
    actualizarAcciones();

    try {

        const respuesta = await apiRequest(
            `/roles/${encodeURIComponent(rol.id_rol)}/permisos`,
            'PUT',
            {
                permisos: [...estado.seleccion],
                version: rol.version
            }
        );

        rol.permisos = respuesta.permisos;
        rol.version = respuesta.version;

        estado.guardando = false;

        mostrarRol(rol.id_rol);

        mostrarMensaje(`Permisos del rol ${rol.rol} actualizados.`);

        recargarHistorial();

        if (getUser()?.roles?.includes(rol.rol)) {
            await actualizarSesionPropia();
        }

    } catch (error) {

        estado.guardando = false;

        actualizarAcciones();

        mostrarMensaje(error.message, false);
    }
}

// ==========================================
// INICIALIZACIÓN
// ==========================================

async function iniciar() {

    if (!inicializarSesion({ permisos: ['roles:gestionar'] })) {
        return;
    }

    renderSidebar('permisos');

    el('perm-form').addEventListener('submit', guardar);

    el('perm-descartar').addEventListener('click', () => {
        mostrarMensaje('');
        mostrarRol(estado.rol.id_rol);
    });

    el('perm-rol').addEventListener('change', evento => {

        const destino = evento.target.value;

        if (
            cambiosPendientes().length &&
            !window.confirm('Hay cambios sin guardar. ¿Descartarlos?')
        ) {
            evento.target.value = String(estado.rol.id_rol);
            return;
        }

        mostrarMensaje('');
        mostrarRol(destino);
    });

    window.addEventListener('beforeunload', evento => {
        if (cambiosPendientes().length) {
            evento.preventDefault();
        }
    });

    try {

        await cargarMatriz();

    } catch (error) {

        el('perm-modulos').replaceChildren();

        mostrarMensaje(error.message, false);

        return;
    }

    // El historial es independiente: si falla, la matriz
    // sigue disponible.
    try {

        await montarHistorialPermisos(estado.roles);

    } catch (error) {

        console.warn('No se pudo mostrar el historial.', error);
    }
}

iniciar();
