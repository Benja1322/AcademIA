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
    formatearFecha,
    formatearNumero,
    limpiarMensaje,
    mostrarMensaje,
    textoPeriodo,
    verificarEstadoBD
} from './estudiante_comun.js';

let evaluacionesActuales = [];
let notasPorEvaluacion = new Map();

function renderTabla() {
    const tbody = el('mev-tabla');
    const tipo = el('mev-filtro-tipo')?.value || '';

    const visibles = evaluacionesActuales.filter(e => !tipo || e.tipo_evaluacion === tipo);
    tbody.replaceChildren();

    if (visibles.length === 0) {
        const tr = document.createElement('tr');
        const td = document.createElement('td');
        td.colSpan = 7;
        td.textContent = 'No hay evaluaciones registradas para el curso seleccionado.';
        tr.append(td);
        tbody.append(tr);
        return;
    }

    visibles.forEach(ev => {
        const res = notasPorEvaluacion.get(String(ev.id_evaluacion));
        const tieneNota = res && res.calificacion !== null && res.calificacion !== undefined && res.calificacion !== '';
        const tr = document.createElement('tr');
        const tdEstado = document.createElement('td');
        tdEstado.append(crearBadgeEstado(tieneNota ? 'Calificada' : 'Pendiente'));

        tr.append(
            crearCelda(ev.nombre),
            crearCelda(ev.tipo_evaluacion),
            crearCelda(formatearFecha(ev.fecha_inicio)),
            crearCelda(formatearFecha(ev.fecha_fin)),
            crearCelda(`${formatearNumero(ev.ponderacion, 0)} %`),
            tdEstado,
            crearCelda(tieneNota ? formatearNumero(res.calificacion) : 'Pendiente')
        );
        tbody.append(tr);
    });
}

async function cargarEvaluacionesCurso(idCurso) {
    limpiarMensaje(el('mev-panel'));
    const linkNotas = el('mev-ir-notas');
    if (linkNotas) {
        linkNotas.href = idCurso
            ? `/pages/mis-calificaciones.html?id_curso=${encodeURIComponent(idCurso)}`
            : '/pages/mis-calificaciones.html';
    }

    if (!idCurso) {
        evaluacionesActuales = [];
        notasPorEvaluacion = new Map();
        renderTabla();
        return;
    }

    try {
        const [evs, cals] = await Promise.all([
            apiRequest(`/evaluaciones?id_curso=${encodeURIComponent(idCurso)}`),
            apiRequest(`/calificaciones?id_curso=${encodeURIComponent(idCurso)}`).catch(() => [])
        ]);

        evaluacionesActuales = Array.isArray(evs) ? evs : [];
        notasPorEvaluacion = new Map(
            (Array.isArray(cals) ? cals : []).map(c => [String(c.id_evaluacion), c])
        );

        // Poblar tipos
        const selTipo = el('mev-filtro-tipo');
        const tipos = [...new Set(evaluacionesActuales.map(e => e.tipo_evaluacion).filter(Boolean))];
        selTipo.replaceChildren(new Option('Todos los tipos', ''));
        tipos.forEach(t => selTipo.add(new Option(t, t)));

        const pondTotal = evaluacionesActuales.reduce((acc, e) => acc + Number(e.ponderacion || 0), 0);
        const calificadas = evaluacionesActuales.filter(e => {
            const r = notasPorEvaluacion.get(String(e.id_evaluacion));
            return r && r.calificacion !== null && r.calificacion !== undefined && r.calificacion !== '';
        }).length;

        el('mev-kpi-total').textContent = String(evaluacionesActuales.length);
        el('mev-kpi-pond').textContent = `${formatearNumero(pondTotal, 0)} %`;
        el('mev-kpi-calif').textContent = String(calificadas);
        el('mev-kpi-pend').textContent = String(Math.max(0, evaluacionesActuales.length - calificadas));
        el('mev-barra-label').textContent = `${formatearNumero(pondTotal, 0)} %`;
        el('mev-barra-fill').style.width = `${Math.min(100, Math.max(0, pondTotal))}%`;

        renderTabla();
    } catch (error) {
        mostrarMensaje(el('mev-panel'), `No fue posible cargar las evaluaciones: ${error.message}`, false);
    }
}

async function iniciar() {
    if (!inicializarSesion({ permisos: ['evaluaciones:ver', 'inscripciones:ver'], roles: ['Estudiante'] })) return;
    if (!renderSidebar('mis-evaluaciones')) return;
    document.body.hidden = false;
    verificarEstadoBD();

    el('mev-filtro-tipo')?.addEventListener('change', renderTabla);
    el('mev-curso')?.addEventListener('change', e => cargarEvaluacionesCurso(e.target.value));

    try {
        const { inscripciones, cursos } = await cargarContextoEstudiante();
        const mapaCursos = new Map(cursos.map(c => [String(c.id_curso), c]));
        const sel = el('mev-curso');
        sel.replaceChildren();

        if (inscripciones.length === 0) {
            sel.add(new Option('No tienes cursos inscritos', ''));
            sel.disabled = true;
            renderTabla();
            return;
        }

        // Priorizar cursos en curso primero
        const ordenadas = [...inscripciones].sort((a, b) => {
            const ea = estadoInscripcion(a) === 'En curso' ? 0 : 1;
            const eb = estadoInscripcion(b) === 'En curso' ? 0 : 1;
            return ea - eb;
        });

        ordenadas.forEach(i => {
            const c = mapaCursos.get(String(i.id_curso));
            const per = textoPeriodo(c?.fecha_inicio_periodo, c?.semestre_periodo);
            const st = estadoInscripcion(i);
            const label = `${i.id_asignatura} - ${i.nombre_asignatura} (${per} · ${st})`;
            sel.add(new Option(label, String(i.id_curso)));
        });

        const cursoURL = new URLSearchParams(window.location.search).get('id_curso');
        if (cursoURL && [...sel.options].some(o => o.value === cursoURL)) {
            sel.value = cursoURL;
        }
        await cargarEvaluacionesCurso(sel.value);
    } catch (error) {
        mostrarMensaje(el('mev-panel'), `No fue posible inicializar tus evaluaciones: ${error.message}`, false);
    }
}

document.addEventListener('DOMContentLoaded', iniciar);
