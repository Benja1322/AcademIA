
from pathlib import Path
from contextlib import asynccontextmanager
from typing import Annotated, Literal

import hashlib
import hmac
import json
import logging
import os

import joblib
import numpy as np
import pandas as pd
import sklearn

from fastapi import (
    FastAPI,
    Depends,
    Header,
    HTTPException,
    Request
)

from pydantic import (
    BaseModel,
    ConfigDict,
    Field,
    model_validator
)


# ==================================================
# CONFIGURACIÓN GENERAL
# ==================================================

BASE_DIR = Path(__file__).resolve().parent.parent

MODELOS_DIR = BASE_DIR / "modelos"

ARCHIVO_MODELO = (
    MODELOS_DIR / "modelo_reprobacion.joblib"
)

ARCHIVO_METADATA = (
    MODELOS_DIR / "metadata.json"
)

ARCHIVO_EVALUACION = (
    BASE_DIR / "resultados" / "evaluacion_final.json"
)

VARIABLES_PREDICTIVAS = [
    "promedio_dia_60",
    "evaluaciones_entregadas",
    "calificaciones_conocidas",
    "calificaciones_desconocidas",
    "ponderacion_entregada",
    "num_of_prev_attempts"
]

UMBRAL_ESPERADO = 0.25

DIA_CORTE_ESPERADO = 60

LOGGER = logging.getLogger("uvicorn.error")


# ==================================================
# VALIDACIÓN DE LAS SOLICITUDES
# ==================================================

class SolicitudPrediccion(BaseModel):

    model_config = ConfigDict(
        extra="forbid",
        strict=True,
        allow_inf_nan=False
    )

    promedio_dia_60: float | None = Field(
        ...,
        ge=1.0,
        le=7.0
    )

    evaluaciones_entregadas: int = Field(
        ...,
        ge=0
    )

    calificaciones_conocidas: int = Field(
        ...,
        ge=0
    )

    calificaciones_desconocidas: int = Field(
        ...,
        ge=0
    )

    ponderacion_entregada: float = Field(
        ...,
        ge=0.0,
        le=100.0
    )

    num_of_prev_attempts: int = Field(
        ...,
        ge=0,
        le=32767
    )

    @model_validator(mode="after")
    def validar_consistencia(self):

        total_calificaciones = (
            self.calificaciones_conocidas +
            self.calificaciones_desconocidas
        )

        if (
            total_calificaciones !=
            self.evaluaciones_entregadas
        ):

            raise ValueError(
                "La suma de calificaciones conocidas "
                "y desconocidas debe coincidir con "
                "las evaluaciones entregadas."
            )

        if self.calificaciones_conocidas == 0:

            if self.promedio_dia_60 is not None:

                raise ValueError(
                    "El promedio debe ser nulo "
                    "cuando no existen calificaciones."
                )

        if self.calificaciones_conocidas > 0:

            if self.promedio_dia_60 is None:

                raise ValueError(
                    "Debe existir un promedio "
                    "cuando hay calificaciones conocidas."
                )

        if self.evaluaciones_entregadas == 0:

            if self.ponderacion_entregada != 0:

                raise ValueError(
                    "La ponderación debe ser cero "
                    "cuando no existen entregas."
                )

        return self


# ==================================================
# ESTRUCTURA DE LAS ADVERTENCIAS
# ==================================================

class AdvertenciaRango(BaseModel):

    variable: str

    valor_recibido: float

    minimo_entrenamiento: float

    maximo_entrenamiento: float


# ==================================================
# ESTRUCTURA DE LA RESPUESTA
# ==================================================

class RespuestaPrediccion(BaseModel):

    probabilidad_reprobacion: float

    porcentaje_reprobacion: float

    prediccion: int

    clasificacion: str

    genera_alerta: bool

    umbral: float

    dia_corte: int

    version_modelo: str

    modelo_experimental: bool

    validado_con_datos_chilenos: bool

    fuera_rango_entrenamiento: bool

    variables_fuera_de_rango: list[AdvertenciaRango]

    advertencias: list[str]


# ==================================================
# VERIFICACIÓN DE INTEGRIDAD
# ==================================================

