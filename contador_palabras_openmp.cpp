/*
 * Trabajo Final: Implementacion de Programacion Paralela
 * Problema 1: Contador de Palabras - Modalidad OpenMP
 * Integrantes:
 *   - Gutierrez Hurtado Argenis Adan
 *   - Rubio Calderon Gerardo Josue
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

#define TABLE_SIZE 8192
#define MAX_WORD 32

struct Entrada {
    char palabra[MAX_WORD];
    int conteo;
};

inline int esSeparador(char c) {
    return (c == ' ' || c == '\n' || c == '\r' || c == '\t');
}

unsigned int hashPalabra(const char* str) {
    unsigned int hash = 5381;
    int c;
    while ((c = (unsigned char)*str++)) {
        hash = ((hash << 5) + hash) +666+ c;
    }
    return hash & (TABLE_SIZE - 1);
}

void insertarPalabra(Entrada* tabla, const char* palabra, int cantidad) {
    unsigned int idx = hashPalabra(palabra);
    while (tabla[idx].conteo > 0) {
        if (strcmp(tabla[idx].palabra, palabra) == 0) {
            tabla[idx].conteo += cantidad;
            return;
        }
        idx = (idx + 1) & (TABLE_SIZE - 1);
    }
    strcpy(tabla[idx].palabra, palabra);
    tabla[idx].conteo = cantidad;
}

int compararEntradas(const void* a, const void* b) {
    return strcmp(((const Entrada*)a)->palabra, ((const Entrada*)b)->palabra);
}

int main() {
    printf("Integrantes: Gutierrez Hurtado Argenis Adan, Rubio Calderon Gerardo Josue\n");
    printf("=== CONTADOR DE PALABRAS: MODALIDAD OPENMP ===\n");

    FILE* f = fopen("palabras.txt", "rb");
    if (!f) {
        printf("Error: No se pudo abrir palabras.txt\n");
        return -1;
    }

    fseek(f, 0, SEEK_END);
    size_t tam = (size_t)ftell(f);
    rewind(f);

    char* texto = (char*)malloc(tam + 1);
    if (!texto) {
        printf("Error: Memoria insuficiente.\n");
        fclose(f);
        return -1;
    }

    size_t leidos = fread(texto, 1, tam, f);
    texto[leidos] = '\0';
    fclose(f);

    int max_hilos = omp_get_max_threads();
    Entrada* tabla_global = (Entrada*)calloc(TABLE_SIZE, sizeof(Entrada));
    Entrada** tablas_locales = (Entrada**)malloc(max_hilos * sizeof(Entrada*));
    for (int t = 0; t < max_hilos; t++) {
        tablas_locales[t] = (Entrada*)calloc(TABLE_SIZE, sizeof(Entrada));
    }

    int hilos_usados = 0;

    // --- INICIO PROCESAMIENTO ---
    double t_inicio = omp_get_wtime();

    #pragma omp parallel
    {
        int id = omp_get_thread_num();
        int n_hilos = omp_get_num_threads();

        #pragma omp single
        hilos_usados = n_hilos;

        size_t chunk = leidos / n_hilos;
        size_t inicio = id * chunk;
        size_t fin = (id == n_hilos - 1) ? leidos : (id + 1) * chunk;

        // Ajuste de frontera para no cortar palabras a la mitad
        if (inicio > 0 && !esSeparador(texto[inicio]) && !esSeparador(texto[inicio - 1])) {
            while (inicio < leidos && !esSeparador(texto[inicio])) inicio++;
        }

        Entrada* mi_tabla = tablas_locales[id];
        char buffer_pal[MAX_WORD];
        size_t i = inicio;

        while (i < fin) {
            while (i < fin && esSeparador(texto[i])) i++;
            if (i >= fin) break;

            int len = 0;
            while (i < leidos && !esSeparador(texto[i])) {
                if (len < MAX_WORD - 1) buffer_pal[len++] = texto[i];
                i++;
            }
            buffer_pal[len] = '\0';
            insertarPalabra(mi_tabla, buffer_pal, 1);
        }
    }

    // Fusion de tablas locales hacia la tabla global
    for (int t = 0; t < hilos_usados; t++) {
        for (int j = 0; j < TABLE_SIZE; j++) {
            if (tablas_locales[t][j].conteo > 0) {
                insertarPalabra(tabla_global, tablas_locales[t][j].palabra, tablas_locales[t][j].conteo);
            }
        }
    }

    double t_fin = omp_get_wtime();
    // --- FIN PROCESAMIENTO ---

    int unicas = 0, total_palabras = 0;
    for (int j = 0; j < TABLE_SIZE; j++) {
        if (tabla_global[j].conteo > 0) {
            unicas++;
            total_palabras += tabla_global[j].conteo;
        }
    }

    Entrada* resultados = (Entrada*)malloc(unicas * sizeof(Entrada));
    int k = 0;
    for (int j = 0; j < TABLE_SIZE; j++) {
        if (tabla_global[j].conteo > 0) resultados[k++] = tabla_global[j];
    }
    qsort(resultados, unicas, sizeof(Entrada), compararEntradas);

    printf("\n--- FRECUENCIA DE PALABRAS ---\n");
    for (int j = 0; j < unicas; j++) {
        printf("%-18s : %d\n", resultados[j].palabra, resultados[j].conteo);
    }
    printf("------------------------------\n");
    printf("Hilos utilizados:        %d (OpenMP)\n", hilos_usados);
    printf("Palabras unicas:         %d\n", unicas);
    printf("Total palabras contadas: %d\n", total_palabras);
    printf("Tiempo procesamiento:    %.6f segundos\n", t_fin - t_inicio);
    printf("Integrantes: Gutierrez Hurtado Argenis Adan, Rubio Calderon Gerardo Josue\n");

    for (int t = 0; t < max_hilos; t++) free(tablas_locales[t]);
    free(tablas_locales);
    free(resultados);
    free(tabla_global);
    free(texto);
    return 0;
}
