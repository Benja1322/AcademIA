
from pathlib import Path
from datetime import datetime, timezone

import hashlib
import json

import joblib
import numpy as np
import pandas as pd
import sklearn

from sklearn.metrics import (
    accuracy_score,
    precision_score,
    recall_score,
    f1_score,
    fbeta_score,
    confusion_matrix,
    classification_report,
    roc_auc_score,
    average_precision_score,
    balanced_accuracy_score,
    brier_score_loss
)


# ==================================================
# CONFIGURACIÓN
# ==================================================

BASE_DIR = Path(__file__).resolve().parent.parent

RESULTADOS_DIR = BASE_DIR / "resultados"
MODELOS_DIR = BASE_DIR / "modelos"

ARCHIVO_DATASET = (
    RESULTADOS_DIR / "dataset_entrenamiento.csv"
)

ARCHIVO_PARTICIONES = (
    RESULTADOS_DIR / "particiones.csv"
)

ARCHIVO_UMBRALES = (
    RESULTADOS_DIR / "validacion_umbrales.csv"
)

ARCHIVO_MODELO = (
    MODELOS_DIR / "modelo_reprobacion.joblib"
)

ARCHIVO_METADATA = (
    MODELOS_DIR / "metadata.json"
)

ARCHIVO_RESULTADOS = (
    RESULTADOS_DIR / "evaluacion_final.json"
)

ARCHIVO_PREDICCIONES = (
    RESULTADOS_DIR / "predicciones_prueba.csv"
)

ARCHIVO_ESCENARIOS = (
    RESULTADOS_DIR / "escenarios_prediccion.csv"
)

UMBRAL_OPERATIVO = 0.25

CLAVE_REGISTRO = [
    "id_student",
    "code_module",
    "code_presentation"
]

VARIABLES_PREDICTIVAS = [
    "promedio_dia_60",
    "evaluaciones_entregadas",
    "calificaciones_conocidas",
    "calificaciones_desconocidas",
    "ponderacion_entregada",
    "num_of_prev_attempts"
]

VARIABLE_OBJETIVO = "reprobo"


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


def guardar_json(ruta, contenido):

    temporal = ruta.with_suffix(
        ruta.suffix + ".tmp"
    )

    with temporal.open(
        "w",
        encoding="utf-8"
    ) as archivo:

        json.dump(
            contenido,
            archivo,
            ensure_ascii=False,
            indent=4,
            allow_nan=False
        )

    temporal.replace(ruta)


# ==================================================
# CARGA Y VERIFICACIÓN DE ARCHIVOS
# ==================================================

def cargar_archivos():

    mostrar_seccion(
        "1. CARGA Y VERIFICACIÓN DE ARCHIVOS"
    )

    archivos = [
        ARCHIVO_DATASET,
        ARCHIVO_PARTICIONES,
        ARCHIVO_UMBRALES,
        ARCHIVO_MODELO,
        ARCHIVO_METADATA
    ]

    for archivo in archivos:

        if not archivo.is_file():

            raise FileNotFoundError(
                f"No existe: {archivo}"
            )

    with ARCHIVO_METADATA.open(
        "r",
        encoding="utf-8"
    ) as archivo:

        metadata = json.load(archivo)

    verificaciones = [
        (
            ARCHIVO_DATASET,
            "dataset_sha256"
        ),
        (
            ARCHIVO_PARTICIONES,
            "particiones_sha256"
        ),
        (
            ARCHIVO_MODELO,
            "modelo_sha256"
        )
    ]

    for ruta, clave in verificaciones:

        hash_actual = calcular_hash(ruta)

        if hash_actual != metadata.get(clave):

            raise ValueError(
                f"Integridad incorrecta: {ruta.name}"
            )

        print(
            f"Integridad correcta: {ruta.name}"
        )

    if metadata.get(
        "version_scikit_learn"
    ) != sklearn.__version__:

        raise RuntimeError(
            "La versión de scikit-learn no coincide "
            "con la utilizada durante el entrenamiento."
        )

    if metadata.get(
        "variables_predictivas"
    ) != VARIABLES_PREDICTIVAS:

        raise ValueError(
            "Las variables predictivas no coinciden."
        )

    if metadata.get(
        "variable_objetivo"
    ) != VARIABLE_OBJETIVO:

        raise ValueError(
            "La variable objetivo no coincide."
        )

    if metadata.get("dia_corte") != 60:

        raise ValueError(
            "El día de corte no coincide."
        )

    if metadata.get(
        "evaluacion_final_realizada",
        False
    ):

        if not np.isclose(
            metadata["umbral"],
            UMBRAL_OPERATIVO
        ):

            raise RuntimeError(
                "El conjunto de prueba ya fue evaluado "
                "con otro umbral. No debe utilizarse "
                "para seleccionar un nuevo umbral."
            )

        print(
            "Advertencia: se está repitiendo "
            "una evaluación previamente realizada."
        )

    datos = pd.read_csv(
        ARCHIVO_DATASET
    )

    particiones = pd.read_csv(
        ARCHIVO_PARTICIONES
    )

    umbrales = pd.read_csv(
        ARCHIVO_UMBRALES
    )

    # Cargar únicamente el modelo local
    # generado por nuestro entrenamiento.
    modelo = joblib.load(
        ARCHIVO_MODELO
    )

    if list(
        modelo.feature_names_in_
    ) != VARIABLES_PREDICTIVAS:

        raise ValueError(
            "Las entradas del modelo no coinciden."
        )

    if set(modelo.classes_) != {0, 1}:

        raise ValueError(
            "Las clases del modelo son incorrectas."
        )

    print(
        "Modelo cargado correctamente."
    )

    print(
        "Versión del modelo:",
        metadata["version"]
    )

    return (
        datos,
        particiones,
        umbrales,
        modelo,
        metadata
    )


