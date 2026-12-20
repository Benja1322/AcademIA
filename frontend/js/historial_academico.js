'use strict';

import { inicializarSesion } from './sesion.js';
import { renderSidebar } from './sidebar.js';
import {
    cargarContextoEstudiante,
    crearBadgeEstado,
    crearCelda,
    el,
    estadoInscripcion,
    exportarCSV,
    formatearFecha,
    formatearNumero,
    mostrarMensaje,
    textoPeriodo,
    verificarEstadoBD
} from './estudiante_comun.js';

let registros = [];

function obtenerFiltrados() {
    const q = (el('ha-filtro-texto')?.value || '').trim().toLowerCase();
    const per = el('ha-filtro-periodo')?.value || '';
    const est = el('ha-filtro-estado')?.value || '';

    return registros.filter(r => {
        if (per && r.periodo !== per) return false;
        if (est && r.estado !== est) return false;
        if (q) {
            const hay = `${r.codigo} ${r.asignatura} ${r.docente} ${r.periodo}`.toLowerCase();
            if (!hay.includes(q)) return false;
        }
        return true;
    });
}

function renderTabla() {
    const tbody = el('ha-tabla');
    const visibles = obtenerFiltrados();
    tbody.replaceChildren();

    if (visibles.length === 0) {
        const tr = document.createElement('tr');
        const td = document.createElement('td');
        td.colSpan = 9;
        td.textContent = 'No hay registros en el historial para los filtros seleccionados.';
        tr.append(td);
        tbody.append(tr);
        return;
    }

    visibles.forEach(r => {
        const tr = document.createElement('tr');
        const tdEst = document.createElement('td');
        tdEst.append(crearBadgeEstado(r.estado));
        tr.append(
            crearCelda(r.periodo),
            crearCelda(r.codigo, 'mono'),
            crearCelda(r.asignatura),
            crearCelda(String(r.creditos)),
            crearCelda(r.docente),
            crearCelda(String(r.intentosPrevios)),
            crearCelda(r.promedio != null ? formatearNumero(r.promedio) : '—'),
            tdEst,
            crearCelda(formatearFecha(r.fechaInscripcion))
        );
        tbody.append(tr);
    });
}

async function iniciar() {
    if (!inicializarSesion({ permisos: ['inscripciones:ver'], roles: ['Estudiante'] })) return;
    if (!renderSidebar('historial-academico')) return;
    document.body.hidden = false;
    verificarEstadoBD();

    el('ha-filtro-texto')?.addEventListener('input', renderTabla);
    el('ha-filtro-periodo')?.addEventListener('change', renderTabla);
    el('ha-filtro-estado')?.addEventListener('change', renderTabla);
    el('ha-exportar')?.addEventListener('click', () => {
        const visibles = obtenerFiltrados();
        exportarCSV(
            'historial_academico_academia.csv',
            ['Periodo', 'Codigo', 'Asignatura', 'Creditos', 'Docente', 'Intentos previos', 'Promedio', 'Resultado', 'Fecha inscripcion'],
            visibles.map(r => [
                r.periodo,
                r.codigo,
                r.asignatura,
                r.creditos,
                r.docente,
                r.intentosPrevios,
                r.promedio != null ? formatearNumero(r.promedio) : '',
                r.estado,
                r.fechaInscripcion
            ])
        );
    });

    try {
        const { ficha, inscripciones, cursos, reporte } = await cargarContextoEstudiante();
        const mapaCursos = new Map(cursos.map(c => [String(c.id_curso), c]));
        const mapaRep = new Map(
            (Array.isArray(reporte?.asignaturas) ? reporte.asignaturas : [])
                .map(a => [String(a.id_inscripcion), a])
        );

        if (ficha?.nombre_carrera) {
            el('ha-titulo').textContent = `${ficha.nombre_carrera} · ${ficha.nombre_malla || 'Historial completo'}`;
        }

        registros = inscripciones.map(i => {
            const c = mapaCursos.get(String(i.id_curso));
            const r = mapaRep.get(String(i.id_inscripcion));
            return {
                periodo: textoPeriodo(c?.fecha_inicio_periodo || r?.fecha_inicio_periodo, c?.semestre_periodo || r?.semestre),
                ordenPeriodo: c?.fecha_inicio_periodo || r?.fecha_inicio_periodo || i.fecha_inscripcion || '',
                codigo: i.id_asignatura || c?.id_asignatura || '—',
                asignatura: i.nombre_asignatura || c?.nombre_asignatura || r?.nombre_asignatura || '—',
                creditos: Number(r?.creditos ?? i.creditos_cursados ?? 0),
                docente: c?.nombre_docente || r?.nombre_docente || '—',
                intentosPrevios: Number(i.intentos_previos ?? r?.intentos_previos ?? 0),
                promedio: typeof r?.promedio === 'number' ? r.promedio : null,
                estado: estadoInscripcion(r || i),
                fechaInscripcion: i.fecha_inscripcion || ''
            };
        }).sort((a, b) => b.ordenPeriodo.localeCompare(a.ordenPeriodo));

        // Poblar períodos
        const selPer = el('ha-filtro-periodo');
        const periodos = [...new Set(registros.map(r => r.periodo).filter(p => p && p !== '—'))];
        periodos.forEach(p => selPer.add(new Option(p, p)));

        // KPIs
        const res = reporte?.resumen || {};
        const aprob = registros.filter(r => r.estado === 'Aprobado');
        const reprob = registros.filter(r => r.estado === 'Reprobado');
        const ret = registros.filter(r => r.estado === 'Retirado');
        const curso = registros.filter(r => r.estado === 'En curso');

        el('ha-kpi-prom').textContent = res.promedio_general != null ? formatearNumero(res.promedio_general) : '—';
        el('ha-kpi-cred').textContent = String(res.creditos_aprobados ?? aprob.reduce((acc, r) => acc + r.creditos, 0));
        el('ha-kpi-aprob').textContent = String(aprob.length);
        el('ha-kpi-reprob').textContent = String(reprob.length);
        el('ha-kpi-ret').textContent = String(ret.length);
        el('ha-kpi-curso').textContent = String(curso.length);

        renderTabla();
    } catch (error) {
        mostrarMensaje(el('ha-panel'), `No fue posible cargar el historial académico: ${error.message}`, false);
    }
}

document.addEventListener('DOMContentLoaded', iniciar);
