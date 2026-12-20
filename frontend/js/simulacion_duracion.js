'use strict';

import { apiRequest, tieneRol } from './api.js';
import { inicializarSesion } from './sesion.js';
import { renderSidebar } from './sidebar.js';
import {
    crearBadgeEstado,
    crearCelda,
    el,
    formatearNumero,
    limpiarMensaje,
    mostrarMensaje,
    verificarEstadoBD
} from './estudiante_comun.js';

let rutActual = '';
let seleccionReprobados = new Set();

function renderPlanDetalle(contenedor, plan) {
    contenedor.replaceChildren();
    if (!Array.isArray(plan) || plan.length === 0) {
        const ok = document.createElement('p');
        ok.className = 'mensaje-api';
        ok.textContent = 'Todas las asignaturas de la malla curricular ya se encuentran aprobadas.';
        contenedor.append(ok);
        return;
    }

    plan.forEach(sem => {
        const bloque = document.createElement('details');
        bloque.open = true;
        bloque.style.marginBottom = '10px';

        const sum = document.createElement('summary');
        sum.className = 'academic-summary';
        sum.textContent = `${sem.etiqueta} · ${(sem.ramos || []).length} ramos · ${sem.creditos} créditos`;
        bloque.append(sum);

        const wrap = document.createElement('div');
        wrap.className = 'est-table-wrap';
        const tbl = document.createElement('table');
        tbl.className = 'data-table';
        tbl.innerHTML = '<thead><tr><th>Código</th><th>Asignatura</th><th>Créd.</th><th>Simulación</th></tr></thead>';
        const tbody = document.createElement('tbody');

        (sem.ramos || []).forEach(r => {
            const tr = document.createElement('tr');
            const tdSt = document.createElement('td');
            const esAprob = r.estado_simulado === 'Aprobado';
            tdSt.append(crearBadgeEstado(esAprob ? 'Aprobado' : 'Reprobado'));
            tr.append(
                crearCelda(r.id_asignatura, 'mono'),
                crearCelda(r.nombre),
                crearCelda(String(r.creditos)),
                tdSt
            );
            tbody.append(tr);
        });

        tbl.append(tbody);
        wrap.append(tbl);
        bloque.append(wrap);
        contenedor.append(bloque);
    });
}

function renderCheckboxesEnCurso(ramosEnCurso, aplicados) {
    const bloque = el('sim-selector-reprobados');
    const cont = el('sim-checks-ramos');
    cont.replaceChildren();

    if (!Array.isArray(ramosEnCurso) || ramosEnCurso.length === 0) {
        bloque.hidden = true;
        return;
    }

    bloque.hidden = false;
    const aplicadosSet = new Set(Array.isArray(aplicados) ? aplicados : []);

    ramosEnCurso.forEach(r => {
        const cod = String(r.id_asignatura);
        const label = document.createElement('label');
        label.className = 'permiso-chip';
        label.style.cursor = 'pointer';
        label.style.display = 'inline-flex';
        label.style.alignItems = 'center';
        label.style.gap = '6px';

        const chk = document.createElement('input');
        chk.type = 'checkbox';
        chk.value = cod;
        chk.checked = seleccionReprobados.size > 0
            ? seleccionReprobados.has(cod)
            : aplicadosSet.has(cod);
        chk.addEventListener('change', () => {
            if (chk.checked) seleccionReprobados.add(cod);
            else seleccionReprobados.delete(cod);
        });

        const txt = document.createElement('span');
        const dep = Number(r.ramos_dependientes || 0);
        txt.textContent = `${cod} · ${r.nombre}${dep > 0 ? ` (bloquea ${dep})` : ''}`;

        label.append(chk, txt);
        cont.append(label);
    });
}