# ==================================================
# RECUPERACIÓN DEL CONJUNTO DE PRUEBA
# ==================================================

def recuperar_prueba(
    datos,
    particiones,
    metadata
):

    mostrar_seccion(
        "2. VERIFICACIÓN DE LAS PARTICIONES"
    )

    if datos[CLAVE_REGISTRO].isna().any().any():

        raise ValueError(
            "Existen claves incompletas en el dataset."
        )

    if particiones[
        CLAVE_REGISTRO
    ].isna().any().any():

        raise ValueError(
            "Existen claves incompletas "
            "en las particiones."
        )

    if datos.duplicated(
        subset=CLAVE_REGISTRO
    ).any():

        raise ValueError(
            "Existen registros duplicados "
            "en el dataset."
        )

    if particiones.duplicated(
        subset=CLAVE_REGISTRO
    ).any():

        raise ValueError(
            "Existen registros duplicados "
            "en las particiones."
        )

    conjuntos_validos = {
        "entrenamiento",
        "validacion",
        "prueba"
    }

    if set(
        particiones["conjunto"].unique()
    ) != conjuntos_validos:

        raise ValueError(
            "Existen particiones inválidas."
        )

    conjuntos_por_estudiante = (
        particiones.groupby("id_student")
        ["conjunto"]
        .nunique()
    )

    estudiantes_compartidos = int(
        conjuntos_por_estudiante.gt(1).sum()
    )

    if estudiantes_compartidos != 0:

        raise ValueError(
            "Existen estudiantes compartidos "
            "entre conjuntos."
        )

    datos_completos = datos.merge(
        particiones,
        on=CLAVE_REGISTRO,
        how="outer",
        validate="one_to_one",
        indicator=True
    )

    if datos_completos[
        "_merge"
    ].ne("both").any():

        raise ValueError(
            "Las particiones no coinciden "
            "con el dataset."
        )

    datos_completos = datos_completos.drop(
        columns="_merge"
    )

    for nombre in [
        "entrenamiento",
        "validacion",
        "prueba"
    ]:

        cantidad = int(
            datos_completos["conjunto"]
            .eq(nombre)
            .sum()
        )

        if cantidad != metadata[
            "registros"
        ][nombre]:

            raise ValueError(
                f"Cantidad incorrecta en {nombre}."
            )

        print(
            f"{nombre}: {cantidad} registros"
        )

    prueba = datos_completos[
        datos_completos["conjunto"]
        .eq("prueba")
    ].copy()

    if not prueba[
        VARIABLE_OBJETIVO
    ].isin([0, 1]).all():

        raise ValueError(
            "Variable objetivo inválida."
        )

    if prueba[
        VARIABLE_OBJETIVO
    ].nunique() != 2:

        raise ValueError(
            "El conjunto de prueba "
            "no contiene ambas clases."
        )

    print(
        "\nEstudiantes compartidos:",
        estudiantes_compartidos
    )

    print(
        "Registros reservados para prueba:",
        len(prueba)
    )

    print(
        "Estudiantes únicos en prueba:",
        prueba["id_student"].nunique()
    )

    print("\nDistribución de clases:")

    print(
        prueba[VARIABLE_OBJETIVO]
        .value_counts()
        .sort_index()
        .to_string()
    )

    return prueba


