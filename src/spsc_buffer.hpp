#include <cstddef>
#include <array> 
#include <memory> 

template <typename T, std::size_t Capacity> 
class SPSCBuffer {
    public: 
        bool push_back(const T& value) {
            if (m_size >= Capacity)
                return false; 
            
            m_size++; 
            std::construct_at(reinterpret_cast<T*>(&m_buffer[0] + m_tail), std::move(value)); 
            m_tail += sizeof(T); 
            m_tail %= (Capacity * sizeof(T)); 
            return true; 
        } 

        std::optional<T> pop_front() {
            size_t new_head = (m_head + sizeof(T)) % (Capacity * sizeof(T));
            if (m_size == 0)
                return std::nullopt; 
            
            m_size--; 
            T res;
            std::memcpy(&res, &m_buffer[0] + m_head, sizeof(T)); 
            m_head = new_head; 
            return res; 
        }

    private: 
        alignas(T) std::byte m_buffer[sizeof(T) * Capacity]; 
        size_t m_head{}; // index of head in bytes
        size_t m_tail{}; // index of tail in bytes
        size_t m_size{}; 
};