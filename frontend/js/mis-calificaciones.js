'use strict';

import { apiRequest } from './api.js';
import { inicializarSesion } from './sesion.js';
import { renderSidebar } from './sidebar.js';
import {
    cargarContextoEstudiante,
    crearBadgeEstado,
    crearCelda,
    el,
    estadoInscripcion,
    formatearNumero,
    mostrarMensaje,
    textoPeriodo,
    verificarEstadoBD
} from './estudiante_comun.js';

let todasCalificaciones = [];
let mapaCursoNombre = new Map();

function clasificarNota(cal) {
    if (cal === null || cal === undefined || cal === '') return 'Pendiente';
    const n = Number(cal);
    if (!Number.isFinite(n)) return 'Pendiente';
    return n >= 4.0 ? 'Aprobado' : 'Reprobado';
}

function renderVista() {
    const tbody = el('mcal-tabla');
    const idCurso = el('mcal-curso')?.value || '';
    const resFiltro = el('mcal-resultado')?.value || '';

    const porCurso = todasCalificaciones.filter(r => !idCurso || String(r.id_curso) === idCurso);
    const visibles = porCurso.filter(r => !resFiltro || clasificarNota(r.calificacion) === resFiltro);

    // KPIs sobre el curso filtrado (o sobre todas si no hay filtro)
    let sumaPond = 0;
    let pesoTotal = 0;
    let aprob = 0;
    let reprob = 0;
    let pend = 0;

    porCurso.forEach(r => {
        const st = clasificarNota(r.calificacion);
        if (st === 'Pendiente') {
            pend++;
        } else {
            const nota = Number(r.calificacion);
            const pond = Number(r.ponderacion || 0);
            if (st === 'Aprobado') aprob++;
            else reprob++;
            if (pond > 0) {
                sumaPond += nota * pond;
                pesoTotal += pond;
            }
        }
    });

    el('mcal-kpi-prom').textContent = pesoTotal > 0 ? formatearNumero(sumaPond / pesoTotal) : '—';
    el('mcal-kpi-pond').textContent = idCurso ? `${formatearNumero(pesoTotal, 0)} %` : `${aprob + reprob} notas`;
    el('mcal-kpi-aprob').textContent = String(aprob);
    el('mcal-kpi-reprob').textContent = String(reprob);
    el('mcal-kpi-pend').textContent = String(pend);

    tbody.replaceChildren();

    if (visibles.length === 0) {
        const tr = document.createElement('tr');
        const td = document.createElement('td');
        td.colSpan = 7;
        td.textContent = 'No hay calificaciones registradas para los filtros seleccionados.';
        tr.append(td);
        tbody.append(tr);
        return;
    }

    visibles.forEach(r => {
        const st = clasificarNota(r.calificacion);
        const tr = document.createElement('tr');
        const tdRes = document.createElement('td');
        tdRes.append(crearBadgeEstado(st));

        tr.append(
            crearCelda(mapaCursoNombre.get(String(r.id_curso)) || `Curso #${r.id_curso}`),
            crearCelda(r.nombre_evaluacion || `Evaluación #${r.id_evaluacion}`),
            crearCelda(r.ponderacion != null ? `${formatearNumero(r.ponderacion, 0)} %` : '—'),
            crearCelda(st === 'Pendiente' ? 'Pendiente' : formatearNumero(r.calificacion)),
            crearCelda(r.dia_entrega != null ? `Día ${r.dia_entrega}` : '—'),
            crearCelda(r.calificacion_transferida ? 'Sí' : 'No'),
            tdRes
        );
        tbody.append(tr);
    });
}

async function iniciar() {
    if (!inicializarSesion({ permisos: ['calificaciones:ver', 'inscripciones:ver'], roles: ['Estudiante'] })) return;
    if (!renderSidebar('mis-calificaciones')) return;
    document.body.hidden = false;
    verificarEstadoBD();

    el('mcal-curso')?.addEventListener('change', renderVista);
    el('mcal-resultado')?.addEventListener('change', renderVista);

    try {
        const [{ inscripciones, cursos }, califs] = await Promise.all([
            cargarContextoEstudiante(),
            apiRequest('/calificaciones')
        ]);

        const mapaCursos = new Map(cursos.map(c => [String(c.id_curso), c]));
        const sel = el('mcal-curso');
        sel.replaceChildren(new Option('Todos mis cursos', ''));

        inscripciones.forEach(i => {
            const c = mapaCursos.get(String(i.id_curso));
            const per = textoPeriodo(c?.fecha_inicio_periodo, c?.semestre_periodo);
            const nombre = `${i.id_asignatura} - ${i.nombre_asignatura} (${per})`;
            mapaCursoNombre.set(String(i.id_curso), nombre);
            sel.add(new Option(`${nombre} · ${estadoInscripcion(i)}`, String(i.id_curso)));
        });

        todasCalificaciones = Array.isArray(califs) ? califs : [];

        const cursoURL = new URLSearchParams(window.location.search).get('id_curso');
        if (cursoURL && [...sel.options].some(o => o.value === cursoURL)) {
            sel.value = cursoURL;
        }
        renderVista();
    } catch (error) {
        mostrarMensaje(el('mcal-panel'), `No fue posible cargar tus calificaciones: ${error.message}`, false);
    }
}

document.addEventListener('DOMContentLoaded', iniciar);
