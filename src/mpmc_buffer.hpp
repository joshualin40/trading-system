#include <optional> 
#include <mutex> 
#include <condition_variable> 

template <typename T, size_t Capacity>
class MPMCBuffer {
    public:
        void push_back(T value) {
            std::unique_lock tail_lock(m_tail_mutex); 
            m_not_full_cv.wait(tail_lock, [this] { return m_count < Capacity; }); 
            
            m_buffer[m_tail++] = std::move(value); 
            m_tail %= Capacity; 
            m_count.fetch_add(1); 
            m_not_empty_cv.notify_one();  
        }

        void push_back(T&& value) {
            std::unique_lock tail_lock(m_tail_mutex); 
            m_not_full_cv.wait(tail_lock, [this] { return m_count < Capacity; }); 
            
            m_buffer[m_tail++] = std::move(value); 
            m_tail %= Capacity; 
            m_count.fetch_add(1); 
            m_not_empty_cv.notify_one();  
        }
        
        T pop_front() {
            std::unique_lock head_lock(m_head_mutex); 
            m_not_empty_cv.wait(head_lock, [this] { return m_count > 0; }); 
            
            T res = std::move(m_buffer[m_head++]); 
            m_head %= Capacity; 
            m_count.fetch_sub(1); 
            m_not_full_cv.notify_one();
            
            return res; 
        }

    private:
        std::array<T, Capacity> m_buffer; 
        std::size_t m_head{};
        std::size_t m_tail{};
        std::atomic<std::size_t> m_count{}; 
        std::mutex m_head_mutex; 
        std::mutex m_tail_mutex; 

        std::condition_variable m_not_empty_cv; 
        std::condition_variable m_not_full_cv; 
        // TODO: if buffer is full, the producer should wait to get a space and push the data
        // if consumer wants to pop on an empty buffer, it shoudl wait until data arrives
        // bounded capacity 
        // implemented with locks
};