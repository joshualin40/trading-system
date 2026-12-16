#include <gtest/gtest.h>
#include "../src/spsc_buffer.hpp"
#include <thread> 
#include <latch> 

TEST(spsc_buffer_test, test_capacity) {
    SPSCBuffer<int, 100> buffer; 
    for (int i = 0; i < 100; ++i) {
        buffer.emplace_back(i); 
    }
    EXPECT_FALSE(buffer.emplace_back(0)); 
    for (int i = 0; i < 100; ++i) {
        auto popped = buffer.pop_front(); 
        ASSERT_TRUE(popped.has_value()); 
        EXPECT_EQ(popped.value(), i); 
    }
};

TEST(spsc_buffer_test, pop_from_empty) {
    SPSCBuffer<int, 100> buffer; 
    auto value = buffer.pop_front();
    ASSERT_FALSE(value.has_value()); 
}

TEST(spsc_buffer_test, push_to_full) {
    SPSCBuffer<int, 10> buffer; 
    for (int i=0; i < 10; ++i) {
        buffer.push_back(i);
    }
    ASSERT_EQ(buffer.size(), 10); 
    EXPECT_FALSE(buffer.push_back(10)); 
}

TEST(spsc_buffer_test, fifo_ordering) {
    SPSCBuffer<int, 10> buffer; 
    for (int i = 0; i < 10; ++i) {
        ASSERT_TRUE(buffer.push_back(i)); 
    }
    for (int i = 0; i < 10; ++i) {
        auto popped = buffer.pop_front();
        ASSERT_TRUE(popped.has_value());
        EXPECT_EQ(popped, i); 
    }
    ASSERT_EQ(buffer.size(), 0); 
}

TEST(spsc_buffer_test, wrap_around) {
    SPSCBuffer<int, 10> buffer; 
    for (int i = 0; i < 8; ++i) {
        ASSERT_TRUE(buffer.push_back(i)); 
    }
    for (int i = 0; i < 5; ++i) {
        auto data = buffer.pop_front();
        ASSERT_TRUE(data.has_value());
        EXPECT_EQ(data.value(), i);  
    }
    ASSERT_EQ(buffer.size(), 3); 
    for (int i = 0; i < 5; ++i) {
        ASSERT_TRUE(buffer.push_back(i)); 
    }
    ASSERT_EQ(buffer.size(), 8); 
}

TEST(spsc_buffer_test, concurrency) {
    SPSCBuffer<int, 10> buffer;
    std::latch l(2); 
    std::thread t1([&](){
        l.arrive_and_wait(); 
        for (int i = 0; i < 10; ++i) {
            while (!buffer.push_back(i)) {
                std::this_thread::yield(); 
            }
        }
    });
    std::thread t2([&](){
        l.arrive_and_wait(); 
        for (int i = 0; i < 10; ++i) {
            while (true) {
                auto value = buffer.pop_front();
                if (value.has_value()) {
                    EXPECT_EQ(value, i);
                    break; 
                }
                else 
                    std::this_thread::yield(); 
            }
        }
    });

    t1.join(); 
    t2.join(); 

    EXPECT_EQ(buffer.size(), 0);
}
// TEST(spsc_buffer_test, allocation_test) {
//     static size_t counter = 0; 
//     struct temp {
//         temp() {
//             counter++; 
//         }
//     };
//     SPSCBuffer<temp, 100> buffer; 
//     EXPECT_EQ(counter, 0); // TODO: fix so that counter is 0:  
// }

// TEST(spsc_buffer_test, copy_constructor) {
//     struct temp {
//         temp() {
            
//         }
//         temp(const temp& other) = delete; 
//         temp& operator=(const temp& other) = delete;
//     };
//     SPSCBuffer<temp, 100> buffer; 
//     buffer.push_back(temp()); // fix it
// }