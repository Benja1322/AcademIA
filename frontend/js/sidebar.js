'use strict';

import {
    sesionActiva,
    tienePermiso,
    tieneRol,
    getUser,
    getToken,
    redirigirLogin
} from './api.js';


// ==========================================
// CONFIGURACIÓN DEL MENÚ LATERAL
// ==========================================

const GRUPOS_MENU = [

    {
        titulo: 'GENERAL',

        elementos: [
            {
                id: 'index',
                nombre: 'Panel principal',
                ruta: '/index.html',
                icono: '⊞'
            },
            {
                id: 'dashboard-admin',
                nombre: 'Panel institucional',
                ruta: '/pages/dashboard-admin.html',
                icono: '▥',
                permiso: 'reportes:ver',
                roles: ['Administrador']
            },
            {
                id: 'dashboard-jefatura',
                nombre: 'Panel de mi carrera',
                ruta: '/pages/dashboard-jefatura.html',
                icono: '▥',
                permiso: 'reportes:ver',
                roles: ['Jefe de Carrera']
            },
            {
                id: 'perfil',
                nombre: 'Mi perfil',
                ruta: '/roles.html',
                icono: '◎',
                permiso: 'perfil:ver'
            }
        ]
    },

    {
        titulo: 'MI PORTAL ESTUDIANTIL',
        roles: ['Estudiante'],

        elementos: [
            {
                id: 'progreso',
                nombre: 'Progreso curricular',
                ruta: '/pages/progreso.html',
                icono: '◔',
                permiso: 'mallas:ver'
            },
            {
                id: 'mis-cursos',
                nombre: 'Cursos inscritos',
                ruta: '/pages/mis-cursos.html',
                icono: '◫',
                permiso: 'cursos:ver'
            },
            {
                id: 'mis-evaluaciones',
                nombre: 'Mis evaluaciones',
                ruta: '/pages/mis-evaluaciones.html',
                icono: '✎',
                permiso: 'evaluaciones:ver'
            },
            {
                id: 'mis-calificaciones',
                nombre: 'Mis calificaciones',
                ruta: '/pages/mis-calificaciones.html',
                icono: '★',
                permiso: 'calificaciones:ver'
            },
            {
                id: 'historial-academico',
                nombre: 'Historial académico',
                ruta: '/pages/historial.html',
                icono: '◷',
                permiso: 'inscripciones:ver'
            },
            {
                id: 'simulacion-duracion',
                nombre: 'Simulación de duración',
                ruta: '/pages/simulacion-duracion.html',
                icono: '⟐',
                permiso: 'trayectoria:ver'
            },
            {
                id: 'simulacion',
                nombre: 'Simular mi avance',
                ruta: '/pages/simulacion.html',
                icono: '◇',
                permiso: 'simulacion:ver'
            },
            {
                id: 'recomendaciones',
                nombre: 'Alertas y recomendaciones',
                ruta: '/pages/recomendaciones.html',
                icono: '✦',
                permiso: 'recomendaciones:generar'
            },
            {
                id: 'reportes',
                nombre: 'Mi reporte académico',
                ruta: '/pages/reportes.html',
                icono: '▤',
                permiso: 'reportes:ver'
            },
            {
                id: 'ficha',
                nombre: 'Mi ficha académica',
                ruta: '/ficha.html',
                icono: '▧',
                permiso: 'trayectoria:ver'
            }
        ]
    },

    {
        titulo: 'ESTUDIANTES',
        roles: ['Personal'],

        elementos: [
            {
                id: 'registrar',
                nombre: 'Registrar estudiante',
                ruta: '/registrar.html',
                permiso: 'estudiantes:crear'
            },
            {
                id: 'buscar',
                nombre: 'Buscar estudiantes',
                ruta: '/buscar.html',
                permiso: 'estudiantes:ver'
            },
            {
                id: 'modificar',
                nombre: 'Modificar estudiante',
                ruta: '/modificar.html',
                permiso: 'estudiantes:editar'
            },
            {
                id: 'estado',
                nombre: 'Estado del estudiante',
                ruta: '/estado.html',
                permiso: 'estudiantes:editar'
            },
            {
                id: 'historial-estudiante',
                nombre: 'Historial del estudiante',
                ruta: '/historial.html',
                permiso: 'estudiantes:ver'
            },
            {
                id: 'ficha',
                nombre: 'Ficha académica',
                ruta: '/ficha.html',
                permiso: 'trayectoria:ver'
            }
        ]
    },

    {
        titulo: 'ADMINISTRACIÓN',
        roles: ['Personal'],

        elementos: [
            {
                id: 'funcionarios',
                nombre: 'Funcionarios',
                ruta: '/funcionarios.html',
                permiso: 'funcionarios:ver'
            },
            {
                id: 'usuarios',
                nombre: 'Usuarios',
                ruta: '/usuarios.html',
                permiso: 'usuarios:ver'
            },
            {
                id: 'permisos',
                nombre: 'Roles y permisos',
                ruta: '/pages/permisos.html',
                permiso: 'roles:gestionar'
            },
            {
                id: 'facultades',
                nombre: 'Facultades',
                ruta: '/facultades.html',
                permiso: 'facultades:gestionar'
            },
            {
                id: 'carreras',
                nombre: 'Carreras',
                ruta: '/carreras.html',
                permiso: 'carreras:gestionar'
            }
        ]
    },

    {
        titulo: 'ESTRUCTURA ACADÉMICA',
        roles: ['Personal'],

        elementos: [
            {
                id: 'asignaturas',
                nombre: 'Asignaturas',
                ruta: '/asignaturas.html',
                permiso: 'ramos:ver'
            },
            {
                id: 'creditos',
                nombre: 'Créditos',
                ruta: '/creditos.html',
                permiso: 'ramos:gestionar'
            },
            {
                id: 'planes',
                nombre: 'Mallas curriculares',
                ruta: '/planes.html',
                permiso: 'mallas:ver'
            },
            {
                id: 'asociar-asignaturas',
                nombre: 'Asociar asignaturas',
                ruta: '/asociar-asignaturas.html',
                permiso: 'mallas:gestionar'
            },
            {
                id: 'prerrequisitos',
                nombre: 'Prerrequisitos',
                ruta: '/prerrequisitos.html',
                permiso: 'mallas:gestionar'
            },
            {
                id: 'malla',
                nombre: 'Consultar malla',
                ruta: '/malla.html',
                permiso: 'mallas:ver'
            },
            {
                id: 'asociar-plan',
                nombre: 'Trayectoria académica',
                ruta: '/asociar-plan.html',
                permiso: 'trayectoria:gestionar'
            },
            {
                id: 'simulacion-duracion',
                nombre: 'Simulación de duración',
                ruta: '/pages/simulacion-duracion.html',
                permiso: 'trayectoria:ver',
                roles: ['Jefe de Carrera']
            }
        ]
    },

    {
        titulo: 'GESTIÓN OPERATIVA',
        roles: ['Personal'],

        elementos: [
            {
                id: 'periodos',
                nombre: 'Periodos académicos',
                ruta: '/pages/periodos.html',
                permiso: 'periodos:ver'
            },
            {
                id: 'cursos',
                nombre: 'Cursos',
                ruta: '/pages/cursos.html',
                permiso: 'cursos:ver'
            },
            {
                id: 'inscripciones',
                nombre: 'Inscripciones',
                ruta: '/pages/inscripciones.html',
                permiso: 'inscripciones:ver'
            }
        ]
    },

    {
        titulo: 'SEGUIMIENTO ACADÉMICO',
        roles: ['Personal'],

        elementos: [
            {
                id: 'evaluaciones',
                nombre: 'Evaluaciones',
                ruta: '/pages/evaluaciones.html',
                permiso: 'evaluaciones:ver'
            },
            {
                id: 'calificaciones',
                nombre: 'Calificaciones',
                ruta: '/pages/calificaciones.html',
                permiso: 'calificaciones:ver'
            },
            {
                id: 'indicadores',
                nombre: 'Indicadores y riesgo',
                ruta: '/pages/indicadores.html',
                permiso: 'reportes:ver',
                roles: ['Personal']
            },
            {
                id: 'predicciones',
                nombre: 'Predicciones IA',
                ruta: '/pages/predicciones.html',
                permiso: 'predicciones:ver',
                roles: ['Administrador']
            },
            {
                id: 'recomendaciones',
                nombre: 'Recomendaciones académicas',
                ruta: '/pages/recomendaciones.html',
                permiso: 'recomendaciones:ver',
                roles: ['Personal']
            },
            {
                id: 'simulacion',
                nombre: 'Simulación curricular',
                ruta: '/pages/simulacion.html',
                permiso: 'simulacion:ver',
                roles: ['Personal']
            },
            {
                id: 'reportes',
                nombre: 'Reportes académicos',
                ruta: '/pages/reportes.html',
                permiso: 'reportes:ver',
                roles: ['Personal']
            }
        ]
    }

];


