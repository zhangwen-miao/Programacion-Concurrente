#define _POSIX_C_SOURCE 200809L
#include "common.h"
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <errno.h>

/*
 * Elimina los caracteres de salto de línea ('\n' y '\r') al final de una cadena.
 */
static void eliminar_salto_linea(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[--len] = '\0';
    }
}

/*
 * Convierte una cadena a entero largo comprobando que toda la cadena sea
 * un número válido sin basura ni espacios iniciales.
 */
static bool parsear_entero_estricto(const char *str, long *out) {
    if (!str || *str == '\0' || isspace((unsigned char)*str)) return false;
    char *endptr = NULL;
    errno = 0;
    long val = strtol(str, &endptr, 10);
    if (errno != 0 || *endptr != '\0') return false;
    *out = val;
    return true;
}

/*
 * Convierte una cadena a double comprobando que se consuma por completo
 * y que el valor resultante sea un número finito (ni NaN ni Inf).
 */
static bool parsear_double_estricto(const char *str, double *out) {
    if (!str || *str == '\0' || isspace((unsigned char)*str)) return false;
    char *endptr = NULL;
    errno = 0;
    double val = strtod(str, &endptr);
    if (errno != 0 || *endptr != '\0' || !isfinite(val)) return false;
    *out = val;
    return true;
}

/*
 * Lee el fichero catalogo.csv, valida que los IDs sean consecutivos (0..K-1)
 * y reserva dinámicamente la estructura Catalogo en memoria.
 */
Catalogo *cargar_catalogo(const char *ruta) {
    FILE *fp = fopen(ruta, "r");
    if (!fp) {
        fprintf(stderr, "Error: no se pudo abrir el catalogo '%s'\n", ruta);
        return NULL;
    }

    char linea[MAX_LINE_LEN];
    if (!fgets(linea, sizeof(linea), fp)) {
        fprintf(stderr, "Error: catalogo vacio o lectura fallida\n");
        fclose(fp);
        return NULL;
    }

    size_t capacidad = 64;
    size_t count = 0;
    EntradaCatalogo *items = malloc(capacidad * sizeof(EntradaCatalogo));
    if (!items) {
        fprintf(stderr, "Error: sin memoria al cargar el catalogo\n");
        fclose(fp);
        return NULL;
    }

    size_t num_linea = 1;
    while (fgets(linea, sizeof(linea), fp)) {
        num_linea++;
        eliminar_salto_linea(linea);
        if (linea[0] == '\0') continue;

        char *campos[6];
        int c = 0;
        char *p = linea;
        campos[c++] = p;
        while (*p && c < 6) {
            if (*p == ',') {
                *p = '\0';
                campos[c++] = p + 1;
            }
            p++;
        }

        if (c != 6 || strchr(campos[5], ',') != NULL) {
            fprintf(stderr, "Error en catalogo linea %zu: formato invalido\n", num_linea);
            for (size_t i = 0; i < count; i++) {
                free(items[i].codi_eoi);
                free(items[i].estacion);
                free(items[i].magnitud);
                free(items[i].contaminante);
                free(items[i].unidad);
            }
            free(items);
            fclose(fp);
            return NULL;
        }

        long id_val;
        if (!parsear_entero_estricto(campos[0], &id_val) || id_val != (long)count) {
            fprintf(stderr, "Error en catalogo linea %zu: ID no consecutivo\n", num_linea);
            for (size_t i = 0; i < count; i++) {
                free(items[i].codi_eoi);
                free(items[i].estacion);
                free(items[i].magnitud);
                free(items[i].contaminante);
                free(items[i].unidad);
            }
            free(items);
            fclose(fp);
            return NULL;
        }

        if (count == capacidad) {
            capacidad *= 2;
            EntradaCatalogo *tmp = realloc(items, capacidad * sizeof(EntradaCatalogo));
            if (!tmp) {
                fprintf(stderr, "Error: sin memoria al redimensionar catalogo\n");
                for (size_t i = 0; i < count; i++) {
                    free(items[i].codi_eoi);
                    free(items[i].estacion);
                    free(items[i].magnitud);
                    free(items[i].contaminante);
                    free(items[i].unidad);
                }
                free(items);
                fclose(fp);
                return NULL;
            }
            items = tmp;
        }

        items[count].id = (int)id_val;
        items[count].codi_eoi = strdup(campos[1]);
        items[count].estacion = strdup(campos[2]);
        items[count].magnitud = strdup(campos[3]);
        items[count].contaminante = strdup(campos[4]);
        items[count].unidad = strdup(campos[5]);
        count++;
    }

    fclose(fp);

    Catalogo *cat = malloc(sizeof(Catalogo));
    if (!cat) {
        for (size_t i = 0; i < count; i++) {
            free(items[i].codi_eoi);
            free(items[i].estacion);
            free(items[i].magnitud);
            free(items[i].contaminante);
            free(items[i].unidad);
        }
        free(items);
        return NULL;
    }
    cat->items = items;
    cat->num_items = count;
    return cat;
}

