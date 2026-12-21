"""Regresion de la API de AcademIA: captura respuestas por rol y las compara.

Solo hace lecturas (GET), el inicio de sesion y sondas con metodos no admitidos
que el servidor rechaza. No modifica la base de datos.
No requiere paquetes externos (Python 3.9 o superior).

Uso:
    python herramientas/regresion_api.py capturar antes.json
    (aplicar cambios, recompilar y reiniciar)
    python herramientas/regresion_api.py capturar despues.json
    python herramientas/regresion_api.py comparar antes.json despues.json \
        --permiso-nuevo roles:gestionar

Credenciales de las cuentas de prueba, mediante variables de entorno:
    ACADEMIA_REG_ADMINISTRADOR=usuario:contrasena
    ACADEMIA_REG_JEFE=usuario:contrasena
    ACADEMIA_REG_DOCENTE=usuario:contrasena
    ACADEMIA_REG_ESTUDIANTE=usuario:contrasena

AVISO: las capturas contienen datos academicos y personales.
Guardalas fuera del repositorio y eliminalas al terminar.
"""

import argparse
import json
import os
import sys
import urllib.error
import urllib.parse
import urllib.request

ROLES = ("ADMINISTRADOR", "JEFE", "DOCENTE", "ESTUDIANTE")

RUTAS_FIJAS = (
    "/api/estado",
    "/api/mi-perfil",
    "/api/admin/resumen",
    "/api/admin/panel",
    "/api/academico/panel",
    "/api/estudiante/panel",
    "/api/roles/permisos",
    "/api/funcionarios",
    "/api/usuarios",
    "/api/facultades",
    "/api/carreras",
    "/api/asignaturas",
    "/api/mallas",
    "/api/planes",
    "/api/estudiantes",
    "/api/periodos",
    "/api/docentes",
    "/api/cursos",
    "/api/inscripciones",
    "/api/calificaciones",
    "/api/evaluaciones",
    "/api/predictivo/salud",
    "/api/predictivo/modelo",
    "/api/recomendaciones/salud",
    "/api/reportes/mi-reporte",
    "/api/reportes/resumen",
    "/api/ruta-inexistente",
)

# Combinaciones que el servidor rechaza sin escribir datos.
SONDAS = (
    ("PUT", "/api/roles/permisos"),
    ("DELETE", "/api/admin/resumen"),
    ("POST", "/api/reportes/resumen"),
    ("POST", "/api/recuperar-contrasena"),
)

PAGINAS = (
    "/", "/login.html", "/roles.html", "/usuarios.html",
    "/pages/reportes.html", "/pages/recomendaciones.html",
)


def solicitar(base, metodo, ruta, token=None, cuerpo=None):
    cabeceras = {"Accept": "application/json"}
    datos = None

    if token:
        cabeceras["Authorization"] = "Bearer " + token

    if cuerpo is not None:
        datos = json.dumps(cuerpo).encode("utf-8")
        cabeceras["Content-Type"] = "application/json"

    peticion = urllib.request.Request(
        base + ruta, data=datos, headers=cabeceras, method=metodo
    )

    try:
        with urllib.request.urlopen(peticion, timeout=60) as respuesta:
            estado, texto = respuesta.status, respuesta.read()
    except urllib.error.HTTPError as error:
        estado, texto = error.code, error.read()

    texto = texto.decode("utf-8", "replace")

    try:
        contenido = json.loads(texto)
    except ValueError:
        contenido = texto

    return {"estado": estado, "cuerpo": contenido}


def rutas_de_detalle(base, token):
    """Rutas con identificadores, descubiertas con la cuenta administradora."""

    def lista(ruta):
        cuerpo = solicitar(base, "GET", ruta, token)["cuerpo"]
        return cuerpo if isinstance(cuerpo, list) else []

    def valores(filas, *claves):
        for fila in filas:
            for clave in claves:
                if fila.get(clave) is not None:
                    yield urllib.parse.quote(str(fila[clave]), safe="")
                    break

    rutas = []

    for rut in valores(lista("/api/estudiantes"), "rut"):
        rutas += [
            f"/api/estudiantes/{rut}{fin}"
            for fin in ("", "/ficha", "/historial", "/trayectoria",
                        "/trayectoria/historial")
        ]
        rutas += [
            f"/api/inscripciones?rut_estudiante={rut}",
            f"/api/calificaciones?rut_estudiante={rut}",
        ]

    for malla in valores(lista("/api/mallas"), "id_malla", "id_plan"):
        rutas += [
            f"/api/mallas/{malla}{fin}"
            for fin in ("", "/ramos", "/prerrequisitos")
        ]

    for curso in valores(lista("/api/cursos"), "id_curso"):
        rutas += [
            f"/api/cursos/{curso}",
            f"/api/evaluaciones?id_curso={curso}",
            f"/api/inscripciones?id_curso={curso}",
            f"/api/calificaciones?id_curso={curso}",
            f"/api/reportes/cursos/{curso}",
        ]

    for inscripcion in valores(lista("/api/inscripciones"), "id_inscripcion"):
        rutas += [
            f"/api/inscripciones/{inscripcion}",
            f"/api/predictivo/prediccion?id_inscripcion={inscripcion}",
            f"/api/recomendaciones/generar?id_inscripcion={inscripcion}",
        ]

    for periodo in valores(lista("/api/periodos"), "id_periodo"):
        rutas += [
            f"/api/periodos/{periodo}",
            f"/api/reportes/resumen?id_periodo={periodo}",
        ]

    return rutas


