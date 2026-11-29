/*
Gutierrez Hurtado Argenis Adan, Rubio Calderon Gerardo Josue
*/
#include <iostream>
#include <fstream>
#include <string>
#include <cctype>
#include <chrono>
#include <cstdint>

// Librerías de CUDA / Thrust para procesamiento paralelo en GPU con punteros nativos
#include <cuda_runtime.h>
#include <thrust/device_ptr.h>
#include <thrust/sort.h>
#include <thrust/reduce.h>
#include <thrust/unique.h>
#include <thrust/iterator/constant_iterator.h>
#include <thrust/execution_policy.h>

#define CHECK_CUDA(call) { \
    cudaError_t err = call; \
    if (err != cudaSuccess) { \
        std::cerr << "Error CUDA: " << cudaGetErrorString(err) << " en linea " << __LINE__ << std::endl; \
        exit(EXIT_FAILURE); \
    } \
}

// Función Hash FNV-1a de 64 bits para identificar cadenas sin colisiones prácticas
uint64_t hash_palabra(const char* str, size_t len) {
    uint64_t hash = 14695981039346656037ULL;
    for (size_t i = 0; i < len; ++i) {
        hash ^= static_cast<uint8_t>(str[i]);
        hash *= 1099511628211ULL;
    }
    return hash;
}

