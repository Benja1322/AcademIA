
from pathlib import Path
from datetime import datetime, timezone

import hashlib
import json

import joblib
import numpy as np
import pandas as pd
import sklearn

from sklearn.compose import ColumnTransformer
from sklearn.impute import SimpleImputer
from sklearn.linear_model import LogisticRegression
from sklearn.metrics import (
    accuracy_score,
    precision_score,
    recall_score,
    f1_score,
    fbeta_score,
    confusion_matrix
)
from sklearn.model_selection import StratifiedGroupKFold
from sklearn.pipeline import Pipeline
from sklearn.preprocessing import StandardScaler


# ==================================================
# CONFIGURACIÓN
# ==================================================

BASE_DIR = Path(__file__).resolve().parent.parent

RESULTADOS_DIR = BASE_DIR / "resultados"
MODELOS_DIR = BASE_DIR / "modelos"

ARCHIVO_DATASET = (
    RESULTADOS_DIR / "dataset_entrenamiento.csv"
)

ARCHIVO_MODELO = (
    MODELOS_DIR / "modelo_reprobacion.joblib"
)

ARCHIVO_METADATA = (
    MODELOS_DIR / "metadata.json"
)

ARCHIVO_PARTICIONES = (
    RESULTADOS_DIR / "particiones.csv"
)

ARCHIVO_UMBRALES = (
    RESULTADOS_DIR / "validacion_umbrales.csv"
)

DIA_CORTE = 60
SEMILLA = 42

VARIABLES_PREDICTIVAS = [
    "promedio_dia_60",
    "evaluaciones_entregadas",
    "calificaciones_conocidas",
    "calificaciones_desconocidas",
    "ponderacion_entregada",
    "num_of_prev_attempts"
]

VARIABLE_OBJETIVO = "reprobo"

CLAVE_REGISTRO = [
    "id_student",
    "code_module",
    "code_presentation"
]


# ==================================================
# FUNCIONES AUXILIARES
# ==================================================

def mostrar_seccion(titulo):

    print("\n" + "=" * 65)
    print(titulo)
    print("=" * 65)


def calcular_hash(ruta):

    return hashlib.sha256(
        ruta.read_bytes()
    ).hexdigest()


# ==================================================
# CARGA Y VALIDACIÓN
# ==================================================

def cargar_dataset():

    mostrar_seccion(
        "1. CARGA DEL DATASET"
    )

    if not ARCHIVO_DATASET.is_file():

        raise FileNotFoundError(
            f"No existe: {ARCHIVO_DATASET}"
        )

    datos = pd.read_csv(
        ARCHIVO_DATASET
    )

    columnas = (
        CLAVE_REGISTRO +
        VARIABLES_PREDICTIVAS +
        [VARIABLE_OBJETIVO]
    )

    faltantes = [
        columna
        for columna in columnas
        if columna not in datos.columns
    ]

    if faltantes:

        raise ValueError(
            f"Columnas faltantes: {faltantes}"
        )

    if datos[CLAVE_REGISTRO].isna().any().any():

        raise ValueError(
            "Existen claves incompletas."
        )

    if datos.duplicated(
        subset=CLAVE_REGISTRO
    ).any():

        raise ValueError(
            "Existen registros duplicados."
        )

    if not datos[
        VARIABLE_OBJETIVO
    ].isin([0, 1]).all():

        raise ValueError(
            "Variable objetivo inválida."
        )

    if datos[
        VARIABLE_OBJETIVO
    ].nunique() != 2:

        raise ValueError(
            "Se requieren ambas clases."
        )

    for columna in VARIABLES_PREDICTIVAS:

        datos[columna] = pd.to_numeric(
            datos[columna],
            errors="raise"
        )

        if np.isinf(
            datos[columna].dropna().to_numpy()
        ).any():

            raise ValueError(
                f"Valores infinitos en {columna}."
            )

        if columna != "promedio_dia_60":

            if datos[columna].isna().any():

                raise ValueError(
                    f"Valores nulos en {columna}."
                )

            if datos[columna].lt(0).any():

                raise ValueError(
                    f"Valores negativos en {columna}."
                )

    notas = datos[
        "promedio_dia_60"
    ].dropna()

    if not notas.between(1, 7).all():

        raise ValueError(
            "Promedios fuera del rango 1-7."
        )

    print("Registros:", len(datos))

    print(
        "Estudiantes únicos:",
        datos["id_student"].nunique()
    )

    print("\nDistribución de clases:")

    print(
        datos[VARIABLE_OBJETIVO]
        .value_counts()
        .sort_index()
        .to_string()
    )

    return datos