def calcular_hash(ruta: Path):

    return hashlib.sha256(
        ruta.read_bytes()
    ).hexdigest()


def verificar_integridad(
    ruta: Path,
    hash_esperado: str
):

    if not ruta.is_file():

        raise FileNotFoundError(
            f"No existe el archivo: {ruta.name}"
        )

    if not isinstance(hash_esperado, str):

        raise ValueError(
            f"Hash inválido para {ruta.name}"
        )

    hash_actual = calcular_hash(ruta)

    if not hmac.compare_digest(
        hash_actual,
        hash_esperado
    ):

        raise RuntimeError(
            f"Integridad incorrecta: {ruta.name}"
        )


# ==================================================
# CARGA DE METADATOS
# ==================================================

def cargar_metadata():

    if not ARCHIVO_METADATA.is_file():

        raise FileNotFoundError(
            "No existe metadata.json"
        )

    with ARCHIVO_METADATA.open(
        "r",
        encoding="utf-8"
    ) as archivo:

        metadata = json.load(archivo)

    if metadata.get(
        "evaluacion_final_realizada"
    ) is not True:

        raise RuntimeError(
            "El modelo no posee una evaluación final."
        )

    if metadata.get(
        "version_scikit_learn"
    ) != sklearn.__version__:

        raise RuntimeError(
            "La versión de scikit-learn "
            "no coincide con el entrenamiento."
        )

    if metadata.get(
        "variables_predictivas"
    ) != VARIABLES_PREDICTIVAS:

        raise RuntimeError(
            "Las variables predictivas no coinciden."
        )

    if metadata.get(
        "variable_objetivo"
    ) != "reprobo":

        raise RuntimeError(
            "La variable objetivo es incorrecta."
        )

    if metadata.get(
        "dia_corte"
    ) != DIA_CORTE_ESPERADO:

        raise RuntimeError(
            "El día de corte es incorrecto."
        )

    umbral = float(
        metadata["umbral"]
    )

    if not np.isclose(
        umbral,
        UMBRAL_ESPERADO,
        rtol=0,
        atol=1e-12
    ):

        raise RuntimeError(
            "El umbral operativo no coincide."
        )

    if metadata.get(
        "tipo_promedio"
    ) != "aritmetico":

        raise RuntimeError(
            "El tipo de promedio no coincide."
        )

    if metadata.get(
        "creditos_excluidos"
    ) is not True:

        raise RuntimeError(
            "La configuración de créditos "
            "no coincide."
        )

    if metadata.get(
        "promedio_permite_nulo"
    ) is not True:

        raise RuntimeError(
            "La configuración de valores nulos "
            "no coincide."
        )

    if metadata.get("estado") != "experimental":

        raise RuntimeError(
            "El estado esperado del modelo "
            "es experimental."
        )

    if metadata.get(
        "validado_con_datos_chilenos"
    ) is not False:

        raise RuntimeError(
            "Estado de validación local inesperado."
        )

    rangos = metadata[
        "rangos_entrenamiento"
    ]

    for variable in VARIABLES_PREDICTIVAS:

        if variable not in rangos:

            raise RuntimeError(
                f"No existe rango para {variable}"
            )

        minimo = float(
            rangos[variable]["min"]
        )

        maximo = float(
            rangos[variable]["max"]
        )

        if not np.isfinite(
            [minimo, maximo]
        ).all():

            raise RuntimeError(
                f"Rango no finito: {variable}"
            )

        if minimo > maximo:

            raise RuntimeError(
                f"Rango incorrecto: {variable}"
            )

    verificar_integridad(
        ARCHIVO_MODELO,
        metadata["modelo_sha256"]
    )

    verificar_integridad(
        ARCHIVO_EVALUACION,
        metadata["evaluacion_sha256"]
    )

    with ARCHIVO_EVALUACION.open(
        "r",
        encoding="utf-8"
    ) as archivo:

        evaluacion = json.load(archivo)

    if evaluacion.get(
        "modelo_sha256"
    ) != metadata["modelo_sha256"]:

        raise RuntimeError(
            "La evaluación corresponde a otro modelo."
        )

    if evaluacion.get(
        "dataset_sha256"
    ) != metadata["dataset_sha256"]:

        raise RuntimeError(
            "La evaluación corresponde a otro dataset."
        )

    if evaluacion.get(
        "particiones_sha256"
    ) != metadata["particiones_sha256"]:

        raise RuntimeError(
            "Las particiones de evaluación no coinciden."
        )

    if evaluacion.get("conjunto") != "prueba":

        raise RuntimeError(
            "La evaluación no corresponde a prueba."
        )

    if evaluacion.get("umbral") != umbral:

        raise RuntimeError(
            "El umbral de evaluación no coincide."
        )

    if evaluacion.get(
        "metricas"
    ) != metadata.get("metricas_prueba"):

        raise RuntimeError(
            "Las métricas de prueba no coinciden."
        )

    return metadata


