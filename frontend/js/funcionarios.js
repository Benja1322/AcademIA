
'use strict';

import {
    apiRequest,
    getUser,
    tienePermiso,
    cerrarSesion
} from './api.js';

import {
    inicializarSesion
} from './sesion.js';

import {
    renderSidebar
} from './sidebar.js';

// ==========================================
// CONFIGURACIÓN
// ==========================================

const ROLES = {
    'Estudiante': 1,
    'Docente': 2,
    'Jefe de Carrera': 3,
    'Administrador': 4
};

const DESCRIPCIONES_ROLES = {
    'Estudiante':
        'Consulta y seguimiento académico personal.',

    'Docente':
        'Gestión y seguimiento académico de sus cursos.',

    'Jefe de Carrera':
        'Gestión y supervisión de la carrera.',

    'Administrador':
        'Administración institucional y seguridad del sistema.'
};

let usuarioEditando = null;

// ==========================================
// FUNCIONES AUXILIARES
// ==========================================

function elemento(id) {
    return document.getElementById(id);
}

function nombreCompleto(usuario) {
    return [
        usuario.nombres,
        usuario.apellido_paterno,
        usuario.apellido_materno
    ].filter(Boolean).join(' ') || '—';
}

function apellidosUsuario(usuario) {
    return [
        usuario.apellido_paterno,
        usuario.apellido_materno
    ].filter(Boolean).join(' ');
}

function estaActivo(usuario) {
    return usuario.estado === true ||
        String(usuario.estado).toLowerCase() === 'activo';
}

function mostrarAviso(contenedor, mensaje, correcto = true) {

    if (!contenedor) return;

    contenedor.querySelector('.mensaje-api')?.remove();

    const aviso = document.createElement('p');

    aviso.className = correcto
        ? 'mensaje-api mensaje-ok'
        : 'mensaje-api mensaje-error';

    aviso.setAttribute('role', 'status');
    aviso.textContent = mensaje;

    contenedor.prepend(aviso);
}

function mensajeTabla(tbody, mensaje, columnas) {

    if (!tbody) return;

    const fila = document.createElement('tr');
    const celda = document.createElement('td');

    celda.colSpan = columnas;
    celda.textContent = mensaje;

    fila.append(celda);
    tbody.replaceChildren(fila);
}

function agregarCelda(fila, valor) {

    const celda = document.createElement('td');

    celda.textContent = valor ?? '—';

    fila.append(celda);

    return celda;
}

function crearEtiqueta(texto, clase) {

    const etiqueta = document.createElement('span');

    etiqueta.className = clase;
    etiqueta.textContent = texto;

    return etiqueta;
}

function crearBoton(texto, clase, accion) {

    const boton = document.createElement('button');

    boton.type = 'button';
    boton.className = clase;
    boton.textContent = texto;

    boton.addEventListener('click', accion);

    return boton;
}

function rutaUsuario(idUsuario) {

    const id = String(idUsuario);

    if (!/^[1-9]\d*$/.test(id)) {
        throw new Error('Identificador de usuario inválido.');
    }

    return `/usuarios/${id}`;
}

function asignarTexto(id, valor) {

    const destino = elemento(id);

    if (destino) {
        destino.textContent = valor ?? '—';
    }
}

// ==========================================
// MÓDULO DE FUNCIONARIOS
// ==========================================

