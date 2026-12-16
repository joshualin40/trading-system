#include <cstddef>
#include <array> 
#include <memory> 
#include <atomic> 

#include <new> 
template <typename T, std::size_t Capacity> 
class SPSCBuffer {
    public: 
        bool push_back(const T& value) {
            if (m_size.load(std::memory_order_acquire) >= Capacity)
                return false; 
            
            m_size.fetch_add(1, std::memory_order_release); 
            m_buffer[m_tail] = value; 
            m_tail++; 
            m_tail %= Capacity; 
            return true; 
        } 

        std::optional<T> pop_front() {
            size_t new_head = ((m_head + 1) % Capacity);
            if (m_size.load(std::memory_order_acquire) == 0)
                return std::nullopt; 
            
            m_size.fetch_sub(1, std::memory_order_release); 
            T res = m_buffer[m_head];
            m_head = new_head; 
            return res; 
        }

        size_t size() const {return m_size;}

    private: 
        std::array<T, Capacity> m_buffer; 
        size_t m_head{}; // index of head 
        size_t m_tail{}; // index of tail 
        std::atomic<size_t> m_size{}; 
};