async function ejecutarSimulacion(usarCheckboxes = false) {
    limpiarMensaje(el('sim-panel-config'));

    const params = new URLSearchParams();
    if (!tieneRol('Estudiante') && rutActual) {
        params.set('rut', rutActual);
    }
    params.set('max_creditos', String(el('sim-max-cred')?.value || 30));
    params.set('max_ramos', String(el('sim-max-ramos')?.value || 6));
    params.set('reprobaciones_peor', String(el('sim-reprob-peor')?.value || 1));
    params.set('modo_en_curso', String(el('sim-en-curso-peor')?.value || 'riesgo'));

    if (usarCheckboxes && seleccionReprobados.size > 0) {
        params.set('reprobados', [...seleccionReprobados].join(','));
    }

    const btn = el('sim-btn-ejecutar');
    if (btn) {
        btn.disabled = true;
        btn.textContent = 'Calculando...';
    }

    try {
        const data = await apiRequest(`/simulacion/duracion?${params.toString()}`);

        const est = data.estudiante || {};
        const car = data.carrera || {};
        const sit = data.situacion_actual || {};
        const rng = data.rango_estimado || {};
        const esc = data.escenarios || {};
        const mejor = esc.mejor_caso || {};
        const mid = esc.escenario_simulado || {};
        const peor = esc.peor_caso || {};

        el('sim-titulo-estudiante').textContent = `${est.nombre_completo || est.rut} · ${car.nombre_carrera || 'Sin carrera'}`;
        el('sim-subtitulo').textContent = `Malla: ${car.nombre_malla || '—'} · Duración real: ${car.duracion_nominal_semestres} semestres (${formatearNumero(car.duracion_nominal_anios, 1)} años) · ${car.total_prerrequisitos || 0} prerrequisitos considerados`;

        renderCheckboxesEnCurso(sit.ramos_en_curso_detalle, mid.ramos_reprobados_aplicados);

        el('sim-kpi-nominal').textContent = `${car.duracion_nominal_semestres} sem.`;
        el('sim-kpi-rango').textContent = `${rng.minimo_semestres} a ${rng.maximo_semestres} sem.`;
        el('sim-kpi-avance').textContent = `${formatearNumero(sit.avance_porcentaje, 1)} %`;
        el('sim-kpi-aprob').textContent = `${sit.ramos_aprobados} / ${car.total_ramos_malla}`;
        el('sim-kpi-pend').textContent = `${sit.ramos_pendientes} ramos`;
        el('sim-kpi-brecha').textContent = `+${rng.brecha_semestres ?? 0} sem.`;

        // Mejor caso
        el('sim-best-total').textContent = `${mejor.duracion_proyectada_sobre_nominal} sem.`;
        el('sim-best-sem').textContent = String(mejor.semestres_restantes ?? '—');
        el('sim-best-egreso').textContent = mejor.egreso_estimado || '—';
        renderPlanDetalle(el('sim-best-detalle'), mejor.plan_semestral);

        // Escenario con reprobación específica
        const aplicados = Array.isArray(mid.ramos_reprobados_aplicados) ? mid.ramos_reprobados_aplicados : [];
        el('sim-mid-nota').textContent = aplicados.length
            ? `Simulando reprobación en: ${aplicados.join(', ')}.`
            : 'Sin ramos reprobados seleccionados (coincide con el mejor caso).';
        el('sim-mid-total').textContent = `${mid.duracion_proyectada_sobre_nominal} sem.`;
        el('sim-mid-extra').textContent = `+${mid.semestres_extra_vs_mejor ?? 0} sem.`;
        el('sim-mid-egreso').textContent = mid.egreso_estimado || '—';

        const contImp = el('sim-mid-impactados');
        contImp.replaceChildren();
        const imp = Array.isArray(mid.ramos_impactados) ? mid.ramos_impactados : [];
        if (imp.length > 0) {
            const p = document.createElement('p');
            p.className = 'mini-note';
            p.textContent = `Ramos futuros dependientes impactados (${imp.length}): ${imp.slice(0, 6).map(x => `${x.id_asignatura} (${x.nombre})`).join(', ')}${imp.length > 6 ? '...' : ''}`;
            contImp.append(p);
        }
        renderPlanDetalle(el('sim-mid-detalle'), mid.plan_semestral);

        // Peor caso
        el('sim-worst-total').textContent = `${peor.duracion_proyectada_sobre_nominal} sem.`;
        el('sim-worst-sem').textContent = String(peor.semestres_restantes ?? '—');
        el('sim-worst-egreso').textContent = peor.egreso_estimado || '—';
        renderPlanDetalle(el('sim-worst-detalle'), peor.plan_semestral);

        el('sim-resultados').hidden = false;
    } catch (error) {
        el('sim-resultados').hidden = true;
        mostrarMensaje(el('sim-panel-config'), `No fue posible ejecutar la simulación: ${error.message}`, false);
    } finally {
        if (btn) {
            btn.disabled = false;
            btn.textContent = 'Ejecutar simulación';
        }
    }
}

async function iniciar() {
    if (!inicializarSesion({ permisos: ['trayectoria:ver'], roles: ['Estudiante', 'Jefe de Carrera'] })) return;
    if (!renderSidebar('simulacion-duracion')) return;
    document.body.hidden = false;
    verificarEstadoBD();

    el('sim-form-parametros')?.addEventListener('submit', e => {
        e.preventDefault();
        ejecutarSimulacion(true);
    });

    if (tieneRol('Estudiante')) {
        await ejecutarSimulacion(false);
    } else {
        el('sim-panel-buscar').hidden = false;
        el('sim-titulo-estudiante').textContent = 'Ingresa el RUT de un estudiante para simular';
        el('sim-form-buscar')?.addEventListener('submit', async e => {
            e.preventDefault();
            rutActual = (el('sim-rut-input')?.value || '').trim();
            seleccionReprobados.clear();
            if (rutActual) {
                await ejecutarSimulacion(false);
            }
        });
    }
}

document.addEventListener('DOMContentLoaded', iniciar);
