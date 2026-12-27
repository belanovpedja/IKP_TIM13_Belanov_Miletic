/**
 * @file HashMap.h
 * @brief Hash mapa sa string kljucem (ulancavanje + rehash).
 *
 * Template mora biti ceo u headeru; hash funkcija je u HashMap.cpp.
 * Mapa pravi svoju kopiju kljuca i cuva kopiju vrednosti. Ako je V pokazivac, mapa
 * NE brise objekat na koji pokazuje. Nije thread-safe: zakljucava pozivalac.
 */
#pragma once

#include <new>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/** @brief FNV-1a hash stringa koji se zavrsava nulom. */
uint32_t HashString(const char* text);

template <typename V>
class HashMap
{
public:
    explicit HashMap(size_t initialBuckets = 16)
        : buckets_(NULL), bucketCount_(0), size_(0), initial_(initialBuckets ? initialBuckets : 1) {}
    ~HashMap()
    {
        Clear();
        delete[] buckets_;
    }
    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;

    /** @brief Dodaje ili menja vrednost. @return false ako nema memorije. */
    bool Put(const char* key, const V& value)
    {
        V* existing = Get(key);
        if (existing != NULL) { *existing = value; return true; }
        if (bucketCount_ == 0 && !Rehash(initial_)) return false;
        if ((size_ + 1) * 4 > bucketCount_ * 3) Rehash(bucketCount_ * 2); /* neuspeh: ostaje stara tabela */

        size_t length = strlen(key) + 1;
        char* copy = new (std::nothrow) char[length];
        if (copy == NULL) return false;
        memcpy(copy, key, length);
        Node* node = new (std::nothrow) Node{ copy, value, NULL };
        if (node == NULL) { delete[] copy; return false; }
        size_t i = HashString(key) % bucketCount_;
        node->next = buckets_[i];
        buckets_[i] = node;
        ++size_;
        return true;
    }

    /** @brief Pokazivac na vrednost ili NULL. Vazi dok se taj kljuc ne ukloni. */
    V* Get(const char* key) const
    {
        if (bucketCount_ == 0) return NULL;
        for (Node* n = buckets_[HashString(key) % bucketCount_]; n != NULL; n = n->next)
            if (strcmp(n->key, key) == 0) return &n->value;
        return NULL;
    }

    /** @brief Uklanja kljuc; ako removed nije NULL, u njega upisuje vrednost. */
    bool Remove(const char* key, V* removed = NULL)
    {
        if (bucketCount_ == 0) return false;
        Node** link = &buckets_[HashString(key) % bucketCount_];
        for (; *link != NULL; link = &(*link)->next)
        {
            Node* n = *link;
            if (strcmp(n->key, key) != 0) continue;
            if (removed != NULL) *removed = n->value;
            *link = n->next;
            delete[] n->key;
            delete n;
            --size_;
            return true;
        }
        return false;
    }

    /** @brief Poziva fn(key, value) za svaki par. fn ne sme da dodaje ni uklanja kljuceve. */
    template <typename F>
    void ForEach(F fn) const
    {
        for (size_t i = 0; i < bucketCount_; ++i)
            for (Node* n = buckets_[i]; n != NULL; n = n->next)
                fn(static_cast<const char*>(n->key), n->value);
    }

    void Clear()
    {
        for (size_t i = 0; i < bucketCount_; ++i)
        {
            while (buckets_[i] != NULL)
            {
                Node* n = buckets_[i];
                buckets_[i] = n->next;
                delete[] n->key;
                delete n;
            }
        }
        size_ = 0;
    }

    size_t Size() const { return size_; }
    size_t BucketCount() const { return bucketCount_; }

private:
    struct Node
    {
        char* key;
        V value;
        Node* next;
    };

    bool Rehash(size_t newCount)
    {
        Node** fresh = new (std::nothrow) Node*[newCount]();
        if (fresh == NULL) return false;
        for (size_t i = 0; i < bucketCount_; ++i)
        {
            while (buckets_[i] != NULL)
            {
                Node* n = buckets_[i];
                buckets_[i] = n->next;
                size_t j = HashString(n->key) % newCount;
                n->next = fresh[j];
                fresh[j] = n;
            }
        }
        delete[] buckets_;
        buckets_ = fresh;
        bucketCount_ = newCount;
        return true;
    }

    Node** buckets_;
    size_t bucketCount_;
    size_t size_;
    size_t initial_;
};
