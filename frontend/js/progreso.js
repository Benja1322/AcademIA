'use strict';

import { inicializarSesion } from './sesion.js';
import { renderSidebar } from './sidebar.js';
import {
    cargarContextoEstudiante,
    crearBadgeEstado,
    el,
    estadoInscripcion,
    mostrarMensaje,
    verificarEstadoBD
} from './estudiante_comun.js';

let ramosEvaluados = [];

function clasificarRamos(ramosMalla, prerrequisitos, inscripciones) {
    const aprobadosAsig = new Set();
    const enCursoAsig = new Set();

    inscripciones.forEach(i => {
        const st = estadoInscripcion(i);
        const cod = String(i.id_asignatura);
        if (st === 'Aprobado') aprobadosAsig.add(cod);
        else if (st === 'En curso') enCursoAsig.add(cod);
    });

    const porIdRamo = new Map(ramosMalla.map(r => [String(r.id_ramo), r]));
    const prereqPorRamo = new Map();
    prerrequisitos.forEach(p => {
        const dest = String(p.id_ramo);
        const req = String(p.id_ramo_requerido);
        if (!prereqPorRamo.has(dest)) prereqPorRamo.set(dest, []);
        prereqPorRamo.get(dest).push({
            idRamo: req,
            nombre: p.nombre_ramo_requerido || porIdRamo.get(req)?.nombre || `Ramo ${req}`,
            idAsignatura: porIdRamo.get(req)?.id_asignatura || ''
        });
    });

    return ramosMalla.map(r => {
        const idRamo = String(r.id_ramo);
        const idAsig = String(r.id_asignatura);
        const reqs = prereqPorRamo.get(idRamo) || [];
        const faltantes = reqs.filter(req => !aprobadosAsig.has(String(req.idAsignatura)));

        let estado = 'Disponible';
        if (aprobadosAsig.has(idAsig)) estado = 'Aprobado';
        else if (enCursoAsig.has(idAsig)) estado = 'En curso';
        else if (faltantes.length > 0) estado = 'Bloqueado';

        return {
            ...r,
            estadoAvance: estado,
            prerrequisitosFaltantes: faltantes.map(f => f.nombre)
        };
    });
}

function renderCuadricula() {
    const grid = el('prog-cuadricula');
    const q = (el('prog-filtro-texto')?.value || '').trim().toLowerCase();
    const filtroEst = el('prog-filtro-estado')?.value || '';

    const filtrados = ramosEvaluados.filter(r => {
        if (filtroEst && r.estadoAvance !== filtroEst) return false;
        if (q) {
            const hay = `${r.id_asignatura} ${r.nombre} ${r.tipo_ramo || ''}`.toLowerCase();
            if (!hay.includes(q)) return false;
        }
        return true;
    });

    grid.replaceChildren();

    if (filtrados.length === 0) {
        const vacio = document.createElement('div');
        vacio.className = 'est-empty';
        vacio.textContent = 'No hay asignaturas que coincidan con los filtros seleccionados.';
        grid.append(vacio);
        return;
    }

    const porSemestre = new Map();
    filtrados.forEach(r => {
        const sem = Number(r.numero_semestre || 0);
        if (!porSemestre.has(sem)) porSemestre.set(sem, []);
        porSemestre.get(sem).push(r);
    });

    [...porSemestre.entries()]
        .sort((a, b) => a[0] - b[0])
        .forEach(([sem, lista]) => {
            const col = document.createElement('article');
            col.className = 'semester';

            const h3 = document.createElement('h3');
            const credSem = lista.reduce((acc, r) => acc + Number(r.creditos || 0), 0);
            h3.textContent = `Semestre ${sem} · ${credSem} cr.`;
            col.append(h3);

            lista.forEach(r => {
                const card = document.createElement('div');
                const cls = r.estadoAvance === 'Aprobado' ? 'st-aprobado'
                    : r.estadoAvance === 'En curso' ? 'st-encurso'
                    : r.estadoAvance === 'Disponible' ? 'st-disponible'
                    : 'st-bloqueado';
                card.className = `est-malla-card ${cls}`;

                const head = document.createElement('div');
                head.className = 'est-malla-card-head';
                const strong = document.createElement('strong');
                strong.textContent = r.nombre;
                head.append(strong, crearBadgeEstado(r.estadoAvance));

                const meta = document.createElement('small');
                meta.textContent = `${r.id_asignatura} · ${r.creditos} créditos${r.tipo_ramo ? ' · ' + r.tipo_ramo : ''}`;

                card.append(head, meta);

                if (r.estadoAvance === 'Bloqueado' && r.prerrequisitosFaltantes.length) {
                    const req = document.createElement('small');
                    req.textContent = `Requiere: ${r.prerrequisitosFaltantes.join(', ')}`;
                    card.append(req);
                }

                col.append(card);
            });

            grid.append(col);
        });
}

