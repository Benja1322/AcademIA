'use strict';

import { apiRequest, tieneRol } from './api.js';
import {
    crearBadgeEstado,
    crearCelda,
    formatearNumero,
    mostrarMensaje
} from './estudiante_comun.js';

export async function cargarDashboardEstudiante(contenedor) {
    if (!contenedor || !tieneRol('Estudiante')) {
        return;
    }

    contenedor.hidden = false;
    contenedor.innerHTML = '';

    const panelCarga = document.createElement('section');
    panelCarga.className = 'surface-panel est-section-gap';
    panelCarga.innerHTML = '<p class="mini-note">Cargando tu dashboard personal y alertas desde el servidor...</p>';
    contenedor.append(panelCarga);

    try {
        const datos = await apiRequest('/portal-estudiante/dashboard');
        const est = datos?.estudiante || {};
        const kpis = datos?.kpis || {};
        const dur = datos?.resumen_duracion || null;
        const alertas = Array.isArray(datos?.alertas) ? datos.alertas : [];
        const cursos = Array.isArray(datos?.cursos_en_curso) ? datos.cursos_en_curso : [];

        contenedor.replaceChildren();

        // 1. Resumen KPI + Avance Curricular + Vista previa de duración
        const panelResumen = document.createElement('section');
        panelResumen.className = 'surface-panel est-section-gap';

        const headResumen = document.createElement('div');
        headResumen.className = 'panel-heading';

        const tituloBloque = document.createElement('div');
        tituloBloque.className = 'panel-title-block';

        const eyebrow = document.createElement('p');
        eyebrow.className = 'eyebrow';
        eyebrow.textContent = 'DASHBOARD PERSONAL';

        const h2 = document.createElement('h2');
        h2.textContent = est.nombre_carrera
            ? `Resumen académico · ${est.nombre_carrera}`
            : 'Resumen académico personal';

        const sub = document.createElement('p');
        sub.className = 'mini-note';
        sub.textContent = est.nombre_malla
            ? `Malla vigente: ${est.nombre_malla} · Duración real de carrera: ${est.duracion_nominal_semestres || '—'} semestres · Estado: ${est.estado_trayectoria || 'Activo'}`
            : 'Indicadores consolidados en tiempo real desde el backend C++ y PostgreSQL.';

        tituloBloque.append(eyebrow, h2, sub);

        const accionesHead = document.createElement('div');
        accionesHead.className = 'acciones-inline';
        const btnSim = document.createElement('a');
        btnSim.className = 'btn btn-primary btn-sm';
        btnSim.href = '/pages/simulacion-duracion.html';
        btnSim.textContent = 'Simular duración';
        const btnRep = document.createElement('a');
        btnRep.className = 'btn btn-outline btn-sm';
        btnRep.href = '/pages/reportes.html';
        btnRep.textContent = 'Ver mi reporte';
        accionesHead.append(btnSim, btnRep);

        headResumen.append(tituloBloque, accionesHead);

        const avancePct = Number(kpis.avance_ramos_pct ?? 0);
        const kpiGrid = document.createElement('div');
        kpiGrid.className = 'est-kpi-grid';
        const listaKpis = [
            ['Promedio general', kpis.promedio_general != null ? formatearNumero(kpis.promedio_general) : '—'],
            ['Avance curricular', `${formatearNumero(avancePct, 1)} %`],
            ['Créditos aprobados', `${kpis.creditos_aprobados ?? 0} / ${kpis.total_creditos_malla || '—'}`],
            ['Ramos aprobados', `${kpis.ramos_aprobados ?? 0} / ${kpis.total_ramos_malla || '—'}`],
            ['Cursos en curso', String(kpis.cursos_en_curso ?? cursos.length)],
            ['Alertas activas', String(kpis.alertas_activas ?? alertas.length)]
        ];
        listaKpis.forEach(([etiqueta, valor]) => {
            const card = document.createElement('div');
            card.className = 'kpi-card';
            const sm = document.createElement('small');
            sm.textContent = etiqueta;
            const st = document.createElement('strong');
            st.textContent = valor;
            card.append(sm, st);
            kpiGrid.append(card);
        });

        const progWrap = document.createElement('div');
        progWrap.className = 'est-progress-wrap';
        const progMeta = document.createElement('div');
        progMeta.className = 'est-progress-meta';
        const pmLeft = document.createElement('span');
        pmLeft.textContent = 'Progreso de malla curricular';
        const pmRight = document.createElement('span');
        pmRight.textContent = `${kpis.ramos_aprobados ?? 0} de ${kpis.total_ramos_malla ?? 0} asignaturas (${formatearNumero(avancePct, 1)} %)`;
        progMeta.append(pmLeft, pmRight);
        const track = document.createElement('div');
        track.className = 'est-progress-track';
        const fill = document.createElement('div');
        fill.className = 'est-progress-fill';
        fill.style.width = `${Math.min(100, Math.max(0, avancePct))}%`;
        track.append(fill);
        progWrap.append(progMeta, track);

        panelResumen.append(headResumen, kpiGrid, progWrap);

        if (dur) {
            const barraDur = document.createElement('div');
            barraDur.className = 'session-bar';
            barraDur.style.marginTop = '14px';
            barraDur.style.marginBottom = '0';

            const textoDur = document.createElement('div');
            textoDur.innerHTML = `<strong>Duración estimada de carrera:</strong> de <strong>${dur.duracion_estimada_min_semestres} semestres</strong> (duración real: ${dur.duracion_nominal_semestres} sem. · egreso ${dur.egreso_mejor}) hasta <strong>${dur.duracion_estimada_max_semestres} semestres</strong> en caso de reprobaciones críticas (egreso ${dur.egreso_peor}).`;

            const linkDur = document.createElement('a');
            linkDur.className = 'btn btn-outline btn-sm';
            linkDur.href = '/pages/simulacion-duracion.html';
            linkDur.textContent = 'Ver simulación →';

            barraDur.append(textoDur, linkDur);
            panelResumen.append(barraDur);
        }

        contenedor.append(panelResumen);

        // 2. Panel de Alertas Consolidadas (sin exponer ejecutor de IA)
        const panelAlertas = document.createElement('section');
        panelAlertas.className = 'surface-panel est-section-gap';

        const headAlertas = document.createElement('div');
        headAlertas.className = 'panel-heading';
        const titleAlertas = document.createElement('div');
        titleAlertas.className = 'panel-title-block';
        titleAlertas.innerHTML = `
            <p class="eyebrow">ALERTAS CONSOLIDADAS DE RIESGO</p>
            <h2>Indicadores preventivos de tus asignaturas</h2>
            <p class="mini-note">Alertas calculadas por el servidor según tus notas, intentos previos e impacto en prerrequisitos. El estudiante solo visualiza resultados y alertas (sin acceso directo al motor de IA).</p>
        `;
        const linkRec = document.createElement('a');
        linkRec.className = 'btn btn-outline btn-sm';
        linkRec.href = '/pages/recomendaciones.html';
        linkRec.textContent = 'Ver recomendaciones →';
        headAlertas.append(titleAlertas, linkRec);
        panelAlertas.append(headAlertas);

        if (alertas.length === 0) {
            const ok = document.createElement('p');
            ok.className = 'mensaje-api';
            ok.textContent = 'No registras alertas de riesgo académico en tus asignaturas en curso.';
            panelAlertas.append(ok);
        } else {
            const list = document.createElement('div');
            list.className = 'est-alert-list';
            alertas.forEach(a => {
                const item = document.createElement('div');
                item.className = `est-alert-item ${a.severidad === 'alta' ? 'is-high' : 'is-medium'}`;

                const info = document.createElement('div');
                const title = document.createElement('strong');
                title.textContent = `${a.id_asignatura} · ${a.nombre_asignatura}`;

                const desc = document.createElement('p');
                desc.textContent = Array.isArray(a.motivos) ? a.motivos.join(' · ') : '';

                const accTxt = document.createElement('p');
                accTxt.className = 'mini-note';
                accTxt.textContent = a.accion_sugerida || '';

                info.append(title, desc, accTxt);

                const right = document.createElement('div');
                right.className = 'acciones-inline';
                right.append(crearBadgeEstado(a.severidad === 'alta' ? 'Riesgo alto' : 'Atención'));
                if (Number(a.ramos_dependientes || 0) > 0) {
                    const chip = document.createElement('span');
                    chip.className = 'badge-rol';
                    chip.textContent = `Impacta ${a.ramos_dependientes} ramo(s)`;
                    right.append(chip);
                }
                if (a.id_curso) {
                    const verNotas = document.createElement('a');
                    verNotas.className = 'btn btn-outline btn-sm';
                    verNotas.href = `/pages/mis-calificaciones.html?id_curso=${encodeURIComponent(a.id_curso)}`;
                    verNotas.textContent = 'Ver notas';
                    right.append(verNotas);
                }

                item.append(info, right);
                list.append(item);
            });
            panelAlertas.append(list);
        }
        contenedor.append(panelAlertas);

        // 3. Tabla de cursos inscritos en curso
        const panelCursos = document.createElement('section');
        panelCursos.className = 'surface-panel est-section-gap';
        const headCursos = document.createElement('div');
        headCursos.className = 'panel-heading';
        headCursos.innerHTML = `
            <div class="panel-title-block">
                <p class="eyebrow">PERÍODO ACTUAL</p>
                <h2>Mis cursos inscritos en curso</h2>
            </div>
        `;
        const linkCursos = document.createElement('a');
        linkCursos.className = 'btn btn-outline btn-sm';
        linkCursos.href = '/pages/mis-cursos.html';
        linkCursos.textContent = 'Ver todos mis cursos →';
        headCursos.append(linkCursos);
        panelCursos.append(headCursos);

        if (cursos.length === 0) {
            const vacio = document.createElement('div');
            vacio.className = 'est-empty';
            vacio.textContent = 'Actualmente no tienes asignaturas en curso registradas.';
            panelCursos.append(vacio);
        } else {
            const wrap = document.createElement('div');
            wrap.className = 'est-table-wrap';
            const table = document.createElement('table');
            table.className = 'data-table';
            table.innerHTML = `
                <thead>
                    <tr>
                        <th>Asignatura</th>
                        <th>Período</th>
                        <th>Docente</th>
                        <th>Promedio parcial</th>
                        <th>Ponderación eval.</th>
                        <th>Estado alerta</th>
                        <th>Accesos</th>
                    </tr>
                </thead>
            `;
            const tbody = document.createElement('tbody');
            cursos.forEach(c => {
                const tr = document.createElement('tr');
                const tdAlerta = document.createElement('td');
                if (c.severidad_alerta === 'alta') {
                    tdAlerta.append(crearBadgeEstado('Riesgo alto'));
                } else if (c.severidad_alerta === 'media') {
                    tdAlerta.append(crearBadgeEstado('Atención'));
                } else {
                    tdAlerta.append(crearBadgeEstado('Activo'));
                }

                const tdAcc = document.createElement('td');
                const acc = document.createElement('div');
                acc.className = 'acciones-inline';
                const aEv = document.createElement('a');
                aEv.className = 'btn btn-outline btn-sm';
                aEv.href = `/pages/mis-evaluaciones.html?id_curso=${encodeURIComponent(c.id_curso)}`;
                aEv.textContent = 'Evaluaciones';
                const aCal = document.createElement('a');
                aCal.className = 'btn btn-outline btn-sm';
                aCal.href = `/pages/mis-calificaciones.html?id_curso=${encodeURIComponent(c.id_curso)}`;
                aCal.textContent = 'Calificaciones';
                acc.append(aEv, aCal);
                tdAcc.append(acc);

                tr.append(
                    crearCelda(`${c.id_asignatura} · ${c.nombre_asignatura}`),
                    crearCelda(c.periodo || '—'),
                    crearCelda(c.nombre_docente || '—'),
                    crearCelda(c.promedio != null ? formatearNumero(c.promedio) : 'Sin notas'),
                    crearCelda(`${formatearNumero(c.ponderacion_evaluada, 0)} %`),
                    tdAlerta,
                    tdAcc
                );
                tbody.append(tr);
            });
            table.append(tbody);
            wrap.append(table);
            panelCursos.append(wrap);
        }
        contenedor.append(panelCursos);
    } catch (error) {
        contenedor.replaceChildren();
        const errPanel = document.createElement('section');
        errPanel.className = 'surface-panel est-section-gap';
        mostrarMensaje(errPanel, `No fue posible cargar el dashboard personal: ${error.message}`, false);
        contenedor.append(errPanel);
    }
}