async function cargarFuncionarios() {

    const tbody = elemento('tabla-funcionarios');

    if (!tbody) return;

    mensajeTabla(tbody, 'Cargando funcionarios...', 4);

    try {

        const funcionarios = await apiRequest('/funcionarios');

        if (!Array.isArray(funcionarios)) {
            throw new Error('Respuesta de funcionarios inválida.');
        }

        if (!funcionarios.length) {

            mensajeTabla(
                tbody,
                'No hay funcionarios registrados.',
                4
            );

            return;
        }

        tbody.replaceChildren();

        funcionarios.forEach(funcionario => {

            const fila = document.createElement('tr');

            agregarCelda(fila, funcionario.rut);
            agregarCelda(fila, nombreCompleto(funcionario));
            agregarCelda(fila, funcionario.correo_institucional);

            const activo = estaActivo(funcionario);
            const estado = agregarCelda(fila, '');

            estado.append(
                crearEtiqueta(
                    activo ? 'Activo' : 'Inactivo',
                    activo
                        ? 'badge-estado badge-activo'
                        : 'badge-estado badge-inactivo'
                )
            );

            tbody.append(fila);
        });

    } catch (error) {

        mensajeTabla(tbody, error.message, 4);
    }
}

function iniciarFuncionarios() {

    const formulario = elemento('form-funcionario');

    if (formulario) {

        formulario.addEventListener('submit', evento => {
            evento.preventDefault();
        });

        formulario.querySelectorAll(
            'input, select, button, textarea'
        ).forEach(control => {
            control.disabled = true;
        });

        mostrarAviso(
            formulario.closest('section'),
            'El registro de funcionarios se encuentra temporalmente deshabilitado.',
            false
        );
    }

    cargarFuncionarios();
}

// ==========================================
// RESUMEN ADMINISTRATIVO
// ==========================================

async function cargarResumenUsuarios() {

    if (!elemento('kpi-usuarios')) return;

    try {

        const resumen = await apiRequest('/admin/resumen');

        asignarTexto(
            'kpi-total',
            resumen.total_usuarios ?? resumen.total
        );

        asignarTexto(
            'kpi-activos',
            resumen.activos ?? resumen.usuarios_activos
        );

        asignarTexto(
            'kpi-inactivos',
            resumen.inactivos ?? resumen.usuarios_inactivos
        );

        asignarTexto(
            'kpi-roles',
            resumen.total_roles ??
            (
                Array.isArray(resumen.por_rol)
                    ? resumen.por_rol.length
                    : 4
            )
        );

    } catch (error) {

        mostrarAviso(
            elemento('kpi-usuarios'),
            error.message,
            false
        );
    }
}

// ==========================================
// LISTADO DE USUARIOS
// ==========================================

async function cargarUsuarios() {

    const tbody = elemento('tabla-usuarios');

    if (!tbody) return;

    mensajeTabla(tbody, 'Cargando usuarios...', 7);

    try {

        const usuarios = await apiRequest('/usuarios');

        if (!Array.isArray(usuarios)) {
            throw new Error('Respuesta de usuarios inválida.');
        }

        if (!usuarios.length) {

            mensajeTabla(
                tbody,
                'No hay usuarios registrados.',
                7
            );

            return;
        }

        tbody.replaceChildren();

        const usuarioActual = getUser();

        usuarios.forEach(usuario => {

            const fila = document.createElement('tr');

            const activo = estaActivo(usuario);

            const esCuentaActual =
                String(usuario.id_usuario) ===
                String(usuarioActual?.id_usuario);

            agregarCelda(fila, usuario.rut);
            agregarCelda(fila, usuario.nombre_usuario);
            agregarCelda(fila, nombreCompleto(usuario));
            agregarCelda(fila, usuario.correo_institucional);

            const celdaRol = agregarCelda(fila, '');

            celdaRol.append(
                crearEtiqueta(
                    usuario.rol || 'Sin rol',
                    'badge-rol'
                )
            );

            const celdaEstado = agregarCelda(fila, '');

            celdaEstado.append(
                crearEtiqueta(
                    activo ? 'Activo' : 'Inactivo',
                    activo
                        ? 'badge-estado badge-activo'
                        : 'badge-estado badge-inactivo'
                )
            );

            const acciones = agregarCelda(fila, '');

            acciones.className = 'acciones-inline';

            if (
                tienePermiso('usuarios:editar') &&
                !esCuentaActual
            ) {

                acciones.append(
                    crearBoton(
                        'Editar',
                        'btn btn-outline btn-sm',
                        () => prepararEdicion(usuario)
                    )
                );
            }

            if (
                tienePermiso('usuarios:cambiar_estado') &&
                !esCuentaActual
            ) {

                acciones.append(
                    crearBoton(
                        activo ? 'Inhabilitar' : 'Activar',
                        'btn btn-outline btn-sm',
                        () => cambiarEstadoUsuario(usuario)
                    )
                );
            }

            if (
                tienePermiso('usuarios:restablecer_contrasena') &&
                !esCuentaActual
            ) {

                acciones.append(
                    crearBoton(
                        'Clave',
                        'btn btn-outline btn-sm',
                        () => restablecerContrasena(usuario)
                    )
                );
            }

            if (
                tienePermiso('usuarios:eliminar') &&
                !esCuentaActual
            ) {

                acciones.append(
                    crearBoton(
                        'Eliminar',
                        'btn btn-danger-outline btn-sm',
                        () => eliminarUsuario(usuario)
                    )
                );
            }

            if (!acciones.children.length) {

                acciones.textContent = esCuentaActual
                    ? 'Cuenta actual'
                    : 'Sin acciones disponibles';
            }

            tbody.append(fila);
        });

    } catch (error) {

        mensajeTabla(tbody, error.message, 7);
    }
}

