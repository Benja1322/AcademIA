'use strict';

import { apiRequest } from './api.js';
import { inicializarSesion } from './sesion.js';
import { renderSidebar } from './sidebar.js';
import {
    crearBadgeEstado,
    crearCelda,
    el,
    exportarCSV,
    formatearNumero,
    limpiarMensaje,
    mostrarMensaje,
    textoPeriodo,
    verificarEstadoBD
} from './estudiante_comun.js';

let ultimoPayload = null;
let periodosCargados = false;

function renderDistribucion(tramos) {
    const cont = el('ind-distribucion');
    cont.replaceChildren();

    const lista = Array.isArray(tramos) ? tramos : [];
    const total = lista.reduce((acc, t) => acc + Number(t.cantidad || 0), 0);

    el('ind-dist-resumen').textContent = total > 0
        ? `Total de ${total} inscripción(es) no retirada(s) analizadas.`
        : 'Sin inscripciones disponibles para construir distribución.';

    if (total === 0) {
        const vacio = document.createElement('div');
        vacio.className = 'est-empty';
        vacio.textContent = 'No existen datos de calificaciones para el filtro seleccionado.';
        cont.append(vacio);
        return;
    }

    lista.forEach(t => {
        const cant = Number(t.cantidad || 0);
        const pct = total > 0 ? Math.round((cant / total) * 100) : 0;

        const wrap = document.createElement('div');
        wrap.className = 'est-progress-wrap';

        const meta = document.createElement('div');
        meta.className = 'est-progress-meta';
        const left = document.createElement('span');
        left.textContent = `Tramo ${t.tramo}`;
        const right = document.createElement('span');
        right.textContent = `${cant} estudiante(s) (${pct} %)`;
        meta.append(left, right);

        const track = document.createElement('div');
        track.className = 'est-progress-track';
        const fill = document.createElement('div');
        fill.className = `est-progress-fill${t.tipo === 'riesgo' ? ' is-warn' : ''}`;
        fill.style.width = `${pct}%`;
        track.append(fill);

        wrap.append(meta, track);
        cont.append(wrap);
    });
}

function renderTablaCursos(cursos) {
    const tbody = el('ind-tabla-cursos');
    tbody.replaceChildren();

    const lista = Array.isArray(cursos) ? cursos : [];
    if (lista.length === 0) {
        const tr = document.createElement('tr');
        const td = document.createElement('td');
        td.colSpan = 12;
        td.textContent = 'No hay cursos disponibles para el filtro seleccionado.';
        tr.append(td);
        tbody.append(tr);
        return;
    }

    lista.forEach(c => {
        const tr = document.createElement('tr');
        const tdEst = document.createElement('td');
        tdEst.append(crearBadgeEstado(c.curso_activo ? 'Activo' : 'Inactivo'));

        const tdAcc = document.createElement('td');
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = 'btn btn-outline btn-sm';
        btn.textContent = 'Ver nómina';
        btn.addEventListener('click', () => {
            const selCurso = el('ind-curso');
            if (selCurso) {
                selCurso.value = String(c.id_curso);
                cargarIndicadores();
            }
        });
        tdAcc.append(btn);

        tr.append(
            crearCelda(`${c.id_asignatura} · ${c.nombre_asignatura}`),
            crearCelda(`P${c.paralelo}`),
            crearCelda(c.periodo || '—'),
            tdEst,
            crearCelda(String(c.inscritos ?? 0)),
            crearCelda(String(c.en_curso ?? 0)),
            crearCelda(c.tasa_aprobacion != null ? `${formatearNumero(c.tasa_aprobacion, 1)} %` : '—'),
            crearCelda(c.promedio != null ? formatearNumero(c.promedio) : 'Sin notas'),
            crearCelda(String(c.riesgo_alto ?? 0)),
            crearCelda(String(c.riesgo_preventivo ?? 0)),
            crearCelda(`${formatearNumero(c.ponderacion_definida, 0)} %`),
            tdAcc
        );
        tbody.append(tr);
    });
}

function obtenerAlertasFiltradas() {
    const lista = Array.isArray(ultimoPayload?.estudiantes_riesgo)
        ? ultimoPayload.estudiantes_riesgo
        : [];
    const sev = el('ind-severidad')?.value || '';
    const q = (el('ind-buscar-est')?.value || '').trim().toLowerCase();

    return lista.filter(a => {
        if (sev && a.severidad !== sev) return false;
        if (q) {
            const hay = `${a.rut_estudiante} ${a.nombre_estudiante} ${a.id_asignatura} ${a.nombre_asignatura}`.toLowerCase();
            if (!hay.includes(q)) return false;
        }
        return true;
    });
}

