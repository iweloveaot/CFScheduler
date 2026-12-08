#ifndef SCHEDULER_DYNAMIC_ARRAY_TPP
#define SCHEDULER_DYNAMIC_ARRAY_TPP

template <class T>
T* allocateMemory(int size) {
    if (size < 0) {
        throw InvalidArgumentException("Negative allocation size");
    }
    if (size == 0) {
        return nullptr;
    }
    try {
        return new T[size]();
    } catch (const std::bad_alloc&) {
        throw MemoryAllocationException("Failed to create dynamic array");
    }
}

// Приватные методы
template <typename T>
void DynamicArray<T>::checkIndex(int index) const {
    if (index < 0 || index >= size) {
        throw IndexOutOfRangeException("Index out of range in DynamicArray");
    }
}

template <typename T>
int DynamicArray<T>::expandedCapacity(int newSize) const {
    if (newSize < 0) {
        throw InvalidArgumentException("Negative new size for dynamic array");
    }
    if (newSize <= capacity) {
        return capacity;
    }

    int newCapacity;
    if (capacity > std::numeric_limits<int>::max() / 2) {
        newCapacity = newSize;
    } else {
        newCapacity = capacity * 2;
        if (newCapacity < newSize) {
            newCapacity = newSize;
        }
    }
    return newCapacity;
}

template <typename T>
T* DynamicArray<T>::copyData(int newCapacity) const {
    T* newData = allocateMemory<T>(newCapacity);
    try {
        for (int i = 0; i < size; ++i) {
            newData[i] = data[i];
        }
    } catch (...) {
        delete[] newData;
        throw;
    }
    return newData;
}

template <typename T>
void DynamicArray<T>::ensureCapacity(int newSize) {
    if (newSize <= capacity) {
        return;
    }
    int newCapacity = expandedCapacity(newSize);
    T* newData = copyData(newCapacity);
    delete[] data;
    data = newData;
    capacity = newCapacity;
}

template <typename T>
void DynamicArray<T>::swapData(DynamicArray<T>& other) {
    T* oldData = data;
    int oldSize = size;
    int oldCapacity = capacity;

    data = other.data;
    size = other.size;
    capacity = other.capacity;

    other.data = oldData;
    other.size = oldSize;
    other.capacity = oldCapacity;
}

// Конструкторы и деструктор
template <typename T>
DynamicArray<T>::DynamicArray() : data(nullptr), size(0), capacity(0) {}

template <typename T>
DynamicArray<T>::DynamicArray(const T* items, int count)
    : data(nullptr), size(0), capacity(0) {
    if (count < 0) {
        throw InvalidArgumentException("Negative count for dynamic array");
    }
    if (items == nullptr && count > 0) {
        throw NullReferenceException("Null pointer for dynamic array");
    }

    T* newData = allocateMemory<T>(count);
    try {
        for (int i = 0; i < count; ++i) {
            newData[i] = items[i];
        }
    } catch (...) {
        delete[] newData;
        throw;
    }
    data = newData;
    size = count;
    capacity = count;
}

template <typename T>
DynamicArray<T>::DynamicArray(int size) : data(nullptr), size(0), capacity(0) {
    // new T[size]() уже задаёт начальные значения всем элементам.
    data = allocateMemory<T>(size);
    this->size = size;
    capacity = size;
}

template <typename T>
DynamicArray<T>::DynamicArray(const DynamicArray<T>& other)
    : data(nullptr), size(0), capacity(0) {
    data = other.copyData(other.size);
    size = other.size;
    capacity = other.size;
}

template <typename T>
DynamicArray<T>::~DynamicArray() {
    delete[] data;
}

// Публичные методы
template <typename T>
T& DynamicArray<T>::Get(int index) {
    checkIndex(index);
    return data[index];
}

template <typename T>
const T& DynamicArray<T>::Get(int index) const {
    checkIndex(index);
    return data[index];
}

template <typename T>
void DynamicArray<T>::Set(int index, const T& value) {
    checkIndex(index);
    data[index] = value;
}

template <typename T>
int DynamicArray<T>::GetSize() const {
    return size;
}

template <typename T>
bool DynamicArray<T>::IsEmpty() const {
    return size == 0;
}

template <typename T>
void DynamicArray<T>::Resize(int newSize) {
    if (newSize < 0) {
        throw InvalidArgumentException("Negative new size for dynamic array");
    }
    if (newSize == size) {
        return;
    }
    if (newSize > capacity) {
        // Новый буфер уже содержит начальные значения за пределами старого size.
        ensureCapacity(newSize);
        size = newSize;
        return;
    }

    if (newSize > size) {
        for (int i = size; i < newSize; ++i) {
            data[i] = T();
        }
    } else {
        // Сбрасываем удаляемые элементы, сохраняя выделенный буфер.
        // Если присваивание T бросит исключение, size останется прежним,
        // но часть этих элементов уже может иметь начальные значения.
        for (int i = newSize; i < size; ++i) {
            data[i] = T();
        }
    }
    size = newSize;
}

template <typename T>
void DynamicArray<T>::Append(const T& value) {
    if (size == std::numeric_limits<int>::max()) {
        throw InvalidArgumentException("Dynamic array size overflow");
    }
    if (size < capacity) {
        data[size] = value;
        ++size;
        return;
    }

    int newCapacity = expandedCapacity(size + 1);
    T* newData = copyData(newCapacity);
    try {
        // value может ссылаться на элемент старого массива: он ещё существует.
        newData[size] = value;
    } catch (...) {
        delete[] newData;
        throw;
    }
    delete[] data;
    data = newData;
    capacity = newCapacity;
    ++size;
}

template <typename T>
void DynamicArray<T>::RemoveLast() {
    if (IsEmpty()) {
        throw EmptyContainerException("Cannot remove from an empty dynamic array");
    }
    Resize(size - 1);
}

template <typename T>
void DynamicArray<T>::Clear() {
    delete[] data;
    data = nullptr;
    size = 0;
    capacity = 0;
}

template <typename T>
T* DynamicArray<T>::begin() { return data; }

template <typename T>
T* DynamicArray<T>::end() {
    if (size == 0) {
        return data;
    }
    return data + size;
}

template <typename T>
const T* DynamicArray<T>::begin() const { return data; }

template <typename T>
const T* DynamicArray<T>::end() const {
    if (size == 0) {
        return data;
    }
    return data + size;
}

template <typename T>
DynamicArray<T>& DynamicArray<T>::operator=(const DynamicArray<T>& other) {
    if (this == &other) {
        return *this;
    }
    DynamicArray<T> copy(other);
    swapData(copy);
    return *this;
}

#endif
