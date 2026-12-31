/**
 * @file Queue.h
 * @brief FIFO red kao jednostruko ulancana lista.
 *
 * Template mora biti ceo u headeru. Ako je T pokazivac, red NE brise objekte:
 * pre unistavanja ih treba izvaditi sa Pop (npr. radi brojaca referenci).
 * Nije thread-safe: zakljucava pozivalac.
 */
#pragma once

#include <new>
#include <stddef.h>

template <typename T>
class Queue
{
public:
    Queue() : head_(NULL), tail_(NULL), size_(0) {}
    ~Queue() { Clear(); }
    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    /** @brief Dodaje na kraj. @return false ako nema memorije. */
    bool Push(const T& item)
    {
        Node* node = new (std::nothrow) Node{ item, NULL };
        if (node == NULL) return false;
        if (tail_ != NULL) tail_->next = node;
        else head_ = node;
        tail_ = node;
        ++size_;
        return true;
    }

    /** @brief Uklanja prvi element; ako out nije NULL, u njega ga upisuje. */
    bool Pop(T* out = NULL)
    {
        if (head_ == NULL) return false;
        Node* node = head_;
        if (out != NULL) *out = node->value;
        head_ = node->next;
        if (head_ == NULL) tail_ = NULL;
        delete node;
        --size_;
        return true;
    }

    /** @brief Prvi element ili NULL ako je red prazan. */
    T* Front() const { return head_ != NULL ? &head_->value : NULL; }
    void Clear() { while (Pop()) {} }

    /** @brief Uklanja element na adresi slot (dobijenoj od FindFirst). O(n). */
    bool Erase(const T* slot)
    {
        Node* previous = NULL;
        for (Node* n = head_; n != NULL; previous = n, n = n->next)
        {
            if (&n->value != slot) continue;
            if (previous != NULL) previous->next = n->next;
            else head_ = n->next;
            if (tail_ == n) tail_ = previous;
            delete n;
            --size_;
            return true;
        }
        return false;
    }

    /** @brief Prvi element za koji match vraca true, ili NULL. */
    template <typename F>
    T* FindFirst(F match) const
    {
        for (Node* n = head_; n != NULL; n = n->next)
            if (match(n->value)) return &n->value;
        return NULL;
    }
    bool IsEmpty() const { return head_ == NULL; }
    size_t Size() const { return size_; }

private:
    struct Node
    {
        T value;
        Node* next;
    };

    Node* head_;
    Node* tail_;
    size_t size_;
};
