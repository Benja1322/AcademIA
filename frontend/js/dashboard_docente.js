'use strict';

import { apiRequest, tieneRol } from './api.js';
import {
    crearBadgeEstado,
    crearCelda,
    formatearFecha,
    formatearNumero,
    mostrarMensaje
} from './estudiante_comun.js';

export async function cargarDashboardDocente(contenedor) {
    if (!contenedor || !tieneRol('Docente')) {
        return;
    }

    contenedor.hidden = false;
    contenedor.innerHTML = '';

    const panelCarga = document.createElement('section');
    panelCarga.className = 'surface-panel est-section-gap';
    panelCarga.innerHTML = '<p class="mini-note">Cargando tu dashboard docente, cursos asignados y alertas de riesgo desde el servidor...</p>';
    contenedor.append(panelCarga);

    try {
        const datos = await apiRequest('/portal-docente/dashboard');
        const doc = datos?.docente || {};
        const kpis = datos?.kpis || {};
        const cursosActivos = Array.isArray(datos?.cursos_activos) ? datos.cursos_activos : [];
        const alertas = Array.isArray(datos?.alertas_riesgo) ? datos.alertas_riesgo : [];
        const evPendientes = Array.isArray(datos?.evaluaciones_pendientes) ? datos.evaluaciones_pendientes : [];

        contenedor.replaceChildren();

        // 1. Panel principal de KPIs docentes
        const panelResumen = document.createElement('section');
        panelResumen.className = 'surface-panel est-section-gap';

        const headResumen = document.createElement('div');
        headResumen.className = 'panel-heading';

        const titleBlock = document.createElement('div');
        titleBlock.className = 'panel-title-block';

        const eyebrow = document.createElement('p');
        eyebrow.className = 'eyebrow';
        eyebrow.textContent = 'DASHBOARD DOCENTE';

        const h2 = document.createElement('h2');
        h2.textContent = doc.nombre_completo
            ? `Resumen de docencia · ${doc.nombre_completo}`
            : 'Resumen de docencia';

        const sub = document.createElement('p');
        sub.className = 'mini-note';
        sub.textContent = `Cursos asignados históricos: ${kpis.cursos_totales ?? 0} · Consolidado en tiempo real desde PostgreSQL.`;

        titleBlock.append(eyebrow, h2, sub);

        const acciones = document.createElement('div');
        acciones.className = 'acciones-inline';

        const btnInd = document.createElement('a');
        btnInd.className = 'btn btn-primary btn-sm';
        btnInd.href = '/pages/indicadores.html';
        btnInd.textContent = 'Indicadores y riesgo';

        const btnEval = document.createElement('a');
        btnEval.className = 'btn btn-outline btn-sm';
        btnEval.href = '/pages/evaluaciones.html';
        btnEval.textContent = 'Evaluaciones';

        const btnCal = document.createElement('a');
        btnCal.className = 'btn btn-outline btn-sm';
        btnCal.href = '/pages/calificaciones.html';
        btnCal.textContent = 'Calificaciones';

        const btnRep = document.createElement('a');
        btnRep.className = 'btn btn-outline btn-sm';
        btnRep.href = '/pages/reportes.html';
        btnRep.textContent = 'Reportes CSV';

        acciones.append(btnInd, btnEval, btnCal, btnRep);
        headResumen.append(titleBlock, acciones);

        const kpiGrid = document.createElement('div');
        kpiGrid.className = 'est-kpi-grid';
        const listaKpis = [
            ['Cursos activos', String(kpis.cursos_activos ?? cursosActivos.length)],
            ['Estudiantes en curso', String(kpis.estudiantes_en_curso ?? 0)],
            ['Promedio cursos activos', kpis.promedio_cursos_activos != null ? formatearNumero(kpis.promedio_cursos_activos) : '—'],
            ['Evaluaciones activas', String(kpis.evaluaciones_activas ?? 0)],
            ['Notas por calificar', String(kpis.notas_pendientes ?? 0)],
            ['Estudiantes en riesgo', String(kpis.estudiantes_en_riesgo ?? alertas.length)]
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

        panelResumen.append(headResumen, kpiGrid);

        if (Number(kpis.cursos_ponderacion_incompleta || 0) > 0) {
            const aviso = document.createElement('div');
            aviso.className = 'session-bar';
            aviso.style.marginBottom = '0';
            aviso.innerHTML = `<div><strong>Aviso de planificación:</strong> tienes <strong>${kpis.cursos_ponderacion_incompleta} curso(s) activo(s)</strong> cuya ponderación de evaluaciones aún no completa el 100 %.</div>`;
            const linkEv = document.createElement('a');
            linkEv.className = 'btn btn-outline btn-sm';
            linkEv.href = '/pages/evaluaciones.html';
            linkEv.textContent = 'Revisar evaluaciones →';
            aviso.append(linkEv);
            panelResumen.append(aviso);
        }

        contenedor.append(panelResumen);

        // 2. Panel de Estudiantes en Riesgo en cursos activos del docente
        const panelAlertas = document.createElement('section');
        panelAlertas.className = 'surface-panel est-section-gap';

        const headAlertas = document.createElement('div');
        headAlertas.className = 'panel-heading';
        headAlertas.innerHTML = `
            <div class="panel-title-block">
                <p class="eyebrow">IDENTIFICACIÓN TEMPRANA DE RIESGO</p>
                <h2>Estudiantes con alertas en tus cursos activos</h2>
                <p class="mini-note">Prioriza a quienes presentan promedio bajo 4,00, repitencia o falta de calificaciones registradas.</p>
            </div>
        `;
        const linkTodosInd = document.createElement('a');
        linkTodosInd.className = 'btn btn-outline btn-sm';
        linkTodosInd.href = '/pages/indicadores.html';
        linkTodosInd.textContent = 'Ver análisis completo →';
        headAlertas.append(linkTodosInd);
        panelAlertas.append(headAlertas);

        if (alertas.length === 0) {
            const ok = document.createElement('p');
            ok.className = 'mensaje-api';
            ok.textContent = 'No se registran estudiantes con alertas de riesgo en tus cursos activos.';
            panelAlertas.append(ok);
        } else {
            const list = document.createElement('div');
            list.className = 'est-alert-list';
            alertas.slice(0, 8).forEach(a => {
                const item = document.createElement('div');
                item.className = `est-alert-item ${a.severidad === 'alta' ? 'is-high' : 'is-medium'}`;

                const info = document.createElement('div');
                const title = document.createElement('strong');
                title.textContent = `${a.nombre_estudiante} (${a.rut_estudiante}) · ${a.id_asignatura} P${a.paralelo}`;

                const desc = document.createElement('p');
                const motivosTxt = Array.isArray(a.motivos) ? a.motivos.join(' · ') : '';
                const promTxt = a.promedio != null ? `Promedio: ${formatearNumero(a.promedio)}` : 'Sin notas';
                desc.textContent = `${a.nombre_asignatura} (${a.periodo}) · ${promTxt} · Evaluado: ${formatearNumero(a.ponderacion_evaluada, 0)} % · ${motivosTxt}`;

                info.append(title, desc);

                const right = document.createElement('div');
                right.className = 'acciones-inline';
                right.append(crearBadgeEstado(a.severidad === 'alta' ? 'Riesgo alto' : 'Atención'));

                const aFicha = document.createElement('a');
                aFicha.className = 'btn btn-outline btn-sm';
                aFicha.href = `/ficha.html?rut=${encodeURIComponent(a.rut_estudiante)}`;
                aFicha.textContent = 'Ficha';

                const aRec = document.createElement('a');
                aRec.className = 'btn btn-outline btn-sm';
                aRec.href = '/pages/recomendaciones.html';
                aRec.textContent = 'Recomendaciones';

                right.append(aFicha, aRec);
                item.append(info, right);
                list.append(item);
            });
            panelAlertas.append(list);

            if (alertas.length > 8) {
                const nota = document.createElement('p');
                nota.className = 'mini-note';
                nota.style.marginTop = '10px';
                nota.textContent = `Mostrando las 8 alertas prioritarias de un total de ${alertas.length}. Consulta el listado completo en Indicadores y riesgo.`;
                panelAlertas.append(nota);
            }
        }
        contenedor.append(panelAlertas);

        // 3. Tabla de Cursos Asignados Activos
        const panelCursos = document.createElement('section');
        panelCursos.className = 'surface-panel est-section-gap';
        const headCursos = document.createElement('div');
        headCursos.className = 'panel-heading';
        headCursos.innerHTML = `
            <div class="panel-title-block">
                <p class="eyebrow">CARGA ACADÉMICA ACTUAL</p>
                <h2>Mis cursos asignados activos</h2>
            </div>
        `;
        const linkCursos = document.createElement('a');
        linkCursos.className = 'btn btn-outline btn-sm';
        linkCursos.href = '/pages/cursos.html';
        linkCursos.textContent = 'Ver todos los cursos →';
        headCursos.append(linkCursos);
        panelCursos.append(headCursos);

        if (cursosActivos.length === 0) {
            const vacio = document.createElement('div');
            vacio.className = 'est-empty';
            vacio.textContent = 'Actualmente no tienes cursos activos asignados.';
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
                        <th>Paralelo</th>
                        <th>Período</th>
                        <th>En curso</th>
                        <th>Promedio</th>
                        <th>Bajo 4,0</th>
                        <th>Ponderación def.</th>
                        <th>Notas pend.</th>
                        <th>Accesos</th>
                    </tr>
                </thead>
            `;
            const tbody = document.createElement('tbody');
            cursosActivos.forEach(c => {
                const tr = document.createElement('tr');
                const tdRiesgo = document.createElement('td');
                if (Number(c.bajo_cuatro || 0) > 0) {
                    tdRiesgo.append(crearBadgeEstado('Riesgo alto'));
                    const sp = document.createElement('span');
                    sp.style.marginLeft = '6px';
                    sp.textContent = String(c.bajo_cuatro);
                    tdRiesgo.append(sp);
                } else {
                    tdRiesgo.textContent = '0';
                }

                const tdAcc = document.createElement('td');
                const acc = document.createElement('div');
                acc.className = 'acciones-inline';

                const aInd = document.createElement('a');
                aInd.className = 'btn btn-outline btn-sm';
                aInd.href = `/pages/indicadores.html?id_curso=${encodeURIComponent(c.id_curso)}`;
                aInd.textContent = 'Indicadores';

                const aEv = document.createElement('a');
                aEv.className = 'btn btn-outline btn-sm';
                aEv.href = '/pages/evaluaciones.html';
                aEv.textContent = 'Evaluaciones';

                const aCal = document.createElement('a');
                aCal.className = 'btn btn-outline btn-sm';
                aCal.href = '/pages/calificaciones.html';
                aCal.textContent = 'Calificaciones';

                acc.append(aInd, aEv, aCal);
                tdAcc.append(acc);

                tr.append(
                    crearCelda(`${c.id_asignatura} · ${c.nombre_asignatura}`),
                    crearCelda(`P${c.paralelo}`),
                    crearCelda(c.periodo || '—'),
                    crearCelda(String(c.en_curso ?? 0)),
                    crearCelda(c.promedio != null ? formatearNumero(c.promedio) : 'Sin notas'),
                    tdRiesgo,
                    crearCelda(`${formatearNumero(c.ponderacion_definida, 0)} % (${c.evaluaciones_definidas} ev.)`),
                    crearCelda(String(c.notas_pendientes ?? 0)),
                    tdAcc
                );
                tbody.append(tr);
            });
            table.append(tbody);
            wrap.append(table);
            panelCursos.append(wrap);
        }
        contenedor.append(panelCursos);

        // 4. Evaluaciones con calificaciones pendientes de registro
        const panelEv = document.createElement('section');
        panelEv.className = 'surface-panel est-section-gap';
        panelEv.innerHTML = `
            <div class="panel-heading">
                <div class="panel-title-block">
                    <p class="eyebrow">SEGUIMIENTO DE REGISTRO</p>
                    <h2>Evaluaciones con calificaciones pendientes</h2>
                </div>
                <a class="btn btn-outline btn-sm" href="/pages/calificaciones.html">Ir a calificaciones →</a>
            </div>
        `;

        if (evPendientes.length === 0) {
            const ok = document.createElement('p');
            ok.className = 'mensaje-api';
            ok.textContent = 'Todas las evaluaciones registradas en tus cursos activos tienen sus calificaciones al día.';
            panelEv.append(ok);
        } else {
            const wrap = document.createElement('div');
            wrap.className = 'est-table-wrap';
            const table = document.createElement('table');
            table.className = 'data-table';
            table.innerHTML = `
                <thead>
                    <tr>
                        <th>Curso</th>
                        <th>Evaluación</th>
                        <th>Tipo</th>
                        <th>Término</th>
                        <th>Ponderación</th>
                        <th>Avance registro</th>
                        <th>Pendientes</th>
                    </tr>
                </thead>
            `;
            const tbody = document.createElement('tbody');
            evPendientes.forEach(ev => {
                const tr = document.createElement('tr');
                tr.append(
                    crearCelda(`${ev.id_asignatura} P${ev.paralelo} · ${ev.nombre_asignatura}`),
                    crearCelda(ev.nombre),
                    crearCelda(ev.tipo_evaluacion),
                    crearCelda(formatearFecha(ev.fecha_fin)),
                    crearCelda(`${formatearNumero(ev.ponderacion, 0)} %`),
                    crearCelda(`${ev.calificadas} / ${ev.estudiantes_en_curso} (${formatearNumero(ev.avance_pct, 0)} %)`),
                    crearCelda(String(ev.pendientes))
                );
                tbody.append(tr);
            });
            table.append(tbody);
            wrap.append(table);
            panelEv.append(wrap);
        }
        contenedor.append(panelEv);
    } catch (error) {
        contenedor.replaceChildren();
        const errPanel = document.createElement('section');
        errPanel.className = 'surface-panel est-section-gap';
        mostrarMensaje(errPanel, `No fue posible cargar el dashboard docente: ${error.message}`, false);
        contenedor.append(errPanel);
    }
}
