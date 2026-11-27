# Contador Paralelo de Frecuencias de Palabras (+10M de palabras)

Proyecto de cómputo paralelo y distribuido desarrollado en C/C++ para analizar, contar y obtener la frecuencia exacta de cada palabra en archivos de texto masivos (más de **10,000,000 de palabras**), evaluando y comparando el rendimiento en tres paradigmas distintos: **OpenMP**, **MPI** y **CUDA**.

**Autores:**
* Gutierrez Hurtado Argenis Adan
* Rubio Calderon Gerardo Josue

---

## Objetivo del Proyecto

Procesar grandes volúmenes de texto plano utilizando un mismo conjunto de datos de entrada (`palabras.txt`) generado previamente, garantizando resultados equivalentes en todas las modalidades y midiendo **exclusivamente el tiempo de procesamiento** (aislando la lectura en disco y la impresión de resultados en consola).

---

## Arquitectura y Paradigmas Implementados

Para evitar el cuello de botella que genera el manejo de millones de cadenas dinámicas (`std::string`) y la contención en tablas hash tradicionales, las implementaciones utilizan un enfoque orientado a datos (*Data-Oriented Design*):

1. **Buffer Plano y Offsets:** El texto se lee en un único arreglo dinámico contiguo en memoria (`char*`), reemplazando los delimitadores por `\0` y referenciando cada palabra mediante índices enteros (`uint32_t`).
2. **Hashing FNV-1a de 64 bits:** Cada palabra normalizada (minúsculas) se transforma en un identificador numérico de 64 bits (`uint64_t`) para acelerar las comparaciones y agrupaciones sin colisiones prácticas.

### 1. OpenMP (Memoria Compartida - Multi-core CPU)
* **Estrategia:** Paralelismo a nivel de hilos sobre CPU compartiendo el arreglo principal.
* **Funcionamiento:** Se divide el arreglo de palabras entre los hilos disponibles (`#pragma omp parallel`). Cada hilo mantiene una estructura local de conteo para evitar condiciones de carrera y bloqueos (*locks*), realizando una reducción/fusión final de frecuencias en una estructura global al terminar.

### 2. MPI (Memoria Distribuida - Clúster / Multi-nodo)
* **Estrategia:** Paralelismo mediante paso de mensajes entre procesos independientes.
* **Funcionamiento:** El proceso maestro (`rank 0`) distribuye bloques equitativos del arreglo de palabras/hashes hacia los procesos trabajadores mediante `MPI_Scatter` / `MPI_Scatterv`. Cada proceso ordena o contabiliza localmente su partición y envía los resultados parciales de vuelta al maestro (`MPI_Gather` / `MPI_Reduce`) para consolidar el conteo final.

### 3. CUDA (Procesamiento Masivo en GPU)
* **Estrategia:** Paralelismo masivo de datos en tarjeta gráfica utilizando memoria nativa (`cudaMalloc` / `cudaMemcpy`) y primitivas paralelas de la librería **Thrust** sobre punteros crudos (`thrust::device_ptr`).
* **Funcionamiento:**
  1. **Transferencia Host-to-Device:** Se copian los arreglos planos de hashes (`uint64_t*`) y offsets (`uint32_t*`) a la VRAM de la GPU.
  2. **Ordenamiento Paralelo (`thrust::sort_by_key`):** Mediante *Radix Sort* en GPU, se agrupan todos los hashes idénticos de forma contigua manteniendo emparejados sus offsets originales.
  3. **Reducción por Clave (`thrust::reduce_by_key`):** Se contabilizan en paralelo las repeticiones de cada hash único en milisegundos.
  4. **Extracción y Retorno (`thrust::unique_by_key` + `cudaMemcpy`):** Se obtiene un offset representativo por palabra única, se devuelven los resultados a la CPU y se libera la memoria (`cudaFree` / `delete[]`).

---

## Estructura del Repositorio