# ==================================================
# CARGA DEL MODELO
# ==================================================

def cargar_modelo():

    # Solo cargar el archivo local de confianza
    # generado durante nuestro entrenamiento.

    modelo = joblib.load(
        ARCHIVO_MODELO
    )

    if list(
        modelo.feature_names_in_
    ) != VARIABLES_PREDICTIVAS:

        raise RuntimeError(
            "Las entradas del modelo no coinciden."
        )

    if set(modelo.classes_) != {0, 1}:

        raise RuntimeError(
            "Las clases del modelo son incorrectas."
        )

    return modelo


# ==================================================
# CICLO DE VIDA DEL SERVICIO
# ==================================================

@asynccontextmanager
async def lifespan(app: FastAPI):

    LOGGER.info(
        "Iniciando servicio predictivo AcademIA"
    )

    clave_interna = os.getenv(
        "ACADEMIA_IA_API_KEY",
        ""
    )

    if len(clave_interna) < 32:

        raise RuntimeError(
            "ACADEMIA_IA_API_KEY no configurada "
            "o demasiado corta."
        )

    metadata = cargar_metadata()

    modelo = cargar_modelo()

    app.state.clave_interna = clave_interna

    app.state.metadata = metadata

    app.state.modelo = modelo

    LOGGER.info(
        "Modelo cargado correctamente"
    )

    LOGGER.info(
        "Version del modelo: %s",
        metadata["version"]
    )

    LOGGER.info(
        "Umbral operativo: %s",
        metadata["umbral"]
    )

    LOGGER.info(
        "Servicio predictivo disponible"
    )

    try:

        yield

    finally:

        app.state.modelo = None

        app.state.metadata = None

        app.state.clave_interna = None

        LOGGER.info(
            "Servicio predictivo detenido"
        )


# ==================================================
# INICIALIZACIÓN DE FASTAPI
# ==================================================

app = FastAPI(

    title="AcademIA - Servicio predictivo",

    description=(
        "Servicio interno de predicción "
        "experimental de reprobación académica."
    ),

    version="1.0.0",

    lifespan=lifespan,

    docs_url=None,

    redoc_url=None,

    openapi_url=None
)


# ==================================================
# SEGURIDAD INTERNA
# ==================================================

def verificar_clave_interna(

    request: Request,

    x_api_key: Annotated[
        str | None,
        Header(alias="X-API-Key")
    ] = None

):

    clave_esperada = (
        request.app.state.clave_interna
    )

    if not x_api_key or not clave_esperada:

        raise HTTPException(
            status_code=401,
            detail="Solicitud interna no autorizada."
        )

    if not hmac.compare_digest(
        x_api_key.encode("utf-8"),
        clave_esperada.encode("utf-8")
    ):

        raise HTTPException(
            status_code=401,
            detail="Solicitud interna no autorizada."
        )


# ==================================================
# DETECCIÓN DE VALORES FUERA DE RANGO
# ==================================================

