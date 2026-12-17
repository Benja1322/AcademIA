
from pathlib import Path

import pandas as pd


# ==================================================
# CONFIGURACIÓN
# ==================================================

BASE_DIR = Path(__file__).resolve().parent.parent

DATOS_DIR = BASE_DIR / "datos"

DIA_CORTE = 60

ARCHIVOS = {
    "estudiantes": DATOS_DIR / "studentInfo.csv",
    "calificaciones": DATOS_DIR / "studentAssessment.csv",
    "evaluaciones": DATOS_DIR / "assessments.csv"
}

CLAVE_ESTUDIANTE = [
    "id_student",
    "code_module",
    "code_presentation"
]

COLUMNAS_REQUERIDAS = {
    "estudiantes": [
        "id_student",
        "code_module",
        "code_presentation",
        "num_of_prev_attempts",
        "studied_credits",
        "final_result"
    ],
    "calificaciones": [
        "id_assessment",
        "id_student",
        "date_submitted",
        "is_banked",
        "score"
    ],
    "evaluaciones": [
        "id_assessment",
        "code_module",
        "code_presentation",
        "assessment_type",
        "date",
        "weight"
    ]
}


# ==================================================
# FUNCIONES AUXILIARES
# ==================================================

def mostrar_seccion(titulo):

    print("\n" + "=" * 65)
    print(titulo)
    print("=" * 65)


def cargar_archivo(nombre):

    ruta = ARCHIVOS[nombre]

    if not ruta.is_file():

        raise FileNotFoundError(
            f"No se encontró el archivo: {ruta}"
        )

    datos = pd.read_csv(
        ruta,
        na_values=["?"]
    )

    faltantes = [
        columna
        for columna in COLUMNAS_REQUERIDAS[nombre]
        if columna not in datos.columns
    ]

    if faltantes:

        raise ValueError(
            f"Columnas faltantes en {ruta.name}: "
            f"{faltantes}"
        )

    return datos


def explorar_tabla(nombre, datos, clave):

    mostrar_seccion(nombre)

    print(f"Registros: {len(datos)}")
    print(f"Columnas: {len(datos.columns)}")

    print("\nListado de columnas:")
    print(datos.columns.tolist())

    print("\nTipos de datos:")
    print(datos.dtypes.to_string())

    print("\nValores nulos:")
    print(datos.isna().sum().to_string())

    print("\nRegistros completamente duplicados:")
    print(datos.duplicated().sum())

    duplicados = datos.duplicated(
        subset=clave,
        keep=False
    ).sum()

    print("\nRegistros con clave duplicada:")
    print(duplicados)

    nulos_clave = datos[clave].isna().any(
        axis=1
    ).sum()

    print("\nRegistros con clave incompleta:")
    print(nulos_clave)

    if duplicados or nulos_clave:

        raise ValueError(
            f"Problemas de integridad en {nombre}."
        )


def convertir_numerico(datos, columna):

    original = datos[columna]

    convertido = pd.to_numeric(
        original,
        errors="coerce"
    )

    invalidos = (
        original.notna() &
        convertido.isna()
    ).sum()

    print(
        f"Valores no numéricos en {columna}: "
        f"{invalidos}"
    )

    return convertido


# ==================================================
# EXPLORACIÓN DE ESTUDIANTES
# ==================================================

def explorar_estudiantes(estudiantes):

    explorar_tabla(
        "1. INFORMACIÓN DE ESTUDIANTES",
        estudiantes,
        CLAVE_ESTUDIANTE
    )

    print("\nEstudiantes únicos:")

    print(
        estudiantes["id_student"].nunique()
    )

    print("\nDistribución de resultados académicos:")

    print(
        estudiantes["final_result"]
        .value_counts(dropna=False)
        .to_string()
    )

    resultados_validos = [
        "Pass",
        "Distinction",
        "Fail",
        "Withdrawn"
    ]

    resultados_invalidos = estudiantes[
        ~estudiantes["final_result"].isin(
            resultados_validos
        )
    ]

    print("\nResultados académicos inválidos:")
    print(len(resultados_invalidos))

    print("\nEstudiantes retirados:")

    print(
        estudiantes["final_result"]
        .eq("Withdrawn")
        .sum()
    )

    print("\nRegistros candidatos al entrenamiento:")

    candidatos = estudiantes[
        estudiantes["final_result"].isin([
            "Pass",
            "Distinction",
            "Fail"
        ])
    ]

    print(len(candidatos))

    print("\nIntentos previos:")

    intentos = convertir_numerico(
        estudiantes,
        "num_of_prev_attempts"
    )

    print(intentos.describe().to_string())

    print(
        "Intentos negativos:",
        intentos.lt(0).sum()
    )

    print("\nCréditos cursados:")

    creditos = convertir_numerico(
        estudiantes,
        "studied_credits"
    )

    print(creditos.describe().to_string())

    print(
        "Créditos menores o iguales a cero:",
        creditos.le(0).sum()
    )


