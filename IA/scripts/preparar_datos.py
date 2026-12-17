
from pathlib import Path

import numpy as np
import pandas as pd


# ==================================================
# CONFIGURACIÓN
# ==================================================

BASE_DIR = Path(__file__).resolve().parent.parent

DATOS_DIR = BASE_DIR / "datos"
RESULTADOS_DIR = BASE_DIR / "resultados"

ARCHIVO_SALIDA = (
    RESULTADOS_DIR / "dataset_entrenamiento.csv"
)

DIA_CORTE = 60

CLAVE_ESTUDIANTE = [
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


def validar_columnas(datos, columnas, nombre):

    faltantes = [
        columna
        for columna in columnas
        if columna not in datos.columns
    ]

    if faltantes:

        raise ValueError(
            f"Columnas faltantes en {nombre}: "
            f"{faltantes}"
        )


def validar_clave(datos, clave, nombre):

    if datos[clave].isna().any().any():

        raise ValueError(
            f"Claves incompletas en {nombre}."
        )

    if datos.duplicated(subset=clave).any():

        raise ValueError(
            f"Claves duplicadas en {nombre}."
        )


def validar_numerico(
    datos,
    columna,
    permitir_nulos=False
):

    original = datos[columna]

    convertido = pd.to_numeric(
        original,
        errors="coerce"
    )

    invalidos = (
        original.notna() &
        convertido.isna()
    )

    if invalidos.any():

        raise ValueError(
            f"Valores no numéricos en {columna}."
        )

    if not permitir_nulos:

        if convertido.isna().any():

            raise ValueError(
                f"Valores nulos en {columna}."
            )

    if np.isinf(
        convertido.dropna().to_numpy()
    ).any():

        raise ValueError(
            f"Valores infinitos en {columna}."
        )

    datos[columna] = convertido


# ==================================================
# CARGA DE ARCHIVOS
# ==================================================

def cargar_datos():

    mostrar_seccion(
        "1. CARGA DE ARCHIVOS ORIGINALES"
    )

    estudiantes = pd.read_csv(
        DATOS_DIR / "studentInfo.csv",
        na_values=["?"]
    )

    calificaciones = pd.read_csv(
        DATOS_DIR / "studentAssessment.csv",
        na_values=["?"]
    )

    evaluaciones = pd.read_csv(
        DATOS_DIR / "assessments.csv",
        na_values=["?"]
    )

    print("Estudiantes:", len(estudiantes))
    print("Calificaciones:", len(calificaciones))
    print("Evaluaciones:", len(evaluaciones))

    return (
        estudiantes,
        calificaciones,
        evaluaciones
    )


# ==================================================
# VALIDACIÓN DE DATOS
# ==================================================

def validar_datos(
    estudiantes,
    calificaciones,
    evaluaciones
):

    mostrar_seccion(
        "2. VALIDACIÓN DE DATOS"
    )

    validar_columnas(
        estudiantes,
        CLAVE_ESTUDIANTE + [
            "num_of_prev_attempts",
            "final_result"
        ],
        "studentInfo.csv"
    )

    validar_columnas(
        calificaciones,
        [
            "id_student",
            "id_assessment",
            "date_submitted",
            "is_banked",
            "score"
        ],
        "studentAssessment.csv"
    )

    validar_columnas(
        evaluaciones,
        [
            "id_assessment",
            "code_module",
            "code_presentation",
            "date",
            "weight"
        ],
        "assessments.csv"
    )

    validar_clave(
        estudiantes,
        CLAVE_ESTUDIANTE,
        "estudiantes"
    )

    validar_clave(
        calificaciones,
        ["id_student", "id_assessment"],
        "calificaciones"
    )

    validar_clave(
        evaluaciones,
        ["id_assessment"],
        "evaluaciones"
    )

    validar_numerico(
        estudiantes,
        "num_of_prev_attempts"
    )

    validar_numerico(
        calificaciones,
        "date_submitted"
    )

    validar_numerico(
        calificaciones,
        "is_banked"
    )

    validar_numerico(
        calificaciones,
        "score",
        permitir_nulos=True
    )

    validar_numerico(
        evaluaciones,
        "date",
        permitir_nulos=True
    )

    validar_numerico(
        evaluaciones,
        "weight"
    )

    intentos = estudiantes[
        "num_of_prev_attempts"
    ]

    if (
        intentos.lt(0) |
        intentos.mod(1).ne(0)
    ).any():

        raise ValueError(
            "Existen intentos previos inválidos."
        )

    dias = calificaciones["date_submitted"]

    if dias.mod(1).ne(0).any():

        raise ValueError(
            "Existen días de entrega no enteros."
        )

    if not calificaciones[
        "is_banked"
    ].isin([0, 1]).all():

        raise ValueError(
            "Indicadores de transferencia inválidos."
        )

    notas = calificaciones["score"].dropna()

    if not notas.between(0, 100).all():

        raise ValueError(
            "Existen puntuaciones fuera de rango."
        )

    if not evaluaciones[
        "weight"
    ].between(0, 100).all():

        raise ValueError(
            "Existen ponderaciones inválidas."
        )

    fechas = evaluaciones["date"].dropna()

    if (
        fechas.lt(0) |
        fechas.mod(1).ne(0)
    ).any():

        raise ValueError(
            "Existen fechas programadas inválidas."
        )

    resultados_validos = [
        "Pass",
        "Distinction",
        "Fail",
        "Withdrawn"
    ]

    if not estudiantes[
        "final_result"
    ].isin(resultados_validos).all():

        raise ValueError(
            "Existen resultados académicos inválidos."
        )

    print("Validaciones completadas correctamente.")


# ==================================================
# UNIÓN DE TABLAS
# ==================================================

def unir_datos(
    estudiantes,
    calificaciones,
    evaluaciones
):

    mostrar_seccion(
        "3. UNIÓN DE TABLAS"
    )

    datos = calificaciones.merge(
        evaluaciones[
            [
                "id_assessment",
                "code_module",
                "code_presentation",
                "date",
                "weight"
            ]
        ],
        on="id_assessment",
        how="left",
        validate="many_to_one",
        indicator=True
    )

    if datos["_merge"].ne("both").any():

        raise ValueError(
            "Existen calificaciones sin evaluación."
        )

    datos = datos.drop(columns="_merge")

    datos = datos.merge(
        estudiantes[CLAVE_ESTUDIANTE],
        on=CLAVE_ESTUDIANTE,
        how="left",
        validate="many_to_one",
        indicator=True
    )

    if datos["_merge"].ne("both").any():

        raise ValueError(
            "Existen calificaciones sin inscripción."
        )

    datos = datos.drop(columns="_merge")

    print(
        "Registros después de las uniones:",
        len(datos)
    )

    return datos


# ==================================================
# FILTRADO TEMPORAL
# ==================================================

def filtrar_entregas(datos):

    mostrar_seccion(
        f"4. FILTRADO HASTA EL DÍA {DIA_CORTE}"
    )

    tempranas = datos[
        datos["date_submitted"].between(
            0,
            DIA_CORTE
        ) &
        datos["is_banked"].eq(0)
    ].copy()

    print(
        "Entregas tempranas no transferidas:",
        len(tempranas)
    )

    print(
        "Entregas con puntuación original:",
        tempranas["score"].notna().sum()
    )

    print(
        "Evaluaciones programadas después del corte:",
        tempranas["date"].gt(DIA_CORTE).sum()
    )

    print(
        "Evaluaciones sin fecha programada:",
        tempranas["date"].isna().sum()
    )

    nota_utilizable = (
        tempranas["score"].notna() &
        tempranas["date"].notna() &
        tempranas["date"].between(
            0,
            DIA_CORTE
        )
    )

    tempranas["score_utilizable"] = (
        tempranas["score"].where(
            nota_utilizable
        )
    )

    print(
        "Puntuaciones utilizables:",
        tempranas["score_utilizable"]
        .notna()
        .sum()
    )

    print(
        "Puntuaciones no utilizables:",
        tempranas["score_utilizable"]
        .isna()
        .sum()
    )

    return tempranas


# ==================================================
# CONVERSIÓN A ESCALA CHILENA
# ==================================================

def convertir_calificaciones(datos):

    mostrar_seccion(
        "5. CONVERSIÓN DE CALIFICACIONES"
    )

    datos = datos.copy()

    puntajes = datos["score_utilizable"]

    datos["nota_chilena"] = np.where(
        puntajes.le(40),
        1 + (3 * puntajes / 40),
        4 + (3 * (puntajes - 40) / 60)
    )

    datos["nota_chilena"] = (
        datos["nota_chilena"].round(2)
    )

    notas_validas = datos[
        "nota_chilena"
    ].dropna()

    if not notas_validas.between(1, 7).all():

        raise ValueError(
            "La conversión produjo notas inválidas."
        )

    print(
        "Calificaciones convertidas:",
        len(notas_validas)
    )

    print("\nEstadísticas de notas convertidas:")

    print(
        notas_validas.describe().to_string()
    )

    return datos


# ==================================================
# CONSTRUCCIÓN DE VARIABLES PREDICTIVAS
# ==================================================

def construir_variables(datos):

    mostrar_seccion(
        "6. CONSTRUCCIÓN DE VARIABLES PREDICTIVAS"
    )

    resumen = datos.groupby(
        CLAVE_ESTUDIANTE,
        as_index=False
    ).agg(

        promedio_dia_60=(
            "nota_chilena",
            "mean"
        ),

        evaluaciones_entregadas=(
            "id_assessment",
            "count"
        ),

        calificaciones_conocidas=(
            "nota_chilena",
            "count"
        ),

        ponderacion_entregada=(
            "weight",
            "sum"
        )
    )

    resumen["calificaciones_desconocidas"] = (
        resumen["evaluaciones_entregadas"] -
        resumen["calificaciones_conocidas"]
    )

    print(
        "Inscripciones con entregas:",
        len(resumen)
    )

    print("\nPrimeros registros:")

    print(
        resumen.head().to_string(index=False)
    )

    return resumen


# ==================================================
# INCORPORACIÓN DE ESTUDIANTES SIN ENTREGAS
# ==================================================

def incorporar_estudiantes(
    estudiantes,
    resumen
):

    mostrar_seccion(
        "7. INCORPORACIÓN DE TODAS LAS INSCRIPCIONES"
    )

    datos = estudiantes[
        CLAVE_ESTUDIANTE + [
            "num_of_prev_attempts",
            "final_result"
        ]
    ].merge(
        resumen,
        on=CLAVE_ESTUDIANTE,
        how="left",
        validate="one_to_one"
    )

    columnas_cero = [
        "evaluaciones_entregadas",
        "calificaciones_conocidas",
        "calificaciones_desconocidas",
        "ponderacion_entregada"
    ]

    datos[columnas_cero] = (
        datos[columnas_cero].fillna(0)
    )

    columnas_enteras = [
        "evaluaciones_entregadas",
        "calificaciones_conocidas",
        "calificaciones_desconocidas",
        "num_of_prev_attempts"
    ]

    datos[columnas_enteras] = (
        datos[columnas_enteras].astype(int)
    )

    print(
        "Inscripciones totales:",
        len(datos)
    )

    print(
        "Inscripciones sin entregas:",
        datos["evaluaciones_entregadas"]
        .eq(0)
        .sum()
    )

    print(
        "Inscripciones sin promedio disponible:",
        datos["promedio_dia_60"]
        .isna()
        .sum()
    )

    return datos


# ==================================================
# CONSTRUCCIÓN DE LA VARIABLE OBJETIVO
# ==================================================

def construir_objetivo(datos):

    mostrar_seccion(
        "8. CONSTRUCCIÓN DE LA VARIABLE OBJETIVO"
    )

    retirados = datos[
        "final_result"
    ].eq("Withdrawn").sum()

    datos = datos[
        datos["final_result"].isin([
            "Pass",
            "Distinction",
            "Fail"
        ])
    ].copy()

    datos[VARIABLE_OBJETIVO] = (
        datos["final_result"]
        .eq("Fail")
        .astype(int)
    )

    print(
        "Registros retirados excluidos:",
        retirados
    )

    print(
        "Registros finales:",
        len(datos)
    )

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

    print("\nDistribución porcentual:")

    porcentajes = (
        datos[VARIABLE_OBJETIVO]
        .value_counts(normalize=True)
        .sort_index() * 100
    )

    print(
        porcentajes.round(2).to_string()
    )

    return datos


# ==================================================
# VALIDACIÓN DEL DATASET FINAL
# ==================================================

def validar_dataset(datos):

    mostrar_seccion(
        "9. VALIDACIÓN DEL DATASET FINAL"
    )

    validar_clave(
        datos,
        CLAVE_ESTUDIANTE,
        "dataset final"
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
            "El dataset no contiene ambas clases."
        )

    notas = datos[
        "promedio_dia_60"
    ].dropna()

    if not notas.between(1, 7).all():

        raise ValueError(
            "Promedios fuera del rango 1-7."
        )

    columnas_no_negativas = [
        "evaluaciones_entregadas",
        "calificaciones_conocidas",
        "calificaciones_desconocidas",
        "ponderacion_entregada",
        "num_of_prev_attempts"
    ]

    for columna in columnas_no_negativas:

        if datos[columna].isna().any():

            raise ValueError(
                f"Valores nulos en {columna}."
            )

        if datos[columna].lt(0).any():

            raise ValueError(
                f"Valores negativos en {columna}."
            )

    suma_calificaciones = (
        datos["calificaciones_conocidas"] +
        datos["calificaciones_desconocidas"]
    )

    if not suma_calificaciones.eq(
        datos["evaluaciones_entregadas"]
    ).all():

        raise ValueError(
            "Inconsistencia en el número de entregas."
        )

    sin_calificaciones = datos[
        "calificaciones_conocidas"
    ].eq(0)

    sin_promedio = datos[
        "promedio_dia_60"
    ].isna()

    if not sin_calificaciones.eq(
        sin_promedio
    ).all():

        raise ValueError(
            "Inconsistencia en los promedios."
        )

    sin_entregas = datos[
        "evaluaciones_entregadas"
    ].eq(0)

    if datos.loc[
        sin_entregas,
        "ponderacion_entregada"
    ].ne(0).any():

        raise ValueError(
            "Ponderación inválida sin entregas."
        )

    print(
        "Registros sin entregas:",
        sin_entregas.sum()
    )

    print(
        "Registros sin promedio:",
        sin_promedio.sum()
    )

    print(
        "Registros con ponderación superior a 100:",
        datos["ponderacion_entregada"]
        .gt(100)
        .sum()
    )

    print("\nValores nulos por variable:")

    print(
        datos[VARIABLES_PREDICTIVAS]
        .isna()
        .sum()
        .to_string()
    )

    print("\nEstadísticas descriptivas:")

    print(
        datos[VARIABLES_PREDICTIVAS]
        .describe()
        .round(2)
        .to_string()
    )

    print("\nDataset validado correctamente.")


# ==================================================
# GUARDADO DEL DATASET
# ==================================================

def guardar_dataset(datos):

    mostrar_seccion(
        "10. GUARDADO DEL DATASET"
    )

    RESULTADOS_DIR.mkdir(
        parents=True,
        exist_ok=True
    )

    columnas_finales = (
        CLAVE_ESTUDIANTE +
        VARIABLES_PREDICTIVAS +
        [VARIABLE_OBJETIVO]
    )

    datos_finales = datos[
        columnas_finales
    ].copy()

    datos_finales.to_csv(
        ARCHIVO_SALIDA,
        index=False,
        encoding="utf-8"
    )

    print(
        "Archivo generado:",
        ARCHIVO_SALIDA
    )

    print(
        "Registros:",
        len(datos_finales)
    )

    print(
        "Columnas:",
        len(datos_finales.columns)
    )

    print("\nVariables predictivas:")

    for variable in VARIABLES_PREDICTIVAS:

        print(f" - {variable}")

    print(
        "\nVariable objetivo:",
        VARIABLE_OBJETIVO
    )


# ==================================================
# EJECUCIÓN PRINCIPAL
# ==================================================

def main():

    mostrar_seccion(
        "ACADEMIA - PREPARACIÓN DEL DATASET OULAD"
    )

    print(f"Día de corte: {DIA_CORTE}")

    (
        estudiantes,
        calificaciones,
        evaluaciones
    ) = cargar_datos()

    validar_datos(
        estudiantes,
        calificaciones,
        evaluaciones
    )

    datos = unir_datos(
        estudiantes,
        calificaciones,
        evaluaciones
    )

    datos = filtrar_entregas(datos)

    datos = convertir_calificaciones(datos)

    resumen = construir_variables(datos)

    dataset = incorporar_estudiantes(
        estudiantes,
        resumen
    )

    dataset = construir_objetivo(dataset)

    validar_dataset(dataset)

    guardar_dataset(dataset)

    mostrar_seccion(
        "PREPARACIÓN FINALIZADA CORRECTAMENTE"
    )

    print(
        "Los archivos originales no fueron modificados."
    )


if __name__ == "__main__":

    main()