def detectar_fuera_de_rango(
    datos: dict,
    metadata: dict
):

    rangos = metadata[
        "rangos_entrenamiento"
    ]

    advertencias = []

    for variable in VARIABLES_PREDICTIVAS:

        valor = datos[variable]

        if valor is None:

            continue

        minimo = float(
            rangos[variable]["min"]
        )

        maximo = float(
            rangos[variable]["max"]
        )

        if valor < minimo or valor > maximo:

            advertencias.append(
                AdvertenciaRango(
                    variable=variable,
                    valor_recibido=float(valor),
                    minimo_entrenamiento=minimo,
                    maximo_entrenamiento=maximo
                )
            )

    return advertencias


# ==================================================
# ENDPOINT: ESTADO DEL SERVICIO
# ==================================================

@app.get("/salud")
def consultar_salud():

    return {
        "estado": "disponible",
        "servicio": "ia_predictiva"
    }


# ==================================================
# ENDPOINT: INFORMACIÓN DEL MODELO
# ==================================================

@app.get(
    "/modelo",
    dependencies=[
        Depends(verificar_clave_interna)
    ]
)
def consultar_modelo(request: Request):

    metadata = request.app.state.metadata

    return {

        "nombre_modelo": metadata["nombre_modelo"],

        "version": metadata["version"],

        "algoritmo": metadata["algoritmo"],

        "dataset": metadata["dataset"],

        "estado": metadata["estado"],

        "dia_corte": metadata["dia_corte"],

        "umbral": metadata["umbral"],

        "variables_predictivas": (
            metadata["variables_predictivas"]
        ),

        "rangos_entrenamiento": (
            metadata["rangos_entrenamiento"]
        ),

        "metricas_validacion": (
            metadata["metricas_validacion"]
        ),

        "metricas_prueba": (
            metadata["metricas_prueba"]
        ),

        "validado_con_datos_chilenos": False,

        "evaluacion_final_realizada": True
    }


# ==================================================
# ENDPOINT: PREDICCIÓN DE REPROBACIÓN
# ==================================================

@app.post(

    "/predecir",

    response_model=RespuestaPrediccion,

    dependencies=[
        Depends(verificar_clave_interna)
    ]
)
def predecir(
    solicitud: SolicitudPrediccion,
    request: Request
):

    modelo = request.app.state.modelo

    metadata = request.app.state.metadata

    datos = solicitud.model_dump()

    fuera_de_rango = detectar_fuera_de_rango(
        datos,
        metadata
    )

    entrada = pd.DataFrame(
        [datos],
        columns=VARIABLES_PREDICTIVAS,
        dtype=float
    )

    try:

        indice_positivo = list(
            modelo.classes_
        ).index(1)

        probabilidad = float(
            modelo.predict_proba(
                entrada
            )[0, indice_positivo]
        )

    except Exception:

        LOGGER.error(
            "Error interno durante la prediccion"
        )

        raise HTTPException(
            status_code=500,
            detail="No fue posible generar la predicción."
        ) from None

    if not np.isfinite(probabilidad):

        raise HTTPException(
            status_code=500,
            detail="El modelo produjo un resultado inválido."
        )

    if not 0 <= probabilidad <= 1:

        raise HTTPException(
            status_code=500,
            detail="El resultado está fuera del rango válido."
        )

    umbral = float(
        metadata["umbral"]
    )

    genera_alerta = (
        probabilidad >= umbral
    )

    prediccion = int(
        genera_alerta
    )

    clasificacion = (

        "Riesgo de reprobacion"

        if genera_alerta

        else "Sin alerta"
    )

    advertencias = [

        (
            "Modelo experimental entrenado con OULAD. "
            "No validado con datos academicos chilenos."
        ),

        (
            "La probabilidad estimada no representa "
            "una probabilidad calibrada para Chile."
        ),

        (
            "El resultado debe utilizarse como apoyo "
            "al seguimiento academico y no para "
            "determinar automaticamente el resultado "
            "de una asignatura."
        )
    ]

    if fuera_de_rango:

        advertencias.append(
            "Existen variables fuera del rango "
            "observado durante el entrenamiento. "
            "La prediccion implica extrapolacion."
        )

    if solicitud.promedio_dia_60 is None:

        advertencias.append(
            "No existe promedio disponible. "
            "El pipeline aplica imputacion y utiliza "
            "el indicador de ausencia de promedio."
        )

    if solicitud.evaluaciones_entregadas == 0:

        advertencias.append(
            "No existen entregas registradas "
            "durante el periodo de observacion."
        )

    if not genera_alerta:

        advertencias.append(
            "La ausencia de alerta no garantiza "
            "la aprobacion de la asignatura."
        )

    return RespuestaPrediccion(

        probabilidad_reprobacion=probabilidad,

        porcentaje_reprobacion=round(
            probabilidad * 100,
            2
        ),

        prediccion=prediccion,

        clasificacion=clasificacion,

        genera_alerta=genera_alerta,

        umbral=umbral,

        dia_corte=metadata["dia_corte"],

        version_modelo=metadata["version"],

        modelo_experimental=True,

        validado_con_datos_chilenos=False,

        fuera_rango_entrenamiento=bool(
            fuera_de_rango
        ),

        variables_fuera_de_rango=fuera_de_rango,

        advertencias=advertencias
    )