# ==================================================
# EXPLORACIÓN DE EVALUACIONES
# ==================================================

def explorar_evaluaciones(evaluaciones):

    explorar_tabla(
        "2. INFORMACIÓN DE EVALUACIONES",
        evaluaciones,
        ["id_assessment"]
    )

    print("\nTipos de evaluación:")

    print(
        evaluaciones["assessment_type"]
        .value_counts(dropna=False)
        .to_string()
    )

    print("\nValidación de fechas:")

    fechas = convertir_numerico(
        evaluaciones,
        "date"
    )

    print(
        "Fechas desconocidas:",
        fechas.isna().sum()
    )

    print(
        "Fechas negativas:",
        fechas.lt(0).sum()
    )

    print("\nValidación de ponderaciones:")

    pesos = convertir_numerico(
        evaluaciones,
        "weight"
    )

    pesos_invalidos = (
        pesos.notna() &
        ~pesos.between(0, 100)
    )

    print(
        "Ponderaciones fuera del rango 0-100:",
        pesos_invalidos.sum()
    )

    print(
        "Ponderaciones desconocidas:",
        pesos.isna().sum()
    )

    print("\nPonderaciones por tipo de evaluación:")

    resumen = evaluaciones.assign(
        weight=pesos
    ).groupby(
        "assessment_type"
    )["weight"].agg([
        "count",
        "min",
        "max",
        "mean"
    ])

    print(resumen.to_string())


# ==================================================
# EXPLORACIÓN DE CALIFICACIONES
# ==================================================

def explorar_calificaciones(calificaciones):

    explorar_tabla(
        "3. INFORMACIÓN DE CALIFICACIONES",
        calificaciones,
        [
            "id_assessment",
            "id_student"
        ]
    )

    print("\nValidación de puntuaciones:")

    puntuaciones = convertir_numerico(
        calificaciones,
        "score"
    )

    puntuaciones_invalidas = (
        puntuaciones.notna() &
        ~puntuaciones.between(0, 100)
    )

    print(
        "Calificaciones desconocidas:",
        puntuaciones.isna().sum()
    )

    print(
        "Calificaciones fuera del rango 0-100:",
        puntuaciones_invalidas.sum()
    )

    print("\nEstadísticas de puntuaciones:")

    print(
        puntuaciones.describe().to_string()
    )

    print("\nValidación de entregas:")

    dias = convertir_numerico(
        calificaciones,
        "date_submitted"
    )

    transferidas = convertir_numerico(
        calificaciones,
        "is_banked"
    )

    print(
        "Días de entrega desconocidos:",
        dias.isna().sum()
    )

    print(
        "Entregas con días negativos:",
        dias.lt(0).sum()
    )

    print(
        "Calificaciones transferidas:",
        transferidas.eq(1).sum()
    )

    print(
        "Calificaciones no transferidas:",
        transferidas.eq(0).sum()
    )

    print(
        "Indicadores de transferencia inválidos:",
        (~transferidas.isin([0, 1])).sum()
    )

    print(
        f"Entregas hasta el día {DIA_CORTE}, "
        "incluyendo días negativos:",
        dias.le(DIA_CORTE).sum()
    )

    entregas_validas = (
        dias.between(0, DIA_CORTE) &
        transferidas.eq(0)
    )

    print(
        f"Entregas entre los días 0 y {DIA_CORTE}, "
        "sin transferencias:",
        entregas_validas.sum()
    )


# ==================================================
# INTEGRIDAD DE LAS RELACIONES
# ==================================================

def verificar_relaciones(
    estudiantes,
    evaluaciones,
    calificaciones
):

    mostrar_seccion(
        "4. INTEGRIDAD DE LAS RELACIONES"
    )

    datos = calificaciones.merge(
        evaluaciones,
        on="id_assessment",
        how="left",
        validate="many_to_one",
        indicator=True
    )

    print(
        "\nRelación calificaciones - evaluaciones:"
    )

    print(
        datos["_merge"]
        .value_counts()
        .to_string()
    )

    if datos["_merge"].ne("both").any():

        raise ValueError(
            "Existen calificaciones sin evaluación."
        )

    datos = datos.drop(columns="_merge")

    datos = datos.merge(
        estudiantes,
        on=CLAVE_ESTUDIANTE,
        how="left",
        validate="many_to_one",
        indicator=True
    )

    print(
        "\nRelación calificaciones - estudiantes:"
    )

    print(
        datos["_merge"]
        .value_counts()
        .to_string()
    )

    if datos["_merge"].ne("both").any():

        raise ValueError(
            "Existen calificaciones sin inscripción "
            "académica correspondiente."
        )

    datos = datos.drop(columns="_merge")

    return datos