function renderTablaRiesgo() {
    const tbody = el('ind-tabla-riesgo');
    const visibles = obtenerAlertasFiltradas();
    tbody.replaceChildren();

    el('ind-alertas-resumen').textContent = visibles.length
        ? `${visibles.length} alerta(s) mostrada(s) con los filtros actuales.`
        : 'No se registran alertas de riesgo para los filtros seleccionados.';

    if (visibles.length === 0) {
        const tr = document.createElement('tr');
        const td = document.createElement('td');
        td.colSpan = 10;
        td.textContent = 'Sin alertas de riesgo para los filtros seleccionados.';
        tr.append(td);
        tbody.append(tr);
        return;
    }

    visibles.forEach(a => {
        const tr = document.createElement('tr');
        const tdSev = document.createElement('td');
        tdSev.append(crearBadgeEstado(a.severidad === 'alta' ? 'Riesgo alto' : 'Atención'));

        const tdAcc = document.createElement('td');
        const acc = document.createElement('div');
        acc.className = 'acciones-inline';

        const aFicha = document.createElement('a');
        aFicha.className = 'btn btn-outline btn-sm';
        aFicha.href = `/ficha.html?rut=${encodeURIComponent(a.rut_estudiante)}`;
        aFicha.textContent = 'Ficha';

        const aRec = document.createElement('a');
        aRec.className = 'btn btn-outline btn-sm';
        aRec.href = '/pages/recomendaciones.html';
        aRec.textContent = 'Recom.';

        acc.append(aFicha, aRec);
        tdAcc.append(acc);

        tr.append(
            crearCelda(a.nombre_estudiante),
            crearCelda(a.rut_estudiante, 'mono'),
            crearCelda(`${a.id_asignatura} P${a.paralelo} · ${a.nombre_asignatura}`),
            crearCelda(a.periodo || '—'),
            crearCelda(a.promedio != null ? formatearNumero(a.promedio) : 'Sin notas'),
            crearCelda(`${formatearNumero(a.ponderacion_evaluada, 0)} %`),
            crearCelda(String(a.intentos_previos ?? 0)),
            tdSev,
            crearCelda(Array.isArray(a.motivos) ? a.motivos.join(' · ') : '—'),
            tdAcc
        );
        tbody.append(tr);
    });
}

function renderNominaCurso(estudiantes, idCurso) {
    const panel = el('ind-panel-nomina');
    const tbody = el('ind-tabla-nomina');
    tbody.replaceChildren();

    if (!idCurso || !Array.isArray(estudiantes)) {
        panel.hidden = true;
        return;
    }

    panel.hidden = false;
    const cursoSel = (ultimoPayload?.cursos || []).find(c => String(c.id_curso) === String(idCurso));
    el('ind-nomina-titulo').textContent = cursoSel
        ? `Nómina de estudiantes · ${cursoSel.id_asignatura} ${cursoSel.nombre_asignatura} (P${cursoSel.paralelo} · ${cursoSel.periodo})`
        : `Nómina de estudiantes del curso #${idCurso}`;

    if (estudiantes.length === 0) {
        const tr = document.createElement('tr');
        const td = document.createElement('td');
        td.colSpan = 9;
        td.textContent = 'Este curso no tiene estudiantes inscritos.';
        tr.append(td);
        tbody.append(tr);
        return;
    }

    estudiantes.forEach(e => {
        const tr = document.createElement('tr');
        const tdEst = document.createElement('td');
        tdEst.append(crearBadgeEstado(e.estado_inscripcion));

        const tdAlerta = document.createElement('td');
        if (e.severidad_riesgo === 'alta') {
            tdAlerta.append(crearBadgeEstado('Riesgo alto'));
        } else if (e.severidad_riesgo === 'media') {
            tdAlerta.append(crearBadgeEstado('Atención'));
        } else {
            tdAlerta.textContent = 'Sin alerta';
        }

        const tdFicha = document.createElement('td');
        const aFicha = document.createElement('a');
        aFicha.className = 'btn btn-outline btn-sm';
        aFicha.href = `/ficha.html?rut=${encodeURIComponent(e.rut_estudiante)}`;
        aFicha.textContent = 'Ver ficha';
        tdFicha.append(aFicha);

        tr.append(
            crearCelda(e.nombre_estudiante),
            crearCelda(e.rut_estudiante, 'mono'),
            tdEst,
            crearCelda(e.promedio != null ? formatearNumero(e.promedio) : 'Sin notas'),
            crearCelda(`${formatearNumero(e.ponderacion_evaluada, 0)} %`),
            crearCelda(String(e.evaluaciones_calificadas ?? 0)),
            crearCelda(String(e.intentos_previos ?? 0)),
            tdAlerta,
            tdFicha
        );
        tbody.append(tr);
    });
}