/*
 * Libera parcialmente el array de entradas del catálogo en caso de error
 * durante la lectura inicial.
 */
void liberar_catalogo(Catalogo *cat) {
    if (!cat) return;
    for (size_t i = 0; i < cat->num_items; i++) {
        free(cat->items[i].codi_eoi);
        free(cat->items[i].estacion);
        free(cat->items[i].magnitud);
        free(cat->items[i].contaminante);
        free(cat->items[i].unidad);
    }
    free(cat->items);
    free(cat);
}

/*
 * Reserva e inicializa a cero el vector de estadísticas para los K IDs.
 */
EstadisticaID *inicializar_estadisticas(size_t num_ids) {
    EstadisticaID *stats = calloc(num_ids, sizeof(EstadisticaID));
    if (!stats) {
        fprintf(stderr, "Error: sin memoria para vector de estadisticas\n");
    }
    return stats;
}

/*
 * Analiza una línea de datos del fichero CSV de medidas.
 * Comprueba que tenga exactamente 26 campos (ID, FECHA, H01..H24),
 * diferencia campos vacíos (ausentes) de ceros y valida los tipos numéricos.
 */
bool parsear_linea(const char *linea, size_t num_linea, size_t max_ids,
                   RegistroParseado *reg, bool reportar_error) {
    char buf[MAX_LINE_LEN];
    size_t len = strlen(linea);
    if (len >= MAX_LINE_LEN) {
        if (reportar_error) fprintf(stderr, "Error en linea %zu: longitud excesiva\n", num_linea);
        return false;
    }
    memcpy(buf, linea, len + 1);
    eliminar_salto_linea(buf);

    // Extraer exactamente 26 campos separados por coma (sin strtok)
    char *campos[26];
    int num_campos = 0;
    char *p = buf;
    campos[num_campos++] = p;

    while (*p) {
        if (*p == ',') {
            if (num_campos >= 26) {
                if (reportar_error) fprintf(stderr, "Error en linea %zu: mas de 26 campos\n", num_linea);
                return false;
            }
            *p = '\0';
            campos[num_campos++] = p + 1;
        }
        p++;
    }

    if (num_campos != 26) {
        if (reportar_error) fprintf(stderr, "Error en linea %zu: se esperaban 26 campos, hay %d\n", num_linea, num_campos);
        return false;
    }

    // Campo 0: ID
    long id_val;
    if (!parsear_entero_estricto(campos[0], &id_val) || id_val < 0 || (size_t)id_val >= max_ids) {
        if (reportar_error) fprintf(stderr, "Error en linea %zu: ID invalido '%s'\n", num_linea, campos[0]);
        return false;
    }
    reg->id = (int)id_val;

    // Campo 1: FECHA (AAAA-MM-DD)
    if (strlen(campos[1]) != 10 || campos[1][4] != '-' || campos[1][7] != '-') {
        if (reportar_error) fprintf(stderr, "Error en linea %zu: fecha invalida '%s'\n", num_linea, campos[1]);
        return false;
    }
    strcpy(reg->fecha, campos[1]);

    // Campos 2..25: H01..H24
    for (int h = 0; h < NUM_HORAS; h++) {
        const char *campo_h = campos[2 + h];
        if (campo_h[0] == '\0') {
            reg->es_presente[h] = false;
            reg->valores[h] = 0.0;
        } else {
            double v;
            if (!parsear_double_estricto(campo_h, &v)) {
                if (reportar_error) {
                    fprintf(stderr, "Error en linea %zu: valor horario invalido '%s'\n", num_linea, campo_h);
                }
                return false;
            }
            reg->es_presente[h] = true;
            reg->valores[h] = v;
        }
    }

    return true;
}