// ==========================================
// EDICIÓN DE USUARIOS
// ==========================================

function prepararEdicion(usuario) {

    const formulario = elemento('form-usuario');

    if (!formulario) return;

    const rol = ROLES[usuario.rol];

    if (!rol) {

        mostrarAviso(
            formulario.closest('section'),
            'No se reconoce el rol de esta cuenta.',
            false
        );

        return;
    }

    usuarioEditando = usuario;

    asignarTexto(
        'titulo-form-usuario',
        `Editar cuenta: ${usuario.nombre_usuario}`
    );

    asignarTexto(
        'btn-guardar-usuario',
        'Guardar cambios'
    );

    elemento('u-rut').value = usuario.rut || '';
    elemento('u-rut').disabled = true;

    elemento('u-nombres').value =
        usuario.nombres || '';

    elemento('u-apellidos').value =
        apellidosUsuario(usuario);

    elemento('u-correo').value =
        usuario.correo_institucional || '';

    elemento('u-rol').value = String(rol);

    // Los datos personales pertenecen al titular.
    // La edición de cuentas no debe modificarlos.

    elemento('u-nombres').readOnly = true;
    elemento('u-apellidos').readOnly = true;
    elemento('u-correo').readOnly = true;

    elemento('campo-u-pass').style.display = 'none';

    elemento('u-pass').value = '';
    elemento('u-pass').required = false;
    elemento('u-pass').disabled = true;

    elemento('btn-cancelar-edicion').style.display =
        'inline-flex';

    formulario.scrollIntoView({
        behavior: 'smooth'
    });
}

function cancelarEdicion() {

    const formulario = elemento('form-usuario');

    if (!formulario) return;

    usuarioEditando = null;

    formulario.reset();

    elemento('u-rut').disabled = false;

    elemento('u-nombres').readOnly = false;
    elemento('u-apellidos').readOnly = false;
    elemento('u-correo').readOnly = false;

    elemento('campo-u-pass').style.display = '';

    elemento('u-pass').disabled = false;
    elemento('u-pass').required = true;

    elemento('btn-cancelar-edicion').style.display =
        'none';

    asignarTexto(
        'titulo-form-usuario',
        'Crear nuevo usuario'
    );

    asignarTexto(
        'btn-guardar-usuario',
        'Crear usuario'
    );
}

// ==========================================
// CAMBIO DE ESTADO
// ==========================================

