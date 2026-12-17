import os
import hmac

from fastapi import FastAPI, Header, HTTPException


# ==============================================
# CONFIGURACION DEL SERVICIO SIMULADO
# ==============================================

app = FastAPI(
    title="Servicio predictivo simulado",
    docs_url=None,
    redoc_url=None,
    openapi_url=None
)


# ==============================================
# VALIDACION DE AUTENTICACION
# ==============================================

def verificar_clave(clave_recibida):

    clave_esperada = os.environ.get(
        "ACADEMIA_IA_API_KEY",
        ""
    )

    if (
        not clave_esperada
        or not clave_recibida
        or not hmac.compare_digest(
            clave_recibida,
            clave_esperada
        )
    ):

        raise HTTPException(
            status_code=401,
            detail="Autenticacion incorrecta"
        )


# ==============================================
# ESCENARIO 1: RESPUESTA DE SALUD INVALIDA
# ==============================================

@app.get("/salud")
def consultar_salud():

    return {
        "estado": "disponible",
        "servicio": "servicio_incorrecto"
    }


# ==============================================
# ESCENARIO 2: VERSION DEL MODELO INVALIDA
# ==============================================

@app.get("/modelo")
def consultar_modelo(
    x_api_key: str | None = Header(default=None)
):

    verificar_clave(x_api_key)

    return {
        "nombre_modelo": "Modelo predictivo simulado",
        "version": "99.0.0",
        "algoritmo": "LogisticRegression",
        "dataset": "OULAD",
        "estado": "experimental",
        "dia_corte": 60,
        "umbral": 0.25,

        "variables_predictivas": [
            "promedio_dia_60",
            "evaluaciones_entregadas",
            "calificaciones_conocidas",
            "calificaciones_desconocidas",
            "ponderacion_entregada",
            "num_of_prev_attempts"
        ],

        "rangos_entrenamiento": {
            "promedio_dia_60": {
                "min": 1.0,
                "max": 7.0
            },
            "evaluaciones_entregadas": {
                "min": 0.0,
                "max": 5.0
            },
            "calificaciones_conocidas": {
                "min": 0.0,
                "max": 4.0
            },
            "calificaciones_desconocidas": {
                "min": 0.0,
                "max": 3.0
            },
            "ponderacion_entregada": {
                "min": 0.0,
                "max": 44.0
            },
            "num_of_prev_attempts": {
                "min": 0.0,
                "max": 6.0
            }
        },

        "metricas_validacion": {
            "accuracy": 0.6597938144329897
        },

        "metricas_prueba": {
            "accuracy": 0.6500334150144799
        },

        "validado_con_datos_chilenos": False,
        "evaluacion_final_realizada": True
    }


# ==============================================
# ESCENARIO 3: PROBABILIDAD INVALIDA
# ==============================================

@app.post("/predecir")
def generar_prediccion(
    datos: dict,
    x_api_key: str | None = Header(default=None)
):

    verificar_clave(x_api_key)

    return {
        "probabilidad_reprobacion": 1.25,
        "porcentaje_reprobacion": 125.0,
        "prediccion": 1,
        "clasificacion": "Riesgo de reprobacion",
        "genera_alerta": True,
        "umbral": 0.25,
        "dia_corte": 60,
        "version_modelo": "2.0.0",
        "modelo_experimental": True,
        "validado_con_datos_chilenos": False,
        "fuera_rango_entrenamiento": False,
        "variables_fuera_de_rango": [],

        "advertencias": [
            "Respuesta simulada para pruebas."
        ]
    }