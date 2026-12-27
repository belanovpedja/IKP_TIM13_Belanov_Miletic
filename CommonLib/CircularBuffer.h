/**
 * @file CircularBuffer.h
 * @brief Genericki kruzni bafer fiksnog kapaciteta (indeks 0 = najstariji element).
 *
 * Template mora biti ceo u headeru. T mora imati podrazumevani konstruktor i dodelu.
 * Kad je bafer pun, PushBack odbija element: pozivalac prvo sam uklanja najstariji
 * (PopFront), da bi mogao da obradi ono sto izbacuje. Nije thread-safe.
 */
#pragma once

#include <new>
#include <stddef.h>

template <typename T>
class CircularBuffer
{
public:
    /** @brief Alocira mesta za capacity elemenata; uspeh proveriti sa IsValid(). */
    explicit CircularBuffer(size_t capacity)
        : items_(capacity ? new (std::nothrow) T[capacity]() : NULL),
          capacity_(items_ != NULL ? capacity : 0), head_(0), size_(0) {}
    ~CircularBuffer() { delete[] items_; }
    CircularBuffer(const CircularBuffer&) = delete;
    CircularBuffer& operator=(const CircularBuffer&) = delete;

    bool IsValid() const { return items_ != NULL; }
    bool IsEmpty() const { return size_ == 0; }
    bool IsFull() const { return size_ == capacity_; }
    size_t Size() const { return size_; }
    size_t Capacity() const { return capacity_; }

    /** @brief Dodaje na kraj. @return false ako je bafer pun. */
    bool PushBack(const T& item)
    {
        if (IsFull()) return false;
        items_[(head_ + size_) % capacity_] = item;
        ++size_;
        return true;
    }

    /** @brief Uklanja najstariji; ako out nije NULL, u njega ga upisuje. */
    bool PopFront(T* out = NULL)
    {
        if (IsEmpty()) return false;
        if (out != NULL) *out = items_[head_];
        items_[head_] = T();
        head_ = (head_ + 1) % capacity_;
        --size_;
        return true;
    }

    /** @brief Element na indeksu (0 = najstariji) ili NULL ako je indeks van opsega. */
    T* At(size_t index) const
    {
        return index < size_ ? &items_[(head_ + index) % capacity_] : NULL;
    }

private:
    T* items_;
    size_t capacity_;
    size_t head_;
    size_t size_;
};
