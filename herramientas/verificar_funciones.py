"""Verificacion de indicadores, permisos, historial y simulacion.

Para ejecutar con la base ya migrada (sql/academico_rbac.sql y
sql/academico_simulacion.sql) y el servidor iniciado.

No modifica la base de datos: solo inicia sesion, hace consultas GET y
pide proyecciones de simulacion, que no se guardan.
No requiere paquetes externos (Python 3.9 o superior).

Uso:
    python herramientas/verificar_funciones.py
    python herramientas/verificar_funciones.py --url http://127.0.0.1:8080

Credenciales (las mismas de regresion_api.py):
    ACADEMIA_REG_ADMINISTRADOR=usuario:contrasena
    ACADEMIA_REG_JEFE=usuario:contrasena
    ACADEMIA_REG_DOCENTE=usuario:contrasena
    ACADEMIA_REG_ESTUDIANTE=usuario:contrasena

Opcional: ACADEMIA_REG_RUT_SIMULACION=12345678-9 para simular a ese
estudiante como Administrador (por defecto, el estudiante de prueba).

Codigo de salida 0 si todo pasa, 1 si alguna comprobacion falla.
"""

import argparse
import json
import math
import os
import sys
import urllib.error
import urllib.request

ROLES = ("ADMINISTRADOR", "JEFE", "DOCENTE", "ESTUDIANTE")


class Verificador:

    def __init__(self, base):
        self.base = base.rstrip("/")
        self.pasan = 0
        self.fallan = 0

    # ----------------------------------------------
    # HTTP
    # ----------------------------------------------

    def pedir(self, metodo, ruta, token=None, cuerpo=None):
        datos = None if cuerpo is None else json.dumps(cuerpo).encode()
        cabeceras = {"Content-Type": "application/json"}
        if token:
            cabeceras["Authorization"] = "Bearer " + token
        solicitud = urllib.request.Request(
            self.base + ruta, data=datos, method=metodo, headers=cabeceras
        )
        try:
            with urllib.request.urlopen(solicitud, timeout=60) as respuesta:
                texto = respuesta.read()
                return respuesta.status, json.loads(texto) if texto else None
        except urllib.error.HTTPError as error:
            texto = error.read()
            try:
                return error.code, json.loads(texto)
            except ValueError:
                return error.code, None

    def iniciar_sesion(self, rol):
        credencial = os.environ.get("ACADEMIA_REG_" + rol, "")
        usuario, _, contrasena = credencial.partition(":")
        if not usuario or not contrasena:
            sys.exit(f"Falta ACADEMIA_REG_{rol}=usuario:contrasena")
        estado, datos = self.pedir(
            "POST", "/api/login", None,
            {"nombre_usuario": usuario, "contrasena": contrasena},
        )
        if estado != 200 or not datos or "access_token" not in datos:
            sys.exit(f"No fue posible iniciar sesion como {rol}: HTTP {estado}")
        return datos["access_token"]

    # ----------------------------------------------
    # RESULTADOS
    # ----------------------------------------------

    def comprobar(self, nombre, condicion, detalle=""):
        if condicion:
            self.pasan += 1
            print(f"  PASA   {nombre}")
        else:
            self.fallan += 1
            print(f"  FALLA  {nombre}" + (f"  ({str(detalle)[:240]})" if detalle else ""))

    def seccion(self, titulo):
        print(f"\n== {titulo}")


# ==================================================
# AYUDAS
# ==================================================

def numeros(valor):
    """Todos los numeros contenidos en una respuesta JSON."""
    if isinstance(valor, bool):
        return
    if isinstance(valor, (int, float)):
        yield valor
    elif isinstance(valor, dict):
        for interno in valor.values():
            yield from numeros(interno)
    elif isinstance(valor, list):
        for interno in valor:
            yield from numeros(interno)


def porcentajes_validos(filas):
    for fila in filas:
        tasa = fila.get("tasa_aprobacion")
        if tasa is not None and not 0 <= tasa <= 100:
            return False
    return True


# ==================================================
# COMPROBACIONES
# ==================================================