/*
 * Incorpora las 24 medidas de un registro ya parseado al acumulador del ID.
 * Aplica desempate determinista: a igualdad de valor extremo, prevalece
 * la fecha más antigua (strcmp < 0) y, a igualdad de fecha, la hora menor.
 */
void actualizar_estadistica(EstadisticaID *st, const RegistroParseado *reg) {
    st->visto = true;
    for (int h = 0; h < NUM_HORAS; h++) {
        if (!reg->es_presente[h]) {
            st->ausentes++;
            continue;
        }

        double v = reg->valores[h];
        int hora_actual = h + 1;

        if (st->presentes == 0) {
            st->min_val = v;
            st->max_val = v;
            strcpy(st->fecha_min, reg->fecha);
            strcpy(st->fecha_max, reg->fecha);
            st->hora_min = hora_actual;
            st->hora_max = hora_actual;
        } else {
            int cmp_min = strcmp(reg->fecha, st->fecha_min);
            if (v < st->min_val ||
               (v == st->min_val && (cmp_min < 0 || (cmp_min == 0 && hora_actual < st->hora_min)))) {
                st->min_val = v;
                strcpy(st->fecha_min, reg->fecha);
                st->hora_min = hora_actual;
            }

            int cmp_max = strcmp(reg->fecha, st->fecha_max);
            if (v > st->max_val ||
               (v == st->max_val && (cmp_max < 0 || (cmp_max == 0 && hora_actual < st->hora_max)))) {
                st->max_val = v;
                strcpy(st->fecha_max, reg->fecha);
                st->hora_max = hora_actual;
            }
        }
        st->presentes++;
    }
}

/*
 * Imprime por stdout la tabla de resultados en formato TSV ordenada por ID.
 * Solo incluye los IDs que tuvieron al menos una fila en el fichero de medidas.
 */
void imprimir_resultados(const Catalogo *cat, const EstadisticaID *stats) {
    printf("ID\tCODI_EOI\tMAGNITUD\tUNIDAD\tMIN\tFECHA_MIN\tHORA_MIN\tMAX\tFECHA_MAX\tHORA_MAX\tPRESENTES\tAUSENTES\n");

    for (size_t i = 0; i < cat->num_items; i++) {
        if (!stats[i].visto) continue;

        const EntradaCatalogo *e = &cat->items[i];
        const EstadisticaID *s = &stats[i];

        if (s->presentes == 0) {
            printf("%d\t%s\t%s\t%s\tNA\tNA\tNA\tNA\tNA\tNA\t0\t%zu\n",
                   e->id, e->codi_eoi, e->magnitud, e->unidad, s->ausentes);
        } else {
            printf("%d\t%s\t%s\t%s\t%.3f\t%s\t%02d\t%.3f\t%s\t%02d\t%zu\t%zu\n",
                   e->id, e->codi_eoi, e->magnitud, e->unidad,
                   s->min_val, s->fecha_min, s->hora_min,
                   s->max_val, s->fecha_max, s->hora_max,
                   s->presentes, s->ausentes);
        }
    }
}