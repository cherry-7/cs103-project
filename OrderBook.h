
#pragma once

#include "Order.h"

#include <cstddef>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

struct LevelInfo {
    Price    price;
    Quantity quantity;   // total open quantity at this price
};

class OrderBook {
public:
    // Rests an order. Returns false if the id is already used or price/quantity is not positive.
    bool add(const Order& order);

    // Removes a resting order. Returns false if the id is not on the book.
    bool cancel(OrderId id);

    std::optional<Price> bestBid() const;   // highest buy price, or nothing
    std::optional<Price> bestAsk() const;   // lowest sell price, or nothing

    // The oldest order at the best price on one side, or nullptr if that side is empty.
    // The pointer stays valid until that order is reduced to 0 or cancelled.
    const Order* peekBest(Side side) const;

    // Takes qty off a resting order (a fill). Removes the order when it reaches 0.
    // Returns false if the id is unknown or qty is not between 1 and the order's quantity.
    bool reduce(OrderId id, Quantity qty);

    bool        isEmpty(Side side) const;
    bool        contains(OrderId id) const;
    std::size_t size() const;   // number of resting orders

    // Up to maxLevels price levels on one side, best price first.
    std::vector<LevelInfo> depth(Side side, std::size_t maxLevels) const;

private:
    struct Level {
        std::list<Order> orders;   // FIFO: front is the oldest order (time priority)
        Quantity total = 0;
    };

    // Where an order lives, so cancel/reduce never have to search.
    struct Locator {
        Side side;
        Price price;
        std::list<Order>::iterator it;
    };

    std::map<Price, Level, std::greater<Price>> bids_;   // begin() = highest price
    std::map<Price, Level>                      asks_;   // begin() = lowest price
    std::unordered_map<OrderId, Locator>        index_;

    void removeAt(const Locator& loc);   // unlinks an order; caller erases it from index_
};
