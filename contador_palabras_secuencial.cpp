/*
 * Trabajo Final: Implementacion de Programacion Paralela
 * Problema 1: Contador de Palabras - Modalidad Secuencial
 * Integrantes:
 *   - Gutierrez Hurtado Argenis Adan
 *   - Rubio Calderon Gerardo Josue
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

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
        hash = ((hash << 5) + hash) + c;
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
    printf("=== CONTADOR DE PALABRAS: MODALIDAD SECUENCIAL ===\n");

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

    Entrada* tabla = (Entrada*)calloc(TABLE_SIZE, sizeof(Entrada));

    LARGE_INTEGER freq, t_inicio, t_fin;
    QueryPerformanceFrequency(&freq);

    // --- INICIO PROCESAMIENTO ---
    QueryPerformanceCounter(&t_inicio);

    char buffer_pal[MAX_WORD];
    size_t i = 0;

    while (i < leidos) {
        while (i < leidos && esSeparador(texto[i])) i++;
        if (i >= leidos) break;

        int len = 0;
        while (i < leidos && !esSeparador(texto[i])) {
            if (len < MAX_WORD - 1) buffer_pal[len++] = texto[i];
            i++;
        }
        buffer_pal[len] = '\0';
        insertarPalabra(tabla, buffer_pal, 1);
    }

    QueryPerformanceCounter(&t_fin);
    // --- FIN PROCESAMIENTO ---

    double tiempo = (double)(t_fin.QuadPart - t_inicio.QuadPart) / (double)freq.QuadPart;

    int unicas = 0, total_palabras = 0;
    for (int j = 0; j < TABLE_SIZE; j++) {
        if (tabla[j].conteo > 0) {
            unicas++;
            total_palabras += tabla[j].conteo;
        }
    }

    Entrada* resultados = (Entrada*)malloc(unicas * sizeof(Entrada));
    int k = 0;
    for (int j = 0; j < TABLE_SIZE; j++) {
        if (tabla[j].conteo > 0) resultados[k++] = tabla[j];
    }
    qsort(resultados, unicas, sizeof(Entrada), compararEntradas);

    printf("\n--- FRECUENCIA DE PALABRAS ---\n");
    for (int j = 0; j < unicas; j++) {
        printf("%-18s : %d\n", resultados[j].palabra, resultados[j].conteo);
    }
    printf("------------------------------\n");
    printf("Hilos utilizados:        1 (Secuencial)\n");
    printf("Palabras unicas:         %d\n", unicas);
    printf("Total palabras contadas: %d\n", total_palabras);
    printf("Tiempo procesamiento:    %.6f segundos\n", tiempo);
    printf("Integrantes: Gutierrez Hurtado Argenis Adan, Rubio Calderon Gerardo Josue\n");

    free(resultados);
    free(tabla);
    free(texto);
    return 0;
}
