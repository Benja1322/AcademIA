'use strict';

import {
    getToken,
    getUser,
    sesionActiva,
    tokenExpirado,
    cerrarSesion,
    redirigirLogin,
    tienePermiso,
    tieneRol
} from './api.js';

// ==========================================
// PROTECCIÓN DE INTERFACES
// ==========================================

export function protegerPagina({
    permisos = [],
    roles = [],
    permitirCambioContrasena = false
} = {}) {

    if (!sesionActiva()) {
        redirigirLogin(Boolean(getToken()));
        return false;
    }

    const usuario = getUser();

    if (
        usuario.debe_cambiar_contrasena &&
        !permitirCambioContrasena
    ) {
        window.location.replace('/roles.html');
        return false;
    }

    const permisosValidos = permisos.every(
        permiso => tienePermiso(permiso)
    );

    const rolesValidos =
        roles.length === 0 ||
        roles.some(rol => tieneRol(rol));

    if (!permisosValidos || !rolesValidos) {
        mostrarAccesoDenegado();
        return false;
    }

    return true;
}

// ==========================================
// ACCESO DENEGADO
// ==========================================

function mostrarAccesoDenegado() {

    const mostrar = () => {
        const contenido = document.createElement('main');

        contenido.className = 'main-content';

        const panel = document.createElement('section');

        panel.className = 'surface-panel';

        const titulo = document.createElement('h1');

        titulo.textContent = 'Acceso denegado';

        const mensaje = document.createElement('p');

        mensaje.textContent =
            'No tienes los permisos necesarios para acceder a esta sección.';

        const enlace = document.createElement('a');

        enlace.href = '/index.html';
        enlace.className = 'btn btn-primary';
        enlace.textContent = 'Volver al panel principal';

        const boton = document.createElement('button');

        boton.type = 'button';
        boton.className = 'btn btn-outline';
        boton.textContent = 'Cerrar sesión';

        boton.addEventListener(
            'click',
            cerrarSesion
        );

        panel.append(
            titulo,
            mensaje,
            enlace,
            boton
        );

        contenido.append(panel);

        document.body.replaceChildren(contenido);
    };

    if (document.readyState === 'loading') {
        document.addEventListener(
            'DOMContentLoaded',
            mostrar,
            { once: true }
        );
    } else {
        mostrar();
    }
}

// ==========================================
// INFORMACIÓN DEL USUARIO
// ==========================================

export function obtenerNombreUsuario() {

    const usuario = getUser();

    return usuario?.nombre_completo ||
        usuario?.nombre_usuario ||
        usuario?.nombres ||
        'Usuario';
}

export function obtenerTextoRoles() {

    const usuario = getUser();

    if (
        Array.isArray(usuario?.roles) &&
        usuario.roles.length
    ) {
        return usuario.roles.join(' / ');
    }

    return usuario?.rol || 'Usuario';
}

function obtenerIniciales(nombre) {

    return nombre
        .split(/[\s._-]+/)
        .filter(Boolean)
        .map(parte => parte.charAt(0))
        .slice(0, 2)
        .join('')
        .toUpperCase() || 'AC';
}

// ==========================================
// CABECERA DE SESIÓN
// ==========================================

export function actualizarCabeceraSesion() {

    if (!sesionActiva()) {
        return;
    }

    const nombre = obtenerNombreUsuario();
    const roles = obtenerTextoRoles();

    const cabecera =
        document.querySelector('.topbar-right');

    if (!cabecera) {
        return;
    }

    // Identificación del usuario.

    let indicador =
        document.getElementById('sesion-pill') ||
        cabecera.querySelector('.prototype-pill');

    if (!indicador) {
        indicador = document.createElement('span');

        indicador.className = 'prototype-pill';
        indicador.id = 'sesion-pill';

        cabecera.prepend(indicador);
    }

    indicador.textContent = `${nombre} · ${roles}`;

    // Avatar.

    let avatar =
        document.getElementById('user-avatar') ||
        cabecera.querySelector('.user-avatar');

    if (!avatar) {
        avatar = document.createElement('span');

        avatar.className = 'user-avatar';
        avatar.id = 'user-avatar';

        cabecera.append(avatar);
    }

    avatar.textContent = obtenerIniciales(nombre);

    avatar.setAttribute(
        'aria-label',
        `Usuario ${nombre}`
    );

    avatar.title = nombre;

    // Botón de cierre de sesión.

    let boton =
        document.getElementById('btn-cerrar-sesion') ||
        document.getElementById('btn-cerrar-sesion-global');

    if (!boton) {
        boton = document.createElement('button');

        boton.id = 'btn-cerrar-sesion-global';
        boton.type = 'button';
        boton.className = 'btn btn-outline btn-sm';

        cabecera.insertBefore(boton, avatar);
    }

    boton.textContent = 'Cerrar sesión';
    boton.style.display = 'inline-flex';
    boton.onclick = cerrarSesion;
}

// ==========================================
// VISIBILIDAD SEGÚN PERMISOS
// ==========================================

export function aplicarPermisosInterfaz() {

    const elementos = document.querySelectorAll(
        '[data-permiso], [data-rol]'
    );

    elementos.forEach(elemento => {

        const permiso = elemento.dataset.permiso;
        const rol = elemento.dataset.rol;

        const permisoValido =
            !permiso || tienePermiso(permiso);

        const rolValido =
            !rol || tieneRol(rol);

        const autorizado =
            permisoValido && rolValido;

        elemento.hidden = !autorizado;

        if (!autorizado) {
            elemento.style.display = 'none';
        } else {
            elemento.style.removeProperty('display');
        }
    });
}

// ==========================================
// VIGILANCIA DE LA SESIÓN
// ==========================================

let temporizadorSesion = null;

export function vigilarSesion() {

    if (temporizadorSesion !== null) {
        return;
    }

    const verificar = () => {

        if (!getToken()) {
            redirigirLogin(false);
            return;
        }

        if (tokenExpirado() || !sesionActiva()) {
            redirigirLogin(true);
        }
    };

    // Verificar cada 15 segundos.

    temporizadorSesion = window.setInterval(
        verificar,
        15000
    );

    // Detectar cambios de sesión en otras pestañas.

    window.addEventListener('storage', evento => {

        if (
            evento.key === 'academia_jwt_token' ||
            evento.key === 'academia_jwt_user' ||
            evento.key === null
        ) {
            verificar();
        }
    });

    // Verificar al recuperar el foco.

    window.addEventListener('focus', verificar);

    // Verificar al regresar mediante el historial.

    window.addEventListener('pageshow', verificar);
}

// ==========================================
// INICIALIZACIÓN DE PÁGINAS PROTEGIDAS
// ==========================================

export function inicializarSesion(opciones = {}) {

    if (!protegerPagina(opciones)) {
        return false;
    }

    actualizarCabeceraSesion();

    aplicarPermisosInterfaz();

    vigilarSesion();

    return true;
}