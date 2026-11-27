#include "common.h"
#include <string.h>

/*
 * Programa principal de la versión secuencial.
 * Lee el catálogo en memoria y procesa el fichero de medidas en una única pasada
 * línea a línea sin cargarlo completo en RAM.
 */
int main(int argc, char *argv[]) {
    /* Validación estricta del número de argumentos de línea de órdenes */
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <catalogo.csv> <medidas.csv>\n", argv[0]);
        return EXIT_FAILURE;
    }

    /* Carga en memoria del catálogo de estaciones y contaminantes */
    Catalogo *cat = cargar_catalogo(argv[1]);
    if (!cat) {
        return EXIT_FAILURE;
    }

    /* Apertura del fichero de medidas en modo lectura */
    FILE *fp = fopen(argv[2], "r");
    if (!fp) {
        fprintf(stderr, "Error: no se pudo abrir el fichero de medidas '%s'\n", argv[2]);
        liberar_catalogo(cat);
        return EXIT_FAILURE;
    }

    /* Inicialización del vector de estadísticas (una entrada por cada ID del catálogo) */
    EstadisticaID *stats = inicializar_estadisticas(cat->num_items);
    if (!stats) {
        fclose(fp);
        liberar_catalogo(cat);
        return EXIT_FAILURE;
    }

    char linea[MAX_LINE_LEN];
    size_t num_linea = 0;

    /* Lectura y descarte de la línea 1 (cabecera del CSV de medidas) */
    if (!fgets(linea, sizeof(linea), fp)) {
        fprintf(stderr, "Error en linea 1: fichero de medidas vacio\n");
        free(stats);
        fclose(fp);
        liberar_catalogo(cat);
        return EXIT_FAILURE;
    }
    num_linea = 1;

    /* Bucle principal: lectura secuencial, validación, parseo y actualización */
    RegistroParseado reg;
    while (fgets(linea, sizeof(linea), fp)) {
        num_linea++;
        /* Verificar que la línea no exceda el búfer máximo de 512 bytes */
        if (strchr(linea, '\n') == NULL && !feof(fp)) {
            fprintf(stderr, "Error en linea %zu: supera el limite de %d bytes\n", num_linea, MAX_LINE_LEN - 1);
            free(stats);
            fclose(fp);
            liberar_catalogo(cat);
            return EXIT_FAILURE;
        }

        /* Parsear los 26 campos de la línea y reportar error exacto si está malformada */
        if (!parsear_linea(linea, num_linea, cat->num_items, &reg, true)) {
            free(stats);
            fclose(fp);
            liberar_catalogo(cat);
            return EXIT_FAILURE;
        }

        /* Actualizar estadísticas acumuladas del ID correspondiente */
        actualizar_estadistica(&stats[reg.id], &reg);
    }

    fclose(fp);

    /* Impresión de resultados en formato TSV y liberación de recursos */
    imprimir_resultados(cat, stats);

    free(stats);
    liberar_catalogo(cat);
    return EXIT_SUCCESS;
}