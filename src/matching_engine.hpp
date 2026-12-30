#pragma once

#include "globals.h"
#include <map> 
#include <unordered_map>
#include <list> 
#include <algorithm> 
#include <functional> 
#include <memory> 


using OrderID = uint64_t; 
using Price = int64_t;
using Quantity = int64_t; 
using OrderList = std::list<Order>;
using OrderListItr = OrderList::iterator;  

using SubscriberId = uint64_t; 
using Callback = std::function<void(const Trade&)>; 
using CallbackPtr = std::shared_ptr<Callback>; 

// what should
class MatchingEngine
{
public:
    bool submit(Order &order) {
        if (!order.isValid() || lookup.contains(order.order_id))
            return false; 

        tryMatch(order);
        
        if (order.quantity > 0) {
            if (order.side == Side::BUY) { 
                auto levelItr = m_bids.find(order.price);  
                auto itemItr = levelItr->second.emplace(levelItr->second.end(), std::move(order));
                lookup.insert({order.order_id, itemItr}); 
            }
            else {
                auto levelItr = m_asks.find(order.price); 
                auto itemItr = levelItr->second.emplace(levelItr->second.end(), std::move(order)); 
                lookup.insert({order.order_id, itemItr});
            }
        }
    }
    bool cancel(int64_t order_id) {
        auto toCancel = lookup.find(order_id); 
        if (toCancel == lookup.end())
            return false; 

        Side side = lookup[order_id]->side; 
        Price price = lookup[order_id]->price; 
        OrderListItr order_itr = lookup[order_id]; 

        if (side == Side::BUY)
            m_bids[price].erase(order_itr);
        else 
            m_asks[price].erase(order_itr); 
        
        lookup.erase(toCancel); 

        return true; 
    }
    void subscribe(const Callback& callback) {
        m_subscribers[id_counter++] = std::make_shared<Callback>(std::move(callback));
    } // TODO: subscribe journal function to MatchingEngine

private: 
    bool tryMatch(Order& order) {
        if (order.side == Side::BUY) {
            auto levelIt = m_asks.find(order.price); 
            if (levelIt == m_asks.end())
                return false; 

            OrderList level = levelIt->second; 
            while (!level.empty() && order.quantity > 0) {
                auto bestPriceOrder = level.begin(); 
                Quantity decrement = std::min(bestPriceOrder->quantity, order.quantity);

                order.quantity -= decrement; 
                bestPriceOrder->quantity -= decrement; 

                if (bestPriceOrder->quantity == 0)
                    level.erase(bestPriceOrder); 

                publish(Trade{trade_counter++, order.price, decrement, Side::BUY, order.order_id, bestPriceOrder->order_id}); 
            }
        }
        else {
            auto levelIt = m_bids.find(order.price); 
            if (levelIt == m_bids.end())
                return false; 

            OrderList level = levelIt->second; 
            while (!level.empty() && order.quantity > 0) {
                auto bestPriceOrder = level.begin(); 
                Quantity decrement = std::min(bestPriceOrder->quantity, order.quantity);

                order.quantity -= decrement; 
                bestPriceOrder->quantity -= decrement; 

                if (bestPriceOrder->quantity == 0)
                    level.erase(bestPriceOrder); 
                
                publish(Trade{trade_counter++, order.price, decrement, Side::SELL, order.order_id, bestPriceOrder->order_id}); 
            }
        }
    }

    void publish(const Trade& trade) {
        for (auto it = m_subscribers.begin(); it != m_subscribers.end(); ++it) {
            (*it->second)(trade);  
        }
    }
private:
    std::unordered_map<SubscriberId, CallbackPtr> m_subscribers;
    SubscriberId id_counter = 0; 
    TradeID trade_counter = 0; // should be atomic if engine is thread safe

    std::map<Price, OrderList, std::greater<>> m_bids; // 1 2 3 10
    std::map<Price, OrderList> m_asks; // 6

    std::unordered_map<OrderID, OrderListItr> lookup; 
};