# ==================================================
# SEPARACIÓN DE LOS CONJUNTOS
# ==================================================

def separar_datos(datos):

    mostrar_seccion(
        "2. SEPARACIÓN DE LOS CONJUNTOS"
    )

    X = datos[VARIABLES_PREDICTIVAS]

    y = datos[VARIABLE_OBJETIVO]

    grupos = datos["id_student"]

    separador_externo = StratifiedGroupKFold(
        n_splits=5,
        shuffle=True,
        random_state=SEMILLA
    )

    indices_desarrollo, indices_prueba = next(
        separador_externo.split(
            X,
            y,
            groups=grupos
        )
    )

    desarrollo = datos.iloc[
        indices_desarrollo
    ].copy()

    prueba = datos.iloc[
        indices_prueba
    ].copy()

    separador_interno = StratifiedGroupKFold(
        n_splits=5,
        shuffle=True,
        random_state=SEMILLA + 1
    )

    indices_entrenamiento, indices_validacion = next(
        separador_interno.split(
            desarrollo[VARIABLES_PREDICTIVAS],
            desarrollo[VARIABLE_OBJETIVO],
            groups=desarrollo["id_student"]
        )
    )

    entrenamiento = desarrollo.iloc[
        indices_entrenamiento
    ].copy()

    validacion = desarrollo.iloc[
        indices_validacion
    ].copy()

    return entrenamiento, validacion, prueba


def verificar_particiones(
    datos,
    entrenamiento,
    validacion,
    prueba
):

    mostrar_seccion(
        "3. VERIFICACIÓN DE LAS PARTICIONES"
    )

    conjuntos = {
        "entrenamiento": entrenamiento,
        "validacion": validacion,
        "prueba": prueba
    }

    grupos = {
        nombre: set(tabla["id_student"])
        for nombre, tabla in conjuntos.items()
    }

    if (
        grupos["entrenamiento"] &
        grupos["validacion"]
    ):

        raise ValueError(
            "Estudiantes repetidos entre "
            "entrenamiento y validación."
        )

    if (
        grupos["entrenamiento"] &
        grupos["prueba"]
    ):

        raise ValueError(
            "Estudiantes repetidos entre "
            "entrenamiento y prueba."
        )

    if (
        grupos["validacion"] &
        grupos["prueba"]
    ):

        raise ValueError(
            "Estudiantes repetidos entre "
            "validación y prueba."
        )

    total = sum(
        len(tabla)
        for tabla in conjuntos.values()
    )

    if total != len(datos):

        raise ValueError(
            "Cantidad de registros inconsistente."
        )

    for nombre, tabla in conjuntos.items():

        if tabla[
            VARIABLE_OBJETIVO
        ].nunique() != 2:

            raise ValueError(
                f"Falta una clase en {nombre}."
            )

        print(f"\nConjunto: {nombre}")

        print("Registros:", len(tabla))

        print(
            "Estudiantes únicos:",
            tabla["id_student"].nunique()
        )

        print(
            "Porcentaje del dataset:",
            round(
                len(tabla) / len(datos) * 100,
                2
            )
        )

        print(
            "Distribución de clases (%):"
        )

        print(
            (
                tabla[VARIABLE_OBJETIVO]
                .value_counts(normalize=True)
                .sort_index() * 100
            ).round(2).to_string()
        )

    print(
        "\nEstudiantes compartidos entre conjuntos: 0"
    )


# ==================================================
# CONSTRUCCIÓN DEL PIPELINE
# ==================================================

def construir_pipeline():

    mostrar_seccion(
        "4. CONSTRUCCIÓN DEL PIPELINE"
    )

    variables_restantes = [
        variable
        for variable in VARIABLES_PREDICTIVAS
        if variable != "promedio_dia_60"
    ]

    pipeline_promedio = Pipeline([
        (
            "imputacion",
            SimpleImputer(
                strategy="median",
                add_indicator=True
            )
        ),
        (
            "escalado",
            StandardScaler()
        )
    ])

    preprocesamiento = ColumnTransformer(
        transformers=[
            (
                "promedio",
                pipeline_promedio,
                ["promedio_dia_60"]
            ),
            (
                "restantes",
                StandardScaler(),
                variables_restantes
            )
        ],
        remainder="drop"
    )

    modelo = LogisticRegression(
        C=1.0,
        max_iter=2000,
        solver="lbfgs",
        random_state=SEMILLA
    )

    pipeline = Pipeline([
        (
            "preprocesamiento",
            preprocesamiento
        ),
        (
            "modelo",
            modelo
        )
    ])

    print("Modelo: Regresión logística")
    print("Regularización C: 1.0")
    print("Imputación: mediana")
    print("Indicador de ausencia: habilitado")
    print("Escalado: StandardScaler")

    return pipeline