def capturar(base, destino):
    tokens = {"ANONIMO": None}
    captura = {}

    for rol in ROLES:
        usuario, separador, clave = os.environ.get(
            "ACADEMIA_REG_" + rol, ""
        ).partition(":")

        if not separador:
            sys.exit(f"Falta ACADEMIA_REG_{rol}=usuario:contrasena")

        acceso = solicitar(
            base, "POST", "/api/login",
            cuerpo={"nombre_usuario": usuario, "contrasena": clave},
        )

        if acceso["estado"] != 200:
            sys.exit(f"No fue posible iniciar sesion como {rol}: "
                     f"HTTP {acceso['estado']}")

        tokens[rol] = acceso["cuerpo"].pop("access_token")
        captura[f"{rol} POST /api/login"] = acceso

    rutas = list(RUTAS_FIJAS) + rutas_de_detalle(
        base, tokens["ADMINISTRADOR"]
    )

    for rol, token in tokens.items():
        for ruta in rutas:
            captura[f"{rol} GET {ruta}"] = solicitar(base, "GET", ruta, token)

        for metodo, ruta in SONDAS:
            captura[f"{rol} {metodo} {ruta}"] = solicitar(
                base, metodo, ruta, token
            )

    for pagina in PAGINAS:
        captura[f"PAGINA {pagina}"] = solicitar(base, "GET", pagina)

    with open(destino, "w", encoding="utf-8") as archivo:
        json.dump(captura, archivo, ensure_ascii=False, indent=1)

    print(f"{len(captura)} respuestas guardadas en {destino}")


def sin_permisos(valor, permisos):
    """Quita de una respuesta los permisos agregados a proposito."""

    if isinstance(valor, list):
        return [
            sin_permisos(v, permisos) for v in valor
            if not (isinstance(v, str) and v in permisos)
            and not (isinstance(v, dict) and v.get("clave") in permisos)
        ]

    if isinstance(valor, dict):
        return {k: sin_permisos(v, permisos) for k, v in valor.items()}

    return valor


def diferencias(antes, despues, camino=""):
    if isinstance(antes, dict) and isinstance(despues, dict):
        for clave in sorted(set(antes) | set(despues)):
            sub = f"{camino}.{clave}"
            if clave not in antes:
                yield f"{sub}: campo agregado"
            elif clave not in despues:
                yield f"{sub}: campo eliminado"
            else:
                yield from diferencias(antes[clave], despues[clave], sub)
    elif isinstance(antes, list) and isinstance(despues, list):
        if len(antes) != len(despues):
            yield f"{camino}: {len(antes)} -> {len(despues)} elementos"
        else:
            for i, (a, b) in enumerate(zip(antes, despues)):
                yield from diferencias(a, b, f"{camino}[{i}]")
    elif type(antes) is not type(despues) or antes != despues:
        yield f"{camino}: {str(antes)[:60]!r} -> {str(despues)[:60]!r}"


def comparar(ruta_antes, ruta_despues, permisos):
    with open(ruta_antes, encoding="utf-8") as archivo:
        antes = json.load(archivo)

    with open(ruta_despues, encoding="utf-8") as archivo:
        despues = sin_permisos(json.load(archivo), set(permisos))

    fallas = 0

    for clave in sorted(set(antes) | set(despues)):
        if clave not in antes or clave not in despues:
            detalle = ["solo existe en una de las capturas"]
        else:
            detalle = list(diferencias(antes[clave], despues[clave]))

        if detalle:
            fallas += 1
            print(f"DIFERENTE {clave}")
            for linea in detalle[:8]:
                print(f"    {linea}")

    print(f"\n{len(antes)} respuestas comparadas, {fallas} diferentes.")

    return 1 if fallas else 0


def main():
    parser = argparse.ArgumentParser(
        description="Regresion de la API de AcademIA."
    )
    parser.add_argument("--url", default="http://127.0.0.1:8080")
    acciones = parser.add_subparsers(dest="accion", required=True)

    accion = acciones.add_parser("capturar")
    accion.add_argument("salida")

    accion = acciones.add_parser("comparar")
    accion.add_argument("antes")
    accion.add_argument("despues")
    accion.add_argument(
        "--permiso-nuevo", action="append", default=[],
        help="permiso agregado a proposito; se ignora al comparar",
    )

    args = parser.parse_args()

    if args.accion == "capturar":
        capturar(args.url.rstrip("/"), args.salida)
        return 0

    return comparar(args.antes, args.despues, args.permiso_nuevo)


if __name__ == "__main__":
    sys.exit(main())