async function cambiarEstadoUsuario(usuario) {

    const seccion = elemento(
        'tabla-usuarios'
    )?.closest('section');

    const activo = estaActivo(usuario);

    const nuevoEstado = activo
        ? 'Inactivo'
        : 'Activo';

    let motivo = null;

    if (activo) {

        motivo = window.prompt(
            `Motivo para inhabilitar a ${usuario.nombre_usuario}:`
        );

        if (!motivo?.trim()) return;

        motivo = motivo.trim();

    } else {

        if (!window.confirm(
            `¿Activar la cuenta ${usuario.nombre_usuario}?`
        )) return;
    }

    try {

        const cuerpo = {
            estado: nuevoEstado
        };

        if (motivo) {
            cuerpo.motivo = motivo;
        }

        const respuesta = await apiRequest(
            `${rutaUsuario(usuario.id_usuario)}/estado`,
            'PATCH',
            cuerpo
        );

        mostrarAviso(
            seccion,
            respuesta.mensaje || 'Estado actualizado.'
        );

        await actualizarListado();

    } catch (error) {

        mostrarAviso(
            seccion,
            error.message,
            false
        );
    }
}

// ==========================================
// RESTABLECIMIENTO DE CONTRASEÑAS
// ==========================================

function solicitarContrasena(usuario) {

    return new Promise(resolve => {

        const dialogo = document.createElement('dialog');

        const formulario = document.createElement('form');

        formulario.className = 'form-grid';

        const titulo = document.createElement('h2');

        titulo.textContent =
            `Restablecer contraseña: ${usuario.nombre_usuario}`;

        const etiqueta = document.createElement('label');

        etiqueta.textContent = 'Nueva contraseña';

        const entrada = document.createElement('input');

        entrada.type = 'password';
        entrada.required = true;
        entrada.minLength = 12;
        entrada.autocomplete = 'new-password';

        etiqueta.append(entrada);

        const confirmar = document.createElement('button');

        confirmar.type = 'submit';
        confirmar.className = 'btn btn-primary';
        confirmar.textContent = 'Restablecer contraseña';

        const cancelar = crearBoton(
            'Cancelar',
            'btn btn-outline',
            () => dialogo.close()
        );

        let resultado = null;

        formulario.addEventListener('submit', evento => {

            evento.preventDefault();

            resultado = entrada.value;

            dialogo.close();
        });

        dialogo.addEventListener('close', () => {

            entrada.value = '';

            dialogo.remove();

            resolve(resultado);

        }, { once: true });

        formulario.append(
            titulo,
            etiqueta,
            confirmar,
            cancelar
        );

        dialogo.append(formulario);

        document.body.append(dialogo);

        dialogo.showModal();

        entrada.focus();
    });
}

async function restablecerContrasena(usuario) {

    const seccion = elemento(
        'tabla-usuarios'
    )?.closest('section');

    const contrasena = await solicitarContrasena(usuario);

    if (!contrasena) return;

    try {

        const respuesta = await apiRequest(
            `${rutaUsuario(usuario.id_usuario)}/contrasena`,
            'PATCH',
            {
                contrasena_provisional: contrasena
            }
        );

        mostrarAviso(
            seccion,
            respuesta.mensaje ||
            'Contraseña restablecida correctamente.'
        );

    } catch (error) {

        mostrarAviso(
            seccion,
            error.message,
            false
        );
    }
}

// ==========================================
// ELIMINACIÓN DE USUARIOS
// ==========================================

async function eliminarUsuario(usuario) {

    const seccion = elemento(
        'tabla-usuarios'
    )?.closest('section');

    const confirmado = window.confirm(
        `¿Eliminar permanentemente la cuenta ${usuario.nombre_usuario}?`
    );

    if (!confirmado) return;

    try {

        const respuesta = await apiRequest(
            rutaUsuario(usuario.id_usuario),
            'DELETE'
        );

        mostrarAviso(
            seccion,
            respuesta.mensaje ||
            'Cuenta eliminada correctamente.'
        );

        if (
            usuarioEditando?.id_usuario ===
            usuario.id_usuario
        ) {
            cancelarEdicion();
        }

        await actualizarListado();

    } catch (error) {

        mostrarAviso(
            seccion,
            error.message,
            false
        );
    }
}