function poblarSelectores(data, idCursoPrevio) {
    if (!periodosCargados && Array.isArray(data.periodos)) {
        const selPer = el('ind-periodo');
        selPer.replaceChildren(new Option('Todos los períodos', ''));
        data.periodos.forEach(p => {
            selPer.add(new Option(textoPeriodo(p.fecha_inicio, p.semestre), String(p.id_periodo)));
        });
        if (data.id_periodo != null) {
            selPer.value = String(data.id_periodo);
        }
        periodosCargados = true;
    }

    const selCurso = el('ind-curso');
    selCurso.replaceChildren(new Option('Todos los cursos', ''));
    (data.cursos_filtro || []).forEach(c => {
        const estadoTxt = c.curso_activo ? 'Activo' : 'Cerrado';
        selCurso.add(new Option(
            `${c.id_asignatura} - ${c.nombre_asignatura} | P${c.paralelo} (${c.periodo} · ${estadoTxt})`,
            String(c.id_curso)
        ));
    });

    if (idCursoPrevio && [...selCurso.options].some(o => o.value === String(idCursoPrevio))) {
        selCurso.value = String(idCursoPrevio);
    }
}

async function cargarIndicadores(idCursoInicial = '') {
    limpiarMensaje(el('ind-panel-filtros'));

    const idPeriodo = el('ind-periodo')?.value || '';
    const idCurso = idCursoInicial || el('ind-curso')?.value || '';

    const params = new URLSearchParams();
    if (idPeriodo) params.set('id_periodo', idPeriodo);
    if (idCurso) params.set('id_curso', idCurso);

    const qs = params.toString() ? `?${params.toString()}` : '';

    try {
        const data = await apiRequest(`/portal-docente/indicadores${qs}`);
        ultimoPayload = data;

        poblarSelectores(data, idCurso);

        const kpis = data.kpis || {};
        el('ind-alcance-titulo').textContent = data.alcance === 'docente'
            ? 'Indicadores de mis cursos asignados'
            : 'Indicadores académicos institucionales';
        el('ind-subtitulo').textContent = data.alcance === 'docente'
            ? 'Vista restringida automáticamente a los cursos que dictas.'
            : 'Vista consolidada de rendimiento y alertas tempranas por período y curso.';

        el('ind-kpi-cursos').textContent = String(kpis.cursos ?? 0);
        el('ind-kpi-promedio').textContent = kpis.promedio_general != null ? formatearNumero(kpis.promedio_general) : '—';
        el('ind-kpi-aprob').textContent = kpis.tasa_aprobacion != null ? `${formatearNumero(kpis.tasa_aprobacion, 1)} %` : '—';
        el('ind-kpi-encurso').textContent = String(kpis.en_curso ?? 0);
        el('ind-kpi-ralto').textContent = String(kpis.riesgo_alto ?? 0);
        el('ind-kpi-rprev').textContent = String(kpis.riesgo_preventivo ?? 0);

        renderDistribucion(data.distribucion_notas);
        renderTablaCursos(data.cursos);
        renderTablaRiesgo();
        renderNominaCurso(data.estudiantes_curso, data.id_curso);
    } catch (error) {
        mostrarMensaje(el('ind-panel-filtros'), `No fue posible cargar los indicadores: ${error.message}`, false);
    }
}

async function iniciar() {
    if (!inicializarSesion({ permisos: ['reportes:ver'], roles: ['Personal'] })) return;
    if (!renderSidebar('indicadores')) return;
    document.body.hidden = false;
    verificarEstadoBD();

    el('ind-periodo')?.addEventListener('change', () => {
        if (el('ind-curso')) el('ind-curso').value = '';
        cargarIndicadores();
    });
    el('ind-curso')?.addEventListener('change', () => cargarIndicadores());
    el('ind-actualizar')?.addEventListener('click', () => cargarIndicadores());
    el('ind-severidad')?.addEventListener('change', renderTablaRiesgo);
    el('ind-buscar-est')?.addEventListener('input', renderTablaRiesgo);

    el('ind-exportar-csv')?.addEventListener('click', () => {
        const alertas = obtenerAlertasFiltradas();
        exportarCSV(
            'indicadores_riesgo_academia.csv',
            ['Estudiante', 'RUT', 'Codigo', 'Asignatura', 'Paralelo', 'Periodo', 'Promedio', 'Ponderacion evaluada', 'Intentos previos', 'Severidad', 'Motivos'],
            alertas.map(a => [
                a.nombre_estudiante,
                a.rut_estudiante,
                a.id_asignatura,
                a.nombre_asignatura,
                a.paralelo,
                a.periodo,
                a.promedio != null ? formatearNumero(a.promedio) : '',
                `${formatearNumero(a.ponderacion_evaluada, 0)} %`,
                a.intentos_previos,
                a.severidad === 'alta' ? 'Riesgo alto' : 'Atencion preventiva',
                Array.isArray(a.motivos) ? a.motivos.join(' | ') : ''
            ])
        );
    });

    const cursoURL = new URLSearchParams(window.location.search).get('id_curso') || '';
    await cargarIndicadores(cursoURL);
}

document.addEventListener('DOMContentLoaded', iniciar);
