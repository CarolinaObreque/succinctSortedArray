# SuccintArray

## Descripción

Estructura de datos ordenada que almacena elementos utilizando representación de ancho variable (byte-width), optimizando el uso de memoria sin sacrificar eficiencia en operaciones como búsqueda, inserción y eliminación.

A diferencia de estructuras tradicionales de tamaño fijo, cada elemento ocupa únicamente los bytes necesarios para su representación real.

---

## Idea principal

Cada valor se almacena usando su tamaño sucinto en bytes:

* Valores pequeños ocupan menos espacio
* Valores grandes usan más bytes

Los elementos se agrupan en buckets según su tamaño, manteniendo orden interno en cada grupo y orden global mediante metadatos.

---

## Características

* Almacenamiento compacto basado en ancho variable
* Estructura ordenada
* Búsqueda y lookup (`bbsearch`)
* Inserción dinámica (`insert`)
* Eliminación (`delete_value`)
* Agrupación por tamaño para mejorar locality
* Soporte para tipos de dato que sean unsigned

---

## Cómo funciona

### 1. Cálculo de tamaño

Se determina cuántos bytes necesita cada valor ignorando ceros más significativos.

### 2. Bucketización

Los elementos se agrupan por tamaño:

* Bucket 1 byte
* Bucket 2 bytes
* ...
* Bucket N bytes

### 3. Particionado interno (√N)

Dentro de cada bucket, los elementos se dividen en particiones de tamaño aproximado √N:

```cpp
S = std::max(1UL, (size_t)std::sqrt(total_count));
num_parts = (total_count + S - 1) / S;
```

Donde:

* `total_count` = número de elementos en el bucket
* `S` = tamaño de cada partición
* `num_parts` = número total de particiones

---

#### Overhead por partición

Cada partición reserva aproximadamente un **10% de espacio extra** (overhead) sobre su capacidad actual.

Este espacio adicional permite:

* Insertar elementos sin desplazar grandes bloques de memoria
* Reducir la frecuencia de reorganizaciones
* Mantener mejor rendimiento en operaciones dinámicas

---

#### ¿Por qué √N + overhead?

* √N reduce el tamaño de cada partición → menos datos a mover
* El 10% de slack reduce inserciones costosas
* Se logra balance entre :
  * costo de búsqueda
  * costo de inserción
  * locality en memoria

---

### Complejidad típica

* Acceso dentro de bucket: **O(√N)**
* Búsqueda global: **O(log B + √N)**
* Inserción amortizada: eficiente gracias al espacio libre
* Reorganización: ocasional (cuando se llena una partición)


---

### 4. Orden interno

* Cada partición mantiene orden local
* Se pueden usar valores máximos por partición para acelerar búsqueda

---

### 5. Orden global

El orden total se mantiene combinando:

* Orden dentro de particiones
* Orden entre particiones (usando `max_val`)
* Orden entre buckets 

---

### 🧾 Estructura interna

```text
Bucket (size 1 byte)
│
├── Partición 1 (≈ √N elementos + 10% slack)
├── Partición 2
├── Partición 3
└── ...

...

Bucket (size N bytes)
│
├── Partición 1 (≈ √N elementos + 10% slack)
├── Partición 2
└── ...
```

---

## Uso 

### Incluir la librería

```cpp
#include "include/SuccintArray.hpp"
```


### Construir la estructura

se puede construir a partir de un vector data
```cpp
SuccintArray<uint64_t> sa(data);
```

### Búsqueda

```cpp
int pos = sa.bbsearch(500);

if (pos != -1) {
    std::cout << "Encontrado en posición: " << pos << "\n";
}
```

### Inserción

```cpp
sa.insert(42);
```

### Eliminación
por valor:
```cpp
sa.delete_value(42);
```
por posicion:
```cpp
sa.delete_at(0);
```
---

## Compilación

Se requiere un compilador moderno con soporte para C++23.

```bash
g++ -std=c++23 -O3 -march=native programa.cpp -o programa
```

### Requisitos recomendados

* GCC ≥ 12
* Clang ≥ 15

---

## Cuándo usarlo

Útil cuando:

* Los datos tienen tamaño variable
* Se busca optimizar memoria
* Se necesita mantener orden dinámico

No útil cuando:

* Todos los datos tienen tamaño fijo
* La memoria no es un problema


## Trade-offs

Ventajas:
- Reducción significativa de memoria en datos donde los elementos no ocupan los mismos bytes
- Buen rendimiento en operaciones dinámicas
- Mejor locality que estructuras dispersas

Desventajas:
- Mayor complejidad de implementación
- Overhead adicional por particiones
- No óptimo para datos uniformes