# ==================================================
# ENTRENAMIENTO
# ==================================================

def entrenar_modelo(
    pipeline,
    entrenamiento
):

    mostrar_seccion(
        "5. ENTRENAMIENTO DEL MODELO"
    )

    X_train = entrenamiento[
        VARIABLES_PREDICTIVAS
    ]

    y_train = entrenamiento[
        VARIABLE_OBJETIVO
    ]

    if not X_train[
        "promedio_dia_60"
    ].notna().any():

        raise ValueError(
            "No existen promedios para imputar."
        )

    if not X_train[
        "promedio_dia_60"
    ].isna().any():

        raise ValueError(
            "No existen ejemplos sin promedio."
        )

    pipeline.fit(
        X_train,
        y_train
    )

    print(
        "Modelo entrenado correctamente."
    )

    print(
        "Iteraciones:",
        pipeline.named_steps[
            "modelo"
        ].n_iter_.tolist()
    )

    return pipeline


# ==================================================
# SELECCIÓN DEL UMBRAL
# ==================================================

def seleccionar_umbral(
    pipeline,
    validacion
):

    mostrar_seccion(
        "6. SELECCIÓN DEL UMBRAL"
    )

    X_val = validacion[
        VARIABLES_PREDICTIVAS
    ]

    y_val = validacion[
        VARIABLE_OBJETIVO
    ]

    clases = pipeline.named_steps[
        "modelo"
    ].classes_

    indice_positivo = list(
        clases
    ).index(1)

    probabilidades = pipeline.predict_proba(
        X_val
    )[:, indice_positivo]

    resultados = []

    umbrales = np.round(
        np.arange(0.10, 0.91, 0.05),
        2
    )

    for umbral in umbrales:

        predicciones = (
            probabilidades >= umbral
        ).astype(int)

        tn, fp, fn, tp = confusion_matrix(
            y_val,
            predicciones,
            labels=[0, 1]
        ).ravel()

        resultados.append({

            "umbral": float(umbral),

            "accuracy": accuracy_score(
                y_val,
                predicciones
            ),

            "precision": precision_score(
                y_val,
                predicciones,
                zero_division=0
            ),

            "recall": recall_score(
                y_val,
                predicciones,
                zero_division=0
            ),

            "f1": f1_score(
                y_val,
                predicciones,
                zero_division=0
            ),

            "f2": fbeta_score(
                y_val,
                predicciones,
                beta=2,
                zero_division=0
            ),

            "verdaderos_negativos": int(tn),
            "falsas_alertas": int(fp),
            "no_detectadas": int(fn),
            "detectadas": int(tp)

        })

    tabla = pd.DataFrame(
        resultados
    )

    print(
        tabla.round(4).to_string(index=False)
    )

    mejor = tabla.sort_values(
        by=[
            "f2",
            "precision",
            "umbral"
        ],
        ascending=[
            False,
            False,
            False
        ]
    ).iloc[0]

    umbral_seleccionado = float(
        mejor["umbral"]
    )

    print("\nUmbral seleccionado:")

    print(
        f"{umbral_seleccionado:.2f}"
    )

    print(
        "Criterio: maximizar F2."
    )

    print("\nResultados de validación:")

    print(
        mejor.round(4).to_string()
    )

    tabla.to_csv(
        ARCHIVO_UMBRALES,
        index=False
    )

    return umbral_seleccionado, mejor


# ==================================================
# GUARDADO DE LAS PARTICIONES
# ==================================================

def guardar_particiones(
    entrenamiento,
    validacion,
    prueba
):

    mostrar_seccion(
        "7. GUARDADO DE LAS PARTICIONES"
    )

    conjuntos = []

    for nombre, tabla in [
        ("entrenamiento", entrenamiento),
        ("validacion", validacion),
        ("prueba", prueba)
    ]:

        registros = tabla[
            CLAVE_REGISTRO
        ].copy()

        registros["conjunto"] = nombre

        conjuntos.append(registros)

    particiones = pd.concat(
        conjuntos,
        ignore_index=True
    )

    particiones.to_csv(
        ARCHIVO_PARTICIONES,
        index=False
    )

    print(
        "Particiones guardadas en:",
        ARCHIVO_PARTICIONES
    )