def indicadores(v, tokens):
    v.seccion("Indicadores")

    estado, admin = v.pedir("GET", "/api/indicadores/institucional", tokens["ADMINISTRADOR"])
    v.comprobar("Administrador: panel institucional 200", estado == 200, estado)
    if estado != 200:
        return
    v.comprobar("Administrador: alcance institucional", admin.get("alcance") == "institucional")
    v.comprobar("Sin NaN ni infinitos", all(math.isfinite(x) for x in numeros(admin)))
    v.comprobar(
        "Tasas de aprobacion entre 0 y 100 (o nulas)",
        porcentajes_validos([admin["rendimiento"]] + admin["por_carrera"] + admin["por_periodo"]),
    )
    v.comprobar("Criterio de 'sin malla' informado", bool(admin.get("criterios", {}).get("estudiantes_sin_malla")))
    v.comprobar(
        "Administrador no recibe el conteo extra del jefe",
        "estudiantes_sin_malla_institucion" not in admin["totales"],
    )

    estado, jefe = v.pedir("GET", "/api/indicadores/carrera", tokens["JEFE"])
    v.comprobar("Jefe: panel de carrera 200", estado == 200, estado)
    if estado == 200:
        v.comprobar("Jefe: alcance de carrera", jefe.get("alcance") == "carrera")
        v.comprobar(
            "Jefe: 'sin malla' acotado (no mayor que el institucional)",
            jefe["totales"]["estudiantes_sin_malla"] <= admin["totales"]["estudiantes_sin_malla"],
            (jefe["totales"], admin["totales"]),
        )
        extra = jefe["totales"].get("estudiantes_sin_malla_institucion")
        v.comprobar(
            "Jefe: pendientes de la institucion = 'sin malla' del Administrador (o no informado)",
            extra is None or extra == admin["totales"]["estudiantes_sin_malla"],
            (extra, admin["totales"]["estudiantes_sin_malla"]),
        )
        v.comprobar(
            "Jefe: solo sus carreras en la comparacion",
            len(jefe["por_carrera"]) <= len(admin["por_carrera"]),
        )
        v.comprobar("Jefe: sin NaN ni infinitos", all(math.isfinite(x) for x in numeros(jefe)))

    v.comprobar("Jefe: panel institucional 403",
                v.pedir("GET", "/api/indicadores/institucional", tokens["JEFE"])[0] == 403)
    v.comprobar("Estudiante: panel de carrera 403",
                v.pedir("GET", "/api/indicadores/carrera", tokens["ESTUDIANTE"])[0] == 403)
    v.comprobar("Docente: panel institucional 403",
                v.pedir("GET", "/api/indicadores/institucional", tokens["DOCENTE"])[0] == 403)


def permisos(v, tokens):
    v.seccion("Matriz de permisos")

    estado, matriz = v.pedir("GET", "/api/roles/gestion", tokens["ADMINISTRADOR"])
    v.comprobar("Administrador: matriz editable 200 (requiere academico_rbac.sql)", estado == 200, estado)
    if estado == 200:
        administrador = next((r for r in matriz["roles"] if r["rol"] == "Administrador"), {})
        v.comprobar("Administrador conserva roles:gestionar",
                    "roles:gestionar" in administrador.get("permisos", []))
        v.comprobar("Cada rol trae su version", all(r.get("version") for r in matriz["roles"]))
        v.comprobar("simulacion:ver registrado (requiere academico_simulacion.sql)",
                    any(p["clave"] == "simulacion:ver" for p in matriz["permisos"]))

    for rol in ("JEFE", "DOCENTE", "ESTUDIANTE"):
        v.comprobar(f"{rol.capitalize()}: matriz editable 403",
                    v.pedir("GET", "/api/roles/gestion", tokens[rol])[0] == 403)

    v.comprobar("Ruta anterior /api/roles/permisos sigue respondiendo",
                v.pedir("GET", "/api/roles/permisos", tokens["ADMINISTRADOR"])[0] == 200)


