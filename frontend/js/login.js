'use strict';

import {
    iniciarSesion,
    sesionActiva,
    getToken,
    getUser,
    clearSession
} from './api.js';

// ==========================================
// MENSAJES DEL FORMULARIO
// ==========================================

function mostrarMensaje(mensaje, correcto = false) {
    const formulario = document.getElementById('form-login');

    if (!formulario) {
        return;
    }

    const contenedor =
        formulario.closest('section') || formulario;

    const mensajeAnterior =
        contenedor.querySelector('.mensaje-api');

    if (mensajeAnterior) {
        mensajeAnterior.remove();
    }

    const elemento = document.createElement('p');

    elemento.className = correcto
        ? 'mensaje-api mensaje-ok'
        : 'mensaje-api mensaje-error';

    elemento.setAttribute(
        'role',
        correcto ? 'status' : 'alert'
    );

    elemento.textContent = mensaje;

    contenedor.prepend(elemento);
}

// ==========================================
// REDIRECCIÓN DESPUÉS DEL LOGIN
// ==========================================

function redirigirUsuario() {
    const usuario = getUser();

    if (!usuario || !sesionActiva()) {
        clearSession();
        return;
    }

    if (usuario.debe_cambiar_contrasena) {
        window.location.replace('/roles.html');
        return;
    }

    window.location.replace('/index.html');
}

// ==========================================
// RECUPERACIÓN DE CONTRASEÑA
// ==========================================

function deshabilitarRecuperacion() {
    const formularios = [
        'form-recuperar',
        'form-restablecer'
    ];

    formularios.forEach(id => {
        const formulario = document.getElementById(id);

        if (!formulario) {
            return;
        }

        formulario.addEventListener('submit', evento => {
            evento.preventDefault();
        });

        formulario.querySelectorAll(
            'input, button, select, textarea'
        ).forEach(elemento => {
            elemento.disabled = true;
        });
    });

    const formulario =
        document.getElementById('form-recuperar');

    if (formulario) {
        const aviso = document.createElement('p');

        aviso.className = 'mini-note';

        aviso.textContent =
            'La recuperación de contraseña no está disponible actualmente. Contacta al administrador del sistema.';

        formulario.before(aviso);
    }
}

// ==========================================
// INICIALIZACIÓN DEL LOGIN
// ==========================================

function inicializarLogin() {
    const formulario =
        document.getElementById('form-login');

    const campoUsuario =
        document.getElementById('login-id');

    const campoContrasena =
        document.getElementById('login-pass');

    if (
        !formulario ||
        !campoUsuario ||
        !campoContrasena
    ) {
        console.error(
            'No se encontraron los elementos del formulario.'
        );

        return;
    }

    // Evitar iniciar sesión nuevamente si existe
    // una sesión local vigente.
    if (sesionActiva()) {
        redirigirUsuario();
        return;
    }

    const habiaToken = Boolean(getToken());

    clearSession();

    const parametros = new URLSearchParams(
        window.location.search
    );

    if (
        parametros.get('expired') === '1' ||
        habiaToken
    ) {
        mostrarMensaje(
            'Tu sesión expiró o no es válida. Inicia sesión nuevamente.'
        );
    } else if (parametros.has('next')) {
        mostrarMensaje(
            'Debes iniciar sesión para acceder al sistema.'
        );
    }

    deshabilitarRecuperacion();

    campoUsuario.setAttribute(
        'autocomplete',
        'username'
    );

    campoContrasena.setAttribute(
        'autocomplete',
        'current-password'
    );

    const boton = formulario.querySelector(
        'button[type="submit"]'
    );

    let procesando = false;

    formulario.addEventListener(
        'submit',
        async evento => {
            evento.preventDefault();

            if (procesando) {
                return;
            }

            const nombreUsuario =
                campoUsuario.value.trim();

            const contrasena =
                campoContrasena.value;

            if (!nombreUsuario || !contrasena) {
                mostrarMensaje(
                    'Debes ingresar tu usuario y contraseña.'
                );

                return;
            }

            procesando = true;

            const textoOriginal =
                boton?.textContent || 'Ingresar';

            if (boton) {
                boton.disabled = true;
                boton.textContent = 'Verificando...';
            }

            try {
                await iniciarSesion(
                    nombreUsuario,
                    contrasena
                );

                campoContrasena.value = '';

                mostrarMensaje(
                    'Inicio de sesión exitoso.',
                    true
                );

                redirigirUsuario();

            } catch (error) {
                clearSession();

                campoContrasena.value = '';

                mostrarMensaje(
                    error.message ||
                    'No fue posible iniciar sesión.'
                );

                campoContrasena.focus();

            } finally {
                procesando = false;

                if (boton) {
                    boton.disabled = false;
                    boton.textContent = textoOriginal;
                }
            }
        }
    );
}

// ==========================================
// EJECUCIÓN
// ==========================================

document.addEventListener(
    'DOMContentLoaded',
    inicializarLogin
);