// ==========================================
// VALIDACIÓN DE ROLES Y PERMISOS
// ==========================================

function cumpleRoles(roles = []) {

    if (roles.length === 0) {
        return true;
    }

    return roles.some(
        rol => tieneRol(rol)
    );
}

function elementoAutorizado(elemento) {

    if (
        elemento.permiso &&
        !tienePermiso(elemento.permiso)
    ) {
        return false;
    }

    if (!cumpleRoles(elemento.roles)) {
        return false;
    }

    return true;
}


// ==========================================
// IDENTIFICACIÓN DE LA PÁGINA ACTIVA
// ==========================================

function esPaginaActiva(elemento, paginaActiva) {

    const rutaActual =
        window.location.pathname;

    if (rutaActual === elemento.ruta) {
        return true;
    }

    if (
        elemento.id === 'index' &&
        rutaActual === '/'
    ) {
        return true;
    }

    return elemento.id === paginaActiva;
}


// ==========================================
// CREACIÓN DE ENLACES
// ==========================================

function crearEnlace(elemento, paginaActiva) {

    const enlace = document.createElement('a');

    enlace.className = 'nav-link';
    enlace.href = elemento.ruta;

    if (esPaginaActiva(elemento, paginaActiva)) {

        enlace.classList.add('is-active');

        enlace.setAttribute(
            'aria-current',
            'page'
        );
    }

    if (elemento.icono) {

        const icono = document.createElement('span');

        icono.className = 'nav-emoji';
        icono.textContent = elemento.icono;

        icono.setAttribute(
            'aria-hidden',
            'true'
        );

        enlace.append(icono);
    }

    const texto = document.createElement('span');

    texto.textContent = elemento.nombre;

    enlace.append(texto);

    return enlace;
}


