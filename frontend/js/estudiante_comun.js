'use strict';

import { apiRequest, tieneRol } from './api.js';

export function el(id) {
    return document.getElementById(id);
}

export function mostrarMensaje(contenedor, texto, correcto = true) {
    if (!contenedor) return;
    const previo = contenedor.querySelector('.mensaje-api');
    if (previo) previo.remove();
    const p = document.createElement('p');
    p.className = correcto ? 'mensaje-api mensaje-ok' : 'mensaje-api mensaje-error';
    p.setAttribute('role', correcto ? 'status' : 'alert');
    p.textContent = texto;
    contenedor.prepend(p);
}

export function limpiarMensaje(contenedor) {
    if (!contenedor) return;
    const previo = contenedor.querySelector('.mensaje-api');
    if (previo) previo.remove();
}

export function formatearNumero(valor, decimales = 2) {
    const n = Number(valor);
    if (valor === null || valor === undefined || valor === '' || !Number.isFinite(n)) {
        return '—';
    }
    return n.toLocaleString('es-CL', {
        minimumFractionDigits: decimales,
        maximumFractionDigits: decimales
    });
}

export function formatearFecha(iso) {
    if (typeof iso !== 'string' || !/^\d{4}-\d{2}-\d{2}/.test(iso)) {
        return iso || '—';
    }
    const [anio, mes, dia] = iso.slice(0, 10).split('-');
    return `${dia}/${mes}/${anio}`;
}

export function textoPeriodo(fechaInicio, semestre) {
    const anio = typeof fechaInicio === 'string' && fechaInicio.length >= 4
        ? fechaInicio.slice(0, 4)
        : '';
    if (anio && semestre) return `${anio}-${semestre}`;
    if (anio) return anio;
    if (semestre) return `Semestre ${semestre}`;
    return '—';
}

export function cursoEstaActivo(curso) {
    return [true, 'true', 't', 1, '1'].includes(curso?.estado);
}

export function estadoInscripcion(insc) {
    const res = String(insc?.estado_inscripcion || insc?.resultado_academico || '').trim();
    if (res === 'Aprobado') return 'Aprobado';
    if (res === 'Reprobado') return 'Reprobado';
    if (res === 'Retirado' || insc?.fecha_retiro) return 'Retirado';
    return 'En curso';
}

export function crearBadgeEstado(estado) {
    const span = document.createElement('span');
    span.className = 'badge-estado';
    const e = String(estado || '').trim();
    if (e === 'Aprobado' || e === 'Activo' || e === 'Calificada') {
        span.classList.add('badge-aprobado');
    } else if (e === 'En curso' || e === 'Pendiente') {
        span.classList.add('badge-encurso');
    } else if (e === 'Disponible') {
        span.classList.add('badge-disponible');
    } else if (e === 'Reprobado' || e === 'Riesgo alto' || e === 'Inactivo') {
        span.classList.add('badge-riesgo');
    } else if (e === 'Retirado' || e === 'Atención') {
        span.classList.add('badge-alerta');
    } else {
        span.classList.add('badge-bloqueado');
    }
    span.textContent = e || '—';
    return span;
}

export function crearCelda(texto, clase = '') {
    const td = document.createElement('td');
    if (clase) td.className = clase;
    td.textContent = texto ?? '—';
    return td;
}

export async function verificarEstadoBD() {
    const nodo = document.getElementById('estado-bd-sidebar');
    if (!nodo) return;
    try {
        const res = await apiRequest('/estado');
        nodo.textContent = res?.base_de_datos === 'disponible' || res?.estado === 'ok' || res?.ok
            ? 'Conectado'
            : 'Conectado';
    } catch {
        nodo.textContent = 'Desconectado';
    }
}

export async function obtenerRutAutenticado() {
    const perfil = await apiRequest('/mi-perfil');
    const rut = perfil?.rut;
    if (!rut) {
        throw new Error('No fue posible identificar el RUT del estudiante autenticado.');
    }
    return { rut, perfil };
}

export async function cargarContextoEstudiante(rutObjetivo = '') {
    let rut = rutObjetivo;
    let perfil = null;
    if (!rut) {
        const info = await obtenerRutAutenticado();
        rut = info.rut;
        perfil = info.perfil;
    }

    const qRut = encodeURIComponent(rut);
    const esEst = tieneRol('Estudiante');

    const [fichaRes, inscRes, cursosRes, reporteRes] = await Promise.allSettled([
        apiRequest(`/estudiantes/${qRut}/ficha`),
        apiRequest(esEst ? '/inscripciones' : `/inscripciones?rut_estudiante=${qRut}`),
        apiRequest('/cursos'),
        esEst ? apiRequest('/reportes/mi-reporte') : Promise.resolve(null)
    ]);

    const ficha = fichaRes.status === 'fulfilled'
        ? (fichaRes.value?.estudiante || fichaRes.value)
        : null;
    const inscripciones = inscRes.status === 'fulfilled' && Array.isArray(inscRes.value)
        ? inscRes.value
        : [];
    const cursos = cursosRes.status === 'fulfilled' && Array.isArray(cursosRes.value)
        ? cursosRes.value
        : [];
    const reporte = reporteRes.status === 'fulfilled' ? reporteRes.value : null;

    let prerrequisitos = [];
    if (ficha?.id_malla) {
        try {
            const pr = await apiRequest(`/mallas/${encodeURIComponent(ficha.id_malla)}/prerrequisitos`);
            if (Array.isArray(pr)) prerrequisitos = pr;
        } catch {
            prerrequisitos = [];
        }
    }

    return { rut, perfil, ficha, inscripciones, cursos, reporte, prerrequisitos };
}

export function exportarCSV(nombreArchivo, encabezados, filas) {
    const escapar = v => {
        const s = String(v ?? '').replace(/"/g, '""');
        return `"${s}"`;
    };
    const lineas = [
        encabezados.map(escapar).join(';'),
        ...filas.map(f => f.map(escapar).join(';'))
    ];
    const bom = '\uFEFF';
    const blob = new Blob([bom + lineas.join('\r\n')], { type: 'text/csv;charset=utf-8;' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = nombreArchivo;
    document.body.appendChild(a);
    a.click();
    a.remove();
    URL.revokeObjectURL(url);
}
