/*
 * Proyecto: Trabajo_final_Contador_de_palabras
 * Integrantes del equipo:
 * - Gutierrez Hurtado Argenis Adan
 * - Rubio Calderon Gerardo Josue
 */
#define __int64 long long
#include <mpi.h>
#include <iostream>
#include <fstream>
#include <cstring>
#include <cstdlib>
#include <cctype>

using namespace std;

// Longitud maxima esperada por palabra
const int MAX_LEN = 16;
// Capacidad de la tabla hash dinamica (numero primo grande para evitar colisiones)
const int HASH_SIZE = 1000003;

struct NodoPalabra {
    char* palabra;
    int conteo;
    NodoPalabra* siguiente;
};

// Funcion hash (djb2) para cadenas de caracteres
unsigned long hashString(const char* str) {
    unsigned long hash = 5381;
    int c;
    while ((c = *str++)) {
        hash = ((hash << 5) + hash) + c;
    }
    return hash % HASH_SIZE;
}

// Limpia signos de puntuacion y convierte a minusculas
void limpiarPalabra(char* dest, const char* src) {
    int j = 0;
    for (int i = 0; src[i] != '\0' && j < MAX_LEN - 1; ++i) {
        if (isalnum((unsigned char)src[i])) {
            dest[j++] = tolower((unsigned char)src[i]);
        }
    }
    dest[j] = '\0';
}

// Inserta o actualiza la frecuencia de una palabra en la tabla hash dinamica
void insertarTablaHash(NodoPalabra** tabla, const char* palabra, int cantidad) {
    if (palabra[0] == '\0') return;
    unsigned long idx = hashString(palabra);
    NodoPalabra* actual = tabla[idx];
    while (actual != nullptr) {
        if (strcmp(actual->palabra, palabra) == 0) {
            actual->conteo += cantidad;
            return;
        }
        actual = actual->siguiente;
    }
    NodoPalabra* nuevo = new NodoPalabra;
    nuevo->palabra = new char[strlen(palabra) + 1];
    strcpy(nuevo->palabra, palabra);
    nuevo->conteo = cantidad;
    nuevo->siguiente = tabla[idx];
    tabla[idx] = nuevo;
}

