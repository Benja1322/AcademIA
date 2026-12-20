'use strict';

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

let filasCursos = [];

function renderTabla() {
    const tbody = el('mc-tabla');
    const q = (el('mc-filtro-texto')?.value || '').trim().toLowerCase();
    const st = el('mc-filtro-estado')?.value || '';

    const visibles = filasCursos.filter(f => {
        if (st && f.estado !== st) return false;
        if (q) {
            const txt = `${f.codigo} ${f.asignatura} ${f.docente} ${f.periodo}`.toLowerCase();
            if (!txt.includes(q)) return false;
        }
        return true;
    });

    tbody.replaceChildren();

    if (visibles.length === 0) {
        const tr = document.createElement('tr');
        const td = document.createElement('td');
        td.colSpan = 9;
        td.textContent = 'No se encontraron cursos con los filtros actuales.';
        tr.append(td);
        tbody.append(tr);
        return;
    }

    visibles.forEach(f => {
        const tr = document.createElement('tr');
        const tdEst = document.createElement('td');
        tdEst.append(crearBadgeEstado(f.estado));

        const tdAcc = document.createElement('td');
        const acc = document.createElement('div');
        acc.className = 'acciones-inline';

        const aEv = document.createElement('a');
        aEv.className = 'btn btn-outline btn-sm';
        aEv.href = `/pages/mis-evaluaciones.html?id_curso=${encodeURIComponent(f.idCurso)}`;
        aEv.textContent = 'Evaluaciones';

        const aCal = document.createElement('a');
        aCal.className = 'btn btn-outline btn-sm';
        aCal.href = `/pages/mis-calificaciones.html?id_curso=${encodeURIComponent(f.idCurso)}`;
        aCal.textContent = 'Calificaciones';

        acc.append(aEv, aCal);
        tdAcc.append(acc);

        tr.append(
            crearCelda(f.codigo, 'mono'),
            crearCelda(f.asignatura),
            crearCelda(f.paralelo ? `P${f.paralelo}` : '—'),
            crearCelda(f.periodo),
            crearCelda(f.docente),
            tdEst,
            crearCelda(f.promedio != null ? formatearNumero(f.promedio) : 'Sin notas'),
            crearCelda(f.ponderacion != null ? `${formatearNumero(f.ponderacion, 0)} %` : '—'),
            tdAcc
        );
        tbody.append(tr);
    });
}

async function iniciar() {
    if (!inicializarSesion({ permisos: ['cursos:ver', 'inscripciones:ver'], roles: ['Estudiante'] })) return;
    if (!renderSidebar('mis-cursos')) return;
    document.body.hidden = false;
    verificarEstadoBD();

    el('mc-filtro-texto')?.addEventListener('input', renderTabla);
    el('mc-filtro-estado')?.addEventListener('change', renderTabla);

    try {
        const { inscripciones, cursos, reporte } = await cargarContextoEstudiante();
        const mapaCursos = new Map(cursos.map(c => [String(c.id_curso), c]));
        const mapaRep = new Map(
            (Array.isArray(reporte?.asignaturas) ? reporte.asignaturas : [])
                .map(a => [String(a.id_inscripcion), a])
        );

        filasCursos = inscripciones.map(i => {
            const c = mapaCursos.get(String(i.id_curso));
            const r = mapaRep.get(String(i.id_inscripcion));
            return {
                idInscripcion: String(i.id_inscripcion),
                idCurso: String(i.id_curso),
                codigo: i.id_asignatura || c?.id_asignatura || '—',
                asignatura: i.nombre_asignatura || c?.nombre_asignatura || r?.nombre_asignatura || '—',
                paralelo: c?.paralelo || r?.paralelo || '',
                periodo: textoPeriodo(c?.fecha_inicio_periodo || r?.fecha_inicio_periodo, c?.semestre_periodo || r?.semestre),
                docente: c?.nombre_docente || r?.nombre_docente || '—',
                estado: estadoInscripcion(r || i),
                creditos: Number(r?.creditos ?? i.creditos_cursados ?? 0),
                promedio: typeof r?.promedio === 'number' ? r.promedio : null,
                ponderacion: typeof r?.ponderacion_evaluada === 'number' ? r.ponderacion_evaluada : null
            };
        });

        const activos = filasCursos.filter(f => f.estado === 'En curso');
        const credActivos = activos.reduce((acc, f) => acc + f.creditos, 0);
        const bajoCuatro = activos.filter(f => f.promedio !== null && f.promedio < 4.0).length;

        el('mc-kpi-activos').textContent = String(activos.length);
        el('mc-kpi-creditos').textContent = String(credActivos);
        el('mc-kpi-total').textContent = String(filasCursos.length);
        el('mc-kpi-riesgo').textContent = String(bajoCuatro);

        renderTabla();
    } catch (error) {
        mostrarMensaje(el('mc-panel'), `No fue posible cargar tus cursos inscritos: ${error.message}`, false);
    }
}

document.addEventListener('DOMContentLoaded', iniciar);
