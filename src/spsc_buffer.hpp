#include <cstddef>
#include <array> 
#include <memory> 
#include <optional> 
#include <utility> 

#include <new> 
template <typename T, std::size_t Capacity> 
class SPSCBuffer {
    public: 
        template <typename... Args> 
        bool emplace_back(Args&&... args) {
            if (m_size >= Capacity)
                return false; 
            
            m_size++; 
            std::construct_at(reinterpret_cast<T*>(&m_buffer[m_tail * sizeof(T)]), std::forward<Args>(args)...); 
            // std::forward to preserve value cateogry of arguments 
            m_tail ++; 
            m_tail %= Capacity; 
            return true; 
        } 

        std::optional<T> pop_front() {
            size_t new_head = ((m_head + 1) % Capacity);
            if (m_size == 0)
                return std::nullopt; 
            
            m_size--; 
            T* p = std::launder(reinterpret_cast<T*>(&m_buffer[m_head * sizeof(T)]));
            T res = std::move(*p);
            std::destroy_at(p);
            m_head = new_head;
            return res;
        }
    private: 
        alignas(T) std::byte m_buffer[sizeof(T) * Capacity]; 
        size_t m_head{}; // index of head 
        size_t m_tail{}; // index of tail 
        size_t m_size{}; 
};