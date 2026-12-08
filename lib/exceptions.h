#ifndef SCHEDULER_EXCEPTIONS_H
#define SCHEDULER_EXCEPTIONS_H

#include <exception>
#include <string>

class BaseException : public std::exception {
private:
    std::string message;

public:
    explicit BaseException(const char* msg = "Exception") : message(msg) {}

    const char* what() const noexcept override {
        return message.c_str();
    }
};

class InvalidArgumentException : public BaseException {
public:
    explicit InvalidArgumentException(const char* msg = "Invalid argument")
        : BaseException(msg) {}
};

class EmptyContainerException : public BaseException {
public:
    explicit EmptyContainerException(const char* msg = "Empty container")
        : BaseException(msg) {}
};

class IndexOutOfRangeException : public BaseException {
public:
    explicit IndexOutOfRangeException(const char* msg = "Index out of range")
        : BaseException(msg) {}
};

class NullReferenceException : public BaseException {
public:
    explicit NullReferenceException(const char* msg = "Null reference")
        : BaseException(msg) {}
};

class MemoryAllocationException : public BaseException {
public:
    explicit MemoryAllocationException(const char* msg = "Failed to allocate memory")
        : BaseException(msg) {}
};

#endif