# ==================================================
# CONFIGURACIÓN DEL UMBRAL OPERATIVO
# ==================================================

def configurar_umbral(
    umbrales,
    metadata
):

    mostrar_seccion(
        "3. CONFIGURACIÓN DEL UMBRAL OPERATIVO"
    )

    fila = umbrales[
        np.isclose(
            umbrales["umbral"],
            UMBRAL_OPERATIVO
        )
    ]

    if len(fila) != 1:

        raise ValueError(
            "El umbral operativo no existe "
            "en los resultados de validación."
        )

    fila = fila.iloc[0]

    umbral_automatico = metadata.get(
        "umbral_automatico_f2",
        metadata["umbral"]
    )

    metadata["umbral_automatico_f2"] = (
        float(umbral_automatico)
    )

    metadata["umbral"] = UMBRAL_OPERATIVO

    metadata["criterio_umbral"] = (
        "Seleccion operativa basada en validacion: "
        "equilibrio entre recall y falsas alertas."
    )

    metadata["metricas_validacion"] = {

        "accuracy": float(fila["accuracy"]),
        "precision": float(fila["precision"]),
        "recall": float(fila["recall"]),
        "f1": float(fila["f1"]),
        "f2": float(fila["f2"]),

        "verdaderos_negativos": int(
            fila["verdaderos_negativos"]
        ),

        "falsas_alertas": int(
            fila["falsas_alertas"]
        ),

        "no_detectadas": int(
            fila["no_detectadas"]
        ),

        "detectadas": int(
            fila["detectadas"]
        )
    }

    print(
        "Umbral automático F2:",
        umbral_automatico
    )

    print(
        "Umbral operativo seleccionado:",
        UMBRAL_OPERATIVO
    )

    print(
        "\nMétricas correspondientes "
        "al conjunto de validación:"
    )

    for nombre, valor in metadata[
        "metricas_validacion"
    ].items():

        print(f"{nombre}: {valor}")

    print(
        "\nEl umbral fue seleccionado "
        "antes de evaluar el conjunto de prueba."
    )

    return metadata


# ==================================================
# EVALUACIÓN FINAL
# ==================================================