# ==================================================
# GUARDADO DEL MODELO Y METADATOS
# ==================================================

def guardar_modelo(
    pipeline,
    umbral,
    mejor,
    entrenamiento,
    validacion,
    prueba
):

    mostrar_seccion(
        "8. GUARDADO DEL MODELO"
    )

    joblib.dump(
        pipeline,
        ARCHIVO_MODELO
    )

    rangos_entrenamiento = {}

    for variable in VARIABLES_PREDICTIVAS:

        valores = entrenamiento[
            variable
        ].dropna()

        rangos_entrenamiento[variable] = {
            "min": float(valores.min()),
            "max": float(valores.max())
        }

    metadata = {

        "nombre_modelo": (
            "Predicción de reprobación AcademIA"
        ),

        "version": "2.0.0",

        "algoritmo": "LogisticRegression",

        "dataset": "OULAD",

        "estado": "experimental",

        "fecha_entrenamiento": datetime.now(
            timezone.utc
        ).isoformat(),

        "version_scikit_learn": (
            sklearn.__version__
        ),

        "dia_corte": DIA_CORTE,

        "escala_calificaciones": {
            "min": 1,
            "max": 7,
            "aprobacion": 4,
            "conversion_experimental": True
        },

        "variables_predictivas": (
            VARIABLES_PREDICTIVAS
        ),

        "variable_objetivo": VARIABLE_OBJETIVO,

        "clases": {
            "0": "Aprobado",
            "1": "Reprobado"
        },

        "retiros_excluidos": True,

        "creditos_excluidos": True,

        "promedio_permite_nulo": True,

        "tipo_promedio": "aritmetico",

        "umbral": umbral,

        "criterio_umbral": "F2",

        "semilla": SEMILLA,

        "registros": {
            "entrenamiento": len(entrenamiento),
            "validacion": len(validacion),
            "prueba": len(prueba)
        },

        "metricas_validacion": {

            "accuracy": float(
                mejor["accuracy"]
            ),

            "precision": float(
                mejor["precision"]
            ),

            "recall": float(
                mejor["recall"]
            ),

            "f1": float(
                mejor["f1"]
            ),

            "f2": float(
                mejor["f2"]
            )
        },

        "rangos_entrenamiento": (
            rangos_entrenamiento
        ),

        "dataset_sha256": calcular_hash(
            ARCHIVO_DATASET
        ),

        "particiones_sha256": calcular_hash(
            ARCHIVO_PARTICIONES
        ),

        "modelo_sha256": calcular_hash(
            ARCHIVO_MODELO
        ),

        "validado_con_datos_chilenos": False,

        "evaluacion_final_realizada": False
    }

    with ARCHIVO_METADATA.open(
        "w",
        encoding="utf-8"
    ) as archivo:

        json.dump(
            metadata,
            archivo,
            ensure_ascii=False,
            indent=4,
            allow_nan=False
        )

    print(
        "Modelo guardado en:",
        ARCHIVO_MODELO
    )

    print(
        "Metadatos guardados en:",
        ARCHIVO_METADATA
    )

    print(
        "Umbral guardado:",
        umbral
    )


# ==================================================
# EJECUCIÓN PRINCIPAL
# ==================================================

def main():

    mostrar_seccion(
        "ACADEMIA - ENTRENAMIENTO PREDICTIVO"
    )

    RESULTADOS_DIR.mkdir(
        parents=True,
        exist_ok=True
    )

    MODELOS_DIR.mkdir(
        parents=True,
        exist_ok=True
    )

    datos = cargar_dataset()

    (
        entrenamiento,
        validacion,
        prueba
    ) = separar_datos(datos)

    verificar_particiones(
        datos,
        entrenamiento,
        validacion,
        prueba
    )

    pipeline = construir_pipeline()

    pipeline = entrenar_modelo(
        pipeline,
        entrenamiento
    )

    umbral, mejor = seleccionar_umbral(
        pipeline,
        validacion
    )

    guardar_particiones(
        entrenamiento,
        validacion,
        prueba
    )

    guardar_modelo(
        pipeline,
        umbral,
        mejor,
        entrenamiento,
        validacion,
        prueba
    )

    mostrar_seccion(
        "ENTRENAMIENTO FINALIZADO CORRECTAMENTE"
    )

    print(
        "El conjunto de prueba permanece reservado."
    )

    print(
        "Ejecuta posteriormente evaluar_modelo.py "
        "para realizar la evaluación final."
    )


if __name__ == "__main__":

    main()
