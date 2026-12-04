
#pragma once

#include "Order.h"
#include "OrderBook.h"

#include <vector>

struct SubmitResult {
    OrderId            id;
    std::vector<Trade> trades;
    Quantity           resting;   // quantity left on the book (0 = fully filled)
};

class MatchingEngine {
public:
    explicit MatchingEngine(OrderBook& book) : book_(book) {}

    SubmitResult submit(Side side, Quantity qty, Price price);
    bool cancel(OrderId id) { return book_.cancel(id); }

private:
    OrderBook& book_;
    OrderId    nextId_ = 1;
};
