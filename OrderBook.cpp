#include "OrderBook.h"

#include <iterator>

// bids_ and asks_ are different types (different sort order), so each method writes
// its logic once as a generic lambda and calls it on whichever side it needs.

bool OrderBook::add(const Order& order) {
    if (order.quantity <= 0 || order.price <= 0) return false;
    if (index_.count(order.id) != 0) return false;

    auto insert = [&](auto& levels) {
        Level& level = levels[order.price];   // creates an empty level if the price is new
        level.orders.push_back(order);        // back of the queue = newest
        level.total += order.quantity;
        index_[order.id] = Locator{order.side, order.price, std::prev(level.orders.end())};
    };
    if (order.side == Side::Buy) insert(bids_); else insert(asks_);
    return true;
}

bool OrderBook::cancel(OrderId id) {
    auto found = index_.find(id);
    if (found == index_.end()) return false;
    removeAt(found->second);
    index_.erase(found);
    return true;
}

void OrderBook::removeAt(const Locator& loc) {
    auto erase = [&](auto& levels) {
        auto levelIt = levels.find(loc.price);
        Level& level = levelIt->second;
        level.total -= loc.it->quantity;
        level.orders.erase(loc.it);
        if (level.orders.empty()) levels.erase(levelIt);   // never leave an empty level behind
    };
    if (loc.side == Side::Buy) erase(bids_); else erase(asks_);
}

std::optional<Price> OrderBook::bestBid() const {
    if (bids_.empty()) return std::nullopt;
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::bestAsk() const {
    if (asks_.empty()) return std::nullopt;
    return asks_.begin()->first;
}

const Order* OrderBook::peekBest(Side side) const {
    auto front = [](const auto& levels) -> const Order* {
        if (levels.empty()) return nullptr;
        return &levels.begin()->second.orders.front();
    };
    return side == Side::Buy ? front(bids_) : front(asks_);
}

bool OrderBook::reduce(OrderId id, Quantity qty) {
    auto found = index_.find(id);
    if (found == index_.end()) return false;
    Locator& loc = found->second;
    if (qty <= 0 || qty > loc.it->quantity) return false;

    if (qty == loc.it->quantity) {   // fully filled: take it off the book
        removeAt(loc);
        index_.erase(found);
        return true;
    }

    loc.it->quantity -= qty;          // partial fill: stays at the front of its queue
    auto shrink = [&](auto& levels) { levels.find(loc.price)->second.total -= qty; };
    if (loc.side == Side::Buy) shrink(bids_); else shrink(asks_);
    return true;
}

bool OrderBook::isEmpty(Side side) const {
    return side == Side::Buy ? bids_.empty() : asks_.empty();
}

bool OrderBook::contains(OrderId id) const {
    return index_.count(id) != 0;
}

std::size_t OrderBook::size() const {
    return index_.size();
}

std::vector<LevelInfo> OrderBook::depth(Side side, std::size_t maxLevels) const {
    std::vector<LevelInfo> out;
    auto collect = [&](const auto& levels) {
        for (const auto& [price, level] : levels) {
            if (out.size() == maxLevels) break;
            out.push_back({price, level.total});
        }
    };
    if (side == Side::Buy) collect(bids_); else collect(asks_);
    return out;
}