def evaluar_modelo(
    modelo,
    prueba
):

    mostrar_seccion(
        "4. EVALUACIÓN DEL CONJUNTO DE PRUEBA"
    )

    X_test = prueba[
        VARIABLES_PREDICTIVAS
    ]

    y_test = prueba[
        VARIABLE_OBJETIVO
    ]

    indice_positivo = list(
        modelo.classes_
    ).index(1)

    probabilidades = modelo.predict_proba(
        X_test
    )[:, indice_positivo]

    if not np.isfinite(
        probabilidades
    ).all():

        raise ValueError(
            "El modelo produjo probabilidades inválidas."
        )

    if (
        (probabilidades < 0) |
        (probabilidades > 1)
    ).any():

        raise ValueError(
            "Probabilidades fuera del rango 0-1."
        )

    predicciones = (
        probabilidades >= UMBRAL_OPERATIVO
    ).astype(int)

    tn, fp, fn, tp = confusion_matrix(
        y_test,
        predicciones,
        labels=[0, 1]
    ).ravel()

    metricas = {

        "accuracy": float(
            accuracy_score(
                y_test,
                predicciones
            )
        ),

        "balanced_accuracy": float(
            balanced_accuracy_score(
                y_test,
                predicciones
            )
        ),

        "precision": float(
            precision_score(
                y_test,
                predicciones,
                zero_division=0
            )
        ),

        "recall": float(
            recall_score(
                y_test,
                predicciones,
                zero_division=0
            )
        ),

        "especificidad": float(
            tn / (tn + fp)
        ),

        "f1": float(
            f1_score(
                y_test,
                predicciones,
                zero_division=0
            )
        ),

        "f2": float(
            fbeta_score(
                y_test,
                predicciones,
                beta=2,
                zero_division=0
            )
        ),

        "roc_auc": float(
            roc_auc_score(
                y_test,
                probabilidades
            )
        ),

        "average_precision": float(
            average_precision_score(
                y_test,
                probabilidades
            )
        ),

        "brier_score": float(
            brier_score_loss(
                y_test,
                probabilidades
            )
        )
    }

    print(
        f"Umbral utilizado: {UMBRAL_OPERATIVO:.2f}"
    )

    print("\nMétricas finales:")

    for nombre, valor in metricas.items():

        print(
            f"{nombre}: {valor:.4f}"
        )

    mostrar_seccion(
        "5. MATRIZ DE CONFUSIÓN"
    )

    matriz = pd.DataFrame(
        [
            [tn, fp],
            [fn, tp]
        ],
        index=[
            "Real: Aprobado",
            "Real: Reprobado"
        ],
        columns=[
            "Predicho: Sin alerta",
            "Predicho: Con alerta"
        ]
    )

    print(matriz.to_string())

    print(
        "\nAprobaciones correctamente identificadas:",
        tn
    )

    print(
        "Falsas alertas:",
        fp
    )

    print(
        "Reprobaciones no detectadas:",
        fn
    )

    print(
        "Reprobaciones detectadas:",
        tp
    )

    total_alertas = int(tp + fp)

    porcentaje_alertas = float(
        total_alertas / len(prueba) * 100
    )

    print(
        "\nTotal de alertas:",
        total_alertas
    )

    print(
        f"Porcentaje de registros alertados: "
        f"{porcentaje_alertas:.2f}%"
    )

    mostrar_seccion(
        "6. REPORTE DE CLASIFICACIÓN"
    )

    print(
        classification_report(
            y_test,
            predicciones,
            labels=[0, 1],
            target_names=[
                "Aprobado",
                "Reprobado"
            ],
            digits=4,
            zero_division=0
        )
    )

    resultados = {

        "fecha_evaluacion": datetime.now(
            timezone.utc
        ).isoformat(),

        "conjunto": "prueba",

        "umbral": UMBRAL_OPERATIVO,

        "registros": len(prueba),

        "estudiantes_unicos": int(
            prueba["id_student"].nunique()
        ),

        "metricas": metricas,

        "matriz_confusion": {

            "verdaderos_negativos": int(tn),
            "falsos_positivos": int(fp),
            "falsos_negativos": int(fn),
            "verdaderos_positivos": int(tp)
        },

        "total_alertas": total_alertas,

        "porcentaje_alertas": (
            porcentaje_alertas
        ),

        "prevalencia_reprobacion": float(
            y_test.mean()
        )
    }

    detalle = prueba[
        CLAVE_REGISTRO +
        VARIABLES_PREDICTIVAS +
        [VARIABLE_OBJETIVO]
    ].copy()

    detalle["probabilidad_reprobacion"] = (
        probabilidades
    )

    detalle["prediccion"] = predicciones

    detalle["clasificacion"] = np.where(
        predicciones == 1,
        "Riesgo de reprobacion",
        "Sin alerta"
    )

    detalle["prediccion_correcta"] = (
        predicciones == y_test.to_numpy()
    )

    return resultados, detalle


# ==================================================
# COMPARACIÓN CON MODELOS BASE
# ==================================================