int main() {
    const std::string nombre_archivo = "palabras.txt";

    // 1. Abrir y leer el archivo completo en un arreglo dinámico de caracteres
    std::ifstream archivo(nombre_archivo, std::ios::binary | std::ios::ate);
    if (!archivo.is_open()) {
        std::cerr << "No se pudo abrir el archivo: " << nombre_archivo << std::endl;
        return 1;
    }

    std::streamsize tamano = archivo.tellg();
    archivo.seekg(0, std::ios::beg);

    char* buffer = new char[tamano + 1];
    if (!archivo.read(buffer, tamano)) {
        std::cerr << "Error al leer el archivo." << std::endl;
        delete[] buffer;
        return 1;
    }
    buffer[tamano] = '\0';
    archivo.close();

    // 2. Reservar arreglos dinámicos puros para hashes y offsets
    // El máximo teórico de palabras en un texto es (tamano / 2) + 1
    size_t capacidad_maxima = (static_cast<size_t>(tamano) / 2) + 1;
    uint64_t* h_hashes = new uint64_t[capacidad_maxima];
    uint32_t* h_offsets = new uint32_t[capacidad_maxima];

    size_t total_palabras = 0;
    size_t i = 0;

    while (i < static_cast<size_t>(tamano)) {
        while (i < static_cast<size_t>(tamano) && !std::isalnum(static_cast<unsigned char>(buffer[i]))) {
            i++;
        }
        if (i >= static_cast<size_t>(tamano)) break;

        size_t inicio_palabra = i;
        while (i < static_cast<size_t>(tamano) && std::isalnum(static_cast<unsigned char>(buffer[i]))) {
            buffer[i] = std::tolower(static_cast<unsigned char>(buffer[i]));
            i++;
        }
        size_t longitud = i - inicio_palabra;

        if (i < static_cast<size_t>(tamano)) {
            buffer[i] = '\0';
            i++;
        }

        h_offsets[total_palabras] = static_cast<uint32_t>(inicio_palabra);
        h_hashes[total_palabras] = hash_palabra(&buffer[inicio_palabra], longitud);
        total_palabras++;
    }

    std::cout << "Total de palabras leidas y cargadas al arreglo: " << total_palabras << std::endl;

    if (total_palabras == 0) {
        delete[] buffer;
        delete[] h_hashes;
        delete[] h_offsets;
        return 0;
    }

    CHECK_CUDA(cudaDeviceSynchronize());
    auto inicio_procesamiento = std::chrono::high_resolution_clock::now();

    // 3. Reservar memoria en GPU y transferir datos
    uint64_t* d_hashes = nullptr;
    uint32_t* d_offsets = nullptr;
    uint64_t* d_hashes_unicos = nullptr;
    uint32_t* d_frecuencias = nullptr;

    CHECK_CUDA(cudaMalloc(&d_hashes, total_palabras * sizeof(uint64_t)));
    CHECK_CUDA(cudaMalloc(&d_offsets, total_palabras * sizeof(uint32_t)));
    CHECK_CUDA(cudaMalloc(&d_hashes_unicos, total_palabras * sizeof(uint64_t)));
    CHECK_CUDA(cudaMalloc(&d_frecuencias, total_palabras * sizeof(uint32_t)));

    CHECK_CUDA(cudaMemcpy(d_hashes, h_hashes, total_palabras * sizeof(uint64_t), cudaMemcpyHostToDevice));
    CHECK_CUDA(cudaMemcpy(d_offsets, h_offsets, total_palabras * sizeof(uint32_t), cudaMemcpyHostToDevice));

    thrust::device_ptr<uint64_t> ptr_hashes(d_hashes);
    thrust::device_ptr<uint32_t> ptr_offsets(d_offsets);
    thrust::device_ptr<uint64_t> ptr_hashes_unicos(d_hashes_unicos);
    thrust::device_ptr<uint32_t> ptr_frecuencias(d_frecuencias);

    // 4. Ordenar en GPU
    thrust::sort_by_key(thrust::device, ptr_hashes, ptr_hashes + total_palabras, ptr_offsets);

    // 5. Contar frecuencias
    auto iterador_unos = thrust::make_constant_iterator<uint32_t>(1);
    auto fin_reduccion = thrust::reduce_by_key(
        thrust::device,
        ptr_hashes, ptr_hashes + total_palabras,
        iterador_unos,
        ptr_hashes_unicos,
        ptr_frecuencias
    );

    size_t palabras_unicas = fin_reduccion.first - ptr_hashes_unicos;
    thrust::unique_by_key(thrust::device, ptr_hashes, ptr_hashes + total_palabras, ptr_offsets);

    // 6. Copiar resultados finales de vuelta a la CPU
    uint32_t* h_offsets_unicos = new uint32_t[palabras_unicas];
    uint32_t* h_frecuencias = new uint32_t[palabras_unicas];

    CHECK_CUDA(cudaMemcpy(h_offsets_unicos, d_offsets, palabras_unicas * sizeof(uint32_t), cudaMemcpyDeviceToHost));
    CHECK_CUDA(cudaMemcpy(h_frecuencias, d_frecuencias, palabras_unicas * sizeof(uint32_t), cudaMemcpyDeviceToHost));

    // Esperar a que la GPU termine todas las operaciones antes de detener el reloj
    CHECK_CUDA(cudaDeviceSynchronize());
    auto fin_procesamiento = std::chrono::high_resolution_clock::now();

    std::chrono::duration<double> tiempo_procesamiento = fin_procesamiento - inicio_procesamiento;

    // --- INICIO DE IMPRESIÓN DE RESULTADOS (FUERA DEL TIEMPO MEDIDO) ---
    std::cout << "Palabras unicas encontradas: " << palabras_unicas << std::endl;
    std::cout << "Tiempo de procesamiento (CUDA): " << tiempo_procesamiento.count() << " s\n" << std::endl;

    // 7. Mostrar cada palabra con su respectiva frecuencia
    std::cout << "--- FRECUENCIA DE PALABRAS ---" << std::endl;
    for (size_t k = 0; k < palabras_unicas; ++k) {
        std::cout << &buffer[h_offsets_unicos[k]] << ": " << h_frecuencias[k] << "\n";
    }

    // 8. Liberar memoria en GPU y CPU
    CHECK_CUDA(cudaFree(d_hashes));
    CHECK_CUDA(cudaFree(d_offsets));
    CHECK_CUDA(cudaFree(d_hashes_unicos));
    CHECK_CUDA(cudaFree(d_frecuencias));

    delete[] buffer;
    delete[] h_hashes;
    delete[] h_offsets;
    delete[] h_offsets_unicos;
    delete[] h_frecuencias;

    return 0;
}