def historial(v, tokens):
    v.seccion("Historial de cambios de permisos")

    ruta = "/api/roles/auditoria"
    estado, datos = v.pedir("GET", ruta + "?limite=200", tokens["ADMINISTRADOR"])
    v.comprobar("Administrador: historial 200", estado == 200, estado)
    if estado != 200:
        return
    v.comprobar("Tabla de auditoria disponible", datos.get("disponible") is True, datos)
    registros = datos.get("registros", [])
    v.comprobar("Total coherente", datos.get("total", -1) >= len(registros))
    v.comprobar("Orden: mas recientes primero",
                [r["fecha"] for r in registros] == sorted((r["fecha"] for r in registros), reverse=True))
    v.comprobar("Acciones validas", all(r["accion"] in ("Agregado", "Quitado") for r in registros))
    if not registros:
        print("  (sin cambios registrados: edita un permiso en 'Roles y permisos' y vuelve a ejecutar)")

    estado, filtrado = v.pedir("GET", ruta + "?accion=Quitado", tokens["ADMINISTRADOR"])
    v.comprobar("Filtro por accion", estado == 200 and all(
        r["accion"] == "Quitado" for r in filtrado["registros"]))

    for consulta in ("?desde=2026-02-30", "?limite=0", "?accion=Otra", "?parametro=1",
                     "?desde=2026-12-31&hasta=2026-01-01"):
        v.comprobar(f"Filtro invalido {consulta} -> 422",
                    v.pedir("GET", ruta + consulta, tokens["ADMINISTRADOR"])[0] == 422)

    for rol in ("JEFE", "DOCENTE", "ESTUDIANTE"):
        v.comprobar(f"{rol.capitalize()}: historial 403", v.pedir("GET", ruta, tokens[rol])[0] == 403)
    v.comprobar("Sin sesion: historial 401", v.pedir("GET", ruta)[0] == 401)


def simulacion(v, tokens):
    v.seccion("Simulacion curricular")

    rut = os.environ.get("ACADEMIA_REG_RUT_SIMULACION", "")
    token = tokens["ADMINISTRADOR"]
    if not rut:
        estado, perfil = v.pedir("GET", "/api/mi-perfil", tokens["ESTUDIANTE"])
        rut = (perfil or {}).get("rut", "")
        token = tokens["ESTUDIANTE"]
    if not rut:
        v.comprobar("RUT para simular", False, "Define ACADEMIA_REG_RUT_SIMULACION")
        return

    estado, malla = v.pedir("GET", f"/api/simulacion/{rut}/malla", token)
    if estado == 409:
        print(f"  (el estudiante no tiene malla vigente: {malla.get('detail')})")
        return
    v.comprobar("Malla 200", estado == 200, (estado, malla))
    if estado != 200:
        return
    v.comprobar("Malla: contrato sin cambios",
                all(k in malla for k in ("malla", "resumen", "ramos", "advertencias")))

    estado, datos = v.pedir("POST", f"/api/simulacion/{rut}/proyeccion", token, {})
    v.comprobar("Proyeccion 200", estado == 200, (estado, datos))
    if estado != 200:
        return

    oferta = datos.get("oferta") or {}
    v.comprobar("Oferta informada (periodo o supuesto)", oferta.get("fuente") in ("periodo", "supuesto"), oferta)
    if oferta.get("fuente") == "supuesto":
        v.comprobar("Supuesto explicado", bool(oferta.get("motivo")), oferta)
    else:
        v.comprobar("Periodo identificado", bool(oferta.get("periodo")), oferta)
    print(f"  (oferta: {oferta.get('fuente')} - {oferta.get('motivo') or oferta.get('periodo')})")
    v.comprobar("Supuestos declarados", len(datos.get("supuestos", [])) >= 3)

    for escenario in datos["escenarios"]:
        tipo = escenario["tipo"]
        v.comprobar(f"{tipo}: campo postergados_por_oferta", "postergados_por_oferta" in escenario)
        v.comprobar(
            f"{tipo}: semestres = largo del plan (o nulo si incompleta)",
            escenario["semestres_restantes"] == (len(escenario["plan"]) if escenario["completa"] else None),
        )
        v.comprobar(f"{tipo}: creditos dentro del maximo",
                    all(s["creditos"] <= escenario["max_creditos"] for s in escenario["plan"]))

    v.comprobar("Maximo de creditos fuera de rango -> 422",
                v.pedir("POST", f"/api/simulacion/{rut}/proyeccion", token, {"max_creditos": 0})[0] == 422)
    v.comprobar("Docente: simulacion 403",
                v.pedir("GET", f"/api/simulacion/{rut}/malla", tokens["DOCENTE"])[0] == 403)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--url", default="http://127.0.0.1:8080")
    argumentos = parser.parse_args()

    v = Verificador(argumentos.url)
    tokens = {rol: v.iniciar_sesion(rol) for rol in ROLES}

    for prueba in (indicadores, permisos, historial, simulacion):
        prueba(v, tokens)

    print(f"\n{v.pasan} comprobaciones correctas, {v.fallan} fallas.")
    sys.exit(1 if v.fallan else 0)


if __name__ == "__main__":
    main()
