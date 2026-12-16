#include <gtest/gtest.h>
#include "../src/spsc_buffer.hpp"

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

TEST(spsc_buffer_test, allocation_test) {
    static size_t counter = 0; 
    struct temp {
        temp() {
            counter++; 
        }
    };
    SPSCBuffer<temp, 100> buffer; 
    EXPECT_EQ(counter, 0); // TODO: fix so that counter is 0:  
}

TEST(spsc_buffer_test, copy_constructor) {
    struct temp {
        temp() {
            
        }
        temp(const temp& other) = delete; 
        temp& operator=(const temp& other) = delete;

          // move operations surpressed
    };
    SPSCBuffer<temp, 100> buffer; 
    buffer.emplace_back(); // fix it
}