# ==================================================
# RECOMENDACIONES ACADÉMICAS POR REGLAS
# ==================================================
#
# Recomendaciones automáticas a partir de las
# variables del día 60 y del resultado predictivo.
# No se utiliza IA generativa: cada recomendación
# proviene de una regla fija y explicable.

VERSION_REGLAS = "Motor de reglas AcademIA 1.0"

NOTA_APROBACION = 4.0

ORDEN_PRIORIDAD = {"alta": 0, "media": 1, "baja": 2}


class SolicitudRecomendacion(BaseModel):

    model_config = ConfigDict(
        extra="forbid",
        strict=True,
        allow_inf_nan=False
    )

    audiencia: Literal["personal", "estudiante"]

    nombre_asignatura: str = Field(
        ...,
        min_length=1,
        max_length=200
    )

    dias_transcurridos: int = Field(
        ...,
        ge=0,
        le=3650
    )

    variables: SolicitudPrediccion

    estado_prediccion: Literal[
        "disponible",
        "abstencion"
    ]

    clasificacion: str = Field(
        ...,
        min_length=1,
        max_length=100
    )

    porcentaje_reprobacion: float | None = Field(
        ...,
        ge=0.0,
        le=100.0
    )

    genera_alerta: bool


class Recomendacion(BaseModel):

    titulo: str

    descripcion: str

    prioridad: Literal["alta", "media", "baja"]

    responsable: Literal["estudiante", "docente", "jefatura"]


class RespuestaRecomendacion(BaseModel):

    resumen: str

    recomendaciones: list[Recomendacion]

    audiencia: str

    modelo: str

    generado_por_ia: bool

    advertencias: list[str]


def formatear_decimal(valor: float, decimales: int = 1):

    return f"{valor:.{decimales}f}".replace(".", ",")


def construir_resumen(s: SolicitudRecomendacion):

    v = s.variables

    estudiante = s.audiencia == "estudiante"

    if v.promedio_dia_60 is None:

        promedio = (
            "aún no tienes notas publicadas"
            if estudiante
            else "aún no registra notas publicadas"
        )

    else:

        promedio = (
            f"tienes un promedio de {formatear_decimal(v.promedio_dia_60)}"
            if estudiante
            else f"registra un promedio de {formatear_decimal(v.promedio_dia_60)}"
        )

    quien = "" if estudiante else "el estudiante "

    resumen = (
        f"En {s.nombre_asignatura}, {quien}{promedio} al día 60, "
        f"con {v.evaluaciones_entregadas} evaluación(es) entregada(s) "
        f"que representan el {formatear_decimal(v.ponderacion_entregada)} % "
        "de la nota final."
    )

    if not estudiante:

        if s.estado_prediccion == "abstencion":

            resumen += (
                " El modelo predictivo se abstuvo de clasificar "
                "el caso porque los datos están fuera de su rango "
                "de entrenamiento."
            )

        elif s.porcentaje_reprobacion is not None:

            resumen += (
                f" Resultado del modelo predictivo: {s.clasificacion} "
                f"({formatear_decimal(s.porcentaje_reprobacion)} % "
                "de riesgo estimado)."
            )

    return resumen