async function iniciar() {
    if (!inicializarSesion({ permisos: ['mallas:ver', 'trayectoria:ver'], roles: ['Estudiante'] })) return;
    if (!renderSidebar('progreso')) return;
    document.body.hidden = false;
    verificarEstadoBD();

    el('prog-filtro-texto')?.addEventListener('input', renderCuadricula);
    el('prog-filtro-estado')?.addEventListener('change', renderCuadricula);

    try {
        const { ficha, inscripciones, prerrequisitos } = await cargarContextoEstudiante();
        const ramosMalla = Array.isArray(ficha?.ramos_malla) ? ficha.ramos_malla : [];

        el('prog-titulo-carrera').textContent = ficha?.nombre_carrera
            ? `${ficha.nombre_carrera} · ${ficha.nombre_malla || 'Malla vigente'}`
            : 'Sin malla curricular asociada';
        el('prog-subtitulo').textContent = ficha?.id_malla
            ? `Facultad: ${ficha.nombre_facultad || '—'} · Ingreso: ${ficha.fecha_ingreso || '—'} · Estado: ${ficha.estado_trayectoria || 'Activo'}`
            : 'Aún no registras una trayectoria académica activa con malla curricular.';

        ramosEvaluados = clasificarRamos(ramosMalla, prerrequisitos, inscripciones);

        const total = ramosEvaluados.length;
        const aprob = ramosEvaluados.filter(r => r.estadoAvance === 'Aprobado');
        const curso = ramosEvaluados.filter(r => r.estadoAvance === 'En curso');
        const disp = ramosEvaluados.filter(r => r.estadoAvance === 'Disponible');
        const bloq = ramosEvaluados.filter(r => r.estadoAvance === 'Bloqueado');

        const credTotal = ramosEvaluados.reduce((acc, r) => acc + Number(r.creditos || 0), 0);
        const credAprob = aprob.reduce((acc, r) => acc + Number(r.creditos || 0), 0);

        const pctRamos = total ? Math.round((aprob.length / total) * 100) : 0;
        const pctCred = credTotal ? Math.round((credAprob / credTotal) * 100) : 0;

        el('prog-kpi-pct').textContent = `${pctRamos} %`;
        el('prog-kpi-aprob').textContent = `${aprob.length} / ${total}`;
        el('prog-kpi-cred').textContent = `${credAprob} / ${credTotal}`;
        el('prog-kpi-curso').textContent = String(curso.length);
        el('prog-kpi-disp').textContent = String(disp.length);
        el('prog-kpi-bloq').textContent = String(bloq.length);

        el('prog-barra-label').textContent = `${aprob.length} de ${total} asignaturas (${pctRamos} %)`;
        el('prog-barra-fill').style.width = `${pctRamos}%`;
        el('prog-cred-label').textContent = `${credAprob} de ${credTotal} créditos (${pctCred} %)`;
        el('prog-cred-fill').style.width = `${pctCred}%`;

        renderCuadricula();
    } catch (error) {
        mostrarMensaje(el('prog-panel-resumen'), `No fue posible cargar el progreso curricular: ${error.message}`, false);
    }
}

document.addEventListener('DOMContentLoaded', iniciar);
