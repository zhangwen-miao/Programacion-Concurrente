#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>

/* Longitud máxima de línea reservada según el enunciado (511 bytes + '\0') */
#define MAX_LINE_LEN 512
/* Número fijo de medidas horarias por fila (H01 a H24) */
#define NUM_HORAS 24

/*
 * Estructura que representa una fila del catálogo (pareja estación-contaminante).
 * Cada entrada se identifica por un ID consecutivo entre 0 y K-1.
 */
typedef struct {
    int id;
    char *codi_eoi;
    char *estacion;
    char *magnitud;
    char *contaminante;
    char *unidad;
} EntradaCatalogo;

/*
 * Contenedor dinámico con todas las entradas válidas de catalogo.csv.
 */
typedef struct {
    EntradaCatalogo *items;
    size_t num_items;
} Catalogo;

/*
 * Estructura acumuladora de estadísticas para un ID concreto.
 * Almacena los extremos (mínimo y máximo) junto con su fecha y hora,
 * así como los contadores de medidas presentes y ausentes.
 */
typedef struct {
    /* True si apareció al menos una fila con este ID */
    bool visto;
    /* Contador de medidas numéricas válidas (incluye 0) */
    size_t presentes;
    /* Contador de campos horarios vacíos */
    size_t ausentes;
    double min_val;
    /* Formato "AAAA-MM-DD\0" */
    char fecha_min[11];
    /* Etiqueta horaria de 1 a 24 */ 
    int hora_min;      
    double max_val;
    char fecha_max[11];
    int hora_max;
} EstadisticaID;

typedef struct {
    int id;
    char fecha[11];
    double valores[NUM_HORAS];
    bool es_presente[NUM_HORAS];
} RegistroParseado;

/* Gestión del catálogo y memoria de estadísticas */
Catalogo *cargar_catalogo(const char *ruta);
void liberar_catalogo(Catalogo *cat);
EstadisticaID *inicializar_estadisticas(size_t num_ids);

/* Análisis de líneas, actualización de extremos e impresión TSV */
bool parsear_linea(const char *linea, size_t num_linea, size_t max_ids,
                   RegistroParseado *reg, bool reportar_error);
void actualizar_estadistica(EstadisticaID *st, const RegistroParseado *reg);
void imprimir_resultados(const Catalogo *cat, const EstadisticaID *stats);

#endif