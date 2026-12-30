## Matching Engine
- should be able to take many orders of the same price
- should be able to cancel order
- match highest bid with lowest ask 
- support partial fills

  /*
    sorted container for bids/asks
    - std::map
        - benefits
            - lookup
    - std::priority_queue

    std::map<OrderId, order>
        -
    std::map<Price, std::list<order>>
    std::map<Price, std::vector<order>>
    std::map<Price, std::array<order>>
    std::map<Price, std::deque<order>>

    TODO:
    - list all advantages and disadvantages of all containers (list, vector, etc.)

    std::list
        advantages:
            - O(1) insertion
        disadvantage:
            - can only insert from one side
            - doesn't support random access, lookup is O(N)
                - but if we save iterator, then cancelling is O(1) .erase() method 
                - std::unordered_map<Order_ID, std::list<Order>::iterator> 
    std::vector
        advantage:
            - dynamically resizable
            - cancelling takes O(N) 
        disadvantage:
            - overhead from resizing
            - iterators/pointers are invalidated every time capacity grows
    std::array
        advantage
            - no risk of allocation, it is on the stack
        disadvantage
            - size must be known at compile time, thus not dynamically resizable
    std::deque
        advantage:
            - can insert from both sides
            - supports random access, [] 
        disadvantage
            - risk of allocation
    */