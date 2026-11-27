#pragma once
/* ============================================================================
 * Zero-Heap Static GTA:SA CPool<T, N> (ported from gta-reversed Core/Pool.h)
 * Deterministic SRAM footprint for STM32H743 AXI SRAM / D2 SRAM domains.
 * ============================================================================ */
#include <stdint.h>
#include <stddef.h>

template <typename T, size_t Capacity>
class CPool {
public:
    void Clear() {
        for (size_t i = 0; i < Capacity; ++i) {
            m_used[i] = 0;
        }
        m_count = 0;
    }

    T* New() {
        for (size_t i = 0; i < Capacity; ++i) {
            if (!m_used[i]) {
                m_used[i] = 1;
                m_count++;
                m_items[i] = T{};
                return &m_items[i];
            }
        }
        return nullptr;
    }

    void Delete(T* item) {
        if (!item) return;
        ptrdiff_t idx = item - m_items;
        if (idx >= 0 && (size_t)idx < Capacity && m_used[idx]) {
            m_used[idx] = 0;
            if (m_count > 0) m_count--;
        }
    }

    T* GetAt(size_t idx) {
        return (idx < Capacity && m_used[idx]) ? &m_items[idx] : nullptr;
    }

    const T* GetAt(size_t idx) const {
        return (idx < Capacity && m_used[idx]) ? &m_items[idx] : nullptr;
    }

    int32_t GetIndex(const T* item) const {
        if (!item) return -1;
        ptrdiff_t idx = item - m_items;
        return (idx >= 0 && (size_t)idx < Capacity) ? (int32_t)idx : -1;
    }

    size_t GetSize() const { return Capacity; }
    size_t GetNoOfUsedSpaces() const { return m_count; }

private:
    T       m_items[Capacity]{};
    uint8_t m_used[Capacity]{};
    size_t  m_count = 0;
};
