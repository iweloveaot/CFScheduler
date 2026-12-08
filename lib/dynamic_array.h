#ifndef SCHEDULER_DYNAMIC_ARRAY_H
#define SCHEDULER_DYNAMIC_ARRAY_H

#include "exceptions.h"
#include <limits>
#include <new>

template <class T>
T* allocateMemory(int size);

// T должен иметь конструктор без аргументов и копирующее присваивание.
// Деструктор T не должен выбрасывать исключения.
template <typename T>
class DynamicArray {
private:
    T* data;
    int size;
    int capacity;

    void checkIndex(int index) const;
    int expandedCapacity(int newSize) const;
    T* copyData(int newCapacity) const;
    void ensureCapacity(int newSize);
    void swapData(DynamicArray<T>& other);

public:
    DynamicArray();
    DynamicArray(const T* items, int count);
    explicit DynamicArray(int size);
    DynamicArray(const DynamicArray<T>& other);
    ~DynamicArray();

    T& Get(int index);
    const T& Get(int index) const;
    void Set(int index, const T& value);
    int GetSize() const;
    bool IsEmpty() const;
    void Resize(int newSize);

    void Append(const T& value);
    void RemoveLast();
    // Clear освобождает весь буфер. Resize(0) сохраняет его ёмкость.
    void Clear();

    // Эти методы позволяют использовать обычный цикл for (T& item : array).
    T* begin();
    T* end();
    const T* begin() const;
    const T* end() const;

    DynamicArray<T>& operator=(const DynamicArray<T>& other);
};

#include "dynamic_array.tpp"

#endif