def generar_recomendaciones(s: SolicitudRecomendacion):

    v = s.variables

    estudiante = s.audiencia == "estudiante"

    lista: list[Recomendacion] = []

    def agregar(titulo, descripcion, prioridad, responsable):

        lista.append(
            Recomendacion(
                titulo=titulo,
                descripcion=descripcion,
                prioridad=prioridad,
                responsable=responsable
            )
        )


    # ----------------------------------------------
    # REGLA 1: ALERTA DEL MODELO PREDICTIVO
    # (solo personal académico)
    # ----------------------------------------------

    if not estudiante:

        if s.estado_prediccion == "abstencion":

            agregar(
                "Revisar el caso manualmente",
                "El modelo predictivo no emitió una clasificación porque "
                "los datos del estudiante están fuera de su rango de "
                "entrenamiento. Se recomienda que el docente revise "
                "directamente las notas y entregas del estudiante.",
                "media",
                "docente"
            )

        elif s.genera_alerta:

            agregar(
                "Contactar al estudiante por alerta temprana",
                "El modelo predictivo generó una alerta de riesgo de "
                "reprobación. Se sugiere conversar con el estudiante para "
                "conocer su situación y acordar acciones de apoyo. "
                "Recuerda que el modelo es experimental.",
                "alta",
                "docente"
            )


    # ----------------------------------------------
    # REGLA 2: PROMEDIO AL DÍA 60
    # ----------------------------------------------

    if v.evaluaciones_entregadas == 0:

        if estudiante:

            agregar(
                "Ponte al día con tus evaluaciones",
                "No hay evaluaciones entregadas registradas hasta el día "
                "60. Revisa el calendario de la asignatura y consulta con "
                "tu docente cómo recuperar las entregas pendientes.",
                "alta",
                "estudiante"
            )

        else:

            agregar(
                "Verificar la participación del estudiante",
                "El estudiante no registra entregas hasta el día 60. Se "
                "recomienda contactarlo para confirmar si sigue cursando "
                "la asignatura y orientarlo sobre las evaluaciones "
                "pendientes.",
                "alta",
                "docente"
            )

    elif v.promedio_dia_60 is None:

        agregar(
            "Calificaciones pendientes de publicación",
            (
                "Tus entregas aún no tienen nota. Cuando se publiquen, "
                "revisa la retroalimentación para saber en qué mejorar."
            ) if estudiante else (
                "El estudiante tiene entregas, pero ninguna calificada. "
                "Publicar las notas permitirá evaluar su situación y "
                "mejorar la precisión de la predicción."
            ),
            "media" if not estudiante else "baja",
            "estudiante" if estudiante else "docente"
        )

    elif v.promedio_dia_60 < NOTA_APROBACION:

        promedio = formatear_decimal(v.promedio_dia_60)

        agregar(
            "Reforzar los contenidos evaluados",
            (
                f"Tu promedio actual ({promedio}) está bajo la nota "
                "mínima de aprobación (4,0). Asiste a tutorías o al "
                "horario de atención de tu docente y repasa los "
                "contenidos de las evaluaciones con nota más baja."
            ) if estudiante else (
                f"El promedio del estudiante ({promedio}) está bajo la "
                "nota mínima de aprobación (4,0). Se recomienda derivarlo "
                "a tutoría académica y ofrecer instancias de "
                "retroalimentación sobre las evaluaciones rendidas."
            ),
            "alta",
            "estudiante" if estudiante else "docente"
        )

    elif v.promedio_dia_60 < 4.5:

        promedio = formatear_decimal(v.promedio_dia_60)

        agregar(
            "Promedio cercano al mínimo de aprobación",
            (
                f"Tu promedio ({promedio}) está por sobre 4,0, pero con "
                "poco margen. Prepara con anticipación las próximas "
                "evaluaciones para asegurar la aprobación."
            ) if estudiante else (
                f"El promedio del estudiante ({promedio}) supera 4,0 con "
                "poco margen. Conviene hacer seguimiento a sus próximas "
                "evaluaciones."
            ),
            "media",
            "estudiante" if estudiante else "docente"
        )

    elif v.promedio_dia_60 >= 5.5:

        agregar(
            "Mantener el buen desempeño",
            (
                "Tu promedio es destacado. Mantén tu ritmo de estudio y "
                "tus entregas a tiempo hasta el final del período."
            ) if estudiante else (
                "El estudiante presenta un promedio destacado. No se "
                "observan señales de riesgo académico en las notas."
            ),
            "baja",
            "estudiante" if estudiante else "docente"
        )

    else:

        agregar(
            "Consolidar el desempeño",
            (
                "Tu promedio está en un rango adecuado. Sigue preparando "
                "cada evaluación para mantenerlo o mejorarlo."
            ) if estudiante else (
                "El promedio del estudiante está en un rango adecuado. "
                "Se sugiere mantener el seguimiento habitual."
            ),
            "baja",
            "estudiante" if estudiante else "docente"
        )


    # ----------------------------------------------
    # REGLA 3: NOTAS PENDIENTES (solo personal)
    # ----------------------------------------------

    if (
        not estudiante and
        v.calificaciones_conocidas > 0 and
        v.calificaciones_desconocidas > 0
    ):

        agregar(
            "Publicar las calificaciones pendientes",
            f"Hay {v.calificaciones_desconocidas} entrega(s) sin nota. "
            "Publicarlas entrega retroalimentación oportuna al estudiante "
            "y hace más confiable el análisis predictivo.",
            "media",
            "docente"
        )


    # ----------------------------------------------
    # REGLA 4: PONDERACIÓN AÚN POR EVALUAR
    # ----------------------------------------------

    if (
        v.evaluaciones_entregadas > 0 and
        v.ponderacion_entregada < 50
    ):

        restante = formatear_decimal(
            100 - v.ponderacion_entregada
        )

        agregar(
            "Planificar las evaluaciones restantes",
            (
                f"Aún queda por evaluar el {restante} % de la nota final, "
                "así que todavía puedes mejorar tu resultado. Organiza un "
                "calendario de estudio para las próximas evaluaciones."
            ) if estudiante else (
                f"Aún queda por evaluar el {restante} % de la nota final. "
                "Hay margen para que el estudiante mejore su resultado si "
                "recibe apoyo oportuno."
            ),
            "media",
            "estudiante" if estudiante else "docente"
        )


    # ----------------------------------------------
    # REGLA 5: ASIGNATURA CURSADA ANTERIORMENTE
    # ----------------------------------------------

    if v.num_of_prev_attempts >= 1:

        intentos = v.num_of_prev_attempts

        agregar(
            "Aprovechar la experiencia previa en la asignatura"
            if estudiante
            else "Seguimiento por asignatura cursada nuevamente",
            (
                "Ya cursaste esta asignatura antes. Identifica qué "
                "contenidos te costaron más la vez anterior y busca apoyo "
                "en ellos desde ahora."
            ) if estudiante else (
                f"El estudiante cursa la asignatura por {intentos + 1}ª vez. "
                "Se recomienda que la jefatura de carrera haga seguimiento "
                "de su avance curricular."
            ),
            "alta" if intentos >= 2 else "media",
            "estudiante" if estudiante else "jefatura"
        )


    lista.sort(
        key=lambda r: ORDEN_PRIORIDAD[r.prioridad]
    )

    return lista[:6]


@app.post(

    "/recomendar",

    response_model=RespuestaRecomendacion,

    dependencies=[
        Depends(verificar_clave_interna)
    ]
)
def recomendar(
    solicitud: SolicitudRecomendacion
):

    advertencias = [
        (
            "Recomendaciones generadas automáticamente mediante "
            "reglas fijas a partir de las notas y entregas "
            "registradas. Deben ser revisadas por el equipo académico."
        )
    ]

    if solicitud.audiencia == "personal":

        advertencias.append(
            "El resultado predictivo proviene de un modelo "
            "experimental no validado con datos académicos chilenos."
        )

    return RespuestaRecomendacion(
        resumen=construir_resumen(solicitud),
        recomendaciones=generar_recomendaciones(solicitud),
        audiencia=solicitud.audiencia,
        modelo=VERSION_REGLAS,
        generado_por_ia=False,
        advertencias=advertencias
    )