def comparar_referencias(resultados):

    mostrar_seccion(
        "7. COMPARACIÓN CON MODELOS BASE"
    )

    prevalencia = resultados[
        "prevalencia_reprobacion"
    ]

    accuracy_base = 1 - prevalencia

    f2_alertar_todos = (
        5 * prevalencia /
        (4 * prevalencia + 1)
    )

    referencias = {

        "accuracy_predecir_todos_aprobados": (
            accuracy_base
        ),

        "recall_predecir_todos_aprobados": 0.0,

        "precision_alertar_todos": prevalencia,

        "recall_alertar_todos": 1.0,

        "f2_alertar_todos": (
            f2_alertar_todos
        ),

        "roc_auc_azar": 0.5,

        "average_precision_azar": prevalencia
    }

    print(
        "Accuracy al predecir todos aprobados:",
        f"{accuracy_base:.4f}"
    )

    print(
        "Recall al predecir todos aprobados: 0.0000"
    )

    print(
        "Precision al alertar todos:",
        f"{prevalencia:.4f}"
    )

    print(
        "Recall al alertar todos: 1.0000"
    )

    print(
        "F2 al alertar todos:",
        f"{f2_alertar_todos:.4f}"
    )

    print(
        "ROC-AUC de referencia aleatoria: 0.5000"
    )

    print(
        "Average Precision de referencia:",
        f"{prevalencia:.4f}"
    )

    resultados["referencias"] = referencias

    return resultados


# ==================================================
# PRUEBAS CON ESCENARIOS ACADÉMICOS
# ==================================================

def probar_escenarios(
    modelo,
    metadata
):

    mostrar_seccion(
        "8. PRUEBAS CON ESCENARIOS ACADÉMICOS"
    )

    escenarios = [

        {
            "escenario": "Rendimiento alto",
            "promedio_dia_60": 6.5,
            "evaluaciones_entregadas": 3,
            "calificaciones_conocidas": 3,
            "calificaciones_desconocidas": 0,
            "ponderacion_entregada": 30.0,
            "num_of_prev_attempts": 0
        },

        {
            "escenario": "Rendimiento intermedio",
            "promedio_dia_60": 4.5,
            "evaluaciones_entregadas": 2,
            "calificaciones_conocidas": 2,
            "calificaciones_desconocidas": 0,
            "ponderacion_entregada": 20.0,
            "num_of_prev_attempts": 0
        },

        {
            "escenario": "Rendimiento bajo",
            "promedio_dia_60": 2.5,
            "evaluaciones_entregadas": 2,
            "calificaciones_conocidas": 2,
            "calificaciones_desconocidas": 0,
            "ponderacion_entregada": 20.0,
            "num_of_prev_attempts": 1
        },

        {
            "escenario": "Sin entregas",
            "promedio_dia_60": np.nan,
            "evaluaciones_entregadas": 0,
            "calificaciones_conocidas": 0,
            "calificaciones_desconocidas": 0,
            "ponderacion_entregada": 0.0,
            "num_of_prev_attempts": 0
        },

        {
            "escenario": "Entregas sin notas",
            "promedio_dia_60": np.nan,
            "evaluaciones_entregadas": 2,
            "calificaciones_conocidas": 0,
            "calificaciones_desconocidas": 2,
            "ponderacion_entregada": 20.0,
            "num_of_prev_attempts": 0
        },

        {
            "escenario": "Intentos previos",
            "promedio_dia_60": 3.5,
            "evaluaciones_entregadas": 2,
            "calificaciones_conocidas": 2,
            "calificaciones_desconocidas": 0,
            "ponderacion_entregada": 20.0,
            "num_of_prev_attempts": 3
        },

        {
            "escenario": "Caso de prueba AcademIA",
            "promedio_dia_60": 3.5,
            "evaluaciones_entregadas": 2,
            "calificaciones_conocidas": 2,
            "calificaciones_desconocidas": 0,
            "ponderacion_entregada": 60.0,
            "num_of_prev_attempts": 0
        }
    ]

    tabla = pd.DataFrame(
        escenarios
    )

    indice_positivo = list(
        modelo.classes_
    ).index(1)

    probabilidades = modelo.predict_proba(
        tabla[VARIABLES_PREDICTIVAS]
    )[:, indice_positivo]

    tabla["probabilidad_reprobacion"] = (
        probabilidades
    )

    tabla["prediccion"] = (
        probabilidades >= UMBRAL_OPERATIVO
    ).astype(int)

    tabla["clasificacion"] = np.where(
        tabla["prediccion"].eq(1),
        "Riesgo de reprobacion",
        "Sin alerta"
    )

    advertencias = []

    rangos = metadata[
        "rangos_entrenamiento"
    ]

    for _, fila in tabla.iterrows():

        fuera_de_rango = []

        for variable in VARIABLES_PREDICTIVAS:

            valor = fila[variable]

            if pd.isna(valor):

                continue

            minimo = rangos[
                variable
            ]["min"]

            maximo = rangos[
                variable
            ]["max"]

            if valor < minimo or valor > maximo:

                fuera_de_rango.append(
                    variable
                )

        if fuera_de_rango:

            advertencias.append(
                ", ".join(fuera_de_rango)
            )

        else:

            advertencias.append(
                "Ninguna"
            )

    tabla["variables_fuera_de_rango"] = (
        advertencias
    )

    for _, fila in tabla.iterrows():

        print(
            f"\nEscenario: {fila['escenario']}"
        )

        print(
            "Probabilidad de reprobación:",
            f"{fila['probabilidad_reprobacion']:.2%}"
        )

        print(
            "Clasificación:",
            fila["clasificacion"]
        )

        print(
            "Variables fuera del rango observado:",
            fila["variables_fuera_de_rango"]
        )

    print(
        "\nEstos escenarios verifican el "
        "funcionamiento técnico del modelo."
    )

    print(
        "No constituyen una validación "
        "con datos académicos chilenos."
    )

    return tabla


