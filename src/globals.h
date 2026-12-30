#pragma once

#include <cstdint> 

using OrderID = uint64_t;
using Price = uint64_t; 
using Quantity = int64_t;

using TradeID = uint64_t; 


enum class Side {
    BUY,
    SELL
};

enum class Action {
    ADD,
    MODIFY,
    CANCEL,
    CLEAR
};

struct Order {
    OrderID order_id;
    Side side;  
    Price price; 
    Quantity quantity;

    bool isValid() const {
        return quantity != 0; 
    }
}; 

struct Trade {
    TradeID trade_id;
    Price price; 
    Quantity quantity; 
    Side aggressor_side; 
    OrderID maker_order_id; 
    OrderID taker_order_id; 
};