// ==========================================
// CREACIÓN DE GRUPOS
// ==========================================

function crearGrupo(grupo, paginaActiva, primero) {

    if (!cumpleRoles(grupo.roles)) {
        return null;
    }

    const elementosPermitidos =
        grupo.elementos.filter(
            elementoAutorizado
        );

    if (elementosPermitidos.length === 0) {
        return null;
    }

    const fragmento =
        document.createDocumentFragment();

    const titulo = document.createElement('div');

    titulo.className = primero
        ? 'nav-group-label'
        : 'nav-group-label nav-group-sep';

    titulo.textContent = grupo.titulo;

    const navegacion = document.createElement('nav');

    navegacion.className = 'side-nav';

    navegacion.setAttribute(
        'aria-label',
        grupo.titulo
    );

    elementosPermitidos.forEach(elemento => {

        navegacion.append(
            crearEnlace(elemento, paginaActiva)
        );

    });

    fragmento.append(titulo, navegacion);

    return fragmento;
}


// ==========================================
// MENÚ PARA CAMBIO DE CONTRASEÑA
// ==========================================

function renderMenuRestringido(contenedor) {

    const grupo = {
        titulo: 'SEGURIDAD',

        elementos: [
            {
                id: 'perfil',
                nombre: 'Cambiar contraseña',
                ruta: '/roles.html',
                permiso: 'perfil:ver'
            }
        ]
    };

    const menu = crearGrupo(
        grupo,
        'perfil',
        true
    );

    if (menu) {
        contenedor.append(menu);
    }
}


// ==========================================
// GENERACIÓN DEL MENÚ LATERAL
// ==========================================

export function renderSidebar(paginaActiva = '') {

    if (!sesionActiva()) {

        redirigirLogin(Boolean(getToken()));

        return false;
    }

    const usuario = getUser();

    const rutaActual =
        window.location.pathname;

    if (
        usuario.debe_cambiar_contrasena &&
        rutaActual !== '/roles.html'
    ) {
        window.location.replace('/roles.html');

        return false;
    }

    const contenedor =
        document.getElementById('sidebar');

    if (!contenedor) {

        console.warn(
            'No se encontró el contenedor del menú lateral.'
        );

        return false;
    }

    contenedor.replaceChildren();

    if (usuario.debe_cambiar_contrasena) {

        renderMenuRestringido(contenedor);

        return true;
    }

    let primero = true;

    GRUPOS_MENU.forEach(grupo => {

        const elemento = crearGrupo(
            grupo,
            paginaActiva,
            primero
        );

        if (elemento) {

            contenedor.append(elemento);

            primero = false;
        }

    });

    return true;
}