// Libera toda la memoria dinamica de la tabla hash
void liberarTablaHash(NodoPalabra** tabla) {
    for (int i = 0; i < HASH_SIZE; ++i) {
        NodoPalabra* actual = tabla[i];
        while (actual != nullptr) {
            NodoPalabra* temp = actual;
            actual = actual->siguiente;
            delete[] temp->palabra;
            delete temp;
        }
    }
    delete[] tabla;
}

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    char nombrePC[MPI_MAX_PROCESSOR_NAME];
    int len;
    MPI_Get_processor_name(nombrePC, &len);
    cout << "Rank " << rank << " ejecutando en: " << nombrePC << endl;

    // Impresion de los integrantes una sola vez al inicio (Nodo maestro)
    if (rank == 0) {
        cout << "==================================================================" << endl;
        cout << "Integrantes del equipo: Gutierrez Hurtado Argenis Adan, Rubio Calderon Gerardo Josue" << endl;
        cout << "==================================================================" << endl;
        if (size != 3) {
            cout << "[AVISO] El programa esta diseniado para 3 computadoras (procesos). Ejecutando con: " << size << endl;
        }
    }

    char* bufferGlobal = nullptr;
    int totalPalabras = 0;

    // 1. LECTURA DE ARCHIVO (Excluida de la medicion de tiempo)
    if (rank == 0) {
        ifstream archivo("palabras.txt");
        if (!archivo.is_open()) {
            cerr << "Error: No se pudo abrir el archivo palabras.txt" << endl;
            MPI_Abort(MPI_COMM_WORLD, 1);
        }

        // Capacidad inicial dinamica de 12 millones de palabras
        int capacidad = 12000000;
        bufferGlobal = new char[(long long)capacidad * MAX_LEN];
        char temp[256];
        char limpia[MAX_LEN];

        while (archivo >> temp) {
            limpiarPalabra(limpia, temp);
            if (limpia[0] != '\0') {
                // Redimensionamiento dinamico manual si supera 12 millones
                if (totalPalabras >= capacidad) {
                    int nuevaCapacidad = capacidad * 2;
                    char* nuevoBuffer = new char[(long long)nuevaCapacidad * MAX_LEN];
                    memcpy(nuevoBuffer, bufferGlobal, (long long)capacidad * MAX_LEN);
                    delete[] bufferGlobal;
                    bufferGlobal = nuevoBuffer;
                    capacidad = nuevaCapacidad;
                }
                strcpy(&bufferGlobal[(long long)totalPalabras * MAX_LEN], limpia);
                totalPalabras++;
            }
        }
        archivo.close();
        cout << "Archivo leido exitosamente. Total de palabras cargadas en arreglo: " << totalPalabras << endl;
    }

    // Sincronizar todos los nodos antes de iniciar el cronometro
    MPI_Barrier(MPI_COMM_WORLD);
    double tiempoInicio = MPI_Wtime();

    // 2. INICIO DEL PROCESAMIENTO PARALELO (Medido)
    MPI_Bcast(&totalPalabras, 1, MPI_INT, 0, MPI_COMM_WORLD);

    // Arreglos dinamicos para distribuir la carga equitativamente entre los nodos
    int* sendcounts = new int[size];
    int* displs = new int[size];
    int base = totalPalabras / size;
    int resto = totalPalabras % size;
    int offset = 0;

    for (int i = 0; i < size; ++i) {
        int palabrasNodo = base + (i < resto ? 1 : 0);
        sendcounts[i] = palabrasNodo * MAX_LEN;
        displs[i] = offset * MAX_LEN;
        offset += palabrasNodo;
    }

    int misPalabras = sendcounts[rank] / MAX_LEN;
    char* bufferLocal = new char[(long long)misPalabras * MAX_LEN];

    // Repartir bloques del arreglo dinamico global a cada computadora
    MPI_Scatterv(bufferGlobal, sendcounts, displs, MPI_CHAR,
                 bufferLocal, sendcounts[rank], MPI_CHAR, 0, MPI_COMM_WORLD);

    // Cada computadora cuenta sus palabras en su propia tabla hash dinamica
    NodoPalabra** tablaLocal = new NodoPalabra*[HASH_SIZE];
    for (int i = 0; i < HASH_SIZE; ++i) tablaLocal[i] = nullptr;

    for (int i = 0; i < misPalabras; ++i) {
        insertarTablaHash(tablaLocal, &bufferLocal[(long long)i * MAX_LEN], 1);
    }

    // Empaquetar resultados locales para enviarlos al Nodo 0
    int unicasLocales = 0;
    for (int i = 0; i < HASH_SIZE; ++i) {
        NodoPalabra* actual = tablaLocal[i];
        while (actual != nullptr) {
            unicasLocales++;
            actual = actual->siguiente;
        }
    }

    char* palabrasEnvio = new char[(long long)unicasLocales * MAX_LEN];
    int* conteosEnvio = new int[unicasLocales];
    int idx = 0;

    for (int i = 0; i < HASH_SIZE; ++i) {
        NodoPalabra* actual = tablaLocal[i];
        while (actual != nullptr) {
            strcpy(&palabrasEnvio[(long long)idx * MAX_LEN], actual->palabra);
            conteosEnvio[idx] = actual->conteo;
            idx++;
            actual = actual->siguiente;
        }
    }

    if (rank != 0) {
        // Nodos trabajadores envian sus resultados al maestro
        MPI_Send(&unicasLocales, 1, MPI_INT, 0, 0, MPI_COMM_WORLD);
        if (unicasLocales > 0) {
            MPI_Send(palabrasEnvio, unicasLocales * MAX_LEN, MPI_CHAR, 0, 1, MPI_COMM_WORLD);
            MPI_Send(conteosEnvio, unicasLocales, MPI_INT, 0, 2, MPI_COMM_WORLD);
        }
    } else {
        // Nodo 0 consolida los conteos de todas las computadoras
        for (int src = 1; src < size; ++src) {
            int unicasRemotas = 0;
            MPI_Recv(&unicasRemotas, 1, MPI_INT, src, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            if (unicasRemotas > 0) {
                char* palabrasRecv = new char[(long long)unicasRemotas * MAX_LEN];
                int* conteosRecv = new int[unicasRemotas];

                MPI_Recv(palabrasRecv, unicasRemotas * MAX_LEN, MPI_CHAR, src, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                MPI_Recv(conteosRecv, unicasRemotas, MPI_INT, src, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

                for (int j = 0; j < unicasRemotas; ++j) {
                    insertarTablaHash(tablaLocal, &palabrasRecv[(long long)j * MAX_LEN], conteosRecv[j]);
                }

                delete[] palabrasRecv;
                delete[] conteosRecv;
            }
        }
    }

    // Sincronizar y detener cronometro antes de imprimir
    MPI_Barrier(MPI_COMM_WORLD);
    double tiempoFin = MPI_Wtime();

    // 3. IMPRESION DE RESULTADOS (Excluida de la medicion de tiempo)
    if (rank == 0) {
        cout << "\n--- FRECUENCIA DE PALABRAS ---" << endl;
        int totalUnicas = 0;
        for (int i = 0; i < HASH_SIZE; ++i) {
            NodoPalabra* actual = tablaLocal[i];
            while (actual != nullptr) {
                cout << actual->palabra << ": " << actual->conteo << endl;
                totalUnicas++;
                actual = actual->siguiente;
            }
        }

        cout << "\n------------------------------------------------------------------" << endl;
        cout << "Total de palabras unicas: " << totalUnicas << endl;
        cout << "Tiempo de ejecucion (solo procesamiento): " << (tiempoFin - tiempoInicio) << " segundos." << endl;
        cout << "------------------------------------------------------------------" << endl;
        cout << "Integrantes del equipo: Gutierrez Hurtado Argenis Adan, Rubio Calderon Gerardo Josue" << endl;
        cout << "==================================================================" << endl;

        delete[] bufferGlobal;
    }

    // Liberar memoria dinamica restante
    delete[] sendcounts;
    delete[] displs;
    delete[] bufferLocal;
    delete[] palabrasEnvio;
    delete[] conteosEnvio;
    liberarTablaHash(tablaLocal);

    MPI_Finalize();
    return 0;
}