# ==================================================
# ANÁLISIS DEL CORTE TEMPORAL
# ==================================================

def explorar_corte_temporal(datos, estudiantes):

    mostrar_seccion(
        f"5. ANÁLISIS DEL DÍA {DIA_CORTE}"
    )

    datos = datos.copy()

    datos["date_submitted"] = pd.to_numeric(
        datos["date_submitted"],
        errors="coerce"
    )

    datos["date"] = pd.to_numeric(
        datos["date"],
        errors="coerce"
    )

    datos["is_banked"] = pd.to_numeric(
        datos["is_banked"],
        errors="coerce"
    )

    datos["score"] = pd.to_numeric(
        datos["score"],
        errors="coerce"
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
        "Entregas con puntuación conocida:",
        tempranas["score"].between(0, 100).sum()
    )

    print(
        "Entregas con puntuación desconocida:",
        tempranas["score"].isna().sum()
    )

    print(
        "Entregas cuya evaluación tiene fecha "
        "programada posterior al corte:",
        tempranas["date"].gt(DIA_CORTE).sum()
    )

    print(
        "Entregas sin fecha programada conocida:",
        tempranas["date"].isna().sum()
    )

    registros_con_entregas = tempranas[
        CLAVE_ESTUDIANTE
    ].drop_duplicates()

    cobertura = estudiantes[
        CLAVE_ESTUDIANTE + ["final_result"]
    ].merge(
        registros_con_entregas,
        on=CLAVE_ESTUDIANTE,
        how="left",
        validate="one_to_one",
        indicator=True
    )

    print(
        "\nInscripciones con entregas tempranas:",
        cobertura["_merge"].eq("both").sum()
    )

    print(
        "Inscripciones sin entregas tempranas:",
        cobertura["_merge"].eq("left_only").sum()
    )

    print(
        "\nCobertura según resultado académico:"
    )

    print(
        pd.crosstab(
            cobertura["final_result"],
            cobertura["_merge"]
        ).to_string()
    )


# ==================================================
# CONVERSIÓN DE ESCALA
# ==================================================

def convertir_nota_chilena(puntaje):

    if pd.isna(puntaje):

        return float("nan")

    if not 0 <= puntaje <= 100:

        raise ValueError(
            "La puntuación debe estar entre 0 y 100."
        )

    if puntaje <= 40:

        return 1 + (3 * puntaje / 40)

    return 4 + (3 * (puntaje - 40) / 60)


def verificar_conversion():

    mostrar_seccion(
        "6. VERIFICACIÓN DE CONVERSIÓN DE NOTAS"
    )

    puntajes = [
        0, 10, 20, 30, 40, 50,
        60, 70, 80, 90, 100
    ]

    for puntaje in puntajes:

        nota = convertir_nota_chilena(
            puntaje
        )

        print(
            f"Puntuación {puntaje:3d} "
            f"-> Nota {nota:.2f}"
        )

    assert convertir_nota_chilena(0) == 1
    assert convertir_nota_chilena(40) == 4
    assert convertir_nota_chilena(100) == 7

    print("\nConversión verificada correctamente.")

    print(
        "La conversión es experimental y no "
        "representa una equivalencia oficial."
    )


# ==================================================
# EJECUCIÓN PRINCIPAL
# ==================================================

def main():

    mostrar_seccion(
        "ACADEMIA - EXPLORACIÓN DEL DATASET OULAD"
    )

    print(f"Directorio de datos: {DATOS_DIR}")
    print(f"Día de corte: {DIA_CORTE}")

    estudiantes = cargar_archivo(
        "estudiantes"
    )

    evaluaciones = cargar_archivo(
        "evaluaciones"
    )

    calificaciones = cargar_archivo(
        "calificaciones"
    )

    explorar_estudiantes(estudiantes)

    explorar_evaluaciones(evaluaciones)

    explorar_calificaciones(calificaciones)

    datos = verificar_relaciones(
        estudiantes,
        evaluaciones,
        calificaciones
    )

    explorar_corte_temporal(
        datos,
        estudiantes
    )

    verificar_conversion()

    mostrar_seccion(
        "7. EXPLORACIÓN FINALIZADA"
    )

    print(
        "Los archivos originales no fueron modificados."
    )

    print(
        "Revisa los indicadores antes de preparar "
        "el dataset de entrenamiento."
    )


if __name__ == "__main__":

    main()