// ==========================================
// CREACIÓN Y ACTUALIZACIÓN
// ==========================================

async function actualizarListado() {

    await Promise.all([
        cargarUsuarios(),
        cargarResumenUsuarios()
    ]);
}

function iniciarUsuarios() {

    const formulario = elemento('form-usuario');

    if (!formulario) return;

    const selector = elemento('u-rol');

    selector.replaceChildren();

    Object.entries(ROLES).forEach(([nombre, id]) => {

        if (
            nombre === 'Administrador' &&
            !tienePermiso('usuarios:asignar_admin')
        ) return;

        const opcion = document.createElement('option');

        opcion.value = String(id);
        opcion.textContent = nombre;

        selector.append(opcion);
    });

    elemento('btn-cancelar-edicion')
        .addEventListener('click', cancelarEdicion);

    formulario.addEventListener('submit', async evento => {

        evento.preventDefault();

        const seccion = formulario.closest('section');

        const boton = elemento('btn-guardar-usuario');

        const datos = Object.fromEntries(
            new FormData(formulario).entries()
        );

        const cuerpo = {
            id_rol: Number(datos.id_rol),
            nombres: datos.nombres.trim(),
            apellidos: datos.apellidos.trim(),
            correo_institucional:
                datos.correo_institucional.trim()
        };

        boton.disabled = true;

        try {

            let respuesta;

            if (usuarioEditando) {

                if (!tienePermiso('usuarios:editar')) {
                    throw new Error(
                        'No tienes permiso para editar usuarios.'
                    );
                }

                respuesta = await apiRequest(
                    rutaUsuario(usuarioEditando.id_usuario),
                    'PUT',
                    cuerpo
                );

            } else {

                if (!tienePermiso('usuarios:crear')) {
                    throw new Error(
                        'No tienes permiso para crear usuarios.'
                    );
                }

                respuesta = await apiRequest(
                    '/usuarios',
                    'POST',
                    {
                        ...cuerpo,
                        rut: datos.rut.trim(),
                        contrasena_provisional:
                            datos.contrasena_provisional
                    }
                );
            }

            const mensaje = respuesta.nombre_usuario
                ? `${respuesta.mensaje}. Nombre de usuario: ${respuesta.nombre_usuario}`
                : respuesta.mensaje ||
                  'Operación realizada correctamente.';

            cancelarEdicion();

            mostrarAviso(seccion, mensaje);

            await actualizarListado();

        } catch (error) {

            mostrarAviso(
                seccion,
                error.message,
                false
            );

        } finally {

            boton.disabled = false;
        }
    });

    actualizarListado();
}

// ==========================================
// PERFIL PERSONAL
// ==========================================

function agregarDatoPerfil(contenedor, etiqueta, valor) {

    const parrafo = document.createElement('p');

    const titulo = document.createElement('strong');

    titulo.textContent = `${etiqueta}: `;

    parrafo.append(
        titulo,
        document.createTextNode(
            String(valor ?? '—')
        )
    );

    contenedor.append(parrafo);
}

