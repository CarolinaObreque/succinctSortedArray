# SuccinctArray

A memory-efficient ordered array that stores unsigned integers using variable byte-width encoding.  
Supports fast search, insertion, and deletion while reducing memory usage.

Supports unsigned integral types, Boost.Multiprecision integers, and custom fixed-size BigUInt types.


## Project Structure

```text
.
├── include/      # Library source files
├── benchmark/    # Performance benchmarks
├── tests/        # Correctness and random tests
├── scripts/      # Python utilities and analysis scripts
├── results/      # Benchmark and experiment outputs
└── README.md
```

### Main Library

The library itself is contained in the `include/` directory.

Typical usage:

```cpp
#include "include/SuccinctArray.hpp"

SuccinctArray<uint64_t> sa({1, 2, 300, 50000});

sa.insert(42);

int pos = sa.bbsearch(300);
uint64_t v = sa.lookup(pos);


sa.delete_value(42);
sa.delete_at(0);
```

### Important Headers

| File                | Purpose                                       |
| ------------------- | --------------------------------------------- |
| `SuccinctArray.hpp` | Main container interface                      |
| `Partition.hpp`     | Storage partition implementation              |
| `Utils.hpp`         | Utility functions and byte-width calculations |
| `BigUInt.hpp`       | Fixed-size unsigned integer type              |
| `Config.hpp`        | Optional feature detection and configuration  |

```
```

---

## Installation

This is a header-only library.

Simply copy the `include/` directory into your project and include:

```cpp
#include "SuccinctArray.hpp"
```

## Compilation

Requires a modern compiler with C++23 support.

```bash
g++ -std=c++23 -O3 -march=native programa.cpp -o programa
```

### Recommended:

* GCC ≥ 12
* Clang ≥ 15

---

## Type Support

SuccinctArray is designed for unsigned integer representations. Current implementation supports values requiring up to 32 bytes (256 bits) of storage.

### Supported types:

* Built-in unsigned integers
  (`uint8_t`, `uint16_t`, `uint32_t`, `uint64_t`)
* Native 128-bit integers when supported by the compiler
  (`__uint128_t`) 
* Boost.Multiprecision integers
  (`boost::multiprecision::cpp_int`)
  (`boost::multiprecision::uint128_t`)
  (`boost::multiprecision::uint256_t`)
* Custom fixed-size unsigned integers
  (`BigUInt<N>`)

### Constraints:

* Signed integers are **not supported**
* Floating-point types are **not supported**
* `bool` is **not recommended**
* Values requiring more than 32 bytes are not supported by the current implementation.


Internally, all values are treated as unsigned and stored using their minimal byte representation.

---

## Features

* Variable byte-width storage
* Ordered structure
* Binary search support (`bbsearch`)
* Dynamic insertion and deletion
* Bucket-based memory layout
* Supports unsigned integral types
* Compatible with Boost.Multiprecision (`cpp_int`)
* Supports custom `BigUInt<N>` types

---

## When to use

Useful when:

* Data has variable magnitude (many small values, few large ones)
* Memory efficiency matters
* You need a dynamically ordered structure

Not ideal when:

* All values have uniform size
* Memory usage is not a concern

---

## Trade-offs

**Pros:**

* Significant memory savings for non-uniform size data
* Good dynamic performance
* Better cache locality than sparse structures

**Cons:**

* More complex implementation
* Extra overhead from partitioning
* Not optimal when all values have the same size


---

## How it works

### 1. Byte-width calculation

Each value is stored using only the bytes it actually needs (ignoring leading zero bytes).

---

### 2. Bucketization

Values are grouped by size:

* Bucket 1 byte
* Bucket 2 bytes
* ...
* Bucket N bytes

---

### 3. Internal partitioning (√N strategy)

Each bucket is divided into partitions of size approximately √N:

```cpp
S = std::max(1UL, (size_t)std::sqrt(total_count));
num_parts = (total_count + S - 1) / S;
```

Where:

* `total_count` = number of elements in the bucket
* `S` = partition size
* `num_parts` = total partitions

---

### Partition overhead

Each partition reserves ~10% extra space.

This allows:

* Faster insertions (less shifting)
* Fewer reallocations
* Better amortized performance

---

### Why √N + slack?

* √N → limits movement cost
* 10% slack → reduces expensive insert operations
* Balances:

  * search cost
  * insertion cost
  * cache locality

---

### 4. Internal ordering

* Each partition maintains sorted order
* Partition max values can be used to accelerate search

---

### 5. Global ordering

Maintained through:

* Order inside partitions
* Order between partitions (via max values)
* Order between buckets

---

## Internal Structure

```text
Bucket (size 1 byte)
│
├── Partición 1 (≈ √N elements + 10% slack)
├── Partición 2
├── Partición 3
└── ...

...

Bucket (size N bytes)
│
├── Partición 1
├── Partición 2
└── ...
```

---

## Complexity

* Search: `O(log√N)`
* Access: `O(√N)`
* Insert/Delete: amortized efficient

---

## Usage

### Include

```cpp
#include "include/SuccinctArray.hpp"
```

---

### Construction

From vector:

```cpp
SuccinctArray<uint64_t> sa(data);
```

From bitstream:

```cpp
SuccinctArray<unsigned long> sa(bitstream.data(), n, b);
```



---

### Search

```cpp
int pos = sa.bbsearch(500);

if (pos != -1) {
    std::cout << "Encontrado en posición: " << pos << "\n";
}
```

---

### Lookup

```cpp
uint64_t v0 = sa.lookup(0);
std::cout << "Valor en la posición 0: " << v0 << "\n";
```

---

### Insert

```cpp
sa.insert(42);
```

---

### Delete

By value:

```cpp
sa.delete_value(42);
```

By position:

```cpp
sa.delete_at(0);
```

---


