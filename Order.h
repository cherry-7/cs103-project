// Order.h - types shared by the order book, the engine and the CLI.
// Agree on this file with your partner before anything else.
#pragma once

#include <cstdint>

using OrderId  = std::uint64_t;
using Price    = std::int64_t;   // in ticks: 1 tick = 0.01, so 10.50 is stored as 1050
using Quantity = std::int64_t;

enum class Side { Buy, Sell };

struct Order {
    OrderId  id;
    Side     side;
    Price    price;
    Quantity quantity;   // quantity still open (goes down as the order is filled)
};

struct Trade {
    OrderId  buyId;
    OrderId  sellId;
    Price    price;      // always the resting order's price
    Quantity quantity;
};