async function cargarPerfil() {

    const contenedor = elemento('mi-perfil-box');

    if (!contenedor) return;

    contenedor.textContent = 'Cargando perfil...';

    try {

        const perfil = await apiRequest('/mi-perfil');

        contenedor.replaceChildren();

        agregarDatoPerfil(
            contenedor,
            'ID de usuario',
            perfil.id_usuario
        );

        agregarDatoPerfil(
            contenedor,
            'Nombre de usuario',
            perfil.nombre_usuario
        );

        agregarDatoPerfil(
            contenedor,
            'RUT',
            perfil.rut
        );

        agregarDatoPerfil(
            contenedor,
            'Nombre completo',
            nombreCompleto(perfil)
        );

        agregarDatoPerfil(
            contenedor,
            'Correo institucional',
            perfil.correo_institucional
        );

        agregarDatoPerfil(
            contenedor,
            'Tipo de titular',
            perfil.tipo_titular
        );

        agregarDatoPerfil(
            contenedor,
            'Estado',
            estaActivo(perfil) ? 'Activo' : 'Inactivo'
        );

        agregarDatoPerfil(
            contenedor,
            'Roles',
            Array.isArray(perfil.roles)
                ? perfil.roles.join(', ')
                : '—'
        );

    } catch (error) {

        contenedor.replaceChildren();

        mostrarAviso(
            contenedor,
            error.message,
            false
        );
    }
}

// ==========================================
// CAMBIO DE CONTRASEÑA PERSONAL
// ==========================================

function iniciarCambioContrasena() {

    const formulario = elemento('form-mi-contrasena');

    if (!formulario) return;

    formulario.addEventListener('submit', async evento => {

        evento.preventDefault();

        const seccion = formulario.closest('section');

        const boton = formulario.querySelector(
            'button[type="submit"]'
        );

        const datos = Object.fromEntries(
            new FormData(formulario).entries()
        );

        if (
            datos.contrasena_actual ===
            datos.contrasena_nueva
        ) {

            mostrarAviso(
                seccion,
                'La nueva contraseña debe ser diferente de la actual.',
                false
            );

            return;
        }

        boton.disabled = true;

        try {

            await apiRequest(
                '/mi-perfil/contrasena',
                'POST',
                {
                    contrasena_actual:
                        datos.contrasena_actual,

                    contrasena_nueva:
                        datos.contrasena_nueva
                }
            );

            formulario.reset();

            window.alert(
                'Contraseña actualizada correctamente. Debes iniciar sesión nuevamente.'
            );

            cerrarSesion();

        } catch (error) {

            mostrarAviso(
                seccion,
                error.message,
                false
            );

        } finally {

            boton.disabled = false;
        }
    });
}

// ==========================================
// MATRIZ DE ROLES Y PERMISOS
// ==========================================