# ==================================================
# GUARDADO DE RESULTADOS
# ==================================================

def guardar_resultados(
    resultados,
    detalle,
    escenarios,
    metadata
):

    mostrar_seccion(
        "9. GUARDADO DE RESULTADOS"
    )

    RESULTADOS_DIR.mkdir(
        parents=True,
        exist_ok=True
    )

    resultados["modelo_sha256"] = (
        metadata["modelo_sha256"]
    )

    resultados["dataset_sha256"] = (
        metadata["dataset_sha256"]
    )

    resultados["particiones_sha256"] = (
        metadata["particiones_sha256"]
    )

    guardar_json(
        ARCHIVO_RESULTADOS,
        resultados
    )

    detalle.to_csv(
        ARCHIVO_PREDICCIONES,
        index=False,
        encoding="utf-8"
    )

    escenarios.to_csv(
        ARCHIVO_ESCENARIOS,
        index=False,
        encoding="utf-8"
    )

    metadata["metricas_prueba"] = (
        resultados["metricas"]
    )

    metadata["matriz_confusion_prueba"] = (
        resultados["matriz_confusion"]
    )

    metadata["fecha_evaluacion"] = (
        resultados["fecha_evaluacion"]
    )

    metadata["evaluacion_final_realizada"] = True

    metadata["evaluacion_sha256"] = (
        calcular_hash(ARCHIVO_RESULTADOS)
    )

    metadata["validado_con_datos_chilenos"] = False

    guardar_json(
        ARCHIVO_METADATA,
        metadata
    )

    print(
        "Evaluación final:",
        ARCHIVO_RESULTADOS
    )

    print(
        "Predicciones de prueba:",
        ARCHIVO_PREDICCIONES
    )

    print(
        "Escenarios académicos:",
        ARCHIVO_ESCENARIOS
    )

    print(
        "Metadatos actualizados:",
        ARCHIVO_METADATA
    )

    print(
        "Umbral operativo guardado:",
        metadata["umbral"]
    )


# ==================================================
# EJECUCIÓN PRINCIPAL
# ==================================================

def main():

    mostrar_seccion(
        "ACADEMIA - EVALUACIÓN FINAL DEL MODELO"
    )

    (
        datos,
        particiones,
        umbrales,
        modelo,
        metadata
    ) = cargar_archivos()

    prueba = recuperar_prueba(
        datos,
        particiones,
        metadata
    )

    metadata = configurar_umbral(
        umbrales,
        metadata
    )

    resultados, detalle = evaluar_modelo(
        modelo,
        prueba
    )

    resultados = comparar_referencias(
        resultados
    )

    escenarios = probar_escenarios(
        modelo,
        metadata
    )

    guardar_resultados(
        resultados,
        detalle,
        escenarios,
        metadata
    )

    mostrar_seccion(
        "EVALUACIÓN FINALIZADA CORRECTAMENTE"
    )

    print(
        "El modelo entrenado no fue modificado."
    )

    print(
        "Umbral operativo definitivo: 0.25"
    )

    print(
        "El modelo continúa siendo experimental."
    )

    print(
        "Validación con datos chilenos: pendiente."
    )


if __name__ == "__main__":

    main()