```text
├── src/
│   ├── contador_openmp.cpp     # Implementación paralela en CPU (OpenMP)
│   ├── contador_mpi.cpp        # Implementación distribuida (MPI)
│   └── contador_cuda.cu        # Implementación en GPU (CUDA + Thrust)
├── data/
│   └── palabras.txt            # Archivo de entrada (>10,000,000 de palabras)
└── README.md# Contador Paralelo de Frecuencias de Palabras (+10M de palabras)

Proyecto de cómputo paralelo y distribuido desarrollado en C/C++ para analizar, contar y obtener la frecuencia exacta de cada palabra en archivos de texto masivos (más de **10,000,000 de palabras**), evaluando y comparando el rendimiento en tres paradigmas distintos: **OpenMP**, **MPI** y **CUDA**.

**Autores:**
* Gutierrez Hurtado Argenis Adan
* Rubio Calderon Gerardo Josue

---

## Objetivo del Proyecto

Procesar grandes volúmenes de texto plano utilizando un mismo conjunto de datos de entrada (`palabras.txt`) generado previamente, garantizando resultados equivalentes en todas las modalidades y midiendo **exclusivamente el tiempo de procesamiento** (aislando la lectura en disco y la impresión de resultados en consola).

---

## Arquitectura y Paradigmas Implementados

Para evitar el cuello de botella que genera el manejo de millones de cadenas dinámicas (`std::string`) y la contención en tablas hash tradicionales, las implementaciones utilizan un enfoque orientado a datos (*Data-Oriented Design*):

1. **Buffer Plano y Offsets:** El texto se lee en un único arreglo dinámico contiguo en memoria (`char*`), reemplazando los delimitadores por `\0` y referenciando cada palabra mediante índices enteros (`uint32_t`).
2. **Hashing FNV-1a de 64 bits:** Cada palabra normalizada (minúsculas) se transforma en un identificador numérico de 64 bits (`uint64_t`) para acelerar las comparaciones y agrupaciones sin colisiones prácticas.

### 1. OpenMP (Memoria Compartida - Multi-core CPU)
* **Estrategia:** Paralelismo a nivel de hilos sobre CPU compartiendo el arreglo principal.
* **Funcionamiento:** Se divide el arreglo de palabras entre los hilos disponibles (`#pragma omp parallel`). Cada hilo mantiene una estructura local de conteo para evitar condiciones de carrera y bloqueos (*locks*), realizando una reducción/fusión final de frecuencias en una estructura global al terminar.

### 2. MPI (Memoria Distribuida - Clúster / Multi-nodo)
* **Estrategia:** Paralelismo mediante paso de mensajes entre procesos independientes.
* **Funcionamiento:** El proceso maestro (`rank 0`) distribuye bloques equitativos del arreglo de palabras/hashes hacia los procesos trabajadores mediante `MPI_Scatter` / `MPI_Scatterv`. Cada proceso ordena o contabiliza localmente su partición y envía los resultados parciales de vuelta al maestro (`MPI_Gather` / `MPI_Reduce`) para consolidar el conteo final.

### 3. CUDA (Procesamiento Masivo en GPU)
* **Estrategia:** Paralelismo masivo de datos en tarjeta gráfica utilizando memoria nativa (`cudaMalloc` / `cudaMemcpy`) y primitivas paralelas de la librería **Thrust** sobre punteros crudos (`thrust::device_ptr`).
* **Funcionamiento:**
  1. **Transferencia Host-to-Device:** Se copian los arreglos planos de hashes (`uint64_t*`) y offsets (`uint32_t*`) a la VRAM de la GPU.
  2. **Ordenamiento Paralelo (`thrust::sort_by_key`):** Mediante *Radix Sort* en GPU, se agrupan todos los hashes idénticos de forma contigua manteniendo emparejados sus offsets originales.
  3. **Reducción por Clave (`thrust::reduce_by_key`):** Se contabilizan en paralelo las repeticiones de cada hash único en milisegundos.
  4. **Extracción y Retorno (`thrust::unique_by_key` + `cudaMemcpy`):** Se obtiene un offset representativo por palabra única, se devuelven los resultados a la CPU y se libera la memoria (`cudaFree` / `delete[]`).

---

## Estructura del Repositorio

```text
├── src/
│   ├── contador_openmp.cpp     # Implementación paralela en CPU (OpenMP)
│   ├── contador_mpi.cpp        # Implementación distribuida (MPI)
│   └── contador_cuda.cu        # Implementación en GPU (CUDA + Thrust)
├── data/
│   └── palabras.txt            # Archivo de entrada (>10,000,000 de palabras)
└── README.md