async function cargarRoles() {

    const tbody = elemento('tabla-roles');

    if (!tbody) return;

    // Solamente los usuarios autorizados pueden
    // consultar la matriz completa de permisos.

    if (!tienePermiso('roles:ver')) {

        const seccion = tbody.closest('section');

        if (seccion) {
            seccion.hidden = true;
            seccion.style.display = 'none';
        }

        return;
    }

    mensajeTabla(
        tbody,
        'Cargando roles y permisos...',
        4
    );

    try {

        // El backend devuelve un objeto que contiene
        // dos arreglos: roles y permisos.

        const respuesta = await apiRequest(
            '/roles/permisos'
        );

        if (
            !respuesta ||
            !Array.isArray(respuesta.roles) ||
            !Array.isArray(respuesta.permisos)
        ) {

            throw new Error(
                'Respuesta de roles y permisos inválida.'
            );
        }

        const roles = respuesta.roles;
        const permisos = respuesta.permisos;

        if (!roles.length) {

            mensajeTabla(
                tbody,
                'No hay roles disponibles.',
                4
            );

            return;
        }

        // Construir un catálogo para consultar
        // cada permiso mediante su clave.

        const catalogoPermisos = new Map();

        permisos.forEach(permiso => {

            if (permiso && permiso.clave) {

                catalogoPermisos.set(
                    permiso.clave,
                    permiso
                );
            }
        });

        tbody.replaceChildren();

        roles.forEach(rol => {

            const fila = document.createElement('tr');

            const nombreRol =
                rol.rol ||
                rol.nombre_rol ||
                rol.nombre ||
                'Sin nombre';

            const lista = Array.isArray(rol.permisos)
                ? rol.permisos
                : [];

            // ID del rol.

            agregarCelda(
                fila,
                rol.id_rol
            );

            // Nombre del rol.

            const celdaRol = agregarCelda(fila, '');

            celdaRol.append(
                crearEtiqueta(
                    nombreRol,
                    'badge-rol'
                )
            );

            // Descripción informativa del rol.

            agregarCelda(
                fila,
                rol.descripcion ||
                DESCRIPCIONES_ROLES[nombreRol] ||
                'Sin descripción'
            );

            // Cantidad y detalle de permisos.

            const celdaPermisos = agregarCelda(fila, '');

            if (!lista.length) {

                celdaPermisos.textContent = 'Sin permisos';

                tbody.append(fila);

                return;
            }

            const detalle = document.createElement('details');

            const resumen = document.createElement('summary');

            resumen.textContent =
                `${lista.length} permisos asignados`;

            detalle.append(resumen);

            // Agrupar permisos según su módulo.

            const grupos = new Map();

            lista.forEach(clave => {

                if (typeof clave !== 'string') return;

                const informacion =
                    catalogoPermisos.get(clave);

                const modulo =
                    informacion?.modulo ||
                    clave.split(':')[0];

                if (!grupos.has(modulo)) {
                    grupos.set(modulo, []);
                }

                grupos.get(modulo).push({
                    clave: clave,
                    descripcion:
                        informacion?.descripcion || clave
                });
            });

            // Construir el listado de permisos
            // utilizando elementos seguros del DOM.

            grupos.forEach((permisosModulo, modulo) => {

                const grupo = document.createElement('div');

                grupo.className = 'grupo-permisos';

                const titulo = document.createElement('h4');

                titulo.textContent =
                    modulo.charAt(0).toUpperCase() +
                    modulo.slice(1);

                grupo.append(titulo);

                const listado = document.createElement('ul');

                permisosModulo.forEach(permiso => {

                    const item = document.createElement('li');

                    const descripcion =
                        document.createElement('span');

                    descripcion.textContent =
                        permiso.descripcion;

                    const codigo =
                        document.createElement('code');

                    codigo.textContent =
                        permiso.clave;

                    item.append(
                        descripcion,
                        document.createTextNode(' — '),
                        codigo
                    );

                    listado.append(item);
                });

                grupo.append(listado);

                detalle.append(grupo);
            });

            celdaPermisos.append(detalle);

            tbody.append(fila);
        });

    } catch (error) {

        mensajeTabla(
            tbody,
            error.message,
            4
        );
    }
}

function iniciarRolesPerfil() {

    cargarPerfil();

    iniciarCambioContrasena();

    cargarRoles();
}

// ==========================================
// INICIALIZACIÓN GENERAL
// ==========================================

function iniciarPagina() {

    const pagina = window.location.pathname
        .split('/')
        .pop()
        .toLowerCase();

    const configuraciones = {

        'funcionarios.html': {
            permisos: ['funcionarios:ver']
        },

        'usuarios.html': {
            permisos: ['usuarios:ver']
        },

        'roles.html': {
            permisos: ['perfil:ver'],
            permitirCambioContrasena: true
        }
    };

    const configuracion = configuraciones[pagina];

    if (!configuracion) return;

    if (!inicializarSesion(configuracion)) {
        return;
    }

    renderSidebar(
        pagina.replace('.html', '')
    );

    switch (pagina) {

        case 'funcionarios.html':
            iniciarFuncionarios();
            break;

        case 'usuarios.html':
            iniciarUsuarios();
            break;

        case 'roles.html':
            iniciarRolesPerfil();
            break;
    }
}

if (document.readyState === 'loading') {

    document.addEventListener(
        'DOMContentLoaded',
        iniciarPagina,
        { once: true }
    );

} else {

    iniciarPagina();
}
