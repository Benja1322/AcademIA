'use strict';

const API_BASE = '/api';

const TOKEN_KEY = 'academia_jwt_token';
const USER_KEY = 'academia_jwt_user';

// ==========================================
// GESTIÓN DE SESIONES
// ==========================================

export function getToken() {
    return localStorage.getItem(TOKEN_KEY) || '';
}

export function getUser() {
    try {
        return JSON.parse(
            localStorage.getItem(USER_KEY) || 'null'
        );
    } catch {
        return null;
    }
}

export function saveSession(token, usuario) {
    if (typeof token !== 'string' || !token || !usuario) {
        throw new Error('La sesión recibida no es válida.');
    }

    localStorage.setItem(TOKEN_KEY, token);
    localStorage.setItem(
        USER_KEY,
        JSON.stringify(usuario)
    );
}

export function clearSession() {
    localStorage.removeItem(TOKEN_KEY);
    localStorage.removeItem(USER_KEY);

    // Eliminar la clave utilizada por la API anterior.
    localStorage.removeItem('token');
}

// ==========================================
// EXPIRACIÓN DEL JWT
// ==========================================

export function tokenExpirado(token = getToken()) {
    if (!token) {
        return true;
    }

    try {
        const partes = token.split('.');

        if (partes.length !== 3) {
            return true;
        }

        const base64 = partes[1]
            .replace(/-/g, '+')
            .replace(/_/g, '/');

        const contenido = JSON.parse(atob(base64));

        if (typeof contenido.exp !== 'number') {
            return true;
        }

        return Date.now() >= contenido.exp * 1000;

    } catch {
        return true;
    }
}

export function sesionActiva() {
    return Boolean(
        getToken() &&
        getUser() &&
        !tokenExpirado()
    );
}

// ==========================================
// REDIRECCIÓN Y CIERRE DE SESIÓN
// ==========================================

export function redirigirLogin(expirada = false) {
    clearSession();

    const destino = expirada
        ? '/login.html?expired=1'
        : '/login.html';

    window.location.replace(destino);
}

export function cerrarSesion() {
    redirigirLogin(false);
}

// ==========================================
// ROLES Y PERMISOS
// ==========================================

export function obtenerRoles() {
    const usuario = getUser();

    return Array.isArray(usuario?.roles)
        ? usuario.roles
        : [];
}

export function obtenerPermisos() {
    const usuario = getUser();

    return Array.isArray(usuario?.permisos)
        ? usuario.permisos
        : [];
}

// Rol virtual "Personal": Administrador, Docente o Jefe de Carrera.
// Cada accion sigue controlada por su permiso especifico.
export const ROLES_PERSONAL = [
    'Administrador',
    'Docente',
    'Jefe de Carrera'
];

export function tieneRol(rol) {
    if (rol === 'Personal') {
        return esPersonalAcademico();
    }

    return sesionActiva() &&
        obtenerRoles().includes(rol);
}

export function esPersonalAcademico() {
    return sesionActiva() &&
        obtenerRoles().some(
            rol => ROLES_PERSONAL.includes(rol)
        );
}

export function tienePermiso(permiso) {
    return sesionActiva() &&
        obtenerPermisos().includes(permiso);
}

export function esAdministrador() {
    return tieneRol('Administrador');
}

// ==========================================
// ERRORES DE LA API
// ==========================================

export class ApiError extends Error {
    constructor(mensaje, estado, datos = null) {
        super(mensaje);

        this.name = 'ApiError';
        this.estado = estado;
        this.datos = datos;
    }
}

function obtenerMensajeError(datos, estado) {
    if (
        Array.isArray(datos?.errores) &&
        datos.errores.length
    ) {
        return datos.errores
            .map(error => {
                const campo = error.campo
                    ? `${error.campo}: `
                    : '';

                return campo + (error.mensaje || '');
            })
            .join(' | ');
    }

    if (typeof datos?.detail === 'string') {
        return datos.detail;
    }

    if (typeof datos?.error === 'string') {
        return datos.error;
    }

    if (typeof datos?.mensaje === 'string') {
        return datos.mensaje;
    }

    return `Error HTTP ${estado}`;
}

// ==========================================
// SOLICITUDES HTTP
// ==========================================

export async function apiRequest(
    endpoint,
    method = 'GET',
    body = null
) {
    if (typeof endpoint !== 'string') {
        throw new Error('Endpoint no válido.');
    }

    let ruta = endpoint.startsWith('/')
        ? endpoint
        : '/' + endpoint;

    if (!ruta.startsWith('/api/')) {
        ruta = API_BASE + ruta;
    }

    const url = new URL(
        ruta,
        window.location.origin
    );

    if (
        url.origin !== window.location.origin ||
        !url.pathname.startsWith('/api/')
    ) {
        throw new Error('Ruta de API no permitida.');
    }

    method = method.toUpperCase();

    const esLogin = url.pathname === '/api/login';

    const esPublica =
        esLogin ||
        url.pathname === '/api/estado';

    const headers = {
        'Accept': 'application/json'
    };

    if (!esPublica) {
        if (!sesionActiva()) {
            redirigirLogin(Boolean(getToken()));

            throw new ApiError(
                'Debes iniciar sesión.',
                401
            );
        }

        headers.Authorization =
            `Bearer ${getToken()}`;
    }

    const opciones = {
        method,
        headers,
        cache: 'no-store'
    };

    if (
        body !== null &&
        method !== 'GET' &&
        method !== 'HEAD'
    ) {
        headers['Content-Type'] = 'application/json';
        opciones.body = JSON.stringify(body);
    }

    let respuesta;

    try {
        respuesta = await fetch(url, opciones);
    } catch {
        throw new ApiError(
            'No se pudo establecer conexión con el servidor.',
            0
        );
    }

    const datos = await respuesta
        .json()
        .catch(() => null);

    if (respuesta.status === 401 && !esPublica) {
        redirigirLogin(true);

        throw new ApiError(
            'La sesión expiró o no es válida.',
            401,
            datos
        );
    }

    if (!respuesta.ok) {
        throw new ApiError(
            obtenerMensajeError(
                datos,
                respuesta.status
            ),
            respuesta.status,
            datos
        );
    }

    return datos;
}

// ==========================================
// AUTENTICACIÓN
// ==========================================

export async function iniciarSesion(
    nombreUsuario,
    contrasena
) {
    const respuesta = await apiRequest(
        '/login',
        'POST',
        {
            nombre_usuario: nombreUsuario.trim(),
            contrasena
        }
    );

    if (
        !respuesta?.access_token ||
        !respuesta?.usuario
    ) {
        throw new Error(
            'Respuesta de autenticación incompleta.'
        );
    }

    if (tokenExpirado(respuesta.access_token)) {
        throw new Error(
            'El servidor entregó un token no válido o expirado.'
        );
    }

    const usuario = {
        ...respuesta.usuario,
        rol: respuesta.rol
    };

    saveSession(
        respuesta.access_token,
        usuario
    );

    return respuesta;
}